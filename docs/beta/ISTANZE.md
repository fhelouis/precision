# PRECISION 1.6 beta · istanze 2 e 3 dei moduli facoltativi

Richiesta: «tutti i moduli duplicabili, anche triplicabili: quelli che posso aggiungere e togliere li posso replicare
(equalizzatori, de-esser, compressori, eccetera); quelli fissi no». Ogni modulo deve funzionare anche in tutti i
formati multicanale.

## Quali moduli

Si duplicano i 7 moduli facoltativi (quelli del menu «+ Module»), fino a **3 istanze** ciascuno:

| tipo | prefisso | istanza 1 | istanze nuove |
|---|---|---|---|
| De-esser | `deess` | `deessOn`, `deessFreq`, … | `deess2…`, `deess3…` |
| Transient | `trans` | `transOn`, … | `trans2…`, `trans3…` |
| Saturation | `sat` | `satOn`, … | `sat2…`, `sat3…` |
| Clipper | `clip` | `clipOn`, … | `clip2…`, `clip3…` |
| Glue | `glue` | `glueOn`, … | `glue2…`, `glue3…` |
| Passive EQ | `peq` | `peqOn`, `peqRLfFreq`, … | `peq2…`, `peq2RLfFreq`, `peq3…` |
| Colour comp | `color` | `colorOn`, … | `color2…`, `color3…` |

I moduli fissi (Input, M/S EQ, Equalizer, Dynamics, Stereo, Limiter) non si duplicano.

## Parametri (append-only)

Schema: **stesso id dell'istanza 1 con il numero d'istanza subito dopo il prefisso del modulo**
(`deessFreq` → `deess2Freq`, `peqRLfFreq` → `peq2RLfFreq`, `colorMs` → `color3Ms`). Limiti, unità e default sono
quelli dell'istanza 1 (provato in `engine_test`, «istanze: 113 + 113 parametri uguali all'istanza 1»). Le etichette:
«De-esser 2: frequenza» / «De-esser 2 freq». `xxxNOn` vale come per l'istanza 1: 0 fuori dalla catena (default),
1 attiva, 2 nella catena ma spenta.

- Prima: **232** parametri (indice 231 = `inMix`).
- Dopo: **472** = 232 + 14 posizioni + 2 × 113 parametri d'istanza (17 de-esser, 7 transienti, 14 saturazione,
  7 clipper, 10 glue, 47 Passive EQ, 11 Colour comp). `PluginCore::kMaxParams` = 512.
- Indici: 232–245 posizioni (`deess2Pos` … `color3Pos`), poi tutta l'istanza 2 (de-esser, transienti, saturazione,
  clipper, glue, Passive EQ, Colour), poi tutta l'istanza 3. Gli id AU/VST3 (= indice) dei parametri vecchi non cambiano.
