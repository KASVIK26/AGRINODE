// Where the sun and moon are, worked out in the browser (no service needed).
// Low-precision formulas after Meeus / SunCalc: good to a fraction of a degree,
// which is far more than a background picture needs.
"use strict";

const Astro = (() => {
  const RAD = Math.PI / 180;
  const OBLIQUITY = 23.4397 * RAD;
  const days = (date) => date.valueOf() / 86400000 - 10957.5;  // since 1 January 2000, 12:00 UTC

  const rightAscension = (l, b) => Math.atan2(Math.sin(l) * Math.cos(OBLIQUITY) - Math.tan(b) * Math.sin(OBLIQUITY), Math.cos(l));
  const declination = (l, b) => Math.asin(Math.sin(b) * Math.cos(OBLIQUITY) + Math.cos(b) * Math.sin(OBLIQUITY) * Math.sin(l));

  function sunLongitude(d) {
    const m = (357.5291 + 0.98560028 * d) * RAD;
    const centre = (1.9148 * Math.sin(m) + 0.02 * Math.sin(2 * m) + 0.0003 * Math.sin(3 * m)) * RAD;
    return m + centre + 102.9372 * RAD + Math.PI;
  }

  function moonCoords(d) {
    const l = (218.316 + 13.176396 * d) * RAD;
    const m = (134.963 + 13.064993 * d) * RAD;
    const f = (93.272 + 13.229350 * d) * RAD;
    return { l: l + 6.289 * RAD * Math.sin(m), b: 5.128 * RAD * Math.sin(f) };
  }

  // elevation above the horizon and compass bearing (0 north, 90 east), degrees
  function horizontal(d, lat, lon, l, b) {
    const phi = lat * RAD;
    const dec = declination(l, b);
    const hourAngle = (280.16 + 360.9856235 * d) * RAD + lon * RAD - rightAscension(l, b);
    const el = Math.asin(Math.sin(phi) * Math.sin(dec) + Math.cos(phi) * Math.cos(dec) * Math.cos(hourAngle));
    const fromSouth = Math.atan2(Math.sin(hourAngle), Math.cos(hourAngle) * Math.sin(phi) - Math.tan(dec) * Math.cos(phi));
    return { el: el / RAD, az: (fromSouth / RAD + 540) % 360 };
  }

  function sun(date, lat, lon) {
    const d = days(date);
    return horizontal(d, lat, lon, sunLongitude(d), 0);
  }

  // phase: 0 new, 0.25 first quarter, 0.5 full, 0.75 last quarter
  function moon(date, lat, lon) {
    const d = days(date);
    const { l, b } = moonCoords(d);
    const turn = 2 * Math.PI;
    return { ...horizontal(d, lat, lon, l, b), phase: (((l - sunLongitude(d)) % turn) + turn) % turn / turn };
  }

  // sunrise, sunset and solar noon of the (local) day that `date` is in
  function day(date, lat, lon) {
    const start = new Date(date);
    start.setHours(0, 0, 0, 0);
    const HORIZON = -0.833;
    let rise = null, set = null, noon = null, best = -91, previous = sun(start, lat, lon).el;
    for (let minute = 2; minute <= 1440; minute += 2) {
      const at = new Date(start.valueOf() + minute * 60000);
      const el = sun(at, lat, lon).el;
      if (previous < HORIZON && el >= HORIZON) rise = at;
      if (previous >= HORIZON && el < HORIZON) set = at;
      if (el > best) { best = el; noon = at; }
      previous = el;
    }
    return { rise, set, noon, noonElevation: best };
  }

  return { sun, moon, day };
})();
