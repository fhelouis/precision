// FCP PRECISION 1.6 - sezione d'ingresso in stile canale di console: trim (inputGain), polarita' L/R, HPF,
// preamplificatore con sei caratteri, LPF, mix parallelo del colore, meter d'ingresso.
//
// Contratto con la 1.5: con i valori predefiniti (inModel = 0 Clean, polarita' normale, HPF e LPF spenti) l'uscita
// e' esattamente x * dbToLin(inputGain), come il vecchio inGain_ di Chain: stesso prodotto in double, bit per bit.
// Il percorso completo entra solo quando serve e ne esce da solo quando tutte le rampe sono tornate neutre.
//
// Caratteri del preamplificatore (nomi generici del tipo di circuito, nessun prodotto reale):
//   1 Class A          discreto in classe A accoppiato a trasformatore: 2a e 3a armonica morbide, il ferro d'ingresso
//                      satura prima i bassi, leggera spinta sotto i 60 Hz, leggero calo sopra i 20 kHz;
//   2 VCA              pulito e stretto: solo armoniche dispari, poche, che salgono solo quando lo si spinge; alti aperti;
//   3 Discrete op-amp  operazionale discreto con trasformatore d'uscita: medi in avanti, dispari evidenti, ginocchio
//                      piu' duro (clip piu' rapido), un filo di ferro sui bassi;
//   4 Tube             triodo: curva asimmetrica (2a armonica), compressione morbida, calore sui bassi, alti un po' piu' morbidi;
//   5 Vintage broadcast  banda piu' chiusa (passa-alto e passa-basso dolci), medio-bassi caldi, alti morbidi.
//
// Antialiasing: la curva non lineare gira sovracampionata 8x (4x a 88,2/96 kHz, 2x a 176,4/192 kHz) con filtri
// mezzabanda IIR polifase a passa-tutto (progetto ellittico, reiezione >= 100 dB fuori banda, passabanda piatta fino a
// 20 kHz). Latenza dichiarata all'host: 0 campioni (i filtri IIR non hanno ritardo intero); il ritardo di gruppo dei
// caratteri colorati e' di pochi campioni (misurato nei test), come lo sfasamento di un circuito analogico. Il ramo
// asciutto del mix passa per gli stessi filtri: mix parallelo senza filtro a pettine.
//
// Fluidita': drive, mix, polarita', HPF/LPF (accensione, frequenza, pendenza) cambiano con rampe; il cambio di carattere
// e' una dissolvenza incrociata di 30 ms tra due istanze del preamplificatore. Dopo prepare() o reset() il primo
// setParams() si applica subito (niente rampe all'avvio di un'esportazione).
#pragma once
#include <cmath>

#include "precision/Dsp.h"
#include "precision/Params.h"

namespace precision {

// Rampa lineare: arriva esattamente all'obiettivo (serve per tornare al percorso neutro bit per bit).
struct LinRamp {
    double cur = 0, tgt = 0, step = 0;
    int n = 0;
    void snap(double v) { cur = tgt = v; n = 0; step = 0; }
    void to(double v, int samples) {
        if (v == tgt && (n > 0 || cur == v)) return;
        tgt = v;
        if (samples <= 0 || cur == v) { cur = v; n = 0; return; }
        n = samples;
        step = (tgt - cur) / samples;
    }
    inline double next() {
        if (n > 0) { cur += step; if (--n == 0) cur = tgt; }
        return cur;
    }
    bool moving() const { return n > 0; }
};

// Filtro mezzabanda IIR polifase (due rami di passa-tutto del primo ordine in z^2), progetto ellittico.
// Coefficienti: ramo 0 = indici pari, ramo 1 = indici dispari. Stessa struttura per interpolare e decimare.
struct HalfbandDesign {
    static constexpr int kMax = 16;
    int n = 0;
    double c[kMax] = {};
    // passband = fine della banda passante come frazione della frequenza veloce (< 0,25); minAttDb = reiezione minima
    void design(double passband, double minAttDb);
    // risposta del filtro (guadagno 1 in banda passante) alla frequenza normalizzata f (0..0,5 della frequenza veloce)
    double magnitude(double f) const;
};

struct HalfbandState {
    double x[HalfbandDesign::kMax] = {}, y[HalfbandDesign::kMax] = {};
    void reset() { for (int i = 0; i < HalfbandDesign::kMax; ++i) x[i] = y[i] = 0; }
    inline void run(const HalfbandDesign& d, double& s0, double& s1) {
        int k = 0;
        for (; k + 1 < d.n; k += 2) {
            const double t0 = (s0 - y[k]) * d.c[k] + x[k];
            const double t1 = (s1 - y[k + 1]) * d.c[k + 1] + x[k + 1];
            x[k] = s0; x[k + 1] = s1; y[k] = t0; y[k + 1] = t1;
            s0 = t0; s1 = t1;
        }
        if (k < d.n) {
            const double t0 = (s0 - y[k]) * d.c[k] + x[k];
            x[k] = s0; y[k] = t0; s0 = t0;
        }
    }
    // interpolazione 2x: un campione lento -> due veloci (o0 prima di o1)
    inline void up(const HalfbandDesign& d, double in, double& o0, double& o1) { o0 = o1 = in; run(d, o0, o1); }
    // decimazione 2x: due campioni veloci (i0 prima di i1) -> uno lento
    inline double down(const HalfbandDesign& d, double i0, double i1) { double s0 = i1, s1 = i0; run(d, s0, s1); return 0.5 * (s0 + s1); }
    void flush() { for (int i = 0; i < HalfbandDesign::kMax; ++i) { if (std::fabs(x[i]) < 1e-30) x[i] = 0; if (std::fabs(y[i]) < 1e-30) y[i] = 0; } }
    bool clean() const { for (int i = 0; i < HalfbandDesign::kMax; ++i) if (std::fpclassify(x[i]) == FP_SUBNORMAL || std::fpclassify(y[i]) == FP_SUBNORMAL) return false; return true; }
};

class InputStage {
public:
    enum Model { Clean = 0, ClassA, Vca, OpAmp, Tube, Broadcast, ModelCount };
    static constexpr int kMaxStages = 3;   // 8x
    static constexpr int kMaxOs = 1 << kMaxStages;
    static constexpr int latency() { return 0; }
    static const char* modelName(int m);

