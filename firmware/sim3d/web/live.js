// The 3D match, live. MuJoCo and match.wasm (web3d.c) share one memory, so the
// C code reads and writes mjModel and mjData directly.
@@MUJOCO_JS@@
{
const FOES = @@FOES@@;
const unpack = async b64 => new Uint8Array(await new Response(
  new Blob([Uint8Array.from(atob(b64), c => c.charCodeAt(0))]).stream().pipeThrough(new DecompressionStream("gzip"))).arrayBuffer());
const FIELDS = 60, BLOCK = 1 << 20;

window.loadLive = async () => {
  const [big, small] = await Promise.all([unpack("@@MUJOCO_WASM@@"), unpack("@@MATCH_WASM@@")]);
  let c;
  const M = await loadMujoco({ instantiateWasm(imports, done) {
    WebAssembly.instantiate(big, imports).then(({ module, instance }) => { c = instance.exports; done(instance, module); });
    return {};
  } });
  const raw = o => new Int32Array(c.memory.buffer)[o.$$.ptr / 4];
  // match.wasm was linked to sit at a fixed address. Hold that much of
  // MuJoCo's memory for it, first thing.
  const block = c.malloc(BLOCK);
  let m, d, xml;
  const env = {
    memory: c.memory,
    sinf: Math.sin, cosf: Math.cos, atanf: Math.atan, atan2f: Math.atan2, logf: Math.log,
    fmodf: (a, b) => a % b, fmod: (a, b) => a % b,
    sin: Math.sin, cos: Math.cos, atan2: Math.atan2, acos: Math.acos, asin: Math.asin, pow: Math.pow,
    mj_loadXML() { m = M.MjModel.from_xml_string(xml); return raw(m); },
    mj_makeData() { d = new M.MjData(m); return raw(d); },
    mj_step() { M.mj_step(m, d); }, mj_forward() { M.mj_forward(m, d); },
    mj_resetData() { M.mj_resetData(m, d); }, mj_setConst() { M.mj_setConst(m, d); },
    mj_deleteData() { d.delete(); }, mj_deleteModel() { m.delete(); },
  };
  const { instance: { exports: s } } = await WebAssembly.instantiate(small, { env });
  if (block > s.lowest() || block + BLOCK < s.highest()) throw new Error("the two programs overlap in memory");
  const look = ptr => new Float32Array(c.memory.buffer, ptr, FIELDS);
  return {
    start(foe, kind, robot, tactic, mu, steerCut, hold, calm, seed, quick, practice) {
      xml = FOES[foe];
      if (!s.start(kind, robot, tactic, mu, steerCut, hold, calm, seed, quick, practice)) throw new Error("the match would not start");
    },
    props: () => new Float32Array(c.memory.buffer, s.props(), 61),
    lay: what => s.lay(what),
    radio: (link, c) => s.radio(link, c[0], c[1], c[3], c[4], c[5], c[7], c[9]),
    run: (ticks, manual, x, y, trim, trick = 0) => look(s.run(ticks, manual, x, y, trim, trick)),
  };
};
}