- Tabella in `engine/src/Params.cpp` (righe `P(...)` esplicite: le leggono anche i test dell'interfaccia), campi in
  `engine/include/precision/Params.h`.
- Stati vecchi (1.0–1.5 e beta): le chiavi mancano, prendono il default (istanza fuori, posizione in fondo): audio e
  ordine identici (`tests/compat/run.sh`: 910/910, «audio identico»).

API del motore (`Params.h`): `modulePrefix`, `moduleKind`, `moduleInstance`, `extraModule`, `instanceOnField`,
`extraPosField`, `moduleInChain`, `applyInstance` (copia i parametri dell'istanza N nei campi dell'istanza 1 di una
copia di `Params`: così i processori della 1.5 servono le istanze senza cambiare), `removeExtraInstances`.

## Ordine della catena

`enum Module`: gli 11 moduli 1.5 (`ModMs` … `ModColor`), poi `ModDeess2, ModTrans2, ModSat2, ModClip2, ModGlue2,
ModPeq2, ModColor2, ModDeess3, …, ModColor3` (`ModCount` = 25).

- **Decodifica** (`decodeChain`): gli 11 moduli come nella 1.5 (`chainOrder` = codice di Lehmer dei 9 storici, poi
  il Passive EQ in `peqPos`, il Colour in `colorPos`); poi per k = 0..13 l'istanza `ModDeess2 + k` inserita alla
  posizione `extraPos(k)` = `deess2Pos`, `trans2Pos`, …, `color3Pos`, limitata a 0..11+k. Default di `extraPos(k)` =
  11+k, cioè in fondo (prima del guadagno e del limiter): uno stato vecchio decodifica gli 11 moduli identici.
- **Codifica** (`encodeChain(order, Params&)`): al contrario, dall'ultima istanza alla prima: la posizione è l'indice
  nell'elenco che resta, poi si toglie; i rimasti 11 vanno nello schema 1.5.
- Le posizioni sono interi piccoli: si automatizzano e si salvano senza perdite (come `peqPos` / `colorPos`).
- La versione a 11 moduli (`decodeOrder(code, peqPos, colorPos, order)` e `encodeChain(order, code, peqPos, colorPos)`)
  resta per chi lavora solo sui moduli 1.5 (l'assistente).
- **Interfaccia**: stesso algoritmo in `app/ui/instances.js` (`instDecode` / `instEncode`, agganciati a
  `decodeOrder` / `encodeOrder` di `modules.js`). `tests/istanze.js` confronta il JS con vettori calcolati dal motore.

## Audio

- `Chain` (stereo; il multicanale usa una `Chain` per coppia) ha i processori delle istanze 2 e 3 (`deessX_[2]`, …).
  In `setParams` un'istanza fuori dalla catena non viene aggiornata; l'elenco `run_` contiene gli 11 moduli 1.5
  (come prima) più solo le istanze nella catena: **le istanze fuori non costano CPU** né latenza. Quando un'istanza
  entra nella catena riparte da zero (`reset`).
- **Latenza**: le istanze 1 di clipper, saturazione, transienti e Colour sono sempre in latenza (anche spente, come
  nella 1.5). Le istanze 2 e 3 di questi quattro aggiungono la loro latenza (16 campioni ciascuna) **solo quando sono
  nella catena** (On = 1 o 2): `Chain::latency()` = latenza 1.5 + istanze. Spegnere/accendere (1 ↔ 2) non la cambia;
  aggiungere/togliere sì. `maxLatency()` = con tutte le istanze (misura dei buffer). Nel plugin, `timerLoop` vede il
  cambio e avvisa la DAW (`setLatencyCallback`: VST3 `restartComponent(kLatencyChanged)`, AU
  `kAudioUnitProperty_Latency`). De-esser, Glue e Passive EQ non hanno latenza.
- **Meter**: il vettore `dyn` (app e plugin) ha in coda 14 × 6 valori (`Meters::inst`, indice `kDynInst` +
  k × 6): riduzione o guadagno, sibilanti 0..1, over L/R del clipper, picchi in/out del clipper.
- **Multicanale**: le istanze stanno dentro ogni `Chain`, quindi valgono per ogni coppia simmetrica, per il centro in
  mono, per l'LFE con `mcLfe = 1`, in mono, quad, 5.1, 7.1, 7.1.4; il Dual mono del Passive EQ 2/3 lavora su ogni
  coppia. L'LFE senza catena (`mcLfe = 0`) ha un ritardo che segue la latenza (anche se cambia durante l'ascolto).
  Prove in `tests/multi_test.cpp` («Istanze 2 e 3 dei moduli facoltativi»).
- **Mastering automatico**: lavora solo sulle istanze 1. Le istanze 2 e 3 (e le loro posizioni) restano come le ha
  messe l'utente (provato in `engine_test`); nelle misure «un modulo alla volta» (`allOff`) sono tolte.

## Controller (Push, Logic…)

Pagine nuove **solo in coda** a `kRemotePages`: per ogni istanza le stesse pagine dell'istanza 1, con il nome
«De-esser #2», «De-esser #2 (2)», «Passive EQ #3 R Low»… (38 pagine). Restano fuori dalle pagine solo `chainOrder`
e le posizioni (`…Pos`), come prima. Nota: il selettore di pagina VST3 è una lista: con più pagine cambia il suo
valore normalizzato (il numero di pagina nello stato del plugin resta giusto).

## Interfaccia (minimo per provare)

File nuovo `app/ui/instances.js` (caricato dopo `modules.js` in `index.html`, aggiunto a `plugin/plugin.mk` e
`tools/cross-build.sh`). Agganci in `modules.js` (cercare «aggancio istanze.js», ognuno con `typeof … === 'function'`,
quindi senza il file tutto funziona come prima): `instDecode`, `instEncode`, `instSig` (firma della catena),
`instCanAdd` e `instPlace` (menu «+ Module»), `instRefresh` (sottotitoli), `instDynMeters` (riduzione sulle schede),
`instBaseId` (aiuto delle manopole).

- «+ Module» offre «De-esser 2» solo se c'è il De-esser, «De-esser 3» solo se c'è il 2. La nuova istanza va subito
  dopo l'ultima istanza dello stesso modulo. Togli (×), accendi/spegni e trascina come gli altri moduli.
- Nomi: «De-esser 2», «Passive EQ 3»… (in inglese anche in italiano, come l'istanza 1).
- Pannello: **lo stesso pannello hardware dell'istanza 1** (dal 08/12/2026; il pannello generico a manopole semplici
  e' nella storia di git, b083331). Targhetta «De-esser 2», «Passive EQ 3» (nome in inglese, come l'istanza 1).

### Come funziona (app/ui/modules.js + instances.js)

1. `buildInstance(id, pm)` imposta per la durata del costruttore `PID = instPid(n)` (es. `deessSens` -> `deess2Sens`,
   `peqRLfFreq` -> `peq2RLfFreq`) e `DYNIX = instDynIndex(id)`, poi chiama lo stesso costruttore dell'istanza 1
   (`buildDeess`, `buildPeq`, …). I costruttori catturano `PID` / `DYNIX` all'inizio, quindi anche i gestori e i
   disegni che girano dopo usano gli id e i meter dell'istanza. Nessun `eval`: la Content-Security-Policy resta com'e'.
2. I disegni (`drawClipCurve`, `drawDeessGraph`, `drawEnv`, `drawPeqCurve`, `PEQ.specs`) leggono i parametri da
   `paramView(PID)`, che traduce gli id dell'istanza 1 in quelli dell'istanza.
3. Meter: l'istanza N legge `dyn[DYN_INST + k*6 + slot]` (k = posizione in ORDER; slot 0 riduzione/guadagno,
   1 rilevamento del de-esser, 2/3 over L/R del clipper, 4/5 picchi in/out del clipper) invece degli indici
   dell'istanza 1 (de-esser 9/15, glue 10, clipper 11/12/13/16/17, Colour 14, transienti 18). La storia a 128 colonne
   dei transienti esiste solo per l'istanza 1: le istanze 2/3 disegnano la curva del guadagno dal loro slot.
