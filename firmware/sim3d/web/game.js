{
const $ = id => document.getElementById(id);
const clamp = (v, a, b) => Math.min(b, Math.max(a, v)), mix = (a, b, k) => a + (b - a) * k;
const calm = matchMedia("(prefers-reduced-motion: reduce)").matches;

// What run() in web3d.c returns, in order.
const FIELDS = ("x y z qw qx qy qz fx fy fz fqw fqx fqy fqz weapon rpm led speed hurtUs hurtThem time end stickX stickY move " +
  "off count dead bestHit worstHit pins a0 c0 d0 a1 c1 d1 a2 c2 d2").split(" ");
const TICKS = 2000, STEP = 4, TOUGH = 150, MATCH_S = 120;
const FOES = [
  { id: "vertical", kind: 1, name: "Vertical spinner", c: "#d4382c", dark: true },
  { id: "drum", kind: 6, name: "Drum", c: "#2f6fc4", dark: true },
  { id: "bar", kind: 5, name: "Horizontal bar", c: "#f0b62a" },
  { id: "wedge", kind: 4, name: "Wedge", c: "#e58ab0" },
  { id: "rammer", kind: 0, name: "Rammer", c: "#d9d3c4" },
];

/* ---------------------------------------------------------------- scene */

THREE.ColorManagement.legacyMode = false;      // treat "#rrggbb" as sRGB
const cv = $("view"), gl = new THREE.WebGLRenderer({ canvas: cv, antialias: true });
gl.outputEncoding = THREE.sRGBEncoding;
gl.toneMapping = THREE.ACESFilmicToneMapping;
gl.toneMappingExposure = .95;
gl.shadowMap.enabled = true;
gl.shadowMap.type = THREE.PCFSoftShadowMap;
const scene = new THREE.Scene();
scene.background = new THREE.Color("#1a1410");
scene.fog = new THREE.Fog("#1a1410", 4, 9);
const cam = new THREE.PerspectiveCamera(34, 1.6, .02, 30);
cam.up.set(0, 0, 1);

const paint = (color, rough = .6, metal = 0, more) => new THREE.MeshStandardMaterial({ color, roughness: rough, metalness: metal, ...more });
const add = (to, geo, mat, x = 0, y = 0, z = 0) => {
  const o = new THREE.Mesh(geo, mat);
  o.position.set(x, y, z); o.castShadow = o.receiveShadow = true; to.add(o); return o;
};
const box = (x, y, z) => new THREE.BoxGeometry(x, y, z);
const cyl = (r, h, axis, r2 = r, n = 48) => {
  const g = new THREE.CylinderGeometry(r2, r, h, n);
  if (axis === "z") g.rotateX(Math.PI / 2);
  if (axis === "x") g.rotateZ(Math.PI / 2);
  return g;
};
// A plate with softened edges: an outline in x and y, `h` thick, centred on z = 0.
const plate = (points, h, soft = .0015) => {
  const s = new THREE.Shape(points.map(p => new THREE.Vector2(...p)));
  const g = new THREE.ExtrudeGeometry(s, { depth: h - 2 * soft, bevelThickness: soft, bevelSize: soft, bevelOffset: -soft, bevelSegments: 2 });
  return g.translate(0, 0, soft - h / 2);
};
const canvas = (w, h, draw) => {
  const c = document.createElement("canvas"); c.width = w; c.height = h; draw(c.getContext("2d"), w, h);
  const t = new THREE.CanvasTexture(c); t.encoding = THREE.sRGBEncoding; t.anisotropy = 8; return t;
};

{ // Something for the metal to reflect: a dark hall with strip lights.
  const hall = new THREE.Scene();
  hall.add(new THREE.Mesh(box(12, 12, 6), new THREE.MeshBasicMaterial({ color: "#3a322b", side: THREE.BackSide })));
  for (const [x, y, w, d] of [[-3, 0, .8, 8], [3, 0, .8, 8], [0, 4, 6, .6]]) {
    const o = new THREE.Mesh(box(w, d, .1), new THREE.MeshBasicMaterial({ color: new THREE.Color(9, 8.4, 7.4) }));
    o.position.set(x, y, 2.8); hall.add(o);
  }
  const make = new THREE.PMREMGenerator(gl);
  scene.environment = make.fromScene(hall, .03).texture;
  make.dispose();
}
scene.add(new THREE.HemisphereLight("#fff4e2", "#6b5138", .35));
const sun = new THREE.DirectionalLight("#fff1dc", 1.5);
sun.position.set(-.9, -.7, 2.6); sun.castShadow = true; sun.shadow.mapSize.set(2048, 2048);
Object.assign(sun.shadow.camera, { left: -1.4, right: 1.4, top: 1.4, bottom: -1.4, near: .5, far: 5 });
sun.shadow.bias = -.0004; sun.shadow.normalBias = .002;
scene.add(sun);

{ // The arena: 8 x 8 ft of scuffed plywood, steel kick plates and polycarbonate.
  let n = 7; const rnd = () => (n = n * 16807 % 2147483647) / 2147483647;
  const floor = canvas(2048, 2048, (g, w) => {
    for (let i = 0; i < 2; i++) for (let j = 0; j < 1; j++) {
      g.fillStyle = ["#a4855a", "#9b7c52"][i]; g.fillRect(i * w / 2, 0, w / 2, w);
    }
    for (let i = 0; i < 1500; i++) {       // grain
      const x = rnd() * w, y = rnd() * w, l = 80 + rnd() * 500;
      g.strokeStyle = `rgba(${rnd() < .5 ? "74,48,24" : "205,176,128"},${.05 + rnd() * .1})`; g.lineWidth = .6 + rnd() * 2.2;
      g.beginPath(); g.moveTo(x, y); g.bezierCurveTo(x + rnd() * 10 - 5, y + l / 3, x + rnd() * 10 - 5, y + l * .6, x, y + l); g.stroke();
    }
    g.lineWidth = 12; g.globalAlpha = .75;    // starting squares
    for (const [x, c] of [[-.9, "#b9d34c"], [.9, "#d8452f"]]) { g.strokeStyle = c; const p = (x / 2.44 + .5) * w, s = 116; g.strokeRect(p - s, w / 2 - s, 2 * s, 2 * s); }
    g.globalAlpha = 1;
    for (let i = 0; i < 260; i++) {        // tyre marks and gouges
      const x = rnd() * w, y = rnd() * w, r = 20 + rnd() * 110, a = rnd() * 6.3, dark = rnd() < .7;
      g.strokeStyle = dark ? `rgba(40,28,18,${.12 + rnd() * .3})` : `rgba(222,196,150,${.2 + rnd() * .35})`; g.lineWidth = dark ? 2 + rnd() * 9 : 1 + rnd() * 2;
      g.beginPath(); g.arc(x, y, r, a, a + .3 + rnd() * (dark ? 1.6 : .3)); g.stroke();
    }
    g.fillStyle = "#5b4428"; g.fillRect(w / 2 - 1.5, 0, 3, w);
    for (const x of [.03, .47, .53, .97]) for (let y = .04; y < 1; y += .115) { g.fillStyle = "#4a3820"; g.beginPath(); g.arc(x * w, y * w, 6, 0, 7); g.fill(); g.fillStyle = "#b9b4a8"; g.beginPath(); g.arc(x * w, y * w, 4, 0, 7); g.fill(); }
  });
  add(scene, new THREE.PlaneGeometry(2.44, 2.44), new THREE.MeshStandardMaterial({ map: floor, roughness: .72, envMapIntensity: .5 })).castShadow = false;
  add(scene, new THREE.PlaneGeometry(30, 30), paint("#2a211a", .9), 0, 0, -.12).castShadow = false;
  add(scene, box(2.6, 2.6, .1), paint("#3b2f25", .8), 0, 0, -.052);
  const kick = paint("#9a9c9b", .38, .85), rail = paint("#b9bbb8", .35, .8);
  const glass = new THREE.MeshStandardMaterial({ color: "#f4ead2", transparent: true, opacity: .07, roughness: .15, metalness: 0, envMapIntensity: 1.6, depthWrite: false });
  for (let i = 0; i < 4; i++) {
    const side = new THREE.Group(); side.rotation.z = i * Math.PI / 2; scene.add(side);
    add(side, box(2.5, .012, i === 2 ? .025 : .075), kick, 0, 1.226, i === 2 ? .012 : .037);
    if (i === 2) continue;       // the camera looks through this side
    const g = new THREE.PlaneGeometry(2.44, 1.15); g.rotateX(Math.PI / 2);
    add(side, g, glass, 0, 1.23, .64).castShadow = false;
    add(side, box(2.52, .04, .04), rail, 0, 1.25, 1.22).castShadow = false;
    if (i === 0) for (const x of [-1.25, 0, 1.25]) add(side, box(.04, .04, 1.22), rail, x, 1.25, .61).castShadow = false;
  }
  for (const [x, y, w] of [[-2.2, 2.9, 1.7], [0, 3.2, 1.7], [2.2, 2.9, 1.7]]) {     // lights over the crowd
    const o = add(scene, box(w, .07, .035), new THREE.MeshBasicMaterial({ color: "#fff3d6", fog: false }), x, y, 1.75); o.castShadow = false;
  }
}

/* ---------------------------------------------------------------- robots */

const unpack = (b64, Kind) => new Kind(Uint8Array.from(atob(b64), c => c.charCodeAt(0)).buffer);
const melty = new THREE.Group(), body = new THREE.Group(), whirl = new THREE.Group();
melty.add(body, whirl); scene.add(melty);
const SKIN = {
  frame: paint("#25272a", .8), steel: paint("#c3c7cb", .3, .9), tread: paint("#f07a22", .85),
  hub: paint("#34363a", .7), liner: paint("#7fb23c", .7), screw: paint("#b4b8bd", .35, .8),
};
for (const [name, [v, f]] of Object.entries(ROBOT)) {
  const g = new THREE.BufferGeometry();
  g.setAttribute("position", new THREE.BufferAttribute(Float32Array.from(unpack(v, Int16Array), n => n * 3e-6), 3));
  g.setIndex(new THREE.BufferAttribute(unpack(f, Uint16Array), 1));
  const flat = g.toNonIndexed(); flat.computeVertexNormals();
  add(body, flat, SKIN[name]);
}

{ // At speed the eye sees rings, not parts: photograph the top and average it round the circle.
  const N = 256, R = .092, eye = new THREE.OrthographicCamera(-R, R, R, -R, .1, 1), shot = new THREE.WebGLRenderTarget(N, N);
  const set = new THREE.Scene(), px = new Uint8Array(N * N * 4);
  eye.position.z = .5; set.environment = scene.environment; set.add(new THREE.HemisphereLight("#fff", "#999", 1), body);
  gl.setRenderTarget(shot); gl.setClearColor(0, 0); gl.clear(); gl.render(set, eye);
  gl.readRenderTargetPixels(shot, 0, 0, N, N, px); gl.setRenderTarget(null); melty.add(body); shot.dispose();
  const rings = Array.from({ length: N / 2 }, () => [0, 0, 0, 0, 0]);
  for (let y = 0; y < N; y++) for (let x = 0; x < N; x++) {
    const r = rings[Math.floor(Math.hypot(x - N / 2 + .5, y - N / 2 + .5))]; if (!r) continue;
    const i = 4 * (y * N + x); r[4]++;
    if (px[i + 3] > 128) { r[3]++; for (let k = 0; k < 3; k++) r[k] += px[i + k]; }
  }
  const spun = canvas(512, 512, g => {
    for (let i = N / 2 - 1; i > 0; i--) {
      const [a, b, c, n, all] = rings[i];
      g.beginPath(); g.arc(256, 256, (i + 1) * 2, 0, 7); g.arc(256, 256, Math.max(0, i * 2 - .5), 0, 7, true);
      if (n) { g.fillStyle = `rgba(${a / n},${b / n},${c / n},${n / all})`; g.fill(); }
    }
  });
  const face = z => add(whirl, new THREE.PlaneGeometry(2 * R, 2 * R), new THREE.MeshStandardMaterial({ map: spun, transparent: true, roughness: .55, metalness: .2, side: THREE.DoubleSide, depthWrite: false }), 0, 0, z);
  face(.0149).castShadow = false; face(-.0149).castShadow = false;
  const wall = SKIN.frame.clone(), steel = SKIN.steel.clone();
  add(whirl, new THREE.CylinderGeometry(.0745, .0745, .0285, 64, 1, true).rotateX(Math.PI / 2), wall);
  add(whirl, cyl(.078, .0048, "z", .078, 72), steel);
  const teeth = new THREE.RingGeometry(.078, .09, 72); 
  add(whirl, teeth, new THREE.MeshStandardMaterial({ color: "#dfe3e6", transparent: true, opacity: .28, side: THREE.DoubleSide, roughness: .4, metalness: .6, depthWrite: false })).castShadow = false;
}

// The heading light is a flash once a turn, which the eye joins into an arc on the rim.
const arc = new THREE.Group(); scene.add(arc);
{
  const glow = (r0, r1, wide, strength, z) => {
    const n = 40, g = new THREE.RingGeometry(r0, r1, n, 4, Math.PI / 2 - wide / 2, wide), p = g.attributes.position, c = [];
    for (let i = 0; i < p.count; i++) {
      const a = Math.abs(Math.atan2(p.getX(i), p.getY(i))) / (wide / 2), r = (Math.hypot(p.getX(i), p.getY(i)) - r0) / (r1 - r0);
      const k = strength * Math.max(0, 1 - a * a) * (1 - Math.abs(2 * r - 1) ** 3);
      c.push(k, k * .33, k * .03);
    }
    g.setAttribute("color", new THREE.Float32BufferAttribute(c, 3));
    const o = new THREE.Mesh(g, new THREE.MeshBasicMaterial({ vertexColors: true, blending: THREE.AdditiveBlending, transparent: true, depthWrite: false, toneMapped: false, side: THREE.DoubleSide }));
    o.position.z = z; arc.add(o);
  };
  glow(.056, .077, .95, 1.5, .0165);
  glow(.046, .092, 1.2, .35, .017);
}
// Where a person is pushing.
const push = add(scene, plate([[0, .032], [-.022, 0], [0, .009], [.022, 0]], .002, .0003), new THREE.MeshBasicMaterial({ color: "#1d150d", transparent: true, opacity: .7 }));
push.castShadow = false;

const steel = paint("#d5d9dc", .28, .9), black = paint("#1d1e20", .7), rubber = paint("#26231f", .95);
const foe = new THREE.Group(), weapon = new THREE.Group(), sweep = new THREE.Group(); scene.add(foe);
let wheels = [], flat = false, foeInfo = FOES[0];
const bolts = (g, at, z, axis = "z") => { for (const [x, y] of at) add(g, cyl(.0024, .002, axis, .0024, 12), steel, x, y, z); };
const both = f => { f(1); f(-1); };
const disc = (r, h, axis) => add(sweep, cyl(r, h, axis), new THREE.MeshStandardMaterial({ color: "#e4e7ea", transparent: true, opacity: .3, roughness: .3, metalness: .7, depthWrite: false })).castShadow = false;
const DRESS = {      // to the sizes in ../foes/*.xml
  vertical(g, w, c) {
    add(g, plate([[-.055, -.05], [.03, -.05], [.035, -.045], [.035, .045], [.03, .05], [-.055, .05]], .026), c, 0, 0, .001);
    add(g, plate([[-.05, -.04], [.012, -.04], [.012, .04], [-.05, .04]], .008), black, 0, 0, .017);
    bolts(g, [[-.045, -.035], [-.045, .035], [.006, -.035], [.006, .035]], .0215);
    both(s => {
      const arm = plate([[.0, -.012], [.04, -.012], [.068, .018], [.066, .03], [.054, .032], [.0, .014]], .008); arm.rotateX(Math.PI / 2);
      add(g, arm, c, 0, .031 * s, .001); add(g, cyl(.006, .004, "y"), steel, .06, .037 * s, .024);
      add(g, plate([[.03, -.003], [.082, -.003], [.082, .003], [.03, .003]], .004), steel, 0, .042 * s, -.016);
    });
    w.position.set(.06, 0, .024);
    const d = plate([...Array(40)].map((_, i) => { const a = i / 40 * 2 * Math.PI, t = i % 20; const r = t < 2 ? .04 : t < 4 ? .036 : .0305; return [r * Math.cos(a), r * Math.sin(a)]; }), .012);
    d.rotateX(Math.PI / 2); add(w, d, steel);
    for (let i = 0; i < 5; i++) { const a = i / 5 * 6.283; add(w, cyl(.0052, .0126, "y"), black, .019 * Math.cos(a), 0, .019 * Math.sin(a)); }
    disc(.04, .012, "y"); return -.045;
  },
  drum(g, w, c) {
    add(g, plate([[-.055, -.05], [.034, -.05], [.034, .05], [-.055, .05]], .028), c);
    add(g, plate([[-.05, -.043], [.026, -.043], [.026, .043], [-.05, .043]], .003), black, 0, 0, .0145);
    bolts(g, [[-.045, -.037], [-.045, .037], [.02, -.037], [.02, .037]], .0165);
    both(s => { const arm = plate([[.02, -.013], [.066, -.01], [.07, 0], [.064, .012], [.02, .014]], .01); arm.rotateX(Math.PI / 2); add(g, arm, c, 0, .044 * s, 0); add(g, cyl(.005, .003, "y"), steel, .058, .0505 * s, .001); });
    w.position.set(.058, 0, .001); add(w, cyl(.0155, .068, "y"), steel);
    both(s => add(w, box(.008, .026, .009), black, .0155 * s, .016 * s, 0));
    disc(.0195, .068, "y"); return -.045;
  },
  bar(g, w, c) {
    add(g, plate([[-.06, -.044], [-.054, -.05], [.004, -.05], [.015, -.03], [.015, .03], [.004, .05], [-.054, .05], [-.06, .044]], .029), c);
    both(s => { add(g, plate([[-.02, -.018], [.045, -.012], [.056, 0], [.045, .012], [-.02, .018]], .005), black, 0, 0, .0125 * s); add(g, cyl(.006, .003, "z"), steel, .045, 0, .0165 * s); });
    bolts(g, [[-.05, -.036], [-.05, .036], [-.004, -.036], [-.004, .036]], .0155);
    w.position.set(.045, 0, 0);
    add(w, plate([[-.065, -.009], [-.05, -.009], [0, -.012], [.05, -.007], [.065, -.009], [.065, .009], [.05, .009], [0, .012], [-.05, .007], [-.065, .009]], .006), steel);
    add(w, cyl(.011, .009, "z"), black); disc(.065, .006, "z"); return -.055;
  },
  wedge(g, w, c) {
    add(g, plate([[-.055, -.05], [.03, -.05], [.03, .05], [-.055, .05]], .029), c);
    add(g, plate([[-.05, -.043], [.022, -.043], [.022, .043], [-.05, .043]], .003), black, 0, 0, .015);
    const s = add(g, plate([[-.03, -.05], [.03, -.06], [.03, .06], [-.03, .05]], .003, .0006), steel, .052, 0, -.0035); s.rotation.y = .5236;
    both(k => bolts(s, [[-.022, .035 * k]], .002)); return -.045;
  },
  rammer(g, w, c) {
    add(g, plate([[-.055, -.05], [.06, -.05], [.075, -.036], [.075, .036], [.06, .05], [-.055, .05]], .029), c);
    add(g, plate([[-.05, -.04], [.05, -.04], [.05, .04], [-.05, .04]], .003), black, 0, 0, .015);
    add(g, plate([[.0, -.04], [.012, -.034], [.012, .034], [.0, .04]], .026), steel, .0655, 0, 0);
    bolts(g, [[-.044, -.034], [-.044, .034], [.044, -.034], [.044, .034]], .017); return -.045;
  },
};
function dress(info) {
  foeInfo = info;
  foe.clear(); weapon.clear(); sweep.clear(); wheels = [];
  weapon.position.set(0, 0, 0); weapon.rotation.set(0, 0, 0);
  const x = DRESS[info.id](foe, weapon, paint(info.c, .5)); flat = info.id === "bar";
  sweep.position.copy(weapon.position); foe.add(weapon, sweep);
  both(s => {
    const w = new THREE.Group(); w.position.set(x, .062 * s, 0); foe.add(w); wheels.push(w);
    add(w, cyl(.02, .015, "y"), rubber); add(w, cyl(.012, .0156, "y"), paint("#d8d2c2", .6));
    for (let i = 0; i < 3; i++) add(w, box(.018, .016, .003), black).rotation.y = i * Math.PI / 3;
  });
  const css = document.documentElement.style; css.setProperty("--them", info.c);
  $("foename").textContent = info.name; $("foeside").classList.toggle("light", !!info.dark);
}

/* ---------------------------------------------------------------- sparks and shake */

const SPARKS = 260, sparkAt = new Float32Array(SPARKS * 6), sparks = [];
const sparkGeo = new THREE.BufferGeometry(); sparkGeo.setAttribute("position", new THREE.BufferAttribute(sparkAt, 3).setUsage(THREE.DynamicDrawUsage));
const sparkLines = new THREE.LineSegments(sparkGeo, new THREE.LineBasicMaterial({ color: "#ffc35a", transparent: true, blending: THREE.AdditiveBlending, toneMapped: false }));
sparkLines.frustumCulled = false; scene.add(sparkLines);
let shake = 0;
function burst(x, y, z, joules) {
  for (let i = 0; i < Math.min(90, 6 + joules * 3); i++) {
    const a = Math.random() * 6.283, v = .6 + Math.random() * 3;
    if (sparks.length < SPARKS) sparks.push({ p: [x, y, z], v: [Math.cos(a) * v, Math.sin(a) * v, Math.random() * 2], t: .15 + Math.random() * .4 });
  }
}
function moveSparks(dt) {
  for (let i = sparks.length; i--;) {
    const s = sparks[i]; s.t -= dt; if (s.t <= 0) { sparks.splice(i, 1); continue; }
    s.v[2] -= 9.8 * dt; for (let k = 0; k < 3; k++) s.p[k] += s.v[k] * dt;
    if (s.p[2] < .002) { s.p[2] = .002; s.v[2] *= -.4; }
  }
  sparks.forEach((s, i) => { for (let k = 0; k < 3; k++) { sparkAt[6 * i + k] = s.p[k]; sparkAt[6 * i + 3 + k] = s.p[k] - s.v[k] * .012; } });
  sparkGeo.setDrawRange(0, sparks.length * 2); sparkGeo.attributes.position.needsUpdate = true;
}

/* ---------------------------------------------------------------- sound */

let ear = null;
const sound = {
  start() {
    if (ear) { ear.ctx.resume(); return; }
    try {
      const ctx = new AudioContext(), out = ctx.createGain(); out.connect(ctx.destination);
      const hum = (type, cut) => { const o = ctx.createOscillator(), f = ctx.createBiquadFilter(), g = ctx.createGain(); o.type = type; f.type = "lowpass"; f.frequency.value = cut; g.gain.value = 0; o.connect(f).connect(g).connect(out); o.start(); return { o, g }; };
      const noise = ctx.createBuffer(1, ctx.sampleRate / 2, ctx.sampleRate), d = noise.getChannelData(0);
      for (let i = 0; i < d.length; i++) d[i] = Math.random() * 2 - 1;
      ear = { ctx, out, noise, us: hum("sawtooth", 900), them: hum("triangle", 1600) };
    } catch { }
  },
  hum(rpm, spin) {
    if (!ear) return;
    const t = ear.ctx.currentTime, on = $("sound").checked ? 1 : 0;
    ear.out.gain.setTargetAtTime(on, t, .02);
    ear.us.o.frequency.setTargetAtTime(20 + rpm / 60 * 5.5, t, .03); ear.us.g.gain.setTargetAtTime(.05 * Math.min(1, rpm / 2500), t, .05);
    ear.them.o.frequency.setTargetAtTime(20 + spin * 260, t, .03); ear.them.g.gain.setTargetAtTime(.02 * Math.min(1, spin), t, .05);
  },
  hit(j) {
    if (!ear) return;
    const { ctx } = ear, t = ctx.currentTime, s = ctx.createBufferSource(), f = ctx.createBiquadFilter(), g = ctx.createGain();
    s.buffer = ear.noise; f.type = "bandpass"; f.frequency.value = 2600 - 40 * Math.min(40, j); f.Q.value = 1.2;
    g.gain.setValueAtTime(Math.min(.7, .08 + j * .02), t); g.gain.exponentialRampToValueAtTime(.001, t + .1 + Math.min(.35, j * .012));
    s.connect(f).connect(g).connect(ear.out); s.start(t); s.stop(t + .5);
  },
  beep(freq, long = .12) {
    if (!ear) return;
    const { ctx } = ear, t = ctx.currentTime, o = ctx.createOscillator(), g = ctx.createGain();
    o.type = "square"; o.frequency.value = freq; g.gain.setValueAtTime(.07, t); g.gain.setValueAtTime(.07, t + long); g.gain.linearRampToValueAtTime(0, t + long + .03);
    o.connect(g).connect(ear.out); o.start(t); o.stop(t + long + .05);
  },
};

/* ---------------------------------------------------------------- the match */

// menu, count (3, 2, 1), fight, after (both off, coasting), result
let phase = "menu", since = 0, sim = null, s = {}, paused = false, debt = 0, auto = false, called = "";
let film = [], bigAt = 0, reel = 0, best = { rpm: 0 }, endedAt = 0, seen = { us: 0, them: 0 }, foeUp = true, flipAt = -9, seed = 1 + Math.floor(Math.random() * 1e6);
const keys = new Set(); let drag = null, stick = { x: 0, y: 0, trim: 0 }, padFire = false;

const START = { x: -.9, y: 0, z: 0, qw: 1, qx: 0, qy: 0, qz: 0, fx: .9, fy: 0, fz: 0, fqw: 0, fqx: 0, fqy: 0, fqz: 1, weapon: 0, rpm: 0, led: 0, hurtUs: 0, hurtThem: 0, time: 0, end: 0, count: 0, dead: 0 };
const read = view => { FIELDS.forEach((k, i) => s[k] = view[i]); return s; };

function tally(id, won) {
  let book = {};
  try { book = JSON.parse(localStorage.getItem("melty-record")) || {}; } catch { }
  if (won !== undefined) { (book[id] ||= [0, 0])[won ? 0 : 1]++; try { localStorage.setItem("melty-record", JSON.stringify(book)); } catch { } }
  return book[id];
}
function menu() {
  phase = "menu"; since = 0; s = { ...START, z: .0205, fz: .0201 }; call("");
  $("menu").hidden = false; $("result").hidden = $("score").hidden = $("foot").hidden = true;
  $("foes").innerHTML = FOES.map(f => { const r = tally(f.id); return `<button type="button" data-v="${f.id}" style="--c:${f.c};--k:${f.dark ? "#fff" : "#1d150d"}" aria-pressed="${f === foeInfo}">${f.name}${r ? `<em>${r[0]} won, ${r[1]} lost</em>` : ""}</button>`; }).join("");
  driver(auto);
}
function driver(a) {
  auto = a; $("auto").textContent = a ? "Take over" : "Auto driver";
  for (const b of $("who").children) b.setAttribute("aria-pressed", (b.dataset.v === "auto") === a);
}
function begin() {
  if (!sim) return;
  sound.start(); document.activeElement?.blur();
  sim.start(foeInfo.id, foeInfo.kind, 13, +$("mu").value, +$("cut").checked, +$("hold").checked, ++seed);
  read(sim.run(1, 0, 0, 0, 0));
  phase = "count"; since = 0; film = []; best = { rpm: 0 }; bigAt = 0; seen = { us: 0, them: 0 }; foeUp = true; flipAt = -9; debt = 0; sparks.length = 0; called = "";
  $("menu").hidden = $("result").hidden = true; $("score").hidden = $("foot").hidden = false; pause(false);
}
function pause(p) { paused = p; $("pause").textContent = p ? "Resume" : "Pause"; if (ear) p ? ear.ctx.suspend() : ear.ctx.resume(); }

function call(text, small = "", beep = 0) {
  const now = small + "|" + text; if (now === called) return; called = now;
  const c = $("call"); c.textContent = text;
  if (small) { const e = document.createElement("small"); e.textContent = small; c.prepend(e); }
  c.classList.remove("pop"); if (text) { void c.offsetWidth; c.classList.add("pop"); }
  if (beep) sound.beep(beep, text === "Fight" ? .5 : .12);
}
const point = new THREE.Vector3();
function shout(x, y, z, text, color) {
  point.set(x, y, z).project(cam);
  const e = document.createElement("div"); e.className = "hit"; e.textContent = text; e.style.color = color; document.body.append(e);
  const px = clamp((point.x + 1) / 2 * innerWidth, 30, innerWidth - 60), py = (1 - point.y) / 2 * innerHeight - 40;
  e.animate([{ transform: `translate(${px}px,${py}px) scale(1.4)`, opacity: 1 }, { transform: `translate(${px}px,${py - 26}px)`, opacity: 1, offset: .25 }, { transform: `translate(${px}px,${py - 60}px)`, opacity: 0 }], { duration: 1100, easing: "ease-out" }).onfinish = () => e.remove();
}

function sticks() {
  const k = (...n) => n.some(q => keys.has(q)) ? 1 : 0;
  let x = k("d", "arrowright") - k("a", "arrowleft"), y = k("w", "arrowup") - k("s", "arrowdown"), trim = .6 * (k("e") - k("q"));
  const n = Math.hypot(x, y) || 1, gain = keys.has("shift") ? .4 : 1;
  x *= gain / n; y *= gain / n;
  if (drag) ({ x, y } = drag);
  let pad;
  try { pad = [...navigator.getGamepads()].find(p => p?.mapping === "standard"); } catch { }
  if (pad) {
    const [lx, , rx, ry] = pad.axes, fire = pad.buttons[0]?.pressed;
    if (Math.hypot(rx, ry) > .12) { x = rx; y = -ry; }
    if (Math.abs(lx) > .15) trim = lx;
    if (fire && !padFire && (phase === "menu" || phase === "result")) begin();
    padFire = fire;
  }
  return { x, y, trim };
}

// Run the physics for `dt` of match time, keeping every step for the replay.
let pace = 1;
function run(dt) {
  debt = Math.min(debt + dt * TICKS, 160);
  const start = performance.now();
  let asked = 0, done = 0;
  while (debt >= STEP) {
    debt -= STEP; asked++;
    if (performance.now() - start > 22) continue;      // a slow device gets slow motion
    done++;
    read(sim.run(STEP, auto ? 0 : stick.trim ? 1 : 2, stick.x, stick.y, stick.trim));
    if (phase === "fight" || since < .4) film.push(Object.values(s).slice(0, 17).concat(s.time));
    notice();
  }
  if (film.length > 6000) film.splice(0, 2000);
  if (asked) pace = mix(pace, done / asked, .05);
}
// Hits, as the damage totals move.
let open = null;
function notice() {
  const them = s.hurtThem - seen.them, us = s.hurtUs - seen.us;
  if (them > .05 || us > .05) {
    open ||= { them: 0, us: 0 }; open.them += them; open.us += us; open.t = s.time; seen.them = s.hurtThem; seen.us = s.hurtUs;
  } else if (them < 0 || us < 0) { seen.them = s.hurtThem; seen.us = s.hurtUs; }
  if (open && s.time - open.t > .04) {
    const { them, us, t } = open, j = Math.max(them, us), x = (s.x + s.fx) / 2, y = (s.y + s.fy) / 2; open = null;
    if (j >= 1) {
      burst(x, y, .03, j); sound.hit(j); shake = Math.max(shake, Math.min(1, j / 30));
      if (them >= 4) shout(x, y, .06, `${Math.round(them)} J`, "#dff07a");
      if (us >= 4) shout(s.x, s.y, .06, `${Math.round(us)} J`, "#ff8d7c");
      if (j >= 4) bigAt = t;
    }
  }
  best.rpm = Math.max(best.rpm, Math.abs(s.rpm));
  const up = 1 - 2 * (s.fqx ** 2 + s.fqy ** 2);
  if (foeUp ? up < -.7 : up > .7) { foeUp = !foeUp; if (!foeUp && s.time - flipAt > 1.5) { flipAt = s.time; shout(s.fx, s.fy, .1, "Flipped", "#f7f0df"); } }
}

const HOW = { 1: ["Knockout", 0], 2: ["Knockout", 1], 3: ["Knockout", 0], 4: ["Knockout", 1], 5: ["Judges’ decision", 1], 6: ["Judges’ decision", 0], 7: ["Tap out", 0], 8: ["Tap out", 1], 9: ["No contest", null] };
const clock = t => `${Math.floor(t / 60)}:${String(Math.floor(t % 60)).padStart(2, "0")}`;
function finish() {
  phase = "after"; since = 0; endedAt = s.time;
  const [how] = HOW[s.end], judged = s.end === 5 || s.end === 6;
  best = { ...best, end: s.end, dealt: s.hurtThem, taken: s.hurtUs, hit: s.bestHit, cards: [0, 1, 2].map(i => [s["d" + i], s["c" + i], s["a" + i]]) };
  call(judged ? "Time" : how); sound.beep(judged ? 330 : 520, .7);
}
function result() {
  phase = "result"; since = 0; reel = 0; call(""); document.querySelectorAll(".hit").forEach(e => e.remove());
  const [how, won] = HOW[best.end], judged = best.end === 5 || best.end === 6;
  if (won !== null) tally(foeInfo.id, !!won);
  $("won").textContent = won === null ? "No contest" : won ? (auto ? "The auto driver wins" : "You win") : `${foeInfo.name} wins`;
  const ours = best.cards.flat().reduce((a, b) => a + b, 0);
  $("how").textContent = judged ? `Judges’ decision, ${Math.max(ours, 51 - ours)} to ${Math.min(ours, 51 - ours)}` : won === null ? "The physics failed, so this one doesn’t count" : `${how} at ${clock(endedAt)}`;
  $("cards").hidden = !judged;
  $("cards").innerHTML = "<tr><th></th><th>Damage</th><th>Control</th><th>Aggression</th><th>You</th></tr>" + best.cards.map((c, i) => `<tr><td>Judge ${i + 1}</td>${c.map((n, k) => `<td>${n} of ${[6, 6, 5][k]}</td>`).join("")}<td>${c[0] + c[1] + c[2]} of 17</td></tr>`).join("");
  $("stats").innerHTML = [[`${Math.round(best.dealt)} J`, "damage done"], [`${Math.round(best.taken)} J`, "damage taken"], [`${Math.round(best.hit)} J`, "best hit"]].map(([n, t]) => `<div><b>${n}</b><span>${t}</span></div>`).join("");
  $("result").hidden = false; $("foot").hidden = true;
}

/* ---------------------------------------------------------------- drawing */

const qa = new THREE.Quaternion(), qb = new THREE.Quaternion(), up = new THREE.Vector3(), Z = new THREE.Vector3(0, 0, 1);
const look = new THREE.Vector3(0, 0, 0), eye = new THREE.Vector3(0, -2, 1.5), want = new THREE.Vector3(), wantEye = new THREE.Vector3();
let roll = 0, last = { x: 0, y: 0 }, lit = 0;
function fade(blur) {
  const on = blur > .02;
  whirl.visible = on; body.visible = blur < .98;
  for (const m of Object.values(SKIN)) { m.transparent = on; m.opacity = 1 - blur; m.depthWrite = !on || blur < .5; }
}
// `slow` is how fast it is being shown, which decides how much blurs.
function pose(p, slow, dt) {
  melty.position.set(p.x, p.y, p.z); melty.quaternion.set(p.qx, p.qy, p.qz, p.qw).normalize();
  foe.position.set(p.fx, p.fy, p.fz); foe.quaternion.set(p.fqx, p.fqy, p.fqz, p.fqw).normalize();
  weapon.rotation[flat ? "z" : "y"] = flat ? p.weapon : -p.weapon;
  fade(clamp((Math.abs(p.rpm) * slow - 350) / 700, 0, 1));

  up.set(0, 0, 1).applyQuaternion(melty.quaternion); if (up.z < 0) up.negate();
  arc.position.copy(melty.position); arc.quaternion.setFromUnitVectors(Z, up).multiply(qa.setFromAxisAngle(Z, p.led));
  lit = mix(lit, Math.abs(p.rpm) > 250 && phase !== "after" ? 1 : 0, Math.min(1, dt * 8)); arc.visible = lit > .02;
  for (const o of arc.children) o.material.opacity = lit;

  const h = 2 * Math.atan2(p.fqz, p.fqw), dx = p.fx - last.x, dy = p.fy - last.y; last = { x: p.fx, y: p.fy };
  if (Math.hypot(dx, dy) < .2) roll += (dx * Math.cos(h) + dy * Math.sin(h)) / .02;
  for (const w of wheels) w.rotation.y = roll;
}
let spinSeen = 0, wasWeapon = 0;
function weaponBlur(p, dt) {       // the angle wraps, so take the speed from the phase
  const turning = phase === "count" || phase === "menu" ? 0 : phase === "after" || s.dead === 2 ? 0 : p.count > 0 && !foeUp ? 0 : 1;
  spinSeen = mix(spinSeen, turning, Math.min(1, dt * (turning ? .9 : 1.6)));
}
// How far the picture's middle is moved, as a share of the screen, to clear the panel.
const aside = { x: 0, y: 0 }; let settled = false;
function shoot(dt, p) {
  const wide = cam.aspect, narrow = wide < 1 ? 1 / wide ** .8 : 1, mode = $("cam").value, panel = phase === "menu" || phase === "result";
  let ease = 5;
  if (phase === "menu") {
    const a = -1.25 + (calm ? 0 : .2 * Math.sin(since * .25)), d = .92 * narrow;
    want.set(0, 0, .01); wantEye.set(d * Math.cos(a), d * Math.sin(a), d * .5); ease = 8;
  } else {
    const dx = p.fx - p.x, dy = p.fy - p.y, far = Math.hypot(dx / Math.min(1.5, wide), dy);
    want.set((p.x + p.fx) / 2, (p.y + p.fy) / 2, .02);
    if (phase === "result") {
      const a = -Math.PI / 2 + .5 * Math.sin(since * .25), d = .6 * narrow + far * 1.5;
      wantEye.set(want.x + d * Math.cos(a), want.y + d * Math.sin(a), d * .55); ease = since < .05 ? 99 : 4;
    } else if (mode === "top") { want.set(0, 0, 0); wantEye.set(0, -.02, 4.6 * Math.max(1, 1 / wide)); }
    else if (mode === "wide") { want.set(0, -.12, 0); wantEye.set(0, -3.1 * narrow, 2.7 * narrow); }
    else {
      const d = clamp((wide < 1 ? .9 : .7) * narrow + far * 2.1, .95, 3.6 * narrow);
      // A tall screen has room to look down more steeply.
      const tall = wide < 1; want.y -= .06 * d; wantEye.set(want.x * .85, want.y - d * (tall ? .5 : .78), d * (tall ? .92 : .7));
    }
  }
  const k = settled ? 1 - Math.exp(-ease * dt) : 1; settled = true; look.lerp(want, k); eye.lerp(wantEye, k);
  aside.x = mix(aside.x, panel && wide > 1 ? .24 : 0, k); aside.y = mix(aside.y, panel && wide <= 1 ? .27 : 0, k);
  cam.setViewOffset(innerWidth, innerHeight, -aside.x * innerWidth, aside.y * innerHeight, innerWidth, innerHeight);
  cam.position.copy(eye);
  shake *= Math.exp(-7 * dt);
  if (shake > .01 && !calm) { const n = performance.now(); cam.position.x += .014 * shake * Math.sin(n * .09); cam.position.z += .012 * shake * Math.sin(n * .13); }
  cam.lookAt(look);
}

const blend = (a, b, k) => {
  const o = {}; ["x", "y", "z", "qw", "qx", "qy", "qz", "fx", "fy", "fz", "fqw", "fqx", "fqy", "fqz", "weapon", "rpm", "led"].forEach((n, i) => o[n] = mix(a[i], b[i], k));
  qa.set(a[4], a[5], a[6], a[3]).slerp(qb.set(b[4], b[5], b[6], b[3]), k); [o.qx, o.qy, o.qz, o.qw] = qa.toArray();
  qa.set(a[11], a[12], a[13], a[10]).slerp(qb.set(b[11], b[12], b[13], b[10]), k); [o.fqx, o.fqy, o.fqz, o.fqw] = qa.toArray();
  if (Math.abs(a[14] - b[14]) > 3.2) o.weapon = b[14];
  return o;
};
// The last big hit, round and round at a twelfth of the speed.
const REEL = 1 / 12, BEFORE = .1, AFTER = .3;
function replay(dt) {
  const from = film.findIndex(f => f[17] >= bigAt - BEFORE), at = bigAt - BEFORE + reel;
  reel += dt * REEL; if (reel > BEFORE + AFTER) reel = 0;
  let i = Math.max(from, 0); while (i < film.length - 2 && film[i + 1][17] < at) i++;
  const a = film[i], b = film[i + 1] || a;
  return blend(a, b, clamp((at - a[17]) / (b[17] - a[17] || 1), 0, 1));
}

let then = 0;
function frame(now) {
  requestAnimationFrame(frame);
  const dt = Math.min(.05, (now - then) / 1000 || 0); then = now;
  const u = sticks(); stick = u;
  let p = s, slow = 1;
  if (!paused) since += dt;
  if (phase === "menu") {
    p = { ...START, x: -.11, z: .0205, qw: Math.cos(since * .15), qz: Math.sin(since * .15), fx: .1, fy: .12, fz: .0201, fqw: Math.cos(-1.05), fqz: Math.sin(-1.05) };
  } else if (phase === "count") {
    const n = Math.floor(since / .8);
    if (n < 3) call(String(3 - n), "", 440);
    else { phase = "fight"; since = 0; call("Fight", "", 880); }
  } else if ((phase === "fight" || phase === "after") && !paused) {
    slow = +$("rate").value;
    run(dt * slow);
    if (phase === "fight") {
      const n = Math.abs(s.count), whole = Math.floor(n) + (s.dead ? 1 : 0);
      if (s.end) finish();
      else if (whole >= (s.dead ? 1 : 4)) call(String(Math.min(10, whole)), `${s.count < 0 ? "Holy Guacamole" : foeInfo.name} is ${s.dead ? "down" : "not moving"}`, 520);
      else if (since > .8 || called !== "|Fight") call("");
    } else if (since > 1.9) result();
  } else if (phase === "result" && film.length > 2) { p = replay(dt); slow = REEL; }

  pose(p, slow, dt); weaponBlur(p, dt);
  sweep.visible = weapon.children.length > 0 && spinSeen * slow > .3; if (sweep.visible) sweep.children[0].material.opacity = .32 * spinSeen;
  const hand = phase === "fight" && !auto, m = Math.hypot(u.x, u.y);
  push.visible = hand && m > .1 && !s.dead;
  if (push.visible) { const a = Math.atan2(u.y, u.x); push.position.set(p.x + .125 * Math.cos(a), p.y + .125 * Math.sin(a), .004); push.rotation.z = a - Math.PI / 2; push.material.opacity = .35 + .45 * m; }
  shoot(dt, p); if (!paused) moveSparks(dt * (phase === "fight" ? slow : 1));
  sound.hum(phase === "fight" || phase === "after" ? Math.abs(s.rpm) * slow : 0, phase === "fight" || phase === "after" ? spinSeen * (weapon.children.length ? 1 : 0) : 0);

  if (phase !== "menu") {
    const t = phase === "fight" || phase === "count" ? s.time : endedAt, left = Math.max(0, MATCH_S - t);
    $("clock").textContent = clock(Math.ceil(left)); $("clock").classList.toggle("late", left <= 15);
    $("hpu").style.width = 100 * clamp(1 - s.hurtUs / TOUGH, 0, 1) + "%"; $("hpt").style.width = 100 * clamp(1 - s.hurtThem / TOUGH, 0, 1) + "%";
    $("rpm").textContent = Math.round(Math.abs(s.rpm) / 10) * 10;
  }
  gl.render(scene, cam);
}

/* ---------------------------------------------------------------- controls */

$("foes").addEventListener("click", e => { const b = e.target.closest("button"); if (!b) return; dress(FOES.find(f => f.id === b.dataset.v)); for (const o of $("foes").children) o.setAttribute("aria-pressed", o === b); });
$("who").addEventListener("click", e => { const b = e.target.closest("button"); if (b) driver(b.dataset.v === "auto"); });
$("fight").addEventListener("click", begin); $("again").addEventListener("click", begin); $("other").addEventListener("click", menu);
$("auto").addEventListener("click", e => { driver(!auto); e.currentTarget.blur(); });
$("pause").addEventListener("click", e => { pause(!paused); e.currentTarget.blur(); });
let held = false;
for (const b of document.querySelectorAll(".set")) b.addEventListener("click", () => { held = paused; if (phase === "fight") pause(true); $("settings").showModal(); });
$("done").addEventListener("click", () => $("settings").close());
$("settings").addEventListener("close", () => { if (phase === "fight") pause(held); document.activeElement?.blur(); });

addEventListener("keydown", e => {
  if (e.ctrlKey || e.metaKey || e.altKey || $("settings").open) return;
  const k = e.key.toLowerCase(), playing = phase === "fight" || phase === "count";
  if (playing && /^(arrow|[wasdqe]$)/.test(k)) { e.preventDefault(); if (auto) driver(false); }
  if (k === "t" && playing) driver(!auto);
  if ((k === "p" || k === "escape") && phase === "fight" && !e.repeat) pause(!paused);
  if (k === "enter" && (phase === "menu" || phase === "result") && document.activeElement?.tagName !== "BUTTON") begin();
  keys.add(k);
});
addEventListener("keyup", e => keys.delete(e.key.toLowerCase()));
addEventListener("blur", () => keys.clear());
document.addEventListener("visibilitychange", () => { if (document.hidden && phase === "fight") pause(true); });
let from = null; const thumb = $("thumb");
cv.addEventListener("pointerdown", e => {
  if (phase !== "fight" && phase !== "count") return;
  try { cv.setPointerCapture(e.pointerId); } catch { }
  from = [e.clientX, e.clientY]; drag = { x: 0, y: 0 }; if (auto) driver(false);
  thumb.hidden = false; thumb.style.left = from[0] + "px"; thumb.style.top = from[1] + "px"; thumb.firstElementChild.style.transform = "";
});
cv.addEventListener("pointermove", e => {
  if (!from) return;
  const x = (e.clientX - from[0]) / 55, y = (from[1] - e.clientY) / 55, n = Math.max(1, Math.hypot(x, y));
  drag = { x: x / n, y: y / n }; thumb.firstElementChild.style.transform = `translate(${drag.x * 45}px,${-drag.y * 45}px)`;
});
for (const n of ["pointerup", "pointercancel"]) cv.addEventListener(n, () => { from = drag = null; thumb.hidden = true; });

const fit = new ResizeObserver(() => {
  const w = innerWidth, h = innerHeight;
  gl.setPixelRatio(Math.min(2, devicePixelRatio || 1)); gl.setSize(w, h, false); cam.aspect = w / h; cam.updateProjectionMatrix();
});
fit.observe(document.documentElement);

dress(FOES[0]); menu(); requestAnimationFrame(frame);
(async () => {
  if (document.readyState === "loading") await new Promise(r => addEventListener("DOMContentLoaded", r));
  try { sim = await loadLive(); $("fight").disabled = false; $("fight").textContent = "Fight"; }
  catch (e) { $("fight").textContent = "Can’t start"; $("fight").title = e.message; console.error(e); }
})();
}
