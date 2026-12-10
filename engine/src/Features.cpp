#include "precision/Features.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "precision/Dsp.h"
#include "precision/Loudness.h"
#include "precision/Spectrum.h"

namespace precision {

static const double kBandEdges[kFeatBands + 1] = {20, 120, 1000, 6000, 20000};
static const char* const kBandNames[kFeatBands] = {"low", "lowmid", "himid", "air"};

FeatGroup featGroup(int i) {
    if (i < kFiCrest) return kFgSpec;
    if (i < kFiMacro) return kFgCrest;
    if (i < kFiWidth) return kFgMacro;
    if (i < kFiIntegrated) return kFgWidth;
    return kFgGlobal;
}

const char* featName(int i) {
    static char names[kFeatCount][24];
    static bool done = false;
    if (!done) {
        for (int k = 0; k < kFeatSpec; ++k) {
            double f = 31.5 * std::pow(2.0, 0.5 * k);
            if (f < 1000) std::snprintf(names[k], 24, "spec %.0f", f);
            else std::snprintf(names[k], 24, "spec %.1fk", f / 1000);
        }
        for (int b = 0; b < kFeatBands; ++b) {
            std::snprintf(names[kFiCrest + b], 24, "crest %s", kBandNames[b]);
            std::snprintf(names[kFiMacro + b], 24, "macro %s", kBandNames[b]);
            std::snprintf(names[kFiWidth + b], 24, "width %s", kBandNames[b]);
        }
        const char* g[] = {"integrated", "lra", "plr", "psr", "correlation"};
        for (int k = 0; k < 5; ++k) std::snprintf(names[kFiIntegrated + k], 24, "%s", g[k]);
        done = true;
    }
    return (i >= 0 && i < kFeatCount) ? names[i] : "?";
}

static double pct(std::vector<double>& v, double p) {
    if (v.empty()) return 0;
    size_t k = size_t(std::lround(p * double(v.size() - 1)));
    std::nth_element(v.begin(), v.begin() + long(k), v.end());
    return v[k];
}

Features extractFeatures(const AudioBuffer& in, double skipSec) {
    Features f;
    const double fs = in.sampleRate;
    const size_t n = in.frames(), skip = std::min(n, size_t(std::max(0.0, skipSec) * fs));
    if (n - skip < size_t(2 * fs)) return f;
    const size_t len = n - skip;
    const float* L = in.l.data() + skip;
    const float* R = in.r.data() + skip;

    // loudness (BS.1770): integrato, LRA, true peak, breve massimo
    LoudnessMeter m;
    m.prepare(fs);
    m.process(L, R, int(len));
    double I = m.integrated();
    if (!std::isfinite(I) || I < -70) return f;
    f.v[kFiIntegrated] = I;
    f.v[kFiLra] = m.loudnessRange();
    f.v[kFiPlr] = m.truePeakDb() - I;
    f.v[kFiPsr] = m.truePeakDb() - m.shortTermMax();

    // spettro medio a mezze ottave (finestre da 4096 senza sovrapposizione), potenza L + R, rispetto al loudness
    {
        const int N = 4096;
        double lo = 31.5 * std::pow(2.0, -0.25), hi = 31.5 * std::pow(2.0, 0.5 * (kFeatSpec - 1) + 0.25);
        LogSpectrum ls(N, kFeatSpec, fs, lo, std::min(hi, 0.49 * fs));
        std::vector<float> db(kFeatSpec);
        std::vector<double> acc(kFeatSpec, 0.0);
        int frames = 0;
        for (size_t pos = 0; pos + N <= len; pos += N) {
            for (int c = 0; c < 2; ++c) {
                ls.compute((c ? R : L) + pos, db.data());
                for (int k = 0; k < kFeatSpec; ++k) acc[size_t(k)] += std::pow(10.0, db[size_t(k)] / 10.0);
            }
            ++frames;
        }
        for (int k = 0; k < kFeatSpec; ++k)
            f.v[kFiSpec + k] = frames ? 10 * std::log10(acc[size_t(k)] / (2.0 * frames) + 1e-20) - I : -100;
    }

    // per banda: Mid e Side filtrati; cresta e macrodinamica sul Mid, ampiezza = energia Side / Mid
    {
        LR4 hpM[kFeatBands], lpM[kFeatBands], hpS[kFeatBands], lpS[kFeatBands];
        for (int b = 0; b < kFeatBands; ++b) {
            double lo = kBandEdges[b], hi = std::min(kBandEdges[b + 1], 0.45 * fs);
            hpM[b].setHighpass(fs, lo); lpM[b].setLowpass(fs, hi);
            hpS[b].setHighpass(fs, lo); lpS[b].setLowpass(fs, hi);
        }
        const size_t w10 = std::max<size_t>(1, size_t(0.01 * fs)), w400 = std::max<size_t>(1, size_t(0.4 * fs));
        std::vector<double> peaks[kFeatBands], rms[kFeatBands];
        double em[kFeatBands] = {}, es[kFeatBands] = {}, pk[kFeatBands] = {}, e4[kFeatBands] = {};
        double ll = 0, rr = 0, lr = 0;
        std::vector<double> winPeaks[kFeatBands];
        for (size_t i = 0; i < len; ++i) {
            double l = L[i], r = R[i], mid = 0.5 * (l + r), side = 0.5 * (l - r);
            ll += l * l; rr += r * r; lr += l * r;
            for (int b = 0; b < kFeatBands; ++b) {
                double x = lpM[b].process(hpM[b].process(mid)), s = lpS[b].process(hpS[b].process(side));
                em[b] += x * x; es[b] += s * s; e4[b] += x * x;
                pk[b] = std::max(pk[b], std::fabs(x));
            }
            if ((i + 1) % w10 == 0) for (int b = 0; b < kFeatBands; ++b) { winPeaks[b].push_back(pk[b]); pk[b] = 0; }
            if ((i + 1) % w400 == 0)
                for (int b = 0; b < kFeatBands; ++b) {
                    rms[b].push_back(std::sqrt(e4[b] / double(w400)));
                    // picco massimo dei 10 ms dentro questa finestra
                    double mx = 0;
                    for (double p : winPeaks[b]) mx = std::max(mx, p);
                    peaks[b].push_back(mx);
                    winPeaks[b].clear(); e4[b] = 0;
                }
        }
        f.v[kFiCorrelation] = (ll > 0 && rr > 0) ? lr / std::sqrt(ll * rr) : 1;
        for (int b = 0; b < kFeatBands; ++b) {
            f.v[kFiWidth + b] = em[b] > 1e-14 ? clampd(10 * std::log10((es[b] + 1e-20) / em[b]), -40, 10) : -40;
            // parti forti: la meta' delle finestre con piu' energia
            std::vector<size_t> idx(rms[b].size());
            for (size_t k = 0; k < idx.size(); ++k) idx[k] = k;
            std::sort(idx.begin(), idx.end(), [&](size_t a, size_t c) { return rms[b][a] > rms[b][c]; });
            std::vector<double> crest, lv;
            for (size_t k = 0; k < idx.size(); ++k) {
                double rm = rms[b][idx[k]];
                if (rm < 1e-6) continue;
                lv.push_back(linToDb(rm));
                if (k < std::max<size_t>(1, idx.size() / 2)) crest.push_back(linToDb(peaks[b][idx[k]]) - linToDb(rm));
            }
            f.v[kFiCrest + b] = crest.empty() ? 0 : pct(crest, 0.5);
            f.v[kFiMacro + b] = lv.size() < 3 ? 0 : pct(lv, 0.9) - pct(lv, 0.1);
        }
    }
    f.valid = true;
    return f;
}

std::string featuresToJson(const Features& f) {
    std::string s = "{\"valid\":";
    s += f.valid ? "true" : "false";
    s += ",\"v\":[";
    char buf[32];
    for (int i = 0; i < kFeatCount; ++i) { std::snprintf(buf, sizeof buf, "%s%.3f", i ? "," : "", f.v[i]); s += buf; }
    return s + "]}";
}

}  // namespace precision

