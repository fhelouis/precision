// FCP PRECISION - lettura dei formati diversi dal WAV.
// macOS: AIFF, MP3, AAC/M4A, FLAC, ALAC, CAF con ExtAudioFile.
// Windows e Linux: AIFF/AIFC (lettore qui sotto), MP3 e FLAC con miniaudio.
#include <algorithm>
#include <cctype>
#include <cstring>

#include "precision/Audio.h"
#include "precision/Multi.h"

#ifdef __APPLE__
#include <AudioToolbox/AudioToolbox.h>
#else
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iterator>

#include "precision/AudioBackend.h"
#include "precision/Platform.h"
#endif

namespace precision {

static std::string extOf(const std::string& path) {
    size_t dot = path.find_last_of('.'), slash = path.find_last_of("/\\");
    if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) return "";
    std::string e = path.substr(dot + 1);
    for (char& c : e) c = char(std::tolower((unsigned char)c));
    return e;
}

bool isSupportedAudio(const std::string& path) {
    std::string e = extOf(path);
    if (e == "wav" || e == "wave") return true;
#ifdef __APPLE__
    static const char* const kOther[] = {"aif", "aiff", "aifc", "mp3", "m4a", "aac", "mp4", "flac", "caf", "alac"};
#else
    static const char* const kOther[] = {"aif", "aiff", "aifc", "mp3", "flac"};
#endif
    for (const char* k : kOther) if (e == k) return true;
    return false;
}

#ifdef __APPLE__
// 1.6: layout di destinazione per ExtAudioFile (ordine di VIXER): il convertitore riordina i canali del file
static bool vixerLayoutFor(int ch, ChannelFormat& f, AudioChannelLayout& lay) {
    std::memset(&lay, 0, sizeof lay);
    switch (ch) {
        case 6: f = ChannelFormat::S51; lay.mChannelLayoutTag = kAudioChannelLayoutTag_MPEG_5_1_A; return true;   // L R C LFE Ls Rs
        case 8: f = ChannelFormat::S71; lay.mChannelLayoutTag = kAudioChannelLayoutTag_MPEG_7_1_C; return true;   // L R C LFE Ls Rs Rls Rrs
        case 12: f = ChannelFormat::S714; lay.mChannelLayoutTag = kAudioChannelLayoutTag_Atmos_7_1_4; return true;  // ... Vhl Vhr Ltr Rtr
        default: return false;
    }
}

