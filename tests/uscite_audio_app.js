// FCP PRECISION · prova dell'app vera: menu "Audio output" (04/12/2026).
// Apre il menu dalla pastiglia del dispositivo, sceglie un'altra uscita, controlla che il servizio suoni lì, chiude e
// riapre l'app: la scelta deve tornare da sola. Indirizzo di prova, nessuna chiamata ai server veri. Serve l'audio vero.
//   ELECTRON_RUN_AS_NODE=1 <Electron> tests/uscite_audio_app.js
const { _electron } = require('../../VIXER/FCP-VIXER-app/test/node_modules/playwright-core');
const fs = require('fs'), path = require('path'), os = require('os');
const R = path.join(__dirname, '..'), E = path.join(R, '..', 'VIXER/FCP-VIXER-app/node_modules/electron/dist/Electron.app/Contents/MacOS/Electron');
const T = fs.mkdtempSync(path.join(process.env.TMPDIR || os.tmpdir(), 'precision-ao-')), SH = path.join(T, 'shared'), UD = path.join(T, 'ud'), OUT = path.join(R, 'build', 'uscite-audio');
fs.mkdirSync(SH, { recursive: true }); fs.mkdirSync(OUT, { recursive: true });
fs.writeFileSync(path.join(SH, 'account.json'), JSON.stringify({ email: 'demo@example.com', device: 'abcd1234', registered: true }));
const env = { ...process.env, ELECTRON_RUN_AS_NODE: '', FCP_PRECISION_DIR: SH, PRECISION_USERDATA: UD, FCP_REGISTER_URL: 'http://127.0.0.1:9/exec',
  FCP_LICENSE_URL: 'http://127.0.0.1:9/exec', FCP_MSG_URL: 'http://127.0.0.1:9/m.json', FCP_NONAG: '1', FCP_NOMSG: '1' };
// la pagina ha una CSP senza 'unsafe-eval': niente waitForFunction, si interroga con evaluate
async function until(w, fn, arg, o) { const end = Date.now() + ((o && o.timeout) || 8000); for (;;) { if (await w.evaluate(fn, arg).catch(() => false)) return true; if (Date.now() > end) throw new Error('attesa scaduta'); await new Promise(r => setTimeout(r, 150)); } }
let fail = 0; const ok = (c, m) => { console.log(c ? 'OK  ' : 'NO  ', m); if (!c) fail++; };
async function start() {
  const app = await _electron.launch({ executablePath: E, args: [path.join(R, 'app')], env });
  const w = await app.firstWindow(); await until(w, () => { const p = document.getElementById('pDev'); return p && /♪|audio/.test(p.textContent) && p.textContent !== 'audio…'; }, null, { timeout: 20000 });
  await w.waitForTimeout(1200);  // la guida del primo avvio compare dopo 300 ms: si chiude
  await w.evaluate(() => document.querySelectorAll('.ovl').forEach(o => o.remove()));
  return { app, w };
}
(async () => {
  try {
    let { app, w } = await start();
    const first = (await w.textContent('#pDev')).replace('♪ ', '');
    await w.click('#pDev'); await until(w, () => document.querySelectorAll('.aocard .dev option').length > 1, null, { timeout: 8000 });
    const opts = await w.$$eval('.aocard .dev option', os => os.map(o => ({ v: o.value, t: o.textContent })));
    console.log('elenco:', opts.map(o => o.t).join(' · '));
    ok(opts[0].v === '' && opts.length >= 3, 'menu con "System default" e almeno 2 uscite');
    ok(await w.isHidden('.aocard .aodrv'), 'sul Mac la riga Driver è nascosta (solo Core Audio)');
    const pick = opts.find(o => o.v && o.t !== first) || opts[1];
    await w.selectOption('.aocard .dev', pick.v);
    await until(w, n => document.getElementById('pDev').textContent === '♪ ' + n, pick.t, { timeout: 8000 });
    ok(true, 'scelta "' + pick.t + '": la pastiglia la mostra');
    await w.evaluate(() => document.querySelectorAll('.ovl:not(.audioout)').forEach(o => o.remove())); await w.waitForTimeout(200); await w.screenshot({ path: path.join(OUT, 'menu-en.png') });
    await w.selectOption('#lang', 'it'); await w.waitForTimeout(300); await w.click('.aocard .x'); await w.click('#pDev');
    await until(w, () => document.querySelectorAll('.aocard .dev option').length > 1, null, { timeout: 8000 });
    const h = await w.textContent('.aocard h2'), d0 = await w.textContent('.aocard .dev option'), msg = await w.textContent('.aocard .aomsg');
    ok(h === 'Uscita audio' && /^Predefinita del sistema/.test(d0) && /^Suona su: /.test(msg), 'in italiano: "' + h + '", "' + d0 + '", "' + msg + '"');
    ok(await w.$eval('.aocard .dev', s => s.value) === pick.v, 'il menu mostra la scelta attuale');
    await w.evaluate(() => document.querySelectorAll('.ovl:not(.audioout)').forEach(o => o.remove())); await w.waitForTimeout(200); await w.screenshot({ path: path.join(OUT, 'menu-it.png') });
    await w.waitForTimeout(600); await app.close();
    const st = JSON.parse(fs.readFileSync(path.join(UD, 'settings.json'), 'utf8'));
    ok(st.audioOut && st.audioOut.id === pick.v, 'salvata in settings.json');
    ({ app, w } = await start());
    await until(w, n => document.getElementById('pDev').textContent === '♪ ' + n, pick.t, { timeout: 10000 }).then(() => ok(true, 'al riavvio torna "' + pick.t + '"'), () => ok(false, 'al riavvio non torna la scelta'));
    await w.click('#pDev'); await until(w, () => document.querySelectorAll('.aocard .dev option').length > 1, null, { timeout: 8000 });
    await w.selectOption('.aocard .dev', '');
    await until(w, n => document.getElementById('pDev').textContent !== '♪ ' + n, pick.t, { timeout: 8000 }).catch(() => {});
    ok((await w.textContent('#pDev')) === '♪ ' + first || pick.t === first, 'di nuovo "Predefinita del sistema" → ' + (await w.textContent('#pDev')));
    await w.waitForTimeout(600); await app.close();
  } catch (e) { fail++; console.log('ERRORE', String(e && e.stack || e).slice(0, 500)); }
  console.log('RISULTATO', fail ? 'NO (' + fail + ')' : 'OK'); process.exit(fail ? 1 : 0);
})();
