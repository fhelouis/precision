// FCP PRECISION 1.6 · vista per canale. Mono = una forma d'onda, stereo = corsie L e R, multicanale = una corsia per
// canale con l'etichetta (ordine di VIXER: L R C LFE Ls Rs Lrs Rrs Ltf Rtf Ltr Rtr; quad FL FR RR RL).
// Dati dal servizio (precisiond o plug-in):
//   loaded.layout / channelOrder      formato e ordine dei canali
//   peaksCh       [canale][colonna] = [min, max]   (loaded = prima, preview / auto = dopo); null = canale non ascoltato
//   spectrogramCh [canale] = spettrogramma ridotto (600 x 128), stesso formato di spectrogram; null = non ascoltato
//   scope.chPre / chPost [canale][96 bande] = spettro dal vivo di ogni canale (app e plug-in, ogni canale del bus)
// Selettore dei canali (CH.sel): 'all' = tutte le corsie (predefinito da due canali in su: stereo = L e R separati),
// 'mix' = vista di sempre sulla coppia frontale L/R, numero = un canale solo a tutta altezza.
// Forma d'onda: sempre a corsie ('mix' = tutte). Sonoro "Both": corsia divisa (prima sopra, dopo sotto) se alta almeno
// 56 px, altrimenti il dopo con il prima sovrapposto.
'use strict';

const CH = {
  layout: '', labels: [], frontOnly: false, bus: null,
  pin: null, pout: null,       // forme d'onda per canale, prima / dopo
  sgIn: null, sgOut: null,     // spettrogrammi per canale { meta, bytes, canvas } (null: canale mancante)
  liveIn: null, liveOut: null, // spettro dal vivo per canale, smussato
  sono: [],                    // sonogramma dal vivo per canale (canvas)
  sel: 'mix'
};
const CH_GAP = 3, CH_MIN = 18;  // spazio tra le corsie, altezza minima di una corsia (px)

const chN = () => CH.labels.length;
const chMulti = () => chN() > 2;
// Corsie da disegnare: null = vista di sempre (mix sulla coppia L/R)
function chLanes(view) {
  const n = chN(); if (n < 2) return null;
  if (typeof CH.sel === 'number' && CH.sel < n) return [CH.sel];
  if (CH.sel === 'all' || view === 'waveform') return [...Array(n).keys()];
  return null;
}
// Rettangoli delle corsie nell'area [top, top + ph]
function chRects(top, ph, n) {
  const gap = n > 8 ? 2 : CH_GAP, h = Math.max(CH_MIN, (ph - gap * (n - 1)) / n), out = [];
  for (let i = 0; i < n; i++) out.push({ y: top + i * (h + gap), h });
  return out;
}
function chSpectro(arr) {
  if (!Array.isArray(arr)) return null;
  return arr.map(sg => {
    if (!sg) return null;
    const s = { meta: sg, bytes: b64ToBytes(sg.data), canvas: document.createElement('canvas') };
    paintSpectrogram(s); return s;
  });
}
function chRepaint() { for (const set of [CH.sgIn, CH.sgOut]) for (const s of set || []) if (s) paintSpectrogram(s); }
function chDefaultSel() { return chN() >= 2 ? 'all' : 'mix'; }  // 08/12/2026: anche lo stereo a corsie (L e R), non il mix

// ---------- eventi del servizio (chiamata da app.js prima del resto)
function chOnEvent(ev) {
  switch (ev.type) {
    case 'hello':  // plug-in: formato del bus della traccia, prima di ascoltare
      if (ev.busLayout) {
        CH.bus = { layout: ev.busLayout, order: ev.busOrder || '' };
        if (!S.loaded) { CH.layout = ev.busLayout; CH.labels = CH.bus.order.split(/\s+/).filter(Boolean); CH.frontOnly = CH.labels.length > 2; CH.sel = chDefaultSel(); }
        setTimeout(chBuildUi, 0);  // dopo buildPanels (S.byId pronto)
      }
      break;
    case 'loaded': {
      const order = String(ev.channelOrder || '').trim();
      let labels = order ? order.split(/\s+/) : [];
      if (!labels.length) labels = ev.channels === 1 ? ['C'] : ['L', 'R'];
      CH.layout = ev.layout || (labels.length === 1 ? 'mono' : labels.length === 2 ? 'stereo' : labels.length + ' ch');
      CH.labels = labels; CH.frontOnly = !!ev.frontPairOnly;
      CH.pin = Array.isArray(ev.peaksCh) ? ev.peaksCh : null; CH.pout = null;
      CH.sgIn = chSpectro(ev.spectrogramCh); CH.sgOut = null;
      CH.liveIn = CH.liveOut = null; CH.sono = [];
      CH.sel = chDefaultSel();
      chBuildUi();
      break;
    }
    case 'preview': case 'auto':
      if (Array.isArray(ev.peaksCh)) CH.pout = ev.peaksCh;
      if (Array.isArray(ev.spectrogramCh)) CH.sgOut = chSpectro(ev.spectrogramCh);
      break;
    case 'scope':
      if (ev.chPre && ev.chPost && chN() >= 2) {
        const n = chN();
        const sm = (old, nu) => nu.slice(0, n).map((a, i) => smooth(old && old[i], a, 0.82));
        CH.liveIn = sm(CH.liveIn, ev.chPre); CH.liveOut = sm(CH.liveOut, ev.chPost);
        chSonoPush(V.source === 'pre' ? ev.chPre : ev.chPost);
      }
      break;
  }
}

