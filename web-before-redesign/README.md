# Web dashboard

Plain HTML, CSS and JavaScript: no build step and no libraries. Tested on
6 December 2026 with a stand-in server and made-up data; the time controls and added
fields of 8 December were tested the same way. **That 8 December version has not been
tried signed in to the real project.**

## What it shows
Needs-attention list, latest reading, node status, location, trend charts, data
table and CSV download, system health, photos, node settings. Admins can change
settings and switch on live mode (a reading every 10 s); viewers can only look.

## Choosing the time window
Preset buttons (15 minutes to 30 days), Earlier and Later, Zoom in and out, From and
To, or a drag across any chart. "Zoom to the data" appears when readings fill only a
small part of the window. The window also applies to system health, the table and the
CSV. Each chart shows its lowest, average and highest point and can be enlarged; the
charts can be filtered to Soil, Weather, Power, or Box and link.

Dew point, vapour pressure deficit and watts are calculated in the browser from the
measured values. The salinity, TDS and "time to get online" charts need the
`backend/schema.sql` of 8 December (applied to the project that day); with an older
database they are hidden.

The page refreshes itself every 20 s (10 s in live mode), and at once when you
come back to the tab. The header shows when it last updated.

An admin can type the installed latitude and longitude under Node settings. That
position is then shown instead of what the node reports (GPS or mobile towers).

The "needs attention" list works only while the page is open. **Push and email
alerts are not built.** Its limits are proposed values at the top of `app.js`.

## Run it on this PC
```bash
bash backend/web-config.sh
python -m http.server 8000 --bind 127.0.0.1 --directory web
```
Then open <http://localhost:8000> and sign in with a Supabase user who is listed in
`members` (see [backend/README.md](../backend/README.md)).

## Put it online (Cloudflare Pages)
Create a Pages project by direct upload and upload this `web` folder, including
`config.js`. The publishable key in it is meant for browsers; on its own it reads
nothing. `_headers` applies the security headers there. Not yet deployed.
