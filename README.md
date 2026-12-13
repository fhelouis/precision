# FCP PRECISION

FCP PRECISION, the mastering software by Feliciano Chiriaco Plugins: one C++ DSP engine for the command line, the app and the AU / VST3 plug-ins (PRECISION Suite: every module as its own plug-in), manual or automatic mode, multichannel up to 7.1.4.

Part of **Feliciano Chiriaco Plugins (FCP)** · https://felicianochiriaco.it/software-precision.html · all FCP software: **FCP Factory** (https://felicianochiriaco.it/software-factory.html).

## License
GNU AGPL-3.0-only (see `LICENSE.txt`), with the additional terms of AGPL §7 (see `NOTICE.txt`): visible attribution to Feliciano Chiriaco; the names and logos FCP and FCP PRECISION are not licensed as trademarks.

## Notes
- This repository contains the source code only, published without the private development history.
- Private services (license server, download storage, tester lists) are not included; release scripts that use them are omitted.
- Third-party SDKs (Steinberg VST3 SDK, WebView2 and the others listed below) are not included: download them as described in the project notes.
- The project notes below are in Italian.

---


**Feliciano Chiriaco Plugins** · software di mastering, versione 1.5.0. Un solo motore DSP in C++ per tre usi:
**riga di comando**, **app** e **plugin AU / VST3**.
Due modalità, sempre selezionabili: **manuale** (ogni parametro a mano) e **automatica**
(analisi del brano e impostazioni proposte, anche copiando un brano di riferimento).

## Catena

| Stadio | Cosa fa |
|---|---|
| Guadagno d'ingresso | ±24 dB |
| EQ | passa-alto Butterworth 24 dB/ott, mensola bassa, due campane (frequenza, guadagno, Q), mensola alta |
| Compressore multibanda | 3 bande con incroci Linkwitz-Riley 24 dB/ott a somma piatta; soglia, rapporto, attacco, rilascio, guadagno per banda; ginocchio morbido 6 dB, bande collegate in stereo |
| Immagine stereo | ampiezza 0-2 (M/S), bassi mono sotto una frequenza scelta |
| Limiter | true peak con sovracampionamento 4x, anticipo 5 ms, tetto in dBTP, rilascio |
| Ingresso | WAV (PCM 16/24/32, float); su macOS anche AIFF, MP3, M4A/AAC, FLAC, ALAC, CAF |
| Esportazione | WAV 16/24 bit con dither TPDF, oppure 32 bit float, alla frequenza del brano |
| Misure | loudness EBU R128 (momentaneo, breve, integrato con gate, LRA), true peak, PLR, correlazione, bilanciamento tonale in 5 bande |

Latenza fissa: 5 ms + 12 campioni (251 campioni a 48 kHz), uguale anche con il limiter spento.

### Moduli 1.5

Tutti i nuovi parametri sono in fondo alla tabella (`engine/src/Params.cpp`): gli id AU/VST3 dei parametri precedenti
non cambiano. Latenza fissa della catena: 459 campioni a 48 kHz (limiter 8 ms + 12, clipper 16, e 16 per ognuno
dei tre stadi sovracampionati 4x: saturazione, Color, clip dei transienti), uguale con i moduli spenti o fuori catena.

