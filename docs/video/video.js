// FCP PRECISION 1.6.0 · video di presentazione EN e IT (1920 x 1080, H.264, 25 fps, senza voce e senza musica)
// L'interfaccia e' quella vera (app/ui) con il servizio finto del manuale (docs/manuale/mock.js, via cattura.js):
// ogni scena prepara la finestra, mette una didascalia nella lingua del video e un riquadro sul punto mostrato,
// poi cattura i fotogrammi in tempo reale (misuratori, sonogramma e avanzamento si muovono davvero) e li passa a FFmpeg.
// Uscita: docs/video/FCP-PRECISION-1.6-<EN|IT>.mp4 e il poster FCP-PRECISION-1.6-<EN|IT>.jpg
// Uso (dalla cartella PRECISION):
//   ../VIXER/FCP-VIXER-app/node_modules/electron/dist/Electron.app/Contents/MacOS/Electron docs/video/video.js [en] [it]
// FFmpeg: variabile FFMPEG, altrimenti quello di VIXER (vendor/ffmpeg/darwin-arm64/ffmpeg) o "ffmpeg" nel PATH.
const { app, BrowserWindow } = require('electron'); const fs = require('fs'), path = require('path'), cp = require('child_process');
app.commandLine.appendSwitch('force-device-scale-factor', '1');
global.__PRECISION_VIDEO = true;
const UIM = require('../manuale/cattura.js');
const { buildUi, page, sleep } = UIM;
const D = __dirname, R = path.join(D, '..', '..');
const W = 1920, H = 1080, FPS = 25;
const LANGS = process.argv.slice(2).filter(a => /^(en|it)$/.test(a)); if (!LANGS.length) LANGS.push('en', 'it');
const FF = [process.env.FFMPEG, path.join(R, '..', 'VIXER', 'FCP-VIXER-app', 'vendor', 'ffmpeg', 'darwin-arm64', 'ffmpeg'),
  path.join(R, '..', '..', '..', 'VIXER', 'FCP-VIXER-app', 'vendor', 'ffmpeg', 'darwin-arm64', 'ffmpeg')].find(f => f && fs.existsSync(f)) || 'ffmpeg';
const LOGO = [path.join(R, '..', 'VIXER', 'brand', 'precision', 'precision-logo-dark.svg'), path.join(R, '..', '..', '..', 'VIXER', 'brand', 'precision', 'precision-logo-dark.svg')].find(f => fs.existsSync(f));

