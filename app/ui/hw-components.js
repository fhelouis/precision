// FCP PRECISION 1.6 beta - copia di docs/beta/design/components.js (sistema grafico hardware), caricata dopo widgets.js.
// 1.6 beta: la usano tutti i moduli (Knob e DualKnob di widgets.js costruiscono HWKnob / HWDualKnob).
// Aggiunte rispetto a components.js (segnate "app:"): scala filtrata sull'intervallo, doppio clic sul numero, rotellina e
// tastiera della manopola concentrica, window.__knobUp (la catena non riceve il clic di fine trascinamento).
// FCP PRECISION 1.6 · HARDWARE DESIGN SYSTEM · reference SVG/DOM generators (AGPL-3.0-only)
// Same API shape as app/ui/widgets.js so the implementation phase can swap them in:
//   new HWKnob(info, label, onChange, size)        ~ Knob      (el, value, set(v, user))
//   new HWDualKnob(fInfo, gInfo, label, onF, onG, kind) ~ DualKnob (el, setF, setG)
//   new HWNeedle({kind:'vu'|'gr'|'drive'})          ~ needle meters in modules.js (el, set(db))
//   HWToggle, HWButton, HWLed, HWSeg, HWLcd          new
// If widgets.js is loaded, its toNorm/fromNorm/fmtParam/roundParam/numEntry/T are used; otherwise minimal fallbacks.
'use strict';
(function (G) {
  const NS = 'http://www.w3.org/2000/svg';
  const A0 = Math.PI * 0.75, SPAN = Math.PI * 1.5;              // 7:30 -> 4:30, as widgets.js
  const mk = (tag, attrs, parent) => { const n = document.createElementNS(NS, tag); for (const k in attrs) n.setAttribute(k, attrs[k]); if (parent) parent.append(n); return n; };
  const hx = (tag, cls, txt) => { const e = document.createElement(tag); if (cls) e.className = cls; if (txt != null) e.textContent = txt; return e; };
  const f2 = v => v.toFixed(2);
  const pol = (c, r, a) => [c + r * Math.cos(a), c + r * Math.sin(a)];
  const arc = (c, r, a0, a1) => { const [x0, y0] = pol(c, r, a0), [x1, y1] = pol(c, r, a1); return `M${f2(x0)} ${f2(y0)}A${r} ${r} 0 ${a1 - a0 > Math.PI ? 1 : 0} 1 ${f2(x1)} ${f2(y1)}`; };

  // ---------- helpers from widgets.js, or fallbacks
  const W = {
    toNorm: G.toNorm || ((i, v) => i.steps ? i.steps.indexOf(v) / (i.steps.length - 1) : (v - i.min) / (i.max - i.min)),
    fromNorm: G.fromNorm || ((i, n) => { n = Math.max(0, Math.min(1, n)); return i.steps ? i.steps[Math.round(n * (i.steps.length - 1))] : +(i.min + (i.max - i.min) * n).toFixed(2); }),
    fmt: G.fmtParam || ((i, v) => i.fmt ? i.fmt(v) : (Math.round(v * 10) / 10) + (i.unit ? ' ' + i.unit : '')),
    T: G.T || (s => s),
    numEntry: G.numEntry || null,
  };
  const scaleLabel = v => { const a = Math.abs(v); if (a >= 1000) return (v / 1000) + 'k'; if (a > 0 && a < 1) return String(v).replace(/^(-?)0\./, '$1.'); return String(v).replace('-', '−'); };

  // ---------- cap role per parameter (PRECISION palette; replaces widgets.js capColor)
  function capRole(id) {
    id = String(id || '');
    if (/mix|blend|amount|dry|wet/i.test(id)) return 'mix';
    if (/cut|atten|ceiling|clipThr|clipThreshold/i.test(id)) return 'cut';
    if (/thresh/i.test(id)) return 'level';                 // before 'hold' (thresHOLD)
    if (/freq|hpf|lpf|xo|cross|hz|shuffle/i.test(id)) return 'freq';
    if (/ratio|q$|Q$|width|knee|range|bw|bandwidth/i.test(id)) return 'shape';
    if (/thresh|gain|drive|makeup|level|trim|boost|output|input|out$/i.test(id)) return 'level';
    if (/attack|release|lookahead|time|hold/i.test(id)) return 'time';
    return 'shape';
  }

  // ---------- one shared <defs> block (neutral gradients only: colour comes from CSS --cap)
  let defsDone = false;
  function defs() {
    if (defsDone) return; defsDone = true;
    const d = mk('svg', { width: 0, height: 0, 'aria-hidden': 'true' }); d.style.position = 'absolute';
    d.innerHTML = '<defs>'
      + '<radialGradient id="hwSkirt" cx=".38" cy=".3" r=".85"><stop offset="0" stop-color="#4C555C"/><stop offset=".55" stop-color="#2A3137"/><stop offset="1" stop-color="#101418"/></radialGradient>'
      + '<linearGradient id="hwSkirtSheen" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#fff" stop-opacity=".22"/><stop offset=".35" stop-color="#fff" stop-opacity="0"/><stop offset=".65" stop-color="#000" stop-opacity="0"/><stop offset="1" stop-color="#000" stop-opacity=".45"/></linearGradient>'
      + '<radialGradient id="hwDome" cx=".36" cy=".28" r=".85"><stop offset="0" stop-color="#fff" stop-opacity=".55"/><stop offset=".35" stop-color="#fff" stop-opacity=".08"/><stop offset=".75" stop-color="#000" stop-opacity=".12"/><stop offset="1" stop-color="#000" stop-opacity=".45"/></radialGradient>'
      + '<radialGradient id="hwDrop" cx=".5" cy=".5" r=".5"><stop offset=".62" stop-color="#000" stop-opacity=".6"/><stop offset="1" stop-color="#000" stop-opacity="0"/></radialGradient>'
      + '<linearGradient id="hwChrome" x1="0" y1="0" x2="1" y2="0"><stop offset="0" stop-color="#6E767C"/><stop offset=".3" stop-color="#F4F6F7"/><stop offset=".55" stop-color="#AEB5BA"/><stop offset="1" stop-color="#4C5459"/></linearGradient>'
      + '<radialGradient id="hwBall" cx=".35" cy=".3" r=".8"><stop offset="0" stop-color="#fff"/><stop offset=".45" stop-color="#C3C9CD"/><stop offset="1" stop-color="#4C5459"/></radialGradient>'
      + '<radialGradient id="hwNut" cx=".4" cy=".35" r=".8"><stop offset="0" stop-color="#D9DDE0"/><stop offset=".7" stop-color="#7E868C"/><stop offset="1" stop-color="#40474C"/></radialGradient>'
      + '<linearGradient id="hwDial" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#DDD2B8"/><stop offset=".7" stop-color="#CDBFA0"/><stop offset="1" stop-color="#AA9C7C"/></linearGradient>'
      + '<radialGradient id="hwDialGlow" cx=".5" cy="1.05" r=".9"><stop offset="0" stop-color="#FFE7B0" stop-opacity=".55"/><stop offset="1" stop-color="#FFE7B0" stop-opacity="0"/></radialGradient>'
      + '<linearGradient id="hwDialGlass" x1="0" y1="0" x2=".35" y2="1"><stop offset="0" stop-color="#fff" stop-opacity=".28"/><stop offset=".42" stop-color="#fff" stop-opacity=".05"/><stop offset=".43" stop-color="#fff" stop-opacity="0"/></linearGradient>'
      + '</defs>';
    document.body.appendChild(d);
  }

  // =====================================================================
  // ROTARY KNOB. viewBox 90x90, centre 45. Body (skirt) r 30 = the "size" in px (svg drawn at 1.5 x size).
  // Layers, back to front: printed face (ticks, numerals) · value arc · drop shadow · knurled skirt · skirt pointer · coloured cap · dome · cap pointer.
  // =====================================================================
  const FS = { s: 10.5, m: 8.6, l: 7.6, xl: 6.8 };              // numeral size in SVG units -> ~6.6-9 px on screen
  class HWKnob {
    constructor(info, label, onChange, size = 'm', opts = {}) {
      defs();
      this.info = info; this.onChange = onChange || (() => {}); this.value = info.default;
      const role = opts.cap || capRole(info.id);
      const el = this.el = hx('div', 'hw-knob ' + size + ' cap-' + role + (info.steps ? ' stepped' : ''));
      el.tabIndex = 0; el.setAttribute('role', 'slider'); el.setAttribute('aria-label', label);
      el.setAttribute('aria-valuemin', info.steps ? info.steps[0] : info.min); el.setAttribute('aria-valuemax', info.steps ? info.steps[info.steps.length - 1] : info.max);
      const s = this.svg = mk('svg', { viewBox: '0 0 90 90' });
      const C = 45, face = mk('g', { class: 'k-face' }, s);
      const fs = FS[size] || 8.6;
      // printed scale: numerals + major ticks at scale points, minor ticks between
      const sc = info.scale || (info.steps && info.steps.map(v => [v, info.stepLabel ? info.stepLabel(v) : scaleLabel(v)])) || opts.scale || null;
      this.labels = [];
      if (!info.steps) for (let i = 0; i <= 20; i++) {
        const a = A0 + SPAN * i / 20, [x0, y0] = pol(C, 34, a), [x1, y1] = pol(C, 36, a);
        mk('line', { x1: f2(x0), y1: f2(y0), x2: f2(x1), y2: f2(y1), class: 'k-minor' }, face);
      }
      if (sc) for (const it of sc) {
        const v = Array.isArray(it) ? it[0] : it, lab = Array.isArray(it) ? it[1] : scaleLabel(v);
        if (!info.steps && (v < info.min - 1e-9 || v > info.max + 1e-9)) continue;   // app: valori fuori scala
        const a = A0 + SPAN * W.toNorm(info, v);
        if (info.steps) mk('circle', { cx: f2(pol(C, 35, a)[0]), cy: f2(pol(C, 35, a)[1]), r: 1.6, class: 'k-dot' }, face);
        else { const [x0, y0] = pol(C, 34, a), [x1, y1] = pol(C, 38, a); mk('line', { x1: f2(x0), y1: f2(y0), x2: f2(x1), y2: f2(y1), class: v === 0 && info.min < 0 ? 'k-major k-zero' : 'k-major' }, face); }
        const r = 43 + (lab.length > 2 ? fs * 0.28 * (lab.length - 2) * Math.abs(Math.cos(a)) : 0);
        const [tx, ty] = pol(C, r, a);
        const t = mk('text', { x: f2(tx), y: f2(ty + fs * 0.36), 'font-size': fs }, face); t.textContent = lab;
        this.labels.push([v, t, face.lastElementChild.previousElementSibling]);
      }
      // value arc on the face (bipolar gains start from 0)
      if (!info.steps) {
        mk('path', { class: 'k-track', d: arc(C, 32, A0, A0 + SPAN) }, s);
        this.arc = mk('path', { class: 'k-arc' }, s);
      }
      this.bipolar = !info.steps && info.min < 0 && info.max > 0 && (info.unit === 'dB' || info.bipolar);
      mk('circle', { cx: C, cy: C + 2.5, r: 33, fill: 'url(#hwDrop)' }, s);
      // skirt: knurled (continuous) or fluted (stepped selector)
      const rot = this.rot = mk('g', { class: 'k-rot' });
      if (info.steps) {
        let d = ''; const n = 18;
        for (let i = 0; i <= n * 2; i++) { const a = Math.PI * 2 * i / (n * 2), r = i % 2 ? 28.2 : 30; const [x, y] = pol(C, r, a); d += (i ? 'L' : 'M') + f2(x) + ' ' + f2(y); }
        mk('path', { d: d + 'Z', class: 'k-skirt', fill: 'url(#hwSkirt)', stroke: '#07090B', 'stroke-width': .8 }, rot);
      } else {
        mk('circle', { cx: C, cy: C, r: 30, class: 'k-skirt', fill: 'url(#hwSkirt)', stroke: '#07090B', 'stroke-width': .8 }, rot);
        mk('circle', { cx: C, cy: C, r: 28.6, fill: 'none', stroke: 'rgba(255,255,255,.13)', 'stroke-width': 2.4, 'stroke-dasharray': '.9 1.1' }, rot);
      }
      mk('circle', { cx: C, cy: C, r: 30, fill: 'url(#hwSkirtSheen)', 'pointer-events': 'none' }, s);   // fixed light: does not rotate
      mk('line', { x1: C, y1: C - 29.5, x2: C, y2: C - 21, class: 'k-ptr' }, rot);
      // coloured anodized cap (fill from CSS --cap), dome light fixed, pointer rotates
      const cap = mk('circle', { cx: C, cy: C, r: 19.5, stroke: 'rgba(0,0,0,.55)', 'stroke-width': .8 }); cap.style.fill = 'var(--cap)';
      s.append(rot); s.append(cap);
      mk('circle', { cx: C, cy: C, r: 19.5, fill: 'url(#hwDome)', 'pointer-events': 'none' }, s);
      mk('circle', { cx: C, cy: C, r: 14, fill: 'none', stroke: 'rgba(255,255,255,.10)', 'stroke-width': .6 }, s);  // spun ring
      this.capRot = mk('g', {}, s);
      mk('line', { x1: C, y1: C - 18, x2: C, y2: C - 9, class: 'k-capptr' }, this.capRot);
      // readout bubble, value, legend
      this.tip = hx('div', 'hw-tip');
      this.val = hx('span', 'hw-value'); this.lab = hx('span', 'hw-legend', label);
      el.append(this.tip, s, this.val, this.lab);
      this._bind();
      this.set(info.default);
    }
    _bind() {
      const s = this.svg, el = this.el, info = this.info;
      let lastY = 0, n = 0;
      s.addEventListener('pointerdown', e => { e.preventDefault(); s.setPointerCapture(e.pointerId); lastY = e.clientY; n = W.toNorm(info, this.value); el.classList.add('drag'); el.focus({ preventScroll: true }); });
      s.addEventListener('pointermove', e => {
        if (!s.hasPointerCapture(e.pointerId)) return;
        el.classList.toggle('fine', e.shiftKey && !info.steps);
        // incremental: Shift = fine (5x slower) without a jump when pressed mid-drag; steps: one detent every ~26 px, as widgets.js
        n = Math.max(0, Math.min(1, n + (lastY - e.clientY) / (info.steps ? Math.max(120, 26 * info.steps.length) : e.shiftKey ? 900 : 180))); lastY = e.clientY;
        this.set(W.fromNorm(info, n), true);
      });
      const up = e => { if (s.hasPointerCapture(e.pointerId)) s.releasePointerCapture(e.pointerId); el.classList.remove('drag', 'fine'); G.__knobUp = performance.now(); };
      s.addEventListener('pointerup', up); s.addEventListener('pointercancel', up);
      s.addEventListener('click', e => e.stopPropagation());   // app: il clic non arriva alla scheda o al pannello sotto
      s.addEventListener('dblclick', () => this.set(info.default, true));
      s.addEventListener('wheel', e => { e.preventDefault(); const st = info.steps ? 1 / (info.steps.length - 1) : e.shiftKey ? .004 : .02; this.set(W.fromNorm(info, W.toNorm(info, this.value) - Math.sign(e.deltaY) * st), true); }, { passive: false });
      if (W.numEntry) { this.val.title = W.T('Double click: type a value'); this.val.addEventListener('dblclick', e => { e.stopPropagation(); W.numEntry(this.val, info, this.value, v => this.set(v, true)); }); }
      // keyboard: arrows = 1 % (Shift 0.2 %), PageUp/Down = 10 %, Home/End = min/max, Delete/Backspace = default, Enter = type a value
      el.addEventListener('keydown', e => {
        const n = W.toNorm(info, this.value), st = info.steps ? 1 / (info.steps.length - 1) : e.shiftKey ? .002 : .01;
        const k = { ArrowUp: st, ArrowRight: st, ArrowDown: -st, ArrowLeft: -st, PageUp: info.steps ? st : .1, PageDown: info.steps ? -st : -.1 }[e.key];
        if (k != null) { e.preventDefault(); this.set(W.fromNorm(info, n + k), true); }
        else if (e.key === 'Home') { e.preventDefault(); this.set(W.fromNorm(info, 0), true); }
        else if (e.key === 'End') { e.preventDefault(); this.set(W.fromNorm(info, 1), true); }
        else if (e.key === 'Delete' || e.key === 'Backspace') { e.preventDefault(); this.set(info.default, true); }
        else if (e.key === 'Enter' && W.numEntry) { e.preventDefault(); W.numEntry(this.val, info, this.value, v => this.set(v, true)); }
      });
    }
    set(v, user) {
      if (v == null || !isFinite(v)) return;
      this.value = v;
      const info = this.info, n = Math.max(0, Math.min(1, W.toNorm(info, v))), a = A0 + SPAN * n, deg = (a * 180 / Math.PI + 90).toFixed(2);
      this.rot.setAttribute('transform', `rotate(${deg} 45 45)`); this.capRot.setAttribute('transform', `rotate(${deg} 45 45)`);
      if (this.arc) { const z = this.bipolar ? A0 + SPAN * W.toNorm(info, info.zero ?? 0) : A0; this.arc.setAttribute('d', Math.abs(a - z) < .01 ? '' : arc(45, 32, Math.min(a, z), Math.max(a, z))); }
      const txt = W.fmt(info, v);
      this.val.textContent = txt; this.tip.textContent = txt;
      this.el.setAttribute('aria-valuenow', v); this.el.setAttribute('aria-valuetext', txt);
      if (info.steps) for (const [sv, t, dot] of this.labels) { const on = sv === v; t.classList.toggle('on', on); if (dot && dot.tagName === 'circle') dot.classList.toggle('on', on); }
      this.el.classList.toggle('changed', Math.abs(v - info.default) > 1e-9);
      if (user) this.onChange(v);
    }
    disable(off) { this.el.classList.toggle('disabled', !!off); this.el.setAttribute('aria-disabled', !!off); }
  }

  // =====================================================================
  // CONCENTRIC DUAL KNOB (Passive EQ): fluted frequency ring (stepped, ice pointer) + gain knob (amber boost / coral cut).
  // viewBox 110x110, centre 55.
  // =====================================================================
  class HWDualKnob {
    constructor(fInfo, gInfo, label, onF, onG, kind = 'boost') {
      defs();
      this.fInfo = fInfo; this.gInfo = gInfo; this.onF = onF || (() => {}); this.onG = onG || (() => {});
      const el = this.el = hx('div', 'hw-dknob ' + kind + (kind === 'cut' ? ' cap-cut' : ' cap-level'));
      el.tabIndex = 0; el.setAttribute('role', 'group'); el.setAttribute('aria-label', label);
      const s = this.svg = mk('svg', { viewBox: '0 0 110 110' }), C = 55;
      const face = mk('g', { class: 'k-face' }, s);
      this.fl = [];
      const steps = fInfo.steps || [];
      steps.forEach(v => {
        const a = A0 + SPAN * W.toNorm(fInfo, v), [tx, ty] = pol(C, 49, a), [d0, d1] = pol(C, 41.5, a);
        const dot = mk('circle', { cx: f2(d0), cy: f2(d1), r: 1.4, class: 'k-dot' }, face);
        const t = mk('text', { x: f2(tx), y: f2(ty + 3.2), 'font-size': 9 }, face);
        t.textContent = v >= 1000 ? String(+(v / 1000).toFixed(1)).replace(/^0\./, '.') + 'k' : String(v);
        this.fl.push([v, t, dot]);
      });
      mk('circle', { cx: C, cy: C + 2.5, r: 40, fill: 'url(#hwDrop)' }, s);
      this.ring = mk('g', {}, s);
      let d = ''; const n = 24;
      for (let i = 0; i <= n * 2; i++) { const a = Math.PI * 2 * i / (n * 2), r = i % 2 ? 36.6 : 38; const [x, y] = pol(C, r, a); d += (i ? 'L' : 'M') + f2(x) + ' ' + f2(y); }
      mk('path', { d: d + 'Z', fill: 'url(#hwSkirt)', stroke: '#07090B', 'stroke-width': .8 }, this.ring);
      mk('line', { x1: C, y1: C - 37.5, x2: C, y2: C - 29, stroke: 'var(--hw-ice)', 'stroke-width': 3, 'stroke-linecap': 'round' }, this.ring);
      mk('circle', { cx: C, cy: C, r: 38, fill: 'url(#hwSkirtSheen)', 'pointer-events': 'none' }, s);
      mk('circle', { cx: C, cy: C, r: 27.5, fill: '#07090B' }, s);                       // gap between ring and inner knob
      mk('path', { d: arc(C, 25.5, A0, A0 + SPAN), fill: 'none', stroke: 'rgba(0,0,0,.6)', 'stroke-width': 2 }, s);
      this.garc = mk('path', { fill: 'none', stroke: 'var(--arc,var(--cap))', 'stroke-width': 2, 'stroke-linecap': 'round' }, s);
      this.inner = mk('g', {}, s);
      mk('circle', { cx: C, cy: C, r: 23, fill: 'url(#hwSkirt)', stroke: '#07090B', 'stroke-width': .8 }, this.inner);
      mk('circle', { cx: C, cy: C, r: 21.8, fill: 'none', stroke: 'rgba(255,255,255,.12)', 'stroke-width': 1.8, 'stroke-dasharray': '.8 1' }, this.inner);
      const cap = mk('circle', { cx: C, cy: C, r: 14.5, stroke: 'rgba(0,0,0,.55)', 'stroke-width': .8 }, s); cap.style.fill = 'var(--cap)';
      mk('circle', { cx: C, cy: C, r: 14.5, fill: 'url(#hwDome)', 'pointer-events': 'none' }, s);
      this.cptr = mk('g', {}, s);
      mk('line', { x1: C, y1: C - 13.5, x2: C, y2: C - 6, class: 'k-capptr' }, this.cptr);
      mk('line', { x1: C, y1: C - 22.5, x2: C, y2: C - 16, class: 'k-ptr' }, this.inner);
      this.vf = hx('span', 'hw-value d-vf'); this.vg = hx('span', 'hw-value d-vg');
      const vals = hx('div', 'd-vals'); vals.append(this.vf, this.vg);
      el.append(s, vals, hx('span', 'hw-legend', label));
      const part = e => { const r = s.getBoundingClientRect(); return Math.hypot((e.clientX - r.left) / r.width * 110 - C, (e.clientY - r.top) / r.height * 110 - C) > 28 ? 'f' : 'g'; };
      let dr = null, y0 = 0, n0 = 0;
      s.addEventListener('pointerdown', e => { e.preventDefault(); dr = part(e); s.setPointerCapture(e.pointerId); y0 = e.clientY; n0 = dr === 'f' ? W.toNorm(fInfo, this.f) : W.toNorm(gInfo, this.g); el.classList.add('drag'); });
      s.addEventListener('pointermove', e => {
        if (!s.hasPointerCapture(e.pointerId)) { s.style.cursor = part(e) === 'f' ? 'grab' : 'ns-resize'; return; }
        if (dr === 'f') this.setF(W.fromNorm(fInfo, n0 + (y0 - e.clientY) / Math.max(140, 22 * steps.length)), true);
        else this.setG(W.fromNorm(gInfo, n0 + (y0 - e.clientY) / (e.shiftKey ? 900 : 180)), true);
      });
      const up = e => { if (s.hasPointerCapture(e.pointerId)) s.releasePointerCapture(e.pointerId); el.classList.remove('drag'); dr = null; G.__knobUp = performance.now(); };
      s.addEventListener('pointerup', up); s.addEventListener('pointercancel', up);
      s.addEventListener('click', e => e.stopPropagation());
      s.addEventListener('dblclick', e => part(e) === 'f' ? this.setF(fInfo.default, true) : this.setG(gInfo.default, true));
      // app: rotellina sulla parte sotto il puntatore, doppio clic sui numeri = valore da tastiera, tastiera (frecce = guadagno, Maiusc+frecce = anello)
      const fStep = 1 / Math.max(1, steps.length - 1 || 50);
      s.addEventListener('wheel', e => {
        e.preventDefault(); const d = -Math.sign(e.deltaY);
        if (part(e) === 'f') this.setF(W.fromNorm(fInfo, W.toNorm(fInfo, this.f) + d * fStep), true);
        else this.setG(W.fromNorm(gInfo, W.toNorm(gInfo, this.g) + d * (e.shiftKey ? .004 : .02)), true);
      }, { passive: false });
      if (W.numEntry) {
        this.vf.title = this.vg.title = W.T('Double click: type a value');
        this.vf.addEventListener('dblclick', e => { e.stopPropagation(); W.numEntry(this.vf, fInfo, this.f, v => this.setF(v, true)); });
        this.vg.addEventListener('dblclick', e => { e.stopPropagation(); W.numEntry(this.vg, gInfo, this.g, v => this.setG(v, true)); });
      }
      el.addEventListener('keydown', e => {
        const k = { ArrowUp: 1, ArrowRight: 1, ArrowDown: -1, ArrowLeft: -1 }[e.key];
        if (k != null) { e.preventDefault(); if (e.shiftKey) this.setF(W.fromNorm(fInfo, W.toNorm(fInfo, this.f) + k * fStep), true); else this.setG(W.fromNorm(gInfo, W.toNorm(gInfo, this.g) + k * .01), true); }
        else if (e.key === 'Delete' || e.key === 'Backspace') { e.preventDefault(); this.setG(gInfo.default, true); }
      });
      this.setF(fInfo.default); this.setG(gInfo.default);
    }
    setF(v, user) {
      if (v == null || !isFinite(v)) return;
      this.f = v; const a = A0 + SPAN * W.toNorm(this.fInfo, v);
      this.ring.setAttribute('transform', `rotate(${(a * 180 / Math.PI + 90).toFixed(2)} 55 55)`);
      for (const [sv, t, dot] of this.fl) { t.classList.toggle('on', sv === v); dot.classList.toggle('on', sv === v); }
      this.vf.textContent = W.fmt(this.fInfo, v); if (user) this.onF(v);
    }
    setG(v, user) {
      if (v == null || !isFinite(v)) return;
      this.g = v; const a = A0 + SPAN * Math.max(0, Math.min(1, W.toNorm(this.gInfo, v)));
      this.garc.setAttribute('d', a - A0 < .01 ? '' : arc(55, 25.5, A0, a));
      const t = `rotate(${(a * 180 / Math.PI + 90).toFixed(2)} 55 55)`; this.inner.setAttribute('transform', t); this.cptr.setAttribute('transform', t);
      this.vg.textContent = W.fmt(this.gInfo, v); this.el.classList.toggle('changed', Math.abs(v - this.gInfo.default) > 1e-9); if (user) this.onG(v);
    }
  }

  // =====================================================================
  // BAT-HANDLE TOGGLE. 30x42: hex nut, bushing, chrome lever with ball tip. aria-checked=false = up legend.
  // =====================================================================
  function HWToggle(up, down, checked, onChange, opts = {}) {
    defs();
    const el = hx('div', 'hw-toggle' + (opts.h ? ' h' : ''));
    el.tabIndex = 0; el.setAttribute('role', 'switch'); el.setAttribute('aria-label', up + ' / ' + down);
    const s = mk('svg', { viewBox: '0 0 30 42' });
    mk('rect', { x: 3, y: 9, width: 24, height: 24, rx: 3, fill: '#0B0E11', stroke: 'rgba(255,255,255,.05)' }, s);      // escutcheon
    let hex = ''; for (let i = 0; i < 6; i++) { const [x, y] = pol(15, 9, Math.PI / 6 + i * Math.PI / 3); hex += (i ? 'L' : 'M') + f2(x) + ' ' + f2(y + 6); }
    mk('path', { d: hex + 'Z', fill: 'url(#hwNut)', stroke: '#1a1f23', 'stroke-width': .6 }, s);
    mk('circle', { cx: 15, cy: 21, r: 5.2, fill: 'url(#hwChrome)', stroke: '#2a3035', 'stroke-width': .5 }, s);
    mk('circle', { cx: 15, cy: 21, r: 2.6, fill: '#1a1f23' }, s);
    const lever = mk('g', { class: 't-lever' }, s);
    mk('ellipse', { cx: 15.6, cy: 13, rx: 3, ry: 9, fill: 'rgba(0,0,0,.35)' }, lever);                                 // cast shadow
    mk('path', { d: 'M12.6 21 L13.6 5.5 L16.4 5.5 L17.4 21 Z', fill: 'url(#hwChrome)', stroke: '#3a4248', 'stroke-width': .4 }, lever);
    mk('circle', { cx: 15, cy: 5, r: 3.6, fill: 'url(#hwBall)', stroke: '#3a4248', 'stroke-width': .4 }, lever);
    const lu = hx('span', 't-up', up), ld = hx('span', 't-dn', down);
    el.append(lu, s, ld);
    const set = (v, user) => { el.setAttribute('aria-checked', String(!!v)); if (user && onChange) onChange(!!v); };
    el.addEventListener('click', () => set(el.getAttribute('aria-checked') !== 'true', true));
    el.addEventListener('keydown', e => { if (e.key === ' ' || e.key === 'Enter') { e.preventDefault(); el.click(); } });
    set(checked);
    return { el, set };
  }

  // ---------- push buttons, LEDs, LCD, segment meters (DOM; styling is all in tokens.css)
  function HWLed(color = 'ice', on = false, big = false) { const e = hx('i', 'hw-led ' + color + (on ? ' on' : '') + (big ? ' lg' : '')); return e; }
  function HWButton(label, { led = true, color = '', latching = true, on = false, onChange } = {}) {
    const b = hx('button', 'hw-btn ' + color); b.type = 'button';
    if (led) b.append(hx('i', 'hw-led'));
    b.append(document.createTextNode(label));
    if (latching) { b.setAttribute('aria-pressed', String(on)); b.addEventListener('click', () => { const v = b.getAttribute('aria-pressed') !== 'true'; b.setAttribute('aria-pressed', v); onChange && onChange(v); }); }
    else { b.classList.add('momentary'); b.addEventListener('click', () => onChange && onChange()); }
    return b;
  }
  function HWIllum(label, { color = '', on = false, onChange } = {}) {
    const b = hx('button', 'hw-ibtn ' + color, label); b.type = 'button'; b.setAttribute('aria-pressed', String(on));
    b.addEventListener('click', () => { const v = b.getAttribute('aria-pressed') !== 'true'; b.setAttribute('aria-pressed', v); onChange && onChange(v); });
    return b;
  }
  // radio group of latching LED buttons
  function HWBtnGroup(opts, sel, onChange, color = '') {
    const g = hx('div', 'hw-btngroup'); g.setAttribute('role', 'radiogroup');
    const bs = opts.map(([v, lab]) => { const b = HWButton(lab, { color, latching: false }); b.setAttribute('role', 'radio'); b.dataset.v = v; g.append(b); return b; });
    const set = (v, user) => { bs.forEach(b => { const on = b.dataset.v == v; b.setAttribute('aria-pressed', on); b.setAttribute('aria-checked', on); }); if (user && onChange) onChange(v); };
    bs.forEach(b => b.addEventListener('click', () => set(b.dataset.v, true)));
    set(sel); return { el: g, set };
  }
  function HWLcd(label, value, unit, { ghost = '', cls = '' } = {}) {
    const e = hx('div', 'hw-lcd hw-glass ' + cls);
    const l = hx('span', 'l', label), d = hx('span', 'd', value), u = hx('span', 'u', unit || '');
    d.dataset.ghost = ghost || String(value).replace(/[0-9]/g, '8').replace(/[−-]/, '−');
    e.append(l, d, u);
    return { el: e, set: v => { d.textContent = v; } };
  }
  // v, pk in 0..1 (map dBFS with HWSeg.norm)
  function HWSeg({ h = false, gr = false } = {}) {
    const e = hx('div', 'hw-seg' + (h ? ' h' : ' v') + (gr ? ' gr' : ''));
    e.append(hx('i'), hx('b'), hx('em'));
    return { el: e, set: (v, pk = 0) => { e.style.setProperty('--v', Math.max(0, Math.min(1, v)).toFixed(4)); e.style.setProperty('--pk', Math.max(0, Math.min(1, pk)).toFixed(4)); } };
  }
  HWSeg.norm = (db, floor = -60) => Math.max(0, Math.min(1, (db - floor) / -floor));

  // =====================================================================
  // NEEDLE METER: warm backlit dial behind glass. kind 'vu' (-20..+3 VU), 'gr' (gain reduction 20..0 dB), 'drive' (0..18 dB).
  // viewBox 200x112, pivot (100,140) below the window like a real movement.
  // =====================================================================
  function HWNeedle({ kind = 'vu', title } = {}) {
    defs();
    const wrap = hx('div', 'hw-vu');
    const s = mk('svg', { viewBox: '0 0 200 112' }); wrap.append(s);
    const P = [100, 140], R = 112, AMIN = -48 * Math.PI / 180, AMAX = 48 * Math.PI / 180;
    let map, ticks, red;
    if (kind === 'gr') { map = gr => 1 - Math.pow(Math.max(0, Math.min(20, gr)) / 20, 0.62); ticks = [[20, 1], [16, 1], [12, 1], [10, 0], [8, 1], [6, 0], [4, 1], [3, 0], [2, 1], [1, 0], [0, 1]]; red = [20, 12]; title = title || 'GAIN REDUCTION'; }
    else if (kind === 'drive') { map = d => Math.max(0, Math.min(18, d)) / 18; ticks = [[0, 1], [3, 0], [6, 1], [9, 0], [12, 1], [15, 0], [18, 1]]; red = [12, 18]; title = title || 'DRIVE'; }
    else { const v = db => Math.pow(10, db / 20), lo = v(-20), hi = v(3); map = db => (v(Math.max(-22, Math.min(4, db))) - lo) / (hi - lo); ticks = [[-20, 1], [-10, 1], [-7, 1], [-5, 1], [-3, 1], [-2, 0], [-1, 0], [0, 1], [1, 0], [2, 0], [3, 1]]; red = [0, 3]; title = title || 'VU'; }
    const ang = t => AMIN + (AMAX - AMIN) * Math.max(-.04, Math.min(1.04, t));
    const pt = (r, t) => { const a = ang(t) - Math.PI / 2; return [P[0] + r * Math.cos(a), P[1] + r * Math.sin(a)]; };
    mk('rect', { x: 0, y: 0, width: 200, height: 112, fill: 'url(#hwDial)' }, s);
    mk('rect', { x: 0, y: 0, width: 200, height: 112, fill: 'url(#hwDialGlow)' }, s);
    // scale arc + red zone
    const arcT = (r, t0, t1) => { const [x0, y0] = pt(r, t0), [x1, y1] = pt(r, t1); return `M${f2(x0)} ${f2(y0)}A${r} ${r} 0 0 1 ${f2(x1)} ${f2(y1)}`; };
    mk('path', { d: arcT(R - 22, 0, 1), fill: 'none', stroke: 'var(--hw-dial-ink)', 'stroke-width': 1.1 }, s);
    const r0 = Math.min(map(red[0]), map(red[1])), r1 = Math.max(map(red[0]), map(red[1]));
    mk('path', { d: arcT(R - 19, r0, r1), fill: 'none', stroke: 'var(--hw-dial-red)', 'stroke-width': 5 }, s);
    for (const [v, big] of ticks) {
      const t = map(v), [x0, y0] = pt(R - 22, t), [x1, y1] = pt(R - (big ? 13 : 17), t);
      const isRed = v >= Math.min(...red) && v <= Math.max(...red);
      mk('line', { x1: f2(x0), y1: f2(y0), x2: f2(x1), y2: f2(y1), stroke: isRed ? 'var(--hw-dial-red)' : 'var(--hw-dial-ink)', 'stroke-width': big ? 1.4 : 1 }, s);
      if (big) { const [tx, ty] = pt(R - 4, t); const tt = mk('text', { x: f2(tx), y: f2(ty + 3.5), 'text-anchor': 'middle', 'font-size': 10, 'font-weight': 600, 'font-family': 'var(--hw-font)', fill: isRed ? 'var(--hw-dial-red)' : 'var(--hw-dial-ink)' }, s); tt.textContent = (kind === 'vu' && v > 0 ? '+' : '') + String(v).replace('-', '−'); }
    }
    const tl = mk('text', { x: 100, y: 93, 'text-anchor': 'middle', 'font-size': 7.5, 'font-weight': 700, 'letter-spacing': 2.6, 'font-family': 'var(--hw-font-legend)', fill: 'var(--hw-dial-ink)' }, s); tl.textContent = title;
    const tb = mk('text', { x: 100, y: 11, 'text-anchor': 'middle', 'font-size': 5, 'font-weight': 700, 'letter-spacing': 2, 'font-family': 'var(--hw-font-legend)', fill: 'rgba(31,26,18,.55)' }, s); tb.textContent = 'PRECISION';
    // needle shadow + needle (rotated around the pivot)
    const sh = mk('line', { x1: P[0] + 2, y1: P[1] - 30, x2: P[0] + 2, y2: P[1] - R + 4, stroke: 'rgba(0,0,0,.18)', 'stroke-width': 2.2, 'stroke-linecap': 'round' }, s);
    const nd = mk('line', { x1: P[0], y1: P[1] - 30, x2: P[0], y2: P[1] - R + 4, stroke: '#14110C', 'stroke-width': 1.3, 'stroke-linecap': 'round', class: 'v-ndl' }, s);
    // movement cover + glass
    mk('path', { d: `M72 112 A28 13 0 0 1 128 112 Z`, fill: '#191D21' }, s);
    mk('path', { d: `M75 112 A25 11 0 0 1 125 112`, fill: 'none', stroke: 'rgba(255,255,255,.12)', 'stroke-width': 1 }, s);
    mk('rect', { x: 0, y: 0, width: 200, height: 112, fill: 'url(#hwDialGlass)', 'pointer-events': 'none' }, s);
    mk('rect', { x: .5, y: .5, width: 199, height: 111, fill: 'none', stroke: 'rgba(0,0,0,.6)', 'stroke-width': 1, rx: 2 }, s);
    const set = v => { const d = (ang(map(v)) * 180 / Math.PI).toFixed(2); nd.setAttribute('transform', `rotate(${d} ${P[0]} ${P[1]})`); sh.setAttribute('transform', `rotate(${d} ${P[0] + 2} ${P[1]})`); };
    set(kind === 'vu' ? -20 : 0);
    return { el: wrap, set };
  }

  G.HW = { capRole, HWKnob, HWDualKnob, HWToggle, HWLed, HWButton, HWIllum, HWBtnGroup, HWLcd, HWSeg, HWNeedle, scaleLabel };
  Object.assign(G, { HWKnob, HWDualKnob, HWNeedle });
})(typeof window !== 'undefined' ? window : globalThis);