bool readAudioMulti(const std::string& path, MultiBuffer& out, std::string& err, WavInfo* info, ChannelFormat force) {
    std::string e = extOf(path);
    if (e == "wav" || e == "wave") return readWavMulti(path, out, err, info, force);
    CFURLRef url = CFURLCreateFromFileSystemRepresentation(nullptr, (const UInt8*)path.c_str(), CFIndex(path.size()), false);
    if (!url) { err = "invalid path: " + path; return false; }
    ExtAudioFileRef f = nullptr;
    OSStatus st = ExtAudioFileOpenURL(url, &f);
    CFRelease(url);
    if (st || !f) { err = "cannot open " + path + " (unknown format)"; return false; }

    AudioStreamBasicDescription src = {};
    UInt32 sz = sizeof src;
    SInt64 frames = 0;
    UInt32 fsz = sizeof frames;
    if (ExtAudioFileGetProperty(f, kExtAudioFileProperty_FileDataFormat, &sz, &src) ||
        ExtAudioFileGetProperty(f, kExtAudioFileProperty_FileLengthFrames, &fsz, &frames) || src.mSampleRate <= 0) {
        ExtAudioFileDispose(f);
        err = "unreadable audio format: " + path;
        return false;
    }
    const int ch = std::max<int>(1, int(src.mChannelsPerFrame));
    ChannelFormat fmt = ch == 1 ? ChannelFormat::Mono : ch == 2 ? ChannelFormat::Stereo : ChannelFormat::Unknown;
    if (ch > 2) {
        // multicanale: serve il layout dichiarato dal file, poi ExtAudioFile riordina nell'ordine di VIXER
        UInt32 lsz = 0;
        AudioChannelLayout want;
        bool hasLayout = !ExtAudioFileGetPropertyInfo(f, kExtAudioFileProperty_FileChannelLayout, &lsz, nullptr) && lsz >= sizeof(AudioChannelLayout) - sizeof(AudioChannelDescription);
        if (hasLayout) {
            std::vector<unsigned char> lb(lsz);
            if (ExtAudioFileGetProperty(f, kExtAudioFileProperty_FileChannelLayout, &lsz, lb.data())) hasLayout = false;
            else {
                const AudioChannelLayout* fl = reinterpret_cast<const AudioChannelLayout*>(lb.data());
                if (fl->mChannelLayoutTag == kAudioChannelLayoutTag_Unknown || fl->mChannelLayoutTag == 0) hasLayout = false;
            }
        }
        if (force != ChannelFormat::Unknown && channelLayout(force).n != ch) {
            ExtAudioFileDispose(f);
            err = "the file has " + std::to_string(ch) + " channels, layout " + channelLayout(force).key + " needs " + std::to_string(channelLayout(force).n);
            return false;
        }
        if (!vixerLayoutFor(ch, fmt, want) || (force != ChannelFormat::Unknown && force != fmt)) {
            ExtAudioFileDispose(f);
            err = "multichannel " + e + " file with " + std::to_string(ch) + " channels: only 5.1, 7.1 and 7.1.4 are read from this format (convert it to WAV)";
            return false;
        }
        if (!hasLayout) {
            ExtAudioFileDispose(f);
            err = "this " + e + " file does not declare its channel layout: convert it to WAV (channel order L R C LFE Ls Rs ...)";
            return false;
        }
        if (OSStatus ls = ExtAudioFileSetProperty(f, kExtAudioFileProperty_ClientChannelLayout, sizeof want, &want)) {
            ExtAudioFileDispose(f);
            err = "cannot map the channel layout of " + path + " (" + std::to_string(int(ls)) + ")";
            return false;
        }
    }
    AudioStreamBasicDescription dst = {};
    dst.mSampleRate = src.mSampleRate;
    dst.mFormatID = kAudioFormatLinearPCM;
    dst.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked;
    dst.mBitsPerChannel = 32;
    dst.mChannelsPerFrame = UInt32(ch);
    dst.mFramesPerPacket = 1;
    dst.mBytesPerFrame = dst.mBytesPerPacket = UInt32(4 * ch);
    if (OSStatus cs = ExtAudioFileSetProperty(f, kExtAudioFileProperty_ClientDataFormat, sizeof dst, &dst)) {
        ExtAudioFileDispose(f);
        err = "PCM conversion failed (" + std::to_string(int(cs)) + "): " + path;
        return false;
    }
    out = MultiBuffer();
    out.sampleRate = src.mSampleRate;
    out.format = fmt;
    out.ch.assign(size_t(ch), std::vector<float>());
    if (frames > 0) for (auto& c : out.ch) c.reserve(size_t(frames));
    const UInt32 chunk = 16384;
    std::vector<float> tmp(size_t(chunk) * size_t(ch));
    for (;;) {
        AudioBufferList bl;
        bl.mNumberBuffers = 1;
        bl.mBuffers[0].mNumberChannels = UInt32(ch);
        bl.mBuffers[0].mDataByteSize = UInt32(tmp.size() * sizeof(float));
        bl.mBuffers[0].mData = tmp.data();
        UInt32 n = chunk;
        if (ExtAudioFileRead(f, &n, &bl)) { ExtAudioFileDispose(f); err = "read error: " + path; return false; }
        if (n == 0) break;
        for (UInt32 i = 0; i < n; ++i) {
            const float* fr = tmp.data() + size_t(i) * size_t(ch);
            for (int c = 0; c < ch; ++c) out.ch[size_t(c)].push_back(fr[c]);
        }
    }
    ExtAudioFileDispose(f);
    if (out.frames() == 0) { err = "the file contains no audio: " + path; return false; }
    if (info) {
        info->channels = ch;
        info->bits = src.mBitsPerChannel ? int(src.mBitsPerChannel) : 0;  // 0 = formato compresso
        info->isFloat = (src.mFormatID == kAudioFormatLinearPCM) && (src.mFormatFlags & kAudioFormatFlagIsFloat);
        info->channelMask = 0;
    }
    return true;
}