// ---------- controlli: selettore dei canali, formato, trim per canale
function chBuildUi() {
  let sel = $('chSel');
  if (!sel) {
    const box = document.createElement('label'); box.className = 'chsel'; box.id = 'chSelBox';
    sel = document.createElement('select'); sel.id = 'chSel';
    sel.onchange = () => { const v = sel.value; CH.sel = /^\d+$/.test(v) ? Number(v) : v; dirty.display = true; };
    box.append(sel);
    // nella barra in basso: la barra in alto non va a capo a 1100 px (piu' altezza per le corsie)
    const st = document.querySelector('.dstatus'), fmt = document.createElement('span'); fmt.id = 'chFmt'; fmt.className = 'chfmt nolang';
    const tb = document.createElement('button'); tb.id = 'chTrimBtn'; tb.className = 'chtrimbtn';
    tb.onclick = () => { const p = $('chTrim'); p.hidden = !p.hidden; if (!p.hidden) chTrimSync(); };
    st.insertBefore(tb, st.firstChild); st.insertBefore(fmt, st.firstChild); st.insertBefore(box, st.firstChild);
    $('dcanvas').addEventListener('scroll', () => { dirty.display = true; });
    const pan = document.createElement('div'); pan.id = 'chTrim'; pan.className = 'chtrim'; pan.hidden = true;
    document.querySelector('.display').append(pan);
  }
  chRelang();
}
function chRelang() {
  const sel = $('chSel'); if (!sel) return;
  const n = chN(), cur = String(CH.sel);
  sel.innerHTML = '';
  const add = (v, t) => { const o = document.createElement('option'); o.value = v; o.textContent = t; sel.append(o); };
  if (n >= 2) {
    add('all', T('All channels'));
    add('mix', chMulti() ? T('Front L/R') : 'L+R');
    CH.labels.forEach((l, i) => add(String(i), l));
  }
  sel.value = cur; $('chSelBox').title = T('Channels to show');
  const fmt = $('chFmt');
  fmt.textContent = CH.labels.length ? CH.layout + ' · ' + CH.labels.join(' ') : CH.bus ? CH.bus.layout + ' · ' + CH.bus.order : '';
  fmt.title = T('Channel format of the track (VIXER order)');
  const tb = $('chTrimBtn'); tb.textContent = T('Channel trims'); tb.hidden = !chMulti();
  if (!chMulti()) $('chTrim').hidden = true;
  chTrimBuild();
  chRefresh();
}
// visibilita' secondo la vista (chiamata da refreshUI)
function chRefresh() {
  const box = $('chSelBox'); if (!box) return;
  const v = V.view, n = chN();
  box.hidden = n < 2 || !['spectrogram', 'waveform', 'sonogram', 'spectrum'].includes(v);
  const sel = $('chSel'), mix = sel && sel.querySelector('option[value="mix"]');
  if (mix) mix.hidden = v === 'waveform';  // la forma d'onda e' sempre a corsie
  if (sel && document.activeElement !== sel) sel.value = v === 'waveform' && CH.sel === 'mix' ? 'all' : String(CH.sel);
}
// Trim per canale (mcTrim1..12, ordine del formato) e LFE. mcLink e' riservato nel motore: non si mostra.
function chTrimBuild() {
  const pan = $('chTrim'); if (!pan) return;
  pan.innerHTML = '';
  if (!chMulti()) return;
  const head = document.createElement('div'); head.className = 'chtrim-h';
  head.innerHTML = `<b>${esc(T('Channel trims'))}</b><span>${esc(CH.layout)}</span>`;
  const x = document.createElement('button'); x.className = 'chtrim-x'; x.textContent = '×'; x.title = T('Close'); x.onclick = () => { pan.hidden = true; };
  head.append(x); pan.append(head);
  const grid = document.createElement('div'); grid.className = 'chtrim-g';
  CH.labels.forEach((l, i) => {
    const id = 'mcTrim' + (i + 1), info = S.byId[id]; if (!info) return;
    const row = document.createElement('label'); row.className = 'chtrim-r';
    const lab = document.createElement('span'); lab.className = 'chtrim-l nolang'; lab.textContent = l;
    const r = document.createElement('input'); r.type = 'range'; r.min = info.min; r.max = info.max; r.step = 0.1; r.dataset.p = id;
    const out = document.createElement('output'); out.className = 'chtrim-v';
    r.oninput = () => { setParam(id, Number(r.value)); out.textContent = sgn(Number(r.value), 1) + ' dB'; };
    r.ondblclick = () => { r.value = info.default != null ? info.default : 0; r.oninput(); };
    row.append(lab, r, out); grid.append(row);
  });
  pan.append(grid);
  if (CH.labels.includes('LFE') && S.byId.mcLfe) {
    const row = document.createElement('label'); row.className = 'chtrim-lfe';
    const cb = document.createElement('input'); cb.type = 'checkbox'; cb.id = 'chLfe';
    cb.onchange = () => setParam('mcLfe', cb.checked ? 1 : 0);
    row.append(cb, document.createTextNode(' ' + T('LFE through the full chain (off: trim and limiter only)')));
    pan.append(row);
  }
  const note = document.createElement('div'); note.className = 'chtrim-n';
  note.textContent = T('Level of each channel at the input, before the chain. Double click: 0 dB.');
  pan.append(note);
  chTrimSync();
}
function chTrimSync() {
  const pan = $('chTrim'); if (!pan) return;
  for (const r of pan.querySelectorAll('input[type=range]')) {
    const v = Number(S.params[r.dataset.p] || 0);
    if (document.activeElement !== r) r.value = v;
    r.nextSibling.textContent = sgn(v, 1) + ' dB';
  }
  const cb = $('chLfe'); if (cb) cb.checked = Number(S.params.mcLfe || 0) >= 0.5;
}

