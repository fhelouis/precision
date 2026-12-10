// FCP PRECISION · crea i PDF dei manuali (FCP-PRECISION-Manual-EN.pdf, FCP-PRECISION-Manuale-IT.pdf) e delle guide rapide
// (FCP-PRECISION-Quick-Guide-EN.pdf, FCP-PRECISION-Guida-Rapida-IT.pdf) dai loro HTML, con i caratteri dei manuali FCP (Raleway, Inter: VIXER/manual/fonts) e il logo del brand kit
// (VIXER/brand/precision/precision-logo-dark.svg). Le immagini (shots/) si rifanno con cattura.js.
// Uso (dalla cartella PRECISION):
//   ../VIXER/FCP-VIXER-app/node_modules/electron/dist/Electron.app/Contents/MacOS/Electron docs/manuale/genera-pdf.js [file.html ...]
// Senza argomenti crea tutti e quattro i PDF; con dei nomi di file HTML solo quelli.
const { app, BrowserWindow } = require('electron'); const fs = require('fs'), path = require('path');
const D = __dirname;
// VIXER accanto a PRECISION; in un worktree (_wt/<nome>/PRECISION) il brand kit puo' mancare: si usa quello della cartella principale
const V = [path.join(D, '..', '..', '..', 'VIXER'), path.join(D, '..', '..', '..', '..', '..', 'VIXER')].find(v => fs.existsSync(path.join(v, 'brand', 'precision', 'precision-logo-dark.svg'))) || path.join(D, '..', '..', '..', 'VIXER');
const M = path.join(V, 'manual');
const VERSION = '1.6.0';
const DOCS = [['manual-en.html', 'FCP-PRECISION-Manual-EN.pdf', 'Manual'], ['manuale-it.html', 'FCP-PRECISION-Manuale-IT.pdf', 'Manuale'],
  ['quick-guide-en.html', 'FCP-PRECISION-Quick-Guide-EN.pdf', 'Quick guide'], ['guida-rapida-it.html', 'FCP-PRECISION-Guida-Rapida-IT.pdf', 'Guida rapida']];
const ONLY = process.argv.slice(2).filter(a => a.endsWith('.html') && !a.includes('/'));
app.on('window-all-closed', () => {});
app.whenReady().then(async () => {
  try {
    const ff = (fam, wt, f) => `@font-face{font-family:'${fam}';font-weight:${wt};src:url(data:font/woff2;base64,${fs.readFileSync(path.join(M, 'fonts', f)).toString('base64')}) format('woff2')}\n`;
    const fonts = ff('Raleway', 600, 'raleway-latin-600-normal.woff2') + ff('Raleway', 700, 'raleway-latin-700-normal.woff2') + ff('Inter', 400, 'inter-latin-400-normal.woff2') + ff('Inter', 500, 'inter-latin-500-normal.woff2') + ff('Inter', 600, 'inter-latin-600-normal.woff2');
    const logo = fs.readFileSync(path.join(V, 'brand', 'precision', 'precision-logo-dark.svg'), 'utf8').replace(/<rect width="100%" height="100%"[^>]*\/>/, '').replace(/ width="\d+" height="\d+"/, ' class="logo"');
    const css = fs.readFileSync(path.join(D, 'manuale.css'), 'utf8');
    for (const [src, out, word] of DOCS.filter(d => !ONLY.length || ONLY.includes(d[0]))) {
      const tmp = path.join(D, '_build.html');
      fs.writeFileSync(tmp, fs.readFileSync(path.join(D, src), 'utf8').replace('/*CSS*/', fonts + css).replace('<!--LOGO-->', logo));
      const w = new BrowserWindow({ show: false, width: 900, height: 1200 }); await w.loadFile(tmp); await new Promise(r => setTimeout(r, 2000));
      const pdf = await w.webContents.printToPDF({ pageSize: 'A4', printBackground: true, margins: { top: 0.55, bottom: 0.6, left: 0.6, right: 0.6 }, displayHeaderFooter: true, headerTemplate: '<div></div>',
        footerTemplate: `<div style="font:8px Arial;color:#888;width:100%;text-align:center">FCP · PRECISION ${VERSION} · ${word} · <span class="pageNumber"></span>/<span class="totalPages"></span></div>` });
      fs.writeFileSync(path.join(D, out), pdf); fs.rmSync(tmp, { force: true }); console.log('pdf', out, pdf.length); w.destroy();
    }
  } catch (e) { console.error('ERRORE', e); }
  app.quit();
});
