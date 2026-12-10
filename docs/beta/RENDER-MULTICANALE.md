# PRECISION 1.6 beta - render multicanale: audit e correzioni

Agente 6R, branch `feat/precision-beta-render`. Tutto cio' che produce audio finale deve rispettare gli stessi formati
del multicanale della beta: mono, stereo, quad, 5.1, 7.1, 7.1.4 nell'ordine dei canali di VIXER (`Multi.h`), con i
rifiuti chiari di anelli hexa/octo, Ambisonics e numeri di canali non supportati.

Ogni cella e' stata verificata con file prodotti e riletti (non a lettura di codice): file di prova con un tono diverso
per canale (riconoscimento del canale con Goertzel), maschera e intestazione lette dal file, misure per canale dal
`--json`, `afinfo` di macOS come lettore esterno, prove automatiche in `tests/`.

## Percorsi di render

| Percorso | Cosa scrive | Funzione comune |
| --- | --- | --- |
| (a) `precision master` (CLI) | file WAV | `renderMulti` + `writeMasterFile` (Multi.h) |
| (b) export dell'app (`precisiond`, comando `export`) | file WAV | `renderMulti` + `writeMasterFile` (Multi.h) |
| (c) plugin AU/VST3 nel render della DAW | canali restituiti alla DAW | `PluginCore::processMulti` -> `MultiChain` |
| (d) anteprima dell'app, ascolto dell'assistente nel plugin | nessun file (misure, grafici) | `renderMulti` / coppia frontale |

Tutti passano per `MultiChain` (una `Chain` per coppia, centro, LFE) o per la `Chain` stereo della 1.5: nessuna
scorciatoia salta moduli, quindi le istanze 2 e 3 dei moduli facoltativi (branch `feat/precision-beta-dup`) entrano da
sole in ogni render. Nessun parametro aggiunto.

Altri comandi che scrivono audio: `precision separate` e `precision degrade` sono strumenti stereo (separazione della
voce, banco di prova del machine learning), non producono master; con piu' di 2 canali si fermano con il messaggio di
`readAudio` ("only mono or stereo files are accepted here"). Non toccati.

## Tabella dell'audit (prima -> dopo)

Legenda: OK = verificato con file prodotto e riletto; CORRETTO = difetto trovato e corretto, poi verificato.

| Formato | (a) CLI `master` | (b) export dell'app | (c) AU | (c) VST3 |
| --- | --- | --- | --- | --- |
| mono | OK: 1 canale PCM (float a 32 bit), resta mono, identico alla 1.6 di prima | OK | OK `{1,1}`, tag Mono | OK `kMono` |
| stereo | OK: byte identici a prima (16/24/32, auto e manuale) | OK: file ed evento `exported` identici a prima (anche 44,1/96 kHz e noise shaping) | OK | OK |
| quad | CORRETTO: era maschera 0 nell'ordine ad anello; un file 0x33 usciva con i canali 3 e 4 scambiati nel file. Ora 0x33 (FL FR BL BR), afinfo: "4.0 (L R Rls Rrs)" | CORRETTO (stessa funzione) | OK (Quadraphonic, bitmap 0x33) | OK `k40Music` |
| 5.1 | OK: 0x3F, afinfo "5.1 (L R C LFE Rls Rrs)" | OK | CORRETTO: `WAVE_5_1_B` (surround etichettati Rls/Rrs) era rifiutato; OK MPEG_5_1_A/C/D, bitmap 0x3F e 0x60F | OK `k51` |
| 7.1 | OK: 0x63F (BL BR = Lrs Rrs, SL SR = Ls Rs), afinfo "7.1 (L R C LFE Rls Rrs Ls Rs)" | OK | CORRETTO: bitmap 0x63F era rifiutata; OK MPEG_7_1_C, WAVE_7_1, Logic_7_1_B | OK `k71Music` |
| 7.1.4 | OK: 0x2D63F, afinfo "11.1 (... Vhl Vhr Tbl Tbr)" | OK | CORRETTO: bitmap 0x2D63F era rifiutata; OK Atmos_7_1_4, Logic_Atmos_7_1_4_B | OK `k71_4` |
| hexa/octo | OK: rifiuto "This file is a hexa ring: ..." | OK: rifiuto al `load` | OK: Hexagonal, Octagonal rifiutati (FormatNotSupported) | OK: rifiutati |
| Ambisonics | OK: rifiuto "This file is Ambisonics (B-format) ..." | OK: rifiuto al `load` | OK: B-format, HOA ACN 4 e 9 canali rifiutati | CORRETTO: rifiutato senza proporre un quad al posto del B-format |
| 3, 5 canali, maschere ignote | OK: "Unsupported channel count (5) ..." / "unsupported speaker layout (WAV channel mask 0x73F, 6 channels)" | OK | OK (`SupportedNumChannels` 1 2 4 6 8 12; 6.0, 7.1 con Lc/Rc rifiutati) | CORRETTO: vedi trattativa sotto |

