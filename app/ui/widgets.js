// FCP PRECISION · componenti dell'interfaccia: formati, manopole, mappa colori, tele (canvas), assi.
'use strict';

// ---------- formati (decimali con il punto in inglese e la virgola in italiano, segno meno tipografico)
const num = (v, d = 1) => {
  if (v == null || !isFinite(v)) return '–';
  const t = v.toFixed(d);
  return (/^-0[.,]?0*$/.test(t) ? t.slice(1) : t).replace('.', DEC()).replace('-', '−');
};
const DEC = () => (typeof LANG !== 'undefined' && LANG.cur === 'it') ? ',' : '.';
const sgn = (v, d = 1) => (v == null || !isFinite(v)) ? '–' : (v > 0.00001 ? '+' : '') + num(v, d);
function fmtTime(t, ms = false) {
  t = Math.max(0, t || 0);
  const m = Math.floor(t / 60), s = t - m * 60;
  return ms ? String(m).padStart(2, '0') + ':' + s.toFixed(3).padStart(6, '0').replace('.', DEC()) : m + ':' + String(Math.floor(s)).padStart(2, '0');
}
const fmtHz = f => f >= 1000 ? num(f / 1000, f >= 10000 ? 1 : 2) + ' kHz' : Math.round(f) + ' Hz';
function fmtParam(info, v) {
  if (info.fmt) return info.fmt(v);  // manopole a scatti o con una scala propria (pannelli 1.5)
  switch (info.unit) {
    case 'Hz': return v < 10 ? T('off') : fmtHz(v);
    case 'dB': return sgn(v, 1) + ' dB';
    case 'dBTP': return num(v, 1) + ' dBTP';
    case 'ms': return v < 10 ? num(v, 1) + ' ms' : Math.round(v) + ' ms';
    case ':1': return num(v, 2) + ':1';
    case '%': return (info.min < 0 && v > 0.5 ? '+' : '') + Math.round(v) + ' %';
    case 'dBFS': return num(v, 1) + ' dBFS';
    default: return /^width(Low|Mid|High)?$/.test(info.id) ? Math.round(v * 100) + ' %' : num(v, 2);
  }
}

// ---------- valore <-> posizione 0..1 (logaritmica per Hz, ms e rapporto)
const isLog = info => info.unit === 'Hz' || info.unit === 'ms' || info.unit === ':1';
// manopole a scatti: info.steps = valori reali ammessi, posizioni equidistanti come su un commutatore
const nearStep = (steps, v) => { let b = 0; for (let i = 1; i < steps.length; i++) if (Math.abs(steps[i] - v) < Math.abs(steps[b] - v)) b = i; return b; };
function toNorm(info, v) {
  if (info.steps) return info.steps.length > 1 ? nearStep(info.steps, v) / (info.steps.length - 1) : 0;
  if (!isLog(info)) return (v - info.min) / (info.max - info.min);
  const lo = info.min > 0 ? info.min : 10;
  if (info.min <= 0 && v < 10) return 0;
  return Math.log(Math.max(lo, v) / lo) / Math.log(info.max / lo);
}
function fromNorm(info, n) {
  n = Math.max(0, Math.min(1, n));
  if (info.steps) return info.steps[Math.round(n * (info.steps.length - 1))];
  let v;
  if (!isLog(info)) v = info.min + (info.max - info.min) * n;
  else {
    const lo = info.min > 0 ? info.min : 10;
    if (info.min <= 0 && n <= 0.005) return 0;
    v = lo * Math.pow(info.max / lo, n);
  }
  return roundParam(info, v);
}
function roundParam(info, v) {
  if (info.steps) return info.steps[nearStep(info.steps, v)];
  const step = info.unit === 'Hz' ? (v < 100 ? 1 : v < 1000 ? 5 : 50) : info.unit === 'ms' ? (v < 10 ? 0.1 : 1)
    : info.unit === ':1' ? 0.05 : /Q$/.test(info.id) || /^width(Low|Mid|High)?$/.test(info.id) ? 0.01 : info.unit === '%' ? 1 : 0.1;
  return Number(Math.min(info.max, Math.max(info.min, Math.round(v / step) * step)).toFixed(4));
}


