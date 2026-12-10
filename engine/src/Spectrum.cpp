#include "precision/Spectrum.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "precision/Dsp.h"
#include "precision/Loudness.h"

namespace precision {

Fft::Fft(int n) : n_(n), rev_(size_t(n)), tw_(size_t(n / 2)) {
    int bits = 0;
    while ((1 << bits) < n) ++bits;
    for (int i = 0; i < n; ++i) {
        int r = 0;
        for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b);
        rev_[size_t(i)] = r;
    }
    for (int k = 0; k < n / 2; ++k) tw_[size_t(k)] = std::polar(1.0, -2 * kPi * k / n);
}

void Fft::transform(std::complex<double>* a) const {
    for (int i = 0; i < n_; ++i) if (i < rev_[size_t(i)]) std::swap(a[i], a[rev_[size_t(i)]]);
    for (int len = 2; len <= n_; len <<= 1) {
        int half = len / 2, step = n_ / len;
        for (int i = 0; i < n_; i += len)
            for (int k = 0; k < half; ++k) {
                std::complex<double> u = a[i + k], v = a[i + k + half] * tw_[size_t(k * step)];
                a[i + k] = u + v;
                a[i + k + half] = u - v;
            }
    }
}

LogSpectrum::LogSpectrum(int fftSize, int bands, double fs, double minHz, double maxHz)
    : fft_(fftSize), bands_(bands), fs_(fs), win_(size_t(fftSize)), buf_(size_t(fftSize)), pow_(size_t(fftSize / 2 + 1)),
      lo_(size_t(bands)), hi_(size_t(bands)) {
    double sum = 0;
    for (int i = 0; i < fftSize; ++i) {
        win_[size_t(i)] = 0.5 - 0.5 * std::cos(2 * kPi * i / (fftSize - 1));  // Hann
        sum += win_[size_t(i)];
    }
    norm_ = 4.0 / (sum * sum);  // seno di ampiezza 1 -> potenza 1 (0 dB)
    maxHz = std::min(maxHz, fs * 0.5);
    double binHz = fs / fftSize;
    for (int b = 0; b < bands; ++b) {
        double f0 = minHz * std::pow(maxHz / minHz, double(b) / bands);
        double f1 = minHz * std::pow(maxHz / minHz, double(b + 1) / bands);
        lo_[size_t(b)] = f0 / binHz;
        hi_[size_t(b)] = f1 / binHz;
    }
}

void LogSpectrum::compute(const float* s, float* out) {
    const int n = fft_.size();
    for (int i = 0; i < n; ++i) buf_[size_t(i)] = std::complex<double>(s[i] * win_[size_t(i)], 0.0);
    fft_.transform(buf_.data());
    for (int k = 0; k <= n / 2; ++k) pow_[size_t(k)] = std::norm(buf_[size_t(k)]) * norm_;
    const int last = n / 2;
    for (int b = 0; b < bands_; ++b) {
        double lo = lo_[size_t(b)], hi = hi_[size_t(b)], p;
        int k0 = int(std::ceil(lo)), k1 = int(std::floor(hi));
        if (k1 >= k0) {  // banda larga: il bin più forte (i picchi non si perdono)
            p = 0;
            for (int k = std::max(0, k0); k <= std::min(last, k1); ++k) p = std::max(p, pow_[size_t(k)]);
        } else {         // banda più stretta di un bin: interpolazione lineare al centro
            double c = 0.5 * (lo + hi);
            int k = std::min(last - 1, std::max(0, int(c)));
            double f = c - k;
            p = pow_[size_t(k)] * (1 - f) + pow_[size_t(k + 1)] * f;
        }
        out[b] = float(std::max(-140.0, p > 0 ? 10 * std::log10(p) : -140.0));
    }
}

Spectrogram spectrogram(const AudioBuffer& in, int cols, int bands, int fftSize) {
    Spectrogram sg;
    sg.cols = cols;
    sg.bands = bands;
    sg.maxHz = std::min(20000.0, in.sampleRate * 0.5);
    sg.data.assign(size_t(cols) * size_t(bands), 0);
    const size_t n = in.frames();
    if (n == 0) return sg;
    LogSpectrum ls(fftSize, bands, in.sampleRate, sg.minHz, sg.maxHz);
    std::vector<float> frame(static_cast<size_t>(fftSize)), db(static_cast<size_t>(bands));
    for (int c = 0; c < cols; ++c) {
        long long centre = (long long)((c + 0.5) * double(n) / cols);
        for (int i = 0; i < fftSize; ++i) {
            long long k = centre - fftSize / 2 + i;
            frame[size_t(i)] = (k >= 0 && size_t(k) < n) ? 0.5f * (in.l[size_t(k)] + in.r[size_t(k)]) : 0.0f;
        }
        ls.compute(frame.data(), db.data());
        for (int b = 0; b < bands; ++b) {
            double v = (db[size_t(b)] - sg.floorDb) / -sg.floorDb;
            sg.data[size_t(c) * size_t(bands) + size_t(b)] = uint8_t(std::lround(clampd(v, 0, 1) * 255));
        }
    }
    return sg;
}

LoudnessCurve loudnessCurve(const AudioBuffer& in, double stepSec) {
    LoudnessCurve c;
    c.step = stepSec;
    LoudnessMeter m;
    m.setHistory(false);
    m.prepare(in.sampleRate);
    const size_t n = in.frames(), step = std::max<size_t>(1, size_t(stepSec * in.sampleRate));
    auto val = [](double v) { return float(std::isfinite(v) ? std::max(-99.0, v) : -99.0); };
    for (size_t pos = 0; pos < n; pos += step) {
        size_t len = std::min(step, n - pos);
        m.process(in.l.data() + pos, in.r.data() + pos, int(len));
        c.momentary.push_back(val(m.momentary()));
        c.shortTerm.push_back(val(m.shortTerm()));
    }
    return c;
}

std::string base64(const uint8_t* d, size_t n) {
    static const char* T = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string o;
    o.reserve((n + 2) / 3 * 4);
    for (size_t i = 0; i < n; i += 3) {
        uint32_t v = uint32_t(d[i]) << 16 | (i + 1 < n ? uint32_t(d[i + 1]) << 8 : 0) | (i + 2 < n ? d[i + 2] : 0);
        o += T[(v >> 18) & 63];
        o += T[(v >> 12) & 63];
        o += i + 1 < n ? T[(v >> 6) & 63] : '=';
        o += i + 2 < n ? T[v & 63] : '=';
    }
    return o;
}

std::string spectrogramJson(const Spectrogram& s) {
    char head[200];
    std::snprintf(head, sizeof head, "{\"cols\":%d,\"bands\":%d,\"minHz\":%g,\"maxHz\":%g,\"floorDb\":%g,\"data\":\"", s.cols, s.bands,
                  s.minHz, s.maxHz, s.floorDb);
    return head + base64(s.data.data(), s.data.size()) + "\"}";
}

std::string loudnessCurveJson(const LoudnessCurve& c) {
    std::string s = "{\"step\":" + std::to_string(c.step) + ",\"momentary\":[";
    char b[16];
    for (size_t i = 0; i < c.momentary.size(); ++i) { std::snprintf(b, sizeof b, "%s%.1f", i ? "," : "", c.momentary[i]); s += b; }
    s += "],\"shortTerm\":[";
    for (size_t i = 0; i < c.shortTerm.size(); ++i) { std::snprintf(b, sizeof b, "%s%.1f", i ? "," : "", c.shortTerm[i]); s += b; }
    return s + "]}";
}

}  // namespace precision
