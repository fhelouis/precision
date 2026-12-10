# PRECISION 1.6 · sistema grafico hardware

Stato: **proposta per la fase di implementazione**. Non tocca ancora nessun file dell'app.

File di questa cartella:

| File | Cosa contiene |
|---|---|
| `tokens.css` | variabili `--hw-*` e classi `.hw-*`, pronte da aggiungere in coda a `app/ui/style.css` |
| `components.js` | generatori SVG/DOM di riferimento (`HWKnob`, `HWDualKnob`, `HWNeedle`, `HWToggle`, `HWButton`, `HWIllum`, `HWBtnGroup`, `HWLed`, `HWLcd`, `HWSeg`) con la stessa forma di API di `widgets.js` |
| `board.html` | tavola campione: materiali, colori, componenti in tutti gli stati, due moduli completi e la colonna dei meter a 1600 e 1100 px |
| `board.standalone.html` | la stessa tavola con CSS e JS incorporati (un solo file, da aprire ovunque) |
| `shots/*.jpg` | catture della tavola dal pannello Browser (Chrome headless non parte nella sandbox: vedi in fondo) |

I nomi dei processi, dei moduli e dei comandi restano in inglese, come nell'interfaccia.

---

## 1. Principi

1. **Una macchina, non una pagina.** Ogni modulo è un frontale da rack: targhetta in alluminio spazzolato con il nome inciso, corpo in grafite anodizzata satinata con viti, finestre in vetro nero per numeri e grafici. Lo sfondo dell'app diventa il rack (`--hw-rack`).
2. **Tre materiali, sempre gli stessi ruoli.**
   - L'alluminio porta l'identità: il nome del modulo e la riga di famiglia.
   - La grafite porta i comandi.
   - Il vetro porta le misure.

   Il contrasto tra i materiali sostituisce i bordi e i riquadri decorativi.
3. **La leggibilità viene prima del realismo.**
   - Ogni scritta ha un contrasto misurato (vedi §3).
   - Nessuna texture passa sotto il testo con più del 6 % di opacità.
   - Il valore vivo è sempre in chiaro sotto la manopola, non solo nella bolla.
4. **Il colore indica la funzione, non decora.** Il cappuccio colorato dice che cosa fa la manopola (§5.1). Ice e Amber restano anche i colori della luce: LED, LCD, archi del valore.
5. **Sessioni lunghe.**
   - Il tema predefinito è scuro e freddo (Ink).
   - I LED brillano solo quando sono accesi.
   - Il quadrante dei meter è crema smorzato, non bianco.
   - Niente animazioni decorative.
6. **Leggero.**
   - Solo gradienti CSS e SVG in linea.
   - Due texture generate (grana e spazzolatura), sotto 1 kB ciascuna in data URI.
   - Nessuna immagine bitmap e nessun font web.
7. **Ispirazione, non copia.** Prendiamo dalle grandi console e dai processori da mastering solo gli idiomi generici:
   - cappucci colorati per funzione;
   - manopole a scatti;
   - tasti con LED;
   - interruttori a levetta;
   - strumenti ad ago.

   Restano nostri:
   - la palette di PRECISION;
   - la targhetta in alluminio;
   - le proporzioni;
   - la disposizione dei moduli.

   Nessun logo o marchio di terzi, nessuna griglia copiata da un pannello esistente.

## 2. Materiali (token)

