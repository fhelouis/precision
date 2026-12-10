// FCP PRECISION 1.6 · prova: vista per canale (app/ui/channels.js) con il servizio finto del manuale (docs/manuale/mock.js).
// Mono = una forma d'onda, stereo = corsie L e R (predefinite in ogni vista, anche nel plug-in), 5.1 e 7.1.4 = una corsia per canale con l'etichetta (ordine di VIXER),
// anche in spettrogramma, sonogramma e analizzatore (piccoli multipli). Controlla: numero di corsie ed etichette, formato
// nella barra in basso, corsie alte almeno 18 px (se non stanno, il display scorre), niente taglio a destra o in basso
// (IT ed EN, 1100 x 700 e 1920 x 1080), selettore dei canali, trim per canale (mcTrim1..6 + LFE).
// Uso (dalla cartella PRECISION): ../VIXER/FCP-VIXER-app/node_modules/electron/dist/Electron.app/Contents/MacOS/Electron tests/canali-vista.js
// La funzione CHECK gira anche da sola in una pagina con mock.js (window.__runChk(['en','it'])): cosi' e' stata eseguita
// quando Electron non partiva nella sandbox.
const { app, BrowserWindow } = require('electron'); const fs = require('fs'), path = require('path'), os = require('os');
const R = path.join(__dirname, '..'), UI = path.join(R, 'app', 'ui'), D = path.join(R, 'docs', 'manuale'), OUT = path.join(R, 'build', 'canali');
const sleep = ms => new Promise(r => setTimeout(r, ms));
const CHECK = `window.__runChk = async (langs, layouts) => {
const ORDER = { mono: ['C'], stereo: ['L', 'R'], '5.1': ['L', 'R', 'C', 'LFE', 'Ls', 'Rs'], '7.1.4': ['L', 'R', 'C', 'LFE', 'Ls', 'Rs', 'Lrs', 'Rrs', 'Ltf', 'Rtf', 'Ltr', 'Rtr'] };
const sleep = ms => new Promise(r => setTimeout(r, ms)); const res = []; let pass = 0, fail = 0;
const check = (ok, what) => { ok ? pass++ : fail++; if (!ok) res.push('NO ' + what); };
S.playing = true;
for (const lang of langs) { LANG.cur = lang; relang();
for (const layout of layouts || ['mono', 'stereo', '5.1', '7.1.4']) {
  fakeTrack(layout); await sleep(300); const want = ORDER[layout];
  // la finestra nascosta puo' rallentare i timer del finto motore: si aspetta il primo evento "scope" del brano nuovo
  for (let k = 0; k < 60 && want.length >= 2 && !CH.liveOut; k++) await sleep(50);
  for (const v of ['waveform', 'spectrogram', 'sonogram', 'spectrum']) {
    V.view = v; refreshUI(); await sleep(150); drawDisplay(); drawDisplay();
    const d = CH.lastDraw, box = document.getElementById('chSelBox'), selShown = !!box && !box.hidden, tag = lang + ' ' + layout + ' ' + v;
    check(JSON.stringify(CH.labels) === JSON.stringify(want), tag + ' labels ' + CH.labels.join(' '));
    if (layout === 'mono') check(d.lanes === null && !selShown, tag + ' mono');
    else { if (layout === 'stereo') check(selShown && CH.sel === 'all', tag + ' stereo: corsie L e R predefinite (non il mix)');
      check(JSON.stringify(d.lanes) === JSON.stringify(want), tag + ' lanes ' + JSON.stringify(d.lanes)); if (d.h) check(d.fits && Math.min(...d.h) >= 18, tag + ' h ' + Math.min(...d.h)); }
    const de = document.documentElement; check(de.scrollWidth <= de.clientWidth && de.scrollHeight <= de.clientHeight, tag + ' overflow ' + de.scrollWidth + '/' + de.clientWidth + ' ' + de.scrollHeight + '/' + de.clientHeight);
    if (layout !== 'mono' && v === 'waveform') check(document.getElementById('chFmt').textContent === layout + ' · ' + want.join(' '), tag + ' fmt');
    const st = document.querySelector('.dstatus'), sr = st.getBoundingClientRect();
    for (const e of st.children) { const r = e.getBoundingClientRect(); if (r.width && (r.right > sr.right + 1 || r.bottom > sr.bottom + 1)) check(false, tag + ' status child out ' + (e.id || e.className)); }
    const fm = document.getElementById('chFmt'); if (fm.textContent) check(fm.scrollWidth <= fm.clientWidth + 1, tag + ' fmt cut');
    if (selShown) { const se = document.getElementById('chSel'), cs = getComputedStyle(se), room = se.clientHeight - parseFloat(cs.paddingTop) - parseFloat(cs.paddingBottom); check(room >= parseFloat(cs.fontSize), tag + ' selettore: scritta tagliata (' + room + ' px per ' + cs.fontSize + ')'); }
    res.push(tag + ': lanes=' + (d.lanes ? d.lanes.length : 'mix') + ' hmin=' + (d.h ? Math.min(...d.h) : '-') + ' scroll=' + !!d.scroll);
  }
  { // misuratori LEVELS: L e R in mono/stereo, una barra per canale con l'etichetta in multicanale, tutte dentro la colonna
    const nWant = want.length > 2 ? want.length : 2; for (let k = 0; k < 60 && document.querySelectorAll('.levels .lch').length !== nWant; k++) await sleep(50);
    const lv = document.querySelector('.levels'), chs = [...lv.querySelectorAll('.lch')], ab = lv.getBoundingClientRect();
    const lab = chs.map(e => e.querySelector('span').textContent), wantL = want.length > 2 ? want : ['L', 'R'];
    check(JSON.stringify(lab) === JSON.stringify(wantL), lang + ' ' + layout + ' LEVELS ' + lab.join(' '));
    for (const e of chs) { const r = e.getBoundingClientRect(), sp = e.querySelector('span');
      if (r.right > ab.right + 1 || r.width < 6 || sp.scrollWidth > r.width + 2) check(false, lang + ' ' + layout + ' LEVELS barra ' + sp.textContent + ' w' + Math.round(r.width)); }
    const nb = lv.querySelector('.lnums').getBoundingClientRect(); check(nb.right <= ab.right + 1 && nb.width > 0, lang + ' ' + layout + ' LEVELS numeri fuori');
    res.push(lang + ' ' + layout + ' LEVELS: ' + lab.join(' ') + ' (' + Math.round(chs[0].getBoundingClientRect().width) + ' px)');
  }
  if (layout === '5.1') {
    const s = document.getElementById('chSel'); V.view = 'spectrogram'; s.value = '3'; s.onchange(); drawDisplay(); const one = CH.lastDraw;
    s.value = 'mix'; s.onchange(); drawDisplay(); const mix = CH.lastDraw; s.value = 'all'; s.onchange(); drawDisplay();
    check(JSON.stringify(one.lanes) === '["LFE"]' && mix.lanes === null, lang + ' selector');
    document.getElementById('chTrimBtn').click(); await sleep(100);
    const p = document.getElementById('chTrim'), b = p.getBoundingClientRect(), dd = document.querySelector('.display').getBoundingClientRect();
    const rows = [...p.querySelectorAll('.chtrim-l')].map(e => e.textContent).join(' '), ids = [...p.querySelectorAll('input[type=range]')].map(e => e.dataset.p).join(',');
    check(!p.hidden && rows === want.join(' ') && ids === 'mcTrim1,mcTrim2,mcTrim3,mcTrim4,mcTrim5,mcTrim6' && !!document.getElementById('chLfe') && b.left >= dd.left - 1 && b.right <= dd.right + 1 && b.top >= dd.top - 1 && b.bottom <= dd.bottom + 1, lang + ' trims ' + rows + ' ' + ids);
    const r = p.querySelector('input[type=range]'); r.value = 2.5; r.oninput(); check(S.params.mcTrim1 === 2.5, lang + ' trim sets param');
    r.value = 0; r.oninput(); p.hidden = true;
  }
}}
return { pass, fail, res };
};`;
function table() {
  const src = fs.readFileSync(path.join(R, 'engine', 'src', 'Params.cpp'), 'utf8'), out = [];
  const re = /^\s*P\((\w+),\s*"((?:[^"\\]|\\.)*)",\s*"((?:[^"\\]|\\.)*)",\s*"([^"]*)",\s*([-\w.]+),\s*([-\w.]+),\s*([-\w.]+)\)/gm;
  let m; while ((m = re.exec(src))) { const n = v => v === 'kMaxChainOrder' ? 40320 * 9 - 1 : Number(v);
    out.push({ id: m[1], it: m[2], en: m[3], unit: m[4], min: n(m[5]), max: n(m[6]), default: n(m[7]) }); }
  return out;
}
app.on('window-all-closed', () => {});
app.whenReady().then(async () => {
  let pass = 0, fail = 0;
  try {
    const T = path.join(os.tmpdir(), 'precision-canali'); fs.rmSync(T, { recursive: true, force: true }); fs.mkdirSync(T); fs.mkdirSync(OUT, { recursive: true });
    for (const f of fs.readdirSync(UI)) if (/\.(js|html|css|svg)$/.test(f)) fs.copyFileSync(path.join(UI, f), path.join(T, f));
    fs.writeFileSync(path.join(T, 'table.js'), 'window.__TABLE=' + JSON.stringify(table()) + ';');
    fs.copyFileSync(path.join(D, 'mock.js'), path.join(T, 'mock.js'));
    const html = fs.readFileSync(path.join(T, 'index.html'), 'utf8');
    fs.writeFileSync(path.join(T, 'plugflag.js'), 'window.precision.plugin = true;');  // file: la CSP blocca gli script in linea
    for (const [f, plug] of [['index.html', ''], ['plugin.html', '<script src="plugflag.js"></script>']])
      fs.writeFileSync(path.join(T, f), html.replace('<script src="lang.js">', '<script src="table.js"></script><script src="mock.js"></script>' + plug + '<script src="lang.js">'));
    // app a tre misure, poi il plug-in (08/12/2026: nel plug-in sonogramma e analizzatore erano solo il mix)
    for (const [W, H, plug] of [[1100, 700], [1360, 900], [1920, 1080], [860, 560, 1], [1180, 760, 1]]) {
      const w = new BrowserWindow({ show: false, useContentSize: true, width: W, height: H, webPreferences: { backgroundThrottling: false } });
      const errs = new Set(); w.webContents.on('console-message', (e, lvl, msg, line, src) => { if (lvl >= 3) errs.add(msg + ' @' + path.basename(src || '') + ':' + line); });
      await w.loadFile(path.join(T, plug ? 'plugin.html' : 'index.html'), { query: { lang: 'en', mod: 'assist', theme: 'dark', layout: 'stereo', view: 'waveform' } }); await sleep(1500);
      const r = await w.webContents.executeJavaScript(CHECK + `; window.__runChk(['en', 'it'])`);
      pass += r.pass; fail += r.fail;
      for (const e of errs) { fail++; console.log(W + 'x' + H + (plug ? ' plugin' : ''), 'NO errore nella pagina:', e); }
      for (const l of r.res) console.log(W + 'x' + H + (plug ? ' plugin' : ''), l);
      for (const [layout, view] of [['7.1.4', 'spectrogram'], ['7.1.4', 'waveform'], ['5.1', 'waveform'], ['stereo', 'sonogram'], ['5.1', 'sonogram']]) {
        await w.webContents.executeJavaScript(`LANG.cur = 'en'; relang(); fakeTrack('${layout}'); V.view = '${view}'; refreshUI(); drawDisplay(); 1`); await sleep(300);
        fs.writeFileSync(path.join(OUT, `${layout.replace(/\./g, '')}-${view}-${W}${plug ? '-plugin' : ''}.png`), (await w.webContents.capturePage()).toPNG());
      }
      w.destroy();
    }
  } catch (e) { fail++; console.error('ERRORE', e); }
  console.log(`RISULTATO ${pass} OK, ${fail} NO`); app.quit();
});