// Corsie che non stanno nel display (es. 12 canali a 1100 x 700): la tela si allunga e il display scorre in verticale
// (rotellina: scorre i canali; Ctrl/Cmd + rotellina: zoom nel tempo). L'asse del tempo resta in fondo alla parte visibile.
function chHasData(view) { return view === 'waveform' ? !!CH.pin : view === 'spectrogram' ? !!(CH.sgIn || CH.sgOut) : view === 'sonogram' ? true : false; }
function chNeed(n) { return 6 + AX_B + n * CH_MIN + (n - 1) * (n > 8 ? 2 : CH_GAP); }
function chFit() {
  const dc = $('dcanvas'), cv = $('display'); if (!dc || !cv) return;
  const lanes = (S.loaded || V.view === 'sonogram') && ['waveform', 'spectrogram', 'sonogram'].includes(V.view) ? chLanes(V.view) : null;  // il sonogramma e' dal vivo
  const need = lanes && lanes.length >= 2 && chHasData(V.view) ? chNeed(lanes.length) : 0;
  const scroll = need > dc.clientHeight + 0.5, want = scroll ? need + 'px' : '';
  dc.classList.toggle('chscroll', scroll);
  dc.closest('.display').classList.toggle('chscrolling', scroll);  // la riga d'aiuto lascia posto all'aiuto per lo scorrimento
  if (cv.style.height !== want) cv.style.height = want;
  if (!scroll && dc.scrollTop) dc.scrollTop = 0;
}
const chScrolling = () => { const dc = $('dcanvas'); return !!dc && dc.classList.contains('chscroll'); };
function chTimeAxis(g, left, top, pw, ph, w, a, b) {
  if (!chScrolling()) { drawTimeAxis(g, left, top, pw, ph, a, b); return; }
  const dc = $('dcanvas'), y = dc.scrollTop + dc.clientHeight - AX_B;
  g.fillStyle = css('--display'); g.fillRect(0, y, w, AX_B);
  drawTimeAxis(g, left, 0, pw, y, a, b);
}

