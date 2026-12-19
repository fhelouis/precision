// FCP PRECISION Suite · prova dell'interfaccia di ogni edizione (docs/beta/SUITE.md).
// Interfaccia vera (app/ui) con il servizio finto del manuale (docs/manuale/mock.js) e, sopra, l'edizione: "hello" con
// l'oggetto edition (da build/suite-info json) e "meters" con i dati suite (integrato, LRA, true peak per canale, onda).
// Per ogni edizione, EN e IT, a 860x560 e 1180x760, in stereo e in 5.1:
//   - niente taglio a destra (nessun controllo oltre la finestra, nessuna barra orizzontale); in verticale si puo' scorrere
//   - intestazione con "PRECISION" + nome dell'edizione; niente catena, assistente, file, export, uscita audio
//   - moduli: il pannello del solo modulo, viste dal vivo (spettro, sonogramma, stereo), interruttore raggiungibile
//   - Meter e viste: la loro pagina a tutta altezza, con dati dal vivo (storia del loudness, spettrogramma, onda)
// Uso (dalla cartella PRECISION, dopo make build/suite-info):
//   ../VIXER/FCP-VIXER-app/node_modules/electron/dist/Electron.app/Contents/MacOS/Electron tests/suite-ui.js
const { app, BrowserWindow } = require('electron'); const fs = require('fs'), path = require('path'), os = require('os'), cp = require('child_process');
const R = path.join(__dirname, '..'), UI = path.join(R, 'app', 'ui'), D = path.join(R, 'docs', 'manuale'), OUT = path.join(R, 'build', 'suite-ui');
const sleep = ms => new Promise(r => setTimeout(r, ms));
function table() {
  const src = fs.readFileSync(path.join(R, 'engine', 'src', 'Params.cpp'), 'utf8'), out = [];
  const re = /^\s*P\((\w+),\s*"((?:[^"\\]|\\.)*)",\s*"((?:[^"\\]|\\.)*)",\s*"([^"]*)",\s*([-\w.]+),\s*([-\w.]+),\s*([-\w.]+)\)/gm;
  let m; while ((m = re.exec(src))) { const n = v => v === 'kMaxChainOrder' ? 40320 * 9 - 1 : Number(v);
    out.push({ id: m[1], it: m[2], en: m[3], unit: m[4], min: n(m[5]), max: n(m[6]), default: n(m[7]) }); }
  return out;
}
// l'edizione sopra il servizio finto: hello con edition, meters con suite, scope con i canali del bus
const EDFLAG = `(() => {
  const ED = window.__EDITION, P = window.precision, on = P.onEvent, q = new URLSearchParams(location.search), n = Number(q.get('ch') || 2);
  const labels = n === 6 ? ['L', 'R', 'C', 'LFE', 'Ls', 'Rs'] : ['L', 'R'];
  let t = 0;
  P.onEvent = f => on(ev => {
    if (ev.type === 'hello') {
      ev.edition = Object.assign({ version: '1.6.2', latency: 0 }, ED);
      if (ED.onParam) ev.params[ED.onParam] = 1;
      if (n === 6) { ev.busLayout = '5.1'; ev.busOrder = labels.join(' '); }
    }
    if (ev.type === 'meters') {
      t += 0.033;
      const su = { integrated: -14.2 + 0.2 * Math.sin(t), lra: 5.4, plr: 12.1, seconds: t, mMax: -8.1, sMax: -10.3, latency: 0, bypass: false,
        chTp: labels.map((_, c) => -1.5 - c * 0.7 + Math.sin(t * 3 + c)) };
      if (ED.ui === 'waveform') su.wave = { n: 1584, ch: labels.map((_, c) => { const a = []; for (let k = 0; k < 16; k++) { const v = 0.6 * Math.abs(Math.sin(t * 7 + k * 0.4 + c)); a.push(-v, v * 0.95); } return a; }) };
      ev.suite = su;
    }
    if (ev.type === 'scope' && n === 6) {
      const cs = c => Array.from({ length: 96 }, (_, i) => { const f = 20 * Math.pow(1000, (i + .5) / 96); return (labels[c] === 'LFE' && f > 120 ? -90 : -20 - 8 * Math.log2(f / 60) * (f > 60)) - c - 3 * Math.random(); });
      ev.chPre = labels.map((_, c) => cs(c)); ev.chPost = labels.map((_, c) => cs(c));
      ev.chPeak = labels.map((l, c) => (l === 'LFE' ? -14 : -3 - c * 0.8)); ev.chRms = ev.chPeak.map(v => v - 9);
    }
    f(ev);
  });
})();`;

