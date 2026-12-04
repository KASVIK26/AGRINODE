# Plan

Complete and working by **10 December 2026**. Installation 2-3 days later.

| Date | Goal | Done when |
|---|---|---|
| Fri 4 | Repository, pin map, decisions | Done |
| Sat 5 | 4G data over Jio; solar manager sleep test | Test record sent with WiFi off; 5 V behaviour known |
| Sun 6 | Sensors on new pins; log to SD; backend tables | One full record on SD and in Supabase |
| Mon 7 | Upload queue, camera upload, dashboard basics | Data and photo arrive after a forced outage |
| Tue 8 | Sleep schedule, remote settings, alerts | Runs unattended cycles; currents measured |
| Wed 9 | Enclosure assembly, overnight soak | No missed cycles overnight |
| Thu 10 | Fixes, handover | Complete unit |
| 12-13 | Install at ICAR | Data received from the field |

Live view, remote firmware update and a native app are the first things to defer
if the schedule slips (*proposed*).

## Risks, highest first
1. 4G data never tested on the board.
2. Solar manager may switch off 5 V while the node sleeps.
3. Large software scope (firmware, backend, dashboard, alerts, app) in six days.
4. New RS485 pins untested.
5. Sleep current and power budget unknown.
6. N/P/K registers may not be real measurements.
7. Soil sensor settling time after power-up unmeasured.
8. Heat and water ingress in the enclosure.

## Firmware cycle (draft)
Wake -> read battery -> power sensors -> read sensors -> GPS (occasionally) ->
photo (on schedule) -> write to SD -> modem on -> upload queue -> fetch commands ->
modem off -> sensors off -> camera standby -> deep sleep.