| Modulo | Novità (id dei parametri) |
|---|---|
| Clipper | guadagno contro il tetto `clipGain`, uscita `clipOut`; misure: riduzione, over L/R, picchi in/out |
| Stereo | "shuffle" sul Side basso `stShuffleFreq` / `stSpace`, trim `stInTrim` / `stOutTrim` |
| De-esser v2 | rilevazione 0..1 dal rapporto 4-12 kHz / 200 Hz-3 kHz, soglia automatica sulla media mobile (un tono acuto costante non viene tagliato), EQ delle sibilanti e delle parti sonore: `deessMode`, `deessSens`, `deessAmount`, `deessAuto`, `deessSmooth`, `deessVoiced`, `deessOut`, `deessMix`, `deessListen` (solo monitor) |
| Glue | `glueOs` (rivelatore e guadagno su sotto-campioni 2x/4x), rapporto fino a 20:1 |
| Multibanda | rivelatore RMS (niente distorsione sui bassi: THD -85 dB su un 50 Hz con 3 dB di riduzione), bassi più lenti di partenza (50 / 300 ms), `lowRange` / `midRange` / `highRange`, `compKnee`, espansione `lowExpand` / `midExpand` / `highExpand` |
| Saturazione | 5 stili (`satType` 3 console, 4 pentodo), sovracampionata 4x; `satPunish`, `satLowCut` + `satThump`, `satTone`, `satHighCut` + `satSteep`, `satOut`, `satAuto`, `satFocus` + `satFocusFreq` |
| Transienti | `transPump`, `transSpeed`, `transClip` (4x), `transMix`; grafico degli ultimi 2,5 s |
| EQ passivo (nuovo) | `peqOn`, bande di esaltazione e taglio separate (`peqLf*`, `peqLc*`, `peqMc*`, `peqMb*`, `peqHb*`, `peqHc*`), `peqOut`; curve a fase minima con progetto "accoppiato" (nessuno schiacciamento vicino a Nyquist) |
| Color (nuovo) | compressore da mastering vari-mu/VCA: `colorOn`, `colorThreshold`, `colorRatio`, `colorAttack`, `colorRelease`, `colorAuto`, `colorHpf`, `colorDrive` (4x), `colorMix`, `colorMakeup`, `colorMs` |

