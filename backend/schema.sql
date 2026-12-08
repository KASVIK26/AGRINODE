-- AGRINODE database. Safe to run again:  bash backend/db.sh -f backend/schema.sql
--
-- Who can do what:
--   a node      sends records and photos (publishable key + its own x-device-key header)
--   a viewer    reads everything (signed in, listed in members)
--   an admin    also changes node settings
--   anyone else nothing
begin;

create schema if not exists private;  -- not reachable through the API

-- ------------------------------------------------------------------ tables

create table if not exists public.members (
  user_id  uuid primary key references auth.users (id) on delete cascade,
  role     text not null default 'viewer' check (role in ('admin', 'viewer')),
  added_at timestamptz not null default now()
);

create table if not exists public.nodes (
  id             text primary key,
  name           text,
  created_at     timestamptz not null default now(),
  last_seen      timestamptz,
  fw             text,
  config_applied integer,  -- settings version the node last reported
  -- settings the node picks up at its next upload (ranges match the firmware)
  config_version integer not null default 0,
  interval_min   integer not null default 10 check (interval_min between 5 and 60),
  photo_hour     integer not null default 11 check (photo_hour between 0 and 23),
  photo_minute   integer not null default 0 check (photo_minute between 0 and 59),
  photo_quality  integer not null default 10 check (photo_quality between 6 and 30),
  soil_warmup_ms integer not null default 5000 check (soil_warmup_ms between 1000 and 30000)
);

create table if not exists private.device_keys (
  node_id  text primary key references public.nodes (id) on delete cascade,
  key_hash bytea not null  -- SHA-256 of the node's key; the key itself is not stored
);

-- One row per wake. Column names are the JSON names the firmware sends.
create table if not exists public.readings (
  id          bigint generated always as identity primary key,
  node_id     text not null references public.nodes (id) on delete cascade,
  ts          timestamptz not null,  -- measured_at, or arrival time if the node had no clock
  measured_at timestamptz,
  received_at timestamptz not null default now(),
  seq bigint, boot integer, fw text, config_version integer,
  wake_cause integer, reset_reason integer, power_mode integer, safe_mode boolean,
  air_c real, air_rh real, pressure_hpa real, box_c real, box_rh real, lux real,
  solar_v real, solar_ma real, load_v real, load_ma real,
  pack_v real, pack_pct real, board_v real,
  -- as reported by the soil sensor; not laboratory validated
  soil_moisture_pct real, soil_c real, soil_ph real, soil_ec integer,
  soil_n integer, soil_p integer, soil_k integer, soil_salinity integer, soil_tds integer,
  lat double precision, lon double precision, alt_m real,
  sd_ok boolean, rtc_ok boolean,
  soil_errors integer, net_errors integer, sd_errors integer,
  last_rssi_dbm integer, last_online_ms integer, last_sent integer
);

create index if not exists readings_node_ts on public.readings (node_id, ts desc);

-- added after the first version (safe on a new or an existing database)
alter table public.nodes add column if not exists live_until timestamptz;  -- live mode until then
-- where the node is installed, typed in by an admin (the node stays on one pole)
alter table public.nodes
  add column if not exists site_lat double precision check (site_lat between -90 and 90),
  add column if not exists site_lon double precision check (site_lon between -180 and 180);
alter table public.readings
  add column if not exists loc_source text,       -- 'gps' or 'cell'
  add column if not exists loc_acc_m real,        -- cell positions only
  add column if not exists soil_age_s integer,    -- above 0: soil values repeated in live mode
  add column if not exists link text,             -- how the node sent the previous record: 'wifi' or '4g'
  add column if not exists crash_stage text;      -- set after a crash or hang: the step it was in

-- The node re-sends a record until it hears "ok"; keep only one copy. A copy is the
-- same contents: record numbers start again after some firmware updates, and a node
-- without a clock sends no time, so those alone would drop new records.
alter table public.readings add column if not exists body_md5 text;
alter table public.readings drop constraint if exists readings_node_id_boot_seq_measured_at_key;
create unique index if not exists readings_node_body on public.readings (node_id, body_md5);

-- --------------------------------------------------------------- functions

-- True when the request carries the key of this node.
create or replace function private.device_owns(node text)
returns boolean language sql stable security definer set search_path = '' as $$
  select exists (
    select 1 from private.device_keys k
    where k.node_id = node
      and k.key_hash = sha256(convert_to(coalesce(
            nullif(current_setting('request.headers', true), '')::json ->> 'x-device-key', ''), 'UTF8'))
  )
$$;

create or replace function private.my_role()
returns text language sql stable security definer set search_path = '' as $$
  select role from public.members where user_id = auth.uid()
$$;

-- POST /rest/v1/rpc/ingest with the record as the whole body.
-- 401 = wrong key (node keeps the record), 400/422 = bad record (node drops it).
create or replace function public.ingest(jsonb)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
  body alias for $1;
  r public.readings;
  n public.nodes;
