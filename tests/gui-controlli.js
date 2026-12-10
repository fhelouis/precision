// FCP PRECISION · controlli della grafica condivisi da tests/larghezza.js e tests/manopole-visibili.js (08/12/2026).
// Codice che gira nella pagina (webContents.executeJavaScript): restituisce la stringa di una funzione asincrona.
//   CATENA_PIENA  accende tutti i moduli facoltativi e le istanze 2 e 3 (catena piena: 11 moduli + 14 istanze)
//   BARRE         barra in alto e tasti di vista: ogni controllo dentro il suo contenitore e dentro la finestra;
//                 schede della catena: testo intero (niente "…"), LED lontano dal testo, nessuna sovrapposizione;
//                 colonna dei misuratori: nessuna scritta tagliata
//   SCRITTE       funzione (m) => [...]: nel pannello del modulo m nessuna serigrafia o valore sovrapposto a un altro
const CATENA_PIENA = `(async () => {
  for (const m of ['deess', 'trans', 'sat', 'clip', 'glue', 'peq', 'color']) if (Math.round(S.params[m + 'On']) !== 1) setParam(m + 'On', 1);
  for (const m of INST.ORDER) if (Math.round(S.params[m + 'On']) !== 1) setParam(m + 'On', 1);
  await new Promise(r => setTimeout(r, 300));
  return document.querySelectorAll('#chainMods .mod').length; })()`;

const BARRE = `(() => { const bad = [];
  const R = e => e.getBoundingClientRect(), vis = e => { const b = R(e); return b.width > 0 && b.height > 0 && !e.closest('[hidden]') && getComputedStyle(e).visibility !== 'hidden'; };
  const nm = e => e.id ? '#' + e.id : (e.tagName.toLowerCase() + '.' + [...e.classList].join('.') + ':' + (e.textContent || '').trim().slice(0, 18));
  const inside = (e, c, tag) => { const b = R(e), p = R(c);
    if (b.left < p.left - 1 || b.right > p.right + 1 || b.top < p.top - 1 || b.bottom > p.bottom + 1) bad.push(tag + ' fuori dal contenitore: ' + nm(e)); };
  const vw = document.documentElement.clientWidth;
  const hd = document.querySelector('header');
  for (const e of hd.querySelectorAll('button, select, input, .pill, .clock')) if (vis(e)) { inside(e, hd, 'barra in alto'); if (R(e).right > vw + 1) bad.push('barra in alto oltre la finestra: ' + nm(e)); }
  const db = document.querySelector('.dbar');
  for (const e of db.querySelectorAll('button, input, select, label, span')) if (vis(e) && !e.closest('button')) inside(e, db, 'tasti di vista');
  for (const e of document.querySelectorAll('#views button')) if (!vis(e)) bad.push('tasto di vista nascosto: ' + nm(e));
  const cm = document.getElementById('chainMods'), tiles = [...cm.querySelectorAll('.mod')].filter(vis);
  for (const t of tiles) {
    for (const x of t.querySelectorAll('b, small')) if (x.scrollWidth > x.clientWidth + 1 || /…$/.test(x.textContent)) bad.push('scheda troncata: ' + t.dataset.mod + ' "' + x.textContent + '"');
    const led = t.querySelector('.pwr, .mi'), tb = t.querySelector('b');
    if (led && tb && vis(led) && R(led).right > R(tb).left + 0.5 && R(led).left < R(tb).right) bad.push('LED sul nome: ' + t.dataset.mod);
    const tr = R(t), cr = R(cm); if (tr.right > cr.right + 1 || tr.left < cr.left - 1) bad.push('scheda fuori dalla catena: ' + t.dataset.mod); }
  for (let i = 0; i < tiles.length; i++) for (let j = i + 1; j < tiles.length; j++) { const a = R(tiles[i]), b = R(tiles[j]);
    if (a.left < b.right - 1 && b.left < a.right - 1 && a.top < b.bottom - 1 && b.top < a.bottom - 1) bad.push('schede sovrapposte: ' + tiles[i].dataset.mod + ' / ' + tiles[j].dataset.mod); }
  const as = document.querySelector('aside');
  if (as) for (const e of as.querySelectorAll('*')) { if (!vis(e) || e.children.length) continue;
    if (e.scrollWidth > e.clientWidth + 1 && getComputedStyle(e).overflowX !== 'visible') bad.push('colonna dei misuratori, scritta tagliata: ' + nm(e));
    if (R(e).right > R(as).right + 1) bad.push('colonna dei misuratori, oltre il bordo: ' + nm(e)); }
  // 08/12/2026: display utile (non schiacciato dai pannelli) e tasto "Analyse and master" col testo intero
  { const dc = document.getElementById('dcanvas'); if (dc && vis(dc) && R(dc).height < 60) bad.push('display alto solo ' + Math.round(R(dc).height) + ' px');
    const ba = document.getElementById('btnAuto'); if (ba && vis(ba) && (ba.scrollHeight > ba.clientHeight + 1 || ba.scrollWidth > ba.clientWidth + 1)) bad.push('#btnAuto testo tagliato ' + ba.scrollWidth + 'x' + ba.scrollHeight + ' in ' + ba.clientWidth + 'x' + ba.clientHeight); }
  return { tiles: tiles.length, bad: [...new Set(bad)] }; })()`;