// ---------- 04/12 (tester: "inserire i valori numerici tramite tastiera facendo doppio click sul numero"):
// doppio clic sul numero sotto la manopola -> casella; Invio o Tab applica, Esc o clic altrove annulla.
// Il doppio clic sulla manopola resta "valore predefinito".
const isPct = info => /^width(Low|Mid|High)?$/.test(info.id);
function numEntry(anchor, info, cur, apply) {
  document.querySelectorAll('.numentry').forEach(n => n.remove());
  const r = anchor.getBoundingClientRect(), i = document.createElement('input');
  i.type = 'text'; i.className = 'numentry'; i.inputMode = 'decimal'; i.spellcheck = false;
  const shown = isPct(info) ? Math.round(cur * 100) : info.unit === 'Hz' ? Math.round(cur) : +Number(cur).toFixed(info.unit === ':1' || /Q$/.test(info.id) ? 2 : 1);
  i.value = String(shown).replace('.', DEC());
  const lo = fmtParam(info, info.steps ? info.steps[0] : info.min), hi = fmtParam(info, info.steps ? info.steps[info.steps.length - 1] : info.max);
  i.title = lo + ' … ' + hi;
  const w = Math.max(64, r.width + 14);
  Object.assign(i.style, { position: 'fixed', zIndex: 99999, left: Math.max(2, Math.min(innerWidth - w - 2, r.left + r.width / 2 - w / 2)) + 'px', top: Math.max(2, Math.min(innerHeight - 24, r.top + r.height / 2 - 11)) + 'px', width: w + 'px' });
  document.body.appendChild(i); i.focus(); i.select();
  let done = false;
  const close = () => { done = true; i.remove(); };
  const ok = () => {
    if (done) return;
    let t = String(i.value).trim().toLowerCase().replace(',', '.').replace(/[−–]/g, '-'), k = /k\s*(hz)?$/.test(t) ? 1000 : 1;
    let v = parseFloat(t.replace(/[^\d.eE+\-]/g, '')); close();
    if (!isFinite(v)) return;
    v *= k; if (isPct(info)) v /= 100;
    v = roundParam(info, Math.min(info.max ?? v, Math.max(info.min ?? v, v)));
    apply(v);
  };
  i.addEventListener('keydown', e => { e.stopPropagation(); if (e.key === 'Enter' || e.key === 'Tab') { e.preventDefault(); ok(); } else if (e.key === 'Escape') { e.preventDefault(); close(); } });
  ['keyup', 'keypress', 'pointerdown', 'click', 'dblclick', 'wheel'].forEach(ev => i.addEventListener(ev, e => e.stopPropagation()));
  i.addEventListener('blur', () => { if (!done) close(); });
}

