// FCP PRECISION 1.6.0 · manuale e guida rapida: immagini EN e IT in docs/manuale/shots, dall'interfaccia vera (app/ui)
// fatta girare con il servizio finto (mock.js: niente audio, misure simulate, brano finto mono / stereo / 5.1 / 7.1.4)
// e la tabella dei parametri letta da engine/src/Params.cpp. Scala 2x.
// Uso (dalla cartella PRECISION, Electron come in README):
//   ../VIXER/FCP-VIXER-app/node_modules/electron/dist/Electron.app/Contents/MacOS/Electron docs/manuale/cattura.js [nome ...]
// Con dei nomi (es. "panel-peq view-") rifà solo le immagini il cui nome comincia cosi'.
// Le immagini della 1.5 sono in docs/manuale/_archivio-1.5/shots.
const { app, BrowserWindow } = require('electron'); const fs = require('fs'), path = require('path'), os = require('os');
const MAIN = !global.__PRECISION_VIDEO;  // false quando lo carica docs/video/video.js
if (MAIN) app.commandLine.appendSwitch('force-device-scale-factor', '2');
const D = __dirname, R = path.join(D, '..', '..'), UI = path.join(R, 'app', 'ui'), OUT = path.join(D, 'shots');
const ONLY = process.argv.slice(2).filter(a => !a.startsWith('-') && !a.endsWith('.js'));
const sleep = ms => new Promise(r => setTimeout(r, ms));