// per le prove (tests/canali-vista.js): cosa e' stato disegnato
function chMark(view, lanes, rects, top, ph) {
  CH.lastDraw = { view, lanes: lanes.map(c => CH.labels[c]), h: rects.map(r => Math.round(r.h * 10) / 10), fits: rects.length ? rects[rects.length - 1].y + rects[rects.length - 1].h <= top + ph + 0.5 : true, scroll: chScrolling() };
}

// ---------- disegno: etichette delle corsie nel margine sinistro
function chLabel(g, i, left, r) {
  const t = CH.labels[i] || String(i + 1), fs = r.h < 22 ? 9 : 10;
  g.font = `700 ${fs}px Inter, sans-serif`; g.textAlign = 'right';
  const tw = g.measureText(t).width, y = r.y + Math.min(r.h / 2 + fs / 2 - 1, 12 + (r.h > 40 ? 2 : 0));
  g.fillStyle = 'rgba(0,0,0,.35)'; g.fillRect(left - tw - 10, y - fs, tw + 8, fs + 4);
  g.fillStyle = css('--text'); g.fillText(t, left - 6, y);
}
function chMissing(g, left, r, pw) {
  g.fillStyle = css('--axis'); g.font = '10px Inter, sans-serif'; g.textAlign = 'center';
  g.fillText(T(CH.frontOnly ? 'not listened: the plug-in records the front L/R pair' : 'no data'), left + pw / 2, r.y + r.h / 2 + 3);
}
// forma d'onda [min, max] di un canale nella finestra di tempo [a, b]
function chWave(g, pk, left, top, w, h, a, b, color) {
  const n = pk.length, mid = top + h / 2, i0 = a / S.dur * n, i1 = b / S.dur * n, k = h / 2 - 1;
  g.fillStyle = color; g.beginPath();
  for (let x = 0; x < w; x++) {
    const ia = Math.floor(i0 + (i1 - i0) * x / w), ib = Math.max(ia + 1, Math.floor(i0 + (i1 - i0) * (x + 1) / w));
    let lo = 0, hi = 0; for (let i = ia; i < ib && i < n; i++) { const p = pk[i]; if (p[0] < lo) lo = p[0]; if (p[1] > hi) hi = p[1]; }
    const y0 = mid - hi * k, y1 = mid - lo * k;
    g.rect(left + x, y0, 1, Math.max(1, y1 - y0));
  }
  g.fill();
}

// Forma d'onda a corsie. false: niente dati per canale (vista di sempre).
function chDrawWave(g, w, h) {
  const lanes = chLanes('waveform'); if (!lanes || !CH.pin) return false;
  const left = AX_L, top = 6, pw = w - left - 8, ph = h - top - AX_B;
  const [a, b] = timeWindow(S.dur), rects = chRects(top, ph, lanes.length);
  chMark('waveform', lanes, rects, top, ph);
  const pre = CH.pin, post = CH.pout, src = V.source;
  lanes.forEach((c, li) => {
    const r = rects[li], dpre = pre[c], dpost = post && post[c];
    g.fillStyle = css('--grid'); g.fillRect(left, r.y + r.h / 2, pw, 1);
    if (r.h >= 40) for (const db of [-6]) { const k = Math.pow(10, db / 20) * (r.h / 2 - 1); g.fillRect(left, r.y + r.h / 2 - k, pw, 1); g.fillRect(left, r.y + r.h / 2 + k, pw, 1); }
    if (li) { g.fillStyle = css('--line') || css('--grid'); g.fillRect(left, r.y - Math.ceil(CH_GAP / 2), pw, 1); }
    if (!dpre && !dpost) { chMissing(g, left, r, pw); chLabel(g, c, left, r); return; }
    if (src === 'pre' || !dpost) { if (dpre) chWave(g, dpre, left, r.y, pw, r.h, a, b, css('--wave-pre')); }
    else if (src === 'post') chWave(g, dpost, left, r.y, pw, r.h, a, b, css('--wave-post'));
    else if (r.h >= 56) {
      const hh = r.h / 2 - 1;
      if (dpre) chWave(g, dpre, left, r.y, pw, hh, a, b, css('--wave-pre'));
      chWave(g, dpost, left, r.y + hh + 2, pw, hh, a, b, css('--wave-post'));
    } else {
      chWave(g, dpost, left, r.y, pw, r.h, a, b, css('--wave-post-a'));
      if (dpre) chWave(g, dpre, left, r.y, pw, r.h, a, b, css('--wave-pre'));
    }
    chLabel(g, c, left, r);
  });
  drawPlayhead(g, left, top, pw, ph, a, b);
  chTimeAxis(g, left, top, pw, ph, w, a, b);
  chHover(g, left, top, pw, ph, lanes, rects, 'wave');
  return true;
}

