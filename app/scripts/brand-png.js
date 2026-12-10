// FCP PRECISION · icona 1024 PNG da VIXER/brand/precision/precision-icon.svg (anche app/build/icon.png).
// uso (da "PRECISION/app"): ../../VIXER/FCP-VIXER-app/node_modules/electron/dist/Electron.app/Contents/MacOS/Electron scripts/brand-png.js
const { app, BrowserWindow } = require('electron'); const fs = require('fs'), path = require('path');
const B = path.join(__dirname, '..', '..', '..', 'VIXER', 'brand', 'precision');
app.whenReady().then(async () => {
  const win = new BrowserWindow({ show: false, width: 1024, height: 1024, useContentSize: true, transparent: true, backgroundColor: '#00000000', webPreferences: { offscreen: true } });
  const tmp = path.join(require('os').tmpdir(), 'precision-icon-' + Date.now() + '.html');
  fs.writeFileSync(tmp, '<meta charset=utf-8><style>html,body{margin:0;background:transparent}</style>' + fs.readFileSync(path.join(B, 'precision-icon.svg'), 'utf8'));
  await win.loadFile(tmp); fs.rmSync(tmp, { force: true }); await new Promise(r => setTimeout(r, 700));
  const png = (await win.webContents.capturePage({ x: 0, y: 0, width: 1024, height: 1024 })).toPNG();
  fs.writeFileSync(path.join(B, 'precision-icon-1024.png'), png);
  fs.mkdirSync(path.join(__dirname, '..', 'build'), { recursive: true });
  fs.writeFileSync(path.join(__dirname, '..', 'build', 'icon.png'), png);
  console.log('icona 1024:', png.length, 'byte'); app.quit();
});
