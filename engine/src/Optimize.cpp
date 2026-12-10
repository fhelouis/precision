#include "precision/Optimize.h"

#include <algorithm>
#include <functional>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <numeric>
#include <random>
#include <thread>

#include "precision/Chain.h"
#include "precision/Dsp.h"
#include "precision/Spectrum.h"

namespace precision {

namespace {

// ---------- variabili dell'ottimizzatore: parametro, intervallo, scala logaritmica
struct Var {
    double Params::*f;
    double lo, hi;
    bool log;
    const char* name;
};

std::vector<Var> variables(const Params& s) {
    std::vector<Var> v;
    auto rel = [&](double Params::*f, double down, double up, double lo, double hi, const char* n) {
        v.push_back({f, std::max(lo, s.*f - down), std::min(hi, s.*f + up), false, n});
    };
    if (s.eqOn >= 0.5) {
        rel(&Params::lowShelfGain, 2, 2, -9, 9, "EQ low shelf");
        rel(&Params::lowMidGain, 2, 2, -9, 9, "EQ low mid");
        rel(&Params::highMidGain, 2, 2, -9, 9, "EQ high mid");
        rel(&Params::highShelfGain, 2, 2, -9, 9, "EQ high shelf");
        v.push_back({&Params::lowShelfFreq, 40, 200, true, "EQ low shelf freq"});
        v.push_back({&Params::highMidFreq, 1500, 6000, true, "EQ high mid freq"});
        v.push_back({&Params::highShelfFreq, 6000, 16000, true, "EQ high shelf freq"});
    }
    if (s.msOn >= 0.5) {
        rel(&Params::msSideHighGain, 3, 3, -4, 6, "M/S side air");
        if (s.msMidGain != 0) rel(&Params::msMidGain, 3, 3, -6, 6, "M/S mid presence");
    }
    if (s.glueOn >= 0.5 && s.glueOn < 1.5) {
        rel(&Params::glueThreshold, 8, 8, -40, 0, "Glue threshold");
        v.push_back({&Params::glueRatio, 1.3, 4, true, "Glue ratio"});
        v.push_back({&Params::glueAttack, 1, 60, true, "Glue attack"});
    }
    if (s.compOn >= 0.5) {
        rel(&Params::lowThreshold, 8, 6, -60, 0, "MB low threshold");
        rel(&Params::midThreshold, 8, 6, -60, 0, "MB mid threshold");
        rel(&Params::highThreshold, 8, 6, -60, 0, "MB high threshold");
        v.push_back({&Params::midRatio, 1.05, 2.5, true, "MB ratio"});  // un solo rapporto per le tre bande
    }
    if (s.satOn >= 0.5 && s.satOn < 1.5) {
        v.push_back({&Params::satDrive, 0, 8, false, "Colour drive"});
        v.push_back({&Params::satMix, 0, 100, false, "Colour mix"});
    }
    if (s.colorOn >= 0.5 && s.colorOn < 1.5) {
        rel(&Params::colorThreshold, 6, 6, -40, 0, "Colour threshold");
        v.push_back({&Params::colorDrive, 0, 60, false, "Colour comp drive"});
    }
    if (s.clipOn >= 0.5 && s.clipOn < 1.5) rel(&Params::clipThreshold, 2, 3, -12, 0, "Clipper threshold");
    if (s.widthOn >= 0.5) v.push_back({&Params::width, 0.7, 1.45, false, "Stereo width"});
    v.push_back({&Params::limiterRelease, 50, std::max(150.0, s.limiterRelease * 1.5), true, "Limiter release"});
    if (s.clipOn >= 0.5 && s.clipOn < 1.5) v.push_back({&Params::clipKnee, 0, 100, false, "Clipper knee"});
    rel(&Params::gain, 6, 6, -12, 24, "Gain into limiter");
    return v;
}

double toUnit(const Var& v, double x) {
    if (v.hi <= v.lo) return 0.5;
    if (v.log) return (std::log(std::max(x, 1e-9)) - std::log(v.lo)) / (std::log(v.hi) - std::log(v.lo));
    return (x - v.lo) / (v.hi - v.lo);
}
double fromUnit(const Var& v, double u) {
    // riflessione ai bordi: il punto resta nell'intervallo senza ammucchiarsi sul limite
    u = std::fmod(std::fabs(u), 2.0);
    if (u > 1) u = 2 - u;
    if (v.log) return std::exp(std::log(v.lo) + u * (std::log(v.hi) - std::log(v.lo)));
    return v.lo + u * (v.hi - v.lo);
}
Params apply(const Params& base, const std::vector<Var>& vars, const std::vector<double>& u) {
    Params p = base;
    for (size_t i = 0; i < vars.size(); ++i) {
        double x = fromUnit(vars[i], u[i]), step;
        // passi leggibili (e che il salvataggio del progetto conserva): Hz interi o a 10 Hz, 0,1 dB, 0,05 di rapporto, ms interi
        if (vars[i].log && vars[i].hi >= 1000) step = 10;
        else if (vars[i].log && vars[i].hi >= 20) step = 1;
        else if (vars[i].log) step = 0.05;
        else if (vars[i].hi - vars[i].lo >= 50) step = 1;
        else if (vars[i].hi - vars[i].lo <= 1.5) step = 0.01;
        else step = 0.1;
        p.*(vars[i].f) = clampd(std::round(x / step) * step, vars[i].lo, vars[i].hi);
    }
    p.lowRatio = p.highRatio = p.midRatio;
    return p;
}

// ---------- spezzoni: la parte piu' forte e una parte di livello medio, ciascuna con 1,5 s di assestamento
struct Excerpt { AudioBuffer audio; size_t preroll; };

std::vector<Excerpt> pickExcerpts(const AudioBuffer& in, double totalSec) {
    std::vector<Excerpt> out;
    const double fs = in.sampleRate, dur = in.seconds();
    const double pre = 1.5;
    if (dur <= totalSec + 2 * pre) {  // brano corto: tutto
        out.push_back({in, 0});
        return out;
    }
    LoudnessCurve lc = loudnessCurve(in, 0.5);
    const auto& st = lc.shortTerm;
    auto bestWindow = [&](double sec, auto score) {
        int w = std::max(1, int(sec / lc.step)), best = 0;
        double bs = -1e300;
        for (int i = 0; i + w <= int(st.size()); ++i) {
            double s = 0;
            for (int k = i; k < i + w; ++k) s += std::max(-70.0f, st[size_t(k)]);
            s = score(s / w, i);
            if (s > bs) { bs = s; best = i; }
        }
        return best * lc.step;
    };
    std::vector<float> sorted(st.begin(), st.end());
    std::sort(sorted.begin(), sorted.end());
    double median = sorted.empty() ? -20 : sorted[sorted.size() / 2];
    double loudSec = 0.6 * totalSec, midSec = totalSec - loudSec;
    double t0 = bestWindow(loudSec, [](double m, int) { return m; });
    double t1 = bestWindow(midSec, [&](double m, int i) {
        double t = i * lc.step, overlap = (t < t0 + loudSec && t + midSec > t0) ? 1e3 : 0;
        return -std::fabs(m - median) - overlap;
    });
    for (auto [t, len] : {std::pair<double, double>{t0, loudSec}, {t1, midSec}}) {
        double a = std::max(0.0, t - pre), b = std::min(dur, t + len);
        size_t s0 = size_t(a * fs), s1 = size_t(b * fs);
        Excerpt e;
        e.audio.sampleRate = fs;
        e.audio.l.assign(in.l.begin() + long(s0), in.l.begin() + long(s1));
        e.audio.r.assign(in.r.begin() + long(s0), in.r.begin() + long(s1));
        e.preroll = size_t((t - a) * fs);
        out.push_back(std::move(e));
    }
    return out;
}

AudioBuffer joinExcerpts(const std::vector<Excerpt>& ex) {
    AudioBuffer all;
    all.sampleRate = ex.empty() ? 48000 : ex[0].audio.sampleRate;
    for (const auto& e : ex) {
        all.l.insert(all.l.end(), e.audio.l.begin() + long(e.preroll), e.audio.l.end());
        all.r.insert(all.r.end(), e.audio.r.begin() + long(e.preroll), e.audio.r.end());
    }
    return all;
}

// Livelli (dB) della banda della voce (300 Hz - 4 kHz, Mid) ogni 50 ms
std::vector<double> voiceLevels(const AudioBuffer& a) {
    LR4 hp, lp;
    hp.setHighpass(a.sampleRate, 300); lp.setLowpass(a.sampleRate, 4000);
    const size_t win = std::max<size_t>(1, size_t(0.05 * a.sampleRate));
    std::vector<double> v;
    double e = 0;
    for (size_t i = 0; i < a.frames(); ++i) {
        double x = lp.process(hp.process(0.5 * (a.l[i] + a.r[i])));
        e += x * x;
        if ((i + 1) % win == 0) { v.push_back(10 * std::log10(e / double(win) + 1e-14)); e = 0; }
    }
    return v;
}

AudioBuffer renderExcerpts(const std::vector<Excerpt>& ex, const Params& p) {
    AudioBuffer all;
    all.sampleRate = ex.empty() ? 48000 : ex[0].audio.sampleRate;
    for (const auto& e : ex) {
        AudioBuffer o = renderFast(e.audio, p);
        all.l.insert(all.l.end(), o.l.begin() + long(e.preroll), o.l.end());
        all.r.insert(all.r.end(), o.r.begin() + long(e.preroll), o.r.end());
    }
    return all;
}

// ---------- autovalori di una matrice simmetrica (Jacobi ciclico): A = V diag(d) V^T
void eigenSym(std::vector<double> A, int n, std::vector<double>& d, std::vector<double>& V) {
    V.assign(size_t(n * n), 0.0);
    for (int i = 0; i < n; ++i) V[size_t(i * n + i)] = 1;
    for (int sweep = 0; sweep < 60; ++sweep) {
        double off = 0;
        for (int i = 0; i < n; ++i) for (int j = i + 1; j < n; ++j) off += A[size_t(i * n + j)] * A[size_t(i * n + j)];
        if (off < 1e-22) break;
        for (int p = 0; p < n; ++p)
            for (int q = p + 1; q < n; ++q) {
                double apq = A[size_t(p * n + q)];
                if (std::fabs(apq) < 1e-300) continue;
                double app = A[size_t(p * n + p)], aqq = A[size_t(q * n + q)];
                double th = 0.5 * (aqq - app) / apq;
                double t = (th >= 0 ? 1 : -1) / (std::fabs(th) + std::sqrt(th * th + 1));
                double c = 1 / std::sqrt(t * t + 1), s = t * c;
                for (int k = 0; k < n; ++k) {
                    double akp = A[size_t(k * n + p)], akq = A[size_t(k * n + q)];
                    A[size_t(k * n + p)] = c * akp - s * akq;
                    A[size_t(k * n + q)] = s * akp + c * akq;
                }
                for (int k = 0; k < n; ++k) {
                    double apk = A[size_t(p * n + k)], aqk = A[size_t(q * n + k)];
                    A[size_t(p * n + k)] = c * apk - s * aqk;
                    A[size_t(q * n + k)] = s * apk + c * aqk;
                }
                for (int k = 0; k < n; ++k) {
                    double vkp = V[size_t(k * n + p)], vkq = V[size_t(k * n + q)];
                    V[size_t(k * n + p)] = c * vkp - s * vkq;
                    V[size_t(k * n + q)] = s * vkp + c * vkq;
                }
            }
    }
    d.resize(size_t(n));
    for (int i = 0; i < n; ++i) d[size_t(i)] = std::max(1e-20, A[size_t(i * n + i)]);
}

// peso di ogni gruppo di misure nella distanza dal bersaglio (somma delle medie dei quadrati)
double groupWeight(FeatGroup g) {
    switch (g) {
        case kFgSpec: return 3.0;
        case kFgCrest: return 2.0;
        case kFgMacro: return 1.0;
        case kFgWidth: return 1.5;
        default: return 2.0;
    }
}

struct Scorer {
    LearnTarget target;
    double bias[kFeatCount] = {};  // brano intero - spezzoni (con le impostazioni di partenza)
    double loudTarget = -14, ceiling = -1, minLra = 0;
    std::vector<double> u0;
    std::vector<double> inVoice;  // livelli della banda della voce negli spezzoni del mix
    AudioBuffer mixEx;            // 1.5: gli spezzoni del mix, riferimento per la distorsione

