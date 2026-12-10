# PRECISION Suite (1.6.0)

Ogni modulo di PRECISION diventa anche un plugin AU + VST3 separato (niente standalone), installato insieme a
PRECISION. Accanto ai moduli, il **PRECISION Meter** e sei visualizzatori. La madre (FCP PRECISION) non cambia:
stessi id AU (`aufx`/`Prcs`/`Fcpl`), stesso FUID VST3, stessi bundle id.

## Un solo codice, una variante di compilazione per edizione

- `plugin/core/Edition.h/.cpp`: la tabella delle edizioni (chiave, nome, bundle, subtype AU, FUID, tipo, modulo,
  parametro di accensione). Ogni bundle compila `Edition.cpp` con `-DPRECISION_EDITION=<chiave>` e il resto del
  codice e' lo stesso della madre.
- Motore: `Chain::setEditionModule` / `processEdition` / `editionLatency` fanno girare il solo modulo
  dell'edizione, con lo stesso codice della catena completa; `MultiChain` lo fa per ogni coppia, centro e LFE, con il
  limiter collegato solo per madre e Limiter.
- `make suite` compila tutte le edizioni in `build/plugins/suite/`; `make plugins` resta la madre.
- `build/suite-info` (da `tools/suite-info.cpp`) stampa tabella, chiavi, json e Info.plist dalla tabella:
  e' l'unica fonte delle identita' (Makefile, `tools/cross-build.sh`, `tests/ui-nel-plugin.sh`, le prove).

## Identita' (non cambiano mai)

Produttore «FCP Plugins» (AU manufacturer `Fcpl`), tipo AU `aufx`, versione 1.6.0.

