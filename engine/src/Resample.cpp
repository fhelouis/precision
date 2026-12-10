#include "precision/Resample.h"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <vector>

namespace precision {

static double besselI0(double x) {  // serie di potenze, converge in fretta per gli x della finestra
    double s = 1, t = 1, y = x * x / 4;
    for (int k = 1; k < 200; ++k) { t *= y / (double(k) * double(k)); s += t; if (t < 1e-21 * s) break; }
    return s;
}

bool resample(const AudioBuffer& in, double outRate, AudioBuffer& out, std::string& err) {
    const long fi = std::lround(in.sampleRate), fo = std::lround(outRate);
    if (fi <= 0 || fo <= 0) { err = "invalid sample rate"; return false; }
    if (fi == fo) { out = in; return true; }
    const long g = std::gcd(fi, fo), L = fo / g, M = fi / g;
    if (L > 2000 || M > 4000) { err = "unsupported sample-rate ratio"; return false; }

    // filtro prototipo alla frequenza L*fi: passa fino a 0,4535*min, ferma da 0,5*min
    const double fmin = double(std::min(fi, fo)), F = double(L) * double(fi);
    const double pass = 0.4535 * fmin, stop = 0.5 * fmin, A = 150.0;
    const double beta = 0.1102 * (A - 8.7);
    const double fc = 0.5 * (pass + stop) / F;              // taglio normalizzato (cicli/campione a F)
    const double dw = 2.0 * M_PI * (stop - pass) / F;
    int taps = int(std::ceil((A - 7.95) / (2.285 * dw))) + 1;
    int perPhase = (taps + int(L) - 1) / int(L);
    taps = perPhase * int(L);
    const int tl = (taps % 2) ? taps : taps - 1;          // lunghezza dispari: centro su un campione intero
    const double centre = 0.5 * double(tl - 1);
    // h[k], k = 0..taps-1, raggruppato per fase: ph[p][j] = h[p + j*L]
    std::vector<double> h(static_cast<size_t>(taps));
    for (int k = 0; k < tl; ++k) {
        double t = double(k) - centre, s = t == 0 ? 2 * fc : std::sin(2 * M_PI * fc * t) / (M_PI * t);
        double r = t / (centre + 1e-12), w = std::fabs(r) <= 1 ? besselI0(beta * std::sqrt(1 - r * r)) / besselI0(beta) : 0;
        h[size_t(k)] = s * w * double(L);  // guadagno L: compensa l'inserimento di zeri
    }
    std::vector<double> ph(static_cast<size_t>(taps));
    for (int p = 0; p < L; ++p)
        for (int j = 0; j < perPhase; ++j) ph[size_t(p * perPhase + j)] = h[size_t(p + j * L)];

    const size_t n = in.frames();
    const size_t nOut = size_t(std::floor(double(n) * double(L) / double(M)));
    out.sampleRate = double(fo);
    out.l.assign(nOut, 0.0f);
    out.r.assign(nOut, 0.0f);
    // uscita m: posizione nel segnale a F = m*M + centre (filtro centrato, nessun ritardo)
    const long long D = (long long)std::llround(centre);
    for (size_t m = 0; m < nOut; ++m) {
        const long long t = (long long)m * M + D;        // indice a F dell'uscita (piu' il centro)
        const int p = int(t % L);                         // fase
        const long long base = t / L;                     // campione d'ingresso piu' recente
        const double* c = &ph[size_t(p * perPhase)];
        double sl = 0, sr = 0;
        for (int j = 0; j < perPhase; ++j) {
            const long long k = base - j;
            if (k < 0) break;
            if (k >= (long long)n) continue;
            sl += c[j] * double(in.l[size_t(k)]);
            sr += c[j] * double(in.r[size_t(k)]);
        }
        out.l[m] = float(sl);
        out.r[m] = float(sr);
    }
    return true;
}

}  // namespace precision
