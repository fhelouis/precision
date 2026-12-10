#include "precision/Loudness.h"

#include <algorithm>

namespace precision {

// Filtro K (BS.1770): mensola alta +4 dB e passa-alto RLB, calcolati per qualsiasi frequenza di campionamento.
static void kWeighting(double fs, Biquad& s1, Biquad& s2) {
    {
        const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
        double K = std::tan(kPi * f0 / fs);
        double Vh = std::pow(10.0, G / 20.0), Vb = std::pow(Vh, 0.4996667741545416);
        double a0 = 1.0 + K / Q + K * K;
        s1.b0 = (Vh + Vb * K / Q + K * K) / a0;
        s1.b1 = 2.0 * (K * K - Vh) / a0;
        s1.b2 = (Vh - Vb * K / Q + K * K) / a0;
        s1.a1 = 2.0 * (K * K - 1.0) / a0;
        s1.a2 = (1.0 - K / Q + K * K) / a0;
    }
    {
        const double f0 = 38.13547087602444, Q = 0.5003270373238773;
        double K = std::tan(kPi * f0 / fs);
        double a0 = 1.0 + K / Q + K * K;
        s2.b0 = 1.0; s2.b1 = -2.0; s2.b2 = 1.0;
        s2.a1 = 2.0 * (K * K - 1.0) / a0;
        s2.a2 = (1.0 - K / Q + K * K) / a0;
    }
}

void LoudnessMeter::prepare(double fs) {
    fs_ = fs;
    for (int c = 0; c < 2; ++c) kWeighting(fs, k1_[c], k2_[c]);
    subLen_ = std::max(1, int(std::lround(fs * 0.1)));
    blocks_.reserve(36000);      // un'ora di blocchi senza riallocare
    shortTerms_.reserve(36000);
    reset();
}

void LoudnessMeter::reset() {
    for (int c = 0; c < 2; ++c) { k1_[c].reset(); k2_[c].reset(); tp_[c].reset(); }
    count_ = 0; acc_ = 0;
    std::fill(ring_, ring_ + 30, 0.0);
    ringPos_ = ringFill_ = 0;
    momentary_ = shortTerm_ = shortTermMax_ = 0;
    truePeak_ = samplePeak_ = 0;
    tpCh_[0] = tpCh_[1] = 0;
    blocks_.clear();
    shortTerms_.clear();
}

void LoudnessMeter::process(const float* l, const float* r, int n) {
    for (int i = 0; i < n; ++i) {
        double xl = l[i], xr = r[i];
        const double tl = tp_[0].process(xl), tr = tp_[1].process(xr);
        truePeak_ = std::max(truePeak_, std::max(tl, tr));
        tpCh_[0] = std::max(tpCh_[0], tl);
        tpCh_[1] = std::max(tpCh_[1], tr);
        samplePeak_ = std::max(samplePeak_, std::max(std::fabs(xl), std::fabs(xr)));
        double kl = k2_[0].process(k1_[0].process(xl));
        double kr = k2_[1].process(k1_[1].process(xr));
        acc_ += kl * kl + kr * kr;
        if (++count_ == subLen_) {
            pushSubBlock(acc_ / subLen_);
            acc_ = 0;
            count_ = 0;
        }
    }
}

void LoudnessMeter::pushSubBlock(double e) {
    ring_[ringPos_] = e;
    ringPos_ = (ringPos_ + 1) % 30;
    if (ringFill_ < 30) ++ringFill_;
    if (ringFill_ >= 4) {
        double m = 0;
        for (int k = 1; k <= 4; ++k) m += ring_[(ringPos_ - k + 30) % 30];
        momentary_ = m / 4;
        if (history_) blocks_.push_back(momentary_);
    }
    if (ringFill_ >= 30) {
        double s = 0;
        for (int k = 0; k < 30; ++k) s += ring_[k];
        shortTerm_ = s / 30;
        shortTermMax_ = std::max(shortTermMax_, shortTerm_);
        if (history_) shortTerms_.push_back(shortTerm_);
    }
    if (tap_) tap_->push(ringFill_ >= 4 ? momentary_ : -1.0, ringFill_ >= 30 ? shortTerm_ : -1.0);
}

double integratedFromBlocks(const std::vector<double>& blocks_) {
    const double absGate = std::pow(10.0, (-70.0 + 0.691) / 10.0);
    double sum = 0;
    size_t n = 0;
    for (double e : blocks_) if (e > absGate) { sum += e; ++n; }
    if (n == 0) return -INFINITY;
    double relGate = (sum / n) * std::pow(10.0, -10.0 / 10.0);
    double sum2 = 0;
    size_t n2 = 0;
    for (double e : blocks_) if (e > absGate && e > relGate) { sum2 += e; ++n2; }
    return n2 ? LoudnessMeter::toLufs(sum2 / n2) : -INFINITY;
}

double lraFromShortTerms(const std::vector<double>& shortTerms_) {
    const double absGate = std::pow(10.0, (-70.0 + 0.691) / 10.0);
    double sum = 0;
    size_t n = 0;
    for (double e : shortTerms_) if (e > absGate) { sum += e; ++n; }
    if (n == 0) return 0;
    double relGate = (sum / n) * std::pow(10.0, -20.0 / 10.0);
    std::vector<double> v;
    v.reserve(n);
    for (double e : shortTerms_) if (e > absGate && e > relGate) v.push_back(LoudnessMeter::toLufs(e));
    if (v.size() < 2) return 0;
    std::sort(v.begin(), v.end());
    auto pct = [&](double p) { return v[size_t(std::lround(p * (v.size() - 1)))]; };
    return pct(0.95) - pct(0.10);
}

void LoudnessIntegrator::drain(const LoudnessTap& t) {
    const unsigned long long w = t.w.load(std::memory_order_acquire);
    if (w - r_ > LoudnessTap::kSize) r_ = w - LoudnessTap::kSize;  // lettore troppo lento: si perdono i piu' vecchi
    for (; r_ < w; ++r_) {
        const double m = t.m[r_ % LoudnessTap::kSize], st = t.s[r_ % LoudnessTap::kSize];
        if (m >= 0) blocks_.push_back(m);
        if (st >= 0) shortTerms_.push_back(st);
    }
}

double LoudnessMeter::integrated() const { return integratedFromBlocks(blocks_); }

double LoudnessMeter::loudnessRange() const { return lraFromShortTerms(shortTerms_); }

// ---------- 1.6: BS.1770-4 multicanale
void MultiLoudnessMeter::prepare(double fs, int channels, const double* weights) {
    fs_ = fs;
    nch_ = std::max(1, std::min(kMaxCh, channels));
    for (int c = 0; c < nch_; ++c) {
        w_[c] = weights ? weights[c] : 1.0;
        kWeighting(fs, k1_[c], k2_[c]);
    }
    subLen_ = std::max(1, int(std::lround(fs * 0.1)));
    blocks_.reserve(36000);
    shortTerms_.reserve(36000);
    reset();
}

void MultiLoudnessMeter::reset() {
    for (int c = 0; c < kMaxCh; ++c) { k1_[c].reset(); k2_[c].reset(); tp_[c].reset(); truePeak_[c] = samplePeak_[c] = 0; }
    count_ = 0; acc_ = 0;
    std::fill(ring_, ring_ + 30, 0.0);
    ringPos_ = ringFill_ = 0;
    momentary_ = shortTerm_ = shortTermMax_ = 0;
    blocks_.clear();
    shortTerms_.clear();
}

void MultiLoudnessMeter::process(const float* const* ch, int n) {
    for (int i = 0; i < n; ++i) {
        double e = 0;
        for (int c = 0; c < nch_; ++c) {
            double x = ch[c][i];
            truePeak_[c] = std::max(truePeak_[c], tp_[c].process(x));
            samplePeak_[c] = std::max(samplePeak_[c], std::fabs(x));
            if (w_[c] > 0) {
                double k = k2_[c].process(k1_[c].process(x));
                e += w_[c] * k * k;
            }
        }
        acc_ += e;
        if (++count_ == subLen_) {
            pushSubBlock(acc_ / subLen_);
            acc_ = 0;
            count_ = 0;
        }
    }
}

void MultiLoudnessMeter::pushSubBlock(double e) {
    ring_[ringPos_] = e;
    ringPos_ = (ringPos_ + 1) % 30;
    if (ringFill_ < 30) ++ringFill_;
    if (ringFill_ >= 4) {
        double m = 0;
        for (int k = 1; k <= 4; ++k) m += ring_[(ringPos_ - k + 30) % 30];
        momentary_ = m / 4;
        if (history_) blocks_.push_back(momentary_);
    }
    if (ringFill_ >= 30) {
        double s = 0;
        for (int k = 0; k < 30; ++k) s += ring_[k];
        shortTerm_ = s / 30;
        shortTermMax_ = std::max(shortTermMax_, shortTerm_);
        if (history_) shortTerms_.push_back(shortTerm_);
    }
    if (tap_) tap_->push(ringFill_ >= 4 ? momentary_ : -1.0, ringFill_ >= 30 ? shortTerm_ : -1.0);
}

double MultiLoudnessMeter::integrated() const { return integratedFromBlocks(blocks_); }

double MultiLoudnessMeter::loudnessRange() const { return lraFromShortTerms(shortTerms_); }

double MultiLoudnessMeter::truePeakDb() const {
    double m = 0;
    for (int c = 0; c < nch_; ++c) m = std::max(m, truePeak_[c]);
    return linToDb(m);
}

double MultiLoudnessMeter::samplePeakDb() const {
    double m = 0;
    for (int c = 0; c < nch_; ++c) m = std::max(m, samplePeak_[c]);
    return linToDb(m);
}

}  // namespace precision