| Chiave | Nome | Bundle | AU subtype | FUID VST3 | Bundle id AU / VST3 |
|---|---|---|---|---|---|
| (madre) | FCP PRECISION | FCP PRECISION | `Prcs` | `5C1E7A42-9B3D4F61-A8C2E0F4-17D6B395` | `it.felicianochiriaco.precision.au` / `it.felicianochiriaco.precision.vst3` |
| input | PRECISION Input | PRECISION Input | `PrIn` | `28A4F730-6D4141ED-B01DC2FE-17241DCA` | `it.felicianochiriaco.precision.input.au` / `it.felicianochiriaco.precision.input.vst3` |
| mseq | PRECISION M/S EQ | PRECISION MS EQ | `PrMS` | `1450B671-0B6E4220-887CACF2-31B5CA41` | `it.felicianochiriaco.precision.mseq.au` / `it.felicianochiriaco.precision.mseq.vst3` |
| eq | PRECISION Equalizer | PRECISION Equalizer | `PrEQ` | `EB854974-316E45EA-83AE569F-C5526BB4` | `it.felicianochiriaco.precision.eq.au` / `it.felicianochiriaco.precision.eq.vst3` |
| passiveeq | PRECISION Passive EQ | PRECISION Passive EQ | `PrPQ` | `12527E20-C5D74699-A0EF2587-31BA416E` | `it.felicianochiriaco.precision.passiveeq.au` / `it.felicianochiriaco.precision.passiveeq.vst3` |
| deesser | PRECISION De-esser | PRECISION De-esser | `PrDS` | `34616CF1-33724766-8DAC66B2-E8A2FED6` | `it.felicianochiriaco.precision.deesser.au` / `it.felicianochiriaco.precision.deesser.vst3` |
| dynamics | PRECISION Dynamics | PRECISION Dynamics | `PrDy` | `ABD9763F-4CE3426C-A778E627-FFF30F14` | `it.felicianochiriaco.precision.dynamics.au` / `it.felicianochiriaco.precision.dynamics.vst3` |
| colourcomp | PRECISION Colour Compressor | PRECISION Colour Compressor | `PrCC` | `5CC78C56-2ECF47D0-A287EF91-2F10CC7B` | `it.felicianochiriaco.precision.colourcomp.au` / `it.felicianochiriaco.precision.colourcomp.vst3` |
| transient | PRECISION Transient | PRECISION Transient | `PrTr` | `493D80A8-934B43F7-88B525ED-32C75665` | `it.felicianochiriaco.precision.transient.au` / `it.felicianochiriaco.precision.transient.vst3` |
| saturator | PRECISION Saturator | PRECISION Saturator | `PrSt` | `727ABEDA-FAE34340-AEEF4F77-70E76C78` | `it.felicianochiriaco.precision.saturator.au` / `it.felicianochiriaco.precision.saturator.vst3` |
| stereo | PRECISION Stereo | PRECISION Stereo | `PrSW` | `D49A8632-B7E84190-908C8AC9-F77751CF` | `it.felicianochiriaco.precision.stereo.au` / `it.felicianochiriaco.precision.stereo.vst3` |
| clipper | PRECISION Clipper | PRECISION Clipper | `PrCl` | `7B78B8E1-AAC543A2-95060220-DACEB3F2` | `it.felicianochiriaco.precision.clipper.au` / `it.felicianochiriaco.precision.clipper.vst3` |
| gluecomp | PRECISION Glue Compressor | PRECISION Glue Compressor | `PrGl` | `55C39CCA-A16D4288-A5DDC733-D18168D8` | `it.felicianochiriaco.precision.gluecomp.au` / `it.felicianochiriaco.precision.gluecomp.vst3` |
| limiter | PRECISION Limiter | PRECISION Limiter | `PrLm` | `CBFAF533-1FEE4FB3-847D8161-C6265DA9` | `it.felicianochiriaco.precision.limiter.au` / `it.felicianochiriaco.precision.limiter.vst3` |
| meter | PRECISION Meter | PRECISION Meter | `PrMt` | `D89323BC-F94A4843-A50D5BFA-B9213060` | `it.felicianochiriaco.precision.meter.au` / `it.felicianochiriaco.precision.meter.vst3` |
| spectrum | PRECISION Spectrum | PRECISION Spectrum | `PrSp` | `70C74F1B-30714B3A-9030F62C-12B79B62` | `it.felicianochiriaco.precision.spectrum.au` / `it.felicianochiriaco.precision.spectrum.vst3` |
| spectrogram | PRECISION Spectrogram | PRECISION Spectrogram | `PrSg` | `54463B3A-780445EC-8C624448-7AF9B1CF` | `it.felicianochiriaco.precision.spectrogram.au` / `it.felicianochiriaco.precision.spectrogram.vst3` |
| sonogram | PRECISION Sonogram | PRECISION Sonogram | `PrSo` | `565B25B7-5172464B-8AEF9268-589CCB42` | `it.felicianochiriaco.precision.sonogram.au` / `it.felicianochiriaco.precision.sonogram.vst3` |
| waveform | PRECISION Waveform | PRECISION Waveform | `PrWv` | `B77CBE8C-1AF641FD-B73348F3-B4C73A9A` | `it.felicianochiriaco.precision.waveform.au` / `it.felicianochiriaco.precision.waveform.vst3` |
| loudness | PRECISION Loudness | PRECISION Loudness | `PrLd` | `D1F5BBB8-D9634F4B-B4A998B4-FB566300` | `it.felicianochiriaco.precision.loudness.au` / `it.felicianochiriaco.precision.loudness.vst3` |
| stereoscope | PRECISION Stereo Scope | PRECISION Stereo Scope | `PrSc` | `46E123B1-4B9149D6-87CD59D4-98990D4F` | `it.felicianochiriaco.precision.stereoscope.au` / `it.felicianochiriaco.precision.stereoscope.vst3` |

Il nome «M/S EQ» ha la barra nel nome mostrato dal DAW; il bundle si chiama «PRECISION MS EQ» perche' la barra non
puo' stare in un nome di file.

## Latenza dichiarata (= latenza vera, provata)

| Edizione | 44.1 kHz | 48 kHz |
|---|---|---|
| Input, M/S EQ, Equalizer, Passive EQ, De-esser, Dynamics, Stereo, Glue Compressor | 0 | 0 |
| Colour Compressor, Transient, Saturator, Clipper | 16 | 16 |
| Limiter | 364 | 395 |
| Meter e visualizzatori | 0 | 0 |

## Parametri per l'host

