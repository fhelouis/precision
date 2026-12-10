// FCP PRECISION · catena dei moduli (ordine variabile, moduli aggiuntivi), pannelli 1.2 e riquadro informativo
// al passaggio del mouse. Usa le funzioni di app.js (S, setParam, knob, selectMod, ...).
'use strict';
// traduzioni italiane dei testi 1.2
Object.assign(IT, {
"MESSAGE FROM FELICIANO": "MESSAGGIO DA FELICIANO", "Knee": "Knee", "Character": "Carattere", "Oversampling": "Oversampling", "Peak detection": "Peak detection", "Sample": "Campione", "Transparent": "Trasparente", "Punchy": "Incisivo", "Smooth": "Morbido", "Clean": "Pulito", "Analog": "Analogico", "Machine learning: optimizing": "Machine learning: ottimizzazione", "Glue": "Glue", "Transformer": "Transformer", "Bus compressor in console style: slow attack, automatic release, holds the mix together": "Compressore da bus in stile console: attack lento, auto release, tiene insieme il mix", "Tape, tube or transformer saturation, level compensated, anti-aliased": "Saturazione tape, tube o transformer, livello compensato, senza aliasing", "Auto release": "Auto release", "Open": "Apri", "From REAPER": "Da REAPER", "Crossovers — drag the lines to move the crossovers between low, mid and high band": "Crossover — trascina le linee per spostare i crossover tra banda bassa, media e alta",
"From REAPER — Loads the audio file of the selected item (or of the first item on this track) straight from REAPER, without dragging": "Da REAPER — Carica il file audio dell'item selezionato (o del primo item di questa traccia) direttamente da REAPER, senza trascinare",
"Select an item in REAPER (or put PRECISION on the track with the audio), then press again.": "Seleziona un item in REAPER (o metti PRECISION sulla traccia con l'audio), poi premi di nuovo.",
"M/S EQ": "M/S EQ",
"Equalizer": "EQ",
"Dynamics": "Dinamica",
"Transient": "Transienti",
"Saturation": "Saturazione",
"Limiter": "Limiter",
"On / off": "Acceso / spento",
"Remove from the chain": "Togli dalla catena",
"drag to move it in the chain": "trascinalo per spostarlo nella catena",
"Mid/Side (or Left/Right) equalizer, dynamic bands, solo listening": "EQ Mid/Side (o Sinistro/Destro), bande dinamiche, ascolto in solo",
"Stereo equalizer: high-pass, two shelves and two bells, each band can be dynamic": "EQ stereo: high-pass, due shelf e due bell, ogni banda può essere dinamica",
"Softens sibilants and harsh cymbals": "Ammorbidisce sibilanti e piatti aspri",
"Compressor: three bands or single band, adjustable stereo link": "Compressore: tre bande o single band, stereo link regolabile",
"Transient shaper: more or less attack and sustain": "Transient shaper: più o meno attack e sustain",
"Tape or tube saturation, level compensated, anti-aliased": "Saturazione tape o tube, livello compensato, senza aliasing",
"Stereo width, global and on three bands": "Stereo width, globale e su tre bande",
"Soft clipper before the limiter: shaves the sharpest peaks": "Clipper morbido prima del limiter: taglia i picchi più aguzzi",
"True peak limiter in maximizer style: threshold, ceiling, automatic release": "Limiter true peak in stile maximizer: threshold, ceiling, auto release",
"All the modules are already in the chain.": "Tutti i moduli sono già nella catena.",
"+ Module": "+ Modulo",
"Presets": "Preset",
"Default (flat)": "Predefinito (neutro)",
"My presets": "I miei preset",
"No presets saved yet": "Nessun preset salvato",
"Delete this preset": "Elimina questo preset",
"Name of the new preset": "Nome del nuovo preset",
"Save": "Salva",
"Presets — Ready-made starting points by Feliciano Chiriaco, divided by genre, and your own saved presets": "Preset — Punti di partenza pronti di Feliciano Chiriaco, divisi per genere, e i tuoi preset salvati",
"Add a module to the chain (de-esser, transient shaper, saturation, clipper). Drag the modules to change their order.": "Aggiungi un modulo alla catena (de-esser, transient shaper, saturation, clipper). Trascina i moduli per cambiarne l'ordine.",
"Ambient / Experimental": "Ambient / Sperimentale",
"Acoustic / Jazz / Classical": "Acustica / Jazz / Classica",
"Podcast / Voice": "Podcast / Voce",
"Tape": "Tape",
"Tube": "Tube",
"dyn": "din",
"single": "singola",
"3 bands": "3 bande",
"WIDEBAND": "WIDEBAND",
"MID": "MEDI",
"LEFT": "SINISTRO",
"RIGHT": "DESTRO",
"Left": "Sinistro",
"Right": "Destro",
"Multiband": "Multiband",
"Single band": "Single band",
"Auto release (ARC)": "Auto release (ARC)",
"Reduction": "Riduzione",
"Before": "Prima",
"After": "Dopo",
"Reference": "Riferimento",
"Stereo image": "Stereo image",
"Right low cut": "Low cut destro",
"Side low cut": "Low cut Side",
"drag the points · wheel on a point: Q · double click: reset": "trascina i punti · rotellina su un punto: Q · doppio clic: azzera",
"Mid/Side: centre and sides. L/R: left and right channel, each with its own curve.": "Mid/Side: centro e lati. L/R: canale sinistro e destro, ognuno con la sua curva.",
"Listen to one channel only, in mono (monitoring only: the export is never affected)": "Ascolta un solo canale, in mono (solo ascolto: l'export non cambia mai)",
"Multiband: three bands with their own settings. Single band: one classic compressor on the whole signal (the MID controls).": "Multiband: tre bande con le loro regolazioni. Single band: un compressore classico su tutto il segnale (i comandi MEDI).",
"Reduction of the sibilants now": "Riduzione delle sibilanti in questo momento",
"Tape: soft, symmetric (odd harmonics). Tube: warmer, asymmetric (even harmonics).": "Tape: morbida, simmetrica (armoniche dispari). Tube: più calda, asimmetrica (armoniche pari).",
"Automatic release (like ARC): fast on transients, slow on dense passages, so the master does not pump": "Auto release (come ARC): veloce sui transienti, lento sui passaggi densi, così il master non pompa",
"Vectorscope: vertical = mono (centre), horizontal = out of phase. Wide cloud = wide stereo.": "Vectorscope: verticale = mono (centro), orizzontale = fuori fase. Nuvola larga = stereo largo.",
"Softens the sibilants (S, T, Z) and harsh cymbals: a narrow dynamic band that turns down only when that band gets loud.": "Ammorbidisce le sibilanti (S, T, Z) e i piatti aspri: una banda dinamica stretta che si abbassa solo quando quella banda diventa forte.",
"Attack above zero makes kick and snare hit harder, below zero softens them. Sustain above zero brings out tails and room, below zero dries them.": "Attack sopra zero fa colpire più forte cassa e rullante, sotto zero li ammorbidisce. Sustain sopra zero tira fuori code e ambiente, sotto zero li asciuga.",
"Adds harmonics and density. The level is compensated, so you judge the colour and not the volume. Anti-aliased (ADAA): no harsh digital artefacts.": "Aggiunge armoniche e densità. Il livello è compensato, così giudichi il colore e non il volume. Anti-aliasing (ADAA): niente artefatti digitali aspri.",
"A soft clipper just before the limiter: it shaves the sharpest peaks so the limiter works less and the master stays punchy.": "Un clipper morbido subito prima del limiter: taglia i picchi più aguzzi, così il limiter lavora meno e il master resta incisivo.",
"limiter gain reduction, last 10 s": "gain reduction del limiter, ultimi 10 s",
"Thr": "Threshold"
});

// traduzioni italiane dei pannelli 1.5
Object.assign(IT, {
"Analyzer": "Analyzer", "Live spectrum: grey = input, blue = output. Amber = passive EQ response.": "Spettro dal vivo: grigio = ingresso, blu = uscita. Ambra = risposta del passive EQ.", "IN": "IN", "OUT": "OUT", "EQ": "EQ", "SHARP": "STRETTA", "BROAD": "AMPIA",
"Transfer": "Trasferimento", "Meters": "Strumenti", "Image": "Immagine", "Shuffle": "Shuffle", "Space": "Spazio", "Output": "Uscita", "3-band width": "Width a 3 bande",
"Detection": "Detection", "Bus compressor": "Compressore da bus", "Colour": "Colore", "Colour compressor": "Colour compressor", "Drive": "Drive", "Character": "Carattere",
"Shape": "Forma", "Before / after": "Prima / dopo", "Mid": "Medi", "Gain reduction": "Gain reduction", "Harmonics": "Armoniche",
"Slope": "Slope", "Sat": "Sat", "In": "In", "GR": "GR", "Out": "Out", "Trim": "Trim", "Solo side": "Solo Side", "Low / mid": "Bassi / medi", "Mid / high": "Medi / alti",
"Mode": "Modalità", "Full mix": "Mix completo", "Solo vocal": "Voce sola", "Sensitivity": "Sensibilità", "Amount": "Quantità", "Auto": "Auto", "Smooth": "Morbidezza",
"Dry/Wet": "Dry/Wet", "Range": "Range", "Voiced": "Voce", "Listen": "Ascolta", "Sibilants": "Sibilanti", "Max reduction": "Riduzione massima", "Makeup": "Gain",
"S/C HPF": "HPF S/C", "Mix": "Mix", "Off": "Off", "Stereo": "Stereo", "M/S": "M/S", "WIDEBAND": "WIDEBAND", "Knee": "Knee", "Compress": "Comprimi", "Expand": "Espandi",
"Look-ahead": "Look-ahead", "Link": "Link", "EXP": "ESP", "Punish": "Punish", "Console": "Console", "Pentode": "Pentode", "Low cut": "Low cut", "Thump": "Botta",
"Tone": "Tono", "High cut": "High cut", "Steep": "Ripido", "Focus": "Focus", "Keep high": "Tieni gli alti", "Neutral": "Neutro", "Keep low": "Tieni i bassi", "Speed": "Velocità",
"Clip": "Clip", "Pump": "Pump", "Sustain": "Sustain", "BEFORE": "PRIMA", "AFTER": "DOPO", "GAIN": "GUADAGNO", "Boost": "Esalta", "Atten": "Attenua", "Bandwidth": "Larghezza",
"VOICED": "VOCE", "SIBILANTS": "SIBILANTI", "in": "ingresso", "Vocal": "Voce", "Mix ": "Mix", "Sens": "Sens.", "P": "P", "Passive EQ": "passive EQ", "Colour comp": "Colour comp",
"Play the track to see the transients": "Fai suonare il brano per vedere i transienti",
"Smart de-esser: tells sibilants from voiced sounds and treats each with its own EQ": "De-esser intelligente: distingue le sibilanti dai suoni con voce e tratta ognuno con il suo EQ",
"Transient shaper: attack, pump and sustain, with a pre/post display": "Transient shaper: attack, pump e sustain, con il confronto prima/dopo",
"Five-style analog saturation with tone filters and frequency focus, level compensated": "Saturazione analogica in cinque stili con filtri di tono e focus in frequenza, livello compensato",
"Stereo image: width, shuffling of the low end, three-band width": "Stereo image: width, shuffling dei bassi, width su tre bande",
"Mastering clipper before the limiter: gain, slope, output, oversampled": "Clipper da mastering prima del limiter: gain, slope, uscita, in oversampling",
"Passive EQ with stepped frequencies, separate boost and cut bands": "Passive EQ con frequenze a scatti, bande separate per esaltare e attenuare",
"Coloured mastering compressor: program-dependent ratio, tube and transformer harmonics": "Compressore da mastering in stile vintage: ratio dipendente dal programma, armoniche tube e transformer",
"Add a module to the chain (de-esser, transient shaper, saturation, clipper, passive EQ, colour compressor). Drag the modules to change their order.": "Aggiungi un modulo alla catena (de-esser, transient shaper, saturation, clipper, passive EQ, Colour compressor). Trascina i moduli per cambiarne l'ordine.",
"Clipping runs at 4 or 8 times the sample rate: no aliasing folding back into the audio band": "Il clipping lavora a 4 o 8 volte la frequenza di campionamento: niente aliasing che ricade nella banda audio",
"Listen to the side only (monitoring only: the export is never affected)": "Ascolta solo il Side (solo ascolto: l'export non cambia mai)",
"Sibilants EQ (amber): drag left/right for the frequency, up/down for the range. Voiced EQ (ice): drag up/down. Dashed line: maximum cut; full line: cut now.": "EQ delle sibilanti (ambra): trascina a destra/sinistra per la frequenza, su/giù per il range. EQ della voce (azzurro): trascina su/giù. Linea tratteggiata: taglio massimo; linea piena: taglio in questo momento.",
"Stereo: one detector for both channels. M/S: Mid and Side detected apart, the Side is compressed less.": "Stereo: un solo detector per i due canali. M/S: Mid e Side rilevati a parte, il Side si comprime meno.",
"Compress: turns the band down above the threshold. Expand: turns it down below the threshold (cleans tails and noise), limited by the range.": "Compress: abbassa la banda sopra il threshold. Expand: la abbassa sotto il threshold (pulisce code e rumore), entro il range.",
"Drag a coloured handle up or down for the threshold of the band, the white lines for the crossovers. Click a band to edit it.": "Trascina su o giù una maniglia colorata per il threshold della banda, le linee bianche per i crossover. Clic su una banda per modificarla.",
"Tape: soft, the highs saturate first. Console: bright, gentle odd harmonics. Transformer: the iron saturates the low end. Tube: warm, even harmonics. Pentode: aggressive, dense.": "Tape: morbida, gli alti saturano per primi. Console: brillante, armoniche dispari delicate. Transformer: il ferro satura i bassi. Tube: calda, armoniche pari. Pentode: aggressiva, densa.",
"Outer ring: frequency (stepped). Centre: amount.": "Anello esterno: frequenza (a scatti). Centro: quantità.",
"Oversampling": "Oversampling", "On / off": "Acceso / spento"
});

// ---------- moduli spostabili: stesso ordine dell'enum Module in Params.h (chainOrder = 0)
// LEGACY: i 9 moduli codificati in chainOrder; i due moduli 1.5 (passive EQ, Colour compressor) hanno la loro
// posizione in peqPos / colorPos, cosi' i codici salvati dalle versioni precedenti restano validi.
const LEGACY = ['ms', 'eq', 'deess', 'comp', 'trans', 'sat', 'width', 'clip', 'glue'];
const MOVABLE = [...LEGACY, 'peq', 'color'];
const MODS = {
  ms: { name: 'M/S EQ', power: 'msOn', sub: 'msSub', tip: 'Mid/Side (or Left/Right) equalizer, dynamic bands, solo listening' },
  eq: { name: 'Equalizer', power: 'eqOn', sub: 'eqSub', act: 'eqAct', tip: 'Stereo equalizer: high-pass, two shelves and two bells, each band can be dynamic' },
  deess: { name: 'De-esser', power: 'deessOn', sub: 'deessSub', gr: 'deessAct', opt: true, tip: 'Smart de-esser: tells sibilants from voiced sounds and treats each with its own EQ' },
  comp: { name: 'Dynamics', power: 'compOn', sub: 'compSub', gr: 'compAct', tip: 'Compressor: three bands or single band, adjustable stereo link' },
  trans: { name: 'Transient', power: 'transOn', sub: 'transSub', opt: true, tip: 'Transient shaper: attack, pump and sustain, with a pre/post display' },
  sat: { name: 'Saturation', power: 'satOn', sub: 'satSub', opt: true, tip: 'Five-style analog saturation with tone filters and frequency focus, level compensated' },
  glue: { name: 'Glue', power: 'glueOn', sub: 'glueSub', gr: 'glueAct', opt: true, tip: 'Bus compressor in console style: slow attack, automatic release, holds the mix together' },
  width: { name: 'Stereo', power: 'widthOn', sub: 'widthSub', tip: 'Stereo image: width, shuffling of the low end, three-band width' },
  clip: { name: 'Clipper', power: 'clipOn', sub: 'clipSub', gr: 'clipAct', opt: true, tip: 'Mastering clipper before the limiter: gain, slope, output, oversampled' },
  peq: { name: 'Passive EQ', power: 'peqOn', sub: 'peqSub', opt: true, tip: 'Passive EQ with stepped frequencies, separate boost and cut bands' },
  color: { name: 'Colour comp', power: 'colorOn', sub: 'colorSub', gr: 'colorAct', opt: true, tip: 'Coloured mastering compressor: program-dependent ratio, tube and transformer harmonics' }
};
const modOn = pw => { const m = Object.values(MODS).find(x => x.power === pw); const v = S.params[pw]; return m && m.opt ? Math.round(v) === 1 : v >= 0.5; };
// un modulo e' nella catena se il motore lo conosce e (per quelli facoltativi) se e' stato aggiunto
const present = id => S.byId[MODS[id].power] != null && (!MODS[id].opt || (S.params[MODS[id].power] || 0) > 0.5);

// chainOrder <-> ordine, come decodeOrder / encodeOrder del motore: codice di Lehmer dei primi 8 moduli
// + 40320 * posizione del Glue contata dalla fine (0 = ultimo; i codici della 1.2 restano validi)
function decode8(c) {
  const pool = [0, 1, 2, 3, 4, 5, 6, 7], out = [];
  let fact = 5040;  // 7!
  for (let i = 0; i < 8; i++) {
    const k = Math.floor(c / fact); c %= fact;
    out.push(pool.splice(k, 1)[0]);
    if (pool.length > 1) fact /= pool.length; else fact = 1;
  }
  return out.map(i => LEGACY[i]);
}
function decodeLegacy(code) {
  const c = Math.max(0, Math.min(40320 * 9 - 1, Math.round(code || 0)));
  const o = decode8(c % 40320); o.splice(8 - Math.floor(c / 40320), 0, 'glue');
  return o;
}
function encodeLegacy(ids) {
  const at = ids.indexOf('glue'), o8 = ids.filter(x => x !== 'glue');
  const used = new Array(8).fill(false); let code = 0, fact = 5040;
  o8.forEach((id, i) => {
    const o = LEGACY.indexOf(id); let k = 0;
    for (let j = 0; j < o; j++) if (!used[j]) k++;
    used[o] = true; code += k * fact;
    if (7 - i > 0) fact /= (7 - i);
  });
  return code + 40320 * (8 - at);
}
// ordine completo (11): i 9 di chainOrder, poi il passive EQ in peqPos e il Colour compressor in colorPos
const posOf = (id, def) => { const v = S.params[id]; return Math.round(v == null || !isFinite(v) ? def : v); };
function decodeOrder(p = S.params) {
  const o = decodeLegacy(p.chainOrder);
  if (S.byId.peqPos || S.byId.peqOn) o.splice(Math.max(0, Math.min(o.length, posOf('peqPos', 2))), 0, 'peq');
  if (S.byId.colorPos || S.byId.colorOn) o.splice(Math.max(0, Math.min(o.length, posOf('colorPos', 5))), 0, 'color');
  // 1.6 [aggancio istanze.js]: istanze 2 e 3 dei moduli facoltativi inserite in deess2Pos ... color3Pos (come decodeChain)
  return typeof instDecode === 'function' ? instDecode(o, p) : o;
}
function encodeOrder(ids) {
  // 1.6 [aggancio istanze.js]: toglie le istanze 2 e 3 dall'elenco (scrive le loro posizioni in out), poi lo schema 1.5
  const out = {}; let o = typeof instEncode === 'function' ? instEncode(ids, out) : ids.slice();
  if (o.includes('color')) { out.colorPos = o.indexOf('color'); o = o.filter(x => x !== 'color'); }
  if (o.includes('peq')) { out.peqPos = o.indexOf('peq'); o = o.filter(x => x !== 'peq'); }
  out.chainOrder = encodeLegacy(o);
  return out;
}
function setOrder(ids) { const e = encodeOrder(ids); for (const k in e) if (S.byId[k]) setParam(k, e[k]); }

