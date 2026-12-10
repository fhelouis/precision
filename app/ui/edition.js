// FCP PRECISION Suite · edizioni del plugin (docs/beta/SUITE.md): la stessa interfaccia, ridotta al modulo o alla vista
// dell'edizione. Il nucleo manda in "hello" l'oggetto edition {key, name, kind, ui, onParam, version, params, latency};
// la madre non lo manda e questo file non cambia niente.
//   module  pannello del solo modulo + display dal vivo (spettro, sonogramma, stereo) + misuratori
//   meter   pagina dei misuratori: loudness M/S/I con reset, LRA, PLR, massimi, true peak per canale, correlazione,
//           immagine stereo, storia del loudness; colonna dei livelli per canale (peak, RMS, hold)
//   viewer  una sola vista a tutta finestra: spettro, spettrogramma lungo, sonogramma, forma d'onda, loudness, stereo
// Le classi stanno su <html> (body.className lo riscrive app.js a ogni cambio di tema).
'use strict';

Object.assign(IT, {
  'Reset': 'Azzera', 'Reset the integrated loudness, the maxima and the history': "Azzera loudness integrato, massimi e storia",
  'Max momentary': 'Momentary max', 'Max short-term': 'Short-term max', 'True peak max': 'True peak max', 'Loudness range': 'Loudness range',
  'True peak per channel': 'True peak per canale', 'Loudness history': 'Storia del loudness', 'measured': 'misurati',
  'Play the track in the DAW': 'Fai suonare il brano nella DAW', 'now': 'adesso', 's ago': 's fa', 'min ago': 'min fa',
  'In — module on / off (the DAW sees it as bypass)': 'In — modulo acceso / spento (per la DAW è il bypass)',
  'Peak to loudness ratio: maximum true peak minus integrated loudness': 'Peak to loudness ratio: true peak massimo meno loudness integrato',
  'Integrated': 'Integrated', 'integrated': 'integrato', 'momentary': 'momentary', 'short-term': 'short-term',
  'Live spectrogram: the last minute, newest on the right': "Spettrogramma dal vivo: l'ultimo minuto, il più recente a destra",
  'Live waveform: the last 10 seconds of every channel': "Forma d'onda dal vivo: gli ultimi 10 secondi di ogni canale",
  'Latency': 'Latenza', 'samples': 'campioni'
});
for (const s of ['PLR', 'LRA', 'True peak max', 'Max momentary', 'Max short-term', 'Loudness range', 'Integrated']) KEEP_EN.add(s);

const ED = {
  info: null, suite: null,
  loud: [],            // storia del loudness: [secondi, momentary, short-term]
  t0: 0,
  sg: [], sgBands: 0,  // spettrogramma lungo: una tela per corsia
  wave: [],            // forma d'onda: per canale, colonne [min, max]
  tpMax: []            // true peak massimo per canale (dBTP)
};
const ED_SG_COLS = 1800;      // 60 s a ~30 eventi al secondo
const ED_WAVE_COLS = 4800;    // 10 s: 16 colonne per evento
const ED_VIEW = { spectrum: 'spectrum', spectrogram: 'edSpectrogram', sonogram: 'sonogram', waveform: 'edWave', loudness: 'edLoud', stereo: 'stereo', meter: 'edMeter' };
const ED_CUSTOM = { edSpectrogram: edDrawSpectrogram, edWave: edDrawWave, edLoud: edDrawLoud, edMeter: edDrawMeter };
const ED_MODULE_VIEWS = ['spectrum', 'sonogram', 'stereo'];
const edOn = () => !!ED.info;
const edKind = () => ED.info ? ED.info.kind : 'mother';
const edShort = () => ED.info ? String(ED.info.name).replace(/^PRECISION\s+/, '') : '';