// controlli nella pagina
const CHECK = `(async () => {
  const bad = [], vw = document.documentElement.clientWidth, vh = document.documentElement.clientHeight, ed = window.__EDITION;
  const R = e => e.getBoundingClientRect(), vis = e => { const b = R(e); return b.width > 0 && b.height > 0 && !e.closest('[hidden]') && getComputedStyle(e).display !== 'none' && getComputedStyle(e).visibility !== 'hidden'; };
  const nm = e => e.id ? '#' + e.id : e.tagName.toLowerCase() + '.' + [...e.classList].join('.');
  // niente oltre il bordo destro (fuori dai contenitori che scorrono)
  for (const e of document.querySelectorAll('body *')) { if (!vis(e)) continue; const cs = getComputedStyle(e); if (cs.position === 'fixed') continue;
    let p = e.parentElement, clipped = false; while (p && p !== document.body) { const s = getComputedStyle(p); if (/(auto|scroll|hidden)/.test(s.overflowX)) { clipped = true; break; } p = p.parentElement; }
    if (!clipped && R(e).right > vw + 1) bad.push('oltre il bordo destro: ' + nm(e) + ' r' + Math.round(R(e).right)); }
  if (document.documentElement.scrollWidth > vw + 1) bad.push('barra orizzontale: ' + document.documentElement.scrollWidth + ' > ' + vw);
  // controlli dell'intestazione e della barra delle viste dentro i loro contenitori e nella finestra
  const hd = document.querySelector('header'), db = document.querySelector('.dbar');
  for (const [c, sel] of [[hd, 'button, select, input, .pill, .edname'], [db, 'button, input, select, label']])
    for (const e of c.querySelectorAll(sel)) if (vis(e)) { const b = R(e), p = R(c); if (b.right > p.right + 1 || b.left < p.left - 1 || b.right > vw + 1) bad.push('fuori dalla barra: ' + nm(e)); }
  const name = document.querySelector('.edname'); const want = ed.name.replace(/^PRECISION\\s+/, '');
  if (!name || !vis(name) || name.textContent !== want) bad.push('nome dell\\'edizione mancante (' + (name && name.textContent) + ')');
  if (name && name.scrollWidth > name.clientWidth + 1) bad.push('nome dell\\'edizione tagliato');
  for (const id of ['chain', 'btnLearn', 'btnOpen', 'btnExport', 'pDev', 'anTable', 'expTitle', 'btnAuto']) { const e = document.getElementById(id); if (e && vis(e)) bad.push('visibile ma non c\\'entra: #' + id); }
  if (document.title !== ed.name) bad.push('titolo ' + document.title);
  // 09/12/2026: nessun tasto e nessuna scritta tagliati (Saturator a 860 "TRANSFO", Stereo Scope 5.1 "mono compatib...")
  for (const e of document.querySelectorAll('button, small, b, span, label')) if (vis(e) && !e.children.length && e.textContent.trim() && e.scrollWidth > e.clientWidth + 1
    && /(hidden|clip)/.test(getComputedStyle(e).overflowX + getComputedStyle(e).textOverflow)) bad.push('scritta tagliata: ' + e.textContent.trim().slice(0, 30));
  for (const e of document.querySelectorAll('.pmod button')) if (vis(e) && e.textContent.trim() && e.scrollWidth > e.clientWidth + 1) bad.push('tasto tagliato: ' + e.textContent.trim());
  const st = window.__edition();
  const dc = document.getElementById('display'), dh = dc ? R(dc).height : 0;
  if (ed.kind === 'module') {
    const pm = [...document.querySelectorAll('.pmod')].filter(x => !x.hidden);
    if (pm.length !== 1 || pm[0].dataset.pmod !== ed.ui) bad.push('pannello ' + pm.map(x => x.dataset.pmod).join(',') + ' invece di ' + ed.ui);
    const views = [...document.querySelectorAll('#views button')].filter(vis).map(b => b.dataset.view);
    if (views.join(',') !== 'sonogram,spectrum,stereo') bad.push('viste ' + views.join(','));
    if (dh < 100) bad.push('display alto ' + Math.round(dh));
    const panel = document.getElementById('panel'); if (!vis(panel) || R(panel).bottom > vh + 1) bad.push('pannello fuori dalla finestra (b' + Math.round(R(panel).bottom) + ')');
    // interruttore: LED sul pannello o In nell'intestazione (se il modulo ne ha uno)
    if (ed.onParam) { const led = pm[0] && pm[0].querySelector('.hw-power'), hp = document.getElementById('edPower');
      if (!(led && vis(led)) && !(hp && vis(hp))) bad.push('interruttore del modulo mancante');
      // spegnere: l'interfaccia manda il parametro (il nucleo lo trasforma in bypass)
      const before = S.params[ed.onParam]; (led && vis(led) ? led : hp).click(); await new Promise(r => setTimeout(r, 80));
      if (S.params[ed.onParam] === before) bad.push('interruttore senza effetto'); (led && vis(led) ? led : hp).click(); await new Promise(r => setTimeout(r, 150));
      if (S.params[ed.onParam] !== before) bad.push('interruttore non torna acceso');
      if (led && vis(led) && led.getAttribute('aria-pressed') !== 'true') bad.push('IN spento a modulo acceso (' + S.params[ed.onParam] + ')'); }
    // ogni manopola del pannello e' un parametro esposto all'host
    const ids = new Set(ed.params); for (const k of pm[0] ? pm[0].querySelectorAll('[data-param]') : []) { for (const id of (k.dataset.param || '').split(/\\s+/)) if (id && !ids.has(id) && id !== ed.onParam) bad.push('comando non esposto: ' + id); }
  } else {
    if (dh < 200) bad.push('display alto ' + Math.round(dh));
    const want = { spectrum: 'spectrum', spectrogram: 'edSpectrogram', sonogram: 'sonogram', waveform: 'edWave', loudness: 'edLoud', stereo: 'stereo', meter: 'edMeter' }[ed.ui];
    if (st.view !== want) bad.push('vista ' + st.view + ' invece di ' + want);
    if (vis(document.getElementById('panel'))) bad.push('pannello visibile');
    if (!st.loud) bad.push('nessun dato dal vivo');
    if (ed.ui === 'spectrogram' && !st.sg) bad.push('spettrogramma vuoto');
    if (ed.ui === 'waveform' && !(st.wave.length && st.wave[0] > 0)) bad.push('onda vuota');
    if (ed.ui === 'meter' && !(st.tpMax.length >= 2)) bad.push('true peak per canale mancante');
    const rs = document.getElementById('edReset'); if (!rs || !vis(rs)) bad.push('Azzera mancante');
  }
  if (document.getElementById('mI').textContent === '–' && ed.kind !== 'viewer') bad.push('integrato non mostrato');
  return { bad, view: st.view, mod: st.mod, display: Math.round(dh), reset: (document.getElementById('edReset') || {}).textContent || '' };
})()`;