// Spettrogramma a corsie
function chDrawSpectrogram(g, w, h) {
  const lanes = chLanes('spectrogram'); if (!lanes || !(CH.sgIn || CH.sgOut)) return false;
  const left = AX_L, top = 6, pw = w - left - 8, ph = h - top - AX_B;
  const [a, b] = timeWindow(S.dur), rects = chRects(top, ph, lanes.length);
  chMark('spectrogram', lanes, rects, top, ph);
  const one = (s, y, hh) => {
    if (!s) return;
    const sx = a / S.dur * s.meta.cols, sw = (b - a) / S.dur * s.meta.cols;
    g.imageSmoothingEnabled = true; g.imageSmoothingQuality = 'high';
    g.drawImage(s.canvas, sx, 0, Math.max(1, sw), s.meta.bands, left, y, pw, hh);
  };
  lanes.forEach((c, li) => {
    const r = rects[li], sIn = CH.sgIn && CH.sgIn[c], sOut = (CH.sgOut && CH.sgOut[c]) || null;
    g.fillStyle = '#07080b'; g.fillRect(left, r.y, pw, r.h);
    if (V.source === 'split') { one(sIn, r.y, r.h / 2 - 1); one(sOut || sIn, r.y + r.h / 2 + 1, r.h / 2 - 1); g.fillStyle = css('--display'); g.fillRect(left, r.y + r.h / 2 - 1, pw, 2); }
    else one(V.source === 'pre' ? sIn : (sOut || sIn), r.y, r.h);
    if (!sIn && !sOut) chMissing(g, left, r, pw);
    const pk = (V.source === 'pre' ? CH.pin : (CH.pout || CH.pin));
    if (V.blend > 0.01 && pk && pk[c] && V.source !== 'split') chWave(g, pk[c], left, r.y, pw, r.h, a, b, `rgba(255,255,255,${(V.blend * 0.6).toFixed(2)})`);
    chLabel(g, c, left, r);
    if (r.h >= 70) chFreqTicks(g, left, r.y, r.h, sIn || sOut);
  });
  drawPlayhead(g, left, top, pw, ph, a, b);
  chTimeAxis(g, left, top, pw, ph, w, a, b);
  chHover(g, left, top, pw, ph, lanes, rects, 'sg');
  return true;
}
function chFreqTicks(g, left, y, h, s) {
  const lo = s ? s.meta.minHz : 20, hi = s ? s.meta.maxHz : 20000;
  g.font = '9px Inter, sans-serif'; g.textAlign = 'right'; g.fillStyle = css('--axis');
  for (const f of [100, 1000, 10000]) { if (f < lo || f > hi) continue; const yy = fToY(f, y, h, lo, hi); if (yy > y + 22 && yy < y + h - 4) g.fillText(fLabel(f), left - 6, yy + 3); }
}