Solo quelli del modulo, con gli **stessi id** della tabella principale (`engine/src/Params.cpp`), piu' il bypass
dell'host. Il parametro di accensione del modulo (`satOn`, `limiterOn`, ...) non e' esposto: nella Suite il modulo e'
sempre acceso e l'interruttore diventa il bypass (dissolvenza con costante di 10 ms, poi uscita = ingresso ritardato della latenza, bit per bit). Il bypass e' salvato nello stato (`hostBypass`).
`mcLfe` (cosa fare sull'LFE nei formati multicanale) c'e' in ogni modulo tranne il Limiter, come nella madre.

| Edizione | Parametri | Id |
|---|---|---|
| Input | 22 | inputGain, mcTrim1-12, mcLfe, inModel, inDrive, inPhaseL, inPhaseR, inHpf, inHpfSlope, inLpf, inMix |
| M/S EQ | 28 | bassMono, msMidLow*, msMid*, msMidHigh*, msSide*, msSideHigh*, msMode, msSolo, dynAttack, dynRelease, mcLfe |
| Equalizer | 22 | hpfFreq, lowShelf*, lowMid*, highMid*, highShelf*, dynAttack, dynRelease, mcLfe |
| Passive EQ | 47 | peq* (canale sinistro/medio e destro/side), mcLfe |
| De-esser | 17 | deessFreq ... deessBandHi, mcLfe |
| Dynamics | 27 | xoverLow, xoverHigh, low*/mid*/high*, compMode, compLink, compKnee, mcLfe |
| Colour Compressor | 11 | colorThreshold ... colorMs, mcLfe |
| Transient | 7 | transAttack, transSustain, transPump, transSpeed, transClip, transMix, mcLfe |
| Saturator | 14 | satDrive ... satFocusFreq, mcLfe |
| Stereo | 11 | width, widthLow, widthMid, widthHigh, widthXLow, widthXHigh, stShuffleFreq, stSpace, stInTrim, stOutTrim, mcLfe |
| Clipper | 7 | clipThreshold, clipKnee, clipType, clipOs, clipGain, clipOut, mcLfe |
| Glue Compressor | 10 | glueThreshold ... glueOs, mcLfe |
| Limiter | 6 | gain, ceiling, limiterRelease, limiterAuto, limiterTp, limiterType |
| Meter e visualizzatori | 0 | (solo bypass) |

L'elenco esatto: `build/suite-info json`.

## Stato

Lo stesso JSON della madre (parametri per id) con in piu' la chiave `edition`. Uno stato di un'altra edizione o
della madre viene rifiutato (il plugin resta com'e'), cosi' un preset del Limiter non finisce nel Saturator.

## Formati di canale

Gli stessi della madre: mono, stereo, quad, 5.0/5.1, 7.1, 7.1.4 (AU: i layout dichiarati dalla madre; VST3: gli
stessi arrangement). Nei formati multicanale il modulo lavora per coppie come nella madre; il Meter e i
visualizzatori misurano ogni canale.

## Meter e visualizzatori

Passano l'audio identico, bit per bit, con latenza 0 (provato in tutti i formati).

- **PRECISION Meter**: per canale peak / RMS / hold e true peak; LUFS momentary, short-term, integrato (con reset),
  LRA, PLR, correlazione, immagine stereo (vettorscopio) e storia del loudness. Integrato e LRA dal vivo sono calcolati
  sul thread del timer (`LoudnessTap` + `LoudnessIntegrator`) e coincidono con la misura offline del motore.
- **Spectrum, Spectrogram, Sonogram, Waveform** (onda dal vivo che scorre, 10 s), **Loudness**, **Stereo Scope**:
  la vista della madre a tutta finestra, con il tasto Reset dove serve.

## Interfaccia

La stessa grafica della madre, ridotta: intestazione «PRECISION <Nome>», solo il pannello del modulo (o la vista
dell'edizione), niente catena, assistente, apprendimento, file, export o uscita audio. Testi in inglese con la
traduzione italiana. Email obbligatoria come nella madre. File: `app/ui/edition.js`, `app/ui/edition.css` (inclusi
in `index.html`; nella madre non fanno nulla).

## Installazione

- `sh tools/installa-suite.sh` copia `build/plugins/suite/*` in `~/Library/Audio/Plug-Ins` (`--sistema` per
  `/Library`); un bundle gia' presente viene archiviato in `_BACKUP/PRECISION-Suite/rimossi/`, mai cancellato.
  `--togli` archivia quelli installati.
- `installer/build-pkg.sh` mette la Suite nel pkg accanto alla madre (e la firma); `tools/cross-build.sh` compila i
  VST3 della Suite per Windows e Linux in `suite/`.

## Prove

- `make suite-test` (`tests/suite_test.cpp`): tabella delle identita'; per ogni modulo render = motore con blocchi
  irregolari (256, 3, 100, 255, 1, 64, 177) in mono, stereo, quad, 5.1, 7.1, 7.1.4; bypass esatto; latenza
  dichiarata = vera; Meter e visualizzatori identici bit per bit; integrato e LRA dal vivo = offline; parametri
  esposti; stato salvato e ricaricato, stato di un'altra edizione rifiutato; poi gli stessi controlli sui bundle AU
  e VST3 compilati (caricati con dlopen).
- `tests/suite-ui.js` (Electron): ogni edizione a 860x560 e 1180x760, EN e IT, stereo e 5.1.
- `tests/ui-nel-plugin.sh`: anche i bundle della Suite contengono la stessa interfaccia.
- `tests/compat/daw/reaper-suite.lua` + `confronta-suite.py`: REAPER da riga di comando, render in 2 e 6 canali
  confrontato con `precision master` (solo il modulo acceso).

### Due note sul confronto con il motore

1. **Rampe d'avvio.** Alcuni moduli partono con una rampa breve (mix del Transient, trim del Stereo). Nella catena
   completa i moduli spenti prima del modulo sono ritardi puri (16 campioni ciascuno per Colour/Saturator/
   Transient/Clipper), quindi la rampa del motore cade qualche campione dopo quella dell'edizione. Le prove partono
   con 0,5 s di silenzio: dopo, i due percorsi sono identici. Nel DAW questo vale solo per i primi ~150 ms dopo
   l'apertura del plugin.
2. **Bundle compilati.** Nel processo di prova l'edizione e il motore danno lo stesso risultato bit per bit
   (diff 0). Tra il bundle compilato (caricato con dlopen) e il motore della prova lo scarto massimo e' di 1 passo
   del float a fondo scala: 2,4e-7 (circa -132 dBFS) nel Stereo, dove l'allargamento porta campioni sopra 2,0;
   1,2e-7 (-138 dBFS) o meno per gli altri moduli. Il compilatore fonde moltiplicazioni e somme in modo diverso in
   binari diversi. Il criterio sui bundle e' quindi «al massimo 2 passi del float, riferiti al fondo scala o al
   campione se piu' grande». In REAPER (render 32 bit float) i bundle installati sono risultati identici bit per bit
   al motore (`precision master`).

## Risultati (9 dicembre 2026, macOS 14.1, Apple Silicon)

- `make suite-test`: 1493 prove, 0 fallite.
- `auval -v aufx <subtype> Fcpl`: AU VALIDATION SUCCEEDED per tutte le 20 edizioni (installate in `~/Library`).
- VST3 validator (SDK): 47 prove passate, 0 fallite, per tutti i 20 bundle.
- `tests/suite-ui.js`: 100 prove (20 edizioni x EN/IT x 860x560/1180x760, piu' 5.1 a 860 EN), tutte OK.
- REAPER, da riga di comando (`reaper-suite.lua`): Saturator, Glue Compressor, Limiter, Meter (VST3 e AU),
  Equalizer (VST3) e Waveform (AU), 2 e 6 canali: pin 2/2 e 6/6, render identico al motore (residuo 0, scarto 0);
  PDC letto da REAPER per i VST3: Saturator 16, Limiter 395, gli altri 0.

## Non provato

- Logic Pro e Ableton Live: non provati.
- Windows e Linux su macchine vere: non provati (i VST3 si compilano con `tools/cross-build.sh`).
