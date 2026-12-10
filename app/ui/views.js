// FCP PRECISION · viste del display: spettrogramma, forma d'onda, sonogramma, spettro, loudness, stereo.
'use strict';

const V = {
  view: 'spectrogram', source: 'post',      // pre | post | split
  blend: 0.35,                               // forma d'onda sopra lo spettrogramma (0 = solo spettrogramma)
  floor: -100,                               // gamma dinamica dello spettrogramma (dB)
  t0: 0, t1: 0,                              // finestra di tempo visibile (zoom)
  hover: null,
  sgPre: null, sgPost: null,                 // { meta, bytes, canvas }
  sono: null, sonoSrc: 'post',
  live: null, livePre: null, holdPost: null,  // spettro dal vivo (dB per banda, smussato)
  vs: [], corrHist: [],
  liveLoud: []                               // momentaneo durante l'ascolto: [t, lufs]
};
const AX_L = 44, AX_B = 20;  // margini per gli assi

function setSpectrogram(which, sg) {
  if (!sg) { V[which] = null; return; }
  V[which] = { meta: sg, bytes: b64ToBytes(sg.data), canvas: document.createElement('canvas') };
  paintSpectrogram(V[which]);
}
// Immagine colonne x bande con la mappa colori e la gamma dinamica scelta
function paintSpectrogram(s) {
  const { cols, bands, floorDb } = s.meta, cv = s.canvas;
  cv.width = cols; cv.height = bands;
  const g = cv.getContext('2d'), img = g.createImageData(cols, bands), px = img.data;
  const lo = V.floor, scale = 255 / -lo;
  const lut = new Uint8Array(256);
  for (let v = 0; v < 256; v++) { const db = floorDb + v / 255 * -floorDb; lut[v] = Math.max(0, Math.min(255, Math.round((db - lo) * scale))); }
  for (let c = 0; c < cols; c++) for (let b = 0; b < bands; b++) {
    const k = lut[s.bytes[c * bands + b]] * 3, o = ((bands - 1 - b) * cols + c) * 4;
    px[o] = COLORMAP[k]; px[o + 1] = COLORMAP[k + 1]; px[o + 2] = COLORMAP[k + 2]; px[o + 3] = 255;
  }
  g.putImageData(img, 0, 0);
}
function repaintSpectrograms() { if (V.sgPre) paintSpectrogram(V.sgPre); if (V.sgPost) paintSpectrogram(V.sgPost); if (typeof chRepaint === 'function') chRepaint(); }

const fToY = (f, top, h, minHz = 20, maxHz = 20000) => top + h * (1 - Math.log(f / minHz) / Math.log(maxHz / minHz));
const yToF = (y, top, h, minHz = 20, maxHz = 20000) => minHz * Math.pow(maxHz / minHz, 1 - (y - top) / h);
const fToX = (f, left, w) => left + w * Math.log(f / 20) / Math.log(1000);
const xToF = (x, left, w) => 20 * Math.pow(1000, (x - left) / w);

function timeWindow(dur) {
  if (!(V.t1 > V.t0) || V.t1 > dur + 1e-6) { V.t0 = 0; V.t1 = dur; }
  return [V.t0, V.t1];
}
function zoomAt(frac, factor, dur) {
  const [a, b] = timeWindow(dur), span = b - a, c = a + span * frac;
  let ns = Math.max(0.25, Math.min(dur, span * factor));
  let na = c - ns * frac; na = Math.max(0, Math.min(dur - ns, na));
  V.t0 = na; V.t1 = na + ns;
}
function pan(frac, dur) {
  const [a, b] = timeWindow(dur), span = b - a;
  let na = Math.max(0, Math.min(dur - span, a + span * frac));
  V.t0 = na; V.t1 = na + span;
}

