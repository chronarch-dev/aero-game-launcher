(() => {
  const DURATA = 3200, CADRE = 96, ROATA = 32, TURE = 2;
  const COL = 0.085, LATERAL = 0.13;
  const ARC = { sus: 0.945, jos: 0.062, traversa: 0.0485, lat: 3.6, oculus: 0.698 }, PRAG = 0.15, PODEA = 0.16;
  const STRATURI = { spate: (m) => Math.min(m.d * 0.55, 0.97 * ARC.traversa * m.u * (1 + m.d) / (m.h / 2 + 4)), fata: () => 0, coloane: () => -0.10, praf: () => -0.42 };
  const DOSAR = '/imagini/trecerea/', POZE = ['fata', 'spate', 'prag', 'zid', 'coloana', 'iconita'];
  const putin = matchMedia('(prefers-reduced-motion: reduce)'), noapte = window.noapte;
  const lin = (t) => { t = Math.min(1, Math.max(0, t)); return t * t * t * (t * (t * 6 - 15) + 10); };
  const pauza = (ms) => new Promise((r) => setTimeout(r, ms, false));
  let gata, acum;
  const incarca = () => gata ||= Promise.all([...POZE, noapte.matches ? 'fund_dark' : 'fund_light'].map((n) => { const i = new Image(); i.src = DOSAR + n + '.webp'; return i.decode(); })).then(() => true, () => { gata = null; return false; });
  document.addEventListener('mod', () => { if (gata) { gata = null; incarca(); } });
  function masuri(l, h) {
    const P = 4, e = Math.min(h, l / 1.6), zid = COL * e, d = (l / 2 + P) / (l / 2 - zid) - 1, lateral = LATERAL * e;
    const margine = l / 2 + (l / 2 + P) / (1 + d), total = 2 * (margine + lateral), u = total / ARC.lat;
    const v = (h / 2 + P) / (1 + d), sus = v + ARC.traversa * u, jos = v + 0.03 * e;
    const urcaArc = ARC.sus * u, prag = PRAG * e, inalt = urcaArc + sus + jos - 0.03 * e + prag, podea = PODEA * inalt;
    const s = Math.min(0.90 * l / total, 0.93 * h / (inalt + podea));
    return { l, h, e, d, zid, lateral, margine, total, u, sus, jos, urcaArc, prag, inalt, podea, s, z: (1 + d) / s, y0: urcaArc + sus, urca: (urcaArc + sus - (inalt + podea - urcaArc - sus)) / 2 };
  }
  function camera(m, t, sens) {
    const b = lin(t / 0.42) * lin((1 - t) / 0.42), x = lin((t - 0.22) / 0.56) * 2 - 1;
    return { x: x * sens * m.l / 2, y: -m.urca * b, z: 1 + (m.z - 1) * b, d: m.d * (1 - b) };
  }
  const plan = (m, c, px, py, q) => { const s = (1 + m.d) / (c.z + q); return { s, x: m.l / 2 + (px - c.x) * s, y: m.h / 2 + (py - c.y) * s }; };
  const f2 = (n) => n.toFixed(2);
  const muta = (x, y, s) => ({ transform: `translate(${f2(x)}px, ${f2(y)}px) scale(${s.toFixed(5)})` });
  function construieste(m, oglinda) {
    const S = m.s, mij = m.total / 2, top = m.urcaArc, inalt = m.sus + m.jos, u = m.u, f = {}, mare = m.l >= 700;
    const el = (parinte, clasa, x, y, w, h) => {
      const q = document.createElement('div');
      q.className = clasa.split(' ').map((n) => 'tr-' + n).join(' ');
      q.style.cssText = `left:${x * S}px;top:${y * S}px;width:${w * S}px;height:${h * S}px`;
      parinte.append(q);
      return q;
    };
    for (const n of Object.keys(STRATURI)) {
      if (n === 'praf' && !mare) continue;
      const q = f[n] = document.createElement('div');
      q.className = `trecere trecere-${n}`;
      q.setAttribute('aria-hidden', 'true');
      q.style.cssText = `width:${m.total * S}px;height:${m.inalt * S}px;transform:translate(${(m.l - m.total * S) / 2}px,${(m.h - m.inalt * S) / 2}px)`;
    }
    const centru = (m.margine + m.zid) / 2, raza = 0.80 * u, stanga = [m.lateral, mij + m.zid], latime = m.margine - m.zid, inaltArc = (ARC.sus + ARC.jos) * u, oc = (ARC.sus - ARC.oculus) * u;
    el(f.spate, 'cer', mij - oglinda * centru - raza, top - raza, 2 * raza, raza + 1);
    el(f.spate, 'studio', mij + oglinda * centru - raza, top - raza, 2 * raza, raza + 1);
    for (const x of stanga) {
      el(f.spate, 'umbra', x - 0.02 * m.e, top, latime + 0.04 * m.e, inalt);
      el(el(f.spate, 'gol', x, top, latime, inalt), 'luciu', 0, 0, latime * 0.5, inalt);
    }
    el(f.spate, 'arc-spate', 0, 0, m.total, inaltArc);
    const pe = el(f.spate, 'perete', 0.02 * u, 0.02 * u, m.total - 0.04 * u, top - 0.02 * u), cerc = (x) => `radial-gradient(circle ${0.852 * u * S}px at ${(x - 0.02 * u) * S}px 100%, transparent 99.6%, #000)`;
    pe.style.webkitMask = `${cerc(mij - centru)}, ${cerc(mij + centru)}`;
    pe.style.webkitMaskComposite = 'source-in';
    pe.style.mask = `${cerc(mij - centru)} intersect, ${cerc(mij + centru)}`;
    if (mare) el(f.spate, 'raze', mij - 1.5 * u, oc - 1.5 * u, 3 * u, 3 * u);
    const zs = top - 0.034 * u, zh = inalt - 0.026 * m.e + 0.034 * u;
    const zidurile = (p) => {
      for (const [x, w] of [[mij - m.zid, 2 * m.zid], [0, m.lateral], [m.total - m.lateral, m.lateral]]) el(p, 'zid', x, zs, w, zh);
      el(p, 'prag', 0, m.inalt - m.prag, m.total, m.prag);
    };
    el(f.fata, 'podea', -m.total, m.inalt - 0.006 * u, 3 * m.total, m.podea * 3);
    const og = el(f.fata, 'oglinda', 0, m.inalt, m.total, m.podea), intors = el(og, 'intors', 0, 0, m.total, m.inalt);
    stanga.forEach((x, i) => el(intors, ['pata2009', 'patamodern'][oglinda > 0 ? i : 1 - i], x, top, latime, inalt));
    zidurile(intors);
    zidurile(f.fata);
    el(f.fata, 'arc-fata', 0, 0, m.total, inaltArc);
    el(f.fata, 'arc-fata aprins', 0, 0, m.total, inaltArc);
    const di = 0.335 * u, ic = el(el(f.fata, 'iconita', mij - di / 2, oc - di / 2, di, di), 'geam', 0, 0, di, di);
    f.iconita = el(ic, 'film', 0, 0, di * ROATA, di);
    const lc = 2.55 * m.zid, k = lc / 360, cap = Math.min(300 * k, inalt * 0.3), talpa = Math.min(330 * k, inalt * 0.3);
    const coloanele = (p) => {
      for (const x of [mij, m.lateral / 2, m.total - m.lateral / 2])
        for (const [parte, y, hh] of [['cap', top, cap], ['fus', top + cap - 0.5, inalt - cap - talpa + 1], ['talpa', top + inalt - talpa, talpa]]) el(p, 'col ' + parte, x - lc / 2, y, lc, hh);
    };
    coloanele(f.coloane);
    coloanele(intors);
    if (f.praf) for (let i = 0, r = 7; i < 18; i++) {
      const n = () => (r = r * 16807 % 2147483647) / 2147483647, x = n(), y = n(), g = (0.012 + 0.040 * n() ** 2) * u;
      const q = el(f.praf, (x < 0.5) === (oglinda > 0) ? 'punct' : 'punct patrat', (x * 1.5 - 0.25) * m.total, (y * 1.1 - 0.05) * m.inalt, g, g);
      q.style.opacity = (0.30 + 0.5 * n()).toFixed(2);
    }
    return f;
  }
  async function schimba(stil, pune, laPornire) {
    if (!document.startViewTransition || putin.matches) return pune();
    acum?.skipTransition();
    if (!await Promise.race([incarca(), pauza(300)])) return pune();
    if (document.documentElement.dataset.style === stil) return pune();
    const r = document.documentElement, m = masuri(innerWidth, innerHeight), oglinda = r.dir === 'rtl' ? -1 : 1, sens = (stil === 'modern' ? 1 : -1) * oglinda;
    const f = construieste(m, oglinda), miscari = [], iconita = f.iconita;
    delete f.iconita;
    r.dataset.trecere = sens > 0 ? 'dreapta' : 'stanga';
    const t = acum = document.startViewTransition(() => { pune(); document.body.append(...Object.values(f)); });
    try {
      await t.ready;
      const L = { veche: [], noua: [], fund: [] }, adanc = {};
      for (const n in f) {
        const cat = STRATURI[n];
        L[n] = [];
        adanc[n] = cat(m);
      }
      for (let i = 0; i <= CADRE; i++) {
        const c = camera(m, i / CADRE, sens);
        for (const [n, px] of [['veche', -sens * m.l / 2], ['noua', sens * m.l / 2]]) {
          const p = plan(m, c, px, 0, c.d), k = p.s * (1 + c.d) / (1 + m.d) * (1 + (1 - c.d / m.d) * 6 / m.l);
          L[n].push(muta(p.x - m.l / 2 * k, p.y - m.h / 2 * k, k));
        }
        for (const n in f) {
          const p = plan(m, c, 0, 0, adanc[n]);
          L[n].push(muta(p.x - m.total / 2 * p.s, p.y - m.y0 * p.s, p.s / m.s));
        }
        if (i % 4 === 0) L.fund.push({ backgroundPosition: `${f2(50 + 28 * c.x / m.l)}% 50%` });
      }
      const a = (pseudo, cadre) => miscari.push(r.animate(cadre, { duration: DURATA, fill: 'both', pseudoElement: pseudo }));
      a('::view-transition-old(root)', L.veche);
      a('::view-transition-new(root)', L.noua);
      a('::view-transition', L.fund);
      for (const n in f) a(`::view-transition-group(trecere-${n})`, L[n]);
      const pas = (i) => { const k = Math.round(TURE * ROATA * lin((i / 128 - 0.06) / 0.88)) % ROATA; return { transform: `translateX(${-100 * (sens > 0 ? k : (ROATA - k) % ROATA) / ROATA}%)`, easing: 'step-end' }; };
      miscari.push(iconita.animate(Array.from({ length: 129 }, (_, i) => pas(i)), { duration: DURATA, fill: 'both' }));
      laPornire?.(sens);
    } catch {}
    try { await t.finished; } catch {} finally {
      for (const n in f) f[n].remove();
      miscari.forEach((x) => x.cancel());
      if (acum === t) {
        acum = null;
        delete r.dataset.trecere;
      }
    }
  }
  const sari = () => { const t = acum; t?.skipTransition(); return t ? t.finished.catch(() => 0) : Promise.resolve(); };
  window.trecerea = { schimba, incarca, sari, masuri, DURATA };
})();