// ---------- eventi del nucleo (chiamata da onServiceEvent prima del suo switch)
function edOnEvent(ev) {
  if (ev.type === 'hello') {
    if (!ev.edition || ev.edition.kind === 'mother') return;
    ED.info = ev.edition; ED.t0 = performance.now();
    edSetup();
    setTimeout(edAfterHello, 0);  // dopo buildPanels (app.js)
    return;
  }
  if (!ED.info) return;
  if (ev.type === 'meters') {
    S.playing = true;  // nel plugin i misuratori arrivano solo con l'audio della DAW
    const su = ev.suite || null; ED.suite = su;
    const t = (performance.now() - ED.t0) / 1000;
    ED.loud.push([t, ev.momentary, ev.shortTerm]);
    while (ED.loud.length && t - ED.loud[0][0] > 1200) ED.loud.shift();  // 20 minuti
    if (su) {
      $('mI').textContent = su.integrated > -70 ? num(su.integrated, 1) : '–';
      (su.chTp || []).forEach((v, i) => { ED.tpMax[i] = Math.max(ED.tpMax[i] == null ? -200 : ED.tpMax[i], v); });
      if (su.wave) edPushWave(su.wave);
    }
    return;
  }
  if (ev.type === 'scope' && ED.info.ui === 'spectrogram') edPushSpectrogram(ev);
}

function edSetup() {
  const k = ED.info.kind, root = document.documentElement;
  root.classList.add('edition', 'ed-' + k, 'ed-' + ED.info.key, 'edui-' + ED.info.ui);
  document.title = ED.info.name;
  const pw = document.querySelector('.brand .pword');
  if (pw && !pw.querySelector('.edname')) {
    const n = document.createElement('b'); n.className = 'edname nolang'; n.textContent = edShort();
    pw.insertBefore(n, pw.querySelector('small'));
  }
  $('brand').title = ED.info.name + ' · ' + T('About PRECISION and license');
  // 09/12/2026: targa col nome del plugin al centro della barra in alto (la scritta nel logo da sola non si notava)
  const hd = document.querySelector('header');
  if (hd && !hd.querySelector('.edplate')) {
    const pl = document.createElement('div'); pl.className = 'edplate nolang';
    const b = document.createElement('b'); b.textContent = edShort(); const sm = document.createElement('small'); sm.textContent = 'PRECISION SUITE';
    pl.append(b, sm); hd.append(pl);
  }
  // colonna dei misuratori: livelli, loudness, correlazione e immagine stereo restano; analisi del file, bilanciamento
  // tonale ed export sono della PRECISION completa
  // nelle edizioni non c'e' un "master": il riquadro dice solo Integrated / Integrato
  { const sm = $('mI') && $('mI').parentElement.querySelector('small'); if (sm) { sm.classList.add('nolang'); sm.textContent = T('Integrated'); } }
  const hide = e => e && e.classList.add('edhide');
  for (const id of ['anTable', 'balance']) { const e = $(id); if (e) { hide(e); hide(e.previousElementSibling); } }
  hide(document.querySelector('.ballegend')); hide($('expTitle')); hide(document.querySelector('aside .export')); hide(document.querySelector('.lufsbar'));
  // la guida rapida descrive la PRECISION completa: nelle edizioni non parte da sola
  if (typeof showGuide === 'function') showGuide = function () {};
  // viste: moduli con spettro, sonogramma e stereo dal vivo; Meter e viste con la loro pagina
  for (const b of document.querySelectorAll('#views button')) b.classList.toggle('edoff', k !== 'module' || !ED_MODULE_VIEWS.includes(b.dataset.view));
  if (k === 'module') { if (!ED_MODULE_VIEWS.includes(V.view)) V.view = 'spectrum'; }
  else V.view = ED_VIEW[ED.info.ui] || 'spectrum';
  if (k !== 'module') V.source = 'post';
  // Azzera (integrato, massimi, storia) per Meter, Loudness e le viste a scorrimento
  if (k !== 'module' && !$('edReset')) {
    const b = document.createElement('button'); b.className = 'ghost small'; b.id = 'edReset'; b.textContent = 'Reset';
    b.title = 'Reset the integrated loudness, the maxima and the history';
    b.onclick = edReset;
    document.querySelector('.dtools').append(b);
  }
  // interruttore In nell'intestazione per i moduli senza LED sul pannello (EQ, M/S EQ, Limiter)
  if (k === 'module' && ED.info.onParam && !$('edPower')) {
    const b = document.createElement('button'); b.className = 'edpower'; b.id = 'edPower'; b.hidden = true;
    b.innerHTML = '<i></i><span>In</span>'; b.title = 'In — module on / off (the DAW sees it as bypass)';
    b.onclick = () => { const id = ED.info.onParam, info = S.byId[id], on = edModOn(); setParam(id, on ? (info && info.max >= 2 ? 2 : 0) : 1); };
    document.querySelector('.hright').prepend(b);
  }
  applyLang(document.querySelector('header')); applyLang(document.querySelector('.dbar'));
}
function edModOn() { const v = S.params[ED.info.onParam]; return Math.round(v || 0) === 1; }
function edAfterHello() {
  if (edKind() === 'module') {
    selectMod(ED.info.ui);
    const pm = document.querySelector('.pmod:not([hidden])');
    const b = $('edPower'); if (b) b.hidden = !!(pm && pm.querySelector('.hw-power'));
  }
  refreshUI();
}
function edReset() {
  P.send({ cmd: 'resetMeters' });
  ED.loud = []; ED.tpMax = []; ED.t0 = performance.now(); ED.sg = []; ED.wave = [];
  if (V.corrHist) V.corrHist.length = 0;
  $('mTP').textContent = '–'; $('mI').textContent = '–';
  dirty.display = true;
}