function drawTimeAxis(g, left, top, w, h, a, b) {
  g.fillStyle = css('--axis'); g.font = '10px Inter, sans-serif'; g.textAlign = 'center';
  const step = niceStep(b - a, w, 80);
  for (let t = Math.ceil(a / step) * step; t <= b + 1e-9; t += step) {
    const x = left + (t - a) / (b - a) * w;
    g.fillRect(x, top + h, 1, 4);
    g.fillText(step < 1 ? fmtTime(t, true).slice(1, 9) : fmtTime(t), x, top + h + 15);
  }
}
function drawFreqAxis(g, left, top, h, minHz, maxHz, grid, w) {
  g.font = '10px Inter, sans-serif'; g.textAlign = 'right';
  for (const f of FREQ_TICKS) {
    if (f < minHz || f > maxHz) continue;
    const y = fToY(f, top, h, minHz, maxHz);
    g.fillStyle = css('--axis'); g.fillText(fLabel(f), left - 6, y + 3);
    if (grid) { g.fillStyle = css('--grid'); g.fillRect(left, y, w, 1); }
  }
}
function drawPlayhead(g, left, top, w, h, a, b) {
  const t = S.t; if (t < a || t > b) return;
  const x = left + (t - a) / (b - a) * w;
  g.fillStyle = css('--amber'); g.fillRect(Math.round(x) - 1, top, 2, h);
}

// ---------- disegno della vista corrente
function drawDisplay() {
  const cv = $('display'); if (!cv) return;
  chFit();  // 1.6: tanti canali in poca altezza: il display scorre (channels.js)
  const { g, w, h } = fitCanvas(cv);
  g.clearRect(0, 0, w, h);
  g.fillStyle = css('--display'); g.fillRect(0, 0, w, h);
  const empty = !S.loaded && !['sonogram', 'spectrum', 'stereo'].includes(V.view);
  $('displayEmpty').hidden = !empty;
  if (empty) return;
  // 1.6: corsie per canale (channels.js); false = vista di sempre
  const lanes = { spectrogram: chDrawSpectrogram, waveform: chDrawWave, sonogram: chDrawSonogram, spectrum: chDrawSpectrum }[V.view];
  if (!(lanes && lanes(g, w, h))) {
    CH.lastDraw = { view: V.view, lanes: null };
    ({ spectrogram: drawSpectrogramView, waveform: drawWaveView, sonogram: drawSonogram, spectrum: drawSpectrum, loudness: drawLoudness, stereo: drawStereo })[V.view](g, w, h);
  }
  if (['loudness', 'stereo'].includes(V.view) || (['sonogram', 'spectrum'].includes(V.view) && !chLanes(V.view)) || (V.view === 'spectrogram' && !chLanes(V.view))) chFrontNote(g, w, h);
}

function drawSpectrogramView(g, w, h) {
  const left = AX_L, top = 6, pw = w - left - 8, ph = h - top - AX_B;
  const [a, b] = timeWindow(S.dur);
  const parts = V.source === 'split' ? [['sgPre', 'peaksIn', T('BEFORE'), top, ph / 2 - 2], ['sgPost', 'peaksOut', T('AFTER'), top + ph / 2 + 2, ph / 2 - 2]]
    : [[V.source === 'pre' ? 'sgPre' : 'sgPost', V.source === 'pre' ? 'peaksIn' : 'peaksOut', '', top, ph]];
  for (const [key, pk, label, y0, hh] of parts) {
    const s = V[key] || (key === 'sgPost' ? V.sgPre : null);
    if (s) {
      const sx = a / S.dur * s.meta.cols, sw = (b - a) / S.dur * s.meta.cols;
      g.imageSmoothingEnabled = true; g.imageSmoothingQuality = 'high';
      g.drawImage(s.canvas, sx, 0, Math.max(1, sw), s.meta.bands, left, y0, pw, hh);
      drawFreqAxis(g, left, y0, hh, s.meta.minHz, s.meta.maxHz, false, pw);
    }
    const peaks = S[pk] || S.peaksIn;
    if (V.blend > 0.01 && peaks) drawPeaks(g, peaks, left, y0, pw, hh, a, b, `rgba(255,255,255,${(V.blend * 0.85).toFixed(2)})`, true);
    if (label) { g.fillStyle = 'rgba(0,0,0,.55)'; g.fillRect(left + 6, y0 + 6, 46, 16); g.fillStyle = '#fff'; g.font = '700 9px Inter, sans-serif'; g.textAlign = 'left'; g.fillText(label, left + 12, y0 + 17); }
  }
  drawTimeAxis(g, left, top, pw, ph, a, b);
  drawPlayhead(g, left, top, pw, ph, a, b);
  drawHover(g, left, top, pw, ph);
}

