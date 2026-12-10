# PRECISION 1.6 beta: fotografia tecnica, contratti e piano

Stato: **beta locale**, mai pubblicata. Branch `feat/precision-beta`, worktree `_wt/precision-beta`.
La 1.5.0 pubblicata resta intatta:
- tag git locale `precision-1.5.0`;
- copia in `_BACKUP/PRECISION-1.5.0/` con i pacchetti `.pkg`, i plugin installati e i sorgenti con i modelli.

## 1. Fotografia della 1.5.0 (audit dell'8 dicembre 2026)

### Architettura
- **Motore C++17**, un solo motore per CLI, `precisiond` (servizio dell'app Electron) e plugin AU/VST3.
- **Parametri**: un `struct Params` piatto di double e una tabella `kTable` (Params.cpp) con 174 voci.
  Gli id AU/VST3 sono gli indici della tabella. Le pagine controller occupano 2000-2008.
- **Catena**:
  - elaborazione per campione in double, con `process(double& l, double& r)`;
  - 11 moduli spostabili, posizioni in `chainOrder`/`peqPos`/`colorPos`;
  - latenza fissa di 459 campioni a 48 kHz.
- **Interfaccia**: la stessa UI HTML/JS gira in Electron e nella WKWebView del plugin. Le misure passano dall'array `dyn` (403 valori).
- **Machine learning**:

  | Modello | Uso |
  |---|---|
  | YAMNet (14,9 MB) | genere |
  | HTDemucs vocals (84 MB) | solo misura della voce |
  | MasterModel (8 coppie) | obiettivo del master |
  | CMA-ES (circa 20 dimensioni, 256 valutazioni) | ottimizzazione dei moduli |

### Stato salvato
- **Plugin**: JSON `{"version":1,"hostBypass","remotePage","params":{id:valore},"ui":"..."}`, con chiavi per nome.
  - Al caricamento una chiave che manca prende il default della tabella.
  - Il valore viene limitato a min/max.
  - `version` viene scritto ma non viene mai letto.
- **App**: non esiste un file di progetto. La sessione sta in `userData/settings.json` (`version:2`).
  - I preset utente stanno in `presets.json`, condiviso tra app e plugin.

### Identità del plugin (non si cambia mai)
- AU `aufx`/`Prcs`/`Fcpl`.
- VST3 FUID `5C1E7A42-9B3D4F61-A8C2E0F4-17D6B395`.
- Bundle ID `it.felicianochiriaco.precision.au` e `.vst3`.
- Nome "FCP PRECISION".

### Canali
Solo stereo: AU {2,2}, VST3 kStereo, `PluginCore::process(inL,inR,…)`, `AudioBuffer{l,r}`, lettura WAV limitata a 2 canali.

### DAW disponibili su questo Mac
- Presenti: Logic Pro, REAPER, Ableton Live 12.
- **Pro Tools e Cubase non sono installati.**
- **PRECISION non ha mai avuto un AAX**, quindi non possono esistere vecchie sessioni Pro Tools con PRECISION.
- Cubase usa il VST3 con lo stesso stato di REAPER e Ableton.

### Bug del riferimento (diagnosi riprodotta, Fase 3)
**Causa principale**: l'opzione "anche il loudness" (`refLoud`).
- È salvata in modo globale nelle impostazioni dello standalone e torna attiva a ogni avvio.
- Quando c'è, il loudness del riferimento diventa l'obiettivo senza alcun limite (`Analysis.cpp:709`).
- Prova eseguita: con un riferimento a -40 LUFS il master esce a -33,5 LUFS, cioè 11,7 dB *sotto* l'originale.
- Nel plugin lo stesso valore è salvato per istanza e parte spento: per questo il problema si vede solo nello standalone.

**Cause secondarie**:
- un riferimento mono stringe l'immagine (width 0,85);
- un riferimento a frequenza di campionamento ≤ 13,3 kHz produce NaN nel bilanciamento.

## 2. Contratti condivisi (valgono per ogni agente)

### C1. Parametri
- Si aggiungono **solo in coda** alla tabella, con id < 1000, e `kMaxParams` sale a 512.
- Di quelli esistenti non si cambia nulla: id, min/max, unità, default, ordine.
- Ogni parametro nuovo, al suo default, deve dare **esattamente il suono della 1.5**.
- Quando il default giusto per un'istanza nuova è diverso dal comportamento vecchio, si usa la tabella `kLegacy` (vedi C2).
- I parametri nuovi sono definiti tutti qui, in un unico passaggio (Fase 1). Gli agenti li implementano ma **non toccano la tabella**.

**EQ passivo** (Fase 4C)
- `peqMode`: 0 Stereo (stesse impostazioni sui due canali, come nella 1.5), 1 Dual mono (L e R indipendenti).
- Medio-bassi: `peqLmFreq` (100-1000 Hz, 300), `peqLmBoost` (0-10 dB), `peqLmCut` (0-12 dB), `peqLmQ` (0,1-1, 0,5).
- Medio-alti: `peqHmFreq` (2000-10000 Hz, 4500), `peqHmBoost`, `peqHmCut`, `peqHmQ`.
- `peqR*`: copia completa di tutti i controlli delle bande per il canale destro, usata solo in Dual mono.
  - Con `peqRLink` = 1 (default) il destro segue il sinistro anche in Dual mono, finché non lo si "stacca".

**De-esser** (Fase 4A)
- `deessAlgo`: 0 = v2 della 1.5, 1 = v3 nuovo.
  - Default 1 per le istanze nuove, **legacy 0** per stati e progetti salvati prima.
- `deessLookahead` (0-5 ms, 2).
- `deessBandLo` (3000-8000 Hz, 4500).
- `deessBandHi` (6000-16000 Hz, 11000).

**Multicanale** (Fase 2)
- `mcTrim1`…`mcTrim12` (-12/+12 dB, 0): livello di ciascun canale.
- `mcLfe`: 0 = LFE solo trim e limiter (default), 1 = LFE in tutta la catena.
- `mcLink`: dinamiche collegate, 0 per coppia (default), 1 su tutti i canali.
  - Il limiter è sempre collegato su tutti i canali.

### C2. Versioni dello stato e migrazione
- Lo stato del plugin passa a `"version":2` e porta anche `"build":"1.6.0-beta.1"`.
- `loadState` legge la versione (se manca vale 1). Per ogni chiave **assente** con voce in `kLegacy` (id, valore, versione da cui esiste) usa il valore legacy invece del default.
- La stessa regola vale per:
  - `settings.json` dell'app, che passa a `version:3`;
  - i preset utente, che ricevono un campo `v`.

  La tabella legacy arriva alla UI nel messaggio `hello`.
- Prima di convertire `settings.json` l'app beta ne fa una copia (`settings.backup-1.5.json`). L'originale della 1.5 non viene mai sovrascritto, perché la beta usa una cartella sua (vedi C5).

### C3. Canali (Fase 2)
- `ChannelLayout` usa gli ordini di VIXER (`VIXER/FCP-VIXER-app/app/src-spatial.js`):

  | Formato | Ordine dei canali |
  |---|---|
  | mono | C |
  | stereo | L R |
  | quad | FL FR RR RL |
  | 5.1 | L R C LFE Ls Rs |
  | 7.1 | L R C LFE Ls Rs Lrs Rrs |
  | 7.1.4 | L R C LFE Ls Rs Lrs Rrs Ltf Rtf Ltr Rtr |

- I formati ad anello di VIXER (hexa, octo) e quelli Ambisonics vengono riconosciuti ma **non masterizzati** (vedi i punti aperti): una catena di mastering non può lavorare su B-format senza rovinarlo.
- **Stereo = percorso 1.5 identico**: una `Chain` stereo, nessuna differenza nemmeno di un campione.
- **Multicanale**:
  - una `Chain` stereo per ogni coppia simmetrica (L/R, Ls/Rs, Lrs/Rrs, Ltf/Rtf, Ltr/Rtr; nel quad FL/FR e RL/RR);
  - una `Chain` mono per C;
  - l'LFE ha solo trim e limiter;
  - un limiter true peak **collegato** su tutti i canali, così l'immagine spaziale resta ferma;
  - i moduli solo stereo (M/S, width, shuffle, bassi mono) lavorano dentro ogni coppia e sono spenti sul centro.
- **Loudness**: BS.1770-4 con peso 1,41 sui surround e l'LFE escluso.
- **Ordine dei canali**: non si inventa nulla. Non esistono regole di downmix nell'ecosistema, quindi PRECISION non fa downmix.

### C4. File e proprietà (chi tocca cosa)

| Area | File |
|---|---|
| Fondamenta (lead) | `Params.*`, `PluginCore.*` (stato), `app.js` (impostazioni), `presets.js`, test di regressione |
| Multicanale | `Audio.h`, `Wav.cpp`, `AudioFile.cpp`, nuovo `Multi.cpp`/`Multi.h`, `Loudness.*`, `PrecisionAU.cpp`, `PrecisionVST3.cpp`, `PluginCore.cpp` (process), `precisiond.cpp` (render/playback) |
| De-esser e voce | `Processors.*` (solo DeEsser), `Analysis.cpp` (solo de-ess e voce) |
| EQ passivo | `Processors.*` (solo PassiveEq), `modules.js` (pannello PEQ) |
| ML | `Analysis.cpp` (riferimento, genere), `Classifier.cpp`, `Features.*`, `Learn.*`, `Optimize.*`, `tools/validate-ml.py` |
| GUI | `style.css`, `widgets.js`, `modules.js` (dopo il PEQ), `index.html` |
| Visualizzazione | `Report.cpp` (picchi per canale), `Spectrum.*`, `views.js`, `app.js` (solo disegno) |

### C5. Beta separata
- L'app si chiama "FCP PRECISION Beta", con appId e cartella dati propri, e non sovrascrive l'app 1.5.
- I plugin devono tenere gli **stessi identificatori**: è l'unico modo perché le vecchie sessioni si riaprano. Per questo l'installazione della beta sostituisce i plugin 1.5 nella cartella utente.
  - Per tornare indietro c'è lo script `ripristina-1.5.0.sh`, che usa le copie in `_BACKUP`.
- Versione: AU 0x010600; stringa "1.6.0 beta 1".

## 3. Fasi

| Fase | Lavoro |
|---|---|
| 0 | Audit, backup, worktree (fatto) |
| 1 | Fondamenta: parametri nuovi, versioni dello stato, migrazione, test di regressione 1.5 → beta |
| 2 | Motore multicanale e I/O, poi AU/VST3 |
| 3 | Bug del riferimento: correzione alla radice e test |
| 4 | In parallelo: de-esser e voce, EQ passivo, ML |
| 5 | GUI hardware e forme d'onda per canale |
| 6-8 | Integrazione, QA, build locale |

## 4. Punti aperti (non si inventano)
Nelle specifiche dell'ecosistema mancano:
- le regole di downmix;
- il trattamento Ambisonics;
- il bass management;
- il collegamento delle dinamiche tra i gruppi di canali.

Nella beta valgono le scelte prudenti di C3, che vanno confermate dall'utente.