Ordine: `chainOrder` resta il codice dei 9 moduli storici (i progetti vecchi suonano uguali); EQ passivo e Color hanno
la loro posizione in `peqPos` (partenza 2, dopo l'EQ) e `colorPos` (partenza 5, dopo il compressore): `decodeChain` /
`encodeChain` in `Params.h`. Misure per l'interfaccia (`dyn`): `metersToDyn` in `Chain.h` (403 valori).

### Modalità automatica

0. **Genere**: profilo scelto a mano (Rap / Hip hop, Elettronica, Ambient sperimentale, Classica, Neutro)
   oppure **Riconosci**, che lo stima dal brano (vedi sotto).
1. **Analisi**: loudness, true peak, dinamica (PLR), stereo, bilanciamento tonale per ottava.
2. **EQ**: confronta il bilanciamento con quello del genere (o del brano di riferimento);
   corregge a metà solo gli scarti oltre la soglia del profilo, entro il suo massimo.
3. **Compressione**: soglia di ogni banda a un percentile dei suoi picchi, rapporto scelto dalla dinamica
   (da 1,15:1 per brani già compressi a 2:1 per brani molto dinamici) e scalato dal genere.
4. **Stereo**: bassi mono sotto la frequenza del genere; ampiezza verso quella del riferimento, o correzioni prudenti.
5. **Loudness**: il guadagno davanti al limiter viene corretto finché il brano arriva all'obiettivo
   (quello del genere, oppure uno scelto a mano; tetto -1 dBTP).
6. **Machine learning**: l'ottimizzatore CMA-ES regola tutti i moduli insieme verso il master atteso, appreso dai
   master veri (`precision learn`, elenco `build/ml/training.tsv`; l'ultima colonna facoltativa forza il genere).
7. **Protezione della voce** (1.4): la voce non deve mai scendere quando entra il beat (Katz, cap. 9; Olhsson:
   entro circa 0,5 dB). La voce isolata con HTDemucs (in parallelo agli altri stadi) dice dove la voce è sola e dove
   c'è il beat; se il calo supera 0,7 dB si alleggerisce il Glue e poi si cerca per bisezione la spinta più alta
   nel limiter che tiene ferma la voce. Su un brano rap di prova: 0,4-0,6 dB contro 1,8 dB del master fatto a mano.

Velocità (1.4): i render di misura dividono il brano in spezzoni paralleli (3 s di rincorsa ciascuno); il render
finale resta intero. Master automatico completo di un brano di 3 minuti: circa 75 s (prima circa 4 minuti).

| Genere | Obiettivo | EQ (soglia / max) | Compressione | Bassi mono | Rilascio limiter |
|---|---|---|---|---|---|
| Neutro | −14 LUFS | 1,5 / ±3 dB | rapporto ×1,0 | 120 Hz | 80 ms |
| Rap / Hip hop | −9 LUFS | 1,5 / ±3 dB, bilanciamento da master rap di riferimento | ×1,15, attacchi rapidi | 150 Hz | 60 ms |
| Elettronica | −8 LUFS | 1,5 / ±3 dB, più sub-bassi | ×1,1 | 140 Hz | 50 ms |
| Ambient sperimentale | −16 LUFS | 2 / ±2 dB | ×0,7, tempi lenti | 80 Hz | 200 ms |
| Classica | −18 LUFS | 2,5 / ±1,5 dB | spenta | spento | 300 ms |

I profili (`kProfiles` in `engine/src/Analysis.cpp`) sono valori di partenza **miei e provvisori**, da tarare
all'ascolto su master veri. Con `--reference` il bilanciamento viene dal brano di riferimento.

**Riconosci** (`guessStyle`) usa **YAMNet** (Google, Apache 2.0), una rete neurale addestrata su AudioSet
che riconosce 521 classi di suoni: parlato, canto, rap, strumenti e generi (Hip hop, Electronic, Techno, House,
Ambient, New age, Classical, Orchestra…). L'inferenza è scritta da zero in C++ (`engine/src/Classifier.cpp`,
nessuna libreria esterna, tutti i core): un brano di 5 minuti si analizza in un paio di secondi.

- Il brano passa a 16 kHz mono (sinc con finestra di Kaiser), log-mel a 64 bande come YAMNet, finestre da 0,96 s.
- Per ogni genere si prende la classe più presente fra le sue; vince il genere più alto se supera il 6 %
  (le probabilità di genere di YAMNet sono indipendenti e di solito basse: "Music" domina).
- Rap su base elettronica: se si sente rappare (classe Rapping ≥ 10 %), vince il Rap.
- Se nessun genere è chiaro, o il modello manca, si torna alla stima euristica: brani molto dinamici
  (LRA ≥ 10 LU o PLR ≥ 17 dB) → Classica o Ambient secondo i sub-bassi; modulazione "da voce" e sub-bassi → Rap;
  sub-bassi forti → Elettronica; altrimenti Neutro.

Verifica: l'inferenza C++ coincide con un'implementazione di riferimento in numpy scritta sui pesi originali
(silenzio → Silence 1,00; rumore → White noise; seno 440 Hz → Dial tone 0,99; un reel techno → Techno 0,18).
Le soglie dei generi sono mie e vanno tarate su brani veri (rap, elettronica, ambient, classica).

Il modello sta in `models/` (`yamnet.fcpm`, `yamnet-classes.txt`, `NOTICE.txt`); si rigenera da
`yamnet.h5` e `yamnet_class_map.csv` con `tools/convert-yamnet.py` (serve numpy e h5py, una volta sola).
Il programma lo cerca in `PRECISION_MODEL`, accanto all'eseguibile (app impacchettata) o in `../models`.
Appena si apre un brano, l'app mostra nell'Assistente generi, voce (parlato, canto, rap) e suoni principali.

**Separa la voce** (`precision separate MIX.wav VOCE.wav [--rest RESTO.wav]`, API `separateVocals` in
`engine/include/precision/Separate.h`) usa **HTDemucs v4** (Meta, MIT): il modello "vocals" di `htdemucs_ft`,
con l'inferenza riscritta in C++ (`engine/src/Separate.cpp`, prodotti fra matrici con Accelerate). Serve a misurare
quanto la catena sposta il livello della voce. Segmenti da 7,8 s sovrapposti del 25 % come `apply_model`; l'ingresso
a 48 kHz passa a 44,1 kHz e torna indietro. Verifica su un brano con stem veri (170 s): SDR della voce 8,7 dB
(8,9 dB sulle parti cantate), 25-40 s su Apple Silicon. Pesi in `models/demucs-vocals.fcpm` (84 MB, float16),
rigenerabili con `python3 -I tools/convert-demucs.py` dal file originale `04573f0d-f3cf25b2.th`
(lettura senza eseguire il pickle); il programma lo cerca in `PRECISION_DEMUCS_MODEL`, accanto all'eseguibile o in `../models`.

## Struttura

| Cartella | Contenuto |
|---|---|
| `engine/include/precision/` | `Report.h` (eventi JSON comuni ad app e plugin), `Classifier.h` (YAMNet), `Separate.h` (voce con HTDemucs), `Spectrum.h`, `Dsp.h` (biquad, Linkwitz-Riley, crossover), `TruePeak.h`, `Loudness.h`, `Processors.h`, `Chain.h`, `Params.h`, `Analysis.h`, `Audio.h`, `Json.h` |
| `engine/src/` | implementazioni; nessuna dipendenza esterna, C++17 portabile (macOS, Windows, Linux); `AudioFile.cpp` legge i formati compressi con ExtAudioFile su macOS, con miniaudio (MP3, FLAC) e un lettore AIFF proprio su Windows e Linux; `Platform.cpp` percorsi e cartelle per sistema; `Separate.cpp` usa Accelerate sul Mac ed Eigen (MPL2) altrove |
| `tools/precision.cpp` | riga di comando |
| `tools/precisiond.cpp` | servizio audio dell'app: ascolto in tempo reale, comandi ed eventi a righe JSON. Uscita a scelta (comandi `devices` e `setDevice`, menu Audio output dell'app, scelta salvata in settings.json): Core Audio sul Mac (AUHAL), miniaudio su Windows (WASAPI, DirectSound, MME) e Linux (PulseAudio/PipeWire, ALSA, JACK), più ASIO su Windows; se l'uscita scelta manca o viene scollegata torna alla predefinita |
| `app/` | app Electron (interfaccia FCP): `main.js`, `preload.js`, `ui/` |
| `plugin/core/` | `PluginCore`: nucleo comune ad AU e VST3 (audio, ascolto, assistente, stato, eventi) |
| `plugin/au/`, `plugin/vst3/` | i due formati, con `Info.plist`; `plugin/ui/WebEditor.mm` finestra (Mac), `WebEditorWin.cpp` finestra WebView2 (Windows; su Linux il VST3 mostra i controlli della DAW); `plugin/core/NetWin.cpp` / `NetCurl.cpp` HTTP; `plugin/plugin.mk` compilazione |
| `third_party/vst3sdk/` | SDK VST3 di Steinberg (MIT) |
| `installer/` | installer .pkg (plugin + app); `win/precision.nsh` parte del setup Windows; `linux/install.sh` e `linux-bundle.sh` archivio Linux; `readme-xplat.py` README e LEGGIMI per Windows e Linux |
| `third_party/eigen`, `miniaudio`, `webview2`, `asiosdk` | Eigen 3.4 (MPL2), miniaudio 0.11 (pubblico dominio / MIT-0), SDK WebView2 (BSD-3) per Windows e Linux; Steinberg ASIO SDK 2.3.4 (GPLv3, solo i file dell'host Windows: vedi `third_party/asiosdk/LEGGIMI.txt`) |
| `tests/engine_test.cpp` | prove del motore; `plugin_test.cpp` prove del plugin; `editor_test.mm` finestra del plugin |
| `models/` | modelli YAMNet e HTDemucs convertiti, nomi delle classi, avviso, licenze Apache 2.0 e MIT |
| `tools/convert-yamnet.py`, `tools/convert-demucs.py` | conversione dei pesi originali di YAMNet e HTDemucs |
| `third_party/demucs/` | licenza MIT di Demucs, pesi originali, sorgenti Python di riferimento (`reference/`) |

`Chain` non alloca memoria in `process()`: è pensata per il thread audio del plugin e dell'app.
`Params.h` contiene l'unica tabella dei parametri (id, nomi IT/EN, unità, limiti, valore predefinito):
la usano CLI, app e plugin.

## Compilare e provare

```bash
make          # build/precision, universale arm64 + x86_64, macOS 11+
make test     # 91 prove: loudness EBU (44,1/48/96 kHz, gate, LRA), true peak, filtri, crossover, limiter, stereo, automatico, generi, riconoscimento, WAV, parametri, spettro
make plugin-test   # 58 prove del plugin (nucleo + Audio Unit caricata dal bundle) e validatore VST3 ufficiale (47 prove)
make account-test  # email obbligatoria: 61 prove C++ (plugin) + 43 prove dell'app (app/account.js), senza il server vero
```

### Windows e Linux (dal Mac, con Zig 0.13)

```bash
ZIG=/percorso/zig tools/cross-build.sh all   # build/win-x64 e build/linux-x64: precisiond, precision, engine_test, FCP PRECISION.vst3
python3 -I installer/readme-xplat.py         # README e LEGGIMI per i due sistemi
cd app && node scripts/eb.js --win --x64    # setup Windows x64 (senza --x64 electron-builder usa il processore del Mac, arm64) (FCP-PRECISION-<versione>-win-setup.exe); senza node: vedi il commento in scripts/eb.js
cd app && node scripts/eb.js --linux --x64 && cd .. && zsh installer/linux-bundle.sh   # archivio tar.gz per Linux
```

Windows: x86_64, Windows 10 / 11, finestra del plugin con WebView2. Linux: x86_64, glibc 2.28 o successiva,
VST3 senza finestra propria (controlli della DAW). M4A/AAC/CAF/ALAC si leggono solo sul Mac.
Queste build non sono ancora state provate su un Windows o un Linux veri.

## App

```bash
make                                   # compila anche build/precisiond
cd app && ../../VIXER/FCP-VIXER-app/node_modules/electron/dist/Electron.app/Contents/MacOS/Electron .
```

Interfaccia in stile editor audio (grafite scura, con tema chiaro), colori FCP:

- **Display** con sei viste (tasti 1–6): **Spettrogramma** (prima, dopo o entrambi, con la forma d'onda sopra e
  la gamma dei colori regolabile), **Forma d'onda**, **Sonogramma** dal vivo, **Spettro** dal vivo (prima/dopo,
  picchi trattenuti, curva dell'EQ), **Loudness** nel tempo (breve e momentaneo, linea dell'obiettivo),
  **Stereo** (vettorscopio e correlazione nel tempo). Rotellina: zoom nel tempo; Maiusc + rotellina: scorri;
  clic: posizione; doppio clic: tutto il brano. Sotto il display, la lettura di tempo, frequenza e livello.