// refreshUI (app.js) e poi le correzioni dell'edizione
const edBaseRefresh = refreshUI;
refreshUI = function () {
  edBaseRefresh();
  if (!ED.info) return;
  const custom = !!ED_CUSTOM[V.view];
  document.querySelectorAll('#views button').forEach(b => b.classList.toggle('sel', b.dataset.view === V.view));
  $('blendBox').hidden = true;
  $('floorBox').hidden = !(V.view === 'sonogram' || V.view === 'edSpectrogram');
  $('btnZoomOut').hidden = true;
  $('source').hidden = edKind() !== 'module' || V.view === 'stereo';
  $('mI').textContent = ED.suite && ED.suite.integrated > -70 ? num(ED.suite.integrated, 1) : '–';
  const b = $('edPower'); if (b && ED.info.onParam) { const on = edModOn(); b.classList.toggle('on', on); b.setAttribute('aria-pressed', String(on)); }
  if (custom) $('displayEmpty').hidden = true;
};
// display: le pagine dell'edizione, altrimenti le viste di sempre
const edBaseDraw = drawDisplay;
drawDisplay = function () {
  if (!ED.info || !ED_CUSTOM[V.view]) return edBaseDraw();
  const cv = $('display'); if (!cv) return;
  $('displayEmpty').hidden = true;
  const { g, w, h } = fitCanvas(cv);
  g.clearRect(0, 0, w, h); g.fillStyle = css('--display'); g.fillRect(0, 0, w, h);
  ED_CUSTOM[V.view](g, w, h);
};
// i tasti 1-6 scelgono le viste della PRECISION completa: nelle edizioni solo quelle che ci sono
window.addEventListener('keydown', e => {
  if (!ED.info || !/^[1-6]$/.test(e.key) || e.metaKey) return;
  const v = ['spectrogram', 'waveform', 'sonogram', 'spectrum', 'loudness', 'stereo'][e.key - 1];
  if (edKind() !== 'module' || !ED_MODULE_VIEWS.includes(v)) e.stopImmediatePropagation();
}, true);

// ---------- disegni comuni
function edWaiting(g, x, y) {
  if (S.meters) return;
  g.fillStyle = css('--axis'); g.textAlign = 'center'; g.font = '13px Inter, sans-serif'; g.fillText(T('Play the track in the DAW'), x, y);
}
function edAgo(sec) { return sec >= 120 ? Math.round(sec / 60) + ' ' + T('min ago') : Math.round(sec) + ' ' + T('s ago'); }
function edLanes() {  // corsie: canali del bus (stereo: L e R) o la sola coppia frontale
  const n = typeof chN === 'function' ? chN() : 0;
  return n >= 2 && CH.sel === 'all' ? CH.labels.slice() : null;
}

