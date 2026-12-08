"use strict";

// Limits for the "Needs attention" list. Proposed values: tune from real data.
const LIMITS = { packLow: 3.6, packCritical: 3.4, boxHot: 55, boxDamp: 80, silentFactor: 3, silentMinMinutes: 30 };

// group: which filter button shows it. A chart whose numbers the database does not
// return yet (older backend/schema.sql) is hidden.
const CHARTS = [
  { group: "soil", title: "Soil moisture (%)", unit: "%", digits: 1, zero: true, series: [["soil_moisture_pct", "Moisture"]] },
  { group: "soil", title: "Soil temperature (°C)", unit: "°C", digits: 1, series: [["soil_c", "Soil"]] },
  { group: "soil", title: "Soil EC (µS/cm)", unit: "µS/cm", digits: 0, zero: true, series: [["soil_ec", "EC"]] },
  { group: "soil", title: "Soil pH", unit: "", digits: 1, series: [["soil_ph", "pH"]] },
  { group: "soil", title: "Soil N, P, K (mg/kg, sensor-reported)", unit: "mg/kg", digits: 0, zero: true,
    series: [["soil_n", "N"], ["soil_p", "P"], ["soil_k", "K"]] },
  { group: "soil", title: "Soil salinity (sensor-reported)", unit: "", digits: 0, zero: true, series: [["soil_salinity", "Salinity"]] },
  { group: "soil", title: "Soil TDS (sensor-reported)", unit: "", digits: 0, zero: true, series: [["soil_tds", "TDS"]] },
  { group: "weather", title: "Air temperature and dew point (°C)", unit: "°C", digits: 1,
    series: [["air_c", "Air"], ["dew_c", "Dew point (calculated)"]] },
  { group: "weather", title: "Air humidity (%)", unit: "%", digits: 0, series: [["air_rh", "Humidity"]] },
  { group: "weather", title: "Vapour pressure deficit (kPa, calculated)", unit: "kPa", digits: 2, zero: true, series: [["vpd_kpa", "VPD"]] },
  { group: "weather", title: "Air pressure (hPa)", unit: "hPa", digits: 1, series: [["pressure_hpa", "Pressure"]] },
  { group: "weather", title: "Light (lux)", unit: "lux", digits: 0, zero: true, series: [["lux", "Light"]] },
  { group: "power", title: "Battery voltages (V)", unit: "V", digits: 2, series: [["pack_v", "Three-cell pack"], ["board_v", "Board rail"]] },
  { group: "power", title: "Pack charge (%)", unit: "%", digits: 0, zero: true, series: [["pack_pct", "Charge"]] },
  { group: "power", title: "Solar and supply voltage (V)", unit: "V", digits: 2, zero: true,
    series: [["solar_v", "Solar"], ["load_v", "Supply to node"]] },
  { group: "power", title: "Current (mA, while awake)", unit: "mA", digits: 0, zero: true, series: [["solar_ma", "Solar in"], ["load_ma", "Node draw"]] },
  { group: "power", title: "Power (W, while awake)", unit: "W", digits: 2, zero: true, series: [["solar_w", "Solar in"], ["load_w", "Node draw"]] },
  { group: "box", title: "Box temperature (°C)", unit: "°C", digits: 1, series: [["box_c", "Box"]] },
  { group: "box", title: "Box humidity (%)", unit: "%", digits: 0, series: [["box_rh", "Box"]] },
  { group: "box", title: "Signal (dBm)", unit: "dBm", digits: 0, series: [["last_rssi_dbm", "Signal"]] },
  { group: "box", title: "Time to get online (s)", unit: "s", digits: 0, zero: true, series: [["online_s", "Connecting"]] },
];

const GROUPS = [
  ["Soil, sensor-reported", [["soil_moisture_pct", "Moisture", "%", 1], ["soil_c", "Temperature", "°C", 1], ["soil_ph", "pH", "", 1],
    ["soil_ec", "EC", "µS/cm", 0], ["soil_n", "Nitrogen", "mg/kg", 0], ["soil_p", "Phosphorus", "mg/kg", 0],
    ["soil_k", "Potassium", "mg/kg", 0], ["soil_salinity", "Salinity", "", 0], ["soil_tds", "TDS", "", 0]],
    "Not laboratory validated. N, P and K may not be real measurements."],
  ["Weather", [["air_c", "Air", "°C", 1], ["air_rh", "Humidity", "%", 0], ["pressure_hpa", "Pressure", "hPa", 0], ["lux", "Light", "lux", 0],
    ["dew_c", "Dew point", "°C", 1], ["vpd_kpa", "VPD", "kPa", 2]],
    "Dew point and vapour pressure deficit (VPD) are calculated from air temperature and humidity."],
  ["Power", [["pack_pct", "Pack charge", "%", 0], ["pack_v", "Pack", "V", 2], ["board_v", "Board rail", "V", 2],
    ["solar_v", "Solar", "V", 2], ["solar_ma", "Solar in", "mA", 0], ["solar_w", "Solar power", "W", 2],
    ["load_v", "Supply", "V", 2], ["load_ma", "Node draw", "mA", 0], ["load_w", "Node power", "W", 2]]],
  ["Enclosure", [["box_c", "Temperature", "°C", 1], ["box_rh", "Humidity", "%", 0], ["last_rssi_dbm", "Signal", "dBm", 0]]],
];

