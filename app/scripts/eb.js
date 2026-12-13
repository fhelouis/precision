// Lancia electron-builder usando Electron come Node (questo Mac non ha Node). Riusa le dipendenze di VIXER/FCP-VIXER-app.
// uso (da "PRECISION/app"): ELECTRON_NO_ASAR=1 ELECTRON_RUN_AS_NODE=1 ../../VIXER/FCP-VIXER-app/node_modules/electron/dist/Electron.app/Contents/MacOS/Electron scripts/eb.js --mac dir --universal
// (prima: "make" nella cartella PRECISION, perche' l'app include build/precisiond)
process.defaultApp = true;
// 10/12: per Windows electron-builder salta in silenzio un file di extraFiles/extraResources che manca, e il setup usciva
// lo stesso senza FCP Factory o senza README (regola dell'ecosistema FCP). Qui la build si ferma prima, con il nome del file.
// Ferma solo la build sul Mac: non tocca il setup gia' fatto ne' chi installa.
if (process.argv.some(a => a === '--win' || a === '-w' || a === '--windows')) {
  const fs = require('fs'), path = require('path');
  const app = path.join(__dirname, '..');
  const win = (JSON.parse(fs.readFileSync(path.join(app, 'package.json'), 'utf8')).build || {}).win || {};
  const manca = [...(win.extraFiles || []), ...(win.extraResources || [])]
    .map(e => (typeof e === 'string' ? e : e.from)).filter(Boolean)
    .filter(f => !fs.existsSync(path.resolve(app, f)));
  if (manca.length) {
    manca.forEach(f => console.error('manca ' + path.resolve(app, f) +
      (/FCP-Factory-win-setup\.exe$/.test(f) ? ': costruire prima FCP Factory per Windows' : '')));
    console.error('Setup Windows di PRECISION NON creato: mancano dei file che devono stare dentro.');
    process.exit(1);
  }
}
require('../../../VIXER/FCP-VIXER-app/node_modules/electron-builder/cli.js');
