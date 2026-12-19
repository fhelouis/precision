// FCP PRECISION · preset: quelli di Feliciano Chiriaco divisi per genere e quelli salvati dall'utente
// (file condiviso "presets" tra app e plugin). Un preset = valori predefiniti + le differenze scritte qui.
'use strict';

// I preset di fabbrica sono punti di partenza misurati: mosse piccole sull'EQ, compressione dolce,
// limiter che lavora pochi dB. Il guadagno del limiter dipende dal brano: regolalo a orecchio
// o lancia l'assistente dopo aver scelto il preset.
// fc: true = tra i migliori, nel sottomenu "Feliciano Chiriaco"; gli altri stanno nel menu generale per genere
// 1.5: filosofia nuova (misurata su master rap italiani e americani, elettronica e classica):
// il volume viene da compressori lenti (Glue + Color ~2 dB ciascuno), il clipper lavora al massimo ~3 dB,
// ogni esaltazione sta sul passive EQ, il multiband resta spento nel rap (sporca l'808), nessun
// de-esser di default (le esse dei master di riferimento sono intatte), saturazione solo dove serve.
const FC_PRESETS = [
  { genre: 'Rap / Hip hop', items: [
    { fc: true, name: 'Italian rap clean', target: -8.5, p: { hpfFreq: 25, lowMidFreq: 300, lowMidGain: -1, compOn: 0, bassMono: 130,
      peqOn: 1, peqLfFreq: 54, peqLfBoost: 1.5, peqHbFreq: 12000, peqHbBoost: 1.5, peqHbQ: 0.6,
      glueOn: 1, glueThreshold: -14, glueRatio: 2, glueAttack: 30, glueRelease: 300, glueHpf: 90,
      colorOn: 1, colorThreshold: -16, colorRatio: 2, colorAttack: 20, colorRelease: 400, colorHpf: 100, colorDrive: 20,
      clipOn: 1, clipThreshold: -2, clipKnee: 50, gain: 5, limiterRelease: 60 } },
    { fc: true, name: 'Trap 808 loud', target: -7.5, p: { hpfFreq: 24, lowMidFreq: 260, lowMidGain: -1.5, compOn: 0, bassMono: 150,
      peqOn: 1, peqLfFreq: 47, peqLfBoost: 2, peqLcFreq: 180, peqLcCut: 1, peqHbFreq: 12000, peqHbBoost: 2, peqHbQ: 0.7,
      glueOn: 1, glueThreshold: -15, glueRatio: 2, glueAttack: 30, glueRelease: 300, glueHpf: 100,
      colorOn: 1, colorThreshold: -16, colorRatio: 2, colorAttack: 20, colorRelease: 400, colorHpf: 110, colorDrive: 25,
      clipOn: 1, clipThreshold: -3, clipKnee: 50, widthHigh: 1.1, gain: 6.5, limiterRelease: 40 } },
    { fc: true, name: 'Boom bap warm', target: -9, p: { hpfFreq: 28, lowMidFreq: 320, lowMidGain: -1.2, lowMidQ: 0.9, compOn: 0, bassMono: 140,
      peqOn: 1, peqLfFreq: 82, peqLfBoost: 1.5, peqMbFreq: 1800, peqMbBoost: 0.8, peqHbFreq: 10000, peqHbBoost: 1,
      glueOn: 1, glueThreshold: -14, glueRatio: 2, glueAttack: 30, glueRelease: 400, glueHpf: 80,
      colorOn: 1, colorThreshold: -18, colorRatio: 2, colorAttack: 20, colorRelease: 400, colorDrive: 35,
      satOn: 1, satType: 1, satDrive: 2, satMix: 40, satFocus: 1, satFocusFreq: 200, gain: 5, limiterRelease: 60 } },
    { name: 'US rap punch', target: -8, p: { hpfFreq: 25, lowMidFreq: 280, lowMidGain: -1, compOn: 0, bassMono: 140,
      peqOn: 1, peqLfFreq: 54, peqLfBoost: 2, peqMbFreq: 2700, peqMbBoost: 1, peqHbFreq: 12000, peqHbBoost: 1.5,
      glueOn: 1, glueThreshold: -14, glueRatio: 2, glueAttack: 30, glueRelease: 300, glueHpf: 90,
      transOn: 1, transAttack: 15, transSpeed: 50, transMix: 60,
      clipOn: 1, clipThreshold: -2.5, clipKnee: 50, gain: 6, limiterRelease: 50 } },
    { name: 'Vocal forward', target: -9.5, p: { hpfFreq: 30, lowMidFreq: 280, lowMidGain: -1.5, compOn: 0, msMidFreq: 2500, msMidGain: 1,
      peqOn: 1, peqMbFreq: 2700, peqMbBoost: 1.2, peqHbFreq: 12000, peqHbBoost: 1,
      glueOn: 1, glueThreshold: -14, glueRatio: 2, glueAttack: 30, glueRelease: 300, glueHpf: 100,
      colorOn: 1, colorThreshold: -18, colorRatio: 1.5, colorAttack: 20, colorRelease: 400, colorDrive: 15, gain: 4.5 } }
  ] },
  { genre: 'Pop', items: [
    { name: 'Modern pop shine', target: -9, p: { hpfFreq: 25, lowMidFreq: 350, lowMidGain: -1, compOn: 0, msSideHighGain: 1, widthHigh: 1.15,
      peqOn: 1, peqLfFreq: 68, peqLfBoost: 1, peqHbFreq: 12000, peqHbBoost: 2, peqHbQ: 0.8,
      glueOn: 1, glueThreshold: -14, glueRatio: 2, glueAttack: 30, glueRelease: 300,
      colorOn: 1, colorThreshold: -18, colorRatio: 2, colorAttack: 20, colorRelease: 300, colorDrive: 15,
      clipOn: 1, clipThreshold: -1.5, gain: 5.5, limiterRelease: 60 } },
    { name: 'Ballad open', target: -12, p: { hpfFreq: 22, lowMidFreq: 300, lowMidGain: -1, compOn: 0, widthHigh: 1.1,
      peqOn: 1, peqHbFreq: 15000, peqHbBoost: 1.5, peqHbQ: 0.9,
      glueOn: 1, glueThreshold: -16, glueRatio: 1.5, glueAttack: 30, glueRelease: 600, gain: 3, limiterRelease: 150 } }
  ] },
  { genre: 'Rock / Metal', items: [
    { name: 'Rock glue', target: -9, p: { hpfFreq: 30, lowMidFreq: 400, lowMidGain: -1.5, lowMidQ: 1, compOn: 0,
      peqOn: 1, peqLfFreq: 82, peqLfBoost: 1, peqMbFreq: 2200, peqMbBoost: 1,
      glueOn: 1, glueThreshold: -14, glueRatio: 4, glueAttack: 30, glueRelease: 300,
      colorOn: 1, colorThreshold: -18, colorRatio: 2, colorDrive: 40,
      satOn: 1, satType: 0, satDrive: 3, satMix: 40, gain: 5 } },
    { name: 'Metal tight', target: -8, p: { hpfFreq: 35, lowMidFreq: 450, lowMidGain: -2, highMidFreq: 3500, highMidGain: -0.5, highMidDyn: -3, highMidThr: -24,
      lowRatio: 2.5, lowAttack: 50, lowRelease: 300, midRatio: 1, highRatio: 1, bassMono: 150, widthLow: 0.6,
      peqOn: 1, peqHbFreq: 10000, peqHbBoost: 1.5,
      glueOn: 1, glueThreshold: -14, glueRatio: 4, glueAttack: 10, glueRelease: 200,
      clipOn: 1, clipThreshold: -2.5, gain: 6.5, limiterRelease: 40 } }
  ] },
  { genre: 'Electronic', items: [
    { fc: true, name: 'Club EDM', target: -7.5, p: { hpfFreq: 25, lowMidFreq: 300, lowMidGain: -1.5, compOn: 0, bassMono: 150, widthLow: 0.5, widthHigh: 1.2,
      peqOn: 1, peqLfFreq: 54, peqLfBoost: 1.5, peqHbFreq: 12000, peqHbBoost: 1.5,
      glueOn: 1, glueThreshold: -14, glueRatio: 2, glueAttack: 30, glueRelease: 200, glueHpf: 100,
      colorOn: 1, colorThreshold: -16, colorRatio: 2, colorAttack: 20, colorRelease: 300, colorHpf: 110, colorDrive: 25,
      clipOn: 1, clipThreshold: -3, clipKnee: 50, gain: 7, limiterRelease: 30 } },
    { fc: true, name: 'French touch', target: -8.5, p: { hpfFreq: 25, lowMidFreq: 280, lowMidGain: -1, compOn: 0, bassMono: 120, widthHigh: 1.1,
      peqOn: 1, peqLfFreq: 68, peqLfBoost: 1.5, peqMbFreq: 1200, peqMbBoost: 0.8, peqHcFreq: 15000, peqHcCut: 0.5,
      glueOn: 1, glueThreshold: -14, glueRatio: 4, glueAttack: 10, glueRelease: 200, glueHpf: 60,
      colorOn: 1, colorThreshold: -18, colorRatio: 2, colorDrive: 45,
      satOn: 1, satType: 0, satDrive: 3, satMix: 35, satFocus: 1, satFocusFreq: 300, gain: 6, limiterRelease: 50 } },
    { name: 'Techno deep', target: -8, p: { hpfFreq: 28, lowMidFreq: 220, lowMidGain: -1.5, compOn: 0, bassMono: 180, widthLow: 0.4,
      peqOn: 1, peqLfFreq: 47, peqLfBoost: 1, peqLcFreq: 150, peqLcCut: 1,
      glueOn: 1, glueThreshold: -14, glueRatio: 2, glueAttack: 30, glueRelease: 300, glueHpf: 100,
      colorOn: 1, colorThreshold: -18, colorRatio: 2, colorDrive: 30, gain: 6.5 } },
    { name: 'Melodic / Moderat', target: -9.5, p: { hpfFreq: 22, lowMidFreq: 300, lowMidGain: -0.8, compOn: 0, bassMono: 110, widthHigh: 1.2, widthMid: 1.05,
      peqOn: 1, peqLfFreq: 54, peqLfBoost: 1, peqHbFreq: 15000, peqHbBoost: 1.5, peqHbQ: 0.9,
      glueOn: 1, glueThreshold: -16, glueRatio: 2, glueAttack: 30, glueRelease: 400,
      colorOn: 1, colorThreshold: -20, colorRatio: 1.5, colorDrive: 20, gain: 4.5, limiterRelease: 80 } },
    { name: 'House groove', target: -8, p: { hpfFreq: 25, lowMidFreq: 350, lowMidGain: -1, compOn: 0, bassMono: 140, widthHigh: 1.15,
      peqOn: 1, peqLfFreq: 68, peqLfBoost: 1.2, peqHbFreq: 12000, peqHbBoost: 1.5,
      glueOn: 1, glueThreshold: -14, glueRatio: 2, glueAttack: 30, glueRelease: 200,
      transOn: 1, transAttack: 10, transSustain: -5, transMix: 70, gain: 6, limiterRelease: 50 } }
  ] },
  { genre: 'Ambient / Experimental', items: [
    { fc: true, name: 'Wide ambient', target: -15, p: { hpfFreq: 20, lowMidFreq: 280, lowMidGain: -0.8, compOn: 0, bassMono: 100, widthMid: 1.1, widthHigh: 1.25,
      peqOn: 1, peqHbFreq: 15000, peqHbBoost: 1.5, peqHbQ: 1,
      glueOn: 1, glueThreshold: -20, glueRatio: 1.5, glueAttack: 30, glueRelease: 800, gain: 1.5, limiterRelease: 200 } },
    { name: 'Dark drone', target: -18, p: { hpfFreq: 18, highMidFreq: 4000, highMidGain: -1, compOn: 0, bassMono: 80,
      peqOn: 1, peqLfFreq: 68, peqLfBoost: 1, peqHcFreq: 10000, peqHcCut: 1,
      satOn: 1, satType: 1, satDrive: 2, satMix: 40, gain: 1, limiterRelease: 300 } }
  ] },
  { genre: 'Acoustic / Jazz / Classical', items: [
    { name: 'Acoustic natural', target: -14, p: { hpfFreq: 30, lowMidFreq: 250, lowMidGain: -1, compOn: 0,
      peqOn: 1, peqHbFreq: 12000, peqHbBoost: 1, peqHbQ: 0.9,
      glueOn: 1, glueThreshold: -20, glueRatio: 1.5, glueAttack: 30, glueRelease: 600, gain: 2, limiterRelease: 150 } },
    { name: 'Jazz club', target: -14, p: { hpfFreq: 25, lowMidFreq: 400, lowMidGain: -0.8, compOn: 0,
      peqOn: 1, peqLfFreq: 68, peqLfBoost: 0.8, peqMbFreq: 2200, peqMbBoost: 0.5,
      colorOn: 1, colorThreshold: -22, colorRatio: 1.5, colorAttack: 30, colorRelease: 600, colorDrive: 30, gain: 2 } },
    { fc: true, name: 'Classical transparent', target: -18, p: { hpfFreq: 18, compOn: 0, msOn: 0, bassMono: 0, gain: 0.5, limiterRelease: 400 } },
    { name: 'Orchestral hall', target: -16, p: { hpfFreq: 18, compOn: 0, msOn: 0, bassMono: 0,
      peqOn: 1, peqHbFreq: 15000, peqHbBoost: 1, peqHbQ: 1,
      glueOn: 1, glueThreshold: -24, glueRatio: 1.2, glueAttack: 30, glueRelease: 1000, gain: 1, limiterRelease: 400 } }
  ] },
  { genre: 'Lo-fi / Chill', items: [
    { name: 'Lo-fi tape', target: -12, p: { hpfFreq: 35, compOn: 0, widthHigh: 0.9,
      peqOn: 1, peqLfFreq: 82, peqLfBoost: 1, peqHcFreq: 9000, peqHcCut: 2,
      colorOn: 1, colorThreshold: -18, colorRatio: 2, colorAttack: 25, colorDrive: 50,
      satOn: 1, satType: 0, satDrive: 5, satMix: 60, gain: 3 } }
  ] },
  { genre: 'Podcast / Voice', items: [
    { name: 'Spoken word', target: -16, p: { hpfFreq: 70, lowMidFreq: 300, lowMidGain: -1.5, compOn: 0, width: 0.8,
      peqOn: 1, peqMbFreq: 3300, peqMbBoost: 1.2,
      deessOn: 1, deessMode: 1, deessFreq: 6500, deessAmount: 50, deessRange: 6,
      glueOn: 1, glueThreshold: -24, glueRatio: 3, glueAttack: 10, glueRelease: 150, gain: 3 } }
  ] }
];

