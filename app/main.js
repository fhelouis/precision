// FCP PRECISION · app (Electron). Interfaccia FCP del software di mastering.
// L'audio NON gira in Electron: è il servizio nativo `precisiond` (C++), figlio dell'app, con comandi ed eventi
// a righe JSON su stdin/stdout. Se l'app si chiude, precisiond vede stdin chiuso ed esce.
// avvio in sviluppo (da PRECISION/app): ../../VIXER/FCP-VIXER-app/node_modules/electron/dist/Electron.app/Contents/MacOS/Electron .
// prova automatica: PRECISION_SELFTEST=<cartella> PRECISION_SELFTEST_FILE=<brano.wav>
//   carica il brano, masterizza in automatico, scrive selftest.json + screenshot-auto.png + screenshot-manuale.png e chiude.
//   PRECISION_NULL_AUDIO=1: nessun dispositivo audio (orologio interno).
const { app, BrowserWindow, ipcMain, dialog, shell } = require('electron');
const { spawn } = require('child_process');
const fs = require('fs'), path = require('path');
const account = require('./account');

// 1.6 beta: nome e cartella dati propri, cosi' la beta non tocca le impostazioni dell'app 1.5 installata.
// 1.6.0 definitiva: BETA = false, stessa app e stessa cartella dati della 1.5 (le impostazioni si migrano, con copia)
const BETA = false;
app.setName(BETA ? 'FCP PRECISION Beta' : 'FCP PRECISION');
if (process.env.PRECISION_USERDATA) app.setPath('userData', process.env.PRECISION_USERDATA);
const SELFTEST = process.env.PRECISION_SELFTEST || '';
const UI = path.join(__dirname, 'ui', 'index.html');

// Windows: precisiond.exe; in sviluppo su Windows/Linux il servizio sta in build/<sistema>-x64 (tools/cross-build.sh)
const SERVICE = process.platform === 'win32' ? 'precisiond.exe' : 'precisiond';
function servicePath() {
  const packed = path.join(process.resourcesPath || '', SERVICE);
  if (app.isPackaged && fs.existsSync(packed)) return packed;
  const cross = path.join(__dirname, '..', 'build', process.platform === 'win32' ? 'win-x64' : 'linux-x64', SERVICE);
  if (process.platform !== 'darwin' && fs.existsSync(cross)) return cross;
  return path.join(__dirname, '..', 'build', SERVICE);
}

let win = null, child = null, buf = '', quitting = false, restarts = 0;
const stderr = [];
const waiters = [];
const settingsFile = () => path.join(app.getPath('userData'), 'settings.json');

function toUI(ev) { if (win && !win.isDestroyed()) win.webContents.send('pr-event', ev); }
function onLine(line) {
  let ev; try { ev = JSON.parse(line); } catch (e) { return; }
  for (let i = waiters.length - 1; i >= 0; i--) if (waiters[i].type === ev.type) { waiters[i].resolve(ev); waiters.splice(i, 1); }
  toUI(ev);
}
const waitFor = (type, ms = 60000) => new Promise((resolve, reject) => {
  const w = { type, resolve }; waiters.push(w);
  setTimeout(() => { const i = waiters.indexOf(w); if (i >= 0) { waiters.splice(i, 1); reject(new Error('attesa scaduta: ' + type)); } }, ms);
});