function drawPeaks(g, pk, left, top, w, h, a, b, color, outline) {
  const n = pk.length, mid = top + h / 2, i0 = a / S.dur * n, i1 = b / S.dur * n;
  g.fillStyle = color;
  if (outline) g.beginPath();
  for (let x = 0; x < w; x++) {
    const ia = Math.floor(i0 + (i1 - i0) * x / w), ib = Math.max(ia + 1, Math.floor(i0 + (i1 - i0) * (x + 1) / w));
    let m = 0; for (let i = ia; i < ib && i < n; i++) m = Math.max(m, pk[i]);
    const y = m * (h / 2 - 3);
    if (outline) { g.rect(left + x, mid - y, 1, Math.max(1, y * 2)); } else g.fillRect(left + x, mid - y, 1, Math.max(1, y * 2));
  }
  if (outline) g.fill();
}

function drawWaveView(g, w, h) {
  const left = AX_L, top = 6, pw = w - left - 8, ph = h - top - AX_B;
  const [a, b] = timeWindow(S.dur);
  g.fillStyle = css('--grid');
  for (const db of [-6, -12, -18]) { const r = Math.pow(10, db / 20) * (ph / 2 - 3); g.fillRect(left, top + ph / 2 - r, pw, 1); g.fillRect(left, top + ph / 2 + r, pw, 1); }
  g.fillRect(left, top + ph / 2, pw, 1);
  g.fillStyle = css('--axis'); g.font = '10px Inter, sans-serif'; g.textAlign = 'right';
  for (const db of [0, -6, -12]) { const r = Math.pow(10, db / 20) * (ph / 2 - 3); g.fillText(db + '', left - 6, top + ph / 2 - r + 3); }
  const showPre = V.source !== 'post' || !S.peaksOut, showPost = V.source !== 'pre' && S.peaksOut;
  if (V.source === 'split' && S.peaksOut) {
    drawPeaks(g, S.peaksIn, left, top, pw, ph / 2 - 2, a, b, css('--wave-pre'));
    drawPeaks(g, S.peaksOut, left, top + ph / 2 + 2, pw, ph / 2 - 2, a, b, css('--wave-post'));
  } else {
    if (showPre && S.peaksIn) drawPeaks(g, S.peaksIn, left, top, pw, ph, a, b, css('--wave-pre'));
    if (showPost) drawPeaks(g, S.peaksOut, left, top, pw, ph, a, b, V.source === 'post' ? css('--wave-post') : css('--wave-post-a'));
  }
  drawTimeAxis(g, left, top, pw, ph, a, b);
  drawPlayhead(g, left, top, pw, ph, a, b);
}

// Sonogramma: spettrogramma dal vivo che scorre verso sinistra
function sonoPush(frame) {
  const cv = $('display'); if (!cv) return;
  if (!V.sono) { V.sono = document.createElement('canvas'); V.sono.width = 900; V.sono.height = 240; }
  const s = V.sono, g = s.getContext('2d');
  g.drawImage(s, -3, 0);
  const img = g.createImageData(3, frame.length);
  for (let b = 0; b < frame.length; b++) {
    const v = Math.max(0, Math.min(255, Math.round((frame[b] - V.floor) / -V.floor * 255))) * 3;
    for (let x = 0; x < 3; x++) { const o = ((frame.length - 1 - b) * 3 + x) * 4; img.data[o] = COLORMAP[v]; img.data[o + 1] = COLORMAP[v + 1]; img.data[o + 2] = COLORMAP[v + 2]; img.data[o + 3] = 255; }
  }
  g.putImageData(img, s.width - 3, 0);
}
function drawSonogram(g, w, h) {
  const left = AX_L, top = 6, pw = w - left - 8, ph = h - top - AX_B;
  g.fillStyle = '#07080b'; g.fillRect(left, top, pw, ph);
  if (V.sono) { g.imageSmoothingEnabled = true; g.drawImage(V.sono, left, top, pw, ph); }
  drawFreqAxis(g, left, top, ph, 20, 20000, false, pw);
  g.fillStyle = css('--axis'); g.textAlign = 'right'; g.font = '10px Inter, sans-serif';
  g.fillText(T('now'), left + pw, top + ph + 15); g.textAlign = 'left'; g.fillText('≈ ' + Math.round(300 * 0.033) + ' ' + T('s ago'), left, top + ph + 15);
  if (!S.playing) { g.fillStyle = 'rgba(0,0,0,.5)'; g.fillRect(left, top, pw, ph); g.fillStyle = '#ddd'; g.textAlign = 'center'; g.font = '13px Inter, sans-serif'; g.fillText(T('Start playback for the live sonogram'), left + pw / 2, top + ph / 2); }
  drawHover(g, left, top, pw, ph, true);
}

