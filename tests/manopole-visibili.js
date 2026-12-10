// FCP PRECISION · prova: in ogni modulo (e in ogni banda dell'Equalizer) nessuna manopola o controllo resta nascosto
// dal pannello (04/12/2026, Feliciano: "sotto stanno due manopole nascoste", Equalizer › High-mid).
// Dal 08/12/2026: catena piena (moduli facoltativi + istanze 2 e 3, ognuna col suo pannello), ~1000 px e plugin 860 x 560
// (misura con "p": 860x560p), schede e barre controllate con tests/gui-controlli.js, serigrafie non sovrapposte.
// REPEAT=n ripete ogni misura n volte (il caso "eq 800x301>800x292" compariva a intermittenza).
// Uso (dalla cartella PRECISION): ../VIXER/FCP-VIXER-app/node_modules/electron/dist/Electron.app/Contents/MacOS/Electron tests/manopole-visibili.js
const { app, BrowserWindow } = require('electron'); const fs = require('fs'), path = require('path'), os = require('os');
const R = path.join(__dirname, '..'), UI = path.join(R, 'app', 'ui'), D = path.join(R, 'docs', 'manuale'), OUT = path.join(R, 'build', 'manopole');
const { CATENA_PIENA, BARRE, SCRITTE, PRONTA } = require('./gui-controlli');
const sleep = ms => new Promise(r => setTimeout(r, ms));
function table() {
  const src = fs.readFileSync(path.join(R, 'engine', 'src', 'Params.cpp'), 'utf8'), out = [];
  const re = /^\s*P\((\w+),\s*"((?:[^"\\]|\\.)*)",\s*"((?:[^"\\]|\\.)*)",\s*"([^"]*)",\s*([-\w.]+),\s*([-\w.]+),\s*([-\w.]+)\)/gm;
  let m; while ((m = re.exec(src))) { const n = v => v === 'kMaxChainOrder' ? 40320 * 9 - 1 : Number(v);
    out.push({ id: m[1], it: m[2], en: m[3], unit: m[4], min: n(m[5]), max: n(m[6]), default: n(m[7]) }); }
  return out;
}
// "860x560p" = plugin (PLUGIN=1 vale per tutte le misure)
const SIZES = (process.env.SIZES || '1000x680,1100x700,1200x760,1360x900,1600x1000,1920x1080,860x560p,1000x680p').split(',')
  .map(s => { const [W, H] = s.replace('p', '').split('x').map(Number); return [W, H, !!process.env.PLUGIN || s.endsWith('p')]; });
