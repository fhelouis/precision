// mock del servizio per provare l'interfaccia nel browser (non fa parte del progetto)
(() => {
  let fn = null; const params = {};
  for (const i of window.__TABLE) params[i.id] = i.default;
  const q = new URLSearchParams(location.search);
  // moduli facoltativi tutti presenti nella catena, per provarli
  for (const k of ['deessOn', 'transOn', 'satOn', 'glueOn', 'clipOn', 'peqOn', 'colorOn']) params[k] = 1;
  Object.assign(params, { clipGain: 6, peqLfBoost: 5, peqLcCut: 3, peqHbBoost: 4, peqMcCut: 2, satDrive: 9, transAttack: 40, transSustain: -30, transPump: 20, width: 1.25, widthLow: 0.5 });
  window.__noNag = true;
  window.precision = {
    send: c => { if (c.cmd === 'params') Object.assign(params, c.params); return Promise.resolve(); },
    open: () => Promise.resolve(null), save: () => Promise.resolve(null),
    loadSettings: () => Promise.resolve(Object.assign({ mod: q.get('mod') || 'clip', theme: q.get('theme') || 'dark' }, q.get('view') ? { view: q.get('view') } : {}, q.get('source') ? { source: q.get('source') } : {})), saveSettings: () => Promise.resolve(),
    reveal: () => {}, info: () => Promise.resolve({}), pathForFile: () => '',
    onEvent: f => { fn = f; window.__emit = e => fn(e); setTimeout(start, 30); },
    store: n => Promise.resolve(n === 'prefs' ? JSON.stringify({ guideDone: true, lang: q.get('lang') || 'en' }) : null), storeSet: () => Promise.resolve(), licensePost: () => Promise.resolve(null), openUrl: () => {},
    messagesText: () => Promise.resolve(''), nagState: () => Promise.resolve(true), nagDone: () => {},
    account: () => Promise.resolve({ email: 'test@example.com', valid: true }), setAccount: () => Promise.resolve({ ok: true })
  };
  function start() {
    fn({ type: 'hello', paramTable: window.__TABLE, params, version: '1.5.0-mock', audioOk: true, device: 'Built-in Output' });
    if (q.get('layout')) fakeTrack(q.get('layout'));  // 1.6: brano finto mono / stereo / 5.1 / 7.1 / 7.1.4 (window.__lay)
    let t = 0;
    const ring = { pre: [], post: [], gn: [] };
    setInterval(() => {
      t += 0.033;
      const beat = Math.pow(Math.max(0, Math.sin(t * Math.PI * 2 * 1.5)), 8);
      const dyn = new Array(403).fill(0);
      dyn[9] = 4 * beat; dyn[10] = 2 + 5 * beat; dyn[11] = 6 * beat; dyn[12] = beat > 0.9 ? 1 : 0; dyn[13] = beat > 0.95 ? 1 : 0;
      dyn[14] = 1 + 3 * beat; dyn[15] = Math.max(0, Math.sin(t * 3.1)) ** 3; dyn[16] = -8 + 9 * beat; dyn[17] = -9 + 7 * beat; dyn[18] = 6 * beat - 1;
      for (let k = 0; k < 2; k++) { const ph = (t + k * 0.0165) * 1.5 % 1, e = Math.exp(-ph * 9) + 0.05 * Math.random(); ring.pre.push(20 * Math.log10(0.05 + 0.6 * e)); ring.post.push(20 * Math.log10(0.04 + 0.85 * Math.exp(-ph * 13))); ring.gn.push(8 * Math.exp(-ph * 14) - 3 * Math.exp(-ph * 4) * (ph > 0.1)); }
      for (const a of Object.values(ring)) while (a.length > 128) a.shift();
      if (ring.pre.length === 128) { ring.pre.forEach((v, i) => { dyn[19 + i] = v; dyn[147 + i] = ring.post[i]; dyn[275 + i] = ring.gn[i]; }); }
      fn({ type: 'meters', t, momentary: -10, shortTerm: -10.5, truePeak: -1.2, gr: [3 * beat + 0.5, 5 * beat, 2 * beat], limiter: 2 * beat, dyn });
      const spec = s => Array.from({ length: 240 }, (_, i) => { const f = 20 * Math.pow(1000, (i + .5) / 240); return -18 - 9 * Math.log2(f / 60) * (f > 60) + s * 4 * Math.sin(i * 0.7 + t * 6) + 10 * beat * (f < 120) - 3 * Math.random(); });
      const vs = []; for (let i = 0; i < 384; i++) { const a = Math.sin(i * 0.21 + t * 40) * 0.5 * (0.4 + beat), b = Math.sin(i * 0.53 + t * 13) * 0.18; vs.push(a + b, a - b * 0.8); }
      const sc = { type: 'scope', pre: spec(1), post: spec(0.7).map(v => v - 2), ca: spec(1), cb: spec(1).map(v => v - 12), peak: [-3 + 2 * beat, -3.5 + 2 * beat], rms: [-12 + 4 * beat, -12.5 + 4 * beat], corr: 0.6, vs };
      const lay = window.__lay;
      if (lay && lay.n >= 2) {  // spettro dal vivo di ogni canale (96 bande)
        const cs = (c, s) => Array.from({ length: 96 }, (_, i) => { const f = 20 * Math.pow(1000, (i + .5) / 96), lfe = lay.labels[c] === 'LFE'; return (lfe && f > 120 ? -90 : -20 - 8 * Math.log2(f / 60) * (f > 60)) - c * 1.5 + s * 4 * Math.sin(i * 0.5 + t * 5 + c) - 3 * Math.random(); });
        sc.chPre = lay.labels.map((_, c) => cs(c, 1)); sc.chPost = lay.labels.map((_, c) => cs(c, 0.7).map(v => v + 2));
        if (lay.n > 2) {  // livelli di ogni canale per i misuratori LEVELS (LFE piu' basso)
          sc.chPeak = lay.labels.map((l, c) => (l === 'LFE' ? -14 : -3 - c * 0.8) + 2 * beat); sc.chRms = sc.chPeak.map(v => v - 9);
        }
      }
      fn(sc);
    }, 33);
  }
})();
// strumenti di prova: ingrandimento del pannello e controllo dei tagli
window.__mag = (k, part) => {
  const p = document.getElementById('panel');
  if (!k) { p.style.cssText = ''; return; }
  const r = p.getBoundingClientRect();
  p.style.cssText = `position:fixed;left:${-r.width * (part || 0) * k}px;top:0;width:${r.width}px;transform:scale(${k});transform-origin:0 0;z-index:999`;
};
window.__clipCheck = () => {
  const pm = [...document.querySelectorAll('.pmod')].find(x => !x.hidden), out = [];
  const pr = document.getElementById('panel').getBoundingClientRect();
  const lim = { l: pr.left + 1, r: pr.right - 1, t: pr.top + 1, b: pr.bottom - 1 };
  for (const e of pm.querySelectorAll('*')) {
    const r = e.getBoundingClientRect(); if (!r.width || !r.height) continue;
    if (e.closest('svg') && e.tagName !== 'svg') continue;
    if (r.left < lim.l || r.right > lim.r || r.top < lim.t || r.bottom > lim.b) out.push('OUT ' + e.tagName + '.' + e.className.baseVal + e.className + ' ' + [r.left, r.top, r.right, r.bottom].map(Math.round));
    if ((e.scrollWidth > e.clientWidth + 1 || e.scrollHeight > e.clientHeight + 1) && getComputedStyle(e).overflow !== 'visible' && e.tagName !== 'CANVAS') out.push('OVF ' + e.tagName + '.' + e.className + ' ' + e.scrollWidth + '>' + e.clientWidth + ' ' + e.scrollHeight + '>' + e.clientHeight);
    if (/^(B|SMALL|SPAN|OUTPUT)$/.test(e.tagName) && e.scrollWidth > e.clientWidth + 1 && getComputedStyle(e).textOverflow === 'ellipsis') out.push('ELL ' + e.textContent);
  }
  // le svg delle manopole: la serigrafia fuori dal riquadro della manopola non deve toccare altro
  for (const s of pm.querySelectorAll('.k-scale')) { const r = s.getBoundingClientRect(); if (r.left < lim.l || r.right > lim.r || r.top < lim.t || r.bottom > lim.b) out.push('SCALE OUT ' + s.closest('.knob').querySelector('.k-label').textContent); }
  return { mod: pm.dataset.pmod, panel: [pr.width, pr.height].map(Math.round), issues: out.slice(0, 40), n: out.length };
};
window.__magAt = (x, k) => {  // x = coordinata (px del pannello) che va al bordo sinistro
  const p = document.getElementById('panel'); p.style.cssText = '';
  const r = p.getBoundingClientRect();
  p.style.cssText = `position:fixed;left:${-x * k}px;top:0;width:${r.width}px;height:${r.height}px;transform:scale(${k});transform-origin:0 0;z-index:999`;
};

