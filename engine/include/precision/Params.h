// FCP PRECISION - parametri della catena di mastering. Una sola tabella serve CLI, app e plugin.
#pragma once
#include <cstddef>
#include <string>

namespace precision {

struct Params {
    double inputGain = 0;  // dB

    // Equalizzatore: passa-alto, mensola bassa, due campane, mensola alta
    double eqOn = 1;
    double hpfFreq = 20;  // 0 = spento
    double lowShelfFreq = 100, lowShelfGain = 0;
    double lowMidFreq = 300, lowMidGain = 0, lowMidQ = 0.8;
    double highMidFreq = 3500, highMidGain = 0, highMidQ = 0.8;
    double highShelfFreq = 10000, highShelfGain = 0;

    // Compressore multibanda a 3 bande (incroci Linkwitz-Riley 24 dB/ott)
    double compOn = 1;
    double xoverLow = 150, xoverHigh = 3000;
    double lowThreshold = -18, lowRatio = 1.5, lowAttack = 50, lowRelease = 300, lowMakeup = 0;  // 1.5: bassi piu' lenti (808)
    double midThreshold = -18, midRatio = 1.5, midAttack = 15, midRelease = 120, midMakeup = 0;
    double highThreshold = -18, highRatio = 1.5, highAttack = 5, highRelease = 80, highMakeup = 0;

    // Immagine stereo
    double widthOn = 1;
    double width = 1;      // 0 = mono, 1 = invariato, 2 = doppio
    double bassMono = 120; // Hz, taglio del laterale (EQ M/S, prima dell'EQ); 0 = spento

    // Guadagno finale e limitatore true peak
    double gain = 0;       // dB prima del limitatore
    double limiterOn = 1;
    double ceiling = -1;   // dBTP
    double limiterRelease = 80;  // ms

    // EQ Mid/Side (prima dell'EQ stereo): il taglio basso del laterale e' bassMono (sopra).
    double msOn = 1;
    double msMidLowFreq = 120, msMidLowGain = 0;
    double msMidFreq = 1000, msMidGain = 0, msMidQ = 0.7;
    double msMidHighFreq = 8000, msMidHighGain = 0;
    double msSideFreq = 3000, msSideGain = 0, msSideQ = 0.7;
    double msSideHighFreq = 10000, msSideHighGain = 0;

    // 1.2: EQ stereo in modalita' M/S (0) o L/R (1); ascolto di controllo solo A (Mid o L) / solo B (Side o R)
    double msMode = 0;
    double msSolo = 0;  // 0 stereo, 1 solo Mid/L, 2 solo Side/R (solo ascolto: l'esportazione lo ignora)
    // EQ dinamico (come Pro-Q): per ogni banda campana/mensola, escursione (dB, 0 = statica) e soglia (dBFS)
    double dynAttack = 10, dynRelease = 120;  // ms, comuni ai due EQ
    double lowShelfDyn = 0, lowShelfThr = -30, lowMidDyn = 0, lowMidThr = -30;
    double highMidDyn = 0, highMidThr = -30, highShelfDyn = 0, highShelfThr = -30;
    double msMidLowDyn = 0, msMidLowThr = -30, msMidDyn = 0, msMidThr = -30, msMidHighDyn = 0, msMidHighThr = -30;
    double msSideDyn = 0, msSideThr = -30, msSideHighDyn = 0, msSideHighThr = -30;
    // compressore: 0 multibanda, 1 banda singola; collegamento stereo in %
    double compMode = 0, compLink = 100;
    // limitatore in stile maximizer: rilascio automatico (ARC) acceso/spento
    double limiterAuto = 1;
    // 1.2: immagine stereo su 3 bande (incroci sul Side e sul Mid, somma senza colorazione)
    double widthLow = 1, widthMid = 1, widthHigh = 1, widthXLow = 250, widthXHigh = 4000;
    // 1.2: moduli aggiuntivi da inserire nella catena. xxxOn: 0 = non nella catena, 1 = attivo, 2 = nella catena ma spento
    double deessOn = 0, deessFreq = 6500, deessThr = -30, deessRange = 6;
    double transOn = 0, transAttack = 0, transSustain = 0;   // %, -100..100
    double satOn = 0, satDrive = 3, satMix = 100, satType = 0;  // 0 nastro, 1 valvola (pari armoniche), 2 trasformatore (bassi), 1.5: 3 console, 4 pentodo
    double clipOn = 0, clipThreshold = -1;  // dBFS, clipper morbido prima del limitatore
    // 1.3: ginocchio (0 = duro, 100 = morbido da -6 dB), carattere (0 Clean, 1 Analog), sovracampionamento (0 = 4x, 1 = 8x)
    double clipKnee = 40, clipType = 0, clipOs = 1;
    // ordine dei moduli spostabili: codice di Lehmer dei primi 8 moduli + 40320 * (posizione del Glue contata dalla fine).
    // 0 = ordine standard con il Glue in fondo: i progetti salvati con la 1.2 restano uguali.
    double chainOrder = 0;
    // 1.3: compressore da bus ("glue", VCA): soglia, rapporto, attacco, rilascio o rilascio automatico a due tempi,
    // filtro passa-alto sul rivelatore (i bassi non fanno pompare), mix parallelo, guadagno
    double glueOn = 0, glueThreshold = -12, glueRatio = 2, glueAttack = 30, glueRelease = 300, glueAuto = 1;
    double glueHpf = 60, glueMix = 100, glueMakeup = 0;
    // 1.3: limitatore come un maximizer: rilevamento dei picchi (0 picco campione, 1 true peak 4x ITU-R BS.1770, 2 true peak 8x)
    // e carattere (0 trasparente: anticipo 5 ms; 1 incisivo: anticipo 1,5 ms, lascia passare piu' attacco; 2 morbido: anticipo 8 ms)
    double limiterTp = 1, limiterType = 0;

