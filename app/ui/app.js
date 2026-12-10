// FCP PRECISION · interfaccia. Tutto l'audio è nel servizio precisiond: qui solo comandi, controlli e disegni.
'use strict';
const P = window.precision;
const PLUGIN = !!(P && P.plugin);  // dentro la DAW (AU / VST3): il brano lo suona la DAW, l'assistente lo ascolta
const $ = id => document.getElementById(id);
const baseName = p => String(p || '').split(/[\\/]/).pop();  // Mac e Linux "/", Windows anche "\\"
const AUDIO_RE = /\.(wav|wave|aif|aiff|aifc|mp3|m4a|aac|mp4|flac|caf)$/i;
const bodyClass = () => S.theme + (PLUGIN ? ' plugin' : '');

// Profili per genere (obiettivo di loudness proposto; il motore applica il resto del profilo)
const STYLES = {
  rap: { name: 'Rap / Hip hop', target: -9 },
  electronic: { name: 'Electronic', target: -8 },
  ambient: { name: 'Experimental ambient', target: -16 },
  classical: { name: 'Classical', target: -18 },
  neutral: { name: 'Neutral', target: -14 }
};

const S = {
  table: [], byId: {}, params: {},
  loaded: null, path: '', dur: 0, fs: 48000,
  before: null, after: null, ref: null, refPath: null,
  peaksIn: null, peaksOut: null, loudIn: null, loudOut: null,
  playing: false, bypass: false, match: false, t: 0, matchGain: 0,
  style: 'auto', detectedStyle: null, targetKey: 'style', customTarget: -12, ceiling: -1, refLoud: false,
  bits: 24, rate: 0, ditherMode: 'tpdf', mod: 'assist', eqBand: 'ls', theme: 'dark',
  busy: {}, notes: [], recog: null, model: null, meters: null, grHist: [], tpMax: null,
  learning: false, learnSec: 0, learnMax: 120
};
function styleUsed() { return S.style === 'auto' ? (S.detectedStyle || 'neutral') : S.style; }
function currentTarget() {
  if (S.targetKey === 'style') return STYLES[styleUsed()].target;
  if (S.targetKey === 'custom') return Number(S.customTarget);
  return Number(S.targetKey);
}

