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
  // Struck things ring at a few frequencies that are not multiples of each other.
  // `boom` is the arena's panels answering: noise through a few low, dead modes.
  const struck = (ctx, secs, { modes, crack, boom, dull }) => fill(ctx, secs, (d, sr, n) => {
    for (const [hz, loud, last] of modes) {
      const w = TAU * hz * (1 + .03 * (Math.random() - .5)) / sr, k = Math.exp(-1 / (last * sr)), p = Math.random() * TAU;
      let a = loud; for (let i = 0; i < n && a > 1e-4; i++, a *= k) d[i] += a * Math.sin(w * i + p);
    }
    let low = 0; const push = new Float32Array(n);
    for (let i = 0; i < n; i++) {
      const t = i / sr, r = Math.random() * 2 - 1; low += dull * (r - low);
      d[i] += crack[0] * low * Math.exp(-t / crack[1]); push[i] = r * Math.exp(-t / .004);
    }
    for (const hz of [1, 1.62, 2.31, 3.4].map(m => m * boom[1] * (.92 + .16 * Math.random()))) {
      const r = Math.exp(-1 / (boom[2] * sr)), c = 2 * r * Math.cos(TAU * hz / sr); let y1 = 0, y2 = 0;
      for (let i = 0; i < n; i++) { const y = push[i] + c * y1 - r * r * y2; y2 = y1; y1 = y; d[i] += .035 * boom[0] * y * hz / 150; }
    }
    let top = 0; for (const v of d) top = Math.max(top, Math.abs(v));
    for (let i = 0; i < n; i++) d[i] = Math.tanh(2.2 * d[i] / top) * Math.min(1, (n - i) / 400);
  });
  const some = (n, lo, hi, loud, last) => Array.from({ length: n }, () => {
    const hz = lo * (hi / lo) ** Math.random(); return [hz, loud * (.4 + .6 * Math.random()), last * (lo / hz) ** .4 * (.5 + Math.random())];
  });

  function open(ctx) {
    const out = ctx.createGain(), press = ctx.createDynamicsCompressor(), dry = ctx.createGain(), room = ctx.createConvolver(), wet = ctx.createGain();
    press.threshold.value = -16; press.ratio.value = 6; press.attack.value = .002; press.release.value = .16;
    // An 8 ft plastic box, heard from just outside.
    room.buffer = fill(ctx, .7, (d, sr, n) => { let l = 0; for (let i = 0; i < n; i++) { l += .35 * (Math.random() * 2 - 1 - l); d[i] = l * Math.exp(-i / sr / .13) * (i < .006 * sr ? 0 : 1); } }, 2);
    wet.gain.value = .45; dry.connect(press); dry.connect(room).connect(wet).connect(press); press.connect(out).connect(ctx.destination);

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

    // Three of each, so that no two hits in a row sound the same.
    const three = make => [0, 1, 2].map(make);
    const bank = {
      small: three(() => struck(ctx, .25, { modes: some(8, 2200, 9000, .35, .02), crack: [1.3, .005], boom: [.1, 210, .02], dull: .9 })),
      mid: three(() => struck(ctx, .5, { modes: some(11, 1700, 8200, .32, .045), crack: [2.2, .009], boom: [.17, 150, .035], dull: .85 })),
      big: three(() => struck(ctx, .8, { modes: some(13, 1200, 7600, .3, .08), crack: [3, .016], boom: [.2, 105, .06], dull: .8 })),
      wall: three(() => struck(ctx, .45, { modes: some(4, 900, 3000, .15, .012), crack: [.9, .004], boom: [1.4, 120, .05], dull: .5 })),
      body: three(() => struck(ctx, .18, { modes: some(6, 700, 3600, .3, .012), crack: [1, .004], boom: [.8, 240, .015], dull: .6 })),
      floor: three(() => struck(ctx, .3, { modes: some(3, 500, 1500, .2, .012), crack: [.6, .004], boom: [2, 140, .028], dull: .35 })),
      tick: three(() => struck(ctx, .3, { modes: [[620, .8, .05], [1240, .3, .03], [1870, .2, .02]], crack: [.4, .004], boom: [.3, 210, .03], dull: .6 })),
    };
    return { ctx, out, dry, us, them, bank, spot, gain, last: {} };
  }

  const play = (name, loud, x = 0, pitch = 1, t = ear.ctx.currentTime) => {
    const { ctx, bank, dry, last } = ear;
    const k = last[name] = ((last[name] ?? -1) + 1 + Math.floor(Math.random() * 2)) % 3;
    const n = ctx.createBufferSource(), g = ctx.createGain(), p = ctx.createStereoPanner();
    n.buffer = bank[name][k]; n.playbackRate.value = pitch * (.93 + .14 * Math.random()); g.gain.value = loud; p.pan.value = clamp(x * .55, -.8, .8);
    n.connect(g).connect(p).connect(dry); n.start(t);
  };

  let on = true, quietUntil = 0;
  return {
    start(ctx) {
      if (ear) { ear.ctx.resume(); return; }
      try { ear = open(ctx || new AudioContext()); } catch (e) { console.warn("No sound:", e); }
    },
    pause(p) { if (ear) p ? ear.ctx.suspend() : ear.ctx.resume(); },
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
      play(size, clamp(.6 + j * .04, .6, 1.8), x, 1, t);
      if (j >= 10) play("wall", .35, x, 1, (t ?? ear.ctx.currentTime) + .02);         // and the box answers
      if (j >= 8) quietUntil = (t ?? ear.ctx.currentTime) + .12 + Math.min(.25, j * .008);      // the hit first, then the motors
      if (j >= 12) for (let i = 0; i < 4; i++) play("small", .1 + .1 * Math.random(), x + Math.random() - .5, 1.2 + Math.random(), (t ?? ear.ctx.currentTime) + .15 + .5 * Math.random());   // bits landing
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
