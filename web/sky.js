// The living background: sky colour from the real height of the sun, sun and moon in
// their real places, clouds and rain from the weather, and a field that follows the
// farming year around Indore (wheat in winter, bare in summer, soybean in monsoon).
"use strict";

const Sky = (() => {
  const INDORE = { lat: 22.72, lon: 75.86 };  // used until the node has a position

  // by month, January first: the crop standing in the field
  const FIELD = [
    { crop: "wheat", name: "Wheat growing", leaf: "#4f9a46", soil: "#6d5138", height: 0.75 },
    { crop: "wheat", name: "Wheat in ear", leaf: "#7da83f", soil: "#6d5138", height: 1 },
    { crop: "wheat", name: "Wheat ripening", leaf: "#d6a93d", soil: "#7a5a3a", height: 1 },
    { crop: "stubble", name: "Stubble after harvest", leaf: "#c9a25c", soil: "#98714a", height: 0.2 },
    { crop: "bare", name: "Fields resting", leaf: "#a98a58", soil: "#a2764c", height: 0 },
    { crop: "bare", name: "Waiting for rain", leaf: "#8f8a4e", soil: "#8b6444", height: 0 },
    { crop: "soy", name: "Soybean sown", leaf: "#57a33f", soil: "#4c3826", height: 0.35 },
    { crop: "soy", name: "Soybean growing", leaf: "#2f8a3a", soil: "#443222", height: 0.7 },
    { crop: "soy", name: "Soybean in pod", leaf: "#5d9338", soil: "#4c3826", height: 0.85 },
    { crop: "soy", name: "Soybean harvest", leaf: "#b99b3a", soil: "#6a4d32", height: 0.65 },
    { crop: "bare", name: "Wheat sowing", leaf: "#7f9a4a", soil: "#6a4c33", height: 0.1 },
    { crop: "wheat", name: "Young wheat", leaf: "#58a248", soil: "#694d35", height: 0.45 },
  ];
  const SEASONS = ["winter", "winter", "summer", "summer", "summer", "monsoon", "monsoon", "monsoon", "monsoon", "autumn", "autumn", "winter"];
  const SEASON_NAMES = { winter: "Winter", summer: "Summer", monsoon: "Monsoon", autumn: "Post-monsoon" };

  // sun elevation (degrees) -> sky colours: zenith, middle, horizon
  const KEYS = [
    [-18, "#050a1e", "#0a1330", "#14213f"],
    [-10, "#0b1540", "#1c2458", "#3a3368"],
    [-4, "#1e2f6c", "#55508c", "#c9647a"],
    [0, "#33559c", "#9a78a8", "#ff9560"],
    [6, "#4b86cc", "#a9c0e0", "#ffcf94"],
    [16, "#3f93e0", "#8cc4f0", "#dcefff"],
    [60, "#1f78d6", "#6ab4f0", "#c8e8ff"],
  ];

  const hex = (c) => [1, 3, 5].map((i) => parseInt(c.slice(i, i + 2), 16));
  const rgb = (c, a = 1) => `rgba(${c.map(Math.round).join(",")},${a})`;
  const mix = (a, b, t) => a.map((v, i) => v + (b[i] - v) * t);
  const clamp = (v, lo = 0, hi = 1) => Math.max(lo, Math.min(hi, v));

  function skyColours(el) {
    let i = 1;
    while (i < KEYS.length - 1 && el > KEYS[i][0]) i++;
    const [a, b] = [KEYS[i - 1], KEYS[i]];
    const t = clamp((el - a[0]) / (b[0] - a[0]));
    return [1, 2, 3].map((n) => mix(hex(a[n]), hex(b[n]), t));
  }

  // a repeatable random number generator, so the landscape stays put between redraws
  function seeded(seed) {
    let s = seed;
    return () => (s = (s * 16807) % 2147483647) / 2147483647;
  }

  let canvas, ctx, back, land, width = 0, height = 0, scale = 1;
  const input = { lat: INDORE.lat, lon: INDORE.lon, weather: null, preview: null };
  let now = null;  // what is being shown
  const listeners = [];
  let stars = [], clouds = [], drops = [], motes = [], flash = 0, nextFlash = 0;
  let sprites = [], spriteTint = "";
  const calm = matchMedia("(prefers-reduced-motion: reduce)");
  let animate = !calm.matches;

  // ------------------------------------------------------------------ state

  function compute() {
    const preview = input.preview;
    let date = new Date();
    if (preview) {
      date = new Date(date.getFullYear(), preview.month, preview.month === date.getMonth() ? date.getDate() : 15);
      date.setHours(Math.floor(preview.hour), Math.round((preview.hour % 1) * 60), 0, 0);
    }
    const sun = Astro.sun(date, input.lat, input.lon);
    const moon = Astro.moon(date, input.lat, input.lon);
    const live = input.weather && input.weather.current;
    let kind = "clear", cloud = 10, rain = 0, wind = 6;
    if (live) {
      kind = Weather.describe(live.weather_code).kind;
      cloud = live.cloud_cover;
      rain = live.precipitation;
      wind = live.wind_speed_10m;
    }
    if (preview && preview.weather !== "live") {
      kind = preview.weather;
      cloud = { clear: 4, partly: 45, cloudy: 95, fog: 60, drizzle: 75, rain: 90, storm: 100 }[kind] ?? 20;
      rain = { drizzle: 0.3, rain: 2, storm: 7 }[kind] ?? 0;
      wind = kind === "storm" ? 35 : 8;
    }
    if (kind === "drizzle" || kind === "rain" || kind === "storm") rain = Math.max(rain, kind === "drizzle" ? 0.2 : 0.8);
    const phase = sun.el > 10 ? "day" : sun.el > -2 ? "golden" : sun.el > -11 ? "dusk" : "night";
    const month = date.getMonth();
    return {
      date, lat: input.lat, lon: input.lon, sun, moon, phase, month,
      season: SEASONS[month], seasonName: SEASON_NAMES[SEASONS[month]], field: FIELD[month],
      kind, cloud, rain, wind, morning: sun.az < 180, preview: Boolean(preview),
    };
  }

  // ----------------------------------------------------------------- layers

  const layer = () => {
    const c = document.createElement("canvas");
    c.width = canvas.width;
    c.height = canvas.height;
    const g = c.getContext("2d");
    g.scale(scale, scale);
    return [c, g];
  };

  // screen position for a body in the sky: the view looks south, east on the left
  const place = (body) => ({
    x: width * clamp(0.5 + (body.az - 180) / 250, 0.05, 0.95),
    y: height * 0.74 - clamp(body.el / 80, -0.2, 1) * height * 0.66,
  });

  const murk = () => clamp((now.cloud - 35) / 65) * 0.75 + (now.rain > 0 ? 0.12 : 0) + (now.kind === "storm" ? 0.13 : 0);
  const daylight = () => clamp((now.sun.el + 6) / 20);

  function paintSky() {
    const [c, g] = layer();
    let colours = skyColours(now.sun.el);
    if (now.sun.el > -4 && now.sun.el < 10 && !now.morning) {
      // evenings burn a little redder than mornings
      colours = [colours[0], mix(colours[1], [190, 90, 140], 0.25), mix(colours[2], [255, 110, 60], 0.3)];
    }
    const grey = mix([22, 28, 44], [138, 152, 170], daylight());
    colours = colours.map((col, i) => mix(col, i === 2 ? mix(grey, [255, 255, 255], 0.12) : grey, murk()));
    // the season's light: summer dust bleaches the horizon, winter adds a pale haze
    const haze = { summer: [[236, 208, 160], 0.38], winter: [[222, 230, 238], 0.22], monsoon: [[150, 180, 200], 0.12], autumn: [[255, 230, 190], 0.1] }[now.season];
    colours[2] = mix(colours[2], haze[0], haze[1] * daylight());
    colours[1] = mix(colours[1], haze[0], haze[1] * 0.35 * daylight());

    const sky = g.createLinearGradient(0, 0, 0, height * 0.82);
    sky.addColorStop(0, rgb(colours[0]));
    sky.addColorStop(0.55, rgb(colours[1]));
    sky.addColorStop(1, rgb(colours[2]));
    g.fillStyle = sky;
    g.fillRect(0, 0, width, height);

    if (now.sun.el > -6) {
      const { x, y } = place(now.sun);
      const warm = clamp(1 - now.sun.el / 25);
      const core = mix([255, 250, 225], [255, 140, 60], warm);
      const strength = (1 - murk()) * clamp((now.sun.el + 6) / 8);
      const reach = Math.max(width, height) * (0.38 + warm * 0.2);
      const glow = g.createRadialGradient(x, y, 0, x, y, reach);
      glow.addColorStop(0, rgb(core, 0.85 * strength));
      glow.addColorStop(0.12, rgb(core, 0.34 * strength));
      glow.addColorStop(1, rgb(core, 0));
      g.fillStyle = glow;
      g.fillRect(0, 0, width, height);
      const r = Math.min(width, height) * 0.045 + 8;
      g.fillStyle = rgb(mix(core, [255, 255, 255], 0.5), clamp(strength * 1.3));
      g.beginPath();
      g.arc(x, y, r, 0, Math.PI * 2);
      g.fill();
    }
    if (now.moon.el > -2 && now.sun.el < 4) paintMoon(g);
    return c;
  }

  function paintMoon(g) {
    const { x, y } = place(now.moon);
    const r = Math.min(width, height) * 0.028 + 9;
    const seen = (1 - murk()) * clamp((4 - now.sun.el) / 8);
    const full = (1 - Math.cos(now.moon.phase * 2 * Math.PI)) / 2;
    const glow = g.createRadialGradient(x, y, r, x, y, r * 7);
    glow.addColorStop(0, `rgba(200,215,255,${0.3 * full * seen})`);
    glow.addColorStop(1, "rgba(200,215,255,0)");
    g.fillStyle = glow;
    g.fillRect(x - r * 7, y - r * 7, r * 14, r * 14);
    g.save();
    g.translate(x, y);
    g.globalAlpha = seen;
    g.fillStyle = "rgba(255,255,255,0.08)";
    g.beginPath();
    g.arc(0, 0, r, 0, Math.PI * 2);
    g.fill();
    // lit part: one half circle plus a half ellipse for the line between light and dark
    const waxing = now.moon.phase < 0.5;
    const bulge = Math.cos(now.moon.phase * 2 * Math.PI) * r;
    g.scale(waxing ? 1 : -1, 1);
    g.fillStyle = "#f2f0e4";
    g.beginPath();
    g.arc(0, 0, r, -Math.PI / 2, Math.PI / 2);
    g.ellipse(0, 0, Math.abs(bulge), r, 0, Math.PI / 2, -Math.PI / 2, bulge > 0);
    g.fill();
    g.restore();
  }

  // far hills, trees and the field in the foreground, lit by the time of day
  function paintLand() {
    const [c, g] = layer();
    const random = seeded(7);
    const light = 0.2 + 0.8 * daylight();
    const night = [10, 18, 42];
    const warm = clamp(1 - Math.abs(now.sun.el - 3) / 10) * 0.28;
    const lit = (colour, depth = 0) => {
      let v = mix(night, hex(colour), light);
      v = mix(v, [255, 140, 80], warm * 0.5);
      return rgb(mix(v, skyColours(now.sun.el)[2], depth));
    };
    const horizon = height * 0.8;
    const ridge = (base, rise, colour, depth, step) => {
      g.fillStyle = lit(colour, depth);
      g.beginPath();
      g.moveTo(0, height);
      g.lineTo(0, base);
      for (let x = 0; x <= width + step; x += step) g.quadraticCurveTo(x - step / 2, base - random() * rise, x, base - random() * rise * 0.4);
      g.lineTo(width, height);
      g.fill();
    };
    const green = { monsoon: "#2f7040", winter: "#4b7358", autumn: "#6f7442", summer: "#8d7650" }[now.season];
    ridge(horizon - height * 0.035, height * 0.075, green, 0.55, 190);
    ridge(horizon - height * 0.008, height * 0.04, green, 0.28, 130);

    for (let i = 0; i < 9; i++) {  // trees on the field's far edge
      const x = random() * width, size = 7 + random() * 12;
      g.fillStyle = lit(now.season === "summer" ? "#5d6a3a" : "#2c5a38", 0.14);
      g.fillRect(x - 1.5, horizon - size, 3, size + 4);
      for (let k = 0; k < 5; k++) {
        g.beginPath();
        g.arc(x + (random() - 0.5) * size, horizon - size - random() * size * 0.7, size * (0.45 + random() * 0.25), 0, Math.PI * 2);
        g.fill();
      }
    }

    const field = now.field;
    const ground = g.createLinearGradient(0, horizon, 0, height);
    ground.addColorStop(0, lit(field.soil, 0.25));
    ground.addColorStop(1, lit(field.soil));
    g.fillStyle = ground;
    g.fillRect(0, horizon, width, height - horizon);

    // crop rows running to a vanishing point
    const vanish = width * 0.5;
    for (let row = -14; row <= 14; row++) {
      for (let k = 0; k < 26; k++) {
        const t = ((k + random() * 0.8) / 26) ** 1.8;  // 0 far, 1 near
        const y = horizon + t * (height - horizon) + 2;
        const x = vanish + row * (14 + t * width * 0.11) + (random() - 0.5) * 6 * t;
        if (x < -20 || x > width + 20) continue;
        const tall = (4 + t * height * 0.06) * field.height;
        if (field.crop === "wheat" || field.crop === "stubble") {
          g.strokeStyle = lit(field.leaf, 0.2 * (1 - t));
          g.lineWidth = 1 + t * 1.2;
          for (let blade = -2; blade <= 2; blade++) {
            g.beginPath();
            g.moveTo(x + blade * 2 * t, y);
            g.quadraticCurveTo(x + blade * 3 * t, y - tall * 0.6, x + blade * 6 * t + (random() - 0.5) * 4, y - tall * (0.8 + random() * 0.3));
            g.stroke();
          }
        } else if (field.crop === "soy") {
          g.fillStyle = lit(field.leaf, 0.2 * (1 - t));
          for (let leaf = 0; leaf < 5; leaf++) {
            g.beginPath();
            g.ellipse(x + (random() - 0.5) * tall, y - random() * tall * 0.8, tall * 0.28 + 1, tall * 0.16 + 1, random() * 3, 0, Math.PI * 2);
            g.fill();
          }
        } else {
          g.fillStyle = lit(random() < 0.3 ? field.leaf : "#c39a6c", 0.2 * (1 - t));
          g.fillRect(x, y, 2 + t * 4, 1 + t * 2);
        }
      }
    }
    return c;
  }

  function buildSprites(tint) {
    const random = seeded(11);
    sprites = [0, 1, 2, 3].map(() => {
      const c = document.createElement("canvas");
      c.width = 360;
      c.height = 180;
      const g = c.getContext("2d");
      for (let i = 0; i < 34; i++) {
        const x = 60 + random() * 240;
        const r = 18 + random() * 36 * (1 - Math.abs(x - 180) / 170);
        const y = 120 - random() * 46 * (1 - Math.abs(x - 180) / 150);
        const puff = g.createRadialGradient(x, y - r * 0.2, 0, x, y, r);
        puff.addColorStop(0, rgb(tint[0], 0.8));
        puff.addColorStop(0.6, rgb(mix(tint[0], tint[1], 0.5), 0.45));
        puff.addColorStop(1, rgb(tint[1], 0));
        g.fillStyle = puff;
        g.beginPath();
        g.arc(x, y, r, 0, Math.PI * 2);
        g.fill();
      }
      return c;
    });
  }

  function cloudTint() {
    const day = daylight();
    let top = mix([70, 84, 122], [255, 255, 255], day);
    let under = mix([30, 40, 70], [196, 214, 236], day);
    if (now.sun.el > -5 && now.sun.el < 10) {
      top = mix(top, [255, 190, 140], 0.6);
      under = mix(under, [180, 100, 130], 0.55);
    }
    const dull = clamp((murk() - 0.25) * 1.6);
    top = mix(top, mix([52, 62, 86], [176, 186, 200], day), dull);
    under = mix(under, mix([24, 30, 48], [108, 120, 140], day), dull);
    return [top, under];
  }

  function scatter() {
    const random = seeded(23);
    stars = Array.from({ length: Math.min(260, Math.round(width * height / 5200)) }, () => ({
      x: random() * width, y: random() * height * 0.74, r: 0.4 + random() * 1.2, p: random() * 6.28, s: 0.5 + random() * 1.5,
    }));
    const many = Math.round(clamp(now.cloud / 100) * 16);
    clouds = Array.from({ length: many }, (_, i) => ({
      x: random() * (width + 400) - 200, y: height * (0.01 + random() * 0.4), size: 0.55 + random() * 1.1,
      speed: 0.4 + random() * 0.8, sprite: i % 4, alpha: 0.5 + random() * 0.45,
    }));
    const heavy = now.rain > 0 ? Math.min(420, 90 + now.rain * 90) * Math.min(1, width / 900 + 0.35) : 0;
    drops = Array.from({ length: Math.round(heavy) }, () => ({ x: random() * width * 1.2, y: random() * height, s: 0.7 + random() * 0.7 }));
    const specks = now.phase === "night" && now.season === "monsoon" ? 26 : now.season === "summer" && now.phase === "day" ? 40 : 0;
    motes = Array.from({ length: specks }, () => ({ x: random() * width, y: height * (0.55 + random() * 0.42), p: random() * 6.28 }));
  }

  // ------------------------------------------------------------------ frames

  let last = 0, clock = 0;
  function draw(step) {
    clock += step;
    ctx.setTransform(1, 0, 0, 1, 0, 0);
    ctx.drawImage(back, 0, 0);
    ctx.scale(scale, scale);

    const dark = clamp((-now.sun.el - 3) / 9) * (1 - clamp(now.cloud / 100) * 0.9);
    if (dark > 0.02) {
      for (const s of stars) {
        ctx.fillStyle = `rgba(255,255,255,${dark * (0.55 + 0.45 * Math.sin(clock * s.s + s.p))})`;
        ctx.fillRect(s.x, s.y, s.r, s.r);
      }
    }
    for (const c of clouds) {
      c.x += step * c.speed * (4 + now.wind * 0.9);
      if (c.x > width + 220) c.x = -360 * c.size;
      ctx.globalAlpha = c.alpha;
      ctx.drawImage(sprites[c.sprite], c.x, c.y, 360 * c.size, 180 * c.size);
    }
    ctx.globalAlpha = 1;
    if (now.cloud > 80) {  // a closed overcast deck
      const deck = ctx.createLinearGradient(0, 0, 0, height * 0.6);
      deck.addColorStop(0, rgb(cloudTint()[1], (now.cloud - 80) / 40));
      deck.addColorStop(1, rgb(cloudTint()[1], 0));
      ctx.fillStyle = deck;
      ctx.fillRect(0, 0, width, height * 0.6);
    }

    // birds in the golden hour
    if (animate && now.phase === "golden" && now.rain === 0) {
      ctx.strokeStyle = "rgba(30,28,50,0.65)";
      ctx.lineWidth = 1.4;
      for (let i = 0; i < 7; i++) {
        const x = ((clock * 22 + i * 38) % (width + 300)) - 150;
        const y = height * 0.2 + (i % 3) * 18 + Math.sin(clock * 0.7 + i) * 10;
        const flap = Math.sin(clock * 6 + i) * 4;
        ctx.beginPath();
        ctx.moveTo(x - 7, y - flap);
        ctx.quadraticCurveTo(x - 3, y - 2, x, y + 1);
        ctx.quadraticCurveTo(x + 3, y - 2, x + 7, y - flap);
        ctx.stroke();
      }
    }

    ctx.setTransform(1, 0, 0, 1, 0, 0);
    ctx.drawImage(land, 0, 0);
    ctx.scale(scale, scale);

    // mist: fog from the weather, or the low morning haze of winter
    const mist = now.kind === "fog" ? 0.6 : now.season === "winter" && now.morning && now.sun.el > -6 && now.sun.el < 14 ? 0.28 : 0;
    if (mist) {
      const band = ctx.createLinearGradient(0, height * 0.5, 0, height);
      const tone = mix([60, 72, 105], [236, 240, 246], daylight());
      band.addColorStop(0, rgb(tone, 0));
      band.addColorStop(0.6, rgb(tone, mist + Math.sin(clock * 0.25) * 0.04));
      band.addColorStop(1, rgb(tone, mist * 0.5));
      ctx.fillStyle = band;
      ctx.fillRect(0, height * 0.5, width, height * 0.5);
    }

    if (drops.length) {
      const slant = Math.min(0.45, now.wind / 60);
      ctx.strokeStyle = `rgba(205,225,255,${now.phase === "night" ? 0.35 : 0.5})`;
      ctx.lineWidth = 1;
      ctx.beginPath();
      for (const d of drops) {
        d.y += step * 900 * d.s;
        d.x -= step * 900 * d.s * slant;
        if (d.y > height) { d.y = -20; d.x = Math.random() * width * 1.2; }
        ctx.moveTo(d.x, d.y);
        ctx.lineTo(d.x - 16 * slant * d.s, d.y + 16 * d.s);
      }
      ctx.stroke();
    }

    for (const m of motes) {
      const firefly = now.season === "monsoon";
      const x = m.x + Math.sin(clock * 0.4 + m.p) * 30;
      const y = m.y + Math.cos(clock * 0.55 + m.p * 2) * 14;
      ctx.fillStyle = firefly ? `rgba(215,255,120,${Math.max(0, Math.sin(clock * 2 + m.p * 3))})` : "rgba(255,225,170,0.4)";
      ctx.beginPath();
      ctx.arc(x, y, firefly ? 1.8 : 1.2, 0, Math.PI * 2);
      ctx.fill();
    }

    if (animate && now.kind === "storm") {
      if (clock > nextFlash) { flash = 1; nextFlash = clock + 5 + Math.random() * 9; }
      if (flash > 0.02) {
        ctx.fillStyle = `rgba(225,232,255,${flash * 0.45})`;
        ctx.fillRect(0, 0, width, height);
        flash *= Math.pow(0.02, step);
      }
    }
  }

  function frame(at) {
    if (!animate) return;
    requestAnimationFrame(frame);
    if (document.hidden || at - last < 33) return;
    draw(Math.min(0.1, (at - last) / 1000));
    last = at;
  }

  // Rebuild everything that depends on time, weather or window size.
  function refresh() {
    if (!canvas) return;
    now = compute();
    scale = Math.min(devicePixelRatio || 1, 1.5);
    width = innerWidth;
    height = Math.max(innerHeight, 480);
    canvas.width = Math.round(width * scale);
    canvas.height = Math.round(height * scale);
    back = paintSky();
    land = paintLand();
    const tint = cloudTint();
    const key = tint.map((c) => c.map((v) => Math.round(v / 12)).join()).join();
    if (key !== spriteTint) { buildSprites(tint); spriteTint = key; }
    scatter();
    draw(0);
    const root = document.documentElement;
    root.dataset.phase = now.phase;
    root.dataset.season = now.season;
    root.dataset.theme = now.phase === "day" || now.phase === "golden" ? "light" : "dark";
    for (const listener of listeners) listener(now);
  }

  function start(element) {
    canvas = element;
    ctx = canvas.getContext("2d");
    refresh();
    if (animate) requestAnimationFrame(frame);
    let waiting = 0, seen = innerWidth;
    addEventListener("resize", () => {
      // a phone's address bar changes only the height: leave the picture alone then
      if (innerWidth === seen && Math.abs(innerHeight - height) < 120) return;
      seen = innerWidth;
      clearTimeout(waiting);
      waiting = setTimeout(refresh, 200);
    });
    setInterval(() => { if (!document.hidden && !input.preview) refresh(); }, 60000);
    document.addEventListener("visibilitychange", () => { if (!document.hidden) refresh(); });
  }

  return {
    start,
    set(values) {
      Object.assign(input, values);
      refresh();
    },
    setMotion(on) {
      if (on === animate) return;
      animate = on;
      if (on) { last = 0; requestAnimationFrame(frame); }
    },
    motion: () => animate,
    now: () => now,
    onChange: (listener) => listeners.push(listener),
    INDORE,
  };
})();