// ---------- disegno della catena
let chainSig = '';
function ensureChain() {
  const sig = Math.round(S.params.chainOrder || 0) + '|' + posOf('peqPos', 2) + '|' + posOf('colorPos', 5) + '|' + MOVABLE.map(id => present(id) ? 1 : 0).join('') + '|' + LANG.cur
    + (typeof instSig === 'function' ? '|' + instSig() : '');  // 1.6 [aggancio istanze.js]: posizioni delle istanze
  if (sig !== chainSig || !$('limSub')) { chainSig = sig; renderChain(); }
}
function tile(mod, inner, cls = '') {
  const b = document.createElement('button');
  b.className = 'mod ' + cls; b.dataset.mod = mod; b.innerHTML = inner;
  return b;
}
function renderChain() {
  const box = $('chainMods'); if (!box) return;
  box.innerHTML = '';
  const arrow = () => { const a = document.createElement('span'); a.className = 'arrow'; a.textContent = '›'; return a; };
  box.append(tile('assist', `<span class="mi">✦</span><b>${T('Assistant')}</b><small id="assistSub">${T('automatic mastering')}</small>`, 'assist'), arrow());
  box.append(tile('input', `<span class="mi">⇥</span><b>${T('Input')}</b><small id="inSub">0.0 dB</small>`), arrow());
  for (const id of decodeOrder()) {
    if (!present(id)) continue;
    const m = MODS[id];
    const t = tile(id, `<i class="pwr" title="${T('On / off')}"></i><b>${T(m.name)}</b><small id="${m.sub}"></small>`
      + (m.gr ? `<em class="act gr"><i id="${m.gr}"></i></em>` : `<em class="act"${m.act ? ` id="${m.act}"` : ''}></em>`)
      + (m.opt ? `<span class="rm" title="${T('Remove from the chain')}">×</span>` : ''), 'movable');
    t.dataset.power = m.power; t.draggable = true; t.title = T(m.tip) + ' · ' + T('drag to move it in the chain');
    box.append(t, arrow());
  }
  box.append(tile('lim', `<i class="pwr" title="${T('On / off')}"></i><b>${T('Limiter')}</b><small id="limSub"></small><em class="act gr"><i id="limAct"></i></em>`));
  box.lastChild.dataset.power = 'limiterOn';
  box.lastChild.title = T('True peak limiter in maximizer style: threshold, ceiling, automatic release');
  box.querySelectorAll('.mod').forEach(bindTile);
  // con molti moduli (fino a 13 schede) la catena diventa compatta: niente frecce, punto in angolo, nomi interi
  box.classList.toggle('dense', box.querySelectorAll('.mod').length > 9);
}
function bindTile(m) {
  m.onclick = e => {
    if (window.__knobUp && performance.now() - window.__knobUp < 250) return;
    const id = m.dataset.mod, mod = MODS[id];
    if (e.target.classList.contains('rm')) { setParam(mod.power, 0); if (S.mod === id) selectMod('assist'); return; }
    if (e.target.classList.contains('pwr')) {
      const pw = m.dataset.power;
      if (mod && mod.opt) setParam(pw, Math.round(S.params[pw]) === 1 ? 2 : 1); else setParam(pw, S.params[pw] >= 0.5 ? 0 : 1);
      return;
    }
    selectMod(id);
  };
  if (!m.classList.contains('movable')) return;
  m.addEventListener('dragstart', e => { e.dataTransfer.setData('text/x-precision-mod', m.dataset.mod); e.dataTransfer.effectAllowed = 'move'; m.classList.add('dragging'); });
  m.addEventListener('dragend', () => { m.classList.remove('dragging'); document.querySelectorAll('.mod.dropl,.mod.dropr').forEach(x => x.classList.remove('dropl', 'dropr')); });
  m.addEventListener('dragover', e => {
    if (!e.dataTransfer.types.includes('text/x-precision-mod')) return;
    e.preventDefault(); e.stopPropagation();
    const r = m.getBoundingClientRect(), right = e.clientX > r.left + r.width / 2;
    m.classList.toggle('dropr', right); m.classList.toggle('dropl', !right);
  });
  m.addEventListener('dragleave', () => m.classList.remove('dropl', 'dropr'));
  m.addEventListener('drop', e => {
    const from = e.dataTransfer.getData('text/x-precision-mod'); if (!from) return;
    e.preventDefault(); e.stopPropagation();
    const to = m.dataset.mod, right = m.classList.contains('dropr');
    m.classList.remove('dropl', 'dropr');
    if (from === to) return;
    const ord = decodeOrder().filter(x => x !== from);
    ord.splice(ord.indexOf(to) + (right ? 1 : 0), 0, from);
    setOrder(ord);
  });
}
// i sottotitoli dei moduli aggiunti e lo stato dei pannelli
function refreshChainExtra() {
  const p = S.params, set = (id, t) => { const e = $(id); if (e) e.textContent = t; };
  set('deessSub', (p.deessSens != null ? T(p.deessMode >= 0.5 ? 'Vocal' : 'Mix') + ' · ' + T('Sens') + ' ' + num(p.deessSens, 0) : fmtHz(p.deessFreq) + ' · ' + num(p.deessThr, 0) + ' dB'));
  set('transSub', T('A') + ' ' + sgn(p.transAttack, 0) + (p.transPump != null ? ' · ' + T('P') + ' ' + sgn(p.transPump, 0) : '') + ' · ' + T('S') + ' ' + sgn(p.transSustain, 0));
  set('satSub', T((SAT_STYLES.find(x => x[0] === Math.round(p.satType || 0)) || [0, 0, 'Tape'])[2]) + ' · ' + num(p.satDrive, 1) + ' dB');
  set('glueSub', num(p.glueRatio, 1) + ':1 · ' + num(p.glueThreshold, 1) + ' dB');
  set('clipSub', (p.clipGain != null ? '+' + num(p.clipGain, 1) + ' · ' : '') + num(p.clipThreshold, 1) + ' dBFS');
  if (p.peqOn != null) {
    const gains = ['LfBoost', 'LcCut', 'LmBoost', 'LmCut', 'MbBoost', 'McCut', 'HmBoost', 'HmCut', 'HbBoost', 'HcCut'];
    const count = pre => gains.filter(k => (p[pre + k] || 0) > 0.05).length, act = count('peq'), actR = PEQ.sep(p) ? count('peqR') : -1;
    set('peqSub', (actR >= 0 ? 'L/R · ' : '') + (actR >= 0 ? act + ' / ' + actR + ' ' + T('bands active') : act ? act + ' ' + T(act === 1 ? 'band active' : 'bands active') : T('flat')));
  }
  if (p.colorOn != null) set('colorSub', num(p.colorRatio, 1) + ':1 · ' + num(p.colorThreshold, 1) + ' dB');
  const lr = p.msMode >= 0.5;
  if (p.msOn != null && $('msSub')) {
    const dyn = Object.values(MSB).some(b => b.dyn && Math.abs(p[b.dyn]) > 0.05);
    $('msSub').textContent = (lr ? 'L/R' : (p.bassMono >= 10 ? 'S < ' + Math.round(p.bassMono) + ' Hz' : 'M/S')) + (dyn ? ' · ' + T('dyn') : '') + (p.msSolo >= 0.5 ? ' · SOLO' : '');
  }
  if (p.compMode >= 0.5 && $('compSub')) $('compSub').textContent = T('single') + ' · ' + num(p.midRatio, 1) + ':1';
  const w = $('widthSub');
  if (w && p.width != null) {
    w.textContent = p.width < 0.005 ? 'mono' : sgn(20 * Math.log10(p.width), 1) + ' dB';
    if ([p.widthLow, p.widthMid, p.widthHigh].some(v => Math.abs(v - 1) > 0.005)) w.textContent += ' · ' + T('3 bands');
  }
  // segmenti e interruttori
  segSel('msModeSeg', lr ? 1 : 0); segSel('msSoloSeg', Math.round(p.msSolo || 0)); segSel('limTpSeg', Math.round(p.limiterTp ?? 1)); segSel('limTypeSeg', Math.round(p.limiterType || 0));
  set('msLegA', T(lr ? 'LEFT' : 'MID')); set('msLegB', T(lr ? 'RIGHT' : 'SIDE'));
  set('soloA', T(lr ? 'Left' : 'Mid')); set('soloB', T(lr ? 'Right' : 'Side'));
  const la = $('limAuto'); if (la) la.checked = p.limiterAuto >= 0.5;
  document.querySelectorAll('#msBands button').forEach(b => b.classList.toggle('sel', b.dataset.b === msSel));
  const sb = $('chain'); if (sb) sb.classList.toggle('solo', p.msSolo >= 0.5);
  if (typeof instRefresh === 'function') instRefresh();  // 1.6 [aggancio istanze.js]: sottotitoli delle istanze
  hwRefresh();
}
const segSel = (id, v) => document.querySelectorAll('#' + id + ' button').forEach(b => b.classList.toggle('sel', Number(b.dataset.v) === v));

// ---------- M/S EQ: banda selezionata
function buildMsKnobs() {
  for (const b of Object.values(MSB)) for (const key of ['f', 'g', 'q', 'dyn', 'thr']) if (b[key]) delete knobs[b[key]];
  const lr = S.params.msMode >= 0.5, bx = $('msBands');
  bx.innerHTML = '';
  for (const [k, b] of Object.entries(MSB)) {
    const btn = document.createElement('button'); btn.dataset.b = k; btn.className = b.ch;
    btn.textContent = T(b.ch === 'm' ? (lr ? 'L' : 'M') : (lr ? 'R' : 'S')) + ' ' + T(b.name);
    btn.onclick = () => { msSel = k; buildMsKnobs(); syncAll(); };
    bx.append(btn);
  }
  const b = MSB[msSel];
  $('msKnobs').replaceChildren(...['f', 'g', 'q'].filter(k => b[k]).map(k => knob(b[k], k === 'f' && b.type === 'cut' ? (lr ? 'Right low cut' : 'Side low cut') : null, 'l')),
    ...['dyn', 'thr'].filter(k => b[k]).map(k => knob(b[k], null, 'm')));
  delete knobs.dynAttack; delete knobs.dynRelease;
  $('msDynShared').replaceChildren(...(b.dyn ? ['dynAttack', 'dynRelease'].map(id => knob(id, null, 's')) : []));
  // l'EQ principale usa le stesse manopole condivise: ricostruiscile se e' visibile
  if (S.mod === 'eq') buildEqKnobs();
}
// ---------- comandi fissi (M/S EQ, limiter)
const segBind = (id, fn) => document.querySelectorAll('#' + id + ' button').forEach(b => { b.onclick = () => fn(Number(b.dataset.v)); });
segBind('msModeSeg', v => { setParam('msMode', v); buildMsKnobs(); syncAll(); });
segBind('msSoloSeg', v => setParam('msSolo', v));
segBind('limTpSeg', v => setParam('limiterTp', v)); segBind('limTypeSeg', v => setParam('limiterType', v));
$('limAuto').onchange = () => setParam('limiterAuto', $('limAuto').checked ? 1 : 0);
// menu "+ Modulo"
$('btnAddMod').onclick = e => {
  const menu = $('modMenu');
  if (!menu.hidden) { menu.hidden = true; return; }
  menu.innerHTML = '';
  // 1.6 [aggancio istanze.js]: la seconda / terza istanza solo se c'e' gia' quella prima
  const avail = MOVABLE.filter(id => MODS[id].opt && S.byId[MODS[id].power] && !present(id) && (typeof instCanAdd !== 'function' || instCanAdd(id)));
  if (!avail.length) { const d = document.createElement('div'); d.className = 'mmempty'; d.textContent = T('All the modules are already in the chain.'); menu.append(d); }
  for (const id of avail) {
    const b = document.createElement('button');
    b.innerHTML = `<b>${T(MODS[id].name)}</b><small>${T(MODS[id].tip)}</small>`;
    // 1.6 [aggancio istanze.js]: una nuova istanza va subito dopo l'ultima istanza dello stesso modulo
    b.onclick = () => { if (typeof instPlace === 'function') instPlace(id); setParam(MODS[id].power, 1); menu.hidden = true; selectMod(id); };
    menu.append(b);
  }
  const r = e.currentTarget.getBoundingClientRect();
  menu.hidden = false;
  placeMenu(menu, r);
};
document.addEventListener('pointerdown', e => { const m = $('modMenu'); if (!m.hidden && !m.contains(e.target) && e.target !== $('btnAddMod')) m.hidden = true; });

