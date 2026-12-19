// FCP PRECISION · lingua, guida al primo avvio, finestra di sostegno e licenza (stesso modello dell'ecosistema FCP:
// software libero AGPL-3.0, donazione suggerita a MID SIDE APS; chi ha donato non vede piu' la finestra di sostegno).
// Preferenze globali (lingua, guida vista) e licenza: file condivisi da app e plugin (P.store / P.storeSet).
'use strict';
const PREFS = { lang: 'en', guideDone: false };
const LIC_URL = 'https://script.google.com/macros/s/AKfycbzcNs9qtD67_cmCjNOPdhsZIZLbBZHByu_RTJFM9QLEScBsRMWdf1kpXIr1FefgTRA/exec';
const SITE_URL = 'https://felicianochiriaco.it/software-precision.html';
const PRICE = 10, PRICE_ALL = 30, NAG_S = 8; // 03/12/2026: PRECISION 10 €, tutti i software FCP 30 €
// impronta SHA-256 dell'email dell'autore: l'autore e' sempre licenziato (l'email non e' scritta nel codice)
const OWNER_H = 'b4addd78e48686c38d096d9bbe0eb2fe59643d9ff2ea73c2535a062d78a8405c';
let LIC = null;  // { email, licensed, owner, checked }

Object.assign(IT, {
  'Welcome to PRECISION': 'Benvenuto in PRECISION',
  'Mastering with an assistant and a full manual chain. This short guide shows the main parts (1 minute). You can open it again with the ? button.':
    'Mastering con un assistente e una catena manuale completa. Questa piccola guida mostra le parti principali (1 minuto). Puoi riaprirla con il pulsante ?.',
  'Your track': 'Il tuo brano',
  'Open a track or drop it on the window. Space plays and pauses.': 'Apri un brano o trascinalo nella finestra. Spazio avvia e mette in pausa.',
  'Press Listen and play the track in the DAW (20–30 s of the loudest part are enough), then Stop: the assistant analyses what it heard. You can also open a file.':
    "Premi Ascolta e fai suonare il brano nella DAW (bastano 20–30 s della parte più forte), poi Ferma: l'assistente analizza ciò che ha sentito. Puoi anche aprire un file.",
  'Displays': 'Visualizzazioni',
  'Spectrogram, waveform, sonogram, spectrum, loudness and stereo, before and after. Wheel: zoom; click: position.':
    'Spettrogramma, forma d\'onda, sonogramma, spettro, loudness e stereo, prima e dopo. Rotellina: zoom; clic: posizione.',
  'Automatic mode': 'Modalità automatica',
  'Choose genre, target and ceiling (or let the model recognize the genre), then press Analyse and master. The notes explain every choice.':
    'Scegli genere, obiettivo e ceiling (oppure lascia che il modello riconosca il genere), poi premi Analizza e masterizza. Le note spiegano ogni scelta.',
  'Manual mode: the chain': 'Modalità manuale: la catena',
  'Input › M/S EQ › Equalizer › Dynamics › Stereo › Limiter. Click a module to edit it; the dot switches it on and off. Knobs: drag, wheel, double click = default.':
    'Input › M/S EQ › Equalizer › Dynamics › Stereo › Limiter. Clic su un modulo per modificarlo; il pallino lo accende e spegne. Manopole: trascina, rotellina, doppio clic = predefinito.',
  'Compare honestly': 'Confronta onestamente',
  'MASTER / ORIGINAL (key B) switches without clicks. Level match turns the master down to the loudness of the original: you judge the sound, not the volume.':
    'MASTER / ORIGINALE (tasto B) cambia senza clic. Level match abbassa il master al loudness dell\'originale: giudichi il suono, non il volume.',
  'Meters and analysis': 'Meter e analisi',
  'True peak, momentary, short-term and integrated loudness (EBU R128), correlation, before/after table and tonal balance.':
    'True peak, loudness momentary, short-term e integrated (EBU R128), correlazione, tabella prima/dopo e bilanciamento tonale.',
  'Export': 'Esportazione',
  'WAV 16/24/32 float, sample-rate conversion and dither, then Export….': 'WAV 16/24/32 float, conversione di frequenza e dither, poi Esporta….',
  'Print the master': 'Stampa il master',
  'In the plug-in the DAW renders the master: render or bounce the track as usual.': 'Nel plugin il master lo stampa la DAW: esporta o fai il bounce della traccia come al solito.',
  'Language, guide and license': 'Lingua, guida e licenza',
  'EN / IT changes the language. ? opens this guide. The PRECISION logo opens About and license.':
    'EN / IT cambia la lingua. ? apre questa guida. Il logo PRECISION apre Informazioni e licenza.',
  'Thank you for using PRECISION': 'Grazie di usare PRECISION',
  'PRECISION is free and open source (AGPL-3.0). If it helps your music, support it with a donation to MID SIDE APS, the association that funds Feliciano Chiriaco Plugins.':
    'PRECISION è libero e open source (AGPL-3.0). Se ti aiuta nella tua musica, sostienilo con una donazione a MID SIDE APS, l\'associazione che finanzia Feliciano Chiriaco Plugins.',
  'Suggested donation: 10 €.': 'Donazione suggerita: 10 €.',
  "PRECISION is free and works completely. If you haven't donated, this window only asks you to wait 8 seconds each time you open your DAW (in the app: at each start).": 'PRECISION è gratuito e funziona completamente. Se non hai donato, questa finestra ti chiede solo di aspettare 8 secondi a ogni avvio della DAW (nell\'app: a ogni apertura).',
  'With a donation of at least 10 € (same email you enter in About › License) this window no longer appears.':
    'Con una donazione di almeno 10 € (stessa email che inserisci in Informazioni › Licenza) questa finestra non compare più.',
  'Already donated?': 'Hai già donato?',
  'About PRECISION': 'Informazioni su PRECISION', 'Version': 'Versione', 'License': 'Licenza', 'Status': 'Stato',
  'Free and open source software · GNU AGPL-3.0. You may use it for commercial releases, study it, modify it and share it under the same license.':
    'Software libero e open source · GNU AGPL-3.0. Puoi usarlo per uscite commerciali, studiarlo, modificarlo e condividerlo con la stessa licenza.',
  '✓ Free · no time limit': '✓ Libero · senza scadenza', '✓ Free · works completely (8-second wait at each DAW start)': '✓ Gratuito · funziona completamente (attesa di 8 secondi a ogni avvio della DAW)', '♥ Supporter — thank you!': '♥ Sostenitore — grazie!', '★ Licensed to the author': '★ Licenza dell\'autore',
  'Email of your donation': 'Email della donazione', 'Invalid email address.': 'Indirizzo email non valido.',
  'An internet connection is needed to check the donation (once).': 'Serve una connessione a internet per verificare la donazione (una volta).',
  'No donation found yet for this email: PayPal can take a few minutes. Donated with another email? Write to Feliciano.':
    'Nessuna donazione trovata per questa email: PayPal può metterci qualche minuto. Hai donato con un\'altra email? Scrivi a Feliciano.',
  '♥ Thank you! The support window will not appear any more.': '♥ Grazie! La finestra di sostegno non comparirà più.',
  'Welcome back, Feliciano: PRECISION is licensed to you.': 'Bentornato Feliciano: PRECISION è licenziato a te.',
  'Third-party components: Steinberg VST3 SDK (MIT), Steinberg ASIO SDK on Windows (GPLv3), miniaudio (MIT-0), Eigen (MPL 2.0), YAMNet model by Google (Apache 2.0), HTDemucs voice separation model by Meta (MIT), Microsoft WebView2 SDK on Windows (BSD-3). ASIO is a trademark and software of Steinberg Media Technologies GmbH.': 'Componenti di terzi: Steinberg VST3 SDK (MIT), Steinberg ASIO SDK su Windows (GPLv3), miniaudio (MIT-0), Eigen (MPL 2.0), modello YAMNet di Google (Apache 2.0), modello di separazione della voce HTDemucs di Meta (MIT), Microsoft WebView2 SDK su Windows (BSD-3). ASIO è un marchio e un software di Steinberg Media Technologies GmbH.',
});

