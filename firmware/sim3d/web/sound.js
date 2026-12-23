// Every sound in the match, made from scratch. Nothing here is a recording.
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
  const struck = (ctx, secs, { modes, crack, thump, dull }) => fill(ctx, secs, (d, sr, n) => {
    for (const [hz, loud, last] of modes) {
      const w = TAU * hz * (1 + .03 * (Math.random() - .5)) / sr, k = Math.exp(-1 / (last * sr)), p = Math.random() * TAU;
      let a = loud; for (let i = 0; i < n && a > 1e-4; i++, a *= k) d[i] += a * Math.sin(w * i + p);
    }
    let low = 0, phase = 0;
    for (let i = 0; i < n; i++) {
      const t = i / sr; low += dull * (Math.random() * 2 - 1 - low);
      d[i] += crack[0] * low * Math.exp(-t / crack[1]);
      phase += TAU * (thump[1] + thump[2] * Math.exp(-t / .02)) / sr; d[i] += thump[0] * Math.sin(phase) * Math.exp(-t / thump[3]);
    }
    let top = 0; for (const v of d) top = Math.max(top, Math.abs(v));
    for (let i = 0; i < n; i++) d[i] = Math.tanh(1.6 * d[i] / top) * Math.min(1, i / 24) * Math.min(1, (n - i) / 400);
  });
  const some = (n, lo, hi, loud, last) => Array.from({ length: n }, () => {
    const hz = lo * (hi / lo) ** Math.random(); return [hz, loud * (.4 + .6 * Math.random()), last * (lo / hz) ** .4 * (.5 + Math.random())];
  });

  function open(ctx) {
    const out = ctx.createGain(), press = ctx.createDynamicsCompressor(), dry = ctx.createGain(), room = ctx.createConvolver(), wet = ctx.createGain();
    press.threshold.value = -16; press.ratio.value = 6; press.attack.value = .002; press.release.value = .16;
    // A hall, heard from just outside a plastic box.
    room.buffer = fill(ctx, 1.1, (d, sr, n) => { let l = 0; for (let i = 0; i < n; i++) { l += .35 * (Math.random() * 2 - 1 - l); d[i] = l * Math.exp(-i / sr / .24) * (i < .012 * sr ? 0 : 1); } }, 2);
    wet.gain.value = .5; dry.connect(press); dry.connect(room).connect(wet).connect(press); press.connect(out).connect(ctx.destination);

    const osc = (type, to) => { const o = ctx.createOscillator(); if (typeof type === "string") o.type = type; else o.setPeriodicWave(type); o.connect(to); o.start(); return o; };
    const gain = (v, to) => { const g = ctx.createGain(); g.gain.value = v; g.connect(to); return g; };
    const band = (type, hz, q, to) => { const f = ctx.createBiquadFilter(); f.type = type; f.frequency.value = hz; f.Q.value = q; f.connect(to); return f; };
    const hiss = fill(ctx, 2.3, d => { for (let i = 0; i < d.length; i++) d[i] = Math.random() * 2 - 1; });
    const air = to => { const n = ctx.createBufferSource(); n.buffer = hiss; n.loop = true; n.connect(to); n.start(0, Math.random() * 2); return n; };
    // Brushless motors sing at their commutation rate and its even multiples.
    const wave = ctx.createPeriodicWave(new Float32Array(9), new Float32Array([0, 1, .55, .3, .12, .16, .22, .05, .08]));
    const spot = () => { const p = ctx.createStereoPanner(); p.connect(dry); return p; };

    // Ours: two motors carried round in a circle, and the teeth beating the air twice a turn.
    const us = { pan: spot() };
    us.level = gain(0, us.pan); us.tone = band("lowpass", 900, .5, us.level);
    us.beat = gain(.7, us.tone); us.a = osc(wave, us.beat); us.b = osc(wave, us.beat); us.b.detune.value = 17;
    us.turn = osc("sine", gain(.3, us.beat.gain)); us.bend = gain(9, us.a.detune); us.turn.connect(us.bend);
    us.windLevel = gain(0, us.pan); us.chop = gain(.5, us.windLevel); us.wind = band("bandpass", 300, .9, us.chop); air(us.wind); us.pass = osc("sine", gain(.5, us.chop.gain));
    us.thrumLevel = gain(0, us.pan); us.thrum = osc("triangle", us.thrumLevel);
    us.rollLevel = gain(0, us.pan); us.roll = band("lowpass", 420, .4, us.rollLevel); air(us.roll);

    // Theirs: a weapon motor, its blade, and a geared drive.
    const them = { pan: spot() };
    them.level = gain(0, them.pan); them.tone = band("lowpass", 1500, .7, them.level); them.a = osc(wave, them.tone); them.b = osc("sawtooth", gain(.18, them.tone));
    them.windLevel = gain(0, them.pan); them.chop = gain(.55, them.windLevel); them.wind = band("bandpass", 900, 1.1, them.chop); air(them.wind); them.pass = osc("sine", gain(.45, them.chop.gain));
    them.driveLevel = gain(0, them.pan); them.gear = band("bandpass", 700, .8, them.driveLevel); them.drive = osc("sawtooth", them.gear);

    // Three of each, so that no two hits in a row sound the same.
    const three = make => [0, 1, 2].map(make);
    const bank = {
      small: three(() => struck(ctx, .35, { modes: some(9, 1500, 7500, .5, .05), crack: [.9, .012], thump: [.4, 140, 120, .03], dull: .8 })),
      mid: three(() => struck(ctx, .8, { modes: some(13, 700, 6200, .42, .16), crack: [1.5, .02], thump: [1.3, 85, 190, .07], dull: .7 })),
      big: three(() => struck(ctx, 1.5, { modes: some(17, 380, 5600, .4, .34), crack: [2.4, .035], thump: [2.6, 52, 260, .15], dull: .6 })),
      wall: three(() => struck(ctx, .6, { modes: some(8, 95, 900, .6, .07), crack: [.8, .008], thump: [1.5, 70, 90, .09], dull: .3 })),
      body: three(() => struck(ctx, .2, { modes: some(6, 500, 2600, .5, .025), crack: [.8, .008], thump: [.8, 150, 90, .025], dull: .5 })),
      floor: three(() => struck(ctx, .4, { modes: some(6, 110, 700, .5, .05), crack: [.4, .01], thump: [1.6, 80, 70, .06], dull: .15 })),
      tick: three(() => struck(ctx, .3, { modes: [[620, .8, .05], [1240, .3, .03], [1870, .2, .02]], crack: [.4, .004], thump: [.4, 210, 60, .04], dull: .6 })),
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
    set on(v) { on = v; if (ear) ear.out.gain.setTargetAtTime(v ? .8 : 0, ear.ctx.currentTime, .02); },
    run(s, t = ear?.ctx.currentTime) {
      if (!ear) return;
      const { us, them } = ear, to = (p, v, k = .03) => p.setTargetAtTime(v, t, k);
      to(ear.out.gain, on ? .8 : 0, .02);
      if (!s) { for (const g of [us.level, us.windLevel, us.thrumLevel, us.rollLevel, them.level, them.windLevel, them.driveLevel]) to(g.gain, 0, .12); return; }
      const turn = s.rpm / 60 * s.slow, k = clamp(s.rpm / 3500, 0, 1.1), up = clamp((s.z - .026) / .03, 0, 1), duck = t < quietUntil ? .45 : 1;
      to(us.pan.pan, clamp(s.x * .55, -.8, .8)); to(them.pan.pan, clamp(s.fx * .55, -.8, .8));
      const sing = Math.max(20, turn * 2.74 * 7);             // the wheels turn 2.74 times a turn; 7 pole pairs
      to(us.a.frequency, sing); to(us.b.frequency, sing); to(us.turn.frequency, turn); to(us.bend.gain, 6 + 16 * k);
      to(us.tone.frequency, 500 + 3200 * k * s.slow); to(us.level.gain, .085 * k ** .7 * duck);
      to(us.pass.frequency, 2 * turn); to(us.wind.frequency, 180 + 620 * k); to(us.windLevel.gain, .24 * k * k * duck);
      to(us.thrum.frequency, Math.max(15, 2 * turn)); to(us.thrumLevel.gain, .13 * k * k * duck);
      to(us.rollLevel.gain, .13 * Math.min(1, k * 1.6) * (1 - up) * duck);
      const spin = s.spin / 6.283 * s.slow, w = clamp(s.spin / ({ vertical: 1257, drum: 1676, bar: 838 }[s.kind] || 1000), 0, 1.1), heavy = s.kind === "bar" ? 1.5 : 1;
      to(them.a.frequency, Math.max(20, spin * 7)); to(them.b.frequency, Math.max(20, spin * 2)); to(them.tone.frequency, 400 + 2300 * w);
      to(them.level.gain, .05 * w * duck); to(them.pass.frequency, 2 * spin); to(them.wind.frequency, 300 + 900 * w / heavy); to(them.windLevel.gain, .13 * heavy * w * w * duck);
      const v = Math.min(3, s.foe); to(them.drive.frequency, (90 + 150 * v) * s.slow); to(them.driveLevel.gain, v > .05 ? .02 + .03 * v : 0, .05);
    },
    hit(j, x = 0, t) {
      if (!ear) return;
      const size = j < 5 ? "small" : j < 16 ? "mid" : "big";
      play(size, clamp(.7 + j * .035, .7, 1.7), x, 1, t); if (j >= 16) play("mid", .5, x, 1.5, t);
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
