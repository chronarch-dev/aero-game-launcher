(function () {
  'use strict';
  var html = document.documentElement, antet = document.querySelector('.antet'), misca = document.querySelector('.misca');
  var putin = window.matchMedia('(prefers-reduced-motion: reduce)'), noapte = window.noapte;
  var lat = window.matchMedia('(min-width: 80rem) and (hover: hover) and (pointer: fine)'), cuMouse = window.matchMedia('(hover: hover) and (pointer: fine)');
  var drum = performance.getEntriesByType ? performance.getEntriesByType('navigation')[0] : null, PRIMA = !!drum && drum.type === 'navigate';
  var gata = false, ECONOM = !!(navigator.connection && navigator.connection.saveData);
  var FORMA = 'attribute vec2 p; varying vec2 v; void main() { v = vec2(p.x + 1.0, 1.0 - p.y) / 2.0; gl_Position = vec4(p, 0.0, 1.0); }';
  var FIN = '#ifdef GL_FRAGMENT_PRECISION_HIGH\nprecision highp float;\n#else\nprecision mediump float;\n#endif\nvarying vec2 v; uniform sampler2D f; uniform vec3 k, cul; ';
  var FILM = FIN + 'uniform float n, m; void main() { float e = 1.0 / n, y = clamp(v.y * e, m, e - m); vec3 c = texture2D(f, vec2(v.x, y)).rgb; float a = n > 2.5 ? texture2D(f, vec2(v.x, e + y)).r : 1.0; '
    + 'vec3 s = texture2D(f, vec2(v.x, 1.0 - e + y)).rgb; gl_FragColor = vec4(min(c, vec3(a)) + dot(s * s, k) * cul, a); }';
  var LAMPI = FIN + 'void main() { vec3 s = texture2D(f, v).rgb; gl_FragColor = vec4(dot(s * s, k) * cul, 0.0); }';
  function in2009() { return html.dataset.style === '2009'; }
  function intre(v) { return Math.max(0, Math.min(1, v)); }
  var GL = { premultipliedAlpha: true, antialias: false, depth: false, preserveDrawingBuffer: false };
  function sticla(cod, l, h, clasa, c) {
    c = c || document.createElement('canvas');
    var g = c.getContext('webgl', GL);
    if (!g) return null;
    var p = g.createProgram(), unde = {};
    [[g.VERTEX_SHADER, FORMA], [g.FRAGMENT_SHADER, cod]].forEach(function (x) {
      var s = g.createShader(x[0]);
      g.shaderSource(s, x[1]);
      g.compileShader(s);
      g.attachShader(p, s);
    });
    g.linkProgram(p);
    if (!g.getProgramParameter(p, g.LINK_STATUS)) return null;
    g.useProgram(p);
    g.bindBuffer(g.ARRAY_BUFFER, g.createBuffer());
    g.bufferData(g.ARRAY_BUFFER, new Float32Array([-1, -1, 3, -1, -1, 3]), g.STATIC_DRAW);
    var loc = g.getAttribLocation(p, 'p');
    g.enableVertexAttribArray(loc);
    g.vertexAttribPointer(loc, 2, g.FLOAT, false, 0, 0);
    g.bindTexture(g.TEXTURE_2D, g.createTexture());
    [[g.TEXTURE_WRAP_S, g.CLAMP_TO_EDGE], [g.TEXTURE_WRAP_T, g.CLAMP_TO_EDGE], [g.TEXTURE_MIN_FILTER, g.LINEAR], [g.TEXTURE_MAG_FILTER, g.LINEAR]].forEach(function (x) { g.texParameteri(g.TEXTURE_2D, x[0], x[1]); });
    c.width = l;
    c.height = h;
    c.className = clasa;
    g.viewport(0, 0, l, h);
    ['k', 'cul', 'n', 'm'].forEach(function (x) { unde[x] = g.getUniformLocation(p, x); });
    return {
      c: c, g: g, u: unde,
      pune: function (x) { g.texImage2D(g.TEXTURE_2D, 0, g.RGBA, g.RGBA, g.UNSIGNED_BYTE, x); },
      arata: function (k) { g.uniform3fv(unde.k, k); g.drawArrays(g.TRIANGLES, 0, 3); }
    };
  }
  function faFilm(adresa, rotund) {
    var v = document.createElement('video');
    if (!v.canPlayType || !v.canPlayType('video/mp4; codecs="avc1.42E01E"')) return null;
    v.muted = v.playsInline = true;
    v.loop = rotund;
    v.preload = 'auto';
    fetch(adresa).then(function (r) {
      if (!r.ok) throw r;
      return r.blob();
    }).then(function (b) {
      if (v.lasat) return;
      v.src = URL.createObjectURL(b);
      toate();
    }).catch(function () { if (!v.lasat) v.dispatchEvent(new Event('error')); });
    return v;
  }
  function lucru(loc, etaje, eAici, culoare, ajunge, gol) {
    var geam = null, panza = null, lampi = null, poza = null, bucla = null, intrare = null, acum = null, surpriza = null, adresa = '', dus = !PRIMA, refuz = false, vazut = true;
    var k = [0, 0, 0], tinta = [0, 0, 0], cerut = 0, inainte = 0, numar = 0;
    function voie() { return eAici() && lat.matches && !putin.matches && !ECONOM && !refuz && gata; }
    function peNoapte() { return noapte.matches && 'dark' in loc.dataset; }
    function pePoza() { loc.classList.remove('merge'); }
    function opreste() { [bucla, intrare].forEach(function (v) { if (v) v.pause(); }); }
    function cadru(al) {
      if (al !== numar || !acum) return;
      if (!voie()) { toate(); return; }
      if (acum.readyState >= 2) {
        if (!geam) {
          geam = sticla(FILM, acum.videoWidth, acum.videoHeight / etaje, 'viu', panza);
          if (!geam) { strica(); return; }
          geam.g.uniform1f(geam.u.n, etaje);
          geam.g.uniform1f(geam.u.m, 0.5 / acum.videoHeight);
          geam.g.uniform3fv(geam.u.cul, culoare);
          geam.c.addEventListener('webglcontextlost', strica);
          loc.insertBefore(geam.c, loc.querySelector('.muchii'));
        }
        geam.pune(acum);
        geam.arata(k);
        loc.classList.add('merge');
      }
      urmatorul(al);
    }
    function urmatorul(al) {
      if (acum.paused) return;
      if (acum.requestVideoFrameCallback) acum.requestVideoFrameCallback(function () { cadru(al); });
      else requestAnimationFrame(function () { cadru(al); });
    }
    function mergi() {
      if (!acum.paused || !acum.src) return;
      var m = loc.querySelector('.muchii'), a = m && m.getAnimations && m.getAnimations().find(function (x) { return x.animationName === 'aprinde'; });
      if (a) { a.finished.then(aranjeaza, aranjeaza); return; }
      var al = ++numar;
      acum.play().then(function () { cadru(al); }, function () {});
    }
    function strica() { refuz = true; aranjeaza(); toate(); }
    function scena(dupa) {
      var film = peNoapte() ? loc.dataset.scenaDark : loc.dataset.scena, v = !surpriza && film && voie() ? faFilm(film, false) : null;
      if (!v) return false;
      function gataEa(e) {
        if (surpriza !== v) return;
        surpriza = null;
        numar++;
        acum = bucla;
        if (!acum) pePoza();
        if (!acum && gol) gol();
        aranjeaza();
        if (e.type === 'ended') dupa();
      }
      v.addEventListener('ended', gataEa);
      v.addEventListener('error', gataEa);
      opreste();
      if (acum === intrare) dus = true;
      surpriza = acum = v;
      mergi();
      return true;
    }
    function aranjeaza() {
      if (surpriza) {
        if (voie()) return true;
        surpriza.pause();
        surpriza = null;
        numar++;
        acum = bucla;
        if (!acum && gol) gol();
      }
      var film = peNoapte() ? loc.dataset.filmDark : loc.dataset.film, om = peNoapte() ? loc.dataset.omDark : loc.dataset.om;
      if (!film || !voie()) {
        opreste();
        pePoza();
        numar++;
        return false;
      }
      if (film !== adresa) {
        opreste();
        pePoza();
        numar++;
        adresa = film;
        [bucla, intrare].forEach(function (v) { if (!v) return; v.lasat = true; if (v.src) URL.revokeObjectURL(v.src); });
        panza = panza || document.createElement('canvas');
        if (!panza.getContext('webgl', GL)) { refuz = true; return false; }
        bucla = faFilm(film, true);
        if (!bucla) { refuz = true; return false; }
        bucla.addEventListener('error', function () { if (!this.lasat) strica(); });
        intrare = om && !dus ? faFilm(om, false) : null;
        if (intrare) {
          intrare.addEventListener('ended', function () { dus = true; acum = bucla; aranjeaza(); });
          intrare.addEventListener('error', function () { dus = true; acum = bucla; aranjeaza(); });
        }
        acum = intrare || bucla;
      }
      if (misca.checked && vazut && !document.hidden) mergi();
      else opreste();
      return !!acum.src;
    }
    function pas(t) {
      var q = 1 - Math.exp(-Math.min(t - inainte, 50) / 200), rest = 0, peCe = loc.classList.contains('merge') ? geam : lampi;
      inainte = t;
      for (var i = 0; i < 3; i++) {
        k[i] += (tinta[i] - k[i]) * q;
        rest = Math.max(rest, Math.abs(tinta[i] - k[i]));
      }
      if (rest < 0.004) k = tinta.slice();
      if (peCe) peCe.arata(k);
      cerut = rest < 0.004 ? 0 : requestAnimationFrame(pas);
    }
    function lumineaza(x, y, tarie) {
      if (!culoare || putin.matches || ECONOM || !eAici() || !ajunge()) tarie = 0;
      tinta = [(1 - x) * (1 - x) * tarie, (1 - y) * tarie, x * x * tarie];
      if (tarie && !poza && loc.dataset.lum && !loc.classList.contains('merge') && !(acum && misca.checked && voie())) {
        poza = new Image();
        poza.src = loc.dataset.lum;
        poza.decode().then(function () {
          lampi = sticla(LAMPI, poza.naturalWidth, poza.naturalHeight, 'lampi');
          if (!lampi) return;
          lampi.c.addEventListener('webglcontextlost', function () { lampi.c.remove(); lampi = null; });
          lampi.g.pixelStorei(lampi.g.UNPACK_COLORSPACE_CONVERSION_WEBGL, lampi.g.NONE);
          lampi.pune(poza);
          lampi.g.uniform3fv(lampi.u.cul, culoare);
          loc.appendChild(lampi.c);
          if (!cerut) { inainte = performance.now(); cerut = requestAnimationFrame(pas); }
        }).catch(function () {});
      }
      if (!cerut) { inainte = performance.now(); cerut = requestAnimationFrame(pas); }
    }
    if (window.IntersectionObserver) new IntersectionObserver(function (e) { vazut = e[e.length - 1].isIntersecting; aranjeaza(); }).observe(loc);
    return { loc: loc, aranjeaza: aranjeaza, lumineaza: lumineaza, scena: scena };
  }
  var desen = document.querySelector('.desen'), ob = document.querySelector('.ob');
  desen = desen && lucru(desen, 2, function () { return !in2009(); }, [0.42, 0.6, 0.8], function () { return lat.matches; });
  ob = ob && lucru(ob, 3, in2009, [0.5, 0.5, 0.46], function () { return true; });
  function toate() {
    html.classList.toggle('cu-film', !!(desen && desen.aranjeaza()));
    if (ob) ob.aranjeaza();
  }
  misca.addEventListener('change', toate);
  document.addEventListener('visibilitychange', toate);
  document.addEventListener('mod', toate);
  [putin, lat].forEach(function (m) { if (m.addEventListener) m.addEventListener('change', toate); });
  new MutationObserver(function () { pleaca(); toate(); }).observe(html, { attributes: true, attributeFilter: ['data-style'] });
  window.addEventListener('load', function () { setTimeout(function () { gata = true; toate(); }, 300); });
  function vine(e) {
    if (e.pointerType === 'touch') return;
    var z = antet.getBoundingClientRect(), x = intre((e.clientX - z.left) / z.width), y = intre((e.clientY - z.top) / z.height);
    if (html.dir === 'rtl') x = 1 - x;
    if (desen) desen.lumineaza(x, y, intre(0.35 + x));
    if (!ob) return;
    var o = ob.loc.getBoundingClientRect(), dx = e.clientX - o.left - o.width / 2, dy = e.clientY - o.top - o.height / 2;
    ob.lumineaza(intre(0.5 + dx / z.width), intre(0.5 + dy / o.height / 2), intre(1.25 - Math.hypot(dx, dy) / (z.width * 0.6)));
  }
  function pleaca() { [desen, ob].forEach(function (x) { if (x) x.lumineaza(0.5, 0.5, 0); }); }
  [antet, ob && ob.loc].forEach(function (z) {
    if (!z) return;
    z.addEventListener('pointermove', vine, { passive: true });
    z.addEventListener('pointerleave', pleaca);
  });
  function intampla(dupa) {
    var x = in2009() ? ob : desen;
    return !!x && x.scena(dupa || function () {});
  }
  if (document.body.classList.contains('p-notfound')) {
    var scris = '';
    document.addEventListener('keydown', function (e) {
      if (e.key.length === 1 && /\d/.test(e.key)) scris = (scris + e.key).slice(-3);
      if (scris === '404' && intampla(function () { location.href = document.querySelector('.marca').href; })) scris = '';
    });
  }
  if (document.body.classList.contains('p-home')) {
    var unghi = null, rotit = 0, deCand = 0;
    document.addEventListener('pointermove', function (e) {
      if (e.pointerType === 'touch') return;
      var inPoza = !in2009() && desen, r = (inPoza ? desen.loc.querySelector('img') : in2009() && ob ? ob.loc : document.querySelector('.placa')).getBoundingClientRect(), p = !inPoza ? 0.5 : html.dir === 'rtl' ? 0.6165 : 0.3835;
      var a = Math.atan2(e.clientY - r.top - r.height * (inPoza ? 0.575 : 0.5), e.clientX - r.left - r.width * p), d = unghi === null ? 0 : a - unghi;
      unghi = a;
      if (d > Math.PI) d -= 2 * Math.PI;
      if (d < -Math.PI) d += 2 * Math.PI;
      if (e.timeStamp - deCand > 2000 || d * rotit < 0) { deCand = e.timeStamp; rotit = 0; }
      rotit += d;
      if (Math.abs(rotit) < 6 * Math.PI) return;
      rotit = 0;
      intampla();
    }, { passive: true });
  }
  var LUPA = desen && desen.loc.dataset.lupa, ceas = 0;
  function vineCineva() {
    var b = document.querySelector(in2009() ? 'main' : '.corp').getBoundingClientRect(), liber = html.dir === 'rtl' ? html.clientWidth - b.right : b.left;
    if (document.hidden || liber < 240) return;
    var d = document.createElement('div'), ea;
    d.className = 'vizita';
    d.setAttribute('aria-hidden', 'true');
    d.dataset.scena = LUPA;
    d.style.width = d.style.height = Math.min(320, liber - 16) + 'px';
    document.body.appendChild(d);
    ea = lucru(d, 3, function () { return true; }, [0, 0, 0], function () { return false; }, function () { d.remove(); });
    LUPA = '';
    if (!ea.scena(function () {})) d.remove();
  }
  if (LUPA) {
    var dinNou = function () { clearTimeout(ceas); if (LUPA) ceas = setTimeout(vineCineva, 40000); };
    ['pointermove', 'pointerdown', 'keydown', 'scroll', 'wheel'].forEach(function (ce) { window.addEventListener(ce, dinNou, { passive: true }); });
    dinNou();
  }
  document.addEventListener('apasat', function () {
    var x = in2009() ? ob : desen;
    if (!x) return;
    x.lumineaza(0.5, 0, 1);
    setTimeout(pleaca, 120);
  });
  if (ob && !cuMouse.matches) window.addEventListener('scroll', function () {
    var z = antet.getBoundingClientRect(), p = intre(-z.top / z.height);
    ob.lumineaza(p, 0.3, p > 0 && p < 1 ? 0.9 : 0);
  }, { passive: true });
})();