| Materiale | Classe | Token | Uso |
|---|---|---|---|
| Rack | `.hw-rack` | `--hw-rack #0A0D10` | sfondo dietro i frontali |
| Grafite anodizzata satinata | `.hw-face` | `--hw-face-hi #232A30` → `--hw-face #1B2126` → `--hw-face-lo #161B1F`, grana `--hw-tex-grain` | corpo di ogni sezione |
| Smusso lavorato | (dentro `.hw-face`) | `--hw-face-edge #2E363D` alto/sinistra, `--hw-face-shadow #07090B` basso/destra | spessore del frontale |
| Solco inciso | `.hw-sec::after`, `.hw-vsep` | `--hw-groove #0E1215` + `--hw-groove-hi` | separatori di sezione |
| Alluminio spazzolato | `.hw-alu` | `--hw-alu-1..4`, `--hw-tex-brush` | targhette, titolo, tema Daylight |
| Vetro del display | `.hw-glass` | `--hw-glass #06080A`, riflesso diagonale al 6 % | LCD, grafici, analizzatori |
| Quadrante del meter | `HWNeedle` | `--hw-dial #DCD0B4`, `--hw-dial-ink #1F1A12`, `--hw-dial-red #A63A26` | VU, GR, Drive |
| Viti | `.hw-screws` (4 angoli, nessun DOM in più), `.hw-screw` (singola, con taglio) | `--hw-screw-*` | frontali e targhette |

**Corpo del modulo** (`.hw-body`):
- vasca scura incassata (`#0D1114`) che contiene le sezioni `.hw-face`;
- le sezioni sono separate da 8 px di rack, come più frontali avvitati sullo stesso telaio.

**Tema Daylight** (`body.light`):
- le facce diventano alluminio chiaro e le serigrafie diventano Ink;
- i vetri restano neri, perché i display sono display anche di giorno;
- vedi la riga dei token in `tokens.css`.

## 3. Colori e contrasto

Misure WCAG 2.x calcolate sui valori esadecimali, sul fondo dove ogni colore sta davvero:
- `--hw-face #1B2126` per il frontale;
- `--hw-glass #06080A` per i display;
- `--hw-alu-2 #B4BABF` per l'alluminio.

| Token | Valore | Ruolo | Contrasto | Soglia |
|---|---|---|---|---|
| `--hw-silk` | #E6E0D5 | serigrafie, titoli di sezione | **12,4:1** | 3:1 |
| `--hw-silk-dim` | #A9B6BE | numeri delle scale, unità | **7,8:1** (7,0 su `--hw-face-hi`) | 3:1 |
| `--hw-value` | #F3EFE8 | valori vivi | **14,2:1** | 4,5:1 |
| `--hw-silk-faint` | #6B7A83 | solo tacche minori, **mai testo** | 3,7:1 | (grafica 3:1) |
| `--hw-amber` | #E8A935 | marcatore "modificato", testo ambra | 7,9:1 | 4,5:1 |
| `--hw-coral` | #E8705A | avvisi su frontale | 5,3:1 | 4,5:1 |
| `--hw-lcd` | #9BD6F5 | cifre LCD | **12,7:1** su vetro | 4,5:1 |
| Ice #5DB6E8 | | frequenze su vetro | 8,9:1 su vetro | 4,5:1 |
| `--hw-lcd-dim` (Mist) | #8EA3AE | unità ed etichette LCD | 7,6:1 su vetro | 3:1 |
| `--hw-engrave` | #13181C | incisione sulle targhette | **9,1:1** su alluminio | 3:1 |
| `--hw-engrave-dim` | #2A3035 | riga di famiglia | 6,8:1 su alluminio | 3:1 |
| `--hw-dial-ink` | #1F1A12 | scala del quadrante | 10,9:1 su #D8CCAF | 3:1 |
| `--hw-dial-red` | #A63A26 | zona rossa del quadrante | ≥ 3,4:1 su #D8CCAF | 3:1 |
| Daylight `--hw-silk` | #13181C | serigrafie | 14,2:1 su #E9E5DE | 3:1 |
| Daylight `--hw-silk-dim` | #4A545B | scale | 6,2:1 su #E9E5DE | 3:1 |

Lo script di misura sta nella sezione "Verifica" in fondo.

**Cappucci per funzione** (palette PRECISION; il puntatore sul cappuccio usa il colore a contrasto indicato):