// ---------- manopola: trascina in verticale (Maiusc = fine), rotellina, doppio clic = predefinito
const SVGNS = 'http://www.w3.org/2000/svg';
function arcPath(cx, cy, r, a0, a1) {
  const p = a => [cx + r * Math.cos(a), cy + r * Math.sin(a)];
  const [x0, y0] = p(a0), [x1, y1] = p(a1);
  return `M${x0.toFixed(2)} ${y0.toFixed(2)}A${r} ${r} 0 ${a1 - a0 > Math.PI ? 1 : 0} 1 ${x1.toFixed(2)} ${y1.toFixed(2)}`;
}
// cappucci colorati come sulle console: rosso livelli, blu frequenze, verde rapporti e Q, grigio tempi, giallo mix
function capColor(id) {
  id = String(id || '');
  if (/mix|blend|amount/i.test(id)) return 'yellow';
  if (/freq|hpf|lpf|xo|cross|hz|shuffle/i.test(id)) return 'blue';
  if (/ratio|q$|Q$|width|knee|range/i.test(id)) return 'green';
  if (/attack|release|lookahead|time|hold/i.test(id)) return 'grey';
  if (/thresh|gain|drive|makeup|ceiling|level|trim|boost|cut|output|input/i.test(id)) return 'red';
  return 'cream';
}
let knobDefsDone = false;
function knobDefs() {
  if (knobDefsDone) return; knobDefsDone = true;
  const d = document.createElementNS(SVGNS, 'svg');
  d.setAttribute('width', 0); d.setAttribute('height', 0); d.setAttribute('aria-hidden', 'true'); d.style.position = 'absolute';
  d.innerHTML = '<defs><radialGradient id="kSkirt" cx=".4" cy=".3" r=".8"><stop offset="0" stop-color="#4a4e54"/><stop offset=".7" stop-color="#25282c"/><stop offset="1" stop-color="#141618"/></radialGradient>'
    + '<linearGradient id="kArc" gradientUnits="userSpaceOnUse" x1="8" y1="52" x2="52" y2="8"><stop offset="0" stop-color="#E8A935"/><stop offset="1" stop-color="#5DB6E8"/></linearGradient>'
    + '<radialGradient id="kDisc" cx=".42" cy=".32" r=".8"><stop offset="0" stop-color="#3A3536"/><stop offset="1" stop-color="#1F1B1C"/></radialGradient>'
    + '<radialGradient id="kDiscL" cx=".42" cy=".32" r=".8"><stop offset="0" stop-color="#FFFFFF"/><stop offset="1" stop-color="#E9E3DA"/></radialGradient>'
    + '<radialGradient id="kShine" cx=".35" cy=".28" r=".75"><stop offset="0" stop-color="#fff" stop-opacity=".55"/><stop offset=".45" stop-color="#fff" stop-opacity=".08"/><stop offset="1" stop-color="#000" stop-opacity=".35"/></radialGradient></defs>';
  document.body.appendChild(d);
}
// scale serigrafate intorno alle manopole, come sui frontali hardware (valori nell'unita' del parametro)
const KNOB_SCALES = {
  glueThreshold: [-40, -30, -20, -10, 0], glueRatio: [1.5, 2, 4, 10], glueAttack: [0.1, 0.3, 1, 3, 10, 30, 100],
  glueRelease: [50, 100, 300, 600, 1500], glueHpf: [0, 60, 120, 200, 300], glueMix: [0, 50, 100], glueMakeup: [-6, 0, 6, 12],
  ceiling: [-6, -3, -1, 0], limiterRelease: [1, 10, 100, 1000], clipThreshold: [-12, -9, -6, -3, 0], clipKnee: [0, 50, 100],
  satDrive: [0, 6, 12, 18], satMix: [0, 50, 100], inputGain: [-24, -12, 0, 12, 24],
  deessFreq: [3000, 5000, 8000, 12000], deessThr: [-60, -40, -20, 0], deessRange: [0, 6, 12],
  lowShelfGain: [-12, -6, 0, 6, 12], lowMidGain: [-12, -6, 0, 6, 12], highMidGain: [-12, -6, 0, 6, 12], highShelfGain: [-12, -6, 0, 6, 12],
  width: [0, 1, 2], transAttack: [-100, 0, 100], transSustain: [-100, 0, 100],
};
const scaleLabel = v => { const a = Math.abs(v); if (a >= 1000) return (v / 1000) + 'k'; if (a > 0 && a < 1) return String(v).replace(/^(-?)0\./, '$1.'); return String(v); };
// 1.6 beta: Knob e DualKnob costruiscono le manopole del sistema hardware (hw-components.js), stessa API (el, value, set,
// setF, setG). Le classi sotto restano come ripiego se hw-components.js non c'e' (window.HW assente).
const HW_SIZE = { xs: 's', s: 's', m: 'm', l: 'l', xl: 'xl' };
class Knob {
  constructor(info, label, onChange, size = 'm') {
    if (typeof HW !== 'undefined' && HW.HWKnob) {
      const k = new HW.HWKnob(info, label, onChange, HW_SIZE[size] || 'm', { scale: KNOB_SCALES[info.id], cap: info.cap });
      k.el.classList.add('knob');   // compatibilita': tests/editor_test.mm conta le .knob
      if (!k.el.title) k.el.title = (LANG.cur === 'it' ? info.it : info.en) + ' · ' + T('double click') + ': ' + fmtParam(info, info.default);
      return k;
    }
    this.info = info; this.onChange = onChange; this.value = info.default;
    const el = this.el = document.createElement('div');
    el.className = 'knob ' + size;
    el.title = (LANG.cur === 'it' ? info.it : info.en) + ' · ' + T('double click') + ': ' + fmtParam(info, info.default);
    const s = document.createElementNS(SVGNS, 'svg');
    s.setAttribute('viewBox', '0 0 60 60');
    knobDefs();
    el.classList.add('cap-' + capColor(info.id));
    const mk = (tag, attrs) => { const n = document.createElementNS(SVGNS, tag); for (const k in attrs) n.setAttribute(k, attrs[k]); return n; };
    this.track = mk('path', { class: 'k-track' });
    this.arc = mk('path', { class: 'k-arc' });
    // serigrafia: 11 tacche come sul pannello di una console
    const ticks = mk('g', { class: 'k-ticks' });
    for (let i = 0; i <= 10; i++) {
      const a = Math.PI * 0.75 + Math.PI * 1.5 * i / 10, r0 = 25.5, r1 = i % 5 === 0 ? 29.5 : 28;
      ticks.append(mk('line', { x1: 30 + r0 * Math.cos(a), y1: 30 + r0 * Math.sin(a), x2: 30 + r1 * Math.cos(a), y2: 30 + r1 * Math.sin(a), class: i % 5 === 0 ? 'big' : '' }));
    }
    const shadow = mk('circle', { cx: 30, cy: 31.5, r: 21, class: 'k-shadow' });
    const skirt = mk('circle', { cx: 30, cy: 30, r: 21, class: 'k-skirt', fill: 'url(#kSkirt)' });
    const knurl = mk('circle', { cx: 30, cy: 30, r: 20, class: 'k-knurl' });
    this.rot = mk('g', { class: 'k-rot' });
    const cap = mk('circle', { cx: 30, cy: 30, r: 13.5, class: 'k-cap' });
    const shine = mk('circle', { cx: 30, cy: 30, r: 13.5, fill: 'url(#kShine)', class: 'k-shine' });
    this.ptr = mk('line', { class: 'k-ptr', x1: 30, y1: 30, x2: 30, y2: 30 });
    this.rot.append(mk('line', { x1: 30, y1: 9.5, x2: 30, y2: 16.5, class: 'k-skirtptr' }), mk('line', { x1: 30, y1: 12.5, x2: 30, y2: 19.5, class: 'k-capptr' }));
    s.append(ticks, this.track, this.arc, shadow, skirt, knurl, cap, shine, this.rot, this.ptr);
    const sc = info.scale || (info.steps && info.steps.map(v => [v, info.stepLabel ? info.stepLabel(v) : scaleLabel(v)])) || KNOB_SCALES[info.id];
    if (sc) {
      el.classList.add('scaled');
      const g = mk('g', { class: 'k-scale' });
      // carattere della serigrafia proporzionato alla manopola: leggibile anche sulle piccole
      const [lr, lf] = { xl: [35.2, 5.2], l: [35.8, 6], m: [36.8, 7], s: [37.8, 8.2], xs: [38.5, 9] }[size] || [36.5, 6.5];
      for (const it of sc) {
        const v = Array.isArray(it) ? it[0] : it, lab = Array.isArray(it) ? it[1] : scaleLabel(v);
        if (!info.steps && (v < info.min || v > info.max)) continue;
        const a = Math.PI * 0.75 + Math.PI * 1.5 * toNorm(info, v), r = lr + (lab.length > 3 ? lf * 0.55 * Math.abs(Math.cos(a)) : 0);
        const t = mk('text', { x: (30 + r * Math.cos(a)).toFixed(1), y: (30 + r * Math.sin(a) + lf * 0.36).toFixed(1), 'font-size': lf });
        t.textContent = lab;
        g.append(t);
        // tacca serigrafata sotto ogni valore della scala
        g.append(mk('line', { class: 'k-stick', x1: (30 + 25.5 * Math.cos(a)).toFixed(2), y1: (30 + 25.5 * Math.sin(a)).toFixed(2), x2: (30 + 29.5 * Math.cos(a)).toFixed(2), y2: (30 + 29.5 * Math.sin(a)).toFixed(2) }));
      }
      s.append(g);
    }
    if (info.steps) el.classList.add('stepped');
    this.lab = document.createElement('span'); this.lab.className = 'k-label'; this.lab.textContent = label;
    this.val = document.createElement('span'); this.val.className = 'k-val';
    el.append(s, this.val, this.lab);
    this.track.setAttribute('d', arcPath(30, 30, 24, Math.PI * 0.75, Math.PI * 2.25));
    // centro: per i guadagni bipolari l'arco parte da zero
    this.bipolar = !info.steps && info.min < 0 && info.max > 0 && (info.unit === 'dB' || info.bipolar);
    let startY = 0, startN = 0;
    s.addEventListener('pointerdown', e => {
      e.preventDefault(); s.setPointerCapture(e.pointerId); startY = e.clientY; startN = toNorm(info, this.value); el.classList.add('drag');
    });
    s.addEventListener('pointermove', e => {
      if (!s.hasPointerCapture(e.pointerId)) return;
      const n = startN + (startY - e.clientY) / (e.shiftKey ? 900 : info.steps ? Math.max(120, 26 * info.steps.length) : 180);
      this.set(fromNorm(info, n), true);
    });
    s.addEventListener('pointerup', e => { s.releasePointerCapture(e.pointerId); el.classList.remove('drag'); window.__knobUp = performance.now(); });
    s.addEventListener('click', e => e.stopPropagation());
    s.addEventListener('dblclick', () => this.set(info.default, true));
    this.val.title = T('Double click: type a value');
    this.val.addEventListener('dblclick', e => { e.stopPropagation(); numEntry(this.val, info, this.value, v => this.set(v, true)); });
    s.addEventListener('wheel', e => { e.preventDefault(); const st = info.steps ? 1 / Math.max(1, info.steps.length - 1) : e.shiftKey ? 0.004 : 0.02; this.set(fromNorm(info, toNorm(info, this.value) - Math.sign(e.deltaY) * st), true); }, { passive: false });
  }
  set(v, user) {
    if (v == null || !isFinite(v)) return;
    this.value = v;
    const n = toNorm(this.info, v), a0 = Math.PI * 0.75, span = Math.PI * 1.5;
    const a = a0 + span * Math.max(0, Math.min(1, n));
    const z = this.bipolar ? a0 + span * toNorm(this.info, this.info.zero ?? 0) : a0;
    this.arc.setAttribute('d', Math.abs(a - z) < 0.01 ? '' : arcPath(30, 30, 24, Math.min(a, z), Math.max(a, z)));
    this.ptr.setAttribute('x1', 30 + 7 * Math.cos(a)); this.ptr.setAttribute('y1', 30 + 7 * Math.sin(a));
    this.ptr.setAttribute('x2', 30 + 15 * Math.cos(a)); this.ptr.setAttribute('y2', 30 + 15 * Math.sin(a));
    this.rot.setAttribute('transform', `rotate(${(a * 180 / Math.PI + 90).toFixed(2)} 30 30)`);
    this.val.textContent = fmtParam(this.info, v);
    this.el.classList.toggle('changed', Math.abs(v - this.info.default) > 1e-9);
    if (user) this.onChange(v);
  }
}

