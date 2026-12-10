// FCP PRECISION · prova: barra in percentuale del mastering automatico (machine learning compreso), 1.6 beta.
// Interfaccia vera (app/ui) con il servizio finto del manuale: eventi busy/progress come quelli di precisiond e del plugin.
// Uso (dalla cartella PRECISION): ../VIXER/FCP-VIXER-app/node_modules/electron/dist/Electron.app/Contents/MacOS/Electron tests/barra-avanzamento.js
const { app, BrowserWindow } = require('electron'); const fs = require('fs'), path = require('path'), os = require('os');
const R = path.join(__dirname, '..'), UI = path.join(R, 'app', 'ui'), D = path.join(R, 'docs', 'manuale'), OUT = path.join(R, 'build', 'barra');
const { PRONTA } = require('./gui-controlli');
const sleep = ms => new Promise(r => setTimeout(r, ms));
function table() {
  const src = fs.readFileSync(path.join(R, 'engine', 'src', 'Params.cpp'), 'utf8'), out = [];
  const re = /^\s*P\((\w+),\s*"((?:[^"\\]|\\.)*)",\s*"((?:[^"\\]|\\.)*)",\s*"([^"]*)",\s*([-\w.]+),\s*([-\w.]+),\s*([-\w.]+)\)/gm;
  let m; while ((m = re.exec(src))) { const n = v => v === 'kMaxChainOrder' ? 40320 * 9 - 1 : Number(v);
    out.push({ id: m[1], it: m[2], en: m[3], unit: m[4], min: n(m[5]), max: n(m[6]), default: n(m[7]) }); }
  return out;
}
app.on('window-all-closed', () => {});
app.whenReady().then(async () => {
  let fail = 0;
  try {
    const T = path.join(os.tmpdir(), 'precision-barra'); fs.rmSync(T, { recursive: true, force: true }); fs.mkdirSync(T); fs.mkdirSync(OUT, { recursive: true });
    for (const f of fs.readdirSync(UI)) if (/\.(js|html|css|svg)$/.test(f)) fs.copyFileSync(path.join(UI, f), path.join(T, f));
    fs.writeFileSync(path.join(T, 'table.js'), 'window.__TABLE=' + JSON.stringify(table()) + ';');
    fs.copyFileSync(path.join(D, 'mock.js'), path.join(T, 'mock.js'));
    fs.writeFileSync(path.join(T, 'index.html'), fs.readFileSync(path.join(T, 'index.html'), 'utf8').replace('<script src="lang.js">', '<script src="table.js"></script><script src="mock.js"></script><script src="lang.js">'));
    const cases = [[null, 'Mastering', 0], [0.12, 'Analys', 12], [0.5, 'Machine learning', 50], [0.86, 'voice', 86], [0.97, 'Final render', 97]];
    for (const lang of ['en', 'it']) for (const W of [1100, 1600]) {
      const w = new BrowserWindow({ show: false, useContentSize: true, width: W, height: 800, webPreferences: { backgroundThrottling: false } });
      await w.loadFile(path.join(T, 'index.html'), { query: { lang, mod: 'assist', theme: 'dark' } });  await w.webContents.executeJavaScript(PRONTA);
      await w.webContents.executeJavaScript(`window.__emit({ type: 'busy', what: 'auto', on: true })`);
      for (const [v, word, pct] of cases) {
        if (v != null) await w.webContents.executeJavaScript(`window.__emit({ type: 'progress', task: 'auto', value: ${v} })`);
        await sleep(400);
        const r = await w.webContents.executeJavaScript(`(() => { const b = document.getElementById('btnAuto'), p = document.getElementById('pBusy'), f = b.querySelector('.aprog');
          const bb = b.getBoundingClientRect(), fb = f.getBoundingClientRect(), pb = p.getBoundingClientRect();
          return { pill: p.textContent, pillHidden: p.hidden, btn: b.textContent.trim(), fill: bb.width ? (fb.left - bb.left) / bb.width : 0, pillCut: p.scrollWidth > p.clientWidth + 1, pillRight: pb.right, vw: innerWidth }; })()`);
        const en = lang === 'en';
        const okText = v == null ? !r.pillHidden : (r.pill.startsWith(pct + ' %') && (!en || r.pill.includes(word)) && r.btn.includes(pct + ' %'));
        const okFill = v == null ? r.fill < 0.02 || !r.btn : Math.abs(r.fill - v) < 0.03;
        const ok = okText && okFill && !r.pillCut && r.pillRight <= r.vw;
        if (!ok) fail++;
        console.log(ok ? 'OK  ' : 'NO  ', lang, W, v, JSON.stringify(r));
        fs.writeFileSync(path.join(OUT, `${lang}-${W}-${v == null ? 'start' : Math.round(v * 100)}.jpg`), (await w.webContents.capturePage()).toJPEG(80));
      }
      await w.webContents.executeJavaScript(`window.__emit({ type: 'busy', what: 'auto', on: false })`); await sleep(300);
      const end = await w.webContents.executeJavaScript(`({ hidden: document.getElementById('pBusy').hidden, running: document.getElementById('btnAuto').classList.contains('running'), pct: document.getElementById('autoPct').textContent })`);
      const ok = end.hidden && !end.running && end.pct === ''; if (!ok) fail++;
      console.log(ok ? 'OK  ' : 'NO  ', lang, W, 'fine', JSON.stringify(end));
      w.destroy();
    }
  } catch (e) { fail++; console.error('ERRORE', e); }
  console.log('RISULTATO', fail ? 'NO (' + fail + ')' : 'OK'); app.quit();
});