| Ruolo | Classe | Colore | Puntatore | Parametri |
|---|---|---|---|---|
| Level | `.cap-level` | Amber #E8A935 | #2A1C04 | gain, threshold, drive, makeup, boost, input, output, trim |
| Frequency | `.cap-freq` | Ice #5DB6E8 | #06263A | freq, HPF/LPF, crossover, shuffle |
| Shape | `.cap-shape` | Cream #E9E3D8 | Ink | ratio, Q, bandwidth, knee, range, width |
| Time | `.cap-time` | Mist #8EA3AE | Ink | attack, release, hold, lookahead |
| Mix | `.cap-mix` | Slate #3A444C | Cream | mix, blend, amount |
| Cut | `.cap-cut` | Coral #E8705A | #2D0D06 | atten, cut, ceiling, clip threshold |

`HW.capRole(id)` sostituisce `capColor` di `widgets.js`:
- stesse regole a espressioni regolari, più "cut";
- corregge `thresHOLD`, che prima finiva tra i tempi.

**Colore non come unico segnale**:
- ogni manopola ha la sua scritta;
- il ruolo si capisce anche in scala di grigi, perché i cappucci hanno luminosità diverse: Cream chiaro, Amber e Ice medi, Mist, Slate scuro.

## 4. Tipografia (serigrafia)

Nessun font è incluso in `app/ui`: Inter e Raleway sono solo i primi nomi delle liste. Il sistema usa:
- `--hw-font-legend`: Raleway, Avenir Next (macOS), Segoe UI Semibold (Windows), poi sans di sistema. Per le serigrafie in maiuscolo spaziato.
- `--hw-font`: Inter, poi SF Pro (macOS), poi Segoe UI. Per i valori, con `font-variant-numeric: tabular-nums`.
- `--hw-font-lcd`: ui-monospace, SF Mono, Menlo, Consolas. Per le cifre dei display.

| Elemento | Dimensione | Peso | Spaziatura | Stile |
|---|---|---|---|---|
| Nome sulla targhetta | 10 px | 700 | .30em | maiuscolo, inciso, con un'ombra chiara di 1 px sotto |
| Riga di famiglia | 6,5 px | 600 | .26em | "PRECISION · FELICIANO CHIRIACO PLUGINS", mai una scritta FCP grande |
| Titolo di sezione | 9 px | 700 | .24em | maiuscolo, seguito dal solco inciso |
| Sottotitolo di sezione | 7,5 px | 600 | .20em | `--hw-silk-dim` |
| Legenda di comando | 8,5 px | 700 | .16em | maiuscolo, `--hw-silk` |
| Numeri della scala | 6,6–9 px sullo schermo | 600 | 0 | in unità SVG, proporzionati alla manopola (`FS` in components.js) |
| Valore vivo | 11 px | 600 | 0 | cifre tabellari |
| Cifre LCD | 12 / 15 / 20 px | 500 | .02em | luminose, con una cifra "fantasma" a 7 % dietro (finto 7 segmenti, nessun font) |

Nessun testo sotto i 6,5 px sullo schermo nemmeno alla misura più piccola. I numeri della manopola S sono più grandi in unità SVG proprio per questo.

## 5. Componenti

### 5.1 Manopola rotativa (`HWKnob`, `.hw-knob`)

**API**: `new HWKnob(info, label, onChange, size, opts)`, la stessa forma di `Knob`. Ha `el`, `value` e `set(v, user)`.

**Disegno.** È un SVG 90×90 disegnato a 1,5 volte la misura, dal fondo verso l'alto:
1. tacche minori (21);
2. tacche maggiori con i numeri, sui punti della scala (`info.scale`, `KNOB_SCALES`, `info.steps`);
3. lo zero dei bipolari, più chiaro;
4. arco del valore sottile (r 32) nel colore del cappuccio. Per i guadagni bipolari parte da 0;
5. ombra portata (un gradiente radiale, niente filtri);
6. gonna zigrinata in metallo scuro con una linea crema: è il puntatore principale, leggibile da lontano;
7. riflesso fisso (la luce non ruota);
8. cappuccio anodizzato colorato, con cupola e anello tornito;
9. linea scura sul cappuccio, che è il secondo puntatore.

**Misure** (`--s` = diametro della gonna):

| Misura | Diametro | Uso |
|---|---|---|
| S | 38 px | secondari (Q, cut, knee) |
| M | 50 px | normale |
| L | 64 px | comando principale del modulo (threshold, ceiling) |
| XL | 80 px | un solo comando per modulo, se serve |

