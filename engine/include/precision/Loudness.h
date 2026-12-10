// FCP PRECISION - misura di loudness EBU R128 / ITU-R BS.1770-4 (LUFS momentaneo, breve, integrato, LRA, true peak).
#pragma once
#include <atomic>
#include <vector>

#include "precision/Dsp.h"
#include "precision/TruePeak.h"

namespace precision {

// PRECISION Suite (Meter, Loudness): coda senza blocchi dei blocchi del misuratore. Il thread audio scrive (un blocco
// ogni 100 ms: energia del momentaneo 400 ms e del breve 3 s, < 0 se non ancora pieni), un altro thread legge con
// LoudnessIntegrator. Nessuna allocazione nel thread audio.
struct LoudnessTap {
    static constexpr unsigned kSize = 4096;  // 409 s di blocchi: il lettore passa ogni 33 ms
    double m[kSize] = {}, s[kSize] = {};
    std::atomic<unsigned long long> w{0};
    void push(double mom, double st) {
        const unsigned long long k = w.load(std::memory_order_relaxed);
        m[k % kSize] = mom;
        s[k % kSize] = st;
        w.store(k + 1, std::memory_order_release);
    }
};
// Integrato (gate assoluto -70, relativo -10) e LRA (EBU Tech 3342) da energie di blocchi: gli stessi calcoli di
// LoudnessMeter::integrated / loudnessRange (che li usano).
double integratedFromBlocks(const std::vector<double>& blocks);
double lraFromShortTerms(const std::vector<double>& shortTerms);
// Lettore della coda (un solo thread, puo' allocare): integrato e LRA dal vivo, dall'ultimo reset.
class LoudnessIntegrator {
public:
    void drain(const LoudnessTap& t);
    void reset(const LoudnessTap& t) { blocks_.clear(); shortTerms_.clear(); r_ = t.w.load(std::memory_order_acquire); }
    double integrated() const { return integratedFromBlocks(blocks_); }
    double loudnessRange() const { return lraFromShortTerms(shortTerms_); }
    double seconds() const { return blocks_.size() * 0.1; }

private:
    unsigned long long r_ = 0;
    std::vector<double> blocks_, shortTerms_;
};

class LoudnessMeter {
public:
    void prepare(double fs);
    void reset();
    // false: non conserva i blocchi (integrato e LRA non disponibili) - per le misure dal vivo nel thread audio
    void setHistory(bool on) { history_ = on; }
    // Stereo; per una sorgente mono passare lo stesso puntatore due volte.
    void process(const float* l, const float* r, int n);

    double momentary() const { return toLufs(momentary_); }     // 400 ms
    double shortTerm() const { return toLufs(shortTerm_); }     // 3 s
    double shortTermMax() const { return toLufs(shortTermMax_); }
    double integrated() const;                                   // con gate assoluto -70 e relativo -10
    double loudnessRange() const;                                // LRA (EBU Tech 3342)
    double truePeakDb() const { return linToDb(truePeak_); }
    double samplePeakDb() const { return linToDb(samplePeak_); }
    double channelTruePeakDb(int c) const { return linToDb(tpCh_[c & 1]); }  // Suite: true peak di L / R
    void setTap(LoudnessTap* t) { tap_ = t; }                                  // Suite: blocchi per LoudnessIntegrator

    static double toLufs(double energy) { return energy > 0 ? -0.691 + 10.0 * std::log10(energy) : -INFINITY; }

private:
    void pushSubBlock(double energy);

    double fs_ = 48000;
    bool history_ = true;
    Biquad k1_[2], k2_[2];
    TruePeakDetector tp_[2];
    int subLen_ = 4800, count_ = 0;
    double acc_ = 0;
    double ring_[30] = {0};
    int ringPos_ = 0, ringFill_ = 0;
    double momentary_ = 0, shortTerm_ = 0, shortTermMax_ = 0;
    double truePeak_ = 0, samplePeak_ = 0, tpCh_[2] = {0, 0};
    LoudnessTap* tap_ = nullptr;
    std::vector<double> blocks_;     // energie dei blocchi da 400 ms ogni 100 ms
    std::vector<double> shortTerms_; // energie dei blocchi da 3 s ogni 100 ms
};

// 1.6: BS.1770-4 multicanale. Ogni canale passa dal suo filtro K e la sua energia entra con il peso G del formato
// (Multi.h: 1,0 frontali e centro, 1,41 per i surround a 60-120° di azimut, LFE 0 = escluso). Stessi gate, blocchi
// e LRA di LoudnessMeter. La misura stereo (LoudnessMeter) resta quella di sempre.
class MultiLoudnessMeter {
public:
    static constexpr int kMaxCh = 16;
    void prepare(double fs, int channels, const double* weights);
    void reset();
    void setHistory(bool on) { history_ = on; }
    void process(const float* const* ch, int n);  // ch[0..channels-1]

    int channels() const { return nch_; }
    double momentary() const { return LoudnessMeter::toLufs(momentary_); }
    double shortTerm() const { return LoudnessMeter::toLufs(shortTerm_); }
    double shortTermMax() const { return LoudnessMeter::toLufs(shortTermMax_); }
    double integrated() const;
    double loudnessRange() const;
    double truePeakDb() const;                    // massimo su tutti i canali
    double samplePeakDb() const;
    double channelTruePeakDb(int c) const { return linToDb(truePeak_[c]); }
    double channelSamplePeakDb(int c) const { return linToDb(samplePeak_[c]); }
    void setTap(LoudnessTap* t) { tap_ = t; }  // Suite: blocchi per LoudnessIntegrator

private:
    void pushSubBlock(double energy);
    double fs_ = 48000;
    int nch_ = 0;
    bool history_ = true;
    double w_[kMaxCh] = {};
    Biquad k1_[kMaxCh], k2_[kMaxCh];
    TruePeakDetector tp_[kMaxCh];
    double truePeak_[kMaxCh] = {}, samplePeak_[kMaxCh] = {};
    LoudnessTap* tap_ = nullptr;
    int subLen_ = 4800, count_ = 0;
    double acc_ = 0;
    double ring_[30] = {0};
    int ringPos_ = 0, ringFill_ = 0;
    double momentary_ = 0, shortTerm_ = 0, shortTermMax_ = 0;
    std::vector<double> blocks_, shortTerms_;
};

}  // namespace precision