// Sonogramma dal vivo a corsie
function chSonoPush(frames) {
  const n = chN();
  for (let c = 0; c < n && c < frames.length; c++) {
    let s = CH.sono[c];
    if (!s) { s = CH.sono[c] = document.createElement('canvas'); s.width = 600; s.height = frames[c].length; }
    const g = s.getContext('2d'), fr = frames[c], img = g.createImageData(2, fr.length);
    g.drawImage(s, -2, 0);
    for (let b = 0; b < fr.length; b++) {
      const v = Math.max(0, Math.min(255, Math.round((fr[b] - V.floor) / -V.floor * 255))) * 3;
      for (let x = 0; x < 2; x++) { const o = ((fr.length - 1 - b) * 2 + x) * 4; img.data[o] = COLORMAP[v]; img.data[o + 1] = COLORMAP[v + 1]; img.data[o + 2] = COLORMAP[v + 2]; img.data[o + 3] = 255; }
    }
    g.putImageData(img, s.width - 2, 0);
  }
}
function chDrawSonogram(g, w, h) {
  const lanes = chLanes('sonogram'); if (!lanes) return false;
  const left = AX_L, top = 6, pw = w - left - 8, ph = h - top - AX_B, rects = chRects(top, ph, lanes.length);
  chMark('sonogram', lanes, rects, top, ph);
  lanes.forEach((c, li) => {
    const r = rects[li], s = CH.sono[c];
    g.fillStyle = '#07080b'; g.fillRect(left, r.y, pw, r.h);
    if (s) { g.imageSmoothingEnabled = true; g.drawImage(s, left, r.y, pw, r.h); }
    chLabel(g, c, left, r);
    if (r.h >= 70) chFreqTicks(g, left, r.y, r.h, null);
  });
  const dc = $('dcanvas'), vis0 = chScrolling() ? dc.scrollTop : 0, visH = chScrolling() ? dc.clientHeight : h, yb = vis0 + visH - AX_B;
  if (chScrolling()) { g.fillStyle = css('--display'); g.fillRect(0, yb, w, AX_B); }
  g.fillStyle = css('--axis'); g.textAlign = 'right'; g.font = '10px Inter, sans-serif';
  g.fillText(T('now'), left + pw, yb + 15); g.textAlign = 'left'; g.fillText('≈ ' + Math.round(300 * 0.033) + ' ' + T('s ago'), left, yb + 15);
  if (!S.playing) { g.fillStyle = 'rgba(0,0,0,.5)'; g.fillRect(left, top, pw, ph); g.fillStyle = '#ddd'; g.textAlign = 'center'; g.font = '13px Inter, sans-serif'; g.fillText(T('Start playback for the live sonogram'), left + pw / 2, vis0 + (visH - AX_B) / 2); }
  chHover(g, left, top, pw, ph, lanes, rects, 'live');
  return true;
}

// Analizzatore a piccoli multipli: una cella per canale (griglia), prima pieno e dopo a linea
function chDrawSpectrum(g, w, h) {
  const lanes = chLanes('spectrum'); if (!lanes || !(CH.liveOut || CH.liveIn)) return false;
  const n = lanes.length, rows = n <= 2 ? n : n <= 6 ? 2 : 3, cols = Math.ceil(n / rows);
  CH.lastDraw = { view: 'spectrum', lanes: lanes.map(c => CH.labels[c]), cells: [rows, cols] };
  const L0 = 30, T0 = 6, gw = w - L0 - 8, gh = h - T0 - 18, cw = (gw - (cols - 1) * 8) / cols, chh = (gh - (rows - 1) * 8) / rows, lo = -96;
  lanes.forEach((c, k) => {
    const x0 = L0 + (k % cols) * (cw + 8), y0 = T0 + Math.floor(k / cols) * (chh + 8);
    const y = db => y0 + chh * (Math.max(lo, Math.min(0, db)) / lo);
    g.fillStyle = css('--grid');
    for (let db = -24; db > lo; db -= 24) g.fillRect(x0, y(db), cw, 1);
    for (const f of [100, 1000, 10000]) g.fillRect(fToX(f, x0, cw), y0, 1, chh);
    g.strokeStyle = css('--grid'); g.strokeRect(x0 + .5, y0 + .5, cw - 1, chh - 1);
    const path = arr => { g.beginPath(); const m = arr.length; for (let i = 0; i < m; i++) { const xx = x0 + cw * (i + 0.5) / m; i ? g.lineTo(xx, y(arr[i])) : g.moveTo(xx, y(arr[i])); } };
    const pre = CH.liveIn && CH.liveIn[c], post = CH.liveOut && CH.liveOut[c];
    if (pre && V.source !== 'post') { path(pre); g.lineTo(x0 + cw, y0 + chh); g.lineTo(x0, y0 + chh); g.closePath(); g.fillStyle = css('--spec-pre'); g.fill(); }
    if (post && V.source !== 'pre') { path(post); g.strokeStyle = css('--signal'); g.lineWidth = 1.3; g.stroke(); }
    g.font = '700 10px Inter, sans-serif'; g.textAlign = 'left'; g.fillStyle = css('--text'); g.fillText(CH.labels[c] || '', x0 + 6, y0 + 13);
    if (chh >= 60) { g.font = '9px Inter, sans-serif'; g.fillStyle = css('--axis'); g.textAlign = 'center'; for (const f of [100, 1000, 10000]) g.fillText(fLabel(f), fToX(f, x0, cw), y0 + chh - 4); }
    if (k % cols === 0) { g.font = '9px Inter, sans-serif'; g.textAlign = 'right'; g.fillStyle = css('--axis'); for (let db = -24; db > lo; db -= 24) if (chh >= 50) g.fillText(db, x0 - 4, y(db) + 3); }
  });
  if (!S.playing) { g.fillStyle = css('--axis'); g.textAlign = 'center'; g.font = '13px Inter, sans-serif'; g.fillText(T('Start playback for the live spectrum'), w / 2, h - 4); }
  return true;
}

