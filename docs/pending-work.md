# Pending work

Written 6 December 2026 from a read of the code in `firmware/`, `backend/` and `web/`.
Deadline **10 December**, installation 2-3 days later. Priorities are proposals for
the owner to change. "Untested" means not seen working on the real hardware.

## 1. Where things stand

| Area | Built | Seen working on hardware or the live server |
|---|---|---|
| Sensors | BME280, AHT20, VEML7700, 2 x INA219, both MAX17048, SD3031 clock, RS485 soil | All but the clock and soil-on-manager-power. SD3031 answers (6 Dec) but its time was never set. A DS3231 on IO19/20 was set from 4G and read back (18 Dec); keeping time without power untested |
| Local storage | Daily CSV, JSON upload queue (max 1000), photos | Queue and CSV: yes. Photos on SD: not in the full cycle |
| Wake cycle | Crash guard, safe mode, 12-minute hang restart, saver and critical power modes, interval from server | One full cycle with upload (6 Dec). **Unattended sleep cycles: untested** |
| Upload | 4G (PPP, HTTPS), retry, delete from queue only after "ok"; **WiFi only when set up, else 4G (0.3.1, WiFi untested)** | 4G: 7 queued records and live mode (6 Dec). WiFi: untested |
| Live mode | Server asks, node sends every 10 s | Over 4G: yes. Over WiFi (soil refreshed every record): untested |
| Position | GNSS, cell-tower lookup, position typed in by an admin | GNSS indoors: no fix. Cell lookup: modem error 10. Typed position: works (made-up data) |
| Camera | Daily photo, upload, bench photo | Still photo and live view over WiFi (earlier). **Daily photo and its upload: untested** |
| Bench tools | Serial bench menu, WiFi dashboard, `rtc_check` sketch | Yes |
| Server | Tables, per-node device key, roles, row rules, photo bucket, charts query, health query, live mode, typed position, duplicate guard | Tested with `backend/test.sh` and real uploads |
| Web dashboard | Sign-in, needs-attention list, latest, live mode, 14 charts, table, CSV, health, photos, settings, position box, self-refresh | Made-up data only. **Not tried with the real sign-in and node data. Not deployed** |

**Nothing since the first commit (3363e77) is committed.** Commit and push soon.

## 2. Must be done by 10 December

### Firmware
| # | Work | Why |
|---|---|---|
| F0 | **Find the cause of the restarts.** In the 6 Dec soak on 4G (firmware 0.2.0), live mode ran from 03:48 to 04:05 IST with a new boot about every 5 minutes, each with reset reason 4 (crash), then nothing arrived for the next 9 hours. 0.3.1 records the step the node was in (`crash_stage`), shown under System health, so the next crash should name itself (untested; 0.3.0 did not record it) | A crash at each live round, or a stop with no restart, would also hit the field |
| F1 | Soak test: sleep and wake on manager power for hours, then overnight. Count missed cycles, watch pack voltage | Core requirement; untested |
| F2 | Daily photo at the set time: take, save, upload, see it on the dashboard | Core requirement; untested |
| F3 | Set the clock (`m` or first upload), power off for a minute, check the time survives | Timestamps; battery in the clock module |
| F4 | Soil sensor and 5 V supply reading on manager power (not USB) | Soil needs the 12 V boost fed from the 5 V rail |
| F5 | Check WiFi upload (0.3.1); re-check 4G after the 0.3.0 rework | New code |
| F6 | Measure sleep current and awake current; write the power budget (10 W panel, Indore sun hours, 3 cells) | Decides if the node survives a cloudy week |
| F7 | Check low-battery behaviour: saver 3.60 V and critical 3.40 V are guesses. Tune from real discharge data | Protects the cells |
| F8 | Decide what happens when the queue is full (1000 records, about 7 days at 10 min). Now the newest record is not queued; the CSV keeps it | Long outages |
| F9 | Field build: `DASHBOARD_AT_POWER_ON = false`, `WIFI_SSID` empty, APN `jionet`, node name, check `secrets.h` | Avoids the bench dashboard and test WiFi in the field |
| F10 | Decide GNSS and cell lookup: GNSS never fixed indoors, cell lookup fails (error 10), and both cost power. With the position typed in on the dashboard, both could be switched off | Power, simplicity |

### Backend
| # | Work | Why |
|---|---|---|
| B1 | **Alerts that work with the page closed:** a scheduled check on the server (low battery, nothing received, sensor failing, box hot or damp) and an email through Resend to the owner | Required; today the list shows only while the page is open |
| B2 | Remote commands: a small table the node reads from the upload reply and acknowledges (reboot, send the SD backlog again, set the clock now, stay awake for a while) | Required in the design; none built |
| B3 | Turn off public sign-ups in Supabase (owner action), check that only listed members see data | Security |
| B4 | Clear the test data before installation; add the node's real name and position | Clean start |

### Web dashboard
| # | Work | Why |
|---|---|---|
| W1 | Deploy to Cloudflare Pages and sign in on a phone | Not online yet |
| W2 | Try it with the real admin sign-in and real data; then with a viewer account | Only made-up data so far |
| W3 | Alert limits and email address editable by an admin; show the alert history | Goes with B1 |
| W4 | Buttons for the remote commands, with "waiting" and "done" state | Goes with B2 |

## 3. Should be done if time allows

| Area | Work |
|---|---|
| Firmware | More remote settings: sensor on/off, alert and battery levels, live-mode length |
| Firmware | Time from the server's reply if internet time is blocked on a network |
| Firmware | SD housekeeping: delete old CSV and sent photos when the card is nearly full |
| Firmware | Retry a failed photo upload in smaller pieces |
| Backend | Delete or summarise old records (free plan: 500 MB database, 1 GB files) |
| Backend | Weekly export of the data to a file (the free plan has no point-in-time restore) |
| Backend | Page to add viewers without SQL |
| Web | Web push and an installable phone app (PWA) |
| Web | Photo viewer: full size, by day, simple timelapse |
| Web | Custom date range, limit lines on the charts, uptime and energy summaries |

## 4. Later or deferred (first to drop if the schedule slips)
- Firmware update over 4G with rollback.
- Live camera view.
- Native mobile app.
- Waking a sleeping node on request (not possible on this board: the modem's ring line
  is on a pin that cannot wake the ESP32-S3; a request is picked up at the next wake).

## 5. Installation checklist (owner and builder)
- Cells: fuse or protection decided. **There is no fuse yet.**
- Enclosure assembled, glands sealed, desiccant, camera window sealed.
- Jio SIM has data and will not expire soon; antennas fitted (MAIN for 4G).
- Position typed in on the dashboard; clock set; photo test done.
- Soil sensor and BME280 and VEML7700 cables under 1 m for the I2C ones.
- Overnight soak with the final settings and no USB.

## 6. Proposed order
| Day | Work |
|---|---|
| Sun 6 (now) | WiFi soak running; set the clock; commit; deploy the dashboard (W1) |
| Mon 7 | Alerts and email (B1, W3); photo test (F2); remote commands (B2, W4) |
| Tue 8 | Power budget and sleep current (F6, F7); 4G-only run with the final settings |
| Wed 9 | Enclosure assembly; overnight soak in the final state (F1, F9, B4) |
| Thu 10 | Fixes, handover notes, field checklist |
