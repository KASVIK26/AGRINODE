// The dashboard page. Self-contained: the node's own WiFi has no internet.
#pragma once
#include <pgmspace.h>

static const char DASHBOARD_PAGE[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>AGRINODE</title>
<style>
:root{--bg:#f2f5f0;--card:#fff;--ink:#17231b;--dim:#5d6b61;--line:#dde4da;--green:#2f7d4a;--red:#b4402f;--amber:#a86f0c}
@media (prefers-color-scheme:dark){:root{--bg:#0f1511;--card:#18211b;--ink:#e8efe9;--dim:#9aaa9f;--line:#2a362e;--green:#6cc58a;--red:#ee8574;--amber:#e0ad4f}}
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--ink);font:15px/1.45 system-ui,-apple-system,Segoe UI,Roboto,sans-serif}
header{display:flex;gap:10px;align-items:baseline;flex-wrap:wrap;padding:16px 16px 4px;max-width:1100px;margin:auto}
h1{font-size:20px;margin:0;letter-spacing:.04em}
#status{color:var(--dim);font-size:13px}
main{display:grid;gap:12px;grid-template-columns:repeat(auto-fill,minmax(300px,1fr));padding:12px 16px 32px;max-width:1100px;margin:auto}
section{background:var(--card);border:1px solid var(--line);border-radius:14px;padding:14px}
h2{display:flex;justify-content:space-between;gap:8px;margin:0 0 10px;font-size:13px;font-weight:600;color:var(--dim)}
.tag{font-weight:600;font-size:12px}.ok{color:var(--green)}.bad{color:var(--red)}.wait{color:var(--amber)}
.grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(88px,1fr));gap:10px}
.v{font-size:21px;font-weight:600;font-variant-numeric:tabular-nums;overflow-wrap:anywhere}
.v small{font-size:12px;font-weight:400;color:var(--dim);margin-left:2px}
.k{font-size:12px;color:var(--dim)}
.note{font-size:12px;color:var(--dim);margin:10px 0 0}
button{font:inherit;padding:8px 14px;border-radius:9px;border:1px solid var(--line);background:var(--green);color:#fff;cursor:pointer;margin-top:12px}
button.plain{background:transparent;color:var(--ink)}
img{width:100%;border-radius:10px;margin-top:10px;display:none}
</style></head><body>
<header><h1>AGRINODE</h1><span id="status">Connecting...</span></header>
<main>
<section><h2>Soil, sensor-reported <span class="tag" id="t-soil"></span></h2><div class="grid" id="soil"></div>
<p class="note">Not laboratory values. N, P and K may not be real measurements. Moisture and EC read 0 when the probe is in air.</p></section>
<section><h2>Outside air, BME280 <span class="tag" id="t-air"></span></h2><div class="grid" id="air"></div></section>
<section><h2>Light, VEML7700 <span class="tag" id="t-lux"></span></h2><div class="grid" id="lux"></div></section>
<section><h2>Inside the box, AHT20 <span class="tag" id="t-box"></span></h2><div class="grid" id="box"></div></section>
<section><h2>Three-cell pack and board <span class="tag" id="t-pack"></span></h2><div class="grid" id="pack"></div></section>
<section><h2>Solar panel, INA219 0x40 <span class="tag" id="t-solar"></span></h2><div class="grid" id="solar"></div></section>
<section><h2>5 V supply, INA219 0x41 <span class="tag" id="t-load"></span></h2><div class="grid" id="load"></div></section>
<section><h2>GPS position <span class="tag" id="t-gps"></span></h2><div class="grid" id="gps"></div>
<button id="gnssButton">Start GPS</button>
<p class="note">Needs open sky. Starts the modem, so soil readings pause while it runs.</p></section>
<section><h2>Camera, OV5640 <span class="tag" id="t-cam"></span></h2>
<button id="shoot">Take photo</button><img id="shot" alt="Latest photo from the node"></section>
<section><h2>Node <span class="tag" id="t-node"></span></h2><div class="grid" id="node"></div>
<p class="note" id="i2c"></p><button class="plain" id="close">Close dashboard</button></section>
</main>
<script>
const $ = id => document.getElementById(id);
const num = (v, d) => v === null || v === undefined ? "–" : Number(v).toFixed(d);
function tiles(id, list) {
  $(id).innerHTML = list.map(([label, value, unit]) =>
    `<div><div class="v">${value}<small>${value === "–" ? "" : unit || ""}</small></div><div class="k">${label}</div></div>`).join("");
}
function tag(id, text, kind) { const e = $("t-" + id); e.textContent = text; e.className = "tag " + kind; }
function flag(id, good) { tag(id, good ? "OK" : "NOT FOUND", good ? "ok" : "bad"); }
let gnssOn = false;
function show(d) {
  const s = d.soil_ok;
  tiles("soil", [["Moisture", num(d.soil_moisture_pct, 1), "%"], ["Temperature", num(d.soil_c, 1), "°C"], ["pH", num(d.soil_ph, 1)],
    ["EC", num(d.soil_ec, 0), "µS/cm"], ["Nitrogen", num(d.soil_n, 0), "mg/kg"], ["Phosphorus", num(d.soil_p, 0), "mg/kg"],
    ["Potassium", num(d.soil_k, 0), "mg/kg"], ["Salinity", num(d.soil_salinity, 0)], ["TDS", num(d.soil_tds, 0)]]);
  if (d.soil_paused) tag("soil", "PAUSED", "wait"); else tag("soil", s ? "OK" : "NO REPLY", s ? "ok" : "bad");
  tiles("air", [["Temperature", num(d.air_c, 1), "°C"], ["Humidity", num(d.air_rh, 0), "%"], ["Pressure", num(d.pressure_hpa, 0), "hPa"]]);
  flag("air", d.air_c !== null);
  tiles("lux", [["Light", num(d.lux, 0), "lux"]]); flag("lux", d.lux !== null);
  tiles("box", [["Temperature", num(d.box_c, 1), "°C"], ["Humidity", num(d.box_rh, 0), "%"]]); flag("box", d.box_c !== null);
  tiles("pack", [["Pack charge", num(d.pack_pct, 0), "%"], ["Pack voltage", num(d.pack_v, 2), "V"], ["Board rail", num(d.board_v, 2), "V"]]);
  flag("pack", d.pack_v !== null);
  tiles("solar", [["Voltage", num(d.solar_v, 2), "V"], ["Current", num(d.solar_ma, 0), "mA"]]); flag("solar", d.solar_v !== null);
  tiles("load", [["Voltage", num(d.load_v, 2), "V"], ["Current", num(d.load_ma, 0), "mA"]]); flag("load", d.load_v !== null);

  const g = d.gnss, m = d.modem;
  gnssOn = m.on;
  const saved = d.lat !== null;
  tiles("gps", [["In view", m.on ? g.in_view : "–"], ["Used", m.on ? g.used : "–"], ["Searching for", m.on ? g.seconds : "–", "s"],
    ["Latitude", g.fix ? g.lat.toFixed(6) : saved ? d.lat.toFixed(6) : "–"], ["Longitude", g.fix ? g.lon.toFixed(6) : saved ? d.lon.toFixed(6) : "–"],
    ["Altitude", g.fix ? g.alt.toFixed(0) : saved && d.alt_m !== null ? d.alt_m.toFixed(0) : "–", "m"]]);
  if (!m.on) tag("gps", saved ? "SAVED POSITION" : "OFF", "wait");
  else if (!m.answers) tag("gps", "MODEM NOT ANSWERING", "bad");
  else tag("gps", g.fix ? "FIX" : "SEARCHING", g.fix ? "ok" : "wait");
  $("gnssButton").textContent = m.on ? "Stop GPS" : "Start GPS";

  tiles("node", [["Clock (UTC)", d.time ? d.time.slice(11, 19) : "not set"], ["SD card", d.sd_ok ? "OK" : "missing"],
    ["SD free", d.sd_ok ? (d.sd_free_mb / 1024).toFixed(1) : "–", "GB"], ["Queued", d.queued], ["SIM", m.on ? (m.sim ? "ready" : "not found") : "–"],
    ["4G signal", m.on && m.dbm ? m.dbm : "–", "dBm"], ["Uptime", Math.floor(d.uptime_s / 60), "min"], ["Free memory", d.heap_kb, "KB"]]);
  tag("node", d.rtc_ok ? "CLOCK OK" : "CLOCK NOT SET", d.rtc_ok ? "ok" : "wait");
  $("i2c").textContent = "I2C devices found: " + (d.i2c || "none") + " · firmware " + d.fw;
}
async function poll() {
  try {
    const d = await (await fetch("/data", {cache: "no-store", signal: AbortSignal.timeout(60000)})).json();
    show(d); $("status").textContent = "Live · updated " + new Date().toLocaleTimeString();
  } catch (e) { $("status").textContent = "No reply from the node, retrying..."; }
  setTimeout(poll, 3000);
}
$("gnssButton").onclick = () => { tag("gps", gnssOn ? "STOPPING" : "STARTING", "wait"); fetch("/gnss?on=" + (gnssOn ? 0 : 1), {method: "POST"}); };
$("shoot").onclick = () => {
  tag("cam", "TAKING...", "wait");
  const img = $("shot");
  img.onload = () => { img.style.display = "block"; tag("cam", "OK", "ok"); };
  img.onerror = () => tag("cam", "FAILED", "bad");
  img.src = "/photo?t=" + Date.now();
};
$("close").onclick = () => { fetch("/close", {method: "POST"}); $("status").textContent = "Dashboard closed. Press RESET on the board to reopen."; };
poll();
</script></body></html>)HTML";
