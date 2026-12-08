#!/usr/bin/env bash
# Checks uploads and access rules on the live project, as the node and as a stranger.
#   bash backend/test.sh
# Uses a temporary node "selftest" and removes it afterwards. One tiny file stays in
# Storage under photos/selftest/ (nothing but the dashboard can delete photos).
set -uo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
env_value() {
  sed -n "s/^[[:space:]]*\(export[[:space:]]\+\)\?$1[[:space:]]*=[[:space:]]*//p" "$here/.env" |
    tr -d '\r' | head -n 1 | sed -e 's/[[:space:]]*$//' -e 's/^"\(.*\)"$/\1/' -e "s/^'\(.*\)'$/\1/"
}
url="$(env_value SUPABASE_PROJECT_URL)"; url="${url%/}"
public_key="$(env_value SUPABASE_PUBLISHABLE_KEY)"
key="$(openssl rand -hex 24)"
hash="$(printf '%s' "$key" | sha256sum | cut -d' ' -f1)"
work="$(mktemp -d)"
sql() { bash "$here/db.sh" -qAt "$@" | tr -d '\r'; }
cleanup() {
  sql -c "delete from public.nodes where id = 'selftest'" >/dev/null
  rm -rf "$work"
}
trap cleanup EXIT

sql -c "insert into public.nodes (id) values ('selftest') on conflict do nothing;
        insert into private.device_keys values ('selftest', decode('$hash','hex'))
        on conflict (node_id) do update set key_hash = excluded.key_hash" || exit 1

failed=0
check() {  # check "what" "expected status regex" actual-status
  if [[ "$3" =~ ^($2)$ ]]; then echo "PASS  $1 ($3)"; else
    echo "FAIL  $1: got $3, wanted $2: $(head -c 300 "$work/out")"; failed=1; fi
}
call() {  # call METHOD path [curl args...]; prints the status, body goes to $work/out
  local method="$1" path="$2"; shift 2
  curl -sS -m 30 -o "$work/out" -w '%{http_code}' -X "$method" "$url$path" -H "apikey: $public_key" "$@"
}

record='{"node":"selftest","fw":"0.1.0","seq":1,"boot":1,"time":"2026-12-06T04:30:00Z","config_version":0,
"wake_cause":4,"reset_reason":8,"power_mode":0,"safe_mode":false,"air_c":24.56,"air_rh":60.3,"pressure_hpa":960.1,
"box_c":24.7,"box_rh":69.0,"lux":21,"solar_v":0.26,"solar_ma":0.0,"load_v":4.93,"load_ma":290.0,"pack_v":3.992,
"pack_pct":75.9,"board_v":4.265,"soil_moisture_pct":0.0,"soil_c":24.6,"soil_ph":5.9,"soil_ec":0,"soil_n":0,
"soil_p":0,"soil_k":0,"soil_salinity":0,"soil_tds":0,"soil_age_s":120,"lat":22.7,"lon":75.9,"alt_m":null,"loc_source":"cell","loc_acc_m":550,"link":"wifi","crash_stage":"ppp","sd_ok":true,
"rtc_ok":false,"soil_errors":0,"net_errors":0,"sd_errors":0,"last_rssi_dbm":null,"last_online_ms":0,"last_sent":0}'
send() {  # send device-key body
  call POST /rest/v1/rpc/ingest -H "Content-Type: application/json" -H "x-device-key: $1" --data-binary "$2"
}

echo "--- records"
check "node sends a record" 200 "$(send "$key" "$record")"
echo "      reply: $(cat "$work/out")"
check "same record again is accepted" 200 "$(send "$key" "$record")"
stored="$(sql -c "select count(*) || ' row, load ' || max(load_v) || ' V ' || max(load_ma) || ' mA, ts ' || max(ts at time zone 'UTC') from public.readings where node_id='selftest'")"
echo "      stored: $stored"
[[ "$stored" == "1 row,"* ]] || { echo "FAIL  expected exactly one row"; failed=1; }
extra="$(sql -c "select soil_age_s || ' ' || loc_source || ' ' || loc_acc_m || ' ' || lat || ' ' || lon || ' ' || link || ' ' || crash_stage from public.readings where node_id='selftest' and link is not null")"
[[ "$extra" == "120 cell 550 22.7 75.9 wifi ppp" ]] && echo "PASS  location, soil age, link and crash step stored" || { echo "FAIL  location/soil age: $extra"; failed=1; }
noclock='{"node":"selftest","seq":1,"boot":1,"time":null,"load_v":1}'
check "record without a clock" 200 "$(send "$key" "$noclock")"
check "the same one again" 200 "$(send "$key" "$noclock")"
check "same numbers, new contents" 200 "$(send "$key" "${noclock/load_v\":1/load_v\":2}")"
kept="$(sql -c "select count(*) from public.readings where node_id='selftest' and measured_at is null")"
[[ "$kept" == "2" ]] && echo "PASS  re-sends kept once, new records kept" || { echo "FAIL  records without a clock: $kept, wanted 2"; failed=1; }
check "wrong key is refused" 401 "$(send wrong "$record")"
check "missing key is refused" 401 "$(call POST /rest/v1/rpc/ingest -H "Content-Type: application/json" --data-binary "$record")"
check "broken record is rejected" "400|422" "$(send "$key" '{"node":"selftest","time":"not a time"}')"

