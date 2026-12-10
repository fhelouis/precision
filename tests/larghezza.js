// FCP PRECISION · prova: l'interfaccia dell'app si riadatta alla finestra, niente taglio a destra né in basso (04/12/2026).
// Interfaccia vera (app/ui) con il servizio finto del manuale (docs/manuale/mock.js), finestre da 1100 a 1920 px,
// piu' ~1000 px e il plugin alla misura minima 860 x 560, con la catena piena (tutti i moduli facoltativi + istanze 2 e 3):
// nessun testo delle schede troncato con "…", nessun controllo della barra in alto o dei tasti di vista fuori dal contenitore,
// menu "+ Modulo" e "Preset" dentro la finestra con tutte le voci raggiungibili.
// Uso (dalla cartella PRECISION): ../VIXER/FCP-VIXER-app/node_modules/electron/dist/Electron.app/Contents/MacOS/Electron tests/larghezza.js
const { app, BrowserWindow } = require('electron'); const fs = require('fs'), path = require('path'), os = require('os');
const R = path.join(__dirname, '..'), UI = path.join(R, 'app', 'ui'), D = path.join(R, 'docs', 'manuale'), OUT = path.join(R, 'build', 'larghezza');
const { CATENA_PIENA, BARRE, PRONTA, MENU } = require('./gui-controlli');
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
    const T = path.join(os.tmpdir(), 'precision-larghezza'); fs.rmSync(T, { recursive: true, force: true }); fs.mkdirSync(T); fs.mkdirSync(OUT, { recursive: true });
    for (const f of fs.readdirSync(UI)) if (/\.(js|html|css|svg)$/.test(f)) fs.copyFileSync(path.join(UI, f), path.join(T, f));
    fs.writeFileSync(path.join(T, 'table.js'), 'window.__TABLE=' + JSON.stringify(table()) + ';');
    fs.copyFileSync(path.join(D, 'mock.js'), path.join(T, 'mock.js')); fs.writeFileSync(path.join(T, 'plugflag.js'), 'window.precision.plugin = true;');  // file e non script in linea: la CSP della pagina blocca gli script in linea
    const html = fs.readFileSync(path.join(T, 'index.html'), 'utf8');
    for (const [f, plug] of [['index.html', ''], ['plugin.html', '<script src="plugflag.js"></script>']])
      fs.writeFileSync(path.join(T, f), html.replace('<script src="lang.js">', '<script src="table.js"></script><script src="mock.js"></script>' + plug + '<script src="lang.js">'));
    // [larghezza, altezza, plugin, catena piena]
    const SIZES = [[1100, 700], [1200, 760], [1360, 900], [1600, 1000], [1920, 1080], [1000, 680, 0, 1], [1100, 700, 0, 1], [1600, 1000, 0, 1], [860, 560, 1, 1], [1000, 680, 1, 1], [860, 560, 1, 0], [1000, 680, 1, 0]];
    for (const lang of ['en', 'it']) for (const [W, H, plug, full] of SIZES) {
      const w = new BrowserWindow({ show: false, useContentSize: true, width: W, height: H, webPreferences: { backgroundThrottling: false } });
      await w.loadFile(path.join(T, plug ? 'plugin.html' : 'index.html'), { query: { lang, mod: 'assist', theme: 'dark' } });  await w.webContents.executeJavaScript(PRONTA);
      if (full) await w.webContents.executeJavaScript(CATENA_PIENA);
      const r = await w.webContents.executeJavaScript(`(() => { const vw = document.documentElement.clientWidth, vh = document.documentElement.clientHeight, out = [];
        for (const e of document.querySelectorAll('body *')) { const b = e.getBoundingClientRect(); if (!b.width || !b.height || e.closest('[hidden]')) continue;
          const cs = getComputedStyle(e); if (cs.visibility === 'hidden' || cs.position === 'fixed') continue;
          let p = e.parentElement, clipped = false; while (p && p !== document.body) { const s = getComputedStyle(p); if (/(auto|scroll|hidden)/.test(s.overflowX + s.overflowY)) { clipped = true; break; } p = p.parentElement; }
          if (!clipped && (b.right > vw + 1 || b.bottom > vh + 1)) out.push((e.id ? '#' + e.id : e.tagName.toLowerCase() + '.' + [...e.classList].join('.')) + ' r' + Math.round(b.right) + ' b' + Math.round(b.bottom)); }
        return { vw, vh, sw: document.documentElement.scrollWidth, sh: document.documentElement.scrollHeight, out: out.slice(0, 10) }; })()`);
      const g = await w.webContents.executeJavaScript(BARRE); r.tiles = g.tiles; r.barre = g.bad.slice(0, 15);
      const mn = await w.webContents.executeJavaScript(MENU); r.menu = mn.bad; r.voci = mn.voci;
      const ok = r.out.length === 0 && r.sw <= r.vw && r.sh <= r.vh && g.bad.length === 0 && mn.bad.length === 0; if (!ok) fail++;
      const tag = (plug ? 'plugin ' : '') + (full ? 'catena piena ' : '');
      console.log(ok ? 'OK  ' : 'NO  ', lang, W + 'x' + H, tag, JSON.stringify(r));
      fs.writeFileSync(path.join(OUT, `${lang}-${W}${plug ? '-plugin' : ''}${full ? '-piena' : ''}.jpg`), (await w.webContents.capturePage()).toJPEG(80)); w.destroy();
    }
  } catch (e) { fail++; console.error('ERRORE', e); }
  console.log('RISULTATO', fail ? 'NO (' + fail + ')' : 'OK'); app.quit();
});
