// FCP PRECISION · lingue. L'interfaccia e' scritta in inglese; qui la traduzione italiana.
// T(s): testo nella lingua scelta. applyLang(): traduce i testi fissi della pagina (nodi di testo e title).
// TN(s): note dell'assistente e messaggi del motore (frasi con numeri, tradotte con espressioni regolari).
'use strict';
const LANG = { cur: 'en' };
const IT = {
  // intestazione e trasporto
  'About PRECISION and license': 'Informazioni su PRECISION e licenza',
  'Listen': 'Ascolta', 'Listen again': 'Ascolta di nuovo',
  'Record the track while the DAW plays it: the assistant analyses this recording': "Registra il brano mentre la DAW lo suona: l'assistente analizza questa registrazione",
  'Open a track: WAV, AIFF, MP3, M4A, FLAC or CAF (or drop it on the window)': 'Apri un brano: WAV, AIFF, MP3, M4A, FLAC o CAF (oppure trascinalo nella finestra)',
  /* 04/12/2026: suggerimenti dell'Assistente nella colonna delle note (erano rimasti in inglese) */
  'Load a track and press <b>Analyse and master</b>: the assistant chooses EQ, M/S, dynamics, stereo and loudness. Then you can fine-tune every module.':
    'Carica un brano e premi <b>Analizza e masterizza</b>: l’Assistente sceglie EQ, M/S, dinamica, stereo e loudness. Poi rifinisci ogni modulo a mano.',
  'Choose the genre and the target, then press <b>Analyse and master</b>. Then you can fine-tune every module of the chain.':
    'Scegli il genere e l’obiettivo, poi premi <b>Analizza e masterizza</b>. Poi rifinisci a mano ogni modulo della catena.',
  'Press <b>Listen</b>, play the track in the DAW (20–30 seconds are enough, better the loudest part), then <b>Stop</b> and press <b>Analyse and master</b>.':
    'Premi <b>Ascolta</b>, fai suonare il brano nella DAW (bastano 20–30 secondi, meglio la parte più forte), poi <b>Stop</b> e premi <b>Analizza e masterizza</b>.',
  'Open track…': 'Apri brano…', 'Open a file…': 'Apri un file…',
  'Go to start': "All'inizio", 'Play / pause (space)': 'Riproduci / pausa (spazio)', 'Compare (B key)': 'Confronto (tasto B)',
  'ORIGINAL': 'ORIGINALE', 'Level match': 'Level match',
  'Turns the master down to the loudness of the original: you compare the sound, not the volume': "Abbassa il master al loudness dell'originale: confronti il suono, non il volume",
  'Audio output': 'Uscita audio', 'Language': 'Lingua', 'Quick guide': 'Guida rapida', 'Light / dark theme': 'Tema chiaro / scuro', 'Export…': 'Esporta…',
  // display
  'Spectrogram': 'Spettrogramma', 'Waveform': "Forma d'onda", 'Sonogram': 'Sonogramma', 'Spectrum': 'Spettro',
  'Which signal to show': 'Quale segnale mostrare', 'Before': 'Prima', 'After': 'Dopo', 'Both': 'Entrambi',
  'Waveform over the spectrogram': 'Forma d\'onda sopra lo spettrogramma', 'Wave': 'Onda', 'Range': 'Gamma',
  'Dynamic range of the colours (dB)': 'Gamma dinamica dei colori (dB)', 'Show the whole track (double click on the display)': 'Mostra tutto il brano (doppio clic sul display)',
  'Drop a track here': 'Trascina qui un brano', 'WAV, AIFF, MP3, M4A, FLAC · or': 'WAV, AIFF, MP3, M4A, FLAC · oppure',
  'wheel: zoom in time · Shift + wheel: scroll · click: position · double click: all': 'rotellina: zoom nel tempo · Maiusc + rotellina: scorri · clic: posizione · doppio clic: tutto',
  'Press Listen and play the track in the DAW': 'Premi Ascolta e fai suonare il brano nella DAW', 'or analyse a file': 'oppure analizza un file',
  // catena
  'Assistant': 'Assistente', 'automatic mastering': 'mastering automatico', 'Input': 'Ingresso', 'M/S EQ': 'M/S EQ', 'side cut': 'taglio laterale',
  'Equalizer': 'EQ', '5 bands': '5 bande', 'Dynamics': 'Dinamica', '3 bands': '3 bande', 'Limiter': 'Limiter',
  'Reset': 'Ripristina', 'Set every parameter back to its default': 'Riporta tutti i parametri ai valori predefiniti',
  'flat': 'piatto', 'band active': 'banda attiva', 'bands active': 'bande attive', 'automatic genre': 'genere automatico',
  // assistente
  'Genre': 'Genere', 'mastering profile': 'profilo di mastering', 'Recognize': 'Riconosci', 'automatic': 'automatico',
  'Electronic': 'Elettronica', 'Experimental ambient': 'Ambient sperimentale', 'Classical': 'Classica', 'Neutral': 'Neutro', 'Ambient': 'Ambient',
  'Target': 'Obiettivo', 'From genre': 'Dal genere', 'Custom': 'Personale', 'True peak ceiling': 'Ceiling true peak',
  'Reference': 'Riferimento', 'optional': 'facoltativo', 'Choose…': 'Scegli…', 'none': 'nessuno', 'Remove the reference': 'Togli il riferimento', 'loudness too': 'anche il loudness',
  'Recognized': 'Riconosciuto', 'YAMNet model': 'modello YAMNet', 'heuristic estimate': 'stima euristica', 'Analyse and master': 'Analizza e masterizza',
  'Speech': 'Parlato', 'Singing': 'Canto', 'Rap (voice)': 'Rap (voce)', 'Sounds: ': 'Suoni: ',
  'Press Listen and play the track: the model recognizes genre, voice and instruments.': 'Premi Ascolta e fai suonare il brano: il modello riconosce genere, voce e strumenti.',
  'Open a track: the model recognizes genre, voice and instruments.': 'Apri un brano: il modello riconosce genere, voce e strumenti.',
  'Model not available: the genre is estimated from dynamics and bass when you master.': 'Modello non disponibile: il genere viene stimato da dinamica e bassi quando masterizzi.',
  'Analysing…': 'Analisi in corso…',
  // pannelli
  'drag the points · wheel on a point: Q · double click: reset': 'trascina i punti · rotellina sul punto: Q · doppio clic: azzera',
  'centre: voice, kick, bass, snare': 'centro: voce, cassa, basso, rullante', 'sides: width, reverbs, air': 'lati: width, riverberi, aria',
  'High-pass': 'High-pass', 'Low': 'Bassi', 'Low-mid': 'Medio-bassi', 'High-mid': 'Medio-alti', 'High': 'Alti',
  'drag the lines to move the crossovers': 'trascina le linee per i crossover', 'limiter gain reduction, last 10 s': 'gain reduction del limiter negli ultimi 10 s',
  'LOW': 'BASSI', 'MID': 'MEDI', 'HIGH': 'ALTI', 'Gain reduction': 'Gain reduction',
  'Input gain': "Input gain", 'Frequency': 'Frequenza', 'Gain': 'Gain', 'Width': 'Width', 'Side low cut': 'Low cut Side',
  'Ceiling': 'Ceiling', 'Release': 'Release', 'Threshold': 'Threshold', 'Ratio': 'Ratio', 'Attack': 'Attack',
  'Low freq': 'Freq. bassi', 'Low gain': 'Bassi', 'Bell freq': 'Freq. bell', 'Bell gain': 'Bell', 'Bell Q': 'Q bell', 'High freq': 'Freq. alti', 'High gain': 'Alti',
  'off': 'spento', 'double click': 'doppio clic', 'Double click: type a value': 'Doppio clic: scrivi il valore',
  // meter e analisi
  'Levels': 'Livelli', 'Maximum true peak · click to reset': 'True peak massimo · clic per azzerare', 'Momentary': 'Momentaneo', 'Short-term': 'Breve', 'Integrated (master)': 'Integrato (master)',
  'Short-term loudness against the target': "Short-term loudness rispetto all'obiettivo", 'Correlation': 'Correlazione', 'Analysis': 'Analisi', 'Ref.': 'Rif.', 'Tonal balance': 'Bilanciamento tonale',
  'Integrated': 'Integrato', 'Short-term max': 'Breve max', 'Side / mid': 'Lat. / centr.',
  'sub': 'sub-bassi', 'bass': 'bassi', 'mids': 'medi', 'presence': 'presenza', 'air': 'aria',
  'Export': 'Esportazione', 'Same rate': 'Stessa frequenza', 'No dither': 'Senza dither', 'Noise-shaped dither': 'Dither con noise shaping',
  'Output sample rate (high-quality sinc resampling)': "Frequenza d'uscita (ricampionamento sinc di alta qualità)", 'Dither for 16 and 24 bit': 'Dither per 16 e 24 bit',
  'Exported: ': 'Esportato: ', 'Show file': 'Mostra il file',
  // stati
  'Listening… ': 'Ascolto… ', 'Loading…': 'Caricamento…', 'Recognizing…': 'Riconoscimento…', 'Mastering…': 'Masterizzazione…', 'Analysing the track': 'Analisi del brano', 'Machine learning: optimizing': 'Machine learning: ottimizzazione', 'drag the handles': 'trascina le maniglie', 'stepped controls are detented': 'i controlli a scatti hanno i fermi', 'Protecting the voice': 'Protezione della voce', 'Final render': 'Render finale', 'Exporting…': 'Esportazione…', 'Analysing the reference…': 'Analisi del riferimento…',
  'Stop · ': 'Ferma · ', 'no audio': 'senza audio', 'Audio output: ': 'Uscita audio: ',
  'Controller': 'Controller', 'Page': 'Pagina', 'Map to controller': 'Collega al controller',
  'On a hardware controller (Ableton Push, Logic, any MIDI controller) PRECISION shows one module at a time: a page selector and 8 knobs that follow it.': 'Su un controller (Ableton Push, Logic, qualsiasi controller MIDI) PRECISION mostra un modulo alla volta: un selettore di pagina e 8 manopole che lo seguono.',
  'Ableton Live: click the triangle in the title bar of the device, then Configure.': 'Ableton Live: clic sul triangolo nella barra del titolo del device, poi Configure.',
  'Press Map to controller: the page selector and the 8 knobs appear in the device (and on Push).': 'Premi Collega al controller: il selettore di pagina e le 8 manopole compaiono nel device (e sul Push).',
  'Press Configure again. To have it every time: right-click the device title › Save as Default Preset.': 'Premi di nuovo Configure. Per averlo sempre: clic destro sul titolo del device › Save as Default Preset.',
  'Done: the DAW has seen the 9 controls.': 'Fatto: la DAW ha visto i 9 controlli.',
  'Controller: show the modules on Ableton Push and other controllers': 'Controller: i moduli su Ableton Push e sugli altri controller',
  'Audio output': 'Uscita audio', 'Driver': 'Driver', 'Device': 'Dispositivo', 'System default': 'Predefinita del sistema', 'click to choose': 'clic per scegliere',
  'Search the devices again': 'Cerca di nuovo i dispositivi', 'Opening the output…': "Apertura dell'uscita…", 'No output found with this driver.': 'Nessuna uscita trovata con questo driver.',
  'Playing on: ': 'Suona su: ', 'the chosen output is not available, using the system default.': "l'uscita scelta non è disponibile, uso quella predefinita del sistema.",
  'The chosen audio output is not available: using the system default.': "L'uscita audio scelta non è disponibile: uso quella predefinita del sistema.",
  'No audio output: analysis and export work, listening does not.': "Nessuna uscita audio: l'analisi e l'esportazione funzionano, l'ascolto no.",
  'Unsupported format: open a WAV, AIFF, MP3, M4A/AAC, FLAC or CAF file.': 'Formato non supportato: apri un file WAV, AIFF, MP3, M4A/AAC, FLAC o CAF.',
  // display (views.js)
  'BEFORE': 'PRIMA', 'AFTER': 'DOPO', 'now': 'ora', 's ago': 's fa', 'after': 'dopo', 'before': 'prima', 'original': 'originale', 'target': 'obiettivo',
  'opposite phase: problems in mono': 'fase opposta: problemi in mono', 'very wide: check mono compatibility': 'molto largo: verifica la compatibilità mono', 'mono compatible': 'compatibile in mono',
  'Side/mid of the master: ': 'Laterale/centrale del master: ', 'Start playback for the live spectrum': 'Avvia la riproduzione per lo spettro dal vivo',
  'Play the track in the DAW for the live spectrum': 'Fai suonare il brano nella DAW per lo spettro dal vivo',
  'original (short-term)': 'originale (breve)', 'master (short-term)': 'master (breve)', 'master (momentary)': 'master (momentaneo)',
  'CORRELATION OVER TIME': 'CORRELAZIONE NEL TEMPO', 'Start playback for the vectorscope': 'Avvia la riproduzione per il vectorscope',
  'Play the track in the DAW for the vectorscope': 'Fai suonare il brano nella DAW per il vectorscope',
  // guida, sostegno, licenza (extras.js)
  'Next': 'Avanti', 'Back': 'Indietro', 'Done': 'Fatto', 'Skip guide': 'Salta la guida', "Don't show again": 'Non mostrare più',
  'All FCP': 'Tutti gli FCP', 'All FCP software (VIXER, FLUID, PRECISION and the others): 30 € in a single donation.': 'Tutti i software FCP (VIXER, FLUID, PRECISION e gli altri): 30 € con una sola donazione.',
  'Continue': 'Continua', 'Another amount': 'Altro importo', 'Close': 'Chiudi', 'Check': 'Verifica', 'Checking…': 'Verifica…',
  'Download the source code': 'Scarica il codice sorgente', 'Manual (PDF)': 'Manuale (PDF)', 'Website': 'Sito',
  // 1.6: passive EQ a 8 bande, Stereo / Dual mono (Stereo, Dual mono, Link, boost, cut e Q restano in inglese)
  'Outer ring: frequency (stepped). Centre: amount.': 'Anello esterno: frequenza (a scatti). Centro: quantità.',
  'Outer ring: bandwidth (sharp to broad). Centre: amount.': 'Anello esterno: larghezza (da stretta ad ampia). Centro: quantità.',
  'Stereo: both channels with the same settings. Dual mono: each channel is an independent mono unit with its own controls.': 'Stereo: i due canali con le stesse impostazioni. Dual mono: ogni canale è un\'unità mono indipendente con i suoi comandi.',
  'Which channel the knobs show': 'Quale canale mostrano le manopole',
  'In Dual mono: amber = left, violet = right.': 'In Dual mono: ambra = sinistro, viola = destro.'
};
// note dell'assistente e messaggi del motore: [espressione, sostituzione]
const IT_RE = [
  [/^Machine learning: the optimizer tried (\d+) chains \((\d+) controls together\) against the target learned from (\d+) masters(?: and (\d+) mix\/master pairs)?\.$/, (m, e, d, n, c) => `Machine learning: l'ottimizzatore ha provato ${e} catene (${d} controlli insieme) verso il bersaglio imparato da ${n} master` + (c ? ` e ${c} coppie mix/master.` : '.')],
  [/^Distance from the learned target: (\S+) -> (\S+)\.$/, (m, a, b) => `Distanza dal bersaglio appreso: ${dec(a)} → ${dec(b)}.`],
  [/^Optimizer adjusted: (.+)\.$/, (m, l) => `L'ottimizzatore ha regolato: ${l.replace(/ -> /g, ' → ')}.`],
  [/^Learned model not available: optimizer skipped\.$/, () => 'Modello appreso non disponibile: ottimizzazione saltata.'],
  [/^Learned model has no data for this genre: optimizer skipped\.$/, () => 'Il modello appreso non ha dati per questo genere: ottimizzazione saltata.'],
  [/^Glue (\S+):1, threshold (\S+) dB: about (\S+) dB of gentle bus compression on the loud parts \(attack (\S+) ms, auto release\)\.$/, (m, r, t, g, a) => `Glue ${dec(r)}:1, threshold ${dec(t)} dB: circa ${dec(g)} dB di compressione da bus leggera nelle parti forti (attack ${a} ms, auto release).`],
  [/^Multiband compression (\S+):1, only on the band peaks \(track dynamics: PLR (\S+) dB\)$/, (m, r, p) => `Compressione multiband ${dec(r)}:1, solo sui picchi delle bande (dinamica del brano: PLR ${dec(p)} dB)`],
  [/^Tape colour: drive (\S+) dB, mix (\d+) %\.$/, (m, d, x) => `Colore tape: drive ${dec(d)} dB, mix ${x} %.`],
  [/^Voice protection: at full loudness the voice dropped (\S+) dB when the beat comes in; (.+) \(now (\S+) dB\)\. Louder than this the limiter pushes the voice down\.( Voice parts found on the isolated voice \(Demucs\)\.)?$/, (m, d, w, n, sep) => `Protezione della voce: a pieno volume la voce scendeva di ${dec(d)} dB quando entra il beat; ${w.replace('Glue eased', 'Glue alleggerito').replace(/loudness lowered (\S+) dB/, (x, v) => `loudness abbassato di ${dec(v)} dB`)} (ora ${dec(n)} dB). Più forte di così il limiter spinge giù la voce.${sep ? ' Parti vocali trovate sulla voce isolata (Demucs).' : ''}`],
  [/^Gain staging: input (\S+) dB, the chain works at about (\S+) LUFS \(0 VU\)\.$/, (m, g, l) => `Gain staging: ingresso ${dec(g)} dB, la catena lavora a circa ${dec(l)} LUFS (0 VU).`],
  [/^Limiter working (\S+) dB on the loud parts: for this mix a cleaner master is around (\S+) LUFS\.$/, (m, w, l) => `Il limiter lavora ${dec(w)} dB nelle parti forti: per questo mix un master più pulito sta intorno a ${dec(l)} LUFS.`],
  [/^Clipper at (\S+) dBFS before the limiter: it takes about (\S+) dB of the sharpest peaks, the limiter works less\.$/, (m, t, d) => `Clipper a ${dec(t)} dBFS prima del limiter: toglie circa ${dec(d)} dB dei picchi più aguzzi, il limiter lavora meno.`],
  [/^Reference loudness (\S+) LUFS not used as is: target (\S+) LUFS \(a reference never makes the master quieter than the track; range (\S+) to (\S+) LUFS\)\.$/, (m, r, t, a, b) => `Loudness del riferimento ${dec(r)} LUFS non usato così com'è: obiettivo ${dec(t)} LUFS (un riferimento non rende mai il master più basso del brano; intervallo da ${dec(a)} a ${dec(b)} LUFS).`],
  [/^Target loudness from the reference: (\S+) LUFS\.$/, (m, t) => `Loudness obiettivo dal riferimento: ${dec(t)} LUFS.`],
  [/^Tonal balance checked after the whole chain: EQ refined\.$/, () => 'Bilanciamento tonale ricontrollato dopo tutta la catena: EQ rifinito.'],
  [/^De-esser on 6\.5 kHz \(sibilants (\S+) dB above the usual level\), threshold (\S+) dB\.$/, (m, a, t) => `De-esser su 6,5 kHz (sibilanti ${dec(a)} dB sopra il livello abituale), threshold ${dec(t)} dB.`],
  [/^Genre recognized: (.+?) \(YAMNet model, (\d+) %\)\.$/, (m, g, p) => `Genere riconosciuto: ${T(g)} (modello YAMNet, ${p} %).`],
  [/^Genre recognized: (.+?) \(the model hears another genre, such as pop, rock or folk: neutral profile\)\.$/, (m, g) => `Genere riconosciuto: ${T(g)} (il modello sente un altro genere, come pop, rock o folk: profilo neutro).`],
  [/^Genre recognized: (.+?) \(no clear genre from the model: estimated from dynamics and bass\)\.$/, (m, g) => `Genere riconosciuto: ${T(g)} (il modello non trova un genere chiaro: stima da dinamica e bassi).`],
  [/^Voice: speech (\d+) %, singing (\d+) %, rap (\d+) %\.$/, (m, a, b, c) => `Voce: parlato ${a} %, canto ${b} %, rap ${c} %.`],
  [/^Genre estimated: (.+?) \(from dynamics, bass and voice: voice (\d+) %, sub-bass (\S+) dB vs mids\)\.$/, (m, g, v, d) => `Genere stimato: ${T(g)} (stima da dinamica, bassi e voce: voce ${v} %, sub-bassi ${dec(d)} dB sui medi).`],
  [/^Profile: (.+)\.$/, (m, g) => `Profilo: ${T(g)}.`],
  [/^EQ (\S+) dB: sub-bass \(90 Hz shelf\)$/, (m, d) => `EQ ${dec(d)} dB: sub-bassi (shelf 90 Hz)`],
  [/^EQ (\S+) dB: bass \(250 Hz\)$/, (m, d) => `EQ ${dec(d)} dB: bassi (250 Hz)`],
  [/^EQ (\S+) dB: presence \(3\.5 kHz\)$/, (m, d) => `EQ ${dec(d)} dB: presenza (3,5 kHz)`],
  [/^EQ (\S+) dB: air \(10 kHz shelf\)$/, (m, d) => `EQ ${dec(d)} dB: aria (shelf 10 kHz)`],
  [/^Multiband compression off: the profile keeps the natural dynamics\.$/, () => 'Compressione multiband spenta: il profilo rispetta la dinamica naturale.'],
  [/^Multiband compression (\S+):1 \(track dynamics: PLR (\S+) dB\)$/, (m, r, p) => `Compressione multiband ${dec(r)}:1 (dinamica del brano: PLR ${dec(p)} dB)`],
  [/^M\/S EQ: presence (\S+) dB on the Mid only \(3 kHz\), for the voice\.$/, (m, d) => `M/S EQ: presenza ${dec(d)} dB solo sul Mid (3 kHz), per la voce.`],
  [/^M\/S EQ: air on the Side (\S+) dB \(10 kHz shelf\): the highs were narrower than the mix\.$/, (m, d) => `M/S EQ: aria sul Side ${dec(d)} dB (shelf 10 kHz): gli alti erano più stretti del mix.`],
  [/^M\/S EQ: Side cut below (\d+) Hz \(mono bass\)\.$/, (m, f) => `M/S EQ: Side tagliato sotto ${f} Hz (bassi mono).`],
  [/^The track is almost mono: stereo width left unchanged\.$/, () => 'Il brano è quasi mono: stereo width lasciata invariata.'],
  [/^Very wide or poorly mono-compatible stereo: width reduced to 0\.85\.$/, () => 'Stereo molto largo o poco compatibile in mono: width ridotta a 0,85.'],
  [/^The track was already louder than the target \((\S+) LUFS\): the level was lowered\.$/, (m, l) => `Il brano era già più forte dell'obiettivo (${dec(l)} LUFS): il volume è stato abbassato.`],
  [/^Target (\S+) LUFS not reached: result (\S+) LUFS\.$/, (m, a, b) => `Obiettivo ${dec(a)} LUFS non raggiunto: risultato ${dec(b)} LUFS.`],
  [/^Final dynamics very reduced \(PLR (\S+) dB\): consider a quieter target\.$/, (m, p) => `Dinamica finale molto ridotta (PLR ${dec(p)} dB): valuta un obiettivo meno forte.`],
  [/^Limiter gain (\S+) dB, ceiling (\S+) dBTP\.$/, (m, g, c) => `Gain al limiter ${dec(g)} dB, ceiling ${dec(c)} dBTP.`],
  // 1.6: note nuove (riferimento, colour compressor, passive EQ, saturation guard, de-esser v3, ML, multicanale)
  [/^The reference is band-limited \((\S+) kHz, like an mp3 or a video\): its highs are ignored\.$/, (m, f) => `Il riferimento ha la banda limitata (${dec(f)} kHz, come un mp3 o un video): i suoi alti vengono ignorati.`],
  [/^Colour compressor (\S+):1, threshold (\S+) dB: about (\S+) dB of slow vari-mu compression with tube colour (\d+) % \(density without crushing\)\.$/, (m, r, t, g, d) => `Colour compressor ${dec(r)}:1, threshold ${dec(t)} dB: circa ${dec(g)} dB di compressione vari-mu lenta con colore valvolare ${d} % (densità senza schiacciare).`],
  [/^Boosts on the passive EQ \(broad curves, a touch of colour\), cuts on the clean EQ: (.+)\.$/, (m, l) => `Esaltazioni sul Passive EQ (curve larghe, un tocco di colore), tagli sull'EQ pulito: ${l.replace(/\blow (\S+) dB at (\d+) Hz/g, (x, g, f) => `low ${dec(g)} dB a ${f} Hz`).replace(/\bmids (\S+) dB at (\d+) Hz/g, (x, g, f) => `mid ${dec(g)} dB a ${f} Hz`).replace(/\bhighs (\S+) dB at (\d+) Hz/g, (x, g, f) => `high ${dec(g)} dB a ${f} Hz`)}.`],
  [/^Saturation guard: the bass was getting dirty \((\S+) dB\); (.*)now (\S+) dB\. A clean low end matters more than the last dB\.$/, (m, a, w, b) => `Saturation guard: i bassi si stavano sporcando (${dec(a)} dB); ${w.replace(/clipper eased (\S+) dB/, (x, v) => `clipper alleggerito di ${dec(v)} dB`).replace(/passive low boost reduced (\S+) dB/, (x, v) => `esaltazione low del Passive EQ ridotta di ${dec(v)} dB`).replace('multiband off', 'multiband spento').replace(/loudness lowered (\S+) dB/, (x, v) => `loudness abbassato di ${dec(v)} dB`)}ora ${dec(b)} dB. Bassi puliti contano più dell'ultimo dB.`],
  [/^De-esser v3 set on the isolated voice \(Demucs, (\d+) sibilants\): sibilance (\S+) dB -> (\S+) dB \(p95 - median; Italian rap masters (\S+)-(\S+) dB\); band (\d+)-(\d+) Hz around (\d+) Hz, only above (\S+) dB, so hi-hats, cymbals and air stay as they are\. Only the harsh sibilants are reduced\.$/, (m, n, a, b, lo, hi, f0, f1, fc, t) => `De-esser v3 regolato sulla voce isolata (Demucs, ${n} sibilanti): sibilanza ${dec(a)} dB → ${dec(b)} dB (p95 − mediana; master rap italiani ${dec(lo)}–${dec(hi)} dB); banda ${f0}–${f1} Hz intorno a ${fc} Hz, solo sopra ${dec(t)} dB, così hi-hat, piatti e aria restano come sono. Vengono ridotte solo le sibilanti aspre.`],
  [/^De-esser off: the brightest moments of the mix \(sibilance (\S+) dB\) come from the beat, not from the voice \((\d+) % are sibilants on the isolated voice\)\.$/, (m, a, p) => `De-esser spento: i momenti più brillanti del mix (sibilanza ${dec(a)} dB) vengono dal beat, non dalla voce (il ${p} % sono sibilanti sulla voce isolata).`],
  [/^De-esser off: sibilance (\S+) dB \(p95 - median\), below the Italian rap masters \((\S+)-(\S+) dB\)\. The sibilants stay present\.$/, (m, a, lo, hi) => `De-esser spento: sibilanza ${dec(a)} dB (p95 − mediana), sotto i master rap italiani (${dec(lo)}–${dec(hi)} dB). Le sibilanti restano presenti.`],
  [/^De-esser v3 on \(sibilance (\S+) dB, p95 - median; Italian rap masters up to (\S+) dB\), threshold (\S+) dB, sensitivity (\d+) %\. Only the harsh sibilants are reduced\.$/, (m, a, hi, t, s) => `De-esser v3 acceso (sibilanza ${dec(a)} dB, p95 − mediana; master rap italiani fino a ${dec(hi)} dB), threshold ${dec(t)} dB, sensibilità ${s} %. Vengono ridotte solo le sibilanti aspre.`],
  [/^Multiband compression off: Glue and colour compressor hold the mix, the bass stays clean\.$/, () => 'Compressione multiband spenta: Glue e Colour compressor tengono insieme il mix, i bassi restano puliti.'],
  [/^Machine learning: the target also follows the reference \(crest, width per band, dynamics, tonal shape\)\.$/, () => 'Machine learning: il bersaglio segue anche il riferimento (crest, larghezza per banda, dinamica, forma tonale).'],
  [/^Track too short or silent: optimizer skipped\.$/, () => 'Brano troppo corto o silenzioso: ottimizzazione saltata.'],
  [/^Optimizer: excerpt analysis failed\.$/, () => "Ottimizzatore: analisi degli estratti non riuscita."],
  [/^Multichannel (\S+): settings decided on the front L\/R pair and applied to every pair \(centre in mono, LFE (with the full chain|trim and limiter only)\); the loudness target refers to the L\/R pair, the limiter is linked on all channels\.$/, (m, f, l) => `Multicanale ${f}: impostazioni decise sulla coppia frontale L/R e applicate a tutte le coppie (centro in mono, LFE ${l === 'with the full chain' ? 'con la catena completa' : 'solo trim e limiter'}); l'obiettivo di loudness si riferisce alla coppia L/R, il limiter è collegato su tutti i canali.`],
  [/^This output plays (\d+) channels: you are hearing only the front L\/R pair of the (\d+)-channel track \(no downmix\)\. Processing and export keep all channels\.$/, (m, o, n) => `Questa uscita suona ${o} canali: senti solo la coppia frontale L/R del brano a ${n} canali (senza downmix). Elaborazione ed export tengono tutti i canali.`],
  [/^This file is a (\S+) ring: PRECISION masters mono, stereo, quad, 5\.1, 7\.1 and 7\.1\.4 only \(no channel pairing is defined for rings\)\.$/, (m, f) => `Questo file è un anello ${f}: PRECISION masterizza solo mono, stereo, quad, 5.1, 7.1 e 7.1.4 (per gli anelli non è definito un abbinamento dei canali).`],
  [/^This file is Ambisonics \(B-format\): a mastering chain would damage the spatial encoding\. Master the decoded speaker feeds instead\.$/, () => 'Questo file è Ambisonics (B-format): una catena di mastering rovinerebbe la codifica spaziale. Masterizza invece i canali già decodificati per gli altoparlanti.'],
  [/^Unsupported channel count \((\d+)\): PRECISION reads mono, stereo, quad \(4\), 5\.1 \(6\), 7\.1 \(8\) and 7\.1\.4 \(12\)\.$/, (m, n) => `Numero di canali non supportato (${n}): PRECISION legge mono, stereo, quad (4), 5.1 (6), 7.1 (8) e 7.1.4 (12).`],
  [/^The track is silent: nothing processed\.$/, () => 'Il brano è silenzioso: nessuna elaborazione.'],
  [/^Listened from the DAW, (\d+) s$/, (m, s) => `Ascolto dalla DAW · ${s} s`],
  [/^Listening too short: play the track in the DAW for at least 3 seconds, then stop listening\.$/, () => "Ascolto troppo breve: fai suonare il brano nella DAW per almeno 3 secondi, poi ferma l'ascolto."],
  [/^First press Listen and play the track in the DAW \(or open a file\)\.$/, () => 'Prima premi Ascolta e fai suonare il brano nella DAW (oppure apri un file).'],
  [/^In the plug-in the master is printed by the DAW \(render \/ bounce the track\)\.$/, () => 'Nel plugin il master si stampa dalla DAW (esporta / bounce della traccia).'],
  [/^no track loaded$/, () => 'nessun brano caricato'],
  [/^none \(test\)$/, () => 'nessuna (prova)'], [/^default output$/, () => 'uscita predefinita'],
  [/^default audio output not available$/, () => 'uscita audio predefinita non disponibile'],
  [/^audio output not available$/, () => 'uscita audio non disponibile'], [/^the chosen audio output is not connected$/, () => "l'uscita audio scelta non è collegata"],
  [/^the audio driver is not available(.*)$/, (_, x) => 'il driver audio non è disponibile' + x], [/^could not start the audio output$/, () => "impossibile avviare l'uscita audio"],
  [/^no ASIO driver installed$/, () => 'nessun driver ASIO installato'], [/^could not open the ASIO driver$/, () => 'impossibile aprire il driver ASIO'],
  [/^could not start the ASIO driver$/, () => 'impossibile avviare il driver ASIO'], [/^the ASIO driver did not start(.*)$/, (_, x) => 'il driver ASIO non si è avviato' + x],
  [/^the ASIO driver has no outputs$/, () => 'il driver ASIO non ha uscite'], [/^the ASIO driver does not support (\d+) Hz$/, (_, x) => 'il driver ASIO non supporta ' + x + ' Hz'],
  [/^the ASIO driver could not switch to (\d+) Hz$/, (_, x) => 'il driver ASIO non è riuscito a passare a ' + x + ' Hz'],
  [/^the ASIO driver gave no buffer size$/, () => 'il driver ASIO non ha indicato la dimensione del buffer'],
  [/^the ASIO driver gave no channel information$/, () => 'il driver ASIO non ha dato le informazioni sui canali'],
  [/^unsupported ASIO sample format \((\d+)\)$/, (_, x) => 'formato dei campioni ASIO non supportato (' + x + ')'],
  [/^the ASIO driver could not create its buffers$/, () => 'il driver ASIO non è riuscito a creare i buffer'],
  [/^cannot open (.+) \(unknown format\)$/, (m, p) => `impossibile aprire ${p} (formato non riconosciuto)`],
  [/^the file contains no audio: (.+)$/, (m, p) => `il file non contiene audio: ${p}`],
  [/^cannot write (.+)$/, (m, p) => `impossibile scrivere ${p}`],
];
const dec = s => String(s).replace('.', ',').replace('-', '−');
// 04/12: nomi dei moduli, dei comandi e dei termini tecnici restano in inglese anche nell'interfaccia italiana
// (come li usano i tecnici del suono in Italia); in italiano restano le spiegazioni.
const KEEP_EN = new Set(["M/S EQ", "Level match", "Spectrogram", "Sonogram", "Spectrum", "Waveform", "Range", "Input", "Equalizer", "Dynamics", "Transient", "Saturation", "Multiband", "Single band", "Passive EQ", "True peak ceiling", "High-pass", "Low cut", "High cut", "Gain reduction", "Input gain", "Gain", "Width", "Side low cut", "Right low cut", "Ceiling", "Release", "Threshold", "Ratio", "Attack", "Low freq", "Low gain", "Bell freq", "Bell gain", "Bell Q", "High freq", "High gain", "Momentary", "Short-term", "Integrated (master)", "Integrated", "Short-term max", "Correlation", "Knee", "Character", "Oversampling", "Peak detection", "Transparent", "Punchy", "Smooth", "Clean", "Analog", "Transformer", "Auto release", "Auto release (ARC)", "Tape", "Tube", "Pentode", "Console", "dyn", "single", "WIDEBAND", "Stereo image", "Thr", "Analyzer", "Transfer", "Image", "Shuffle", "Space", "Output", "3-band width", "Detection", "Bus compressor", "Drive", "Shape", "Slope", "Trim", "Solo side", "Full mix", "Solo vocal", "Sensitivity", "Amount", "Makeup", "Compress", "Expand", "Look-ahead", "Link", "EXP", "Punish", "Thump", "Tone", "Steep", "Focus", "Keep high", "Keep low", "Speed", "Clip", "Pump", "Sustain", "GAIN", "Boost", "Atten", "Bandwidth", "Sens", "Mix", "Dry/Wet", "Harmonics", "Reduction", "Max reduction", "Noise-shaped dither", "Vectorscope", "Low", "Low-mid", "Mid", "High-mid", "High", "Low / mid", "Mid / high"]);
const hasIT = s => !KEEP_EN.has(s) && Object.prototype.hasOwnProperty.call(IT, s);
function T(s) { return LANG.cur === 'it' && s != null && hasIT(s) ? IT[s] : s; }
function TN(s) {
  if (LANG.cur !== 'it' || s == null) return s;
  if (hasIT(s)) return IT[s];
  if (KEEP_EN.has(s)) return s;
  for (const [re, f] of IT_RE) { const m = String(s).match(re); if (m) return f(...m); }
  return s;
}
// Testi fissi della pagina: l'originale inglese resta nel nodo (__en), cosi' si puo' tornare indietro.
function applyLang(root) {
  root = root || document.body;
  const w = document.createTreeWalker(root, NodeFilter.SHOW_TEXT);
  for (let n = w.nextNode(); n; n = w.nextNode()) {
    const p = n.parentNode; if (!p || p.closest('script,style,#notes,#recogBars,#recogTop,#fileName,#fileInfo,#refName,#expMsg,#toast,.k-val,output,.nolang')) continue;
    if (n.__en == null) { const t = n.nodeValue.trim(); if (!t) continue; n.__en = n.nodeValue; }
    const raw = n.__en, t = raw.trim(), lead = raw.slice(0, raw.indexOf(t)), tail = raw.slice(raw.indexOf(t) + t.length);
    n.nodeValue = lead + T(t) + tail;
  }
  for (const e of root.querySelectorAll('[title]')) { if (e.__ent == null) e.__ent = e.title; e.title = T(e.__ent); }
  document.documentElement.lang = LANG.cur;
}