app.on('window-all-closed', () => {});
app.whenReady().then(async () => {
  let fail = 0, n = 0;
  try {
    const eds = JSON.parse(cp.execFileSync(path.join(R, 'build', 'suite-info'), ['json']).toString());
    const T = path.join(os.tmpdir(), 'precision-suite-ui'); fs.rmSync(T, { recursive: true, force: true }); fs.mkdirSync(T); fs.mkdirSync(OUT, { recursive: true });
    for (const f of fs.readdirSync(UI)) if (/\.(js|html|css|svg)$/.test(f)) fs.copyFileSync(path.join(UI, f), path.join(T, f));
    fs.writeFileSync(path.join(T, 'table.js'), 'window.__TABLE=' + JSON.stringify(table()) + ';');
    fs.copyFileSync(path.join(D, 'mock.js'), path.join(T, 'mock.js'));
    fs.writeFileSync(path.join(T, 'edflag.js'), 'window.precision.plugin = true;\n' + EDFLAG);
    const html = fs.readFileSync(path.join(T, 'index.html'), 'utf8');
    for (const e of eds) {  // file e non script in linea: la CSP della pagina blocca gli script in linea
      fs.writeFileSync(path.join(T, 'ed-' + e.key + '.js'), 'window.__EDITION=' + JSON.stringify(e) + ';');
      fs.writeFileSync(path.join(T, 'ed-' + e.key + '.html'), html.replace('<script src="lang.js">', `<script src="table.js"></script><script src="ed-${e.key}.js"></script><script src="mock.js"></script><script src="edflag.js"></script><script src="lang.js">`));
    }
    const only = process.env.SUITE_KEYS ? process.env.SUITE_KEYS.split(',') : null;
    for (const e of eds) {
      if (only && !only.includes(e.key)) continue;
      for (const lang of ['en', 'it']) for (const [W, H] of [[860, 560], [1180, 760]]) for (const ch of [2, 6]) {
        if (ch === 6 && (W !== 860 || lang !== 'en')) continue;  // 5.1: una misura basta (corsie e misuratori per canale)
        const w = new BrowserWindow({ show: false, useContentSize: true, width: W, height: H, webPreferences: { backgroundThrottling: false } });
        await w.loadFile(path.join(T, 'ed-' + e.key + '.html'), { query: { lang, theme: 'dark', mod: 'assist', ch: String(ch) } });
        await w.webContents.executeJavaScript(`(async () => { for (let i = 0; i < 150; i++) { if (window.__edition && window.__edition().info && document.documentElement.classList.contains('edition')) break; await new Promise(r => setTimeout(r, 100)); } await new Promise(r => setTimeout(r, 1500)); })()`);
        const r = await w.webContents.executeJavaScript(CHECK);
        if (lang === 'it' && e.kind !== 'module' && r.reset !== 'Azzera') r.bad.push('Azzera non tradotto: ' + r.reset);
        n++; const ok = !r.bad.length; if (!ok) fail++;
        console.log(ok ? 'OK  ' : 'NO  ', e.key.padEnd(12), lang, W + 'x' + H, ch + 'ch', JSON.stringify(r));
        fs.writeFileSync(path.join(OUT, `${e.key}-${lang}-${W}${ch === 6 ? '-51' : ''}.jpg`), (await w.webContents.capturePage()).toJPEG(80)); w.destroy();
      }
    }
  } catch (err) { fail++; console.error('ERRORE', err); }
  console.log('RISULTATO', fail ? 'NO (' + fail + ' su ' + n + ')' : 'OK (' + n + ' prove)'); app.quit();
});
