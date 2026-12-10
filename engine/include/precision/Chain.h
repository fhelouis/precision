// FCP PRECISION - catena di mastering completa. Stessa classe per app (in tempo reale e offline) e plugin.
// Ordine: guadagno d'ingresso -> moduli spostabili (chainOrder: EQ M/S, EQ, de-esser, compressore, transienti,
// saturazione, immagine stereo, clipper, glue; 1.5: EQ passivo e Color in peqPos / colorPos; 1.6: istanze 2 e 3 dei
// moduli facoltativi in deess2Pos ... color3Pos) -> guadagno -> limitatore.
#pragma once
#include "precision/InputStage.h"
#include "precision/Params.h"
#include "precision/Processors.h"

namespace precision {

struct Meters {
    double compGrDb[3] = {0, 0, 0};
    double limiterGrDb = 0;
    double eqDynDb[4] = {0, 0, 0, 0};      // EQ dinamico: guadagno mosso adesso (bassi, medio-bassi, medio-alti, alti)
    double msDynDb[5] = {0, 0, 0, 0, 0};   // EQ M/S: Mid bassi, Mid campana, Mid alti, Side campana, Side alti
    double deessDb = 0;                    // riduzione del de-esser
    double glueDb = 0;                     // riduzione del compressore glue
    // 1.5
    double clipGrDb = 0;                   // riduzione del clipper (dB >= 0)
    double clipOver[2] = {0, 0};           // 1 se L / R ha superato il tetto negli ultimi 200 ms
    double colorGrDb = 0;                  // riduzione del compressore Color
    double deessDetect = 0;                // rilevazione delle sibilanti 0..1
    double clipInDb = -120, clipOutDb = -120;  // picchi d'ingresso (dopo il guadagno) e d'uscita del clipper, dBFS
    double transGainDb = 0;                // guadagno del modellatore di transienti adesso (dB, con segno)
    float transScope[3 * TransientShaper::kScopeCols] = {};  // anello ~2,5 s: picchi prima, picchi dopo (lineari), guadagno dB
    // 1.6: sezione d'ingresso: picco (dBFS, con caduta), VU (dBFS RMS 300 ms), clip (1 = sopra 0 dBFS nell'ultimo secondo),
    // spinta sulla curva del preamp (lineare, 1 = inizio del ginocchio)
    double inPeakDb = -240, inVuDb = -240, inClip = 0, inDrive = 0;
    // 1.6: istanze 2 e 3 (ModDeess2 + k): riduzione o guadagno principale (de-esser, glue, clipper, Color: dB >= 0;
    // transienti: guadagno dB con segno), rilevazione delle sibilanti 0..1, over L/R del clipper, picchi in/out del clipper
    static constexpr int kInstMeters = 6;
    double inst[kExtraModCount][kInstMeters] = {};
};

// Vettore "dyn" degli eventi meters (app e plugin): 0-3 EQ dinamico, 4-8 EQ M/S, 9 de-esser, 10 glue,
// 11 clipper riduzione, 12-13 over L/R, 14 Color, 15 sibilanti 0..1, 16-17 picchi in/out del clipper,
// 18 guadagno dei transienti, 19.. 3 x 128 valori del grafico dei transienti; 1.6: poi 4 valori della sezione d'ingresso
// (picco dBFS, VU dBFS, clip 0/1, spinta del preamp); 1.6 istanze: poi 14 x 6 valori (Meters::inst, ModDeess2 + k).
constexpr int kDynInput = 19 + 3 * TransientShaper::kScopeCols;
constexpr int kDynInst = kDynInput + 4;
constexpr int kDynCount = kDynInst + kExtraModCount * Meters::kInstMeters;
void metersToDyn(const Meters& m, double* dyn);

// PRECISION Suite: ogni modulo come plugin separato (docs/beta/SUITE.md). Chain::setEditionModule sceglie il solo
// modulo da elaborare: uno di enum Module (istanza 1), la sezione d'ingresso o il limiter (guadagno + limiter).
// kEditionNone (predefinito) = catena completa di sempre, identica campione per campione.
constexpr int kEditionNone = -1;
constexpr int kEditionInput = 100;    // InputStage (inputGain e sezione da console)
constexpr int kEditionLimiter = 101;  // guadagno finale + limiter true peak

class Chain {
public:
    // Suite: solo il modulo m (vedi sopra), latenza = latenza di quel modulo. Da chiamare fuori da process.
    // Stesso suono della catena completa con solo quel modulo acceso (gli altri sono linee di ritardo o neutri),
    // in anticipo della latenza degli altri: provato in tests/suite_test.cpp.
    void setEditionModule(int m) { edMod_ = m; }
    int editionModule() const { return edMod_; }
    void prepare(double fs);
    void setParams(const Params& p);  // da chiamare fuori dal ciclo campione per campione
    void setMonitorSolo(bool on) { monitor_ = on; setParams(p_); }  // false: l'ascolto solo viene ignorato (esportazione)
    const Params& params() const { return p_; }
    void reset();
    void process(float* l, float* r, int n);  // sul posto, stereo
    // 1.6 multicanale (Multi.h): true = la catena si ferma prima del limiter e dell'ascolto solo, che li fa MultiChain
    // con un limiter collegato su tutti i canali. Uscita in anticipo di latencyBeforeLimiter() rispetto a latency().
    // Spento (predefinito) il percorso e' quello stereo di sempre, identico campione per campione.
    void setExternalLimiter(bool on) { extLim_ = on; }
    int latencyBeforeLimiter() const {
        return edMod_ != kEditionNone ? (edMod_ == kEditionLimiter ? 0 : editionLatency()) : latency() - lim_.latency();
    }
    // costante: non cambia se un modulo e' spento o fuori dalla catena (1.5: + i tre stadi sovracampionati 4x).
    // 1.6: piu' la latenza delle istanze 2 e 3 di clipper, saturazione, transienti e Color che sono nella catena
    // (xxxNOn = 1 o 2): cambia solo quando un'istanza entra o esce dalla catena. Senza istanze: quella della 1.5.
    int latency() const { return edMod_ != kEditionNone ? editionLatency() : baseLatency() + extraLat_; }
    int maxLatency() const { return edMod_ != kEditionNone ? editionLatency() : baseLatency() + kMaxExtraLatency; }  // con tutte le istanze
    static int instanceLatency(int m);  // latenza di un'istanza ModDeess2..ModColor3 (0 se non sovracampiona)
    static const int kMaxExtraLatency;
    double sampleRate() const { return fs_; }
    Meters meters() const;
    const Equalizer& equalizer() const { return eq_; }

private:
    double fs_ = 48000, gain_ = 1;
    int solo_ = 0;
    bool monitor_ = true;  // ascolto: 1 solo Mid/L, 2 solo Side/R
    bool soloLr_ = false;
    bool extLim_ = false;  // 1.6: limiter esterno (MultiChain)
    Params p_;
    InputStage in_;  // 1.6: trim (inputGain) + sezione d'ingresso da console; neutra = vecchio inGain_
    MidSideEq ms_;
    Equalizer eq_;
    MultibandCompressor comp_;
    StereoWidth width_;
    DeEsser deess_;
    TransientShaper trans_;
    Saturation sat_;
    Clipper clip_;
    GlueCompressor glue_;
    PassiveEq peq_;
    ColorCompressor color_;
    // 1.6: istanze 2 ([0]) e 3 ([1]) dei moduli facoltativi
    DeEsser deessX_[2];
    TransientShaper transX_[2];
    Saturation satX_[2];
    Clipper clipX_[2];
    GlueCompressor glueX_[2];
    PassiveEq peqX_[2];
    ColorCompressor colorX_[2];
    bool extraIn_[kExtraModCount] = {};
    int extraLat_ = 0;
    int order_[ModCount] = {};
    int run_[ModCount] = {};  // moduli da elaborare, in ordine: gli 11 della 1.5 sempre, le istanze solo se nella catena
    int nRun_ = 0;
    int edMod_ = kEditionNone;  // Suite: modulo unico (kEditionNone = catena completa)
    int editionLatency() const;
    void processEdition(float* l, float* r, int n);
    int baseLatency() const {
        return lim_.latency() + clip_.latency() + Saturation::latency() + TransientShaper::latency() + ColorCompressor::latency();
    }
    Limiter lim_;
};

}  // namespace precision
