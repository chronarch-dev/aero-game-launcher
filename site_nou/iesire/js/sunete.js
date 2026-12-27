(() => {
  const CORP = {
    sticla: [[1, 1, 1], [1.857, 0.46, 0.74], [3.250, 0.30, 0.50], [4.946, 0.15, 0.34], [7.12, 0.06, 0.20]],
    metal: [[1, 1, 1], [2.756, 0.52, 0.66], [5.404, 0.30, 0.42], [8.933, 0.14, 0.26]],
    lemn: [[1, 1, 1], [3.93, 0.22, 0.40], [9.24, 0.06, 0.20]],
  };
  const pune = (p, v, t) => p.setValueAtTime(v, t);
  function scena(c, iesire, sala, loc, mut, samanta) {
    let r = samanta % 2147483646 + 1;
    const n = () => (r = r * 16807 % 2147483647) / 2147483647, usa = c.createGain(), ecou = c.createGain();
    ecou.gain.value = 0.5;
    ecou.connect(sala);
    usa.connect(iesire);
    const pan = (x, t, x2, t2) => {
      const g = c.createGain();
      if (!c.createStereoPanner) { g.connect(usa); g.connect(ecou); return g; }
      const p = c.createStereoPanner();
      pune(p.pan, Math.max(-1, Math.min(1, x)), t);
      if (x2 !== undefined) p.pan.linearRampToValueAtTime(x2, t2);
      g.connect(p);
      p.connect(usa);
      p.connect(ecou);
      return g;
    };
    const taci = () => { for (const g of [usa, ecou]) g.gain.setTargetAtTime(0, c.currentTime, 0.04); };
    return { c, loc, mut, n, pan, taci };
  }
  function corp(s, fel, f, t, d, v, x = 0) {
    const o = s.pan(s.loc + x, t);
    for (const [k, a, z] of CORP[fel]) for (const q of [-1, 1]) {
      const fr = f * s.mut * k * (1 + q * (0.0007 + 0.0011 * s.n())), g = s.c.createGain(), w = s.c.createOscillator(), dd = d * z, vv = v * a * (0.42 + 0.16 * s.n());
      if (fr > s.c.sampleRate * 0.45) continue;
      w.frequency.value = fr;
      pune(g.gain, 0, t);
      g.gain.linearRampToValueAtTime(vv, t + 0.0025);
      g.gain.exponentialRampToValueAtTime(vv * 0.001, t + dd);
      g.gain.linearRampToValueAtTime(0, t + dd + 0.012);
      w.connect(g).connect(o);
      w.start(t);
      w.stop(t + dd + 0.02);
    }
  }
  function ton(s, tip, f, f2, t, d, v, x = 0, atac = 0.006) {
    const o = s.pan(s.loc + x, t), g = s.c.createGain(), w = s.c.createOscillator();
    w.type = tip;
    pune(w.frequency, f * s.mut, t);
    if (f2 !== f) w.frequency.exponentialRampToValueAtTime(f2 * s.mut, t + d * 0.75);
    pune(g.gain, 0, t);
    g.gain.linearRampToValueAtTime(v, t + atac);
    g.gain.exponentialRampToValueAtTime(v * 0.001, t + d);
    g.gain.linearRampToValueAtTime(0, t + d + 0.012);
    w.connect(g).connect(o);
    w.start(t);
    w.stop(t + d + 0.02);
  }
  function aer(s, t, d, v, f1, f2, q = 1, urca = 0.3, tip = 'bandpass', x = 0, x2) {
    const n = Math.ceil(s.c.sampleRate * d), b = s.c.createBuffer(1, n, s.c.sampleRate), y = b.getChannelData(0);
    for (let i = 0; i < n; i++) y[i] = s.n() * 2 - 1;
    const k = s.c.createBufferSource(), f = s.c.createBiquadFilter(), g = s.c.createGain();
    k.buffer = b;
    f.type = tip;
    f.Q.value = q;
    pune(f.frequency, f1, t);
    f.frequency.exponentialRampToValueAtTime(f2, t + d);
    pune(g.gain, 0, t);
    g.gain.linearRampToValueAtTime(v, t + d * urca);
    g.gain.linearRampToValueAtTime(v * 0.35, t + d * (urca + (1 - urca) * 0.5));
    g.gain.linearRampToValueAtTime(0, t + d);
    k.connect(f).connect(g).connect(s.pan(s.loc + x, t, x2 === undefined ? undefined : s.loc + x2, t + d));
    k.start(t);
    k.stop(t + d);
  }
  const BP = 'bandpass', S = {
    '2009-acasa': (s, t) => { aer(s, t, 0.012, 0.35, 5200, 3000, 1, 0.1); corp(s, 'sticla', 784, t, 0.55, 0.30); corp(s, 'sticla', 1175, t + 0.075, 0.50, 0.20, 0.12); ton(s, 'sine', 196, 196, t, 0.22, 0.12); },
    '2009-poveste': (s, t) => { aer(s, t, 0.07, 0.42, 1500, 2600, 0.7, 0.4, BP, -0.10); aer(s, t + 0.06, 0.19, 0.62, 900, 4600, 0.8, 0.6, BP, 0.15, -0.15); aer(s, t + 0.24, 0.07, 0.55, 2400, 700, 0.7, 0.12, BP, -0.15); corp(s, 'lemn', 138, t + 0.245, 0.10, 0.30, -0.15); },
    '2009-win7': (s, t) => {
      aer(s, t, 0.20, 0.22, 420, 3200, 0.7, 0.75, BP, -0.1, 0.1);
      [392, 587.33, 783.99, 1174.66].forEach((f, i) => { ton(s, 'triangle', f, f, t + 0.06 + i * 0.038, 0.46 - i * 0.05, 0.17, -0.12 + i * 0.08, 0.012); ton(s, 'sine', f * 2, f * 2, t + 0.06 + i * 0.038, 0.30, 0.05, -0.12 + i * 0.08, 0.012); });
    },
    '2009-transparenta': (s, t) => { ton(s, 'sine', 560, 1180, t, 0.38, 0.22, -0.12, 0.06); ton(s, 'sine', 565, 1192, t + 0.01, 0.38, 0.18, 0.12, 0.06); aer(s, t, 0.34, 0.10, 2600, 7600, 4, 0.6, BP, -0.15, 0.15); corp(s, 'sticla', 1480, t + 0.30, 0.34, 0.10, 0.15); },
    '2009-autor': (s, t) => { aer(s, t, 0.014, 0.95, 3000, 1900, 2.2, 0.08); corp(s, 'lemn', 820, t, 0.05, 0.26); aer(s, t + 0.085, 0.020, 0.85, 1900, 1100, 2, 0.08); corp(s, 'lemn', 540, t + 0.085, 0.08, 0.34); corp(s, 'metal', 2217, t + 0.10, 0.22, 0.05, 0.1); },
    '2009-licente': (s, t) => { ton(s, 'sine', 158, 62, t, 0.17, 0.62, 0, 0.003); aer(s, t, 0.045, 0.42, 800, 320, 0.8, 0.08); corp(s, 'metal', 622, t + 0.012, 0.50, 0.11); corp(s, 'metal', 831, t + 0.02, 0.42, 0.07, 0.1); },
    '2009-404': (s, t) => {
      aer(s, t, 0.12, 0.50, 700, 2300, 0.9, 0.55, BP, -0.1);
      aer(s, t + 0.11, 0.05, 0.34, 1500, 700, 0.8, 0.15);
      [392, 349.23, 311.13].forEach((f, i) => { ton(s, 'triangle', f, f * 0.985, t + 0.15 + i * 0.105, 0.17, 0.26, 0, 0.008); ton(s, 'square', f, f * 0.985, t + 0.15 + i * 0.105, 0.12, 0.045, 0, 0.008); });
    },
    'modern-acasa': (s, t) => { aer(s, t, 0.30, 0.10, 1100, 6400, 1.2, 0.5, BP, -0.25, 0.25); [440, 660, 990].forEach((f, i) => { ton(s, 'sine', f * 0.985, f, t + i * 0.070, 0.36, 0.20 - i * 0.03, -0.25 + i * 0.25, 0.014); corp(s, 'sticla', f * 2, t + i * 0.070, 0.24, 0.055, -0.25 + i * 0.25); }); },
    'modern-poveste': (s, t) => [0, 2, 4, 7, 9].forEach((k, i) => { corp(s, 'sticla', 659.26 * 2 ** (k / 12), t + i * 0.046, 0.30, 0.17, -0.28 + i * 0.14); aer(s, t + i * 0.046, 0.010, 0.22, 3600, 2400, 1.2, 0.1, BP, -0.28 + i * 0.14); }),
    'modern-win7': (s, t) => { ton(s, 'sine', 698.46, 698.46, t, 0.26, 0.22, -0.12, 0.008); ton(s, 'sine', 1046.5, 1046.5, t + 0.065, 0.40, 0.22, 0.12, 0.008); ton(s, 'sine', 349.23, 349.23, t + 0.065, 0.30, 0.10); corp(s, 'sticla', 2093, t + 0.065, 0.26, 0.035, 0.12); },
    'modern-transparenta': (s, t) => [1, 1.5, 2, 3, 4].forEach((k, i) => { ton(s, 'sine', 329.63 * k, 329.63 * k * 1.008, t + i * 0.034, 0.48 - i * 0.045, 0.17, (i % 2 ? 0.22 : -0.22), 0.03); }),
    'modern-autor': (s, t) => { aer(s, t, 0.010, 0.4, 4200, 2800, 1.6, 0.1, BP, -0.2); ton(s, 'triangle', 587.33, 587.33, t, 0.15, 0.25, -0.2, 0.006); aer(s, t + 0.11, 0.010, 0.4, 4200, 2800, 1.6, 0.1, BP, 0.2); ton(s, 'triangle', 880, 880, t + 0.11, 0.36, 0.25, 0.2, 0.006); ton(s, 'sine', 1760, 1760, t + 0.11, 0.22, 0.05, 0.2); },
    'modern-licente': (s, t) => { aer(s, t, 0.012, 0.95, 4600, 3200, 3, 0.08); corp(s, 'metal', 1865, t, 0.06, 0.12); aer(s, t + 0.065, 0.018, 0.9, 2600, 1700, 3, 0.08); corp(s, 'metal', 1397, t + 0.066, 0.26, 0.10); ton(s, 'sine', 230, 120, t + 0.065, 0.09, 0.46, 0, 0.003); },
    'modern-404': (s, t) => {
      aer(s, t, 0.045, 0.30, 5400, 2600, 0.8, 0.10, 'highpass');
      corp(s, 'sticla', 1108, t, 0.16, 0.20);
      let u = t + 0.03;
      [2349, 3136, 2794, 3729, 2093, 4186, 3322, 2637].forEach((f, i) => { corp(s, 'sticla', f, u, 0.17 - i * 0.010, 0.125 - i * 0.010, (s.n() - 0.5) * 0.9); u += 0.026 + 0.012 * i * (0.7 + 0.6 * s.n()); });
    },
    trecere: (s, t, sens = 1) => {
      aer(s, t + 0.20, 1.50, 0.24, 170, 1250, 0.7, 0.80, BP, -0.75 * sens, 0);
      aer(s, t + 1.55, 1.35, 0.22, 1250, 190, 0.7, 0.16, BP, 0, 0.75 * sens);
      ton(s, 'sine', 55, 73.4, t + 0.45, 1.9, 0.20, 0, 0.7);
      corp(s, 'sticla', 587.33, t + 1.40, 1.25, 0.13, -0.18 * sens);
      corp(s, 'sticla', 880, t + 1.48, 1.15, 0.11, 0.18 * sens);
      corp(s, 'sticla', 1174.66, t + 1.56, 1.05, 0.07);
      (sens > 0 ? [[1318.5, 0.02], [1760, 0.10]] : [[440, 0], [659.26, 0.11]]).forEach(([f, z]) => { if (sens > 0) corp(s, 'sticla', f, t + 2.62 + z, 0.50, 0.085, 0.45); else ton(s, 'triangle', f, f, t + 2.58 + z, 0.60, 0.13, -0.45, 0.03); });
    },
  };
  function sala(c) {
    const n = Math.ceil(c.sampleRate * 1.4), b = c.createBuffer(2, n, c.sampleRate), v = c.createConvolver();
    let r = 48271;
    for (let k = 0; k < 2; k++) {
      const y = b.getChannelData(k);
      let z = 0;
      for (let i = 0; i < n; i++) {
        const t = i / c.sampleRate;
        r = r * 16807 % 2147483647;
        z += (r / 1073741823.5 - 1 - z) * (0.82 * Math.exp(-t * 3.2) + 0.06);
        y[i] = z * Math.exp(-t * 4.4) * Math.min(1, t / 0.006) * Math.min(1, (1.4 - t) / 0.10);
      }
    }
    v.buffer = b;
    return v;
  }
  function iesire(c, tare) {
    const usa = c.createGain(), v = sala(c), u = c.createGain(), l = c.createDynamicsCompressor();
    usa.gain.value = tare;
    u.gain.value = 1.5 * tare;
    l.threshold.value = -10;
    l.knee.value = 6;
    l.ratio.value = 12;
    l.attack.value = 0.002;
    l.release.value = 0.12;
    usa.connect(l);
    v.connect(u).connect(l);
    l.connect(c.destination);
    return { usa, v };
  }
  let ctx, ies, liniste = 0, drum = null, ultim = { n: '', t: 0, k: 0 };
  function canta(nume, sens) {
    const AC = window.AudioContext || window.webkitAudioContext, ce = S[nume];
    if (!ce || !AC) return;
    if (!ctx) { ctx = new AC(); ies = iesire(ctx, 0.22); }
    if (ctx.state === 'suspended') ctx.resume();
    const acum = performance.now(), k = ultim.n === nume && acum - ultim.t < 1000 ? (ultim.k + 1) % 5 : 0, cale = nume === 'trecere';
    ultim = { n: nume, t: acum, k };
    const oglinda = document.documentElement.dir === 'rtl' ? -1 : 1, loc = cale ? 0 : (nume.startsWith('2009') ? -0.32 : 0.32) * oglinda;
    const s = scena(ctx, ies.usa, ies.v, loc, 2 ** (k * 2 / 12) * (1 + (Math.random() - 0.5) * 0.03), Math.floor(Math.random() * 2e9));
    if (cale) { taci(); drum = s; }
    ce(s, ctx.currentTime + 0.012, sens);
    clearTimeout(liniste);
    liniste = setTimeout(() => ctx.suspend(), 8000);
  }
  function taci() {
    if (drum) drum.taci();
    drum = null;
  }
  document.addEventListener('visibilitychange', () => { if (document.hidden) taci(); });
  window.sunete = { canta, taci, nume: Object.keys(S) };
})();