// ---------- spettrogramma lungo dal vivo (PRECISION Spectrogram)
function edPushSpectrogram(ev) {
  const lanes = edLanes(), frames = lanes && ev.chPost ? ev.chPost.slice(0, lanes.length) : [ev.post];
  if (!frames.length || !frames[0]) return;
  if (ED.sg.length !== frames.length || ED.sgBands !== frames[0].length) {
    ED.sgBands = frames[0].length;
    ED.sg = frames.map(() => { const c = document.createElement('canvas'); c.width = ED_SG_COLS; c.height = ED.sgBands; const x = c.getContext('2d'); x.fillStyle = '#07080b'; x.fillRect(0, 0, c.width, c.height); return c; });
  }
  frames.forEach((fr, i) => {
    const s = ED.sg[i], g = s.getContext('2d');
    g.drawImage(s, -1, 0);
    const img = g.createImageData(1, fr.length);
    for (let b = 0; b < fr.length; b++) {
      const v = Math.max(0, Math.min(255, Math.round((fr[b] - V.floor) / -V.floor * 255))) * 3, o = (fr.length - 1 - b) * 4;
      img.data[o] = COLORMAP[v]; img.data[o + 1] = COLORMAP[v + 1]; img.data[o + 2] = COLORMAP[v + 2]; img.data[o + 3] = 255;
    }
    g.putImageData(img, s.width - 1, 0);
  });
  dirty.display = true;
}
function edDrawSpectrogram(g, w, h) {
  const left = AX_L, top = 6, pw = w - left - 8, ph = h - top - AX_B;
  const n = Math.max(1, ED.sg.length), labels = edLanes();
  const rects = n > 1 ? chRects(top, ph, n) : [{ y: top, h: ph }];
  g.imageSmoothingEnabled = true;
  rects.forEach((r, i) => {
    g.fillStyle = '#07080b'; g.fillRect(left, r.y, pw, r.h);
    if (ED.sg[i]) g.drawImage(ED.sg[i], left, r.y, pw, r.h);
    if (r.h >= 60) drawFreqAxis(g, left, r.y, r.h, 20, 20000, false, pw);
    if (labels && n > 1) { g.fillStyle = 'rgba(0,0,0,.55)'; g.fillRect(left + 4, r.y + 3, 34, 14); g.fillStyle = '#fff'; g.font = '700 9px Inter, sans-serif'; g.textAlign = 'left'; g.fillText(labels[i] || '', left + 9, r.y + 13); }
  });
  edTimeAxis(g, left, top + ph, pw, 60);
  edWaiting(g, left + pw / 2, top + ph / 2);
}
function edTimeAxis(g, left, y, pw, seconds) {
  g.fillStyle = css('--axis'); g.font = '10px Inter, sans-serif';
  const step = seconds > 30 ? 10 : 2;
  for (let s = 0; s <= seconds; s += step) {
    const x = left + pw - s / seconds * pw; g.fillStyle = css('--grid'); g.fillRect(x, y - 3, 1, 3);
    g.fillStyle = css('--axis'); g.textAlign = s === 0 ? 'right' : s === seconds ? 'left' : 'center';
    g.fillText(s === 0 ? T('now') : '−' + s + ' s', x, y + 14);
  }
}

