#include "precision/Learn.h"
#include "precision/Platform.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

#include "precision/Json.h"

namespace precision {

double featFloor(int i) {
    switch (featGroup(i)) {
        case kFgSpec: return 1.0;
        case kFgCrest: return 1.0;
        case kFgMacro: return 1.5;
        case kFgWidth: return 1.5;
        default: break;
    }
    if (i == kFiCorrelation) return 0.05;
    if (i == kFiIntegrated) return 1.0;
    return 1.0;  // LRA, PLR, PSR
}

// Quanto il master conserva del mix, se non ci sono coppie per stimarlo
static double priorA(int i) {
    switch (featGroup(i)) {
        case kFgSpec: return 0.6;   // il mastering corregge il tono, non lo rifa'
        case kFgWidth: return 0.7;
        case kFgCrest: return 0.4;  // la cresta la decide soprattutto il genere (e il limitatore)
        case kFgMacro: return 0.6;
        default: return 0.3;
    }
}

LearnTarget MasterModel::predict(const Features& mix, Style s, double targetLufs) const {
    LearnTarget t;
    if (!loaded || !mix.valid) return t;
    int k = int(s);
    if (k <= 0 || k >= kModelStyles || masters[k] == 0) k = 0;
    if (masters[k] == 0) return t;
    for (int i = 0; i < kFeatCount; ++i) {
        double ai = a[i];
        double shift = std::isfinite(targetLufs) ? slope[i] * (targetLufs - mean[k][kFiIntegrated]) : 0;
        t.mu[i] = ai * mix.v[i] + (1 - ai) * (mean[k][i] + shift);
        // incertezza: errore delle coppie se ce ne sono abbastanza, altrimenti la dispersione dei master del genere
        double sg = pairs >= 3 ? resid[i] : sd[k][i];
        t.sigma[i] = std::max(featFloor(i), sg);
    }
    t.valid = true;
    return t;
}

MasterModel trainModel(const std::vector<TrainingItem>& items, std::vector<std::string>* report) {
    MasterModel m;
    auto say = [&](const std::string& s) { if (report) report->push_back(s); };
    // 1. media e dispersione dei master per genere (0 = tutti)
    double sum[kModelStyles][kFeatCount] = {}, sq[kModelStyles][kFeatCount] = {};
    for (const auto& it : items) {
        if (!it.master.valid) continue;
        int k = std::clamp(int(it.style), 0, kModelStyles - 1);
        auto add = [&](int g) {
            m.masters[g]++;
            for (int i = 0; i < kFeatCount; ++i) { sum[g][i] += it.master.v[i]; sq[g][i] += it.master.v[i] * it.master.v[i]; }
        };
        add(0);
        if (k != 0) add(k);
    }
    for (int g = 0; g < kModelStyles; ++g) {
        int n = m.masters[g];
        for (int i = 0; i < kFeatCount; ++i) {
            double mu = n ? sum[g][i] / n : 0, var = n > 1 ? std::max(0.0, sq[g][i] / n - mu * mu) * n / (n - 1) : 0;
            m.mean[g][i] = mu;
            m.sd[g][i] = std::sqrt(var);
        }
    }
    // generi con pochi master: si avvicinano alla media di tutti (come se ci fossero 3 master "medi" in piu')
    for (int g = 1; g < kModelStyles; ++g) {
        int n = m.masters[g];
        if (!n) continue;
        for (int i = 0; i < kFeatCount; ++i) {
            m.mean[g][i] = (n * m.mean[g][i] + 3 * m.mean[0][i]) / (n + 3);
            m.sd[g][i] = std::sqrt((n * m.sd[g][i] * m.sd[g][i] + 3 * m.sd[0][i] * m.sd[0][i]) / (n + 3));
        }
    }
 // 1b. dipendenza dal loudness (solo dinamica e stereo, ristretta verso 0 con pochi master)
    {
        double mI = m.mean[0][kFiIntegrated], vI = 0;
        int n = 0;
        for (const auto& it : items) if (it.master.valid) { double d = it.master.v[kFiIntegrated] - mI; vI += d * d; ++n; }
        for (int i = 0; i < kFeatCount; ++i) {
            FeatGroup g = featGroup(i);
            bool dyn = g == kFgCrest || g == kFgMacro || i == kFiPlr || i == kFiPsr || i == kFiLra;
            if (!dyn || vI < 1e-6) continue;
            double c = 0;
            for (const auto& it : items) if (it.master.valid) c += (it.master.v[kFiIntegrated] - mI) * (it.master.v[i] - m.mean[0][i]);
            double b = c / vI, w = double(n) / (n + 8.0);
            // valore prudente senza dati: PLR e PSR scendono quasi 1:1 con il loudness, la cresta meno
            double prior = (i == kFiPlr || i == kFiPsr) ? -0.8 : g == kFgCrest ? -0.5 : 0.0;
            m.slope[i] = std::clamp(w * b + (1 - w) * prior, -1.2, 0.3);
        }
    }
    say("Masters learned: " + std::to_string(m.masters[0]) + " in total");
    // 2. coppie mix -> master: a_j = sum((m - mu)(x - mu)) / sum((x - mu)^2), ristretto verso il valore prudente
    std::vector<const TrainingItem*> pairs;
    for (const auto& it : items) if (it.hasMix && it.mix.valid && it.master.valid) pairs.push_back(&it);
    m.pairs = int(pairs.size());
    for (int i = 0; i < kFeatCount; ++i) {
        double num = 0, den = 0;
        for (const auto* p : pairs) {
            int k = std::clamp(int(p->style), 0, kModelStyles - 1);
            if (!m.masters[k]) k = 0;
            double mu = m.mean[k][i];
            num += (p->master.v[i] - mu) * (p->mix.v[i] - mu);
            den += (p->mix.v[i] - mu) * (p->mix.v[i] - mu);
        }
        double n = double(pairs.size()), est = den > 1e-9 ? std::clamp(num / den, 0.0, 1.0) : priorA(i);
        double w = n / (n + 5.0);
        m.a[i] = w * est + (1 - w) * priorA(i);
        double r2 = 0;
        for (const auto* p : pairs) {
            int k = std::clamp(int(p->style), 0, kModelStyles - 1);
            if (!m.masters[k]) k = 0;
            double pred = m.a[i] * p->mix.v[i] + (1 - m.a[i]) * m.mean[k][i];
            r2 += (p->master.v[i] - pred) * (p->master.v[i] - pred);
        }
        m.resid[i] = pairs.empty() ? m.sd[0][i] : std::sqrt(r2 / n);
    }
    say("Mix -> master pairs: " + std::to_string(m.pairs));
    if (!pairs.empty()) {
        // cosa fa in media il mastering sulle coppie: differenze master - mix
        double dI = 0, dPlr = 0, dW = 0, dCr = 0;
        for (const auto* p : pairs) {
            dI += p->master.v[kFiIntegrated] - p->mix.v[kFiIntegrated];
            dPlr += p->master.v[kFiPlr] - p->mix.v[kFiPlr];
            for (int b = 0; b < kFeatBands; ++b) { dW += (p->master.v[kFiWidth + b] - p->mix.v[kFiWidth + b]) / kFeatBands; dCr += (p->master.v[kFiCrest + b] - p->mix.v[kFiCrest + b]) / kFeatBands; }
        }
        double n = double(pairs.size());
        char b[256];
        std::snprintf(b, sizeof b, "On average the masters are %+.1f LU louder, PLR %+.1f dB, crest %+.1f dB, side/mid %+.1f dB vs the mixes.", dI / n, dPlr / n, dCr / n, dW / n);
        say(b);
    }
    m.loaded = m.masters[0] > 0;
    return m;
}

std::string MasterModel::toJson() const {
    std::string s = "{\n\"format\":\"fcp-precision-master-model\",\"version\":1,\"features\":" + std::to_string(kFeatCount);
    s += ",\"pairs\":" + std::to_string(pairs) + ",\n\"names\":[";
    for (int i = 0; i < kFeatCount; ++i) s += std::string(i ? "," : "") + "\"" + featName(i) + "\"";
    char b[48];
    auto arr = [&](const double* v) {
        std::string o = "[";
        for (int i = 0; i < kFeatCount; ++i) { std::snprintf(b, sizeof b, "%s%.4f", i ? "," : "", v[i]); o += b; }
        return o + "]";
    };
    s += "],\n\"a\":" + arr(a) + ",\n\"resid\":" + arr(resid) + ",\n\"slope\":" + arr(slope) + ",\n\"styles\":[";
    for (int g = 0; g < kModelStyles; ++g) {
        s += std::string(g ? ",\n" : "\n") + "{\"masters\":" + std::to_string(masters[g]) + ",\"mean\":" + arr(mean[g]) + ",\"sd\":" + arr(sd[g]) + "}";
    }
    return s + "]\n}\n";
}

bool MasterModel::fromJson(const std::string& text, std::string& err) {
    loaded = false;
    JsonValue j;
    if (!JsonValue::parse(text, j, err)) return false;
    const JsonValue* f = j.get("features");
    if (!f || int(f->num) != kFeatCount) { err = "master model: feature count mismatch"; return false; }
    auto rd = [&](const JsonValue* v, double* out) {
        if (!v || v->type != JsonValue::Array || int(v->arr.size()) != kFeatCount) return false;
        for (int i = 0; i < kFeatCount; ++i) out[i] = v->arr[size_t(i)].num;
        return true;
    };
    if (!rd(j.get("a"), a) || !rd(j.get("resid"), resid)) { err = "master model: damaged"; return false; }
    if (!rd(j.get("slope"), slope)) for (double& x : slope) x = 0;
    const JsonValue* st = j.get("styles");
    if (!st || st->type != JsonValue::Array || int(st->arr.size()) != kModelStyles) { err = "master model: damaged styles"; return false; }
    for (int g = 0; g < kModelStyles; ++g) {
        const JsonValue& o = st->arr[size_t(g)];
        const JsonValue* n = o.get("masters");
        masters[g] = n ? int(n->num) : 0;
        if (!rd(o.get("mean"), mean[g]) || !rd(o.get("sd"), sd[g])) { err = "master model: damaged style"; return false; }
    }
    const JsonValue* p = j.get("pairs");
    pairs = p ? int(p->num) : 0;
    loaded = masters[0] > 0;
    return loaded;
}

bool MasterModel::load(const std::string& path, std::string& err) {
    std::ifstream f(platform::fsPath(path));
    if (!f) { err = "master model not found: " + path; return false; }
    std::stringstream ss;
    ss << f.rdbuf();
    return fromJson(ss.str(), err);
}

std::string findMasterModel(const char* argv0, int mlVersion) {
    auto exists = [](const std::string& p) { return platform::isFile(p); };
    if (const char* e = std::getenv("PRECISION_MASTER_MODEL")) if (exists(e)) return e;
    std::string d = argv0 ? argv0 : "";
    d = platform::dirOf(d);
    if (mlVersion == 0) mlVersion = mlVersionDefault();
    for (const std::string& dir : {d, d + "/../models", d + "/../Resources"}) {
        if (mlVersion >= 16 && exists(dir + "/master-model-1.6.json")) return dir + "/master-model-1.6.json";  // 1.6 ML
        if (exists(dir + "/master-model.json")) return dir + "/master-model.json";
    }
    return "";
}

}  // namespace precision