begin
  if jsonb_typeof(body) is distinct from 'object' or octet_length(body::text) > 8000 then
    raise sqlstate 'PT422' using message = 'not a record';
  end if;
  if not private.device_owns(body ->> 'node') then
    raise sqlstate 'PT401' using message = 'unknown node or wrong key';
  end if;

  r := jsonb_populate_record(null::public.readings, body);
  r.node_id := body ->> 'node';
  r.measured_at := (body ->> 'time')::timestamptz;

  insert into public.readings (
    node_id, ts, measured_at, seq, boot, fw, config_version,
    wake_cause, reset_reason, power_mode, safe_mode,
    air_c, air_rh, pressure_hpa, box_c, box_rh, lux,
    solar_v, solar_ma, load_v, load_ma, pack_v, pack_pct, board_v,
    soil_moisture_pct, soil_c, soil_ph, soil_ec, soil_n, soil_p, soil_k, soil_salinity, soil_tds, soil_age_s,
    lat, lon, alt_m, loc_source, loc_acc_m, sd_ok, rtc_ok,
    soil_errors, net_errors, sd_errors, last_rssi_dbm, last_online_ms, last_sent, link, crash_stage, body_md5)
  values (
    r.node_id, coalesce(r.measured_at, now()), r.measured_at, r.seq, r.boot, r.fw, r.config_version,
    r.wake_cause, r.reset_reason, r.power_mode, r.safe_mode,
    r.air_c, r.air_rh, r.pressure_hpa, r.box_c, r.box_rh, r.lux,
    r.solar_v, r.solar_ma, r.load_v, r.load_ma, r.pack_v, r.pack_pct, r.board_v,
    r.soil_moisture_pct, r.soil_c, r.soil_ph, r.soil_ec, r.soil_n, r.soil_p, r.soil_k, r.soil_salinity, r.soil_tds, r.soil_age_s,
    r.lat, r.lon, r.alt_m, r.loc_source, r.loc_acc_m, r.sd_ok, r.rtc_ok,
    r.soil_errors, r.net_errors, r.sd_errors, r.last_rssi_dbm, r.last_online_ms, r.last_sent, r.link, r.crash_stage, md5(body::text))
  on conflict (node_id, body_md5) do nothing;

  update public.nodes
     set last_seen = now(), fw = r.fw, config_applied = r.config_version
   where id = r.node_id
  returning * into n;

  return jsonb_build_object(
    'config_version', n.config_version, 'interval_min', n.interval_min,
    'photo_hour', n.photo_hour, 'photo_minute', n.photo_minute,
    'photo_quality', n.photo_quality, 'soil_warmup_ms', n.soil_warmup_ms,
    -- not part of config_version: the node reads it from every reply
    'live_s', case when n.live_until > now() then 10 else 0 end);
end
$$;

-- A settings change gets a new version, so the node knows to apply it.
create or replace function private.bump_config()
returns trigger language plpgsql set search_path = '' as $$
begin
  if (new.interval_min, new.photo_hour, new.photo_minute, new.photo_quality, new.soil_warmup_ms)
     is distinct from
     (old.interval_min, old.photo_hour, old.photo_minute, old.photo_quality, old.soil_warmup_ms) then
    new.config_version := old.config_version + 1;
  end if;
  return new;
end
$$;

drop trigger if exists nodes_bump_config on public.nodes;
create trigger nodes_bump_config before update on public.nodes
  for each row execute function private.bump_config();

-- ------------------------------------------------------------------ access

alter table public.members  enable row level security;
alter table public.nodes    enable row level security;
alter table public.readings enable row level security;
alter table private.device_keys enable row level security;

revoke all on public.members, public.nodes, public.readings from anon, authenticated;
grant select on public.members, public.nodes, public.readings to authenticated;
grant update (name, interval_min, photo_hour, photo_minute, photo_quality, soil_warmup_ms, live_until,
              site_lat, site_lon)
  on public.nodes to authenticated;

revoke all on all functions in schema private from public;
revoke all on function public.ingest(jsonb) from public, authenticated;
grant execute on function public.ingest(jsonb) to anon;
grant usage on schema private to anon, authenticated;
grant execute on function private.device_owns(text) to anon;
grant execute on function private.my_role() to authenticated;

drop policy if exists "see own membership" on public.members;
create policy "see own membership" on public.members
  for select to authenticated using (user_id = (select auth.uid()));

drop policy if exists "members read nodes" on public.nodes;
create policy "members read nodes" on public.nodes
  for select to authenticated using ((select private.my_role()) is not null);

drop policy if exists "admins change settings" on public.nodes;
create policy "admins change settings" on public.nodes
  for update to authenticated
  using ((select private.my_role()) = 'admin') with check ((select private.my_role()) = 'admin');

drop policy if exists "members read readings" on public.readings;
create policy "members read readings" on public.readings
  for select to authenticated using ((select private.my_role()) is not null);