// ---------- aiuto: spiegazione di ogni comando (inglese / italiano)
const HELP = {
  inputGain: ['Level into the chain. Use it to bring a quiet or too hot mix to a healthy level before processing.', 'Livello in ingresso alla catena. Serve a portare un mix troppo basso o troppo forte a un livello sano prima della lavorazione.'],
  hpfFreq: ['Removes the sub rumble below this frequency (4th order). Off at the left end.', 'Toglie il rimbombo sotto questa frequenza (4° ordine). Spento tutto a sinistra.'],
  Freq: ['Centre or corner frequency of the band.', 'Frequenza centrale o di taglio della banda.'],
  Gain: ['Boost or cut of the band.', 'Esalta o attenua la banda.'],
  Q: ['Width of the bell: low Q = wide and gentle, high Q = narrow and precise.', 'Larghezza della bell: Q basso = larga e dolce, Q alto = stretta e precisa.'],
  Dyn: ['Dynamic range of the band. Negative: the band turns down only when it gets louder than the threshold (tames resonances, harsh vocals, boomy bass). Positive: it turns up when loud. 0 = static EQ.', 'Range dinamico della banda. Negativo: la banda si abbassa solo quando supera il threshold (doma risonanze, voci aspre, bassi che rimbombano). Positivo: si alza quando è forte. 0 = EQ statico.'],
  Thr: ['Level of the band above which the dynamic part starts working. The dashed line on the graph shows the full range, the light line the movement now.', 'Livello della banda oltre il quale parte la dinamica. La linea tratteggiata nel grafico mostra il range massimo, la linea chiara il movimento attuale.'],
  dynAttack: ['How fast the dynamic bands react.', 'Quanto in fretta reagiscono le bande dinamiche.'],
  dynRelease: ['How fast the dynamic bands come back.', 'Quanto in fretta tornano le bande dinamiche.'],
  bassMono: ['Cuts the side (or the right channel in L/R mode) below this frequency: mono bass, tighter low end, safer for vinyl and clubs.', 'Taglia il Side (o il destro in modalità L/R) sotto questa frequenza: bassi mono, low end più compatto, più sicuro per vinile e club.'],
  Threshold: ['Level above which the band is compressed.', 'Livello oltre il quale la banda viene compressa.'],
  Ratio: ['How much it compresses above the threshold: 2:1 gentle, 4:1 firm, 10:1 almost a limiter.', 'Quanto comprime sopra il threshold: 2:1 dolce, 4:1 deciso, 10:1 quasi un limiter.'],
  Attack: ['Time to react: short = catches the transients, long = lets them through (more punch).', 'Tempo di reazione: corto = prende i transienti, lungo = li lascia passare (più punch).'],
  Release: ['Time to come back after the compression.', 'Tempo per tornare dopo la compressione.'],
  Makeup: ['Level after the compression of the band.', 'Livello della banda dopo la compressione.'],
  xoverLow: ['Crossover between low and mid band.', 'Crossover tra banda bassa e media.'],
  xoverHigh: ['Crossover between mid and high band.', 'Crossover tra banda media e alta.'],
  compLink: ['100 %: left and right get the same compression (stable image). Lower: each side is compressed on its own (wider, less stable).', '100 %: sinistro e destro ricevono la stessa compressione (immagine stabile). Meno: ogni lato si comprime per conto suo (più largo, meno stabile).'],
  widthLow: ['Width of the low band only (below the low / mid crossover). Less than 100 % tightens the bass.', 'Width della sola banda bassa (sotto il crossover basso / medio). Sotto il 100 % compatta i bassi.'],
  widthMid: ['Width of the mid band.', 'Width della banda media.'],
  widthHigh: ['Width of the high band: a little more opens the air and the reverbs.', 'Width della banda alta: un po\' di più apre l\'aria e i riverberi.'],
  widthXLow: ['Crossover between the low and the mid width band.', 'Crossover tra la banda bassa e media della larghezza.'],
  widthXHigh: ['Crossover between the mid and the high width band.', 'Crossover tra la banda media e alta della larghezza.'],
  limThreshold: ['Like a maximizer: lower the threshold to make the master louder. The ceiling stays fixed, the limiter does the rest.', 'Come un maximizer: abbassa il threshold per alzare il volume del master. Il ceiling resta fermo, il limiter fa il resto.'],
  ceiling: ['Maximum output level, in true peak (dBTP). −1 dBTP is safe for streaming.', 'Livello massimo in uscita, in true peak (dBTP). −1 dBTP è sicuro per lo streaming.'],
  limiterRelease: ['Release of the limiter. With Auto release on it is the starting point of the automatic release.', 'Release del limiter. Con l\'auto release acceso è il punto di partenza dell\'auto release.'],
  deessThr: ['Level of the sibilants above which the de-esser turns them down.', 'Livello delle sibilanti oltre il quale il de-esser le abbassa.'],
  transAttack: ['Above zero: more punch on kick and snare. Below zero: softer hits.', 'Sopra zero: più punch su cassa e rullante. Sotto zero: colpi più morbidi.'],
  transSustain: ['Above zero: longer tails and more room. Below zero: drier.', 'Sopra zero: code più lunghe e più ambiente. Sotto zero: più asciutto.'],
  satMix: ['Blend between clean and saturated (parallel saturation).', 'Miscela tra pulito e saturato (saturazione parallela).'],
  clipKnee: ['0 % = hard clip (loudest, brightest), 100 % = round curve from 6 dB under the ceiling (warmest). 30–50 % is a good start.', '0 % = clipping duro (più forte, più brillante), 100 % = curva rotonda da 6 dB sotto il ceiling (più caldo). 30–50 % è un buon punto di partenza.'],
  clipThreshold: ['Level where the soft clipping starts. Keep it 1–3 dB above the limiter work to shave only the sharpest peaks.', 'Livello dove inizia il clipping morbido. Tienilo 1–3 dB sopra il lavoro del limiter per tagliare solo i picchi più aguzzi.'],
  glueThreshold: ['Level above which the bus compressor starts working. For glue, aim at 1–3 dB of reduction on the loud parts.', 'Livello oltre il quale lavora il compressore da bus. Per incollare il mix punta a 1–3 dB di riduzione nelle parti forti.'],
  glueRatio: ['2:1 is the classic mix-bus glue, 4:1 holds more, 10:1 is almost a limiter.', '2:1 è il classico "glue" da bus, 4:1 tiene di più, 10:1 è quasi un limiter.'],
  glueHpf: ['High-pass on the detector: the kick and the sub do not make the whole mix pump. 60–100 Hz is typical.', 'High-pass sul detector: cassa e sub non fanno pompare tutto il mix. Tipico 60–100 Hz.'],
  glueMix: ['Parallel compression: below 100 % the dry signal is blended back in.', 'Compressione parallela: sotto il 100 % rientra il segnale non compresso.'],
  glueMakeup: ['Level after the bus compressor.', 'Livello dopo il compressore da bus.'],
  gain: ['Gain into the limiter (the opposite of the threshold).', 'Gain verso il limiter (il contrario del threshold).'],
  // 1.5
  clipGain: ['Drive into the clipper: the ceiling stays fixed, more gain = more peaks shaved and a louder master.', 'Spinta nel clipper: il ceiling resta fermo, più gain = più picchi tagliati e master più forte.'],
  clipOut: ['Level after the clipper.', 'Livello dopo il clipper.'],
  clipType: ['Sat: the positive half-wave saturates earlier, even harmonics like an analog stage. Off: clean clipping, odd harmonics only when it clips.', 'Sat: la semionda positiva satura prima, armoniche pari come uno stadio analogico. Spento: clipping pulito, armoniche dispari solo quando taglia.'],
  stShuffleFreq: ['Below this frequency the Space control widens or narrows the stereo image (shuffling).', 'Sotto questa frequenza il comando Space allarga o stringe lo stereo image (shuffling).'],
  stSpace: ['Side level below the shuffle frequency: positive = wider, warmer low end; negative = tighter, more mono bass.', 'Livello del Side sotto la frequenza di shuffle: positivo = bassi più larghi e caldi; negativo = bassi più stretti, più mono.'],
  stInTrim: ['Level into the stereo module.', 'Livello in ingresso al modulo stereo.'],
  stOutTrim: ['Level after the stereo module.', 'Livello dopo il modulo stereo.'],
  width: ['Overall stereo width as side gain: 0 dB untouched, +6 dB double side, −6 dB half side.', 'Stereo width come gain del Side: 0 dB invariata, +6 dB Side doppio, −6 dB metà Side.'],
  deessMode: ['Full mix: detection on the Mid only and the cut only on the sibilant band, never wideband. Solo vocal: a wider sibilant curve for a voice track.', 'Full mix: detection solo sul Mid e taglio solo sulla banda delle sibilanti, mai wideband. Solo vocal: curva delle sibilanti più larga, per una traccia vocale.'],
  deessSens: ['How easily a sound is taken as a sibilant: higher = more S, T and Z are treated.', 'Quanto facilmente un suono viene preso per sibilante: più alta = più S, T e Z trattate.'],
  deessAmount: ['How deep the sibilants EQ cuts, as a share of the range.', 'Quanto taglia l\'EQ delle sibilanti, in proporzione alil range.'],
  deessAuto: ['Adapts the detection to the running level of the track, so it works the same on quiet and loud parts.', 'Adatta la detection al livello del brano, così lavora uguale nelle parti piano e forti.'],
  deessSmooth: ['Detector speed: low = fast and sharp, high = slow and smooth.', 'Velocità del detector: bassa = rapido e preciso, alta = lento e morbido.'],
  deessVoiced: ['Gentle high shelf on the voiced parts (not the sibilants): can also brighten.', 'High shelf delicato sulle parti con voce (non sulle sibilanti): può anche schiarire.'],
  deessOut: ['Level after the de-esser.', 'Livello dopo il de-esser.'],
  deessMix: ['Blend between the dry and the de-essed signal.', 'Miscela tra segnale originale e trattato.'],
  deessListen: ['Listen only to the voiced or only to the sibilant parts (monitoring only: the export is never affected).', 'Ascolta solo le parti con voce o solo le sibilanti (solo ascolto: l\'export non cambia mai).'],
  deessFreq: ['Centre of the sibilants EQ: 5–8 kHz for most voices.', 'Centro dell\'EQ delle sibilanti: 5–8 kHz per la maggior parte delle voci.'],
  deessRange: ['Maximum cut of the sibilants EQ.', 'Taglio massimo dell\'EQ delle sibilanti.'],
  glueOs: ['Runs detector and gain at 2 or 4 times the sample rate: cleaner on fast attacks.', 'Detector e gain a 2 o 4 volte la frequenza di campionamento: più pulito con attacchi veloci.'],
  glueAttack: ['Stepped like the console: 30 ms lets the transients through and keeps the punch; 0.1–3 ms catches them.', 'A scatti come sulla console: 30 ms lascia passare i transienti e tiene il punch; 0,1–3 ms li prende.'],
  glueRelease: ['Stepped release 0.1–1.2 s; A = automatic: fast after single hits, slow on dense parts (no pumping).', 'Release a scatti 0,1–1,2 s; A = automatico: veloce dopo i colpi isolati, lento sulle parti dense (niente pompaggio).'],
  Range: ['Maximum gain change of the band: limits how much it can compress or expand.', 'Massima variazione di gain della banda: limita quanto può comprimere o espandere.'],
  Expand: ['Compress above the threshold, or expand downwards below it.', 'Comprime sopra il threshold, o espande verso il basso sotto il threshold.'],
  compKnee: ['Soft knee width around the threshold, shared by all bands.', 'Width del knee morbido intorno al threshold, comune a tutte le bande.'],
  compLookahead: ['Looks 5 ms ahead so the compressor catches the attacks (adds 5 ms of latency).', 'Guarda 5 ms avanti così il compressore prende gli attacchi (aggiunge 5 ms di latenza).'],
  satDrive: ['How hard the signal hits the saturation (0–10 on the scale, 24 dB in all).', 'Quanto il segnale spinge nella saturazione (0–10 sulla scala, 24 dB in tutto).'],
  satPunish: ['+12 dB of extra drive for heavy colour.', '+12 dB di drive in più per un colore pesante.'],
  satLowCut: ['High-pass on the saturated signal only (left end = off).', 'High-pass solo sul segnale saturato (tutto a sinistra = spento).'],
  satThump: ['Resonant bump at the low cut frequency.', 'Gobba risonante alla frequenza del low cut.'],
  satTone: ['Tilt after the saturation: dark to bright.', 'Inclinazione dopo la saturazione: da scuro a brillante.'],
  satHighCut: ['Low-pass on the saturated signal only (right end = off).', 'Low-pass solo sul segnale saturato (tutto a destra = spento).'],
  satSteep: ['Steeper filters: 24 instead of 12 dB per octave.', 'Filtri più ripidi: 24 invece di 12 dB per ottava.'],
  satOut: ['Level after the saturation.', 'Livello dopo la saturazione.'],
  satAuto: ['Automatic level compensation: you judge the colour, not the volume.', 'Compensazione automatica del livello: giudichi il colore, non il volume.'],
  satFocus: ['Keep high: saturates only below the focus frequency. Keep low: only above it. Neutral: everything.', 'Keep high: satura solo sotto la frequenza di focus. Keep low: solo sopra. Neutro: tutto.'],
  satFocusFreq: ['Split frequency of the focus.', 'Frequenza di divisione del focus.'],
  transPump: ['Shapes the part right after the attack: positive = more body and pump, negative = tighter.', 'Modella la parte subito dopo l\'attack: positivo = più corpo e pump, negativo = più asciutto.'],
  transSpeed: ['Speed of the envelopes: slow for full mixes, fast for drums.', 'Velocità degli inviluppi: lenta per i mix completi, veloce per la batteria.'],
  transClip: ['Soft clips the output at 0 dBFS, so boosted attacks never go over.', 'Clipping morbido dell\'uscita a 0 dBFS, così gli attacchi esaltati non vanno mai oltre.'],
  transMix: ['Blend between dry and shaped signal.', 'Miscela tra segnale originale e modellato.'],
  peqLfBoost: ['Broad low boost at the stepped frequency. With the low cut at the same time you get the classic resonant shelf.', 'Esaltazione larga dei bassi alla frequenza a scatti. Insieme al taglio dei bassi dà il classico shelf risonante.'],
  peqLcCut: ['Low attenuation (shelf) at its own stepped frequency.', 'Attenuazione dei bassi (shelf) alla sua frequenza a scatti.'],
  peqMbBoost: ['Broad mid boost.', 'Esaltazione larga dei medi.'],
  peqMcCut: ['Mid cut.', 'Attenuazione dei medi.'],
  peqHbBoost: ['High boost; Bandwidth sets how broad it is.', 'Esaltazione degli alti; Larghezza decide quanto è ampia.'],
  peqHbQ: ['Width of the high boost: sharp (left) to broad (right).', 'Larghezza dell\'esaltazione alta: stretta (sinistra) o ampia (destra).'],
  peqHcCut: ['High attenuation (shelf) at its stepped frequency.', 'Attenuazione degli alti (shelf) alla sua frequenza a scatti.'],
  peqLmBoost: ['Low-mid boost: one passive resonator, broad with a little boost, more focused with a lot.', 'Boost dei medio-bassi: un solo risonatore passivo, largo con poco boost, più concentrato con tanto.'],
  peqLmCut: ['Low-mid cut at the same frequency, broader than the boost: boost and cut together leave a focused peak with a dip on each side.', 'Cut dei medio-bassi alla stessa frequenza, più largo del boost: boost e cut insieme lasciano una punta concentrata con una buca ai lati.'],
  peqLmQ: ['Bandwidth of the low-mid band: sharp (left) to broad (right).', 'Larghezza della banda dei medio-bassi: stretta (sinistra) o ampia (destra).'],
  peqHmBoost: ['High-mid boost: one passive resonator, broad with a little boost, more focused with a lot.', 'Boost dei medio-alti: un solo risonatore passivo, largo con poco boost, più concentrato con tanto.'],
  peqHmCut: ['High-mid cut at the same frequency, broader than the boost: boost and cut together leave a focused peak with a dip on each side.', 'Cut dei medio-alti alla stessa frequenza, più largo del boost: boost e cut insieme lasciano una punta concentrata con una buca ai lati.'],
  peqHmQ: ['Bandwidth of the high-mid band: sharp (left) to broad (right).', 'Larghezza della banda dei medio-alti: stretta (sinistra) o ampia (destra).'],
  peqMode: ['Stereo: both channels with the same settings. Dual mono: each channel is an independent mono unit with its own controls.', 'Stereo: i due canali con le stesse impostazioni. Dual mono: ogni canale è un\'unità mono indipendente con i suoi comandi.'],
  peqRLink: ['In Dual mono the right channel follows the left. Switch it off to set the right channel on its own (it starts from the left settings).', 'In Dual mono il canale destro segue il sinistro. Spegnilo per regolare il destro da solo (parte dalle impostazioni del sinistro).'],
  peqOut: ['Level after the passive EQ.', 'Livello dopo il passive EQ.'],
  colorThreshold: ['Level above which the colour compressor works.', 'Livello oltre il quale lavora il Colour compressor.'],
  colorRatio: ['Starting ratio: it grows with the level over the threshold, like a vari-mu.', 'Ratio di partenza: cresce con il livello oltre il threshold, come un vari-mu.'],
  colorAttack: ['Attack of the colour compressor.', 'Attack del Colour compressor.'],
  colorRelease: ['Release; with Auto it becomes program dependent (two time constants).', 'Release; con Auto diventa dipendente dal programma (due costanti di tempo).'],
  colorAuto: ['Program-dependent release: fast on hits, slow on sustained parts.', 'Release dipendente dal programma: veloce sui colpi, lento sulle parti sostenute.'],
  colorHpf: ['High-pass on the detector: the bass does not drive the compression.', 'High-pass sul detector: i bassi non comandano la compressione.'],
  colorDrive: ['Tube and transformer harmonics, level compensated.', 'Armoniche tube e transformer, livello compensato.'],
  colorMix: ['Parallel compression: below 100 % the dry signal is blended back in.', 'Compressione parallela: sotto il 100 % rientra il segnale non compresso.'],
  colorMakeup: ['Level after the colour compressor.', 'Livello dopo il Colour compressor.'],
  colorMs: ['Stereo: one detector. M/S: Mid and Side detected apart, the Side is compressed less.', 'Stereo: un solo detector. M/S: Mid e Side rilevati a parte, il Side si comprime meno.']
};
function helpFor(id) {
  if (typeof instBaseId === 'function') id = instBaseId(id);  // 1.6 [aggancio istanze.js]: deess2Sens -> deessSens
  let h = HELP[id];
  if (!h) {
    if (/Dyn$/.test(id)) h = HELP.Dyn; else if (/Thr$/.test(id)) h = HELP.Thr; else if (/Q$/.test(id)) h = HELP.Q;
    else if (/Freq$/.test(id)) h = HELP.Freq; else if (/Gain$/.test(id)) h = HELP.Gain;
    else if (/Threshold$/.test(id)) h = HELP.Threshold; else if (/Ratio$/.test(id)) h = HELP.Ratio; else if (/Attack$/.test(id)) h = HELP.Attack;
    else if (/Release$/.test(id)) h = HELP.Release; else if (/Makeup$/.test(id)) h = HELP.Makeup;
    else if (/Range$/.test(id)) h = HELP.Range; else if (/Expand$/.test(id)) h = HELP.Expand;
  }
  return h ? h[LANG.cur === 'it' ? 1 : 0] : '';
}

// ---------- riquadro informativo al passaggio del mouse (anche nel plugin, dove i tooltip nativi non compaiono)
(() => {
  const tip = $('tip'); let el = null, timer = null;
  const hide = () => { clearTimeout(timer); tip.hidden = true; if (el && el.dataset.tipTitle != null) { el.title = el.dataset.tipTitle; delete el.dataset.tipTitle; } el = null; };
  document.addEventListener('mouseover', e => {
    const t = e.target.closest && e.target.closest('[title]:not([title=""]),[data-tip-title]');
    if (t === el) return;
    hide();
    if (!t || document.body.classList.contains('notips')) return;
    el = t;
    el.dataset.tipTitle = el.title; el.title = '';  // niente tooltip nativo sopra il nostro
    timer = setTimeout(() => {
      if (!el) return;
      const txt = el.dataset.tipTitle; if (!txt) return;
      const parts = txt.split(' — ');
      tip.innerHTML = parts.length > 1 ? `<b>${esc(parts[0])}</b>${esc(parts.slice(1).join(' — '))}` : esc(txt);
      tip.hidden = false;
      const r = el.getBoundingClientRect(), tw = Math.min(320, innerWidth - 16);
      tip.style.maxWidth = tw + 'px';
      let x = r.left + r.width / 2 - tip.offsetWidth / 2, y = r.bottom + 8;
      x = Math.max(8, Math.min(innerWidth - tip.offsetWidth - 8, x));
      if (y + tip.offsetHeight > innerHeight - 8) y = r.top - tip.offsetHeight - 8;
      tip.style.left = x + 'px'; tip.style.top = Math.max(8, y) + 'px';
    }, 450);
  });
  document.addEventListener('pointerdown', hide, true);
  document.addEventListener('wheel', hide, { passive: true, capture: true });
  window.addEventListener('blur', hide);
})();


// ======================================================================
// PRECISION 1.5 · pannelli in stile hardware: manopole con scala serigrafata, manopole a scatti, LED,
// strumenti ad ago con balistica, barre a segmenti, grafici a 60 fps. Aspetto PRECISION (scuro, Ice e Amber).
// ======================================================================
const HWS = { band: 'mid', over: [0, 0], ring: null, ringT: 0, ringStep: 0, msOff: null };
const HWR = [];   // aggiornamenti di LED, segmenti e testi dopo ogni cambio di parametro
const HWD = {};   // disegni a 60 fps del pannello visibile: mod -> [f(dt)]
const ICE = '#5DB6E8', AMB = '#E8A935', WARN = '#E8705A', VIO = '#B79CFF';
const BAND_COL = { low: AMB, mid: ICE, high: VIO };
const has = id => S.byId[id] != null;
const clamp = (v, a, b) => Math.max(a, Math.min(b, v));
function hx(tag, cls, html) { const e = document.createElement(tag); if (cls) e.className = cls; if (html != null) e.innerHTML = html; return e; }
// 1.6 beta · sistema grafico hardware (hw.css, hw-components.js): ogni pannello e' un .hw-module con la targhetta in
// alluminio, il corpo con le facce in grafite (.hw-face hw-screws) e le finestre in vetro (.hw-glass) per i grafici.
// Istanze: i costruttori scrivono solo dentro il loro pannello (pm) e risolvono gli id dei parametri con pid(), cosi'
// lo stesso costruttore potra' disegnare una seconda istanza ("Passive EQ 2") con un prefisso / suffisso diverso.
let PID = id => id;
const pid = id => PID(id);
// 1.6 istanze: id dell'istanza n (deessFreq -> deess2Freq, peqRLfFreq -> peq2RLfFreq); n = 1 lascia gli id come sono
const instPid = n => n === 1 ? (id => id) : (id => id.replace(/^(deess|trans|sat|clip|glue|peq|color)(?=[A-Z]|$)/, '$1' + n));
// numero d'istanza di un pannello dal suo data-pmod ("deess2" -> 2, "deess" -> 1)
const pmNum = pm => { const m = /^(?:deess|trans|sat|clip|glue|peq|color)([23])$/.exec(pm.dataset.pmod || ''); return m ? Number(m[1]) : 1; };
// indice nel vettore dyn dei meter: per le istanze 2 e 3 lo slot dell'istanza (impostato da instances.js), come PID
let DYNIX = i => i;
// i disegni leggono i parametri con gli id dell'istanza 1: per le altre istanze una vista che li traduce
const paramView = P => P('deessOn') === 'deessOn' ? S.params : new Proxy({}, { get: (_, k) => typeof k === 'string' ? S.params[P(k)] : undefined, has: (_, k) => typeof k === 'string' && P(k) in S.params });
function face(title, cls, sub) {
  const f = hx('div', 'hw-face hw-screws ' + (cls || ''));
  if (title) { const h = hx('div', 'hw-sec'); h.append(hx('b', '', esc(T(title)))); if (sub) h.append(hx('small', '', esc(T(sub)))); f.append(h); }
  return f;
}
const hrow = (cls, ...k) => { const r = hx('div', 'hrow ' + (cls || '')); r.append(...k.filter(Boolean)); return r; };
const hcol = (cls, ...k) => { const r = hx('div', 'hcol ' + (cls || '')); r.append(...k.filter(Boolean)); return r; };
const vsep = () => hx('div', 'hw-vsep');
const drawer = (mod, f) => (HWD[mod] = HWD[mod] || []).push(f);
const hwRefresh = () => { for (const f of HWR) f(); };
// targhetta + corpo del modulo; power = interruttore IN illuminato sulla targhetta (opt: 1 acceso / 2 spento, altri 0 / 1)
function hwModule(pm, name, o = {}) {
  const m = hx('div', 'hw-module hwm ' + (o.cls || '')), plate = hx('div', 'hw-plate hw-alu');
  const sym = hx('img', 'hw-sym'); sym.src = 'logo.svg'; sym.alt = '';
  const n = pmNum(pm);
  plate.append(hx('i', 'hw-screw'), sym, hx('span', 'hw-name', esc(T(name) + (n > 1 ? ' ' + n : ''))));
  if (o.sub) plate.append(hx('span', 'hw-plsub hw-hide-narrow', esc(T(o.sub))));
  plate.append(hx('span', 'hw-family', 'PRECISION · Feliciano Chiriaco Plugins'));
  if (o.power) { const p = powerLed(o.power, o.opt !== false); if (p) plate.append(p); }
  const sc = hx('i', 'hw-screw'); sc.style.setProperty('--rot', '-40deg'); plate.append(sc);
  const body = hx('div', 'hw-body'); m.append(plate, body); pm.append(m);
  return body;
}
// finestra di vetro con una tela che la riempie
function glass(cls) { const g = hx('div', 'hw-glass hw-win ' + (cls || '')), cv = hx('canvas'); g.append(cv); return [g, cv]; }

