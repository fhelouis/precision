// FCP PRECISION · prove dell'email obbligatoria lato app (app/account.js), senza chiamare il server vero:
// fetch finto che registra le richieste, cartella in $TMPDIR (FCP_PRECISION_DIR), FCP_REGISTER_URL di prova.
//   ELECTRON_RUN_AS_NODE=1 <Electron> tests/account_app_test.js     (oppure: make account-test)
'use strict';
const fs = require('fs'), path = require('path'), os = require('os');

const base = fs.mkdtempSync(path.join(process.env.TMPDIR || os.tmpdir(), 'precision-app-account-'));
const DIR = path.join(base, 'FCP PRECISION');
process.env.FCP_PRECISION_DIR = DIR;
process.env.FCP_REGISTER_URL = 'http://127.0.0.1:9/exec';
const A = require('../app/account.js');

let checks = 0, failures = 0;
const check = (c, msg) => { checks++; if (!c) { failures++; console.log('  FALLITO', msg); } };

function fakeFetch(reply, { fail = false, hang = false } = {}) {
  const calls = [];
  const f = (url, opt) => {
    calls.push({ url, opt });
    if (hang) return new Promise((res, rej) => opt.signal.addEventListener('abort', () => rej(new Error('aborted'))));
    if (fail) return Promise.reject(new Error('offline'));
    return Promise.resolve({ text: () => Promise.resolve(reply) });
  };
  f.calls = calls;
  return f;
}