check "live mode off by default" 200 "$(send "$key" "$record")"
grep -q '"live_s": *0' "$work/out" || { echo "FAIL  live_s should be 0: $(cat "$work/out")"; failed=1; }
sql -c "update public.nodes set live_until = now() + interval '5 minutes' where id = 'selftest'" >/dev/null
check "live mode requested" 200 "$(send "$key" "$record")"
grep -q '"live_s": *10' "$work/out" && echo "      reply asks for live mode" || { echo "FAIL  live_s should be 10: $(cat "$work/out")"; failed=1; }

echo "--- strangers (publishable key only)"
for table in readings nodes members; do
  check "cannot read $table" "401|403" "$(call GET "/rest/v1/$table?select=*")"
done
check "cannot write readings directly" "401|403" "$(call POST /rest/v1/readings -H "Content-Type: application/json" --data-binary '{"node_id":"selftest","ts":"2026-12-06T00:00:00Z"}')"

echo "--- photos"
printf '\xff\xd8\xff\xe0selftest\xff\xd9' > "$work/p.jpg"
name="selftest/$(date +%Y%m%d_%H%M%S).jpg"
upload() {  # upload device-key object-path
  call POST "/storage/v1/object/photos/$2" -H "Content-Type: image/jpeg" -H "x-device-key: $1" --data-binary "@$work/p.jpg"
}
check "node uploads a photo" 200 "$(upload "$key" "$name")"
status="$(upload "$key" "$name")"
check "same photo again says duplicate" "400|409" "$status"
grep -qi 'duplicate\|already exists' "$work/out" && echo "      reply says it already exists" || { echo "FAIL  duplicate not recognisable: $(cat "$work/out")"; failed=1; }
check "wrong key cannot upload" "400|401|403" "$(upload wrong selftest/other.jpg)"
check "cannot upload into another node's folder" "400|401|403" "$(upload "$key" agrinode-01/intruder.jpg)"
check "stranger cannot download it" "400|401|403|404" "$(call GET "/storage/v1/object/authenticated/photos/$name")"
check "stranger cannot fetch it publicly" "400|401|403|404" "$(call GET "/storage/v1/object/public/photos/$name")"

echo "--- signed-in users and settings (rolled back, nothing is kept)"
sql <<'SQL'
begin;
insert into auth.users (id) values
  ('00000000-0000-0000-0000-00000000000a'), ('00000000-0000-0000-0000-00000000000b'),
  ('00000000-0000-0000-0000-00000000000c');
insert into public.members (user_id, role) values
  ('00000000-0000-0000-0000-00000000000a', 'admin'), ('00000000-0000-0000-0000-00000000000b', 'viewer');
set local role authenticated;
set local request.jwt.claims = '{"sub":"00000000-0000-0000-0000-00000000000c","role":"authenticated"}';
select case when count(*) = 0 then 'PASS' else 'FAIL' end || '  signed-in non-member sees no readings' from public.readings;
set local request.jwt.claims = '{"sub":"00000000-0000-0000-0000-00000000000b","role":"authenticated"}';
select case when count(*) > 0 then 'PASS' else 'FAIL' end || '  viewer sees readings' from public.readings;
with u as (update public.nodes set interval_min = 15 where id = 'selftest' returning 1)
select case when count(*) = 0 then 'PASS' else 'FAIL' end || '  viewer cannot change settings' from u;
set local request.jwt.claims = '{"sub":"00000000-0000-0000-0000-00000000000a","role":"authenticated"}';
with u as (update public.nodes set interval_min = 15 where id = 'selftest' returning config_version)
select case when max(config_version) = 1 then 'PASS' else 'FAIL' end || '  admin changes settings, version goes up' from u;
with u as (update public.nodes set site_lat = 22.7, site_lon = 75.9 where id = 'selftest' returning config_version)
select case when max(config_version) = 1 then 'PASS' else 'FAIL' end || '  admin sets site position, version stays' from u;
set local request.jwt.claims = '{"sub":"00000000-0000-0000-0000-00000000000b","role":"authenticated"}';
with u as (update public.nodes set site_lat = 0 where id = 'selftest' returning 1)
select case when count(*) = 0 then 'PASS' else 'FAIL' end || '  viewer cannot set site position' from u;
rollback;
SQL

echo
[[ $failed -eq 0 ]] && echo "All HTTP checks passed (read the SQL lines above too)." || echo "Some checks FAILED."
exit $failed