const SCRITTE = `(m => { const bad = [], R = e => e.getBoundingClientRect();
  const vis = e => { const b = R(e); return b.width > 0 && b.height > 0 && !e.closest('[hidden]') && getComputedStyle(e).visibility !== 'hidden'; };
  const ls = [...document.querySelectorAll('.pmod[data-pmod="' + m + '"] :is(.hw-legend, .hw-value, .k-label)')].filter(vis).map(e => [e, R(e)]);
  for (let i = 0; i < ls.length; i++) for (let j = i + 1; j < ls.length; j++) { const a = ls[i][1], b = ls[j][1];
    if (a.left < b.right - 1 && b.left < a.right - 1 && a.top < b.bottom - 1 && b.top < a.bottom - 1) bad.push(m + ' scritte sovrapposte: ' + ls[i][0].textContent + ' | ' + ls[j][0].textContent); }
  // 09/12/2026: nessun tasto del pannello col nome tagliato (Saturator a 860: "TRANSFO")
  for (const b of document.querySelectorAll('.pmod[data-pmod="' + m + '"] button')) if (vis(b) && b.textContent.trim() && !b.querySelector('canvas, svg')
    && b.scrollWidth > b.clientWidth + 1) bad.push(m + ' tasto tagliato: ' + b.textContent.trim() + ' ' + b.scrollWidth + '>' + b.clientWidth);
  return bad; })`;

// PRONTA: aspetta che la pagina abbia la tabella dei parametri e la catena disegnata (con il Mac carico un'attesa
// fissa non basta: CATENA_PIENA girava prima della tabella e non accendeva nulla)
const PRONTA = `(async () => { for (let i = 0; i < 150; i++) { if (window.S && S.byId && S.byId.eqOn != null && document.querySelectorAll('#chainMods .mod').length > 3) break;
  await new Promise(r => setTimeout(r, 100)); } await new Promise(r => setTimeout(r, 300)); await document.fonts.ready; await new Promise(r => requestAnimationFrame(() => requestAnimationFrame(r))); return document.querySelectorAll('#chainMods .mod').length; })()`;
// MENU: apre "+ Modulo" e "Preset": il menu sta dentro la finestra, le voci non sono schiacciate e l'ultima si
// raggiunge scorrendo (nel plugin piccolo il menu usciva dal fondo, 08/12/2026)
const MENU = `(async () => { const bad = [], vw = innerWidth, vh = innerHeight, sl = ms => new Promise(r => setTimeout(r, ms)); let voci = 0;
  for (const [b, m] of [['btnAddMod', 'modMenu'], ['btnPreset', 'presetMenu']]) {
    const btn = document.getElementById(b), menu = document.getElementById(m); if (!btn || !menu) { bad.push('manca ' + b); continue; }
    btn.click(); await sl(150); const r = menu.getBoundingClientRect();
    if (menu.hidden || !r.height) { bad.push(m + ' non si apre'); continue; }
    if (r.top < -1 || r.left < -1 || r.bottom > vh + 1 || r.right > vw + 1) bad.push(m + ' fuori dalla finestra: ' + Math.round(r.left) + ',' + Math.round(r.top) + '-' + Math.round(r.right) + ',' + Math.round(r.bottom));
    const items = [...menu.children].filter(e => e.getBoundingClientRect().height); voci += items.length;
    for (const it of items) if (it.scrollHeight > it.clientHeight + 2) { bad.push(m + ' voce schiacciata: ' + it.textContent.trim().slice(0, 24)); break; }
    const last = items[items.length - 1]; if (last) { last.scrollIntoView({ block: 'nearest' }); await sl(50); const lr = last.getBoundingClientRect(), mr = menu.getBoundingClientRect();
      if (lr.bottom > mr.bottom + 1 || lr.bottom > vh + 1) bad.push(m + ' ultima voce irraggiungibile'); }
    btn.click(); menu.hidden = true; await sl(50); }
  return { bad, voci }; })()`;
module.exports = { CATENA_PIENA, BARRE, SCRITTE, PRONTA, MENU };