// ---------- manopola concentrica (EQ passivo): anello esterno a scatti = frequenza, manopola interna = guadagno.
// Si trascina l'anello o il centro; rotellina e doppio clic agiscono sulla parte sotto il puntatore.
class DualKnob {
  constructor(fInfo, gInfo, label, onF, onG, kind) {
    if (typeof HW !== 'undefined' && HW.HWDualKnob) { const k = new HW.HWDualKnob(fInfo, gInfo, label, onF, onG, kind || 'boost'); k.el.classList.add('dknob'); return k; }
    this.fInfo = fInfo; this.gInfo = gInfo; this.onF = onF; this.onG = onG; this.f = fInfo.default; this.g = gInfo.default;
    const el = this.el = document.createElement('div');
    el.className = 'dknob ' + (kind || '');
    const s = document.createElementNS(SVGNS, 'svg'); s.setAttribute('viewBox', '0 0 80 80');
    knobDefs();
    const mk = (tag, attrs) => { const n = document.createElementNS(SVGNS, tag); for (const k in attrs) n.setAttribute(k, attrs[k]); return n; };
    const A0 = Math.PI * 0.75, SP = Math.PI * 1.5, c = 40;
    const ang = (info, v) => A0 + SP * Math.max(0, Math.min(1, toNorm(info, v)));
    const sc = mk('g', { class: 'd-scale' });
    for (const v of fInfo.steps || []) {
      const a = ang(fInfo, v);
      const t = mk('text', { x: (c + 36 * Math.cos(a)).toFixed(1), y: (c + 36 * Math.sin(a) + 1.9).toFixed(1) });
      t.textContent = v >= 1000 ? String(+(v / 1000).toFixed(1)).replace(/^0\./, '.') + 'k' : String(v);
      sc.append(t, mk('line', { x1: (c + 30.5 * Math.cos(a)).toFixed(2), y1: (c + 30.5 * Math.sin(a)).toFixed(2), x2: (c + 32.5 * Math.cos(a)).toFixed(2), y2: (c + 32.5 * Math.sin(a)).toFixed(2) }));
    }
    this.ring = mk('g', {});
    this.ring.append(mk('circle', { cx: c, cy: c, r: 29.5, class: 'd-ring' }), mk('line', { x1: c, y1: c - 29, x2: c, y2: c - 22.5, class: 'd-rptr' }));
    this.track = mk('path', { class: 'd-track', d: arcPath(c, c, 20, A0, A0 + SP) });
    this.arc = mk('path', { class: 'd-arc' });
    this.cap = mk('g', {});
    this.cap.append(mk('circle', { cx: c, cy: c, r: 16, class: 'd-cap' }), mk('line', { x1: c, y1: c - 14.5, x2: c, y2: c - 8, class: 'd-cptr' }));
    s.append(sc, this.ring, this.track, this.arc, this.cap);
    this.vf = document.createElement('span'); this.vf.className = 'd-vf';
    this.vg = document.createElement('span'); this.vg.className = 'd-vg';
    const vals = document.createElement('div'); vals.className = 'd-vals'; vals.append(this.vf, this.vg);
    this.lab = document.createElement('span'); this.lab.className = 'k-label'; this.lab.textContent = label;
    el.append(s, vals, this.lab);
    this.ang = ang;
    const part = e => { const r = s.getBoundingClientRect(), x = (e.clientX - r.left) / r.width * 80 - c, y = (e.clientY - r.top) / r.height * 80 - c; return Math.hypot(x, y) > 23 ? 'f' : 'g'; };
    let drag = null, startY = 0, startN = 0;
    s.addEventListener('pointerdown', e => {
      e.preventDefault(); drag = part(e); s.setPointerCapture(e.pointerId); startY = e.clientY;
      startN = drag === 'f' ? toNorm(fInfo, this.f) : toNorm(gInfo, this.g); el.classList.add('drag', 'drag-' + drag);
    });
    s.addEventListener('pointermove', e => {
      if (!s.hasPointerCapture(e.pointerId)) { s.style.cursor = part(e) === 'f' ? 'grab' : 'ns-resize'; return; }
      if (drag === 'f') this.setF(fromNorm(fInfo, startN + (startY - e.clientY) / Math.max(140, 22 * (fInfo.steps || []).length)), true);
      else this.setG(fromNorm(gInfo, startN + (startY - e.clientY) / (e.shiftKey ? 900 : 180)), true);
    });
    s.addEventListener('pointerup', e => { s.releasePointerCapture(e.pointerId); el.classList.remove('drag', 'drag-f', 'drag-g'); drag = null; window.__knobUp = performance.now(); });
    s.addEventListener('click', e => e.stopPropagation());
    s.addEventListener('dblclick', e => { if (part(e) === 'f') this.setF(fInfo.default, true); else this.setG(gInfo.default, true); });
    this.vf.title = this.vg.title = T('Double click: type a value');
    this.vf.addEventListener('dblclick', e => { e.stopPropagation(); numEntry(this.vf, fInfo, this.f, v => this.setF(v, true)); });
    this.vg.addEventListener('dblclick', e => { e.stopPropagation(); numEntry(this.vg, gInfo, this.g, v => this.setG(v, true)); });
    s.addEventListener('wheel', e => {
      e.preventDefault(); const d = -Math.sign(e.deltaY);
      if (part(e) === 'f') this.setF(fromNorm(fInfo, toNorm(fInfo, this.f) + d / Math.max(1, (fInfo.steps || [0, 0]).length - 1)), true);
      else this.setG(fromNorm(gInfo, toNorm(gInfo, this.g) + d * (e.shiftKey ? 0.004 : 0.02)), true);
    }, { passive: false });
  }
  setF(v, user) {
    if (v == null || !isFinite(v)) return; this.f = v;
    this.ring.setAttribute('transform', `rotate(${(this.ang(this.fInfo, v) * 180 / Math.PI + 90).toFixed(2)} 40 40)`);
    this.vf.textContent = fmtParam(this.fInfo, v);
    if (user) this.onF(v);
  }
  setG(v, user) {
    if (v == null || !isFinite(v)) return; this.g = v;
    const a = this.ang(this.gInfo, v), a0 = Math.PI * 0.75;
    this.arc.setAttribute('d', a - a0 < 0.01 ? '' : arcPath(40, 40, 20, a0, a));
    this.cap.setAttribute('transform', `rotate(${(a * 180 / Math.PI + 90).toFixed(2)} 40 40)`);
    this.vg.textContent = fmtParam(this.gInfo, v);
    this.el.classList.toggle('changed', Math.abs(v - this.gInfo.default) > 1e-9);
    if (user) this.onG(v);
  }
}

