// FCP PRECISION 1.6 beta · modulo Input come sezione d'ingresso di un canale di console (AGPL-3.0-only).
// Percorso del segnale da sinistra a destra: GAIN (trim, polarita' L/R) -> FILTERS (HPF prima del preamp, LPF dopo)
// -> PREAMP (carattere, drive, mix) -> METER (VU, picco, LED). Motore: engine/include/precision/InputStage.h.
// Grafica: sistema hardware della beta (hw.css, hw-components.js). I caratteri hanno nomi generici del tipo di
// circuito: nessun nome, logo o disposizione di console reali.
// Si aggancia a modules.js senza modificarlo: HW_BUILD.input (costruzione), HWR (LED e sottotitolo #inSub),
// HWD tramite drawer() (meter a 60 fps), HELP (aiuti). Caricare dopo modules.js.
'use strict';
(() => {
  if (typeof HW === 'undefined' || typeof HW_BUILD === 'undefined') return;
  const DYN_IN = 403;  // = kDynInput in Chain.h: picco dBFS, VU dBFS, clip 0/1, spinta del preamp (1 = ginocchio)
  // [valore, nome nell'interfaccia, nome breve sul selettore]
  const MODELS = [[0, 'Clean', 'CLEAN'], [1, 'Class A', 'CLASS A'], [2, 'VCA', 'VCA'], [3, 'Discrete op-amp', 'OP-AMP'],
    [4, 'Tube', 'TUBE'], [5, 'Vintage broadcast', 'BROADCAST']];
  const MODEL_HELP = [
    ['No preamp colour: exactly the input of the previous versions.', 'Nessun colore del preamp: esattamente l\'ingresso delle versioni precedenti.'],
    ['Transformer-coupled discrete class A: soft 2nd and 3rd harmonics, the input iron saturates the lows first, a little low-end lift and a gentle roll-off above 20 kHz.',
      'Discreto in classe A con trasformatore: 2ª e 3ª armonica morbide, il ferro d\'ingresso satura prima i bassi, un filo di spinta sotto e un leggero calo sopra i 20 kHz.'],
    ['Clean and tight: only a little 3rd harmonic, which rises only when you push it. Open top end.',
      'Pulito e stretto: solo un po\' di 3ª armonica, che sale solo quando lo spingi. Alti aperti.'],
    ['Discrete op-amp with output transformer: mids forward and punch, clearer odd harmonics, it clips sooner when pushed.',
      'Operazionale discreto con trasformatore d\'uscita: medi in avanti e punch, armoniche dispari più evidenti, satura prima quando lo spingi.'],
    ['Triode: asymmetric curve (2nd harmonic), soft compression, warmer lows and softer highs.',
      'Triodo: curva asimmetrica (2ª armonica), compressione morbida, bassi più caldi e alti più morbidi.'],
    ['Vintage broadcast line: narrower band (gentle high-pass and low-pass), warm low-mids, soft highs.',
      'Linea broadcast d\'epoca: banda più chiusa (high-pass e low-pass dolci), medio-bassi caldi, alti morbidi.']];
  const L = h => h[LANG.cur === 'it' ? 1 : 0];
  Object.assign(HELP, {
    inputGain: ['Trim of the input section: brings a quiet or too hot mix to a healthy level. It also sets how hard the signal hits the preamp.',
      'Trim della sezione d\'ingresso: porta un mix troppo basso o troppo forte a un livello sano. Decide anche quanto il segnale spinge nel preamp.'],
    inModel: ['Preamp character, named after the type of circuit. Clean leaves the signal untouched. Changing it during playback crossfades in 30 ms.',
      'Carattere del preamp, con il nome del tipo di circuito. Clean lascia il segnale intatto. Se lo cambi mentre suona passa con una dissolvenza di 30 ms.'],
    inDrive: ['How hard the signal hits the preamp: more drive = more harmonics. The output level is compensated (−18 dBFS stays at −18 dBFS), so you judge the colour, not the volume.',
      'Quanto il segnale spinge nel preamp: più drive = più armoniche. Il livello d\'uscita è compensato (−18 dBFS resta −18 dBFS), così giudichi il colore e non il volume.'],
    inMix: ['Parallel colour: below 100 % the clean signal is blended back in, phase aligned (no comb filtering).',
      'Colore in parallelo: sotto il 100 % rientra il segnale pulito, allineato in fase (niente filtro a pettine).'],
    inPhaseL: ['Inverts the polarity of the left channel (smooth, no click).', 'Inverte la polarità del canale sinistro (senza click).'],
    inPhaseR: ['Inverts the polarity of the right channel (smooth, no click).', 'Inverte la polarità del canale destro (senza click).'],
    inHpf: ['High-pass before the preamp: removes rumble and sub the preamp would otherwise saturate. Off at the left end.',
      'High-pass prima del preamp: toglie rimbombo e sub che il preamp altrimenti saturerebbe. Spento tutto a sinistra.'],
    inHpfSlope: ['Slope of the input high-pass: 12 or 18 dB per octave (Butterworth, −3 dB at the frequency).',
      'Pendenza dell\'high-pass d\'ingresso: 12 o 18 dB per ottava (Butterworth, −3 dB alla frequenza).'],
    inLpf: ['Low-pass after the preamp (12 dB per octave): tames ultrasonic hash and harsh top. Off at the right end.',
      'Low-pass dopo il preamp (12 dB per ottava): toglie sporco ultrasonico e alti aspri. Spento tutto a destra.']
  });

  const el = (tag, cls, txt) => { const e = document.createElement(tag); if (cls) e.className = cls; if (txt != null) e.textContent = txt; return e; };
  const face = (title, cls, sub) => {
    const f = el('div', 'hw-face hw-screws ' + (cls || '')), h = el('div', 'hw-sec');
    h.append(el('b', '', T(title))); if (sub) h.append(el('small', '', T(sub)));
    f.append(h); return f;
  };
  const r0 = id => Math.round(S.params[id] || 0);
  // manopola del sistema hardware legata a un parametro (stesso schema di mkKnob in modules.js)
  function hk(id, label, size, extra) {
    const base = S.byId[id]; if (!base) return null;
    const info = Object.assign({}, base, extra || {});
    const k = new HW.HWKnob(info, T(label), v => setParam(id, v), size);
    const hp = helpFor(id);
    k.el.title = T(label) + ' — ' + (hp ? hp + ' · ' : '') + T('double click') + ': ' + fmtParam(info, info.default);
    k.set(S.params[id] ?? info.default, false);
    (knobs[id] = knobs[id] || []).push(k);
    return k;
  }
  // tasto con LED che segue un parametro (anche quando lo cambia l'automazione o un preset)
  function hb(label, id, isOn, onClick, color, help) {
    if (!has(id)) return null;
    const b = HW.HWButton(T(label), { color: color || '', latching: true, onChange: v => onClick(v) });
    b.title = T(label) + ' — ' + (help || helpFor(id));
    HWR.push(() => b.setAttribute('aria-pressed', String(!!isOn())));
    return b;
  }

  function buildInput(pm) {
    pm.classList.add('in-hw');
    const mod = el('div', 'hw-module in-mod nolang');
    // targhetta: simbolo, nome, riga di famiglia (stile dei plugin FCP: mai la scritta FCP grande)
    const plate = el('div', 'hw-plate hw-alu');
    const sym = el('img', 'hw-sym'); sym.src = 'logo.svg'; sym.alt = '';
    plate.append(el('i', 'hw-screw'), sym, el('span', 'hw-name', T('Input')), el('span', 'in-plsub hw-hide-narrow', T('console input section')),
      el('span', 'hw-family', 'PRECISION · Feliciano Chiriaco Plugins'), el('i', 'hw-screw'));
    const body = el('div', 'hw-body');
    mod.append(plate, body);

    // ---- GAIN: trim grande e polarita'
    const fGain = face('Gain', 'in-gain');
    const gain = hk('inputGain', 'Gain', 'xl', { scale: [[-24, '−24'], [-12, '−12'], [0, '0'], [12, '+12'], [24, '+24']] });
    const ph = el('div', 'hw-row in-phase');
    ph.append(...[hb('Ø L', 'inPhaseL', () => r0('inPhaseL') === 1, v => setParam('inPhaseL', v ? 1 : 0), 'amber'),
      hb('Ø R', 'inPhaseR', () => r0('inPhaseR') === 1, v => setParam('inPhaseR', v ? 1 : 0), 'amber')].filter(Boolean));
    fGain.append(el('div', 'hw-col in-fill', null));
    fGain.lastChild.append(...[gain && gain.el, ph].filter(Boolean));

    // ---- FILTERS: HPF (prima del preamp) con pendenza, LPF (dopo il preamp)
    const fFilt = face('Filters', 'in-filt');
    let lastHpf = 80, lastLpf = 12000;
    const hpf = hk('inHpf', 'HPF', 'm', { scale: [[10, 'OFF'], [20, '20'], [50, '50'], [100, '100'], [200, '200'], [400, '400']],
      fmt: v => v <= 10.0001 ? T('Off') : fmtHz(v) });
    const lpf = hk('inLpf', 'LPF', 'm', { scale: [[4000, '4k'], [6000, '6k'], [10000, '10k'], [20000, 'OFF']],
      fmt: v => v >= 19999.9 ? T('Off') : fmtHz(v) });
    const hpfOn = hb('HPF', 'inHpf', () => (S.params.inHpf || 10) > 10.0001, v => setParam('inHpf', v ? lastHpf : 10));
    const lpfOn = hb('LPF', 'inLpf', () => (S.params.inLpf || 20000) < 19999.9, v => setParam('inLpf', v ? lastLpf : 20000));
    HWR.push(() => {
      const h = S.params.inHpf, l = S.params.inLpf;
      if (h > 10.0001) lastHpf = h; if (l < 19999.9) lastLpf = l;
      if (hpf) hpf.el.classList.toggle('in-off', !(h > 10.0001));
      if (lpf) lpf.el.classList.toggle('in-off', !(l < 19999.9));
    });
    let slope = null;
    if (has('inHpfSlope')) {
      slope = HW.HWBtnGroup([[0, '12'], [1, '18']], r0('inHpfSlope'), v => setParam('inHpfSlope', Number(v)));
      slope.el.title = T('Slope') + ' (dB/oct) — ' + helpFor('inHpfSlope');
      HWR.push(() => slope.set(r0('inHpfSlope')));
    }
    const cH = el('div', 'hw-col'), cL = el('div', 'hw-col');
    cH.append(...[hpfOn, hpf && hpf.el, slope && slope.el].filter(Boolean));
    cL.append(...[lpfOn, lpf && lpf.el].filter(Boolean));
    const rowF = el('div', 'hw-row in-fill'); rowF.append(cH, el('div', 'hw-vsep'), cL);
    fFilt.append(rowF);

    // ---- PREAMP: selettore del carattere (vetro con LED), drive, mix
    const fPre = face('Preamp', 'in-pre');
    const sel = el('div', 'hw-glass in-chars'); sel.setAttribute('role', 'radiogroup'); sel.setAttribute('aria-label', T('Character'));
    sel.title = T('Character') + ' — ' + helpFor('inModel');
    const btns = MODELS.map(([v, name, short]) => {
      const b = el('button', 'in-char'); b.type = 'button'; b.setAttribute('role', 'radio'); b.dataset.v = v;
      b.append(el('i', 'hw-led'), el('span', '', T(short)));
      b.title = T(name) + ' — ' + L(MODEL_HELP[v]);
      b.onclick = () => setParam('inModel', v);
      b.onkeydown = e => {
        const d = { ArrowDown: 1, ArrowRight: 1, ArrowUp: -1, ArrowLeft: -1 }[e.key]; if (!d) return;
        e.preventDefault(); const n = Math.max(0, Math.min(MODELS.length - 1, r0('inModel') + d)); setParam('inModel', n); btns[n].focus();
      };
      sel.append(b); return b;
    });
    let wheelT = 0;  // rotellina sul vetro: uno scatto alla volta, come un commutatore
    sel.addEventListener('wheel', e => {
      e.preventDefault(); const t = performance.now(); if (t - wheelT < 140) return; wheelT = t;
      setParam('inModel', Math.max(0, Math.min(MODELS.length - 1, r0('inModel') + Math.sign(e.deltaY))));
    }, { passive: false });
    HWR.push(() => {
      const cur = r0('inModel');
      btns.forEach((b, i) => { const on = i === cur; b.setAttribute('aria-checked', String(on)); b.tabIndex = on ? 0 : -1; b.firstChild.classList.toggle('on', on); });
    });
    const drive = hk('inDrive', 'Drive', 'l', { scale: [[0, '0'], [6, '6'], [12, '12'], [18, '18'], [24, '24']] });
    const mix = hk('inMix', 'Mix', 's', { scale: [[0, 'DRY'], [50, '50'], [100, 'WET']] });
    HWR.push(() => { const clean = r0('inModel') === 0; if (drive) drive.disable(clean); if (mix) mix.disable(clean); });
    const cDm = el('div', 'hw-col in-dm'); cDm.append(...[drive && drive.el, mix && mix.el].filter(Boolean));
    const rowP = el('div', 'hw-row in-fill'); rowP.append(sel, cDm);
    fPre.append(rowP);

    // ---- METER: VU ad ago (0 VU = −18 dBFS), barra del picco con tenuta, LED signal / drive / clip, LCD
    const fMet = face('Meter', 'in-met', '0 VU = −18 dBFS');
    const vu = HW.HWNeedle({ kind: 'vu', title: 'VU' }); vu.el.classList.add('in-vu', 'hw-hide-narrow');
    vu.el.title = T('VU meter of the signal leaving the input section (300 ms). 0 VU = −18 dBFS.');
    const seg = HW.HWSeg({}); seg.el.classList.add('in-seg');
    seg.el.title = T('Peak level leaving the input section, with a 1.5 s peak hold.');
    const scale = el('div', 'hw-mscale in-scale');
    for (const d of [0, -6, -12, -18, -30, -48]) { const s = el('span', '', d ? String(d).replace('-', '−') : '0'); s.style.bottom = (HW.HWSeg.norm(d) * 100) + '%'; scale.append(s); }
    const pk = HW.HWLcd(T('Peak'), '−∞', 'dBFS', { ghost: '−88.8' }); pk.el.classList.add('sm', 'in-lcd');
    const fp = HW.HWLcd(T('File peak'), '–', 'dBFS', { ghost: '−88.8' }); fp.el.classList.add('sm', 'in-lcd', 'hw-hide-narrow');
    fp.el.title = T('Peak of the loaded track after the input gain (before the preamp).');
    const ledSig = HW.HWLed('cream'), ledDrv = HW.HWLed('amber'), ledClip = HW.HWLed('coral');
    const ll = (led, txt, tip) => { const s = el('span', 'hw-ledlab hw-legend dim', null); s.append(led, document.createTextNode(T(txt))); s.title = T(txt) + ' — ' + T(tip); return s; };
    const leds = el('div', 'hw-col in-leds');
    leds.append(ll(ledSig, 'Signal', 'Lit when there is signal (above −50 dBFS).'),
      ll(ledDrv, 'Drive', 'Amber: the preamp is colouring. Red: it is pushed hard into the knee.'),
      ll(ledClip, 'Clip', 'The input section leaves above 0 dBFS (held 2 s): lower the gain.'));
    const segBox = el('div', 'hw-row in-segbox'); segBox.append(scale, seg.el);
    const right = el('div', 'hw-col in-mcol'); right.append(pk.el, fp.el, leds);
    const rowM = el('div', 'hw-row in-fill'); rowM.append(vu.el, segBox, right);
    // compatibilita' con app.js (buildPanels e drawInfo scrivono in #inKnobs e #inInfo)
    const hidden = el('div', ''); hidden.hidden = true; hidden.id = 'inKnobs';
    const info = el('div', 'in-info'); info.id = 'inInfo'; info.hidden = true;
    fMet.append(rowM, hidden, info);

    body.append(fGain, fFilt, fPre, fMet);
    pm.append(mod);

    // sottotitolo della scheda nella catena: gain e carattere (es. "+2.0 dB · Class A")
    HWR.push(() => {
      const s = $('inSub'); if (!s) return;
      const p = S.params, m = MODELS[r0('inModel')] || MODELS[0];
      s.textContent = sgn(p.inputGain, 1) + ' dB' + (m[0] ? ' · ' + T(m[1]) : '') + (r0('inPhaseL') || r0('inPhaseR') ? ' · Ø' : '');
    });

    // meter a 60 fps (solo quando il pannello e' visibile)
    let vuNow = -40, pkHold = -120, pkT = 0, clipT = -1e9, lastTxt = '', lastFile = '';
    drawer('input', dt => {
      const t = performance.now(), d = S.dyn && S.dyn.length > DYN_IN + 3 ? S.dyn : null;
      const stopped = !document.body.classList.contains('plugin') && S.playing === false;
      const peak = d && !stopped ? d[DYN_IN] : -120, vuDb = d && !stopped ? d[DYN_IN + 1] : -120;
      const clip = d && !stopped ? d[DYN_IN + 2] : 0, drv = d && !stopped && r0('inModel') ? d[DYN_IN + 3] : 0;
      vuNow += (Math.max(-30, vuDb + 18) - vuNow) * (1 - Math.exp(-dt / 0.08));
      vu.set(vuNow);
      if (peak >= pkHold || t - pkT > 1500) { if (peak >= pkHold) { pkHold = peak; pkT = t; } else pkHold = Math.max(peak, pkHold - 20 * dt); }
      seg.set(HW.HWSeg.norm(peak), HW.HWSeg.norm(pkHold));
      const txt = pkHold > -90 ? num(pkHold, 1) : '−∞'; if (txt !== lastTxt) { pk.set(txt); lastTxt = txt; }
      const fpv = S.loaded && S.before && isFinite(S.before.samplePeakDb) ? num(S.before.samplePeakDb + (S.params.inputGain || 0), 1) : '–';
      if (fpv !== lastFile) { fp.set(fpv); lastFile = fpv; fp.el.classList.toggle('coral', fpv !== '–' && S.before.samplePeakDb + (S.params.inputGain || 0) > 0); }
      if (clip >= 0.5) clipT = t;
      ledClip.classList.toggle('clip', t - clipT < 2000);
      ledSig.classList.toggle('on', peak > -50);
      ledDrv.classList.toggle('on', drv > 0.5); ledDrv.classList.toggle('clip', drv > 1.5);
    });
  }
  HW_BUILD.input = buildInput;
})();