// ---------- SHA-256 (per l'impronta dell'email: niente dipendenze, funziona anche dove crypto.subtle manca)
function sha256(str) {
  const K = [0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2];
  const b = Array.from(new TextEncoder().encode(str)), l = b.length * 8;
  b.push(0x80); while (b.length % 64 !== 56) b.push(0);
  for (let i = 7; i >= 0; i--) b.push(i >= 4 ? 0 : (l >>> (i * 8)) & 255);
  let H = [0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19];
  const r = (x, n) => (x >>> n) | (x << (32 - n)), W = new Array(64);
  for (let o = 0; o < b.length; o += 64) {
    for (let i = 0; i < 16; i++) W[i] = (b[o + 4 * i] << 24) | (b[o + 4 * i + 1] << 16) | (b[o + 4 * i + 2] << 8) | b[o + 4 * i + 3];
    for (let i = 16; i < 64; i++) { const s0 = r(W[i - 15], 7) ^ r(W[i - 15], 18) ^ (W[i - 15] >>> 3), s1 = r(W[i - 2], 17) ^ r(W[i - 2], 19) ^ (W[i - 2] >>> 10); W[i] = (W[i - 16] + s0 + W[i - 7] + s1) | 0; }
    let [a, bb, c, d, e, f, g, h] = H;
    for (let i = 0; i < 64; i++) {
      const t1 = (h + (r(e, 6) ^ r(e, 11) ^ r(e, 25)) + ((e & f) ^ (~e & g)) + K[i] + W[i]) | 0, t2 = ((r(a, 2) ^ r(a, 13) ^ r(a, 22)) + ((a & bb) ^ (a & c) ^ (bb & c))) | 0;
      h = g; g = f; f = e; e = (d + t1) | 0; d = c; c = bb; bb = a; a = (t1 + t2) | 0;
    }
    H = H.map((v, i) => (v + [a, bb, c, d, e, f, g, h][i]) | 0);
  }
  return H.map(v => (v >>> 0).toString(16).padStart(8, '0')).join('');
}
const isOwner = e => sha256(String(e || '').trim().toLowerCase()) === OWNER_H;