bool readAudio(const std::string& path, AudioBuffer& out, std::string& err, WavInfo* info) {
    std::string e = extOf(path);
    if (e == "wav" || e == "wave") return readWav(path, out, err, info);
    MultiBuffer m;
    WavInfo wi;
    if (!readAudioMulti(path, m, err, &wi)) return false;
    if (!toStereo(m, out, err)) return false;  // 1.6: oltre 2 canali errore, mai canali persi in silenzio
    if (info) *info = wi;
    return true;
}
#else
// ---------- AIFF e AIFC (non compresso: NONE, sowt, fl32, fl64)
static uint32_t be32(const unsigned char* p) { return (uint32_t(p[0]) << 24) | (p[1] << 16) | (p[2] << 8) | p[3]; }
static uint16_t be16(const unsigned char* p) { return uint16_t((p[0] << 8) | p[1]); }
static double ext80(const unsigned char* p) {  // numero a virgola mobile di 80 bit (frequenza di campionamento)
    int e = ((p[0] & 0x7F) << 8) | p[1];
    uint64_t m = 0;
    for (int i = 0; i < 8; ++i) m = (m << 8) | p[2 + i];
    if (e == 0 && m == 0) return 0;
    double v = std::ldexp(double(m), e - 16383 - 63);
    return (p[0] & 0x80) ? -v : v;
}