    // 1.5: clipper con guadagno d'ingresso (spinge contro il tetto clipThreshold) e uscita
    double clipGain = 0, clipOut = 0;  // dB
    // 1.5: immagine stereo da console: "shuffle" (mensola sul Side sotto stShuffleFreq, stSpace dB), trim d'ingresso e d'uscita
    double stShuffleFreq = 220, stSpace = 0, stInTrim = 0, stOutTrim = 0;
    // 1.5: de-esser v2. Modalita' 0 mix completo / 1 voce sola; sensibilita', quantita' (% di deessRange), soglia automatica,
    // morbidezza del rivelatore, EQ delle parti sonore (dB), uscita, mix, ascolto (0 no, 1 parti sonore, 2 sibilanti: solo monitor)
    double deessMode = 0, deessSens = 50, deessAmount = 50, deessAuto = 1, deessSmooth = 50, deessVoiced = 0;
    double deessOut = 0, deessMix = 100, deessListen = 0;
    // 1.5: Glue con rivelatore e guadagno sovracampionati (0 no, 1 2x, 2 4x)
    double glueOs = 0;
    // 1.5: multibanda: escursione massima per banda (30 = senza limite), ginocchio comune, espansione verso il basso per banda
    double lowRange = 30, midRange = 30, highRange = 30, compKnee = 6;
    double lowExpand = 0, midExpand = 0, highExpand = 0;
    // 1.5: saturazione a 5 stili (satType 3 console, 4 pentodo); Punish +12 dB; taglio basso (20 = spento) con "thump";
    // tono; taglio alto (20000 = spento) 12 o 24 dB/ott; uscita; compensazione automatica; focus (0 neutro,
    // 1 tieni gli alti = satura solo sotto satFocusFreq, 2 tieni i bassi = satura solo sopra)
    double satPunish = 0, satLowCut = 20, satThump = 0, satTone = 0, satHighCut = 20000, satSteep = 0;
    double satOut = 0, satAuto = 1, satFocus = 0, satFocusFreq = 400;
    // 1.5: transienti: "pump" (parte centrale dopo l'attacco), velocita' degli inviluppi, clip morbido a 0 dBFS, mix
    double transPump = 0, transSpeed = 50, transClip = 0, transMix = 100;
    // 1.5: posizioni dei due nuovi moduli spostabili nella catena (vedi decodeChain)
    double peqPos = 2, colorPos = 5;
    // 1.5: EQ passivo (bande di esaltazione e di taglio separate, curve larghe, un filo di trasformatore)
    double peqOn = 0, peqLfFreq = 54, peqLfBoost = 0, peqLcFreq = 180, peqLcCut = 0;
    double peqMcFreq = 2900, peqMcCut = 0, peqMbFreq = 1800, peqMbBoost = 0;
    double peqHbFreq = 12000, peqHbBoost = 0, peqHbQ = 0.45, peqHcFreq = 7800, peqHcCut = 0, peqOut = 0;
    // 1.5: compressore da mastering "colorato" (vari-mu/VCA): rapporto che cresce con il livello, ginocchio 8 dB,
    // rilascio automatico a due tempi, passa-alto sul rivelatore, colore valvola/trasformatore, M/S
    double colorOn = 0, colorThreshold = -18, colorRatio = 2, colorAttack = 10, colorRelease = 300, colorAuto = 1;
    double colorHpf = 90, colorDrive = 30, colorMix = 100, colorMakeup = 0, colorMs = 0;
    // 1.6: EQ passivo: modo (0 Stereo = stesse impostazioni sui due canali come nella 1.5, 1 Dual mono = L e R
    // indipendenti), bande medio-basse e medio-alte, controlli del canale destro (usati solo in Dual mono e con
    // peqRLink = 0). Tutti a zero: suono identico alla 1.5.
    double peqMode = 0;
    double peqLmFreq = 300, peqLmBoost = 0, peqLmCut = 0, peqLmQ = 0.5;
    double peqHmFreq = 4500, peqHmBoost = 0, peqHmCut = 0, peqHmQ = 0.5;
    double peqRLink = 1;
    double peqRLfFreq = 54, peqRLfBoost = 0, peqRLcFreq = 180, peqRLcCut = 0;
    double peqRLmFreq = 300, peqRLmBoost = 0, peqRLmCut = 0, peqRLmQ = 0.5;
    double peqRMcFreq = 2900, peqRMcCut = 0, peqRMbFreq = 1800, peqRMbBoost = 0;
    double peqRHmFreq = 4500, peqRHmBoost = 0, peqRHmCut = 0, peqRHmQ = 0.5;
    double peqRHbFreq = 12000, peqRHbBoost = 0, peqRHbQ = 0.45, peqRHcFreq = 7800, peqRHcCut = 0, peqROut = 0;
    // 1.6: de-esser: algoritmo (0 = v2 della 1.5, 1 = v3), anticipo, banda delle sibilanti.
    // deessAlgo: default 1 per le istanze nuove, 0 (legacy) per gli stati salvati prima della 1.6 (kLegacy in Params.cpp)
    double deessAlgo = 1, deessLookahead = 2, deessBandLo = 4500, deessBandHi = 11000;
    // 1.6: multicanale: livello di ogni canale (nell'ordine del formato), LFE (0 solo trim e limiter, 1 tutta la
    // catena), dinamiche collegate (0 per coppia, 1 tutti i canali). Il limiter e' sempre collegato su tutti.
    double mcTrim1 = 0, mcTrim2 = 0, mcTrim3 = 0, mcTrim4 = 0, mcTrim5 = 0, mcTrim6 = 0;
    double mcTrim7 = 0, mcTrim8 = 0, mcTrim9 = 0, mcTrim10 = 0, mcTrim11 = 0, mcTrim12 = 0;
    double mcLfe = 0, mcLink = 0;
    // 1.6: sezione d'ingresso da console (InputStage.h): carattere del preamp (0 Clean = come la 1.5, 1 Class A, 2 VCA,
    // 3 Discrete op-amp, 4 Tube, 5 Vintage broadcast), drive (dB, livello compensato), polarita' L/R, HPF (10 = spento)
    // a 12/18 dB/ott, LPF (20000 = spento), mix parallelo del colore. Tutti neutri al default: suono identico alla 1.5.
    double inModel = 0, inDrive = 0, inPhaseL = 0, inPhaseR = 0, inHpf = 10, inHpfSlope = 0, inLpf = 20000, inMix = 100;
    // 1.6: istanze 2 e 3 dei moduli facoltativi (docs/beta/ISTANZE.md): stessi parametri dell'istanza 1 con il numero
    // dopo il nome del modulo (deessFreq -> deess2Freq, peqRLfFreq -> peq2RLfFreq). Fuori dalla catena per default.
    // Posizioni nella catena (decodeChain): ordine di inserimento deess2, trans2, sat2, clip2, glue2, peq2, color2, deess3, ...
    double deess2Pos = 11, trans2Pos = 12, sat2Pos = 13, clip2Pos = 14, glue2Pos = 15, peq2Pos = 16, color2Pos = 17;
    double deess3Pos = 18, trans3Pos = 19, sat3Pos = 20, clip3Pos = 21, glue3Pos = 22, peq3Pos = 23, color3Pos = 24;
    double deess2On = 0, deess2Freq = 6500, deess2Thr = -30, deess2Range = 6, deess2Mode = 0, deess2Sens = 50;
    double deess2Amount = 50, deess2Auto = 1, deess2Smooth = 50, deess2Voiced = 0, deess2Out = 0, deess2Mix = 100;
    double deess2Listen = 0, deess2Algo = 1, deess2Lookahead = 2, deess2BandLo = 4500, deess2BandHi = 11000;
    double trans2On = 0, trans2Attack = 0, trans2Sustain = 0, trans2Pump = 0, trans2Speed = 50, trans2Clip = 0;
    double trans2Mix = 100;
    double sat2On = 0, sat2Drive = 3, sat2Mix = 100, sat2Type = 0, sat2Punish = 0, sat2LowCut = 20;
    double sat2Thump = 0, sat2Tone = 0, sat2HighCut = 20000, sat2Steep = 0, sat2Out = 0, sat2Auto = 1;
    double sat2Focus = 0, sat2FocusFreq = 400;
    double clip2On = 0, clip2Threshold = -1, clip2Knee = 40, clip2Type = 0, clip2Os = 1, clip2Gain = 0;
    double clip2Out = 0;
    double glue2On = 0, glue2Threshold = -12, glue2Ratio = 2, glue2Attack = 30, glue2Release = 300, glue2Auto = 1;
    double glue2Hpf = 60, glue2Mix = 100, glue2Makeup = 0, glue2Os = 0;
    double peq2On = 0, peq2LfFreq = 54, peq2LfBoost = 0, peq2LcFreq = 180, peq2LcCut = 0, peq2McFreq = 2900;
    double peq2McCut = 0, peq2MbFreq = 1800, peq2MbBoost = 0, peq2HbFreq = 12000, peq2HbBoost = 0, peq2HbQ = 0.45;
    double peq2HcFreq = 7800, peq2HcCut = 0, peq2Out = 0, peq2Mode = 0, peq2LmFreq = 300, peq2LmBoost = 0;
    double peq2LmCut = 0, peq2LmQ = 0.5, peq2HmFreq = 4500, peq2HmBoost = 0, peq2HmCut = 0, peq2HmQ = 0.5;
    double peq2RLink = 1, peq2RLfFreq = 54, peq2RLfBoost = 0, peq2RLcFreq = 180, peq2RLcCut = 0, peq2RLmFreq = 300;
    double peq2RLmBoost = 0, peq2RLmCut = 0, peq2RLmQ = 0.5, peq2RMcFreq = 2900, peq2RMcCut = 0, peq2RMbFreq = 1800;
    double peq2RMbBoost = 0, peq2RHmFreq = 4500, peq2RHmBoost = 0, peq2RHmCut = 0, peq2RHmQ = 0.5, peq2RHbFreq = 12000;
    double peq2RHbBoost = 0, peq2RHbQ = 0.45, peq2RHcFreq = 7800, peq2RHcCut = 0, peq2ROut = 0;
    double color2On = 0, color2Threshold = -18, color2Ratio = 2, color2Attack = 10, color2Release = 300, color2Auto = 1;
    double color2Hpf = 90, color2Drive = 30, color2Mix = 100, color2Makeup = 0, color2Ms = 0;
    double deess3On = 0, deess3Freq = 6500, deess3Thr = -30, deess3Range = 6, deess3Mode = 0, deess3Sens = 50;
    double deess3Amount = 50, deess3Auto = 1, deess3Smooth = 50, deess3Voiced = 0, deess3Out = 0, deess3Mix = 100;
    double deess3Listen = 0, deess3Algo = 1, deess3Lookahead = 2, deess3BandLo = 4500, deess3BandHi = 11000;
    double trans3On = 0, trans3Attack = 0, trans3Sustain = 0, trans3Pump = 0, trans3Speed = 50, trans3Clip = 0;
    double trans3Mix = 100;
    double sat3On = 0, sat3Drive = 3, sat3Mix = 100, sat3Type = 0, sat3Punish = 0, sat3LowCut = 20;
    double sat3Thump = 0, sat3Tone = 0, sat3HighCut = 20000, sat3Steep = 0, sat3Out = 0, sat3Auto = 1;
    double sat3Focus = 0, sat3FocusFreq = 400;
    double clip3On = 0, clip3Threshold = -1, clip3Knee = 40, clip3Type = 0, clip3Os = 1, clip3Gain = 0;
    double clip3Out = 0;
    double glue3On = 0, glue3Threshold = -12, glue3Ratio = 2, glue3Attack = 30, glue3Release = 300, glue3Auto = 1;
    double glue3Hpf = 60, glue3Mix = 100, glue3Makeup = 0, glue3Os = 0;
    double peq3On = 0, peq3LfFreq = 54, peq3LfBoost = 0, peq3LcFreq = 180, peq3LcCut = 0, peq3McFreq = 2900;
    double peq3McCut = 0, peq3MbFreq = 1800, peq3MbBoost = 0, peq3HbFreq = 12000, peq3HbBoost = 0, peq3HbQ = 0.45;
    double peq3HcFreq = 7800, peq3HcCut = 0, peq3Out = 0, peq3Mode = 0, peq3LmFreq = 300, peq3LmBoost = 0;
    double peq3LmCut = 0, peq3LmQ = 0.5, peq3HmFreq = 4500, peq3HmBoost = 0, peq3HmCut = 0, peq3HmQ = 0.5;
    double peq3RLink = 1, peq3RLfFreq = 54, peq3RLfBoost = 0, peq3RLcFreq = 180, peq3RLcCut = 0, peq3RLmFreq = 300;
    double peq3RLmBoost = 0, peq3RLmCut = 0, peq3RLmQ = 0.5, peq3RMcFreq = 2900, peq3RMcCut = 0, peq3RMbFreq = 1800;
    double peq3RMbBoost = 0, peq3RHmFreq = 4500, peq3RHmBoost = 0, peq3RHmCut = 0, peq3RHmQ = 0.5, peq3RHbFreq = 12000;
    double peq3RHbBoost = 0, peq3RHbQ = 0.45, peq3RHcFreq = 7800, peq3RHcCut = 0, peq3ROut = 0;
    double color3On = 0, color3Threshold = -18, color3Ratio = 2, color3Attack = 10, color3Release = 300, color3Auto = 1;
    double color3Hpf = 90, color3Drive = 30, color3Mix = 100, color3Makeup = 0, color3Ms = 0;
};


// Moduli spostabili della catena, nell'ordine standard (chainOrder = 0). Ingresso sempre primo, guadagno e limitatore sempre ultimi.
// 1.5: ModPeq e ModColor non entrano in chainOrder (che resta il codice dei 9 moduli storici, sicuro per l'automazione AU):
// la loro posizione e' in peqPos e colorPos.
// 1.6: istanze 2 e 3 dei 7 moduli facoltativi (ModDeess2..ModColor3, docs/beta/ISTANZE.md): posizione in deess2Pos ...
// color3Pos, inserite in quest'ordine dopo gli 11 moduli 1.5. Fuori dalla catena (xxxNOn = 0) non costano nulla.
enum Module {
    ModMs, ModEq, ModDeess, ModComp, ModTrans, ModSat, ModWidth, ModClip, ModGlue, ModPeq, ModColor,
    ModDeess2, ModTrans2, ModSat2, ModClip2, ModGlue2, ModPeq2, ModColor2,
    ModDeess3, ModTrans3, ModSat3, ModClip3, ModGlue3, ModPeq3, ModColor3,
    ModCount
};
constexpr int kLegacyModCount = 9;
constexpr int kBaseModCount = 11;                       // ordine della 1.5: chainOrder + peqPos + colorPos
constexpr int kDupModules = 7;                          // moduli che si duplicano: de-esser, transienti, saturazione,
constexpr int kMaxInstances = 3;                        //   clipper, glue, EQ passivo, Color (fino a 3 istanze)
constexpr int kExtraModCount = ModCount - kBaseModCount;  // 14 istanze in piu'
constexpr double kMaxChainOrder = 40320.0 * 9 - 1;
// chainOrder -> ordine dei 9 moduli storici (order[0..8]); e viceversa (legge order[0..8])
void decodeOrder(double code, int* order);
double encodeOrder(const int* order);
// 1.5: ordine degli 11 moduli 1.5 (kBaseModCount). Decodifica: ordine dei 9 da chainOrder, poi il Peq inserito alla
// posizione peqPos (0..9), poi il Color alla posizione colorPos (0..10), con i valori limitati. Codifica: colorPos =
// posizione del Color, peqPos = posizione del Peq senza il Color, chainOrder dai 9 rimasti. order ha 11 elementi.
void decodeOrder(double code, double peqPos, double colorPos, int* order);
bool encodeChain(const int* order, double& code, double& peqPos, double& colorPos);  // false: non e' una permutazione
// 1.6: ordine completo dei ModCount moduli (order ha ModCount elementi). Decodifica: gli 11 della 1.5 come sopra, poi
// per k = 0..13 l'istanza ModDeess2 + k inserita alla posizione extraPos(k) (0..11 + k, limitata). Codifica: al
// contrario, dall'ultima istanza alla prima. Stesso schema in app/ui/instances.js (instDecode / instEncode).
void decodeChain(const Params& p, int* order);
bool encodeChain(const int* order, Params& p);  // false: non e' una permutazione dei ModCount moduli

// 1.6: istanze. kind 0..6 = de-esser, transienti, saturazione, clipper, glue, EQ passivo, Color.
constexpr bool isExtraModule(int m) { return m >= kBaseModCount && m < ModCount; }
constexpr int moduleKind(int m) {  // -1: modulo che non si duplica
    return m == ModDeess ? 0 : m == ModTrans ? 1 : m == ModSat ? 2 : m == ModClip ? 3 : m == ModGlue ? 4
         : m == ModPeq ? 5 : m == ModColor ? 6 : isExtraModule(m) ? (m - kBaseModCount) % kDupModules : -1;
}
constexpr int moduleInstance(int m) { return isExtraModule(m) ? 2 + (m - kBaseModCount) / kDupModules : 1; }
constexpr int extraModule(int kind, int instance) { return kBaseModCount + (instance - 2) * kDupModules + kind; }
const char* modulePrefix(int kind);              // "deess", "trans", "sat", "clip", "glue", "peq", "color"
double Params::* extraPosField(int k);           // posizione dell'istanza ModDeess2 + k (k = 0..13)
double Params::* instanceOnField(int m);         // xxxOn / xxxNOn del modulo (nullptr se non si duplica)
bool moduleInChain(const Params& p, int m);      // moduli fissi: sempre; facoltativi: xxxOn != 0
// Copia i parametri dell'istanza m (ModDeess2..ModColor3) di p nei campi dell'istanza 1 di q: cosi' i processori della
// 1.5 servono anche le istanze nuove senza cambiare. Gli altri campi di q restano quelli che erano.
void applyInstance(const Params& p, int m, Params& q);
// Toglie dalla catena tutte le istanze 2 e 3 (xxxNOn = 0)
void removeExtraInstances(Params& p);

struct ParamInfo {
    const char* id;
    const char* labelIt;
    const char* labelEn;
    const char* unit;
    double min, max, def;
    double Params::*field;
};

const ParamInfo* paramTable(size_t& count);
const ParamInfo* findParam(const std::string& id);
bool setParam(Params& p, const std::string& id, double value);  // con limiti
void clampParams(Params& p);
std::string paramsToJson(const Params& p);
// Legge un oggetto JSON piatto {"id": numero, ...}; le chiavi sconosciute sono ignorate.
bool paramsFromJson(const std::string& json, Params& p, std::string& err);
std::string paramTableJson();

// 1.6: versione dello stato salvato (plugin: "version" nel JSON; app: settings.json usa la sua numerazione)
constexpr int kStateVersion = 2;
// Parametri nati dopo la 1.5 il cui default per le istanze nuove non riproduce il suono vecchio: per uno stato
// salvato con versione < since, una chiave assente prende "legacy" invece del default della tabella.
struct LegacyDefault {
    const char* id;
    double legacy;
    int since;
};
const LegacyDefault* legacyDefaults(size_t& count);
// Valore da usare per una chiave assente in uno stato della versione "stateVersion" (1 = 1.0-1.5)
double missingParamValue(const ParamInfo& info, int stateVersion);
std::string legacyDefaultsJson();

}  // namespace precision