const REPEAT = Math.max(1, Number(process.env.REPEAT) || 1);
app.on('window-all-closed', () => {});
app.whenReady().then(async () => {
  let fail = 0;
  try {
    const T = path.join(os.tmpdir(), 'precision-manopole'); fs.rmSync(T, { recursive: true, force: true }); fs.mkdirSync(T); fs.mkdirSync(OUT, { recursive: true });
    for (const f of fs.readdirSync(UI)) if (/\.(js|html|css|svg)$/.test(f)) fs.copyFileSync(path.join(UI, f), path.join(T, f));
    fs.writeFileSync(path.join(T, 'table.js'), 'window.__TABLE=' + JSON.stringify(table()) + ';');
    fs.copyFileSync(path.join(D, 'mock.js'), path.join(T, 'mock.js')); fs.writeFileSync(path.join(T, 'plugflag.js'), 'window.precision.plugin = true;');  // file e non script in linea: la CSP della pagina blocca gli script in linea
    const html = fs.readFileSync(path.join(T, 'index.html'), 'utf8');
    for (const [f, plug] of [['index.html', ''], ['plugin.html', '<script src="plugflag.js"></script>']])
      fs.writeFileSync(path.join(T, f), html.replace('<script src="lang.js">', '<script src="table.js"></script><script src="mock.js"></script>' + plug + '<script src="lang.js">'));
    for (let rep = 0; rep < REPEAT; rep++) for (const lang of ['en', 'it']) for (const [W, H, PLUG] of SIZES) {
      const w = new BrowserWindow({ show: false, useContentSize: true, width: W, height: H, webPreferences: { backgroundThrottling: false } });
      await w.loadFile(path.join(T, PLUG ? 'plugin.html' : 'index.html'), { query: { lang, mod: 'eq', theme: 'dark' } });  await w.webContents.executeJavaScript(PRONTA);
      await w.webContents.executeJavaScript(CATENA_PIENA);
      if (process.env.PROBE) await w.webContents.executeJavaScript('window.PROBE=1');
      const r = await w.webContents.executeJavaScript(`(async () => { const sl = ms => new Promise(r => setTimeout(r, ms)), bad = [], scr = [];
        const check = tag => { for (const e of document.querySelectorAll('.knob, .dknob, .kslider, select, input, .seg button, .sty, .hw-knob, .hw-btn, .in-char')) {
            const b = e.getBoundingClientRect(); if (!b.width || !b.height || e.closest('[hidden]') || getComputedStyle(e).visibility === 'hidden') continue;
            let p = e.parentElement; while (p && p !== document.body) { const s = getComputedStyle(p);
              if (/(auto|scroll)/.test(s.overflowX + s.overflowY)) break;   // si raggiunge scorrendo
              if (/(hidden|clip)/.test(s.overflowX + s.overflowY)) { const c = p.getBoundingClientRect();
                if (b.bottom > c.bottom + 1 || b.right > c.right + 1 || b.top < c.top - 1 || b.left < c.left - 1) {
                  bad.push(tag + ' ' + (e.querySelector('.k-label,.d-l,label,.hw-legend')?.textContent || (e.tagName + ':' + (e.textContent || e.id || e.className).trim().slice(0, 30))) + ' b' + Math.round(b.bottom) + '>' + Math.round(c.bottom)); }
                break; }
              p = p.parentElement; } } };
        const mods = [...new Set([...document.querySelectorAll('.pmod[data-pmod]')].map(m => m.dataset.pmod))];
        for (const m of mods) { selectMod(m); await sl(250);
          if (m === 'eq') for (const bt of document.querySelectorAll('#eqBands button')) { bt.click(); await sl(200); check('eq/' + bt.dataset.b); }
          else check(m);
          bad.push(...(${SCRITTE})(m));
          const pn = document.querySelector('.panel'); if (pn.scrollHeight > pn.clientHeight + 1 || pn.scrollWidth > pn.clientWidth + 1) scr.push(m + ' ' + pn.scrollWidth + 'x' + pn.scrollHeight + '>' + pn.clientWidth + 'x' + pn.clientHeight); }
        let probe=null; if (window.PROBE) { selectMod('eq'); await sl(200); document.querySelector('#eqBands button[data-b=p2]').click(); await sl(200);
          probe=['.panel','.eqside','#eqBands','#eqKnobs','#eqDynShared','main'].map(q=>{const e=document.querySelector(q),b=e.getBoundingClientRect(),c=getComputedStyle(e);return q+' t'+Math.round(b.top)+' h'+Math.round(b.height)+' ov'+c.overflowY+' H'+c.height;}); }
        return { probe, scr, mods, bad: [...new Set(bad)].slice(0, 30) }; })()`);
      // alla misura normale (app da 1100 x 700, plugin da 1180 x 760) il pannello non deve nemmeno scorrere
      // barra in alto, tasti di vista, schede della catena piena, colonna dei misuratori
      const g = await w.webContents.executeJavaScript(BARRE); r.bad.push(...g.bad.slice(0, 15));
      const big = W >= (PLUG ? 1180 : 1100), scrBad = big && r.scr.length;
      if (r.bad.length || scrBad) fail++;
      console.log(r.bad.length || scrBad ? 'NO  ' : 'OK  ', lang, W + 'x' + H, PLUG ? 'plugin' : '', 'schede ' + g.tiles, 'pannelli ' + r.mods.length, JSON.stringify(r.bad), 'scorre:', JSON.stringify(r.scr), r.probe ? JSON.stringify(r.probe) : '');
      for (const m of (process.env.SHOT || '').split(',').filter(Boolean)) { await w.webContents.executeJavaScript(`selectMod('${m}')`); await sleep(400);
        fs.writeFileSync(path.join(OUT, `${PLUG ? 'plugin' : 'app'}-${lang}-${W}x${H}-${m}.png`), (await w.webContents.capturePage()).toPNG()); }
      w.destroy();
    }
  } catch (e) { fail++; console.error('ERRORE', e); }
  console.log('RISULTATO', fail ? 'NO (' + fail + ')' : 'OK'); app.quit();
});