// ======== 1.6 ML (agente 4B): descrittore della produzione ========
#include "precision/Spectrum.h"
namespace precision {

static double bandEnergyDb(const AudioBuffer& a, double lo, double hi, bool midOnly) {
    LR4 hp[2], lp[2];
    for (int c = 0; c < 2; ++c) { hp[c].setHighpass(a.sampleRate, lo); lp[c].setLowpass(a.sampleRate, std::min(hi, 0.45 * a.sampleRate)); }
    double e = 0;
    for (size_t i = 0; i < a.frames(); ++i) {
        if (midOnly) { double x = lp[0].process(hp[0].process(0.5 * (a.l[i] + a.r[i]))); e += x * x; }
        else { double x = lp[0].process(hp[0].process(a.l[i])), y = lp[1].process(hp[1].process(a.r[i])); e += x * x + y * y; }
    }
    return 10 * std::log10(e / double(std::max<size_t>(1, a.frames())) + 1e-30);
}

Production describeProduction(const AudioBuffer& in, const AudioBuffer* vocals) {
    Production p;
    const double fs = in.sampleRate;
    const size_t n = in.frames();
    if (n < size_t(2 * fs)) return p;
    // banda utile: spettro medio (FFT 4096, Hann, L+R); la frequenza piu' alta sopra 10 kHz ancora entro 35 dB dal livello 8-11 kHz
    {
        const int N = 4096;
        Fft fft(N);
        std::vector<std::complex<double>> b(N);
        std::vector<double> acc(N / 2, 0.0), w(N);
        for (int i = 0; i < N; ++i) w[size_t(i)] = 0.5 - 0.5 * std::cos(2 * M_PI * i / N);
        const size_t hop = std::max<size_t>(N, n / 400);  // al massimo ~400 finestre
        for (size_t s0 = 0; s0 + N <= n; s0 += hop)
            for (int c = 0; c < 2; ++c) {
                const float* x = (c ? in.r.data() : in.l.data()) + s0;
                for (int i = 0; i < N; ++i) b[size_t(i)] = double(x[i]) * w[size_t(i)];
                fft.transform(b.data());
                for (int k = 0; k < N / 2; ++k) acc[size_t(k)] += std::norm(b[size_t(k)]);
            }
        auto lvl = [&](double f0, double f1) {
            int k0 = std::max(1, int(f0 * N / fs)), k1 = std::min(N / 2 - 1, int(f1 * N / fs));
            double e = 0; for (int k = k0; k <= k1; ++k) e += acc[size_t(k)];
            return 10 * std::log10(e / std::max(1, k1 - k0 + 1) + 1e-30);
        };
        const double ref = lvl(8000, 11000);
        double bw = 10000;
        for (double f = 10000; f + 250 < std::min(22000.0, 0.5 * fs); f += 250)
            if (lvl(f, f + 250) > ref - 35) bw = f + 250;
        p.bandwidth = bw;
        p.lossy = fs >= 40000 && bw < 17000;
    }
    p.lowEnd = bandEnergyDb(in, 20, 120, false) - bandEnergyDb(in, 20, 20000, false);
    p.brightness = bandEnergyDb(in, 2000, 8000, false) - bandEnergyDb(in, 125, 500, false);  // 2 ottave ciascuna
    // sibilanti: p95 - mediana del rapporto (5-11 kHz) / (1-4 kHz) sul Mid, finestre da 20 ms con la voce presente
    if (p.bandwidth >= 11500) {
        LR4 h1, l1, h2, l2;
        h1.setHighpass(fs, 5000); l1.setLowpass(fs, std::min(11000.0, 0.45 * fs));
        h2.setHighpass(fs, 1000); l2.setLowpass(fs, 4000);
        const size_t win = std::max<size_t>(1, size_t(0.02 * fs));
        std::vector<double> r, lv;
        double es = 0, em = 0;
        for (size_t i = 0; i < n; ++i) {
            double m = 0.5 * (in.l[i] + in.r[i]), a = l1.process(h1.process(m)), c = l2.process(h2.process(m));
            es += a * a; em += c * c;
            if ((i + 1) % win == 0) {
                if (em > 1e-12) { r.push_back(10 * std::log10((es + 1e-20) / em)); lv.push_back(10 * std::log10(em / double(win))); }
                es = em = 0;
            }
        }
        if (r.size() > 50) {
            std::vector<double> s = lv;
            std::sort(s.begin(), s.end());
            const double gate = s[s.size() / 4];  // le finestre piu' deboli (pause) non contano
            std::vector<double> rr;
            for (size_t k = 0; k < r.size(); ++k) if (lv[k] >= gate) rr.push_back(r[k]);
            std::sort(rr.begin(), rr.end());
            if (rr.size() > 20) p.sibilance = rr[size_t(0.95 * double(rr.size() - 1))] - rr[rr.size() / 2];
        }
    }
    // voce rispetto al beat: finestre da 1 s con la voce entro 20 dB dal suo massimo
    if (vocals && vocals->frames() > 0) {
        const size_t m = std::min(n, vocals->frames()), win = std::max<size_t>(1, size_t(fs));
        std::vector<double> v, b;
        double ev = 0, eb = 0;
        for (size_t i = 0; i < m; ++i) {
            double vl = vocals->l[i], vr = vocals->r[i], rl = in.l[i] - vl, rr = in.r[i] - vr;
            ev += vl * vl + vr * vr; eb += rl * rl + rr * rr;
            if ((i + 1) % win == 0) { v.push_back(10 * std::log10(ev / double(win) + 1e-14)); b.push_back(10 * std::log10(eb / double(win) + 1e-14)); ev = eb = 0; }
        }
        double mx = -300;
        for (double x : v) mx = std::max(mx, x);
        std::vector<double> d;
        for (size_t k = 0; k < v.size(); ++k) if (v[k] > mx - 20 && b[k] > -100) d.push_back(v[k] - b[k]);
        if (d.size() >= 5) { std::sort(d.begin(), d.end()); p.vocalToBeat = d[d.size() / 2]; }
    }
    return p;
}

std::string productionToJson(const Production& p) {
    char b[512];
    auto num = [](double x) { char t[32]; if (std::isfinite(x)) std::snprintf(t, sizeof t, "%.3f", x); else std::snprintf(t, sizeof t, "null"); return std::string(t); };
    std::snprintf(b, sizeof b, "{\"vocalToBeat\":%s,\"sibilance\":%s,\"lowEnd\":%s,\"brightness\":%s,\"bandwidth\":%s,\"lossy\":%s}",
                  num(p.vocalToBeat).c_str(), num(p.sibilance).c_str(), num(p.lowEnd).c_str(), num(p.brightness).c_str(),
                  num(p.bandwidth).c_str(), p.lossy ? "true" : "false");
    return b;
}

}  // namespace precision
// ======== fine 1.6 ML ========
