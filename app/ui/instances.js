// FCP PRECISION 1.6 · istanze 2 e 3 dei moduli facoltativi (de-esser, transienti, saturazione, clipper, glue,
// Passive EQ, Colour comp). Schema dei parametri e dell'ordine: docs/beta/ISTANZE.md.
//
// Il motore espone per ogni istanza gli stessi parametri dell'istanza 1 con il numero dopo il nome del modulo
// (deessFreq -> deess2Freq, peqRLfFreq -> peq2RLfFreq) e la posizione nella catena in deess2Pos ... color3Pos.
// Qui: le voci "De-esser 2", "Passive EQ 3"... nella catena e nel menu "+ Module", la codifica dell'ordine (uguale a
// decodeChain / encodeChain di engine/src/Params.cpp) e per ogni istanza lo stesso pannello hardware dell'istanza 1.
// Agganci in modules.js (cercare "aggancio istanze.js"): instDecode, instEncode, instSig, instCanAdd, instPlace,
// instRefresh, instDynMeters, instBaseId. Senza questo file modules.js funziona come prima.
//
// Pannello: il costruttore hardware del tipo (buildDeess, buildPeq, ...) con PID = id dell'istanza (instPid) e
// DYNIX = slot dei meter dell'istanza; i costruttori catturano entrambi all'inizio. Lo stato del pannello (canale L/R
// del Passive EQ, spettri ammorbiditi, storico del guadagno dei transienti) e' proprio di ogni istanza.
// (Fino al 08/12/2026 le istanze avevano un pannello generico a tabella: buildInstance nella storia git, b083331.)
'use strict';

const INST = (() => {
  const KINDS = ['deess', 'trans', 'sat', 'clip', 'glue', 'peq', 'color'];
  // ordine di inserimento del motore (ModDeess2 + k): deess2, trans2, ..., color2, deess3, ..., color3
  const ORDER = [];
  for (const n of [2, 3]) for (const k of KINDS) ORDER.push(k + n);
  const kindOf = id => id.replace(/[23]$/, '');
  const numOf = id => /[23]$/.test(id) ? Number(id.slice(-1)) : 1;
  const instId = (kind, n) => n === 1 ? kind : kind + n;
  // indice nel vettore "dyn" dei meter (Chain.h: kDynInst + k * 6): riduzione, sibilanti, over L/R, picchi in/out
  const DYN_INST = 19 + 3 * 128 + 4, DYN_N = 6;
  const known = id => !!S.byId[id + 'Pos'];
  return { KINDS, ORDER, kindOf, numOf, instId, DYN_INST, DYN_N, known };
})();

// id di un parametro di un'istanza -> id dell'istanza 1 (deess2Sens -> deessSens); gli altri restano uguali
function instBaseId(id) {
  const m = /^(deess|trans|sat|clip|glue|peq|color)[23](.+)$/.exec(id || '');
  return m ? m[1] + m[2] : id;
}

// ---------- ordine della catena (come decodeChain / encodeChain del motore)
// o = gli 11 moduli 1.5 gia' decodificati; inserisce ogni istanza nota al motore nella sua posizione, nell'ordine ORDER
function instDecode(o, p = S.params) {
  INST.ORDER.forEach((id, k) => {
    if (!INST.known(id)) return;
    const v = p[id + 'Pos'], at = Math.round(v == null || !isFinite(v) ? 11 + k : v);
    o.splice(Math.max(0, Math.min(o.length, at)), 0, id);
  });
  return o;
}
// al contrario: dall'ultima istanza alla prima, la posizione e' l'indice nell'elenco che resta
function instEncode(ids, out) {
  const o = ids.slice();
  for (let k = INST.ORDER.length - 1; k >= 0; k--) {
    const id = INST.ORDER[k], i = o.indexOf(id);
    if (i < 0) continue;
    out[id + 'Pos'] = i; o.splice(i, 1);
  }
  return o;
}
const instSig = () => INST.ORDER.map(id => Math.round(S.params[id + 'Pos'] ?? -1)).join(',');

// ---------- moduli della catena: "De-esser 2" ... "Colour comp 3"
for (const id of INST.ORDER) {
  const kind = INST.kindOf(id), n = INST.numOf(id), b = MODS[kind];
  MODS[id] = {
    get name() { return T(b.name) + ' ' + n; },  // come la scheda dell'istanza 1, piu' il numero
    power: id + 'On', sub: id + 'Sub', gr: b.gr ? id + 'Act' : undefined, opt: true, tip: b.tip, inst: n, kind
  };
  MOVABLE.push(id);
}
// nel menu: la seconda istanza solo con la prima nella catena, la terza solo con la seconda
function instCanAdd(id) {
  const n = INST.numOf(id);
  return n === 1 || (INST.known(id) && present(INST.instId(INST.kindOf(id), n - 1)));
}
// la nuova istanza va subito dopo l'ultima istanza presente dello stesso modulo
function instPlace(id) {
  const n = INST.numOf(id); if (n === 1) return;
  const kind = INST.kindOf(id), ord = decodeOrder().filter(x => x !== id);
  let after = -1;
  for (let k = 1; k < n; k++) { const j = ord.indexOf(INST.instId(kind, k)); if (j >= 0 && present(INST.instId(kind, k))) after = Math.max(after, j); }
  if (after < 0) return;
  ord.splice(after + 1, 0, id);
  setOrder(ord);
}