const esc = t => String(t).replace(/[&<>"]/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]));
// loudness: sotto −70 LUFS (silenzio, transport fermo) mostra un trattino invece di numeri come −471,7
const lufs = v => (v == null || !isFinite(v) || v < -70) ? '–' : num(v, 1);

// ---------- EQ: stesse formule RBJ del motore, per disegnare la curva
function biquad(type, fs, f, q, db) {
  const A = Math.pow(10, db / 40), w = 2 * Math.PI * f / fs, c = Math.cos(w), al = Math.sin(w) / (2 * q), s = 2 * Math.sqrt(A) * al;
  switch (type) {
    case 'hp': return [(1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al];
    case 'peak': return [1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A];
    case 'ls': return [A * ((A + 1) - (A - 1) * c + s), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - s), (A + 1) + (A - 1) * c + s, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - s];
    case 'hs': return [A * ((A + 1) + (A - 1) * c + s), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - s), (A + 1) - (A - 1) * c + s, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - s];
  }
}
function magDb(co, fs, f) {
  const w = 2 * Math.PI * f / fs, c1 = Math.cos(w), s1 = Math.sin(w), c2 = Math.cos(2 * w), s2 = Math.sin(2 * w);
  const [b0, b1, b2, a0, a1, a2] = co;
  const nr = b0 + b1 * c1 + b2 * c2, ni = -(b1 * s1 + b2 * s2), dr = a0 + a1 * c1 + a2 * c2, di = -(a1 * s1 + a2 * s2);
  return 10 * Math.log10((nr * nr + ni * ni) / (dr * dr + di * di));
}
function eqFilters(fs, only) {
  const p = S.params, f = [];
  if (!(p.eqOn >= 0.5)) return f;
  const want = k => !only || only === k;
  if (want('hp') && p.hpfFreq >= 10) { f.push(biquad('hp', fs, p.hpfFreq, 0.5411961, 0)); f.push(biquad('hp', fs, p.hpfFreq, 1.306563, 0)); }
  if (want('ls')) f.push(biquad('ls', fs, p.lowShelfFreq, Math.SQRT1_2, p.lowShelfGain));
  if (want('p1')) f.push(biquad('peak', fs, p.lowMidFreq, p.lowMidQ, p.lowMidGain));
  if (want('p2')) f.push(biquad('peak', fs, p.highMidFreq, p.highMidQ, p.highMidGain));
  if (want('hs')) f.push(biquad('hs', fs, p.highShelfFreq, Math.SQRT1_2, p.highShelfGain));
  return f;
}
const EQB = {
  hp: { name: 'High-pass', f: 'hpfFreq', color: '#A9A19A' },
  ls: { name: 'Low', type: 'ls', f: 'lowShelfFreq', g: 'lowShelfGain', dyn: 'lowShelfDyn', thr: 'lowShelfThr', di: 0, color: '#E8A935' },
  p1: { name: 'Low-mid', type: 'peak', f: 'lowMidFreq', g: 'lowMidGain', q: 'lowMidQ', dyn: 'lowMidDyn', thr: 'lowMidThr', di: 1, color: '#E8705A' },
  p2: { name: 'High-mid', type: 'peak', f: 'highMidFreq', g: 'highMidGain', q: 'highMidQ', dyn: 'highMidDyn', thr: 'highMidThr', di: 2, color: '#9A88E0' },
  hs: { name: 'High', type: 'hs', f: 'highShelfFreq', g: 'highShelfGain', dyn: 'highShelfDyn', thr: 'highShelfThr', di: 3, color: '#5DB6E8' }
};
// curva con un guadagno in piu' per le bande dinamiche: 'range' = range massimo, 'live' = movimento attuale
function eqFiltersDyn(fs, mode) {
  const p = S.params, f = [];
  if (!(p.eqOn >= 0.5)) return f;
  if (p.hpfFreq >= 10) { f.push(biquad('hp', fs, p.hpfFreq, 0.5411961, 0)); f.push(biquad('hp', fs, p.hpfFreq, 1.306563, 0)); }
  for (const b of Object.values(EQB)) {
    if (!b.g) continue;
    const extra = mode === 'range' ? (p[b.dyn] || 0) : ((S.dyn && S.dyn[b.di]) || 0);
    f.push(biquad(b.type, fs, p[b.f], b.q ? p[b.q] : Math.SQRT1_2, p[b.g] + extra));
  }
  return f;
}
const anyDyn = ids => ids.some(id => Math.abs(S.params[id] || 0) > 0.05);

// ---------- parametri: invio raggruppato (al massimo ogni 40 ms) e manopole collegate
const knobs = {};      // id -> [Knob]
let pending = {}, sendTimer = null;
function setParam(id, v, send = true) {
  S.params[id] = v;
  if (send) {
    pending[id] = v;
    if (!sendTimer) sendTimer = setTimeout(() => { P.send({ cmd: 'params', params: pending }); pending = {}; sendTimer = null; }, 40);
    saveSettings();
  }
  syncParam(id);
  refreshChain();
  dirty.panel = true; if (V.view === 'spectrum') dirty.display = true;
}
function syncParam(id) { for (const k of knobs[id] || []) if (!k.el.classList.contains('drag') || true) k.set(S.params[id], false); }
function syncAll() { for (const id in knobs) syncParam(id); refreshChain(); dirty.panel = true; }

const LABEL = {
  inputGain: 'Input gain', hpfFreq: 'Frequency', lowShelfFreq: 'Frequency', lowShelfGain: 'Gain',
  lowMidFreq: 'Frequency', lowMidGain: 'Gain', lowMidQ: 'Q', highMidFreq: 'Frequency', highMidGain: 'Gain', highMidQ: 'Q',
  highShelfFreq: 'Frequency', highShelfGain: 'Gain', width: 'Width', bassMono: 'Side low cut',
  gain: 'Gain', ceiling: 'Ceiling', limiterRelease: 'Release',
  msMidLowFreq: 'Low freq', msMidLowGain: 'Low gain', msMidFreq: 'Bell freq', msMidGain: 'Bell gain', msMidQ: 'Bell Q',
  msMidHighFreq: 'High freq', msMidHighGain: 'High gain', msSideFreq: 'Bell freq', msSideGain: 'Bell gain', msSideQ: 'Bell Q',
  msSideHighFreq: 'High freq', msSideHighGain: 'High gain',
  dynAttack: 'Dyn attack', dynRelease: 'Dyn release', compLink: 'Stereo link',
  widthLow: 'Low width', widthMid: 'Mid width', widthHigh: 'High width', widthXLow: 'Low / mid', widthXHigh: 'Mid / high',
  deessFreq: 'Frequency', deessThr: 'Threshold', deessRange: 'Max reduction', transAttack: 'Attack', transSustain: 'Sustain',
  satDrive: 'Drive', satMix: 'Mix', clipThreshold: 'Threshold'
};
for (const k of ['lowShelf', 'lowMid', 'highMid', 'highShelf', 'msMidLow', 'msMid', 'msMidHigh', 'msSide', 'msSideHigh']) { LABEL[k + 'Dyn'] = 'Dynamic'; LABEL[k + 'Thr'] = 'Dyn threshold'; }
function knob(id, label, size = 'm') {
  const info = S.byId[id];
  if (!info) return document.createElement('div');
  const k = new Knob(info, T(label || LABEL[id] || info.en), v => setParam(id, v), size);
  const h = typeof helpFor === 'function' ? helpFor(id) : '';
  if (h) k.el.title = (LANG.cur === 'it' ? info.it : info.en) + ' — ' + h + ' · ' + T('double click') + ': ' + fmtParam(info, info.default);
  k.set(S.params[id] ?? info.default, false);
  (knobs[id] = knobs[id] || []).push(k);
  return k.el;
}
function buildPanels() {
  for (const id in knobs) delete knobs[id];
  $('inKnobs').replaceChildren(knob('inputGain', null, 'l'));
  buildEqKnobs();
  $('limKnobs').replaceChildren(thresholdKnob(), knob('ceiling', 'Ceiling', 'l'), knob('limiterRelease', 'Release', 'l'));
  buildMsKnobs();
  buildHwPanels();  // pannelli in stile hardware (modules.js)
  syncAll();
}
// Limiter in stile maximizer: la soglia e' il contrario del guadagno (abbassarla alza il volume, il tetto resta fermo)
function thresholdKnob() {
  const gi = S.byId.gain; if (!gi) return document.createElement('div');
  const info = { id: 'limThreshold', en: 'Threshold', it: 'Threshold', unit: 'dB', min: -gi.max, max: -gi.min, default: -gi.default };
  const k = new Knob(info, T('Threshold'), v => setParam('gain', Number((-v).toFixed(4))), 'l');
  k.el.title = T('Threshold') + ' — ' + (typeof helpFor === 'function' ? helpFor('limThreshold') : '') + ' · ' + T('double click') + ': 0 dB';
  k.set(-(S.params.gain ?? 0), false);
  (knobs.gain = knobs.gain || []).push({ el: k.el, set: (v, u) => k.set(-v, u) });
  return k.el;
}
function buildEqKnobs() {
  for (const b of Object.values(EQB)) for (const key of ['f', 'g', 'q', 'dyn', 'thr']) if (b[key]) delete knobs[b[key]];
  delete knobs.dynAttack; delete knobs.dynRelease;
  const b = EQB[S.eqBand], box = $('eqKnobs');
  // 04/12/2026: Dynamic e Dyn threshold stanno nella riga dinamica con Dyn attack / Dyn release: prima andavano su una riga
  // in piu' e le ultime due manopole finivano sotto il bordo del pannello (Low-mid, High-mid; prova: tests/manopole-visibili.js)
  box.replaceChildren(...['f', 'g', 'q'].filter(k => b[k]).map(k => knob(b[k], null, 'l')));
  $('eqDynShared').replaceChildren(...['dyn', 'thr'].filter(k => b[k]).map(k => knob(b[k], null, 'm')), ...(b.dyn ? ['dynAttack', 'dynRelease'].map(id => knob(id, null, 's')) : []));
  document.querySelectorAll('#eqBands button').forEach(x => x.classList.toggle('sel', x.dataset.b === S.eqBand));
}

// ---------- catena dei moduli
function refreshChain() {
  const p = S.params; if (p.eqOn == null) return;
  ensureChain();
  document.querySelectorAll('.mod').forEach(m => {
    m.classList.toggle('sel', m.dataset.mod === S.mod);
    const pw = m.dataset.power; if (pw) { const on = modOn(pw); m.classList.toggle('on', on); m.classList.toggle('off', !on); }
  });
  $('inSub').textContent = sgn(p.inputGain, 1) + ' dB';
  const eqMoves = ['lowShelfGain', 'lowMidGain', 'highMidGain', 'highShelfGain'].filter(k => Math.abs(p[k]) > 0.05).length + (p.hpfFreq >= 10 ? 1 : 0);
  $('eqSub').textContent = eqMoves ? eqMoves + ' ' + T(eqMoves === 1 ? 'band active' : 'bands active') : T('flat');
  if (p.msOn != null) {
    const mm = ['msMidLowGain', 'msMidGain', 'msMidHighGain'].filter(k => Math.abs(p[k]) > 0.05).length, sm = ['msSideGain', 'msSideHighGain'].filter(k => Math.abs(p[k]) > 0.05).length;
    $('msSub').textContent = (p.bassMono >= 10 ? 'S < ' + Math.round(p.bassMono) + ' Hz' : 'S ' + T('off')) + (mm || sm ? ' · M ' + mm + ' · S ' + sm : '');
  }
  $('compSub').textContent = num(p.lowRatio, 1) + ' · ' + num(p.midRatio, 1) + ' · ' + num(p.highRatio, 1) + ' :1';
  $('widthSub').textContent = Math.round(p.width * 100) + ' %';
  $('limSub').textContent = T('Thr') + ' ' + num(-p.gain, 1) + ' · ' + num(p.ceiling, 1) + ' dBTP';
  const st = STYLES[styleUsed()];
  $('assistSub').textContent = (S.style === 'auto' && !S.detectedStyle ? T('automatic genre') : T(st.name)) + ' · ' + num(currentTarget(), 0) + ' LUFS';
  refreshChainExtra();
}
function selectMod(m) {
  S.mod = m;
  document.querySelectorAll('.pmod').forEach(x => { x.hidden = x.dataset.pmod !== m; });
  refreshChain(); dirty.panel = true; saveSettings();
  // 1.6: catena piena (piu' righe che scorrono): la scheda scelta resta in vista
  const t = document.querySelector('#chainMods .mod.sel'), box = t && t.parentElement;
  if (box && box.scrollHeight > box.clientHeight) {
    const r = t.getBoundingClientRect(), c = box.getBoundingClientRect();
    if (r.top < c.top) box.scrollTop -= c.top - r.top + 2; else if (r.bottom > c.bottom) box.scrollTop += r.bottom - c.bottom + 2;
  }
}

// ---------- disegni dei pannelli
const eqX = (f, w) => fToX(f, 0, w), eqY = (db, h) => h / 2 - db * (h / 2 - 14) / 15;
function drawEqPanel() {
  const cv = $('eqCanvas'); if (!cv || cv.offsetParent === null) return;
  const { g, w, h } = fitCanvas(cv), fs = S.fs || 48000, p = S.params, on = p.eqOn >= 0.5;
  g.fillStyle = css('--display'); g.fillRect(0, 0, w, h);
  g.font = '10px Inter, sans-serif';
  for (const f of FREQ_TICKS) { const x = eqX(f, w); g.fillStyle = 'rgba(255,255,255,.06)'; g.fillRect(x, 0, 1, h); g.fillStyle = '#646C75'; g.textAlign = 'left'; g.fillText(fLabel(f), x + 3, h - 5); }
  for (const d of [-12, -6, 0, 6, 12]) { g.fillStyle = d ? 'rgba(255,255,255,.06)' : 'rgba(255,255,255,.14)'; g.fillRect(0, eqY(d, h), w, 1); if (d) { g.fillStyle = '#646C75'; g.fillText((d > 0 ? '+' : '') + d, 4, eqY(d, h) - 3); } }
  // spettro dal vivo dietro la curva
  const spec = V.live || V.livePre;
  if (spec) {
    g.beginPath(); const n = spec.length;
    for (let i = 0; i < n; i++) { const x = w * (i + 0.5) / n, y = h * (1 - Math.max(0, (spec[i] + 90) / 90)); i ? g.lineTo(x, y) : g.moveTo(x, y); }
    g.lineTo(w, h); g.lineTo(0, h); g.closePath(); g.fillStyle = 'rgba(93, 182, 232,.13)'; g.fill();
  }
  const curve = (filters, color, width, fill) => {
    g.beginPath();
    for (let x = 0; x <= w; x += 2) {
      const fr = xToF(x, 0, w); let db = 0; if (fr < fs / 2) for (const co of filters) db += magDb(co, fs, fr);
      const y = eqY(Math.max(-16, Math.min(16, db)), h); x ? g.lineTo(x, y) : g.moveTo(x, y);
    }
    g.strokeStyle = color; g.lineWidth = width; g.stroke();
    if (fill) { g.lineTo(w, eqY(0, h)); g.lineTo(0, eqY(0, h)); g.closePath(); g.fillStyle = fill; g.fill(); }
  };
  g.save(); g.beginPath(); g.rect(0, 0, w, h - 16); g.clip();
  if (on) for (const k in EQB) if (k === S.eqBand) curve(eqFilters(fs, k), EQB[k].color + '99', 1.2);
  const dynOn = on && anyDyn(Object.values(EQB).filter(b => b.dyn).map(b => b.dyn));
  if (dynOn) { g.setLineDash([4, 4]); curve(eqFiltersDyn(fs, 'range'), 'rgba(233,236,239,.45)', 1.2); g.setLineDash([]); }
  curve(eqFilters(fs), on ? css('--amber') : '#646C75', 2.2, on ? 'rgba(232,169,53,.10)' : null);
  if (dynOn && S.dyn && S.dyn.slice(0, 4).some(v => Math.abs(v) > 0.05)) curve(eqFiltersDyn(fs, 'live'), '#F5E6C4', 1.6);
  g.restore();
  for (const [k, b] of Object.entries(EQB)) {
    const n = eqNode(k, w, h); const sel = k === S.eqBand;
    g.beginPath(); g.arc(n.x, n.y, sel ? 8 : 6, 0, Math.PI * 2);
    g.fillStyle = on ? b.color : '#646C75'; g.globalAlpha = (k === 'hp' && p.hpfFreq < 10) ? 0.35 : 1; g.fill(); g.globalAlpha = 1;
    if (sel) { g.strokeStyle = '#fff'; g.lineWidth = 2; g.stroke(); }
    g.fillStyle = '#0B0C0F'; g.font = '700 8px Inter, sans-serif'; g.textAlign = 'center';
    g.fillText({ hp: 'H', ls: 'B', p1: '1', p2: '2', hs: 'A' }[k], n.x, n.y + 3);
    if (on && b.dyn && Math.abs(p[b.dyn]) > 0.05) { g.strokeStyle = b.color; g.lineWidth = 1.5; g.beginPath(); g.moveTo(n.x, n.y); g.lineTo(n.x, eqY(p[b.g] + p[b.dyn], h)); g.stroke(); }
  }
}
function eqNode(k, w, h) {
  const b = EQB[k], p = S.params;
  const f = k === 'hp' ? (p.hpfFreq >= 10 ? p.hpfFreq : 20) : p[b.f];
  return { x: eqX(Math.max(20, f), w), y: eqY(b.g ? p[b.g] : 0, h) };
}
function setupEqCanvas() {
  const cv = $('eqCanvas'); let drag = null;
  const pos = e => { const r = cv.getBoundingClientRect(); return { x: e.clientX - r.left, y: e.clientY - r.top, w: r.width, h: r.height }; };
  const hit = q => { let best = null, bd = 18; for (const k in EQB) { const n = eqNode(k, q.w, q.h), d = Math.hypot(n.x - q.x, n.y - q.y); if (d < bd) { bd = d; best = k; } } return best; };
  cv.addEventListener('pointerdown', e => {
    const q = pos(e), k = hit(q); if (!k) return;
    drag = k; cv.setPointerCapture(e.pointerId);
    if (S.eqBand !== k) { S.eqBand = k; buildEqKnobs(); }
    if (!(S.params.eqOn >= 0.5)) setParam('eqOn', 1);
    dirty.panel = true;
  });
  cv.addEventListener('pointermove', e => {
    const q = pos(e);
    if (!drag) { cv.style.cursor = hit(q) ? 'grab' : 'default'; return; }
    const b = EQB[drag], fi = S.byId[b.f]; let f = xToF(q.x, 0, q.w);
    if (drag === 'hp' && f < 19) f = 0; else f = roundParam(fi, f);
    setParam(b.f, f);
    if (b.g) { const gi = S.byId[b.g], db = (q.h / 2 - q.y) / (q.h / 2 - 14) * 15; setParam(b.g, roundParam(gi, db)); }
  });
  cv.addEventListener('pointerup', () => { drag = null; });
  cv.addEventListener('wheel', e => {
    const q = pos(e), k = hit(q) || S.eqBand, b = EQB[k]; if (!b.q) return;
    e.preventDefault(); const qi = S.byId[b.q];
    setParam(b.q, roundParam(qi, S.params[b.q] * Math.pow(1.1, -Math.sign(e.deltaY))));
  }, { passive: false });
  cv.addEventListener('dblclick', e => {
    const k = hit(pos(e)); if (!k) return; const b = EQB[k];
    if (b.g) setParam(b.g, 0); else setParam(b.f, 0);
  });
}

// ---------- EQ Mid/Side: due curve (Mid ambra, Side viola) e punti trascinabili
const MS_COL = { m: '#E8A935', s: '#9A88E0' };
const MSB = {
  ml: { ch: 'm', type: 'ls', f: 'msMidLowFreq', g: 'msMidLowGain', dyn: 'msMidLowDyn', thr: 'msMidLowThr', di: 4, tag: 'L', name: 'Low' },
  mb: { ch: 'm', type: 'peak', f: 'msMidFreq', g: 'msMidGain', q: 'msMidQ', dyn: 'msMidDyn', thr: 'msMidThr', di: 5, tag: 'B', name: 'Bell' },
  mh: { ch: 'm', type: 'hs', f: 'msMidHighFreq', g: 'msMidHighGain', dyn: 'msMidHighDyn', thr: 'msMidHighThr', di: 6, tag: 'H', name: 'High' },
  sc: { ch: 's', type: 'cut', f: 'bassMono', tag: 'C', name: 'Low cut' },
  sb: { ch: 's', type: 'peak', f: 'msSideFreq', g: 'msSideGain', q: 'msSideQ', dyn: 'msSideDyn', thr: 'msSideThr', di: 7, tag: 'B', name: 'Bell' },
  sh: { ch: 's', type: 'hs', f: 'msSideHighFreq', g: 'msSideHighGain', dyn: 'msSideHighDyn', thr: 'msSideHighThr', di: 8, tag: 'H', name: 'High' }
};
function msFilters(fs, ch, mode) {
  const p = S.params, out = [];
  if (!(p.msOn >= 0.5)) return out;
  for (const b of Object.values(MSB)) {
    if (b.ch !== ch) continue;
    if (b.type === 'cut') { if (p.bassMono >= 10) { out.push(biquad('hp', fs, p.bassMono, 0.5411961, 0)); out.push(biquad('hp', fs, p.bassMono, 1.306563, 0)); } }
    else {
      const extra = mode === 'range' ? (p[b.dyn] || 0) : mode === 'live' ? ((S.dyn && S.dyn[b.di]) || 0) : 0;
      out.push(biquad(b.type, fs, p[b.f], b.q ? p[b.q] : Math.SQRT1_2, p[b.g] + extra));
    }
  }
  return out;
}
function msNode(k, w, h) {
  const b = MSB[k], p = S.params;
  const f = b.type === 'cut' ? (p.bassMono >= 10 ? p.bassMono : 20) : p[b.f];
  return { x: eqX(Math.max(20, f), w), y: eqY(b.g ? p[b.g] : 0, h) };
}
let msSel = 'sc';
function drawMsPanel() {
  const cv = $('msCanvas'); if (!cv || cv.offsetParent === null) return;
  const { g, w, h } = fitCanvas(cv), fs = S.fs || 48000, p = S.params, on = p.msOn >= 0.5;
  g.fillStyle = css('--display'); g.fillRect(0, 0, w, h);
  g.font = '10px Inter, sans-serif';
  for (const f of FREQ_TICKS) { const x = eqX(f, w); g.fillStyle = 'rgba(255,255,255,.06)'; g.fillRect(x, 0, 1, h - 16); g.fillStyle = '#646C75'; g.textAlign = 'left'; g.fillText(fLabel(f), x + 3, h - 4); }
  for (const d of [-12, -6, 0, 6, 12]) { g.fillStyle = d ? 'rgba(255,255,255,.06)' : 'rgba(255,255,255,.14)'; g.fillRect(0, eqY(d, h), w, 1); if (d) { g.fillStyle = '#646C75'; g.fillText((d > 0 ? '+' : '') + d, 4, eqY(d, h) - 3); } }
  g.save(); g.beginPath(); g.rect(0, 0, w, h - 16); g.clip();
  // RTA dei due canali (ingresso): A ambra, B viola
  const rta = (spec, col) => {
    if (!spec) return; g.beginPath(); const n = spec.length;
    for (let i = 0; i < n; i++) { const x = w * (i + 0.5) / n, y = (h - 16) * (1 - Math.max(0, (spec[i] + 90) / 90)); i ? g.lineTo(x, y) : g.moveTo(x, y); }
    g.lineTo(w, h - 16); g.lineTo(0, h - 16); g.closePath(); g.fillStyle = col; g.fill();
  };
  rta(V.ca, 'rgba(232,169,53,.10)'); rta(V.cb, 'rgba(154,136,224,.13)');
  const curve = (fl, col, lw) => {
    g.beginPath();
    for (let x = 0; x <= w; x += 2) {
      const fr = xToF(x, 0, w); let db = 0; if (fr < fs / 2) for (const co of fl) db += magDb(co, fs, fr);
      const y = eqY(Math.max(-40, Math.min(16, db)), h); x ? g.lineTo(x, y) : g.moveTo(x, y);
    }
    g.strokeStyle = col; g.lineWidth = lw; g.stroke();
  };
  for (const ch of ['s', 'm']) {
    const fl = msFilters(fs, ch); g.beginPath();
    for (let x = 0; x <= w; x += 2) {
      const fr = xToF(x, 0, w); let db = 0; if (fr < fs / 2) for (const co of fl) db += magDb(co, fs, fr);
      const y = eqY(Math.max(-40, Math.min(16, db)), h); x ? g.lineTo(x, y) : g.moveTo(x, y);
    }
    g.strokeStyle = on ? MS_COL[ch] : '#646C75'; g.lineWidth = 2.2; g.stroke();
    if (on) { g.lineTo(w, eqY(0, h)); g.lineTo(0, eqY(0, h)); g.closePath(); g.fillStyle = ch === 'm' ? 'rgba(232,169,53,.09)' : 'rgba(154,136,224,.10)'; g.fill(); }
    const ids = Object.values(MSB).filter(b => b.ch === ch && b.dyn).map(b => b.dyn);
    if (on && anyDyn(ids)) {
      g.setLineDash([4, 4]); curve(msFilters(fs, ch, 'range'), ch === 'm' ? 'rgba(232,169,53,.55)' : 'rgba(154,136,224,.6)', 1.2); g.setLineDash([]);
      if (S.dyn && Object.values(MSB).some(b => b.ch === ch && b.di && Math.abs(S.dyn[b.di] || 0) > 0.05)) curve(msFilters(fs, ch, 'live'), '#F5E6C4', 1.4);
    }
  }
  g.restore();
  for (const k in MSB) {
    const b = MSB[k], n = msNode(k, w, h), sel = k === msSel;
    g.beginPath(); g.arc(n.x, n.y, sel ? 8 : 6, 0, Math.PI * 2);
    g.fillStyle = on ? MS_COL[b.ch] : '#646C75'; g.globalAlpha = (b.type === 'cut' && p.bassMono < 10) ? 0.35 : 1; g.fill(); g.globalAlpha = 1;
    if (sel) { g.strokeStyle = '#fff'; g.lineWidth = 2; g.stroke(); }
    g.fillStyle = '#0B0C0F'; g.font = '700 8px Inter, sans-serif'; g.textAlign = 'center'; g.fillText(b.tag, n.x, n.y + 3);
    if (on && b.dyn && Math.abs(p[b.dyn]) > 0.05) { g.strokeStyle = MS_COL[b.ch]; g.lineWidth = 1.5; g.beginPath(); g.moveTo(n.x, n.y); g.lineTo(n.x, eqY(p[b.g] + p[b.dyn], h)); g.stroke(); }
  }
}
function setupMsCanvas() {
  const cv = $('msCanvas'); let drag = null;
  const pos = e => { const r = cv.getBoundingClientRect(); return { x: e.clientX - r.left, y: e.clientY - r.top, w: r.width, h: r.height }; };
  const hit = q => { let best = null, bd = 18; for (const k in MSB) { const n = msNode(k, q.w, q.h), d = Math.hypot(n.x - q.x, n.y - q.y); if (d < bd) { bd = d; best = k; } } return best; };
  cv.addEventListener('pointerdown', e => {
    const k = hit(pos(e)); if (!k) return;
    drag = k; if (msSel !== k) { msSel = k; buildMsKnobs(); syncAll(); } cv.setPointerCapture(e.pointerId);
    if (!(S.params.msOn >= 0.5)) setParam('msOn', 1);
    dirty.panel = true;
  });
  cv.addEventListener('pointermove', e => {
    const q = pos(e);
    if (!drag) { cv.style.cursor = hit(q) ? 'grab' : 'default'; return; }
    const b = MSB[drag], fi = S.byId[b.f]; let f = xToF(q.x, 0, q.w);
    if (b.type === 'cut' && f < 19) f = 0; else f = roundParam(fi, f);
    setParam(b.f, f);
    if (b.g) { const gi = S.byId[b.g], db = (q.h / 2 - q.y) / (q.h / 2 - 14) * 15; setParam(b.g, roundParam(gi, db)); }
  });
  cv.addEventListener('pointerup', () => { drag = null; });
  cv.addEventListener('wheel', e => {
    const k = hit(pos(e)) || msSel, b = MSB[k]; if (!b.q) return;
    e.preventDefault(); setParam(b.q, roundParam(S.byId[b.q], S.params[b.q] * Math.pow(1.1, -Math.sign(e.deltaY))));
  }, { passive: false });
  cv.addEventListener('dblclick', e => { const k = hit(pos(e)); if (!k) return; const b = MSB[k]; if (b.g) setParam(b.g, 0); else setParam(b.f, 0); });
}

function drawVs(cv) {
  if (!cv || cv.offsetParent === null) return;
  const { g, w, h } = fitCanvas(cv), cx = w / 2, cy = h / 2, r = Math.min(w, h) / 2 - 10;
  g.fillStyle = css('--display'); g.fillRect(0, 0, w, h);
  g.strokeStyle = 'rgba(255,255,255,.08)'; g.beginPath(); g.arc(cx, cy, r, 0, Math.PI * 2); g.moveTo(cx - r, cy); g.lineTo(cx + r, cy); g.moveTo(cx, cy - r); g.lineTo(cx, cy + r); g.stroke();
  g.fillStyle = css('--vs-dot'); const pts = V.vs || [];
  for (let i = 0; i + 1 < pts.length; i += 2) { const l = pts[i], rr = pts[i + 1]; g.fillRect(cx - (l - rr) * Math.SQRT1_2 * r * 0.9, cy - (l + rr) * Math.SQRT1_2 * r * 0.9, 1.6, 1.6); }
  g.fillStyle = '#7E8791'; g.font = '10px Inter, sans-serif'; g.textAlign = 'center'; g.fillText('M', cx, 12); g.fillText('L', cx - r * 0.72, cy - r * 0.72); g.fillText('R', cx + r * 0.72, cy - r * 0.72);
}
function drawGrPanel() {
  const cv = $('grCanvas'); if (!cv || cv.offsetParent === null) return;
  const { g, w, h } = fitCanvas(cv), hist = S.grHist, maxDb = 12;
  g.fillStyle = css('--display'); g.fillRect(0, 0, w, h);
  g.font = '10px Inter, sans-serif'; g.textAlign = 'left';
  for (const d of [0, 3, 6, 9, 12]) { const y = 8 + (h - 16) * d / maxDb; g.fillStyle = 'rgba(255,255,255,.06)'; g.fillRect(0, y, w, 1); g.fillStyle = '#646C75'; g.fillText('−' + d, 4, y + 11); }
  if (!hist.length) return;
  g.beginPath(); g.moveTo(w, 8);
  for (let i = hist.length - 1; i >= 0; i--) { const x = w - (hist.length - 1 - i) * (w / 300); g.lineTo(x, 8 + (h - 16) * Math.min(maxDb, hist[i]) / maxDb); }
  g.lineTo(w - (hist.length - 1) * (w / 300), 8); g.closePath();
  g.fillStyle = 'rgba(232,112,90,.35)'; g.fill(); g.strokeStyle = '#E8705A'; g.lineWidth = 1.4; g.stroke();
}

// ---------- analisi e bilanciamento tonale
const BAL = ['sub-bassi', 'bassi', 'medi', 'presenza', 'aria'];  // chiavi del motore
const BAL_EN = ['sub', 'bass', 'mids', 'presence', 'air'];
function drawAnalysis() {
  const rows = [['Integrated', 'integratedLufs', 1], ['Short-term max', 'shortTermMaxLufs', 1], ['LRA', 'lra', 1],
    ['True peak', 'truePeakDb', 2], ['PLR', 'plr', 1], ['Correlation', 'correlation', 2], ['Side / mid', 'sideToMidDb', 1]];
  const showRef = !!S.ref;
  document.querySelectorAll('.refcol').forEach(e => { e.hidden = !showRef; });
  const tb = document.querySelector('#anTable tbody'); tb.innerHTML = '';
  for (const [label, k, d] of rows) {
    const tr = document.createElement('tr');
    const cell = (v, cls) => { const td = document.createElement('td'); td.textContent = v; if (cls) td.className = cls; return td; };
    tr.append(cell(T(label)), cell(S.before ? num(S.before[k], d) : '–'), cell(S.after ? num(S.after[k], d) : '–', 'm'));
    if (showRef) tr.append(cell(num(S.ref[k], d), 'r'));
    tb.append(tr);
  }
  const cv = $('balance'), { g, w, h } = fitCanvas(cv);
  g.fillStyle = css('--display'); g.fillRect(0, 0, w, h);
  const top = 8, bot = h - 18, y = db => top + (bot - top) * (1 - (Math.max(-14, Math.min(14, db)) + 14) / 28);
  g.fillStyle = 'rgba(255,255,255,.14)'; g.fillRect(0, y(0), w, 1);
  g.font = '9px Inter, sans-serif'; g.textAlign = 'center';
  const series = [[S.before, '#8B939B'], [S.after, '#5DB6E8'], [S.ref, '#9A88E0']].filter(s => s[0]);
  $('balRef').hidden = !S.ref;
  BAL.forEach((name, i) => {
    const cx = w * (i + 0.5) / 5;
    g.fillStyle = '#7E8791'; g.fillText(T(BAL_EN[i]), cx, h - 5);
    series.forEach(([a, col], k) => {
      const v = a.balance ? a.balance[name] : null; if (v == null) return;
      const bx = cx + (k - (series.length - 1) / 2) * 9, y0 = y(0), y1 = y(v);
      g.fillStyle = col; g.fillRect(bx - 3, Math.min(y0, y1), 6, Math.max(1, Math.abs(y1 - y0)));
    });
  });
}
function drawInfo() {
  const b = S.before, a = S.after, p = S.params;
  $('inInfo').innerHTML = S.loaded
    ? `<b>${esc(baseName(S.path))}</b><br>${num(S.dur, 1)} s · ${num(S.fs / 1000, 1)} kHz · ${S.loaded.float ? '32 bit float' : S.loaded.bits + ' bit'} · ${esc(CH.layout || (S.loaded.channels === 1 ? 'mono' : 'stereo'))}${chMulti() ? ' (' + esc(CH.labels.join(' ')) + ')' : ''}<br>`
      + `${T('Sample peak')} <b>${num(b.samplePeakDb, 1)} dBFS</b> · true peak <b>${num(b.truePeakDb, 1)} dBTP</b><br>`
      + `${T('With the current gain the peak enters at')} <b>${num(b.samplePeakDb + p.inputGain, 1)} dBFS</b>.`
    : T('Load a track to see the input levels.');
  if ($('widthInfo')) $('widthInfo').innerHTML = (b ? `${T('Correlation')}: ${T('before')} <b>${num(b.correlation, 2)}</b>${a ? ', ' + T('after') + ' <b>' + num(a.correlation, 2) + '</b>' : ''}<br>`
    + `${T('Side / mid')}: ${T('before')} <b>${num(b.sideToMidDb, 1)} dB</b>${a ? ', ' + T('after') + ' <b>' + num(a.sideToMidDb, 1) + ' dB</b>' : ''}<br>` : '')
    + T('Width 100 % leaves the image as it is. Low / mid / high widths act on three bands (the mid stays untouched). The side low cut (mono bass) is in the M/S EQ.');
}

// ---------- riconoscimento (YAMNet): generi, voce, suoni principali
// Nomi italiani delle classi AudioSet piu' frequenti nella musica (solo in italiano); le altre restano in inglese.
const CLASS_IT = { 'Music': 'Musica', 'Speech': 'Parlato', 'Singing': 'Canto', 'Rapping': 'Rap', 'Hip hop music': 'Hip hop',
  'Electronic music': 'Elettronica', 'Techno': 'Techno', 'House music': 'House', 'Drum machine': 'Drum machine', 'Drum kit': 'Batteria',
  'Drum': 'Batteria', 'Percussion': 'Percussioni', 'Bass drum': 'Cassa', 'Snare drum': 'Rullante', 'Musical instrument': 'Strumento',
  'Ambient music': 'Ambient', 'New-age music': 'New age', 'Classical music': 'Classica', 'Orchestra': 'Orchestra', 'Piano': 'Pianoforte',
  'Guitar': 'Chitarra', 'Synthesizer': 'Sintetizzatore', 'Bass guitar': 'Basso', 'Violin, fiddle': 'Violino', 'Choir': 'Coro',
  'Male singing': 'Voce maschile', 'Female singing': 'Voce femminile', 'Keyboard (musical)': 'Tastiere', 'Organ': 'Organo',
  'Background music': 'Musica di sottofondo', 'Soundtrack music': 'Colonna sonora', 'Pop music': 'Pop', 'Rock music': 'Rock',
  'Electronica': 'Electronica', 'Electronic dance music': 'EDM', 'Dubstep': 'Dubstep', 'Drum and bass': 'Drum and bass',
  'Silence': 'Silenzio', 'Noise': 'Rumore', 'Narration, monologue': 'Narrazione', 'Beatboxing': 'Beatbox', 'Scratching (performance technique)': 'Scratch' };
function drawRecog() {
  const box = $('recogBars'), top = $('recogTop'), r = S.recog;
  $('recogSrc').textContent = T(S.model === false ? 'heuristic estimate' : 'YAMNet model');
  if (!r) {
    box.innerHTML = ''; top.innerHTML = '';
    const d = document.createElement('div'); d.className = 'rempty';
    d.textContent = T(!S.loaded ? (PLUGIN ? 'Press Listen and play the track: the model recognizes genre, voice and instruments.' : 'Open a track: the model recognizes genre, voice and instruments.')
      : S.model === false ? 'Model not available: the genre is estimated from dynamics and bass when you master.' : 'Analysing…');
    box.append(d); return;
  }
  const pct = v => Math.round(Math.max(0, Math.min(1, v)) * 100);
  const rows = [['rap', 'Rap / Hip hop'], ['electronic', 'Electronic'], ['ambient', 'Ambient'], ['classical', 'Classical']]
    .map(([k, n]) => [T(n), r.genres[k] || 0, '', k === r.style]);
  rows.push(null);
  rows.push([T('Speech'), r.voice.speech, 'v'], [T('Singing'), r.voice.singing, 'v'], [T('Rap (voice)'), r.voice.rapping, 'v']);
  box.innerHTML = '';
  // i punteggi dei generi sono probabilita' indipendenti, spesso basse: la barra e' piena al 50 %
  for (const row of rows) {
    if (!row) { const s = document.createElement('div'); s.className = 'sep'; box.append(s); continue; }
    const [name, v, cls, best] = row;
    const l = document.createElement('span'); l.textContent = name; if (best) l.className = 'best';
    const bar = document.createElement('i'); if (cls) bar.className = cls;
    const fill = document.createElement('b'); fill.style.width = Math.min(100, v * 200) + '%'; bar.append(fill);
    const o = document.createElement('output'); o.textContent = pct(v) + ' %';
    box.append(l, bar, o);
  }
  top.innerHTML = '';
  const t = document.createElement('b'); t.textContent = T('Sounds: ');
  top.append(t, (r.top || []).filter(x => x.score >= 0.03).slice(0, 6).map(x => ((LANG.cur === 'it' && CLASS_IT[x.name]) || x.name) + ' ' + pct(x.score) + ' %').join(' · ') || '–');
}

// ---------- meter a destra
const LV_MIN = -60;
const lvPct = db => (db == null || !isFinite(db)) ? 0 : Math.max(0, Math.min(100, (db - LV_MIN) / -LV_MIN * 100));
const hold = [];
// 1.6: una barra per canale. Stereo: L e R (picchi "peak"/"rms" dell'evento scope); multicanale: tutti i canali con
// l'etichetta (campi "chPeak"/"chRms"), i numeri passano sotto le barre (classe .multi)
let lvBars = null;
function levelBars(n) {
  if (lvBars && lvBars.length === n) return lvBars;
  const box = document.querySelector('.levels'); if (!box) return [];
  box.querySelectorAll('.lch').forEach(e => e.remove());
  const labels = n === 2 ? ['L', 'R'] : (typeof CH !== 'undefined' && CH.labels.length === n ? CH.labels : [...Array(n)].map((_, i) => String(i + 1)));
  lvBars = labels.map(l => {
    const ch = document.createElement('div'); ch.className = 'lch';
    const bar = document.createElement('div'); bar.className = 'lbar';
    const rms = document.createElement('i'), pk = document.createElement('i'), hd = document.createElement('i');
    rms.className = 'rms'; pk.className = 'pk'; hd.className = 'hold';
    bar.append(rms, pk, hd); const sp = document.createElement('span'); sp.textContent = l; ch.append(bar, sp);
    box.insertBefore(ch, box.querySelector('.lnums'));
    return { pk, rms, hd };
  });
  box.classList.toggle('multi', n > 2); box.style.setProperty('--n', n);
  hold.length = 0; for (let i = 0; i < n; i++) hold.push({ v: -120, t: 0 });
  return lvBars;
}
function buildScale() {
  const s = $('lscale'); s.innerHTML = '';
  for (const d of [0, -6, -12, -18, -24, -36, -48, -60]) { const e = document.createElement('span'); e.textContent = d; e.style.top = (100 - lvPct(d)) + '%'; s.append(e); }
}
function updateLevels(pk, rms) {
  if (!pk || !rms) return;
  const now = performance.now();
  levelBars(pk.length).forEach((b, i) => {
    b.pk.style.height = lvPct(pk[i]) + '%';
    b.rms.style.height = lvPct(rms[i]) + '%';
    if (pk[i] >= hold[i].v || now - hold[i].t > 1500) { hold[i].v = pk[i]; hold[i].t = now; }
    b.hd.style.bottom = 'calc(' + lvPct(hold[i].v) + '% - 1px)';
  });
}

// ---------- stato generale
// 1.6: fase del mastering automatico dalla percentuale (fasce fisse decise dal motore, Analysis.cpp autoMaster)
function autoPhase(v) { return v < 0.25 ? 'Analysing the track' : v < 0.80 ? 'Machine learning: optimizing' : v < 0.93 ? 'Protecting the voice' : 'Final render'; }
function busyText() {
  const b = S.busy; if (S.learning) return T('Listening… ') + num(S.learnSec, 0) + ' s'; if (b.load) return T('Loading…'); if (b.recognize) return T('Recognizing…'); if (b.auto) return S.mlProg != null ? Math.round(S.mlProg * 100) + ' % · ' + T(autoPhase(S.mlProg)) : T('Mastering…'); if (b.export) return T('Exporting…'); if (b.reference) return T('Analysing the reference…');
  return '';
}
function refreshUI() {
  const has = !!S.loaded;
  $('btnPlay').disabled = !has; $('btnAuto').disabled = !has || !!S.busy.auto; $('btnExport').disabled = !has || !!S.busy.export;
  $('btnPlay').textContent = S.playing ? '❚❚' : '▶';
  if (PLUGIN) {
    $('btnLearn').classList.toggle('on', S.learning);
    $('learnTxt').textContent = S.learning ? T('Stop · ') + num(S.learnSec, 0) + ' / ' + num(S.learnMax, 0) + ' s' : T(S.loaded ? 'Listen again' : 'Listen');
    if (!has) $('fileName').textContent = T('Open a file…');
  } else if (!has) $('fileName').textContent = T('Open track…');
  {
  }
  document.querySelectorAll('#ab button').forEach(b => b.classList.toggle('sel', (b.dataset.v === 'orig') === S.bypass));
  $('match').checked = S.match;
  $('matchVal').textContent = S.match && S.after ? sgn(S.matchGain, 1) + ' dB' : '';
  const bt = busyText(); $('pBusy').hidden = !bt; $('pBusy').textContent = bt; $('pBusy').className = 'pill busy';
  {  // 1.6: barra in percentuale durante il mastering automatico (pulsante e pillola di stato)
    const on = !!S.busy.auto, v = on && S.mlProg != null ? Math.max(0, Math.min(1, S.mlProg)) : 0, pc = Math.round(v * 100) + ' %';
    $('btnAuto').classList.toggle('running', on);
    $('btnAuto').style.setProperty('--p', (v * 100).toFixed(1) + '%');
    $('autoPct').textContent = on ? (S.mlProg != null ? ' · ' + pc : ' …') : '';
    $('btnAuto').title = on && S.mlProg != null ? pc + ' · ' + T(autoPhase(v)) : '';
    $('pBusy').classList.toggle('prog', on && S.mlProg != null);
    $('pBusy').style.setProperty('--p', (v * 100).toFixed(1) + '%');
    $('btnAuto').setAttribute('aria-valuenow', on ? Math.round(v * 100) : '');
  }
  $('time').textContent = fmtTime(S.t, true); $('dur').textContent = '/ ' + fmtTime(S.dur, true);
  if (has) { $('fileName').textContent = TN(baseName(S.path)); $('fileInfo').textContent = num(S.fs / 1000, 1) + ' kHz · ' + (S.loaded.float ? '32f' : S.loaded.bits) + ' bit'; $('btnOpen').title = S.path; }
  document.querySelectorAll('#styles button').forEach(b => b.classList.toggle('sel', b.dataset.style === S.style));
  $('styleDetected').textContent = S.detectedStyle ? T(STYLES[S.detectedStyle].name) : T('automatic');
  document.querySelectorAll('#targets button').forEach(b => b.classList.toggle('sel', b.dataset.t === S.targetKey));
  $('styleTarget').textContent = num(STYLES[styleUsed()].target, 0) + ' LUFS';
  document.querySelectorAll('#ceilings button').forEach(b => b.classList.toggle('sel', Number(b.dataset.c) === S.ceiling));
  if (document.activeElement !== $('customTarget')) $('customTarget').value = S.customTarget;
  $('refName').textContent = S.refPath ? baseName(S.refPath) : T('none');
  $('refName').classList.toggle('on', !!S.refPath);
  $('btnRefClear').hidden = !S.refPath; $('refLoudBox').hidden = !S.refPath; $('refLoud').checked = S.refLoud;
  $('bits').value = String(S.bits); $('rate').value = String(S.rate); $('ditherMode').value = S.ditherMode; $('ditherMode').disabled = S.bits === 32;
  $('lufsTarget').style.left = Math.max(0, Math.min(100, (currentTarget() + 40) / 40 * 100)) + '%';
  $('mI').textContent = S.after ? lufs(S.after.integratedLufs) : S.before ? lufs(S.before.integratedLufs) : '–';
  document.querySelectorAll('#views button').forEach(b => b.classList.toggle('sel', b.dataset.view === V.view));
  document.querySelectorAll('#source button').forEach(b => b.classList.toggle('sel', b.dataset.s === V.source));
  $('blendBox').hidden = V.view !== 'spectrogram'; $('floorBox').hidden = !['spectrogram', 'sonogram'].includes(V.view);
  $('btnZoomOut').hidden = !['spectrogram', 'waveform', 'loudness'].includes(V.view);
  $('source').hidden = V.view === 'stereo' || V.view === 'loudness';
  $('floorV').textContent = -V.floor + ' dB';
  chRefresh(); chTrimSync();
  const ul = $('notes'); ul.innerHTML = '';
  if (!S.notes.length) {
    const li = document.createElement('li'); li.className = 'empty';
    li.innerHTML = T(has ? 'Choose the genre and the target, then press <b>Analyse and master</b>. Then you can fine-tune every module of the chain.'
      : PLUGIN ? 'Press <b>Listen</b>, play the track in the DAW (20–30 seconds are enough, better the loudest part), then <b>Stop</b> and press <b>Analyse and master</b>.'
      : 'Load a track and press <b>Analyse and master</b>: the assistant chooses EQ, M/S, dynamics, stereo and loudness. Then you can fine-tune every module.');
    ul.append(li);
  }
  for (const n of S.notes) {
    const li = document.createElement('li'); li.textContent = TN(n);
    if (/not reached|reduced|already louder|warning|clip/i.test(n)) li.className = 'warn'; else if (/genre|profile|recognized/i.test(n)) li.className = 'genre';
    ul.append(li);
  }
  drawRecog();
  refreshChain(); drawAnalysis(); drawInfo();
  dirty.display = dirty.panel = true;
}
// 1.6: chiavi assenti in impostazioni o preset salvati prima di una versione: valore legacy, non il default nuovo
function applyLegacy(dst, saved, ver) {
  for (const l of S.legacy || []) if ((ver || 1) < l.since && !(saved && l.id in saved) && l.id in S.byId) dst[l.id] = l.legacy;
}
let saveTimer = null;
function saveSettings() {
  clearTimeout(saveTimer);
  saveTimer = setTimeout(() => P.saveSettings({ version: 3, paramsVersion: S.stateVersion || 2, style: S.style, targetKey: S.targetKey, customTarget: S.customTarget, ceiling: S.ceiling,
    bits: S.bits, rate: S.rate, ditherMode: S.ditherMode, match: S.match, mod: S.mod, eqBand: S.eqBand, theme: S.theme,
    view: V.view, source: V.source, blend: V.blend, floor: V.floor, params: PLUGIN ? undefined : S.params, audioOut: PLUGIN ? undefined : S.audioOut }), 300);
}
let toastTimer = null;
function toast(msg) { const t = $('toast'); t.textContent = msg; t.hidden = false; clearTimeout(toastTimer); toastTimer = setTimeout(() => { t.hidden = true; }, 5000); }
let lastDev = null;
function setDevice(ok, name, err) {
  lastDev = [ok, name, err];
  const p = $('pDev');
  p.textContent = ok ? '♪ ' + TN(name) : T('no audio') + (err ? ': ' + TN(err) : '');
  p.className = 'pill ' + (ok ? 'ok' : 'bad');
  p.title = (ok ? T('Audio output: ') + name : T('No audio output: analysis and export work, listening does not.')) + (PLUGIN ? '' : ' · ' + T('click to choose'));
}

// ---------- eventi dal servizio
function smooth(prev, next, rel) {
  if (!prev || prev.length !== next.length) return next.slice();
  for (let i = 0; i < next.length; i++) prev[i] = next[i] > prev[i] ? next[i] : prev[i] * rel + next[i] * (1 - rel);
  return prev;
}
// 08/12/2026: gli eventi arrivati prima che tutti gli script della pagina siano caricati (modules.js, instances.js...)
// aspettano DOMContentLoaded. Prima un "hello" precoce chiamava helpFor (modules.js) non ancora definita: il gestore si
// fermava a meta' e la pagina restava senza analizzatore e misuratori dal vivo (trovato da tests/canali-vista.js).
const evWait = []; let evReady = document.readyState !== 'loading';
if (!evReady) document.addEventListener('DOMContentLoaded', () => { evReady = true; for (const e of evWait.splice(0)) onServiceEvent(e); });
P.onEvent(ev => { if (evReady) onServiceEvent(ev); else evWait.push(ev); });
function onServiceEvent(ev) {
  chOnEvent(ev);  // 1.6: dati per canale (channels.js)
  if (typeof edOnEvent === 'function') edOnEvent(ev);  // Suite: edizioni del plugin (edition.js)
  switch (ev.type) {
    case 'hello': {
      S.table = ev.paramTable || []; S.byId = {};
      for (const i of S.table) S.byId[i.id] = i;
      S.params = Object.assign({}, ev.params);
      if (ev.learnMax) S.learnMax = ev.learnMax;
      if (ev.version) S.version = ev.version;
      S.legacy = ev.legacyDefaults || []; S.stateVersion = ev.stateVersion || 1;  // 1.6: migrazione (Params.h, kLegacy)
      if (ev.remotePages) { S.remotePages = ev.remotePages; S.remotePage = ev.remotePage || 0; }  // plug-in: pagine per i controller (extras.js)
      if (S.savedParams && !PLUGIN) { for (const k in S.savedParams) if (k in S.byId) S.params[k] = S.savedParams[k]; applyLegacy(S.params, S.savedParams, S.savedParamsVersion); P.send({ cmd: 'params', params: S.params }); S.savedParams = null; }
      S.model = !!ev.model;
      buildPanels();
      if (S.match) P.send({ cmd: 'match', on: true });
      setDevice(ev.audioOk, ev.device);
      if (!PLUGIN && S.audioOut && (S.audioOut.driver || S.audioOut.id)) P.send({ cmd: 'setDevice', driver: S.audioOut.driver, id: S.audioOut.id });  // uscita scelta l'ultima volta
      break;
    }
    case 'audio':
      setDevice(ev.ok, ev.device, ev.error);
      if (ev.fallback) toast(T('The chosen audio output is not available: using the system default.') + (ev.error ? ' (' + TN(ev.error) + ')' : ''));
      if (typeof onAudioOut === 'function') onAudioOut(ev);
      break;
    case 'devices': if (typeof onAudioDevices === 'function') onAudioDevices(ev); break;
    case 'remotePage': S.remotePage = ev.page; if (typeof onRemotePage === 'function') onRemotePage(); break;
    case 'service': if (!ev.ok) toast(ev.error); break;
    case 'notice': if (ev.message) toast(TN(ev.message)); break;  // 1.6: es. multicanale su un'uscita stereo (si sente la coppia L/R)
    case 'account': onAccountEvent(ev); break;  // email non piu' accettata dal server (email.js)
    case 'busy': S.busy[ev.what] = ev.on; if (ev.what === 'auto' && !ev.on) S.mlProg = null; break;
    case 'progress': if (ev.task === 'auto') { S.mlProg = ev.value; refreshUI(); } break;
    case 'loaded':
      S.loaded = ev; S.path = ev.path; S.dur = ev.seconds; S.fs = ev.sampleRate; S.before = ev.analysis; S.after = null;
      S.peaksIn = ev.peaks; S.peaksOut = null; S.loudIn = ev.loudness; S.loudOut = null; S.t = 0; S.notes = []; S.playing = false;
      S.detectedStyle = null; S.recog = null; V.t0 = V.t1 = 0;
      setSpectrogram('sgPre', ev.spectrogram); setSpectrogram('sgPost', null);
      $('expMsg').textContent = '';
      break;
    case 'preview':
      S.after = ev.after; S.peaksOut = ev.peaks; S.matchGain = ev.matchGainDb;
      if (ev.spectrogram) setSpectrogram('sgPost', ev.spectrogram); if (ev.loudness) S.loudOut = ev.loudness;
      break;
    case 'auto':
      Object.assign(S.params, ev.params); syncAll();
      S.before = ev.before; S.after = ev.after; S.peaksOut = ev.peaks; S.matchGain = ev.matchGainDb; S.notes = ev.notes || [];
      if (ev.detectedStyle && STYLES[ev.detectedStyle]) S.detectedStyle = ev.detectedStyle;
      if (ev.recognition) S.recog = ev.recognition;
      if (ev.spectrogram) setSpectrogram('sgPost', ev.spectrogram); if (ev.loudness) S.loudOut = ev.loudness;
      saveSettings();
      break;
    case 'recognized':
      if (ev.path !== S.path) return;
      S.recog = ev.recognition; if (STYLES[S.recog.style]) S.detectedStyle = S.recog.style;
      break;
    case 'state': S.playing = ev.playing; S.bypass = ev.bypass; S.match = ev.match; if (!S.playing) S.t = ev.t; break;
    case 'ended': S.playing = false; S.t = 0; break;
    case 'meters': {
      S.t = ev.t; S.meters = ev;
      $('mM').textContent = lufs(ev.momentary); $('mS').textContent = lufs(ev.shortTerm); $('mTP').textContent = ev.truePeak > -90 ? num(ev.truePeak, 1) : '–';
      $('tpBox').classList.toggle('hot', ev.truePeak > S.ceiling + 0.05 && !S.bypass);
      const v = isFinite(ev.shortTerm) && ev.shortTerm != null ? ev.shortTerm : ev.momentary;
      $('lufsFill').style.width = (v == null || !isFinite(v) ? 0 : Math.max(0, Math.min(100, (v + 40) / 40 * 100))) + '%';
      (ev.gr || []).forEach((gr, i) => { const e = $('gr' + i); if (e) { e.style.height = Math.min(100, gr / 12 * 100) + '%'; $('grV' + i).textContent = (gr > 0.05 ? num(-gr, 1) : num(0, 1)) + ' dB'; } });
      const cg = Math.max(...(ev.gr || [0])); if ($('compAct')) $('compAct').style.width = Math.min(100, cg / 8 * 100) + '%';
      if ($('limAct')) $('limAct').style.width = Math.min(100, (ev.limiter || 0) / 8 * 100) + '%';
      if (ev.dyn) { S.dyn = ev.dyn; onDynMeters(ev.dyn); }
      S.grHist.push(ev.limiter || 0); if (S.grHist.length > 300) S.grHist.shift();
      $('time').textContent = fmtTime(S.t, true);
      dirty.display = dirty.panel = true;
      return;
    }
    case 'scope': {
      V.live = smooth(V.live, ev.post, 0.82); V.livePre = smooth(V.livePre, ev.pre, 0.82);
      if (!V.holdPost || V.holdPost.length !== ev.post.length) V.holdPost = ev.post.slice();
      else for (let i = 0; i < ev.post.length; i++) V.holdPost[i] = Math.max(ev.post[i], V.holdPost[i] - 0.25);
      sonoPush(V.source === 'pre' ? ev.pre : ev.post);
      V.vs = ev.vs; V.peak = ev.peak; V.rms = ev.rms; V.corrHist.push(ev.corr); if (V.corrHist.length > 300) V.corrHist.shift();
      if (ev.ca) { V.ca = smooth(V.ca, ev.ca, 0.82); V.cb = smooth(V.cb, ev.cb, 0.82); }
      drawVs($('sideVs'));
      $('corrDot').style.left = ((ev.corr + 1) / 2 * 100) + '%';
      if (ev.chPeak && ev.chPeak.length > 2) updateLevels(ev.chPeak, ev.chRms); else updateLevels(ev.peak, ev.rms);
      dirty.display = dirty.panel = true;
      return;
    }
    case 'reference': if ((ev.path || null) !== S.refPath) S.refLoud = false; S.ref = ev.path ? ev.analysis : null; S.refPath = ev.path || null; break;  // 1.6: 'anche il loudness' si sceglie per ogni riferimento
    case 'params': Object.assign(S.params, ev.params); syncAll(); break;  // cambi dall'automazione della DAW
    case 'learn': S.learning = !!ev.on; S.learnSec = ev.seconds || 0; break;
    case 'notes': S.notes = ev.notes || []; if (ev.detectedStyle && STYLES[ev.detectedStyle]) S.detectedStyle = ev.detectedStyle; break;
    case 'exported': {
      const m = $('expMsg'); m.innerHTML = '';
      m.append(T('Exported: ') + baseName(ev.path) + ' · ' + num(ev.after.integratedLufs, 1) + ' LUFS · ' + num(ev.after.truePeakDb, 2) + ' dBTP' + (ev.sampleRate ? ' · ' + num(ev.sampleRate / 1000, 1) + ' kHz' : '') + ' · ');
      const a = document.createElement('a'); a.textContent = T('Show file'); a.onclick = () => P.reveal(ev.path); m.append(a);
      break;
    }
    case 'error': toast(TN(ev.message)); break;
    default: return;
  }
  refreshUI();
}

// ---------- azioni
function loadPath(p) {
  if (!p) return;
  if (!AUDIO_RE.test(p)) { toast(T('Unsupported format: open a WAV, AIFF, MP3, M4A/AAC, FLAC or CAF file.')); return; }
  P.send({ cmd: 'load', path: p });
}
function togglePlay() { if (S.loaded) P.send({ cmd: S.playing ? 'pause' : 'play' }); }
function runAuto() {
  if (!S.loaded) return;
  const msg = { cmd: 'auto', style: S.style, ceiling: S.ceiling, useReference: true, referenceLoudness: S.refLoud };
  if (S.targetKey !== 'style') msg.target = currentTarget();  // "Dal genere": l'obiettivo lo sceglie il profilo nel motore
  P.send(msg);
}
async function doExport(given) {
  if (!S.loaded) return;
  const base = baseName(S.path).replace(/\.(wav|wave)$/i, ''), dir = S.path.slice(0, Math.max(S.path.lastIndexOf('/'), S.path.lastIndexOf('\\')) + 1);
  const p = given || await P.save(dir + base + ' - master.wav');
  if (!p) return;
  P.send({ cmd: 'export', path: p, bits: S.bits, sampleRate: S.rate || 0, dither: S.bits !== 32 && S.ditherMode !== 'off', noiseShaping: S.bits !== 32 && S.ditherMode === 'shaped' });
}
function setTheme(t) { S.theme = t; document.body.className = bodyClass(); repaintSpectrograms(); refreshUI(); }

$('btnOpen').onclick = $('btnOpen2').onclick = async () => loadPath(await P.open('song'));
$('btnPlay').onclick = togglePlay;
$('btnStart').onclick = () => { if (S.loaded) { S.t = 0; P.send({ cmd: 'seek', t: 0 }); refreshUI(); } };
document.querySelectorAll('#ab button').forEach(b => { b.onclick = () => P.send({ cmd: 'bypass', on: b.dataset.v === 'orig' }); });
$('match').onchange = () => { S.match = $('match').checked; P.send({ cmd: 'match', on: S.match }); saveSettings(); refreshUI(); };
$('btnTheme').onclick = () => { setTheme(S.theme === 'dark' ? 'light' : 'dark'); saveSettings(); };
// i moduli della catena li crea modules.js (ordine e moduli aggiuntivi variabili)
document.querySelectorAll('#eqBands button').forEach(b => { b.onclick = () => { S.eqBand = b.dataset.b; buildEqKnobs(); syncAll(); saveSettings(); }; });
document.querySelectorAll('#styles button').forEach(b => { b.onclick = () => { S.style = b.dataset.style; saveSettings(); refreshUI(); }; });
document.querySelectorAll('#targets button').forEach(b => { b.onclick = e => { S.targetKey = e.target.tagName === 'INPUT' ? 'custom' : b.dataset.t; saveSettings(); refreshUI(); }; });
$('customTarget').onchange = () => { const v = Number($('customTarget').value); if (isFinite(v)) S.customTarget = Math.max(-30, Math.min(-5, v)); S.targetKey = 'custom'; saveSettings(); refreshUI(); };
document.querySelectorAll('#ceilings button').forEach(b => { b.onclick = () => { S.ceiling = Number(b.dataset.c); saveSettings(); refreshUI(); }; });
$('btnRef').onclick = async () => { const p = await P.open('reference'); if (p) P.send({ cmd: 'reference', path: p }); };
$('btnRefClear').onclick = () => P.send({ cmd: 'clearReference' });
$('refLoud').onchange = () => { S.refLoud = $('refLoud').checked; saveSettings(); };
$('btnAuto').onclick = runAuto;
$('btnLearn').onclick = () => { P.send({ cmd: 'learn', on: !S.learning }); };
$('btnReset').onclick = () => {
  const all = {}; for (const i of S.table) { S.params[i.id] = i.default; all[i.id] = i.default; }
  P.send({ cmd: 'params', params: all }); syncAll(); S.notes = []; saveSettings(); refreshUI();
};
$('bits').onchange = () => { S.bits = Number($('bits').value); saveSettings(); refreshUI(); };
$('rate').onchange = () => { S.rate = Number($('rate').value); saveSettings(); };
$('ditherMode').onchange = () => { S.ditherMode = $('ditherMode').value; saveSettings(); };
$('btnExport').onclick = () => doExport();
$('tpBox').onclick = () => { P.send({ cmd: 'resetMeters' }); $('mTP').textContent = '–'; };

// viste del display
document.querySelectorAll('#views button').forEach(b => { b.onclick = () => { V.view = b.dataset.view; saveSettings(); refreshUI(); }; });
document.querySelectorAll('#source button').forEach(b => { b.onclick = () => { V.source = b.dataset.s; saveSettings(); refreshUI(); }; });
$('blend').oninput = () => { V.blend = $('blend').value / 100; dirty.display = true; saveSettings(); };
$('floor').oninput = () => { V.floor = -Number($('floor').value); $('floorV').textContent = -V.floor + ' dB'; repaintSpectrograms(); dirty.display = true; saveSettings(); };
$('btnZoomOut').onclick = () => { V.t0 = V.t1 = 0; dirty.display = true; };
const dc = $('dcanvas');
const timed = () => ['spectrogram', 'waveform', 'loudness'].includes(V.view) && S.loaded;
const plotFrac = e => { const r = dc.getBoundingClientRect(), left = 44, right = V.view === 'spectrogram' || V.view === 'waveform' ? 8 : 10; return Math.max(0, Math.min(1, (e.clientX - r.left - left) / (r.width - left - right))); };
dc.addEventListener('wheel', e => {
  if (!timed()) return;
  if (chScrolling() && !e.ctrlKey && !e.metaKey && !e.shiftKey && Math.abs(e.deltaY) >= Math.abs(e.deltaX)) return;  // 1.6: scorre le corsie dei canali
  e.preventDefault();
  if (e.shiftKey || Math.abs(e.deltaX) > Math.abs(e.deltaY)) pan((e.deltaX || e.deltaY) / 600, S.dur);
  else zoomAt(plotFrac(e), Math.pow(1.0015, e.deltaY), S.dur);
  dirty.display = true;
}, { passive: false });
dc.addEventListener('mousemove', e => { const r = $('display').getBoundingClientRect(); V.hover = { x: e.clientX - r.left, y: e.clientY - r.top }; dirty.display = true; });
dc.addEventListener('mouseleave', () => { V.hover = null; $('readout').textContent = ''; dirty.display = true; });
dc.addEventListener('click', e => {
  if (!timed() || e.target.closest('button')) return;
  const [a, b] = timeWindow(S.dur), t = a + plotFrac(e) * (b - a);
  S.t = t; P.send({ cmd: 'seek', t }); $('time').textContent = fmtTime(t, true); dirty.display = true;
});
dc.addEventListener('dblclick', () => { V.t0 = V.t1 = 0; dirty.display = true; });

// trascina e rilascia
window.addEventListener('dragover', e => { e.preventDefault(); dc.classList.add('over'); });
window.addEventListener('dragleave', e => { if (!e.relatedTarget) dc.classList.remove('over'); });
window.addEventListener('drop', e => {
  e.preventDefault(); dc.classList.remove('over');
  const f = e.dataTransfer.files && e.dataTransfer.files[0]; if (f) loadPath(P.pathForFile(f));
});
// plugin: il rilascio lo gestisce la vista nativa (WebEditor.mm) e passa qui il percorso del file
window.__dragOver = on => dc.classList.toggle('over', !!on);
window.__dropPath = p => { dc.classList.remove('over'); loadPath(p); };
window.addEventListener('keydown', e => {
  if (e.target.tagName === 'INPUT' && e.target.type === 'number') return;
  if (e.code === 'Space') { e.preventDefault(); togglePlay(); }
  else if (e.key === 'b' || e.key === 'B') P.send({ cmd: 'bypass', on: !S.bypass });
  else if (/^[1-6]$/.test(e.key) && !e.metaKey) { V.view = ['spectrogram', 'waveform', 'sonogram', 'spectrum', 'loudness', 'stereo'][e.key - 1]; refreshUI(); }
});
function relang() { applyLang(); chRelang(); if (lastDev) setDevice(...lastDev); if (S.table.length) buildPanels(); repaintSpectrograms(); refreshUI(); }
window.addEventListener('resize', () => { dirty.display = dirty.panel = true; drawAnalysis(); });

// ---------- ciclo di disegno: ridisegna solo ciò che è cambiato
const dirty = { display: true, panel: true, side: true };
function frame() {
  if (dirty.display) { dirty.display = false; drawDisplay(); }
  if (dirty.panel) { dirty.panel = false; if (S.mod === 'ms') drawMsPanel(); else if (S.mod === 'eq') drawEqPanel(); else if (S.mod === 'lim') drawGrPanel(); }
  if (dirty.side) { dirty.side = false; drawVs($('sideVs')); }
  requestAnimationFrame(frame);
}

// ---------- avvio: impostazioni salvate
window.addEventListener('DOMContentLoaded', async () => {  // dopo tutti gli script (extras.js compreso)
  buildScale(); setupEqCanvas(); setupMsCanvas();
  await initPrefs();  // lingua e guida: preferenze globali (extras.js)
  const s = await P.loadSettings();
  if (s) {
    for (const k of ['style', 'targetKey', 'customTarget', 'ceiling', 'bits', 'rate', 'ditherMode', 'match', 'mod', 'eqBand', 'theme']) if (s[k] != null) S[k] = s[k];
    if (s.dither === false && s.ditherMode == null) S.ditherMode = 'off';
    for (const k of ['view', 'source', 'blend', 'floor']) if (s[k] != null) V[k] = s[k];
    if (!STYLES[S.style] && S.style !== 'auto') S.style = 'auto';
    if (s.params) { S.savedParams = s.params; S.savedParamsVersion = s.paramsVersion || 1; }  // 1.6: settings v2 = parametri della 1.5 (versione 1)
    if (s.audioOut && typeof s.audioOut === 'object') S.audioOut = { driver: String(s.audioOut.driver || ''), id: String(s.audioOut.id || '') };
  }
  $('blend').value = Math.round(V.blend * 100); $('floor').value = -V.floor;
  document.body.className = bodyClass();
  if (PLUGIN) {
    $('dzTitle').textContent = 'Press Listen and play the track in the DAW';
    $('dzSub').textContent = 'or analyse a file';
    $('btnOpen2').textContent = 'Open a file…';
  }
  applyLang();
  selectMod(S.mod);
  refreshUI();
  requestAnimationFrame(frame);
  afterStart();  // finestra di sostegno e guida al primo avvio (extras.js)
});

// ---------- gancio per la prova automatica (PRECISION_SELFTEST)
window.__precision = {
  load: p => loadPath(p), runAuto, play: () => P.send({ cmd: 'play' }),
  tab: t => selectMod(t === 'auto' ? 'assist' : t === 'manual' ? 'eq' : t),
  mod: m => selectMod(m), view: v => { V.view = v; refreshUI(); }, theme: t => setTheme(t),
  setParam: (id, v) => setParam(id, v), exportTo: p => doExport(p),
  summary: () => ({ file: $('fileName').textContent, device: $('pDev').textContent, time: $('time').textContent, notes: S.notes,
    before: S.before && S.before.integratedLufs, after: S.after && S.after.integratedLufs, knobs: Object.keys(knobs).length,
    momentary: $('mM').textContent, mod: S.mod, view: V.view, style: S.style, target: currentTarget(), params: S.params })
};