// tabella dei parametri dal motore: P(id, "it", "en", "unit", min, max, def)
function table() {
  const src = fs.readFileSync(path.join(R, 'engine', 'src', 'Params.cpp'), 'utf8'), out = [];
  const re = /^\s*P\((\w+),\s*"((?:[^"\\]|\\.)*)",\s*"((?:[^"\\]|\\.)*)",\s*"([^"]*)",\s*([-\w.]+),\s*([-\w.]+),\s*([-\w.]+)\)/gm;
  let m; while ((m = re.exec(src))) {
    const n = v => v === 'kMaxChainOrder' ? 40320 * 9 - 1 : Number(v);
    out.push({ id: m[1], it: m[2], en: m[3], unit: m[4], min: n(m[5]), max: n(m[6]), default: n(m[7]) });
  }
  return out;
}
// pagine dei controller dal plugin (PluginCore.cpp, kRemotePages)
function remotePages() {
  const src = fs.readFileSync(path.join(R, 'plugin', 'core', 'PluginCore.cpp'), 'utf8');
  const a = src.indexOf('kRemotePages[] = {'), b = src.indexOf('};', a);
  return [...src.slice(a, b).matchAll(/\{"([^"]+)", \{/g)].map(m => m[1]);
}
function buildUi() {
  const T = path.join(os.tmpdir(), 'precision-manual-ui'); fs.rmSync(T, { recursive: true, force: true }); fs.mkdirSync(T);
  for (const f of fs.readdirSync(UI)) if (/\.(js|html|css|svg)$/.test(f)) fs.copyFileSync(path.join(UI, f), path.join(T, f));
  fs.writeFileSync(path.join(T, 'table.js'), 'window.__TABLE=' + JSON.stringify(table()) + ';');
  // mock: versione 1.6.0 e nome del brano d'esempio
  const mock = fs.readFileSync(path.join(D, 'mock.js'), 'utf8').replace("'1.5.0-mock'", "'1.6.0'").replace("'/Music/test ' + key + '.wav'", "'/Music/Demo mix ' + key + '.wav'");
  fs.writeFileSync(path.join(T, 'mock.js'), mock);
  fs.writeFileSync(path.join(T, 'plugflag.js'), 'window.precision.plugin = true;');  // file: la CSP blocca gli script in linea
  const html = fs.readFileSync(path.join(T, 'index.html'), 'utf8');
  for (const [f, plug] of [['index.html', ''], ['plugin.html', '<script src="plugflag.js"></script>']])
    fs.writeFileSync(path.join(T, f), html.replace('<script src="lang.js">', '<script src="table.js"></script><script src="mock.js"></script>' + plug + '<script src="lang.js">'));
  return T;
}
// note d'esempio con i formati veri dell'assistente (engine/src/Analysis.cpp, Optimize.cpp; tradotte da lang.js)
const NOTES = [
  'Genre recognized: Rap / Hip hop (YAMNet model, 31 %).', 'Voice: speech 4 %, singing 12 %, rap 46 %.',
  'Gain staging: input +4 dB, the chain works at about -18 LUFS (0 VU).', 'EQ -1.5 dB: bass (250 Hz)',
  'Glue 4.0:1, threshold -21.5 dB: about 2.0 dB of gentle bus compression on the loud parts (attack 30 ms, auto release).',
  'Colour compressor 2.0:1, threshold -19.0 dB: about 2.0 dB of slow vari-mu compression with tube colour 20 % (density without crushing).',
  'Multiband compression off: Glue and colour compressor hold the mix, the bass stays clean.',
  'M/S EQ: Side cut below 150 Hz (mono bass).',
  'Clipper at -2.4 dBFS before the limiter: it takes about 2.0 dB of the sharpest peaks, the limiter works less.',
  'Boosts on the passive EQ (broad curves, a touch of colour), cuts on the clean EQ: low 2.1 dB at 54 Hz; highs 1.4 dB at 13000 Hz.',
  'Limiter gain 3.2 dB, ceiling -1.0 dBTP.'];
const RECOG = { style: 'rap', genres: { rap: 0.31, electronic: 0.08, ambient: 0.02, classical: 0.01 }, voice: { speech: 0.04, singing: 0.12, rapping: 0.46 },
  top: [{ name: 'Music', score: 0.62 }, { name: 'Hip hop music', score: 0.31 }, { name: 'Rapping', score: 0.22 }, { name: 'Drum machine', score: 0.09 }, { name: 'Bass drum', score: 0.05 }] };
// valori dimostrativi per i pannelli (solo per le immagini)
const DEMO = { inputGain: 2, inModel: 1, inDrive: 6, inHpf: 20, deessSens: 55, deessAmount: 45, deessVoiced: 1, glueThreshold: -22, glueAttack: 30, glueRatio: 4, glueHpf: 90,
  colorThreshold: -20, colorDrive: 35, satType: 1, satLowCut: 60, satTone: 15, satHighCut: 14000, satMix: 70, satFocus: 1, clipThreshold: -1.5, clipKnee: 40,
  lowShelfGain: 1.5, lowMidGain: -2, highMidGain: 1, highMidDyn: -3, highShelfGain: 1.5, hpfFreq: 25, msMidGain: 1, msSideHighGain: 1.5, bassMono: 140,
  peqLfBoost: 3, peqLcCut: 2, peqMbBoost: 1.5, peqHbBoost: 3, peqMcCut: 0, peqHcCut: 1, peqLmCut: 1.5, peqHmBoost: 1, stSpace: 2, width: 1.12, widthLow: 0.6, widthHigh: 1.2, gain: 3.2 };
const MODS = ['assist', 'input', 'ms', 'eq', 'peq', 'deess', 'comp', 'color', 'glue', 'trans', 'sat', 'width', 'clip', 'lim'];
const want = n => !ONLY.length || ONLY.some(o => n.startsWith(o));

async function page(T, lang, o) {
  const w = new BrowserWindow({ show: false, useContentSize: true, width: o.w, height: o.h, webPreferences: { backgroundThrottling: false } });
  const errs = []; w.webContents.on('console-message', (e, lvl, msg) => { if (lvl >= 3) errs.push(msg); });
  await w.loadFile(path.join(T, o.plugin ? 'plugin.html' : 'index.html'), { query: Object.assign({ lang, mod: 'assist', theme: 'dark' }, o.layout ? { layout: o.layout } : {}, o.view ? { view: o.view } : {}) });
  const js = s => w.webContents.executeJavaScript(s);
  for (let i = 0; i < 150; i++) { if (await js('!!(window.S && S.byId && S.byId.eqOn != null && document.querySelectorAll("#chainMods .mod").length > 3)')) break; await sleep(100); }
  await sleep(600);
  // stato d'esempio: parametri, note, riconoscimento, riproduzione a 1:02
  await js(`(() => { const d = ${JSON.stringify(DEMO)}; for (const k in d) if (S.byId[k]) setParam(k, d[k]);
    S.model = true;
    if (S.loaded) { __emit({ type: 'recognized', path: S.path, recognition: ${JSON.stringify(RECOG)} }); S.notes = ${JSON.stringify(NOTES)};
      ${/^(5\.1|7\.1|7\.1\.4|quad)$/.test(o.layout || '') ? `S.notes.splice(2, 0, 'Multichannel ${o.layout}: settings decided on the front L/R pair and applied to every pair (centre in mono, LFE trim and limiter only); the loudness target refers to the L/R pair, the limiter is linked on all channels.');` : ''}
      Object.assign(S.before, { shortTermMaxLufs: -12.4, plr: 13.9, balance: { 'sub-bassi': 2.5, 'bassi': 1.2, 'medi': 0, 'presenza': -1.8, 'aria': -3.1 } });
      S.after = Object.assign({}, S.before, { integratedLufs: -9.1, shortTermMaxLufs: -7.6, truePeakDb: -1.0, lra: 5.2, plr: 8.1, correlation: 0.62, sideToMidDb: -10.2, balance: { 'sub-bassi': 1.6, 'bassi': 0.6, 'medi': 0, 'presenza': -0.9, 'aria': -1.2 } }); __emit({ type: 'state', playing: true, bypass: false, match: false, t: 62.4 }); S.t = 62.4; }
    ${o.plugin ? `setDevice(true, 'VST3 · 48.0 kHz'); S.remotePages = ${JSON.stringify(remotePages())};` : ''}
    selectMod('assist'); refreshUI(); return 1; })()`);
  await sleep(1500);
  const shot = async (name, sel, pad = 0) => {
    if (!want(name)) return;
    let r = null;
    if (sel) r = await js(`(() => { const els = ${JSON.stringify([].concat(sel))}.map(s => document.querySelector(s)).filter(e => e && e.getBoundingClientRect().width);
      if (!els.length) return null; let l = 1e9, t = 1e9, rr = -1e9, b = -1e9;
      for (const e of els) { const q = e.getBoundingClientRect(); l = Math.min(l, q.left); t = Math.min(t, q.top); rr = Math.max(rr, q.right); b = Math.max(b, q.bottom); }
      const p = ${pad}; l = Math.max(0, l - p); t = Math.max(0, t - p); rr = Math.min(innerWidth, rr + p); b = Math.min(innerHeight, b + p);
      return { x: Math.floor(l), y: Math.floor(t), width: Math.ceil(rr - l), height: Math.ceil(b - t) }; })()`);
    if (sel && !r) { console.log('MANCA', name, sel); return; }
    const img = await w.webContents.capturePage(r || undefined);
    fs.writeFileSync(path.join(OUT, `${name}-${lang}.jpg`), img.toJPEG(90)); console.log('shot', name, lang, JSON.stringify(img.getSize()));
  };
  return { w, js, shot, errs };
}

// usato anche da docs/video/video.js (stessa interfaccia finta, scala 1)
module.exports = { buildUi, page, sleep, NOTES, RECOG, DEMO, MODS };
if (MAIN) app.on('window-all-closed', () => {});
if (MAIN) app.whenReady().then(async () => {
  try {
    const T = buildUi(); fs.mkdirSync(OUT, { recursive: true });
    for (const lang of ['en', 'it']) {
      // ---- app, brano stereo: finestra, barra, catena, pannelli, menu, viste
      {
        const { w, js, shot, errs } = await page(T, lang, { w: 1600, h: 1000, layout: 'stereo', view: 'spectrogram' });
        await shot('window'); await shot('header', 'header'); await shot('chain', '#chain');
        // colonna dei misuratori intera (fino alle opzioni di export): finestra piu' alta solo per questa immagine
        if (want('meters')) { w.setContentSize(1600, 1120); await sleep(1500); await shot('meters', 'aside'); w.setContentSize(1600, 1000); await sleep(1000); }
        await shot('panel-assist-full', ['#chain', '#panel']);
        for (const m of MODS) {
          if (!MODS.some(x => want('panel-' + x)) && !want('panel-')) break;
          await js(`selectMod(${JSON.stringify(m)}); refreshUI(); 1`); await sleep(1300);
          await shot('panel-' + m, '#panel');
        }
        // Passive EQ in Dual mono, lato destro staccato
        await js(`setParam('peqMode', 1); setParam('peqRLink', 0); setParam('peqRLfBoost', 1.5); setParam('peqRHbBoost', 4.5); selectMod('peq'); refreshUI(); 1`); await sleep(1300);
        await shot('panel-peq-dual', '#panel');
        await js(`setParam('peqMode', 0); setParam('peqRLink', 1); 1`);
        // viste del display (brano stereo: corsie L e R)
        for (const v of ['spectrogram', 'waveform', 'sonogram', 'spectrum', 'loudness', 'stereo']) {
          await js(`V.view = ${JSON.stringify(v)}; refreshUI(); 1`); await sleep(v === 'sonogram' ? 4000 : 1200);
          await shot('view-' + v, '.display');
        }
        await js(`V.view = 'spectrum'; CH.sel = 'mix'; refreshUI(); 1`); await sleep(1200); await shot('view-spectrum-mix', '.display');
        await js(`V.view = 'spectrogram'; CH.sel = 'mix'; V.source = 'split'; refreshUI(); 1`); await sleep(1200); await shot('view-spectrogram-split', '.display');
        await js(`CH.sel = 'all'; V.source = 'post'; V.view = 'spectrogram'; refreshUI(); 1`);
        // menu "+ Module" (due moduli tolti) e "Presets" con il sottomenu di Feliciano Chiriaco
        await js(`setParam('transOn', 0); setParam('colorOn', 0); selectMod('eq'); refreshUI(); 1`); await sleep(600);
        await js(`$('btnAddMod').click(); 1`); await sleep(500); await shot('addmenu', '#modMenu', 2);
        await js(`$('modMenu').hidden = true; $('btnPreset').click(); 1`); await sleep(500);
        await js(`(() => { const w = document.querySelector('#presetMenu .pwrap'); if (w) w.dispatchEvent(new MouseEvent('mouseenter')); return 1; })()`); await sleep(500);
        await shot('presetmenu', ['#presetMenu', '#presetMenu .pmenu.sub:not([hidden])'], 2);
        await js(`closePresetMenu(); setParam('transOn', 1); setParam('colorOn', 1); 1`);
        // istanze: catena piena (11 moduli + 14 istanze), menu con le istanze, pannelli De-esser 2 e Passive EQ 2
        await js(`(() => { for (const m of INST.ORDER) setParam(m + 'On', 1); setParam('deess2Sens', 70); setParam('peq2LfBoost', 2); setParam('peq2HbBoost', 2.5); setParam('glue2Threshold', -18); selectMod('deess2'); refreshUI(); return 1; })()`); await sleep(1300);
        await shot('chain-full', '#chain'); await shot('panel-deess2', '#panel'); await shot('window-full');
        await js(`selectMod('peq2'); refreshUI(); 1`); await sleep(1300); await shot('panel-peq2', '#panel');
        await js(`(() => { for (const m of ['deess3', 'sat2', 'sat3', 'clip3', 'glue2', 'glue3', 'peq3', 'color2', 'color3', 'trans2', 'trans3']) setParam(m + 'On', 0); selectMod('eq'); refreshUI(); return 1; })()`); await sleep(600);
        await js(`$('btnAddMod').click(); 1`); await sleep(500); await shot('addmenu-inst', '#modMenu', 2);
        await js(`$('modMenu').hidden = true; 1`);
        // finestre: email, informazioni, guida, uscita audio
        await js(`(() => { for (const m of INST.ORDER) setParam(m + 'On', 0); selectMod('assist'); refreshUI(); showEmailGate(); return 1; })()`); await sleep(700);
        await shot('email', '.ovl.email .ncard', 8);
        await js(`document.querySelector('.ovl.email').remove(); showAbout(); 1`); await sleep(700); await shot('about', '.ovl.about .acard', 8);
        await js(`document.querySelector('.ovl.about').remove(); showGuide(); 1`); await sleep(500);
        await js(`(() => { const c = document.querySelector('.gcard'); for (let i = 0; i < 3; i++) c.querySelector('.primary').click(); return 1; })()`); await sleep(700);
        await shot('guide');
        await js(`document.querySelector('.ovl.guide').remove(); showAudioOut(); setTimeout(() => { __emit({ type: 'devices', driver: '', drivers: [{ id: '', name: 'Core Audio' }], devices: [{ id: 'b', name: 'MacBook Pro Speakers', default: true }, { id: 'u', name: 'Audio interface (USB)' }] }); __emit({ type: 'audio', ok: true, device: 'Audio interface (USB)', sampleRate: 48000 }); }, 100); 1`); await sleep(800);
        await shot('audioout', '.ovl.audioout .acard', 8);
        await js(`document.querySelector('.ovl.audioout').remove(); 1`);
        if (errs.length) console.log('ERRORI stereo', lang, errs.slice(0, 5));
        w.destroy();
      }
      // ---- app, brani multicanale: viste per canale, trim dei canali, LEVELS per canale
      for (const lay of ['5.1', '7.1.4', 'mono']) {
        const tag = lay.replace(/\./g, '');
        if (!['window-' + tag, 'view-' + tag, 'levels-' + tag, 'chtrim-' + tag, 'chain-' + tag].some(want)) continue;
        const { w, js, shot, errs } = await page(T, lang, { w: 1600, h: 1000, layout: lay, view: 'waveform' });
        await shot('window-' + tag);
        for (const v of ['waveform', 'spectrogram', 'sonogram', 'spectrum']) {
          await js(`V.view = ${JSON.stringify(v)}; refreshUI(); 1`); await sleep(v === 'sonogram' ? 4000 : 1300);
          await shot('view-' + tag + '-' + v, '.display');
        }
        if (lay !== 'mono') {
          await js(`V.view = 'spectrogram'; CH.sel = 3; refreshUI(); 1`); await sleep(1200); await shot('view-' + tag + '-one', '.display');
          await js(`CH.sel = 'all'; V.view = 'waveform'; refreshUI(); $('chTrimBtn').click(); 1`); await sleep(900);
          await shot('chtrim-' + tag, '.display');
          await js(`$('chTrim').hidden = true; 1`);
          await shot('levels-' + tag, '.levels', 4);
          await shot('meters-' + tag, 'aside');
        }
        if (errs.length) console.log('ERRORI', lay, lang, errs.slice(0, 5));
        w.destroy();
      }
      // ---- plugin: finestra 860 x 560 (stereo e 5.1) e 1180 x 760, finestra Controller
      for (const [W, H, lay, name] of [[860, 560, 'stereo', 'plugin'], [860, 560, '5.1', 'plugin-51'], [1180, 760, 'stereo', 'plugin-large']]) {
        if (!want(name) && !want('controller')) continue;
        const { w, js, shot, errs } = await page(T, lang, { w: W, h: H, layout: lay, view: 'spectrogram', plugin: true });
        await shot(name);
        if (name === 'plugin-large') { await js(`showController(); 1`); await sleep(600); await shot('controller', '.ovl.controller .acard', 8); }
        if (errs.length) console.log('ERRORI plugin', lang, errs.slice(0, 5));
        w.destroy();
      }
    }
  } catch (e) { console.error('ERRORE', e); }
  console.log('FINE CATTURA');
  app.quit();
});
