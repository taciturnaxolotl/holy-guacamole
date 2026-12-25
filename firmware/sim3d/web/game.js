{
const $ = id => document.getElementById(id);
const clamp = (v, a, b) => Math.min(b, Math.max(a, v)), mix = (a, b, k) => a + (b - a) * k;
const calm = matchMedia("(prefers-reduced-motion: reduce)").matches;

// What run() in web3d.c returns, in order.
const FIELDS = ("x y z qw qx qy qz fx fy fz fqw fqx fqy fqz weapon rpm led speed hurtUs hurtThem time end stickX stickY move " +
  "off count dead bestHit worstHit pins a0 c0 d0 a1 c1 d1 a2 c2 d2 motorA motorB wheelL wheelR blade frameUs frameThem boardUs boardThem " +
  "usX usY usZ usJ themX themY themZ themJ trick pinned parted").split(" ");
const TICKS = 2000, STEP = 4, MATCH_S = 120;
// `weapon` is what it swings and `full` how fast, rad/s. The first seven exist: see docs/opponents.md.
const VIPER = { r: .0286, wide: .019, track: .0691, z: .0288 };
const FOES = [
  { id: "dojo", kind: 0, robot: 8, name: "Dojo", c: "#c9803f", dark: true, wheel: { r: .001, wide: .001, track: 0, z: .022 },
    about: "Four drills against the clock, or just things to hit." },
  { id: "viper_wedge", kind: 4, robot: 1, name: "Viper wedge", c: "#3f9d6b", dark: true, wheel: VIPER,
    about: "A real robot by FingerTech. No weapon, so it drives under you and shoves." },
  { id: "viper_bar", kind: 5, robot: 2, name: "Viper bar", c: "#7a4fc0", dark: true, weapon: "bar", full: 1152, wheel: VIPER,
    about: "A real robot by FingerTech. Swings a 53 g titanium bar at 11,000 rpm." },
  { id: "viper_drum", kind: 6, robot: 3, name: "Viper drum", c: "#1f8fa8", dark: true, weapon: "drum", full: 1089, wheel: VIPER,
    about: "A real robot by FingerTech. Spins a 42 g drum at 10,400 rpm." },
  { id: "ddt", kind: 5, robot: 4, name: "DDT", c: "#e8762c", weapon: "bar", full: 1152, wheel: { r: .025, wide: .016, track: .056, z: .0252 },
    about: "A real robot by Jamison Go. Swings a 105 g steel blade at 11,000 rpm, just off the floor." },
  { id: "forked_vert", kind: 1, robot: 5, name: "Forked spinner", c: "#c23b6e", dark: true, weapon: "vertical", full: 2210, wheel: { r: .035, wide: .025, track: .056, z: .0351 },
    about: "A real design by Azzaam Saqib. Forks get under you, then a 40 g blade hits at 21,100 rpm." },
  { id: "viper_lifter", kind: 4, robot: 6, name: "Viper lifter", c: "#4b63c9", dark: true, wheel: VIPER,
    about: "A real robot by FingerTech. Scoops you up and tips you over." },
  { id: "helix", kind: 5, robot: 7, name: "Helix", c: "#e2553a", weapon: "bar", full: 584, wheel: { r: .0155, wide: .008, track: .045, z: .0156 },
    about: "A real robot by Kyle Davis. A 10 inch steel ring spins all the way round it." },
  { id: "vertical", kind: 1, name: "Vertical spinner", c: "#d4382c", dark: true, weapon: "vertical", full: 1257,
    about: "Made up. Its upright disc spins at 12,000 rpm and throws you into the air." },
  { id: "drum", kind: 6, name: "Drum", c: "#2f6fc4", dark: true, weapon: "drum", full: 1676,
    about: "Made up. Its small, heavy drum spins at 16,000 rpm." },
  { id: "bar", kind: 5, name: "Horizontal bar", c: "#f0b62a", weapon: "bar", full: 838,
    about: "Made up. Swings a flat steel bar at 8,000 rpm." },
  { id: "wedge", kind: 4, name: "Wedge", c: "#e58ab0",
    about: "Made up. No weapon, just a heavy, shallow steel wedge." },
  { id: "rammer", kind: 0, name: "Rammer", c: "#d9d3c4",
    about: "Made up. No weapon and no plan. It charges." },
];

/* ---------------------------------------------------------------- scene */

THREE.ColorManagement.legacyMode = false;      // treat "#rrggbb" as sRGB
const cv = $("view"), gl = new THREE.WebGLRenderer({ canvas: cv, antialias: true, alpha: true });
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
    add(side, box(2.44, .012, i === 2 ? .025 : .075), kick, 0, 1.227, i === 2 ? .012 : .037);
    if (i === 2) continue;       // the camera looks through this side
    const g = new THREE.PlaneGeometry(2.44, 1.15); g.rotateX(Math.PI / 2);
    add(side, g, glass, 0, 1.223, .64).castShadow = false;      // clear of the posts and rails, or they flicker
    add(side, box(2.46, .038, .038), rail, 0, 1.25, 1.221).castShadow = false;
    for (const x of i === 0 ? [-1.25, 0, 1.25] : []) add(side, box(.04, .04, x ? 1.24 : 1.2), rail, x, 1.25, x ? .62 : .6).castShadow = false;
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

// Motion blur. The robot turns up to a whole turn between two pictures, so it is drawn as a
// flat photo of its top, smeared round by as far as it turned.
const smear = { value: 0 };      // radians, trailing the way it turns
let retake;
{
  const N = 1024, R = .092, flatLight = new THREE.Scene(), eye = new THREE.OrthographicCamera(-R, R, R, -R, .1, 1);
  const lamp = new THREE.DirectionalLight("#fff", .6); lamp.position.set(.3, .4, 1);
  flatLight.add(new THREE.HemisphereLight("#fff", "#777", 1.15), lamp);
  const film = () => new THREE.WebGLRenderTarget(N, N, { type: THREE.HalfFloatType, generateMipmaps: true, minFilter: THREE.LinearMipmapLinearFilter, anisotropy: 4 });
  const shots = [film(), film()], photo = under => {
    const shot = shots[+under], shown = body.visible; body.visible = true;
    flatLight.add(body); body.rotation.x = under ? Math.PI : 0; eye.position.z = .5;
    gl.setRenderTarget(shot); gl.setClearColor(0, 0); gl.clear(); gl.render(flatLight, eye); gl.setRenderTarget(null);
    body.rotation.x = 0; melty.add(body); body.visible = shown; return shot.texture;
  };
  retake = () => { photo(false); photo(true); };
  const smeared = (map, turn, r0, r1, z, side) => {
    const m = new THREE.MeshStandardMaterial({ map, roughness: .6, metalness: .1, envMapIntensity: .6, transparent: r1 > .076, depthWrite: r1 < .076, side });
    m.onBeforeCompile = sh => {
      sh.uniforms.smear = smear;
      sh.fragmentShader = "uniform float smear;\n" + sh.fragmentShader.replace("#include <map_fragment>", `
        vec4 sum = vec4(0.);
        vec2 at = vUv - .5;
        float start = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(.06711056, .00583715))));
        for (int i = 0; i < 40; i++) {
          float a = ${turn.toFixed(1)} * smear * (float(i) + start) / 40.;
          vec4 c = texture2D(map, .5 + mat2(cos(a), -sin(a), sin(a), cos(a)) * at);
          sum += vec4(c.rgb * c.a, c.a);
        }
        diffuseColor = vec4(sum.rgb / max(sum.a, .001), min(1., sum.a / 40. ${r1 > .076 ? "* 1.6" : "* 40."}));`);
    };
    m.customProgramCacheKey = () => "smear" + turn + (r1 > .076);
    const g = new THREE.RingGeometry(r0, r1, 96), p = g.attributes.position, uv = g.attributes.uv;
    for (let i = 0; i < p.count; i++) uv.setXY(i, .5 + p.getX(i) / (2 * R), .5 + turn * p.getY(i) / (2 * R));
    const o = add(whirl, g, m, 0, 0, z); o.castShadow = false; return o;
  };
  const top = photo(false), below = photo(true);
  smeared(top, 1, 0, .0745, .0149, THREE.FrontSide); smeared(below, -1, 0, .0745, -.0149, THREE.BackSide);
  smeared(top, 1, .0779, R, .0005, THREE.DoubleSide);                       // the teeth
  add(whirl, cyl(.0745, .0296, "z", .0745, 72), SKIN.frame);
  add(whirl, cyl(.078, .0048, "z", .078, 72), SKIN.steel);
}

// The heading light: one flash a turn, which the eye joins into a steady patch on the rim.
const FLASH = .7, arc = new THREE.Group(), pool = new THREE.Group(); scene.add(arc, pool);
{
  const glow = (to, g, reach, z, shade) => {
    const p = g.attributes.position, c = [];
    for (let i = 0; i < p.count; i++) {
      const x = p.getX(i), y = p.getY(i), a = Math.min(1, Math.abs(Math.atan2(x, y)) / (reach / 2));
      const k = shade((1 - a * a) ** 2, Math.hypot(x, y), p.getZ(i));
      c.push(k, k * .4, k * .06);
    }
    g.setAttribute("color", new THREE.Float32BufferAttribute(c, 3));
    const o = new THREE.Mesh(g, new THREE.MeshBasicMaterial({ vertexColors: true, blending: THREE.AdditiveBlending, transparent: true, depthWrite: false, toneMapped: false, side: THREE.DoubleSide }));
    o.position.z = z; to.add(o);
  };
  const ring = (r0, r1, wide, rows) => new THREE.RingGeometry(r0, r1, 48, rows, Math.PI / 2 - wide / 2, wide);
  glow(arc, ring(.0655, .0752, FLASH, 3), FLASH, .0153, k => 2.2 * k);          // the lens, over the edge
  const side = new THREE.CylinderGeometry(.0752, .0752, .011, 48, 1, true, -FLASH / 2, FLASH); side.rotateX(Math.PI / 2); side.rotateZ(Math.PI);
  glow(arc, side, FLASH, .0095, k => 2.6 * k);
  glow(arc, ring(.04, .0655, 1.3, 6), 1.3, .0152, (k, r) => .3 * k * ((r - .04) / .0255) ** 2);   // spill on the lid
  glow(pool, ring(.074, .17, 1.5, 10), 1.5, .0012, (k, r) => .17 * k * ((.17 - r) / .096) ** 2);    // and on the floor
}
// Where the stick points.
const push = add(scene, plate([[0, .032], [-.022, 0], [0, .009], [.022, 0]], .002, .0003), new THREE.MeshBasicMaterial({ color: "#1d150d", transparent: true, opacity: .7 }));
push.castShadow = false;

const steel = paint("#d5d9dc", .28, .9), black = paint("#1d1e20", .7), rubber = paint("#26231f", .95);
const foe = new THREE.Group(), mount = new THREE.Group(), weapon = new THREE.Group(), sweep = new THREE.Group(); scene.add(foe);
let wheels = [], flat = false, foeInfo = FOES[1];
const bolts = (g, at, z, axis = "z") => { for (const [x, y] of at) add(g, cyl(.0024, .002, axis, .0024, 12), steel, x, y, z); };
const both = f => { f(1); f(-1); };
// What a weapon looks like at speed: the part that is round anyway, and the haze its teeth leave.
const disc = (core, r, h, axis) => {
  add(sweep, cyl(core, h, axis), steel);
  add(sweep, cyl(r, h * .8, axis), new THREE.MeshStandardMaterial({ color: "#dfe3e6", transparent: true, opacity: .38, roughness: .45, metalness: .5, depthWrite: false })).castShadow = false;
};
// The Viper kit under its three fronts, nose down on its wedge.
const viper = (g, c, fronts) => {
  const b = new THREE.Group(); b.position.set(-.0178, 0, -.0017); b.rotation.y = .089; g.add(b);
  add(b, plate([[-.052, -.052], [-.046, -.058], [.046, -.058], [.052, -.052], [.052, .052], [.046, .058], [-.046, .058], [-.052, .052]], .029), c);
  add(b, plate([[-.045, -.05], [.045, -.05], [.045, .05], [-.045, .05]], .003), black, 0, 0, .0145);
  bolts(b, [[-.04, -.044], [-.04, .044], [.04, -.044], [.04, .044]], .0165);
  for (const [y, half] of fronts) {
    const s = add(g, plate([[-.0232, -half], [.0232, -half], [.0232, half], [-.0232, half]], .003, .0006), c, .0513, y, -.0092); s.rotation.y = .9;
    both(k => bolts(s, [[-.016, half * .7 * k]], .002));
  }
  return -.045;
};
// A bar on its hub, r long each way.
const blade = (w, r, half, thick) => {
  add(w, plate([[-r, -half * .8], [-r * .8, -half], [r * .6, -half * .8], [r, -half * .9], [r, half * .8], [r * .8, half], [-r * .6, half * .8], [-r, half * .9]], thick, .0005), steel);
  add(w, cyl(.012, thick + .0016, "z"), black); disc(.012, r, thick, "z");
};
// The dojo's things, to the sizes and in the order of ../foes/dojo.xml.
const pinShape = () => {
  const g = new THREE.LatheGeometry([[0, -.045], [.0115, -.045], [.014, -.036], [.014, -.008], [.0085, .014], [.0072, .022], [.0098, .034], [.006, .043], [0, .045]].map(p => new THREE.Vector2(...p)), 28); g.rotateX(Math.PI / 2); return g;
};
const pin = to => { add(to, pinShape(), paint("#f2ead8", .35)); add(to, cyl(.0092, .004, "z", .0086), paint("#c8372b", .5), 0, 0, .0145); return to; };
const gym = new THREE.Group(), things = [], posts = new THREE.Group(); gym.visible = false; scene.add(gym);
for (let i = 0; i < 6; i++) things.push(pin(new THREE.Group()));
{
  const ball = new THREE.Group(); add(ball, new THREE.SphereGeometry(.033, 32, 20), paint("#c8d944", .85));
  for (const s of [1, -1]) { const seam = add(ball, new THREE.TorusGeometry(.0235, .0011, 8, 48), paint("#f4f2e4", .8), 0, 0, .0235 * s); seam.castShadow = false; }
  things.push(ball); gym.add(...things, posts);
  for (const x of [-.35, .1, .55]) { add(posts, cyl(.022, .16, "z"), paint("#e8762c", .75), x, -.62, .08); for (const z of [.05, .11]) add(posts, cyl(.0223, .018, "z"), paint("#f4efe2", .7), x, -.62, z); }
}
// The starting squares, taped to the floor.
const squares = new THREE.Group(); scene.add(squares);
for (const [x, c] of [[-.9, "#b9d34c"], [.9, "#d8452f"]])
  for (const [w, h, dx, dy] of [[.29, .014, 0, .138], [.29, .014, 0, -.138], [.014, .262, .138, 0], [.014, .262, -.138, 0]]) {
    const m = paint(c, .9).clone(); m.transparent = true; m.opacity = .75; m.depthWrite = false;
    add(squares, new THREE.PlaneGeometry(w, h), m, x + dx, dy, .0006).castShadow = false;
  }
const DRESS = {      // to the sizes in ../foes/*.xml
  dojo(g, w, c) {
    add(g, box(.11, .11, .044), c);
    both(s => add(g, box(.112, .012, .0445), black, 0, .034 * s, 0));
    for (const [r, col, z] of [[.03, "#f4efe2", .0222], [.02, "#c8372b", .0226], [.009, "#f4efe2", .023]]) add(g, cyl(r, .001, "z"), paint(col, .7), 0, 0, z);
    return 0;
  },
  viper_wedge: (g, w, c) => viper(g, c, [[0, .083]]),
  viper_bar(g, w, c) {
    mount.position.set(.0242, 0, .0161); mount.rotation.y = .151;
    blade(w, .0698, .0142, .003);
    return viper(g, c, [[0, .083]]);
  },
  viper_drum(g, w, c) {
    mount.position.set(.06, 0, .004);
    add(w, cyl(.024, .017, "y"), black); both(s => add(w, box(.012, .0165, .006), steel, .0245 * s, 0, 0));
    disc(.024, .0307, .0165, "y");
    both(s => add(g, box(.03, .006, .024), c, .05, .018 * s, 0));
    return viper(g, c, [[.052, .0305], [-.052, .0305]]);
  },
  ddt(g, w, c) {
    add(g, plate([[-.065, -.04], [-.06, -.045], [-.002, -.045], [.005, -.03], [.005, .03], [-.002, .045], [-.06, .045], [-.065, .04]], .028), c);
    add(g, plate([[-.01, -.02], [.04, -.014], [.053, -.006], [.053, .006], [.04, .014], [-.01, .02]], .024), c, 0, 0, .002);
    add(g, plate([[-.058, -.037], [-.004, -.037], [-.004, .037], [-.058, .037]], .003), black, 0, 0, .0145);
    bolts(g, [[-.052, -.031], [-.052, .031], [-.01, -.031], [-.01, .031]], .0165); add(g, cyl(.006, .003, "z"), steel, .04, 0, .0145);
    mount.position.set(.04, 0, -.0155); blade(w, .0762, .0138, .0032); return -.045;
  },
  forked_vert(g, w, c) {
    add(g, plate([[-.04, -.036], [-.036, -.04], [.026, -.04], [.03, -.036], [.03, .036], [.026, .04], [-.036, .04], [-.04, .036]], .029), c);
    both(s => add(g, plate([[-.035, -.034], [.024, -.034], [.024, .034], [-.035, .034]], .003), black, 0, 0, .0145 * s)); bolts(g, [[-.03, -.028], [-.03, .028], [.018, -.028], [.018, .028]], .0165);
    both(s => {      // an X-shaped plate each side of the blade
      const f = plate([[.027, -.013], [.045, -.0125], [.114, -.0345], [.115, -.031], [.063, -.005], [.063, .005], [.115, .031], [.114, .0345], [.045, .0125], [.027, .013]], .0032, .0004); f.rotateX(Math.PI / 2); add(g, f, steel, 0, .019 * s, 0);
    });
    w.position.set(.056, 0, 0); add(w, cyl(.014, .03, "y"), black);
    const d = plate([[-.029, -.006], [-.02, -.008], [0, -.0165], [.014, -.012], [.029, -.006], [.029, .006], [.02, .008], [0, .0165], [-.014, .012], [-.029, .006]], .0064); d.rotateX(Math.PI / 2); add(w, d, steel, 0, .008, 0);
    disc(.014, .029, .0064, "y"); sweep.children.forEach(o => o.position.y = .008); return -.015;
  },
  viper_lifter(g, w, c) {
    mount.position.set(-.045, 0, .02);
    both(s => { const a = plate([[-.006, -.004], [.088, -.0045], [.092, 0], [.088, .0045], [-.006, .004]], .006); a.rotateX(Math.PI / 2); add(w, a, black, 0, .025 * s, 0); add(w, cyl(.005, .008, "y"), steel, 0, .025 * s, 0); });
    add(w, box(.0394, .07, .002), steel, .1005, 0, -.0165).rotation.y = .991; add(w, box(.0352, .07, .002), steel, .127, 0, -.0398).rotation.y = .42;
    return viper(g, c, [[0, .083]]);
  },
  helix(g, w, c) {
    const round = (r, n = 40) => [...Array(n)].map((_, i) => [r * Math.cos(i / n * 6.2832), r * Math.sin(i / n * 6.2832)]);
    both(s => add(g, plate(round(.062), .002), black, 0, 0, .0105 * s)); add(g, cyl(.05, .019, "z"), c); add(g, cyl(.028, .003, "z"), c, 0, 0, .012);
    bolts(g, [[.05, .02], [.05, -.02], [-.05, .02], [-.05, -.02]], .012);
    both(s => { add(g, box(.076, .008, .029), rubber, 0, .045 * s, 0); add(g, cyl(.0155, .008, "y"), rubber, .038, .045 * s, 0); });
    mount.position.set(0, 0, -.005);
    const rim = [...Array(72)].map((_, i) => { const a = i / 72 * 6.2832, back = Math.cos(a) < -.86; const r = i < 3 ? .1265 - .006 * i : i > 69 ? .092 : back ? .094 : .082; return [r * Math.cos(a), r * Math.sin(a)]; });
    const shape = new THREE.Shape(rim.map(p => new THREE.Vector2(...p))); shape.holes.push(new THREE.Path(round(.0665).map(p => new THREE.Vector2(...p))));
    add(w, new THREE.ExtrudeGeometry(shape, { depth: .0046, bevelEnabled: false }), steel, 0, 0, -.0023);
    const band = new THREE.Shape(round(.1265).map(p => new THREE.Vector2(...p))); band.holes.push(new THREE.Path(round(.0665).map(p => new THREE.Vector2(...p))));
    add(sweep, new THREE.ExtrudeGeometry(band, { depth: .0037, bevelEnabled: false }), new THREE.MeshStandardMaterial({ color: "#dfe3e6", transparent: true, opacity: .5, roughness: .45, metalness: .5, depthWrite: false }), 0, 0, -.0018).castShadow = false;
    return -.038;
  },
  vertical(g, w, c) {
    add(g, plate([[-.055, -.05], [.03, -.05], [.035, -.045], [.035, .045], [.03, .05], [-.055, .05]], .026), c, 0, 0, .001);
    add(g, plate([[-.05, -.04], [.012, -.04], [.012, .04], [-.05, .04]], .008), black, 0, 0, .017);
    bolts(g, [[-.045, -.035], [-.045, .035], [.006, -.035], [.006, .035]], .0215);
    both(s => {
      const arm = plate([[.0, -.012], [.04, -.012], [.068, .018], [.066, .03], [.054, .032], [.0, .014]], .008); arm.rotateX(Math.PI / 2);
      add(g, arm, c, 0, .031 * s, .001); add(g, cyl(.006, .004, "y"), steel, .06, .037 * s, .024);
    });
    w.position.set(.06, 0, .024);
    const d = plate([...Array(40)].map((_, i) => { const a = i / 40 * 2 * Math.PI, t = i % 20; const r = t < 2 ? .04 : t < 4 ? .036 : .0305; return [r * Math.cos(a), r * Math.sin(a)]; }), .012);
    d.rotateX(Math.PI / 2); add(w, d, steel);
    for (let i = 0; i < 5; i++) { const a = i / 5 * 6.283; add(w, cyl(.0052, .0126, "y"), black, .019 * Math.cos(a), 0, .019 * Math.sin(a)); }
    disc(.0305, .04, .012, "y"); return -.045;
  },
  drum(g, w, c) {
    add(g, plate([[-.055, -.05], [.034, -.05], [.034, .05], [-.055, .05]], .028), c);
    add(g, plate([[-.05, -.043], [.026, -.043], [.026, .043], [-.05, .043]], .003), black, 0, 0, .0145);
    bolts(g, [[-.045, -.037], [-.045, .037], [.02, -.037], [.02, .037]], .0165);
    both(s => { const arm = plate([[.02, -.013], [.066, -.01], [.07, 0], [.064, .012], [.02, .014]], .01); arm.rotateX(Math.PI / 2); add(g, arm, c, 0, .044 * s, 0); add(g, cyl(.005, .003, "y"), steel, .058, .0505 * s, .001); });
    w.position.set(.058, 0, .001); add(w, cyl(.0155, .068, "y"), steel);
    both(s => add(w, box(.008, .026, .009), black, .0155 * s, .016 * s, 0));
    disc(.0155, .0195, .068, "y"); return -.045;
  },
  bar(g, w, c) {
    add(g, plate([[-.06, -.044], [-.054, -.05], [.004, -.05], [.015, -.03], [.015, .03], [.004, .05], [-.054, .05], [-.06, .044]], .029), c);
    both(s => { add(g, plate([[-.02, -.018], [.045, -.012], [.056, 0], [.045, .012], [-.02, .018]], .005), black, 0, 0, .0125 * s); add(g, cyl(.006, .003, "z"), steel, .045, 0, .0165 * s); });
    bolts(g, [[-.05, -.036], [-.05, .036], [-.004, -.036], [-.004, .036]], .0155);
    w.position.set(.045, 0, 0);
    add(w, plate([[-.065, -.009], [-.05, -.009], [0, -.012], [.05, -.007], [.065, -.009], [.065, .009], [.05, .009], [0, .012], [-.05, .007], [-.065, .009]], .006), steel);
    add(w, cyl(.011, .009, "z"), black); disc(.012, .065, .006, "z"); return -.055;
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
  foe.clear(); mount.clear(); weapon.clear(); sweep.clear(); wheels = [];
  mount.position.set(0, 0, 0); mount.rotation.set(0, 0, 0);
  weapon.position.set(0, 0, 0); weapon.rotation.set(0, 0, 0);
  const x = DRESS[info.id](foe, weapon, paint(info.c, .5)); flat = info.weapon === "bar";
  sweep.position.copy(weapon.position); mount.add(weapon, sweep); foe.add(mount);
  const { r, wide, track } = info.wheel || { r: .02, wide: .015, track: .062 };
  both(s => {
    const w = new THREE.Group(); w.position.set(x, track * s, 0); foe.add(w); wheels.push(w);
    add(w, cyl(r, wide, "y"), rubber); add(w, cyl(.6 * r, wide + .0006, "y"), paint("#d8d2c2", .6));
    for (let i = 0; i < 3; i++) add(w, box(.9 * r, wide + .001, .003), black).rotation.y = i * Math.PI / 3;
  });
  const css = document.documentElement.style; css.setProperty("--them", info.c);
  trailThem.m.color.set(info.c).multiplyScalar(.6); $("foename").textContent = info.name; $("foeside").classList.toggle("light", !!info.dark); $("blade").hidden = !info.weapon;
}

/* ---------------------------------------------------------------- effects */

const sound = makeSound(), light = { blending: THREE.AdditiveBlending, transparent: true, depthWrite: false, toneMapped: false };
const SPARKS = 420, sparks = [];
const strand = (n, mat) => {       // line pieces with a colour at each end
  const g = new THREE.BufferGeometry(), at = new Float32Array(n * 6), c = new Float32Array(n * 6);
  g.setAttribute("position", new THREE.BufferAttribute(at, 3).setUsage(THREE.DynamicDrawUsage)); g.setAttribute("color", new THREE.BufferAttribute(c, 3).setUsage(THREE.DynamicDrawUsage));
  const o = new THREE.LineSegments(g, new THREE.LineBasicMaterial({ vertexColors: true, ...mat })); o.frustumCulled = false; scene.add(o); return { g, at, c };
};
const sparkle = strand(SPARKS, light);
let shake = 0, stop = 0;          // `stop` holds the action for a moment on a big hit
const flash = new THREE.PointLight("#ffd9a0", 0, 1.1, 2); scene.add(flash);
const soft = canvas(64, 64, g => { const r = g.createRadialGradient(32, 32, 0, 32, 32, 32); r.addColorStop(0, "#fff"); r.addColorStop(.35, "#ffffff88"); r.addColorStop(1, "#fff0"); g.fillStyle = r; g.fillRect(0, 0, 64, 64); });
const flare = new THREE.Sprite(new THREE.SpriteMaterial({ map: soft, color: new THREE.Color(1.5, 1.05, .55), ...light, depthTest: false })); flare.visible = false; scene.add(flare);
const dust = Array.from({ length: 14 }, () => { const o = new THREE.Sprite(new THREE.SpriteMaterial({ map: soft, color: "#cdb48a", transparent: true, depthWrite: false, depthTest: false })); o.visible = false; o.t = 9; scene.add(o); return o; });

// Sparks leave along the way the teeth were going, given by (ax, ay).
function burst(x, y, z, joules, ax = 0, ay = 0) {
  const n = Math.min(150, 8 + joules * 5), way = Math.atan2(ay, ax), aimed = Math.hypot(ax, ay) > 0;
  for (let i = 0; i < n && sparks.length < SPARKS; i++) {
    const a = aimed && Math.random() < .7 ? way + (Math.random() - .5) * 1.1 : Math.random() * 6.283, v = (1 + 6 * Math.random() ** 2) * (.6 + Math.min(1, joules / 25));
    sparks.push({ p: [x, y, z], v: [Math.cos(a) * v, Math.sin(a) * v, Math.random() * 2.6], t: 0, last: .12 + Math.random() * .5 });
  }
  if (joules < 4) return;
  flash.position.set(x, y, z + .06); flash.intensity = Math.min(5, .8 + joules * .14);
  flare.position.set(x, y, z + .02); flare.t = 0; flare.size = .06 + Math.min(.14, joules * .004); flare.visible = true;
  dust.slice(0, Math.min(14, 3 + joules / 3)).forEach(o => { const a = Math.random() * 6.283, v = .15 + Math.random() * .5; o.position.set(x, y, .012); o.v = [Math.cos(a) * v, Math.sin(a) * v]; o.t = 0; o.visible = true; });
}
function effects(dt) {
  tumble(dt); fall(dt); if (phase !== "menu" && phase !== "count") wear(dt);
  for (let i = sparks.length; i--;) {
    const q = sparks[i]; q.t += dt; if (q.t > q.last) { sparks[i] = sparks[sparks.length - 1]; sparks.pop(); continue; }
    q.v[2] -= 9.8 * dt; for (let k = 0; k < 3; k++) { q.v[k] *= 1 - 1.4 * dt; q.p[k] += q.v[k] * dt; }
    if (q.p[2] < .002) { q.p[2] = .002; q.v[2] *= -.45; q.v[0] *= .8; q.v[1] *= .8; }
    for (let k = 0; k < 2; k++) if (Math.abs(q.p[k]) > 1.21) { q.p[k] = Math.sign(q.p[k]) * 1.21; q.v[k] *= -.4; }
  }
  sparks.forEach((q, i) => {       // white, then orange, then red, and as long as they move in a picture and a bit
    const h = 1 - q.t / q.last, c = [2.6 * Math.min(1, h * 2), 2 * h * h + .25 * h, 1.4 * h ** 4];
    for (let k = 0; k < 3; k++) { sparkle.at[6 * i + k] = q.p[k]; sparkle.at[6 * i + 3 + k] = q.p[k] - q.v[k] * .022; sparkle.c[6 * i + k] = c[k]; sparkle.c[6 * i + 3 + k] = 0; }
  });
  sparkle.g.setDrawRange(0, sparks.length * 2); sparkle.g.attributes.position.needsUpdate = sparkle.g.attributes.color.needsUpdate = true;
  flash.intensity *= Math.exp(-dt / .05);
  if (flare.visible) { flare.t += dt; const k = 1 - flare.t / .11; flare.visible = k > 0; flare.scale.setScalar(flare.size * (1.5 - .5 * k)); flare.material.opacity = Math.max(0, k); }
  for (const o of dust) if (o.visible) {
    o.t += dt; o.visible = o.t < .8; o.position.x += o.v[0] * dt; o.position.y += o.v[1] * dt; o.position.z += .07 * dt;
    for (let k = 0; k < 2; k++) o.v[k] *= 1 - 3 * dt;
    o.scale.setScalar(.05 + .2 * o.t); o.material.opacity = .1 * (1 - o.t / .8);
  }
}

// A wheel that has come off, bouncing away.
const bits = [0, 1].map(() => { const g = new THREE.Group(); g.visible = false; scene.add(g); return g; });
function loose(k) {
  const o = bits[k], w = wheels[k]; if (!w) return;
  o.clear(); for (const c of w.children) o.add(c.clone()); w.getWorldPosition(o.position); w.getWorldQuaternion(o.quaternion);
  const a = Math.random() * 6.283, v = 1 + Math.random() * 1.5; o.v = [Math.cos(a) * v, Math.sin(a) * v, 1.5 + Math.random()]; o.w = 25; o.visible = true;
}
function tumble(dt) {
  for (const o of bits) if (o.visible && o.v) {
    o.v[2] -= 9.8 * dt; o.position.x += o.v[0] * dt; o.position.y += o.v[1] * dt; o.position.z += o.v[2] * dt; o.rotateX(o.w * dt); o.rotateY(.6 * o.w * dt);
    if (o.position.z < .009) { o.position.z = .009; o.v[2] *= -.45; o.v[0] *= .75; o.v[1] *= .75; o.w *= .6; if (Math.abs(o.v[2]) < .25) { o.v = null; o.rotation.set(Math.PI / 2, 0, 0); } }
    if (o.v) for (const [n, i] of [["x", 0], ["y", 1]]) if (Math.abs(o.position[n]) > 1.2) { o.position[n] = Math.sign(o.position[n]) * 1.2; o.v[i] *= -.5; }
  }
}

// Damage. Every real hit marks the robot where the sim says it landed, in the shape of what
// made it. How worn each part is comes from the match too.
const MARK = {
  cut: canvas(128, 32, g => {           // a slot torn in plastic: dark inside, a pale lip
    const edge = (y, k) => { for (let i = 0; i <= 16; i++) { const t = i / 16, x = 6 + 116 * (k > 0 ? t : 1 - t); g.lineTo(x, 16 + k * y * Math.sin(Math.PI * t) ** .6 * (.8 + .4 * Math.random())); } };
    g.fillStyle = "#fff"; g.beginPath(); edge(13, 1); edge(11, -1); g.fill();
    g.fillStyle = "#080808"; g.beginPath(); edge(7, 1); edge(8, -1); g.fill();
  }),
  scratch: canvas(128, 32, g => {       // fine parallel lines, fading at the ends
    const c = g.createLinearGradient(4, 0, 124, 0); c.addColorStop(0, "#fff0"); c.addColorStop(.25, "#fffc"); c.addColorStop(1, "#fff0"); g.strokeStyle = c;
    for (let i = 0; i < 5; i++) { const y = 6 + 5 * i; g.lineWidth = 1 + 1.6 * Math.random(); g.beginPath(); g.moveTo(4 + 30 * Math.random(), y); g.lineTo(80 + 44 * Math.random(), y + 2 * Math.random() - 1); g.stroke(); }
  }),
  crack: canvas(256, 64, g => {         // one hairline, wandering in from an edge
    for (const [c, w, off] of [["#ffffff66", 3.5, 1.5], ["#050505", 2.4, 0]]) {
      g.strokeStyle = c; let a = 0; g.beginPath(); g.moveTo(0, 32 + off);
      for (let i = 1; i <= 14; i++) { a += Math.sin(i * 2.7) * 9 - a * .3; g.lineWidth = w; g.lineTo(i * 17, 32 + a + off); } g.stroke();
      g.lineWidth = w * .7; g.beginPath(); g.moveTo(102, 32 + off); g.lineTo(140, 14 + off); g.lineTo(178, 9 + off); g.stroke();
    }
  }),
  scorch: canvas(64, 64, g => { const c = g.createRadialGradient(32, 32, 2, 32, 32, 31); c.addColorStop(0, "#fff"); c.addColorStop(1, "#fff0"); g.fillStyle = c; g.fillRect(0, 0, 64, 64); }),
};
const looks = {};                       // one material for each kind of mark and colour
const skin = (kind, color, opacity = 1) => looks[kind + color] ||= new THREE.MeshStandardMaterial({ map: MARK[kind], color, opacity, roughness: .7, transparent: true, depthWrite: false, polygonOffset: true, polygonOffsetFactor: -4, polygonOffsetUnits: -4 });
const pale = c => "#" + new THREE.Color(c).lerp(new THREE.Color("#fff"), .45).getHexString();
const patch = new THREE.PlaneGeometry(1, 1), scars = [], feel = new THREE.Raycaster(), ALONG = new THREE.Vector3(), OUT = new THREE.Vector3();
let stale = false, worn = {}, puffAt = 0, sore = {};
const spot = (robot, x, y, z) => robot.localToWorld(new THREE.Vector3(x, y, z));
const shape = robot => robot === melty ? body : robot;
const touch = (robot, from, way, reach) => {
  feel.set(from, way); feel.far = reach;
  return feel.intersectObject(shape(robot), true).find(h => h.object.geometry !== patch && h.object.parent !== sweep && h.face);
};
// The robot's surface nearest a point on it, given in its own frame.
function surface(robot, at) {
  const p = spot(robot, ...at), flatOut = Math.hypot(at[0], at[1]) || 1; let best = null, off = .009;
  for (const d of [[at[0] / flatOut, at[1] / flatOut, 0], [0, 0, 1], [0, 0, -1], [1, 0, 0], [0, 1, 0], [0, -1, 0]]) {
    const way = new THREE.Vector3(...d).applyQuaternion(robot.quaternion), h = touch(robot, p.clone().addScaledVector(way, .04), way.negate(), .06);
    if (h && h.point.distanceTo(p) < off) { off = h.point.distanceTo(p); best = h; }
  }
  return best;
}
// Lay a mark on the surface, its length along `along` (world), kept on the surface.
function lay(robot, hit, mat, along, long, wide) {
  const home = hit.object.parent; OUT.copy(hit.face.normal).transformDirection(hit.object.matrixWorld);
  ALONG.copy(along).addScaledVector(OUT, -along.dot(OUT)); if (ALONG.lengthSq() < .01) return; ALONG.normalize();
  const mid = hit.point.clone(), on = k => touch(robot, mid.clone().addScaledVector(ALONG, k * long / 2).addScaledVector(OUT, .005), OUT.clone().negate(), .008);
  for (; long > .005; long *= .8) {       // a hit on an edge marks the side of it that is there
    const a = on(1), b = on(-1); if (a && b) break;
    if (a || b) mid.addScaledVector(ALONG, (a ? 1 : -1) * long / 4);
  }
  const o = new THREE.Mesh(patch, mat), axes = new THREE.Matrix4().makeBasis(ALONG, new THREE.Vector3().crossVectors(OUT, ALONG), OUT);
  o.position.copy(home.worldToLocal(mid.addScaledVector(OUT, .0003)));
  o.quaternion.setFromRotationMatrix(axes).premultiply(home.getWorldQuaternion(new THREE.Quaternion()).invert());
  o.scale.set(long, wide, 1); o.receiveShadow = true; home.add(o);
  scars.push(o); if (scars.length > 70) scars.shift().removeFromParent();
  if (robot === melty) stale = true;
}
const metal = m => m.metalness > .5;
// `at`: where it was struck, in its own frame.
function struck(robot, at, joules) {
  robot.updateMatrixWorld(true);
  const hit = surface(robot, at); if (!hit) return;
  sore[robot === melty ? "us" : "them"] = at;
  // Our teeth and flat blades cut level, 5 and 3 mm deep in the robot's height. Upright discs
  // and drums cut up and down. Wedges and frames only scuff.
  const armed = foeInfo.weapon, level = robot === foe || armed === "bar" || !armed;
  const over = new THREE.Vector3(0, 0, 1).applyQuaternion(robot.quaternion), out = spot(robot, ...at).sub(robot.position);
  const along = level ? new THREE.Vector3().crossVectors(over, out).normalize() : over.clone().addScaledVector(out.normalize(), .5);
  const steelHit = metal(hit.object.material), cut = !steelHit && joules >= 4 && (robot === foe || armed);
  const long = Math.min(.034, .008 + .0046 * Math.sqrt(joules)), base = robot === melty ? "#8b8e93" : pale("#" + hit.object.material.color.getHexString());
  if (cut) lay(robot, hit, skin("cut", base), along, long, Math.min(.008, .004 + .00015 * joules));
  else lay(robot, hit, skin("scratch", steelHit ? "#ffffff" : base, .8), along, long, .007);
  if (cut) chip(robot, hit.point, Math.min(5, joules / 8));
}

// Chips lie where they fall until the next match.
const CHIPS = 120, chips = [], chipped = new THREE.InstancedMesh(new THREE.TetrahedronGeometry(.0055), paint("#ffffff", .6), CHIPS), still = new THREE.Object3D();
chipped.castShadow = true; chipped.frustumCulled = false; chipped.count = 0; scene.add(chipped);
function chip(robot, at, n) {
  const colours = robot === melty ? ["#25272a", "#25272a", "#f07a22", "#7fb23c"] : [foeInfo.c, foeInfo.c, "#1d1e20", "#d5d9dc"];
  for (let i = 0; i < n; i++) {
    const a = Math.random() * 6.283, v = .5 + 2.2 * Math.random(), k = chips.length < CHIPS ? chips.length : Math.random() * CHIPS | 0;
    chips[k] = { p: [at.x, at.y, at.z + .01], v: [v * Math.cos(a), v * Math.sin(a), .6 + 1.8 * Math.random()], r: [Math.random() * 6, Math.random() * 6], w: 30 * Math.random(), size: .5 + 1.1 * Math.random(), fresh: true };
    chipped.setColorAt(k, new THREE.Color(colours[Math.random() * 4 | 0]));
  }
  chipped.count = chips.length; if (chipped.instanceColor) chipped.instanceColor.needsUpdate = true;
}
function fall(dt) {
  chips.forEach((c, k) => {
    if (!c.v && !c.fresh) return;
    c.fresh = false;
    if (c.v) {
      c.v[2] -= 9.8 * dt; for (let i = 0; i < 3; i++) c.p[i] += c.v[i] * dt; c.r[0] += c.w * dt; c.r[1] += .7 * c.w * dt;
      for (let i = 0; i < 2; i++) if (Math.abs(c.p[i]) > 1.21) { c.p[i] = Math.sign(c.p[i]) * 1.21; c.v[i] *= -.4; }
      if (c.p[2] < .002) { c.p[2] = .002; if (Math.abs(c.v[2]) < .4) c.v = null; else { c.v[2] *= -.35; c.v[0] *= .6; c.v[1] *= .6; c.w *= .5; } }
    }
    still.position.set(...c.p); still.rotation.set(c.r[0], c.r[1], 0); still.scale.set(c.size, c.size, .45 * c.size); still.updateMatrix(); chipped.setMatrixAt(k, still.matrix); chipped.instanceMatrix.needsUpdate = true;
  });
}

const smoke = Array.from({ length: 36 }, () => { const o = new THREE.Sprite(new THREE.SpriteMaterial({ map: soft, color: "#3a3632", transparent: true, depthWrite: false })); o.visible = false; scene.add(o); return o; });
function puff(at, thick) {
  const o = smoke.find(q => !q.visible); if (!o) return;
  o.position.copy(at); o.t = 0; o.thick = thick; o.lean = [(Math.random() - .5) * .12, (Math.random() - .5) * .12]; o.visible = true;
}
// Where each part sits, so it can smoke and scorch: robot, then x, y, z on it.
const SEAT = { motorA: [melty, -.0575, 0, .015], motorB: [melty, .0575, 0, .015], boardUs: [melty, 0, .02, .015], boardThem: [foe, -.02, 0, .015] };
const SMOKES = 2.5;       // s after a part burns out
function wear(dt) {
  puffAt -= dt;
  for (const k in SEAT) if (s[k] >= 1) {
    const [robot, x, y, z] = SEAT[k];
    if (worn[k] === undefined) {
      worn[k] = s.time; robot.updateMatrixWorld(true);
      const h = touch(robot, spot(robot, .8 * x, y, .08), new THREE.Vector3(0, 0, -1).applyQuaternion(robot.quaternion), .1);
      if (h) lay(robot, h, skin("scorch", "#0c0906", .75), new THREE.Vector3(1, 0, 0).applyQuaternion(robot.quaternion), .026, .026);
    }
    if (puffAt < 0 && s.time - worn[k] < SMOKES) puff(spot(robot, x, y, z), .2 * (1 - (s.time - worn[k]) / SMOKES));
  }
  if (puffAt < 0) puffAt = .12;
  for (const o of smoke) if (o.visible) {
    o.t += dt; o.visible = o.t < 1.1; o.position.x += o.lean[0] * dt; o.position.y += o.lean[1] * dt; o.position.z += .16 * dt;
    o.scale.setScalar(.02 + .06 * o.t); o.material.opacity = o.thick * Math.min(1, o.t * 8) * (1 - o.t / 1.1);
  }
  // A worn frame cracks inwards from where it was last struck.
  for (const [k, robot, who] of [["frameUs", melty, "us"], ["frameThem", foe, "them"]]) for (const w of [.65, 1]) if (s[k] >= w && !worn[k + w] && sore[who]) {
    worn[k + w] = true; robot.updateMatrixWorld(true);
    const at = sore[who], r = Math.hypot(at[0], at[1]) || 1, q = robot === melty ? .05 / r : .45, inward = new THREE.Vector3(-at[0], -at[1], 0).normalize().applyQuaternion(robot.quaternion);
    for (const z of robot === melty ? [1, -1] : [1]) {
      const h = touch(robot, spot(robot, q * at[0], q * at[1], .08 * z), new THREE.Vector3(0, 0, -z).applyQuaternion(robot.quaternion), .1);
      if (h) lay(robot, h, skin("crack", "#ffffff"), inward, robot === melty ? .045 : .035, robot === melty ? .012 : .01);
    }
  }
  mount.rotation.x = foeInfo.weapon && s.blade >= 1 ? .2 : 0;                                          // a weapon off its mounts
  wheels.forEach((w, k) => { w.rotation.z = .2 * Math.max(0, (k ? s.wheelR : s.wheelL) - .5); });       // and a bent axle
}
function mend() {
  for (const o of scars) o.removeFromParent(); if (scars.length) stale = true; scars.length = chips.length = chipped.count = 0; worn = {}; sore = {}; puffAt = 0;
  for (const o of smoke) o.visible = false; mount.rotation.x = 0;
}

// Marks that a match leaves on the floor.
const MARKS = 1024, marks = canvas(MARKS, MARKS, () => { }), ink = marks.image.getContext("2d"); let wet = 0;
marks.generateMipmaps = false; marks.minFilter = THREE.LinearFilter;     // it is sent again as marks are made
add(scene, new THREE.PlaneGeometry(2.44, 2.44), new THREE.MeshBasicMaterial({ map: marks, transparent: true, depthWrite: false, polygonOffset: true, polygonOffsetFactor: -1 }), 0, 0, .0006).castShadow = false;
const onFloor = v => (v / 2.44 + .5) * MARKS;
function mark(x0, y0, x1, y1, wide, strength, color = "26,18,12", ends = "round") {
  ink.strokeStyle = `rgba(${color},${strength})`; ink.lineWidth = wide / 2.44 * MARKS; ink.lineCap = ends;
  ink.beginPath(); ink.moveTo(onFloor(x0), MARKS - onFloor(y0)); ink.lineTo(onFloor(x1), MARKS - onFloor(y1)); ink.stroke(); wet++;
}
function wipe() { ink.clearRect(0, 0, MARKS, MARKS); marks.needsUpdate = true; }

// A smear behind anything thrown across the arena.
const smudge = color => {
  const N = 12, g = new THREE.BufferGeometry(), at = new Float32Array(N * 6), c = new Float32Array(N * 8), idx = [];
  for (let i = 0; i < N - 1; i++) idx.push(2 * i, 2 * i + 1, 2 * i + 2, 2 * i + 1, 2 * i + 3, 2 * i + 2);
  g.setIndex(idx); g.setAttribute("position", new THREE.BufferAttribute(at, 3)); g.setAttribute("color", new THREE.BufferAttribute(c, 4));
  const m = new THREE.MeshBasicMaterial({ color, vertexColors: true, transparent: true, depthWrite: false, side: THREE.DoubleSide }), o = new THREE.Mesh(g, m); o.frustumCulled = false; scene.add(o);
  const been = [];
  return {
    m, clear() { been.length = 0; o.visible = false; },
    step(x, y, z, t, half) {
      if (been.length && t < been[0][3]) been.length = 0;
      if (!been.length || t > been[0][3]) been.unshift([x, y, z, t]);
      while (been.length > 60 || (been.length && t - been[been.length - 1][3] > .1)) been.pop();
      const fast = been.length > 2 ? Math.hypot(x - been[been.length - 1][0], y - been[been.length - 1][1]) / (t - been[been.length - 1][3]) : 0;
      o.visible = fast > .9; if (!o.visible) return;
      for (let i = 0; i < N; i++) {
        const f = i / (N - 1) * (been.length - 1), a = been[Math.floor(f)], b = been[Math.ceil(f)], k = f % 1, near = been[Math.max(0, Math.floor(f) - 1)], far = been[Math.min(been.length - 1, Math.floor(f) + 1)];
        let dx = near[0] - far[0], dy = near[1] - far[1]; const n = Math.hypot(dx, dy) || 1, wide = half * (1 - .45 * i / N); dx /= n; dy /= n;
        const px = a[0] + (b[0] - a[0]) * k, py = a[1] + (b[1] - a[1]) * k, pz = a[2] + (b[2] - a[2]) * k;
        at.set([px - dy * wide, py + dx * wide, pz, px + dy * wide, py - dx * wide, pz], 6 * i);
        const alpha = .22 * clamp((fast - .9) / 2.5, 0, 1) * (1 - i / (N - 1)) ** 1.4; c.set([1, 1, 1, alpha, 1, 1, 1, alpha], 8 * i);
      }
      g.attributes.position.needsUpdate = g.attributes.color.needsUpdate = true;
    },
  };
};
const trailUs = smudge("#2c2622"), trailThem = smudge("#888");

/* ---------------------------------------------------------------- the match */

// menu, count (3, 2, 1), fight, after (both off, coasting), result
// The settings, by the name or id of their controls, remembered between visits.
const opt = {}, controls = [...$("sets").elements].filter(e => e.type === "radio" || e.type === "checkbox");
function settle() { for (const e of controls) if (e.type === "checkbox") opt[e.id] = e.checked; else if (e.checked) opt[e.name] = e.value; sound.on = opt.sound; }
try {
  const kept = JSON.parse(localStorage.getItem("melty-settings")) || {};
  for (const e of controls) if (e.type === "checkbox") e.checked = kept[e.id] ?? e.checked; else if (kept[e.name] === e.value) e.checked = true;
} catch { }
settle();
$("sets").addEventListener("change", () => { settle(); try { localStorage.setItem("melty-settings", JSON.stringify(opt)); } catch { } });
$("sets").addEventListener("submit", e => e.preventDefault());

let phase = "menu", since = 0, sim = null, s = {}, paused = false, debt = 0, auto = false, called = "";
let practice = false, film = [], bigAt = 0, reel = 0, best = { rpm: 0 }, endedAt = 0, seen = { us: 0, them: 0 }, foeUp = true, flipAt = -9, seed = 1 + Math.floor(Math.random() * 1e6);
const keys = new Set(); let drag = null, stick = { x: 0, y: 0, trim: 0 }, trick = 0, padFire = false, padCoin = false, padCar = false, padHold = false, padBack = false, padAgain = false;

const START = { frameUs: 0, frameThem: 0, boardUs: 0, boardThem: 0, motorA: 0, motorB: 0, wheelL: 0, wheelR: 0, blade: 0, x: -.9, y: 0, z: 0, qw: 1, qx: 0, qy: 0, qz: 0, fx: .9, fy: 0, fz: 0, fqw: 0, fqx: 0, fqy: 0, fqz: 1, weapon: 0, rpm: 0, led: 0, hurtUs: 0, hurtThem: 0, time: 0, end: 0, count: 0, dead: 0 };
const read = view => {
  const was = s.weapon; FIELDS.forEach((k, i) => s[k] = view[i]);
  s.spin = turnRate(was, s.weapon); return s;
};
// Of trick_phase_t in tricks.h.
const CAR_DRIVE = 8, CAR_BRAKE = 9, DONE = 13;
const turnRate = (a, b, t = STEP / TICKS) => wrap(b - a) / t;

// Matches you drove any of come first, then the auto driver's own.
function tally(id, won, own) {
  let book = {};
  try { book = JSON.parse(localStorage.getItem("melty-record")) || {}; } catch { }
  if (won !== undefined) { const r = book[id] ||= [0, 0, 0, 0], k = (own ? 0 : 2) + (won ? 0 : 1); r[k] = (r[k] || 0) + 1; try { localStorage.setItem("melty-record", JSON.stringify(book)); } catch { } }
  return book[id];
}
const put = (to, x, y, z) => { const g = new THREE.Group(); g.position.set(x, y, z); to.add(g); return g; };
// A tile for each opponent, with its picture taken on the page's own canvas.
function lineup() {
  const booth = new THREE.Scene(), eye = new THREE.PerspectiveCamera(24, 4 / 3, .02, 3), key = new THREE.DirectionalLight("#fff", 2.2);
  eye.up.set(0, 0, 1); eye.position.set(.3, -.36, .27); eye.lookAt(.008, 0, .003); key.position.set(.3, -.5, .9);
  booth.environment = scene.environment; booth.add(key, new THREE.HemisphereLight("#fff", "#a89b88", .9), foe);
  foe.position.set(0, 0, 0); foe.quaternion.identity();
  gl.setPixelRatio(1); gl.setSize(320, 240, false); gl.setClearColor(0, 0);
  for (const f of FOES) {
    dress(f); weapon.visible = true; sweep.visible = false;
    if (f.id === "dojo") for (const [x, y] of [[-.06, .1], [-.09, .02], [-.02, .13]]) pin(put(foe, x, y, .01)).scale.setScalar(.72);
    gl.render(booth, eye);
    const b = document.createElement("button"), shot = document.createElement("canvas"); shot.width = 320; shot.height = 240;
    shot.getContext("2d").drawImage(cv, 0, 0); b.type = "button"; b.dataset.v = f.id;
    b.style.cssText = `--c:${f.c};--k:${f.dark ? "#fff" : "#1d150d"}`; b.append(shot, f.name); $("foes").append(b);
  }
  $("foes").style.setProperty("--n", FOES.length); scene.add(foe); size();
}
function choose(f) {
  dress(f); const r = tally(f.id);
  $("who").hidden = f.id === "dojo"; $("fight").textContent = !sim ? "Loading" : f.id === "dojo" ? "Train" : "Fight";
  $("who-name").textContent = f.name; $("about").textContent = f.about; const line = (who, w = 0, l = 0) => w + l ? [`${who}: ${w} won, ${l} lost`] : [];
  $("tally").textContent = r ? [...line("You", r[0], r[1]), ...line("Auto driver", r[2], r[3])].join(". ") : "";
  for (const b of $("foes").children) b.setAttribute("aria-pressed", b.dataset.v === f.id);
}
function menu() {
  mend();
  $("drill").hidden = true; gym.visible = false; squares.visible = true; for (const o of hoops) o.visible = false;
  phase = "menu"; since = 0; s = { ...START, z: .0205, fz: foeInfo.wheel?.z || .0201 }; call("");
  $("menu").hidden = false; $("reel").hidden = $("result").hidden = $("score").hidden = $("foot").hidden = true;
  choose(foeInfo);
  driver(auto);
}
function driver(a) {
  if (!a && phase !== "menu" && best) best.own = true;
  auto = a; $("tricks").hidden = a || byRadio(); if (a) ask(0); $("auto").textContent = a ? "Take over" : "Auto driver";
  for (const b of $("who").children) b.setAttribute("aria-pressed", (b.dataset.v === "auto") === a);
}
// The tricks switch: 0 off, 1 the coin spin, 2 car mode, 3 a hop. Asking for the same one again ends it.
function ask(t) {
  trick = t === trick ? 0 : t;
  for (const b of $("tricks").children) b.setAttribute("aria-pressed", +b.dataset.v === trick);
}
function begin() {
  if (!sim) return;
  sound.start(); document.activeElement?.blur();
  sim.start(foeInfo.id, foeInfo.kind, foeInfo.robot || 0, 13, +opt.mu, +opt.cut, +opt.hold, +opt.calm, ++seed, quick, +opt.practice);
  dojo = foeInfo.id === "dojo"; practice = dojo || opt.practice; if (trick) ask(0);
  read(sim.run(1, 0, 0, 0, 0)); pins = parted = told = 0; struckJ = 0; blow = null; go = null;
  if (dojo) driver(false); $("auto").hidden = dojo;
  gym.visible = dojo; squares.visible = !dojo; $("stand").hidden = $("drill").hidden = !dojo; for (const o of hoops) o.visible = false;
  tuned = false;
  phase = "count"; since = 0; film = []; best = { rpm: 0, own: !auto }; bigAt = 0; seen = { us: 0, them: 0 }; foeUp = true; flipAt = -9; debt = 0; sparks.length = 0; been.us = been.them = null; lost.clear(); mend(); for (const o of bits) o.visible = false; stop = 0; wipe(); trailUs.clear(); trailThem.clear(); called = "";
  $("menu").hidden = $("reel").hidden = $("result").hidden = true; $("score").hidden = dojo; $("foot").hidden = false; pause(false);
  if (dojo) { phase = "fight"; since = 9; pick(drill); }        // nobody to count down for
}
// Leave a match early. It doesn't go on the record.
function quit() {
  if (phase === "after") return result();       // it is already decided
  if (phase !== "fight" && phase !== "count") return;
  pause(false); drag = null; $("thumb").hidden = true;
  sparks.length = 0; for (const o of bits) o.visible = false;
  document.querySelectorAll(".hit").forEach(e => e.remove());
  wipe(); trailUs.clear(); trailThem.clear();
  menu(); $("fight").focus({ preventScroll: true });
}
// The dojo. Each drill starts when you drive into the white ring and is timed. Once it is
// done the ring comes back, so another go needs no button.
let pins = 0, parted = 0, told = 0;          // what the referee has called so far
let dojo = false, struckJ = 0, blow = null, down = 0;
const LAY = { pins: 1, ball: 2, block: 4, posts: 8 };      // as in world3d.h
const HOME = [-.45, 0], HOOP = .14, HOLD_S = 10, BLOCK_J = 150;
const GATES = [[-.125, -.62], [.1, -.9], [.325, -.62], [.8, -.45], [.6, .55], [0, .75], [-.6, .55]];
const DRILLS = {
  gates: { name: "Gates", lay: LAY.posts, at: r => GATES[r.n], done(r) {
    if (Math.hypot(s.x - GATES[r.n][0], s.y - GATES[r.n][1]) < HOOP) { r.n++; sound.tick(); }
    return r.n / GATES.length;
  } },
  follow: { name: "Follow", lay: 0, at: r => [-.45 * Math.cos(.28 * r.t), .55 * Math.sin(.56 * r.t)], size: 1.45, done(r, dt) {
    const [x, y] = this.at(r); r.in = Math.hypot(s.x - x, s.y - y) < HOOP * this.size; if (r.in) r.n += dt;
    return r.n / HOLD_S;
  } },
  pins: { name: "Pins", lay: LAY.pins, done: () => down / 6, look: () => {
    const up = things.slice(0, 6).filter(o => o.userData.up); return up.length ? [0, 1].map(k => up.reduce((a, o) => a + o.position.getComponent(k), 0) / up.length) : null;
  } },
  block: { name: "Block", lay: LAY.block, done: r => r.n / BLOCK_J, look: () => [s.fx, s.fy] },
  free: { name: "Free", lay: 15 },
};
let drill = "gates", go = null, took = 0, armed = false, bests = {};
try { drill = localStorage.getItem("melty-drill") || drill; bests = JSON.parse(localStorage.getItem("melty-drills")) || {}; } catch { }
if (!DRILLS[drill]) drill = "gates";
const seconds = t => t.toFixed(1);
$("drills").innerHTML = Object.entries(DRILLS).map(([k, d]) => `<button type="button" data-v="${k}">${d.name}</button>`).join("");
$("drills").addEventListener("click", e => { const b = e.target.closest("button"); if (b) { pick(b.dataset.v); b.blur(); } });

// The rings on the floor: the one to drive to, and the one after it.
const hoops = [0, 1].map(() => {
  const o = new THREE.Group(), flat = opacity => new THREE.MeshBasicMaterial({ color: "#fff", transparent: true, opacity, depthWrite: false, toneMapped: false });
  add(o, new THREE.RingGeometry(HOOP - .014, HOOP, 72), flat(1)).castShadow = false; add(o, new THREE.CircleGeometry(HOOP - .014, 72), flat(1)).castShadow = false;
  o.position.z = .0012; o.visible = false; scene.add(o); return o;
});
function hoop(o, at, color, line, fill, size = 1) {
  o.visible = !!at; if (!at) return;
  o.position.x = at[0]; o.position.y = at[1]; o.scale.set(size, size, 1);
  o.children.forEach((c, i) => { c.material.color.set(color); c.material.opacity = i ? fill : line; });
}
// Where to look, besides at us.
const goal = () => { const d = DRILLS[drill]; return drill === "free" ? null : !go ? HOME : d.look ? d.look() : d.at(go); };

function place() {
  if (!dojo) return;
  const v = sim.props(); down = 0;
  things.forEach((o, i) => {
    const k = 5 + 7 * i; o.position.set(v[k], v[k + 1], v[k + 2]); o.quaternion.set(v[k + 4], v[k + 5], v[k + 6], v[k + 3]); o.visible = v[k] < 2;
    if (i < 6) { o.userData.up = 1 - 2 * (v[k + 4] ** 2 + v[k + 5] ** 2) > .7; if (!o.userData.up) down++; }
  });
  posts.visible = !!(DRILLS[drill].lay & LAY.posts);
  const d = DRILLS[drill], best = bests[drill], beat = 1 + .25 * Math.sin(since * 5);
  if (drill === "free") hoops.forEach(o => o.visible = false);
  else if (!go) { hoop(hoops[0], HOME, "#fff", .95, calm ? .2 : .2 * beat); hoop(hoops[1], null); }
  else {
    hoop(hoops[0], d.at?.(go), "#cfe85a", .95, go.in ? .45 : .2, d.size); hoop(hoops[1], drill === "gates" ? GATES[go.n + 1] : null, "#fff", .4, 0);
  }
  $("time").hidden = $("bar").hidden = drill === "free";
  $("time").firstElementChild.textContent = seconds(go ? go.t : took);
  $("best").textContent = best ? `best ${seconds(best)}` : ""; $("bar").firstElementChild.style.width = `${100 * (go ? go.part : 0)}%`;
}
function train(dt) {
  const v = sim.props(), j = v[1] - struckJ; struckJ = v[1];
  if (go) {
    go.t += dt; if (drill === "block") go.n += j;
    go.part = Math.min(1, DRILLS[drill].done(go, dt));
    if (go.part >= 1) {
      const t = took = go.t, old = bests[drill]; go = null; armed = false;
      if (!old || t < old) { bests[drill] = t; try { localStorage.setItem("melty-drills", JSON.stringify(bests)); } catch { } }
      call(seconds(t), !old || t < old ? "New best" : `Best ${seconds(old)}`, 900); told = since + 1.8;
    }
  } else if (drill !== "free") {
    const far = Math.hypot(s.x - HOME[0], s.y - HOME[1]);
    if (far > 2 * HOOP) armed = true;
    // Things knocked about since the last go are put back as the clock starts.
    if (armed && far < HOOP) { go = { t: 0, n: 0, part: 0 }; sim.lay(DRILLS[drill].lay); place(); sound.tick(true); }
  }
  if (j > .02) { blow ||= { j: 0 }; blow.j += j; blow.t = s.time; blow.at = [v[2], v[3], v[4]]; }
  if (!blow || s.time - blow.t < .04) return;
  const [x, y, z] = blow.at, n = blow.j; blow = null;
  if (n < .3) return;
  burst(x, y, z, Math.min(n, 12), s.y - y, x - s.x); sound.hit(Math.max(1, n), x); shake = Math.max(shake, Math.min(.7, n / 30));
  if (n >= 1) shout(x, y, .08, `${Math.round(n)} J`, "#dff07a");
}
// Another go, from wherever we are.
function tidy() {
  if (!dojo || phase !== "fight") return;
  go = null; took = 0; armed = Math.hypot(s.x - HOME[0], s.y - HOME[1]) > HOOP; sim.lay(DRILLS[drill].lay); wipe(); place();
}
function pick(d) {
  drill = d; try { localStorage.setItem("melty-drill", d); } catch { }
  for (const b of $("drills").children) b.setAttribute("aria-pressed", b.dataset.v === d);
  $("stand").textContent = d === "free" ? "Reset" : "Retry"; tidy();
}
function pause(p) { paused = p; $("pause").textContent = p ? "Resume" : "Pause"; sound.pause(p); }

function call(text, small = "", beep = 0) {
  const now = small + "|" + text; if (now === called) return; called = now;
  const c = $("call"); c.textContent = text;
  if (small) { const e = document.createElement("small"); e.textContent = small; c.prepend(e); }
  c.classList.remove("pop"); if (text) { void c.offsetWidth; c.classList.add("pop"); }
  if (beep) beep > 800 ? sound.horn(.7) : sound.tick(text === "10");
}
const point = new THREE.Vector3();
function shout(x, y, z, text, color) {
  point.set(x, y, z).project(cam);
  const e = document.createElement("div"); e.className = "hit"; e.textContent = text; e.style.color = color; document.body.append(e);
  const px = clamp((point.x + 1) / 2 * innerWidth, 30, innerWidth - 60), py = (1 - point.y) / 2 * innerHeight - 40;
  e.animate([{ transform: `translate(${px}px,${py}px) scale(1.4)`, opacity: 1 }, { transform: `translate(${px}px,${py - 26}px)`, opacity: 1, offset: .25 }, { transform: `translate(${px}px,${py - 60}px)`, opacity: 0 }], { duration: 1100, easing: "ease-out" }).onfinish = () => e.remove();
}

// An EdgeTX radio, such as the Zorro, as a USB joystick: channels 1 to 8 are axes and
// the rest buttons. Its switches go through the robot's own code (radio() in web3d.c).
const RADIO = /1209.*4f54|zorro|edgetx|opentx|radiomaster/i, MODES = ["Stopped", "SPIN", "DRIFT"];
// `keys`: the keyboard drives although it is plugged in, until the radio moves again.
const radio = { on: false, ch: [], state: 0, start: false, keys: false, last: [] };
function tune() {
  let pad;
  try { pad = [...navigator.getGamepads()].find(p => p?.connected && RADIO.test(p.id)); } catch { }
  if (!!pad !== radio.on) {
    radio.on = !!pad; radio.start = true; radio.keys = false; radio.last = [];
    if (!pad && !auto && phase === "fight") pause(true);     // the robot would stop too
    if (pad && trick) ask(0);
    $("rc-on").hidden = !pad; $("tricks").hidden = auto || byRadio();
  }
  if (!pad) { if (radio.state) sim?.radio(0, Array(10).fill(0)); radio.state = 0; $("rc").textContent = $("rc-menu").textContent = ""; $("rc-how").textContent = "Not connected. Plug it in by USB, choose USB Joystick (HID) on its screen, then press SA."; return false; }
  const ch = radio.ch = Array.from({ length: 10 }, (_, i) => i < 8 ? pad.axes[i] ?? NaN : pad.buttons[i - 8]?.pressed ? 1 : -1);
  if (!radio.last.length) radio.last = [...ch];
  if (ch.some((v, i) => Math.abs(v - radio.last[i]) > .2)) { radio.last = [...ch]; hand(false); }
  // Some browsers pass on only six axes, which leaves out SB and SC.
  const seen = [...ch], short = Number.isNaN(ch[7]); if (short) seen[7] = 1;
  radio.drive = { x: seen[0], y: seen[1], trim: 0 };
  const was = radio.state & 3; radio.state = sim ? sim.radio(1, seen) : 0;
  const arm = radio.state & 3, mode = radio.state >> 2 & 3;
  if (arm === 2 && was !== 2 && auto && phase === "fight") driver(false);
  if (ch[8] > 0 && !radio.start && !$("settings").open) { if (phase === "menu" || phase === "result") begin(); else tidy(); }
  radio.start = ch[8] > 0;
  $("rc").textContent = auto || radio.keys ? "" : arm === 0 ? "Flip SF up, then down to arm" : arm === 1 ? "Flip SF down to arm"
    : mode === 1 && Math.hypot(seen[0], seen[1]) > .3 ? "SPIN doesn’t steer. Move SC up to DRIFT"
    : mode ? `${MODES[mode]} at ${radio.state & 16 ? 75 : 65}%` : "Stopped. Move SC to spin";
  $("rc-menu").textContent = "Zorro connected. SA starts, SF arms.";
  if ($("settings").open) meters(short);
  return !radio.keys;
}
// Whether the radio drives. Pressing a key takes over from it; moving it takes over again.
const byRadio = () => radio.on && !radio.keys;
function hand(keys) {
  if (!radio.on || radio.keys === keys) return;
  radio.keys = keys; if (trick) ask(0);
  $("tricks").hidden = auto || byRadio();
}
// Settings shows every channel, to check the radio against the robot.
function meters(short) {
  for (const e of $("rc-bars").children) {
    const v = radio.ch[e.dataset.ch - 1], b = e.querySelector("i"); e.classList.toggle("none", Number.isNaN(v));
    b.style.left = 50 + 50 * Math.min(v || 0, 0) + "%"; b.style.width = 50 * Math.abs(v || 0) + "%";
  }
  $("rc-how").textContent = short ? "Connected, but this browser can’t read SB or SC, so the robot stays in DRIFT. Chrome can." : "Connected.";
}

function sticks() {
  if (tune()) return radio.drive;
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
    const hold = pad.buttons[9]?.pressed, back = pad.buttons[8]?.pressed;
    if (hold && !padHold && phase === "fight") pause(!paused);
    if (back && !padBack) quit();
    const coin = pad.buttons[2]?.pressed, car = pad.buttons[3]?.pressed;
    if (phase === "fight" && (coin && !padCoin || car && !padCar)) { if (auto) driver(false); ask(car ? 2 : 1); }
    const again = pad.buttons[1]?.pressed; if (again && !padAgain) tidy();
    padCoin = coin; padCar = car; padAgain = again;
    padFire = fire; padHold = hold; padBack = back;
  }
  return { x, y, trim };
}

// What a replay needs. The first 17 are blended between steps.
const FILMED = ["x", "y", "z", "qw", "qx", "qy", "qz", "fx", "fy", "fz", "fqw", "fqx", "fqy", "fqz", "weapon", "rpm", "led", "time", "wheelL", "wheelR"];
// Run the physics for `dt` of match time, keeping every step for the replay.
let pace = 1;
// Whether this device needs the coarser physics to keep up with real time.
let quick = 0;
function trial() {
  let best = 1e9;
  sim.start(foeInfo.id, foeInfo.kind, foeInfo.robot || 0, 13, 1, 1, 0, 0, 1, 0);
  for (let i = 0; i < 4; i++) { const t = performance.now(); sim.run(TICKS / 10, 0, 0, 0, 0); best = Math.min(best, performance.now() - t); }
  if (best > 60) quick = 1;            // 100 ms of match, and drawing needs time too
}
function run(dt) {
  debt = Math.min(debt + dt * TICKS, 160);
  const start = performance.now();
  let asked = 0, done = 0;
  while (debt >= STEP) {
    debt -= STEP; asked++;
    if (performance.now() - start > 22) continue;      // a slow device gets slow motion
    done++;
    read(sim.run(STEP, auto ? 0 : byRadio() ? (opt.line ? 4 : 3) : stick.trim ? 1 : 2, stick.x, stick.y, stick.trim, trick));
    if (trick && s.trick === DONE) ask(0);
    if (phase === "fight" || (phase === "after" && since < .4)) film.push(FILMED.map(k => s[k]));
    if (phase !== "result") notice();
    if (dojo) train(STEP / TICKS);
  }
  place();
  if (film.length > 6000) film.splice(0, 2000);
  if (asked) pace = mix(pace, done / asked, .05);
  if (pace < .9) quick = 1;             // from the next match
}
// Knocks: a sudden change of speed that did no damage. Speeds are over 4 ms.
const been = { us: null, them: null };
function knocks(who, x, y, z, half) {
  const w = been[who] ||= { x, y, z, vx: 0, vy: 0, vz: 0, wait: 0, n: 0 };
  if (++w.n % 2) return;
  const t = 2 * STEP / TICKS, vx = (x - w.x) / t, vy = (y - w.y) / t, vz = (z - w.z) / t, dv = Math.hypot(vx - w.vx, vy - w.vy), drop = vz - w.vz;
  const fast = Math.hypot(vx, vy);
  if (z < half + .008 && fast > .7 && Math.hypot(x - w.x, y - w.y) < .1)
    if (who === "us") mark(w.x, w.y, x, y, .1, Math.min(.018, .006 * fast), "26,18,12", "butt"); else for (const k of [-1, 1]) mark(w.x - k * vy / fast * .06, w.y + k * vx / fast * .06, x - k * vy / fast * .06, y + k * vx / fast * .06, .012, Math.min(.2, .04 * fast));
  Object.assign(w, { x, y, z, vx, vy, vz }); w.wait -= t;
  if (w.wait > 0 || s.time < .1) return;
  const wall = Math.max(Math.abs(x), Math.abs(y)) > 1.08, close = Math.hypot(s.x - s.fx, s.y - s.fy) < .24;
  if (wall && dv > .8) { sound.knock("wall", dv, x); w.wait = .09; if (dv > 2) { shake = Math.max(shake, Math.min(.6, dv / 10)); burst(x * 1.05, y * 1.05, .02, Math.min(3, dv)); } }
  else if (close && dv > .5 && !open) { sound.knock("body", dv, x); w.wait = .12; }
  else if (drop > .7 && z < half + .02) { sound.knock("floor", drop * 2, x); w.wait = .1; }
}
// Parts that have just broken: say so, and throw the bits.
const PARTS = [["motorA", "Motor out", 1], ["motorB", "Motor out", 1], ["wheelL", "Wheel off", 0], ["wheelR", "Wheel off", 0], ["blade", "Weapon dead", 0],
  ["frameUs", "Frame broken", 1], ["frameThem", "Frame broken", 0], ["boardUs", "Electronics dead", 1], ["boardThem", "Electronics dead", 0]];
let lost = new Set();
function broken() {
  for (const [k, text, us] of PARTS) if (s[k] >= 1 && !lost.has(k)) {
    lost.add(k); shout(us ? s.x : s.fx, us ? s.y : s.fy, .12, text, us ? "#ff8d7c" : "#f7f0df"); sound.hit(12, s.fx);
    if (k.startsWith("wheel")) loose(k === "wheelL" ? 0 : 1);
  }
}
// Hits, as the damage totals move.
let open = null;
let hits = {};      // the hardest contact on each robot in the blow going on
function notice() {
  for (const [k, x, y, z, j] of [["us", s.usX, s.usY, s.usZ, s.usJ], ["them", s.themX, s.themY, s.themZ, s.themJ]]) if (j > 0 && !(hits[k]?.j > j)) hits[k] = { at: [x, y, z], j };
  knocks("us", s.x, s.y, s.z, .021); knocks("them", s.fx, s.fy, s.fz, .02);
  const them = s.hurtThem - seen.them, us = s.hurtUs - seen.us;
  if (them > .05 || us > .05) {
    open ||= { them: 0, us: 0 }; open.them += them; open.us += us; open.t = s.time; seen.them = s.hurtThem; seen.us = s.hurtUs;
  } else if (them < 0 || us < 0) { seen.them = s.hurtThem; seen.us = s.hurtUs; }
  if (open && s.time - open.t > .04) {
    const { them, us, t } = open, j = Math.max(them, us), x = (s.x + s.fx) / 2, y = (s.y + s.fy) / 2; open = null;
    if (j >= 1) {
      { // the teeth go clockwise from above, so sparks leave square to the line between the robots
        const ax = s.fx - s.x, ay = s.fy - s.y; burst(x, y, .03, j, ay, -ax);
      }
      sound.hit(j, x); if (j >= 10 && !calm) stop = Math.min(.12, .03 + j * .003);
      for (let i = 0; i < Math.min(5, j / 5); i++) { const a = Math.random() * 6.28, l = .01 + Math.random() * .03; mark(x + .02 * Math.cos(a), y + .02 * Math.sin(a), x + l * Math.cos(a), y + l * Math.sin(a), .003, .5, "214,186,140"); }
      shake = Math.max(shake, Math.min(1, j / 30));
      if (them >= 4) shout(x, y, .06, `${Math.round(them)} J`, "#dff07a");
      if (us >= 4) shout(s.x, s.y, .06, `${Math.round(us)} J`, "#ff8d7c");
      if (j >= 4) bigAt = t;
      if (them >= 1.5 && hits.them) struck(foe, hits.them.at, them); if (us >= 1.5 && hits.us) struck(melty, hits.us.at, us);
      hits = {};
    }
  }
  broken();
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
  call(judged ? "Time" : how); sound.horn(1.2);
}
function result() {
  phase = "result"; since = 0; reel = 0; call(""); document.querySelectorAll(".hit").forEach(e => e.remove());
  const [how, won] = HOW[best.end], judged = best.end === 5 || best.end === 6;
  if (won !== null) tally(foeInfo.id, !!won, best.own);
  $("won").textContent = won === null ? "No contest" : won ? (auto ? "The auto driver wins" : "You win") : `${foeInfo.name} wins`;
  const ours = best.cards.flat().reduce((a, b) => a + b, 0);
  $("how").textContent = judged ? `Judges’ decision, ${Math.max(ours, 51 - ours)} to ${Math.min(ours, 51 - ours)}` : won === null ? "The physics failed, so this one doesn’t count" : `${how} at ${clock(endedAt)}`;
  $("cards").hidden = !judged;
  $("cards").innerHTML = "<tr><th></th><th>Damage</th><th>Control</th><th>Aggression</th><th>Total</th></tr>" + best.cards.map((c, i) => `<tr><td>Judge ${i + 1}</td>${c.map((n, k) => `<td>${n} of ${[6, 6, 5][k]}</td>`).join("")}<td>${c[0] + c[1] + c[2]} of 17</td></tr>`).join("");
  $("stats").innerHTML = [[`${Math.round(best.dealt)} J`, "damage done"], [`${Math.round(best.taken)} J`, "damage taken"], [`${Math.round(best.hit)} J`, "best hit"]].map(([n, t]) => `<div><b>${n}</b><span>${t}</span></div>`).join("");
  $("result").hidden = false; $("foot").hidden = true; for (const o of bits) o.visible = false;
}

/* ---------------------------------------------------------------- drawing */

const qa = new THREE.Quaternion(), qb = new THREE.Quaternion(), up = new THREE.Vector3(), side = new THREE.Vector3(), Z = new THREE.Vector3(0, 0, 1);
const look = new THREE.Vector3(0, 0, 0), eye = new THREE.Vector3(0, -2, 1.5), want = new THREE.Vector3(), wantEye = new THREE.Vector3();
let roll = 0, last = { x: 0, y: 0 }, lit = 0;
const wrap = a => a - 2 * Math.PI * Math.round(a / (2 * Math.PI));
// `slow` is how fast it is being shown, which decides how much blurs.
function pose(p, slow, dt) {
  melty.position.set(p.x, p.y, p.z); melty.quaternion.set(p.qx, p.qy, p.qz, p.qw).normalize();
  foe.position.set(p.fx, p.fy, p.fz); foe.quaternion.set(p.fqx, p.fqy, p.fqz, p.fqw).normalize(); foe.visible = p.fx < 2;
  weapon.rotation[flat ? "z" : "y"] = flat ? p.weapon : -p.weapon;
  up.set(0, 0, 1).applyQuaternion(melty.quaternion); const over = up.z < 0; if (over) up.negate();

  // A little more than one picture's worth, so that pictures overlap as they do in the eye.
  const rate = p.rpm / 9.549 * slow, turned = Math.abs(rate) * 1.25 / 60;
  // Up on its rim it turns about another axis than the blur does.
  whirl.visible = turned > .25 && up.z > .8; body.visible = !whirl.visible;
  smear.value = Math.sign(rate) * (over ? -1 : 1) * Math.min(turned, 2 * Math.PI);
  const fast = Math.abs(p.spin || 0) * slow / 60 > 1.6;
  weapon.visible = !fast; sweep.visible = fast;

  // It is lit while the light, on the robot's y axis, passes the way it calls forward.
  side.set(0, 1, 0).applyQuaternion(melty.quaternion);
  const yaw = wrap(Math.atan2(side.y, side.x) - Math.PI / 2 - p.led), swept = paused ? 0 : Math.abs(rate) * dt;
  const on = Math.abs(p.rpm) > 250 && phase !== "after" && (swept > 2 || Math.abs(yaw) < FLASH / 2 + swept / 2);
  lit = on ? 1 : lit * Math.exp(-dt / .07); arc.visible = pool.visible = lit > .02;
  arc.position.copy(melty.position); arc.quaternion.setFromUnitVectors(Z, up).multiply(qa.setFromAxisAngle(Z, p.led));
  pool.position.set(p.x, p.y, 0); pool.rotation.z = p.led;
  for (const k of [0, 1]) wheels[k] && (wheels[k].visible = !((k ? p.wheelR : p.wheelL) >= 1));
  const near = clamp(1.2 - p.z / .15, 0, 1);
  for (const o of arc.children) o.material.opacity = lit;
  pool.children[0].material.opacity = lit * near;

  const h = 2 * Math.atan2(p.fqz, p.fqw), dx = p.fx - last.x, dy = p.fy - last.y; last = { x: p.fx, y: p.fy }; foeRate = mix(foeRate, dt > 0 ? Math.min(3, Math.hypot(dx, dy) / dt / slow) : 0, .3);
  if (Math.hypot(dx, dy) < .2) roll += (dx * Math.cos(h) + dy * Math.sin(h)) / .02;
  for (const w of wheels) w.rotation.y = roll;
}
// How far the picture's middle is moved, as a share of the screen, to clear the panel.
const aside = { x: 0, y: 0 }; let settled = false;
function shoot(dt, p) {
  // In the menu the robots go below the words, unless there is room beside them.
  const tray = phase === "menu" ? $("tray").offsetHeight : 0, wide = cam.aspect,
    words = tray && wide < 1.6 ? $("top").offsetHeight : 0,
    narrow = wide < 1 ? 1 / wide ** .8 : 1, mode = opt.cam, panel = phase === "menu" || phase === "result";
  scene.fog.near = 4 * narrow; scene.fog.far = 9 * narrow;      // it stands farther back on a tall screen
  let ease = 5;
  if (phase === "menu") {
    // Between the words and the tray.
    const a = -1.25 + (calm ? 0 : .2 * Math.sin(since * .25)), room = Math.max(.3, 1 - (tray + words) / innerHeight), d = Math.max(.42 / room, (wide < 1 ? .74 : .56) / wide / (words ? 1 : .85));
    want.set(0, 0, .01); wantEye.set(d * Math.cos(a), d * Math.sin(a), d * .5); ease = 8;
  } else {
    // In practice only we are worth watching.
    const near = practice && phase !== "result", to = dojo && near ? goal() : null,
      dx = to ? to[0] - p.x : near ? 0 : p.fx - p.x, dy = to ? to[1] - p.y : near ? 0 : p.fy - p.y, far = Math.max(dojo ? .45 : 0, Math.hypot(dx / Math.min(1.5, wide), dy));
    want.set(p.x + dx / 2, p.y + dy / 2, .02); if (dojo) { ease = 2.5; if (!to) want.multiplyScalar(wide < 1 ? .9 : .6); }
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
  const lift = (tray - words) / 2 / innerHeight;
  aside.x = mix(aside.x, !panel || words || wide <= 1 ? 0 : tray ? .12 : .24, k); aside.y = mix(aside.y, tray ? lift : panel && wide <= 1 ? .27 : 0, k);
  cam.setViewOffset(innerWidth, innerHeight, -aside.x * innerWidth, aside.y * innerHeight, innerWidth, innerHeight);
  cam.position.copy(eye);
  shake *= Math.exp(-7 * dt);
  if (shake > .01 && !calm) { const n = performance.now(); cam.position.x += .014 * shake * Math.sin(n * .09); cam.position.z += .012 * shake * Math.sin(n * .13); }
  // Nothing comes this close, and it leaves depth to tell thin layers apart from far away.
  cam.near = clamp(.1 * eye.distanceTo(look), .02, .8); cam.updateProjectionMatrix();
  cam.lookAt(look);
}

const blend = (a, b, k) => {
  const o = {}; FILMED.forEach((n, i) => o[n] = i < 17 ? mix(a[i], b[i], k) : a[i]);
  qa.set(a[4], a[5], a[6], a[3]).slerp(qb.set(b[4], b[5], b[6], b[3]), k); [o.qx, o.qy, o.qz, o.qw] = qa.toArray();
  qa.set(a[11], a[12], a[13], a[10]).slerp(qb.set(b[11], b[12], b[13], b[10]), k); [o.fqx, o.fqy, o.fqz, o.fqw] = qa.toArray();
  if (Math.abs(a[14] - b[14]) > 3.2) o.weapon = b[14];
  o.spin = turnRate(a[14], b[14], b[17] - a[17] || 1);
  return o;
};
// The biggest hit once more, at a twelfth of the speed.
const REEL = 1 / 12, BEFORE = .1, AFTER = .3;
function replay(dt) {
  const from = film.findIndex(f => f[17] >= bigAt - BEFORE), at = bigAt - BEFORE + reel;
  reel += dt * REEL;
  let i = Math.max(from, 0); while (i < film.length - 2 && film[i + 1][17] < at) i++;
  const a = film[i], b = film[i + 1] || a;
  return blend(a, b, clamp((at - a[17]) / (b[17] - a[17] || 1), 0, 1));
}

let then = 0, inked = 0, foeRate = 0;
function frame(now) {
  requestAnimationFrame(frame);
  const dt = Math.min(.05, (now - then) / 1000 || 0); if (then) adapt((now - then) / 1000); then = now;
  const u = sticks(); stick = u;
  let p = s, slow = 1;
  if (!paused) since += dt;
  if (phase === "menu") {
    p = { ...START, x: -.11, z: .0205, qw: Math.cos(since * .15), qz: Math.sin(since * .15), fx: .1, fy: .12, fz: foeInfo.wheel?.z || .0201, fqw: Math.cos(-1.05), fqz: Math.sin(-1.05) };
  } else if (phase === "count") {
    const n = Math.floor(since / .8);
    if (n < 3) call(String(3 - n), "", 440);
    else { phase = "fight"; since = 0; call("Fight", "", 880); }
  } else if ((phase === "fight" || phase === "after") && !paused) {
    slow = +opt.rate; if (stop > 0) { stop -= dt; slow *= .08; }
    run(dt * slow);
    if (phase === "fight") {
      const n = Math.abs(s.count), whole = Math.floor(n) + (s.dead ? 1 : 0);
      if (s.end) finish();
      else if (whole >= (s.dead ? 1 : 4)) call(String(Math.min(10, whole)), `${s.count < 0 ? "Holy Guacamole" : foeInfo.name} is ${s.dead ? "down" : "not moving"}`, 520);
      // Pins: count them, then say what the referee did about it.
      else if (s.parted > parted) { parted = s.parted; told = since + 2; call("Unstuck", "Both back to their squares", 660); }
      else if (s.pins > pins) { pins = s.pins; told = since + 2; call("Let go", "Pinned for 5 seconds", 660); }
      else if (since < told) { /* leave it up */ }
      else if (s.pinned >= 2 && s.pinned < 5) call(String(Math.floor(s.pinned)), "Pinned");
      else if (since > .8 || called !== "|Fight") call("");
    } else if (since > 1.9) result();
  } else if (phase === "result") {
    const again = film.length > 2 && bigAt > 0 && reel < BEFORE + AFTER;
    if (again) { p = replay(dt); slow = REEL; } else run(dt);      // then the robots where they stopped
    if ($("reel").hidden === again) { $("reel").hidden = !again; settled = false; }
  }

  pose(p, slow, dt);
  const go = auto ? { x: s.stickX, y: s.stickY } : u, m = Math.hypot(go.x, go.y);
  push.visible = phase === "fight" && m > .1 && !s.dead;
  if (push.visible) { const a = Math.atan2(go.y, go.x); push.position.set(p.x + .125 * Math.cos(a), p.y + .125 * Math.sin(a), .004); push.rotation.z = a - Math.PI / 2; push.material.opacity = .35 + .45 * m; }
  shoot(dt, p); if (!paused) effects(dt * (phase === "fight" ? slow : 1));
  if (phase === "fight" || phase === "after") { trailUs.step(p.x, p.y, p.z, s.time, .075); trailThem.step(p.fx, p.fy, p.fz, s.time, .055); } else { trailUs.clear(); trailThem.clear(); }
  if (wet && ++inked % 4 === 0) { marks.needsUpdate = true; wet = 0; }
  sound.run(phase === "fight" || phase === "after" ? { rpm: Math.abs(s.rpm), spin: Math.abs(s.spin || 0), foe: foeRate, z: s.z, x: s.x, fx: s.fx, kind: foeInfo.weapon, full: foeInfo.full || 1000, slow } : null);

  if (phase !== "menu") {
    const t = phase === "fight" || phase === "count" ? s.time : endedAt, left = Math.max(0, MATCH_S - t);
    $("clock").textContent = clock(practice ? t : Math.ceil(left)); $("clock").classList.toggle("late", !practice && left <= 15);
    // The bar runs out when the robot does: a frame, the electronics or both wheels.
    const worst = (frame, board, a, b) => 100 * (1 - Math.min(1, Math.max(frame, board, Math.min(a, b)))) + "%";
    $("hpu").style.width = worst(s.frameUs, s.boardUs, s.motorA, s.motorB); $("hpt").style.width = worst(s.frameThem, s.boardThem, s.wheelL, s.wheelR);
    for (const [k] of PARTS) { const e = $(k), v = s[k] || 0; if (!e) continue;
      e.style.setProperty("--w", v); e.classList.toggle("out", v >= 1); }
    const car = s.trick === CAR_DRIVE || s.trick === CAR_BRAKE;
    $("rpm").textContent = car ? s.speed.toFixed(1) : Math.round(Math.abs(s.rpm) / 10) * 10;
    $("unit").textContent = car ? "m/s" : "rpm";
  }
  if (stale) { stale = false; retake(); }
  gl.render(scene, cam);
}

/* ---------------------------------------------------------------- controls */

$("foes").addEventListener("click", e => { const b = e.target.closest("button"); if (b) choose(FOES.find(f => f.id === b.dataset.v)); });
$("who").addEventListener("click", e => { const b = e.target.closest("button"); if (b) driver(b.dataset.v === "auto"); });
$("fight").addEventListener("click", begin); $("again").addEventListener("click", begin); $("other").addEventListener("click", menu);
$("auto").addEventListener("click", e => { driver(!auto); e.currentTarget.blur(); });
$("tricks").addEventListener("click", e => { const b = e.target.closest("button"); if (b && phase === "fight") ask(+b.dataset.v); b?.blur(); });
$("pause").addEventListener("click", e => { pause(!paused); e.currentTarget.blur(); });
$("quit").addEventListener("click", quit);
$("stand").addEventListener("click", e => { tidy(); e.currentTarget.blur(); });
let held = false;
for (const b of document.querySelectorAll(".set")) b.addEventListener("click", () => { held = paused; if (phase === "fight") pause(true); $("settings").showModal(); });
$("done").addEventListener("click", () => $("settings").close());
$("settings").addEventListener("click", e => { if (e.target === $("settings")) $("settings").close(); });      // the backdrop
$("settings").addEventListener("close", () => { if (phase === "fight") pause(held); document.activeElement?.blur(); });

addEventListener("keydown", e => {
  if (e.ctrlKey || e.metaKey || e.altKey || $("settings").open) return;
  const k = e.key.toLowerCase(), playing = phase === "fight" || phase === "count";
  if (playing && /^(arrow|[wasdqecv ]$)/.test(k)) { e.preventDefault(); hand(true); if (auto) driver(false); }
  if (k === "t" && playing && !dojo) driver(!auto);
  if ((k === "c" || k === "v" || k === " ") && phase === "fight" && !e.repeat) { ask(k === "c" ? 1 : k === "v" ? 2 : 3); }
  if (k === "x" && !e.repeat) quit();
  if (k === "r" && !e.repeat) tidy();
  if (dojo && playing && /^[1-5]$/.test(k)) pick(Object.keys(DRILLS)[k - 1]);
  if ((k === "p" || k === "escape") && phase === "fight" && !e.repeat) pause(!paused);
  if (k === "enter" && (phase === "menu" || phase === "result") && document.activeElement?.tagName !== "BUTTON") begin();
  keys.add(k);
});
addEventListener("keyup", e => keys.delete(e.key.toLowerCase()));
addEventListener("blur", () => keys.clear());
for (const tap of ["touchend", "pointerup", "keydown"]) document.addEventListener(tap, () => sound.wake(), true);
document.addEventListener("visibilitychange", () => { if (document.hidden && phase === "fight") pause(true); });
let from = null; const thumb = $("thumb");
cv.addEventListener("pointerdown", e => {
  if (phase !== "fight" && phase !== "count") return;
  try { cv.setPointerCapture(e.pointerId); } catch { }
  from = [e.clientX, e.clientY]; drag = { x: 0, y: 0 }; hand(true); if (auto) driver(false);
  thumb.hidden = false; thumb.style.left = from[0] + "px"; thumb.style.top = from[1] + "px"; thumb.firstElementChild.style.transform = "";
});
cv.addEventListener("pointermove", e => {
  if (!from) return;
  const x = (e.clientX - from[0]) / 55, y = (from[1] - e.clientY) / 55, n = Math.max(1, Math.hypot(x, y));
  drag = { x: x / n, y: y / n }; thumb.firstElementChild.style.transform = `translate(${drag.x * 45}px,${-drag.y * 45}px)`;
});
for (const n of ["pointerup", "pointercancel"]) cv.addEventListener(n, () => { from = drag = null; thumb.hidden = true; });

// Draw fewer pixels when frames come slowly, unless that turns out not to help.
let sharp = 1, frames = 0, spent = 0, before = 0, tuned = false;
function adapt(dt) {
  if (tuned || dt > 1 || sharp < .4) return;
  spent += dt;
  if (++frames < 45) return;
  const mean = spent / frames; frames = spent = 0;
  if (before && mean > .9 * before) { sharp /= .75; before = 0; tuned = true; size(); return; }
  before = 0;
  if (mean > 1 / 45) { before = mean; sharp *= .75; size(); }
}
function size() {
  const w = innerWidth, h = innerHeight;
  gl.setPixelRatio(Math.min(2, devicePixelRatio || 1) * sharp); gl.setSize(w, h, false); cam.aspect = w / h; cam.updateProjectionMatrix();
}
const fit = new ResizeObserver(size);
fit.observe(document.documentElement);

lineup(); dress(FOES[1]); menu(); requestAnimationFrame(frame);
(async () => {
  if (document.readyState === "loading") await new Promise(r => addEventListener("DOMContentLoaded", r));
  try { sim = await loadLive(); trial(); $("fight").disabled = false; choose(foeInfo); }
  catch (e) { $("fight").textContent = "Can’t start"; $("fight").title = e.message; console.error(e); }
})();
}