static bool readAiff(const std::string& path, AudioBuffer& out, std::string& err, WavInfo* info) {
    std::ifstream f(platform::fsPath(path), std::ios::binary);
    if (!f) { err = "cannot open " + path; return false; }
    std::vector<unsigned char> d((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (d.size() < 12 || std::memcmp(d.data(), "FORM", 4) ||
        (std::memcmp(d.data() + 8, "AIFF", 4) && std::memcmp(d.data() + 8, "AIFC", 4))) {
        err = "not an AIFF file";
        return false;
    }
    int ch = 0, bits = 0;
    double rate = 0;
    char comp[5] = "NONE";
    const unsigned char* data = nullptr;
    size_t dataLen = 0;
    for (size_t pos = 12; pos + 8 <= d.size();) {
        const unsigned char* c = d.data() + pos;
        size_t len = be32(c + 4), body = pos + 8, avail = d.size() - body;
        if (!std::memcmp(c, "COMM", 4) && len >= 18 && avail >= 18) {
            ch = be16(c + 8);
            bits = be16(c + 14);
            rate = ext80(c + 16);
            if (len >= 22 && avail >= 22) std::memcpy(comp, c + 26, 4);
        } else if (!std::memcmp(c, "SSND", 4) && avail >= 8) {
            size_t off = be32(c + 8);
            size_t n = std::min(len, avail);
            if (n >= 8 + off) { data = c + 16 + off; dataLen = n - 8 - off; }
        }
        pos = body + len + (len & 1);
    }
    const bool little = !std::memcmp(comp, "sowt", 4);
    const bool fl = !std::memcmp(comp, "fl32", 4) || !std::memcmp(comp, "FL32", 4) || !std::memcmp(comp, "fl64", 4) ||
                    !std::memcmp(comp, "FL64", 4);
    if (fl) bits = (comp[2] == '6') ? 64 : 32;
    if (std::memcmp(comp, "NONE", 4) && !little && !fl) { err = "compressed AIFC is not supported: " + path; return false; }
    if (!data || ch < 1 || rate <= 0 || (bits != 8 && bits != 16 && bits != 24 && bits != 32 && bits != 64) || (bits == 64 && !fl)) {
        err = "unsupported AIFF format: " + path;
        return false;
    }
    const size_t bps = size_t(bits / 8), frame = bps * size_t(ch), frames = dataLen / frame;
    out = AudioBuffer();
    out.sampleRate = rate;
    out.l.resize(frames);
    out.r.resize(frames);
    auto sample = [&](const unsigned char* p) -> float {
        if (fl) {
            if (bits == 32) { uint32_t u = be32(p); float v; std::memcpy(&v, &u, 4); return v; }
            uint64_t u = (uint64_t(be32(p)) << 32) | be32(p + 4);
            double v;
            std::memcpy(&v, &u, 8);
            return float(v);
        }
        uint32_t u = 0;
        for (size_t b = 0; b < bps; ++b) u = (u << 8) | (little ? p[bps - 1 - b] : p[b]);
        const int32_t v = int32_t(u << (32 - bits));  // segno al bit piu' alto
        return float(double(v) / 2147483648.0);
    };
    for (size_t i = 0; i < frames; ++i) {
        const unsigned char* p = data + i * frame;
        out.l[i] = sample(p);
        out.r[i] = ch > 1 ? sample(p + bps) : out.l[i];
    }
    if (out.frames() == 0) { err = "the file contains no audio: " + path; return false; }
    if (info) { info->channels = ch; info->bits = bits; info->isFloat = fl; }
    return true;
}

// ---------- MP3 e FLAC con miniaudio
static bool readMiniaudio(const std::string& path, AudioBuffer& out, std::string& err, WavInfo* info) {
    ma_decoder_config cfg = ma_decoder_config_init(ma_format_f32, 0, 0);
    ma_decoder dec;
#ifdef _WIN32
    const std::wstring w = platform::fsPath(path).wstring();
    ma_result r = ma_decoder_init_file_w(w.c_str(), &cfg, &dec);
#else
    ma_result r = ma_decoder_init_file(path.c_str(), &cfg, &dec);
#endif
    if (r != MA_SUCCESS) { err = "cannot open " + path + " (unknown format)"; return false; }
    const int ch = std::max<int>(1, int(dec.outputChannels));
    out = AudioBuffer();
    out.sampleRate = double(dec.outputSampleRate);
    ma_uint64 total = 0;
    if (ma_decoder_get_length_in_pcm_frames(&dec, &total) == MA_SUCCESS && total > 0) {
        out.l.reserve(size_t(total));
        out.r.reserve(size_t(total));
    }
    const ma_uint64 chunk = 16384;
    std::vector<float> tmp(size_t(chunk) * size_t(ch));
    for (;;) {
        ma_uint64 n = 0;
        r = ma_decoder_read_pcm_frames(&dec, tmp.data(), chunk, &n);
        for (ma_uint64 i = 0; i < n; ++i) {
            const float* fr = tmp.data() + size_t(i) * size_t(ch);
            out.l.push_back(fr[0]);
            out.r.push_back(ch > 1 ? fr[1] : fr[0]);
        }
        if (r != MA_SUCCESS || n < chunk) break;
    }
    ma_decoder_uninit(&dec);
    if (out.sampleRate <= 0 || out.frames() == 0) { err = "the file contains no audio: " + path; return false; }
    if (info) { info->channels = ch; info->bits = 0; info->isFloat = false; }  // 0 = formato compresso
    return true;
}

static bool readAudioStereoRaw(const std::string& path, AudioBuffer& out, std::string& err, WavInfo* info) {
    const std::string e = extOf(path);
    if (e == "aif" || e == "aiff" || e == "aifc") return readAiff(path, out, err, info);
    if (e == "mp3" || e == "flac") return readMiniaudio(path, out, err, info);
    if (e == "m4a" || e == "aac" || e == "mp4" || e == "caf" || e == "alac") {
        err = "this format is read only on macOS: convert it to WAV, AIFF, FLAC or MP3";
        return false;
    }
    return readWav(path, out, err, info);
}

bool readAudio(const std::string& path, AudioBuffer& out, std::string& err, WavInfo* info) {
    WavInfo wi;
    if (!readAudioStereoRaw(path, out, err, &wi)) return false;
    if (wi.channels > 2) {  // 1.6: mai canali persi in silenzio
        err = "this file has " + std::to_string(wi.channels) + " channels: only mono or stereo files are accepted here (multichannel: WAV)";
        out = AudioBuffer();
        return false;
    }
    if (info) *info = wi;
    return true;
}

bool readAudioMulti(const std::string& path, MultiBuffer& out, std::string& err, WavInfo* info, ChannelFormat force) {
    const std::string e = extOf(path);
    if (e == "wav" || e == "wave") return readWavMulti(path, out, err, info, force);
    AudioBuffer a;
    WavInfo wi;
    if (!readAudioStereoRaw(path, a, err, &wi)) return false;
    if (wi.channels > 2) {
        err = "multichannel " + e + " files are not supported on this system: convert it to WAV";
        return false;
    }
    if (force != ChannelFormat::Unknown && channelLayout(force).n != wi.channels) { err = "the file does not match the requested layout"; return false; }
    out = MultiBuffer();
    out.sampleRate = a.sampleRate;
    if (wi.channels == 1) { out.format = ChannelFormat::Mono; out.ch = {std::move(a.l)}; }
    else { out.format = ChannelFormat::Stereo; out.ch = {std::move(a.l), std::move(a.r)}; }
    if (info) *info = wi;
    return true;
}
#endif

}  // namespace precision