function drawSpectrum(g, w, h) {
  const left = AX_L, top = 10, pw = w - left - 10, ph = h - top - AX_B, lo = -96;
  const y = db => top + ph * (Math.max(lo, Math.min(0, db)) / lo);
  g.font = '10px Inter, sans-serif';
  for (let db = 0; db >= lo; db -= 12) { g.fillStyle = css('--grid'); g.fillRect(left, y(db), pw, 1); g.fillStyle = css('--axis'); g.textAlign = 'right'; g.fillText(db, left - 6, y(db) + 3); }
  g.textAlign = 'center';
  for (const f of FREQ_TICKS) { const x = fToX(f, left, pw); g.fillStyle = css('--grid'); g.fillRect(x, top, 1, ph); g.fillStyle = css('--axis'); g.fillText(fLabel(f), x, top + ph + 15); }
  const path = (arr) => { g.beginPath(); const n = arr.length; for (let i = 0; i < n; i++) { const x = left + pw * (i + 0.5) / n; i ? g.lineTo(x, y(arr[i])) : g.moveTo(x, y(arr[i])); } };
  if (V.livePre && V.source !== 'post') { path(V.livePre); g.lineTo(left + pw, top + ph); g.lineTo(left, top + ph); g.closePath(); g.fillStyle = css('--spec-pre'); g.fill(); }
  if (V.live && V.source !== 'pre') {
    path(V.live); g.strokeStyle = css('--signal'); g.lineWidth = 1.6; g.stroke();
    g.lineTo(left + pw, top + ph); g.lineTo(left, top + ph); g.closePath(); g.fillStyle = css('--spec-post'); g.fill();
  }
  if (V.holdPost) { g.fillStyle = css('--amber'); const n = V.holdPost.length; for (let i = 0; i < n; i += 2) g.fillRect(left + pw * (i + 0.5) / n - 1, y(V.holdPost[i]) - 1, 2, 2); }
  // curva dell'EQ sovrapposta, riferita a -24 dB
  const fs = S.fs || 48000, f = eqFilters(fs);
  if (f.length) {
    g.beginPath();
    for (let x = 0; x <= pw; x += 2) { const fr = xToF(left + x, left, pw); let db = 0; if (fr < fs / 2) for (const co of f) db += magDb(co, fs, fr); const yy = y(-24) - db * (ph / -lo) * 2; x ? g.lineTo(left + x, yy) : g.moveTo(left + x, yy); }
    g.strokeStyle = css('--amber'); g.lineWidth = 1.2; g.setLineDash([4, 3]); g.stroke(); g.setLineDash([]);
  }
  if (!S.playing && !V.live) { g.fillStyle = css('--axis'); g.textAlign = 'center'; g.font = '13px Inter, sans-serif'; g.fillText(T(PLUGIN ? 'Play the track in the DAW for the live spectrum' : 'Start playback for the live spectrum'), left + pw / 2, top + ph / 2); }
  drawHover(g, left, top, pw, ph, false, true);
}