Sotto i 900 px di larghezza del modulo scendono di un passo, sotto i 640 px di un altro (`@container hwmod`).

**Interazione** (uguale a oggi, più la tastiera):
- trascinamento verticale: 180 px per tutta la corsa;
- **Maiusc = fine**: 900 px, incrementale, senza salti se lo si preme a metà. La bolla mostra "FINE";
- rotella: 2 %, con Maiusc 0,4 %;
- **doppio clic = valore predefinito**;
- doppio clic sul numero = inserimento da tastiera (`numEntry`);
- tastiera:
  - la manopola è un `role=slider` con `tabindex=0`;
  - frecce: 1 %, con Maiusc 0,2 %;
  - PagSu/PagGiù: 10 %;
  - Home/Fine: minimo/massimo;
  - Canc/Backspace: predefinito;
  - Invio: inserimento del valore.

**Stati**:

| Stato | Come appare |
|---|---|
| idle | aspetto normale |
| hover | gonna più chiara del 18 %, legenda in `--hw-value`, bolla LCD sopra |
| drag | bolla visibile, arco con alone |
| focus | contorno Ice sulla gonna, anello di focus sul valore |
| changed | punto ambra di 4 px dopo la legenda (sostituisce la legenda ambra della 1.4) |
| disabled | opacità 38 %, desaturata |

**Bolla del valore**:
- è un piccolo LCD sopra la manopola, visibile su hover, drag e focus;
- il valore resta comunque scritto sotto la manopola.

### 5.2 Selettore a scatti (`.hw-knob.stepped`)

È la stessa API, con `info.steps`. Cambia rispetto alla manopola continua:
- la gonna è **scanalata** (18 scanalature) invece che zigrinata;
- al posto delle tacche ci sono punti-LED a ogni scatto;
- il punto dello scatto attivo e il suo numero si accendono in Ice;
- non c'è l'arco del valore;
- il trascinamento dà uno scatto ogni 26 px circa.

Si usa per ratio, attack e release del Glue, S/C HPF, oversampling a scatti e modalità.

### 5.3 Manopola concentrica (`HWDualKnob`, `.hw-dknob`)

È la stessa API di `DualKnob`. Si compone di:
- un **anello esterno scanalato a scatti** per la frequenza, con il puntatore Ice e il numero dello scatto acceso;
- una **manopola interna** per il guadagno, con il cappuccio Amber (boost) o Coral (atten/cut) e l'arco del valore tra anello e manopola.

Il punto di presa decide la parte (raggio > 28 su 55). Misura `--hw-dk`: 72 px, poi 66 e 58 nei moduli stretti.

### 5.4 Tasti

| Tipo | Classe | Comportamento |
|---|---|---|
| Latching con LED | `.hw-btn[aria-pressed]`, varianti `.amber` e `.coral` | tasto squadrato con LED a sinistra. Premuto: scende di 1 px con un'ombra interna. Acceso: LED illuminato e legenda in `--hw-value` |
| Momentaneo | `.hw-btn.momentary` | stessa corsa, senza LED |
| Gruppo radio | `.hw-btngroup` (`HWBtnGroup`) | OFF/2X/4X, L/R/LINK. Un solo LED acceso |
| Illuminato | `.hw-ibtn[aria-pressed]`, varianti `.ice` e `.coral` | tutto il cappuccio è una lente: spento è ambra scuro con la legenda leggibile, acceso è ambra pieno con un alone. Per IN (bypass del modulo), LINK, MUTE |

Stati: idle, hover (+12 % di luminosità), pressed, on, disabled (38 %), focus (anello Ice di 2 px su rack).

### 5.5 Interruttori

- **A levetta (bat-handle)**, `HWToggle(up, down, checked, onChange)`:
  - dado esagonale, boccola cromata, leva cromata con sfera;
  - legende sopra e sotto; quella attiva è in `--hw-value`;
  - `role=switch`, Spazio/Invio per cambiare;
  - la leva scatta in 90 ms con un leggero rimbalzo;
  - variante orizzontale `.h`;
  - si usa per le scelte binarie strutturali: STEREO / DUAL MONO, PRE / POST, LINK / FREE.