// ---------- forma d'onda dal vivo (PRECISION Waveform): suite.wave = {n, ch: [[min,max ×16], ...]}
function edPushWave(wv) {
  const ch = wv.ch || [];
  if (ED.wave.length !== ch.length) ED.wave = ch.map(() => []);
  ch.forEach((a, c) => {
    const col = ED.wave[c];
    for (let i = 0; i + 1 < a.length; i += 2) col.push([a[i], a[i + 1]]);
    if (col.length > ED_WAVE_COLS) col.splice(0, col.length - ED_WAVE_COLS);
  });
  dirty.display = true;
}
function edDrawWave(g, w, h) {
  const left = AX_L, top = 6, pw = w - left - 8, ph = h - top - AX_B;
  const n = Math.max(1, ED.wave.length);
  const labels = n === 2 ? ['L', 'R'] : (CH.labels.length === n ? CH.labels : [...Array(n)].map((_, i) => String(i + 1)));
  const rects = n > 1 ? chRects(top, ph, n) : [{ y: top, h: ph }];
  rects.forEach((r, c) => {
    g.fillStyle = css('--panel2') || '#111'; g.globalAlpha = 0.35; g.fillRect(left, r.y, pw, r.h); g.globalAlpha = 1;
    const mid = r.y + r.h / 2, amp = r.h / 2 - 1;
    g.fillStyle = css('--grid'); g.fillRect(left, mid, pw, 1);
    const col = ED.wave[c] || [];
    g.fillStyle = css('--signal');
    for (let x = 0; x < pw; x++) {
      const a = Math.floor(ED_WAVE_COLS - (pw - x) / pw * ED_WAVE_COLS) - (ED_WAVE_COLS - col.length);
      const b = Math.floor(ED_WAVE_COLS - (pw - x - 1) / pw * ED_WAVE_COLS) - (ED_WAVE_COLS - col.length);
      if (b <= 0) continue;
      let lo = 0, hi = 0; for (let k = Math.max(0, a); k < Math.min(col.length, Math.max(b, a + 1)); k++) { lo = Math.min(lo, col[k][0]); hi = Math.max(hi, col[k][1]); }
      const y1 = mid - Math.min(1, hi) * amp, y2 = mid - Math.max(-1, lo) * amp;
      g.fillRect(left + x, y1, 1, Math.max(1, y2 - y1));
      if (hi >= 1 || lo <= -1) { g.fillStyle = css('--red') || '#e5484d'; g.fillRect(left + x, r.y, 1, 2); g.fillStyle = css('--signal'); }
    }
    g.fillStyle = 'rgba(0,0,0,.55)'; g.fillRect(left + 4, r.y + 3, 34, 14); g.fillStyle = '#fff'; g.font = '700 9px Inter, sans-serif'; g.textAlign = 'left'; g.fillText(labels[c] || '', left + 9, r.y + 13);
  });
  g.fillStyle = css('--axis'); g.font = '10px Inter, sans-serif'; g.textAlign = 'right';
  g.fillText('0 dBFS', left - 4, top + 8);
  edTimeAxis(g, left, top + ph, pw, 10);
  edWaiting(g, left + pw / 2, top + ph / 2);
}

