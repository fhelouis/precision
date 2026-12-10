// FCP PRECISION - rilevatore di picco vero (true peak) con sovracampionamento 4x (ITU-R BS.1770) o 8x (piu' preciso).
#pragma once
#include <algorithm>
#include <cmath>

namespace precision {

class TruePeakDetector {
public:
    static constexpr int kMaxPhases = 8;
    static constexpr int kTaps = 25;           // prese per fase: filtro da 97 (4x) o 193 (8x) prese
    static constexpr int kDelay = 12;          // ritardo in campioni originali della fase 0

    explicit TruePeakDetector(int phases = 4) { setPhases(phases); }
    void setPhases(int phases) {
        phases = phases >= 8 ? 8 : 4;
        if (phases == kPhases && designed_) return;
        kPhases = phases; designed_ = true; design(); reset();
    }
    int phases() const { return kPhases; }
    void reset() { std::fill(hist_, hist_ + 2 * kTaps, 0.0); pos_ = 0; }

    // Restituisce il massimo assoluto dei 4 punti interpolati che coprono l'istante n - kDelay .. n - kDelay + 0.75.
    inline double process(double x) {
        pos_ = (pos_ == 0 ? kTaps - 1 : pos_ - 1);
        hist_[pos_] = hist_[pos_ + kTaps] = x;
        const double* h = hist_ + pos_;
        double m = 0;
        for (int p = 0; p < kPhases; ++p) {
            const double* c = coef_[p];
            double acc = 0;
            for (int j = 0; j < kTaps; ++j) acc += c[j] * h[j];
            m = std::max(m, std::fabs(acc));
        }
        return m;
    }

private:
    int kPhases = 4;
    bool designed_ = false;
    double coef_[kMaxPhases][kTaps];
    double hist_[2 * kTaps];
    int pos_ = 0;

    static double besselI0(double x) {
        double sum = 1, term = 1, q = x * x / 4;
        for (int k = 1; k < 40; ++k) { term *= q / (double(k) * k); sum += term; }
        return sum;
    }
    void design() {
        const int N = kPhases * (kTaps - 1) + 1;  // 97
        const double centre = (N - 1) / 2.0, beta = 5.0;
        double h[kMaxPhases * kTaps] = {0};
        for (int k = 0; k < N; ++k) {
            double t = (k - centre) / kPhases;
            double sinc = t == 0 ? 1.0 : std::sin(3.14159265358979323846 * t) / (3.14159265358979323846 * t);
            double r = (k - centre) / centre;
            double w = besselI0(beta * std::sqrt(std::max(0.0, 1 - r * r))) / besselI0(beta);
            h[k] = sinc * w;
        }
        for (int p = 0; p < kPhases; ++p) {
            double sum = 0;
            for (int j = 0; j < kTaps; ++j) {
                int k = j * kPhases + p;
                coef_[p][j] = k < N ? h[k] : 0.0;
                sum += coef_[p][j];
            }
            for (int j = 0; j < kTaps; ++j) coef_[p][j] /= sum;  // guadagno 1 in continua per ogni fase
        }
    }
};

}  // namespace precision
