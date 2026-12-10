#include "precision/Report.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#include "precision/Dsp.h"
#include "precision/Json.h"
#include "precision/Spectrum.h"

namespace precision {

std::string peaksJson(const AudioBuffer& b, int n) {
    std::string s = "[";
    size_t frames = b.frames();
    char tmp[16];
    for (int k = 0; k < n; ++k) {
        size_t a = frames * size_t(k) / size_t(n), e = frames * size_t(k + 1) / size_t(n);
        float m = 0;
        for (size_t i = a; i < e; ++i) m = std::max(m, std::max(std::fabs(b.l[i]), std::fabs(b.r[i])));
        std::snprintf(tmp, sizeof tmp, "%s%.3f", k ? "," : "", std::min(1.0f, m));
        s += tmp;
    }
    return s + "]";
}

std::string peaksChJson(const MultiBuffer& b, int n) {
    std::string s = "[";
    const size_t frames = b.frames();
    char tmp[32];
    for (size_t c = 0; c < b.ch.size(); ++c) {
        s += c ? ",[" : "[";
        const std::vector<float>& x = b.ch[c];
        for (int k = 0; k < n; ++k) {
            size_t a = frames * size_t(k) / size_t(n), e = frames * size_t(k + 1) / size_t(n);
            float lo = 0, hi = 0;
            for (size_t i = a; i < e && i < x.size(); ++i) { lo = std::min(lo, x[i]); hi = std::max(hi, x[i]); }
            std::snprintf(tmp, sizeof tmp, "%s[%.3f,%.3f]", k ? "," : "", std::max(-1.0f, lo), std::min(1.0f, hi));
            s += tmp;
        }
        s += "]";
    }
    return s + "]";
}

std::string recognitionJson(const StyleGuess& g) {
    JsonWriter w;
    w.begin();
    w.text("style", styleKey(g.style));
    w.raw("model", g.model ? "true" : "false");
    w.begin("genres");
    for (Style st : {Style::Rap, Style::Electronic, Style::Ambient, Style::Classical}) w.num(styleKey(st), g.genre[int(st)]);
    w.end();
    w.begin("voice");
    w.num("any", g.voice);
    w.num("speech", g.speech);
    w.num("singing", g.singing);
    w.num("rapping", g.rapping);
    w.end();
    w.beginArray("top");
    for (const auto& t : g.top) {
        JsonWriter e;
        e.begin();
        e.text("name", t.first);
        e.num("score", t.second);
        e.end();
        w.raw(nullptr, e.str());
    }
    w.endArray();
    w.end();
    return w.str();
}

struct ScopeBuilder::Impl {
    double fs = 0;
    std::unique_ptr<LogSpectrum> spec;
    std::vector<float> a = std::vector<float>(kFft), b = std::vector<float>(kFft);
    std::vector<float> pre = std::vector<float>(kBands), post = std::vector<float>(kBands);
    std::vector<float> ca = std::vector<float>(kBands), cb = std::vector<float>(kBands);
};

std::string ScopeBuilder::build(const float* preL, const float* preR, const float* outL, const float* outR, int ring,
                                unsigned long long w, double fs, int abMode) {
    if (!impl_) impl_ = std::make_shared<Impl>();
    Impl& I = *impl_;
    if (!I.spec || I.fs != fs) { I.spec.reset(new LogSpectrum(kFft, kBands, fs)); I.fs = fs; }
    const unsigned long long R = (unsigned long long)ring;
    auto at = [&](unsigned long long back) { return size_t((w + R * 4 - back) % R); };
    for (int i = 0; i < kFft; ++i) {
        size_t k = at((unsigned long long)(kFft - i));
        I.a[size_t(i)] = 0.5f * (preL[k] + preR[k]);
        I.b[size_t(i)] = 0.5f * (outL[k] + outR[k]);
    }
    I.spec->compute(I.a.data(), I.pre.data());
    I.spec->compute(I.b.data(), I.post.data());
    for (int i = 0; i < kFft; ++i) {  // canali A e B dell'ingresso
        size_t k = at((unsigned long long)(kFft - i));
        I.a[size_t(i)] = abMode ? preL[k] : 0.5f * (preL[k] + preR[k]);
        I.b[size_t(i)] = abMode ? preR[k] : 0.5f * (preL[k] - preR[k]);
    }
    I.spec->compute(I.a.data(), I.ca.data());
    I.spec->compute(I.b.data(), I.cb.data());
    int nMeter = std::max(64, int(fs * 0.05));
    double pk[2] = {0, 0}, sq[2] = {0, 0}, lr = 0, ll = 0, rr = 0;
    for (int i = 1; i <= nMeter; ++i) {
        size_t k = at((unsigned long long)i);
        double l = outL[k], r = outR[k];
        pk[0] = std::max(pk[0], std::fabs(l)); pk[1] = std::max(pk[1], std::fabs(r));
        sq[0] += l * l; sq[1] += r * r;
    }
    for (int i = 1; i <= kFft; ++i) {
        size_t k = at((unsigned long long)i);
        double l = outL[k], r = outR[k];
        lr += l * r; ll += l * l; rr += r * r;
    }
    double corr = (ll > 1e-12 && rr > 1e-12) ? lr / std::sqrt(ll * rr) : 1.0;
    std::string s;
    s.reserve(14000);
    char b[48];
    s += "{\"type\":\"scope\",\"pre\":[";
    for (int i = 0; i < kBands; ++i) { std::snprintf(b, sizeof b, "%s%.0f", i ? "," : "", I.pre[size_t(i)]); s += b; }
    s += "],\"post\":[";
    for (int i = 0; i < kBands; ++i) { std::snprintf(b, sizeof b, "%s%.0f", i ? "," : "", I.post[size_t(i)]); s += b; }
    s += "],\"ca\":[";
    for (int i = 0; i < kBands; ++i) { std::snprintf(b, sizeof b, "%s%.0f", i ? "," : "", I.ca[size_t(i)]); s += b; }
    s += "],\"cb\":[";
    for (int i = 0; i < kBands; ++i) { std::snprintf(b, sizeof b, "%s%.0f", i ? "," : "", I.cb[size_t(i)]); s += b; }
    std::snprintf(b, sizeof b, "],\"peak\":[%.1f,%.1f]", linToDb(pk[0]), linToDb(pk[1])); s += b;
    std::snprintf(b, sizeof b, ",\"rms\":[%.1f,%.1f]", linToDb(std::sqrt(sq[0] / nMeter)), linToDb(std::sqrt(sq[1] / nMeter))); s += b;
    std::snprintf(b, sizeof b, ",\"corr\":%.3f,\"vs\":[", corr); s += b;
    for (int i = 0; i < 384; ++i) {  // ultimi 1536 campioni, uno ogni 4
        size_t k = at((unsigned long long)(1536 - i * 4));
        std::snprintf(b, sizeof b, "%s%.3f,%.3f", i ? "," : "", outL[k], outR[k]);
        s += b;
    }
    s += "]}";
    return s;
}

std::string channelLevelsJson(const float* rings, int n, int ring, unsigned long long w, double fs) {
    const int nMeter = std::max(64, int(fs * 0.05));  // come "peak"/"rms" di ScopeBuilder::build
    const unsigned long long R = (unsigned long long)ring;
    std::string pk = ",\"chPeak\":[", rm = ",\"chRms\":[";
    char b[24];
    for (int c = 0; c < n; ++c) {
        const float* r = rings + size_t(c) * size_t(ring);
        double p = 0, sq = 0;
        for (int i = 1; i <= nMeter; ++i) {
            const double v = r[size_t((w + R * 4 - (unsigned long long)i) % R)];
            p = std::max(p, std::fabs(v)); sq += v * v;
        }
        std::snprintf(b, sizeof b, "%s%.1f", c ? "," : "", linToDb(p)); pk += b;
        std::snprintf(b, sizeof b, "%s%.1f", c ? "," : "", linToDb(std::sqrt(sq / nMeter))); rm += b;
    }
    return pk + "]" + rm + "]";
}

}  // namespace precision