- **Catena dei moduli**: Assistente › Ingresso › Equalizzatore › Dinamica › Stereo › Limiter; ogni modulo
  si accende e spegne dal pallino e apre il suo pannello con manopole (trascina in verticale, Maiusc = fine,
  rotellina, doppio clic = valore predefinito).
- **Equalizzatore** con curva interattiva (trascina i punti, rotellina sul punto per la Q, doppio clic azzera),
  **Dinamica** con incroci trascinabili e riduzione per banda, **Stereo** con vettorscopio,
  **Limiter** con la storia della riduzione negli ultimi 10 s.
- **Assistente**: genere (o Riconosci), obiettivo (Dal genere, Streaming −14, Apple Music −16, Club/CD −9,
  Broadcast −23, personale), tetto true peak, brano di riferimento, note su cosa è stato fatto.
  L'automatico riempie gli stessi controlli dei moduli: si parte dall'automatico e si ritocca.
- **Spazio** play/pausa, **B** confronto Master/Originale (dissolvenza di 10 ms, stesso allineamento),
  **Volume pari** abbassa il master al loudness dell'originale per confrontare il suono e non il volume.
- A destra: livelli picco/RMS con tenuta, true peak, momentaneo, breve, integrato, correlazione,
  analisi prima/dopo, bilanciamento tonale, esportazione WAV 16/24/32 float con dither.