// ---- testi: [inglese, italiano]. Nei testi italiani i nomi di moduli e comandi restano in inglese come nell'interfaccia.
const TXT = {
  title: ['Mastering app, AU / VST3 plug-in and PRECISION Suite', 'App di mastering, plugin AU / VST3 e PRECISION Suite'],
  titleSub: ['Version 1.6.0 · free and open source (GNU AGPL-3.0)', 'Versione 1.6.0 · libero e open source (GNU AGPL-3.0)'],
  open: ['Open a track (or drag it into the window): mono, stereo or multichannel up to 7.1.4.', 'Apri un brano (o trascinalo nella finestra): mono, stereo o multicanale fino al 7.1.4.'],
  window: ['One window: display, module chain, Assistant and, on the right, meters and analysis.', 'Una sola finestra: display, catena dei moduli, Assistente e, a destra, misuratori e analisi.'],
  genre: ['The Assistant recognises the genre with the YAMNet model. Choose a target and a true peak ceiling.', "L'Assistente riconosce il genere con il modello YAMNet. Scegli l'obiettivo e il ceiling true peak."],
  analyse: ['Press Analyse and master: analysis, machine learning, voice protection and final render.', 'Premi Analizza e masterizza: analisi, machine learning, protezione della voce e render finale.'],
  notes: ['Every decision is explained in a note: gain staging, EQ, Glue, colour, clipper, limiter.', 'Ogni decisione è spiegata in una nota: gain staging, EQ, Glue, colore, clipper, limiter.'],
  compare: ['Compare honestly: MASTER / ORIGINAL with the B key, and Level match at the same loudness.', 'Confronta con onestà: MASTER / ORIGINALE con il tasto B, e Level match allo stesso loudness.'],
  views: ['Six views (keys 1-6): Spectrogram, Waveform, Sonogram, Spectrum, Loudness, Stereo.', 'Sei viste (tasti 1-6): Spectrogram, Waveform, Sonogram, Spectrum, Loudness, Stereo.'],
  chain: ['The chain: every module is a hardware-style panel. Drag the tiles to change the order.', 'La catena: ogni modulo è un pannello in stile hardware. Trascina le schede per cambiare ordine.'],
  input: ['Input: gain, polarity, HPF / LPF and a preamp with six characters, drive and mix.', 'Input: gain, polarità, HPF / LPF e un preamp con sei caratteri, drive e mix.'],
  peq: ['Passive EQ: five sections with stepped frequencies, Stereo or Dual mono.', 'Passive EQ: cinque sezioni con frequenze a scatti, Stereo o Dual mono.'],
  deess: ['De-esser v3: reduces only harsh esses, leaves hi-hats, cymbals and air alone.', 'De-esser v3: riduce solo le S aspre, lascia stare hi-hat, piatti e aria.'],
  glue: ['Glue: a console bus compressor with stepped controls and a needle VU.', 'Glue: un compressore da bus in stile console, con comandi a scatti e VU ad ago.'],
  sat: ['Saturation: five analogue styles, alias-free and level-compensated.', 'Saturation: cinque stili analogici, senza aliasing e a livello compensato.'],
  lim: ['Limiter: true peak maximizer, always the last stage, linked on every channel.', 'Limiter: maximizer true peak, sempre l\'ultimo stadio, collegato su tutti i canali.'],
  inst: ['+ Module: up to three instances of every optional module, each with its own controls.', '+ Modulo: fino a tre istanze di ogni modulo facoltativo, ognuna con i suoi comandi.'],
  meters: ['Meters: true peak, EBU R128 loudness, LRA, PLR, correlation, tonal balance.', 'Misuratori: true peak, loudness EBU R128, LRA, PLR, correlazione, bilanciamento tonale.'],
  export: ['Export: WAV 24 / 16 / 32 float, sample rate conversion and dither.', 'Esporta: WAV 24 / 16 / 32 float, conversione di frequenza e dither.'],
  multi: ['Multichannel: quad, 5.1, 7.1 and 7.1.4, one labelled lane per channel.', 'Multicanale: quad, 5.1, 7.1 e 7.1.4, una corsia per canale con la sua etichetta.'],
  trims: ['Channel trims and LFE option. One true peak limiter is linked across all channels.', 'Trim dei canali e opzione LFE. Un solo limiter true peak è collegato su tutti i canali.'],
  levels: ['LEVELS: one bar per channel. Loudness follows ITU-R BS.1770-4.', 'Livelli: una barra per canale. Il loudness segue ITU-R BS.1770-4.'],
  m714: ['7.1.4: twelve channels, live sonogram for every channel.', '7.1.4: dodici canali, sonogramma dal vivo per ogni canale.'],
  plugin: ['In your DAW: the same window as an AU / VST3 plug-in. Press Listen while the DAW plays.', 'Nella DAW: la stessa finestra come plugin AU / VST3. Premi Ascolta mentre la DAW suona.'],
  suiteT: ['PRECISION Suite', 'PRECISION Suite'],
  suite: ['Every module is also a separate plug-in, plus PRECISION Meter and six viewers. AU and VST3 for macOS, every channel format up to 7.1.4, in the same installer.',
    'Ogni modulo è anche un plugin separato, più PRECISION Meter e sei visualizzatori. AU e VST3 per macOS, tutti i formati di canale fino al 7.1.4, nello stesso installer.'],
  endT: ['FCP PRECISION 1.6.0', 'FCP PRECISION 1.6.0'],
  end: ['Download it free with FCP Factory · felicianochiriaco.it · manual and quick guide included', 'Scaricalo gratis con FCP Factory · felicianochiriaco.it · manuale e guida rapida inclusi'],
};
const SUITE = ['Input', 'M/S EQ', 'Equalizer', 'Passive EQ', 'De-esser', 'Dynamics', 'Colour Compressor', 'Transient', 'Saturator', 'Stereo', 'Clipper', 'Glue Compressor', 'Limiter', 'Meter', 'Spectrum', 'Spectrogram', 'Sonogram', 'Waveform', 'Loudness', 'Stereo Scope'];