// ---------- loudness dal vivo (PRECISION Loudness e storia del Meter)
function edLoudGraph(g, left, top, pw, ph, compact) {
  const lo = -40, hi = 0, y = v => top + ph * (1 - (Math.max(lo, Math.min(hi, v)) - lo) / (hi - lo));
  const now = ED.loud.length ? ED.loud[ED.loud.length - 1][0] : 0;
  const span = now > 600 ? 1200 : now > 300 ? 600 : now > 60 ? 300 : 60;
  g.font = '10px Inter, sans-serif'; g.textAlign = 'right';
  for (let v = hi; v >= lo; v -= compact ? 10 : 5) { g.fillStyle = css('--grid'); g.fillRect(left, y(v), pw, 1); g.fillStyle = css('--axis'); g.fillText(v, left - 5, y(v) + 3); }
  const line = (k, color, width) => {
    g.beginPath(); let on = false;
    for (const p of ED.loud) {
      const v = p[k]; if (v == null || !isFinite(v) || v < -70) { on = false; continue; }
      const x = left + pw - (now - p[0]) / span * pw; if (x < left) continue;
      on ? g.lineTo(x, y(v)) : (g.moveTo(x, y(v)), on = true);
    }
    g.strokeStyle = color; g.lineWidth = width; g.stroke();
  };
  line(1, css('--spec-post-line'), 1);
  line(2, css('--signal'), 2);
  const I = ED.suite && ED.suite.integrated > -70 ? ED.suite.integrated : null;
  if (I != null) { g.strokeStyle = css('--amber'); g.setLineDash([6, 4]); g.beginPath(); g.moveTo(left, y(I)); g.lineTo(left + pw, y(I)); g.stroke(); g.setLineDash([]); }
  g.textAlign = 'left';
  const leg = [[css('--signal'), T('short-term')], [css('--spec-post-line'), T('momentary')], [css('--amber'), T('integrated')]];
  leg.forEach(([c, t], i) => { g.fillStyle = c; g.fillRect(left + 8 + i * 92, top + 6, 14, 3); g.fillStyle = css('--axis'); g.fillText(t, left + 26 + i * 92, top + 10); });
  // asse del tempo
  g.textAlign = 'center';
  const step = span / 6;
  for (let k = 0; k <= 6; k++) { const s = k * step, x = left + pw - s / span * pw; g.fillStyle = css('--axis'); g.textAlign = k === 0 ? 'right' : k === 6 ? 'left' : 'center'; g.fillText(k === 0 ? T('now') : '−' + (s >= 120 ? Math.round(s / 60) + ' min' : Math.round(s) + ' s'), x, top + ph + 14); }
}
function edNumbers() {
  const su = ED.suite || {}, m = S.meters || {};
  const f = (v, d = 1) => v != null && isFinite(v) && v > -70 ? num(v, d) : '–';
  // il massimo del tile e' lo stesso dei riquadri per canale (mai piu' basso di uno di loro)
  const tp = Math.max(m.truePeak != null && isFinite(m.truePeak) ? m.truePeak : -200, ...ED.tpMax.filter(v => v != null));
  return [
    ['Momentary', f(m.momentary), 'LUFS'], ['Short-term', f(m.shortTerm), 'LUFS'], ['Integrated', f(su.integrated), 'LUFS'],
    ['Loudness range', su.seconds > 3 ? num(su.lra, 1) : '–', 'LU'], ['True peak max', tp > -90 ? num(tp, 1) : '–', 'dBTP'],
    ['PLR', su.plr > -100 && su.integrated > -70 ? num(su.plr, 1) : '–', 'LU'], ['Max momentary', f(su.mMax), 'LUFS'], ['Max short-term', f(su.sMax), 'LUFS']
  ];
}
function edTiles(g, x, y, w, h, cols) {
  const nums = edNumbers(), rows = Math.ceil(nums.length / cols), tw = (w - (cols - 1) * 8) / cols, th = (h - (rows - 1) * 8) / rows;
  nums.forEach(([label, v, unit], i) => {
    const tx = x + (i % cols) * (tw + 8), ty = y + Math.floor(i / cols) * (th + 8);
    g.fillStyle = css('--panel2'); g.fillRect(tx, ty, tw, th);
    g.fillStyle = css('--faint') || css('--axis'); g.font = '600 9px Inter, sans-serif'; g.textAlign = 'left';
    g.fillText(T(label).toUpperCase(), tx + 8, ty + 14);
    const big = Math.max(12, Math.min(30, th * 0.42, tw / 5.2));
    g.fillStyle = label === 'True peak max' && S.meters && S.meters.truePeak > -1 ? (css('--red') || '#e5484d') : css('--text');
    g.font = '600 ' + big + 'px Inter, sans-serif'; g.fillText(v, tx + 8, ty + 14 + big + 2);
    g.fillStyle = css('--axis'); g.font = '10px Inter, sans-serif'; g.textAlign = 'right'; g.fillText(unit, tx + tw - 8, ty + th - 7);
  });
}
function edDrawLoud(g, w, h) {
  const narrow = w < 640, tilesH = Math.min(150, Math.max(96, h * 0.3)) * (narrow || w <= 1000 ? 1 : 0.55);
  edTiles(g, 10, 8, w - 20, tilesH, narrow || w <= 1000 ? 4 : 8);
  const top = tilesH + 22, left = AX_L;
  edLoudGraph(g, left, top, w - left - 12, h - top - AX_B, false);
  edWaiting(g, w / 2, top + (h - top) / 2);
}