- Impostazioni e ultimi parametri salvati in `~/Library/Application Support/FCP PRECISION/settings.json`.

App impacchettata (universale arm64 + x86_64, icona del brand kit, firma ad-hoc) in
`app/dist/mac-universal/FCP PRECISION.app`:

```bash
make
cd app && ELECTRON_NO_ASAR=1 ELECTRON_RUN_AS_NODE=1 ../../VIXER/FCP-VIXER-app/node_modules/electron/dist/Electron.app/Contents/MacOS/Electron scripts/eb.js --mac dir --universal
```

L'icona `app/build/icon.png` viene da `VIXER/brand/precision/precision-icon.svg`: con Electron
`scripts/brand-png.js`, oppure senza Electron con `python3 -I app/scripts/icon-server.py` (dalla cartella
FCP PLUGINS) e la pagina http://127.0.0.1:8766, dove `await make()` disegna e salva la PNG.
`scripts/adhoc-sign.js` firma solo l'app universale finale (firmare le due metà prima dell'unione la blocca).

Prova automatica (dal Terminale; scrive `selftest.json` e due screenshot):

```bash
cd app && PRECISION_SELFTEST=/tmp/precision-prova PRECISION_SELFTEST_FILE=/percorso/brano.wav \
  ../../VIXER/FCP-VIXER-app/node_modules/electron/dist/Electron.app/Contents/MacOS/Electron .
```

