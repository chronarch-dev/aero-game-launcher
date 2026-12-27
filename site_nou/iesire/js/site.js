(function () {
  'use strict';
  var html = document.documentElement;
  function citeste(cheie) {
    try { return localStorage.getItem(cheie); } catch (e) { return null; }
  }
  function scrie(cheie, valoare) {
    try { localStorage.setItem(cheie, valoare); } catch (e) {}
  }
  function arata() {
    document.querySelectorAll('output[data-cheie]').forEach(function (o) {
      o.textContent = (o.dataset.cheie === 'aero-lang' ? citeste('aero-lang') : o.dataset.cheie === 'aero-mode' ? citeste('aero-mode') : citeste('aero-style')) || '–';
    });
  }
  var putin = window.matchMedia('(prefers-reduced-motion: reduce)');
  var butoane = document.querySelectorAll('button[data-stil]');
  var ales = html.dataset.style;
  function apasate() {
    butoane.forEach(function (b) { b.setAttribute('aria-pressed', String(b.dataset.stil === html.dataset.style)); });
  }
  function citit() {
    if (window.scrollY < 1) return null;
    var jos = document.querySelector('.bara').getBoundingClientRect().bottom;
    return Array.prototype.find.call(document.querySelectorAll('main h1, main h2, main p, main li'), function (e) { return e.getBoundingClientRect().bottom > jos && getComputedStyle(e).position !== 'sticky'; }) || null;
  }
  function schimba() {
    var reper = citit(), sus = reper && reper.getBoundingClientRect().top;
    html.dataset.style = ales;
    apasate();
    inchideMini();
    iconita();
    randuri();
    if (reper) window.scrollBy(0, reper.getBoundingClientRect().top - sus);
  }
  var comutator = butoane[0].parentNode, vine = null, sunet = null;
  function adu(adresa) {
    return new Promise(function (gata) {
      var s = document.createElement('script');
      s.onload = s.onerror = gata;
      s.src = adresa;
      document.head.appendChild(s);
    });
  }
  function cuSunet() { return sunet || (sunet = adu(comutator.dataset.sunete)); }
  function pregateste() {
    if (vine || !document.startViewTransition || putin.matches || navigator.connection && navigator.connection.saveData) return vine;
    cuSunet();
    vine = adu(comutator.dataset.trecerea).then(function () { if (window.trecerea) window.trecerea.incarca(); });
    return vine;
  }
  function treci() {
    Promise.race([pregateste(), new Promise(function (gata) { setTimeout(gata, 300); })]).then(function () {
      if (!window.trecerea || ales === html.dataset.style) schimba();
      else window.trecerea.schimba(ales, schimba, function (sens) { if (window.sunete) window.sunete.canta('trecere', sens); });
    });
  }
  document.addEventListener('click', function (e) {
    if (e.target !== html || !html.dataset.trecere) return;
    if (window.sunete) window.sunete.taci();
    function dedesubt() {
      var jos = document.elementFromPoint(e.clientX, e.clientY);
      jos = jos && jos.closest('a, button, summary, label, input');
      if (jos) jos.click();
    }
    window.trecerea.sari().then(function () { setTimeout(dedesubt); });
  });
  ['pointerenter', 'focusin'].forEach(function (ce) { comutator.addEventListener(ce, pregateste); });
  comutator.hidden = false;
  butoane.forEach(function (b) {
    b.addEventListener('click', function () {
      var altul = ales !== b.dataset.stil;
      ales = b.dataset.stil;
      scrie('aero-style', ales);
      arata();
      if (altul && document.startViewTransition && !putin.matches) treci();
      else schimba();
    });
  });
  apasate();
  var CINE = { home: 'acasa', story: 'poveste', win7: 'win7', transparency: 'transparenta', about: 'autor', licenses: 'licente', notfound: '404' }[document.body.className.replace('p-', '')];
  function obiectul() {
    var vechi = html.dataset.style === '2009', desen = document.querySelector('.desen'), e = document.querySelector(vechi ? '.ob' : '.desen .muchii');
    if (!e || !e.getClientRects().length) {
      e = document.querySelector(vechi ? '.sigla img' : '.placa');
      return e && { e: e, r: e.getBoundingClientRect() };
    }
    var r = e.getBoundingClientRect();
    if (vechi) return { e: e, r: r };
    if (!desen.cutie && e.naturalWidth) {
      var W = 240, H = Math.round(W * e.naturalHeight / e.naturalWidth), p = document.createElement('canvas'), c = p.getContext('2d'), x0 = W, x1 = 0, y0 = H, y1 = 0;
      p.width = W;
      p.height = H;
      c.drawImage(e, 0, 0, W, H);
      c.getImageData(0, 0, W, H).data.forEach(function (v, i) {
        if (i % 4 !== 3 || v < 40) return;
        var x = (i >> 2) % W, y = Math.floor((i >> 2) / W);
        x0 = Math.min(x0, x); x1 = Math.max(x1, x + 1); y0 = Math.min(y0, y); y1 = Math.max(y1, y + 1);
      });
      desen.cutie = [x0 / W, y0 / H, x1 / W, y1 / H];
    }
    var q = desen.cutie || [0.5, 0, 1, 1], st = html.dir === 'rtl' ? 1 - q[2] : q[0], dr = html.dir === 'rtl' ? 1 - q[0] : q[2];
    return { e: null, r: { left: r.left + st * r.width, right: r.left + dr * r.width, top: r.top + q[1] * r.height, bottom: r.top + q[3] * r.height } };
  }
  document.addEventListener('click', function (e) {
    if (!e.target.closest || !e.target.closest('main') || e.target.closest('a, button, input, summary, .corp')) return;
    var o = obiectul();
    if (!o || e.clientX < o.r.left || e.clientX > o.r.right || e.clientY < o.r.top || e.clientY > o.r.bottom) return;
    if (o.e) {
      o.e.classList.remove('apasat');
      o.e.getBoundingClientRect();
      o.e.classList.add('apasat');
    }
    document.dispatchEvent(new CustomEvent('apasat'));
    cuSunet().then(function () { if (window.sunete) window.sunete.canta((html.dataset.style === '2009' ? '2009-' : 'modern-') + CINE); });
  });
  var noapte = window.noapte, mod = document.querySelector('.mod'), deschide = mod.querySelector('button'), moduri = Array.from(mod.querySelectorAll('input'));
  var numeMod = deschide.title;
  function spuneMod() {
    var ales = moduri.find(function (x) { return x.value === noapte.ales; }), nume = numeMod + ': ' + ales.nextElementSibling.querySelector('span').firstChild.textContent.trim();
    ales.checked = true;
    deschide.setAttribute('aria-label', nume);
    deschide.title = nume;
  }
  var cerutul = noapte.ales;
  function schimbaMod(ales, lin) {
    if (ales === cerutul) return;
    cerutul = ales;
    if (zi) zi(true);
    function pune() {
      noapte.ales = ales;
      noapte.toate();
      spuneMod();
      document.dispatchEvent(new CustomEvent('mod'));
    }
    if (!lin || !document.startViewTransition || putin.matches) { pune(); return; }
    html.classList.add('se-schimba');
    var t = document.startViewTransition(pune), gata = function () { html.classList.remove('se-schimba'); };
    t.finished.then(gata, gata);
  }
  function deschideMod(da) {
    mod.classList.toggle('deschis', da);
    deschide.setAttribute('aria-expanded', String(da));
  }
  function modulPastrat() { var m = citeste('aero-mode'); return m === 'light' || m === 'dark' ? m : ''; }
  mod.hidden = false;
  spuneMod();
  deschide.addEventListener('click', function () { deschideMod(!mod.classList.contains('deschis')); });
  moduri.forEach(function (x) {
    x.addEventListener('change', function () {
      if (x.value) scrie('aero-mode', x.value);
      else try { localStorage.removeItem('aero-mode'); } catch (e) {}
      arata();
      schimbaMod(x.value, true);
    });
    x.addEventListener('click', function (e) { if (e.detail) deschideMod(false); });
  });
  mod.addEventListener('keydown', function (e) {
    if ((e.key !== 'Escape' && (e.key !== 'Enter' || e.target === deschide)) || !mod.classList.contains('deschis')) return;
    deschideMod(false);
    deschide.focus();
  });
  document.addEventListener('click', function (e) { if (!mod.contains(e.target)) deschideMod(false); });
  mod.addEventListener('focusout', function (e) { if (e.relatedTarget && !mod.contains(e.relatedTarget)) deschideMod(false); });
  function sistemul() { noapte.toate(); document.dispatchEvent(new CustomEvent('mod')); }
  if (noapte.sistem.addEventListener) noapte.sistem.addEventListener('change', sistemul);
  else noapte.sistem.addListener(sistemul);
  window.addEventListener('storage', function (e) { if (e.key === 'aero-mode' || e.key === null) schimbaMod(modulPastrat()); });
  function stilulPastrat() {
    var s = citeste('aero-style');
    if ((s === '2009' || s === 'modern') && s !== html.dataset.style) { ales = s; schimba(); }
  }
  window.addEventListener('storage', function (e) { if (e.key === 'aero-style') stilulPastrat(); });
  window.addEventListener('pageshow', function (e) { if (e.persisted) { schimbaMod(modulPastrat()); stilulPastrat(); arata(); } });
  document.querySelectorAll('a[data-limba]').forEach(function (a) {
    a.addEventListener('click', function () { scrie('aero-lang', a.dataset.limba); });
  });
  var limbi = document.querySelector('.limbi');
  document.addEventListener('click', function (e) { if (!limbi.contains(e.target)) limbi.open = false; });
  document.addEventListener('keydown', function (e) {
    if (e.key !== 'Escape' || !limbi.open) return;
    limbi.open = false;
    limbi.querySelector('summary').focus();
  });
  var meniu = document.querySelector('.meniu');
  meniu.hidden = false;
  html.classList.add('cu-meniu');
  meniu.addEventListener('click', function () {
    var deschis = html.classList.toggle('meniu-deschis');
    meniu.setAttribute('aria-expanded', String(deschis));
  });
  document.addEventListener('keydown', function (e) {
    if (!html.classList.contains('meniu-deschis') || teanc && teanc.open) return;
    if (e.key === 'Escape' && !limbi.open) { meniu.click(); meniu.focus(); }
    if (e.key === 'Tab') setTimeout(function () { if (!document.activeElement.closest('.bara')) meniu.click(); });
  }, true);
  var bara = document.querySelector('.bara'), pagini = document.querySelector('nav'), lat = window.matchMedia('(min-width: 40.01rem)');
  var mini = null, poza = null, ceas = 0, buton = null, lasat = null;
  function inchideMini() {
    clearTimeout(ceas);
    buton = null;
    if (mini) mini.classList.remove('vie');
  }
  function marime(p, a, lat) {
    var d = a.dataset, k = noapte.matches && d.miniDark ? 'Dark' : '', x = d['mare' + k] && lat * (window.devicePixelRatio || 1) > 480 ? d['mare' + k] : d['mini' + k];
    if (p.getAttribute('src') !== x) p.src = x;
    return p;
  }
  function lasa() {
    lasat = pagini.querySelector('a:hover');
    inchideMini();
  }
  function arataMini(a) {
    if (html.dataset.style !== '2009' || !lat.matches) return;
    buton = a;
    if (!mini) {
      mini = document.createElement('a');
      mini.className = 'mini';
      mini.tabIndex = -1;
      mini.setAttribute('aria-hidden', 'true');
      poza = new Image(480, 300);
      poza.alt = '';
      mini.appendChild(poza);
      mini.addEventListener('pointerenter', function () { clearTimeout(ceas); });
      mini.addEventListener('pointerleave', pleaca);
      bara.appendChild(mini);
    }
    var noua = marime(new Image(), a, mini.offsetWidth);
    noua.decode().then(function () {
      if (a !== buton) return;
      marime(poza, a, mini.offsetWidth);
      mini.href = a.href;
      var r = a.getBoundingClientRect(), l = mini.offsetWidth;
      mini.style.left = Math.max(8, Math.min(html.clientWidth - l - 8, r.left + r.width / 2 - l / 2)) + 'px';
      mini.classList.add('vie');
    }).catch(function () { if (a === buton) inchideMini(); });
  }
  function pleaca() {
    clearTimeout(ceas);
    ceas = setTimeout(inchideMini, 200);
  }
  pagini.addEventListener('pointerover', function (e) {
    var a = e.target.closest('a[data-mini]');
    if (!a || e.pointerType === 'touch') return;
    clearTimeout(ceas);
    if (a === buton || a === lasat) return;
    lasat = null;
    if (mini && mini.classList.contains('vie')) arataMini(a);
    else ceas = setTimeout(arataMini, 400, a);
  });
  pagini.addEventListener('pointerleave', function () { lasat = null; pleaca(); });
  document.addEventListener('pointerdown', function (e) { if (!mini || !mini.contains(e.target)) lasa(); });
  document.addEventListener('keydown', function (e) { if (e.key === 'Escape') lasa(); });
  document.addEventListener('mod', function () {
    if (buton && mini && mini.classList.contains('vie')) arataMini(buton);
    if (teanc && teanc.open) pozele();
  });
  var flip = document.querySelector('.flip'), teanc = null, foi = [], fata = 0, urmator = html.dir === 'rtl' ? 'ArrowLeft' : 'ArrowRight';
  function aseaza(n) {
    fata = (n + foi.length) % foi.length;
    foi.forEach(function (a, i) {
      var k = (i - fata + foi.length) % foi.length;
      a.classList.toggle('capat', Math.abs(k - a.loc) > 1);
      a.loc = k;
      a.style.setProperty('--k', k);
      a.tabIndex = k ? -1 : 0;
    });
    foi[fata].focus({ preventScroll: true });
  }
  function pozele() {
    var lat = Math.min(36 * parseFloat(getComputedStyle(html).fontSize), window.innerWidth * 0.66);
    foi.forEach(function (a) { marime(a.poza, a.din, lat); });
  }
  function faTeancul() {
    var adunat = 0, rotit = 0, deget = null, tras = false, inchide = document.createElement('button');
    teanc = document.createElement('dialog');
    teanc.className = 'teanc';
    teanc.setAttribute('aria-label', flip.title);
    pagini.querySelectorAll('a[data-mini]').forEach(function (b) {
      var a = document.createElement('a'), nume = document.createElement('span'), p = new Image(480, 300);
      a.href = b.href;
      a.draggable = p.draggable = false;
      nume.textContent = b.textContent;
      p.alt = '';
      a.poza = p;
      a.din = b;
      a.append(nume, p);
      teanc.append(a);
      foi.push(a);
    });
    inchide.type = 'button';
    inchide.className = 'inchide';
    inchide.title = flip.dataset.inchide;
    inchide.setAttribute('aria-label', flip.dataset.inchide);
    inchide.textContent = '×';
    inchide.addEventListener('click', function () { teanc.close(); });
    teanc.append(inchide);
    teanc.addEventListener('keydown', function (e) {
      if (e.altKey || e.ctrlKey || e.metaKey) return;
      if (e.key === 'ArrowDown' || e.key === urmator) aseaza(fata + 1);
      else if (/^Arrow/.test(e.key)) aseaza(fata - 1);
      else if (e.key === 'Tab') (document.activeElement === inchide ? foi[fata] : inchide).focus({ preventScroll: true });
      else if (e.key === 'Escape') teanc.close();
      else return;
      e.preventDefault();
    });
    teanc.addEventListener('wheel', function (e) {
      e.preventDefault();
      adunat += e.deltaY || e.deltaX;
      if (Math.abs(adunat) < 40 || e.timeStamp - rotit < 110) return;
      aseaza(fata + (adunat > 0 ? 1 : -1));
      adunat = 0;
      rotit = e.timeStamp;
    }, { passive: false });
    teanc.addEventListener('pointerdown', function (e) { deget = e.pointerType === 'mouse' ? null : [e.clientX, e.clientY]; tras = false; });
    teanc.addEventListener('pointermove', function (e) {
      if (!deget) return;
      var x = (e.clientX - deget[0]) * (urmator === 'ArrowLeft' ? 1 : -1), y = e.clientY - deget[1], d = Math.abs(x) > Math.abs(y) ? x : y;
      if (Math.abs(d) < 48) return;
      aseaza(fata + (d > 0 ? 1 : -1));
      deget = [e.clientX, e.clientY];
      tras = true;
    });
    teanc.addEventListener('click', function (e) {
      if (tras && e.detail) e.preventDefault();
      else if (e.target === teanc) teanc.close();
    });
    teanc.addEventListener('close', function () { html.classList.remove('rasfoieste'); flip.focus(); });
    document.body.append(teanc);
  }
  if (window.HTMLDialogElement && pagini.querySelector('[data-mini]')) {
    flip.hidden = false;
    flip.addEventListener('click', function () {
      if (!teanc) faTeancul();
      pozele();
      inchideMini();
      html.classList.add('rasfoieste');
      foi.forEach(function (a) { a.loc = NaN; a.style.setProperty('--k', 0); });
      teanc.showModal();
      teanc.getBoundingClientRect();
      aseaza(Math.max(0, foi.findIndex(function (a) { return a.href === location.href.split(/[?#]/)[0]; })));
      teanc.scrollTop = 0;
    });
    window.addEventListener('pagehide', function () { if (teanc && teanc.open) teanc.close(); });
  }
  var cutia = comutator.parentNode, peDoua = window.matchMedia('(min-width: 40.01rem) and (max-width: 79.99rem)'), peTelefon = window.matchMedia('(max-width: 40rem)');
  function ordinea() {
    var cu = document.activeElement;
    if ((cutia.nextElementSibling === pagini) !== peDoua.matches) cutia.parentNode.insertBefore(peDoua.matches ? cutia : pagini, peDoua.matches ? pagini : cutia);
    (peTelefon.matches ? [comutator, flip, limbi, mod] : [flip, comutator, mod, limbi]).forEach(function (x, i) { if (cutia.children[i] !== x) cutia.insertBefore(x, cutia.children[i]); });
    if (cu && cu !== document.activeElement && cu.focus) cu.focus({ preventScroll: true });
  }
  [peDoua, peTelefon].forEach(function (m) { if (m.addEventListener) m.addEventListener('change', ordinea); });
  ordinea();
  limbi.addEventListener('toggle', function () { if (limbi.open && peTelefon.matches) limbi.querySelector('ul').scrollIntoView({ block: 'nearest' }); });
  var peek = document.querySelector('.peek');
  function priveste(da) { html.classList.toggle('privire', da); }
  function cuTasta() { try { return peek.matches(':focus-visible'); } catch (e) { return false; } }
  var treaz = false;
  window.addEventListener('pointermove', function (e) { if (e.target !== peek) treaz = true; }, { passive: true });
  peek.hidden = false;
  peek.addEventListener('pointerenter', function (e) { if (treaz && e.pointerType !== 'touch') priveste(true); });
  peek.addEventListener('pointerleave', function () { priveste(cuTasta()); });
  peek.addEventListener('focus', function () { if (cuTasta()) priveste(true); });
  peek.addEventListener('blur', function () { priveste(false); });
  peek.addEventListener('keydown', function (e) { if (e.key === 'Escape') priveste(false); });
  if (document.body.classList.contains('p-notfound')) {
    var alb = 0, raspunde = function () {
      clearTimeout(alb);
      html.classList.remove('alba');
      if (!putin.matches) alb = setTimeout(function () { html.classList.add('alba'); }, 1500);
    };
    ['pointermove', 'pointerdown', 'keydown', 'scroll'].forEach(function (ce) { window.addEventListener(ce, raspunde, { passive: true }); });
    raspunde();
  }
  function randuri() {
    var pc = document.querySelectorAll('.pc-uri > .pc:not(.vm)');
    if (pc.length !== 2 || (window.CSS && CSS.supports && CSS.supports('grid-template-rows', 'subgrid'))) return;
    var a = pc[0].querySelectorAll('h3, li'), b = pc[1].querySelectorAll('h3, li'), toate = Array.prototype.concat.call([], Array.from(a), Array.from(b));
    toate.forEach(function (x) { x.style.minHeight = ''; });
    if (pc[0].offsetTop !== pc[1].offsetTop) return;
    var cat = Array.from(a).map(function (x, i) { return Math.max(x.getBoundingClientRect().height, b[i] ? b[i].getBoundingClientRect().height : 0); });
    cat.forEach(function (h, i) { [a[i], b[i]].forEach(function (x) { if (x) x.style.minHeight = h + 'px'; }); });
  }
  window.addEventListener('resize', randuri);
  randuri();
  if (window.IntersectionObserver) new IntersectionObserver(function (e) { html.classList.toggle('trecut', !e[e.length - 1].isIntersecting); }, { rootMargin: '-40px 0px 0px 0px' }).observe(document.querySelector('.antet'));
  document.addEventListener('pointermove', function (e) {
    if (putin.matches || e.pointerType === 'touch' || !e.target.closest) return;
    var t = e.target.closest('.lumina, .pc');
    if (!t) return;
    var r = t.getBoundingClientRect();
    t.style.setProperty('--lx', (e.clientX - r.left) + 'px');
    t.style.setProperty('--ly', (e.clientY - r.top) + 'px');
  }, { passive: true });
  function iconitaDeSticla(loc, zona) {
    if (putin.matches || !window.matchMedia('(hover: hover) and (pointer: fine)').matches) return;
    var N = 7, L = 448, foaie = new Image(), panza = document.createElement('canvas'), c = panza.getContext('2d');
    var tinta = [0, 0], acum = [0, 0], cadru = 0, inainte = 0, odihna = 0;
    panza.width = panza.height = L;
    panza.setAttribute('aria-hidden', 'true');
    function deseneaza() {
      var u = (acum[0] + 1) / 2 * (N - 1), v = (acum[1] + 1) / 2 * (N - 1), i = Math.min(N - 2, Math.floor(u)), j = Math.min(N - 2, Math.floor(v)), a = u - i, b = v - j;
      c.globalCompositeOperation = 'source-over';
      c.globalAlpha = 1;
      c.clearRect(0, 0, L, L);
      c.globalCompositeOperation = 'lighter';
      [[i, j, (1 - a) * (1 - b)], [i + 1, j, a * (1 - b)], [i, j + 1, (1 - a) * b], [i + 1, j + 1, a * b]].forEach(function (q) {
        if (q[2] < 0.002) return;
        c.globalAlpha = q[2];
        c.drawImage(foaie, q[0] * L, q[1] * L, L, L, 0, 0, L, L);
      });
    }
    function pas(t) {
      var k = 1 - Math.exp(-Math.min(t - inainte, 50) / 110), rest = 0;
      inainte = t;
      for (var i = 0; i < 2; i++) {
        acum[i] += (tinta[i] - acum[i]) * k;
        rest = Math.max(rest, Math.abs(tinta[i] - acum[i]));
      }
      if (rest < 0.002) acum = tinta.slice();
      deseneaza();
      zona.style.setProperty('--mx', acum[0].toFixed(4));
      zona.style.setProperty('--my', acum[1].toFixed(4));
      cadru = rest < 0.002 ? 0 : requestAnimationFrame(pas);
    }
    function spre(x, y) {
      tinta = [Math.max(-1, Math.min(1, x)), Math.max(-1, Math.min(1, y))];
      if (cadru || (tinta[0] === acum[0] && tinta[1] === acum[1])) return;
      inainte = performance.now();
      cadru = requestAnimationFrame(pas);
    }
    foaie.src = loc.dataset.foaie;
    foaie.decode().then(function () {
      deseneaza();
      loc.appendChild(panza);
      loc.classList.add('vie');
      zona.addEventListener('pointermove', function (e) {
        if (putin.matches || e.pointerType === 'touch') return;
        var r = loc.getBoundingClientRect(), z = zona.getBoundingClientRect();
        spre((e.clientX - r.left - r.width / 2) / (z.width / 2), (e.clientY - r.top - r.height / 2) / (z.height / 2));
        clearTimeout(odihna);
        odihna = setTimeout(spre, 2000, 0, 0);
      }, { passive: true });
      zona.addEventListener('pointerleave', function () { clearTimeout(odihna); spre(0, 0); });
    }).catch(function () {});
  }
  function iconita() {
    var placa = document.readyState === 'complete' && document.querySelector('.placa:not([data-vie])');
    if (!placa || document.querySelector(html.dataset.style === '2009' ? '.ob' : '.desen')) return;
    placa.dataset.vie = '';
    iconitaDeSticla(placa, document.querySelector('.antet'));
  }
  window.addEventListener('load', iconita);
  ['pointerover', 'pointerout'].forEach(function (ce) {
    document.addEventListener(ce, function (e) {
      var a = e.target.closest && e.target.closest('.corp a');
      if (!a || a.contains(e.relatedTarget) || a.classList.contains('buton')) return;
      var r = a.getClientRects();
      a.classList.toggle('un-rand', r.length === 1);
      a.style.setProperty('--din', e.clientX < r[0].left + r[0].width / 2 ? 'left' : 'right');
    }, { passive: true });
  });
  document.querySelectorAll('.comparatie input').forEach(function (r) {
    function pune() { r.parentNode.style.setProperty('--v', r.value); }
    r.addEventListener('input', pune);
    pune();
    var loc = r.parentNode, atins = false;
    ['input', 'focus', 'pointerdown'].forEach(function (ce) { r.addEventListener(ce, function () { atins = true; }); });
    if (!window.IntersectionObserver || putin.matches) return;
    var DRUM = [[0, 50], [0.36, 34], [0.74, 60], [1, 50]], ochi = new IntersectionObserver(function (e) {
      if (!e[e.length - 1].isIntersecting) return;
      ochi.disconnect();
      if (atins || putin.matches) return;
      loc.classList.add('arata');
      var t0 = performance.now();
      requestAnimationFrame(function pas(t) {
        var q = Math.max(0, (t - t0) / 2600), i = DRUM.findIndex(function (x) { return x[0] > q; });
        if (atins || i < 0) {
          loc.classList.remove('arata');
          pune();
          return;
        }
        i = Math.max(1, i);
        var a = DRUM[i - 1], b = DRUM[i], p = (q - a[0]) / (b[0] - a[0]);
        loc.style.setProperty('--v', (a[1] + (b[1] - a[1]) * p * p * (3 - 2 * p)).toFixed(2));
        requestAnimationFrame(pas);
      });
    }, { threshold: 0.6 });
    ochi.observe(loc);
  });
  var scris = '', zi = null;
  function seFaceNoapte() {
    var ceas = 0;
    function pune(da) {
      document.querySelectorAll('#foaia-de-noapte, .cer source').forEach(function (e) { noapte.pune(e, da ? 'dark' : noapte.ales); });
      html.classList.toggle('noapte', da || noapte.matches);
      html.classList.toggle('aurora', da);
    }
    function lin(da) {
      if (!document.startViewTransition) { pune(da); return; }
      html.classList.add('se-face');
      var t = document.startViewTransition(function () { pune(da); });
      t.ready.then(function () {
        html.animate({ clipPath: [da ? 'inset(0 0 100% 0)' : 'inset(100% 0 0 0)', 'inset(0 0 0 0)'] }, { duration: 900, easing: 'cubic-bezier(0.55, 0, 0.3, 1)', pseudoElement: '::view-transition-new(root)' });
      }).catch(function () {});
      t.finished.catch(function () {}).then(function () { if (!!zi === da) html.classList.remove('se-face'); });
    }
    zi = function (indata) {
      clearTimeout(ceas);
      zi = null;
      if (indata) pune(false);
      else lin(false);
    };
    ceas = setTimeout(function () { zi(); }, 8000);
    lin(true);
  }
  document.addEventListener('keydown', function (e) {
    if (e.key === 'Escape' && zi) zi();
    if (e.key.length !== 1 || !/\d/.test(e.key)) return;
    scris = (scris + e.key).slice(-4);
    if (scris === '7601' && !zi && !putin.matches) seFaceNoapte();
  });
  window.addEventListener('beforeprint', function () { if (zi) zi(true); });
  setTimeout(function () { html.classList.remove('prima'); }, 700);
  window.addEventListener('storage', arata);
  arata();
})();