// ---------- pagina del Meter
function edDrawMeter(g, w, h) {
  const pad = 10, wide = w >= 760;
  const rightW = wide ? Math.min(300, Math.max(200, w * 0.3)) : 0;
  const lw = w - pad * 2 - (rightW ? rightW + pad : 0);
  const tilesH = Math.min(160, Math.max(100, h * 0.32));
  edTiles(g, pad, pad, lw, tilesH, 4);
  // true peak per canale
  let y = pad + tilesH + 12;
  const tp = (ED.suite && ED.suite.chTp) || [], n = tp.length;
  const labels = n === 2 ? ['L', 'R'] : (CH.labels.length === n ? CH.labels : [...Array(n)].map((_, i) => String(i + 1)));
  g.fillStyle = css('--axis'); g.font = '600 9px Inter, sans-serif'; g.textAlign = 'left'; g.fillText(T('True peak per channel').toUpperCase() + ' (dBTP)', pad, y + 8);
  y += 14;
  const cw = n ? Math.min(90, (lw - (n - 1) * 4) / n) : 0;
  for (let i = 0; i < n; i++) {
    const x = pad + i * (cw + 4), v = tp[i], mx = ED.tpMax[i];
    g.fillStyle = css('--panel2'); g.fillRect(x, y, cw, 34);
    g.fillStyle = css('--axis'); g.font = '700 9px Inter, sans-serif'; g.textAlign = 'left'; g.fillText(labels[i] || '', x + 5, y + 12);
    g.fillStyle = mx > -1 ? (css('--red') || '#e5484d') : css('--text'); g.font = '600 13px Inter, sans-serif'; g.textAlign = 'right';
    g.fillText(mx > -200 ? num(mx, 1) : '–', x + cw - 5, y + 27);
    g.fillStyle = css('--axis'); g.font = '9px Inter, sans-serif'; g.fillText(v > -200 ? num(v, 1) : '', x + cw - 5, y + 12);
  }
  y += 48;
  // storia del loudness
  const gh = h - y - AX_B;
  if (gh > 60) {
    g.fillStyle = css('--axis'); g.font = '600 9px Inter, sans-serif'; g.textAlign = 'left'; g.fillText(T('Loudness history').toUpperCase(), pad, y - 2);
    edLoudGraph(g, pad + 34, y + 6, lw - 34, gh - 6, true);
  }
  // a destra: vettorscopio e correlazione
  if (rightW) {
    const x0 = w - pad - rightW, size = Math.min(rightW, h - 90);
    edScope(g, x0 + rightW / 2, pad + size / 2, size);
    const cy = pad + size + 18;
    g.fillStyle = css('--axis'); g.font = '600 9px Inter, sans-serif'; g.textAlign = 'left'; g.fillText(T('Correlation').toUpperCase(), x0, cy);
    const c = V.corrHist && V.corrHist.length ? V.corrHist[V.corrHist.length - 1] : null;
    g.fillStyle = css('--panel2'); g.fillRect(x0, cy + 8, rightW, 10);
    g.fillStyle = css('--grid'); g.fillRect(x0 + rightW / 2, cy + 6, 1, 14);
    if (c != null) { g.fillStyle = c < 0 ? (css('--red') || '#e5484d') : css('--signal'); g.fillRect(x0 + (c + 1) / 2 * rightW - 3, cy + 6, 6, 14); }
    g.fillStyle = css('--axis'); g.font = '10px Inter, sans-serif'; g.textAlign = 'left'; g.fillText('−1', x0, cy + 32); g.textAlign = 'center'; g.fillText(c == null ? '0' : num(c, 2), x0 + rightW / 2, cy + 32); g.textAlign = 'right'; g.fillText('+1', x0 + rightW, cy + 32);
  }
  edWaiting(g, pad + lw / 2, pad + tilesH / 2);
}
function edScope(g, cx, cy, size) {
  const r = size / 2;
  g.strokeStyle = css('--grid'); g.lineWidth = 1;
  g.beginPath(); g.arc(cx, cy, r, 0, Math.PI * 2); g.stroke();
  g.beginPath(); g.moveTo(cx - r, cy); g.lineTo(cx + r, cy); g.moveTo(cx, cy - r); g.lineTo(cx, cy + r); g.stroke();
  g.fillStyle = css('--axis'); g.font = '10px Inter, sans-serif'; g.textAlign = 'center'; g.fillText('M', cx, cy - r + 12);
  const pts = V.vs || [], k = r * 0.9; g.fillStyle = css('--vs-dot');
  for (let i = 0; i + 1 < pts.length; i += 2) { const l = pts[i], rr = pts[i + 1], m = (l + rr) * Math.SQRT1_2, s = (l - rr) * Math.SQRT1_2; g.fillRect(cx - s * k, cy - m * k, 1.6, 1.6); }
}

// gancio per le prove (tests/suite-ui.js)
window.__edition = () => ({ info: ED.info, view: V.view, mod: S.mod, loud: ED.loud.length, sg: ED.sg.length, wave: ED.wave.map(c => c.length), tpMax: ED.tpMax.slice(), suite: ED.suite });
