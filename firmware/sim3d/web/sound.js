// Every sound in the match, made from scratch. Nothing here is a recording.
// The motors follow NASA's measurements of small brushless motors (Henderson et
// al., https://ntrs.nasa.gov/citations/20180005580): little hum, most of the
// tone at 6 and 12 times the electrical rate, loudest where the frame rings
// near 1.2 and 5 kHz, over a rush of noise at 2 to 4 kHz.
//   start()      after a click, as browsers want     run(state) every picture, null for quiet
//   hit(j, x)    a weapon hit of j joules            knock(kind, dv, x)  "wall", "body" or "floor"
//   tick(last)   the countdown and the ten-count     horn(long)          start and end
// x is where in the arena, m, for left and right.
function makeSound() {
  let ear = null;
  const clamp = (v, a, b) => Math.max(a, Math.min(b, v)), TAU = 2 * Math.PI;

  const fill = (ctx, secs, f, channels = 1) => {
    const n = Math.round(secs * ctx.sampleRate), b = ctx.createBuffer(channels, n, ctx.sampleRate);
    for (let c = 0; c < channels; c++) f(b.getChannelData(c), ctx.sampleRate, n);
    return b;
  };
  // A collision is a burst of separate knocks a few ms apart. Its shape follows hits
  // in recorded matches: nearly all noise with no clear note, from the floor's thump
  // up to a 12 kHz crack, a quick drop and then the arena's slow tail. Solid parts
  // screwed together don't sing, so the steel only colours it.
  //   bands  [Hz, loudness, seconds to die away] of the noise    steel  the same for the ring
  //   thump  [Hz, loudness, seconds] of the floor or wall moving
  const struck = (ctx, secs, { knocks, spread, crack, bands, steel = [0, 0], thump }) => fill(ctx, secs, (d, sr, n) => {
    const hits = [];
    for (let k = 0, t = 0; k < knocks; k++, t += spread * (.3 + 1.4 * Math.random())) hits.push([Math.floor(t * sr), k ? (.2 + .5 * Math.random()) * .85 ** k : 1]);
    const burst = (last, f) => { for (const [at, loud] of hits) for (let i = 0, m = Math.min(n - at, 7 * last * sr); i < m; i++) f(at + i, loud * Math.exp(-i / sr / last) * (Math.random() * 2 - 1)); };
    burst(.0009, (i, v) => { d[i] += crack * v; });
    for (const [hz, loud, last] of bands) {                      // each band about an octave wide
      const x = new Float32Array(n), w = TAU * hz / sr, a = Math.sin(w) / 1.4, c = -2 * Math.cos(w), top = 1 + a;
      burst(last, (i, v) => { x[i] += v; });
      let x1 = 0, x2 = 0, y1 = 0, y2 = 0; const g = loud / Math.sqrt(hz / 1000);
      for (let i = 0; i < n; i++) { const y = (a * (x[i] - x2) - c * y1 - (1 - a) * y2) / top; x2 = x1; x1 = x[i]; y2 = y1; y1 = y; d[i] += g * y; }
    }
    // The steel ring's bending notes, each split and smeared by the screws and teeth.
    for (const hz of RING) for (let k = 0; k < 3; k++) {
      const f = hz * (.88 + .24 * Math.random()), g = steel[0] * (.3 + Math.random()) / 3, last = steel[1] * (.5 + Math.random()) * 3200 / (hz + 1600), at = TAU * Math.random();
      if (g) for (const [from, loud] of hits) for (let i = 0, m = Math.min(n - from, 6 * last * sr); i < m; i++) d[from + i] += g * loud * Math.sin(at + TAU * f * i / sr) * Math.exp(-i / sr / last);
    }
    const [hz, loud, last] = thump;
    for (let i = 0, a = 0; i < n; i++) { const t = i / sr; a += TAU * hz * (1 + .8 * Math.exp(-t / .012)) / sr; d[i] += loud * Math.sin(a) * Math.exp(-t / last) * Math.min(1, t / .0015); }
    let most = 0; for (const v of d) most = Math.max(most, Math.abs(v));
    for (let i = 0; i < n; i++) d[i] = 1.05 * Math.tanh(1.8 * d[i] / most) * Math.min(1, (n - i) / 400);
  });
  // Bending of our steel ring, 162 mm across and 6 by 4.8 mm, in its own plane and out of it.
  const RING = [1270, 1609, 2450, 3085, 3950, 4988, 7320, 9100];

  function open(ctx) {
    const out = ctx.createGain(), press = ctx.createDynamicsCompressor(), dry = ctx.createGain(), room = ctx.createConvolver(), wet = ctx.createGain();
    press.threshold.value = -16; press.ratio.value = 6; press.attack.value = .002; press.release.value = .16;
    // An 8 ft plastic box, heard from just outside.
    room.buffer = fill(ctx, .9, (d, sr, n) => {
      let l = 0; for (let i = 0; i < n; i++) { const t = i / sr; l += (.25 + .5 * Math.exp(-t / .08)) * (Math.random() * 2 - 1 - l); d[i] = t < .005 ? 0 : l * (Math.exp(-t / .12) + 2 * Math.exp(-t / .02)); }
    }, 2);
    wet.gain.value = .9; dry.connect(press); dry.connect(room).connect(wet).connect(press); press.connect(out).connect(ctx.destination);

    const osc = (type, to) => { const o = ctx.createOscillator(); if (typeof type === "string") o.type = type; else o.setPeriodicWave(type); if (to) o.connect(to); o.start(); return o; };
    const gain = (v, to) => { const g = ctx.createGain(); g.gain.value = v; g.connect(to); return g; };
    const band = (type, hz, q, to) => { const f = ctx.createBiquadFilter(); f.type = type; f.frequency.value = hz; f.Q.value = q; f.connect(to); return f; };
    const hiss = fill(ctx, 2.3, d => { for (let i = 0; i < d.length; i++) d[i] = Math.random() * 2 - 1; });
    const air = to => { const n = ctx.createBufferSource(); n.buffer = hiss; n.loop = true; n.connect(to); n.start(0, Math.random() * 2); return n; };
    const rough = fill(ctx, 3.1, (d, sr) => { let l = 0; for (let i = 0; i < d.length; i++) { l += .002 * (Math.random() * 2 - 1 - l); d[i] = l * 38; } });
    const wander = to => { const n = ctx.createBufferSource(); n.buffer = rough; n.loop = true; n.connect(to); n.start(0, Math.random() * 3); };
    const sung = new Float32Array(25); for (const [k, v] of [[1, .22], [2, .3], [3, .05], [4, .12], [5, .06], [6, 1], [7, .05], [8, .06], [10, .06], [12, .55], [18, .22], [24, .12]]) sung[k] = v;
    const wave = ctx.createPeriodicWave(new Float32Array(25), sung);
    // One motor in its frame. Its pitch and loudness are never quite steady.
    const motor = (to, cents = 0) => {
      const m = { level: gain(0, to) };
      const ring = band("peaking", 5000, 2.2, m.level); ring.gain.value = 11;
      const ring2 = band("peaking", 1200, 2.5, ring); ring2.gain.value = 8;
      m.cut = band("highpass", 260, .5, ring2); m.beat = gain(.8, m.cut);
      m.osc = osc(wave, m.beat); m.osc.detune.value = cents; wander(gain(22, m.osc.detune)); wander(gain(.5, m.beat.gain));
      m.rushLevel = gain(0, m.level); air(band("bandpass", 2900, .7, m.rushLevel));
      return m;
    };
    const spot = () => { const p = ctx.createStereoPanner(); p.connect(dry); return p; };

    // Ours: two motors on a rim that swings them at us and away, 60 times a
    // second, so each one's pitch and loudness beat with the spin.
    const us = { pan: spot() };
    us.motors = [0, 1].map(i => {
      const m = motor(us.pan, 14 * i); m.turn = osc("sine", null);
      m.bend = gain(0, m.osc.detune); m.swing = gain(i ? -.28 : .28, m.beat.gain); m.turn.connect(m.bend); m.turn.connect(m.swing);
      return m;
    });
    us.windLevel = gain(0, us.pan); us.chop = gain(.6, us.windLevel); us.wind = band("bandpass", 500, .5, us.chop); air(us.wind); us.pass = osc("sine", gain(.35, us.chop.gain));
    us.rollLevel = gain(0, us.pan); us.rattle = gain(.6, us.rollLevel); us.roll = band("bandpass", 380, .6, us.rattle); air(us.roll); us.lap = osc("sine", gain(.4, us.rattle.gain));

    // Theirs: a weapon motor and its blade, and a drive through small gears.
    const them = { pan: spot() };
    them.motor = motor(them.pan);
    them.windLevel = gain(0, them.pan); them.chop = gain(.5, them.windLevel); them.wind = band("bandpass", 900, .6, them.chop); air(them.wind); them.pass = osc("sine", gain(.5, them.chop.gain));
    them.driveLevel = gain(0, them.pan); them.gear = band("bandpass", 1900, .7, them.driveLevel); them.drive = osc("sawtooth", gain(.5, them.gear)); wander(gain(60, them.drive.detune));
    them.grit = gain(.6, them.gear); air(them.grit);

    // Several of each, so that no two hits in a row sound the same.
    const some = make => [0, 1, 2, 3, 4].map(make);
    const metal = (k, l) => [[260, .6 * k, .7 * l], [600, .7 * k, .6 * l], [1300, .9 * k, .8 * l], [2600, 1.1 * k, l], [5200, 1.2 * k, .8 * l], [9500, 1.1 * k, .5 * l]];
    const bank = {
      small: some(() => struck(ctx, .2, { knocks: 2, spread: .004, crack: 1.3, bands: metal(.8, .008), steel: [.07, .012], thump: [150, .14, .02] })),
      mid: some(() => struck(ctx, .4, { knocks: 4, spread: .006, crack: 1.6, bands: metal(1, .018), steel: [.09, .02], thump: [105, .28, .045] })),
      big: some(() => struck(ctx, .7, { knocks: 7, spread: .008, crack: 2, bands: metal(1.2, .032), steel: [.11, .03], thump: [82, .42, .07] })),
      // 6 mm polycarbonate in a frame: a slap, then the sheet flexing.
      wall: some(() => struck(ctx, .4, { knocks: 3, spread: .005, crack: .9, bands: [[180, .5, .03], [600, .35, .01], [1500, .6, .009], [3200, .7, .007], [6500, .5, .004]], thump: [98, .3, .045] })),
      body: some(() => struck(ctx, .15, { knocks: 3, spread: .009, crack: .9, bands: [[700, .3, .004], [1800, .7, .006], [4200, .8, .005], [8000, .5, .003]], thump: [210, .2, .01] })),
      // Nylon and rubber on plywood.
      floor: some(() => struck(ctx, .25, { knocks: 3, spread: .014, crack: .4, bands: [[220, .45, .014], [650, .3, .007], [1700, .5, .005], [3800, .35, .003]], thump: [118, .26, .028] })),
      tick: some(() => struck(ctx, .3, { knocks: 1, spread: 0, crack: .3, bands: [[1900, .5, .006]], thump: [880, 1, .03] })),
    };
    return { ctx, out, dry, us, them, bank, spot, gain, last: {} };
  }

  const play = (name, loud, x = 0, pitch = 1, t = ear.ctx.currentTime) => {
    const { ctx, bank, dry, last } = ear;
    const k = last[name] = ((last[name] ?? -1) + 1 + Math.floor(Math.random() * 3)) % bank[name].length;
    const n = ctx.createBufferSource(), g = ctx.createGain(), p = ctx.createStereoPanner();
    n.buffer = bank[name][k]; n.playbackRate.value = pitch * (.96 + .08 * Math.random()); g.gain.value = loud; p.pan.value = clamp(x * .55, -.8, .8);
    n.connect(g).connect(p).connect(dry); n.start(t);
  };

  // An iPhone on silent mutes a page's sound unless the page says it is a player,
  // like a video. Older iPhones can't be told, so there a silent clip does the same.
  let clip = null;
  const loudspeaker = () => {
    if (navigator.audioSession) { try { navigator.audioSession.type = "playback"; return; } catch { /* use the clip */ } }
    if (clip || !/iP(hone|ad|od)/.test(navigator.userAgent)) return;
    const n = 4000, v = new DataView(new ArrayBuffer(44 + n)), text = (at, t) => [...t].forEach((c, i) => v.setUint8(at + i, c.charCodeAt(0)));
    text(0, "RIFF"); v.setUint32(4, 36 + n, true); text(8, "WAVEfmt "); v.setUint32(16, 16, true); v.setUint16(20, 1, true); v.setUint16(22, 1, true);
    v.setUint32(24, 8000, true); v.setUint32(28, 8000, true); v.setUint16(32, 1, true); v.setUint16(34, 8, true); text(36, "data"); v.setUint32(40, n, true);
    for (let i = 0; i < n; i++) v.setUint8(44 + i, 128);
    clip = new Audio(URL.createObjectURL(new Blob([v.buffer], { type: "audio/wav" }))); clip.loop = true; clip.play().catch(() => { clip = null; });
  };

  let on = true, held = false, quietUntil = 0;
  return {
    start(ctx) {
      if (!ctx) loudspeaker();
      if (ear) { this.wake(); return; }
      try { ear = open(ctx || new AudioContext()); this.wake(); } catch (e) { console.warn("No sound:", e); }
    },
    // Phones only let sound start from a tap, and stop it again after a call or a
    // trip to another app, so every tap calls this.
    wake() { if (ear && !held && ear.ctx.state !== "running") ear.ctx.resume?.().catch(() => {}); },
    pause(p) { held = p; if (ear) p ? ear.ctx.suspend() : this.wake(); },
    set on(v) { on = v; if (ear) ear.out.gain.setTargetAtTime(v ? .68 : 0, ear.ctx.currentTime, .02); },
    run(s, t = ear?.ctx.currentTime) {
      if (!ear) return;
      const { us, them } = ear, to = (p, v, k = .03) => p.setTargetAtTime(v, t, k);
      to(ear.out.gain, on ? .68 : 0, .02);
      if (!s) { for (const g of [us.windLevel, us.rollLevel, them.windLevel, them.driveLevel, ...[...us.motors, them.motor].map(m => m.level)]) to(g.gain, 0, .12); return; }
      const turn = s.rpm / 60 * s.slow, k = clamp(s.rpm / 3500, 0, 1.1), up = clamp((s.z - .026) / .03, 0, 1), duck = t < quietUntil ? .5 : 1;
      to(us.pan.pan, clamp(s.x * .55, -.8, .8)); to(them.pan.pan, clamp(s.fx * .55, -.8, .8));
      // Working hard is louder: spinning up after a hit, not at full speed.
      const work = clamp((s.rpm - (us.was ?? s.rpm)) / 25, 0, 1); us.was = s.rpm; us.work = (us.work ?? 0) * .93 + .07 * work;
      const sing = Math.max(8, turn * 2.74 * 7);              // the wheels turn 2.74 times a turn; 7 pole pairs
      for (const m of us.motors) {
        to(m.osc.frequency, sing); to(m.turn.frequency, Math.max(.5, turn)); to(m.bend.gain, 75 * k);     // 15 m/s at the rim
        to(m.level.gain, .1 * k ** .6 * (1 + .9 * us.work) * duck); to(m.rushLevel.gain, .5 * k * k + .5 * us.work);
      }
      to(us.pass.frequency, 2 * turn); to(us.wind.frequency, 300 + 900 * k); to(us.windLevel.gain, .5 * k ** 2.5 * duck);
      to(us.lap.frequency, Math.max(.5, turn * 2.74)); to(us.rollLevel.gain, .35 * Math.min(1, k * 1.6) * (1 - up) * duck);
      const spin = s.spin / 6.283 * s.slow, w = clamp(s.spin / ({ vertical: 1257, drum: 1676, bar: 838 }[s.kind] || 1000), 0, 1.1), heavy = s.kind === "bar" ? 1.5 : 1;
      to(them.motor.osc.frequency, Math.max(8, spin * 7)); to(them.motor.level.gain, .09 * w ** .7 * duck); to(them.motor.rushLevel.gain, .5 * w * w);
      to(them.pass.frequency, 2 * spin); to(them.wind.frequency, (500 + 1100 * w) / heavy); to(them.windLevel.gain, .3 * heavy * w ** 2.5 * duck);
      const v = Math.min(3, s.foe); to(them.drive.frequency, (160 + 420 * v) * s.slow); to(them.driveLevel.gain, v > .05 ? .03 + .035 * v : 0, .05);
    },
    hit(j, x = 0, t) {
      if (!ear) return;
      const size = j < 5 ? "small" : j < 16 ? "mid" : "big";
      play(size, clamp(.75 + j * .045, .75, 2), x, 1, t);
      if (j >= 8) quietUntil = (t ?? ear.ctx.currentTime) + .08 + Math.min(.2, j * .006);      // the hit first, then the motors
      if (j >= 12) for (let i = 0; i < 3; i++) play("body", .05 + .06 * Math.random(), x + Math.random() - .5, 1.1 + .3 * Math.random(), (t ?? ear.ctx.currentTime) + .25 + .5 * Math.random());   // bits landing
    },
    knock(kind, dv, x = 0, t) { if (ear) play(kind, clamp(dv * (kind === "wall" ? .3 : .2), .06, 1.2), x, 1, t); },
    tick(last = false, t) { if (ear) play("tick", last ? .9 : .55, 0, last ? 1.5 : 1, t); },
    horn(long = .6, t = ear?.ctx.currentTime) {
      if (!ear) return;
      const { ctx, dry } = ear, g = ctx.createGain(), f = ctx.createBiquadFilter(); f.type = "lowpass"; f.frequency.value = 1900; f.connect(g).connect(dry);
      g.gain.setValueAtTime(0, t); g.gain.linearRampToValueAtTime(.13, t + .03); g.gain.setValueAtTime(.13, t + long); g.gain.linearRampToValueAtTime(0, t + long + .12);
      for (const hz of [311, 313.5, 370, 466]) { const o = ctx.createOscillator(); o.type = "sawtooth"; o.frequency.setValueAtTime(hz * .94, t); o.frequency.linearRampToValueAtTime(hz, t + .06); o.connect(f); o.start(t); o.stop(t + long + .15); }
    },
  };
}