// ---------- tela ad alta risoluzione
function fitCanvas(cv) {
  const r = cv.getBoundingClientRect(), d = window.devicePixelRatio || 1;
  const w = Math.max(1, Math.round(r.width * d)), h = Math.max(1, Math.round(r.height * d));
  if (cv.width !== w || cv.height !== h) { cv.width = w; cv.height = h; }
  const g = cv.getContext('2d'); g.setTransform(d, 0, 0, d, 0, 0);
  return { g, w: r.width, h: r.height, d };
}
const css = name => getComputedStyle(document.body).getPropertyValue(name).trim();

// ---------- mappa colori FCP "brace": nero, blu notte, signal, amber, crema
const COLORMAP = (() => {
  const stops = [[0, [7, 8, 11]], [0.22, [22, 28, 58]], [0.42, [26, 84, 108]], [0.58, [93, 182, 232]], [0.74, [232, 169, 53]], [0.9, [248, 222, 160]], [1, [255, 255, 250]]];
  const lut = new Uint8ClampedArray(256 * 3);
  for (let i = 0; i < 256; i++) {
    const t = i / 255; let k = 0; while (k < stops.length - 2 && t > stops[k + 1][0]) k++;
    const [t0, c0] = stops[k], [t1, c1] = stops[k + 1], f = (t - t0) / (t1 - t0);
    for (let j = 0; j < 3; j++) lut[i * 3 + j] = c0[j] + (c1[j] - c0[j]) * f;
  }
  return lut;
})();