// nota per le viste che usano la coppia frontale (loudness, vettorscopio) e per le viste dal vivo nel plug-in
function chFrontNote(g, w, h) {
  if (!chMulti()) return;
  const live = ['sonogram', 'spectrum', 'stereo'].includes(V.view);
  const t = T(live && PLUGIN ? 'Front L/R pair (the plug-in analyses this pair)' : 'Front L/R pair');
  g.font = '600 10px Inter, sans-serif'; g.textAlign = 'right';
  const tw = g.measureText(t).width;
  // nel vettorscopio in alto a destra c'e' il titolo CORRELATION OVER TIME: la targhetta va in basso (09/12/2026)
  const y = V.view === 'stereo' && h ? h - 26 : 8;
  g.fillStyle = 'rgba(0,0,0,.45)'; g.fillRect(w - tw - 22, y, tw + 12, 16);
  g.fillStyle = css('--amber'); g.fillText(t, w - 16, y + 12);
}

// Lettura sotto il puntatore sulle corsie: canale, tempo, frequenza, livello
function chHover(g, left, top, w, h, lanes, rects, kind) {
  const p = V.hover; if (!p || p.x < left || p.x > left + w || p.y < top || p.y > top + h) { $('readout').textContent = chScrolling() ? T('wheel: scroll the channels · Ctrl/⌘ + wheel: zoom in time') : ''; return; }
  const li = rects.findIndex(r => p.y >= r.y && p.y <= r.y + r.h); if (li < 0) { $('readout').textContent = ''; return; }
  const r = rects[li], c = lanes[li];
  g.strokeStyle = 'rgba(255,255,255,.35)'; g.lineWidth = 1;
  g.beginPath(); g.moveTo(left, p.y + .5); g.lineTo(left + w, p.y + .5); g.moveTo(p.x + .5, r.y); g.lineTo(p.x + .5, r.y + r.h); g.stroke();
  let txt = (CH.labels[c] || '') + ' · ';
  if (kind === 'live') { $('readout').textContent = txt + fmtHz(yToF(p.y, r.y, r.h)); return; }
  const [a, b] = timeWindow(S.dur), t = a + (p.x - left) / w * (b - a);
  txt += fmtTime(t, true);
  if (kind === 'wave') {
    const isPost = V.source === 'post' || (V.source === 'split' && r.h >= 56 && p.y > r.y + r.h / 2);
    const pk = isPost && CH.pout ? CH.pout[c] : CH.pin && CH.pin[c];
    if (pk) { const i = Math.min(pk.length - 1, Math.floor(t / S.dur * pk.length)), m = Math.max(Math.abs(pk[i][0]), Math.abs(pk[i][1])); txt += ' · ' + (m > 0 ? num(20 * Math.log10(m), 1) : '−∞') + ' dBFS'; }
  } else {
    const split = V.source === 'split', isPost = split ? p.y > r.y + r.h / 2 : V.source !== 'pre';
    const y0 = split && isPost ? r.y + r.h / 2 + 1 : r.y, hh = split ? r.h / 2 - 1 : r.h;
    const s = (isPost ? CH.sgOut && CH.sgOut[c] : null) || (CH.sgIn && CH.sgIn[c]);
    if (s) {
      const f = yToF(p.y, y0, hh, s.meta.minHz, s.meta.maxHz);
      const col = Math.min(s.meta.cols - 1, Math.floor(t / S.dur * s.meta.cols)), bnd = Math.min(s.meta.bands - 1, Math.max(0, Math.floor((1 - (p.y - y0) / hh) * s.meta.bands)));
      txt += ' · ' + fmtHz(f) + ' · ' + num(s.meta.floorDb + s.bytes[col * s.meta.bands + bnd] / 255 * -s.meta.floorDb, 0) + ' dB' + (split ? ' (' + T(isPost ? 'after' : 'before') + ')' : '');
    }
  }
  $('readout').textContent = txt;
}