let USER_PRESETS = [];
let presetName = '';
(async () => { try { const t = P.store ? await P.store('presets') : null; if (t) USER_PRESETS = JSON.parse(t).user || []; } catch (e) {} })();
const saveUserPresets = () => { if (P.storeSet) P.storeSet('presets', JSON.stringify({ user: USER_PRESETS })); };

function applyPreset(pr) {
  const all = {};
  for (const i of S.table) { const v = pr.p && pr.p[i.id] != null ? pr.p[i.id] : pr.full ? pr.full[i.id] : undefined; all[i.id] = v != null ? v : i.default; }
  if (pr.full) applyLegacy(all, pr.full, pr.v);  // 1.6: preset utente salvati con la 1.5 (senza v)
  Object.assign(S.params, all);
  P.send({ cmd: 'params', params: all });
  if (pr.target != null) { S.targetKey = 'custom'; S.customTarget = pr.target; }
  presetName = pr.name; S.notes = [];
  if (S.mod !== 'assist' && !present(S.mod) && MODS[S.mod]) selectMod('assist');
  buildMsKnobs(); syncAll(); saveSettings(); refreshUI(); showPresetName();
}
function showPresetName() { const b = $('btnPreset'); if (b) b.textContent = presetName ? presetName : T('Presets'); }

