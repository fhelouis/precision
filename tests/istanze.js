// FCP PRECISION 1.6 · prova dell'interfaccia delle istanze 2 e 3 (app/ui/instances.js, docs/beta/ISTANZE.md):
// dal menu "+ Module" aggiunge Passive EQ 2 e 3 e De-esser 2, controlla schede, ordine, pannelli e parametri;
// dal 08/12/2026 i pannelli delle istanze sono quelli hardware dell'istanza 1: targhetta "De-esser 2", ogni controllo
// ([data-param]) mosso come farebbe l'utente manda solo parametri dell'istanza, i meter leggono i suoi slot di S.dyn;
// confronta la codifica dell'ordine in JS con vettori calcolati dal motore (encodeChain di engine/src/Params.cpp).
// Uso (dalla cartella PRECISION): ../VIXER/FCP-VIXER-app/node_modules/electron/dist/Electron.app/Contents/MacOS/Electron tests/istanze.js
const { app, BrowserWindow } = require('electron'); const fs = require('fs'), path = require('path'), os = require('os');
const R = path.join(__dirname, '..'), UI = path.join(R, 'app', 'ui'), D = path.join(R, 'docs', 'manuale');
const { PRONTA } = require('./gui-controlli');
const sleep = ms => new Promise(r => setTimeout(r, ms));
function table() {
  const src = fs.readFileSync(path.join(R, 'engine', 'src', 'Params.cpp'), 'utf8'), out = [];
  const re = /^\s*P\((\w+),\s*"((?:[^"\\]|\\.)*)",\s*"((?:[^"\\]|\\.)*)",\s*"([^"]*)",\s*([-\w.]+),\s*([-\w.]+),\s*([-\w.]+)\)/gm;
  let m; while ((m = re.exec(src))) { const n = v => v === 'kMaxChainOrder' ? 40320 * 9 - 1 : Number(v);
    out.push({ id: m[1], it: m[2], en: m[3], unit: m[4], min: n(m[5]), max: n(m[6]), default: n(m[7]) }); }
  return out;
}
// vettori del motore: ordine dei 25 moduli -> chainOrder, peqPos, colorPos, deess2Pos ... color3Pos
const VEC = [{"order":["ms","eq","deess","comp","trans","sat","width","clip","glue","peq","color","deess2","trans2","sat2","clip2","glue2","peq2","color2","deess3","trans3","sat3","clip3","glue3","peq3","color3"],"p":{"chainOrder":0,"peqPos":9,"colorPos":10,"deess2Pos":11,"trans2Pos":12,"sat2Pos":13,"clip2Pos":14,"glue2Pos":15,"peq2Pos":16,"color2Pos":17,"deess3Pos":18,"trans3Pos":19,"sat3Pos":20,"clip3Pos":21,"glue3Pos":22,"peq3Pos":23,"color3Pos":24}},{"order":["glue2","sat","color3","width","peq3","trans2","sat3","ms","glue3","trans3","comp","peq","deess2","eq","deess3","clip","trans","clip3","clip2","glue","sat2","peq2","color","color2","deess"],"p":{"chainOrder":69173,"peqPos":4,"colorPos":9,"deess2Pos":5,"trans2Pos":2,"sat2Pos":11,"clip2Pos":10,"glue2Pos":0,"peq2Pos":14,"color2Pos":16,"deess3Pos":9,"trans3Pos":5,"sat3Pos":4,"clip3Pos":14,"glue3Pos":6,"peq3Pos":3,"color3Pos":2}},{"order":["sat","color3","peq3","trans3","trans","clip","glue2","clip3","clip2","sat2","eq","sat3","comp","peq2","color2","deess","trans2","glue","peq","deess3","deess2","width","ms","glue3","color"],"p":{"chainOrder":109359,"peqPos":7,"colorPos":10,"deess2Pos":8,"trans2Pos":6,"sat2Pos":3,"clip2Pos":3,"glue2Pos":3,"peq2Pos":8,"color2Pos":9,"deess3Pos":14,"trans3Pos":1,"sat3Pos":8,"clip3Pos":5,"glue3Pos":21,"peq3Pos":1,"color3Pos":1}},{"order":["clip","color3","trans2","deess","ms","sat","sat2","trans","comp","glue","deess2","clip2","peq3","eq","glue2","deess3","sat3","peq2","trans3","glue3","clip3","color","peq","width","color2"],"p":{"chainOrder":117446,"peqPos":8,"colorPos":8,"deess2Pos":7,"trans2Pos":1,"sat2Pos":5,"clip2Pos":10,"glue2Pos":12,"peq2Pos":13,"color2Pos":17,"deess3Pos":13,"trans3Pos":15,"sat3Pos":14,"clip3Pos":17,"glue3Pos":17,"peq3Pos":11,"color3Pos":1}},{"order":["color2","comp","clip3","deess","glue3","glue","ms","trans","color3","eq","peq3","clip","peq","deess2","width","trans3","trans2","peq2","clip2","sat2","sat3","deess3","glue2","color","sat"],"p":{"chainOrder":258509,"peqPos":7,"colorPos":9,"deess2Pos":8,"trans2Pos":10,"sat2Pos":11,"clip2Pos":11,"glue2Pos":13,"peq2Pos":11,"color2Pos":0,"deess3Pos":15,"trans3Pos":11,"sat3Pos":16,"clip3Pos":2,"glue3Pos":4,"peq3Pos":9,"color3Pos":8}},{"order":["glue3","trans2","color2","peq2","ms","eq","peq","trans3","sat3","color3","peq3","clip","deess3","deess2","sat2","clip3","glue2","comp","deess","glue","trans","width","color","clip2","sat"],"p":{"chainOrder":121585,"peqPos":2,"colorPos":9,"deess2Pos":4,"trans2Pos":0,"sat2Pos":6,"clip2Pos":13,"glue2Pos":7,"peq2Pos":1,"color2Pos":1,"deess3Pos":7,"trans3Pos":6,"sat3Pos":7,"clip3Pos":12,"glue3Pos":0,"peq3Pos":9,"color3Pos":9}}];
app.on('window-all-closed', () => {});
app.whenReady().then(async () => {
  let fail = 0;
  try {
    const T = path.join(os.tmpdir(), 'precision-istanze'); fs.rmSync(T, { recursive: true, force: true }); fs.mkdirSync(T);
    for (const f of fs.readdirSync(UI)) if (/\.(js|html|css|svg)$/.test(f)) fs.copyFileSync(path.join(UI, f), path.join(T, f));
    const tab = table();
    fs.writeFileSync(path.join(T, 'table.js'), 'window.__TABLE=' + JSON.stringify(tab) + ';window.__VEC=' + JSON.stringify(VEC) + ';');
    fs.copyFileSync(path.join(D, 'mock.js'), path.join(T, 'mock.js'));
    fs.writeFileSync(path.join(T, 'index.html'), fs.readFileSync(path.join(T, 'index.html'), 'utf8').replace('<script src="lang.js">', '<script src="table.js"></script><script src="mock.js"></script><script src="lang.js">'));
    for (const [lang, W, H] of [['en', 1100, 700], ['it', 1100, 700], ['en', 1600, 1000], ['it', 1600, 1000]]) {
      const w = new BrowserWindow({ show: false, useContentSize: true, width: W, height: H, webPreferences: { backgroundThrottling: false } });
      const errs = [];
      w.webContents.on('console-message', (e, level, msg) => { if (level >= 3) errs.push(msg); });
      await w.loadFile(path.join(T, 'index.html'), { query: { lang, mod: 'clip', theme: 'dark' } });  await w.webContents.executeJavaScript(PRONTA);
      const r = await w.webContents.executeJavaScript(`(async () => { try { return await (async () => {
        const sl = ms => new Promise(r => setTimeout(r, ms)), bad = [], sent = {};
        const send0 = window.precision.send; window.precision.send = c => { if (c.cmd === 'params') Object.assign(sent, c.params); return send0(c); };
        // 1. codifica dell'ordine uguale al motore
        for (const v of window.__VEC) {
          const keep = S.params; S.params = Object.assign({}, keep, v.p); const o = decodeOrder(); S.params = keep;  // posOf legge S.params
          if (o.join() !== v.order.join()) bad.push('decodeOrder ' + o.join());
          const e = encodeOrder(v.order);
          for (const k in v.p) if (e[k] !== v.p[k]) bad.push('encodeOrder ' + k + ' ' + e[k] + ' != ' + v.p[k]);
        }
        // 2. menu: la terza istanza solo dopo la seconda; nessuna quarta
        const menuNames = () => { $('btnAddMod').click(); const n = [...$('modMenu').querySelectorAll('button b')].map(b => b.textContent); $('btnAddMod').click(); return n; };
        const add = async name => { $('btnAddMod').click(); await sl(50); const b = [...$('modMenu').querySelectorAll('button')].find(x => x.querySelector('b').textContent === name);
          if (!b) { bad.push('manca nel menu: ' + name); $('btnAddMod').click(); return; } b.click(); await sl(150); };
        let names = menuNames();
        if (!names.includes('Passive EQ 2') || !names.includes('De-esser 2')) bad.push('menu senza le seconde istanze: ' + names.join(', '));
        if (names.includes('Passive EQ 3') || names.includes('De-esser 3')) bad.push('terza istanza prima della seconda');
        await add('Passive EQ 2'); await add('Passive EQ 3'); await add('De-esser 2');
        names = menuNames();
        if (names.some(n => /Passive EQ [34]/.test(n))) bad.push('Passive EQ 3 o 4 ancora nel menu');
        if (!names.includes('De-esser 3')) bad.push('De-esser 3 non offerto dopo il De-esser 2');
        // 3. schede nella catena e ordine (ogni istanza subito dopo la precedente)
        const tiles = [...document.querySelectorAll('#chainMods .mod')].map(t => t.dataset.mod);
        const ip = tiles.indexOf('peq');
        if (tiles[ip + 1] !== 'peq2' || tiles[ip + 2] !== 'peq3') bad.push('ordine dei Passive EQ: ' + tiles.join(' '));
        if (tiles[tiles.indexOf('deess') + 1] !== 'deess2') bad.push('ordine dei de-esser: ' + tiles.join(' '));
        for (const id of ['peq2', 'peq3', 'deess2']) {
          if (Math.round(S.params[id + 'On']) !== 1 || sent[id + 'On'] !== 1) bad.push(id + 'On non a 1 nel motore');
          const t = document.querySelector('#chainMods .mod[data-mod="' + id + '"] b');
          const want = (id.startsWith('peq') ? 'Passive EQ' : 'De-esser') + ' ' + id.slice(-1);
          if (!t || t.textContent !== want) bad.push('nome della scheda ' + id + ': ' + (t && t.textContent));
        }
        if (sent.peq2Pos == null || sent.peq3Pos == null || sent.deess2Pos == null) bad.push('posizioni non inviate al motore');
        // 4. pannelli: ogni istanza ha il pannello hardware dell'istanza 1 (targhetta "De-esser 2"), un controllo per ogni
        //    parametro, ogni controllo muove solo l'istanza giusta, i meter leggono gli slot dell'istanza
        const out = {}, IDS = ['peq2', 'peq3', 'deess2', 'trans2', 'sat2', 'clip2', 'glue2', 'color2'];
        for (const id of IDS) if (Math.round(S.params[id + 'On']) !== 1) setParam(id + 'On', 1);
        await sl(200);
        const dup = Object.entries([...document.querySelectorAll('[id]')].reduce((a, e) => (a[e.id] = (a[e.id] || 0) + 1, a), {})).filter(([, c]) => c > 1).map(([k]) => k);
        if (dup.length) bad.push('id ripetuti nel DOM: ' + dup.slice(0, 10).join(', '));
        const ctl = pm => { const s = new Set(); for (const e of pm.querySelectorAll('[data-param]')) for (const k of e.dataset.param.split(' ')) s.add(k); return s; };
        const clear = () => { for (const k in sent) delete sent[k]; };
        const wheel = (svg, outer, dy) => { const r = svg.getBoundingClientRect();
          svg.dispatchEvent(new WheelEvent('wheel', { deltaY: dy, bubbles: true, cancelable: true, clientX: r.left + r.width / 2, clientY: outer ? r.top + r.height * 3 / 110 : r.top + r.height / 2 })); };
        for (const id of IDS) {
          const kind = INST.kindOf(id), n = INST.numOf(id), P = instPid(n), pre = kind + n;
          selectMod(id); await sl(250);
          const pm = document.querySelector('.pmod[data-pmod="' + id + '"]');
          if (!pm || pm.hidden || !pm.offsetParent) { bad.push('pannello ' + id + ' non visibile'); continue; }
          // pannello hardware con la targhetta "X n"
          const plate = pm.querySelector(':scope > .hw-module .hw-plate .hw-name'), want = T(MODS[kind].name) + ' ' + n;
          if (!pm.querySelector(':scope > .hw-module')) bad.push(id + ': manca il pannello hardware .hw-module');
          if (!plate || plate.textContent !== want) bad.push(id + ': targhetta "' + (plate && plate.textContent) + '" invece di "' + want + '"');
          // stessi controlli dell'istanza 1, con gli id dell'istanza; un controllo per ogni parametro
          const c1 = ctl(document.querySelector('.pmod[data-pmod="' + kind + '"]')), cn = ctl(pm);
          const miss = [...c1].map(P).filter(k => !cn.has(k)), foreign = [...cn].filter(k => !k.startsWith(pre));
          if (miss.length) bad.push(id + ': controlli mancanti ' + miss.join(','));
          if (foreign.length) bad.push(id + ': controlli di un altro modulo ' + foreign.join(','));
          const params = S.table.map(i => i.id).filter(k => k.startsWith(pre) && /^[A-Z]/.test(k.slice(pre.length)) && k !== id + 'Pos');
          const noCtl = params.filter(k => !cn.has(k)), noCtl1 = noCtl.filter(k => c1.has(k.replace(pre, kind)));
          if (noCtl1.length) bad.push(id + ': parametri senza controllo (l istanza 1 li ha) ' + noCtl1.join(','));
          out[id] = { params: params.length, controls: pm.querySelectorAll('[data-param]').length, noCtl: noCtl.join(',') };   // noCtl: senza controllo anche nell'istanza 1
          // IN: spegne (2 = spento dei moduli facoltativi) e riaccende solo questa istanza
          const pw = pm.querySelector(':scope > .hw-module [data-param="' + id + 'On"]');
          if (!pw) bad.push(id + ': manca il tasto IN'); else {
            clear(); pw.click(); await sl(90); const off = sent[id + 'On'] != null && sent[id + 'On'] !== 1 && Object.keys(sent).every(k => k.startsWith(pre));
            clear(); pw.click(); await sl(90); if (!off || sent[id + 'On'] !== 1 || Math.round(S.params[id + 'On']) !== 1) bad.push(id + ': il tasto IN non comanda ' + id + 'On'); }
          // ogni controllo, mosso come farebbe l'utente, manda solo parametri di questa istanza
          const before1 = Object.fromEntries(Object.entries(S.params).filter(([k]) => !k.startsWith(pre)));
          const done = new Set(), got = new Set(), moveAll = async () => { for (const e of pm.querySelectorAll('[data-param]')) {
            if (e === pw || done.has(e) || !e.getClientRects().length || e.closest('[hidden]')) continue;
            done.add(e);
            const ids = e.dataset.param.split(' '); clear();
            const svg = e.querySelector('svg'), isDual = ids.length === 2 && e.classList.contains('hw-dknob');
            if (isDual || (ids.length === 2 && svg && !e.querySelector('button'))) { for (const outer of [true, false]) { wheel(svg, outer, -100); wheel(svg, outer, 100); wheel(svg, outer, 100); } }
            else if (ids.length === 1 && knobs[ids[0]] && knobs[ids[0]].some(k => k.el === e)) {
              const k = knobs[ids[0]].find(k => k.el === e), inf = S.table.find(i => i.id === ids[0]), cur = S.params[ids[0]];
              k.set(Math.abs(cur - inf.max) > 1e-6 ? inf.max : inf.min, true); }
            else { const bs = e.matches('button') ? [e] : [...e.querySelectorAll('button')].filter(b => b.getClientRects().length);
              (bs.length ? bs : [e]).forEach(b => b.click()); }
            await sl(90);   // setParam manda al motore dopo 40 ms
            const keys = Object.keys(sent); keys.forEach(k => got.add(k));
            if (!keys.some(k => k.startsWith(pre))) bad.push(id + ': il controllo ' + e.dataset.param + ' non manda nulla');
            const wrong = keys.filter(k => !k.startsWith(pre)); if (wrong.length) bad.push(id + ': il controllo ' + e.dataset.param + ' manda ' + wrong.join(','));
          } };
          await moveAll();
          if (kind === 'peq') {   // Dual mono, Link spento e lato R: anche i comandi del canale destro
            const lk = S.params[id + 'RLink']; setParam(id + 'Mode', 1); setParam(id + 'RLink', 0); await sl(90); const r = [...pm.querySelectorAll('.pq-lr button')].find(b => b.textContent.trim() === 'R');
            if (!r) bad.push(id + ': manca il tasto R'); else { r.click(); await sl(120); await moveAll(); }
            setParam(id + 'Mode', 0); setParam(id + 'RLink', lk ?? 1); await sl(120); await moveAll(); }
          const moved = done.size, unsent = [...cn].filter(k => k !== id + 'On' && !got.has(k));
          if (unsent.length) bad.push(id + ': parametri mai mossi dai controlli ' + unsent.join(','));
          for (const k in before1) if (S.params[k] !== before1[k] && !/Pos$|^chainOrder$/.test(k)) bad.push(id + ': cambiato ' + k + ' (non suo)');
          out[id].moved = moved;
          // meter: S.dyn finto con valori diversi per istanza 1 e istanza; il pannello deve leggere solo i suoi slot
          const base = INST.DYN_INST + INST.ORDER.indexOf(id) * INST.DYN_N, end = INST.DYN_INST + INST.ORDER.length * INST.DYN_N;
          const arr = new Array(end + 8).fill(0).map((v, i) => i >= base && i < base + INST.DYN_N ? 3 : i >= 9 && i <= 18 ? 5 : 0);
          const reads = new Set(), px = new Proxy(arr, { get(t, k) { if (typeof k === 'string' && /^\\d+$/.test(k) && !/at instDynMeters /.test(new Error().stack)) reads.add(+k); return t[k]; } });
          const d0 = Object.getOwnPropertyDescriptor(S, 'dyn');
          Object.defineProperty(S, 'dyn', { configurable: true, enumerable: true, get: () => px, set: () => {} });
          for (let i = 0; i < 5; i++) { for (const f of HWD[id] || []) f(0.016); await sl(20); }   // i disegni del pannello (anche senza requestAnimationFrame)
          await sl(200);
          Object.defineProperty(S, 'dyn', d0 || { value: null, writable: true, configurable: true, enumerable: true });
          const mine = [...reads].filter(i => i >= base && i < base + INST.DYN_N).map(i => i - base);
          const other = [...reads].filter(i => i >= INST.DYN_INST && i < end && (i < base || i >= base + INST.DYN_N));
          const inst1 = [...reads].filter(i => i >= 9 && i <= 18);
          out[id].slots = mine.sort().join('');
          if (kind !== 'peq' && kind !== 'sat' && !mine.length) bad.push(id + ': i meter non leggono gli slot della loro istanza');
          if (other.length) bad.push(id + ': i meter leggono gli slot di altre istanze ' + other.join(','));
          if (inst1.length) bad.push(id + ': i meter leggono gli slot della prima istanza ' + inst1.join(','));
          // nessun controllo tagliato (si raggiunge scorrendo) e il pannello non scorre
          for (const e of pm.querySelectorAll('.hw-knob, .hw-btn, [data-param]')) {
            const b = e.getBoundingClientRect(); if (!b.width) continue;
            let p = e.parentElement; while (p && p !== document.body) { const s = getComputedStyle(p);
              if (/(auto|scroll)/.test(s.overflowX + s.overflowY)) break;
              if (/(hidden|clip)/.test(s.overflowX + s.overflowY)) { const c = p.getBoundingClientRect();
                if (b.bottom > c.bottom + 1 || b.right > c.right + 1 || b.top < c.top - 1 || b.left < c.left - 1) bad.push(id + ' controllo tagliato ' + e.dataset.param); break; }
              p = p.parentElement; } }
          const pn = document.querySelector('.panel'); if (pn.scrollHeight > pn.clientHeight + 1) bad.push(id + ': il pannello scorre');
        }
        // valori: la manopola del de-esser 2 porta il suo valore; il selettore Stereo / Dual mono del Passive EQ 3
        clear(); const kS = (knobs.deess2Sens || []).find(k => k.info); if (!kS) bad.push('deess2Sens senza manopola'); else {
          kS.set(77, true); await sl(90); if (sent.deess2Sens !== 77 || 'deessSens' in sent) bad.push('de-esser 2: parametro sbagliato'); }
        selectMod('peq3'); await sl(100);
        const tg = document.querySelector('.pmod[data-pmod="peq3"] [data-param="peq3Mode"]'), m0 = Math.round(S.params.peq3Mode || 0), m1 = S.params.peqMode;
        if (!tg) bad.push('peq3: manca il selettore Stereo / Dual mono'); else { clear(); (tg.matches('button') ? tg : tg.querySelector('button') || tg).click(); await sl(90);
          if (sent.peq3Mode !== 1 - m0 || S.params.peqMode !== m1) bad.push('peq3Mode non impostato: ' + JSON.stringify(sent)); }
        // 5. spostamento con l'ordine: il de-esser 2 in testa, poi togli il Passive EQ 3
        setOrder(['deess2', ...decodeOrder().filter(x => x !== 'deess2')]); await sl(80);
        if (sent.deess2Pos !== 0 || [...document.querySelectorAll('#chainMods .mod.movable')][0].dataset.mod !== 'deess2') bad.push('spostamento del de-esser 2');
        document.querySelector('#chainMods .mod[data-mod="peq3"] .rm').click(); await sl(80);
        if (sent.peq3On !== 0 || document.querySelector('#chainMods .mod[data-mod="peq3"]')) bad.push('Passive EQ 3 non tolto');
        return { bad, out, sentKeys: Object.keys(sent).length };
      })(); } catch (e) { return { bad: ['eccezione: ' + e.stack], out: {} }; } })()`);  // l'errore della pagina, non solo "Script failed"
      if (errs.length) r.bad.push(...errs.map(e => 'console: ' + e));
      if (r.bad.length) fail++;
      console.log(r.bad.length ? 'NO  ' : 'OK  ', lang, W + 'x' + H, JSON.stringify(r.out), r.bad.length ? JSON.stringify(r.bad.slice(0, 20)) : '');
      w.destroy();
    }
  } catch (e) { fail++; console.error('ERRORE', e); }
  console.log('RISULTATO', fail ? 'NO (' + fail + ')' : 'OK'); app.quit();
});