// ---- livello sopra l'interfaccia: didascalia, riquadro di evidenza, cartello a tutto schermo
const OVERLAY = `(() => { if (window.__vo) return 1;
  const cap = document.createElement('div'); cap.id = '__vcap';
  Object.assign(cap.style, { position: 'fixed', left: '50%', bottom: '38px', transform: 'translateX(-50%)', maxWidth: '1500px', padding: '18px 34px', zIndex: 2147483646,
    background: 'rgba(12,14,18,0.92)', color: '#f3eee4', font: '600 30px/1.35 Inter, -apple-system, "Helvetica Neue", Arial, sans-serif', borderLeft: '6px solid #f0b545',
    borderRadius: '10px', boxShadow: '0 10px 40px rgba(0,0,0,0.6)', textAlign: 'left', opacity: 0, transition: 'opacity 350ms', pointerEvents: 'none' });
  const hl = document.createElement('div'); hl.id = '__vhl';
  Object.assign(hl.style, { position: 'fixed', zIndex: 2147483645, border: '4px solid #f0b545', borderRadius: '10px', boxShadow: '0 0 0 9999px rgba(0,0,0,0.38), 0 0 28px rgba(240,181,69,0.9)',
    opacity: 0, transition: 'all 450ms ease', pointerEvents: 'none' });
  const card = document.createElement('div'); card.id = '__vcard';
  Object.assign(card.style, { position: 'fixed', inset: 0, zIndex: 2147483647, display: 'none', alignItems: 'center', justifyContent: 'center', flexDirection: 'column',
    background: 'radial-gradient(ellipse at center, rgba(28,32,40,0.97), rgba(8,9,12,0.99))', color: '#f3eee4', font: '400 28px/1.4 Inter, -apple-system, Arial, sans-serif', textAlign: 'center' });
  document.body.append(hl, cap, card); window.__vo = 1; return 1; })()`;
const setCap = t => `(() => { const c = document.getElementById('__vcap'); c.textContent = ${JSON.stringify(t || '')}; c.style.opacity = ${t ? 1 : 0}; return 1; })()`;
const setHl = sel => `(() => { const h = document.getElementById('__vhl'); const sels = ${JSON.stringify([].concat(sel || []))};
  const els = sels.map(s => document.querySelector(s)).filter(e => e && e.getBoundingClientRect().width); if (!els.length) { h.style.opacity = 0; const c0 = document.getElementById('__vcap'); c0.style.top = 'auto'; c0.style.bottom = '38px'; return 0; }
  let l = 1e9, t = 1e9, r = -1e9, b = -1e9; for (const e of els) { const q = e.getBoundingClientRect(); l = Math.min(l, q.left); t = Math.min(t, q.top); r = Math.max(r, q.right); b = Math.max(b, q.bottom); }
  const p = 6; l = Math.max(2, l - p); t = Math.max(2, t - p); r = Math.min(innerWidth - 2, r + p); b = Math.min(innerHeight - 2, b + p);
  Object.assign(h.style, { left: l + 'px', top: t + 'px', width: (r - l) + 'px', height: (b - t) + 'px', opacity: 1 });
  const c = document.getElementById('__vcap'); if ((t + b) / 2 > innerHeight * 0.55) { c.style.bottom = 'auto'; c.style.top = '38px'; } else { c.style.top = 'auto'; c.style.bottom = '38px'; }
  return 1; })()`;
const setCard = html => `(() => { const c = document.getElementById('__vcard'); if (${JSON.stringify(html)}) { c.innerHTML = ${JSON.stringify(html || '')}; c.style.display = 'flex'; } else c.style.display = 'none'; return 1; })()`;

function logoSvg() {
  if (!LOGO) return '<div style="font:700 96px Raleway, Inter, Arial;letter-spacing:6px">PRECISION</div>';
  return fs.readFileSync(LOGO, 'utf8').replace(/<rect width="100%" height="100%"[^>]*\/>/, '').replace(/ width="\d+" height="\d+"/, ' style="width:760px;height:auto"');
}
const cardTitle = (L, a, b) => `<div>${logoSvg()}</div><div style="margin-top:34px;font:600 40px Inter, Arial">${a}</div><div style="margin-top:14px;color:#c9b38a">${b}</div>`;
const cardSuite = (L) => `<div style="font:700 64px Inter, Arial;letter-spacing:3px;color:#f0b545">${TXT.suiteT[L]}</div>
  <div style="margin:26px auto 0;max-width:1400px;font:400 30px/1.45 Inter, Arial">${TXT.suite[L]}</div>
  <div style="margin:44px auto 0;max-width:1500px;display:flex;flex-wrap:wrap;gap:12px;justify-content:center">${SUITE.map((n, i) =>
    `<span style="padding:10px 18px;border-radius:8px;font:600 24px Inter, Arial;background:${i < 13 ? '#2b3240' : i === 13 ? '#4a3a1c' : '#1f3346'};border:1px solid #475166">PRECISION ${n}</span>`).join('')}</div>`;