- **Bilanciere (rocker)**, `.hw-rocker[aria-checked]`: solo CSS, con un segnale ambra acceso nella metà premuta. Si usa per le opzioni secondarie.

### 5.6 LED (`.hw-led`)

| Stato | Classe | Uso |
|---|---|---|
| off | — | lente scura con riflesso: la si vede anche spenta |
| on | `.on` (Ice) | stato attivo |
| warn | `.warn` / `.amber.on` | vicino al limite, auto, armato |
| clip | `.clip` | clip/over. Acceso subito, si tiene per 2 s (logica in JS) |
| signal | `.cream.on` | presenza di segnale |
| armed | `.dim` | metà luminosità |

Tempi: accensione 40 ms, spegnimento 180 ms (decadimento morbido, simile a una lampadina), clip 0 ms.

### 5.7 Meter ad ago (`HWNeedle`)

Quadrante crema smorzato e retroilluminato dal basso, dietro un vetro con riflesso, in una lunetta metallica (`.hw-vu`). Ha:
- una zona rossa;
- il titolo serigrafato;
- la riga "PRECISION" in alto;
- l'ago con la sua ombra;
- il coperchio del movimento.

Il perno sta sotto la finestra, come in uno strumento vero.

| Tipo | Scala |
|---|---|
| `vu` | da −20 a +3 VU, spaziatura in tensione come un VU reale |
| `gr` | da 20 a 0 dB di riduzione, zero a destra, compressione 0,62 per leggere bene i primi 4 dB |
| `drive` | da 0 a 18 dB |

**Balistica solo in JS**, mai con transizioni CSS:
- VU: integrazione di 300 ms;
- GR: attacco di 10 ms e ritorno di 300 ms;
- il loop esistente di `hwLoop` va bene.

### 5.8 Barre a segmenti (`HWSeg`, `.hw-seg`)

Funzionano solo in CSS, senza canvas:
- due strati con lo stesso gradiente a zone;
- quello spento a opacità 13 %, così la barra si vede anche a riposo;
- quello acceso tagliato da `--v` (0..1);
- la maschera `repeating-linear-gradient` crea segmenti di 3 px con fessure da 1 px;
- il **peak hold** è un trattino bianco su `--pk`. Va tenuto 1,5 s e poi fatto scendere a 20 dB/s, in JS.

| Variante | Classi | Zone o direzione |
|---|---|---|
| Livello | `.v` / `.h` | Ice fino a −12 dBFS circa, Cream fino a −3, Amber fino a −1, Coral sopra |
| Riduzione di guadagno | `.gr` | Amber, scende dall'alto (verticale) o da destra (orizzontale) |
| Correlazione | `.hw-corr` | da −1 a +1, cursore Ice |

### 5.9 Display (`HWLcd`, `.hw-lcd`, `.hw-lcdsel`)

Finestra di vetro con:
- un'etichetta piccola in alto a sinistra;
- le cifre luminose in Ice, oppure `.amber` (GR, integrated) o `.coral` (over);
- l'unità in Mist.

Il selettore LCD (`.hw-lcdsel`) mostra le scelte di testo dentro il vetro, con quella attiva accesa. Sostituisce l'attuale `.hwp .lcd`.

### 5.10 Griglia dei moduli (unità rack)

- **1 RU = 96 px** = una fila di manopole M con il valore e la legenda.
- Il pannello resta alto **292 px**: 3 RU più 4 px di smusso, la misura attuale.
- Dentro il pannello:
  - targhetta di 22 px;
  - corpo con sezioni `.hw-face` (padding superiore di 20 px per il titolo);
  - le sezioni sono flex e una sola cresce (`.hw-grow`), di norma il grafico.
- Una fila di manopole L occupa circa 1,25 RU. Due file M stanno in una sezione con margine.
- Ogni sezione ha le viti negli angoli e il titolo inciso. Le sezioni sono separate da 8 px di rack, oppure da un solco verticale (`.hw-vsep`) dentro la stessa faccia.