// menu: Feliciano Chiriaco (preset divisi per genere) e i miei preset
function presetMenu(anchor) {
  const menu = $('presetMenu');
  if (!menu.hidden) { closePresetMenu(); return; }
  menu.innerHTML = '';
  const item = (label, sub, fn, cls = '') => { const b = document.createElement('button'); b.className = 'pi ' + cls; b.innerHTML = `<span>${label}</span>${sub ? '<i>›</i>' : ''}`; if (fn) b.onclick = fn; return b; };
  const flyout = (parent, build) => {
    const s = document.createElement('div'); s.className = 'pmenu sub'; s.hidden = true; build(s); parent.append(s);
    parent.addEventListener('mouseenter', () => { parent.parentNode.querySelectorAll(':scope > .pwrap > .pmenu.sub').forEach(x => { if (x !== s) x.hidden = true; }); s.hidden = false; placeSub(parent, s); });
    // il clic apre soltanto: il passaggio del mouse l'ha gia' aperto, un toggle lo richiuderebbe subito
    parent.firstChild.onclick = e => { e.stopPropagation(); s.hidden = false; placeSub(parent, s); };
  };
  menu.append(item(T('Default (flat)'), false, () => { applyPreset({ name: '', p: {} }); closePresetMenu(); }));
  const presetBtn = pr => item(esc(pr.name) + `<small>${num(pr.target, 0)} LUFS</small>`, false, () => { applyPreset(pr); closePresetMenu(); }, pr.name === presetName.replace(/ \*$/, '') ? 'cur' : '');
  // Feliciano Chiriaco: solo i migliori
  const fc = document.createElement('div'); fc.className = 'pwrap';
  fc.append(item('<b>Feliciano Chiriaco</b>', true, null, 'fc'));
  flyout(fc, s => {
    for (const g of FC_PRESETS) {
      const best = g.items.filter(pr => pr.fc); if (!best.length) continue;
      const h = document.createElement('div'); h.className = 'ph'; h.textContent = T(g.genre); s.append(h);
      for (const pr of best) s.append(presetBtn(pr));
    }
  });
  menu.append(fc);
  // menu generale: gli altri preset, per genere
  const sep = () => { const d = document.createElement('div'); d.className = 'psep'; menu.append(d); };
  sep();
  for (const g of FC_PRESETS) {
    const rest = g.items.filter(pr => !pr.fc); if (!rest.length) continue;
    const gw = document.createElement('div'); gw.className = 'pwrap';
    gw.append(item(esc(T(g.genre)), true));
    flyout(gw, s => { for (const pr of rest) s.append(presetBtn(pr)); });
    menu.append(gw);
  }
  sep();
  // preset dell'utente
  const uw = document.createElement('div'); uw.className = 'pwrap';
  uw.append(item(T('My presets') + (USER_PRESETS.length ? ` <small>${USER_PRESETS.length}</small>` : ''), true));
  flyout(uw, s => {
    if (!USER_PRESETS.length) { const d = document.createElement('div'); d.className = 'ph'; d.textContent = T('No presets saved yet'); s.append(d); }
    USER_PRESETS.forEach((pr, i) => {
      const b = item(esc(pr.name), false, () => { applyPreset(pr); closePresetMenu(); }, pr.name === presetName ? 'cur' : '');
      const x = document.createElement('em'); x.className = 'del'; x.textContent = '×'; x.title = T('Delete this preset');
      x.onclick = e => { e.stopPropagation(); USER_PRESETS.splice(i, 1); saveUserPresets(); closePresetMenu(); presetMenu(anchor); };
      b.append(x); s.append(b);
    });
  });
  menu.append(uw);
  // salva
  const sv = document.createElement('div'); sv.className = 'psave';
  sv.innerHTML = `<input id="presetNew" maxlength="40" placeholder="${T('Name of the new preset')}"><button class="small">${T('Save')}</button>`;
  const doSave = () => {
    const n = $('presetNew').value.trim(); if (!n) { $('presetNew').focus(); return; }
    const full = {}; for (const i of S.table) if (i.id !== 'msSolo') full[i.id] = S.params[i.id];
    const pr = { name: n, v: S.stateVersion || 2, target: currentTarget(), full };
    const k = USER_PRESETS.findIndex(x => x.name === n); if (k >= 0) USER_PRESETS[k] = pr; else USER_PRESETS.push(pr);
    saveUserPresets(); presetName = n; showPresetName(); closePresetMenu();
  };
  sv.querySelector('button').onclick = doSave;
  sv.querySelector('input').onkeydown = e => { if (e.key === 'Enter') doSave(); e.stopPropagation(); };
  menu.append(sv);
  const r = anchor.getBoundingClientRect();
  menu.hidden = false;
  placeMenu(menu, r);
}
function placeSub(parent, s) {
  const r = parent.getBoundingClientRect();
  let x = r.right + 2; if (x + s.offsetWidth > innerWidth - 8) x = r.left - s.offsetWidth - 2;
  s.style.maxHeight = (innerHeight - 16) + 'px'; s.style.overflowY = 'auto';  // sottomenu lungo in una finestra bassa: scorre
  let y = r.top - 5; if (y + s.offsetHeight > innerHeight - 8) y = Math.max(8, innerHeight - 8 - s.offsetHeight);
  s.style.left = x + 'px'; s.style.top = y + 'px';
}
function closePresetMenu() { $('presetMenu').hidden = true; }
$('btnPreset').onclick = e => presetMenu(e.currentTarget);
document.addEventListener('pointerdown', e => { const m = $('presetMenu'); if (!m.hidden && !m.contains(e.target) && e.target !== $('btnPreset')) closePresetMenu(); });
// se l'utente cambia un parametro a mano il nome del preset resta, con un asterisco
const _setParamP = setParam;
setParam = function (id, v, send = true) { _setParamP(id, v, send); if (send && presetName && id !== 'msSolo' && !/\*$/.test(presetName)) { presetName += ' *'; showPresetName(); } };
showPresetName();