function startService() {
  const exe = servicePath();
  if (!fs.existsSync(exe)) { toUI({ type: 'service', ok: false, error: 'precisiond non trovato: ' + exe + ' (compila con make in PRECISION)' }); return; }
  const args = process.env.PRECISION_NULL_AUDIO ? ['--null-output'] : [];
  buf = '';
  child = spawn(exe, args, { stdio: ['pipe', 'pipe', 'pipe'], windowsHide: true });  // Windows: niente finestra del terminale
  child.stdout.setEncoding('utf8');
  child.stdout.on('data', d => { buf += d; let i; while ((i = buf.indexOf('\n')) >= 0) { const l = buf.slice(0, i); buf = buf.slice(i + 1); if (l) onLine(l); } });
  child.stderr.on('data', d => { stderr.push(String(d)); if (stderr.length > 50) stderr.shift(); });
  child.on('exit', code => {
    child = null;
    if (quitting) return;
    toUI({ type: 'service', ok: false, error: 'il servizio audio si è fermato (codice ' + code + ')' });
    if (restarts++ < 3) setTimeout(() => { startService(); send({ cmd: 'hello' }); toUI({ type: 'service', ok: true, restarted: true }); }, 800);
  });
  toUI({ type: 'service', ok: true });
}
function send(cmd) {
  if (!child || !child.stdin.writable) return false;
  child.stdin.write(JSON.stringify(cmd) + '\n');
  return true;
}

const wavFilter = [{ name: 'Audio WAV', extensions: ['wav', 'wave'] }];
// M4A/AAC e CAF li legge solo macOS; su Windows e Linux: WAV, AIFF, MP3, FLAC
const audioFilter = process.platform === 'darwin'
  ? [{ name: 'Audio (WAV, AIFF, MP3, M4A, FLAC, CAF)', extensions: ['wav', 'wave', 'aif', 'aiff', 'aifc', 'mp3', 'm4a', 'aac', 'mp4', 'flac', 'caf'] }]
  : [{ name: 'Audio (WAV, AIFF, MP3, FLAC)', extensions: ['wav', 'wave', 'aif', 'aiff', 'aifc', 'mp3', 'flac'] }];