    void prepare(double fs);
    void update(const Params& p);   // fuori dal ciclo campione per campione; non alloca
    void reset();
    inline void process(double& l, double& r) {
        if (!active_) {  // percorso neutro: identico al vecchio "x * inGain_" della 1.5
            l *= g_;
            r *= g_;
            snapNext_ = false;
            meter(l, r);
            return;
        }
        processActive(l, r);
    }

    // meter (letti dal thread dei meter, come gli altri moduli): picco con caduta, VU (RMS 300 ms), clip tenuto 1 s,
    // spinta nel preamplificatore (picco del segnale sulla curva, 1 = inizio del ginocchio)
    double peakDb() const { return linToDb(peak_); }
    double vuDb() const { return linToDb(std::sqrt(vu_ * 2.0)); }  // dBFS di un seno con lo stesso RMS
    double clip() const { return clipHold_ > 0 ? 1.0 : 0.0; }
    double drive() const { return driveMeter_; }
    int oversampling() const { return 1 << stages_; }
    bool active() const { return active_; }
    bool stateClean() const;  // nessun numero denormale negli stati (prove)

    // Prove e documentazione: guadagno della fondamentale della curva statica per un seno di ampiezza a (dopo il drive)
    static double curveGain(int model, double amp);

private:
    struct Spec {
        double k;        // guadagno di lavoro: segnale sulla curva = x * k * drive
        double bias;     // asimmetria (armoniche pari)
        int curve;       // 0 tanh con bias, 1 sigmoide algebrica (VCA), 2 ginocchio duro + tanh (op-amp)
        double ironHz;   // passa-basso del ferro (0 = niente trasformatore che satura)
        double ironK;    // quanto prima saturano i bassi nel ferro
    };
    static const Spec& spec(int m);
    static inline double curve(const Spec& s, double u, double tb, double nb) {
        switch (s.curve) {
            case 1: return u / std::sqrt(1.0 + u * u);
            case 2: { double u2 = u * u; return 0.85 * u / std::sqrt(std::sqrt(1.0 + u2 * u2)) + 0.15 * std::tanh(u); }
            default: return (std::tanh(u + s.bias) - tb) * nb;
        }
    }
    static double compensation(int model, double driveDb);  // tabella: 1 / guadagno a -18 dBFS

    // Un'istanza del preamplificatore (due, per la dissolvenza tra caratteri)
    struct Preamp {
        int model = 0;
        double tb = 0, nb = 1, ironK = 0, colorComp = 1, dcR = 0;
        HalfbandState up[2][kMaxStages], downWet[2][kMaxStages], downDry[2][kMaxStages];
        Biquad eq[2][4];
        int neq = 0;
        double iron[2] = {0, 0}, dcX[2] = {0, 0}, dcY[2] = {0, 0};
        double uPeak = 0;
        void setModel(int m, double fs, double fsOs, int stages);
        void reset();
        void flush();
        bool clean() const;
    };
    void processActive(double& l, double& r);
    double runPreamp(Preamp& pa, int c, double x, double s, double comp, double mix);
    inline void meter(double l, double r) {
        const double a = std::max(std::fabs(l), std::fabs(r));
        peak_ = a > peak_ ? a : peak_ * peakFall_;
        vu_ += vuK_ * (0.5 * (l * l + r * r) - vu_);
        if (a >= 1.0) clipHold_ = clipSamples_;
        else if (clipHold_ > 0) --clipHold_;
        if (peak_ < 1e-30) peak_ = 0;
        if (vu_ < 1e-30) vu_ = 0;
    }
    void setHpf(double hz, double slopeMix);
    void setLpf(double hz);
    bool neutralNow() const;

    double fs_ = 48000;
    int stages_ = 3;
    HalfbandDesign hb_[kMaxStages];
    double g_ = 1;
    bool active_ = false, snapNext_ = true;
    int counter_ = 0;
    // obiettivi correnti (da Params)
    int model_ = 0, pending_ = 0;
    // rampe
    LinRamp phase_[2], hpfWet_, hpfSlope_, lpfWet_, mix_, driveDb_, fade_, hpfLog_, lpfLog_;
    Preamp pre_[2];
    int cur_ = 0;   // istanza che suona; durante la dissolvenza va verso 1 - cur_
    bool fading_ = false;
    // filtri
    Biquad hpf2_[2], hpf3b_[2], lpf_[2];
    double hpf3a_[2][2] = {{0, 0}, {0, 0}}, hpf3aK_ = 0;   // primo ordine del 18 dB/ott: stato (x1, y1) e coefficiente
    // meter
    double peak_ = 0, vu_ = 0, peakFall_ = 0.9999, vuK_ = 0.0001, driveMeter_ = 0, driveFall_ = 0.9999;
    int clipHold_ = 0, clipSamples_ = 48000;
};

}  // namespace precision