### 5.11 Intestazioni di sezione (`.hw-sec`)

- Titolo in maiuscolo spaziato, poi il solco inciso fino al bordo.
- Un sottotitolo facoltativo in `--hw-silk-dim` (per esempio "stepped controls are detented" oppure "in · out · eq").
- Rientro di 18 px, per stare lontano dalla vite.

## 6. Movimento

| Token | Valore | Uso |
|---|---|---|
| `--hw-t-press` | 50 ms | discesa del tasto |
| `--hw-t-release` | 110 ms | ritorno del tasto |
| `--hw-press-depth` | 1 px | corsa del tasto |
| `--hw-t-led-on` | 40 ms | accensione LED |
| `--hw-t-led-off` | 180 ms | spegnimento LED |
| `--hw-t-hover` | 120 ms | hover e bolla |
| levetta | 90 ms | curva `cubic-bezier(.5,0,.2,1.4)` |

Le manopole non hanno transizioni: seguono il mouse, come oggi. Con `prefers-reduced-motion` ogni transizione si spegne.

## 7. Accessibilità

- **Focus da tastiera** su tutti i comandi: anello Ice di 2 px con uno stacco di 2 px color rack.
- **Ruoli ARIA**:
  - manopola: `slider`, con `aria-valuetext` uguale al testo formattato;
  - selettore e manopola concentrica: `group`;
  - levetta e bilanciere: `switch`;
  - gruppi: `radiogroup` e `radio`;
  - tasti latching: `aria-pressed`.
- **Contrasti misurati** in §3. Nessun testo usa `--hw-silk-faint`.
- **Colore non unico**: legende sempre presenti; LED con stato anche nella legenda (latching = legenda più chiara).
- **forced-colors**: i LED e il puntatore usano i colori di sistema.
- **Lingua**: tutte le serigrafie passano da `T()` (lang.js). L'italiano è più lungo: le legende hanno `white-space:nowrap` e la manopola è larga 1,62 volte il diametro.

## 8. Come ogni modulo usa il sistema

Ogni modulo diventa un `.hw-module`: targhetta con nome e LED/IN illuminato, poi il corpo. Tra parentesi la sezione (`.hw-face`).

