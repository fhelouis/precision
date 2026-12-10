// Lancia electron-builder usando Electron come Node (questo Mac non ha Node). Riusa le dipendenze di VIXER/FCP-VIXER-app.
// uso (da "PRECISION/app"): ELECTRON_NO_ASAR=1 ELECTRON_RUN_AS_NODE=1 ../../VIXER/FCP-VIXER-app/node_modules/electron/dist/Electron.app/Contents/MacOS/Electron scripts/eb.js --mac dir --universal
// (prima: "make" nella cartella PRECISION, perche' l'app include build/precisiond)
process.defaultApp = true;
require('../../../VIXER/FCP-VIXER-app/node_modules/electron-builder/cli.js');
