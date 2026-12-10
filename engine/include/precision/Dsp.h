// FCP PRECISION - blocchi DSP di base (filtri biquad, crossover Linkwitz-Riley).
#pragma once
#include <algorithm>
#include <cmath>
#include <array>
#include <complex>

namespace precision {

constexpr double kPi = 3.14159265358979323846;

inline double dbToLin(double db) { return std::pow(10.0, db / 20.0); }
inline double linToDb(double x) { return x > 1e-12 ? 20.0 * std::log10(x) : -240.0; }
inline double clampd(double v, double lo, double hi) { return std::min(hi, std::max(lo, v)); }
// coefficiente di un filtro a un polo con costante di tempo in millisecondi
inline double timeCoef(double ms, double fs) { return ms <= 0 ? 0.0 : std::exp(-1000.0 / (ms * fs)); }

// Biquad in forma diretta II trasposta (coefficienti RBJ). Cambiare i coefficienti non azzera lo stato.
struct Biquad {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double z1 = 0, z2 = 0;

    void reset() { z1 = z2 = 0; }
    void setIdentity() { b0 = 1; b1 = b2 = a1 = a2 = 0; }
    void copyCoefs(const Biquad& o) { b0 = o.b0; b1 = o.b1; b2 = o.b2; a1 = o.a1; a2 = o.a2; }
    void setNormalized(double B0, double B1, double B2, double A0, double A1, double A2) {
        b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0;
    }
    void setLowpass(double fs, double f, double q) {
        double w = 2 * kPi * f / fs, c = std::cos(w), al = std::sin(w) / (2 * q);
        setNormalized((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void setHighpass(double fs, double f, double q) {
        double w = 2 * kPi * f / fs, c = std::cos(w), al = std::sin(w) / (2 * q);
        setNormalized((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void setBandpass(double fs, double f, double q) {  // guadagno 0 dB al centro
        double w = 2 * kPi * f / fs, c = std::cos(w), al = std::sin(w) / (2 * q);
        setNormalized(al, 0, -al, 1 + al, -2 * c, 1 - al);
    }
    void setPeak(double fs, double f, double q, double db) {
        double A = std::pow(10.0, db / 40.0), w = 2 * kPi * f / fs, c = std::cos(w), al = std::sin(w) / (2 * q);
        setNormalized(1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    void setLowShelf(double fs, double f, double q, double db) {
        double A = std::pow(10.0, db / 40.0), w = 2 * kPi * f / fs, c = std::cos(w), al = std::sin(w) / (2 * q);
        double s = 2 * std::sqrt(A) * al;
        setNormalized(A * ((A + 1) - (A - 1) * c + s), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - s),
                      (A + 1) + (A - 1) * c + s, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - s);
    }
    void setHighShelf(double fs, double f, double q, double db) {
        double A = std::pow(10.0, db / 40.0), w = 2 * kPi * f / fs, c = std::cos(w), al = std::sin(w) / (2 * q);
        double s = 2 * std::sqrt(A) * al;
        setNormalized(A * ((A + 1) + (A - 1) * c + s), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - s),
                      (A + 1) - (A - 1) * c + s, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - s);
    }
    inline double process(double x) {
        double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    std::complex<double> response(double fs, double f) const {
        std::complex<double> z1c = std::polar(1.0, -2 * kPi * f / fs), z2c = z1c * z1c;
        return (b0 + b1 * z1c + b2 * z2c) / (1.0 + a1 * z1c + a2 * z2c);
    }
};

// Linkwitz-Riley 24 dB/ottava: due Butterworth del secondo ordine in cascata.
struct LR4 {
    Biquad s1, s2;
    void setLowpass(double fs, double f) { s1.setLowpass(fs, f, M_SQRT1_2); s2.copyCoefs(s1); }
    void setHighpass(double fs, double f) { s1.setHighpass(fs, f, M_SQRT1_2); s2.copyCoefs(s1); }
    void reset() { s1.reset(); s2.reset(); }
    inline double process(double x) { return s2.process(s1.process(x)); }
    std::complex<double> response(double fs, double f) const { return s1.response(fs, f) * s2.response(fs, f); }
};

// Crossover a 3 bande, a somma piatta in ampiezza: la banda bassa passa per l'allpass del secondo incrocio.
class Crossover3 {
public:
    void set(double fs, double fLow, double fHigh) {
        for (int c = 0; c < 2; ++c) {
            lp1[c].setLowpass(fs, fLow); hp1[c].setHighpass(fs, fLow);
            lp2[c].setLowpass(fs, fHigh); hp2[c].setHighpass(fs, fHigh);
            apL[c].setLowpass(fs, fHigh); apH[c].setHighpass(fs, fHigh);
        }
    }
    void reset() {
        for (int c = 0; c < 2; ++c) {
            lp1[c].reset(); hp1[c].reset(); lp2[c].reset(); hp2[c].reset(); apL[c].reset(); apH[c].reset();
        }
    }
    inline void split(int ch, double x, double& lo, double& mid, double& hi) {
        double l = lp1[ch].process(x), rest = hp1[ch].process(x);
        mid = lp2[ch].process(rest);
        hi = hp2[ch].process(rest);
        lo = apL[ch].process(l) + apH[ch].process(l);
    }

private:
    LR4 lp1[2], hp1[2], lp2[2], hp2[2], apL[2], apH[2];
};

// 1.5: valore che segue il suo obiettivo con una costante di tempo (niente scalini udibili quando si gira una manopola).
// snap() lo porta subito all'obiettivo (alla preparazione o quando il modulo si accende).
struct Smoothed {
    double cur = 1, tgt = 1, k = 0;
    void setTime(double ms, double fs) { k = timeCoef(ms, fs); }
    void set(double v) { tgt = v; }
    void snap() { cur = tgt; }
    inline double next() { cur = tgt + k * (cur - tgt); return cur; }
};

// 1.5: progetto "accoppiato" di un biquad (poli dall'esponenziale dei poli analogici, numeratore scelto perche' il modulo
// coincida con quello analogico a 0 Hz, a Nyquist e a una terza frequenza). Niente "schiacciamento" delle curve vicino a
// Nyquist come nella trasformazione bilineare: campane e mensole alte restano larghe come in analogico.
// Prototipi analogici (s normalizzato con w0): campana (s^2 + s A/Q + 1)/(s^2 + s/(A Q) + 1), mensole RBJ, A = 10^(dB/40).
enum class AnalogType { Peak, LowShelf, HighShelf };
inline std::complex<double> analogResponse(AnalogType t, double f, double f0, double q, double db) {
    const double A = std::pow(10.0, db / 40.0), sa = std::sqrt(A);
    const std::complex<double> s(0.0, f / f0);
    const std::complex<double> s2 = s * s;
    switch (t) {
        case AnalogType::Peak: return (s2 + s * (A / q) + 1.0) / (s2 + s / (A * q) + 1.0);
        case AnalogType::LowShelf: return A * (s2 + s * (sa / q) + A) / (A * s2 + s * (sa / q) + 1.0);
        default: return A * (A * s2 + s * (sa / q) + 1.0) / (s2 + s * (sa / q) + A);
    }
}
// Un taglio e' l'inverso esatto dell'esaltazione con gli stessi dB (vale per campana e mensole). Si progetta sempre la
// versione con i poli piu' bassi (campana e mensola bassa: l'esaltazione; mensola alta: il taglio) e, se serve,
// si scambiano numeratore e denominatore: le curve restano giuste anche vicino a Nyquist.
inline void designMatched(Biquad& bq, AnalogType t, double fs, double f0, double q, double db);
inline void designMatchedCut(Biquad& bq, AnalogType t, double fs, double f0, double q, double db) {
    Biquad b;
    designMatched(b, t, fs, f0, q, -db);
    const double k = 1.0 / b.b0;
    bq.b0 = k; bq.b1 = b.a1 * k; bq.b2 = b.a2 * k; bq.a1 = b.b1 * k; bq.a2 = b.b2 * k;
}
inline void designMatched(Biquad& bq, AnalogType t, double fs, double f0, double q, double db) {
    if (t == AnalogType::HighShelf ? db > 0 : db < 0) { designMatchedCut(bq, t, fs, f0, q, db); return; }
    const double A = std::pow(10.0, db / 40.0);
    // poli analogici: s^2 + 2 z w s + w^2 (w in rad/campione)
    const double w0 = 2 * kPi * f0 / fs;
    double w = w0, zeta = 0.5 / q;
    if (t == AnalogType::Peak) zeta = 0.5 / (A * q);
    else if (t == AnalogType::LowShelf) w = w0 / std::sqrt(A);
    else w = w0 * std::sqrt(A);
    double a1, a2 = std::exp(-2 * zeta * w);
    if (zeta <= 1) a1 = -2 * std::exp(-zeta * w) * std::cos(w * std::sqrt(1 - zeta * zeta));
    else a1 = -2 * std::exp(-zeta * w) * std::cosh(w * std::sqrt(zeta * zeta - 1));
    // |H(e^jw)|^2 = (B0 p0 + B1 p1 + B2 p2) / (A0 p0 + A1 p1 + A2 p2), p1 = sin^2(w/2), p0 = 1 - p1, p2 = 4 p0 p1
    const double A0 = (1 + a1 + a2) * (1 + a1 + a2), A1 = (1 - a1 + a2) * (1 - a1 + a2), A2 = -4 * a2;
    auto mag2 = [&](double wd) { return std::norm(analogResponse(t, wd * fs / (2 * kPi), f0, q, db)); };
    const double wm = std::min(w0, 0.8 * kPi);  // terza frequenza: il centro (al massimo a 0,8 di Nyquist)
    const double p1 = std::sin(wm / 2) * std::sin(wm / 2), p0 = 1 - p1, p2 = 4 * p0 * p1;
    const double B0 = mag2(0) * A0, B1 = mag2(kPi) * A1;
    const double B2 = (mag2(wm) * (A0 * p0 + A1 * p1 + A2 * p2) - B0 * p0 - B1 * p1) / p2;
    const double r0 = std::sqrt(B0), r1 = std::sqrt(B1), W = 0.5 * (r0 + r1);
    const double disc = std::max(0.0, W * W + B2);
    const double b0 = 0.5 * (W + std::sqrt(disc)), b2 = W - b0, b1 = 0.5 * (r0 - r1);
    bq.b0 = b0; bq.b1 = b1; bq.b2 = b2; bq.a1 = a1; bq.a2 = a2;
}

// 1.5: ritardo fisso di D campioni su due canali (il ramo asciutto dei moduli sovracampionati)
template <int D> struct FixedDelay {
    double buf[2][D] = {};
    int pos[2] = {0, 0};
    void reset() { for (auto& b : buf) for (double& v : b) v = 0; pos[0] = pos[1] = 0; }
    inline double process(int c, double x) {
        double y = buf[c][pos[c]];
        buf[c][pos[c]] = x;
        if (++pos[c] == D) pos[c] = 0;
        return y;
    }
};

// 1.5: sovracampionatore 4x per i blocchi non lineari (saturazione, colore del compressore, clip dei transienti).
// FIR polifase a fase lineare (finestra di Kaiser, taglio a 0,92 di Nyquist originale), stesso progetto del clipper.
// Latenza esatta kTaps campioni: anche da spento il segnale passa per lo stesso ritardo (delay), cosi' la latenza
// della catena e' costante. process(c, x, f): f e' la funzione non lineare applicata a ogni campione veloce.
class Oversampler4 {
public:
    static constexpr int kTaps = 16, M = 4, N = M * kTaps + 1, T = kTaps + 1;
    // reset() prepara anche i coefficienti (calcolati una volta sola): mai nel thread audio
    void reset() { taps(); for (auto& c : ch_) c = Ch(); }
    static constexpr int latency() { return kTaps; }
    inline double delay(int c, double x) {
        Ch& h = ch_[c];
        h.ip = h.ip == 0 ? T - 1 : h.ip - 1;
        h.in[h.ip] = h.in[h.ip + T] = x;
        return h.in[h.ip + kTaps];
    }
    template <class F> inline double process(int c, double x, F&& f) {
        const auto& hc = taps();
        Ch& h = ch_[c];
        h.ip = h.ip == 0 ? T - 1 : h.ip - 1;
        h.in[h.ip] = h.in[h.ip + T] = x;
        const double* xi = h.in + h.ip;
        double y = 0;
        for (int p = 0; p < M; ++p) {
            double acc = 0;
            for (int j = 0; p + j * M < N; ++j) acc += hc[size_t(p + j * M)] * xi[j];
            double v = f(acc * M);
            h.op = h.op == 0 ? N - 1 : h.op - 1;
            h.os[h.op] = h.os[h.op + N] = v;
            if (p == 0) {
                const double* vo = h.os + h.op;
                for (int k = 0; k < N; ++k) y += hc[size_t(k)] * vo[k];
            }
        }
        return y;
    }

private:
    struct Ch {
        double in[2 * T] = {};
        double os[2 * N] = {};
        int ip = 0, op = 0;
    };
    Ch ch_[2];
    static const std::array<double, N>& taps() {
        static const std::array<double, N> h = [] {
            std::array<double, N> t{};
            const double centre = (N - 1) / 2.0, beta = 7.0, fc = 0.92 / (2.0 * M);
            auto i0 = [](double x) { double s = 1, u = 1, q = x * x / 4; for (int k = 1; k < 40; ++k) { u *= q / (double(k) * k); s += u; } return s; };
            double sum = 0;
            for (int k = 0; k < N; ++k) {
                double d = k - centre, r = d / centre;
                double sinc = d == 0 ? 2 * fc : std::sin(2 * kPi * fc * d) / (kPi * d);
                t[size_t(k)] = sinc * i0(beta * std::sqrt(std::max(0.0, 1 - r * r))) / i0(beta);
                sum += t[size_t(k)];
            }
            for (double& v : t) v /= sum;
            return t;
        }();
        return h;
    }
};

}  // namespace precision