// esp_reset_reason() and the node's power modes (firmware/agrinode)
const RESET_REASONS = { 1: "Power on", 2: "Reset pin", 3: "Restarted itself", 4: "Crash", 5: "Watchdog", 6: "Watchdog",
  7: "Watchdog", 8: "Timer wake", 9: "Power dip" };
const POWER_MODES = ["Normal", "Saving", "Critical"];

const MINUTE = 60e3, HOUR = 3600e3, DAY = 86400e3;
const SPAN_MIN = 5 * MINUTE, SPAN_MAX = 366 * DAY;
// seconds per chart point: the finest of these that keeps a chart within 720 points
const BUCKETS = [10, 30, 60, 120, 300, 600, 900, 1800, 3600, 7200, 14400, 21600, 43200, 86400];

const $ = (id) => document.getElementById(id);
const state = {
  role: null, nodes: [], node: null, latest: null, rows: [], range: null, editing: false, editingSite: false,
  span: DAY, end: null,  // the time window of the charts; end null means "follow now"
  group: "all", tall: new Set(), drawn: "", editingWindow: false,
  day: [], dayRange: null, photos: [], weather: null, weatherError: "", weatherWait: 0, heard: false, place: "",
};

function make(tag, className, text) {
  const node = document.createElement(tag);
  if (className) node.className = className;
  if (text !== undefined) node.textContent = text;
  return node;
}
const has = (v) => v !== null && v !== undefined;
const fmt = (v, digits) => (has(v) ? Number(v).toFixed(digits) : "—");
const when = (iso) => new Date(iso).toLocaleString([], { day: "numeric", month: "short", hour: "2-digit", minute: "2-digit" });
function ago(iso) {
  const minutes = Math.max(0, Math.round((Date.now() - new Date(iso)) / 60000));
  if (minutes < 90) return `${minutes} min ago`;
  if (minutes < 36 * 60) return `${Math.round(minutes / 60)} h ago`;
  return `${Math.round(minutes / 1440)} days ago`;
}
const current = () => state.nodes.find((n) => n.id === state.node);

// Numbers worked out from what the node measured. A column the server did not send
// stays undefined, so its chart can be hidden.
function derive(r) {
  const air = has(r.air_c) && r.air_rh > 0;
  const gamma = air ? Math.log(r.air_rh / 100) + 17.62 * r.air_c / (243.12 + r.air_c) : null;
  r.dew_c = air ? 243.12 * gamma / (17.62 - gamma) : null;
  r.vpd_kpa = air ? Math.max(0, 0.6108 * Math.exp(17.27 * r.air_c / (r.air_c + 237.3)) * (1 - r.air_rh / 100)) : null;
  r.solar_w = has(r.solar_v) && has(r.solar_ma) ? r.solar_v * r.solar_ma / 1000 : null;
  r.load_w = has(r.load_v) && has(r.load_ma) ? r.load_v * r.load_ma / 1000 : null;
  if (r.last_online_ms !== undefined) r.online_s = r.last_online_ms > 0 ? r.last_online_ms / 1000 : null;
  return r;
}

function duration(ms) {
  if (ms < 90 * MINUTE) return `${Math.round(ms / MINUTE)} min`;
  if (ms < 36 * HOUR) return `${+(ms / HOUR).toFixed(1)} h`;
  return `${+(ms / DAY).toFixed(1)} days`;
}
const pointLength = (s) => (s < 60 ? `${s} s` : s < 3600 ? `${s / 60} min` : s < 86400 ? `${s / 3600} h` : "1 day");

function tile(value, unit, label) {
  const box = make("div");
  const v = make("div", "value", value);
  if (unit && value !== "—") v.appendChild(make("small", "", unit));
  box.append(v, make("div", "label", label));
  return box;
}
const statusIcon = (level) => make("span", `icon ${level}`, level === "good" ? "✓" : "!");

// ---------------------------------------------------------------- sections

function heardRecently(node, latest) {
  const lastHeard = node.last_seen || (latest && latest.ts);
  const silentAfter = Math.max(LIMITS.silentMinMinutes, node.interval_min * LIMITS.silentFactor);
  return Boolean(lastHeard) && Date.now() - new Date(lastHeard) <= silentAfter * 60000;
}