(async () => {
  console.log('Validazione');
  for (const e of ['mario.rossi@example.com', 'a@b.co', 'nome+tag@sub.dominio.it']) check(A.validEmail(e), 'rifiutata ' + e);
  for (const e of ['', 'mario', 'mario@', '@example.com', 'mario@example', 'mario@.com', 'mario@example.', 'ma rio@example.com',
    'mario@@example.com', 'mario@exa@mple.com', 'mario@example.com\n', null, undefined]) check(!A.validEmail(e), 'accettata ' + JSON.stringify(e));
  check(A.normalize('  Mario.Rossi@Example.COM \n') === 'mario.rossi@example.com', 'normalizzazione');
  const id = A.newDeviceId();
  check(/^[a-z0-9]{8}$/.test(id) && A.newDeviceId() !== id, 'id installazione ' + id);
  check(A.osTag('darwin', 'arm64') === 'mac_arm64' && A.osTag('darwin', 'x64') === 'mac_x64' && A.osTag('win32', 'x64') === 'win' && A.osTag('linux', 'x64') === 'linux', 'osTag');
  check(A.sharedDir('/x') === DIR, 'FCP_PRECISION_DIR ignorata');
  delete process.env.FCP_PRECISION_DIR;
  check(A.sharedDir('/Users/u/Library/Application Support') === '/Users/u/Library/Application Support/FCP PRECISION', 'cartella condivisa');
  process.env.FCP_PRECISION_DIR = DIR;

  console.log('Corpo e risposte');
  const b = JSON.parse(A.registerBody({ email: 'a@b.co', device: 'ab12cd34', version: '1.1.0 (app)', os: 'mac_arm64', lang: 'it' }));
  check(JSON.stringify(Object.keys(b)) === JSON.stringify(['action', 'product', 'email', 'device', 'version', 'os', 'lang']), 'campi ' + Object.keys(b));
  check(b.action === 'register' && b.product === 'precision' && b.email === 'a@b.co' && b.device === 'ab12cd34' && b.version === '1.1.0 (app)' && b.os === 'mac_arm64' && b.lang === 'it', 'valori');
  check(JSON.parse(A.registerBody({ email: 'x', device: 'd', version: 'v', os: 'o', lang: 'fr' })).lang === 'en', 'lingua sconosciuta');
  check(A.parseReply('{"ok":true}') === 'ok' && A.parseReply('{"ok":false,"error":"invalid_email"}') === 'invalid_email', 'risposte');
  check(A.parseReply('<html>') === 'failed' && A.parseReply('') === 'failed' && A.parseReply('{"ok":false}') === 'failed', 'risposte sbagliate');
  check(A.registerUrl() === 'http://127.0.0.1:9/exec', 'FCP_REGISTER_URL ignorata');

  console.log('Invio e file condiviso');
  let f = fakeFetch('{"ok":true}');
  let r = await A.submit(DIR, 'non-una-email', { version: '1.1.0 (app)', lang: 'en', fetch: f });
  check(!r.ok && r.error === 'invalid_email' && f.calls.length === 0 && !fs.existsSync(A.accountFile(DIR)), 'email non valida');

  f = fakeFetch('{"ok":false,"error":"invalid_email"}');
  r = await A.submit(DIR, 'finta@example.com', { version: '1.1.0 (app)', lang: 'en', fetch: f });
  check(!r.ok && r.error === 'invalid_email' && A.load(DIR).email === '', 'invalid_email del server: ' + JSON.stringify(r));

  f = fakeFetch('{"ok":true}');
  r = await A.submit(DIR, ' Utente@Example.com ', { version: '1.1.0 (app)', lang: 'it', fetch: f });
  check(r.ok && !r.offline, 'registrazione ' + JSON.stringify(r));
  check(f.calls.length === 1 && f.calls[0].url === 'http://127.0.0.1:9/exec', 'URL');
  check(f.calls[0].opt.method === 'POST' && f.calls[0].opt.headers['Content-Type'] === 'text/plain;charset=utf-8', 'metodo e Content-Type');
  const sent = JSON.parse(f.calls[0].opt.body), d = A.load(DIR);
  check(d.email === 'utente@example.com' && d.registered && /^[a-z0-9]{8}$/.test(d.device), 'file ' + fs.readFileSync(A.accountFile(DIR), 'utf8'));
  check(sent.email === d.email && sent.device === d.device && sent.lang === 'it' && sent.version === '1.1.0 (app)' && sent.os === A.osTag(), 'corpo inviato ' + f.calls[0].opt.body);

  // offline: accettata, registered false; tempo scaduto: idem
  f = fakeFetch('', { fail: true });
  r = await A.submit(DIR, 'altra@example.com', { version: 'v', lang: 'en', fetch: f });
  check(r.ok && r.offline && A.load(DIR).email === 'altra@example.com' && !A.load(DIR).registered, 'offline ' + JSON.stringify(r));
  check(A.load(DIR).device === d.device, 'id cambiato');
  const t0 = Date.now();
  f = fakeFetch('', { hang: true });
  r = await A.submit(DIR, 'lenta@example.com', { version: 'v', lang: 'en', fetch: f, timeoutMs: 300 });
  check(r.ok && r.offline && Date.now() - t0 < 2000, 'tempo scaduto ' + (Date.now() - t0) + ' ms');

  console.log("All'avvio");
  // file scritto dal plugin (Account.cpp): stessi campi
  fs.writeFileSync(A.accountFile(DIR), '{"email":"plugin@example.com","device":"zz99yy88","registered":false}\n');
  fs.writeFileSync(path.join(DIR, 'prefs.json'), '{"lang":"it","guideDone":true}');
  f = fakeFetch('{"ok":true}');
  check(await A.registerSaved(DIR, { version: '1.1.0 (app)', fetch: f }) === 'ok', 'registrazione all\'avvio');
  const s2 = JSON.parse(f.calls[0].opt.body);
  check(s2.email === 'plugin@example.com' && s2.device === 'zz99yy88' && s2.lang === 'it' && A.load(DIR).registered, 'corpo all\'avvio ' + f.calls[0].opt.body);
  f = fakeFetch('', { fail: true });
  check(await A.registerSaved(DIR, { version: 'v', fetch: f }) === 'failed' && A.load(DIR).email === 'plugin@example.com', 'offline all\'avvio');
  f = fakeFetch('{"ok":false,"error":"invalid_email"}');
  check(await A.registerSaved(DIR, { version: 'v', fetch: f }) === 'invalid_email' && A.load(DIR).email === '' && A.load(DIR).device === 'zz99yy88', 'invalid_email all\'avvio');
  f = fakeFetch('{"ok":true}');
  check(await A.registerSaved(DIR, { version: 'v', fetch: f }) === 'none' && f.calls.length === 0, 'senza email: nessuna richiesta');
  fs.writeFileSync(A.accountFile(DIR), '{non json');
  check(A.load(DIR).email === '', 'file rovinato');

  console.log(`\n${failures ? 'FALLITO' : 'PASS'}: ${checks} prove, ${failures} fallite`);
  process.exit(failures ? 1 : 0);
})();