function b64ToBytes(s) { const bin = atob(s), a = new Uint8Array(bin.length); for (let i = 0; i < bin.length; i++) a[i] = bin.charCodeAt(i); return a; }

// Assi frequenza (logaritmica) e tempo
const FREQ_TICKS = [20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000];
const fLabel = f => f >= 1000 ? f / 1000 + 'k' : String(f);
function niceStep(span, px, minPx = 70) {
  const raw = span * minPx / Math.max(1, px), p = Math.pow(10, Math.floor(Math.log10(raw)));
  for (const m of [1, 2, 5, 10]) if (m * p >= raw) return m * p;
  return 10 * p;
}

// menu a comparsa (+ Modulo, Preset): sotto il pulsante se ci sta, altrimenti dove c'e' piu' spazio (anche sopra);
// se non ci sta comunque si accorcia all'altezza libera e scorre. Mai fuori dalla finestra (plugin piccolo nella DAW).
function placeMenu(menu, r, gap = 6) {
  const M = 8;
  menu.style.maxHeight = ''; menu.style.overflowY = 'auto';
  const below = innerHeight - r.bottom - gap - M, above = r.top - gap - M, h = menu.offsetHeight;
  const down = h <= below || below >= above, room = down ? below : above;
  if (h > room) menu.style.maxHeight = Math.max(80, room) + 'px';
  const hh = menu.offsetHeight;
  const top = down ? r.bottom + gap : r.top - gap - hh;
  menu.style.top = Math.max(M, Math.min(innerHeight - M - hh, top)) + 'px';
  menu.style.left = Math.max(M, Math.min(innerWidth - menu.offsetWidth - M, r.right - menu.offsetWidth)) + 'px';
}