// ---------- preferenze globali e lingua
async function initPrefs() {
  try { const t = P.store ? await P.store('prefs') : null; if (t) Object.assign(PREFS, JSON.parse(t)); } catch (e) {}
  try { const t = P.store ? await P.store('license') : null; if (t) LIC = JSON.parse(t); } catch (e) {}
  if (LIC && LIC.email && isOwner(LIC.email)) { LIC.licensed = true; LIC.owner = true; }
  LANG.cur = PREFS.lang === 'it' ? 'it' : 'en';
  $('lang').value = LANG.cur;
}
function savePrefs() { if (P.storeSet) P.storeSet('prefs', JSON.stringify(PREFS)); }
function saveLic() { if (P.storeSet && LIC) P.storeSet('license', JSON.stringify(LIC)); }
$('lang').onchange = () => { LANG.cur = PREFS.lang = $('lang').value; savePrefs(); relang(); };

// ---------- sovrapposizioni (guida, sostegno, informazioni)
function overlay(cls) {
  const d = document.createElement('div'); d.className = 'ovl ' + (cls || ''); document.body.append(d); return d;
}
const el = (tag, cls, html) => { const e = document.createElement(tag); if (cls) e.className = cls; if (html != null) e.innerHTML = html; return e; };

// ---------- guida al primo avvio
function guideSteps() {
  const s = [
    { t: 'Welcome to PRECISION', x: 'Mastering with an assistant and a full manual chain. This short guide shows the main parts (1 minute). You can open it again with the ? button.' },
    PLUGIN ? { sel: '#btnLearn', t: 'Your track', x: 'Press Listen and play the track in the DAW (20–30 s of the loudest part are enough), then Stop: the assistant analyses what it heard. You can also open a file.' }
      : { sel: '#btnOpen', t: 'Your track', x: 'Open a track or drop it on the window. Space plays and pauses.' },
    { sel: '.display', t: 'Displays', x: 'Spectrogram, waveform, sonogram, spectrum, loudness and stereo, before and after. Wheel: zoom; click: position.' },
    { sel: '.mod.assist', mod: 'assist', panel: true, t: 'Automatic mode', x: 'Choose genre, target and ceiling (or let the model recognize the genre), then press Analyse and master. The notes explain every choice.' },
    { sel: '#chain', t: 'Manual mode: the chain', x: 'Input › M/S EQ › Equalizer › Dynamics › Stereo › Limiter. Click a module to edit it; the dot switches it on and off. Knobs: drag, wheel, double click = default.' },
    { sel: '#ab', t: 'Compare honestly', x: 'MASTER / ORIGINAL (key B) switches without clicks. Level match turns the master down to the loudness of the original: you judge the sound, not the volume.' },
    { sel: 'aside', t: 'Meters and analysis', x: 'True peak, momentary, short-term and integrated loudness (EBU R128), correlation, before/after table and tonal balance.' },
    PLUGIN ? { t: 'Print the master', x: 'In the plug-in the DAW renders the master: render or bounce the track as usual.' }
      : { sel: '#btnExport', t: 'Export', x: 'WAV 16/24/32 float, sample-rate conversion and dither, then Export….' },
    { sel: '.hright', t: 'Language, guide and license', x: 'EN / IT changes the language. ? opens this guide. The PRECISION logo opens About and license.' }
  ];
  return s;
}
function showGuide() {
  document.querySelector('.ovl.guide')?.remove();
  const steps = guideSteps(); let i = 0;
  const d = overlay('guide'), hole = el('div', 'ghole'), card = el('div', 'gcard');
  const NS = 'http://www.w3.org/2000/svg', veil = document.createElementNS(NS, 'svg'), vp = document.createElementNS(NS, 'path');
  veil.setAttribute('class', 'gveil'); veil.append(vp);
  d.append(veil, hole, card);
  // velo scuro su tutta la finestra tranne il riquadro della zona (rettangolo arrotondato ritagliato, regola evenodd)
  const veilAt = (x, y, w, h) => {
    const W = innerWidth, H = innerHeight, k = Math.min(10, w / 2, h / 2);
    veil.setAttribute('viewBox', `0 0 ${W} ${H}`);
    vp.setAttribute('d', `M0 0H${W}V${H}H0Z M${x + k} ${y}H${x + w - k}A${k} ${k} 0 0 1 ${x + w} ${y + k}V${y + h - k}A${k} ${k} 0 0 1 ${x + w - k} ${y + h}`
      + `H${x + k}A${k} ${k} 0 0 1 ${x} ${y + h - k}V${y + k}A${k} ${k} 0 0 1 ${x + k} ${y}Z`);
  };
  addEventListener('resize', () => { if (d.isConnected) show(); });
  const end = () => { d.remove(); PREFS.guideDone = true; savePrefs(); };
  const show = () => {
    const st = steps[i];
    if (st.mod) selectMod(st.mod);
    const tg = st.sel && document.querySelector(st.sel);
    card.innerHTML = `<div class="gstep">${i + 1} / ${steps.length}</div><h2>${T(st.t)}</h2><p>${T(st.x)}</p>`;
    const nav = el('div', 'gnav');
    const skip = el('button', 'ghost small', T(i === 0 ? 'Skip guide' : 'Back'));
    skip.onclick = () => { if (i === 0) end(); else { i--; show(); } };
    const next = el('button', 'primary', T(i === steps.length - 1 ? 'Done' : 'Next'));
    next.onclick = () => { if (i === steps.length - 1) end(); else { i++; show(); } };
    nav.append(skip, next); card.append(nav);
    if (tg) {
      const r = tg.getBoundingClientRect(), pad = 6, hx = r.left - pad, hy = r.top - pad, hw = r.width + 2 * pad, hh = r.height + 2 * pad;
      Object.assign(hole.style, { display: 'block', left: hx + 'px', top: hy + 'px', width: hw + 'px', height: hh + 'px' });
      veil.style.display = ''; veilAt(hx, hy, hw, hh);
      const cw = 380, ch = card.offsetHeight || 170, W = innerWidth, H = innerHeight;
      let x = Math.min(W - cw - 16, Math.max(16, r.left)), y = r.bottom + 14;
      if (y + ch > H - 10) y = Math.max(10, r.top - ch - 14);
      if (r.height > H * 0.5) { y = Math.max(10, Math.min(H - ch - 10, r.top + 20)); x = r.left > W / 2 ? Math.max(16, r.left - cw - 18) : Math.min(W - cw - 16, r.right + 18); }
      Object.assign(card.style, { left: x + 'px', top: y + 'px', transform: 'none' });
    } else {
      hole.style.display = 'none'; veil.style.display = 'none';
      Object.assign(card.style, { left: '50%', top: '50%', transform: 'translate(-50%,-50%)' });
    }
    next.focus();
  };
  d.addEventListener('keydown', e => { if (e.key === 'Escape') end(); });
  show();
}
$('btnHelp').onclick = showGuide;

