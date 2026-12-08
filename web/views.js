// The views around the data: navigation, the Today page, the 3D field with its
// component panel, the sky preview and the photo viewer.
// Uses helpers from app.js (make, has, fmt, ago, when), which loads after this file
// and calls Views.render() whenever new data arrives.
"use strict";

const Views = (() => {
  const NAMES = ["today", "field", "trends", "photos", "system", "settings"];
  const NS = "http://www.w3.org/2000/svg";
  const el = (name, attrs, parent) => {
    const node = document.createElementNS(NS, name);
    for (const [k, v] of Object.entries(attrs)) node.setAttribute(k, v);
    if (parent) parent.appendChild(node);
    return node;
  };
  const byId = (id) => document.getElementById(id);
  const clamp = (v, lo = 0, hi = 1) => Math.max(lo, Math.min(hi, v));
  const clockTime = (date) => (date ? date.toLocaleTimeString([], { hour: "2-digit", minute: "2-digit" }) : "—");

  // what each part of the node reports. key: the value that shows it is reading
  const PARTS = {
    soil: { title: "Soil probe", part: "7-in-1 sensor on RS485, planned about 20 cm deep", key: "soil_ph", group: "soil",
      fields: [["soil_moisture_pct", "Moisture", "%", 1], ["soil_c", "Temperature", "°C", 1], ["soil_ph", "pH", "", 1], ["soil_ec", "EC", "µS/cm", 0],
        ["soil_n", "Nitrogen", "mg/kg", 0], ["soil_p", "Phosphorus", "mg/kg", 0], ["soil_k", "Potassium", "mg/kg", 0],
        ["soil_salinity", "Salinity", "", 0], ["soil_tds", "TDS", "", 0]],
      charts: [["soil_moisture_pct", "Moisture", "%", 1], ["soil_c", "Soil temperature", "°C", 1], ["soil_ec", "EC", "µS/cm", 0]],
      note: "As reported by the sensor, not laboratory validated. N, P and K may not be real measurements.",
      tag: (v) => `${fmt(v.soil_moisture_pct, 0)} % moist` },
    air: { title: "Weather shield", part: "BME280 outside air sensor", key: "air_c", group: "weather",
      fields: [["air_c", "Air", "°C", 1], ["air_rh", "Humidity", "%", 0], ["pressure_hpa", "Pressure", "hPa", 1],
        ["dew_c", "Dew point", "°C", 1], ["vpd_kpa", "VPD", "kPa", 2]],
      charts: [["air_c", "Air temperature", "°C", 1], ["air_rh", "Humidity", "%", 0], ["pressure_hpa", "Pressure", "hPa", 1]],
      note: "Dew point and vapour pressure deficit are calculated from temperature and humidity.",
      tag: (v) => `${fmt(v.air_c, 1)} °C` },
    light: { title: "Light sensor", part: "VEML7700, level above the pole", key: "lux", group: "weather",
      fields: [["lux", "Light", "lux", 0]], charts: [["lux", "Light", "lux", 0]], tag: (v) => `${fmt(v.lux, 0)} lux` },
    panel: { title: "Solar panel", part: "10 W, fixed at 35°, faces south", key: "solar_v", group: "power",
      fields: [["solar_w", "Power", "W", 2], ["solar_v", "Voltage", "V", 2], ["solar_ma", "Current", "mA", 0]],
      charts: [["solar_w", "Solar power", "W", 2], ["solar_ma", "Solar current", "mA", 0]],
      note: "Readings are snapshots taken while the node is awake, not daily energy.",
      tag: (v) => `${fmt(v.solar_w, 2)} W` },
    battery: { title: "Battery pack", part: "3 × 18650 cells, solar manager and fuel gauge", key: "pack_v", group: "power",
      fields: [["pack_pct", "Charge", "%", 0], ["pack_v", "Pack", "V", 2], ["board_v", "Board rail", "V", 2]],
      charts: [["pack_v", "Pack voltage", "V", 2], ["pack_pct", "Pack charge", "%", 0]],
      tag: (v) => `${fmt(v.pack_pct, 0)} %` },
    board: { title: "Controller and 4G", part: "ESP32-S3 with SIM7670G modem, SD card and clock", key: "seq", group: "box",
      fields: [["last_rssi_dbm", "Signal", "dBm", 0], ["load_w", "Power draw", "W", 2], ["load_ma", "Current", "mA", 0],
        ["online_s", "To get online", "s", 0], ["last_sent", "Records sent", "", 0], ["seq", "Record no.", "", 0]],
      charts: [["last_rssi_dbm", "Signal", "dBm", 0], ["load_ma", "Node draw", "mA", 0]],
      tag: (v) => (has(v.last_rssi_dbm) ? `${v.last_rssi_dbm} dBm` : `record ${v.seq ?? "—"}`) },
    box: { title: "Enclosure", part: "IP65 box with an AHT20 inside", key: "box_c", group: "box",
      fields: [["box_c", "Temperature", "°C", 1], ["box_rh", "Humidity", "%", 0]],
      charts: [["box_c", "Box temperature", "°C", 1], ["box_rh", "Box humidity", "%", 0]],
      tag: (v) => `${fmt(v.box_c, 1)} °C inside` },
    camera: { title: "Camera", part: "OV5640, one photo a day through a window facing north", photo: true,
      fields: [], charts: [], tag: () => "daily photo" },
  };

  let data = null;       // from app.js: {node, latest, day, dayRange, weather, photos, heard}
  let view = "today";
  let part = "soil";
  let spin = false;
  let chosen = false;    // has a part been picked: until then the camera shows the whole node
  let loading3d = false;
  let failed3d = "";
  const listeners = [];

  // -------------------------------------------------------------- navigation

  function show(name) {
    view = NAMES.includes(name) ? name : "today";
    for (const n of NAMES) byId(`view-${n}`).hidden = n !== view;
    for (const link of document.querySelectorAll(".dock a")) {
      if (link.hash === `#${view}`) link.setAttribute("aria-current", "page");
      else link.removeAttribute("aria-current");
    }
    document.documentElement.dataset.view = view;
    if (view === "field") openField();
    else Field3D.setActive(false);
    for (const listener of listeners) listener(view);
    render();
  }

  function go(name) {
    if (location.hash === `#${name}`) show(name);
    else location.hash = name;
    scrollTo({ top: 0 });
  }

  // ------------------------------------------------------------------ today

  function greeting(date) {
    const hour = date.getHours();
    return hour < 5 ? "Good night" : hour < 12 ? "Good morning" : hour < 17 ? "Good afternoon" : hour < 21 ? "Good evening" : "Good night";
  }

  function pressureTrend() {
    const rows = data.day.filter((r) => has(r.pressure_hpa));
    if (rows.length < 2) return null;
    const newest = rows[rows.length - 1];
    const before = [...rows].reverse().find((r) => newest.ms - r.ms >= 2.5 * 3600e3);
    if (!before || newest.ms - before.ms > 6 * 3600e3) return null;
    const change = newest.pressure_hpa - before.pressure_hpa;
    return change > 1 ? "Pressure rising" : change < -1 ? "Pressure falling" : "Pressure steady";
  }

  function chip(text, title) {
    const c = make("span", "chip", text);
    if (title) c.title = title;
    return c;
  }

  function renderHero() {
    const sky = Sky.now();
    const latest = data.latest;
    const wx = data.weather && data.weather.current;
    byId("greeting").textContent = `${greeting(new Date())} · ${new Date().toLocaleDateString([], { weekday: "long", day: "numeric", month: "long" })}`;
    const measured = latest && has(latest.air_c);
    const value = measured ? latest.air_c : wx ? wx.temperature_2m : null;
    byId("heroTemp").textContent = has(value) ? `${Number(value).toFixed(1)}°` : "—";
    byId("heroCaption").textContent = measured
      ? `Air at the field, measured by the node ${ago(latest.ts)}${data.heard ? "" : " (old: the node is silent)"}`
      : wx ? "Regional forecast, not measured by the node" : "No air reading yet";
    const condition = byId("heroCondition");
    condition.replaceChildren();
    if (wx) {
      const what = Weather.describe(wx.weather_code);
      // the forecast is real, so its day or night icon ignores a sky preview
      condition.append(Weather.icon(what.kind, Astro.sun(new Date(), sky.lat, sky.lon).el < 0),
        make("span", "", `${what.text} · ${Math.round(wx.temperature_2m)}° forecast, feels ${Math.round(wx.apparent_temperature)}°`));
    } else {
      condition.appendChild(make("span", "dim", data.weatherError || "Fetching the weather…"));
    }
    const chips = byId("heroChips");
    chips.replaceChildren();
    chips.appendChild(chip(sky.seasonName));
    if (measured) chips.appendChild(chip(`Humidity ${fmt(latest.air_rh, 0)} %`, "Measured by the node"));
    if (latest && has(latest.soil_moisture_pct)) chips.appendChild(chip(`Soil moisture ${fmt(latest.soil_moisture_pct, 0)} %`, "Sensor-reported"));
    const trend = pressureTrend();
    if (trend) chips.appendChild(chip(trend, "From the node's own readings over about three hours"));
    if (wx) chips.appendChild(chip(`Wind ${Math.round(wx.wind_speed_10m)} km/h`, "Regional forecast"));
  }

  // the sun's height through the whole day, with where it is now
  function renderSunArc() {
    const sky = Sky.now();
    const events = Astro.day(sky.date, sky.lat, sky.lon);
    const W = 340, H = 150, horizon = 96;
    const midnight = new Date(sky.date);
    midnight.setHours(0, 0, 0, 0);
    const x = (ms) => 8 + (ms - midnight.valueOf()) / 86400000 * (W - 16);
    const y = (elevation) => horizon - elevation * (elevation > 0 ? 82 / 90 : 44 / 90);
    const points = [];
    for (let m = 0; m <= 1440; m += 20) {
      const at = new Date(midnight.valueOf() + m * 60000);
      points.push(`${x(at.valueOf()).toFixed(1)},${y(Astro.sun(at, sky.lat, sky.lon).el).toFixed(1)}`);
    }
    const svg = el("svg", { viewBox: `0 0 ${W} ${H}`, class: "arc", role: "img", "aria-label": "Height of the sun through the day" });
    const clip = el("clipPath", { id: "aboveHorizon" }, el("defs", {}, svg));
    el("rect", { x: 0, y: 0, width: W, height: horizon }, clip);
    const curve = `M${points.join("L")}`;
    el("path", { class: "arc-day", d: `${curve}L${x(midnight.valueOf() + 86400000)},${horizon}L${x(midnight.valueOf())},${horizon}Z`, "clip-path": "url(#aboveHorizon)" }, svg);
    el("path", { class: "arc-path", d: curve }, svg);
    el("line", { class: "arc-horizon", x1: 0, x2: W, y1: horizon, y2: horizon }, svg);
    for (const [at, anchor] of [[events.rise, "middle"], [events.set, "middle"]]) {
      if (!at) continue;
      el("circle", { class: "arc-event", cx: x(at.valueOf()), cy: horizon, r: 3 }, svg);
      el("text", { x: x(at.valueOf()), y: horizon + 16, "text-anchor": anchor }, svg).textContent = clockTime(at);
    }
    const here = [x(sky.date.valueOf()), y(sky.sun.el)];
    const up = sky.sun.el > -0.833;
    el("circle", { class: up ? "arc-sun-glow" : "arc-moon-glow", cx: here[0], cy: here[1], r: 13 }, svg);
    el("circle", { class: up ? "arc-sun" : "arc-moon", cx: here[0], cy: here[1], r: 7 }, svg);
    byId("sunArc").replaceChildren(svg);
    const light = events.rise && events.set ? (events.set - events.rise) / 60000 : null;
    byId("sunText").textContent = `Sun ${Math.abs(Math.round(sky.sun.el))}° ${sky.sun.el >= 0 ? "above" : "below"} the horizon. `
      + (light ? `${Math.floor(light / 60)} h ${Math.round(light % 60)} min of daylight, highest ${Math.round(events.noonElevation)}° at ${clockTime(events.noon)}.` : "");
  }

  // ---- the little instrument drawings on the vital cards

  const gauge = () => el("svg", { viewBox: "0 0 100 100", class: "gauge", "aria-hidden": "true" });

  function ring(share, cls) {
    const svg = gauge();
    const arc = (to, name) => {
      const a = (t) => (135 + t * 270) * Math.PI / 180;
      const at = (t) => `${50 + 38 * Math.cos(a(t))},${50 + 38 * Math.sin(a(t))}`;
      el("path", { class: name, d: `M${at(0)}A38 38 0 ${to * 270 > 180 ? 1 : 0} 1 ${at(to)}` }, svg);
    };
    arc(1, "track");
    if (share > 0.005) arc(clamp(share), `fill ${cls}`);
    return svg;
  }

  function droplet(share) {
    const svg = gauge();
    const shape = "M50 6C50 6 18 46 18 66a32 30 0 0 0 64 0C82 46 50 6 50 6z";
    el("path", { d: shape }, el("clipPath", { id: "dropShape" }, el("defs", {}, svg)));
    el("path", { class: "vessel", d: shape }, svg);
    const level = 96 - clamp(share) * 90;
    const water = el("g", { "clip-path": "url(#dropShape)" }, svg);
    el("path", { class: "water", d: `M0 ${level}q12.5 -6 25 0t25 0t25 0t25 0t25 0V100H0Z` }, water);
    el("path", { class: "outline", d: shape }, svg);
    return svg;
  }

  function thermometer(share) {
    const svg = gauge();
    el("rect", { class: "vessel", x: 41, y: 8, width: 18, height: 66, rx: 9 }, svg);
    el("circle", { class: "vessel", cx: 50, cy: 80, r: 16 }, svg);
    const top = 68 - clamp(share) * 56;
    el("rect", { class: "mercury", x: 46, y: top, width: 8, height: 80 - top, rx: 4 }, svg);
    el("circle", { class: "mercury", cx: 50, cy: 80, r: 11 }, svg);
    return svg;
  }

  function battery(share) {
    const svg = gauge();
    el("rect", { class: "vessel outline", x: 24, y: 16, width: 52, height: 78, rx: 10 }, svg);
    el("rect", { class: "vessel", x: 40, y: 7, width: 20, height: 9, rx: 3 }, svg);
    const h = clamp(share) * 68;
    el("rect", { class: share > 0.5 ? "cell-ok" : share > 0.2 ? "cell-mid" : "cell-low", x: 29, y: 89 - h, width: 42, height: h, rx: 6 }, svg);
    return svg;
  }

  // pH 3 to 10, acid to alkaline
  function phScale(value) {
    const svg = el("svg", { viewBox: "0 0 100 100", class: "gauge", "aria-hidden": "true" });
    const gradient = el("linearGradient", { id: "phColours" }, el("defs", {}, svg));
    [["0", "#d9534f"], ["0.28", "#e8a13a"], ["0.55", "#4caf6a"], ["0.78", "#3a8fc7"], ["1", "#6a5fb8"]]
      .forEach(([offset, colour]) => el("stop", { offset, "stop-color": colour }, gradient));
    el("rect", { x: 4, y: 46, width: 92, height: 14, rx: 7, fill: "url(#phColours)" }, svg);
    if (has(value)) {
      const at = 4 + clamp((value - 3) / 7) * 92;
      el("path", { class: "pointer", d: `M${at} 44l-7 -12h14z` }, svg);
    }
    for (const [text, at, anchor] of [["acid", 4, "start"], ["7", 4 + 4 / 7 * 92, "middle"], ["alkaline", 96, "end"]]) {
      el("text", { x: at, y: 76, "text-anchor": anchor }, svg).textContent = text;
    }
    return svg;
  }

  function nutrients(values) {
    const svg = gauge();
    const top = Math.max(1, ...values.filter(has)) * 1.1;
    ["N", "P", "K"].forEach((letter, i) => {
      const h = has(values[i]) ? values[i] / top * 68 : 0;
      el("rect", { class: "track-bar", x: 14 + i * 28, y: 12, width: 18, height: 68, rx: 6 }, svg);
      el("rect", { class: `bar s${i + 1}`, x: 14 + i * 28, y: 80 - h, width: 18, height: h, rx: 6 }, svg);
      el("text", { x: 23 + i * 28, y: 95, "text-anchor": "middle" }, svg).textContent = letter;
    });
    return svg;
  }

  function spark(key) {
    const points = data.day.filter((r) => has(r[key]));
    const svg = el("svg", { viewBox: "0 0 200 36", preserveAspectRatio: "none", class: "spark", "aria-hidden": "true" });
    el("line", { class: "spark-base", x1: 0, x2: 200, y1: 35.5, y2: 35.5 }, svg);  // the whole 24 hours
    if (points.length < 2) return svg;
    const values = points.map((r) => r[key]);
    const low = Math.min(...values), high = Math.max(...values), span = high - low || 1;
    const { from, to } = data.dayRange;
    const line = points.map((r) => `${((r.ms - from) / (to - from) * 200).toFixed(1)},${(32 - (r[key] - low) / span * 28).toFixed(1)}`);
    el("path", { class: "spark-area", d: `M${line[0].split(",")[0]},36L${line.join("L")}L${line[line.length - 1].split(",")[0]},36Z` }, svg);
    el("path", { class: "spark-line", d: `M${line.join("L")}` }, svg);
    return svg;
  }

  function renderVitals() {
    const v = data.latest || {};
    const cards = [
      ["soil", "Soil moisture", fmt(v.soil_moisture_pct, 1), "%", droplet((v.soil_moisture_pct || 0) / 60), "soil_moisture_pct", "Sensor-reported"],
      ["soil", "Soil temperature", fmt(v.soil_c, 1), "°C", thermometer((v.soil_c || 0) / 50), "soil_c", "Below ground"],
      ["soil", "Soil pH", fmt(v.soil_ph, 1), "", phScale(v.soil_ph), "soil_ph", "Sensor-reported"],
      ["soil", "Nutrients", has(v.soil_ec) ? String(v.soil_ec) : "—", "µS/cm EC", nutrients([v.soil_n, v.soil_p, v.soil_k]), "soil_ec",
        `N ${fmt(v.soil_n, 0)} · P ${fmt(v.soil_p, 0)} · K ${fmt(v.soil_k, 0)} mg/kg, unverified`],
      ["air", "Air", fmt(v.air_rh, 0), "% humidity", ring((v.air_rh || 0) / 100, "s1"), "air_rh",
        has(v.dew_c) ? `Dew point ${fmt(v.dew_c, 1)} °C` : ""],
      ["light", "Light", has(v.lux) ? (v.lux >= 10000 ? `${(v.lux / 1000).toFixed(1)}k` : fmt(v.lux, 0)) : "—", "lux",
        ring(has(v.lux) ? Math.log10(1 + v.lux) / 5.1 : 0, "s2"), "lux", "Ring on a logarithmic scale"],
      ["battery", "Battery", fmt(v.pack_pct, 0), "%", battery((v.pack_pct || 0) / 100), "pack_v",
        has(v.pack_v) ? `${fmt(v.pack_v, 2)} V · line shows voltage` : ""],
      ["panel", "Solar input", fmt(v.solar_w, 2), "W", ring((v.solar_w || 0) / 10, "s3"), "solar_w", "Of a 10 W panel, while awake"],
    ];
    byId("vitals").replaceChildren(...cards.map(([id, title, value, unit, drawing, key, note]) => {
      const card = make("button", "vital card");
      card.type = "button";
      card.title = "Show this part in 3D";
      card.addEventListener("click", () => { select(id); go("field"); });
      const text = make("span", "vital-text");
      const big = make("span", "value", value);
      if (unit && value !== "—") big.appendChild(make("small", "", unit));
      text.append(make("span", "vital-title", title), big, make("span", "vital-note", note));
      card.append(text, drawing, spark(key));
      return card;
    }));
  }

  function renderForecast() {
    const host = byId("forecast");
    const water = byId("water");
    host.replaceChildren();
    water.replaceChildren();
    const daily = data.weather && data.weather.daily;
    if (!daily) {
      host.appendChild(make("p", "dim", data.weatherError || "Fetching the forecast…"));
      water.appendChild(make("p", "dim", "—"));
      return;
    }
    const low = Math.min(...daily.temperature_2m_min), high = Math.max(...daily.temperature_2m_max);
    daily.time.forEach((day, i) => {
      const row = make("div", "fday");
      const what = Weather.describe(daily.weather_code[i]);
      const bar = el("svg", { viewBox: "0 0 100 8", preserveAspectRatio: "none", class: "range", "aria-hidden": "true" });
      el("rect", { class: "track-bar", x: 0, y: 0, width: 100, height: 8, rx: 4 }, bar);
      const from = (daily.temperature_2m_min[i] - low) / (high - low || 1) * 100;
      const to = (daily.temperature_2m_max[i] - low) / (high - low || 1) * 100;
      el("rect", { class: "warmth", x: from, y: 0, width: Math.max(6, to - from), height: 8, rx: 4 }, bar);
      const rainChance = daily.precipitation_probability_max[i];
      const icon = Weather.icon(what.kind, false);
      row.append(make("b", "", i === 0 ? "Today" : new Date(`${day}T12:00`).toLocaleDateString([], { weekday: "short" })), icon,
        make("span", "rainp", rainChance > 5 ? `${rainChance}%` : ""),
        make("span", "dim", `${Math.round(daily.temperature_2m_min[i])}°`), bar, make("span", "", `${Math.round(daily.temperature_2m_max[i])}°`));
      row.title = what.text;
      host.appendChild(row);
    });

    const et0 = daily.et0_fao_evapotranspiration[0];
    const weekRain = daily.precipitation_sum.reduce((a, b) => a + (b || 0), 0);
    const weekEt = daily.et0_fao_evapotranspiration.reduce((a, b) => a + (b || 0), 0);
    const numbers = make("div", "water-numbers");
    for (const [value, label] of [[fmt(et0, 1), "mm evaporates today"], [fmt(daily.precipitation_sum[0], 1), "mm rain expected today"],
      [fmt(weekEt - weekRain, 0), "mm shortfall over 7 days"], [fmt(daily.uv_index_max[0], 0), "UV index, highest"]]) {
      const box = make("div");
      box.append(make("div", "value", value), make("div", "label", label));
      numbers.appendChild(box);
    }
    water.append(numbers, make("p", "dim",
      "Evaporation is the forecast's reference figure (FAO-56, well-watered grass), not your crop's actual use. Shortfall is evaporation minus forecast rain."));
  }

  function renderPhotoCard() {
    const host = byId("lastPhoto");
    const photo = data.photos[0];
    if (!photo) {
      host.replaceChildren(make("p", "dim", "No photo received yet. The node takes one a day."));
      return;
    }
    host.replaceChildren(photoFigure(photo));
  }

  function photoFigure(photo) {
    const figure = make("figure");
    const button = make("button", "shot");
    button.type = "button";
    const image = make("img");
    image.src = photo.link;
    image.alt = `Field photo, ${photo.title}`;
    image.loading = "lazy";
    button.appendChild(image);
    button.addEventListener("click", () => {
      byId("lightImage").src = photo.link;
      byId("lightImage").alt = image.alt;
      byId("lightTitle").textContent = photo.title;
      byId("lightbox").showModal();
    });
    figure.append(button, make("figcaption", "", photo.title));
    return figure;
  }

  // ------------------------------------------------------------------ field

  const statusOf = (id) => {
    const spec = PARTS[id];
    if (spec.photo) return data.photos.length ? "ok" : "unknown";
    if (!data.latest) return "unknown";
    if (!has(data.latest[spec.key])) return "bad";
    return data.heard ? "ok" : "unknown";
  };
  const STATUS_TEXT = { ok: "Reading", bad: "Not reading in the latest record", unknown: "No recent data" };

  function update3d() {
    if (!data || !Field3D.ready()) return;
    const tags = {};
    for (const [id, spec] of Object.entries(PARTS)) {
      tags[id] = { value: spec.tag(data.latest || {}), status: statusOf(id) };
    }
    Field3D.update({ values: data.latest, tags, sky: Sky.now(), heard: data.heard });
  }

  function openField() {
    if (Field3D.ready()) {
      Field3D.setActive(true);
      update3d();
      return;
    }
    if (loading3d) return;
    loading3d = true;
    failed3d = "";
    byId("stageNote").textContent = "Loading the 3D view…";
    Field3D.load().then(() => {
      Field3D.create(byId("stage"), select);
      byId("stageNote").textContent = "Drag to turn, scroll or pinch to zoom, tap a part. Sunlight follows the real sun.";
      if (chosen) Field3D.select(part);
      update3d();
      Field3D.setActive(view === "field");
    }).catch((error) => {
      failed3d = error.message;
      byId("stageNote").textContent = `3D view not available: ${failed3d}. The parts below still work.`;
    }).finally(() => { loading3d = false; });
  }

  function select(id) {
    part = id;
    chosen = true;
    Field3D.select(id);
    byId("xray").setAttribute("aria-pressed", String(Field3D.xray()));
    renderPartList();
    renderDrawer();
  }

  function renderPartList() {
    if (!data) return;
    byId("partList").replaceChildren(...Object.entries(PARTS).map(([id, spec]) => {
      const button = make("button", `partchip${id === part ? " on" : ""}`);
      button.type = "button";
      button.setAttribute("aria-pressed", String(id === part));
      const state = statusOf(id);
      const mark = make("i", `led ${state}`);
      mark.title = STATUS_TEXT[state];
      button.append(mark, make("span", "", spec.title));
      button.addEventListener("click", () => select(id));
      return button;
    }));
  }

  function renderDrawer() {
    if (!data) return;
    const host = byId("drawer");
    // do not redraw while someone is reading a value off a chart
    if (host.dataset.part === part && host.matches(":hover") && host.querySelector("svg.chart") && matchMedia("(hover: hover)").matches) return;
    host.dataset.part = part;
    const spec = PARTS[part];
    const state = statusOf(part);
    const latest = data.latest || {};
    host.replaceChildren(make("h2", "", spec.title), make("p", "dim", spec.part));
    const status = make("p", "pill");
    status.append(make("i", `led ${state}`), make("span", "", STATUS_TEXT[state]));
    host.appendChild(status);

    if (spec.fields.length) {
      const tiles = make("div", "tiles");
      for (const [key, label, unit, digits] of spec.fields) tiles.appendChild(tile(fmt(latest[key], digits), unit, label));
      host.appendChild(tiles);
    }
    if (part === "board" && data.latest) {
      const facts = make("div", "chips");
      for (const text of [`Power mode: ${POWER_MODES[latest.power_mode] || "—"}`, `Last start: ${RESET_REASONS[latest.reset_reason] || "—"}`,
        `Upload over ${latest.link === "wifi" ? "Wi-Fi" : latest.link === "4g" ? "4G" : "—"}`,
        `SD card ${latest.sd_ok ? "OK" : "not working"}`, `Clock chip ${latest.rtc_ok ? "OK" : "not working"}`]) facts.appendChild(chip(text));
      host.appendChild(facts);
    }
    if (spec.photo) {
      host.appendChild(data.photos[0] ? photoFigure(data.photos[0]) : make("p", "dim", "No photo received yet."));
    }
    if (spec.note) host.appendChild(make("p", "dim", spec.note));
    for (const [key, label, unit, digits] of spec.charts) {
      const block = make("div", "mini");
      const plot = make("div", "plot");
      block.append(make("h3", "", `${label}, last 24 hours`), plot);
      host.appendChild(block);
      Chart.draw(plot, { title: label, unit, digits, zero: !["soil_c", "air_c", "pressure_hpa", "pack_v", "box_c", "last_rssi_dbm"].includes(key),
        series: [{ key, label, cls: "s1" }] }, data.day, data.dayRange);
    }
    if (spec.group) {
      const more = make("button", "plain", "All its charts in Trends");
      more.type = "button";
      more.addEventListener("click", () => {
        document.querySelector(`[data-group="${spec.group}"]`).click();
        go("trends");
      });
      host.appendChild(more);
    }
  }

  // ------------------------------------------------------------ sky preview

  function readPreview() {
    const hour = Number(byId("skyHour").value);
    return { hour, month: Number(byId("skyMonth").value), weather: byId("skyWeather").value };
  }

  function describePreview() {
    const sky = Sky.now();
    const hour = Number(byId("skyHour").value);
    byId("skyHourText").textContent = `${String(Math.floor(hour)).padStart(2, "0")}:${String(Math.round((hour % 1) * 60)).padStart(2, "0")}`;
    byId("skyCrop").textContent = `${sky.seasonName}. Usual field around Indore this month: ${sky.field.name.toLowerCase()}.`;
  }

  function startSkyPanel() {
    const month = byId("skyMonth");
    for (let m = 0; m < 12; m++) month.add(new Option(new Date(2026, m, 1).toLocaleDateString([], { month: "long" }), m));
    byId("skyBtn").addEventListener("click", () => {
      const now = Sky.now();
      if (!now.preview) {
        byId("skyHour").value = now.date.getHours() + Math.floor(now.date.getMinutes() / 15) / 4;
        month.value = now.month;
        byId("skyWeather").value = "live";
      }
      byId("skyMotion").checked = Sky.motion();
      describePreview();
      byId("skyPanel").show();
    });
    for (const id of ["skyHour", "skyMonth", "skyWeather"]) {
      byId(id).addEventListener("input", () => {
        Sky.set({ preview: readPreview() });
        describePreview();
      });
    }
    byId("skyMotion").addEventListener("change", (e) => Sky.setMotion(e.target.checked));
    const live = () => {
      Sky.set({ preview: null });
      byId("skyPanel").close();
    };
    byId("skyLive").addEventListener("click", live);
    byId("previewEnd").addEventListener("click", live);
    byId("skyClose").addEventListener("click", () => byId("skyPanel").close());
  }

  // the weather button in the header
  function renderChip() {
    const sky = Sky.now();
    const wx = data && data.weather && data.weather.current;
    byId("wxChip").replaceChildren(Weather.icon(sky.kind, sky.sun.el < 0),
      make("span", "", sky.preview ? "Preview" : wx ? `${Math.round(wx.temperature_2m)}° ${Weather.describe(wx.weather_code).text}` : sky.seasonName));
  }

  // ------------------------------------------------------------------ common

  function render() {
    if (!data || !Sky.now()) return;
    if (view === "today") {
      renderHero();
      renderSunArc();
      renderVitals();
      renderForecast();
      renderPhotoCard();
    } else if (view === "field") {
      update3d();
      renderPartList();
      renderDrawer();
    }
  }

  function start() {
    addEventListener("hashchange", () => show(location.hash.slice(1)));
    startSkyPanel();
    byId("xray").addEventListener("click", () => {
      Field3D.setXray(!Field3D.xray());
      byId("xray").setAttribute("aria-pressed", String(Field3D.xray()));
    });
    byId("spin").addEventListener("click", () => {
      spin = !spin;
      Field3D.setSpin(spin);
      byId("spin").setAttribute("aria-pressed", String(spin));
    });
    byId("whole").addEventListener("click", () => {
      Field3D.setXray(false);
      Field3D.select(null);
      byId("xray").setAttribute("aria-pressed", "false");
    });
    byId("lightClose").addEventListener("click", () => byId("lightbox").close());

    Sky.onChange((sky) => {
      byId("previewBanner").hidden = !sky.preview;
      renderChip();
      render();
    });
    renderChip();
    show(location.hash.slice(1));
  }

  return {
    start,
    go,
    show: () => show(view),
    view: () => view,
    onView: (listener) => listeners.push(listener),
    set(next) {
      data = next;
      renderChip();
      render();
    },
    photoFigure,
  };
})();
