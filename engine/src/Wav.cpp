#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>

#include "precision/Audio.h"
#include "precision/Multi.h"
#include "precision/Platform.h"

namespace precision {

static uint32_t rd32(const unsigned char* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | (uint32_t(p[3]) << 24); }
static uint16_t rd16(const unsigned char* p) { return uint16_t(p[0] | (p[1] << 8)); }

// 1.6: suffisso dei file multicanale di VIXER (nome_<formato>.wav, con "." -> "-"): serve a riconoscere anelli e
// Ambisonics, che nel WAV hanno maschera 0 come quad, 5.1 e 7.1
static ChannelFormat formatFromVixerName(const std::string& path) {
    size_t slash = path.find_last_of("/\\"), dot = path.find_last_of('.');
    std::string base = path.substr(slash == std::string::npos ? 0 : slash + 1);
    if (dot != std::string::npos && (slash == std::string::npos || dot > slash)) base = path.substr(slash == std::string::npos ? 0 : slash + 1, dot - (slash == std::string::npos ? 0 : slash + 1));
    size_t us = base.find_last_of('_');
    if (us == std::string::npos) return ChannelFormat::Unknown;
    std::string k = base.substr(us + 1);
    for (char& c : k) c = char(std::tolower((unsigned char)c));
    return formatFromKey(k);
}

bool readWavMulti(const std::string& path, MultiBuffer& out, std::string& err, WavInfo* info, ChannelFormat force) {
    std::ifstream f(platform::fsPath(path), std::ios::binary);
    if (!f) { err = "cannot open " + path; return false; }
    std::vector<unsigned char> d((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (d.size() < 12 || std::memcmp(d.data(), "RIFF", 4) || std::memcmp(d.data() + 8, "WAVE", 4)) {
        err = "not a WAV file (RIFF/WAVE)";
        return false;
    }
    int fmtTag = 0, ch = 0, bits = 0;
    uint32_t rate = 0, mask = 0;
    const unsigned char* data = nullptr;
    size_t dataLen = 0;
    size_t pos = 12;
    while (pos + 8 <= d.size()) {
        const unsigned char* c = d.data() + pos;
        size_t len = rd32(c + 4);
        size_t body = pos + 8;
        size_t avail = d.size() - body;
        if (!std::memcmp(c, "fmt ", 4) && len >= 16 && avail >= 16) {
            fmtTag = rd16(c + 8);
            ch = rd16(c + 10);
            rate = rd32(c + 12);
            bits = rd16(c + 22);
            if (fmtTag == 0xFFFE && len >= 40 && avail >= 40) {
                mask = rd32(c + 28);    // dwChannelMask
                fmtTag = rd16(c + 32);  // sottoformato
            }
        } else if (!std::memcmp(c, "data", 4)) {
            data = c + 8;
            dataLen = std::min(len, avail);
        }
        pos = body + len + (len & 1);
    }
    if (!data || ch <= 0 || rate == 0) { err = "WAV without valid fmt/data chunks"; return false; }
    bool isFloat = fmtTag == 3;
    if (!(fmtTag == 1 || isFloat)) { err = "unsupported WAV format (PCM or float only)"; return false; }
    if ((!isFloat && bits != 16 && bits != 24 && bits != 32 && bits != 8) || (isFloat && bits != 32 && bits != 64)) {
        err = "unsupported bit depth: " + std::to_string(bits) + " bit";
        return false;
    }
    // formato dei canali: forzato, dalla maschera, dal nome dei file di VIXER, dal numero di canali
    int perm[ChannelLayout::kMaxDescribed];
    ChannelFormat fmt = ChannelFormat::Unknown;
    if (ch > ChannelLayout::kMaxDescribed) {
        err = "unsupported channel count (" + std::to_string(ch) + ")";
        return false;
    }
    if (force != ChannelFormat::Unknown) {
        if (channelLayout(force).n != ch) {
            err = std::string("the file has ") + std::to_string(ch) + " channels, layout " + channelLayout(force).key + " needs " +
                  std::to_string(channelLayout(force).n);
            return false;
        }
        fmt = force;
        for (int i = 0; i < ch; ++i) perm[i] = i;
        // una maschera che dice altro (es. 7.1 nell'ordine WAV) va comunque rispettata per l'ordine dei canali
        ChannelFormat mf;
        int mp[ChannelLayout::kMaxDescribed];
        if (mask && formatFromWavMask(ch, mask, mf, mp) && mf == force) std::copy(mp, mp + ch, perm);
    } else {
        ChannelFormat byName = mask == 0 ? formatFromVixerName(path) : ChannelFormat::Unknown;
        if (byName != ChannelFormat::Unknown && channelLayout(byName).n == ch) {
            fmt = byName;
            for (int i = 0; i < ch; ++i) perm[i] = i;
        } else if (!formatFromWavMask(ch, mask, fmt, perm)) {
            char m[16];
            std::snprintf(m, sizeof m, "0x%X", unsigned(mask));
            if (mask && (ch == 4 || ch == 6 || ch == 8 || ch == 12))
                err = "unsupported speaker layout (WAV channel mask " + std::string(m) + ", " + std::to_string(ch) + " channels)";
            else if (ch == 9) { fmt = ChannelFormat::Hoa2; for (int i = 0; i < ch; ++i) perm[i] = i; }
            else if (ch == 16) { fmt = ChannelFormat::Hoa3; for (int i = 0; i < ch; ++i) perm[i] = i; }
            else err = notMasterableReason(ChannelFormat::Unknown, ch);
            if (fmt == ChannelFormat::Unknown) return false;
        }
    }
    size_t bps = size_t(bits / 8), frame = bps * size_t(ch);
    size_t n = dataLen / frame;
    out = MultiBuffer();
    out.sampleRate = rate;
    out.format = fmt;
    out.ch.assign(size_t(ch), std::vector<float>(n));
    auto sample = [&](const unsigned char* p) -> float {
        if (isFloat) {
            if (bits == 32) { float v; std::memcpy(&v, p, 4); return v; }
            double v; std::memcpy(&v, p, 8); return float(v);
        }
        switch (bits) {
            case 8: return (int(p[0]) - 128) / 128.0f;
            case 16: return int16_t(rd16(p)) / 32768.0f;
            case 24: { int32_t v = int32_t((p[0] << 8) | (p[1] << 16) | (uint32_t(p[2]) << 24)) >> 8; return float(v / 8388608.0); }
            default: return float(int32_t(rd32(p)) / 2147483648.0);
        }
    };
    for (size_t i = 0; i < n; ++i) {
        const unsigned char* p = data + i * frame;
        for (int c = 0; c < ch; ++c) out.ch[size_t(c)][i] = sample(p + size_t(perm[c]) * bps);
    }
    if (info) { info->channels = ch; info->bits = bits; info->isFloat = isFloat; info->channelMask = mask; }
    return true;
}

MultiBuffer fromStereo(const AudioBuffer& a) {
    MultiBuffer m;
    m.sampleRate = a.sampleRate;
    m.format = ChannelFormat::Stereo;
    m.ch = {a.l, a.r};
    return m;
}

bool toStereo(const MultiBuffer& m, AudioBuffer& out, std::string& err) {
    if (m.ch.empty() || m.channels() > 2) {
        err = m.ch.empty() ? "no audio" : "this file has " + std::to_string(m.channels()) + " channels (" +
                                              (channelLayout(m.format).key[0] ? channelLayout(m.format).key : "unknown layout") +
                                              "): only mono or stereo files are accepted here";
        return false;
    }
    out = AudioBuffer();
    out.sampleRate = m.sampleRate;
    out.l = m.ch[0];
    out.r = m.channels() > 1 ? m.ch[1] : m.ch[0];
    return true;
}

bool readWav(const std::string& path, AudioBuffer& out, std::string& err, WavInfo* info) {
    MultiBuffer m;
    WavInfo wi;
    // 1.6: niente canali persi in silenzio: oltre 2 canali errore (il formato per il messaggio viene dal file)
    if (!readWavMulti(path, m, err, &wi)) return false;
    if (!toStereo(m, out, err)) return false;
    if (info) *info = wi;
    return true;
}

static void wr32(std::vector<unsigned char>& v, uint32_t x) { for (int i = 0; i < 4; ++i) v.push_back((x >> (8 * i)) & 0xFF); }
static void wr16(std::vector<unsigned char>& v, uint16_t x) { v.push_back(x & 0xFF); v.push_back(x >> 8); }

// Scrittura di N canali interleaved. ext = false: intestazione della 1.5 (fmt da 16 byte); per 2 canali gli stessi
// byte della 1.5 (stesso ordine dei campioni e quindi stessa sequenza del dither).
static bool writeWavCore(const std::string& path, const float* const* chans, int nch, size_t n, double sampleRate, int bits,
                         bool dither, std::string& err, bool noiseShaping, bool ext, uint32_t mask) {
    if (bits != 16 && bits != 24 && bits != 32) { err = "output bit depth: 16, 24 or 32 (float)"; return false; }
    if (nch < 1 || nch > ChannelLayout::kMaxDescribed) { err = "unsupported channel count"; return false; }
    bool isFloat = bits == 32;
    size_t bps = size_t(bits / 8);
    uint64_t dataLen64 = uint64_t(n) * uint64_t(nch) * bps;
    if (dataLen64 > 0xFFFFFFF0ull - 80) { err = "file too large for WAV (over 4 GB)"; return false; }
    uint32_t dataLen = uint32_t(dataLen64);
    const uint32_t fmtLen = ext ? 40 : 16;
    std::vector<unsigned char> h;
    h.insert(h.end(), {'R', 'I', 'F', 'F'});
    wr32(h, 4 + (8 + fmtLen) + (isFloat ? 12 : 0) + 8 + dataLen);
    h.insert(h.end(), {'W', 'A', 'V', 'E', 'f', 'm', 't', ' '});
    wr32(h, fmtLen);
    wr16(h, ext ? 0xFFFE : (isFloat ? 3 : 1));
    wr16(h, uint16_t(nch));
    wr32(h, uint32_t(sampleRate));
    wr32(h, uint32_t(sampleRate) * uint32_t(nch) * uint32_t(bps));
    wr16(h, uint16_t(size_t(nch) * bps));
    wr16(h, uint16_t(bits));
    if (ext) {
        wr16(h, 22);              // cbSize
        wr16(h, uint16_t(bits));  // bit validi
        wr32(h, mask);            // dwChannelMask
        const unsigned char guid[16] = {uint8_t(isFloat ? 3 : 1), 0, 0, 0, 0, 0, 0x10, 0, 0x80, 0, 0, 0xAA, 0, 0x38, 0x9B, 0x71};
        h.insert(h.end(), guid, guid + 16);
    }
    if (isFloat) { h.insert(h.end(), {'f', 'a', 'c', 't'}); wr32(h, 4); wr32(h, uint32_t(n)); }
    h.insert(h.end(), {'d', 'a', 't', 'a'});
    wr32(h, dataLen);

    std::vector<unsigned char> body(dataLen);
    uint64_t rng = 0x9E3779B97F4A7C15ull;
    auto uni = [&]() {  // xorshift64*, [0,1)
        rng ^= rng >> 12; rng ^= rng << 25; rng ^= rng >> 27;
        return double((rng * 0x2545F4914F6CDD1Dull) >> 11) / 9007199254740992.0;
    };
    double scale = bits == 16 ? 32767.0 : 8388607.0;
    // noise shaping a retroazione d'errore: s' = s - sum(c[k] * e[n-k]); e = q - s'
    static const double kF9[9] = {2.412, -3.370, 3.937, -4.174, 3.353, -2.205, 1.281, -0.569, 0.0847};  // F-weighted (Wannamaker)
    static const double kHi[1] = {1.0};
    const bool ns = noiseShaping && dither && !isFloat;
    const double* nc = sampleRate <= 50000 ? kF9 : kHi;
    const int nn = sampleRate <= 50000 ? 9 : 1;
    std::vector<std::array<double, 9>> eh(static_cast<size_t>(nch));
    for (auto& e : eh) e.fill(0.0);
    unsigned char* o = body.data();
    for (size_t i = 0; i < n; ++i) {
        for (int c = 0; c < nch; ++c) {
            double x = chans[c][i];
            if (isFloat) {
                float v = float(x);
                std::memcpy(o, &v, 4);
                o += 4;
                continue;
            }
            double s = x * scale;
            if (ns) for (int k = 0; k < nn; ++k) s -= nc[k] * eh[size_t(c)][size_t(k)];
            double sd = s;
            if (dither) sd += uni() - uni();  // TPDF, ±1 LSB
            long q = std::lround(sd);
            long lim = long(scale);
            if (ns) {  // errore limitato: in caso di saturazione il filtro non deve divergere
                double e = std::max(-4.0, std::min(4.0, double(std::max(-lim - 1, std::min(lim, q))) - s));
                for (int k = nn - 1; k > 0; --k) eh[size_t(c)][size_t(k)] = eh[size_t(c)][size_t(k - 1)];
                eh[size_t(c)][0] = e;
            }
            if (q > lim) q = lim;
            if (q < -lim - 1) q = -lim - 1;
            for (size_t b = 0; b < bps; ++b) *o++ = (unsigned char)((uint32_t(q) >> (8 * b)) & 0xFF);
        }
    }
    std::ofstream f(platform::fsPath(path), std::ios::binary);
    if (!f) { err = "cannot write " + path; return false; }
    f.write(reinterpret_cast<const char*>(h.data()), std::streamsize(h.size()));
    f.write(reinterpret_cast<const char*>(body.data()), std::streamsize(body.size()));
    if (!f) { err = "write error on " + path; return false; }
    return true;
}

bool writeWav(const std::string& path, const AudioBuffer& in, int bits, bool dither, std::string& err, bool noiseShaping) {
    const float* ch[2] = {in.l.data(), in.r.data()};
    return writeWavCore(path, ch, 2, in.frames(), in.sampleRate, bits, dither, err, noiseShaping, false, 0);
}

bool writeWavMulti(const std::string& path, const MultiBuffer& in, int bits, bool dither, std::string& err, bool noiseShaping) {
    const int N = in.channels();
    if (N == 0) { err = "no audio"; return false; }
    for (const auto& c : in.ch)
        if (c.size() != in.frames()) { err = "channels of different length"; return false; }
    if (N == 2) {
        const float* ch[2] = {in.ch[0].data(), in.ch[1].data()};
        return writeWavCore(path, ch, 2, in.frames(), in.sampleRate, bits, dither, err, noiseShaping, false, 0);
    }
    if (N == 1) {
        const float* ch[1] = {in.ch[0].data()};
        return writeWavCore(path, ch, 1, in.frames(), in.sampleRate, bits, dither, err, noiseShaping, false, 0);
    }
    const ChannelLayout& lay = channelLayout(in.format);
    if (lay.n != N) { err = "channel count does not match the layout"; return false; }
    int f2v[ChannelLayout::kMaxDescribed];
    uint32_t mask = wavMaskFor(in.format, f2v);
    const float* ch[ChannelLayout::kMaxDescribed];
    for (int k = 0; k < N; ++k) ch[k] = in.ch[size_t(f2v[k])].data();
    return writeWavCore(path, ch, N, in.frames(), in.sampleRate, bits, dither, err, noiseShaping, true, mask);
}

}  // namespace precision
