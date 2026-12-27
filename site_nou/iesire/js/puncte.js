(function () {
  'use strict';
  var DESENE = 5, CATE = 1000, TOATE = DESENE * CATE + 1;
  var html = document.documentElement, putin = matchMedia('(prefers-reduced-motion: reduce)'), alaturi = matchMedia('(min-width: 52rem)');
  var loc = document.querySelector('.puncte'), bara = document.querySelector('.bara'), progres = document.querySelector('.progres');
  var plan = document.querySelector('.plan'), tine = plan.querySelector('.tine'), text = plan.querySelector('.text'), sfarsit = document.querySelector('.ultima');
  var plin = progres.firstElementChild, luciu = plin.firstElementChild, rtl = html.dir === 'rtl' ? -1 : 1;
  var date = atob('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'), panza = document.createElement('canvas'), c = panza.getContext('2d');
  var cx = [], cy = [], dx = [], dy = [], prag = [], samanta = 2026;
  function zar() { samanta = samanta * 16807 % 2147483647; return samanta / 2147483647; }
  for (var i = 0; i < TOATE; i++) {
    cx.push(zar());
    cy.push(zar());
    prag.push(zar());
    if (i === TOATE - 1) break;
    dx.push((date.charCodeAt(2 * i) + zar() - 0.5) / 255);
    dy.push((date.charCodeAt(2 * i + 1) + zar() - 0.5) / 255);
  }
  var placute = loc.querySelector('.aprins');
  if (!placute) loc.appendChild(panza);
  if (placute && loc.dataset.scena) loc.addEventListener('click', function (e) {
    var b = loc.getBoundingClientRect(), v = document.createElement('video');
    if (putin.matches || !alaturi.matches || loc.querySelector('.cad') || placute.style.getPropertyValue('--aprins') !== '1.00') return;
    if (Math.hypot(e.clientX - b.left - b.width / 2, e.clientY - b.top - b.height / 2) > b.width * 0.15) return;
    v.className = 'cad';
    v.muted = v.playsInline = true;
    ['ended', 'error'].forEach(function (ce) { v.addEventListener(ce, function () { v.remove(); }); });
    v.src = loc.dataset.scena;
    loc.appendChild(v);
    v.play().catch(function () { v.remove(); });
  });
  function intre(v) { return Math.max(0, Math.min(1, v)); }
  function moale(v) { v = intre(v); return v * v * (3 - 2 * v); }
  var W = 0, H = 0, D = 1;
  function deseneaza(q, unu) {
    var cutie = Math.min(W * 0.9, H * 0.86 * 4 / 3), inalt = cutie * 3 / 4, st = (W - cutie) / 2, sus = (H - inalt) / 2, m = 1.5 * D, camp = 0.5 - 0.32 * moale(q / 0.55), stins = intre(q - 5);
    c.globalAlpha = 1;
    c.clearRect(0, 0, W, H);
    c.fillStyle = '#d6eeff';
    for (var i = 0; i < TOATE; i++) {
      var k = Math.floor(i / CATE), v = 0;
      if (k < DESENE) v = moale((q - k) / 0.55) - (k < DESENE - 1 ? moale((q - k - 1) / 0.55) : 0);
      var a = (camp + (1 - camp) * v) * (1 - moale((stins - prag[i] * 0.6) / 0.4));
      if (a < 0.004) continue;
      var x = cx[i] * W, y = cy[i] * H;
      if (v) {
        x += (st + dx[i] * cutie - x) * v;
        y += (sus + dy[i] * inalt - y) * v;
      }
      c.globalAlpha = a;
      c.fillRect(x - m / 2, y - m / 2, m, m);
    }
    if (!unu) return;
    var r = Math.min(W, H) * 0.3 * (0.5 + unu / 2), g = c.createRadialGradient(W / 2, H / 2, 0, W / 2, H / 2, r);
    g.addColorStop(0, '#ffffff');
    g.addColorStop(0.07, '#eaf7ff');
    g.addColorStop(0.16, 'rgba(126, 200, 252, 0.5)');
    g.addColorStop(1, 'rgba(126, 200, 252, 0)');
    c.globalAlpha = unu;
    c.fillStyle = g;
    c.fillRect(W / 2 - r, H / 2 - r, 2 * r, 2 * r);
  }
  var opreste = 0, sta = 0, ultima = '';
  function px(e, ce) { return parseFloat(getComputedStyle(e)[ce]) || 0; }
  function masoara() {
    D = Math.min(2, devicePixelRatio || 1);
    var b = loc.getBoundingClientRect(), lat = Math.round(b.width * D), inalt = Math.round(b.height * D);
    if (lat !== W || inalt !== H) {
      panza.width = W = lat;
      panza.height = H = inalt;
    }
    tine.style.top = alaturi.matches ? Math.max(px(loc, 'top'), (innerHeight - tine.offsetHeight) / 2) + 'px' : '';
    opreste = px(tine, 'top') - px(plan, 'paddingTop');
    sta = (plan.offsetHeight - px(plan, 'paddingTop') - px(plan, 'paddingBottom') - tine.offsetHeight) * 0.8;
    progres.style.top = getComputedStyle(bara).position === 'sticky' && !(html.classList.contains('meniu-deschis') && document.querySelector('.meniu').getClientRects().length) ? bara.offsetHeight + 'px' : '';
    ultima = '';
    arata();
  }
  function laCapat() { return scrollY + innerHeight >= document.scrollingElement.scrollHeight - 2; }
  function puncte() {
    var h = innerHeight, p = plan.getBoundingClientRect().top, r = sfarsit.getBoundingClientRect().top, q, unu;
    if (putin.matches) {
      q = p > h * 0.5 ? 0 : 6;
      unu = r < h * 0.7 || laCapat() ? 1 : 0;
    } else {
      q = p > opreste ? intre((h * 0.82 - p) / (h * 0.82 - opreste)) : 1 + 5 * (sta > 0 ? intre((opreste - p) / sta) : 1);
      unu = laCapat() ? 1 : intre((h * 0.62 - r) / (h * 0.1));
    }
    if (placute) { placute.style.setProperty('--aprins', unu.toFixed(2)); return; }
    if (unu) q = 6;
    var acum = q.toFixed(3) + ' ' + unu.toFixed(2);
    if (acum === ultima || !W || !H) return;
    ultima = acum;
    deseneaza(q, unu);
  }
  function verde() {
    var tot = document.scrollingElement.scrollHeight, max = tot - innerHeight, t = max > 0 ? intre(scrollY / max) : 1, y = scrollY, OPRIT = 0.4;
    var a = (text.firstElementChild.getBoundingClientRect().bottom + y) / tot, b = (sfarsit.getBoundingClientRect().top + y) / tot;
    var p = t < a ? OPRIT * t / a : t < b ? OPRIT : OPRIT + (1 - OPRIT) * (t - b) / (1 - b), lat = progres.clientWidth, plinul = lat * p, l = luciu.offsetWidth;
    plin.style.transform = 'translateX(' + (rtl * (p - 1) * 100).toFixed(3) + '%)';
    luciu.style.transform = 'translateX(' + (rtl * (lat - plinul - l + (p * 3 % 1) * (plinul + l))).toFixed(1) + 'px)';
  }
  var cadru = 0;
  function arata() {
    cadru = 0;
    if (html.dataset.style === '2009') verde();
    else puncte();
  }
  function cere() { if (!cadru) cadru = requestAnimationFrame(arata); }
  addEventListener('scroll', cere, { passive: true });
  addEventListener('resize', masoara);
  addEventListener('load', masoara);
  if (putin.addEventListener) putin.addEventListener('change', masoara);
  new MutationObserver(masoara).observe(html, { attributes: true, attributeFilter: ['data-style'] });
  masoara();
})();
