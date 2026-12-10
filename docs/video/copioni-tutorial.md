# FCP PRECISION 1.5 — Video tutorial scripts / Copioni dei video tutorial

Five short videos (3–5 min each), recorded in English with Italian captions (and the other way round).
The ids match `catalog.json` in FCP Factory: once a video is on YouTube, put its URL in the `url` field
of the entry with the same id, and the "Coming soon" badge becomes a "Watch" button.

Cinque video brevi (3–5 min). Gli id corrispondono a `catalog.json` di FCP Factory: quando un video è su
YouTube, mettere l'URL nel campo `url` della voce con lo stesso id.

---

## 1 · precision-01-overview — PRECISION · Overview / Panoramica

**EN**
1. (0:00) "This is FCP PRECISION 1.5, a mastering assistant that uses only the modules a track needs."
2. Open the app, drag a mix in. Show the waveform and the six displays: loudness, true peak, PLR, LRA, tonal balance, stereo.
3. Show the chain: 11 modules you can drag into any order (passive EQ, de-esser, colour comp, Glue, dynamics, saturation, transients, M/S, clipper, limiter…). Modules that are off stay grey.
4. MASTER / ORIGINAL: switch with the space bar. Turn on **Match level** — "compare at the same loudness, otherwise louder always sounds better".
5. Close: "Next video: the automatic master."

**IT**
1. "Questo è FCP PRECISION 1.5, un assistente di mastering che usa solo i moduli che servono al brano."
2. Trascina un mix, mostra la forma d'onda e i sei display: loudness, true peak, PLR, LRA, bilanciamento tonale, stereo.
3. La catena: 11 moduli che si spostano in qualsiasi ordine; quelli spenti restano grigi.
4. MASTER / ORIGINAL e **Match level**: "confronta allo stesso volume, altrimenti il più forte sembra sempre migliore".
5. Chiusura: "Nel prossimo video: il master automatico."

---

## 2 · precision-02-automatic — Automatic master / Master automatico

**EN**
1. Choose a genre or press **Recognise**. Show the loudness target (Rap −9, Electronic −8, Classical −18…).
2. Optional: load a reference track; PRECISION learns its tonal balance and loudness.
3. Press **Master**. Read the notes together: gain staging, Glue and colour comp (~2 dB each), clipper at most 3 dB, limiter.
4. Point out the **saturation guard** note: "if the bass gets dirty, PRECISION eases the clipper, the low boost, switches the multiband off or lowers the loudness, and tells you".
5. Compare with Match level. Export WAV 24 bit with dither.

**IT**
1. Scegli il genere o premi **Recognise**; mostra l'obiettivo di loudness.
2. Facoltativo: carica una traccia di riferimento.
3. Premi **Master** e leggi le note: gain staging, Glue e compressore vintage (~2 dB ciascuno), clipper al massimo 3 dB, limiter.
4. La nota della **protezione dalla saturazione**: "se il basso si sporca, PRECISION alleggerisce il clipper, il boost dei bassi, spegne il multibanda o abbassa la loudness, e te lo dice".
5. Confronto con Match level, esporta WAV 24 bit con dither.

---

## 3 · precision-03-modules — The modules by hand / I moduli a mano

**EN**
1. Load the preset "Italian rap clean", then open each module.
2. Passive EQ with the RTA behind the curve: "boosts go here, they stay smooth".
3. De-esser: "on a master it is almost never needed; it acts only above 15 dB of sibilance".
4. Glue / colour comp / multiband dynamics: show the gain-reduction meters.
5. Stereo / M/S: mono bass below 150 Hz.
6. Clipper and true-peak limiter: ceiling −1 dBTP. Drag a module to a new position in the chain.

**IT**
1. Carica il preset "Italian rap clean" e apri ogni modulo.
2. EQ passivo con RTA dietro la curva: "i boost si fanno qui, restano morbidi".
3. De-esser: "su un master quasi mai serve; interviene solo sopra 15 dB di sibilanti".
4. Glue / compressore vintage / multibanda: i meter di riduzione.
5. Stereo / M/S: bassi mono sotto 150 Hz.
6. Clipper e limiter true peak a −1 dBTP. Trascina un modulo in un'altra posizione.

---

## 4 · precision-04-voice — Voice protection / Protezione della voce

**EN**
1. "The voice must never drop when the beat comes in."
2. Play a rap master made too loud by hand: the voice ducks under the beat.
3. Run the automatic master: the note says how many dB the voice dropped and what PRECISION eased (Glue, colour comp, loudness). Target: under 1 dB.
4. Explain that the voice is found on an isolated copy (Demucs, on your computer, offline).

**IT**
1. "La voce non deve mai calare quando entra il beat."
2. Un master rap troppo forte fatto a mano: la voce si abbassa sotto il beat.
3. Il master automatico: la nota dice di quanti dB calava la voce e cosa ha alleggerito. Obiettivo: meno di 1 dB.
4. La voce si trova su una copia isolata (Demucs, sul computer, senza internet).

---

## 5 · precision-05-plugin — The AU / VST3 plug-in / Il plugin AU / VST3

**EN**
1. In the DAW (REAPER, Logic, Ableton…) put FCP PRECISION last on the master bus.
2. Press **Listen** while the song plays, then **Stop**, then **Analyse**: the same assistant as the app sets the chain.
3. Tweak by hand, bypass to compare, render.
4. About window › Manual (PDF).

**IT**
1. Nella DAW metti FCP PRECISION per ultimo sul bus master.
2. Premi **Listen** mentre il brano suona, poi **Stop** e **Analyse**: lo stesso assistente dell'app imposta la catena.
3. Ritocca a mano, bypass per confrontare, esporta.
4. Finestra About › Manuale (PDF).