function alertsFor(node, latest) {
  const list = [];
  const add = (level, text) => list.push([level, text]);
  if (!latest) return [["warning", "No readings received from this node yet."]];

  const lastHeard = node.last_seen || latest.ts;
  if (!heardRecently(node, latest)) add("critical", `Nothing received since ${when(lastHeard)} (${ago(lastHeard)}).`);

  if (has(latest.pack_v) && latest.pack_v < LIMITS.packCritical) add("critical", `Battery pack critically low: ${fmt(latest.pack_v, 2)} V.`);
  else if (has(latest.pack_v) && latest.pack_v < LIMITS.packLow) add("warning", `Battery pack low: ${fmt(latest.pack_v, 2)} V.`);

  const missing = [["soil_ph", "soil sensor"], ["air_c", "air sensor (BME280)"], ["lux", "light sensor (VEML7700)"],
    ["box_c", "box sensor (AHT20)"], ["solar_v", "solar power monitor"], ["load_v", "supply power monitor"], ["pack_v", "pack fuel gauge"]]
    .filter(([k]) => !has(latest[k])).map(([, name]) => name);
  if (missing.length) add("warning", `Not reading in the latest record: ${missing.join(", ")}.`);
  if (latest.sd_ok === false) add("warning", "SD card not working: readings are not being backed up.");
  if (latest.rtc_ok === false) add("warning", "Clock (RTC) missing or not set.");
  if (has(latest.box_c) && latest.box_c > LIMITS.boxHot) add("critical", `Enclosure is hot: ${fmt(latest.box_c, 1)} °C.`);
  if (has(latest.box_rh) && latest.box_rh > LIMITS.boxDamp) add("warning", `Enclosure is damp: ${fmt(latest.box_rh, 0)} % humidity.`);
  if (latest.safe_mode) add("warning", "Node is in safe mode (camera and modem limited) after repeated failures.");
  if (latest.power_mode > 0) add("warning", "Node is saving power: it measures less often until the battery recovers.");
  return list;
}

function renderStatus(node, latest) {
  const alerts = alertsFor(node, latest);
  const list = $("alerts");
  list.replaceChildren();
  for (const [level, text] of alerts.length ? alerts : [["good", "Nothing needs attention."]]) {
    const item = make("li");
    item.append(statusIcon(level), make("span", "", text));
    list.appendChild(item);
  }
  const worst = alerts.some(([l]) => l === "critical") ? "critical" : alerts.length ? "warning" : "good";
  const heard = node.last_seen || (latest && latest.ts);
  $("seen").replaceChildren(statusIcon(worst), make("span", "", heard ? `Heard ${ago(heard)}` : "Never heard from"));
}

const hasSite = (node) => has(node.site_lat) && has(node.site_lon);

function mapLink(lat, lon) {
  const link = make("a", "", "Open in OpenStreetMap");
  link.href = `https://www.openstreetmap.org/?mlat=${lat}&mlon=${lon}#map=17/${lat}/${lon}`;
  link.target = "_blank";
  link.rel = "noopener noreferrer";
  return link;
}

// The position an admin typed in wins; otherwise what the node reported.
function locationCard(node, position) {
  const place = make("div", "card tiles");
  place.appendChild(make("h3", "", "Location"));
  if (hasSite(node)) {
    place.append(tile(node.site_lat.toFixed(5), "", "Latitude"), tile(node.site_lon.toFixed(5), "", "Longitude"));
    const gps = position && position.loc_source !== "cell"
      ? ` Last GPS fix: ${position.lat.toFixed(5)}, ${position.lon.toFixed(5)} on ${when(position.ts)}.` : "";
    const line = make("p", "dim", `Installed position, entered by an admin.${gps} `);
    line.appendChild(mapLink(node.site_lat, node.site_lon));
    place.appendChild(line);
  } else if (position) {
    const cell = position.loc_source === "cell";
    place.append(tile(position.lat.toFixed(cell ? 3 : 5), "", "Latitude"), tile(position.lon.toFixed(cell ? 3 : 5), "", "Longitude"),
      cell ? tile(fmt(position.loc_acc_m, 0), "m", "Stated accuracy") : tile(fmt(position.alt_m, 0), "m", "Altitude"));
    const line = make("p", "dim", cell
      ? `Rough position from mobile towers (no GPS fix yet), ${when(position.ts)}. `
      : `GPS position, received ${when(position.ts)}. `);
    line.appendChild(mapLink(position.lat, position.lon));
    place.appendChild(line);
  } else {
    place.appendChild(make("p", "dim", "No position yet. An admin can type it in under Node settings."));
  }
  return place;
}

function renderLatest(node, latest, position) {
  $("latestTime").textContent = latest ? `${when(latest.ts)} (your local time)` : "";
  const host = $("groups");
  host.replaceChildren();
  for (const [title, fields, note] of GROUPS) {
    const card = make("div", "card tiles");
    card.appendChild(make("h3", "", title));
    for (const [key, label, unit, digits] of fields) card.appendChild(tile(fmt(latest && latest[key], digits), unit, label));
    if (note) card.appendChild(make("p", "dim", note));
    if (title.startsWith("Soil") && latest && latest.soil_age_s > 0) {
      card.appendChild(make("p", "dim", `Soil values were read ${Math.round(latest.soil_age_s / 60)} min before this reading (live mode).`));
    }
    host.appendChild(card);
  }
  host.append(nodeCard(node, latest), locationCard(node, position));
}

