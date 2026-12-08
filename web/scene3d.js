// The node in 3D, built from the sizes in docs/mount.md (slightly enlarged where parts
// would be too small to see). Axes: x east, y up, z south; the pole stands at 0,0.
// The sunlight comes from the sun's real direction, so shadows move through the day.
"use strict";

const Field3D = (() => {
  const LIBS = [
    ["https://cdnjs.cloudflare.com/ajax/libs/three.js/r128/three.min.js",
      "sha384-CI3ELBVUz9XQO+97x6nwMDPosPR5XvsxW2ua7N1Xeygeh1IxtgqtCkGfQY9WWdHu"],
    ["https://cdn.jsdelivr.net/npm/three@0.128.0/examples/js/controls/OrbitControls.js",
      "sha384-wagZhIFgY4hD+7awjQjR4e2E294y6J2HSnd8eTNc15ZubTeQeVRZwhQJ+W6hnBsf"],
  ];

  // anchor: the part itself; push: where its tag prefers to sit, in screen pixels;
  // view: where the camera goes to look at it
  const PARTS = {
    panel: { name: "Solar panel", anchor: [0, 1.03, 0.25], push: [-80, -55], view: [0.9, 1.55, 1.35] },
    light: { name: "Light", anchor: [0, 1.24, -0.08], push: [40, -62], view: [0.8, 1.55, -0.85] },
    camera: { name: "Camera", anchor: [-0.03, 0.7, -0.135], push: [135, -45], view: [0.35, 0.85, -0.95], look: [0, 0.68, -0.08] },
    box: { name: "Enclosure", anchor: [0.08, 0.76, -0.08], push: [100, -100], view: [1.0, 0.95, -0.75], look: [0, 0.66, -0.08] },
    board: { name: "Controller + 4G", anchor: [0.04, 0.68, -0.08], push: [145, 12], view: [0.75, 0.8, -0.55], look: [0, 0.66, -0.08] },
    battery: { name: "Battery", anchor: [0, 0.55, -0.08], push: [120, 70], view: [0.8, 0.65, -0.5], look: [0, 0.58, -0.08] },
    air: { name: "Weather shield", anchor: [0.27, 0.43, 0], push: [-125, 22], view: [1.25, 0.7, 0.35], look: [0.2, 0.45, 0] },
    soil: { name: "Soil probe", anchor: [1.04, -0.2, 0.35], push: [-30, 66], view: [2.35, 0.35, 0.7], look: [0.8, -0.1, 0.3] },
  };
  const HOME = { position: [3.15, 1.7, 1.6], look: [0.2, 0.35, 0.08] };

  let loading = null;
  function load() {
    loading ||= LIBS.reduce((chain, [src, integrity]) => chain.then(() => new Promise((resolve, reject) => {
      const script = document.createElement("script");
      script.src = src;
      script.integrity = integrity;
      script.crossOrigin = "anonymous";
      script.onload = resolve;
      script.onerror = () => { script.remove(); reject(new Error("The 3D library did not load")); };
      document.head.appendChild(script);
    })), Promise.resolve()).catch((error) => { loading = null; throw error; });
    return loading;
  }

  let T, renderer, scene, camera, controls, host, tags, lines, onSelect;
  let sunLight, skyLight, groundTop, soilSides = [], crops = null, cropMonth = -1, cropData = [];
  let rain = null, flows = [], flowPath = null, rings = [], led = null, batteryFill = null, lensGlow = null;
  let active = false, tween = null, selected = null, data = null, xray = false, size = { w: 0, h: 0 };
  const materials = {};  // part id -> its materials, for highlighting
  const anchors = {};

  const material = (part, colour, extra = {}) => {
    const m = new T.MeshStandardMaterial({ color: colour, roughness: 0.55, metalness: 0.2, ...extra });
    if (part) (materials[part] ||= []).push(m);
    return m;
  };

  function mesh(geometry, mat, x, y, z, part, parent = scene) {
    const m = new T.Mesh(geometry, mat);
    m.position.set(x, y, z);
    m.castShadow = m.receiveShadow = true;
    if (part) m.userData.part = part;
    parent.add(m);
    return m;
  }
  const box = (w, h, d, mat, x, y, z, part, parent) => mesh(new T.BoxGeometry(w, h, d), mat, x, y, z, part, parent);
  const rod = (r, len, mat, x, y, z, part, parent, segments = 20) =>
    mesh(new T.CylinderGeometry(r, r, len, segments), mat, x, y, z, part, parent);

  function cable(points, colour, radius = 0.006) {
    const curve = new T.CatmullRomCurve3(points.map((p) => new T.Vector3(...p)), false, "catmullrom", 0.15);
    mesh(new T.TubeGeometry(curve, 60, radius, 8), material(null, colour, { roughness: 0.8 }), 0, 0, 0);
    return curve;
  }

  function texture(w, h, paint) {
    const c = document.createElement("canvas");
    c.width = w;
    c.height = h;
    paint(c.getContext("2d"), w, h);
    const t = new T.CanvasTexture(c);
    t.anisotropy = 4;
    return t;
  }

  // a block of earth cut out of the field, so the buried probe can be seen
  function buildGround() {
    const layers = texture(512, 128, (g, w, h) => {
      for (const [from, to, colour] of [[0, 0.1, "#4d3524"], [0.1, 0.45, "#6b4a30"], [0.45, 0.75, "#8a6240"], [0.75, 1, "#a07a52"]]) {
        g.fillStyle = colour;
        g.fillRect(0, from * h, w, (to - from) * h + 1);
      }
      let s = 5;
      const random = () => (s = (s * 16807) % 2147483647) / 2147483647;
      for (let i = 0; i < 900; i++) {
        g.fillStyle = random() < 0.5 ? "rgba(30,18,8,0.35)" : "rgba(235,205,165,0.28)";
        g.beginPath();
        g.ellipse(random() * w, random() * h, 1 + random() * 3, 1 + random() * 2, 0, 0, 7);
        g.fill();
      }
    });
    soilSides = [0, 1, 2, 3].map(() => new T.MeshStandardMaterial({ map: layers, roughness: 1 }));
    groundTop = new T.MeshStandardMaterial({ color: 0x6d5138, roughness: 1 });
    const under = new T.MeshStandardMaterial({ color: 0x3b2a1c, roughness: 1 });
    const [east, west, south, north] = soilSides;
    mesh(new T.BoxGeometry(2, 0.5, 2), [east, west, groundTop, under, south, north], 0, -0.25, 0);

    for (const [letter, x, z] of [["N", 0, -1.18], ["S", 0, 1.18], ["E", 1.18, -0.55], ["W", -1.18, 0]]) {
      const label = texture(64, 64, (g) => {
        g.fillStyle = "rgba(10,20,35,0.65)";
        g.beginPath();
        g.arc(32, 32, 28, 0, 7);
        g.fill();
        g.fillStyle = "#fff";
        g.font = "600 32px system-ui";
        g.textAlign = "center";
        g.textBaseline = "middle";
        g.fillText(letter, 32, 34);
      });
      const sprite = new T.Sprite(new T.SpriteMaterial({ map: label, depthWrite: false }));
      sprite.position.set(x, 0.02, z);
      sprite.scale.set(0.12, 0.12, 1);
      scene.add(sprite);
    }
  }

  function buildMount() {
    const steel = material(null, 0xc3ccd3, { metalness: 0.65, roughness: 0.35 });
    const alloy = material(null, 0xd5dade, { metalness: 0.5, roughness: 0.4 });
    rod(0.022, 1.55, steel, 0, 0.3, 0);                          // GI pipe
    rod(0.025, 0.012, material(null, 0x2b2f33), 0, 1.08, 0);     // end cap
    box(0.07, 0.4, 0.008, alloy, 0, 1.02, 0.031);                // head plate
    box(0.07, 0.42, 0.008, alloy, 0, 0.66, -0.027);              // box bar
    for (const y of [1.0, 0.9, 0.84, 0.48]) {
      const u = mesh(new T.TorusGeometry(0.028, 0.004, 8, 24), steel, 0, y, 0);
      u.rotation.x = Math.PI / 2;
    }
  }

  function buildPanel() {
    const cells = texture(300, 350, (g, w, h) => {
      g.fillStyle = "#dfe6ee";
      g.fillRect(0, 0, w, h);
      for (let c = 0; c < 4; c++) {
        for (let r = 0; r < 9; r++) {
          const shine = g.createLinearGradient(c * 73, r * 38, c * 73 + 66, r * 38 + 33);
          shine.addColorStop(0, "#16306e");
          shine.addColorStop(1, "#0b1c48");
          g.fillStyle = shine;
          g.fillRect(8 + c * 72, 6 + r * 38, 68, 34);
          g.fillStyle = "rgba(200,215,240,0.35)";
          for (const x of [24, 50]) g.fillRect(8 + c * 72 + x, 6 + r * 38, 1.5, 34);
        }
      }
    });
    const tilted = new T.Group();
    tilted.position.set(0, 1.14, 0.055);
    tilted.rotation.x = 35 * Math.PI / 180;
    scene.add(tilted);
    const glass = new T.MeshStandardMaterial({ map: cells, roughness: 0.18, metalness: 0.35, emissive: 0x000000 });
    (materials.panel ||= []).push(glass);
    box(0.37, 0.018, 0.43, material("panel", 0xcfd5da, { metalness: 0.7 }), 0, 0, 0.255, "panel", tilted);
    const face = mesh(new T.PlaneGeometry(0.35, 0.41), glass, 0, 0.0101, 0.255, "panel", tilted);
    face.rotation.x = -Math.PI / 2;
    box(0.06, 0.02, 0.06, material("panel", 0x222831), 0.03, -0.018, 0.25, "panel", tilted);
    box(0.012, 0.012, 0.42, material(null, 0xd5dade), 0, -0.022, 0.22, null, tilted);
  }

  function buildLight() {
    const shelf = material(null, 0xd5dade, { metalness: 0.5 });
    box(0.07, 0.006, 0.09, shelf, 0, 1.17, -0.04);
    box(0.1, 0.032, 0.066, material("light", 0xe9edf0), 0, 1.19, -0.08, "light");
    box(0.088, 0.012, 0.054, material("light", 0xbfe3ff, { transparent: true, opacity: 0.45, roughness: 0.05 }), 0, 1.212, -0.08, "light");
    lensGlow = new T.MeshBasicMaterial({ color: 0xfff2a8, transparent: true, opacity: 0 });
    mesh(new T.SphereGeometry(0.014, 16, 12), lensGlow, 0, 1.214, -0.08, "light");
    box(0.016, 0.004, 0.016, material("light", 0x4a2a66), 0, 1.207, -0.08, "light");
  }

  function buildEnclosure() {
    const shell = material("box", 0xdfe3e0, { roughness: 0.5, transparent: true, opacity: 1 });
    const body = box(0.17, 0.33, 0.1, shell, 0, 0.66, -0.081, "box");
    body.userData.shell = true;
    for (const y of [0.84, 0.48]) box(0.07, 0.03, 0.012, shell, 0, y, -0.037, "box");
    const edge = new T.LineSegments(new T.EdgesGeometry(body.geometry), new T.LineBasicMaterial({ color: 0x8b979c }));
    body.add(edge);

    // inside, roughly as in docs/diagrams (board upper right, cells low)
    const pcb = material("board", 0x1d5fa8);
    box(0.045, 0.16, 0.008, pcb, 0.042, 0.7, -0.08, "board");
    box(0.026, 0.035, 0.012, material("board", 0xb8c0c6, { metalness: 0.8 }), 0.042, 0.745, -0.087, "board");
    box(0.022, 0.022, 0.01, material("board", 0x20252b), 0.042, 0.7, -0.087, "board");
    box(0.06, 0.055, 0.01, material("battery", 0x15417a), -0.035, 0.685, -0.08, "battery");  // solar manager
    box(0.05, 0.03, 0.008, material("box", 0x2f8f5b), -0.035, 0.75, -0.08, "box");
    box(0.03, 0.02, 0.008, material("box", 0x7b3fb5), -0.045, 0.79, -0.08, "box");        // AHT20
    for (const x of [-0.048, 0, 0.048]) rod(0.019, 0.1, material("battery", 0x2c9d6a), x, 0.578, -0.081, "battery");
    batteryFill = mesh(new T.BoxGeometry(0.008, 0.1, 0.008), new T.MeshBasicMaterial({ color: 0x62ff9a }), 0.074, 0.578, -0.081, "battery");

    // camera behind a window on the north face
    const bezel = rod(0.026, 0.012, material("camera", 0x1b1f24, { metalness: 0.5 }), -0.03, 0.7, -0.137, "camera");
    bezel.rotation.x = Math.PI / 2;
    const lens = mesh(new T.SphereGeometry(0.015, 20, 14), material("camera", 0x0a1830, { roughness: 0.05, metalness: 0.9 }), -0.03, 0.7, -0.14, "camera");
    lens.scale.z = 0.6;

    led = mesh(new T.SphereGeometry(0.006, 10, 8), new T.MeshBasicMaterial({ color: 0x44ff66 }), 0.06, 0.805, -0.135, "board");
    for (let i = 0; i < 4; i++) rod(0.008, 0.025, material(null, 0x30363c), -0.054 + i * 0.036, 0.48, -0.085);

    for (let i = 0; i < 3; i++) {
      const ring = mesh(new T.TorusGeometry(0.1, 0.0035, 8, 48),
        new T.MeshBasicMaterial({ color: 0x7fd4ff, transparent: true, opacity: 0, depthWrite: false }), 0, 0.8, -0.09);
      ring.rotation.x = Math.PI / 2;
      ring.castShadow = ring.receiveShadow = false;
      rings.push(ring);
    }
  }

  function buildWeatherShield() {
    const white = material("air", 0xf6f8fa, { roughness: 0.7 });
    box(0.25, 0.012, 0.02, material(null, 0xd5dade), 0.14, 0.52, 0);
    for (let i = 0; i < 6; i++) {
      mesh(new T.CylinderGeometry(0.05, 0.068, 0.014, 28), white, 0.27, 0.505 - i * 0.027, 0, "air");
    }
    mesh(new T.CylinderGeometry(0.012, 0.056, 0.02, 28), white, 0.27, 0.527, 0, "air");
    rod(0.024, 0.12, material("air", 0x3b4750), 0.27, 0.43, 0, "air");
  }

  function buildSoilProbe() {
    const body = material("soil", 0x1c2126, { roughness: 0.4 });
    const prong = material("soil", 0xdfe6ea, { metalness: 0.85, roughness: 0.25 });
    box(0.05, 0.09, 0.09, body, 1.025, -0.16, 0.35, "soil");
    for (const z of [0.322, 0.35, 0.378]) rod(0.006, 0.1, prong, 1.025, -0.255, z, "soil", undefined, 10);
  }

  function buildCables() {
    flowPath = cable([[0.03, 0.99, 0.2], [0.02, 0.9, 0.045], [-0.035, 0.84, 0.02], [-0.06, 0.62, -0.01], [-0.054, 0.47, -0.085]], 0x2a2f35);
    cable([[-0.018, 0.47, -0.085], [-0.02, 0.2, -0.04], [-0.005, 0.015, -0.03], [0.55, 0.01, 0.16], [0.99, 0.008, 0.35], [1.012, -0.03, 0.35], [1.02, -0.115, 0.35]], 0x15191d, 0.007);
    cable([[0.018, 0.47, -0.085], [0.07, 0.4, -0.06], [0.2, 0.37, -0.01], [0.27, 0.38, 0]], 0x4a545c, 0.005);
    cable([[0.054, 0.47, -0.085], [0.11, 0.55, -0.07], [0.105, 0.92, -0.05], [0.035, 1.1, -0.06], [0.03, 1.175, -0.075]], 0x4a545c, 0.005);
    const spark = new T.MeshBasicMaterial({ color: 0xffd24a });
    for (let i = 0; i < 7; i++) {
      const dot = new T.Mesh(new T.SphereGeometry(0.011, 10, 8), spark);
      dot.visible = false;
      scene.add(dot);
      flows.push(dot);
    }
  }

  function buildRain() {
    const count = 500;
    const positions = new Float32Array(count * 6);
    for (let i = 0; i < count; i++) {
      const x = Math.random() * 2.6 - 1.3, y = Math.random() * 1.8, z = Math.random() * 2.6 - 1.3;
      positions.set([x, y, z, x, y + 0.055, z], i * 6);
    }
    const geometry = new T.BufferGeometry();
    geometry.setAttribute("position", new T.BufferAttribute(positions, 3));
    rain = new T.LineSegments(geometry, new T.LineBasicMaterial({ color: 0xbcd8ff, transparent: true, opacity: 0.65 }));
    rain.visible = false;
    scene.add(rain);
  }

  // the crop of the month, planted in rows around the node
  function plant(field, month) {
    if (month === cropMonth) return;
    cropMonth = month;
    if (crops) {
      scene.remove(crops);
      crops.geometry.dispose();
      crops.material.dispose();
    }
    const bare = field.crop === "bare";
    const geometry = field.crop === "soy" ? new T.IcosahedronGeometry(0.5, 0)
      : bare ? new T.DodecahedronGeometry(0.5, 0) : new T.ConeGeometry(0.5, 1, 4);
    geometry.translate(0, 0.45, 0);
    cropData = [];
    let s = 41;
    const random = () => (s = (s * 16807) % 2147483647) / 2147483647;
    for (let row = -0.9; row <= 0.91; row += field.crop === "soy" ? 0.2 : 0.15) {
      for (let along = -0.93; along <= 0.94; along += field.crop === "soy" ? 0.13 : 0.075) {
        const x = row + (random() - 0.5) * 0.04, z = along + (random() - 0.5) * 0.04;
        if (Math.hypot(x, z) < 0.3 || (x > 0.62 && Math.abs(z - 0.35) < 0.22)) continue;  // keep the node clear
        if (bare && random() < 0.6) continue;
        const tall = field.crop === "soy" ? 0.06 + 0.12 * field.height : bare ? 0.02 : 0.05 + 0.22 * field.height;
        const wide = field.crop === "soy" ? 0.09 * (0.5 + field.height) : bare ? 0.035 : 0.022;
        cropData.push({ x, z, tall: tall * (0.8 + random() * 0.4), wide: wide * (0.8 + random() * 0.4), turn: random() * 6.28 });
      }
    }
    crops = new T.InstancedMesh(geometry, new T.MeshStandardMaterial({
      color: new T.Color(bare ? field.soil : field.leaf), roughness: 0.9, flatShading: true }), cropData.length);
    crops.castShadow = field.height > 0.3;
    crops.receiveShadow = true;
    scene.add(crops);
    sway(0);
    groundTop.color.set(field.soil);
  }

  const dummy = {};
  function sway(time) {
    if (!crops) return;
    dummy.o ||= new T.Object3D();
    const o = dummy.o;
    const wind = data && data.sky ? Math.min(0.28, 0.015 + data.sky.wind * 0.006) : 0.04;
    cropData.forEach((c, i) => {
      o.position.set(c.x, 0, c.z);
      o.rotation.set(Math.sin(time * 1.7 + c.x * 4 + c.z * 3) * wind, c.turn, Math.cos(time * 1.3 + c.x * 3) * wind * 0.6);
      o.scale.set(c.wide, c.tall, c.wide);
      o.updateMatrix();
      crops.setMatrixAt(i, o.matrix);
    });
    crops.instanceMatrix.needsUpdate = true;
  }

  function light(sky) {
    const rad = Math.PI / 180;
    const body = sky.sun.el > -4 ? sky.sun : sky.moon.el > 5 ? sky.moon : { el: 60, az: 30 };
    const el = Math.max(body.el, 6) * rad, az = body.az * rad;
    sunLight.position.set(Math.sin(az) * Math.cos(el), Math.sin(el), -Math.cos(az) * Math.cos(el)).multiplyScalar(4);
    const day = Math.max(0, Math.min(1, (sky.sun.el + 6) / 24));
    const clear = 1 - 0.7 * sky.cloud / 100;
    const warm = Math.max(0, Math.min(1, 1 - sky.sun.el / 22));
    sunLight.color.set(0xffffff).lerp(new T.Color(0xff9a50), warm * day);
    sunLight.intensity = 0.45 + 0.85 * day * clear;
    if (sky.sun.el <= -4) sunLight.color.set(0xa9c0ff);  // moonlight, brighter than life so the node can be seen
    skyLight.color.set(0x93a9ea).lerp(new T.Color(0xdcecff), day);
    skyLight.groundColor.set(0x4a4f6a).lerp(new T.Color(0x8d7a5a), day);
    skyLight.intensity = 0.9 - 0.12 * day;
  }

  // ------------------------------------------------------------------ setup

  function create(element, select) {
    T = window.THREE;
    host = element;
    onSelect = select;
    renderer = new T.WebGLRenderer({ antialias: true, alpha: true });
    renderer.setPixelRatio(Math.min(devicePixelRatio || 1, 2));
    renderer.shadowMap.enabled = true;
    renderer.shadowMap.type = T.PCFSoftShadowMap;
    renderer.domElement.setAttribute("aria-label", "3D model of the field node. The same parts are listed as buttons below.");
    host.appendChild(renderer.domElement);

    scene = new T.Scene();
    camera = new T.PerspectiveCamera(36, 1, 0.05, 40);
    camera.position.set(...HOME.position);
    controls = new T.OrbitControls(camera, renderer.domElement);
    controls.target.set(...HOME.look);
    controls.enableDamping = true;
    controls.dampingFactor = 0.08;
    controls.enablePan = false;
    controls.minDistance = 0.55;
    controls.maxDistance = 6.5;
    controls.maxPolarAngle = Math.PI * 0.56;
    controls.autoRotateSpeed = 0.9;
    controls.addEventListener("start", () => { tween = null; });

    skyLight = new T.HemisphereLight(0xdcecff, 0x8d7a5a, 0.7);
    sunLight = new T.DirectionalLight(0xffffff, 1);
    sunLight.castShadow = true;
    sunLight.shadow.mapSize.set(2048, 2048);
    Object.assign(sunLight.shadow.camera, { left: -1.8, right: 1.8, top: 1.8, bottom: -1.8, near: 0.5, far: 9 });
    sunLight.shadow.bias = -0.0008;
    const fill = new T.DirectionalLight(0xbfd2ff, 0.18);
    fill.position.set(2, 1, -2);
    scene.add(skyLight, sunLight, fill);

    buildGround();
    buildMount();
    buildPanel();
    buildLight();
    buildEnclosure();
    buildWeatherShield();
    buildSoilProbe();
    buildCables();
    buildRain();

    lines = document.createElementNS("http://www.w3.org/2000/svg", "svg");
    lines.setAttribute("class", "leaders");
    lines.setAttribute("aria-hidden", "true");
    host.appendChild(lines);
    tags = {};
    for (const [id, part] of Object.entries(PARTS)) {
      const tag = document.createElement("button");
      tag.type = "button";
      tag.className = "tag";
      tag.addEventListener("click", () => onSelect(id));
      host.appendChild(tag);
      const line = document.createElementNS(lines.namespaceURI, "line");
      const dot = document.createElementNS(lines.namespaceURI, "circle");
      dot.setAttribute("r", "3.5");
      lines.append(line, dot);
      tags[id] = { tag, line, dot };
      anchors[id] = new T.Vector3(...part.anchor);
    }

    // a click on the model itself selects the part under the pointer
    const ray = new T.Raycaster();
    let down = null;
    renderer.domElement.addEventListener("pointerdown", (e) => { down = [e.clientX, e.clientY]; });
    renderer.domElement.addEventListener("pointerup", (e) => {
      if (!down || Math.hypot(e.clientX - down[0], e.clientY - down[1]) > 6) return;
      const r = renderer.domElement.getBoundingClientRect();
      ray.setFromCamera(new T.Vector2((e.clientX - r.left) / r.width * 2 - 1, -(e.clientY - r.top) / r.height * 2 + 1), camera);
      const hit = ray.intersectObjects(scene.children, true)
        .find((h) => h.object.userData.part && !(xray && h.object.userData.shell));
      if (hit) onSelect(hit.object.userData.part);
    });

    new ResizeObserver(resize).observe(host);
    resize();
  }

  function resize() {
    const w = host.clientWidth, h = host.clientHeight;
    if (!w || !h) return;
    const first = !size.w;
    size = { w, h };
    renderer.setSize(w, h, false);
    camera.aspect = w / h;
    camera.updateProjectionMatrix();
    lines.setAttribute("viewBox", `0 0 ${w} ${h}`);
    if (first) flyTo(selected, true);
  }

  function flyTo(id, at) {
    const part = PARTS[id];
    const look = new T.Vector3(...(part ? part.look || part.anchor : HOME.look));
    const from = new T.Vector3(...(part ? part.view : HOME.position));
    // a narrow screen needs to stand further back
    from.sub(look).multiplyScalar(Math.max(1, 1.2 / Math.max(camera.aspect, 0.5))).add(look);
    if (at) {
      camera.position.copy(from);
      controls.target.copy(look);
      tween = null;
    } else {
      tween = { from, look };
    }
  }

  // ------------------------------------------------------------------ frames

  const projected = {};
  function placeTags() {
    const narrow = size.w < 560;
    const list = [];
    for (const id of Object.keys(PARTS)) {
      const v = (projected[id] ||= new T.Vector3()).copy(anchors[id]).project(camera);
      const x = (v.x + 1) / 2 * size.w, y = (1 - v.y) / 2 * size.h;
      const shown = v.z < 1 && x > -20 && x < size.w + 20 && y > -20 && y < size.h + 20;
      const { tag, line, dot } = tags[id];
      tag.hidden = !shown;
      line.style.display = dot.style.display = shown ? "" : "none";
      if (!shown) continue;
      const w = tag.offsetWidth || 100, h = tag.offsetHeight || 34;
      const push = PARTS[id].push.map((p) => p * (narrow ? 0.55 : 1));
      list.push({ id, x, y, w, h, tx: x + push[0], ty: y + push[1] });
    }
    // nudge tags apart until none overlap
    for (let pass = 0; pass < 14; pass++) {
      for (let i = 0; i < list.length; i++) {
        for (let j = i + 1; j < list.length; j++) {
          const a = list[i], b = list[j];
          const overlapX = (a.w + b.w) / 2 + 6 - Math.abs(a.tx - b.tx);
          const overlapY = (a.h + b.h) / 2 + 4 - Math.abs(a.ty - b.ty);
          if (overlapX <= 0 || overlapY <= 0) continue;
          const shift = overlapY / 2 * (a.ty <= b.ty ? -1 : 1);
          a.ty += shift;
          b.ty -= shift;
        }
      }
      for (const t of list) {
        t.tx = Math.max(t.w / 2 + 4, Math.min(size.w - t.w / 2 - 4, t.tx));
        t.ty = Math.max(t.h / 2 + 4, Math.min(size.h - t.h / 2 - 4, t.ty));
      }
    }
    for (const t of list) {
      const { tag, line, dot } = tags[t.id];
      tag.style.transform = `translate(${Math.round(t.tx - t.w / 2)}px, ${Math.round(t.ty - t.h / 2)}px)`;
      line.setAttribute("x1", t.x);
      line.setAttribute("y1", t.y);
      line.setAttribute("x2", t.tx);
      line.setAttribute("y2", t.ty);
      dot.setAttribute("cx", t.x);
      dot.setAttribute("cy", t.y);
    }
  }

  let previous = 0, time = 0, request = 0;
  function frame(at) {
    if (!active) return;
    request = requestAnimationFrame(frame);
    if (document.hidden) return;
    // a frame can be stamped just before the loop was started: never step backwards
    const step = Math.max(0, Math.min(0.05, (at - previous) / 1000 || 0.016));
    previous = at;
    const moving = Sky.motion();
    if (moving) time += step;

    if (tween) {
      const k = 1 - Math.pow(0.004, step);
      camera.position.lerp(tween.from, k);
      controls.target.lerp(tween.look, k);
      if (camera.position.distanceTo(tween.from) < 0.01) tween = null;
    }
    controls.update();
    if (moving) sway(time);

    if (data && data.sky) {
      if (rain.visible && moving) {
        const p = rain.geometry.attributes.position;
        for (let i = 0; i < p.count; i += 2) {
          let y = p.getY(i) - step * 2.6;
          if (y < 0) y = 1.8;
          p.setY(i, y);
          p.setY(i + 1, y + 0.055);
        }
        p.needsUpdate = true;
      }
      const charging = (data.values && data.values.solar_ma > 20) || false;
      flows.forEach((dot, i) => {
        dot.visible = charging && moving;
        if (dot.visible) flowPath.getPointAt((time * 0.22 + i / flows.length) % 1, dot.position);
      });
      rings.forEach((ring, i) => {
        const t = (time * 0.45 + i / rings.length) % 1;
        ring.scale.setScalar(0.5 + t * 2.4);
        ring.position.y = 0.84 + t * 0.12;
        ring.material.opacity = data.heard && moving ? (1 - t) * 0.65 : 0;
      });
      led.visible = data.heard && time % 2 < 1.4;
    }

    renderer.render(scene, camera);
    placeTags();
  }

  // ------------------------------------------------------------------ public

  return {
    load,
    create,
    ready: () => Boolean(renderer),
    // values: newest record; tags: {part: {value, status}}; sky: Sky.now(); heard: recently online
    update(next) {
      data = next;
      if (!renderer || !next.sky) return;
      light(next.sky);
      plant(next.sky.field, next.sky.month);
      rain.visible = next.sky.rain > 0;
      const v = next.values || {};
      const wet = v.soil_moisture_pct === null || v.soil_moisture_pct === undefined ? 20 : v.soil_moisture_pct;
      const shade = Math.max(0.45, 1.15 - wet / 80);  // wetter soil looks darker
      for (const side of soilSides) side.color.setScalar(shade);
      const charge = Math.max(0.04, Math.min(1, (v.pack_pct ?? 0) / 100));
      batteryFill.scale.y = charge;
      batteryFill.position.y = 0.528 + 0.05 * charge;
      batteryFill.material.color.set(charge > 0.5 ? 0x62ff9a : charge > 0.2 ? 0xffc34d : 0xff5a52);
      batteryFill.visible = v.pack_pct !== null && v.pack_pct !== undefined;
      lensGlow.opacity = v.lux > 1 ? Math.min(0.85, Math.log10(v.lux) / 6) : 0;
      for (const [id, { tag }] of Object.entries(tags)) {
        const info = next.tags[id] || {};
        const name = document.createElement("b");
        name.textContent = PARTS[id].name;
        const value = document.createElement("span");
        value.textContent = info.value || "—";
        const mark = document.createElement("i");
        mark.className = `led ${info.status || "unknown"}`;
        mark.title = info.status === "ok" ? "Reading" : info.status === "bad" ? "Not reading" : "No data";
        tag.replaceChildren(mark, name, value);
      }
    },
    select(id) {
      selected = id;
      if (!renderer) return;
      for (const [part, list] of Object.entries(materials)) {
        for (const m of list) if (m.emissive) m.emissive.set(part === id ? 0x2a6a55 : 0x000000);
      }
      for (const [part, { tag }] of Object.entries(tags)) tag.classList.toggle("on", part === id);
      if (id === "board" || id === "battery") this.setXray(true);
      flyTo(id);
    },
    setXray(on) {
      xray = on;
      if (!renderer) return;
      for (const m of materials.box) {
        if (!m.transparent) continue;
        m.opacity = on ? 0.16 : 1;
        m.depthWrite = !on;
        m.needsUpdate = true;
      }
    },
    xray: () => xray,
    setSpin(on) { if (controls) controls.autoRotate = on; },
    setActive(on) {
      if (!renderer || on === active) { active = on && Boolean(renderer); return; }
      active = on;
      cancelAnimationFrame(request);  // never two loops at once
      if (on) { previous = performance.now(); request = requestAnimationFrame(frame); }
    },
    PARTS,
  };
})();
