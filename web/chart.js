// Small line chart: 2px lines, gaps where data is missing, crosshair and tooltip.
// Dragging across it selects a time window (spec.onZoom).
// One y axis per chart; series s1..s3 take the fixed colours in style.css.
"use strict";

const Chart = (() => {
  const NS = "http://www.w3.org/2000/svg";
  const el = (name, attrs, parent) => {
    const node = document.createElementNS(NS, name);
    for (const [k, v] of Object.entries(attrs)) node.setAttribute(k, v);
    if (parent) parent.appendChild(node);
    return node;
  };

  function niceTicks(low, high, count) {
    const raw = (high - low) / count;
    const mag = 10 ** Math.floor(Math.log10(raw));
    const step = [1, 2, 2.5, 5, 10].map((m) => m * mag).find((s) => s >= raw);
    const ticks = [];
    for (let v = Math.floor(low / step) * step; v < high + step * 0.999; v += step) ticks.push(+v.toFixed(10));
    return ticks;
  }

  let dragging = false;  // the page must not redraw under a selection
  let gradients = 0;

  function timeLabel(ms, span) {
    const format = span <= 15 * 60e3 ? { hour: "2-digit", minute: "2-digit", second: "2-digit" }
      : span <= 36 * 3600e3 ? { hour: "2-digit", minute: "2-digit" }
      : span <= 96 * 3600e3 ? { day: "numeric", month: "short", hour: "2-digit" }
      : { day: "numeric", month: "short" };
    return new Date(ms).toLocaleString([], format);
  }

  // spec: { series: [{key, label, cls}], unit, digits, zero, tall, seconds, night: [[from, to]], onZoom(from, to) }
  // rows: [{ms, <key>: number|null}] oldest first; range: {from, to, gap} in ms
  function draw(host, spec, rows, range) {
    host.replaceChildren();
    host.parentElement.classList.toggle("tall", Boolean(spec.tall));
    const values = rows.flatMap((r) => spec.series.map((s) => r[s.key])).filter((v) => v !== null && v !== undefined);
    if (!values.length) {
      const empty = document.createElement("div");
      empty.className = "empty";
      empty.textContent = "No data in this period";
      host.appendChild(empty);
      return;
    }

    const width = Math.max(host.clientWidth, 220), height = spec.tall ? 320 : 180;
    const left = 42, right = 12, top = 8, bottom = 20;
    let low = Math.min(...values), high = Math.max(...values);
    if (spec.zero) low = Math.min(0, low);
    if (high - low < 1e-6) { high += 1; if (!spec.zero) low -= 1; }
    const ticks = niceTicks(low, high, 4);
    low = ticks[0];
    high = ticks[ticks.length - 1];
    const x = (ms) => left + (ms - range.from) / (range.to - range.from) * (width - left - right);
    const y = (v) => top + (high - v) / (high - low) * (height - top - bottom);

    const svg = el("svg", {
      class: "chart", viewBox: `0 0 ${width} ${height}`, role: "img", tabindex: "0",
      "aria-label": `${spec.title}. Use the data table for values.`,
    }, host);
    for (const [from, to] of spec.night || []) {
      el("rect", { class: "night", x: x(from), y: top, width: Math.max(0, x(to) - x(from)), height: height - top - bottom }, svg);
    }
    // a single series gets a soft fill under its line
    let fill = null;
    if (spec.series.length === 1) {
      fill = `fade${++gradients}`;
      const gradient = el("linearGradient", { id: fill, x1: 0, y1: 0, x2: 0, y2: 1 }, el("defs", {}, svg));
      el("stop", { class: "stop-top", offset: "0" }, gradient);
      el("stop", { class: "stop-bottom", offset: "1" }, gradient);
    }
    for (const tick of ticks) {
      el("line", { class: tick === low ? "axis" : "grid", x1: left, x2: width - right, y1: y(tick), y2: y(tick) }, svg);
      const label = el("text", { x: left - 6, y: y(tick) + 4, "text-anchor": "end" }, svg);
      label.textContent = Math.abs(tick) >= 10000 ? `${+(tick / 1000).toFixed(1)}K` : String(tick);
    }
    const span = range.to - range.from;
    const count = width < 420 ? 3 : 5;
    for (let i = 0; i < count; i++) {
      const ms = range.from + span * i / (count - 1);
      const text = el("text", { x: x(ms), y: height - 4, "text-anchor": i === 0 ? "start" : i === count - 1 ? "end" : "middle" }, svg);
      text.textContent = timeLabel(ms, span);
    }

    for (const series of spec.series) {
      const parts = [];
      let current = null, previous = 0;
      for (const row of rows) {
        const v = row[series.key];
        if (v === null || v === undefined) { current = null; continue; }
        if (!current || row.ms - previous > range.gap) parts.push((current = []));
        current.push([x(row.ms), y(v)]);
        previous = row.ms;
      }
      for (const part of parts) {
        if (part.length > 1) {
          if (fill) {
            const base = height - bottom;
            el("path", { fill: `url(#${fill})`, d: `M${part[0][0]},${base}L${part.map((p) => `${p[0].toFixed(1)},${p[1].toFixed(1)}`).join("L")}L${part[part.length - 1][0]},${base}Z` }, svg);
          }
          el("path", { class: `line ${series.cls}`, d: "M" + part.map((p) => `${p[0].toFixed(1)},${p[1].toFixed(1)}`).join("L") }, svg);
        } else {
          el("circle", { class: `dot ${series.cls}`, cx: part[0][0], cy: part[0][1], r: 4 }, svg);
        }
      }
      const last = parts.length && parts[parts.length - 1].slice(-1)[0];
      if (last) el("circle", { class: `dot ${series.cls}`, cx: last[0], cy: last[1], r: 4 }, svg);
    }

    // hover, touch and arrow keys
    const cross = el("line", { class: "cross", y1: top, y2: height - bottom, visibility: "hidden" }, svg);
    const tooltip = document.getElementById("tooltip");
    let index = rows.length - 1;
    function show(i, clientX, clientY) {
      index = Math.max(0, Math.min(rows.length - 1, i));
      const row = rows[index];
      cross.setAttribute("x1", x(row.ms));
      cross.setAttribute("x2", x(row.ms));
      cross.setAttribute("visibility", "visible");
      tooltip.replaceChildren();
      const when = document.createElement("div");
      when.className = "dim";
      when.textContent = new Date(row.ms).toLocaleString([], {
        day: "numeric", month: "short", hour: "2-digit", minute: "2-digit", ...(spec.seconds ? { second: "2-digit" } : {}),
      });
      tooltip.appendChild(when);
      for (const s of spec.series) {
        const line = document.createElement("div");
        const swatch = document.createElement("span");
        swatch.className = `key ${s.cls}`;
        const value = document.createElement("b");
        const v = row[s.key];
        value.textContent = v === null || v === undefined ? "no data" : `${v.toFixed(spec.digits)} ${spec.unit}`;
        line.append(swatch, s.label, value);
        tooltip.appendChild(line);
      }
      tooltip.hidden = false;
      const box = tooltip.getBoundingClientRect();
      const px = clientX + 14 + box.width > innerWidth ? clientX - box.width - 14 : clientX + 14;
      tooltip.style.left = `${Math.max(4, px)}px`;
      tooltip.style.top = `${Math.max(4, clientY - box.height - 10)}px`;
    }
    const hide = () => { tooltip.hidden = true; cross.setAttribute("visibility", "hidden"); };
    // pointer position in chart units, kept inside the plot, and as a time
    const unitsAt = (event) => {
      const box = svg.getBoundingClientRect();
      return Math.max(left, Math.min(width - right, (event.clientX - box.left) / box.width * width));
    };
    const timeAt = (units) => range.from + (units - left) / (width - left - right) * span;
    const nearest = (event) => {
      const ms = timeAt(unitsAt(event));
      let best = 0;
      for (let i = 1; i < rows.length; i++) if (Math.abs(rows[i].ms - ms) < Math.abs(rows[best].ms - ms)) best = i;
      return best;
    };
    const brush = el("rect", { class: "brush", y: top, height: height - top - bottom, visibility: "hidden" }, svg);
    let start = null;
    const endDrag = () => {
      start = null;
      dragging = false;
      brush.setAttribute("visibility", "hidden");
    };
    svg.addEventListener("pointermove", (e) => {
      show(nearest(e), e.clientX, e.clientY);
      if (start === null) return;
      const now = unitsAt(e);
      brush.setAttribute("x", Math.min(start, now));
      brush.setAttribute("width", Math.abs(now - start));
      brush.setAttribute("visibility", "visible");
    });
    svg.addEventListener("pointerdown", (e) => {
      show(nearest(e), e.clientX, e.clientY);
      if (!spec.onZoom || e.button !== 0) return;
      start = unitsAt(e);
      dragging = true;
      svg.setPointerCapture(e.pointerId);
    });
    svg.addEventListener("pointerup", (e) => {
      if (start === null) return;
      const first = start, last = unitsAt(e);
      endDrag();
      if (Math.abs(last - first) < 10) return;  // a tap, not a selection
      hide();
      spec.onZoom(timeAt(Math.min(first, last)), timeAt(Math.max(first, last)));
    });
    svg.addEventListener("pointercancel", endDrag);
    svg.addEventListener("lostpointercapture", endDrag);
    svg.addEventListener("pointerleave", hide);
    svg.addEventListener("blur", hide);
    svg.addEventListener("keydown", (e) => {
      if (e.key !== "ArrowLeft" && e.key !== "ArrowRight") return;
      e.preventDefault();
      const box = svg.getBoundingClientRect();
      const i = Math.max(0, Math.min(rows.length - 1, index + (e.key === "ArrowLeft" ? -1 : 1)));
      show(i, box.left + x(rows[i].ms) / width * box.width, box.top + 40);
    });
  }

  return { draw, dragging: () => dragging };
})();
