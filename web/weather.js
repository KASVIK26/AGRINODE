// Weather for the background and the forecast strip, from Open-Meteo (free for
// non-commercial use, no key, data CC BY 4.0: https://open-meteo.com).
// This is a regional forecast model, NOT a measurement by the node.
// Only the position rounded to about 1 km is sent.
"use strict";

const Weather = (() => {
  const ENDPOINT = "https://api.open-meteo.com/v1/forecast";
  const FRESH_MS = 15 * 60000;
  const STORE = "agrinode-weather";

  let held = null;  // {key, at, data}
  try { held = JSON.parse(localStorage.getItem(STORE)); } catch { held = null; }

  async function get(lat, lon) {
    const key = `${lat.toFixed(2)},${lon.toFixed(2)}`;
    if (held && held.key === key && Date.now() - held.at < FRESH_MS) return held.data;
    const query = new URLSearchParams({
      latitude: lat.toFixed(2), longitude: lon.toFixed(2), timezone: "auto", forecast_days: "7",
      current: "temperature_2m,apparent_temperature,relative_humidity_2m,precipitation,weather_code,cloud_cover,wind_speed_10m,wind_direction_10m",
      daily: "weather_code,temperature_2m_max,temperature_2m_min,precipitation_sum,precipitation_probability_max,uv_index_max,et0_fao_evapotranspiration",
    });
    try {
      const res = await fetch(`${ENDPOINT}?${query}`, { signal: AbortSignal.timeout(12000) });
      if (!res.ok) throw new Error(`Weather service replied ${res.status}`);
      const data = await res.json();
      if (!data.current || !data.daily) throw new Error("Weather reply was incomplete");
      held = { key, at: Date.now(), data };
      try { localStorage.setItem(STORE, JSON.stringify(held)); } catch { /* private window */ }
      return data;
    } catch (error) {
      // an old forecast for the same place is better than none, for a few hours
      if (held && held.key === key && Date.now() - held.at < 3 * 3600e3) return held.data;
      throw error;
    }
  }

  // WMO weather codes, grouped by what the sky should look like
  function describe(code) {
    if (code === 0) return { kind: "clear", text: "Clear sky" };
    if (code === 1) return { kind: "clear", text: "Mostly clear" };
    if (code === 2) return { kind: "partly", text: "Partly cloudy" };
    if (code === 3) return { kind: "cloudy", text: "Overcast" };
    if (code === 45 || code === 48) return { kind: "fog", text: "Fog" };
    if (code >= 51 && code <= 57) return { kind: "drizzle", text: "Drizzle" };
    if ((code >= 61 && code <= 67) || (code >= 80 && code <= 82)) return { kind: "rain", text: code >= 80 ? "Rain showers" : "Rain" };
    if (code >= 95) return { kind: "storm", text: "Thunderstorm" };
    if ((code >= 71 && code <= 77) || code === 85 || code === 86) return { kind: "snow", text: "Snow" };
    return { kind: "partly", text: "—" };
  }

  const NS = "http://www.w3.org/2000/svg";
  function shape(svg, name, attrs) {
    const node = document.createElementNS(NS, name);
    for (const [k, v] of Object.entries(attrs)) node.setAttribute(k, v);
    svg.appendChild(node);
  }
  const CLOUD = "M13 34h22a8 8 0 0 0 1.2-15.9A12 12 0 0 0 13.500 20 7 7 0 0 0 13 34z";

  function icon(kind, night) {
    const svg = document.createElementNS(NS, "svg");
    svg.setAttribute("viewBox", "0 0 48 48");
    svg.setAttribute("class", `wx wx-${kind}`);
    svg.setAttribute("aria-hidden", "true");
    const orb = (x, y, r) => {
      if (night) {
        shape(svg, "path", { class: "wx-moon", d: `M${x + r * 0.3} ${y - r}a${r} ${r} 0 1 0 ${r * 0.7} ${r * 1.7}a${r * 0.8} ${r * 0.8} 0 0 1 ${-r * 0.7} ${-r * 1.7}z` });
        return;
      }
      for (let i = 0; i < 8; i++) {
        const a = i * Math.PI / 4;
        shape(svg, "line", { class: "wx-ray", x1: x + Math.cos(a) * (r + 3), y1: y + Math.sin(a) * (r + 3), x2: x + Math.cos(a) * (r + 7), y2: y + Math.sin(a) * (r + 7) });
      }
      shape(svg, "circle", { class: "wx-sun", cx: x, cy: y, r });
    };
    if (kind === "clear") orb(24, 24, 10);
    else {
      if (kind === "partly") orb(18, 17, 7);
      shape(svg, "path", { class: "wx-cloud", d: CLOUD });
    }
    if (kind === "rain" || kind === "drizzle" || kind === "storm") {
      for (const x of [16, 25, 34]) shape(svg, "line", { class: "wx-drop", x1: x, y1: 37, x2: x - 3, y2: kind === "drizzle" ? 40 : 44 });
    }
    if (kind === "storm") shape(svg, "path", { class: "wx-bolt", d: "M27 28l-7 10h5l-3 9 10-13h-6l4-6z" });
    if (kind === "snow") for (const x of [16, 25, 34]) shape(svg, "circle", { class: "wx-flake", cx: x, cy: 41, r: 1.8 });
    if (kind === "fog") for (const y of [38, 43]) shape(svg, "line", { class: "wx-mist", x1: 11, y1: y, x2: 38, y2: y });
    return svg;
  }

  return { get, describe, icon };
})();