// manopola di un parametro, con eventuali scatti / scala / formato / cappuccio propri (info.cap)
function mkKnob(id0, label, size, extra) {
  const id = pid(id0), base = S.byId[id]; if (!base) return null;
  const info = Object.assign({}, base, { id: id0 }, extra || {});  // id dell'istanza 1: stessa scala, colore e formato
  if (info.steps) { info.steps = info.steps.filter(v => v >= base.min - 1e-9 && v <= base.max + 1e-9); if (!info.steps.length) delete info.steps; }
  const k = new Knob(info, T(label), v => setParam(id, v), size);
  const hp = helpFor(id0);
  k.el.title = T(label) + ' — ' + (hp ? hp + ' · ' : '') + T('double click') + ': ' + fmtParam(info, info.default);
  k.set(S.params[id] ?? info.default, false);
  (knobs[id] = knobs[id] || []).push(k);
  k.el.dataset.param = id;
  return k.el;
}
// manopola che mostra un valore derivato (piu' parametri o un'altra scala)
function proxyKnob(info, label, size, onChange, ids, view, help) {
  if (!ids.every(has)) return null;
  const k = new Knob(info, T(label), onChange, size);
  k.el.title = T(label) + ' — ' + help + ' · ' + T('double click') + ': ' + fmtParam(info, info.default);
  const sync = { el: k.el, set: () => k.set(view(), false) };
  k.el.dataset.param = ids.join(' ');
  for (const id of ids) (knobs[id] = knobs[id] || []).push(sync);
  sync.set();
  return k.el;
}
// tasto meccanico con LED (latching): lo stato lo dice il parametro, aggiornato da HWR anche con l'automazione
const BTN_COL = { amber: 'amber', red: 'coral', coral: 'coral' };
function led(label, title, isOn, onClick, cls) {
  const b = HW.HWButton(T(label), { color: BTN_COL[cls] || '', latching: false });
  b.classList.remove('momentary'); b.setAttribute('aria-pressed', 'false');
  if (title) b.title = T(label) + ' — ' + title;
  b.onclick = onClick;
  HWR.push(() => b.setAttribute('aria-pressed', String(!!isOn())));
  return b;
}
const rp = id => Math.round(S.params[id] || 0);
const ledParam = (id0, label, cls, on = 1, off = 0) => { const id = pid(id0); if (!has(id)) return null; const b = led(label, helpFor(id0), () => rp(id) === on, () => setParam(id, rp(id) === on ? off : on), cls); b.dataset.param = id; return b; };
// IN illuminato: modulo facoltativo acceso (1) o spento (2); moduli fissi 1 / 0
function powerLed(id0, opt = true) {
  const id = pid(id0); if (!has(id)) return null;
  const isOn = () => opt ? rp(id) === 1 : (S.params[id] || 0) >= 0.5;
  const b = HW.HWIllum(T('In')); b.classList.add('hw-power'); b.title = T('In') + ' — ' + T('On / off'); b.dataset.param = id;
  b.onclick = () => setParam(id, opt ? (isOn() ? 2 : 1) : (isOn() ? 0 : 1));
  HWR.push(() => b.setAttribute('aria-pressed', String(isOn())));
  return b;
}
// gruppo di tasti con LED (una sola scelta accesa)
function hseg(id0, opts, title, cls) {
  const id = pid(id0); if (!has(id)) return null;
  const g = HW.HWBtnGroup(opts.map(([v, l]) => [v, T(l)]), Math.round(S.params[id] ?? -99), v => setParam(id, Number(v)));
  g.el.classList.add('hseg', ...(cls || '').split(' ').filter(Boolean)); if (title) g.el.title = title; g.el.dataset.param = id;
  HWR.push(() => g.set(Math.round(S.params[id] ?? -99)));
  return g.el;
}
// display LCD che si aggiorna da solo (testo cambiato solo quando serve)
function lcd(label, unit, o = {}) { const l = HW.HWLcd(T(label), '–', unit, o); let last = null; return { el: l.el, set: t => { if (t !== last) { last = t; l.set(t); } } }; }
const cvs = cls => hx('canvas', cls || '');
const shown = el => el && el.offsetParent !== null;
const dyn = i => (S.dyn && S.dyn[i]) || 0;

// ---------- strumento ad ago: quadrante crema retroilluminato del sistema hardware (HWNeedle), balistica a molla in JS
// kind 'gr' (20..0 dB), 'vu' (-20..+3, map trasforma il valore), 'drive' (0..18)
class Needle {
  constructor(parent, o) {
    this.o = Object.assign({ max: 20, hz: 1.7, zeta: 0.72, kind: 'gr' }, o);
    this.m = HW.HWNeedle({ kind: this.o.kind, title: this.o.title ? T(this.o.title).toUpperCase() : undefined });
    this.el = this.m.el; if (parent) parent.append(this.el);
    this.x = 0; this.v = 0;
  }
  step(target, dt) {  // molla smorzata: sale in ~300 ms con un minimo di rimbalzo, come un VU vero
    const w = 2 * Math.PI * this.o.hz, n = Math.max(1, Math.ceil(dt / 0.004)), h = dt / n;
    for (let i = 0; i < n; i++) { const a = w * w * (target - this.x) - 2 * this.o.zeta * w * this.v; this.v += a * h; this.x += this.v * h; }
    this.x = clamp(this.x, -0.02 * this.o.max, this.o.max * 1.04);
  }
  draw() { if (!shown(this.el)) return; this.m.set(this.o.map ? this.o.map(this.x) : this.x); }
}

// ---------- barra verticale a segmenti (livello dal basso, riduzione dall'alto), tenuta del picco
class Bars {
  constructor(parent, o) {
    this.o = Object.assign({ ch: ['L', 'R'], min: -30, max: 6, marks: [6, 0, -6, -12, -18, -24, -30], mode: 'level', title: '' }, o);
    this.box = hx('div', 'bars ' + (this.o.cls || ''));
    if (this.o.title) this.box.append(hx('div', 'bt', esc(T(this.o.title))));
    this.cv = cvs(); this.box.append(this.cv); parent.append(this.box);
    this.v = this.o.ch.map(() => this.o.mode === 'gr' ? 0 : this.o.min); this.pk = this.v.slice(); this.pkT = this.v.map(() => 0);
  }
  step(targets, dt) {
    const o = this.o, now = performance.now();
    targets.forEach((t, i) => {
      if (t == null || !isFinite(t)) t = o.mode === 'gr' ? 0 : o.min;
      let v = this.v[i];
      if (o.mode === 'gr') v = t > v ? v + (t - v) * (1 - Math.exp(-dt / 0.008)) : v + (t - v) * (1 - Math.exp(-dt / 0.25));
      else v = t > v ? t : Math.max(t, v - 26 * dt);  // ritorno 26 dB/s
      this.v[i] = v;
      const hot = o.mode === 'gr' ? v : v;
      if (hot >= this.pk[i] || now - this.pkT[i] > 1400) { this.pk[i] = hot; this.pkT[i] = now; }
    });
  }
  draw() {
    const cv = this.cv; if (!shown(cv)) return;
    const { g, w, h } = fitCanvas(cv), o = this.o, n = o.ch.length;
    g.clearRect(0, 0, w, h);
    const sw = o.noScale ? 2 : 20, top = 4, bot = h - (n > 1 ? 13 : 4), H = bot - top, bw = Math.min(9, (w - sw - 3 * (n - 1)) / n);
    const yOf = v => o.mode === 'gr' ? top + H * clamp(v / o.max, 0, 1) : top + H * (1 - clamp((v - o.min) / (o.max - o.min), 0, 1));
    g.font = '600 8px Inter, sans-serif'; g.textAlign = 'right'; g.textBaseline = 'middle';
    for (const m of o.marks) { const y = yOf(m); g.fillStyle = '#A9B6BE'; g.fillText(o.mode === 'gr' ? (m ? '−' + m : '0') : (m > 0 ? '+' + m : String(m).replace('-', '−')), sw - 4, y); g.fillStyle = 'rgba(255,255,255,.12)'; g.fillRect(sw - 2, y, 2, 1); }
    const seg = 3, gap = 1;
    for (let c = 0; c < n; c++) {
      const x = sw + c * (bw + 3);
      g.fillStyle = '#050607'; g.fillRect(x - 1, top - 1, bw + 2, H + 2);
      for (let y = bot - seg; y >= top; y -= seg + gap) {
        const fr = (bot - y) / H;  // 0 in basso
        let lit, col;
        if (o.mode === 'gr') { lit = y < yOf(this.v[c]); col = fr < 0.35 ? WARN : AMB; }
        else { lit = y >= yOf(this.v[c]); const db = o.min + (o.max - o.min) * fr; col = o.col ? o.col(fr) : db > -1 ? WARN : db > -3 ? AMB : db > -12 ? '#E9E3D8' : ICE; }  // zone del sistema hardware
        g.fillStyle = lit ? col : col + '22';
        if (lit) { g.shadowColor = col; g.shadowBlur = 4; } g.fillRect(x, y, bw, seg); g.shadowBlur = 0;
      }
      const py = yOf(this.pk[c]);
      if (o.mode === 'gr' ? this.pk[c] > 0.05 : this.pk[c] > o.min + 0.5) { g.fillStyle = '#F3EFE8'; g.fillRect(x, py - 1, bw, 1.5); }
      if (n > 1) { g.fillStyle = '#A9B6BE'; g.textAlign = 'center'; g.font = '700 8px Inter, sans-serif'; g.fillText(o.ch[c], x + bw / 2, h - 5); g.textAlign = 'right'; }
    }
  }
  tick(targets, dt) { this.step(targets, dt); this.draw(); }
}

// griglia di frequenza comune ai grafici
function freqGrid(g, x0, w, top, h, fMin, fMax, ticks) {
  const X = f => x0 + w * Math.log(f / fMin) / Math.log(fMax / fMin);
  g.font = '600 9px Inter, sans-serif'; g.textAlign = 'center'; g.textBaseline = 'alphabetic';
  for (const f of ticks) { const x = X(f); g.fillStyle = 'rgba(255,255,255,.05)'; g.fillRect(Math.round(x), top, 1, h); g.fillStyle = '#8EA3AE'; const lb = fLabel(f), hw = g.measureText(lb).width / 2;
    g.textAlign = x + hw > x0 + w ? 'right' : x - hw < x0 ? 'left' : 'center'; g.fillText(lb, g.textAlign === 'right' ? x0 + w : g.textAlign === 'left' ? x0 : x, top + h + 11); }
  g.textAlign = 'center'; return X;
}
function specPath(g, spec, X, Y, fMin, fMax, w0, w) {
  // lo spettro del motore e' su 240 bande logaritmiche 20 Hz - 20 kHz
  g.beginPath(); const n = spec.length; let first = true;
  for (let i = 0; i < n; i++) { const f = 20 * Math.pow(1000, (i + 0.5) / n); if (f < fMin * 0.98 || f > fMax * 1.02) continue; const x = X(f), y = Y(spec[i]); if (first) { g.moveTo(x, y); first = false; } else g.lineTo(x, y); }
}
// spettro dal vivo ammorbidito a ogni fotogramma (i dati arrivano a ~30 Hz, il disegno va a 60)
const smoothSpec = (key, src, dt, st = HWS) => {
  if (!src) return st[key] || null;
  let a = st[key]; if (!a || a.length !== src.length) a = st[key] = Array.from(src);
  const k = 1 - Math.exp(-dt / 0.06); for (let i = 0; i < a.length; i++) a[i] += (src[i] - a[i]) * k;
  return a;
};
const powDb = arr => { let s = 0; for (const v of arr) s += Math.pow(10, v / 10); return 10 * Math.log10(s + 1e-20); };

// ======================================================================
// 1. Clipper
// ======================================================================
function buildClip(pm) {
  const MOD = pm.dataset.pmod, DX = DYNIX, pv = paramView(PID), dy = i => dyn(DX(i));
  const body = hwModule(pm, 'Clipper', { power: 'clipOn', sub: 'oversampled soft clipper' });
  const main = face('Clipper', 'hw-grow cl-main');
  const kn = hrow('cl-big',
    mkKnob('clipGain', 'Gain', 'xl', { scale: [0, 3, 6, 9, 12, 15, 18] }),
    mkKnob('clipKnee', 'Slope', 'l', { scale: [[0, 'HARD'], [50, '50'], [100, 'SOFT']] }),
    mkKnob('clipOut', 'Output', 'l', { scale: [-18, -12, -6, 0, 6] }));
  const side = hcol('cl-side',
    ledParam('clipType', 'Sat', 'amber'),
    mkKnob('clipThreshold', 'Ceiling', 's', { scale: [-12, -6, 0] }),
    hseg('clipOs', [[0, '4x'], [1, '8x']], T('Clipping runs at 4 or 8 times the sample rate: no aliasing folding back into the audio band')));
  main.append(hrow('hw-fill', kn, vsep(), side));
  const tf = face('Transfer', 'cl-curve hw-hide-narrow', 'in · out'); const [tg, tcv] = glass(); tf.append(tg);
  const mf = face('Meters', 'cl-meters');
  const ovL = HW.HWLed('coral', false, true), ovR = HW.HWLed('coral', false, true);
  const ov = (l, t) => { const s = hx('span', 'hw-ledlab hw-legend dim'); s.append(l, document.createTextNode(t)); return s; };
  const overs = hrow('cl-overs', hx('span', 'hw-legend dim', esc(T('Over'))), ov(ovL, 'L'), ov(ovR, 'R'));
  const mrow = hrow('cl-mrow'); mf.append(overs, mrow);
  const mIn = new Bars(mrow, { ch: ['IN'], title: 'In', min: -30, max: 6 });
  const mGr = new Bars(mrow, { ch: ['GR'], title: 'GR', mode: 'gr', max: 20, marks: [0, 2, 4, 6, 10, 15, 20] });
  const mOut = new Bars(mrow, { ch: ['OUT'], title: 'Out', min: -30, max: 6 });
  body.append(main, tf, mf);
  const over = [0, 0];
  drawer(MOD, dt => {
    const hasM = S.dyn && S.dyn.length > DX(17);
    mIn.tick([hasM ? dy(16) : null], dt); mGr.tick([dy(11)], dt); mOut.tick([hasM ? dy(17) : null], dt);
    const now = performance.now();
    [12, 13].forEach((i, c) => { if (dy(i) >= 0.5) over[c] = now; [ovL, ovR][c].classList.toggle('clip', now - over[c] < 700); });
    drawClipCurve(tcv, hasM ? dy(16) : null, pv);
  });
}
function drawClipCurve(cv, inPk, p = S.params) {
  if (!shown(cv)) return;
  const { g, w, h } = fitCanvas(cv);
  g.fillStyle = '#06080A'; g.fillRect(0, 0, w, h);
  const lo = -24, hi = 6, L = 26, B = h - 16, X = v => L + (w - L - 6) * (v - lo) / (hi - lo), Y = v => B - (B - 6) * (v - lo) / (hi - lo);
  g.font = '600 8.5px Inter, sans-serif'; g.textAlign = 'right'; g.textBaseline = 'middle';
  for (let d = lo; d <= hi; d += 6) { g.fillStyle = 'rgba(255,255,255,.05)'; g.fillRect(L, Y(d), w - L - 6, 1); g.fillRect(X(d), 6, 1, B - 6); g.fillStyle = '#7D7570'; g.fillText(d > 0 ? '+' + d : String(d).replace('-', '−'), L - 4, Y(d)); }
  g.textAlign = 'center'; g.fillText(T('in') + ' dBFS', (L + w) / 2, h - 5);
  const c = p.clipThreshold ?? -1, kw = 6 * (p.clipKnee ?? 40) / 100, gain = p.clipGain || 0, out = p.clipOut || 0;
  const f = x => { const v = x + gain, x0 = c - kw; return (v < x0 ? v : kw < 0.01 ? c : c - kw * Math.exp(-(v - x0) / kw)) + out; };
  g.beginPath(); g.moveTo(X(lo), Y(lo)); g.lineTo(X(hi), Y(hi)); g.setLineDash([3, 3]); g.strokeStyle = 'rgba(255,255,255,.18)'; g.lineWidth = 1; g.stroke(); g.setLineDash([]);
  g.beginPath(); g.moveTo(X(c + out) - 0, Y(c + out)); g.lineTo(w - 6, Y(c + out)); g.strokeStyle = 'rgba(232,112,90,.45)'; g.stroke();
  g.beginPath(); for (let x = lo; x <= hi; x += 0.25) { const y = clamp(f(x), lo - 6, hi + 6); x === lo ? g.moveTo(X(x), Y(y)) : g.lineTo(X(x), Y(y)); }
  g.strokeStyle = AMB; g.lineWidth = 2; g.stroke();
  if (inPk != null && inPk > lo) {
    const x = clamp(inPk, lo, hi), y = f(x);
    g.beginPath(); g.arc(X(x), Y(clamp(y, lo, hi)), 4, 0, Math.PI * 2); g.fillStyle = ICE; g.shadowColor = ICE; g.shadowBlur = 8; g.fill(); g.shadowBlur = 0;
  }
}

