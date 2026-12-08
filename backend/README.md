# Backend

Supabase: tables, photo storage and access rules. Applied to the project and tested
from the PC on 6 December 2026. **No upload from the node itself has been tested.**
The web dashboard is in [web/](../web/README.md).

## Files
| File | What it does |
|---|---|
| `.env` | project URL, publishable key, connection string. Git ignores it; see `.env.example` |
| `schema.sql` | everything in the database; safe to run again |
| `db.sh` | `psql` using `.env`, without showing the password |
| `add-node.sh` | registers a node and writes `firmware/agrinode/secrets.h` |
| `test.sh` | checks uploads and access rules against the live project |
| `web-config.sh` | writes `web/config.js` (URL and publishable key) |

```bash
bash backend/db.sh -f backend/schema.sql
bash backend/add-node.sh agrinode-01
bash backend/test.sh
```

Needs `psql`, `curl` and `openssl` (Git Bash has the last two). The direct
connection string works only on a network with IPv6.

## What the node calls
Both send the headers `apikey` (publishable key) and `x-device-key` (the node's own
key; the database keeps only its hash).

- `POST /rest/v1/rpc/ingest`: one JSON record as the body. 200 returns the node's
  settings; 401 wrong key (record stays queued); 400 or 422 bad record (dropped
  from the queue, still in the SD card's CSV). A repeated record is stored once.
  The reply also carries `live_s`: 10 while `nodes.live_until` is in the future,
  otherwise 0.
- `POST /storage/v1/object/photos/<node>/<file>.jpg`: private bucket, 5 MB limit.
  A repeat answers "Duplicate", which the node counts as sent.

## Who can see the data
Only signed-in users listed in `members`, as `admin` or `viewer`. The publishable
key alone reads nothing.

To add a person: create the user in Supabase (Authentication, Users, Add user), then

```bash
bash backend/db.sh -c "insert into public.members (user_id, role) select id, 'admin' from auth.users where email = 'PERSON@EXAMPLE.COM'"
```

Also turn off public sign-ups in the project's Authentication settings.

## Changing node settings
Update `interval_min`, `photo_hour`, `photo_minute`, `photo_quality` or
`soil_warmup_ms` in `nodes`. The version number goes up by itself and the node
applies the change after its next upload.

## Not built yet
Push and email alerts, remote commands, firmware update, deleting old photos.
Free plan limits (storage, pausing when idle) should be checked on supabase.com.