// 1.6 beta: modulo Input come sezione d'ingresso da console (app/ui/input.js). Nomi dei controlli e dei caratteri del
// preamp in inglese (KEEP_EN), spiegazioni in italiano.
Object.assign(IT, {
  'console input section': "sezione d'ingresso da console", 'Filters': 'Filtri', 'Signal': 'Segnale', 'File peak': 'Peak del file',
  'VU meter of the signal leaving the input section (300 ms). 0 VU = −18 dBFS.': "VU del segnale in uscita dalla sezione d'ingresso (300 ms). 0 VU = −18 dBFS.",
  'Peak level leaving the input section, with a 1.5 s peak hold.': "Livello di picco in uscita dalla sezione d'ingresso, con tenuta del picco di 1,5 s.",
  'Peak of the loaded track after the input gain (before the preamp).': 'Picco del brano caricato dopo il gain d\'ingresso (prima del preamp).',
  'Lit when there is signal (above −50 dBFS).': 'Acceso quando c\'è segnale (sopra −50 dBFS).',
  'Amber: the preamp is colouring. Red: it is pushed hard into the knee.': 'Ambra: il preamp sta colorando. Rosso: è spinto a fondo nel ginocchio.',
  'The input section leaves above 0 dBFS (held 2 s): lower the gain.': "La sezione d'ingresso esce sopra 0 dBFS (tenuto 2 s): abbassa il gain."
});
for (const s of ['Preamp', 'Meter', 'Peak', 'HPF', 'LPF', 'Class A', 'VCA', 'Discrete op-amp', 'Vintage broadcast',
  'CLEAN', 'CLASS A', 'OP-AMP', 'TUBE', 'BROADCAST']) KEEP_EN.add(s);