    // 1.5: penalita' di saturazione: bassi oltre -13 dB, medio-bassi oltre -11 dB di residuo non lineare (Distortion).
    // Il master di Feliciano del 17 marzo sta a -13,3 / -11,5; PRECISION 1.4 a -9,7 nei bassi ("troppo saturo").
    double dirt(const AudioBuffer& out) const {
        if (mixEx.frames() == 0) return 0;
        Distortion d = distortion(mixEx, out);
        double a = std::max(0.0, d.v[0] + 13.0), b = std::max(0.0, d.v[1] + 11.0);
        return 3.0 * a * a + 2.0 * b * b;
    }
    double voiceGate = -60;

    // Pompaggio (dB): quanto varia nel tempo il guadagno applicato alla banda della voce (uscita - ingresso),
    // sulle finestre dove la voce c'e'. Una catena che "respira" con il basso alza e abbassa la voce: valore alto.
    double pumping(const AudioBuffer& out) const {
        std::vector<double> o = voiceLevels(out);
        size_t n = std::min(o.size(), inVoice.size());
        double s = 0, s2 = 0, c = 0;
        for (size_t i = 0; i < n; ++i) {
            if (inVoice[i] < voiceGate) continue;
            double d = o[i] - inVoice[i];
            s += d; s2 += d * d; c += 1;
        }
        if (c < 10) return 0;
        double m = s / c;
        return std::sqrt(std::max(0.0, s2 / c - m * m));
    }