// ---------- finestra di sostegno: nell'app a ogni avvio, nel plugin alla prima apertura in ogni sessione della DAW
function donateURL(amount) {
  const em = LIC && LIC.email;
  return 'https://www.paypal.com/cgi-bin/webscr?cmd=_donations&business=' + encodeURIComponent('midsideaps' + '@' + 'gmail.com') + '&currency_code=EUR'
    + (amount ? '&amount=' + amount : '') + '&item_number=precision'
    + '&item_name=' + encodeURIComponent('Donation to MID SIDE APS for the PRECISION project' + (em ? ' - ' + em : ''))
    + (em ? '&custom=' + encodeURIComponent(em) : '') + '&notify_url=' + encodeURIComponent(LIC_URL + '?ipn=1');
}
function showNag() {
  return new Promise(done => {
    const d = overlay('nag'), c = el('div', 'ncard');
    c.innerHTML = `<img class="nlogo" src="logo.svg" alt=""><h2>${T('Thank you for using PRECISION')}</h2>
      <p>${T('PRECISION is free and open source (AGPL-3.0). If it helps your music, support it with a donation to MID SIDE APS, the association that funds Feliciano Chiriaco Plugins.')}</p>
      <p><b>${T('Suggested donation: 10 €.')}</b> ${T('All FCP software (VIXER, FLUID, PRECISION and the others): 30 € in a single donation.')}</p>
      <p class="nfree">${T("PRECISION is free and works completely. If you haven't donated, this window only asks you to wait 8 seconds each time you open your DAW (in the app: at each start).")}</p>
      <div class="ncount"><svg viewBox="0 0 44 44"><circle cx="22" cy="22" r="19" class="nbg"/><circle cx="22" cy="22" r="19" class="nfg"/></svg><b>${NAG_S}</b></div>
      <div class="nbtns"><button class="don">♥ ${PRICE} € · PRECISION</button><button class="ghost all">♥ ${PRICE_ALL} € · ${T('All FCP')}</button><button class="ghost oth">${T('Another amount')}</button><button class="primary go" hidden>${T('Continue')}</button></div>
      <div class="nfoot">${T('With a donation of at least 10 € (same email you enter in About › License) this window no longer appears.')} <a class="lnk">${T('Already donated?')}</a></div>`;
    d.append(c);
    c.querySelector('.don').onclick = () => P.openUrl(donateURL(PRICE));
    c.querySelector('.all').onclick = () => P.openUrl(donateURL(PRICE_ALL));
    c.querySelector('.oth').onclick = () => P.openUrl(donateURL());
    const close = () => { if (!d.isConnected) return; d.remove(); if (P.nagDone) P.nagDone(); done(); };
    d.__close = close; // la risposta del server arrivata tardi (autoSupporter) chiude la finestra
    c.querySelector('.go').onclick = close;
    c.querySelector('.lnk').onclick = () => { close(); showAbout(); };
    let n = NAG_S;
    const tick = () => {
      if (!d.isConnected) return;
      c.querySelector('.ncount b').textContent = n > 0 ? n : '✓';
      c.querySelector('.nfg').style.strokeDashoffset = String(119.4 * (n / NAG_S));
      if (n <= 0) { c.querySelector('.ncount').classList.add('done'); const g = c.querySelector('.go'); g.hidden = false; g.focus(); return; }
      n--; setTimeout(tick, 1000);
    };
    tick();
  });
}