// ---------- sottotitoli e riduzione sulle schede delle istanze
function instRefresh() {
  const p = S.params, set = (id, t) => { const e = $(id); if (e) e.textContent = t; };
  for (const id of INST.ORDER) {
    if (!$(id + 'Sub')) continue;
    const v = k => p[id + k];
    switch (INST.kindOf(id)) {
      case 'deess': set(id + 'Sub', T(v('Mode') >= 0.5 ? 'Vocal' : 'Mix') + ' · ' + T('Sens') + ' ' + num(v('Sens'), 0)); break;
      case 'trans': set(id + 'Sub', T('A') + ' ' + sgn(v('Attack'), 0) + ' · ' + T('S') + ' ' + sgn(v('Sustain'), 0)); break;
      case 'sat': set(id + 'Sub', T((SAT_STYLES.find(x => x[0] === Math.round(v('Type') || 0)) || [0, 0, 'Tape'])[2]) + ' · ' + num(v('Drive'), 1) + ' dB'); break;
      case 'clip': set(id + 'Sub', '+' + num(v('Gain'), 1) + ' · ' + num(v('Threshold'), 1) + ' dBFS'); break;
      case 'glue': case 'color': set(id + 'Sub', num(v('Ratio'), 1) + ':1 · ' + num(v('Threshold'), 1) + ' dB'); break;
      case 'peq': {
        const act = ['LfBoost', 'LcCut', 'LmBoost', 'LmCut', 'MbBoost', 'McCut', 'HmBoost', 'HmCut', 'HbBoost', 'HcCut'].filter(k => (v(k) || 0) > 0.05).length;
        set(id + 'Sub', act ? act + ' ' + T(act === 1 ? 'band active' : 'bands active') : T('flat'));
        break;
      }
    }
  }
}
const instDyn = (id, slot) => { const d = S.dyn, i = INST.DYN_INST + INST.ORDER.indexOf(id) * INST.DYN_N + slot; return d && d.length > i ? d[i] || 0 : 0; };
function instDynMeters(d) {
  const full = { deess: 12, glue: 6, clip: 8, color: 6 };
  for (const id of INST.ORDER) {
    const e = $(id + 'Act'); if (!e) continue;
    e.style.width = Math.min(100, Math.max(0, instDyn(id, 0)) / (full[INST.kindOf(id)] || 6) * 100) + '%';
  }
}

// ---------- pannelli delle istanze: lo stesso pannello hardware dell'istanza 1 ("De-esser 2", "Passive EQ 3")
// contenitori dei pannelli, dopo quelli dell'istanza 1
(() => {
  let at = document.querySelector('.pmod[data-pmod="color"]') || document.querySelector('.pmod[data-pmod]:last-of-type');
  for (const id of INST.ORDER) {
    const pm = document.createElement('div');
    pm.className = 'pmod'; pm.dataset.pmod = id; pm.hidden = true;
    if (at && at.parentNode) { at.after(pm); at = pm; }
  }
})();
// meter: indice dell'istanza 1 nel vettore dyn -> slot dell'istanza (Chain.cpp: 0 riduzione o guadagno,
// 1 sibilanti del de-esser, 2/3 over L/R del clipper, 4/5 picchi in/out del clipper)
const INST_SLOT = { 9: 0, 15: 1, 18: 0, 10: 0, 11: 0, 12: 2, 13: 3, 16: 4, 17: 5, 14: 0 };
function instDynIndex(id) {
  const base = INST.DYN_INST + INST.ORDER.indexOf(id) * INST.DYN_N;
  // un indice senza slot (non dovrebbe capitare) punta oltre la fine: il meter legge 0, mai l'istanza 1
  return i => i in INST_SLOT ? base + INST_SLOT[i] : 1e9;
}
// il costruttore del tipo (buildDeess, buildPeq, ...) con gli id e i meter dell'istanza; PID e DYNIX tornano subito
// all'istanza 1, ma i costruttori li catturano all'inizio (anche per i gestori e i disegni che girano dopo)
const INST_BUILD = { deess: buildDeess, trans: buildTrans, sat: buildSat, clip: buildClip, glue: buildGlue, peq: buildPeq, color: buildColor };
function buildInstance(id, pm) {
  if (!INST.known(id)) return;
  const n = INST.numOf(id), P0 = PID, D0 = DYNIX;
  PID = instPid(n); DYNIX = instDynIndex(id);
  try { INST_BUILD[INST.kindOf(id)](pm); } finally { PID = P0; DYNIX = D0; }
}
for (const id of INST.ORDER) HW_BUILD[id] = pm => buildInstance(id, pm);
// le schede della catena e il menu sono gia' disegnati da modules.js: ridisegna con le istanze
chainSig = '';
if (S.params.eqOn != null) refreshChain();