// What the node says about itself in its newest record.
function nodeCard(node, latest) {
  const card = make("div", "card tiles");
  card.appendChild(make("h3", "", "Node"));
  if (!latest) {
    card.appendChild(make("p", "dim", "Nothing received yet."));
    return card;
  }
  const count = (v) => (has(v) ? String(v) : "—");
  const ok = (v) => (v === true ? "OK" : v === false ? "Not working" : "—");
  const delay = latest.measured_at && latest.received_at
    ? Math.max(0, new Date(latest.received_at) - new Date(latest.measured_at)) : null;
  const items = [
    [POWER_MODES[latest.power_mode] || "—", "", "Power mode"],
    [RESET_REASONS[latest.reset_reason] || count(latest.reset_reason), "", "Last start"],
    [count(latest.boot), "", "Wake number"],
    [count(latest.seq), "", "Record number"],
    [latest.last_online_ms > 0 ? fmt(latest.last_online_ms / 1000, 0) : "—", "s", "To get online, last time"],
    [count(latest.last_sent), "", "Records sent, last time"],
    [delay === null ? "—" : delay < 2 * MINUTE ? `${Math.round(delay / 1000)} s` : duration(delay), "", "Reached server after"],
    [latest.link === "wifi" ? "Wi-Fi" : latest.link === "4g" ? "4G" : "—", "", "Previous upload over"],
    [ok(latest.sd_ok), "", "SD card"],
    [ok(latest.rtc_ok), "", "Clock chip"],
    [count(latest.soil_errors), "", "Soil errors, total"],
    [count(latest.net_errors), "", "Upload errors, total"],
    [count(latest.sd_errors), "", "SD errors, total"],
    [node.fw || latest.fw || "—", "", "Firmware"],
    [count(latest.config_version), "", "Settings version"],
  ];
  for (const [value, unit, label] of items) card.appendChild(tile(value, unit, label));
  return card;
}

function buildCharts(host) {
  for (const chart of CHARTS) {
    const card = make("div", "card");
    const head = make("div", "head");
    const size = make("button", "plain small", "Enlarge");
    size.type = "button";
    size.addEventListener("click", () => {
      if (!state.tall.delete(chart.title)) state.tall.add(chart.title);
      renderCharts(true);
    });
    head.append(make("h3", "", chart.title), size);
    card.appendChild(head);
    if (chart.series.length > 1) {
      const legend = make("div", "legend");
      chart.series.forEach(([, label], i) => {
        const entry = make("span");
        entry.append(make("i", `key s${i + 1}`), label);
        legend.appendChild(entry);
      });
      card.appendChild(legend);
    }
    card.append(make("div", "plot"), make("div", "stats dim"));
    host.appendChild(card);
  }
}

// Lowest, average and highest of the points on screen.
function stats(chart) {
  return chart.series.flatMap(([key, label]) => {
    const values = state.rows.map((r) => r[key]).filter(has);
    if (!values.length) return [];
    const show = (v) => v.toFixed(chart.digits);
    const average = values.reduce((sum, v) => sum + v, 0) / values.length;
    const name = chart.series.length > 1 ? `${label}: ` : "";
    return [make("div", "", `${name}min ${show(Math.min(...values))} · avg ${show(average)} · max ${show(Math.max(...values))}`)];
  });
}

// the hours of darkness inside a window, for shading the charts
function nightBands(from, to) {
  if (to - from > 8 * DAY) return [];
  const { lat, lon } = Sky.now();
  const step = Math.max(2 * MINUTE, (to - from) / 600);
  const bands = [];
  let since = null;
  for (let at = from; at <= to; at += step) {
    const dark = Astro.sun(new Date(at), lat, lon).el < -0.833;
    if (dark && since === null) since = at;
    if (!dark && since !== null) { bands.push([since, at]); since = null; }
  }
  if (since !== null) bands.push([since, to]);
  return bands;
}

function renderCharts(force) {
  const host = $("charts");
  if (Views.view() !== "trends" || !state.range) return;  // hidden charts have no width
  if (!host.childElementCount) buildCharts(host);
  if (Chart.dragging()) return;
  // an automatic refresh must not redraw under a mouse that is reading a value
  const view = `${state.node}|${state.span}|${state.end}`;
  if (!force && view === state.drawn && host.matches(":hover") && matchMedia("(hover: hover)").matches && host.querySelector("svg")) return;
  state.drawn = view;

  // sizes first, so every chart is drawn at its final width
  CHARTS.forEach((chart, i) => {
    const card = host.children[i];
    const missing = state.rows.length > 0 && chart.series.every(([key]) => state.rows[0][key] === undefined);
    card.hidden = missing || (state.group !== "all" && state.group !== chart.group);
    const tall = state.tall.has(chart.title);
    card.classList.toggle("wide", tall);
    card.querySelector("button").textContent = tall ? "Shrink" : "Enlarge";
  });
  const night = nightBands(state.range.from, state.range.to);
  CHARTS.forEach((chart, i) => {
    const card = host.children[i];
    if (card.hidden) return;
    const spec = {
      night,
      ...chart, series: chart.series.map(([key, label], n) => ({ key, label, cls: `s${n + 1}` })),
      tall: state.tall.has(chart.title), seconds: state.range.bucket < 60,
      onZoom: (from, to) => setWindow(to - from, to),
    };
    Chart.draw(card.querySelector(".plot"), spec, state.rows, state.range);
    card.querySelector(".stats").replaceChildren(...stats(chart));
  });
}

// ------------------------------------------------------------- time window

const localInput = (ms) => new Date(ms - new Date(ms).getTimezoneOffset() * MINUTE).toISOString().slice(0, 16);