// 1.6: brano finto per le prove della vista per canale (?layout=mono|stereo|quad|5.1|7.1|7.1.4)
function fakeTrack(key) {
  const ORD = { mono: 'C', stereo: 'L R', quad: 'FL FR RR RL', '5.1': 'L R C LFE Ls Rs', '7.1': 'L R C LFE Ls Rs Lrs Rrs', '7.1.4': 'L R C LFE Ls Rs Lrs Rrs Ltf Rtf Ltr Rtr' };
  const labels = (ORD[key] || 'L R').split(' '), n = labels.length, dur = 184, P = 1200;
  const b64 = a => { let s = ''; for (let i = 0; i < a.length; i += 8192) s += String.fromCharCode.apply(null, a.subarray(i, i + 8192)); return btoa(s); };
  const sg = (cols, bands, c, gain) => {
    const a = new Uint8Array(cols * bands), lfe = labels[c] === 'LFE';
    for (let x = 0; x < cols; x++) { const env = 0.6 + 0.4 * Math.sin(x / cols * Math.PI * 6 + c); for (let b = 0; b < bands; b++) {
      const f = b / bands, v = lfe ? (f < 0.25 ? 200 - f * 400 : 20) : 215 - f * 120 - c * 4 + 25 * env * Math.sin(b * 0.3 + x * 0.05) + (b % 17 === c % 17 ? 30 : 0);
      a[x * bands + b] = Math.max(0, Math.min(255, v * gain)); } }
    return { cols, bands, minHz: 20, maxHz: 20000, floorDb: -120, data: b64(a) };
  };
  const pk = (c, g) => Array.from({ length: P }, (_, i) => { const e = (0.25 + 0.35 * Math.abs(Math.sin(i / P * Math.PI * (3 + c)))) * g * (labels[c] === 'LFE' ? 0.6 : 1) * (0.85 + 0.15 * Math.random()); return [-e, e * (0.9 + 0.1 * Math.random())]; });
  const mix = g => Array.from({ length: P }, (_, i) => Math.min(1, (0.3 + 0.4 * Math.abs(Math.sin(i / P * Math.PI * 4))) * g));
  const loud = { step: 0.5, momentary: Array.from({ length: dur * 2 }, (_, i) => -16 + 3 * Math.sin(i / 20)), shortTerm: Array.from({ length: dur * 2 }, (_, i) => -16 + 2 * Math.sin(i / 30)) };
  const an = { integratedLufs: -16, truePeakDb: -2.1, samplePeakDb: -2.4, correlation: 0.7, sideToMidDb: -9, lra: 6, balance: {} };
  const multi = n > 2;
  window.__emit({ type: 'loaded', path: '/Music/test ' + key + '.wav', seconds: dur, sampleRate: 48000, channels: n, layout: key, channelOrder: labels.join(' '), bits: 24, float: false,
    analysis: an, peaks: mix(0.7), peaksCh: labels.map((_, c) => pk(c, 0.7)), spectrogram: sg(1200, 256, 0, 1), loudness: loud,
    spectrogramCh: n > 1 ? labels.map((_, c) => sg(600, 128, c, 0.95)) : undefined });
  window.__emit({ type: 'preview', after: Object.assign({}, an, { integratedLufs: -11, truePeakDb: -1 }), matchGainDb: -5, peaks: mix(0.95), loudness: loud,
    peaksCh: labels.map((_, c) => pk(c, 1.25)), spectrogram: sg(1200, 256, 0, 1.06), spectrogramCh: n > 1 ? labels.map((_, c) => sg(600, 128, c, 1.04)) : undefined,
    multichannel: multi ? {} : undefined });
  return (window.__lay = { n, labels });
}
