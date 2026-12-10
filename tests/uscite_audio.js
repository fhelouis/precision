// FCP PRECISION · prova: scelta dell'uscita audio di precisiond (04/12/2026).
// Elenca i dispositivi, suona un brano su ognuno (il tempo deve avanzare), prova un dispositivo che non esiste
// (deve tornare all'uscita predefinita) e il ritorno al predefinito. Serve un Mac con l'audio vero (fuori dalla sandbox).
// Uso (dalla cartella PRECISION):
//   ELECTRON_RUN_AS_NODE=1 ../VIXER/FCP-VIXER-app/node_modules/electron/dist/Electron.app/Contents/MacOS/Electron tests/uscite_audio.js
const { spawn } = require('child_process'); const path = require('path');
const R = path.join(__dirname, '..'), WAV = path.join(R, 'build', 'harness', 'test-song.wav');
const p = spawn(path.join(R, 'build', process.platform === 'win32' ? 'precisiond.exe' : 'precisiond'), [], { stdio: ['pipe', 'pipe', 'inherit'] });
let buf = '', waiters = [];
p.stdout.on('data', d => { buf += d; let i; while ((i = buf.indexOf('\n')) >= 0) { const l = buf.slice(0, i); buf = buf.slice(i + 1);
  let ev; try { ev = JSON.parse(l); } catch (e) { continue; } waiters = waiters.filter(w => !(w.f(ev) && (w.r(ev), true))); } });
const send = c => p.stdin.write(JSON.stringify(c) + '\n');
const wait = (f, ms = 8000) => new Promise((r, j) => { const t = setTimeout(() => j(new Error('timeout')), ms); waiters.push({ f, r: e => { clearTimeout(t); r(e); } }); });
const sleep = ms => new Promise(r => setTimeout(r, ms));
(async () => {
  let fail = 0; const ok = (c, m) => { console.log(c ? 'OK  ' : 'NO  ', m); if (!c) fail++; };
  try {
    send({ cmd: 'devices' }); const d = await wait(e => e.type === 'devices');
    console.log('driver:', d.drivers.map(x => x.name).join(', '), '| dispositivi:', d.devices.map(x => x.name + (x.default ? ' (predefinito)' : '')).join(' · '));
    ok(d.devices.length >= 2, 'almeno 2 uscite (' + d.devices.length + ')');
    send({ cmd: 'load', path: WAV }); await wait(e => e.type === 'loaded', 30000);
    for (const dev of d.devices) {
      send({ cmd: 'setDevice', driver: d.driver, id: dev.id }); const a = await wait(e => e.type === 'audio');
      ok(a.ok && a.device === dev.name && !a.fallback, 'aperta "' + dev.name + '" → "' + a.device + '"');
      send({ cmd: 'seek', t: 0 }); send({ cmd: 'play' });
      const m = await wait(e => e.type === 'meters' && e.t > 0.4, 6000).catch(() => null);
      ok(!!m, '  suona (il tempo avanza)'); send({ cmd: 'pause' }); await sleep(200);
    }
    send({ cmd: 'setDevice', driver: d.driver, id: 'non-esiste-123' }); const f = await wait(e => e.type === 'audio');
    ok(f.ok && f.fallback, 'dispositivo che non c\'è → predefinito (' + f.device + ', fallback ' + f.fallback + ')');
    send({ cmd: 'setDevice', driver: '', id: '' }); const g = await wait(e => e.type === 'audio');
    const def = d.devices.find(x => x.default);
    ok(g.ok && !g.fallback && (!def || g.device === def.name), 'ritorno al predefinito (' + g.device + ')');
  } catch (e) { fail++; console.log('ERRORE', e.message); }
  console.log('RISULTATO', fail ? 'NO (' + fail + ')' : 'OK'); send({ cmd: 'quit' }); setTimeout(() => process.exit(fail ? 1 : 0), 300);
})();
