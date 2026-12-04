# Requirements (from the owner, 4 December 2026)

## Purpose
Remote field node for ICAR, Indore, mounted on a GI pipe with a custom solar mount.
Intended as a high-quality, innovative, feature-full project.

## Must do (stated as most important)
- Send data over 4G LTE (Jio SIM, in hand)
- GPS position
- Camera
- Save locally on the microSD card, also as backup when the network is down
- Full remote control dashboard, free hosting for now

## Sensing
- One 7-in-1 RS485 soil sensor (moisture, temperature, EC, pH, N, P, K)
- BME280 (outside air) and VEML7700 (light)
- AHT20 inside the enclosure
- Solar output, battery percentage, voltage and current, all readable remotely
  (2 x INA219, 1 x MAX17048 breakout, plus the board's own MAX17048)

## Camera
- Must: one high-quality timelapse photo per day, time changeable remotely
- Optional extra: live view on request from the dashboard

## Operation
- Fully automatic: each wake reads every sensor, logs it and sends it over 4G
- System analytics: show anything missed or failed
- Not continuous: scheduled wake, ultra-low power in between
- Remotely changeable settings, over 4G, for anything that may need tuning
- Wake for live data on request, with all scenarios considered
- Robust, descriptive firmware
- RTC: DFRobot SD3031
- Power: 10 W solar panel, Solar Power Manager (D), 4 x 18650, with one cell in the
  board's own holder (layout to be recommended)

## Enclosures
- One larger main enclosure
- A separate one for the VEML7700 lux sensor