| Modulo | Disposizione nel sistema |
|---|---|
| **Input** | (Trim) manopola L Amber `inputGain`; LCD del picco d'ingresso; due barre a segmenti L/R; levetta PHASE/POLARITY se c'è |
| **EQ** (Equalizer) | (Graph) vetro largo con la curva, che cresce; (Bands) per banda: frequenza Ice M, gain Amber M, Q Cream S, tipo a scatti (selettore stepped con le icone delle forme), LED ON per banda |
| **M/S EQ** | come EQ, con la levetta MID / SIDE e il gruppo radio M · S · M+S; il grafico in vetro mostra le due curve (Ice = mid, Cream = side) |
| **De-esser** | (De-esser) Freq Ice L, Thr Amber M, Range Cream S, Amount (Mix Slate); selettore LCD WIDE/SPLIT/VOICE; tasto LISTEN latching Ice. (Detection) grafico in vetro e barra GR verticale. Novità 1.6: `deessAlgo` sulla levetta V2 / V3 (solo per gli stati legacy), lookahead Time S, BandLo e BandHi su una manopola concentrica |
| **Dynamics / multiband** | (Graph) vetro con gli incroci; (Band card) gruppo radio LOW/MID/HIGH con i LED nei colori di banda (Amber, Ice, Cream: non viola, che non è nella palette); Threshold Amber L, Ratio stepped, Attack e Release Mist, Knee Cream S; barra GR per banda accanto alla card |
| **Transient** | (Shape) Attack e Sustain bipolari con cappuccio Level (arco da 0); (Before/after) vetro; Mix Slate |
| **Saturation** | (Drive) ago `drive` più manopola Drive Amber L; (Character) gli stili diventano un selettore stepped L con le serigrafie TUBE/TAPE/…, oppure tasti illuminati in fila. Focus e Mix Slate |
| **Stereo** (Width) | (Input/Output) barre a segmenti; (Image) goniometro in vetro con correlazione `.hw-corr` sotto; (Width) Width Cream L; (Shuffle) Freq Ice; (3-band width) tre Width Cream M con gli incroci Ice S |
| **Clipper** | (Clipper) Threshold Coral L, Knee Cream M; levetta SOFT / HARD; (Transfer) vetro; (Meters) barre a segmenti con i LED OVER `.clip` |
| **Glue** | come in tavola: (Gain reduction) ago `gr`, tasto IN illuminato, OFF/2X/4X a LED, LCD GR ambra; (Bus compressor) Threshold L Amber, Ratio/Attack/Release stepped, Makeup Amber, S/C HPF stepped Ice, Mix Slate |
| **Passive EQ** | come in tavola. Cinque sezioni LOW · LO-MID · MID · HI-MID · HIGH, ognuna con due file. Gli 8 punti di regolazione sono: Low boost/atten, Lo-mid boost + cut/Q, Mid boost/atten, Hi-mid boost + cut/Q, High boost/atten + bandwidth. (Analyzer) vetro, che si ripiega sotto i 1000 px di modulo. (Channel) levetta **STEREO / DUAL MONO** (`peqMode`), gruppo **L · R · LINK** (canale in modifica + `peqRLink`, attivo solo in Dual mono, altrimenti disabled), IN illuminato, Output Amber M. In Dual mono le scritte delle frequenze si accendono in Ice per L e in Cream per R, così si vede quale lato si sta modificando |
| **Color** (compressore vintage) | stessa struttura del Glue con l'ago `vu` in modalità GR; manopole Input e Output Amber L ai lati come su un compressore a valvole; Ratio stepped |
| **Limiter** | (Limiter) Ceiling Coral L, Release Mist M, Character stepped; LCD TRUE PEAK e GR; barra GR orizzontale lunga; LED OVER |
| **Colonna dei meter** | `.hw-module` largo 264 px "METERS": L/R `.hw-seg` con scala stampata e LED di clip, barra GR, LCD True peak, Momentary, Short-term, Integrated (ambra); barra di loudness contro il target; correlazione; Limiter GR. Sotto restano Analysis, Tonal balance e Stereo image, ognuno nel proprio vetro |
| **Display principale** (spettrogramma e altri) | una sola grande `.hw-glass` dentro una `.hw-face` con i tasti di vista come `.hw-lcdsel` e i cursori Wave/Range come manopole S; la catena dei moduli diventa una fila di tasti illuminati (IN di ogni modulo) con il nome serigrafato |

## 9. Larghezze e finestre piccole

- **Container queries** su `.hw-module`:
  - sotto i 900 px le manopole scendono di un passo (M 44, L 54, XL 66, concentrica 66);
  - sotto i 640 px di un altro (M 38, L 46, concentrica 58) e `.hw-hide-narrow` sparisce.
  - Le regole agiscono su `.hw-body`, perché una container query non può modificare il contenitore stesso.
- **Ripiego** per le WebView senza container queries (Safari < 16): gli stessi passi con `@media (max-width:1240px)`.
- **Verificato sulla tavola**: a 1100 px di finestra (modulo largo 826 px) il Passive EQ con 8 regolazioni, levetta e L/R/LINK sta tutto dentro, con 43 px di margine. Il Glue manda a capo l'LCD GR invece di tagliarlo. A 1600 px l'analizzatore riprende lo spazio libero.
- **Plugin piccolo** (860×560): resta la rete di sicurezza attuale `.panel{overflow:auto}`.

## 10. Integrazione (fase successiva)