// 1.6 beta: tutti i moduli sul sistema grafico hardware (modules.js). Nomi di moduli, controlli e spie in inglese
// (KEEP_EN), righe descrittive delle targhette e spiegazioni in italiano.
Object.assign(IT, {
  'Band': 'Banda', 'Bands': 'Bande', 'Before / after': 'Prima / dopo', 'Channel': 'Canale', 'Graph': 'Grafico', 'Meters': 'Strumenti',
  'five analog styles': 'cinque stili analogici', 'image · shuffle · 3-band width': 'image · shuffle · width a 3 bande',
  'mid / side equaliser': 'equalizzatore mid / side', 'oversampled soft clipper': 'soft clipper in oversampling',
  'sibilance processor': 'processore delle sibilanti', 'stepped passive equaliser': 'equalizzatore passivo a scatti',
  'stereo equaliser · dynamic bands': 'equalizzatore stereo · bande dinamiche', 'three-band compressor': 'compressore a tre bande',
  'vari-mu style': 'stile vari-mu',
  'V3: the detector of 1.6. V2: the one of 1.5, kept for the sessions saved with it.': 'V3: il detector della 1.6. V2: quello della 1.5, tenuto per le sessioni salvate con quella versione.'
});
for (const s of ['Detector', 'Dual mono', 'Over', 'In', 'Out', 'GR', 'Clipper', 'De-esser', 'Stereo', 'Colour compressor',
  'bus compressor', 'attack · pump · sustain', 'true peak maximizer']) KEEP_EN.add(s);