// ---------- informazioni e licenza
function licStatus() {
  if (LIC && LIC.owner) return T('★ Licensed to the author');
  if (LIC && LIC.licensed) return LIC.label ? '♥ ' + LIC.label : T('♥ Supporter — thank you!');
  return T('✓ Free · works completely (8-second wait at each DAW start)');
}
async function licCheck(email) {
  email = String(email || '').trim().toLowerCase();
  if (!/^[^\s@]+@[^\s@]+\.[^\s@]+$/.test(email)) return { ok: false, error: T('Invalid email address.') };
  // la stessa email vale anche come email di PRECISION (account.json): una sola email per tutto
  if (P.setAccount && typeof ACCOUNT !== 'undefined' && ACCOUNT.email !== email) P.setAccount(email, LANG.cur).then(r => { if (r && r.ok) ACCOUNT = { email, valid: true }; }).catch(() => {});
  if (isOwner(email)) { LIC = { email, licensed: true, owner: true, checked: new Date().toISOString() }; saveLic(); return { ok: true, msg: T('Welcome back, Feliciano: PRECISION is licensed to you.') }; }
  let j = null;
  try { const t = P.licensePost ? await P.licensePost({ action: 'status', email, version: 'PRECISION ' + (S.version || '') }) : null; j = t ? JSON.parse(t) : null; } catch (e) { j = null; }
  if (!j) return { ok: false, error: T('An internet connection is needed to check the donation (once).') };
  const ok = !!(j.ok && (j.donor || (Array.isArray(j.products) && j.products.includes('precision'))));
  LIC = { email, licensed: ok, label: ok ? String(j.label || '').replace(/[^A-Za-z0-9 ,-]/g, '').slice(0, 90) : '', owner: false, checked: new Date().toISOString() }; saveLic();
  return ok ? { ok: true, msg: T('♥ Thank you! The support window will not appear any more.') }
    : { ok: false, error: T('No donation found yet for this email: PayPal can take a few minutes. Donated with another email? Write to Feliciano.') };
}
function showAbout() {
  document.querySelector('.ovl.about')?.remove();
  const d = overlay('about'), c = el('div', 'acard');
  c.innerHTML = `<button class="ghost small x">✕</button><img class="nlogo" src="logo.svg" alt=""><h2>${T('About PRECISION')}</h2>
    <table><tr><th>${T('Version')}</th><td>${esc(S.version || '1.6.2')}${PLUGIN ? ' · ' + esc(($('pDev').textContent || '').replace('♪ ', '').split(' ')[0]) : ''}</td></tr>
    <tr><th>${T('License')}</th><td>${T('Free and open source software · GNU AGPL-3.0. You may use it for commercial releases, study it, modify it and share it under the same license.')}</td></tr>
    ${accountRow()}
    <tr><th>${T('Status')}</th><td class="lst">${licStatus()}${LIC && LIC.email ? ' — ' + esc(LIC.email) : ''}</td></tr></table>
    <div class="lrow"><input type="email" class="lem" placeholder="${T('Email of your donation')}" value="${esc((LIC && LIC.email) || '')}"><button class="chk">${T('Check')}</button><button class="don">♥ ${PRICE} €</button></div>
    <div class="lmsg"></div>
    <div class="links"><a data-u="${SITE_URL}">${T('Website')}</a> · <a data-u="https://felicianochiriaco.it/doc/${LANG.cur === 'it' ? 'FCP-PRECISION_Manuale.pdf' : 'FCP-PRECISION_Manual.pdf'}">${T('Manual (PDF)')}</a> · <a data-u="${SITE_URL}#source">${T('Download the source code')}</a></div>
    <p class="dim">© 2026 Feliciano Chiriaco — Feliciano Chiriaco Plugins · MID SIDE APS<br>${T('Third-party components: Steinberg VST3 SDK (MIT), Steinberg ASIO SDK on Windows (GPLv3), miniaudio (MIT-0), Eigen (MPL 2.0), YAMNet model by Google (Apache 2.0), HTDemucs voice separation model by Meta (MIT), Microsoft WebView2 SDK on Windows (BSD-3). ASIO is a trademark and software of Steinberg Media Technologies GmbH.')}</p>`;
  d.append(c);
  bindAccountRow(c);
  const close = () => d.remove();
  c.querySelector('.x').onclick = close;
  d.addEventListener('pointerdown', e => { if (e.target === d) close(); });
  c.querySelectorAll('a[data-u]').forEach(a => { a.onclick = () => P.openUrl(a.dataset.u); });
  c.querySelector('.don').onclick = () => P.openUrl(donateURL(PRICE));
  const chk = c.querySelector('.chk'), msg = c.querySelector('.lmsg');
  chk.onclick = async () => {
    chk.disabled = true; chk.textContent = T('Checking…');
    const r = await licCheck(c.querySelector('.lem').value);
    chk.disabled = false; chk.textContent = T('Check');
    msg.className = 'lmsg ' + (r.ok ? 'ok' : 'bad'); msg.textContent = r.ok ? r.msg : r.error;
    c.querySelector('.lst').textContent = licStatus() + (LIC && LIC.email ? ' — ' + LIC.email : '');
  };
  c.querySelector('.lem').addEventListener('keydown', e => { if (e.key === 'Enter') chk.onclick(); e.stopPropagation(); });
}
$('brand').onclick = showAbout;