// Email obbligatoria (account.js): senza un'email valida il servizio audio riceve solo "hello" (niente catena,
// niente analisi ne' esportazione) e l'interfaccia mostra la richiesta dell'email.
let accountOk = false;
ipcMain.handle('pr-send', (e, cmd) => (accountOk || (cmd && cmd.cmd === 'hello')) ? send(cmd) : false);
ipcMain.handle('pr-open', async (e, what) => {
  const r = await dialog.showOpenDialog(win, { title: what === 'reference' ? 'Brano di riferimento' : 'Apri brano', properties: ['openFile'], filters: audioFilter });
  return r.canceled ? null : r.filePaths[0];
});
ipcMain.handle('pr-save', async (e, suggested) => {
  const r = await dialog.showSaveDialog(win, { title: 'Esporta master', defaultPath: suggested, filters: wavFilter });
  return r.canceled ? null : r.filePath;
});
// 1.6 beta, primo avvio: importa le impostazioni della 1.5 (sola lettura) e ne lascia una copia accanto
function importStableSettings() {
  if (!BETA || process.env.PRECISION_USERDATA) return null;
  const stable = path.join(app.getPath('appData'), 'FCP PRECISION', 'settings.json');
  try {
    const t = fs.readFileSync(stable, 'utf8'); const j = JSON.parse(t);
    fs.mkdirSync(path.dirname(settingsFile()), { recursive: true });
    fs.writeFileSync(path.join(path.dirname(settingsFile()), 'settings.backup-1.5.json'), t);
    return j;
  } catch (e) { return null; }
}
ipcMain.handle('pr-settings-load', () => {
  try {
    const t = fs.readFileSync(settingsFile(), 'utf8'), j = JSON.parse(t);
    // 1.6.0: prima di migrare le impostazioni della 1.5 (version < 3) ne lascia una copia, una volta sola
    const bk = path.join(path.dirname(settingsFile()), 'settings.backup-1.5.json');
    if (!(j.version >= 3) && !fs.existsSync(bk)) { try { fs.writeFileSync(bk, t); } catch (x) {} }
    return j;
  } catch (e) { return importStableSettings(); }
});
ipcMain.handle('pr-settings-save', (e, data) => {
  try {
    fs.mkdirSync(path.dirname(settingsFile()), { recursive: true });
    const tmp = settingsFile() + '.tmp';
    fs.writeFileSync(tmp, JSON.stringify(data, null, 1));
    fs.renameSync(tmp, settingsFile());
    return true;
  } catch (e) { return false; }
});
// File condivisi con i plugin: cartella FCP PRECISION nei dati dell'utente (Mac Application Support, Windows %APPDATA%,
// Linux ~/.config) con prefs, license, account.json
const sharedDir = () => account.sharedDir(app.getPath('appData'));
const sharedFile = n => ['prefs', 'license', 'presets', 'msgseen'].includes(n) ? path.join(sharedDir(), n + '.json') : null;
ipcMain.handle('pr-store-get', (e, n) => { const f = sharedFile(n); try { return f ? fs.readFileSync(f, 'utf8') : null; } catch (x) { return null; } });
ipcMain.handle('pr-store-set', (e, n, t) => { const f = sharedFile(n); if (!f || typeof t !== 'string') return; try { fs.mkdirSync(sharedDir(), { recursive: true }); fs.writeFileSync(f, t); } catch (x) {} });
// Server delle licenze dell'ecosistema FCP (stesso dei plugin); FCP_LICENSE_URL solo per i test
const LICENSE_URL = process.env.FCP_LICENSE_URL || 'https://script.google.com/macros/s/AKfycbzcNs9qtD67_cmCjNOPdhsZIZLbBZHByu_RTJFM9QLEScBsRMWdf1kpXIr1FefgTRA/exec';
ipcMain.handle('pr-license-post', async (e, body) => {
  const { net } = require('electron'); const ctrl = new AbortController(); const t = setTimeout(() => ctrl.abort(), 10000);
  try { const r = await net.fetch(LICENSE_URL, { method: 'POST', headers: { 'Content-Type': 'text/plain;charset=utf-8' }, body: JSON.stringify(body), signal: ctrl.signal }); return await r.text(); }
  catch (x) { return null; } finally { clearTimeout(t); }
});
// Messaggi di Feliciano agli utenti: stesso file di VIXER e FCP Factory (sola lettura, nessun dato inviato)
const MSG_URL = process.env.FCP_MSG_URL || 'https://felicianochiriaco.it/factory/messages.json';
ipcMain.handle('pr-messages', async () => {
  if (process.env.FCP_NOMSG) return null;
  const ctrl = new AbortController(); const t = setTimeout(() => ctrl.abort(), 6000);
  try { const r = await netFetch(MSG_URL, { signal: ctrl.signal, cache: 'no-store' }); return r.ok ? await r.text() : null; }
  catch (x) { return null; } finally { clearTimeout(t); }
});
const accountVersion = () => app.getVersion() + ' (app)';
const netFetch = (...a) => require('electron').net.fetch(...a);
ipcMain.handle('pr-account-get', () => {
  const a = account.load(sharedDir()); accountOk = account.validEmail(a.email);
  return { email: accountOk ? a.email : '', valid: accountOk };
});
ipcMain.handle('pr-account-set', async (e, email, lang) => {
  const r = await account.submit(sharedDir(), email, { version: accountVersion(), lang, fetch: netFetch, timeoutMs: 8000 });
  if (r.ok) accountOk = true;
  return r;
});
// a ogni avvio: registrazione dell'email salvata in sottofondo (non blocca nulla; offline si ritenta la volta dopo)
function registerAtStart() {
  accountOk = account.validEmail(account.load(sharedDir()).email);
  if (!accountOk) return;
  account.registerSaved(sharedDir(), { version: accountVersion(), fetch: netFetch, timeoutMs: 5000 }).then(r => {
    if (r === 'invalid_email') { accountOk = false; toUI({ type: 'account', valid: false, error: 'invalid_email' }); }
  }).catch(() => {});
}
ipcMain.handle('pr-open-url', (e, u) => { if (/^https:\/\//.test(String(u))) shell.openExternal(u); });
let nagShown = !!process.env.FCP_NONAG; // nell'app la finestra di sostegno compare a ogni avvio
ipcMain.handle('pr-nag-state', () => nagShown);
ipcMain.handle('pr-nag-done', () => { nagShown = true; });
ipcMain.handle('pr-reveal', (e, p) => { if (p && fs.existsSync(p)) shell.showItemInFolder(p); });
ipcMain.handle('pr-info', () => ({ version: app.getVersion(), service: servicePath(), selftest: !!SELFTEST }));

function createWindow() {
  win = new BrowserWindow({
    width: 1360, height: 900, minWidth: 1100, minHeight: 700, backgroundColor: '#141112', title: 'FCP PRECISION',
    ...(process.platform === 'darwin' ? { titleBarStyle: 'hiddenInset' } : { autoHideMenuBar: true }), show: !SELFTEST,
    webPreferences: { preload: path.join(__dirname, 'preload.js'), contextIsolation: true, nodeIntegration: false, sandbox: true }
  });
  win.loadFile(UI);
  win.webContents.setWindowOpenHandler(({ url }) => { if (/^https:\/\//.test(url)) shell.openExternal(url); return { action: 'deny' }; });
  win.webContents.on('will-navigate', (e, url) => { if (!url.startsWith('file://')) e.preventDefault(); });
}

async function selftest() {
  const out = SELFTEST; fs.mkdirSync(out, { recursive: true });
  const file = process.env.PRECISION_SELFTEST_FILE;
  const result = { steps: [] };
  const step = (name, data) => result.steps.push({ name, ...data });
  const shot = async name => { const img = await win.webContents.capturePage(); fs.writeFileSync(path.join(out, name), img.toPNG()); };
  const js = code => win.webContents.executeJavaScript(code);
  try {
    if (!file) throw new Error('manca PRECISION_SELFTEST_FILE');
    const loaded = waitFor('loaded');
    await js(`window.__precision.load(${JSON.stringify(file)})`);
    const l = await loaded; step('load', { seconds: l.seconds, lufs: l.analysis.integratedLufs });
    await waitFor('preview').catch(() => null);
    const auto = waitFor('auto', 120000);
    await js('window.__precision.runAuto()');
    const a = await auto; step('auto', { after: a.after.integratedLufs, truePeak: a.after.truePeakDb, notes: a.notes });
    await js('window.__precision.play()');
    await new Promise(r => setTimeout(r, 1500));
    await js('window.__precision.tab("auto")');
    await new Promise(r => setTimeout(r, 400));
    await shot('screenshot-auto.png');
    await js('window.__precision.tab("manual")');
    await new Promise(r => setTimeout(r, 400));
    await shot('screenshot-manuale.png');
    await js('window.__precision.setParam("highShelfGain", 2.5)');
    const pv = await waitFor('preview', 30000);
    step('manual-edit', { after: pv.after.integratedLufs });
    const expPath = path.join(out, 'export-test.wav');
    const ex = waitFor('exported', 60000);
    await js(`window.__precision.exportTo(${JSON.stringify(expPath)})`);
    const e = await ex; step('export', { path: e.path, lufs: e.after.integratedLufs, truePeak: e.after.truePeakDb, size: fs.statSync(expPath).size });
    result.ui = await js('window.__precision.summary()');
    result.ok = true;
  } catch (err) {
    result.ok = false; result.error = String(err && err.stack || err);
    try { await shot('screenshot-errore.png'); } catch (e) {}
  }
  result.serviceStderr = stderr.join('');
  fs.writeFileSync(path.join(out, 'selftest.json'), JSON.stringify(result, null, 1));
  quitting = true; app.quit();
}

app.whenReady().then(() => {
  registerAtStart();
  createWindow();
  startService();
  win.webContents.once('did-finish-load', () => { send({ cmd: 'hello' }); if (SELFTEST) setTimeout(selftest, 800); });
});
app.on('window-all-closed', () => app.quit());
app.on('before-quit', () => {
  quitting = true;
  if (child) { const c = child; try { c.stdin.end(); } catch (e) {} setTimeout(() => { try { c.kill(); } catch (e) {} }, 1500); }
});