// ---- registrazione: fotogrammi in tempo reale verso FFmpeg
async function record(L, out) {
  const T = buildUi();
  const ff = cp.spawn(FF, ['-y', '-loglevel', 'error', '-f', 'image2pipe', '-framerate', String(FPS), '-c:v', 'mjpeg', '-i', '-',
    '-vf', 'scale=in_range=pc:out_range=tv,format=yuv420p', '-color_range', 'tv', '-c:v', 'libx264', '-preset', 'medium', '-crf', '18', '-pix_fmt', 'yuv420p', '-r', String(FPS), '-movflags', '+faststart', out], { stdio: ['pipe', 'inherit', 'inherit'] });
  const done = new Promise(r => ff.on('close', r));
  let frames = 0, poster = null;
  const write = buf => new Promise(r => { if (!ff.stdin.write(buf)) ff.stdin.once('drain', r); else r(); });
  // una scena: dur secondi, catturati in tempo reale; ogni fotogramma ripetuto finche' l'orologio arriva al successivo
  async function scene(w, js, dur, opts = {}) {
    await js(OVERLAY); await js(setCard(opts.card || '')); await js(setCap(opts.card ? '' : opts.cap)); await js(setHl(opts.hl));
    const t0 = Date.now(), steps = (opts.steps || []).slice().sort((a, b) => a.at - b.at); let n = 0, last = null;
    await sleep(120);
    while (true) {
      const el = (Date.now() - t0) / 1000; if (el >= dur) break;
      while (steps.length && steps[0].at <= el) { const s = steps.shift(); await s.run(); }
      const img = await w.webContents.capturePage({ x: 0, y: 0, width: W, height: H });
      last = img.resize({ width: W, height: H }).toJPEG(92);
      if (opts.poster && !poster) poster = last;
      const target = Math.min(Math.round(dur * FPS), Math.floor(((Date.now() - t0) / 1000) * FPS) + 1);
      while (n < target) { await write(last); n++; frames++; }
    }
    while (n < Math.round(dur * FPS)) { await write(last); n++; frames++; }
  }
  const open = async (o) => { const r = await page(T, L, Object.assign({ w: W, h: H, view: 'spectrogram' }, o)); r.w.webContents.setZoomFactor(1); await sleep(800); return r; };
  const li = L === 'en' ? 0 : 1, t = k => TXT[k][li];

  // 1 · app, brano stereo
  {
    const { w, js } = await open({ layout: 'stereo' });
    await js(`(() => { S.notes = []; S.after = null; refreshUI(); return 1; })()`);
    await scene(w, js, 6, { card: cardTitle(li, t('title'), t('titleSub')), poster: true });
    await scene(w, js, 9, { cap: t('open'), hl: '#btnOpen' });
    await scene(w, js, 9, { cap: t('window'), hl: null });
    await scene(w, js, 10, { cap: t('genre'), hl: '#panel' });
    // Analizza e masterizza: avanzamento finto con le fasi vere dell'interfaccia
    const notes = JSON.stringify(UIM.NOTES);
    const prog = [];
    for (let i = 0; i <= 20; i++) prog.push({ at: 1 + i * 0.55, run: () => js(`(() => { __emit({ type: 'busy', what: 'auto', on: true }); __emit({ type: 'progress', task: 'auto', value: ${i / 20} }); return 1; })()`) });
    prog.push({ at: 12.6, run: () => js(`(() => { __emit({ type: 'busy', what: 'auto', on: false }); __emit({ type: 'notes', notes: ${notes}, detectedStyle: 'rap' }); refreshUI(); return 1; })()`) });
    await scene(w, js, 13.5, { cap: t('analyse'), hl: '#btnAuto', steps: prog });
    await scene(w, js, 9, { cap: t('notes'), hl: '#notes', steps: [{ at: 0, run: () => js(`(() => { const a = S.before; S.after = Object.assign({}, a, { integratedLufs: -9.1, shortTermMaxLufs: -7.6, truePeakDb: -1.0, lra: 5.2, plr: 8.1, correlation: 0.62, sideToMidDb: -10.2 }); refreshUI(); return 1; })()`) }] });
    const ab = (by, m) => () => js(`(() => { __emit({ type: 'state', playing: true, bypass: ${by}, match: ${m}, t: S.t || 20 }); const c = $('match'); if (c.checked !== ${m}) { c.checked = ${m}; c.dispatchEvent(new Event('change')); } refreshUI(); return 1; })()`);
    await scene(w, js, 10, { cap: t('compare'), hl: ['#ab', '#match'], steps: [{ at: 2, run: ab(true, false) }, { at: 4, run: ab(false, false) }, { at: 6, run: ab(false, true) }, { at: 9.5, run: ab(false, false) }] });
    const views = ['spectrogram', 'waveform', 'sonogram', 'spectrum', 'loudness', 'stereo'];
    await scene(w, js, 18, { cap: t('views'), hl: '.display', steps: views.map((v, i) => ({ at: i * 3, run: () => js(`V.view = ${JSON.stringify(v)}; refreshUI(); 1`) })) });
    await js(`V.view = 'spectrogram'; refreshUI(); 1`);
    await scene(w, js, 7, { cap: t('chain'), hl: '#chain' });
    for (const [m, k] of [['input', 'input'], ['peq', 'peq'], ['deess', 'deess'], ['glue', 'glue'], ['sat', 'sat'], ['lim', 'lim']]) {
      await js(`selectMod(${JSON.stringify(m)}); refreshUI(); 1`); await sleep(500);
      await scene(w, js, 6, { cap: t(k), hl: '#panel' });
    }
    // istanze: menu + Module e catena piena
    await js(`(() => { selectMod('eq'); refreshUI(); $('btnAddMod').click(); return 1; })()`); await sleep(500);
    await scene(w, js, 5, { cap: t('inst'), hl: '#modMenu', steps: [{ at: 4.6, run: () => js(`$('modMenu').hidden = true; 1`) }] });
    await js(`(() => { for (const m of INST.ORDER) setParam(m + 'On', 1); selectMod('deess2'); refreshUI(); return 1; })()`); await sleep(900);
    await scene(w, js, 6, { cap: t('inst'), hl: '#chain' });
    await js(`(() => { for (const m of INST.ORDER) setParam(m + 'On', 0); selectMod('assist'); refreshUI(); return 1; })()`); await sleep(600);
    await scene(w, js, 8, { cap: t('meters'), hl: ['.levels', '#balance'] });
    await scene(w, js, 7, { cap: t('export'), hl: ['#expTitle', '#ditherMode'] });
    w.destroy();
  }
  // 2 · brano 5.1 e 7.1.4
  {
    const { w, js } = await open({ layout: '5.1', view: 'waveform' });
    await scene(w, js, 9, { cap: t('multi'), hl: '.display' });
    await js(`$('chTrimBtn').click(); 1`); await sleep(400);
    await scene(w, js, 8, { cap: t('trims'), hl: '#chTrim' });
    await js(`$('chTrim').hidden = true; V.view = 'spectrum'; refreshUI(); 1`);
    await scene(w, js, 8, { cap: t('levels'), hl: '.levels' });
    w.destroy();
  }
  {
    const { w, js } = await open({ layout: '7.1.4', view: 'sonogram' });
    await sleep(2500);
    await scene(w, js, 8, { cap: t('m714'), hl: null });
    w.destroy();
  }
  // 3 · plugin nella DAW, Suite, chiusura
  {
    const { w, js } = await open({ layout: 'stereo', plugin: true });
    await scene(w, js, 9, { cap: t('plugin'), hl: '#btnLearn' });
    await scene(w, js, 12, { card: cardSuite(li) });
    await scene(w, js, 7, { card: cardTitle(li, t('endT'), t('end')) });
    w.destroy();
  }
  ff.stdin.end(); await done;
  if (poster) fs.writeFileSync(out.replace(/\.mp4$/, '.jpg'), poster);
  return frames / FPS;
}

app.on('window-all-closed', () => {});
app.whenReady().then(async () => {
  try {
    for (const L of LANGS) {
      const out = path.join(D, `FCP-PRECISION-1.6-${L.toUpperCase()}.mp4`);
      const s = await record(L, out); console.log('video', path.basename(out), s.toFixed(1), 's');
    }
  } catch (e) { console.error('ERRORE', e); }
  console.log('FINE VIDEO'); app.quit();
});