// 13/12/2026: all'apertura PRECISION chiede da solo se l'email e' di un supporter (prima serviva "Controlla" in Informazioni).
// Scrive solo le risposte positive: senza rete resta tutto com'e'. Chi ha gia' la scritta la ricontrolla in sottofondo, al massimo una volta
// ogni 12 ore. Per gli altri si aspettano 4 secondi; se la risposta arriva dopo vale lo stesso e chiude la finestra di sostegno.
async function autoSupporter() {
  if (LIC && LIC.owner) return;
  const known = !!(LIC && LIC.licensed && LIC.label);
  if (known && Math.abs(Date.now() - Date.parse(LIC.checked || 0)) < 12 * 3600e3) return;
  const email = String((LIC && LIC.licensed && LIC.email) || ACCOUNT.email || '').trim().toLowerCase(); if (!email || !P.licensePost) return;
  const ask = (async () => {
    try {
      const t = await P.licensePost({ action: 'status', email, version: 'PRECISION ' + (S.version || '') }), j = t ? JSON.parse(t) : null;
      if (!j || !(j.ok && (j.donor || (Array.isArray(j.products) && j.products.includes('precision'))))) return;
      const label = String(j.label || '').replace(/[^A-Za-z0-9 ,-]/g, '').slice(0, 90);
      LIC = { email, licensed: true, label: label || (LIC && LIC.email === email && LIC.label) || '', owner: false, checked: new Date().toISOString() }; saveLic();
      const nag = document.querySelector('.ovl.nag'); if (nag && nag.__close) nag.__close();
    } catch (e) {}
  })();
  if (!known) await Promise.race([ask, new Promise(r => setTimeout(r, 4000))]);
}
// ---------- dopo l'avvio: prima il sostegno (se dovuto), poi la guida la prima volta
async function afterStart() {
  await ensureAccount();  // email obbligatoria (email.js): prima di tutto il resto
  await autoSupporter();
  let nagDue = !(LIC && LIC.licensed);
  if (nagDue && P.nagState) { try { nagDue = !(await P.nagState()); } catch (e) {} }
  if (nagDue && !window.__noNag) await showNag();
  if (!PREFS.guideDone) setTimeout(showGuide, 300);
}