`precisiond --null-output` gira senza dispositivo audio (orologio interno); senza uscita audio disponibile
il servizio passa da solo a questo modo e l'app lo segnala ("senza audio").

Prove dell'uscita audio sul Mac (fuori dalla sandbox, con l'audio vero): `tests/uscite_audio.js` (servizio: suona su ogni uscita, dispositivo assente → predefinita) e `tests/uscite_audio_app.js` (app: menu, salvataggio, ripristino all'avvio, IT/EN). ASIO e i driver di Windows/Linux non sono provati su macchine vere.

## Plugin AU e VST3

```bash
make plugins            # build/plugins/FCP PRECISION.component e FCP PRECISION.vst3 (universali, macOS 11+)
make install-plugins    # copia in ~/Library/Audio/Plug-Ins/Components e .../VST3
auval -v aufx Prcs Fcpl # prova ufficiale Apple dell'Audio Unit (dopo l'installazione)
make plugin-test        # prove del nucleo e dell'AU + validatore VST3 di Steinberg
make editor-test        # finestra del plugin in una WKWebView vera (dal Terminale, serve la sessione grafica)
make pkg                # installer build/FCP-PRECISION-1.5.0.pkg: AU + VST3 in /Library/Audio/Plug-Ins, app in Applicazioni
```

- **Stessa catena, stessa interfaccia** dell'app: la finestra del plugin è l'interfaccia HTML dell'app in una
  WKWebView (`plugin/ui/WebEditor.mm`), collegata al nucleo `plugin/core/PluginCore` invece che a precisiond,
  con lo stesso protocollo JSON. In modalità plugin spariscono trasporto ed esportazione (li fa la DAW).
- **Ascolta**: registra il brano mentre la DAW lo suona (solo i blocchi con segnale, al massimo 120 s);
  **Ferma** e l'assistente lavora su quella registrazione: spettrogramma, analisi prima/dopo, riconoscimento
  YAMNet, **Analizza e masterizza**. In alternativa **Apri un file** analizza un file del disco.
- Tutti i 37 parametri sono automatizzabili dalla DAW; i cambi dell'assistente e dell'interfaccia arrivano
  all'host (automazione, annulla). Stato salvato nel progetto: parametri e impostazioni dell'interfaccia.
- **MASTER / ORIGINALE** e **Volume pari** come nell'app; bypass dell'host con la stessa dissolvenza e la
  latenza compensata (l'originale esce allineato). Latenza dichiarata all'host: 5 ms + 12 campioni.
- **AU** (`plugin/au/`): Audio Unit v2 'aufx' scritta direttamente sull'API C di AudioToolbox, senza SDK.
  Codici: tipo `aufx`, sottotipo `Prcs`, produttore `Fcpl`.
- **VST3** (`plugin/vst3/`): SDK Steinberg 3.8.1 (licenza MIT) in `third_party/vst3sdk` (solo base,
  pluginterfaces e public.sdk, scaricati da GitHub). Un componente unico (processore + controller),
  parametri di frequenza su scala logaritmica, bypass dell'host.
- I bundle contengono interfaccia, modello YAMNet e licenze (`Contents/Resources`). Firma ad-hoc:
  le DAW li caricano; per distribuirli ad altri serve la firma con un certificato Apple e la notarizzazione.

## Email obbligatoria (dal 03/12/2026)

Per usare PRECISION, app e plugin, serve sempre un'email. Al primo avvio una finestra la chiede (testo in inglese,
con la riga "Your email is registered by Feliciano Chiriaco Plugins and added to the FCP mailing list for updates;
unsubscribe anytime with the link in every email."). Senza un'email valida: nell'app il servizio audio riceve solo
`hello` (niente catena, analisi, esportazione); nel plugin l'audio passa in bypass (originale allineato alla latenza),
ascolto/analisi/assistente sono rifiutati e la finestra mostra solo la richiesta dell'email.

- **File condiviso**: `~/Library/Application Support/FCP PRECISION/account.json` (`email`, `device`, `registered`):
  chi la inserisce nell'app non la reinserisce nel plugin e viceversa. `device` è un id casuale di 8 caratteri
  creato alla prima registrazione. Si cambia da Informazioni (logo PRECISION) › Email › Cambia.
- **Registrazione**: POST `text/plain;charset=utf-8` al server FCP (Apps Script) con
  `{"action":"register","product":"precision","email","device","version":"1.1.0 (app|AU|VST3)","os","lang"}`;
  nessun altro dato. App: a ogni avvio, in sottofondo (timeout 5 s; 8 s quando si inserisce l'email).
  Plugin: alla prima istanza per sessione della DAW, in un thread a parte (NSURLSession, mai dal thread audio).
- **Risposte**: `{"ok":true}` registrata; `{"ok":false,"error":"invalid_email"}` → "Invalid email address."
  e l'email non si salva (se succede all'avvio, l'email salvata viene tolta e la finestra ricompare).
  **Offline** o server irraggiungibile: l'email è accettata col controllo locale e la registrazione si ritenta al
  prossimo avvio.
- Codice: `app/account.js` (app, processo principale), `plugin/core/Account.{h,cpp}` + `AccountNet.mm` (plugin),
  `app/ui/email.js` (finestra comune). Prove: `make account-test` (`tests/account_test.cpp`, `tests/account_app_test.js`).
- Variabili per le prove: `FCP_REGISTER_URL` (indirizzo del server) e `FCP_PRECISION_DIR` (cartella di account.json).
  La prova automatica dell'app (`PRECISION_SELFTEST`) serve una cartella con un `account.json` valido, ad es.
  `FCP_PRECISION_DIR=/tmp/prova-account FCP_REGISTER_URL=http://127.0.0.1:9/`.

## Uso della riga di comando

```bash
build/precision analyze brano.wav                                       # anche .aiff .mp3 .m4a .flac
build/precision master brano.wav master.wav                           # automatico, -14 LUFS, -1 dBTP, 24 bit
build/precision master brano.wav master.wav --style rap                # profilo Rap: -9 LUFS
build/precision master brano.wav master.wav --style auto               # genere stimato dal brano
build/precision master brano.wav master.wav --target -9 --ceiling -0.3
build/precision master brano.wav master.wav --reference riferimento.wav
build/precision master brano.wav master.wav --mode manual --set gain=8 --set highShelfGain=1.5
build/precision master brano.wav master.wav --params preset.json --json resoconto.json
build/precision classify brano.wav --top 10                           # suoni riconosciuti da YAMNet
build/precision params                                                # tabella dei parametri in JSON
```

## Marchio

Brand kit in `VIXER/brand/precision/` (`python3 -I brand/precision/genera-brand.py` dalla cartella VIXER):
logo su scuro e su chiaro, monocromi, simbolo, icona macOS e `brand-board.html` (kit 1.5, stile dei plugin FCP
come BODY, DHRON e HUMAN). Simbolo: un mirino con dentro la forma d'onda; i picchi più alti si fermano sulle due
linee ambra del tetto (il limiter). Logotipo PRECISION a tratto arrotondato e riga "FELICIANO CHIRIACO PLUGINS";
sfumatura Ice → Amber. L'app usa il simbolo come `app/ui/logo.svg`; l'icona PNG si rifà con `genera-png.js`.

## Da fare

Provato qui: motore (91 prove), nucleo del plugin e AU caricata dal bundle (58), VST3 con il validatore
Steinberg (47/47), servizio dell'app impacchettata, interfaccia in modalità app e plugin (nel browser con
eventi registrati). La sandbox di sviluppo non ha audio, finestre WebKit, registro delle Audio Unit né
decodificatori di sistema, quindi restano da provare sul Mac:

- `make editor-test` (finestra del plugin vera), `make install-plugins` e `auval -v aufx Prcs Fcpl`,
  poi il plugin in una DAW (Logic / Reaper / Ableton) e l'app con l'audio.
- Apertura di M4A e FLAC (AIFF e MP3 provati; MP3 non si apre nella sandbox di sviluppo, nel Terminale sì).
- `make pkg` (pkgbuild non gira nella sandbox).
- Email obbligatoria: finestra dell'email nell'app e nel plugin, registrazione vera sul server (risposta `ok` e
  `invalid_email`), bypass del plugin senza email in una DAW, email inserita nell'app e vista dal plugin.
- Taratura all'ascolto dei profili dei generi e delle soglie del riconoscimento su brani veri.
- Per distribuire ad altri: firma Developer ID e notarizzazione (serve l'account sviluppatore Apple).