// 1.6: vista per canale (app/ui/channels.js). Sigle dei canali (L R C LFE Ls Rs …) e "trim" restano in inglese.
Object.assign(IT, {
  'All channels': 'Tutti i canali', 'Front L/R': 'Coppia L/R', 'Channels to show': 'Canali da mostrare',
  'Channel format of the track (VIXER order)': 'Formato dei canali del brano (ordine di VIXER)',
  'Channel trims': 'Trim dei canali',
  'LFE through the full chain (off: trim and limiter only)': 'LFE in tutta la catena (spento: solo trim e limiter)',
  'Level of each channel at the input, before the chain. Double click: 0 dB.': "Livello di ogni canale all'ingresso, prima della catena. Doppio clic: 0 dB.",
  'not listened: the plug-in records the front L/R pair': 'non ascoltato: il plugin registra la coppia frontale L/R',
  'no data': 'nessun dato',
  'Start playback for the live sonogram': 'Avvia la riproduzione per il sonogramma dal vivo',
  'Front L/R pair': 'Coppia frontale L/R',
  'Front L/R pair (the plug-in analyses this pair)': 'Coppia frontale L/R (il plugin analizza questa coppia)'
});
Object.assign(IT, { 'wheel: scroll the channels · Ctrl/⌘ + wheel: zoom in time': 'rotellina: scorri i canali · Ctrl/⌘ + rotellina: zoom nel tempo' });
// 1.6 beta: istanze 2 e 3 dei moduli facoltativi (app/ui/instances.js). I nomi dei moduli ("De-esser 2",
// "Passive EQ 3") restano in inglese; in italiano solo le spiegazioni.
Object.assign(IT, {
  'Controls': 'Comandi', 'Right channel (Dual mono)': 'Canale destro (Dual mono)',
  'Add a module to the chain (de-esser, transient shaper, saturation, clipper, passive EQ, colour compressor; up to three of each). Drag the modules to change their order.':
    'Aggiungi un modulo alla catena (de-esser, transient shaper, saturation, clipper, passive EQ, Colour compressor; fino a tre per tipo). Trascina i moduli per cambiarne l\'ordine.'
});
