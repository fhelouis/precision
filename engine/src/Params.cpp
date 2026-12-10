#include "precision/Params.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <utility>
#include <vector>

#include "precision/Dsp.h"
#include "precision/Json.h"

namespace precision {

#define P(id, it, en, unit, mn, mx, def) {#id, it, en, unit, mn, mx, def, &Params::id}

static const ParamInfo kTable[] = {
    P(inputGain, "Guadagno ingresso", "Input gain", "dB", -24, 24, 0),
    P(eqOn, "EQ attivo", "EQ on", "", 0, 1, 1),
    P(hpfFreq, "Passa-alto", "High-pass", "Hz", 0, 300, 20),
    P(lowShelfFreq, "Bassi: frequenza", "Low shelf freq", "Hz", 30, 400, 100),
    P(lowShelfGain, "Bassi: guadagno", "Low shelf gain", "dB", -12, 12, 0),
    P(lowMidFreq, "Medio-bassi: frequenza", "Low-mid freq", "Hz", 80, 1500, 300),
    P(lowMidGain, "Medio-bassi: guadagno", "Low-mid gain", "dB", -12, 12, 0),
    P(lowMidQ, "Medio-bassi: Q", "Low-mid Q", "", 0.3, 4, 0.8),
    P(highMidFreq, "Medio-alti: frequenza", "High-mid freq", "Hz", 800, 12000, 3500),
    P(highMidGain, "Medio-alti: guadagno", "High-mid gain", "dB", -12, 12, 0),
    P(highMidQ, "Medio-alti: Q", "High-mid Q", "", 0.3, 4, 0.8),
    P(highShelfFreq, "Alti: frequenza", "High shelf freq", "Hz", 3000, 20000, 10000),
    P(highShelfGain, "Alti: guadagno", "High shelf gain", "dB", -12, 12, 0),
    P(compOn, "Compressore attivo", "Compressor on", "", 0, 1, 1),
    P(xoverLow, "Incrocio basso", "Low crossover", "Hz", 40, 800, 150),
    P(xoverHigh, "Incrocio alto", "High crossover", "Hz", 1000, 12000, 3000),
    P(lowThreshold, "Bassi: soglia", "Low threshold", "dB", -60, 0, -18),
    P(lowRatio, "Bassi: rapporto", "Low ratio", ":1", 1, 10, 1.5),
    P(lowAttack, "Bassi: attacco", "Low attack", "ms", 0.1, 200, 50),
    P(lowRelease, "Bassi: rilascio", "Low release", "ms", 10, 2000, 300),
    P(lowMakeup, "Bassi: guadagno", "Low makeup", "dB", -12, 12, 0),
    P(midThreshold, "Medi: soglia", "Mid threshold", "dB", -60, 0, -18),
    P(midRatio, "Medi: rapporto", "Mid ratio", ":1", 1, 10, 1.5),
    P(midAttack, "Medi: attacco", "Mid attack", "ms", 0.1, 200, 15),
    P(midRelease, "Medi: rilascio", "Mid release", "ms", 10, 2000, 120),
    P(midMakeup, "Medi: guadagno", "Mid makeup", "dB", -12, 12, 0),
    P(highThreshold, "Alti: soglia", "High threshold", "dB", -60, 0, -18),
    P(highRatio, "Alti: rapporto", "High ratio", ":1", 1, 10, 1.5),
    P(highAttack, "Alti: attacco", "High attack", "ms", 0.1, 200, 5),
    P(highRelease, "Alti: rilascio", "High release", "ms", 10, 2000, 80),
    P(highMakeup, "Alti: guadagno", "High makeup", "dB", -12, 12, 0),
    P(widthOn, "Stereo attivo", "Stereo on", "", 0, 1, 1),
    P(width, "Ampiezza stereo", "Stereo width", "", 0, 2, 1),
    P(bassMono, "Laterale: taglio bassi", "Side low cut", "Hz", 0, 400, 120),
    P(gain, "Guadagno", "Gain", "dB", -12, 24, 0),
    P(limiterOn, "Limitatore attivo", "Limiter on", "", 0, 1, 1),
    P(ceiling, "Tetto", "Ceiling", "dBTP", -6, 0, -1),
    P(limiterRelease, "Limitatore: rilascio", "Limiter release", "ms", 1, 1000, 80),
    // EQ Mid/Side: in fondo alla tabella, per non spostare gli indici dei parametri della 1.0 nei progetti delle DAW
    P(msOn, "EQ M/S attivo", "M/S EQ on", "", 0, 1, 1),
    P(msMidLowFreq, "Mid: bassi frequenza", "Mid low freq", "Hz", 30, 400, 120),
    P(msMidLowGain, "Mid: bassi guadagno", "Mid low gain", "dB", -12, 12, 0),
    P(msMidFreq, "Mid: campana frequenza", "Mid bell freq", "Hz", 100, 10000, 1000),
    P(msMidGain, "Mid: campana guadagno", "Mid bell gain", "dB", -12, 12, 0),
    P(msMidQ, "Mid: campana Q", "Mid bell Q", "", 0.3, 4, 0.7),
    P(msMidHighFreq, "Mid: alti frequenza", "Mid high freq", "Hz", 2000, 20000, 8000),
    P(msMidHighGain, "Mid: alti guadagno", "Mid high gain", "dB", -12, 12, 0),
    P(msSideFreq, "Side: campana frequenza", "Side bell freq", "Hz", 200, 10000, 3000),
    P(msSideGain, "Side: campana guadagno", "Side bell gain", "dB", -12, 12, 0),
    P(msSideQ, "Side: campana Q", "Side bell Q", "", 0.3, 4, 0.7),
    P(msSideHighFreq, "Side: alti frequenza", "Side high freq", "Hz", 2000, 20000, 10000),
    P(msSideHighGain, "Side: alti guadagno", "Side high gain", "dB", -12, 12, 0),
    // 1.2: modalita' L/R, ascolto solo, EQ dinamico (in fondo: gli indici dei parametri precedenti non cambiano)
    P(msMode, "EQ stereo: modalità (0 M/S, 1 L/R)", "Stereo EQ mode (0 M/S, 1 L/R)", "", 0, 1, 0),
    P(msSolo, "Ascolto: solo (0 no, 1 Mid/L, 2 Side/R)", "Listen solo (0 off, 1 Mid/L, 2 Side/R)", "", 0, 2, 0),
    P(dynAttack, "EQ dinamico: attacco", "Dynamic EQ attack", "ms", 0.5, 200, 10),
    P(dynRelease, "EQ dinamico: rilascio", "Dynamic EQ release", "ms", 10, 2000, 120),
    P(lowShelfDyn, "Bassi: dinamica", "Low shelf dynamic range", "dB", -12, 12, 0),
    P(lowShelfThr, "Bassi: soglia dinamica", "Low shelf dynamic threshold", "dB", -60, 0, -30),
    P(lowMidDyn, "Medio-bassi: dinamica", "Low-mid dynamic range", "dB", -12, 12, 0),
    P(lowMidThr, "Medio-bassi: soglia dinamica", "Low-mid dynamic threshold", "dB", -60, 0, -30),
    P(highMidDyn, "Medio-alti: dinamica", "High-mid dynamic range", "dB", -12, 12, 0),
    P(highMidThr, "Medio-alti: soglia dinamica", "High-mid dynamic threshold", "dB", -60, 0, -30),
    P(highShelfDyn, "Alti: dinamica", "High shelf dynamic range", "dB", -12, 12, 0),
    P(highShelfThr, "Alti: soglia dinamica", "High shelf dynamic threshold", "dB", -60, 0, -30),
    P(msMidLowDyn, "Mid: bassi: dinamica", "Mid low dynamic range", "dB", -12, 12, 0),
    P(msMidLowThr, "Mid: bassi: soglia dinamica", "Mid low dynamic threshold", "dB", -60, 0, -30),
    P(msMidDyn, "Mid: campana: dinamica", "Mid bell dynamic range", "dB", -12, 12, 0),
    P(msMidThr, "Mid: campana: soglia dinamica", "Mid bell dynamic threshold", "dB", -60, 0, -30),
    P(msMidHighDyn, "Mid: alti: dinamica", "Mid high dynamic range", "dB", -12, 12, 0),
    P(msMidHighThr, "Mid: alti: soglia dinamica", "Mid high dynamic threshold", "dB", -60, 0, -30),
    P(msSideDyn, "Side: campana: dinamica", "Side bell dynamic range", "dB", -12, 12, 0),
    P(msSideThr, "Side: campana: soglia dinamica", "Side bell dynamic threshold", "dB", -60, 0, -30),
    P(msSideHighDyn, "Side: alti: dinamica", "Side high dynamic range", "dB", -12, 12, 0),
    P(msSideHighThr, "Side: alti: soglia dinamica", "Side high dynamic threshold", "dB", -60, 0, -30),
    P(compMode, "Compressore: modalità (0 multibanda, 1 banda singola)", "Compressor mode (0 multiband, 1 single band)", "", 0, 1, 0),
    P(compLink, "Compressore: collegamento stereo", "Compressor stereo link", "%", 0, 100, 100),
    P(limiterAuto, "Limitatore: rilascio automatico", "Limiter auto release", "", 0, 1, 1),
    P(widthLow, "Stereo: larghezza bassi", "Width low", "", 0, 2, 1),
    P(widthMid, "Stereo: larghezza medi", "Width mid", "", 0, 2, 1),
    P(widthHigh, "Stereo: larghezza alti", "Width high", "", 0, 2, 1),
    P(widthXLow, "Stereo: incrocio basso", "Width low crossover", "Hz", 60, 1000, 250),
    P(widthXHigh, "Stereo: incrocio alto", "Width high crossover", "Hz", 1500, 12000, 4000),
    P(deessOn, "De-esser (0 fuori, 1 attivo, 2 spento)", "De-esser (0 out, 1 on, 2 off)", "", 0, 2, 0),
    P(deessFreq, "De-esser: frequenza", "De-esser freq", "Hz", 3000, 12000, 6500),
    P(deessThr, "De-esser: soglia", "De-esser threshold", "dB", -60, 0, -30),
    P(deessRange, "De-esser: riduzione massima", "De-esser range", "dB", 0, 12, 6),
    P(transOn, "Transienti (0 fuori, 1 attivo, 2 spento)", "Transient (0 out, 1 on, 2 off)", "", 0, 2, 0),
    P(transAttack, "Transienti: attacco", "Transient attack", "%", -100, 100, 0),
    P(transSustain, "Transienti: sustain", "Transient sustain", "%", -100, 100, 0),
    P(satOn, "Saturazione (0 fuori, 1 attiva, 2 spenta)", "Saturation (0 out, 1 on, 2 off)", "", 0, 2, 0),
    P(satDrive, "Saturazione: drive", "Saturation drive", "dB", 0, 24, 3),
    P(satMix, "Saturazione: mix", "Saturation mix", "%", 0, 100, 100),
    P(satType, "Saturazione: tipo (0 nastro, 1 valvola, 2 trasformatore, 3 console, 4 pentodo)", "Saturation type (0 tape, 1 tube, 2 transformer, 3 console, 4 pentode)", "", 0, 4, 0),
    P(clipOn, "Clipper (0 fuori, 1 attivo, 2 spento)", "Clipper (0 out, 1 on, 2 off)", "", 0, 2, 0),
    P(clipThreshold, "Clipper: soglia", "Clipper threshold", "dBFS", -12, 0, -1),
    P(clipKnee, "Clipper: ginocchio", "Clipper knee", "%", 0, 100, 40),
    P(clipType, "Clipper: carattere (0 Clean, 1 Analog)", "Clipper character (0 clean, 1 analog)", "", 0, 1, 0),
    P(clipOs, "Clipper: sovracampionamento (0 4x, 1 8x)", "Clipper oversampling (0 4x, 1 8x)", "", 0, 1, 1),
    P(chainOrder, "Ordine della catena", "Chain order", "", 0, kMaxChainOrder, 0),
    P(glueOn, "Glue (0 fuori, 1 attivo, 2 spento)", "Glue (0 out, 1 on, 2 off)", "", 0, 2, 0),
    P(glueThreshold, "Glue: soglia", "Glue threshold", "dB", -40, 0, -12),
    P(glueRatio, "Glue: rapporto", "Glue ratio", ":1", 1.2, 20, 2),
    P(glueAttack, "Glue: attacco", "Glue attack", "ms", 0.1, 100, 30),
    P(glueRelease, "Glue: rilascio", "Glue release", "ms", 50, 1500, 300),
    P(glueAuto, "Glue: rilascio automatico", "Glue auto release", "", 0, 1, 1),
    P(glueHpf, "Glue: passa-alto del rivelatore", "Glue sidechain HPF", "Hz", 0, 300, 60),
    P(glueMix, "Glue: mix", "Glue mix", "%", 0, 100, 100),
    P(glueMakeup, "Glue: guadagno", "Glue makeup", "dB", -6, 12, 0),
    P(limiterTp, "Limitatore: rilevamento (0 picco campione, 1 true peak 4x, 2 true peak 8x)", "Limiter detection (0 sample peak, 1 true peak 4x, 2 true peak 8x)", "", 0, 2, 1),
    P(limiterType, "Limitatore: carattere (0 trasparente, 1 incisivo, 2 morbido)", "Limiter character (0 transparent, 1 punchy, 2 smooth)", "", 0, 2, 0),
    // 1.5: sempre in fondo, gli id AU/VST3 (indice nella tabella) dei parametri precedenti non cambiano
    P(clipGain, "Clipper: guadagno", "Clipper gain", "dB", 0, 18, 0),
    P(clipOut, "Clipper: uscita", "Clipper output", "dB", -18, 6, 0),
    P(stShuffleFreq, "Stereo: frequenza shuffle", "Stereo shuffle freq", "Hz", 40, 400, 220),
    P(stSpace, "Stereo: spazio (Side sotto lo shuffle)", "Stereo space", "dB", -12, 12, 0),
    P(stInTrim, "Stereo: trim d'ingresso", "Stereo input trim", "dB", -12, 12, 0),
    P(stOutTrim, "Stereo: trim d'uscita", "Stereo output trim", "dB", -12, 12, 0),
    P(deessMode, "De-esser: modalità (0 mix completo, 1 voce sola)", "De-esser mode (0 full mix, 1 solo vocal)", "", 0, 1, 0),
    P(deessSens, "De-esser: sensibilità", "De-esser sensitivity", "%", 0, 100, 50),
    P(deessAmount, "De-esser: quantità", "De-esser amount", "%", 0, 100, 50),
    P(deessAuto, "De-esser: soglia automatica", "De-esser auto", "", 0, 1, 1),
    P(deessSmooth, "De-esser: morbidezza", "De-esser smooth", "%", 0, 100, 50),
    P(deessVoiced, "De-esser: EQ parti sonore", "De-esser voiced EQ", "dB", -6, 6, 0),
    P(deessOut, "De-esser: uscita", "De-esser output", "dB", -12, 12, 0),
    P(deessMix, "De-esser: mix", "De-esser dry/wet", "%", 0, 100, 100),
    P(deessListen, "De-esser: ascolto (0 no, 1 parti sonore, 2 sibilanti)", "De-esser listen (0 off, 1 voiced, 2 sibilants)", "", 0, 2, 0),
    P(glueOs, "Glue: sovracampionamento (0 no, 1 2x, 2 4x)", "Glue oversampling (0 off, 1 2x, 2 4x)", "", 0, 2, 0),
    P(lowRange, "Bassi: escursione", "Low range", "dB", 0, 30, 30),
    P(midRange, "Medi: escursione", "Mid range", "dB", 0, 30, 30),
    P(highRange, "Alti: escursione", "High range", "dB", 0, 30, 30),
    P(compKnee, "Compressore: ginocchio", "Compressor knee", "dB", 0, 24, 6),
    P(lowExpand, "Bassi: espansione (0 comprime, 1 espande)", "Low expand (0 compress, 1 expand)", "", 0, 1, 0),
    P(midExpand, "Medi: espansione (0 comprime, 1 espande)", "Mid expand (0 compress, 1 expand)", "", 0, 1, 0),
    P(highExpand, "Alti: espansione (0 comprime, 1 espande)", "High expand (0 compress, 1 expand)", "", 0, 1, 0),
    P(satPunish, "Saturazione: Punish (+12 dB)", "Saturation punish (+12 dB)", "", 0, 1, 0),
    P(satLowCut, "Saturazione: taglio bassi", "Saturation low cut", "Hz", 20, 1000, 20),
    P(satThump, "Saturazione: thump", "Saturation thump", "", 0, 1, 0),
    P(satTone, "Saturazione: tono", "Saturation tone", "%", -100, 100, 0),
    P(satHighCut, "Saturazione: taglio alti", "Saturation high cut", "Hz", 1000, 20000, 20000),
    P(satSteep, "Saturazione: taglio alti ripido (24 dB/ott)", "Saturation steep high cut", "", 0, 1, 0),
    P(satOut, "Saturazione: uscita", "Saturation output", "dB", -24, 6, 0),
    P(satAuto, "Saturazione: guadagno automatico", "Saturation auto gain", "", 0, 1, 1),
    P(satFocus, "Saturazione: focus (0 neutro, 1 tieni gli alti, 2 tieni i bassi)", "Saturation focus (0 neutral, 1 keep high, 2 keep low)", "", 0, 2, 0),
    P(satFocusFreq, "Saturazione: frequenza del focus", "Saturation focus freq", "Hz", 100, 2000, 400),
    P(transPump, "Transienti: pump", "Transient pump", "%", -100, 100, 0),
    P(transSpeed, "Transienti: velocità", "Transient speed", "%", 0, 100, 50),
    P(transClip, "Transienti: clip a 0 dBFS", "Transient clip", "", 0, 1, 0),
    P(transMix, "Transienti: mix", "Transient mix", "%", 0, 100, 100),
    P(peqPos, "EQ passivo: posizione nella catena", "Passive EQ position", "", 0, 10, 2),
    P(colorPos, "Color: posizione nella catena", "Color position", "", 0, 10, 5),
    P(peqOn, "EQ passivo (0 fuori, 1 attivo, 2 spento)", "Passive EQ (0 out, 1 on, 2 off)", "", 0, 2, 0),
    P(peqLfFreq, "EQ passivo: bassi frequenza", "Passive EQ low freq", "Hz", 10, 550, 54),
    P(peqLfBoost, "EQ passivo: bassi esaltazione", "Passive EQ low boost", "dB", 0, 17, 0),
    P(peqLcFreq, "EQ passivo: bassi taglio frequenza", "Passive EQ low cut freq", "Hz", 30, 1200, 180),
    P(peqLcCut, "EQ passivo: bassi taglio", "Passive EQ low cut", "dB", 0, 22, 0),
    P(peqMcFreq, "EQ passivo: medi taglio frequenza", "Passive EQ mid cut freq", "Hz", 1000, 8600, 2900),
    P(peqMcCut, "EQ passivo: medi taglio", "Passive EQ mid cut", "dB", 0, 11.5, 0),
    P(peqMbFreq, "EQ passivo: medi esaltazione frequenza", "Passive EQ mid boost freq", "Hz", 220, 4800, 1800),
    P(peqMbBoost, "EQ passivo: medi esaltazione", "Passive EQ mid boost", "dB", 0, 10, 0),
    P(peqHbFreq, "EQ passivo: alti esaltazione frequenza", "Passive EQ high boost freq", "Hz", 3000, 20000, 12000),
    P(peqHbBoost, "EQ passivo: alti esaltazione", "Passive EQ high boost", "dB", 0, 12.5, 0),
    P(peqHbQ, "EQ passivo: alti larghezza (0,1 stretta, 1 larga)", "Passive EQ high bandwidth (0.1 sharp, 1 broad)", "", 0.1, 1, 0.45),
    P(peqHcFreq, "EQ passivo: alti taglio frequenza", "Passive EQ high cut freq", "Hz", 580, 19500, 7800),
    P(peqHcCut, "EQ passivo: alti taglio", "Passive EQ high cut", "dB", 0, 14.5, 0),
    P(peqOut, "EQ passivo: uscita", "Passive EQ output", "dB", -12, 6, 0),
    P(colorOn, "Color (0 fuori, 1 attivo, 2 spento)", "Color (0 out, 1 on, 2 off)", "", 0, 2, 0),
    P(colorThreshold, "Color: soglia", "Color threshold", "dB", -40, 0, -18),
    P(colorRatio, "Color: rapporto", "Color ratio", ":1", 1.2, 10, 2),
    P(colorAttack, "Color: attacco", "Color attack", "ms", 0.1, 100, 10),
    P(colorRelease, "Color: rilascio", "Color release", "ms", 50, 2000, 300),
    P(colorAuto, "Color: rilascio automatico", "Color auto release", "", 0, 1, 1),
    P(colorHpf, "Color: passa-alto del rivelatore", "Color sidechain HPF", "Hz", 20, 300, 90),
    P(colorDrive, "Color: colore", "Color drive", "%", 0, 100, 30),
    P(colorMix, "Color: mix", "Color mix", "%", 0, 100, 100),
    P(colorMakeup, "Color: guadagno", "Color makeup", "dB", -6, 12, 0),
    P(colorMs, "Color: modalità (0 stereo, 1 M/S)", "Color mode (0 stereo, 1 M/S)", "", 0, 1, 0),
    // ---- 1.6 (solo in coda: gli id AU/VST3 precedenti non cambiano)
    P(peqMode, "EQ passivo: modo (0 Stereo, 1 Dual mono)", "Passive EQ mode (0 stereo, 1 dual mono)", "", 0, 1, 0),
    P(peqLmFreq, "EQ passivo: medio-bassi frequenza", "Passive EQ low-mid freq", "Hz", 100, 1000, 300),
    P(peqLmBoost, "EQ passivo: medio-bassi esaltazione", "Passive EQ low-mid boost", "dB", 0, 10, 0),
    P(peqLmCut, "EQ passivo: medio-bassi taglio", "Passive EQ low-mid cut", "dB", 0, 12, 0),
    P(peqLmQ, "EQ passivo: medio-bassi larghezza (0,1 stretta, 1 larga)", "Passive EQ low-mid bandwidth (0.1 sharp, 1 broad)", "", 0.1, 1, 0.5),
    P(peqHmFreq, "EQ passivo: medio-alti frequenza", "Passive EQ high-mid freq", "Hz", 2000, 10000, 4500),
    P(peqHmBoost, "EQ passivo: medio-alti esaltazione", "Passive EQ high-mid boost", "dB", 0, 10, 0),
    P(peqHmCut, "EQ passivo: medio-alti taglio", "Passive EQ high-mid cut", "dB", 0, 12, 0),
    P(peqHmQ, "EQ passivo: medio-alti larghezza (0,1 stretta, 1 larga)", "Passive EQ high-mid bandwidth (0.1 sharp, 1 broad)", "", 0.1, 1, 0.5),
    P(peqRLink, "EQ passivo: destro collegato al sinistro", "Passive EQ right linked to left", "", 0, 1, 1),
    P(peqRLfFreq, "EQ passivo R: bassi frequenza", "Passive EQ R low freq", "Hz", 10, 550, 54),
    P(peqRLfBoost, "EQ passivo R: bassi esaltazione", "Passive EQ R low boost", "dB", 0, 17, 0),
    P(peqRLcFreq, "EQ passivo R: bassi taglio frequenza", "Passive EQ R low cut freq", "Hz", 30, 1200, 180),
    P(peqRLcCut, "EQ passivo R: bassi taglio", "Passive EQ R low cut", "dB", 0, 22, 0),
    P(peqRLmFreq, "EQ passivo R: medio-bassi frequenza", "Passive EQ R low-mid freq", "Hz", 100, 1000, 300),
    P(peqRLmBoost, "EQ passivo R: medio-bassi esaltazione", "Passive EQ R low-mid boost", "dB", 0, 10, 0),
    P(peqRLmCut, "EQ passivo R: medio-bassi taglio", "Passive EQ R low-mid cut", "dB", 0, 12, 0),
    P(peqRLmQ, "EQ passivo R: medio-bassi larghezza", "Passive EQ R low-mid bandwidth", "", 0.1, 1, 0.5),
    P(peqRMcFreq, "EQ passivo R: medi taglio frequenza", "Passive EQ R mid cut freq", "Hz", 1000, 8600, 2900),
    P(peqRMcCut, "EQ passivo R: medi taglio", "Passive EQ R mid cut", "dB", 0, 11.5, 0),
    P(peqRMbFreq, "EQ passivo R: medi esaltazione frequenza", "Passive EQ R mid boost freq", "Hz", 220, 4800, 1800),
    P(peqRMbBoost, "EQ passivo R: medi esaltazione", "Passive EQ R mid boost", "dB", 0, 10, 0),
    P(peqRHmFreq, "EQ passivo R: medio-alti frequenza", "Passive EQ R high-mid freq", "Hz", 2000, 10000, 4500),
    P(peqRHmBoost, "EQ passivo R: medio-alti esaltazione", "Passive EQ R high-mid boost", "dB", 0, 10, 0),
    P(peqRHmCut, "EQ passivo R: medio-alti taglio", "Passive EQ R high-mid cut", "dB", 0, 12, 0),
    P(peqRHmQ, "EQ passivo R: medio-alti larghezza", "Passive EQ R high-mid bandwidth", "", 0.1, 1, 0.5),
    P(peqRHbFreq, "EQ passivo R: alti esaltazione frequenza", "Passive EQ R high boost freq", "Hz", 3000, 20000, 12000),
    P(peqRHbBoost, "EQ passivo R: alti esaltazione", "Passive EQ R high boost", "dB", 0, 12.5, 0),
    P(peqRHbQ, "EQ passivo R: alti larghezza", "Passive EQ R high bandwidth", "", 0.1, 1, 0.45),
    P(peqRHcFreq, "EQ passivo R: alti taglio frequenza", "Passive EQ R high cut freq", "Hz", 580, 19500, 7800),
    P(peqRHcCut, "EQ passivo R: alti taglio", "Passive EQ R high cut", "dB", 0, 14.5, 0),
    P(peqROut, "EQ passivo R: uscita", "Passive EQ R output", "dB", -12, 6, 0),
    P(deessAlgo, "De-esser: algoritmo (0 v2 della 1.5, 1 v3)", "De-esser algorithm (0 v2 from 1.5, 1 v3)", "", 0, 1, 1),
    P(deessLookahead, "De-esser: anticipo", "De-esser lookahead", "ms", 0, 5, 2),
    P(deessBandLo, "De-esser: inizio banda delle sibilanti", "De-esser sibilance band low", "Hz", 3000, 8000, 4500),
    P(deessBandHi, "De-esser: fine banda delle sibilanti", "De-esser sibilance band high", "Hz", 6000, 16000, 11000),
    P(mcTrim1, "Canale 1: livello", "Channel 1 trim", "dB", -12, 12, 0),
    P(mcTrim2, "Canale 2: livello", "Channel 2 trim", "dB", -12, 12, 0),
    P(mcTrim3, "Canale 3: livello", "Channel 3 trim", "dB", -12, 12, 0),
    P(mcTrim4, "Canale 4: livello", "Channel 4 trim", "dB", -12, 12, 0),
    P(mcTrim5, "Canale 5: livello", "Channel 5 trim", "dB", -12, 12, 0),
    P(mcTrim6, "Canale 6: livello", "Channel 6 trim", "dB", -12, 12, 0),
    P(mcTrim7, "Canale 7: livello", "Channel 7 trim", "dB", -12, 12, 0),
    P(mcTrim8, "Canale 8: livello", "Channel 8 trim", "dB", -12, 12, 0),
    P(mcTrim9, "Canale 9: livello", "Channel 9 trim", "dB", -12, 12, 0),
    P(mcTrim10, "Canale 10: livello", "Channel 10 trim", "dB", -12, 12, 0),
    P(mcTrim11, "Canale 11: livello", "Channel 11 trim", "dB", -12, 12, 0),
    P(mcTrim12, "Canale 12: livello", "Channel 12 trim", "dB", -12, 12, 0),
    P(mcLfe, "LFE (0 solo livello e limiter, 1 tutta la catena)", "LFE (0 trim and limiter only, 1 full chain)", "", 0, 1, 0),
    P(mcLink, "Dinamiche multicanale (0 per coppia, 1 tutti i canali)", "Multichannel dynamics link (0 per pair, 1 all)", "", 0, 1, 0),
    // 1.6: sezione d'ingresso da console (InputStage): neutra al default, nessun valore legacy
    P(inModel, "Ingresso: carattere del preamp (0 Clean, 1 Class A, 2 VCA, 3 Discrete op-amp, 4 Tube, 5 Vintage broadcast)",
      "Input preamp character (0 Clean, 1 Class A, 2 VCA, 3 Discrete op-amp, 4 Tube, 5 Vintage broadcast)", "", 0, 5, 0),
    P(inDrive, "Ingresso: drive del preamp", "Input preamp drive", "dB", 0, 24, 0),
    P(inPhaseL, "Ingresso: polarità L invertita", "Input polarity L inverted", "", 0, 1, 0),
    P(inPhaseR, "Ingresso: polarità R invertita", "Input polarity R inverted", "", 0, 1, 0),
    P(inHpf, "Ingresso: HPF (10 = spento)", "Input HPF (10 = off)", "Hz", 10, 400, 10),
    P(inHpfSlope, "Ingresso: pendenza HPF (0 12 dB/ott, 1 18 dB/ott)", "Input HPF slope (0 12 dB/oct, 1 18 dB/oct)", "", 0, 1, 0),
    P(inLpf, "Ingresso: LPF (20000 = spento)", "Input LPF (20000 = off)", "Hz", 4000, 20000, 20000),
    P(inMix, "Ingresso: mix del colore", "Input colour mix", "%", 0, 100, 100),
    // ---- 1.6: istanze 2 e 3 dei moduli facoltativi (docs/beta/ISTANZE.md). Solo in coda: gli id AU/VST3 precedenti
    // non cambiano. Posizioni nella catena, nell'ordine di inserimento di decodeChain (default = in fondo)
    P(deess2Pos, "De-esser 2: posizione nella catena", "De-esser 2 position", "", 0, 11, 11),
    P(trans2Pos, "Transienti 2: posizione nella catena", "Transient 2 position", "", 0, 12, 12),
    P(sat2Pos, "Saturazione 2: posizione nella catena", "Saturation 2 position", "", 0, 13, 13),
    P(clip2Pos, "Clipper 2: posizione nella catena", "Clipper 2 position", "", 0, 14, 14),
    P(glue2Pos, "Glue 2: posizione nella catena", "Glue 2 position", "", 0, 15, 15),
    P(peq2Pos, "EQ passivo 2: posizione nella catena", "Passive EQ 2 position", "", 0, 16, 16),
    P(color2Pos, "Color 2: posizione nella catena", "Color 2 position", "", 0, 17, 17),
    P(deess3Pos, "De-esser 3: posizione nella catena", "De-esser 3 position", "", 0, 18, 18),
    P(trans3Pos, "Transienti 3: posizione nella catena", "Transient 3 position", "", 0, 19, 19),
    P(sat3Pos, "Saturazione 3: posizione nella catena", "Saturation 3 position", "", 0, 20, 20),
    P(clip3Pos, "Clipper 3: posizione nella catena", "Clipper 3 position", "", 0, 21, 21),
    P(glue3Pos, "Glue 3: posizione nella catena", "Glue 3 position", "", 0, 22, 22),
    P(peq3Pos, "EQ passivo 3: posizione nella catena", "Passive EQ 3 position", "", 0, 23, 23),
    P(color3Pos, "Color 3: posizione nella catena", "Color 3 position", "", 0, 24, 24),
    P(deess2On, "De-esser 2 (0 fuori, 1 attivo, 2 spento)", "De-esser 2 (0 out, 1 on, 2 off)", "", 0, 2, 0),
    P(deess2Freq, "De-esser 2: frequenza", "De-esser 2 freq", "Hz", 3000, 12000, 6500),
    P(deess2Thr, "De-esser 2: soglia", "De-esser 2 threshold", "dB", -60, 0, -30),
    P(deess2Range, "De-esser 2: riduzione massima", "De-esser 2 range", "dB", 0, 12, 6),
    P(deess2Mode, "De-esser 2: modalità (0 mix completo, 1 voce sola)", "De-esser 2 mode (0 full mix, 1 solo vocal)", "", 0, 1, 0),
    P(deess2Sens, "De-esser 2: sensibilità", "De-esser 2 sensitivity", "%", 0, 100, 50),
    P(deess2Amount, "De-esser 2: quantità", "De-esser 2 amount", "%", 0, 100, 50),
    P(deess2Auto, "De-esser 2: soglia automatica", "De-esser 2 auto", "", 0, 1, 1),
    P(deess2Smooth, "De-esser 2: morbidezza", "De-esser 2 smooth", "%", 0, 100, 50),
    P(deess2Voiced, "De-esser 2: EQ parti sonore", "De-esser 2 voiced EQ", "dB", -6, 6, 0),
    P(deess2Out, "De-esser 2: uscita", "De-esser 2 output", "dB", -12, 12, 0),
    P(deess2Mix, "De-esser 2: mix", "De-esser 2 dry/wet", "%", 0, 100, 100),
    P(deess2Listen, "De-esser 2: ascolto (0 no, 1 parti sonore, 2 sibilanti)", "De-esser 2 listen (0 off, 1 voiced, 2 sibilants)", "", 0, 2, 0),
    P(deess2Algo, "De-esser 2: algoritmo (0 v2 della 1.5, 1 v3)", "De-esser 2 algorithm (0 v2 from 1.5, 1 v3)", "", 0, 1, 1),
    P(deess2Lookahead, "De-esser 2: anticipo", "De-esser 2 lookahead", "ms", 0, 5, 2),
    P(deess2BandLo, "De-esser 2: inizio banda delle sibilanti", "De-esser 2 sibilance band low", "Hz", 3000, 8000, 4500),
    P(deess2BandHi, "De-esser 2: fine banda delle sibilanti", "De-esser 2 sibilance band high", "Hz", 6000, 16000, 11000),
    P(trans2On, "Transienti 2 (0 fuori, 1 attivo, 2 spento)", "Transient 2 (0 out, 1 on, 2 off)", "", 0, 2, 0),
    P(trans2Attack, "Transienti 2: attacco", "Transient 2 attack", "%", -100, 100, 0),
    P(trans2Sustain, "Transienti 2: sustain", "Transient 2 sustain", "%", -100, 100, 0),
    P(trans2Pump, "Transienti 2: pump", "Transient 2 pump", "%", -100, 100, 0),
    P(trans2Speed, "Transienti 2: velocità", "Transient 2 speed", "%", 0, 100, 50),
    P(trans2Clip, "Transienti 2: clip a 0 dBFS", "Transient 2 clip", "", 0, 1, 0),
    P(trans2Mix, "Transienti 2: mix", "Transient 2 mix", "%", 0, 100, 100),
    P(sat2On, "Saturazione 2 (0 fuori, 1 attiva, 2 spenta)", "Saturation 2 (0 out, 1 on, 2 off)", "", 0, 2, 0),
    P(sat2Drive, "Saturazione 2: drive", "Saturation 2 drive", "dB", 0, 24, 3),
    P(sat2Mix, "Saturazione 2: mix", "Saturation 2 mix", "%", 0, 100, 100),
    P(sat2Type, "Saturazione 2: tipo (0 nastro, 1 valvola, 2 trasformatore, 3 console, 4 pentodo)", "Saturation 2 type (0 tape, 1 tube, 2 transformer, 3 console, 4 pentode)", "", 0, 4, 0),
    P(sat2Punish, "Saturazione 2: Punish (+12 dB)", "Saturation 2 punish (+12 dB)", "", 0, 1, 0),
    P(sat2LowCut, "Saturazione 2: taglio bassi", "Saturation 2 low cut", "Hz", 20, 1000, 20),
    P(sat2Thump, "Saturazione 2: thump", "Saturation 2 thump", "", 0, 1, 0),
    P(sat2Tone, "Saturazione 2: tono", "Saturation 2 tone", "%", -100, 100, 0),
    P(sat2HighCut, "Saturazione 2: taglio alti", "Saturation 2 high cut", "Hz", 1000, 20000, 20000),
    P(sat2Steep, "Saturazione 2: taglio alti ripido (24 dB/ott)", "Saturation 2 steep high cut", "", 0, 1, 0),
    P(sat2Out, "Saturazione 2: uscita", "Saturation 2 output", "dB", -24, 6, 0),
    P(sat2Auto, "Saturazione 2: guadagno automatico", "Saturation 2 auto gain", "", 0, 1, 1),
    P(sat2Focus, "Saturazione 2: focus (0 neutro, 1 tieni gli alti, 2 tieni i bassi)", "Saturation 2 focus (0 neutral, 1 keep high, 2 keep low)", "", 0, 2, 0),
    P(sat2FocusFreq, "Saturazione 2: frequenza del focus", "Saturation 2 focus freq", "Hz", 100, 2000, 400),
    P(clip2On, "Clipper 2 (0 fuori, 1 attivo, 2 spento)", "Clipper 2 (0 out, 1 on, 2 off)", "", 0, 2, 0),
    P(clip2Threshold, "Clipper 2: soglia", "Clipper 2 threshold", "dBFS", -12, 0, -1),
    P(clip2Knee, "Clipper 2: ginocchio", "Clipper 2 knee", "%", 0, 100, 40),
    P(clip2Type, "Clipper 2: carattere (0 Clean, 1 Analog)", "Clipper 2 character (0 clean, 1 analog)", "", 0, 1, 0),
    P(clip2Os, "Clipper 2: sovracampionamento (0 4x, 1 8x)", "Clipper 2 oversampling (0 4x, 1 8x)", "", 0, 1, 1),
    P(clip2Gain, "Clipper 2: guadagno", "Clipper 2 gain", "dB", 0, 18, 0),
    P(clip2Out, "Clipper 2: uscita", "Clipper 2 output", "dB", -18, 6, 0),
    P(glue2On, "Glue 2 (0 fuori, 1 attivo, 2 spento)", "Glue 2 (0 out, 1 on, 2 off)", "", 0, 2, 0),
    P(glue2Threshold, "Glue 2: soglia", "Glue 2 threshold", "dB", -40, 0, -12),
    P(glue2Ratio, "Glue 2: rapporto", "Glue 2 ratio", ":1", 1.2, 20, 2),
    P(glue2Attack, "Glue 2: attacco", "Glue 2 attack", "ms", 0.1, 100, 30),
    P(glue2Release, "Glue 2: rilascio", "Glue 2 release", "ms", 50, 1500, 300),
    P(glue2Auto, "Glue 2: rilascio automatico", "Glue 2 auto release", "", 0, 1, 1),
    P(glue2Hpf, "Glue 2: passa-alto del rivelatore", "Glue 2 sidechain HPF", "Hz", 0, 300, 60),
    P(glue2Mix, "Glue 2: mix", "Glue 2 mix", "%", 0, 100, 100),
    P(glue2Makeup, "Glue 2: guadagno", "Glue 2 makeup", "dB", -6, 12, 0),
    P(glue2Os, "Glue 2: sovracampionamento (0 no, 1 2x, 2 4x)", "Glue 2 oversampling (0 off, 1 2x, 2 4x)", "", 0, 2, 0),
    P(peq2On, "EQ passivo 2 (0 fuori, 1 attivo, 2 spento)", "Passive EQ 2 (0 out, 1 on, 2 off)", "", 0, 2, 0),
    P(peq2LfFreq, "EQ passivo 2: bassi frequenza", "Passive EQ 2 low freq", "Hz", 10, 550, 54),
    P(peq2LfBoost, "EQ passivo 2: bassi esaltazione", "Passive EQ 2 low boost", "dB", 0, 17, 0),
    P(peq2LcFreq, "EQ passivo 2: bassi taglio frequenza", "Passive EQ 2 low cut freq", "Hz", 30, 1200, 180),
    P(peq2LcCut, "EQ passivo 2: bassi taglio", "Passive EQ 2 low cut", "dB", 0, 22, 0),
    P(peq2McFreq, "EQ passivo 2: medi taglio frequenza", "Passive EQ 2 mid cut freq", "Hz", 1000, 8600, 2900),
    P(peq2McCut, "EQ passivo 2: medi taglio", "Passive EQ 2 mid cut", "dB", 0, 11.5, 0),
    P(peq2MbFreq, "EQ passivo 2: medi esaltazione frequenza", "Passive EQ 2 mid boost freq", "Hz", 220, 4800, 1800),
    P(peq2MbBoost, "EQ passivo 2: medi esaltazione", "Passive EQ 2 mid boost", "dB", 0, 10, 0),
    P(peq2HbFreq, "EQ passivo 2: alti esaltazione frequenza", "Passive EQ 2 high boost freq", "Hz", 3000, 20000, 12000),
    P(peq2HbBoost, "EQ passivo 2: alti esaltazione", "Passive EQ 2 high boost", "dB", 0, 12.5, 0),
    P(peq2HbQ, "EQ passivo 2: alti larghezza (0,1 stretta, 1 larga)", "Passive EQ 2 high bandwidth (0.1 sharp, 1 broad)", "", 0.1, 1, 0.45),
    P(peq2HcFreq, "EQ passivo 2: alti taglio frequenza", "Passive EQ 2 high cut freq", "Hz", 580, 19500, 7800),
    P(peq2HcCut, "EQ passivo 2: alti taglio", "Passive EQ 2 high cut", "dB", 0, 14.5, 0),
    P(peq2Out, "EQ passivo 2: uscita", "Passive EQ 2 output", "dB", -12, 6, 0),
    P(peq2Mode, "EQ passivo 2: modo (0 Stereo, 1 Dual mono)", "Passive EQ 2 mode (0 stereo, 1 dual mono)", "", 0, 1, 0),
    P(peq2LmFreq, "EQ passivo 2: medio-bassi frequenza", "Passive EQ 2 low-mid freq", "Hz", 100, 1000, 300),
    P(peq2LmBoost, "EQ passivo 2: medio-bassi esaltazione", "Passive EQ 2 low-mid boost", "dB", 0, 10, 0),
    P(peq2LmCut, "EQ passivo 2: medio-bassi taglio", "Passive EQ 2 low-mid cut", "dB", 0, 12, 0),
    P(peq2LmQ, "EQ passivo 2: medio-bassi larghezza (0,1 stretta, 1 larga)", "Passive EQ 2 low-mid bandwidth (0.1 sharp, 1 broad)", "", 0.1, 1, 0.5),
    P(peq2HmFreq, "EQ passivo 2: medio-alti frequenza", "Passive EQ 2 high-mid freq", "Hz", 2000, 10000, 4500),
    P(peq2HmBoost, "EQ passivo 2: medio-alti esaltazione", "Passive EQ 2 high-mid boost", "dB", 0, 10, 0),
    P(peq2HmCut, "EQ passivo 2: medio-alti taglio", "Passive EQ 2 high-mid cut", "dB", 0, 12, 0),
    P(peq2HmQ, "EQ passivo 2: medio-alti larghezza (0,1 stretta, 1 larga)", "Passive EQ 2 high-mid bandwidth (0.1 sharp, 1 broad)", "", 0.1, 1, 0.5),
    P(peq2RLink, "EQ passivo 2: destro collegato al sinistro", "Passive EQ 2 right linked to left", "", 0, 1, 1),
    P(peq2RLfFreq, "EQ passivo 2 R: bassi frequenza", "Passive EQ 2 R low freq", "Hz", 10, 550, 54),
    P(peq2RLfBoost, "EQ passivo 2 R: bassi esaltazione", "Passive EQ 2 R low boost", "dB", 0, 17, 0),
    P(peq2RLcFreq, "EQ passivo 2 R: bassi taglio frequenza", "Passive EQ 2 R low cut freq", "Hz", 30, 1200, 180),
    P(peq2RLcCut, "EQ passivo 2 R: bassi taglio", "Passive EQ 2 R low cut", "dB", 0, 22, 0),
    P(peq2RLmFreq, "EQ passivo 2 R: medio-bassi frequenza", "Passive EQ 2 R low-mid freq", "Hz", 100, 1000, 300),
    P(peq2RLmBoost, "EQ passivo 2 R: medio-bassi esaltazione", "Passive EQ 2 R low-mid boost", "dB", 0, 10, 0),
    P(peq2RLmCut, "EQ passivo 2 R: medio-bassi taglio", "Passive EQ 2 R low-mid cut", "dB", 0, 12, 0),
    P(peq2RLmQ, "EQ passivo 2 R: medio-bassi larghezza", "Passive EQ 2 R low-mid bandwidth", "", 0.1, 1, 0.5),
    P(peq2RMcFreq, "EQ passivo 2 R: medi taglio frequenza", "Passive EQ 2 R mid cut freq", "Hz", 1000, 8600, 2900),
    P(peq2RMcCut, "EQ passivo 2 R: medi taglio", "Passive EQ 2 R mid cut", "dB", 0, 11.5, 0),
    P(peq2RMbFreq, "EQ passivo 2 R: medi esaltazione frequenza", "Passive EQ 2 R mid boost freq", "Hz", 220, 4800, 1800),
    P(peq2RMbBoost, "EQ passivo 2 R: medi esaltazione", "Passive EQ 2 R mid boost", "dB", 0, 10, 0),
    P(peq2RHmFreq, "EQ passivo 2 R: medio-alti frequenza", "Passive EQ 2 R high-mid freq", "Hz", 2000, 10000, 4500),
    P(peq2RHmBoost, "EQ passivo 2 R: medio-alti esaltazione", "Passive EQ 2 R high-mid boost", "dB", 0, 10, 0),
    P(peq2RHmCut, "EQ passivo 2 R: medio-alti taglio", "Passive EQ 2 R high-mid cut", "dB", 0, 12, 0),
    P(peq2RHmQ, "EQ passivo 2 R: medio-alti larghezza", "Passive EQ 2 R high-mid bandwidth", "", 0.1, 1, 0.5),
    P(peq2RHbFreq, "EQ passivo 2 R: alti esaltazione frequenza", "Passive EQ 2 R high boost freq", "Hz", 3000, 20000, 12000),
    P(peq2RHbBoost, "EQ passivo 2 R: alti esaltazione", "Passive EQ 2 R high boost", "dB", 0, 12.5, 0),
    P(peq2RHbQ, "EQ passivo 2 R: alti larghezza", "Passive EQ 2 R high bandwidth", "", 0.1, 1, 0.45),
    P(peq2RHcFreq, "EQ passivo 2 R: alti taglio frequenza", "Passive EQ 2 R high cut freq", "Hz", 580, 19500, 7800),
    P(peq2RHcCut, "EQ passivo 2 R: alti taglio", "Passive EQ 2 R high cut", "dB", 0, 14.5, 0),
    P(peq2ROut, "EQ passivo 2 R: uscita", "Passive EQ 2 R output", "dB", -12, 6, 0),
    P(color2On, "Color 2 (0 fuori, 1 attivo, 2 spento)", "Color 2 (0 out, 1 on, 2 off)", "", 0, 2, 0),
    P(color2Threshold, "Color 2: soglia", "Color 2 threshold", "dB", -40, 0, -18),
    P(color2Ratio, "Color 2: rapporto", "Color 2 ratio", ":1", 1.2, 10, 2),
    P(color2Attack, "Color 2: attacco", "Color 2 attack", "ms", 0.1, 100, 10),
    P(color2Release, "Color 2: rilascio", "Color 2 release", "ms", 50, 2000, 300),
    P(color2Auto, "Color 2: rilascio automatico", "Color 2 auto release", "", 0, 1, 1),
    P(color2Hpf, "Color 2: passa-alto del rivelatore", "Color 2 sidechain HPF", "Hz", 20, 300, 90),
    P(color2Drive, "Color 2: colore", "Color 2 drive", "%", 0, 100, 30),
    P(color2Mix, "Color 2: mix", "Color 2 mix", "%", 0, 100, 100),
    P(color2Makeup, "Color 2: guadagno", "Color 2 makeup", "dB", -6, 12, 0),
    P(color2Ms, "Color 2: modalità (0 stereo, 1 M/S)", "Color 2 mode (0 stereo, 1 M/S)", "", 0, 1, 0),
    P(deess3On, "De-esser 3 (0 fuori, 1 attivo, 2 spento)", "De-esser 3 (0 out, 1 on, 2 off)", "", 0, 2, 0),
    P(deess3Freq, "De-esser 3: frequenza", "De-esser 3 freq", "Hz", 3000, 12000, 6500),
    P(deess3Thr, "De-esser 3: soglia", "De-esser 3 threshold", "dB", -60, 0, -30),
    P(deess3Range, "De-esser 3: riduzione massima", "De-esser 3 range", "dB", 0, 12, 6),
    P(deess3Mode, "De-esser 3: modalità (0 mix completo, 1 voce sola)", "De-esser 3 mode (0 full mix, 1 solo vocal)", "", 0, 1, 0),
    P(deess3Sens, "De-esser 3: sensibilità", "De-esser 3 sensitivity", "%", 0, 100, 50),
    P(deess3Amount, "De-esser 3: quantità", "De-esser 3 amount", "%", 0, 100, 50),
    P(deess3Auto, "De-esser 3: soglia automatica", "De-esser 3 auto", "", 0, 1, 1),
    P(deess3Smooth, "De-esser 3: morbidezza", "De-esser 3 smooth", "%", 0, 100, 50),
    P(deess3Voiced, "De-esser 3: EQ parti sonore", "De-esser 3 voiced EQ", "dB", -6, 6, 0),
    P(deess3Out, "De-esser 3: uscita", "De-esser 3 output", "dB", -12, 12, 0),
    P(deess3Mix, "De-esser 3: mix", "De-esser 3 dry/wet", "%", 0, 100, 100),
    P(deess3Listen, "De-esser 3: ascolto (0 no, 1 parti sonore, 2 sibilanti)", "De-esser 3 listen (0 off, 1 voiced, 2 sibilants)", "", 0, 2, 0),
    P(deess3Algo, "De-esser 3: algoritmo (0 v2 della 1.5, 1 v3)", "De-esser 3 algorithm (0 v2 from 1.5, 1 v3)", "", 0, 1, 1),
    P(deess3Lookahead, "De-esser 3: anticipo", "De-esser 3 lookahead", "ms", 0, 5, 2),
    P(deess3BandLo, "De-esser 3: inizio banda delle sibilanti", "De-esser 3 sibilance band low", "Hz", 3000, 8000, 4500),
    P(deess3BandHi, "De-esser 3: fine banda delle sibilanti", "De-esser 3 sibilance band high", "Hz", 6000, 16000, 11000),
    P(trans3On, "Transienti 3 (0 fuori, 1 attivo, 2 spento)", "Transient 3 (0 out, 1 on, 2 off)", "", 0, 2, 0),
    P(trans3Attack, "Transienti 3: attacco", "Transient 3 attack", "%", -100, 100, 0),
    P(trans3Sustain, "Transienti 3: sustain", "Transient 3 sustain", "%", -100, 100, 0),
    P(trans3Pump, "Transienti 3: pump", "Transient 3 pump", "%", -100, 100, 0),
    P(trans3Speed, "Transienti 3: velocità", "Transient 3 speed", "%", 0, 100, 50),
    P(trans3Clip, "Transienti 3: clip a 0 dBFS", "Transient 3 clip", "", 0, 1, 0),
    P(trans3Mix, "Transienti 3: mix", "Transient 3 mix", "%", 0, 100, 100),
    P(sat3On, "Saturazione 3 (0 fuori, 1 attiva, 2 spenta)", "Saturation 3 (0 out, 1 on, 2 off)", "", 0, 2, 0),
    P(sat3Drive, "Saturazione 3: drive", "Saturation 3 drive", "dB", 0, 24, 3),
    P(sat3Mix, "Saturazione 3: mix", "Saturation 3 mix", "%", 0, 100, 100),
    P(sat3Type, "Saturazione 3: tipo (0 nastro, 1 valvola, 2 trasformatore, 3 console, 4 pentodo)", "Saturation 3 type (0 tape, 1 tube, 2 transformer, 3 console, 4 pentode)", "", 0, 4, 0),
    P(sat3Punish, "Saturazione 3: Punish (+12 dB)", "Saturation 3 punish (+12 dB)", "", 0, 1, 0),
    P(sat3LowCut, "Saturazione 3: taglio bassi", "Saturation 3 low cut", "Hz", 20, 1000, 20),
    P(sat3Thump, "Saturazione 3: thump", "Saturation 3 thump", "", 0, 1, 0),
    P(sat3Tone, "Saturazione 3: tono", "Saturation 3 tone", "%", -100, 100, 0),
    P(sat3HighCut, "Saturazione 3: taglio alti", "Saturation 3 high cut", "Hz", 1000, 20000, 20000),
    P(sat3Steep, "Saturazione 3: taglio alti ripido (24 dB/ott)", "Saturation 3 steep high cut", "", 0, 1, 0),
    P(sat3Out, "Saturazione 3: uscita", "Saturation 3 output", "dB", -24, 6, 0),
    P(sat3Auto, "Saturazione 3: guadagno automatico", "Saturation 3 auto gain", "", 0, 1, 1),
    P(sat3Focus, "Saturazione 3: focus (0 neutro, 1 tieni gli alti, 2 tieni i bassi)", "Saturation 3 focus (0 neutral, 1 keep high, 2 keep low)", "", 0, 2, 0),
    P(sat3FocusFreq, "Saturazione 3: frequenza del focus", "Saturation 3 focus freq", "Hz", 100, 2000, 400),
    P(clip3On, "Clipper 3 (0 fuori, 1 attivo, 2 spento)", "Clipper 3 (0 out, 1 on, 2 off)", "", 0, 2, 0),
    P(clip3Threshold, "Clipper 3: soglia", "Clipper 3 threshold", "dBFS", -12, 0, -1),
    P(clip3Knee, "Clipper 3: ginocchio", "Clipper 3 knee", "%", 0, 100, 40),
    P(clip3Type, "Clipper 3: carattere (0 Clean, 1 Analog)", "Clipper 3 character (0 clean, 1 analog)", "", 0, 1, 0),
    P(clip3Os, "Clipper 3: sovracampionamento (0 4x, 1 8x)", "Clipper 3 oversampling (0 4x, 1 8x)", "", 0, 1, 1),
    P(clip3Gain, "Clipper 3: guadagno", "Clipper 3 gain", "dB", 0, 18, 0),
    P(clip3Out, "Clipper 3: uscita", "Clipper 3 output", "dB", -18, 6, 0),
    P(glue3On, "Glue 3 (0 fuori, 1 attivo, 2 spento)", "Glue 3 (0 out, 1 on, 2 off)", "", 0, 2, 0),
    P(glue3Threshold, "Glue 3: soglia", "Glue 3 threshold", "dB", -40, 0, -12),
    P(glue3Ratio, "Glue 3: rapporto", "Glue 3 ratio", ":1", 1.2, 20, 2),
    P(glue3Attack, "Glue 3: attacco", "Glue 3 attack", "ms", 0.1, 100, 30),
    P(glue3Release, "Glue 3: rilascio", "Glue 3 release", "ms", 50, 1500, 300),
    P(glue3Auto, "Glue 3: rilascio automatico", "Glue 3 auto release", "", 0, 1, 1),
    P(glue3Hpf, "Glue 3: passa-alto del rivelatore", "Glue 3 sidechain HPF", "Hz", 0, 300, 60),
    P(glue3Mix, "Glue 3: mix", "Glue 3 mix", "%", 0, 100, 100),
    P(glue3Makeup, "Glue 3: guadagno", "Glue 3 makeup", "dB", -6, 12, 0),
    P(glue3Os, "Glue 3: sovracampionamento (0 no, 1 2x, 2 4x)", "Glue 3 oversampling (0 off, 1 2x, 2 4x)", "", 0, 2, 0),
    P(peq3On, "EQ passivo 3 (0 fuori, 1 attivo, 2 spento)", "Passive EQ 3 (0 out, 1 on, 2 off)", "", 0, 2, 0),
    P(peq3LfFreq, "EQ passivo 3: bassi frequenza", "Passive EQ 3 low freq", "Hz", 10, 550, 54),
    P(peq3LfBoost, "EQ passivo 3: bassi esaltazione", "Passive EQ 3 low boost", "dB", 0, 17, 0),
    P(peq3LcFreq, "EQ passivo 3: bassi taglio frequenza", "Passive EQ 3 low cut freq", "Hz", 30, 1200, 180),
    P(peq3LcCut, "EQ passivo 3: bassi taglio", "Passive EQ 3 low cut", "dB", 0, 22, 0),
    P(peq3McFreq, "EQ passivo 3: medi taglio frequenza", "Passive EQ 3 mid cut freq", "Hz", 1000, 8600, 2900),
    P(peq3McCut, "EQ passivo 3: medi taglio", "Passive EQ 3 mid cut", "dB", 0, 11.5, 0),
    P(peq3MbFreq, "EQ passivo 3: medi esaltazione frequenza", "Passive EQ 3 mid boost freq", "Hz", 220, 4800, 1800),
    P(peq3MbBoost, "EQ passivo 3: medi esaltazione", "Passive EQ 3 mid boost", "dB", 0, 10, 0),
    P(peq3HbFreq, "EQ passivo 3: alti esaltazione frequenza", "Passive EQ 3 high boost freq", "Hz", 3000, 20000, 12000),
    P(peq3HbBoost, "EQ passivo 3: alti esaltazione", "Passive EQ 3 high boost", "dB", 0, 12.5, 0),
    P(peq3HbQ, "EQ passivo 3: alti larghezza (0,1 stretta, 1 larga)", "Passive EQ 3 high bandwidth (0.1 sharp, 1 broad)", "", 0.1, 1, 0.45),
    P(peq3HcFreq, "EQ passivo 3: alti taglio frequenza", "Passive EQ 3 high cut freq", "Hz", 580, 19500, 7800),
    P(peq3HcCut, "EQ passivo 3: alti taglio", "Passive EQ 3 high cut", "dB", 0, 14.5, 0),
    P(peq3Out, "EQ passivo 3: uscita", "Passive EQ 3 output", "dB", -12, 6, 0),
    P(peq3Mode, "EQ passivo 3: modo (0 Stereo, 1 Dual mono)", "Passive EQ 3 mode (0 stereo, 1 dual mono)", "", 0, 1, 0),
    P(peq3LmFreq, "EQ passivo 3: medio-bassi frequenza", "Passive EQ 3 low-mid freq", "Hz", 100, 1000, 300),
    P(peq3LmBoost, "EQ passivo 3: medio-bassi esaltazione", "Passive EQ 3 low-mid boost", "dB", 0, 10, 0),
    P(peq3LmCut, "EQ passivo 3: medio-bassi taglio", "Passive EQ 3 low-mid cut", "dB", 0, 12, 0),
    P(peq3LmQ, "EQ passivo 3: medio-bassi larghezza (0,1 stretta, 1 larga)", "Passive EQ 3 low-mid bandwidth (0.1 sharp, 1 broad)", "", 0.1, 1, 0.5),
    P(peq3HmFreq, "EQ passivo 3: medio-alti frequenza", "Passive EQ 3 high-mid freq", "Hz", 2000, 10000, 4500),
    P(peq3HmBoost, "EQ passivo 3: medio-alti esaltazione", "Passive EQ 3 high-mid boost", "dB", 0, 10, 0),
    P(peq3HmCut, "EQ passivo 3: medio-alti taglio", "Passive EQ 3 high-mid cut", "dB", 0, 12, 0),
    P(peq3HmQ, "EQ passivo 3: medio-alti larghezza (0,1 stretta, 1 larga)", "Passive EQ 3 high-mid bandwidth (0.1 sharp, 1 broad)", "", 0.1, 1, 0.5),
    P(peq3RLink, "EQ passivo 3: destro collegato al sinistro", "Passive EQ 3 right linked to left", "", 0, 1, 1),
    P(peq3RLfFreq, "EQ passivo 3 R: bassi frequenza", "Passive EQ 3 R low freq", "Hz", 10, 550, 54),
    P(peq3RLfBoost, "EQ passivo 3 R: bassi esaltazione", "Passive EQ 3 R low boost", "dB", 0, 17, 0),
    P(peq3RLcFreq, "EQ passivo 3 R: bassi taglio frequenza", "Passive EQ 3 R low cut freq", "Hz", 30, 1200, 180),
    P(peq3RLcCut, "EQ passivo 3 R: bassi taglio", "Passive EQ 3 R low cut", "dB", 0, 22, 0),
    P(peq3RLmFreq, "EQ passivo 3 R: medio-bassi frequenza", "Passive EQ 3 R low-mid freq", "Hz", 100, 1000, 300),
    P(peq3RLmBoost, "EQ passivo 3 R: medio-bassi esaltazione", "Passive EQ 3 R low-mid boost", "dB", 0, 10, 0),
    P(peq3RLmCut, "EQ passivo 3 R: medio-bassi taglio", "Passive EQ 3 R low-mid cut", "dB", 0, 12, 0),
    P(peq3RLmQ, "EQ passivo 3 R: medio-bassi larghezza", "Passive EQ 3 R low-mid bandwidth", "", 0.1, 1, 0.5),
    P(peq3RMcFreq, "EQ passivo 3 R: medi taglio frequenza", "Passive EQ 3 R mid cut freq", "Hz", 1000, 8600, 2900),
    P(peq3RMcCut, "EQ passivo 3 R: medi taglio", "Passive EQ 3 R mid cut", "dB", 0, 11.5, 0),
    P(peq3RMbFreq, "EQ passivo 3 R: medi esaltazione frequenza", "Passive EQ 3 R mid boost freq", "Hz", 220, 4800, 1800),
    P(peq3RMbBoost, "EQ passivo 3 R: medi esaltazione", "Passive EQ 3 R mid boost", "dB", 0, 10, 0),
    P(peq3RHmFreq, "EQ passivo 3 R: medio-alti frequenza", "Passive EQ 3 R high-mid freq", "Hz", 2000, 10000, 4500),
    P(peq3RHmBoost, "EQ passivo 3 R: medio-alti esaltazione", "Passive EQ 3 R high-mid boost", "dB", 0, 10, 0),
    P(peq3RHmCut, "EQ passivo 3 R: medio-alti taglio", "Passive EQ 3 R high-mid cut", "dB", 0, 12, 0),
    P(peq3RHmQ, "EQ passivo 3 R: medio-alti larghezza", "Passive EQ 3 R high-mid bandwidth", "", 0.1, 1, 0.5),
    P(peq3RHbFreq, "EQ passivo 3 R: alti esaltazione frequenza", "Passive EQ 3 R high boost freq", "Hz", 3000, 20000, 12000),
    P(peq3RHbBoost, "EQ passivo 3 R: alti esaltazione", "Passive EQ 3 R high boost", "dB", 0, 12.5, 0),
    P(peq3RHbQ, "EQ passivo 3 R: alti larghezza", "Passive EQ 3 R high bandwidth", "", 0.1, 1, 0.45),
    P(peq3RHcFreq, "EQ passivo 3 R: alti taglio frequenza", "Passive EQ 3 R high cut freq", "Hz", 580, 19500, 7800),
    P(peq3RHcCut, "EQ passivo 3 R: alti taglio", "Passive EQ 3 R high cut", "dB", 0, 14.5, 0),
    P(peq3ROut, "EQ passivo 3 R: uscita", "Passive EQ 3 R output", "dB", -12, 6, 0),
    P(color3On, "Color 3 (0 fuori, 1 attivo, 2 spento)", "Color 3 (0 out, 1 on, 2 off)", "", 0, 2, 0),
    P(color3Threshold, "Color 3: soglia", "Color 3 threshold", "dB", -40, 0, -18),
    P(color3Ratio, "Color 3: rapporto", "Color 3 ratio", ":1", 1.2, 10, 2),
    P(color3Attack, "Color 3: attacco", "Color 3 attack", "ms", 0.1, 100, 10),
    P(color3Release, "Color 3: rilascio", "Color 3 release", "ms", 50, 2000, 300),
    P(color3Auto, "Color 3: rilascio automatico", "Color 3 auto release", "", 0, 1, 1),
    P(color3Hpf, "Color 3: passa-alto del rivelatore", "Color 3 sidechain HPF", "Hz", 20, 300, 90),
    P(color3Drive, "Color 3: colore", "Color 3 drive", "%", 0, 100, 30),
    P(color3Mix, "Color 3: mix", "Color 3 mix", "%", 0, 100, 100),
    P(color3Makeup, "Color 3: guadagno", "Color 3 makeup", "dB", -6, 12, 0),
    P(color3Ms, "Color 3: modalità (0 stereo, 1 M/S)", "Color 3 mode (0 stereo, 1 M/S)", "", 0, 1, 0),
};

// 1.6: chiavi assenti negli stati vecchi che devono riprodurre il comportamento di allora
static const LegacyDefault kLegacy[] = {
    {"deessAlgo", 0, 2},  // gli stati 1.0-1.5 con il de-esser acceso devono suonare come prima (v2)
};

const LegacyDefault* legacyDefaults(size_t& count) {
    count = sizeof(kLegacy) / sizeof(kLegacy[0]);
    return kLegacy;
}

double missingParamValue(const ParamInfo& info, int stateVersion) {
    for (const auto& l : kLegacy)
        if (stateVersion < l.since && std::string(l.id) == info.id) return l.legacy;
    return info.def;
}

std::string legacyDefaultsJson() {
    std::string s = "[";
    char b[160];
    for (size_t i = 0; i < sizeof(kLegacy) / sizeof(kLegacy[0]); ++i) {
        std::snprintf(b, sizeof b, "%s{\"id\":\"%s\",\"legacy\":%g,\"since\":%d}", i ? "," : "", kLegacy[i].id,
                      kLegacy[i].legacy, kLegacy[i].since);
        s += b;
    }
    return s + "]";
}
#undef P

// Permutazione dei primi 8 moduli (codice di Lehmer, 0..40319), come nella 1.2
static void decode8(long c, int* order) {
    int pool[8];
    for (int i = 0; i < 8; ++i) pool[i] = i;
    int left = 8;
    long fact = 5040;  // 7!
    for (int i = 0; i < 8; ++i) {
        long k = fact ? c / fact : 0;
        if (fact) c %= fact;
        order[i] = pool[k];
        for (int j = int(k); j < left - 1; ++j) pool[j] = pool[j + 1];
        --left;
        if (left > 1) fact /= left;
    }
}
static long encode8(const int* order) {
    bool used[8] = {};
    long code = 0, fact = 5040;
    for (int i = 0; i < 8; ++i) {
        int o = order[i], k = 0;
        if (o < 0 || o >= 8 || used[o]) return -1;
        for (int j = 0; j < o; ++j) if (!used[j]) ++k;
        used[o] = true;
        code += k * fact;
        if (7 - i > 0) fact /= (7 - i);
    }
    return code;
}

void decodeOrder(double code, int* order) {
    long c = std::lround(clampd(code, 0, kMaxChainOrder));
    long fromEnd = c / 40320;  // posizione del Glue contata dalla fine (0 = ultimo)
    int o8[8];
    decode8(c % 40320, o8);
    int at = 8 - int(fromEnd), j = 0;
    for (int i = 0; i < kLegacyModCount; ++i) order[i] = (i == at) ? int(ModGlue) : o8[j++];
}

double encodeOrder(const int* order) {
    int o8[8], j = 0, at = -1;
    for (int i = 0; i < kLegacyModCount; ++i) {
        if (order[i] == ModGlue) { if (at >= 0) return 0; at = i; }
        else if (j < 8) o8[j++] = order[i];
        else return 0;
    }
    long c8 = encode8(o8);
    if (at < 0 || c8 < 0) return 0;
    return double(c8 + 40320L * (8 - at));
}

void decodeOrder(double code, double peqPos, double colorPos, int* order) {
    int o9[kLegacyModCount];
    decodeOrder(code, o9);
    int tmp[kBaseModCount], n = 0;
    int pp = int(std::lround(clampd(peqPos, 0, kLegacyModCount)));
    for (int i = 0; i <= kLegacyModCount; ++i) {
        if (i == pp) tmp[n++] = ModPeq;
        if (i < kLegacyModCount) tmp[n++] = o9[i];
    }
    int cp = int(std::lround(clampd(colorPos, 0, kLegacyModCount + 1)));
    n = 0;
    for (int i = 0; i <= kLegacyModCount + 1; ++i) {
        if (i == cp) order[n++] = ModColor;
        if (i < kLegacyModCount + 1) order[n++] = tmp[i];
    }
}

bool encodeChain(const int* order, double& code, double& peqPos, double& colorPos) {
    bool seen[kBaseModCount] = {};
    for (int i = 0; i < kBaseModCount; ++i) {
        if (order[i] < 0 || order[i] >= kBaseModCount || seen[order[i]]) return false;
        seen[order[i]] = true;
    }
    int o10[kBaseModCount], o9[kBaseModCount], n10 = 0, n9 = 0;
    for (int i = 0; i < kBaseModCount; ++i) {
        if (order[i] == ModColor) colorPos = i;
        else o10[n10++] = order[i];
    }
    for (int i = 0; i < n10; ++i) {
        if (o10[i] == ModPeq) peqPos = i;
        else o9[n9++] = o10[i];
    }
    code = encodeOrder(o9);
    return true;
}

// ---------- 1.6: istanze 2 e 3 dei moduli facoltativi
static const char* const kPrefix[kDupModules] = {"deess", "trans", "sat", "clip", "glue", "peq", "color"};
const char* modulePrefix(int kind) { return kind >= 0 && kind < kDupModules ? kPrefix[kind] : ""; }

namespace {
// Coppie (campo dell'istanza 1, campo dell'istanza m) ricavate dagli id della tabella: deess2Freq <-> deessFreq.
struct InstanceMap {
    std::vector<std::pair<double Params::*, double Params::*>> fields[kExtraModCount];
    double Params::* pos[kExtraModCount] = {};
    double Params::* on[ModCount] = {};
};
const InstanceMap& instanceMap() {
    static const InstanceMap map = [] {
        InstanceMap m;
        for (int k = 0; k < kDupModules; ++k) {
            const ParamInfo* base = findParam(std::string(kPrefix[k]) + "On");
            m.on[k == 0 ? ModDeess : k == 1 ? ModTrans : k == 2 ? ModSat : k == 3 ? ModClip : k == 4 ? ModGlue : k == 5 ? ModPeq : ModColor] = base->field;
        }
        for (const auto& info : kTable) {
            const std::string id = info.id;
            for (int k = 0; k < kDupModules; ++k) {
                const std::string pre = kPrefix[k];
                if (id.size() <= pre.size() + 1 || id.compare(0, pre.size(), pre) != 0) continue;
                const char d = id[pre.size()];
                if (d != '2' && d != '3') continue;
                const int e = extraModule(k, d - '0') - kBaseModCount;
                const std::string rest = id.substr(pre.size() + 1);
                if (rest == "Pos") { m.pos[e] = info.field; continue; }
                const ParamInfo* one = findParam(pre + rest);
                if (!one) continue;  // non succede: provato in engine_test
                m.fields[e].push_back({one->field, info.field});
                if (rest == "On") m.on[kBaseModCount + e] = info.field;
            }
        }
        return m;
    }();
    return map;
}
}  // namespace

double Params::* extraPosField(int k) { return k >= 0 && k < kExtraModCount ? instanceMap().pos[k] : nullptr; }
double Params::* instanceOnField(int m) { return m >= 0 && m < ModCount ? instanceMap().on[m] : nullptr; }

bool moduleInChain(const Params& p, int m) {
    double Params::* f = instanceOnField(m);
    return !f || std::lround(p.*f) != 0;
}

void applyInstance(const Params& p, int m, Params& q) {
    if (!isExtraModule(m)) return;
    for (const auto& f : instanceMap().fields[m - kBaseModCount]) q.*(f.first) = p.*(f.second);
}

void removeExtraInstances(Params& p) {
    for (int m = kBaseModCount; m < ModCount; ++m) p.*(instanceOnField(m)) = 0;
}

void decodeChain(const Params& p, int* order) {
    decodeOrder(p.chainOrder, p.peqPos, p.colorPos, order);
    int n = kBaseModCount;
    for (int k = 0; k < kExtraModCount; ++k, ++n) {
        const int at = int(std::lround(clampd(p.*(extraPosField(k)), 0, n)));
        for (int i = n; i > at; --i) order[i] = order[i - 1];
        order[at] = kBaseModCount + k;
    }
}

bool encodeChain(const int* order, Params& p) {
    bool seen[ModCount] = {};
    for (int i = 0; i < ModCount; ++i) {
        if (order[i] < 0 || order[i] >= ModCount || seen[order[i]]) return false;
        seen[order[i]] = true;
    }
    int o[ModCount], n = ModCount;
    for (int i = 0; i < ModCount; ++i) o[i] = order[i];
    for (int k = kExtraModCount - 1; k >= 0; --k) {
        int at = 0;
        while (o[at] != kBaseModCount + k) ++at;
        p.*(extraPosField(k)) = at;
        for (int i = at; i < n - 1; ++i) o[i] = o[i + 1];
        --n;
    }
    return encodeChain(o, p.chainOrder, p.peqPos, p.colorPos);
}

const ParamInfo* paramTable(size_t& count) {
    count = sizeof(kTable) / sizeof(kTable[0]);
    return kTable;
}

const ParamInfo* findParam(const std::string& id) {
    for (const auto& p : kTable) if (id == p.id) return &p;
    return nullptr;
}

bool setParam(Params& p, const std::string& id, double value) {
    const ParamInfo* info = findParam(id);
    if (!info || !std::isfinite(value)) return false;
    p.*(info->field) = clampd(value, info->min, info->max);
    return true;
}

void clampParams(Params& p) {
    for (const auto& i : kTable) {
        double& v = p.*(i.field);
        v = std::isfinite(v) ? clampd(v, i.min, i.max) : i.def;
    }
    if (p.xoverHigh < p.xoverLow * 2) p.xoverHigh = std::min(12000.0, p.xoverLow * 2);
}

std::string paramsToJson(const Params& p) {
    JsonWriter w;
    w.begin();
    for (const auto& i : kTable) w.num(i.id, p.*(i.field));
    w.end();
    return w.str();
}

std::string paramTableJson() {
    std::string s = "[\n";
    for (size_t k = 0; k < sizeof(kTable) / sizeof(kTable[0]); ++k) {
        const auto& i = kTable[k];
        char buf[512];
        std::snprintf(buf, sizeof buf,
                      "  {\"id\": \"%s\", \"it\": \"%s\", \"en\": \"%s\", \"unit\": \"%s\", \"min\": %g, \"max\": %g, \"default\": %g}%s\n",
                      i.id, i.labelIt, i.labelEn, i.unit, i.min, i.max, i.def,
                      k + 1 < sizeof(kTable) / sizeof(kTable[0]) ? "," : "");
        s += buf;
    }
    return s + "]\n";
}

bool paramsFromJson(const std::string& json, Params& p, std::string& err) {
    size_t i = json.find('{');
    if (i == std::string::npos) { err = "missing '{'"; return false; }
    ++i;
    auto skip = [&] { while (i < json.size() && std::isspace((unsigned char)json[i])) ++i; };
    for (;;) {
        skip();
        if (i >= json.size()) { err = "incomplete JSON"; return false; }
        if (json[i] == '}') return true;
        if (json[i] == ',') { ++i; continue; }
        if (json[i] != '"') { err = "expected a key"; return false; }
        size_t e = json.find('"', i + 1);
        if (e == std::string::npos) { err = "unterminated key"; return false; }
        std::string key = json.substr(i + 1, e - i - 1);
        i = e + 1;
        skip();
        if (i >= json.size() || json[i] != ':') { err = "expected a colon after " + key; return false; }
        ++i;
        skip();
        const char* start = json.c_str() + i;
        char* end = nullptr;
        double v = std::strtod(start, &end);
        if (end == start) {  // valore non numerico: lo salta
            while (i < json.size() && json[i] != ',' && json[i] != '}') ++i;
            continue;
        }
        i += size_t(end - start);
        setParam(p, key, v);
    }
}

}  // namespace precision