// ---------- messaggi di Feliciano agli utenti (aggiornamenti, novita'): stesso file di VIXER e FCP Factory,
// felicianochiriaco.it/factory/messages.json, prodotto "precision". Ogni messaggio si vede una volta sola:
// esce solo nella prima istanza che si apre (le altre istanze nella stessa DAW non lo mostrano) e conta come
// visto appena compare, non quando si preme OK, cosi' non torna nemmeno nelle istanze aperte dopo.
(() => {
  if (!P.messagesText) return;
  const verNum = v => { const m = String(v || '').match(/(\d+)\.(\d+)\.(\d+)/); return m ? +m[1] * 1e6 + +m[2] * 1e3 + +m[3] : null; };
  const busy = () => document.querySelector('.ovl.nag,.ovl.email,.ovl.guide,.ovl.about,.ovl.fcpmsg');
  async function run() {
    let list = [];
    try {
      const txt = await P.messagesText(); if (!txt) return;
      const j = JSON.parse(txt), info = await Promise.resolve().then(() => P.info()).catch(() => ({})), v = verNum(info && info.version);
      let seen = []; try { seen = JSON.parse(await P.store('msgseen')) || []; } catch (e) {}
      const today = new Date().toISOString().slice(0, 10);
      list = (j.messages || []).filter(m => m && m.id && !seen.includes(String(m.id)) && Array.isArray(m.products) && m.products.includes('precision')
        && (!m.until || String(m.until) >= today)
        && (!m.minVersion || v == null || verNum(m.minVersion) == null || v >= verNum(m.minVersion))
        && (!m.maxVersion || v == null || verNum(m.maxVersion) == null || v <= verNum(m.maxVersion))).slice(0, 3);
      if (!list.length) return;
      if (P.msgClaim) {  // nel plugin: un'altra istanza della DAW li ha gia' presi? allora qui non escono
        const mine = await P.msgClaim(list.map(m => String(m.id))).catch(() => []);
        list = list.filter(m => mine.includes(String(m.id)));
        if (!list.length) return;
      }
      // rileggo il file subito prima di scrivere: un'altra istanza (o l'app) puo' averne aggiunti nel frattempo
      try { seen = [...new Set([...(JSON.parse(await P.store('msgseen')) || []), ...seen])]; } catch (e) {}
      list.forEach(m => { const id = String(m.id); if (!seen.includes(id)) seen.push(id); });
      P.storeSet('msgseen', JSON.stringify(seen.slice(-200)));
      const show = () => {
        if (!list.length) return;
        if (busy()) { setTimeout(show, 2000); return; }
        const m = list.shift();
        const url = /^https:\/\/([\w-]+\.)*felicianochiriaco\.it\//.test(m.url || '') ? m.url : '';
        const o = document.createElement('div'); o.className = 'ovl nag fcpmsg';
        o.innerHTML = `<div class="ncard"><div class="mfrom">${esc(T('MESSAGE FROM FELICIANO'))}</div><h2></h2><p class="mtxt"></p>
          <div class="mbtns"><button class="ghost" data-k="ok">OK</button>${url ? '<button class="primary" data-k="go"></button>' : ''}</div></div>`;
        o.querySelector('h2').textContent = String(m.title || '').slice(0, 120);
        o.querySelector('.mtxt').textContent = String(m.text || '').slice(0, 1200);
        if (url) o.querySelector('[data-k=go]').textContent = String(m.button || T('Open')).slice(0, 40);
        const done = go => { o.remove(); if (go && url) P.openUrl(url); setTimeout(show, 400); };
        o.querySelector('[data-k=ok]').onclick = () => done(false);
        if (url) o.querySelector('[data-k=go]').onclick = () => done(true);
        document.body.append(o);
      };
      show();
    } catch (e) {}
  }
  setTimeout(run, 6000);
})();