// Change what the charts show. end: null, or a time in the past to stay on.
function setWindow(span, end = null) {
  state.span = Math.round(Math.max(SPAN_MIN, Math.min(SPAN_MAX, span)));
  state.end = end !== null && end < Date.now() - 1000 ? Math.round(end) : null;
  state.editingWindow = false;
  for (const button of document.querySelectorAll("[data-hours]")) {
    button.classList.toggle("on", Number(button.dataset.hours) * HOUR === state.span);
  }
  load();
}

function pan(direction) {
  const to = state.end === null ? Date.now() : state.end;
  setWindow(state.span, to + direction * state.span / 2);
}

// factor below 1 zooms in. A window that follows now keeps following it.
function zoom(factor) {
  const span = Math.max(SPAN_MIN, Math.min(SPAN_MAX, state.span * factor));
  setWindow(span, state.end === null ? null : state.end - state.span / 2 + span / 2);
}

// Where the data in this window starts and ends, or null.
function dataExtent() {
  if (!state.rows.length) return null;
  const { from, to, bucket } = state.range;
  return [Math.max(from, state.rows[0].ms), Math.min(to, state.rows[state.rows.length - 1].ms + bucket * 1000)];
}

function zoomToData() {
  const extent = dataExtent();
  if (!extent) return;
  const [first, last] = extent;
  const span = Math.max(SPAN_MIN, (last - first) * 1.1);
  setWindow(span, last + span * 0.04);
}

function renderWindow() {
  const { from, to, bucket } = state.range;
  $("windowText").textContent = `${when(from)} to ${when(to)}${state.end === null ? ", following now" : ""}. `
    + `Each point averages up to ${pointLength(bucket)}. Drag across a chart to zoom in.`
    + (to - from <= 8 * DAY ? " Shaded: night." : "");
  $("later").disabled = $("toNow").disabled = state.end === null;
  $("zoomIn").disabled = state.span <= SPAN_MIN;
  $("zoomOut").disabled = state.span >= SPAN_MAX;
  const form = $("custom");
  if (!state.editingWindow) {
    form.from.value = localInput(from);
    form.to.value = localInput(to);
  }
  const extent = dataExtent();
  const sparse = Boolean(extent) && to - from > SPAN_MIN && extent[1] - extent[0] < 0.4 * (to - from);
  $("coverage").hidden = !sparse;
  if (sparse) $("coverageText").textContent = `Readings fill only ${when(extent[0])} to ${when(extent[1])} of this window.`;
}

function renderHealth(node, health) {
  const host = $("health");
  host.replaceChildren();
  $("healthRange").textContent = state.end === null ? `last ${duration(state.span)}`
    : `${when(state.range.from)} to ${when(state.range.to)}`;
  // expected records are counted from the first one received in the period
  const spanMin = health.first_ts ? (state.range.to - new Date(health.first_ts)) / 60000 : 0;
  const expected = health.records ? Math.max(health.records, Math.floor(spanMin / node.interval_min) + 1) : 0;
  const items = [
    [health.records, "", "Records received"],
    [expected ? Math.min(100, Math.round(100 * health.records / expected)) : "—", "%", "Of those expected"],
    [health.missed, "", "Record numbers skipped"],
    [health.crashes, "", "Crash restarts"],
    [health.brownouts, "", "Power dips (brownout)"],
    [health.safe_mode, "", "Safe-mode wakes"],
    [health.no_soil, "", "Soil read failures"],
    [health.no_air, "", "Air read failures"],
    [health.no_lux, "", "Light read failures"],
    [health.no_box, "", "Box read failures"],
    [health.no_solar + health.no_load, "", "Power monitor failures"],
    [health.no_pack, "", "Pack gauge failures"],
    [health.sd_bad, "", "SD card failures"],
    [health.rtc_bad, "", "Records without clock chip"],
    [health.last_crash_stage || "—", "", "Last crash or hang was during"],
  ];
  for (const [value, unit, label] of items) host.appendChild(tile(String(value), unit, label));
}

const TABLE = [["ts", "Time"], ["soil_moisture_pct", "Moist %"], ["soil_c", "Soil °C"], ["soil_ph", "pH"], ["soil_ec", "EC"],
  ["soil_n", "N"], ["soil_p", "P"], ["soil_k", "K"], ["soil_salinity", "Salinity"], ["soil_tds", "TDS"],
  ["air_c", "Air °C"], ["air_rh", "RH %"], ["pressure_hpa", "hPa"], ["lux", "Lux"],
  ["pack_v", "Pack V"], ["pack_pct", "Pack %"], ["board_v", "Board V"], ["solar_v", "Solar V"], ["solar_ma", "Solar mA"],
  ["load_v", "Load V"], ["load_ma", "Load mA"], ["box_c", "Box °C"], ["box_rh", "Box %"], ["last_rssi_dbm", "Signal dBm"],
  ["seq", "Record"], ["power_mode", "Power mode"], ["reset_reason", "Start"], ["link", "Link"]];

function tableCell(record, key) {
  const v = record[key];
  if (key === "ts") return when(v);
  if (!has(v)) return "—";
  if (key === "power_mode") return POWER_MODES[v] || v;
  if (key === "reset_reason") return RESET_REASONS[v] || v;
  return typeof v === "number" ? +v.toFixed(2) : v;
}