// ======================================================================
// 2. Stereo
// ======================================================================
function buildWidth(pm) {
  const body = hwModule(pm, 'Stereo', { power: 'widthOn', opt: false, sub: 'image · shuffle · 3-band width' });
  body.classList.add('st-body');
  const r1 = hrow('st-r1'), r2 = hrow('st-r2');
  const fin = face('Input', 'st-io'); const inRow = hrow('st-iorow'); fin.append(inRow);
  const mIn = new Bars(inRow, { ch: ['M', 'S'], min: -48, max: 0, marks: [0, -12, -24, -36, -48] });
  inRow.append(mkKnob('stInTrim', 'Trim', 's', { scale: [-12, 0, 12] }) || hx('span'));
  const fsc = face('Image', 'st-scope hw-grow'); const [gg, gcv] = glass('gonio'); fsc.append(gg);
  const fw = face('Width', 'st-w');
  const wInfo = { id: 'widthDb', en: 'Width', it: 'Width', unit: 'dB', min: -6, max: 6, default: 0, scale: [-6, -3, 0, 3, 6], cap: 'shape',
    fmt: () => { const w = S.params[pid('width')]; return w < 0.005 ? 'mono' : sgn(20 * Math.log10(w), 1) + ' dB'; } };
  const wid = pid('width');
  const wk = proxyKnob(wInfo, 'Width', 'm', v => setParam(wid, Math.round(Math.pow(10, v / 20) * 100) / 100), [wid],
    () => S.params[wid] > 0.005 ? clamp(20 * Math.log10(S.params[wid]), -6, 6) : -6, helpFor('width'));
  if (wk) HWR.push(() => { const t = T('Width') + ' — ' + helpFor('width') + ' (' + Math.round((S.params[wid] || 0) * 100) + ' %)'; if (wk.dataset.tipTitle != null) wk.dataset.tipTitle = t; else wk.title = t; });
  const solo = has('msSolo') ? led('Solo side', T('Listen to the side only (monitoring only: the export is never affected)'), () => rp('msSolo') === 2, () => setParam('msSolo', rp('msSolo') === 2 ? 0 : 2), 'amber') : null;
  fw.append(hrow('hw-fill', wk, solo));
  const fsh = face('Shuffle', 'st-sh');
  fsh.append(hrow('hw-fill', mkKnob('stShuffleFreq', 'Freq', 's', { scale: [40, 100, 220, 400] }), mkKnob('stSpace', 'Space', 's', { scale: [-12, 0, 12] })));
  const fout = face('Output', 'st-io'); const outRow = hrow('st-iorow'); fout.append(outRow);
  outRow.append(mkKnob('stOutTrim', 'Trim', 's', { scale: [-12, 0, 12] }) || hx('span'));
  const mOut = new Bars(outRow, { ch: ['M', 'S'], min: -48, max: 0, marks: [0, -12, -24, -36, -48] });
  r1.append(fin, fsc, fw, fsh, fout);
  const fb = face('3-band width', 'st-bandw hw-grow');
  const [bg, bcv] = glass('bandcv');
  const wsc = { scale: [[0, '0'], [1, '100'], [2, '200']] };
  fb.append(hrow('st-bk', mkKnob('widthLow', 'Low', 's', wsc), mkKnob('widthXLow', 'Low / mid', 's'), mkKnob('widthMid', 'Mid', 's', wsc),
    mkKnob('widthXHigh', 'Mid / high', 's'), mkKnob('widthHigh', 'High', 's', wsc)), bg);
  r2.append(fb);
  body.append(r1, r2);
  drawer('width', dt => {
    // ingresso: canali A/B (Mid e Side) dell'ingresso; uscita: Mid e Side dagli ultimi campioni
    let om = -120, os = -120;
    const vs = V.vs || []; if (vs.length > 2) { let sm = 0, ss = 0, n = 0; for (let i = 0; i + 1 < vs.length; i += 2) { const m = 0.5 * (vs[i] + vs[i + 1]), s = 0.5 * (vs[i] - vs[i + 1]); sm += m * m; ss += s * s; n++; } om = 10 * Math.log10(sm / n + 1e-12); os = 10 * Math.log10(ss / n + 1e-12); }
    if (V.live && V.ca && vs.length) { const off = om - powDb(V.live); if (isFinite(off)) HWS.msOff = HWS.msOff == null ? off : HWS.msOff + (off - HWS.msOff) * 0.05; }
    const k = HWS.msOff ?? -30;
    mIn.tick(V.ca ? [powDb(V.ca) + k, powDb(V.cb) + k] : [null, null], dt);
    mOut.tick([om, os], dt);
    drawGonio(gcv); drawBandWidth(bcv);
  });
}
function drawGonio(cv) {
  if (!shown(cv)) return;
  const { g, w, h } = fitCanvas(cv), cx = w / 2, cy = h - 12, R = Math.min(w / 2 - 14, h - 26);
  // fosfori: il fotogramma precedente sbiadisce invece di sparire
  g.fillStyle = 'rgba(6,8,10,.28)'; g.fillRect(0, 0, w, h);
  if (V.vs && V.vs !== HWS.vsLast) {
    HWS.vsLast = V.vs; const pts = V.vs;
    g.fillStyle = 'rgba(140,205,240,.55)';
    for (let i = 0; i + 1 < pts.length; i += 2) {
      const l = pts[i], r = pts[i + 1], x = (r - l) * Math.SQRT1_2, y = Math.abs(l + r) * Math.SQRT1_2;
      const rad = Math.hypot(x, y), a = Math.atan2(x, y), rr = Math.min(1, Math.sqrt(rad) * 1.15) * R;  // scala compressa per vedere anche i passaggi piano
      g.fillRect(cx + rr * Math.sin(a) - 0.8, cy - rr * Math.cos(a) - 0.8, 1.7, 1.7);
    }
  }
  g.strokeStyle = 'rgba(233,226,216,.06)'; g.lineWidth = 1;
  g.beginPath(); g.arc(cx, cy, R, Math.PI, 0); g.stroke();
  g.beginPath(); g.arc(cx, cy, R * 0.5, Math.PI, 0); g.stroke();
  for (const a of [-90, -45, 0, 45, 90]) { const t = a * Math.PI / 180; g.beginPath(); g.moveTo(cx, cy); g.lineTo(cx + R * Math.sin(t), cy - R * Math.cos(t)); g.stroke(); }
  g.fillStyle = 'rgba(233,226,216,.10)'; g.font = '700 9px Inter, sans-serif'; g.textAlign = 'center'; g.textBaseline = 'middle';
  g.fillText('M', cx, cy - R - 7); g.fillText('L', cx - R * 0.74, cy - R * 0.74); g.fillText('R', cx + R * 0.74, cy - R * 0.74);
  g.fillText('+S', cx - R - 6, cy - 3); g.fillText('−S', cx + R + 6, cy - 3);
}
function drawBandWidth(cv) {
  if (!shown(cv) || cv.clientWidth < 40) return;
  const { g, w, h } = fitCanvas(cv), p = S.params;
  g.fillStyle = '#06080A'; g.fillRect(0, 0, w, h);
  const X = freqGrid(g, 4, w - 8, 4, h - 18, 20, 20000, [50, 200, 1000, 5000, 20000]);
  const xs = [X(20), X(p.widthXLow || 250), X(p.widthXHigh || 4000), X(20000)], ws = [p.widthLow, p.widthMid, p.widthHigh], cols = [AMB, ICE, VIO];
  const top = 4, H = h - 18, mid = top + H / 2;
  for (let i = 0; i < 3; i++) {
    const half = H / 2 * clamp((ws[i] ?? 1) / 2, 0, 1);
    g.fillStyle = cols[i] + '33'; g.fillRect(xs[i] + 1, mid - half, xs[i + 1] - xs[i] - 2, half * 2);
    g.fillStyle = cols[i]; g.fillRect(xs[i] + 1, mid - half, xs[i + 1] - xs[i] - 2, 1.5); g.fillRect(xs[i] + 1, mid + half - 1.5, xs[i + 1] - xs[i] - 2, 1.5);
    g.fillStyle = '#E9E2D8'; g.font = '600 9px Inter, sans-serif'; g.textAlign = 'center'; g.textBaseline = 'middle';
    if (xs[i + 1] - xs[i] > 34) g.fillText(Math.round((ws[i] ?? 1) * 100) + '%', (xs[i] + xs[i + 1]) / 2, mid);
  }
  g.fillStyle = 'rgba(255,255,255,.18)'; g.fillRect(4, mid - H / 4, w - 8, 1); g.fillRect(4, mid + H / 4, w - 8, 1);
}

// ======================================================================
// 3. De-esser
// ======================================================================
function buildDeess(pm) {
  const MOD = pm.dataset.pmod, DX = DYNIX, P = PID, pv = paramView(P), dy = i => dyn(DX(i)), st = {};
  const body = hwModule(pm, 'De-esser', { power: 'deessOn', sub: 'sibilance processor' });
  const left = face('De-esser', 'de-l');
  if (has(pid('deessMode'))) {
    const id = pid('deessMode'), sel = hx('div', 'hw-glass hw-lcdsel de-mode');
    sel.dataset.param = id;
    for (const [v, lab] of [[0, 'Full mix'], [1, 'Solo vocal']]) {
      const b = hx('button', '', esc(T(lab))); b.type = 'button'; b.onclick = () => setParam(id, v); sel.append(b);
      HWR.push(() => b.setAttribute('aria-pressed', String(rp(id) === v)));
    }
    sel.title = T('Mode') + ' — ' + helpFor('deessMode');
    left.append(sel, hrow('de-big', mkKnob('deessSens', 'Sensitivity', 'l', { scale: [0, 25, 50, 75, 100] }), mkKnob('deessAmount', 'Amount', 'l', { scale: [0, 25, 50, 75, 100], cap: 'mix' })),
      hrow('de-btns', ledParam('deessAuto', 'Auto', ''), has(pid('deessAlgo')) ? hseg('deessAlgo', [[0, 'V2'], [1, 'V3']], T('Detector') + ' — ' + T('V3: the detector of 1.6. V2: the one of 1.5, kept for the sessions saved with it.')) : null));
  } else left.append(hrow('de-big', mkKnob('deessThr', 'Threshold', 'l'), mkKnob('deessRange', 'Max reduction', 'l')));
  const right = face('Detection', 'hw-grow de-r', 'sibilants · voiced');
  const gw = hrow('de-gw'); const [gg, cv] = glass('dgraph'); gw.append(gg);
  const mDet = new Bars(gw, { ch: ['S', 'GR'], min: 0, max: 1, marks: [], cls: 'thin', noScale: true, col: fr => fr > 0.7 ? WARN : AMB });
  right.append(gw);
  right.append(hrow('de-bot', mkKnob('deessFreq', 'Frequency', 's'), has(pid('deessSens')) ? mkKnob('deessRange', 'Range', 's') : null, mkKnob('deessVoiced', 'Voiced', 's', { scale: [-6, 0, 6] }),
    mkKnob('deessSmooth', 'Smooth', 's'), mkKnob('deessLookahead', 'Look-ahead', 's'), mkKnob('deessOut', 'Gain', 's'), mkKnob('deessMix', 'Dry/Wet', 's'),
    has(pid('deessListen')) ? hcol('de-listen', hx('span', 'hw-legend dim', esc(T('Listen'))), ledParam('deessListen', 'Voiced', '', 1, 0), ledParam('deessListen', 'Sibilants', 'amber', 2, 0)) : null));
  body.append(left, right);
  let det = 0;
  drawer(MOD, dt => {
    det += ((S.dyn && S.dyn.length > DX(15) ? dy(15) : clamp(dy(9) / Math.max(1, pv.deessRange || 6), 0, 1)) - det) * (1 - Math.exp(-dt / 0.03));
    // barre: sibilanza 0..1 e riduzione (0..12 dB riportata a 0..1)
    mDet.o.max = 1; mDet.tick([det, clamp(dy(9) / 12, 0, 1)], dt);
    drawDeessGraph(cv, det, dt, pv, st);
  });
  setupDeessGraph(cv, P, pv);
}
const DS = { fMin: 100, fMax: 20000 };
function deessGeom(w, h) { const L = 6, top = 6, H = h - 22; return { L, top, H, W: w - 12, X: f => L + (w - 12) * Math.log(f / DS.fMin) / Math.log(DS.fMax / DS.fMin), F: x => DS.fMin * Math.pow(DS.fMax / DS.fMin, (x - L) / (w - 12)), Y: db => top + H * (0.42 - db / 30) }; }
function drawDeessGraph(cv, det, dt, p = S.params, st = HWS) {
  if (!shown(cv)) return;
  const { g, w, h } = fitCanvas(cv), G = deessGeom(w, h), fs = 48000;
  g.fillStyle = '#06080A'; g.fillRect(0, 0, w, h);
  freqGrid(g, G.L, G.W, G.top, G.H, DS.fMin, DS.fMax, [200, 500, 1000, 2000, 5000, 10000]);
  for (const d of [6, 0, -6, -12]) { g.fillStyle = d ? 'rgba(255,255,255,.05)' : 'rgba(255,255,255,.13)'; g.fillRect(G.L, G.Y(d), G.W, 1); }
  // spettro dal vivo
  const sp = smoothSpec('dsSpec', V.live, dt, st);
  if (sp) { specPath(g, sp, G.X, v => G.top + G.H * (1 - clamp((v + 96) / 96, 0, 1)), DS.fMin, DS.fMax); g.lineTo(G.X(DS.fMax), G.top + G.H); g.lineTo(G.L, G.top + G.H); g.closePath(); g.fillStyle = 'rgba(169,161,154,.10)'; g.fill(); }
  const solo = p.deessMode >= 0.5, q = solo ? 0.9 : 2.2, maxCut = (p.deessRange ?? 6) * (p.deessAmount ?? 100) / 100;
  const curve = (fl, col, lw, fill) => {
    g.beginPath();
    for (let x = G.L; x <= G.L + G.W; x += 2) { const f = G.F(x); let db = 0; for (const c of fl) db += magDb(c, fs, f); const y = G.Y(clamp(db, -24, 12)); x === G.L ? g.moveTo(x, y) : g.lineTo(x, y); }
    g.strokeStyle = col; g.lineWidth = lw; g.stroke();
    if (fill) { g.lineTo(G.L + G.W, G.Y(0)); g.lineTo(G.L, G.Y(0)); g.closePath(); g.fillStyle = fill; g.fill(); }
  };
  // EQ delle parti con voce (Ice) e EQ delle sibilanti (Amber): massimo tratteggiato, movimento ora pieno
  curve([biquad('hs', fs, 3500, 0.6, p.deessVoiced || 0)], ICE, 1.8, 'rgba(93,182,232,.08)');
  g.setLineDash([4, 4]); curve([biquad('peak', fs, p.deessFreq || 6500, q, -maxCut)], 'rgba(232,169,53,.55)', 1.2); g.setLineDash([]);
  curve([biquad('peak', fs, p.deessFreq || 6500, q, -maxCut * det - 0.0001)], AMB, 2.2, 'rgba(232,169,53,.16)');
  // punti trascinabili
  const nodes = deessNodes(G, p);
  for (const [k, n] of Object.entries(nodes)) {
    g.beginPath(); g.arc(n.x, n.y, 6, 0, Math.PI * 2); g.fillStyle = k === 'v' ? ICE : AMB; g.fill(); g.strokeStyle = '#06080A'; g.lineWidth = 2; g.stroke();
  }
  g.font = '700 8.5px Raleway, Inter, sans-serif'; g.textAlign = 'left'; g.textBaseline = 'top';
  g.fillStyle = ICE; g.fillText(T('VOICED'), G.L + 6, G.top + 4); g.fillStyle = AMB; g.fillText(T('SIBILANTS'), G.L + 64, G.top + 4);
}
function deessNodes(G, p = S.params) { return { v: { x: G.X(8000), y: G.Y(p.deessVoiced || 0) }, s: { x: G.X(p.deessFreq || 6500), y: G.Y(-(p.deessRange ?? 6) * (p.deessAmount ?? 100) / 100) } }; }
function setupDeessGraph(cv, P = id => id, p = S.params) {
  let drag = null;
  const pos = e => { const r = cv.getBoundingClientRect(); return { x: e.clientX - r.left, y: e.clientY - r.top, G: deessGeom(r.width, r.height) }; };
  const vId = P('deessVoiced'), fId = P('deessFreq'), rId = P('deessRange');
  const hit = q => { const n = deessNodes(q.G, p); for (const k in n) if (Math.hypot(n[k].x - q.x, n[k].y - q.y) < 11) return k; return null; };
  cv.title = T('Sibilants EQ (amber): drag left/right for the frequency, up/down for the range. Voiced EQ (ice): drag up/down. Dashed line: maximum cut; full line: cut now.');
  cv.addEventListener('pointerdown', e => { const k = hit(pos(e)); if (k) { drag = k; cv.setPointerCapture(e.pointerId); } });
  cv.addEventListener('pointermove', e => {
    const q = pos(e); if (!drag) { cv.style.cursor = hit(q) ? 'grab' : 'default'; return; }
    const db = (0.42 - (q.y - q.G.top) / q.G.H) * 30;
    if (drag === 'v' && has(vId)) setParam(vId, roundParam(S.byId[vId], db));
    if (drag === 's') {
      setParam(fId, roundParam(S.byId[fId], q.G.F(q.x)));
      const am = (p.deessAmount ?? 100) / 100; if (am > 0.02 && has(rId)) setParam(rId, roundParam(S.byId[rId], -db / am));
    }
  });
  cv.addEventListener('pointerup', () => { drag = null; });
}