// ---------- uscita audio dell'app (04/12/2026): driver e dispositivo, salvati e ripristinati all'avvio
// Il servizio risponde a {cmd:'devices', driver} con l'elenco e a {cmd:'setDevice', driver, id} con l'evento 'audio'.
// id vuoto = uscita predefinita del sistema. Nel plug-in l'uscita è quella della DAW: niente menu.
let AO = null;  // finestra aperta: { d, drv, dev, msg, list }
function showAudioOut() {
  if (PLUGIN) return;
  document.querySelector('.ovl.audioout')?.remove();
  const d = overlay('about audioout'), c = el('div', 'acard aocard');
  c.innerHTML = `<button class="ghost small x">✕</button><h2 style="margin-left:0">${T('Audio output')}</h2>
    <table><tr class="aodrv"><th>${T('Driver')}</th><td><select class="drv"></select></td></tr>
    <tr><th>${T('Device')}</th><td><select class="dev"><option value="">${T('Loading…')}</option></select> <button class="ghost small rf" title="${T('Search the devices again')}">↻</button></td></tr></table>
    <p class="dim aomsg"></p>`;
  d.append(c);
  AO = { d, drv: c.querySelector('.drv'), dev: c.querySelector('.dev'), msg: c.querySelector('.aomsg'), list: null };
  const close = () => { d.remove(); AO = null; };
  c.querySelector('.x').onclick = close;
  d.addEventListener('pointerdown', e => { if (e.target === d) close(); });
  c.querySelector('.rf').onclick = () => P.send({ cmd: 'devices', driver: AO.drv.value || '' });
  AO.drv.onchange = () => { chooseAudioOut(AO.drv.value, ''); P.send({ cmd: 'devices', driver: AO.drv.value }); };
  AO.dev.onchange = () => chooseAudioOut(AO.drv.value || '', AO.dev.value);
  P.send({ cmd: 'devices', driver: (S.audioOut && S.audioOut.driver) || '' });
}
function chooseAudioOut(driver, id) {
  S.audioOut = { driver: driver || '', id: id || '' };
  saveSettings();
  if (AO) AO.msg.textContent = T('Opening the output…');
  P.send({ cmd: 'setDevice', driver: S.audioOut.driver, id: S.audioOut.id });
}
function onAudioDevices(ev) {
  if (!AO) return;
  const sel = S.audioOut || { driver: '', id: '' };
  AO.drv.innerHTML = '';
  for (const x of ev.drivers || []) { const o = el('option'); o.value = x.id; o.textContent = x.name; AO.drv.append(o); }
  AO.drv.value = ev.driver || '';
  AO.d.querySelector('.aodrv').hidden = (ev.drivers || []).length < 2;  // sul Mac c'è solo Core Audio
  const def = (ev.devices || []).find(x => x.default);
  AO.dev.innerHTML = '';
  const o0 = el('option'); o0.value = ''; o0.textContent = T('System default') + (def ? ' (' + def.name + ')' : ''); AO.dev.append(o0);
  for (const x of ev.devices || []) { const o = el('option'); o.value = x.id; o.textContent = x.name; AO.dev.append(o); }
  const same = (sel.driver || '') === (ev.driver || '') || !sel.driver;
  AO.dev.value = same && [...AO.dev.options].some(o => o.value === sel.id) ? sel.id : '';
  if (!(ev.devices || []).length) AO.msg.textContent = T('No output found with this driver.');
  else showAudioOutState();
}
let lastAudio = null;
function onAudioOut(ev) { lastAudio = ev; showAudioOutState(); }
function showAudioOutState() {
  if (!AO || !lastAudio) return;
  const a = lastAudio;
  AO.msg.textContent = a.ok ? T('Playing on: ') + a.device + (a.sampleRate ? ' · ' + Math.round(a.sampleRate) + ' Hz' : '') + (a.fallback ? ' — ' + T('the chosen output is not available, using the system default.') : '')
    : T('No audio output: analysis and export work, listening does not.');
}
// ---------- plug-in: pagine per i controller (04/12/2026, Feliciano: "i controlli di ogni modulo visibili su Ableton Push").
// Il plug-in espone "Controller page" e 8 manopole che seguono il modulo scelto (PluginCore.h). Qui si sceglie la pagina
// e "Map to controller" tocca i 9 parametri in ordine: in Ableton, con Configure attivo, finiscono sul Push.
let RC = null;
function showController() {
  document.querySelector('.ovl.controller')?.remove();
  const d = overlay('about controller'), c = el('div', 'acard aocard rccard');
  const pages = S.remotePages || [];
  c.innerHTML = `<button class="ghost small x">✕</button><h2 style="margin-left:0">${T('Controller')}</h2>
    <p class="dim">${T('On a hardware controller (Ableton Push, Logic, any MIDI controller) PRECISION shows one module at a time: a page selector and 8 knobs that follow it.')}</p>
    <table><tr><th>${T('Page')}</th><td><select class="pg"></select></td></tr></table>
    <ol class="rcsteps"><li>${T('Ableton Live: click the triangle in the title bar of the device, then Configure.')}</li>
    <li>${T('Press Map to controller: the page selector and the 8 knobs appear in the device (and on Push).')}</li>
    <li>${T('Press Configure again. To have it every time: right-click the device title › Save as Default Preset.')}</li></ol>
    <p><button class="primary mapb">${T('Map to controller')}</button> <span class="dim aomsg"></span></p>`;
  d.append(c);
  const sel = c.querySelector('.pg');
  pages.forEach((n, i) => { const o = el('option'); o.value = i; o.textContent = T(n); sel.append(o); });
  sel.value = S.remotePage || 0;
  sel.onchange = () => { S.remotePage = +sel.value; P.send({ cmd: 'remotePage', page: S.remotePage }); };
  c.querySelector('.mapb').onclick = () => { P.send({ cmd: 'remoteMap' }); c.querySelector('.aomsg').textContent = T('Done: the DAW has seen the 9 controls.'); };
  RC = { d, sel };
  const close = () => { d.remove(); RC = null; };
  c.querySelector('.x').onclick = close;
  d.addEventListener('pointerdown', e => { if (e.target === d) close(); });
}
function onRemotePage() { if (RC) RC.sel.value = S.remotePage || 0; }
$('pDev').onclick = () => PLUGIN ? showController() : showAudioOut();
if (PLUGIN) $('pDev').title = T('Controller: show the modules on Ableton Push and other controllers');