function drawLoudness(g, w, h) {
  const left = AX_L, top = 10, pw = w - left - 10, ph = h - top - AX_B, lo = -40, hi = 0;
  const [a, b] = timeWindow(S.dur);
  const y = v => top + ph * (1 - (Math.max(lo, Math.min(hi, v)) - lo) / (hi - lo));
  g.font = '10px Inter, sans-serif'; g.textAlign = 'right';
  for (let v = hi; v >= lo; v -= 5) { g.fillStyle = css('--grid'); g.fillRect(left, y(v), pw, 1); g.fillStyle = css('--axis'); g.fillText(v, left - 6, y(v) + 3); }
  const line = (c, key, color, width, dash) => {
    if (!c) return; const arr = c[key], st = c.step; g.beginPath(); let started = false;
    for (let i = 0; i < arr.length; i++) { const t = (i + 1) * st; if (t < a || t > b + st) continue; if (arr[i] == null || !isFinite(arr[i]) || arr[i] < -70) { started = false; continue; } const x = left + (t - a) / (b - a) * pw; const yy = y(arr[i]); started ? g.lineTo(x, yy) : (g.moveTo(x, yy), started = true); }
    g.strokeStyle = color; g.lineWidth = width; g.setLineDash(dash || []); g.stroke(); g.setLineDash([]);
  };
  line(S.loudIn, 'shortTerm', css('--wave-pre'), 1.5);
  line(S.loudOut, 'momentary', css('--spec-post-line'), 1);
  line(S.loudOut, 'shortTerm', css('--signal'), 2);
  const tg = currentTarget(); g.strokeStyle = css('--amber'); g.setLineDash([6, 4]); g.beginPath(); g.moveTo(left, y(tg)); g.lineTo(left + pw, y(tg)); g.stroke(); g.setLineDash([]);
  g.fillStyle = css('--amber'); g.textAlign = 'right'; g.fillText(T('target') + ' ' + num(tg, 1) + ' LUFS', left + pw - 4, y(tg) - 5);
  g.textAlign = 'left';
  const leg = [[css('--wave-pre'), T('original (short-term)')], [css('--signal'), T('master (short-term)')], [css('--spec-post-line'), T('master (momentary)')]];
  leg.forEach(([c, t], i) => { g.fillStyle = c; g.fillRect(left + 10, top + 8 + i * 15, 14, 3); g.fillStyle = css('--axis'); g.fillText(t, left + 30, top + 12 + i * 15); });
  drawTimeAxis(g, left, top, pw, ph, a, b);
  drawPlayhead(g, left, top, pw, ph, a, b);
}

function drawStereo(g, w, h) {
  const size = Math.min(h - 40, w * 0.55), cx = AX_L + size / 2 + 20, cy = 10 + size / 2;
  // vettorscopio: centro (M) in alto, laterale in orizzontale
  g.strokeStyle = css('--grid'); g.lineWidth = 1;
  g.beginPath(); g.arc(cx, cy, size / 2, 0, Math.PI * 2); g.stroke();
  g.beginPath(); g.moveTo(cx - size / 2, cy); g.lineTo(cx + size / 2, cy); g.moveTo(cx, cy - size / 2); g.lineTo(cx, cy + size / 2); g.stroke();
  g.beginPath(); const d = size / 2 * Math.SQRT1_2; g.moveTo(cx - d, cy - d); g.lineTo(cx + d, cy + d); g.moveTo(cx + d, cy - d); g.lineTo(cx - d, cy + d); g.setLineDash([3, 4]); g.stroke(); g.setLineDash([]);
  g.fillStyle = css('--axis'); g.font = '10px Inter, sans-serif'; g.textAlign = 'center';
  g.fillText('M', cx, cy - size / 2 - 3 + 12); g.fillText('L', cx - d - 8, cy - d); g.fillText('R', cx + d + 8, cy - d); g.fillText('+S', cx - size / 2 + 12, cy - 4); g.fillText('−S', cx + size / 2 - 12, cy - 4);
  const pts = V.vs, k = size / 2 * 0.9;
  g.fillStyle = css('--vs-dot');
  for (let i = 0; i + 1 < pts.length; i += 2) {
    const l = pts[i], r = pts[i + 1], m = (l + r) * Math.SQRT1_2, s = (l - r) * Math.SQRT1_2;
    const x = cx - s * k, yy = cy - m * k;
    g.fillRect(x, yy, 1.6, 1.6);
  }
  // pannello a destra: correlazione nel tempo e indicatore
  const rx = cx + size / 2 + 40, rw = w - rx - 20;
  if (rw > 120) {
    g.textAlign = 'left'; g.fillStyle = css('--axis'); g.fillText(T('CORRELATION OVER TIME'), rx, 22);
    const gy = 32, gh = Math.min(140, h * 0.4);
    g.fillStyle = css('--grid'); g.fillRect(rx, gy + gh / 2, rw, 1); g.fillRect(rx, gy, rw, 1); g.fillRect(rx, gy + gh, rw, 1);
    g.fillStyle = css('--axis'); g.textAlign = 'right'; g.fillText('+1', rx - 4, gy + 4); g.fillText('0', rx - 4, gy + gh / 2 + 3); g.fillText('−1', rx - 4, gy + gh + 3);
    const ch = V.corrHist; g.beginPath();
    for (let i = 0; i < ch.length; i++) { const x = rx + rw * i / 299, yy = gy + gh / 2 - ch[i] * gh / 2; i ? g.lineTo(x, yy) : g.moveTo(x, yy); }
    g.strokeStyle = css('--signal'); g.lineWidth = 1.5; g.stroke();
    const c = ch.length ? ch[ch.length - 1] : null;
    g.textAlign = 'left'; g.fillStyle = css('--text'); g.font = '600 22px Inter, sans-serif';
    g.fillText(c == null ? '–' : num(c, 2), rx, gy + gh + 38);
    g.font = '11px Inter, sans-serif'; g.fillStyle = css('--axis');
    { // 09/12/2026: nei grafici stretti (Stereo Scope 5.1 a 860) la frase va a capo invece di uscire dal bordo
      const msg = c == null ? '' : c < 0 ? T('opposite phase: problems in mono') : c < 0.3 ? T('very wide: check mono compatibility') : T('mono compatible');
      const room = rw - 70, words = msg.split(' '), lines = ['']; for (const wd of words) { const t = lines[lines.length - 1] ? lines[lines.length - 1] + ' ' + wd : wd;
        if (g.measureText(t).width <= room || !lines[lines.length - 1]) lines[lines.length - 1] = t; else lines.push(wd); }
      const y0 = lines.length > 1 ? gy + gh + 31 : gy + gh + 37; lines.slice(0, 2).forEach((l, i) => g.fillText(l, rx + 70, y0 + i * 13)); }
    if (S.after) { g.fillText(T('Side/mid of the master: ') + num(S.after.sideToMidDb, 1) + ' dB · ' + T('original') + ' ' + num(S.before.sideToMidDb, 1) + ' dB', rx, gy + gh + 62); }
  }
  if (!S.playing && !pts.length) { g.fillStyle = css('--axis'); g.textAlign = 'center'; g.font = '13px Inter, sans-serif'; g.fillText(T(PLUGIN ? 'Play the track in the DAW for the vectorscope' : 'Start playback for the vectorscope'), cx, cy + size / 2 + 22); }
}