// Glue (compressore da bus) e Colour compressor: ago della riduzione, LCD, due file di manopole
function compUnit(pm, mod, o) {
  const DX = DYNIX; mod = pm.dataset.pmod || mod;
  const body = hwModule(pm, o.name, { power: o.power, sub: o.sub });
  const vf = face('Gain reduction', 'cu-vu');
  const nd = new Needle(vf, o.needle);
  const gr = lcd('GR', 'dB', { cls: 'amber sm', ghost: '−88.8' });
  vf.append(hrow('cu-bot', ...o.under, gr.el));
  const kf = face(o.title, 'hw-grow cu-kn', o.kSub);
  kf.append(hrow('cu-kr', ...o.row1), hrow('cu-kr', ...o.row2));
  body.append(vf, kf);
  drawer(mod, dt => { const v = dyn(DX(o.dyn)); nd.step(v, dt); nd.draw(); gr.set(v > 0.05 ? num(-v, 1) : num(0, 1)); });
}
function buildGlue(pm) {
  const P = PID, autoId = P('glueAuto'), relId = P('glueRelease');
  const rel = [100, 300, 600, 1200], relLab = ['.1', '.3', '.6', '1.2', 'A'];
  const relKnob = proxyKnob({ id: 'glueRelStep', en: 'Release', it: 'Release', unit: '', min: 0, max: 4, default: 4, steps: [0, 1, 2, 3, 4], stepLabel: i => relLab[i], cap: 'time',
    fmt: i => i >= 4 ? 'AUTO' : num(rel[i] / 1000, 1) + ' s' }, 'Release', 'm',
    i => { if (i >= 4) setParam(autoId, 1); else { setParam(autoId, 0); setParam(relId, rel[i]); } },
    [relId, autoId], () => S.params[autoId] >= 0.5 ? 4 : nearStep(rel, S.params[relId]), helpFor('glueRelease'));
  const thr = mkKnob('glueThreshold', 'Threshold', 'l', { scale: [[-40, '−20'], [-30, '−10'], [-20, '0'], [-10, '+10'], [0, '+20']] });
  compUnit(pm, 'glue', {
    name: 'Glue', power: 'glueOn', sub: 'bus compressor', title: 'Bus compressor', kSub: 'stepped controls are detented', dyn: 10,
    needle: { kind: 'gr', max: 20 },
    under: [hseg('glueOs', [[0, 'Off'], [1, '2x'], [2, '4x']], T('Oversampling') + ' — ' + helpFor('glueOs'))],
    row1: [thr, mkKnob('glueAttack', 'Attack', 'm', { steps: [0.1, 0.3, 1, 3, 10, 30], stepLabel: v => scaleLabel(v), fmt: v => num(v, v < 1 ? 1 : 0) + ' ms' }), relKnob,
      mkKnob('glueRatio', 'Ratio', 'm', { steps: [1.5, 2, 4, 10, 20], stepLabel: v => String(v), fmt: v => num(v, v % 1 ? 1 : 0) + ':1' })],
    row2: [mkKnob('glueMakeup', 'Makeup', 'm', { scale: [-6, 0, 6, 12] }),
      mkKnob('glueHpf', 'S/C HPF', 'm', { steps: [0, 60, 90, 120, 150, 185], stepLabel: v => v ? String(v) : 'OFF', fmt: v => v ? v + ' Hz' : T('off') }),
      mkKnob('glueMix', 'Mix', 'm', { scale: [[0, 'DRY'], [50, '50'], [100, 'WET']] })]
  });
}
function buildColor(pm) {
  compUnit(pm, 'color', {
    name: 'Colour comp', power: 'colorOn', sub: 'vari-mu style', title: 'Colour compressor', dyn: 14,
    needle: { kind: 'vu', max: 10, title: 'Gain reduction', map: x => -x },   // ago VU: a riposo su 0, la riduzione lo porta a sinistra
    under: [hseg('colorMs', [[0, 'Stereo'], [1, 'M/S']], T('Stereo: one detector for both channels. M/S: Mid and Side detected apart, the Side is compressed less.')), ledParam('colorAuto', 'Auto', '')],
    row1: [mkKnob('colorThreshold', 'Threshold', 'l', { scale: [-40, -30, -20, -10, 0] }), mkKnob('colorRatio', 'Ratio', 'm', { scale: [1.2, 2, 4, 10] }),
      mkKnob('colorAttack', 'Attack', 'm', { scale: [0.1, 1, 10, 100] }), mkKnob('colorRelease', 'Release', 'm', { scale: [50, 200, 500, 2000] })],
    row2: [mkKnob('colorMakeup', 'Makeup', 'm', { scale: [-6, 0, 6, 12] }), mkKnob('colorDrive', 'Colour', 'm', { scale: [0, 50, 100], cap: 'level' }),
      mkKnob('colorMix', 'Mix', 'm', { scale: [[0, 'DRY'], [50, '50'], [100, 'WET']] }), mkKnob('colorHpf', 'S/C HPF', 'm', { scale: [20, 60, 120, 300] })]
  });
}

// ======================================================================
// 5. Dinamica multibanda: grafico con spettro, regioni delle bande, curva di guadagno, scheda della banda
// ======================================================================
function buildComp(pm) {
  const body = hwModule(pm, 'Dynamics', { power: 'compOn', opt: false, sub: 'three-band compressor' });
  const gf = face('Bands', 'hw-grow mb-graph', 'drag the handles'); const [gg, cv] = glass(); gf.append(gg);
  const card = face('Band', 'mb-card');
  body.append(gf, card);
  HWS.card = card;
  buildBandCard();
  setupMbGraph(cv);
  const gr = [0, 0, 0];
  drawer('comp', dt => {
    const m = (S.meters && S.meters.gr) || [0, 0, 0];
    for (let i = 0; i < 3; i++) gr[i] += ((m[i] || 0) - gr[i]) * (1 - Math.exp(-dt / ((m[i] || 0) > gr[i] ? 0.01 : 0.18)));
    drawMbGraph(cv, gr, dt);
  });
}
function buildBandCard() {
  const card = HWS.card; if (!card) return;
  for (const b of ['low', 'mid', 'high']) for (const s of ['Threshold', 'Range', 'Attack', 'Release', 'Makeup', 'Ratio', 'Expand']) delete knobs[b + s];
  delete knobs.compLink; delete knobs.compKnee;
  [...card.children].forEach(c => { if (!c.classList.contains('hw-sec')) c.remove(); });
  const single = S.params.compMode >= 0.5, b = single ? 'mid' : HWS.band;
  card.dataset.band = b;
  const t = card.querySelector('.hw-sec b'); if (t) t.textContent = T(single ? 'WIDEBAND' : b.toUpperCase());
  const head = hrow('mb-head');
  if (!single) {
    const tabs = HW.HWBtnGroup([['low', T('LOW')], ['mid', T('MID')], ['high', T('HIGH')]], b, k => { HWS.band = k; buildBandCard(); syncAll(); });
    tabs.el.classList.add('mb-tabs'); tabs.el.querySelectorAll('.hw-btn').forEach(x => x.classList.add('amber'));
    head.append(tabs.el);
  }
  const ms = HW.HWBtnGroup([[0, T('Multiband')], [1, T('Single band')]], single ? 1 : 0, v => { setParam('compMode', Number(v)); buildBandCard(); syncAll(); });
  ms.el.title = T('Multiband: three bands with their own settings. Single band: one classic compressor on the whole signal (the MID controls).');
  head.append(ms.el);
  card.append(head);
  card.append(hrow('mb-k', mkKnob(b + 'Threshold', 'Threshold', 's'), mkKnob(b + 'Range', 'Range', 's', { fmt: v => num(v, 0) + ' dB' }), mkKnob(b + 'Attack', 'Attack', 's'), mkKnob(b + 'Release', 'Release', 's'), mkKnob(b + 'Makeup', 'Output', 's')));
  card.append(hrow('mb-k2', hseg(b + 'Expand', [[0, 'Compress'], [1, 'Expand']], T('Compress: turns the band down above the threshold. Expand: turns it down below the threshold (cleans tails and noise), limited by the range.'), 'vert'),
    mkKnob(b + 'Ratio', 'Ratio', 's'), mkKnob('compKnee', 'Knee', 's'), ledParam('compLookahead', 'Look-ahead', ''), mkKnob('compLink', 'Link', 's', { cap: 'mix' })));
  hwRefresh();
}
function mbGeom(w, h) { const L = 4, R = 30, top = 18, B = h - 16; return { L, R, top, B, W: w - L - R, H: B - top, X: f => L + (w - L - R) * Math.log(f / 20) / Math.log(1000), F: x => 20 * Math.pow(1000, (x - L) / (w - L - R)), Ys: db => top + (B - top) * clamp(-db / 72, 0, 1.05), Yg: g => top + (B - top) * clamp((12 - g) / 36, -0.05, 1.05) }; }
function mbBands(G) {
  const p = S.params;
  if (p.compMode >= 0.5) return [{ k: 'mid', x0: G.L, x1: G.L + G.W }];
  const a = G.X(p.xoverLow), b = G.X(p.xoverHigh);
  return [{ k: 'low', x0: G.L, x1: a }, { k: 'mid', x0: a, x1: b }, { k: 'high', x0: b, x1: G.L + G.W }];
}
function drawMbGraph(cv, gr, dt) {
  if (!shown(cv)) return;
  const { g, w, h } = fitCanvas(cv), p = S.params, G = mbGeom(w, h), bands = mbBands(G), single = p.compMode >= 0.5;
  g.fillStyle = '#06080A'; g.fillRect(0, 0, w, h);
  // regioni colorate
  for (const b of bands) {
    const sel = single || b.k === HWS.band, c = BAND_COL[b.k];
    const gr2 = g.createLinearGradient(0, G.top, 0, G.B); gr2.addColorStop(0, c + (sel ? '30' : '18')); gr2.addColorStop(1, c + '04');
    g.fillStyle = gr2; g.fillRect(b.x0, G.top, b.x1 - b.x0, G.H);
    g.fillStyle = c; g.fillRect(b.x0, G.top, b.x1 - b.x0, sel ? 2 : 1);
  }
  freqGrid(g, G.L, G.W, G.top, G.H, 20, 20000, [50, 100, 200, 500, 1000, 2000, 5000, 10000]);
  // scala del guadagno a destra
  g.textAlign = 'left'; g.textBaseline = 'middle'; g.font = '600 8.5px Inter, sans-serif';
  for (const d of [12, 0, -12, -24]) { const y = G.Yg(d); g.fillStyle = d ? 'rgba(255,255,255,.04)' : 'rgba(255,255,255,.12)'; g.fillRect(G.L, y, G.W, 1); g.fillStyle = '#7D7570'; g.fillText(d > 0 ? '+' + d : String(d).replace('-', '−'), G.L + G.W + 4, y); }
  // spettri: ingresso grigio pieno, uscita linea Ice
  const pre = smoothSpec('mbPre', V.livePre, dt), post = smoothSpec('mbPost', V.live, dt);
  if (pre) { specPath(g, pre, G.X, G.Ys, 20, 20000); g.lineTo(G.L + G.W, G.B); g.lineTo(G.L, G.B); g.closePath(); g.fillStyle = 'rgba(169,161,154,.13)'; g.fill(); }
  if (post) { specPath(g, post, G.X, G.Ys, 20, 20000); g.strokeStyle = 'rgba(93,182,232,.7)'; g.lineWidth = 1.2; g.stroke(); }
  // curva dinamica di ogni banda (guadagno = uscita - riduzione), raccordata agli incroci
  const gain = k => { const i = single ? 1 : ['low', 'mid', 'high'].indexOf(k); return (p[k + 'Makeup'] || 0) - (single ? gr[1] : gr[i]); };
  const sig = x => 1 / (1 + Math.exp(-x));
  const gAt = f => {
    if (single) return gain('mid');
    const wl = 1 - sig(Math.log2(f / p.xoverLow) * 4), wh = sig(Math.log2(f / p.xoverHigh) * 4), wm = Math.max(0, 1 - wl - wh);
    return wl * gain('low') + wm * gain('mid') + wh * gain('high');
  };
  g.beginPath(); for (let x = G.L; x <= G.L + G.W; x += 2) { const y = G.Yg(gAt(G.F(x))); x === G.L ? g.moveTo(x, y) : g.lineTo(x, y); }
  g.lineTo(G.L + G.W, G.Yg(0)); g.lineTo(G.L, G.Yg(0)); g.closePath(); g.fillStyle = 'rgba(232,112,90,.16)'; g.fill();
  g.beginPath(); for (let x = G.L; x <= G.L + G.W; x += 2) { const y = G.Yg(gAt(G.F(x))); x === G.L ? g.moveTo(x, y) : g.lineTo(x, y); }
  g.strokeStyle = '#F3EFE8'; g.lineWidth = 1.8; g.stroke();
  // soglie (linea tratteggiata e maniglia) e nomi delle bande
  for (const b of bands) {
    const c = BAND_COL[b.k], sel = single || b.k === HWS.band, y = G.Ys(p[b.k + 'Threshold']), cx = (b.x0 + b.x1) / 2;
    g.setLineDash([3, 4]); g.strokeStyle = c; g.globalAlpha = sel ? 0.9 : 0.5; g.lineWidth = 1; g.beginPath(); g.moveTo(b.x0 + 3, y); g.lineTo(b.x1 - 3, y); g.stroke(); g.setLineDash([]); g.globalAlpha = 1;
    g.beginPath(); g.arc(cx, y, sel ? 7 : 5.5, 0, Math.PI * 2); g.fillStyle = c; g.shadowColor = c; g.shadowBlur = sel ? 10 : 0; g.fill(); g.shadowBlur = 0;
    g.strokeStyle = '#06080A'; g.lineWidth = 2; g.stroke();
    g.font = '700 9px Raleway, Inter, sans-serif'; g.textAlign = 'center'; g.textBaseline = 'top'; g.fillStyle = sel ? c : 'rgba(233,226,216,.55)';
    if (b.x1 - b.x0 > 40) g.fillText(T(single ? 'WIDEBAND' : b.k.toUpperCase()), cx, 4);
    // riduzione della banda in questo momento, sotto il nome
    const gi = single ? 1 : ['low', 'mid', 'high'].indexOf(b.k);
    if (b.x1 - b.x0 > 40) { g.font = '600 9px Inter, sans-serif'; g.fillStyle = gr[gi] > 0.05 ? '#F09A85' : 'rgba(233,226,216,.4)'; g.fillText((gr[gi] > 0.05 ? num(-gr[gi], 1) : num(0, 1)) + ' dB', cx, G.top + 4); }
    if (p[b.k + 'Expand'] >= 0.5 && b.x1 - b.x0 > 60) { g.font = '600 8px Inter, sans-serif'; g.fillStyle = c; g.fillText(T('EXP'), cx, y + 10); }
  }
  if (!single) for (const id of ['xoverLow', 'xoverHigh']) {
    const x = G.X(p[id]); g.fillStyle = 'rgba(243,239,232,.75)'; g.fillRect(x - 0.75, G.top, 1.5, G.H);
    g.beginPath(); g.roundRect(x - 4, G.B - 18, 8, 14, 3); g.fillStyle = '#F3EFE8'; g.fill();
    g.font = '600 9px Inter, sans-serif'; g.textAlign = x > w - 80 ? 'right' : 'left'; g.textBaseline = 'alphabetic'; g.fillStyle = '#E9E2D8';
    g.fillText(fmtHz(p[id]), x + (x > w - 80 ? -6 : 6), G.B - 6);
  }
}
function setupMbGraph(cv) {
  let drag = null;
  cv.title = T('Drag a coloured handle up or down for the threshold of the band, the white lines for the crossovers. Click a band to edit it.');
  const pos = e => { const r = cv.getBoundingClientRect(); return { x: e.clientX - r.left, y: e.clientY - r.top, G: mbGeom(r.width, r.height) }; };
  const hit = q => {
    const p = S.params;
    for (const b of mbBands(q.G)) if (Math.hypot((b.x0 + b.x1) / 2 - q.x, q.G.Ys(p[b.k + 'Threshold']) - q.y) < 11) return { t: 'thr', k: b.k };
    if (p.compMode < 0.5) for (const id of ['xoverLow', 'xoverHigh']) if (Math.abs(q.G.X(p[id]) - q.x) < 7) return { t: 'xo', id };
    const b = mbBands(q.G).find(b => q.x >= b.x0 && q.x < b.x1); return b ? { t: 'band', k: b.k } : null;
  };
  cv.addEventListener('pointerdown', e => {
    const q = pos(e), hh = hit(q); if (!hh) return;
    if (hh.k && hh.k !== HWS.band && S.params.compMode < 0.5) { HWS.band = hh.k; buildBandCard(); syncAll(); }
    if (hh.t !== 'band') { drag = hh; cv.setPointerCapture(e.pointerId); }
  });
  cv.addEventListener('pointermove', e => {
    const q = pos(e);
    if (!drag) { const hh = hit(q); cv.style.cursor = !hh || hh.t === 'band' ? 'pointer' : hh.t === 'xo' ? 'ew-resize' : 'ns-resize'; return; }
    if (drag.t === 'thr') { const id = drag.k + 'Threshold'; setParam(id, roundParam(S.byId[id], -(q.y - q.G.top) / q.G.H * 72)); }
    else { let f = roundParam(S.byId[drag.id], q.G.F(q.x)); f = drag.id === 'xoverLow' ? Math.min(f, S.params.xoverHigh / 1.5) : Math.max(f, S.params.xoverLow * 1.5); setParam(drag.id, roundParam(S.byId[drag.id], f)); }
  });
  cv.addEventListener('pointerup', () => { drag = null; });
}

