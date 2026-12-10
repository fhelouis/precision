// FCP PRECISION 1.6 · prova: la curva del passive EQ disegnata dall'interfaccia (blocco <peq-math> di app/ui/modules.js)
// coincide con la risposta del motore (PassiveEq::responseOf), canale L e R, a 44,1 / 48 / 96 kHz.
// Prima: ./build/engine_test peq (scrive build/peq-curve-ref.json). Poi, dalla cartella PRECISION:
// ELECTRON_RUN_AS_NODE=1 ../VIXER/FCP-VIXER-app/node_modules/electron/dist/Electron.app/Contents/MacOS/Electron tests/peq-curva.js
// (va bene anche node, se c'e').
const fs = require('fs'), path = require('path');
const R = path.join(__dirname, '..');
const src = fs.readFileSync(path.join(R, 'app', 'ui', 'modules.js'), 'utf8');
const a = src.indexOf('// <peq-math>'), b = src.indexOf('// </peq-math>');
if (a < 0 || b < a) { console.log('NO: blocco <peq-math> non trovato in modules.js'); process.exit(1); }
const PEQ = new Function(src.slice(a, b) + '\nreturn PEQ;')();
const refFile = path.join(R, 'build', 'peq-curve-ref.json');
if (!fs.existsSync(refFile)) { console.log('NO: manca ' + refFile + ' (eseguire prima ./build/engine_test peq)'); process.exit(1); }
const ref = JSON.parse(fs.readFileSync(refFile, 'utf8'));
let worst = 0, n = 0;
for (const c of ref.cases) for (const [ch, key] of [[0, 'L'], [1, 'R']]) {
  const d = PEQ.design(c.params, ch, c.fs);
  ref.freqs.forEach((f, i) => { worst = Math.max(worst, Math.abs(PEQ.respDb(d, c.fs, f) - c[key][i])); n++; });
}
// per confronto: la formula della 1.5 (biquad RBJ con Q 0,55 / 1,3 invece di quelli del motore) sulle sei bande della 1.5
function rbj(type, fs, f, q, db) {
  const A = Math.pow(10, db / 40), w = 2 * Math.PI * f / fs, c = Math.cos(w), al = Math.sin(w) / (2 * q), s = 2 * Math.sqrt(A) * al;
  if (type === 'peak') return [1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A];
  if (type === 'ls') return [A * ((A + 1) - (A - 1) * c + s), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - s), (A + 1) + (A - 1) * c + s, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - s];
  return [A * ((A + 1) + (A - 1) * c + s), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - s), (A + 1) - (A - 1) * c + s, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - s];
}
function magDb(co, fs, f) {
  const w = 2 * Math.PI * f / fs, c1 = Math.cos(w), s1 = Math.sin(w), c2 = Math.cos(2 * w), s2 = Math.sin(2 * w), [b0, b1, b2, a0, a1, a2] = co;
  const nr = b0 + b1 * c1 + b2 * c2, ni = -(b1 * s1 + b2 * s2), dr = a0 + a1 * c1 + a2 * c2, di = -(a1 * s1 + a2 * s2);
  return 10 * Math.log10((nr * nr + ni * ni) / (dr * dr + di * di));
}
let old = 0;
for (const c of ref.cases) {
  const p = Object.assign({}, c.params, { peqMode: 0, peqLmBoost: 0, peqLmCut: 0, peqHmBoost: 0, peqHmCut: 0 }), fsr = c.fs, q = 2 * Math.pow(0.2, p.peqHbQ);
  const fl = [rbj('ls', fsr, p.peqLfFreq, 0.55, p.peqLfBoost), rbj('ls', fsr, p.peqLcFreq, 0.5, -p.peqLcCut), rbj('peak', fsr, p.peqMbFreq, 0.9, p.peqMbBoost),
    rbj('peak', fsr, p.peqMcFreq, 1.3, -p.peqMcCut), rbj('peak', fsr, p.peqHbFreq, q, p.peqHbBoost), rbj('hs', fsr, p.peqHcFreq, 0.6, -p.peqHcCut)];
  const d = PEQ.design(p, 0, fsr);
  for (const f of ref.freqs) if (f < fsr / 2) { let v = p.peqOut; for (const co of fl) v += magDb(co, fsr, f); old = Math.max(old, Math.abs(v - PEQ.respDb(d, fsr, f))); }
}
console.log(`curva dell'interfaccia contro il motore: ${ref.cases.length} casi, ${n} punti, scarto massimo ${worst.toExponential(2)} dB`);
console.log(`(per confronto, la formula della 1.5 si scostava dal motore fino a ${old.toFixed(2)} dB)`);
const ok = worst < 0.1;
console.log('RISULTATO', ok ? 'OK' : 'NO');
process.exit(ok ? 0 : 1);