4. Stato dei pannelli per istanza (curva dello spettro, lato L/R del Passive EQ, manopole e disegni sotto la chiave
   `data-pmod`). Gli id nel DOM restano unici.
5. Ogni controllo porta `data-param` con il parametro (o i due parametri delle manopole doppie) che muove: le prove lo
   usano per confrontare istanza 1 e istanza N e per muovere ogni controllo.
6. Le regole CSS dei moduli facoltativi usano `[data-pmod^=deess]` (valgono anche per `deess2` / `deess3`).

## Prove

- `./build/engine_test istanze` (anche dentro `./build/engine_test`): tabella, default, 5000 permutazioni a caso
  andata e ritorno, stati vecchi, istanze fuori = audio identico bit per bit, ogni istanza 2/3 = istanza 1 nello stesso
  posto, istanze indipendenti, due de-esser in serie = due passaggi, latenza, meter, assistente.
- `./build/multi_test`: istanze su 5.1, 7.1.4 (coppie, centro, LFE con e senza catena, Dual mono del Passive EQ 2),
  mono, quad, 7.1, latenza che cambia a catena avviata.
- `./build/plugin_test`: limite dei parametri, pagine, stato salvato/riaperto, avviso di latenza, 5.1.
- `tests/istanze.js` (Electron): menu, schede, ordine, vettori dell'ordine del motore, togli/sposta; per peq2, peq3,
  deess2, trans2, sat2, clip2, glue2, color2: pannello hardware con targhetta «X n», stessi controlli dell'istanza 1,
  ogni controllo mosso come farebbe l'utente (manopole, manopole doppie con la rotellina, tasti, levette, anche il lato
  R del Passive EQ) manda solo parametri dell'istanza, i meter leggono solo gli slot dell'istanza, nessun errore in
  console, 1100x700 e 1600x1000 in inglese e in italiano.

## Rischi

- **Numero di parametri**: 472 parametri automatizzabili. AU e VST3 non hanno limiti pratici, ma la lista di
  automazione delle DAW si allunga (le istanze sono raggruppate per nome: «De-esser 2 …»). Ableton mostra sui
  controller al massimo 128 parametri configurati: per questo ci sono le pagine dei controller (selettore + 8 manopole).
- **Latenza variabile**: aggiungere o togliere un'istanza di clipper/saturazione/transienti/Colour cambia la latenza
  del plugin di 16 campioni: la DAW viene avvisata, ma alcune DAW la riallineano solo a trasporto fermo (in
  riproduzione può sentirsi un piccolo salto). Accendere/spegnere un'istanza già nella catena non la cambia.
- **Memoria**: una `Chain` passa da circa 20 KB a circa 83 KB (14 processori in più); il multicanale 7.1.4 ne ha 7.
- **Parametri senza controllo**: `deessNThr`, `deessNBandLo`, `deessNBandHi` non hanno un controllo nel pannello,
  come nell'istanza 1.