// ======================================================================
// 6. Saturazione
// ======================================================================
const SAT_STYLES = [[0, 'A', 'Tape'], [3, 'E', 'Console'], [2, 'N', 'Transformer'], [1, 'T', 'Tube'], [4, 'P', 'Pentode']];
function buildSat(pm) {
  const MOD = pm.dataset.pmod, P = PID, onId = P('satOn'), drvId = P('satDrive'), punId = P('satPunish');
  const body = hwModule(pm, 'Saturation', { power: 'satOn', sub: 'five analog styles' });
  const df = face('Drive', 'sa-drive');
  const nd = new Needle(df, { kind: 'drive', max: 10, title: 'Harmonics', hz: 2.2, zeta: 0.6, map: x => x * 1.8 });
  df.append(hrow('sa-dk', mkKnob('satDrive', 'Drive', 'm', { scale: [[0, '0'], [4.8, '2'], [9.6, '4'], [14.4, '6'], [19.2, '8'], [24, '10']] }), ledParam('satPunish', 'Punish', 'red')));
  const rf = face('Character', 'hw-grow sa-r');
  // stili: fila di tasti illuminati (una sola scelta), serigrafia col nome intero
  const st = hx('div', 'sa-styles'); st.setAttribute('role', 'radiogroup'); st.dataset.param = pid('satType');
  st.title = T('Tape: soft, the highs saturate first. Console: bright, gentle odd harmonics. Transformer: the iron saturates the low end. Tube: warm, even harmonics. Pentode: aggressive, dense.');
  const tid = pid('satType'), maxT = has(tid) ? S.byId[tid].max : 2;
  for (const [v, , name] of SAT_STYLES) {
    if (v > maxT) continue;
    const b = hx('button', 'hw-ibtn sa-sty', esc(T(name))); b.type = 'button'; b.setAttribute('role', 'radio');
    b.onclick = () => setParam(tid, v); st.append(b);
    HWR.push(() => { const on = rp(tid) === v; b.setAttribute('aria-pressed', String(on)); b.setAttribute('aria-checked', String(on)); });
  }
  rf.append(st);
  const kc = (k, l) => k ? hcol('sa-kc', k, l) : null;
  const offLo = v => v <= 20.5 ? T('off') : fmtHz(v), offHi = v => v >= 19999 ? T('off') : fmtHz(v);
  rf.append(hrow('sa-k', kc(mkKnob('satLowCut', 'Low cut', 's', { scale: [[20, 'OFF'], [100, '100'], [1000, '1k']], fmt: offLo }), ledParam('satThump', 'Thump', 'amber')),
    kc(mkKnob('satTone', 'Tone', 's', { scale: [[-100, 'DARK'], [0, '0'], [100, 'BRIGHT']], bipolar: true, cap: 'shape' }), null),
    kc(mkKnob('satHighCut', 'High cut', 's', { scale: [[1000, '1k'], [5000, '5k'], [20000, 'OFF']], fmt: offHi }), ledParam('satSteep', 'Steep', 'amber')),
    kc(mkKnob('satMix', 'Mix', 's', { scale: [[0, '0'], [50, '50'], [100, '100']] }), null),
    kc(mkKnob('satOut', 'Output', 's', { scale: [-24, -12, 0, 6] }), ledParam('satAuto', 'Auto', '')),
    kc(mkKnob('satFocusFreq', 'Focus', 's', { scale: [[100, '100'], [400, '400'], [2000, '2k']], cap: 'freq' }), null)));
  const fseg = hseg('satFocus', [[1, 'Keep high'], [0, 'Neutral'], [2, 'Keep low']], T('Focus') + ' — ' + helpFor('satFocus'));
  if (fseg) rf.append(hrow('sa-focus', hx('span', 'hw-legend dim', esc(T('Focus'))), fseg));
  body.append(df, rf);
  drawer(MOD, dt => {
    const p = S.params, on = rp(onId) === 1;
    const lvl = V.rms ? clamp((Math.max(V.rms[0], V.rms[1]) + 36) / 30, 0, 1) : 0;
    const amt = on ? clamp(((p[drvId] || 0) + (p[punId] >= 0.5 ? 12 : 0)) / 30, 0, 1) * 10 * (0.35 + 0.65 * lvl) * (S.playing || PLUGIN ? 1 : 0.4) : 0;
    nd.step(amt, dt); nd.draw();
  });
}

// ======================================================================
// 7. Transienti: inviluppo disegnato sotto le manopole e scorrimento pre/post
// ======================================================================
function buildTrans(pm) {
  const MOD = pm.dataset.pmod, DX = DYNIX, pv = paramView(PID), inst = pmNum(pm) > 1;
  const body = hwModule(pm, 'Transient', { power: 'transOn', sub: 'attack · pump · sustain' });
  const sf = face('Shape', 'tr-shape');
  const bi = { scale: [[-100, '−'], [0, '0'], [100, '+']], cap: 'level' };
  const top = hrow('tr-k', mkKnob('transAttack', 'Attack', 'l', bi), mkKnob('transPump', 'Pump', 'l', bi), mkKnob('transSustain', 'Sustain', 'l', bi));
  const [eg, ecv] = glass('tr-env');
  const side = hcol('tr-side', mkKnob('transSpeed', 'Speed', 's', { scale: [[0, 'SLOW'], [100, 'FAST']] }), mkKnob('transMix', 'Mix', 's'), ledParam('transClip', 'Clip', 'red'));
  sf.append(hrow('tr-l', hcol('tr-main', top, eg), vsep(), side));
  const scf = face('Before / after', 'hw-grow tr-scope'); const [sg, scv] = glass(); scf.append(sg);
  body.append(sf, scf);
  // istanze 2 e 3: il motore non manda lo storico a 128 colonne, solo il guadagno attuale (slot 0): lo storico del
  // guadagno si costruisce qui, un valore per ogni pacchetto dei meter; prima / dopo non ci sono
  const ring = inst ? { gn: new Array(128).fill(0), src: null, t: 0, step: 0 } : null;
  const instRing = () => {
    const d = S.dyn; if (!d || d.length <= DX(18)) return null;
    if (d !== ring.src) { const now = performance.now(); if (ring.src) ring.step = clamp(now - ring.t, 10, 120); ring.src = d; ring.t = now; ring.gn.push(dyn(DX(18))); ring.gn.shift(); }
    return { gn: ring.gn, t: ring.t, step: ring.step };
  };
  drawer(MOD, () => { drawEnv(ecv, pv); drawTransScope(scv, inst ? instRing() : transRing()); });
}
function drawEnv(cv, p = S.params) {
  if (!shown(cv)) return;
  const { g, w, h } = fitCanvas(cv);
  g.fillStyle = '#06080A'; g.beginPath(); g.roundRect(0, 0, w, h, 6); g.fill();
  const A = (p.transAttack || 0) / 100, Pm = (p.transPump || 0) / 100, Su = (p.transSustain || 0) / 100, sp = (p.transSpeed ?? 50) / 100;
  const b1 = w / 3, b2 = 2 * w / 3, top = 8, bot = h - 4, H = bot - top;
  const env = (u, a, pm, su) => {  // u 0..1 su tutta la larghezza
    const ta = 0.08 + 0.1 * (1 - sp);
    const peak = 0.72 * (1 + 0.38 * a);
    if (u < ta) { const t = u / ta; return peak * (a >= 0 ? Math.pow(t, 1 + 1.5 * a) : 1 - Math.pow(1 - t, 1 - a * 1.5)); }
    const m0 = 1 / 3 + 0.12 * (1 - sp), lvlM = 0.42 * (1 + 0.5 * pm);
    if (u < m0 + 0.16) { const t = (u - ta) / (m0 + 0.16 - ta); return peak + (lvlM - peak) * (1 - Math.pow(1 - t, 2)) + pm * 0.12 * Math.sin(Math.PI * t); }
    const t = (u - m0 - 0.16) / (1 - m0 - 0.16), k = 2.6 * (1 - 0.75 * su);
    return lvlM * Math.exp(-k * t) * (1 - t * 0.15);
  };
  for (const [x0, x1, c] of [[0, b1, AMB], [b1, b2, ICE], [b2, w, VIO]]) { g.fillStyle = c + '10'; g.fillRect(x0, 0, x1 - x0, h); }
  g.fillStyle = 'rgba(255,255,255,.08)'; g.fillRect(b1, 3, 1, h - 6); g.fillRect(b2, 3, 1, h - 6);
  const path = (a, pm, su) => { g.beginPath(); for (let x = 0; x <= w; x += 1.5) { const y = bot - H * clamp(env(x / w, a, pm, su), 0, 1.05); x ? g.lineTo(x, y) : g.moveTo(x, y); } };
  path(0, 0, 0); g.setLineDash([3, 3]); g.strokeStyle = 'rgba(233,226,216,.3)'; g.lineWidth = 1; g.stroke(); g.setLineDash([]);
  path(A, Pm, Su); g.lineTo(w, bot); g.lineTo(0, bot); g.closePath();
  const gr = g.createLinearGradient(0, top, 0, bot); gr.addColorStop(0, 'rgba(93,182,232,.35)'); gr.addColorStop(1, 'rgba(93,182,232,.02)'); g.fillStyle = gr; g.fill();
  path(A, Pm, Su); g.strokeStyle = ICE; g.lineWidth = 2; g.stroke();
}
// 128 colonne pre, 128 post, 128 guadagno (dB), dalla piu' vecchia; scorrimento fluido tra un pacchetto e l'altro
function transRing() {
  const d = S.dyn; if (!d || d.length < 19 + 384) return null;
  if (d !== HWS.ringSrc) {
    const now = performance.now();
    if (HWS.ringSrc) HWS.ringStep = clamp(now - HWS.ringT, 10, 120);
    HWS.ringSrc = d; HWS.ringT = now;
    const toDb = v => v > 1.5 || v < 0 ? v : 20 * Math.log10(Math.max(1e-6, v));
    const pre = [], post = [], gn = [];
    for (let i = 0; i < 128; i++) { pre.push(toDb(d[19 + i])); post.push(toDb(d[147 + i])); gn.push(d[275 + i]); }
    HWS.ring = { pre, post, gn };
  }
  HWS.ring.t = HWS.ringT; HWS.ring.step = HWS.ringStep;
  return HWS.ring;
}
function drawTransScope(cv, R = transRing()) {
  if (!shown(cv)) return;
  const { g, w, h } = fitCanvas(cv), mid = h / 2, A = h / 2 - 12, colMs = 2500 / 128;
  g.fillStyle = '#06080A'; g.fillRect(0, 0, w, h);
  g.font = '600 8.5px Inter, sans-serif'; g.textBaseline = 'middle';
  for (const db of [0, -12, -24]) { const a = A * (db + 48) / 48; g.fillStyle = 'rgba(255,255,255,.05)'; g.fillRect(0, mid - a, w - 30, 1); g.fillRect(0, mid + a, w - 30, 1); }
  g.fillStyle = 'rgba(255,255,255,.12)'; g.fillRect(0, mid, w - 30, 1);
  g.textAlign = 'left'; for (const d of [12, 0, -12]) { g.fillStyle = 'rgba(232,169,53,.6)'; g.fillText((d > 0 ? '+' : '') + String(d).replace('-', '−'), w - 26, mid - d / 12 * A); }
  g.textAlign = 'center'; g.fillStyle = '#7D7570'; for (let s = 0; s <= 2; s++) g.fillText((s ? '−' + s : '0') + ' s', (w - 30) * (1 - s / 2.5) - (s ? 0 : 8), h - 6);
  if (!R) { g.fillStyle = '#7D7570'; g.fillText(T('Play the track to see the transients'), (w - 30) / 2, mid - 14); return; }
  const off = clamp((performance.now() - (R.t || 0)) / colMs, 0, (R.step || 33) / colMs);
  const W = w - 30, cw = W / 127, X = i => (i - off) * cw;
  const amp = db => A * clamp((db + 48) / 48, 0, 1);
  const shape = (arr, fill, stroke) => {
    g.beginPath(); for (let i = 0; i < 128; i++) { const x = X(i), y = mid - amp(arr[i]); i ? g.lineTo(x, y) : g.moveTo(x, y); }
    for (let i = 127; i >= 0; i--) g.lineTo(X(i), mid + amp(arr[i]));
    g.closePath(); g.fillStyle = fill; g.fill(); if (stroke) { g.strokeStyle = stroke; g.lineWidth = 1; g.stroke(); }
  };
  g.save(); g.beginPath(); g.rect(0, 0, W, h); g.clip();
  if (R.pre) shape(R.pre, 'rgba(169,161,154,.32)');
  const gr = g.createLinearGradient(0, mid - A, 0, mid + A); gr.addColorStop(0, 'rgba(93,182,232,.55)'); gr.addColorStop(0.5, 'rgba(93,182,232,.25)'); gr.addColorStop(1, 'rgba(93,182,232,.55)');
  if (R.post) shape(R.post, gr, 'rgba(93,182,232,.9)');
  g.beginPath(); for (let i = 0; i < 128; i++) { const x = X(i), y = mid - clamp(R.gn[i], -12, 12) / 12 * A; i ? g.lineTo(x, y) : g.moveTo(x, y); }
  g.strokeStyle = AMB; g.lineWidth = 1.6; g.stroke();
  g.restore();
  g.font = '700 8.5px Raleway, Inter, sans-serif'; g.textAlign = 'left'; g.textBaseline = 'top';
  if (R.pre) { g.fillStyle = '#A9A19A'; g.fillText(T('BEFORE'), 8, 6); g.fillStyle = ICE; g.fillText(T('AFTER'), 62, 6); g.fillStyle = AMB; g.fillText(T('GAIN'), 106, 6); }
  else { g.fillStyle = AMB; g.fillText(T('GAIN'), 8, 6); }
}