-- -------------------------------------------------------- dashboard queries
-- Both run with the caller's rights, so only members get rows.

-- Averages per time bucket, for the charts.
-- (dropped first: "or replace" cannot add a column to the result)
drop function if exists public.readings_series(text, timestamptz, timestamptz, integer);
create or replace function public.readings_series(
  p_node text, p_from timestamptz, p_to timestamptz, p_bucket_s integer)
returns table (
  t timestamptz, n bigint,
  air_c real, air_rh real, pressure_hpa real, lux real, box_c real, box_rh real,
  soil_moisture_pct real, soil_c real, soil_ph real, soil_ec real,
  soil_n real, soil_p real, soil_k real,
  pack_v real, pack_pct real, board_v real,
  solar_v real, solar_ma real, load_v real, load_ma real, last_rssi_dbm real,
  soil_salinity real, soil_tds real, last_online_ms real)
language sql stable security invoker set search_path = '' as $$
  select date_bin(make_interval(secs => greatest(p_bucket_s, 10)), r.ts, timestamptz '2000-01-01') as t,
    count(*),
    avg(r.air_c)::real, avg(r.air_rh)::real, avg(r.pressure_hpa)::real, avg(r.lux)::real,
    avg(r.box_c)::real, avg(r.box_rh)::real,
    avg(r.soil_moisture_pct)::real, avg(r.soil_c)::real, avg(r.soil_ph)::real, avg(r.soil_ec)::real,
    avg(r.soil_n)::real, avg(r.soil_p)::real, avg(r.soil_k)::real,
    avg(r.pack_v)::real, avg(r.pack_pct)::real, avg(r.board_v)::real,
    avg(r.solar_v)::real, avg(r.solar_ma)::real, avg(r.load_v)::real, avg(r.load_ma)::real,
    avg(r.last_rssi_dbm)::real,
    avg(r.soil_salinity)::real, avg(r.soil_tds)::real,
    avg(nullif(r.last_online_ms, 0))::real
  from public.readings r
  where r.node_id = p_node and r.ts >= p_from and r.ts <= p_to
  group by 1
  order by 1
$$;

-- What was missed or failed in a period.
create or replace function public.node_health(p_node text, p_from timestamptz, p_to timestamptz)
returns json language sql stable security invoker set search_path = '' as $$
  with r as (
    select * from public.readings
    where node_id = p_node and ts >= p_from and ts <= p_to
  ),
  gaps as (  -- record numbers skipped between two neighbours
    select greatest(seq - lag(seq) over (order by ts, seq) - 1, 0) as missed from r
  )
  select json_build_object(
    'records', count(*),
    'first_ts', min(ts),
    'last_ts', max(ts),
    'missed', (select coalesce(sum(missed), 0) from gaps),
    -- by wake: every live-mode record repeats the reason its wake started with
    'crashes', count(distinct boot) filter (where reset_reason in (4, 5, 6, 7)),
    'brownouts', count(distinct boot) filter (where reset_reason = 9),
    'safe_mode', count(*) filter (where safe_mode),
    'no_air', count(*) filter (where air_c is null),
    'no_lux', count(*) filter (where lux is null),
    'no_box', count(*) filter (where box_c is null),
    'no_soil', count(*) filter (where soil_ph is null),
    'no_solar', count(*) filter (where solar_v is null),
    'no_load', count(*) filter (where load_v is null),
    'no_pack', count(*) filter (where pack_v is null),
    'sd_bad', count(*) filter (where sd_ok is false),
    'rtc_bad', count(*) filter (where rtc_ok is false),
    'last_crash_stage', (select crash_stage from r where crash_stage is not null order by ts desc, id desc limit 1))
  from r
$$;

revoke all on function public.readings_series(text, timestamptz, timestamptz, integer),
  public.node_health(text, timestamptz, timestamptz) from public, anon;
grant execute on function public.readings_series(text, timestamptz, timestamptz, integer),
  public.node_health(text, timestamptz, timestamptz) to authenticated;

-- ------------------------------------------------------------------ photos

insert into storage.buckets (id, name, public, file_size_limit, allowed_mime_types)
values ('photos', 'photos', false, 5242880, array['image/jpeg'])
on conflict (id) do update
  set public = excluded.public, file_size_limit = excluded.file_size_limit,
      allowed_mime_types = excluded.allowed_mime_types;

-- A node may only add files under photos/<its id>/ and cannot read or replace any.
drop policy if exists "node adds its photos" on storage.objects;
create policy "node adds its photos" on storage.objects
  for insert to anon
  with check (bucket_id = 'photos' and private.device_owns((storage.foldername(name))[1]));

drop policy if exists "members read photos" on storage.objects;
create policy "members read photos" on storage.objects
  for select to authenticated
  using (bucket_id = 'photos' and (select private.my_role()) is not null);

commit;

notify pgrst, 'reload schema';