    double distance(const Features& f, double* groups = nullptr) const {
        double sum[5] = {}, cnt[5] = {};
        for (int i = 0; i < kFeatCount; ++i) {
            if (i == kFiIntegrated) continue;
            double z = (f.v[i] + bias[i] - target.mu[i]) / target.sigma[i];
            z = std::fabs(z) < 3 ? z * z : 6 * std::fabs(z) - 9;  // Huber: un valore strano non comanda tutto
            int g = featGroup(i);
            sum[g] += z; cnt[g] += 1;
        }
        double d = 0;
        for (int g = 0; g < 5; ++g) {
            double v = cnt[g] ? sum[g] / cnt[g] : 0;
            if (groups) groups[g] = v;
            d += groupWeight(FeatGroup(g)) * v;
        }
        return d;
    }
    double loss(const Features& f, const std::vector<double>& u, double pump) const {
        if (!f.valid) return 1e9;
        double l = distance(f);
        l += 3.0 * (pump / 1.5) * (pump / 1.5);  // la voce non deve salire e scendere con il basso
        double lra = f.v[kFiLra] + bias[kFiLra];
        if (lra < minLra) l += 3.0 * (minLra - lra) * (minLra - lra);  // macrodinamica conservata
        double eI = (f.v[kFiIntegrated] + bias[kFiIntegrated] - loudTarget) / 0.3;
        l += 2.0 * eI * eI;
        double tp = f.v[kFiPlr] + f.v[kFiIntegrated] + bias[kFiIntegrated];  // true peak stimato
        if (tp > ceiling + 0.05) l += 40 * (tp - ceiling) * (tp - ceiling);
        double reg = 0;
        for (size_t i = 0; i < u.size(); ++i) reg += (u[i] - u0[i]) * (u[i] - u0[i]) / (0.25 * 0.25);
        l += 0.5 * reg / std::max<size_t>(1, u.size());  // resta vicino alle scelte dell'assistente se non serve cambiare
        return l;
    }
};

}  // namespace

OptimizeResult optimizeMaster(const AudioBuffer& in, const Params& start, Style style, const OptimizeOptions& opt) {
    OptimizeResult res;
    res.params = start;
    if (!opt.model || !opt.model->loaded) { res.notes.push_back("Learned model not available: optimizer skipped."); return res; }
    res.mix = extractFeatures(in);
    if (!res.mix.valid) { res.notes.push_back("Track too short or silent: optimizer skipped."); return res; }
    Scorer sc;
    sc.target = opt.model->predict(res.mix, style, opt.targetLufs);
    if (!sc.target.valid) { res.notes.push_back("Learned model has no data for this genre: optimizer skipped."); return res; }
    // ======== 1.6 ML (agente 4B): bersaglio verso il riferimento ========
    if (opt.reference && opt.reference->valid) {
        const Features& rf = *opt.reference;
        for (int i = 0; i < kFeatCount; ++i) {
            if (i == kFiIntegrated) continue;
            const FeatGroup g = featGroup(i);
            double w = g == kFgSpec ? 0.5 : g == kFgCrest ? 0.6 : g == kFgWidth ? 0.6 : g == kFgMacro ? 0.3 : 0.6;
            if (i == kFiLra) w = 0.3;
            // file compresso: niente alti (spettro sopra ~10 kHz, ampiezza degli alti: il joint stereo li stringe)
            if (opt.referenceLossy && ((g == kFgSpec && i >= kFiSpec + 17) || i == kFiWidth + kFeatBands - 1)) w = 0;
            // il riferimento ha il suo loudness: le misure di dinamica si spostano all'obiettivo con la pendenza appresa
            const double v = rf.v[i] + opt.model->slope[i] * (opt.targetLufs - rf.v[kFiIntegrated]);
            sc.target.mu[i] = (1 - w) * sc.target.mu[i] + w * v;
        }
        res.notes.push_back("Machine learning: the target also follows the reference (crest, width per band, dynamics, tonal shape).");
    }
    // ======== fine 1.6 ML ========
    res.target = sc.target;
    sc.ceiling = opt.ceiling;

    std::vector<Excerpt> ex = pickExcerpts(in, opt.excerptSec);
    // scarto spezzoni / brano intero con le impostazioni di partenza: corregge le misure fatte sugli spezzoni
    AudioBuffer startEx = renderExcerpts(ex, start);
    Features full = extractFeatures(renderFast(in, start)), part = extractFeatures(startEx);
    if (!full.valid || !part.valid) { res.notes.push_back("Optimizer: excerpt analysis failed."); return res; }
    for (int i = 0; i < kFeatCount; ++i) sc.bias[i] = full.v[i] - part.v[i];
    sc.loudTarget = opt.targetLufs;
    sc.minLra = opt.minLra;
    {
        sc.mixEx = joinExcerpts(ex);
        const AudioBuffer& mixEx = sc.mixEx;
        sc.inVoice = voiceLevels(mixEx);
        std::vector<double> sorted = sc.inVoice;
        std::sort(sorted.begin(), sorted.end());
        if (!sorted.empty()) sc.voiceGate = sorted[sorted.size() / 2];  // meta' piu' forte
    }

    std::vector<Var> vars = variables(start);
    const int n = int(vars.size());
    res.dims = n;
    sc.u0.resize(size_t(n));
    for (int i = 0; i < n; ++i) sc.u0[size_t(i)] = clampd(toUnit(vars[size_t(i)], start.*(vars[size_t(i)].f)), 0, 1);
    res.lossStart = sc.loss(part, sc.u0, sc.pumping(startEx)) + sc.dirt(startEx);

    // ---------- CMA-ES (mu/mu_w, lambda), passi standard di Hansen (2016)
    unsigned hw = std::thread::hardware_concurrency();
    int threads = opt.threads > 0 ? opt.threads : int(std::max(1u, std::min(hw ? hw : 4u, 16u)));
    int lambda = std::max(4 + int(3 * std::log(double(n))), std::min(16, threads * 2));
    int mu = lambda / 2;
    std::vector<double> w(static_cast<size_t>(mu));
    for (int i = 0; i < mu; ++i) w[size_t(i)] = std::log(mu + 0.5) - std::log(i + 1.0);
    double ws = std::accumulate(w.begin(), w.end(), 0.0);
    for (double& x : w) x /= ws;
    double mueff = 0;
    for (double x : w) mueff += x * x;
    mueff = 1 / mueff;
    double cc = (4 + mueff / n) / (n + 4 + 2 * mueff / n), cs = (mueff + 2) / (n + mueff + 5);
    double c1 = 2 / ((n + 1.3) * (n + 1.3) + mueff);
    double cmu = std::min(1 - c1, 2 * (mueff - 2 + 1 / mueff) / ((n + 2) * (n + 2) + mueff));
    double damps = 1 + 2 * std::max(0.0, std::sqrt((mueff - 1) / (n + 1)) - 1) + cs;
    double chiN = std::sqrt(double(n)) * (1 - 1.0 / (4 * n) + 1.0 / (21.0 * n * n));

    std::vector<double> m = sc.u0, pc(size_t(n), 0), ps(size_t(n), 0), C(size_t(n * n), 0), B, D;
    for (int i = 0; i < n; ++i) C[size_t(i * n + i)] = 1;
    double sigma = 0.15;
    std::mt19937 rng(20261203u);
    std::normal_distribution<double> N01;
    std::vector<double> bestU = sc.u0;
    double bestL = res.lossStart;
    int gens = std::max(1, opt.maxEvals / lambda), evals = 0;

    for (int g = 0; g < gens; ++g) {
        eigenSym(C, n, D, B);
        std::vector<double> sq(static_cast<size_t>(n));
        for (int i = 0; i < n; ++i) sq[size_t(i)] = std::sqrt(D[size_t(i)]);
        std::vector<std::vector<double>> zs(static_cast<size_t>(lambda), std::vector<double>(static_cast<size_t>(n))), ys = zs, us = zs;
        for (int k = 0; k < lambda; ++k) {
            for (int i = 0; i < n; ++i) zs[size_t(k)][size_t(i)] = N01(rng);
            for (int i = 0; i < n; ++i) {
                double y = 0;
                for (int j = 0; j < n; ++j) y += B[size_t(i * n + j)] * sq[size_t(j)] * zs[size_t(k)][size_t(j)];
                ys[size_t(k)][size_t(i)] = y;
                us[size_t(k)][size_t(i)] = m[size_t(i)] + sigma * y;
            }
        }
        // valutazione in parallelo: ogni prova rende gli spezzoni con la sua catena e li misura
        // 1.6: due fasi a grana fine, stesso risultato bit per bit della 1.5 ma i core lavorano tutti: prima si rende ogni
        // spezzone di ogni prova come compito a se' (lambda x spezzoni, il piu' lungo per primo), poi si misura ogni prova.
        // Prima (una prova per compito, 16 prove su 11 core) un giro su quattro dei core restava fermo.
        std::vector<double> L(size_t(lambda), 1e9);
        for (auto& u : us) for (double& x : u) { x = std::fmod(std::fabs(x), 2.0); if (x > 1) x = 2 - x; }
        const int nex = int(ex.size()), tasks = lambda * nex;
        std::vector<AudioBuffer> parts(static_cast<size_t>(tasks));
        std::vector<Params> pars(static_cast<size_t>(lambda));
        for (int k = 0; k < lambda; ++k) pars[size_t(k)] = apply(start, vars, us[size_t(k)]);
        auto runPool = [&](int count, const std::function<void(int)>& fn) {
            std::atomic<int> next{0};
            auto work = [&]() {
                RenderSerialScope serial;  // il pool e' gia' parallelo
                for (int t; (t = next++) < count;) fn(t);
            };
            std::vector<std::thread> pool;
            for (int t = 0; t < std::min(threads, count); ++t) pool.emplace_back(work);
            for (auto& t : pool) t.join();
        };
        auto tp0 = std::chrono::steady_clock::now();
        runPool(tasks, [&](int t) {  // t = e * lambda + k: tutti gli spezzoni 0 (i piu' lunghi), poi gli 1
            int e = t / lambda, k = t % lambda;
            parts[size_t(k * nex + e)] = renderFast(ex[size_t(e)].audio, pars[size_t(k)]);
        });
        auto tp1 = std::chrono::steady_clock::now();
        runPool(lambda, [&](int k) {
            AudioBuffer o;
            o.sampleRate = ex.empty() ? 48000 : ex[0].audio.sampleRate;
            for (int e = 0; e < nex; ++e) {
                const AudioBuffer& r = parts[size_t(k * nex + e)];
                size_t pre = ex[size_t(e)].preroll;
                o.l.insert(o.l.end(), r.l.begin() + long(pre), r.l.end());
                o.r.insert(o.r.end(), r.r.begin() + long(pre), r.r.end());
            }
            L[size_t(k)] = sc.loss(extractFeatures(o), us[size_t(k)], sc.pumping(o)) + sc.dirt(o);
        });
        auto tp2 = std::chrono::steady_clock::now();
        evals += lambda;

        std::vector<int> idx(static_cast<size_t>(lambda));
        std::iota(idx.begin(), idx.end(), 0);
        std::sort(idx.begin(), idx.end(), [&](int a, int b) { return L[size_t(a)] < L[size_t(b)]; });
        if (L[size_t(idx[0])] < bestL) { bestL = L[size_t(idx[0])]; bestU = us[size_t(idx[0])]; }

        std::vector<double> yw(size_t(n), 0), zw(size_t(n), 0);
        for (int r = 0; r < mu; ++r)
            for (int i = 0; i < n; ++i) {
                yw[size_t(i)] += w[size_t(r)] * ys[size_t(idx[size_t(r)])][size_t(i)];
                zw[size_t(i)] += w[size_t(r)] * zs[size_t(idx[size_t(r)])][size_t(i)];
            }
        for (int i = 0; i < n; ++i) m[size_t(i)] += sigma * yw[size_t(i)];
        // percorso di sigma: B * zw
        double psn = 0;
        for (int i = 0; i < n; ++i) {
            double bz = 0;
            for (int j = 0; j < n; ++j) bz += B[size_t(i * n + j)] * zw[size_t(j)];
            ps[size_t(i)] = (1 - cs) * ps[size_t(i)] + std::sqrt(cs * (2 - cs) * mueff) * bz;
            psn += ps[size_t(i)] * ps[size_t(i)];
        }
        psn = std::sqrt(psn);
        bool hsig = psn / std::sqrt(1 - std::pow(1 - cs, 2.0 * (g + 1))) / chiN < 1.4 + 2.0 / (n + 1);
        for (int i = 0; i < n; ++i) pc[size_t(i)] = (1 - cc) * pc[size_t(i)] + (hsig ? std::sqrt(cc * (2 - cc) * mueff) : 0) * yw[size_t(i)];
        for (int i = 0; i < n; ++i)
            for (int j = 0; j <= i; ++j) {
                double rankMu = 0;
                for (int r = 0; r < mu; ++r) rankMu += w[size_t(r)] * ys[size_t(idx[size_t(r)])][size_t(i)] * ys[size_t(idx[size_t(r)])][size_t(j)];
                double c = (1 - c1 - cmu) * C[size_t(i * n + j)] + c1 * (pc[size_t(i)] * pc[size_t(j)] + (hsig ? 0 : cc * (2 - cc) * C[size_t(i * n + j)])) + cmu * rankMu;
                C[size_t(i * n + j)] = C[size_t(j * n + i)] = c;
            }
        sigma *= std::exp((cs / damps) * (psn / chiN - 1));
        sigma = clampd(sigma, 0.005, 0.5);
        if (std::getenv("PRECISION_DEBUG"))
            std::fprintf(stderr, "opt gen %d evals %d best %.4f gen-best %.4f sigma %.3f render %.2f s misure %.2f s\n", g, evals, bestL, L[size_t(idx[0])], sigma,
                         std::chrono::duration<double>(tp1 - tp0).count(), std::chrono::duration<double>(tp2 - tp1).count());
        if (opt.progress) opt.progress(double(g + 1) / gens);
    }
    res.evals = evals;
    res.lossEnd = bestL;
    res.ran = true;
    Params best = apply(start, vars, bestU);
    if (bestL < res.lossStart) res.params = best; else res.lossEnd = res.lossStart;

    // cosa e' cambiato di piu' (in unita' del proprio intervallo)
    std::vector<std::pair<double, int>> moved;
    for (int i = 0; i < n; ++i) moved.push_back({std::fabs(bestU[size_t(i)] - sc.u0[size_t(i)]), i});
    std::sort(moved.rbegin(), moved.rend());
    char b[200];
    std::snprintf(b, sizeof b, "Machine learning: the optimizer tried %d chains (%d controls together) against the target learned from %d masters",
                  evals, n, opt.model->masters[0]);
    res.notes.push_back(std::string(b) + (opt.model->pairs ? " and " + std::to_string(opt.model->pairs) + " mix/master pairs." : "."));
    std::snprintf(b, sizeof b, "Distance from the learned target: %.2f -> %.2f.", res.lossStart, res.lossEnd);
    res.notes.push_back(b);
    if (bestL < res.lossStart) {
        std::string s = "Optimizer adjusted: ";
        int shown = 0;
        for (auto [d, i] : moved) {
            if (d < 0.04 || shown == 4) break;
            const Var& v = vars[size_t(i)];
            std::snprintf(b, sizeof b, "%s%s %.1f -> %.1f", shown ? ", " : "", v.name, start.*(v.f), best.*(v.f));
            s += b;
            ++shown;
        }
        if (shown) res.notes.push_back(s + ".");
    }
    return res;
}

}  // namespace precision