1. **CSS.**
   - Aggiungere `tokens.css` in coda a `app/ui/style.css`, oppure collegarlo da `index.html` dopo `style.css`.
   - Poi cancellare le regole che sostituisce:
     - nel blocco 1.5 "moduli in stile hardware": `.hwp .face`, viti radiali, `.hwp .knob*`, `.hwp .led*`, `.hwp .lcd*`, `.hwp .sty*`, `.hwp .d-*`, `.ovl-led*`;
     - nel blocco 1.4: le manopole (`.k-track`, `.k-arc`, `.k-skirt`, `.k-cap*`), `.grbox`/`.vu`, `.lbar`.
   - Restano i layout per modulo (`.pmod[data-pmod=…]`), da ripulire uno alla volta.
2. **JS, `widgets.js`.**
   - `Knob` → `HWKnob`, `DualKnob` → `HWDualKnob`, `capColor` → `HW.capRole`.
   - `KNOB_SCALES`, `toNorm`/`fromNorm`/`fmtParam`/`numEntry` restano dove sono: `components.js` li usa se esistono.
3. **JS, `modules.js`.**
   - `face()` produce `.hw-face hw-screws` con `.hw-sec`.
   - `led()` produce `HWButton`, mentre `powerLed()` produce `HWIllum('In')`.
   - `hseg()` produce `HWBtnGroup`, oppure un selettore stepped quando le scelte sono più di 4.
   - La classe del needle meter viene sostituita da `HWNeedle` (stesso `set(db)`).
   - `buildHwPanels` avvolge ogni pannello in `.hw-module` con la targhetta.
4. **Barre a segmenti.** Le barre su canvas (`.hwp .bars canvas`) possono restare per ora, adottando i colori `--hw-m-*`. Il passaggio a `HWSeg` toglie il disegno su canvas e costa meno CPU.
5. **Prove da rifare**: `tests/larghezza.js` e `tests/manopole-visibili.js` a 1100, 1240, 1440 e 1920 px, poi il plugin in REAPER, Ableton e Logic alla misura minima.

## 11. Rischi

- **Container queries**: richiedono WKWebView di macOS 13 o successivo (Safari 16). Sui sistemi più vecchi vale il ripiego `@media`, meno preciso.
- **Costo di disegno**:
  - con 60–80 manopole SVG la pagina resta leggera, perché le manopole non usano filtri: solo gradienti condivisi;
  - le uniche `filter: drop-shadow` sono sull'arco durante il drag e sui numeri accesi degli scatti;
  - la grana è un `feTurbulence` in data URI: il browser la rasterizza una volta per tile. Se in Windows o Linux pesa, `--hw-tex-grain: none` la toglie senza cambiare altro.
- **Font**: senza Raleway, Avenir Next (Mac) e Segoe UI (Windows) hanno metriche diverse. Su Linux la serigrafia ricade su DejaVu e diventa più larga: va provata.
- **Quadrante crema**: è l'unico elemento chiaro nel tema scuro. Se in sessioni lunghe risulta troppo luminoso, scurire `--hw-dial`, perché i contrasti hanno margine.
- **Daylight**: è definito solo nei token e in un campione. Non è ancora stato provato su un modulo intero.
- **Lunghezza dell'italiano**: alcune legende (per esempio "RIDUZIONE DI GUADAGNO" sul quadrante) vanno accorciate in `lang.js` oppure stampate su due righe.
- **Catture**: Chrome headless non parte nella sandbox (non riesce a creare la socket del profilo). Le catture in `shots/` vengono dal pannello Browser, ridotte a 800 px di larghezza. Per catture a piena risoluzione il lead può lanciare, fuori dalla sandbox:

  ```
  "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome" --headless=new --disable-gpu --hide-scrollbars --window-size=1680,2800 --screenshot=board.png "file://$PWD/board.html"
  ```

## Verifica

**Contrasto.** La formula WCAG si calcola con Python:

```
L(c) = 0.2126 R + 0.7152 G + 0.0722 B   (componenti linearizzate sRGB)
CR = (L1 + 0.05) / (L2 + 0.05)
```

**Tavola.** Ultima prova su `board.standalone.html`, con zero errori in console. Misurato nel DOM che nessun controllo esce dal corpo del modulo, a destra o in basso:
- a 1600 px: −6 px (dentro);
- a 1100 px: −43 px per il Passive EQ, −6 px per Glue e Meters.
