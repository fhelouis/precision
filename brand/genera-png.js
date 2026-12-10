// PRECISION · brand kit: dall'SVG crea l'icona macOS 1024 (fondo trasparente) e una PNG della tavola.
// uso (da FCP-VIXER-app): node_modules/electron/dist/Electron.app/Contents/MacOS/Electron ../brand/precision/genera-png.js
const { app, BrowserWindow } = require('electron'); const fs = require('fs'), path = require('path'), B = __dirname;
const shot = async (file, html, w, h) => { const win = new BrowserWindow({ show: false, width: w, height: h, useContentSize: true, transparent: true, backgroundColor: '#00000000', webPreferences: { offscreen: true } });
  if (file) await win.loadFile(file); else { const tmp = path.join(require('os').tmpdir(), 'precision-brand-' + Date.now() + '.html'); fs.writeFileSync(tmp, '<meta charset=utf-8>' + html); await win.loadFile(tmp); fs.rmSync(tmp, { force: true }); }
  await new Promise(r => setTimeout(r, 700)); const img = await win.webContents.capturePage({ x: 0, y: 0, width: w, height: h }); win.destroy(); return img.resize({ width: w, height: h, quality: 'best' }).toPNG(); }; // su Retina la cattura e' al doppio: si riporta alla misura chiesta
app.on('window-all-closed', () => {}); // tra una cattura e l'altra non ci sono finestre: l'app non deve chiudersi
app.whenReady().then(async () => { try {
  fs.writeFileSync(path.join(B, 'precision-icon-1024.png'), await shot(null, `<style>html,body{margin:0;background:transparent}</style>${fs.readFileSync(path.join(B, 'precision-icon.svg'), 'utf8')}`, 1024, 1024));
  fs.writeFileSync(path.join(B, 'precision-brand-board.png'), await shot(null, fs.readFileSync(path.join(B, 'brand-board.html'), 'utf8'), 1500, 900));
  fs.copyFileSync(path.join(B, 'precision-icon-1024.png'), path.join(B, '../../../PRECISION/app/build/icon.png')); console.log('PNG creati in', B, '+ PRECISION/app/build/icon.png'); } catch (e) { console.error(e); } app.quit();
});