// ======================================================================
// 8. passive EQ: manopole concentriche (anello = frequenza a scatti, centro = guadagno), uscita e curva
// 1.6: otto bande (medio-bassi e medio-alti con boost e cut alla stessa frequenza), Stereo / Dual mono con L / R
// ======================================================================
// <peq-math> Curve del passive EQ: stesse formule del motore (PassiveEq::specs e designMatched in Dsp.h), quindi la
// curva disegnata e' quella che si sente. tests/peq-curva.js esegue questo blocco anche fuori dal browser e lo
// confronta con le curve del motore (build/peq-curve-ref.json): niente DOM qui dentro.
const PEQ = (() => {
  const LS = 1, HS = 2, PK = 0;
  // |H(j w)|^2 del prototipo analogico (s normalizzato con w0), come analogResponse in Dsp.h
  function analog2(t, f, f0, q, db) {
    const A = Math.pow(10, db / 40), sa = Math.sqrt(A), x = f / f0, x2 = x * x;
    let nr, ni, dr, di;
    if (t === PK) { nr = 1 - x2; ni = x * A / q; dr = 1 - x2; di = x / (A * q); }
    else if (t === LS) { nr = A * (A - x2); ni = A * x * sa / q; dr = 1 - A * x2; di = x * sa / q; }
    else { nr = A * (1 - A * x2); ni = A * x * sa / q; dr = A - x2; di = x * sa / q; }
    return (nr * nr + ni * ni) / (dr * dr + di * di);
  }
  // progetto "accoppiato" del biquad: [b0, b1, b2, a1, a2]
  function matched(t, fs, f0, q, db) {
    if (t === HS ? db > 0 : db < 0) {
      const b = matched(t, fs, f0, q, -db), k = 1 / b[0];
      return [k, b[3] * k, b[4] * k, b[1] * k, b[2] * k];
    }
    const A = Math.pow(10, db / 40), w0 = 2 * Math.PI * f0 / fs;
    let w = w0, zeta = 0.5 / q;
    if (t === PK) zeta = 0.5 / (A * q); else if (t === LS) w = w0 / Math.sqrt(A); else w = w0 * Math.sqrt(A);
    const a2 = Math.exp(-2 * zeta * w);
    const a1 = zeta <= 1 ? -2 * Math.exp(-zeta * w) * Math.cos(w * Math.sqrt(1 - zeta * zeta)) : -2 * Math.exp(-zeta * w) * Math.cosh(w * Math.sqrt(zeta * zeta - 1));
    const A0 = (1 + a1 + a2) * (1 + a1 + a2), A1 = (1 - a1 + a2) * (1 - a1 + a2), A2 = -4 * a2;
    const mag2 = wd => analog2(t, wd * fs / (2 * Math.PI), f0, q, db);
    const wm = Math.min(w0, 0.8 * Math.PI), p1 = Math.sin(wm / 2) * Math.sin(wm / 2), p0 = 1 - p1, p2 = 4 * p0 * p1;
    const B0 = mag2(0) * A0, B1 = mag2(Math.PI) * A1, B2 = (mag2(wm) * (A0 * p0 + A1 * p1 + A2 * p2) - B0 * p0 - B1 * p1) / p2;
    const r0 = Math.sqrt(B0), r1 = Math.sqrt(B1), W = 0.5 * (r0 + r1), disc = Math.max(0, W * W + B2);
    const b0 = 0.5 * (W + Math.sqrt(disc));
    return [b0, 0.5 * (r0 - r1), W - b0, a1, a2];
  }
  const cl = (v, a, b) => Math.min(b, Math.max(a, v));
  const pair = (f, boost, cut, width) => {
    const qr = 2 * Math.pow(0.2, cl(width, 0.1, 1));
    return [[PK, f, qr / Math.pow(10, boost / 40), boost], [PK, f, 0.5 * qr / Math.pow(10, cut / 40), -cut]];
  };
  const DEF = { peqLfFreq: 54, peqLcFreq: 180, peqLmFreq: 300, peqLmQ: 0.5, peqMcFreq: 2900, peqMbFreq: 1800, peqHmFreq: 4500, peqHmQ: 0.5, peqHbFreq: 12000, peqHbQ: 0.45, peqHcFreq: 7800, peqRLink: 1 };
  const sep = p => Math.round(p.peqMode || 0) === 1 && Math.round(p.peqRLink ?? 1) === 0;
  // sezioni di un canale nell'ordine della cascata (come PassiveEq::specs) e uscita in dB
  function specs(p, ch) {
    const R = ch === 1 && sep(p), g = k => { const id = R ? k.replace(/^peq/, 'peqR') : k; const v = p[id]; return v == null || !isFinite(v) ? (DEF[k] ?? 0) : v; };
    const s = [[LS, g('peqLfFreq'), 0.9, g('peqLfBoost')], [LS, g('peqLcFreq'), 0.5, -g('peqLcCut')],
      ...pair(g('peqLmFreq'), g('peqLmBoost'), g('peqLmCut'), g('peqLmQ')),
      [PK, g('peqMcFreq'), 1.0, -g('peqMcCut')], [PK, g('peqMbFreq'), 0.9, g('peqMbBoost')],
      ...pair(g('peqHmFreq'), g('peqHmBoost'), g('peqHmCut'), g('peqHmQ')),
      [PK, g('peqHbFreq'), 2 * Math.pow(0.2, cl(g('peqHbQ'), 0.1, 1)), g('peqHbBoost')], [HS, g('peqHcFreq'), 0.6, -g('peqHcCut')]];
    return { s, out: g('peqOut') };
  }
  // biquad attivi di un canale (come PassiveEq: una sezione a 0 dB non c'e')
  function design(p, ch, fs) {
    const { s, out } = specs(p, ch), co = [];
    for (const [t, f, q, db] of s) if (Math.abs(db) > 1e-4) co.push(matched(t, fs, cl(f, 10, 0.49 * fs), q, db));
    return { co, out };
  }
  function respDb(d, fs, f) {
    const w = 2 * Math.PI * f / fs, c1 = Math.cos(w), s1 = Math.sin(w), c2 = Math.cos(2 * w), s2 = Math.sin(2 * w);
    let db = d.out;
    for (const [b0, b1, b2, a1, a2] of d.co) {
      const nr = b0 + b1 * c1 + b2 * c2, ni = -(b1 * s1 + b2 * s2), dr = 1 + a1 * c1 + a2 * c2, di = -(a1 * s1 + a2 * s2);
      db += 10 * Math.log10((nr * nr + ni * ni) / (dr * dr + di * di));
    }
    return db;
  }
  return { specs, design, respDb, matched, sep };
})();
// </peq-math>
const PEQ_STEPS = {
  peqLfFreq: [10, 15, 18, 26, 40, 54, 80, 120, 180, 240, 380, 550], peqLcFreq: [30, 42, 60, 95, 140, 180, 270, 400, 600, 900, 1200],
  peqLmFreq: [100, 150, 200, 250, 300, 400, 500, 600, 700, 800, 1000],
  peqMcFreq: [1000, 1200, 1600, 1900, 2400, 2900, 3500, 4300, 5000, 6000, 7500, 8600], peqMbFreq: [220, 320, 470, 720, 1000, 1300, 1800, 2300, 2800, 3300, 4000, 4800],
  peqHmFreq: [2000, 2500, 3000, 3500, 4000, 4500, 5000, 6000, 7000, 8000, 10000],
  peqHbFreq: [3000, 5000, 7000, 8600, 10000, 12000, 13000, 15000, 16000, 17000, 18000, 20000], peqHcFreq: [580, 780, 1200, 1800, 2500, 3900, 5200, 7800, 11000, 14000, 18000, 19500]
};
const peqBase = id => id.replace(/^peqR/, 'peq');  // peqRLmFreq -> peqLmFreq (stessi scatti e stessi aiuti del canale L)
// anello e centro: fId = frequenza a scatti (o la larghezza, senza scatti), gId = guadagno
function dual(fId0, gId0, label, kind, ringHelp) {
  const fId = pid(fId0), gId = pid(gId0), fi = S.byId[fId], gi = S.byId[gId]; if (!fi || !gi) return null;
  const steps = PEQ_STEPS[peqBase(fId0)], fInfo = Object.assign({}, fi, steps ? { steps } : {});
  const gInfo = Object.assign({}, gi, { fmt: v => (kind === 'cut' && v > 0.05 ? '−' : kind === 'boost' && v > 0.05 ? '+' : '') + num(v, 1) + ' dB' });
  fInfo.id = fId0; gInfo.id = gId0;  // id dell'istanza 1: stessi colori e formati
  const dk = new DualKnob(fInfo, gInfo, T(label), v => setParam(fId, v), v => setParam(gId, v), kind);
  dk.el.dataset.param = fId + ' ' + gId;
  dk.el.title = T(label) + ' — ' + T(ringHelp || 'Outer ring: frequency (stepped). Centre: amount.') + ' ' + helpFor(peqBase(gId0));
  (knobs[fId] = knobs[fId] || []).push({ el: dk.el, set: v => dk.setF(v) });
  (knobs[gId] = knobs[gId] || []).push({ el: dk.el, set: v => dk.setG(v) });
  dk.setF(S.params[fId] ?? fi.default); dk.setG(S.params[gId] ?? gi.default);
  return dk.el;
}
// le cinque facce delle bande per un canale: pre = 'peq' (L / Stereo) o 'peqR' (destro in Dual mono)
function peqFaces(pre) {
  const id = k => pre + k, ringQ = 'Outer ring: bandwidth (sharp to broad). Centre: amount.';
  const lo = face('Low', 'pq-band'); lo.append(dual(id('LfFreq'), id('LfBoost'), 'Boost', 'boost'), dual(id('LcFreq'), id('LcCut'), 'Atten', 'cut'));
  const lm = face('Low-mid', 'pq-band'); lm.append(dual(id('LmFreq'), id('LmBoost'), 'Boost', 'boost'), dual(id('LmQ'), id('LmCut'), 'Atten', 'cut', ringQ));
  const md = face('Mid', 'pq-band'); md.append(dual(id('MbFreq'), id('MbBoost'), 'Boost', 'boost'), dual(id('McFreq'), id('McCut'), 'Atten', 'cut'));
  const hm = face('High-mid', 'pq-band'); hm.append(dual(id('HmFreq'), id('HmBoost'), 'Boost', 'boost'), dual(id('HmQ'), id('HmCut'), 'Atten', 'cut', ringQ));
  const hi = face('High', 'pq-band pq-hi');
  const bw = mkKnob(id('HbQ'), 'Bandwidth', 's', { scale: [[0.1, 'SHARP'], [1, 'BROAD']] });
  hi.append(hrow('pq-hb', dual(id('HbFreq'), id('HbBoost'), 'Boost', 'boost'), bw), dual(id('HcFreq'), id('HcCut'), 'Atten', 'cut'));
  return { faces: [lo, lm, md, hm, hi], bw };
}
// canale mostrato dalle manopole: 'R' solo in Dual mono con il destro staccato
const peqView = (p = S.params, st = HWS) => PEQ.sep(p) && st.peqSide === 'R' ? 'R' : 'L';
function buildPeq(pm) {
  const MOD = pm.dataset.pmod, P = PID, pv = paramView(P), st = pmNum(pm) > 1 ? {} : HWS;  // st: canale mostrato e spettri, per istanza
  const view = () => peqView(pv, st);
  const body = hwModule(pm, 'Passive EQ', { power: 'peqOn', sub: 'stepped passive equaliser' });
  const L = peqFaces('peq'), R = has(pid('peqRLfFreq')) ? peqFaces('peqR') : null;
  // analizzatore in tempo reale: spettro in/out del motore con la curva del passive EQ sopra
  const of = face('Analyzer', 'hw-grow pq-an', 'in · out · eq'); const [ag, cv] = glass(); of.append(ag);
  // canale: levetta STEREO / DUAL MONO, Link, L / R, uscita
  const ch = face('Channel', 'pq-ch');
  const mid = pid('peqMode');
  const tg = has(mid) ? HW.HWToggle(T('Stereo'), T('Dual mono'), rp(mid) === 1, v => setParam(mid, v ? 1 : 0)) : null;
  if (tg) tg.el.dataset.param = mid;
  if (tg) { tg.el.title = T('Stereo: both channels with the same settings. Dual mono: each channel is an independent mono unit with its own controls.'); HWR.push(() => tg.set(rp(mid) === 1)); }
  const link = ledParam('peqRLink', 'Link');
  if (link) link.onclick = () => {  // si stacca il destro partendo dalle impostazioni del sinistro (nessun salto)
    const linkId = P('peqRLink'), preR = P('peqR'), preL = P('peq'), linked = Math.round(S.params[linkId] ?? 1) === 1;
    if (linked) for (const k in S.byId) {
      if (!k.startsWith(preR) || k === linkId || !/^[A-Z]/.test(k.slice(preR.length))) continue;
      const base = preL + k.slice(preR.length); if (has(base)) setParam(k, S.params[base] ?? S.byId[base].default);
    }
    setParam(linkId, linked ? 0 : 1);
  };
  const lr = R ? HW.HWBtnGroup([['L', 'L'], ['R', 'R']], 'L', c => { st.peqSide = c; hwRefresh(); }) : null;
  if (lr) { lr.el.title = T('Which channel the knobs show'); HWR.push(() => lr.set(view())); }
  const outL = mkKnob('peqOut', 'Output', 'm', { scale: [-12, -6, 0, 6] }), outR = R ? mkKnob('peqROut', 'Output', 'm', { scale: [-12, -6, 0, 6] }) : null;
  ch.append(hcol('pq-chc', tg && tg.el, hrow('pq-lr', link, lr && lr.el), outL, outR));
  // visibilita': Dual mono acceso mostra Link e L / R; con il destro staccato e R scelto si vedono le sue manopole
  HWR.push(() => {
    const dualMono = rp(mid) === 1, v = view();
    if (link) link.style.visibility = dualMono ? '' : 'hidden';
    if (lr) lr.el.style.visibility = PEQ.sep(pv) ? '' : 'hidden';
    for (const f of L.faces) f.style.display = v === 'L' ? '' : 'none';
    if (R) for (const f of R.faces) f.style.display = v === 'R' ? '' : 'none';
    if (outL) outL.style.display = v === 'L' ? '' : 'none';
    if (outR) outR.style.display = v === 'R' ? '' : 'none';
    body.classList.toggle('pq-r', v === 'R');
  });
  cv.title = T('Live spectrum: grey = input, blue = output. Amber = passive EQ response.') + ' ' + T('In Dual mono: amber = left, violet = right.');
  body.append(...L.faces, ...(R ? R.faces : []), of, ch);
  drawer(MOD, dt => drawPeqCurve(cv, dt, pv, st));
}
// guadagni delle bande con il loro segno (punti sulla curva) e le loro frequenze
const PEQ_BANDS = [['LfFreq', 'LfBoost', 1], ['LcFreq', 'LcCut', -1], ['LmFreq', 'LmBoost', 1], ['LmFreq', 'LmCut', -1], ['MbFreq', 'MbBoost', 1], ['McFreq', 'McCut', -1],
  ['HmFreq', 'HmBoost', 1], ['HmFreq', 'HmCut', -1], ['HbFreq', 'HbBoost', 1], ['HcFreq', 'HcCut', -1]];
function drawPeqCurve(cv, dt = 0.016, p = S.params, st = HWS) {
  if (!shown(cv)) return;
  const { g, w, h } = fitCanvas(cv), fs = S.fs || 48000, on = Math.round(p.peqOn || 0) === 1;
  // fondo da display con leggera vignettatura
  const bg = g.createLinearGradient(0, 0, 0, h); bg.addColorStop(0, '#0A0E11'); bg.addColorStop(1, '#06080A');
  g.fillStyle = bg; g.fillRect(0, 0, w, h);
  const L = 26, R = 28, top = 8, H = h - top - 16, W = w - L - R, B = top + H;
  const ticks = W > 360 ? [20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000] : [50, 200, 1000, 5000, 20000];
  // sottogriglia logaritmica (decadi) poi le etichette principali
  const X0 = f => L + W * Math.log(f / 20) / Math.log(1000);
  g.fillStyle = 'rgba(255,255,255,.025)';
  for (const dec of [10, 100, 1000, 10000]) for (let m = 2; m <= 9; m++) { const f = dec * m; if (f > 20 && f < 20000) g.fillRect(Math.round(X0(f)), top, 1, H); }
  const X = freqGrid(g, L, W, top, H, 20, 20000, ticks);
  // scale: a sinistra il guadagno dell'EQ (±18 dB), a destra il livello dello spettro (dBFS)
  const Y = db => top + H * (0.5 - db / 40), Ys = v => top + H * (-v / 90);
  g.font = '600 8.5px Inter, sans-serif'; g.textBaseline = 'middle';
  for (const d of [-18, -12, -6, 0, 6, 12, 18]) {
    const y = Y(d); g.fillStyle = d ? 'rgba(255,255,255,.045)' : 'rgba(255,255,255,.15)'; g.fillRect(L, Math.round(y), W, 1);
    if (d % 12 === 0 || H > 150) { g.textAlign = 'right'; g.fillStyle = d ? '#8A817A' : '#B5ADA4'; g.fillText(d > 0 ? '+' + d : String(d).replace('-', '−'), L - 4, y); }
  }
  g.textAlign = 'left';
  for (const v of [-20, -40, -60, -80]) { g.fillStyle = 'rgba(93,182,232,.5)'; g.fillText(String(v).replace('-', '−'), L + W + 4, Ys(v)); }
  g.save(); g.beginPath(); g.rect(L, top, W, H); g.clip();
  // spettri dal vivo: ingresso pieno grigio, uscita Ice con riempimento sfumato (ammorbiditi a 60 fps)
  const pre = smoothSpec('peqPre', V.livePre, dt, st), post = smoothSpec('peqPost', V.live, dt, st);
  if (pre) { specPath(g, pre, X, Ys, 20, 20000); g.lineTo(L + W, B); g.lineTo(L, B); g.closePath(); g.fillStyle = 'rgba(169,161,154,.12)'; g.fill(); }
  if (post) {
    specPath(g, post, X, Ys, 20, 20000); g.strokeStyle = 'rgba(93,182,232,.8)'; g.lineWidth = 1.2; g.stroke();
    g.lineTo(L + W, B); g.lineTo(L, B); g.closePath();
    const gr = g.createLinearGradient(0, top, 0, B); gr.addColorStop(0, 'rgba(93,182,232,.20)'); gr.addColorStop(1, 'rgba(93,182,232,.02)');
    g.fillStyle = gr; g.fill();
  }
  // risposta del passive EQ (le formule del motore); in Dual mono con il destro staccato anche la curva R, in viola
  const two = PEQ.sep(p), view = peqView(p, st);
  const chans = two ? (view === 'R' ? [0, 1] : [1, 0]) : [0];  // il canale mostrato si disegna per ultimo, sopra
  for (const ch of chans) {
    const d = PEQ.design(p, ch, fs), resp = f => f < fs / 2 ? PEQ.respDb(d, fs, f) : d.out, col = ch ? VIO : AMB, sel = !two || (ch === 1) === (view === 'R');
    const pts = []; for (let x = L; x <= L + W; x += 2) pts.push([x, Y(clamp(resp(20 * Math.pow(1000, (x - L) / W)), -22, 22))]);
    const line = () => { g.beginPath(); pts.forEach(([x, y], i) => i ? g.lineTo(x, y) : g.moveTo(x, y)); };
    if (sel) { line(); g.lineTo(L + W, Y(0)); g.lineTo(L, Y(0)); g.closePath(); g.fillStyle = on ? (ch ? 'rgba(183,156,255,.13)' : 'rgba(232,169,53,.13)') : 'rgba(125,117,112,.07)'; g.fill(); }
    line(); g.strokeStyle = on ? col : '#7D7570'; g.lineWidth = sel ? 2.2 : 1.4; g.globalAlpha = sel ? 1 : 0.7;
    g.shadowColor = on && sel ? (ch ? 'rgba(183,156,255,.55)' : 'rgba(232,169,53,.55)') : 'transparent'; g.shadowBlur = on && sel ? 8 : 0; g.stroke(); g.shadowBlur = 0; g.globalAlpha = 1;
    if (!sel) continue;
    // un punto per ogni sezione attiva del canale mostrato, alla sua frequenza
    const pfx = ch ? 'peqR' : 'peq';
    for (const [fK, gK, sign] of PEQ_BANDS) {
      const fId = pfx + fK, gId = pfx + gK;
      if (!(fId in p) || !(Math.abs(p[gId] || 0) > 0.05)) continue;
      const f = p[fId], x = X(f), y = Y(clamp(resp(f), -22, 22));
      g.beginPath(); g.arc(x, y, 3.6, 0, Math.PI * 2); g.fillStyle = sign > 0 ? col : WARN; g.fill(); g.strokeStyle = '#06080A'; g.lineWidth = 1.5; g.stroke();
    }
  }
  g.restore();
  // legenda
  g.font = '700 8.5px Raleway, Inter, sans-serif'; g.textAlign = 'left'; g.textBaseline = 'top';
  const leg = [['IN', 'rgba(200,192,184,.7)'], ['OUT', ICE], ...(two ? [['EQ L', on ? AMB : '#7D7570'], ['EQ R', on ? VIO : '#7D7570']] : [['EQ', on ? AMB : '#7D7570']])]; let lx = L + 6;
  for (const [t, c] of leg) { g.fillStyle = c; g.fillRect(lx, top + 6, 8, 2); g.fillText(T(t), lx + 11, top + 2); lx += g.measureText(T(t)).width + 24; }
}

// riduzione sui riquadri della catena (Glue, de-esser, clipper, colore); gli strumenti dei pannelli si disegnano a 60 fps
function onDynMeters(d) {
  for (const [id, i, full] of [['glueAct', 10, 6], ['deessAct', 9, 12], ['clipAct', 11, 8], ['colorAct', 14, 6]]) {
    const e = $(id); if (e) e.style.width = Math.min(100, (d[i] || 0) / full * 100) + '%';
  }
  if (typeof instDynMeters === 'function') instDynMeters(d);  // 1.6 [aggancio istanze.js]: riduzione delle istanze
}
const HW_BUILD = { clip: buildClip, width: buildWidth, deess: buildDeess, glue: buildGlue, comp: buildComp, sat: buildSat, trans: buildTrans, peq: buildPeq, color: buildColor };
// pannelli statici (index.html + app.js): EQ, M/S EQ e Limiter entrano nel sistema hardware spostando i loro nodi
// (stessi id, stessi gestori di app.js) dentro targhetta e facce; i grafici diventano finestre di vetro
const STATIC_HW = {
  eq: { name: 'Equalizer', power: 'eqOn', sub: 'stereo equaliser · dynamic bands', faces: [['Graph', 'eqgraph', 'hw-grow eq-g'], ['Bands', 'eqside', 'eq-s']] },
  ms: { name: 'M/S EQ', power: 'msOn', sub: 'mid / side equaliser', faces: [['Graph', 'eqgraph', 'hw-grow eq-g'], ['Bands', 'eqside', 'eq-s']] },
  lim: { name: 'Limiter', power: 'limiterOn', sub: 'true peak maximizer', faces: [['Limiter', 'limc', 'li-c'], ['Gain reduction', 'grhist', 'hw-grow li-g']] }
};
function wrapStatic() {
  for (const [mod, o] of Object.entries(STATIC_HW)) {
    const pm = document.querySelector(`.pmod[data-pmod="${mod}"]`); if (!pm) continue;
    const parts = o.faces.map(([, c]) => pm.querySelector('.' + c));
    const old = pm.querySelector(':scope > .hw-module'); if (old) old.remove();
    pm.classList.add('hwp', 'hwstatic');
    const body = hwModule(pm, o.name, { power: o.power, opt: false, sub: o.sub });
    o.faces.forEach(([t, c, cls], i) => { const f = face(t, cls), el = parts[i]; if (el) { if (/eqgraph|grhist/.test(c)) el.classList.add('hw-glass'); f.append(el); } body.append(f); });
  }
}
function buildHwPanels() {
  HWR.length = 0; for (const k in HWD) delete HWD[k];
  PID = id => id;
  try { wrapStatic(); } catch (e) { console.error('static panels', e); }
  for (const [mod, fn] of Object.entries(HW_BUILD)) {
    const pm = document.querySelector(`.pmod[data-pmod="${mod}"]`); if (!pm) continue;
    pm.innerHTML = ''; pm.classList.add('hwp');
    try { fn(pm); } catch (e) { console.error('panel ' + mod, e); }
  }
  hwRefresh();
}
// ciclo a 60 fps solo per il pannello visibile
let hwLast = 0;
function hwLoop(t) {
  const dt = clamp((t - hwLast) / 1000 || 0.016, 0.001, 0.1); hwLast = t;
  const list = HWD[S.mod];
  if (list && !document.hidden) for (const f of list) { try { f(dt); } catch (e) { console.error(e); } }
  requestAnimationFrame(hwLoop);
}
requestAnimationFrame(hwLoop);

renderChain();

// ---------- "Dalla DAW": REAPER (VST3) dice al plugin il file dell'item selezionato o della traccia.
// Trascinare un item dalla timeline di REAPER non funziona in nessun plugin: REAPER lo sposta al suo interno.
(async () => {
  const b = $('btnHost'); if (!b || !P.hostCan) return;
  try { if (!(await P.hostCan())) return; } catch (e) { return; }
  b.hidden = false;
  b.onclick = async () => {
    const p = await P.hostFile().catch(() => '');
    if (p) loadPath(p);
    else toast(T('Select an item in REAPER (or put PRECISION on the track with the audio), then press again.'));
  };
})();
