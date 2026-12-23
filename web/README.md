# Web dashboard

Plain HTML, CSS and JavaScript, with no build step. Redesigned on 8 December 2026 and
tested that day on a PC browser, wide and phone-sized, with a stand-in server and
made-up data. **This version has not been tried signed in to the real project or on a
real phone.**

## Pages
| Page | What it shows |
|---|---|
| Today | Air temperature, forecast, the sun's path, needs attention, eight reading cards with 24 h lines, 7 days of forecast, water outlook, latest photo, live mode |
| 3D field | The node on its pole in a cut-away field. Tap a part for its readings and charts; "See inside the box" makes the enclosure clear |
| Trends | Charts with time controls, data table, CSV download |
| Photos | Daily photos; tap one to enlarge |
| System | Every field of the latest reading, node status, location, health |
| Settings | Node settings (admins) |

Admins can change settings and switch on live mode (a reading every 10 s); viewers can
only look.

## The sky behind the page
The background is drawn from the sun's real position at the node (calculated in the
browser), so it moves from dawn through day and dusk to night with the moon and its
phase. Clouds, rain, lightning and fog come from the current weather; the season and
the crop in the field follow the month (a typical Malwa calendar, not what is really
sown there).

The weather button at the top opens a preview: pick any hour, month and weather. It
changes only the background and lighting, never the readings. Motion can be switched
off there, and is off when the system asks for reduced motion.

The place used is the position typed under Settings, else what the node reported, else
Indore.

## Choosing the time window
On Trends: preset buttons (15 minutes to 30 days), Earlier and Later, Zoom in and out,
From and To, or a drag across any chart. "Zoom to the data" appears when readings fill
only a small part of the window. The window also applies to system health, the table
and the CSV. Each chart shows its lowest, average and highest point and can be
enlarged; charts can be filtered to Soil, Weather, Power, or Box and link. Night hours
are shaded in windows up to 8 days.

Dew point, vapour pressure deficit and watts are calculated in the browser from the
measured values. The salinity, TDS and "time to get online" charts need the
`backend/schema.sql` of 8 December (applied to the project that day); with an older
database they are hidden.

The page refreshes itself every 20 s (10 s in live mode), and at once when you come
back to the tab.

The "needs attention" list works only while the page is open. **Push and email alerts
are not built.** Its limits are proposed values at the top of `app.js`.

## Outside services
| Service | Used for | Notes |
|---|---|---|
| [Open-Meteo](https://open-meteo.com/en/terms) | Weather and 7-day forecast | No key. Free for non-commercial use, under 10,000 calls a day, credit required (shown on Today). The node's position, rounded to about 1 km, is sent to it |
| cdnjs, jsDelivr | three.js r128 for the 3D view | Loaded when the 3D view is opened, checked against a fixed hash |
| Google Fonts | The Outfit typeface | A system font is used if it does not load |

The forecast is a regional model, not a measurement at the field, and is labelled as
a forecast wherever it appears. The water outlook is the forecast's reference
evaporation minus its rain, not this crop's measured water use.

## Files
`app.js` data, charts page, settings; `views.js` pages; `scene3d.js` 3D node (sizes
from [docs/mount.md](../docs/mount.md)); `sky.js` background; `sun.js` sun and moon;
`weather.js` forecast; `chart.js` line charts; `api.js` Supabase calls.

## Run it on this PC
```bash
bash backend/web-config.sh
python -m http.server 8000 --bind 127.0.0.1 --directory web
```
Then open <http://localhost:8000> and sign in with a Supabase user who is listed in
`members` (see [backend/README.md](../backend/README.md)).

## Online
Deployed on 9 December 2026 to <https://agrinode.pages.dev> (Cloudflare Pages, direct
upload; pushing to GitHub does not update it). To publish changes:
```bash
npx wrangler login
npx wrangler pages deploy web --project-name agrinode --branch main
```
The upload must include `config.js`. The publishable key in it is meant for browsers;
on its own it reads nothing. `_headers` applies the security headers there.