async function renderTable() {
  const host = $("table");
  const records = await Api.records(state.node, new Date(state.range.from).toISOString(), new Date(state.range.to).toISOString(), 200);
  const table = make("table");
  const head = table.createTHead().insertRow();
  for (const [, label] of TABLE) head.appendChild(make("th", "", label));
  const body = table.createTBody();
  for (const record of records) {
    const row = body.insertRow();
    for (const [key] of TABLE) row.insertCell().textContent = tableCell(record, key);
  }
  host.replaceChildren(table);
  if (records.length === 200) host.appendChild(make("p", "dim", "Newest 200 shown. Download the CSV for everything."));
}

async function downloadCsv() {
  const button = $("csv");
  button.disabled = true;
  try {
    const records = await Api.records(state.node, new Date(state.range.from).toISOString(), new Date(state.range.to).toISOString(), 50000);
    if (!records.length) return notice("No records in this period to download.");
    const columns = Object.keys(records[0]);
    const cell = (v) => {
      if (!has(v)) return "";
      let text = String(v);
      if (typeof v === "string" && /^[=+\-@]/.test(text)) text = `'${text}`;  // not a spreadsheet formula
      return /[",\n]/.test(text) ? `"${text.replace(/"/g, '""')}"` : text;
    };
    const csv = [columns.join(","), ...records.reverse().map((r) => columns.map((c) => cell(r[c])).join(","))].join("\n");
    const link = make("a");
    link.href = URL.createObjectURL(new Blob([csv], { type: "text/csv" }));
    link.download = `${state.node}_${new Date().toISOString().slice(0, 10)}.csv`;
    link.click();
    URL.revokeObjectURL(link.href);
  } catch (error) {
    notice(error.message);
  } finally {
    button.disabled = false;
  }
}

async function renderPhotos() {
  const node = state.node;
  const photos = await Api.photos(node, 24);
  if (node !== state.node) return;
  state.photos = photos.map((photo) => {
    const m = photo.name.match(/^(\d{4})(\d{2})(\d{2})_(\d{2})(\d{2})/);
    return { ...photo, title: m ? `${m[3]}/${m[2]}/${m[1]}, ${m[4]}:${m[5]} India time` : photo.name };
  });
  const host = $("photos");
  host.replaceChildren(...state.photos.map(Views.photoFigure));
  if (!state.photos.length) host.appendChild(make("p", "dim", "No photos received yet."));
  pushViews();
}

// Hands the newest data to the Today and 3D views.
function pushViews() {
  const node = current();
  if (!node || !state.dayRange) return;
  Views.set({
    node, latest: state.latest, day: state.day, dayRange: state.dayRange, photos: state.photos,
    weather: state.weather, weatherError: state.weatherError, heard: state.heard,
  });
}

// The sky and the forecast follow the node: the typed-in position, else what it
// reported, else Indore. The forecast is not part of loading the node's data.
function followPlace(lat, lon) {
  const place = `${lat.toFixed(2)},${lon.toFixed(2)}`;
  if (place !== state.place) {
    state.place = place;
    state.weather = null;
    state.weatherWait = 0;
    Sky.set({ lat, lon, weather: null });
  }
  if (Date.now() < state.weatherWait) return;
  Weather.get(lat, lon).then((data) => {
    if (place !== state.place || data === state.weather) return;
    state.weather = data;
    state.weatherError = "";
    Sky.set({ weather: data });
    pushViews();
  }).catch(() => {
    state.weatherError = "The weather service could not be reached.";
    state.weatherWait = Date.now() + 5 * MINUTE;
    pushViews();
  });
}

function renderSettings(node) {
  const form = $("settings");
  const admin = state.role === "admin";
  if (!state.editing) {
    const two = (n) => String(n).padStart(2, "0");
    form.interval_min.value = node.interval_min;
    form.photo_time.value = `${two(node.photo_hour)}:${two(node.photo_minute)}`;
    form.photo_quality.value = node.photo_quality;
    form.soil_warmup_ms.value = node.soil_warmup_ms;
  }
  for (const input of form.querySelectorAll("input")) input.disabled = !admin;
  $("save").hidden = !admin;
  const applied = node.config_applied;
  $("settingsState").textContent = !admin ? "Only an admin can change these."
    : node.config_version === 0 ? "The node is using its built-in defaults, which match these."
    : applied >= node.config_version ? `The node has applied version ${node.config_version}.`
    : `Version ${node.config_version} is waiting. The node picks it up at its next upload and confirms on the one after.`;
}

function renderSite(node) {
  const form = $("site");
  const admin = state.role === "admin";
  if (!state.editingSite) form.position.value = hasSite(node) ? `${node.site_lat}, ${node.site_lon}` : "";
  form.position.disabled = !admin;
  $("saveSite").hidden = !admin;
  $("siteState").textContent = !admin ? "Only an admin can change this."
    : hasSite(node) ? "Shown as the node's location. Clear the box and save to remove it."
    : "In Google Maps, right-click the spot and click the numbers to copy them, then paste here.";
}

const isLive = (node) =>Boolean(node && node.live_until && new Date(node.live_until) > Date.now());

function renderLive(node, latest) {
  const on = isLive(node);
  // "arriving" once readings follow each other closely
  const arriving = latest && Date.now() - new Date(latest.ts) < 45000;
  $("liveState").textContent = !on ? "Off: the node sleeps between readings."
    : `On until ${when(node.live_until)}. ${arriving ? "Readings are arriving." : "Waiting for the node to start."}`;
  $("liveButtons").hidden = state.role !== "admin";
  document.querySelector('[data-live="0"]').disabled = !on;
}

// ------------------------------------------------------------------- flow

function notice(text) {
  $("notice").textContent = text || "";
  $("notice").hidden = !text;
}

let loading = 0;
async function load() {
  const ticket = ++loading;
  lastLoad = Date.now();
  try {
    state.nodes = await Api.nodes();
    if (!state.nodes.length) return notice("No node is registered yet (backend/add-node.sh).");
    if (!current()) state.node = state.nodes[0].id;
    const span = state.span;
    const to = state.end === null ? Date.now() : state.end;
    const from = to - span;
    const bucket = BUCKETS.find((s) => span / 1000 / s <= 720) || BUCKETS[BUCKETS.length - 1];
    const iso = (ms) => new Date(ms).toISOString();
    const dayTo = Date.now();
    const [latest, position, series, health, day] = await Promise.all([
      Api.latest(state.node), Api.position(state.node),
      Api.series(state.node, iso(from), iso(to), bucket), Api.health(state.node, iso(from), iso(to)),
      Api.series(state.node, iso(dayTo - DAY), iso(dayTo), 600),
    ]);
    if (ticket !== loading) return;  // the user has since picked something else

    const node = current();
    state.latest = latest;
    state.rows = series.map((r) => derive({ ...r, ms: new Date(r.t).getTime() }));
    if (latest) derive(latest);
    state.day = day.map((r) => derive({ ...r, ms: new Date(r.t).getTime() }));
    state.dayRange = { from: dayTo - DAY, to: dayTo, bucket: 600, gap: 2.5 * Math.max(600, node.interval_min * 60) * 1000 };
    state.heard = heardRecently(node, latest);
    if (hasSite(node)) followPlace(node.site_lat, node.site_lon);
    else if (position) followPlace(position.lat, position.lon);
    else followPlace(Sky.INDORE.lat, Sky.INDORE.lon);
    // a line breaks when more than about two expected points are missing
    const expected = span <= 15 * MINUTE ? 15 : node.interval_min * 60;  // seconds between points
    state.range = { from, to, bucket, gap: 2.5 * Math.max(bucket, expected) * 1000 };

    const select = $("nodeSelect");
    select.replaceChildren(...state.nodes.map((n) => new Option(n.name || n.id, n.id, false, n.id === state.node)));
    select.hidden = state.nodes.length < 2;

    notice("");
    renderStatus(node, latest);
    renderLive(node, latest);
    renderLatest(node, latest, position);
    renderWindow();
    renderCharts();
    renderHealth(node, health);
    renderSettings(node);
    renderSite(node);
    pushViews();
    if (!$("table").hidden && Views.view() === "trends") await renderTable();
    $("updated").textContent = `Updated ${new Date().toLocaleTimeString()}`;
  } catch (error) {
    notice(`Could not load: ${error.message}. Trying again shortly.`);
  }
}

// The page refreshes itself: every 10 s while live mode is on, otherwise every 20 s,
// and at once when you come back to the tab or the connection returns.
let timer = 0;
let lastLoad = 0;
function refreshLater() {
  clearTimeout(timer);
  timer = setTimeout(refreshNow, isLive(current()) ? 10000 : 20000);
}
async function refreshNow() {
  clearTimeout(timer);
  if (!document.hidden) await load();
  refreshLater();
}
function wake() {
  if (state.role && !document.hidden && Date.now() - lastLoad > 5000) refreshNow();
}
document.addEventListener("visibilitychange", wake);
addEventListener("focus", wake);
addEventListener("online", wake);

const loadPhotos = () => renderPhotos().catch((e) => $("photos").replaceChildren(make("p", "dim", `Photos could not be loaded: ${e.message}`)));

async function start() {
  const signedIn = Boolean(Api.user());
  $("login").hidden = signedIn;
  $("app").hidden = !signedIn;
  if (!signedIn) followPlace(Sky.INDORE.lat, Sky.INDORE.lon);  // a live sky behind the sign-in
  if (!Api.configured) {
    $("loginError").textContent = "config.js is missing. Run: bash backend/web-config.sh";
    return;
  }
  if (!signedIn) return;

  try {
    state.role = await Api.role();
  } catch (error) {
    return notice(`Could not check your access: ${error.message}`);
  }
  $("user").textContent = `${Api.user().email} (${state.role || "no access"})`;
  if (!state.role) {
    document.querySelector(".page").hidden = true;
    document.querySelector(".dock").hidden = true;
    return notice("Your account has no access yet. Ask the project owner to add you as a viewer or admin.");
  }
  await load();
  loadPhotos();
  refreshLater();
  setInterval(() => { if (!document.hidden) loadPhotos(); }, 15 * 60000);
}

$("loginForm").addEventListener("submit", async (event) => {
  event.preventDefault();
  const form = event.target;
  const button = form.querySelector("button");
  button.disabled = true;
  $("loginError").textContent = "";
  try {
    await Api.signIn(form.email.value.trim(), form.password.value);
    form.reset();
    await start();
  } catch (error) {
    $("loginError").textContent = error.message;
  } finally {
    button.disabled = false;
  }
});
$("signOut").addEventListener("click", async () => { await Api.signOut(); location.reload(); });
$("nodeSelect").addEventListener("change", (e) => {
  state.node = e.target.value;
  state.editing = state.editingSite = false;
  state.photos = [];
  load();
  loadPhotos();
});
$("site").addEventListener("input", () => { state.editingSite = true; });
$("site").addEventListener("submit", async (event) => {
  event.preventDefault();
  const text = event.target.position.value.trim();
  const parts = text.match(/^(-?\d+(?:\.\d+)?)\s*[,\s]\s*(-?\d+(?:\.\d+)?)$/);
  const [lat, lon] = parts ? [Number(parts[1]), Number(parts[2])] : [null, null];
  if (text && (!parts || Math.abs(lat) > 90 || Math.abs(lon) > 180)) {
    $("siteState").textContent = "Not saved: type two numbers, latitude then longitude, like 22.70123, 75.87654.";
    return;
  }
  $("saveSite").disabled = true;
  try {
    Object.assign(current(), await Api.saveSettings(state.node, { site_lat: lat, site_lon: lon }));
    state.editingSite = false;
    await load();
  } catch (error) {
    $("siteState").textContent = `Not saved: ${error.message}`;
  } finally {
    $("saveSite").disabled = false;
  }
});
for (const button of document.querySelectorAll("[data-hours]")) {
  button.addEventListener("click", () => setWindow(Number(button.dataset.hours) * HOUR));
}
for (const button of document.querySelectorAll("[data-group]")) {
  button.addEventListener("click", () => {
    document.querySelectorAll("[data-group]").forEach((b) => b.classList.toggle("on", b === button));
    state.group = button.dataset.group;
    if (state.range) renderCharts(true);
  });
}
$("earlier").addEventListener("click", () => pan(-1));
$("later").addEventListener("click", () => pan(1));
$("zoomIn").addEventListener("click", () => zoom(0.5));
$("zoomOut").addEventListener("click", () => zoom(2));
$("toNow").addEventListener("click", () => setWindow(state.span));
$("fit").addEventListener("click", zoomToData);
$("custom").addEventListener("input", () => { state.editingWindow = true; });
$("custom").addEventListener("submit", (event) => {
  event.preventDefault();
  const from = new Date(event.target.from.value).getTime();
  const to = new Date(event.target.to.value).getTime();
  if (!(to - from >= SPAN_MIN)) {
    $("windowText").textContent = "The end must be at least 5 minutes after the start.";
    return;
  }
  setWindow(to - from, to);
});
for (const button of document.querySelectorAll("[data-live]")) {
  button.addEventListener("click", async () => {
    const hours = Number(button.dataset.live);
    button.disabled = true;
    try {
      const until = new Date(Date.now() + hours * 3600e3).toISOString();  // 0 hours: already over
      Object.assign(current(), await Api.setLive(state.node, until));
      if (hours) setWindow(0.25 * HOUR);
      else await load();
      refreshLater();
    } catch (error) {
      $("liveState").textContent = `Not changed: ${error.message}`;
    } finally {
      button.disabled = false;
    }
  });
}
$("tableToggle").addEventListener("click", () => {
  const host = $("table");
  host.hidden = !host.hidden;
  $("tableToggle").textContent = host.hidden ? "Show data table" : "Hide data table";
  $("tableToggle").setAttribute("aria-expanded", String(!host.hidden));
  if (!host.hidden) renderTable().catch((e) => notice(e.message));
});
$("csv").addEventListener("click", downloadCsv);
$("settings").addEventListener("input", () => { state.editing = true; });
$("settings").addEventListener("submit", async (event) => {
  event.preventDefault();
  const form = event.target;
  const [hour, minute] = form.photo_time.value.split(":").map(Number);
  $("save").disabled = true;
  try {
    const saved = await Api.saveSettings(state.node, {
      interval_min: Number(form.interval_min.value), photo_hour: hour, photo_minute: minute,
      photo_quality: Number(form.photo_quality.value), soil_warmup_ms: Number(form.soil_warmup_ms.value),
    });
    Object.assign(current(), saved);
    state.editing = false;
    renderSettings(current());
  } catch (error) {
    $("settingsState").textContent = `Not saved: ${error.message}`;
  } finally {
    $("save").disabled = false;
  }
});

let resizing = 0;
addEventListener("resize", () => {
  clearTimeout(resizing);
  resizing = setTimeout(() => { if (state.range) renderCharts(true); }, 150);
});

Views.onView((view) => {
  if (view !== "trends" || !state.range) return;
  renderCharts(true);
  if (!$("table").hidden) renderTable().catch((e) => notice(e.message));
});
Sky.start($("sky"));
Views.start();
start();
