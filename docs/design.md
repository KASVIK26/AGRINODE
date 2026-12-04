# Design

Status: decisions confirmed by the owner on 4 December 2026 unless marked
*proposed*. Nothing here is tested.

## Server and apps
- Supabase free plan: database, file storage, server functions, logins.
- Web dashboard on Cloudflare Pages. Domain may be bought later.
- Free limits, from third-party summaries (confirm on supabase.com/pricing):
  500 MB database, 1 GB files, 5 GB egress a month, 500,000 function calls,
  project pauses after about a week without activity.
- Mobile app planned. *Proposed:* installable web app with push first.
- Device uses the modem as a PPP link and talks HTTPS. Jio APN: `jionet`.

## Roles
- Admin: settings, commands, firmware updates
- Viewer: analytics, live graphs, images

## Alerts
Low battery, missed data, any sensor failure, hot or damp box.
Channels: web push, in-app notifications, email through Resend.
Without a verified domain, Resend delivers only to the account owner's address.

## Schedule (all remotely changeable)
- Wake, read all sensors, upload: every **10 minutes** (allowed 5-60)
- Low battery stretches the interval automatically
- Timelapse photo: daily 11:00 IST
- Live view: frames at about 1 per second, time-limited, starts at next wake

Owner asked for 5, 10 or 15 minutes and left the choice open. 10 was chosen.

## Waking on demand
A sleeping node with the modem off cannot be reached. No modem-to-ESP32 wake line
was found in the schematic text. A request is picked up at the next wake.

## Remote settings
Intervals, photo time and quality, live view duration, sensor enable, calibration
offsets, alert limits, low-battery levels, maintenance (stay awake) window,
reboot, re-send data from SD, time sync, firmware update.

Safety: settings are versioned and acknowledged; bad values fall back to defaults;
firmware update keeps the old version and rolls back if the new one cannot report.

## Health analytics
Record sequence number (server detects gaps), wake and reset reason, boot count,
missed cycles, per-sensor error counts, signal strength, upload time and failures,
offline queue length, SD status, battery and solar readings, box temperature and
humidity, firmware and settings version.

## Robustness
Watchdog, time limit on every step, retries with back-off, SD write before upload,
delete from queue only after server confirms, low-battery modes (normal, saver,
critical).

## Power layout
See hardware.md. One cell in the board holder, three on the solar manager.
- INA219 0x40: solar panel into the solar manager
- INA219 0x41: solar manager 5 V output to the node
- External MAX17048: the three-cell pack. On-board MAX17048: the board's cell
- INA219 values are snapshots taken while awake, not daily energy totals

## Soil data
Owner's decision: the sensor's readings are the source of truth; no lab
validation. Show them as sensor-reported values. Open concern: the prototype notes
that the N/P/K registers may not be real measurements (see hardware.md).

## Camera mounting (*proposed*)
Clear flat window sealed over the hole with neutral-cure silicone. No epoxy or
sealant on the lens. Camera tilted down at the crop, facing north to avoid sun
glare. Pole height 5 feet.