// Lettura sotto il puntatore: tempo, frequenza, livello
function drawHover(g, left, top, w, h, live, spectrum) {
  const p = V.hover; if (!p || p.x < left || p.x > left + w || p.y < top || p.y > top + h) { $('readout').textContent = ''; return; }
  g.strokeStyle = 'rgba(255,255,255,.35)'; g.lineWidth = 1;
  g.beginPath(); g.moveTo(left, p.y + .5); g.lineTo(left + w, p.y + .5); g.moveTo(p.x + .5, top); g.lineTo(p.x + .5, top + h); g.stroke();
  let txt = '';
  if (spectrum) {
    const f = xToF(p.x, left, w), db = -96 * (p.y - top) / h;
    txt = fmtHz(f) + ' · ' + num(db, 1) + ' dB';
  } else if (live) {
    txt = fmtHz(yToF(p.y, top, h));
  } else {
    const [a, b] = timeWindow(S.dur), t = a + (p.x - left) / w * (b - a);
    const split = V.source === 'split', half = h / 2;
    const isPost = split ? p.y > top + half : V.source !== 'pre';
    const y0 = split ? (isPost ? top + half + 2 : top) : top, hh = split ? half - 2 : h;
    const s = (isPost ? V.sgPost : V.sgPre) || V.sgPre;
    const f = yToF(p.y, y0, hh, s ? s.meta.minHz : 20, s ? s.meta.maxHz : 20000);
    txt = fmtTime(t, true) + ' · ' + fmtHz(f);
    if (s) {
      const c = Math.min(s.meta.cols - 1, Math.floor(t / S.dur * s.meta.cols));
      const bnd = Math.min(s.meta.bands - 1, Math.max(0, Math.floor((1 - (p.y - y0) / hh) * s.meta.bands)));
      txt += ' · ' + num(s.meta.floorDb + s.bytes[c * s.meta.bands + bnd] / 255 * -s.meta.floorDb, 0) + ' dB' + (split ? (isPost ? ' (' + T('after') + ')' : ' (' + T('before') + ')') : '');
    }
  }
  $('readout').textContent = txt;
}