Difetti trasversali trovati e corretti:

| Difetto (prima) | Dove | Dopo |
| --- | --- | --- |
| Nessun controllo del formato del file d'uscita: `out.aiff` riceveva byte WAV | CLI, export | Solo `.wav`/`.wave`; altrimenti "PRECISION writes WAV files only ... name the output .wav" (la CLI lo dice prima dell'automatico) |
| La CLI non aveva conversione di frequenza ne' noise shaping (l'export dell'app si') | CLI | `--rate HZ` e `--noise-shaping`, stesso codice dell'export |
| Logica di render/conversione/scrittura duplicata fra CLI e demone (conversione a coppie copiata nel demone) | CLI, export | Una funzione nel motore: `writeMasterFile` + `resampleMulti` (Multi.h) |
| Formato dei bus cambiato dopo `setupProcessing`: il nucleo restava preparato in stereo e `processMulti` copiava l'ingresso nell'uscita (audio non elaborato, senza errori) | VST3 (e qualsiasi host che cambia i bus dopo la preparazione) | `PluginCore::setChannelFormat` si prepara di nuovo se era gia' preparato |
| Arrangiamento VST3 non nostro (es. 7.1 Cine con Lc/Rc, 6.0, ingresso diverso dall'uscita): `kResultFalse` senza proposta, bus lasciati in stereo | VST3 | Trattativa dello standard VST3: `kResultFalse` e bus portati al formato nostro con gli stessi canali (8 -> 7.1 Music, 12 -> 7.1.4, 6 -> 5.1, 4 -> quad, 1 -> mono, altri -> stereo); l'host lo rilegge con `getBusArrangement`. Ambisonics esclusi. Nomi dei bus "Ingresso"/"Uscita" (non piu' "stereo") |

## Verifiche per ogni file scritto (CLI ed export)

| Controllo | Esito |
| --- | --- |
| Numero di canali = ingresso, nessun canale perso o duplicato | OK in tutti i formati (Goertzel sul tono di ogni canale; `multi_test`: rilettura uguale canale per canale al buffer del motore, a 32 bit identica al bit) |
| Maschera WAVE_FORMAT_EXTENSIBLE | quad 0x33, 5.1 0x3F, 7.1 0x63F, 7.1.4 0x2D63F; mono e stereo in PCM/float semplice (come la 1.5) |
| Ordine dei canali | ordine della maschera nel file, ordine di VIXER in memoria; letto correttamente anche da Core Audio (`afinfo`) |
| Tetto true peak collegato | ogni canale <= tetto: CLI con +18 dB in ingresso, 7.1.4: -1,00 dBTP a 48, 44,1 e 96 kHz; `multi_test` per tutti i formati |
| Loudness del bersaglio sulla coppia L/R | auto, bersaglio -14: L/R -13,94 (prova a toni), -14,02 (`mc51.wav`), -14,01 (`mc714.wav`) |
| LFE secondo `mcLfe` | gia' coperto da `multi_test` (solo trim e limiter, o catena completa con `mcLfe = 1`) |
| Dither TPDF per canale | 16 bit: 0,51-0,52 LSB rms per canale, correlazione fra canali <= 0,008 (5.1, 7.1, 7.1.4) |
| Conversione di frequenza | ogni canale identico alla conversione sinc del suo canale; stereo identico all'export della 1.5 |
| Mono resta mono | 1 canale in uscita (CLI, export, AU `{1,1}`, VST3 `kMono`) |

Scelte documentate (non difetti):
- Uscita solo WAV. AIFF/CAF/FLAC non sono offerti ne' dall'app (dialogo `.wav`) ne' dalla CLI: un nome diverso viene
  rifiutato con un messaggio chiaro. Oltre 4 GB: errore "file too large for WAV" (niente RF64/W64).
- 5.1 scritto sempre 0x3F (BL/BR); un ingresso 0x60F (surround laterali) esce 0x3F con gli stessi canali nelle stesse
  posizioni: entrambe sono maschere 5.1 standard.
- Un quad di VIXER senza maschera (ordine ad anello) esce con 0x33: stessi altoparlanti, ma nel file i canali 3 e 4
  seguono l'ordine della maschera (BL = RL, BR = RR). PRECISION rilegge entrambi nell'anello di VIXER.
- Il tetto true peak e' tenuto prima della conversione di frequenza (come la 1.5 stereo): misurato -1,00 dBTP dopo la
  conversione, stereo -0,9993.

## Plugin: render della DAW = render del motore

Prove fuori dal DAW, attraverso le interfacce del plugin compilato in `build/plugins/` (non installato), blocchi di
dimensione irregolare (1, 3, 37, 64, 100, 129, 255, 256, 480, 512 campioni), confronto campione per campione con
`renderMulti` dopo la latenza dichiarata:

| Interfaccia | Formati / layout | Differenza massima |
| --- | --- | --- |
| Nucleo (`PluginCore::processMulti`), parametri non predefiniti, formato scelto dopo `prepare` | mono, stereo, quad, 5.1, 7.1, 7.1.4 | 0 |
| AU (tag e bitmap dell'host, ordine dell'host diverso dal nostro) | Mono, Stereo, Quadraphonic, bitmap 0x33, MPEG_5_1_A/C/D, WAVE_5_1_B, bitmap 0x3F/0x60F, MPEG_7_1_C, WAVE_7_1, Logic_7_1_B, bitmap 0x63F, Atmos_7_1_4, Logic_Atmos_7_1_4_B, bitmap 0x2D63F | 0 |
| VST3 (bundle caricato come una DAW) | kMono, kStereo, k40Music, k51, k71Music, k71_4; 5.1 e 7.1.4 con i bus cambiati dopo `setupProcessing` | 0 |

## Prove

- `tests/multi_test.cpp`: nuova sezione "Render su file" (ogni formato x 16/24/32 bit, maschere, rilettura canale per
  canale, dither per canale, stereo byte per byte come la 1.5, conversione a 44,1 kHz, rifiuti hexa/octo/FOA/HOA3,
  canali sbagliati, `.aiff`, 20 bit); quad 0x33.
- `tests/plugin_test.cpp`: `testAURender` (17 layout accettati, 6 rifiutati) e `testCoreRender`.
- `tests/vst3_test.cpp` (nuovo, `make build/vst3_test`, anche in `make plugin-test`): VST3 dal bundle, bus, ordine,
  render, trattativa e rifiuti.

## Da provare nei DAW veri (non eseguibile qui)

Le prove sopra caricano il plugin come farebbe un host, ma non sono un host vero. Restano da fare a mano, con i plugin
installati (`make install-plugins`):

1. **REAPER (VST3 e AU)**: traccia a 6, 8 e 12 canali (e 1 e 4). Aprire il pin connector del plugin e controllare che
   ingressi e uscite siano 6/8/12 e non 2. Annotare quale arrangiamento propone REAPER per 8 e 12 canali (se e' 7.1
   Cine o un arrangiamento generico, il plugin propone 7.1 Music / 7.1.4: controllare che REAPER lo accetti e che tutti
   gli 8/12 canali passino). Render (File > Render, sorgente traccia, canali = quelli della traccia, WAV 32 bit float)
   e test di nullita' contro `precision master IN.wav OUT.wav --mode manual --bits 32` con il plugin appena inserito
   (parametri predefiniti): invertire la fase di uno dei due e sommare, residuo atteso sotto -140 dBFS.
2. **Logic Pro (AU)**: progetto surround 5.1, 7.1 e Dolby Atmos 7.1.4; inserire il plugin su una traccia surround e
   controllare che il menu offra 5.1->5.1, 7.1->7.1, 7.1.4->7.1.4 (e mono/quad). Bounce in WAV interleaved, poi lo
   stesso test di nullita'. Controllare con il pannello surround che un tono su Ls esca su Ls (non su Lrs) e che l'LFE
   resti l'LFE.
3. **Ableton Live**: tracce mono e stereo (Live non ha tracce surround per i plugin): render identico alla 1.6 di prima.
4. **auval**: non eseguito. `auval` valida solo i componenti registrati nel sistema e non accetta un percorso di
   bundle; sul Mac sono installate le copie in `~/Library` e `/Library`, che non sono questa build. Dopo
   `make install-plugins`: `auval -v aufx Prcs Fcpl`.
5. **Windows e Linux**: il VST3 non e' stato compilato ne' provato qui (solo macOS). La logica dei bus e' la stessa
   (`PrecisionVST3.cpp`, `PluginCore.cpp`) ma va provata con un host su quei sistemi.
