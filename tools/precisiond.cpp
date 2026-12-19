// FCP PRECISION - servizio audio dell'app. Comandi e risposte a righe JSON su stdin/stdout.
// Suona il brano caricato attraverso la catena in tempo reale (uscita predefinita di macOS), con confronto
// all'originale senza click e volume pareggiato; mastering automatico, anteprima dell'analisi ed esportazione
// girano in un thread di lavoro. Si chiude quando stdin si chiude (l'app è uscita).
//
// Comandi:  hello | load {path} | play | pause | seek {t} | params {params:{...}} | bypass {on} | match {on}
//           auto {target, ceiling, reference?} | reference {path} | clearReference
//           export {path (.wav), bits, dither, noiseShaping?, sampleRate?}  (tutti i canali del brano, vedi writeMasterFile)
//           devices {driver?} | setDevice {driver, id} | quit
// Eventi:   hello, audio, devices, loaded, state, meters, ended, preview, auto, reference, exported, busy, error
//
// Uscita audio (04/12/2026): si sceglie il driver (Windows: WASAPI, DirectSound, MME, ASIO; Linux: PulseAudio/PipeWire,
// ALSA, JACK; Mac: Core Audio) e il dispositivo. id vuoto = uscita predefinita del sistema. Se il dispositivo
// scelto non c'è o sparisce, si torna all'uscita predefinita ("fallback" nell'evento audio).
//
// --null-output: nessun dispositivo audio, il tempo scorre con un orologio interno (prove automatiche).
// --fast: con --null-output, senza attese (scorre più veloce del tempo reale).
#include <atomic>
#include <cmath>
#include <cstdint>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <deque>
#include <functional>
#include <iostream>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <windows.h>
#include <objbase.h>
#include "asiosys.h"  // Steinberg ASIO SDK (GPLv3, third_party/asiosdk)
#include "asio.h"
#include "iasiodrv.h"
#include "asiolist.h"
#endif
#include "precision/Analysis.h"
#include "precision/Classifier.h"
#include "precision/Chain.h"
#include "precision/Json.h"
#include "precision/Learn.h"
#include "precision/Loudness.h"
#include "precision/Multi.h"
#include "precision/AudioBackend.h"
#include "precision/Platform.h"
#include "precision/Report.h"
#include "precision/Resample.h"
#include "precision/Separate.h"
#include "precision/Spectrum.h"

#ifdef __APPLE__
#include <AudioToolbox/AudioToolbox.h>
#include <CoreAudio/CoreAudio.h>
#endif

using namespace precision;
using Buffer = precision::AudioBuffer;  // AudioBuffer da solo è anche un tipo di CoreAudio

static const char* kVersion = "1.6.2";
static const int kMaxBlock = 8192;
static const int kRing = 16384;   // ultimi campioni ascoltati, per le visualizzazioni dal vivo

// ---------- uscita degli eventi
static std::mutex gOutMx;
static void emitRaw(const std::string& json) {
    std::string line;
    line.reserve(json.size());
    for (size_t i = 0; i < json.size(); ++i) {  // una riga: toglie a capo e rientri (i testi JSON non hanno a capo veri)
        if (json[i] == '\n') { while (i + 1 < json.size() && json[i + 1] == ' ') ++i; continue; }
        line += json[i];
    }
    std::lock_guard<std::mutex> g(gOutMx);
    std::fwrite(line.data(), 1, line.size(), stdout);
    std::fputc('\n', stdout);
    std::fflush(stdout);
}
static void emitError(const std::string& msg, const std::string& cmd = "") {
    JsonWriter w;
    w.begin();
    w.text("type", "error");
    if (!cmd.empty()) w.text("cmd", cmd);
    w.text("message", msg);
    w.end();
    emitRaw(w.str());
}
// ---------- 1.6: visualizzazione per canale (solo dati per l'interfaccia, l'audio non cambia)
// Spettrogramma di ogni canale a risoluzione ridotta (600 colonne x 128 bande, FFT 2048): con 12 canali (7.1.4) il
// JSON resta sotto ~1,3 MB. I canali si calcolano in parallelo (al massimo 4 thread).
static const int kChCols = 600, kChBands = 128, kChFft = 2048;
static std::string spectrogramChJson(const MultiBuffer& m) {
    const size_t n = m.ch.size();
    std::vector<std::string> parts(n);
    std::atomic<size_t> next{0};
    auto work = [&] {
        for (size_t c; (c = next.fetch_add(1)) < n;) {
            Buffer one;
            one.sampleRate = m.sampleRate;
            one.l = m.ch[c];
            one.r = m.ch[c];  // spectrogram() usa (l + r) / 2: qui e' il canale da solo
            parts[c] = spectrogramJson(spectrogram(one, kChCols, kChBands, kChFft));
        }
    };
    std::vector<std::thread> th;
    const size_t nt = std::min<size_t>(n, 4);
    for (size_t t = 1; t < nt; ++t) th.emplace_back(work);
    work();
    for (auto& t : th) t.join();
    std::string s = "[";
    for (size_t c = 0; c < n; ++c) s += (c ? "," : "") + parts[c];
    return s + "]";
}
// Canali di un risultato stereo per la vista: mono (sorgente a un canale) = solo l, stereo = l e r
static MultiBuffer viewChannels(const Buffer& o, int srcChannels) {
    MultiBuffer m = fromStereo(o);
    if (srcChannels == 1) { m.format = ChannelFormat::Mono; m.ch.resize(1); }
    return m;
}

// ---------- motore di ascolto
struct Player {
    std::shared_ptr<const Buffer> buf;  // cambiato solo con l'audio fermo
    Chain chain;
    double fs = 48000;

    std::mutex paramMx;
    Params pending;
    std::atomic<bool> paramsDirty{false};

    std::atomic<bool> playing{false}, bypass{false}, match{false}, ended{false};
    std::atomic<double> matchGainDb{0};
    std::atomic<long long> pos{0}, seekTo{-1};

    LoudnessMeter meter;
    std::atomic<double> mM{-INFINITY}, mS{-INFINITY}, tpHold{0}, gr0{0}, gr1{0}, gr2{0}, lim{0};
    std::atomic<double> dyn[kDynCount] = {};  // vedi metersToDyn (Chain.h): EQ dinamico, de-esser, glue, 1.5 clipper, Color, transienti
    std::atomic<int> abMode{0};
    std::atomic<bool> resetMeters{false};

    float tl[kMaxBlock], tr[kMaxBlock];
    // anelli per le visualizzazioni: pre = originale allineato, out = ciò che si sente
    float preL[kRing], preR[kRing], outRingL[kRing], outRingR[kRing];
    std::atomic<unsigned long long> ringW{0};
    // 1.6: anelli per canale (solo multicanale) per sonogramma e spettro di ogni canale: [c * kRing + i]
    std::vector<float> chPre = std::vector<float>(size_t(ChannelLayout::kMaxChannels) * kRing, 0.0f);
    std::vector<float> chOut = std::vector<float>(size_t(ChannelLayout::kMaxChannels) * kRing, 0.0f);
    double mix = 1, matchLin = 1;

    // 1.6 multicanale: brano a N canali (null = stereo, percorso di sempre). buf resta la coppia frontale L/R, usata
    // da analisi, anteprima e assistente. Cambiato solo con l'audio fermo.
    std::shared_ptr<const MultiBuffer> mbuf;
    MultiChain mchain;
    MultiLoudnessMeter mmeter;
    std::vector<std::vector<float>> mt;  // buffer di lavoro per canale

    void prepare(double rate) {
        fs = rate;
        chain.prepare(rate);
        meter.setHistory(false);
        meter.prepare(rate);
        if (mbuf) {
            mchain.prepare(rate, mbuf->format, kMaxBlock);
            mt.assign(size_t(mbuf->channels()), std::vector<float>(size_t(kMaxBlock), 0.0f));
            mmeter.setHistory(false);
            mmeter.prepare(rate, mbuf->channels(), channelLayout(mbuf->format).weight);
        } else {
            mt.clear();
        }
    }
    int channels() const { return mbuf ? mbuf->channels() : 2; }

    // 1.6: N canali verso nOut uscite. nOut >= N: canali separati (gli altri a zero); meno uscite: solo la coppia
    // frontale L/R sulle prime due (niente downmix). Stereo: render() di sempre.
    void renderN(float* const* out, int nOut, int n) {
        if (!mbuf) {
            render(out[0], nOut > 1 ? out[1] : out[0], n);
            for (int c = 2; c < nOut; ++c) std::memset(out[c], 0, sizeof(float) * size_t(n));
            return;
        }
        renderMultiCore(out, nOut, n);
    }

    void renderMultiCore(float* const* out, int nOut, int n) {
        if (paramsDirty.load(std::memory_order_acquire) && paramMx.try_lock()) {
            chain.setParams(pending);
            mchain.setParams(pending);
            paramsDirty.store(false, std::memory_order_release);
            paramMx.unlock();
        }
        long long s = seekTo.exchange(-1);
        if (s >= 0) { pos.store(s); mchain.reset(); mmeter.reset(); tpHold.store(0); }
        if (resetMeters.exchange(false)) { mmeter.reset(); tpHold.store(0); }
        const MultiBuffer* b = mbuf.get();
        const int N = b->channels();
        const ChannelLayout& lay = channelLayout(b->format);
        const int fl = lay.pairs > 0 ? lay.pairL[0] : 0, fr = lay.pairs > 0 ? lay.pairR[0] : 0;
        const bool discrete = nOut >= N;
        auto outCh = [&](int c) -> float* {  // canale c del brano -> uscita (nullptr: non suona)
            if (discrete) return out[c];
            if (c == fl) return out[0];
            if (c == fr && nOut > 1) return out[1];
            return nullptr;
        };
        if (!playing.load() || !mchain.prepared() || int(mt.size()) != N) {
            for (int c = 0; c < nOut; ++c) std::memset(out[c], 0, sizeof(float) * size_t(n));
            return;
        }
        const long long frames = (long long)b->frames(), lat = mchain.latency();
        const double targetMix = bypass.load() ? 0.0 : 1.0;
        const double targetMatch = match.load() ? dbToLin(matchGainDb.load()) : 1.0;
        const double k = 1.0 - std::exp(-1.0 / (0.010 * fs));
        for (int c = discrete ? N : 2; c < nOut; ++c) std::memset(out[c], 0, sizeof(float) * size_t(n));
        float* tp[ChannelLayout::kMaxChannels];
        for (int c = 0; c < N; ++c) tp[c] = mt[size_t(c)].data();
        int done = 0;
        while (done < n) {
            int len = std::min(kMaxBlock, n - done);
            long long p = pos.load();
            for (int c = 0; c < N; ++c)
                for (int i = 0; i < len; ++i) {
                    long long idx = p + i;
                    tp[c][i] = idx < frames ? b->ch[size_t(c)][size_t(idx)] : 0.0f;
                }
            mchain.process(tp, len);
            const double mix0 = mix, match0 = matchLin;
            for (int c = 0; c < N; ++c) {
                double mx = mix0, mt0 = match0;
                const std::vector<float>& src = b->ch[size_t(c)];
                for (int i = 0; i < len; ++i) {
                    long long d = p + i - lat;
                    float dry = (d >= 0 && d < frames) ? src[size_t(d)] : 0.0f;
                    mx += (targetMix - mx) * k;
                    mt0 += (targetMatch - mt0) * k;
                    tp[c][i] = float(tp[c][i] * mx * mt0 + dry * (1.0 - mx));
                }
                if (c == N - 1) { mix = mx; matchLin = mt0; }
                if (float* o = outCh(c)) std::memcpy(o + done, tp[c], sizeof(float) * size_t(len));
            }
            for (int i = 0; i < len; ++i) {
                long long d = p + i - lat;
                size_t w = size_t((ringW.load(std::memory_order_relaxed) + (unsigned long long)i) % kRing);
                preL[w] = (d >= 0 && d < frames) ? b->ch[size_t(fl)][size_t(d)] : 0.0f;
                preR[w] = (d >= 0 && d < frames) ? b->ch[size_t(fr)][size_t(d)] : 0.0f;
                outRingL[w] = tp[fl][i]; outRingR[w] = tp[fr][i];
                for (int c = 0; c < N; ++c) {
                    chPre[size_t(c) * kRing + w] = (d >= 0 && d < frames) ? b->ch[size_t(c)][size_t(d)] : 0.0f;
                    chOut[size_t(c) * kRing + w] = tp[c][i];
                }
            }
            ringW.fetch_add((unsigned long long)len, std::memory_order_release);
            const float* cp[ChannelLayout::kMaxChannels];
            for (int c = 0; c < N; ++c) cp[c] = tp[c];
            mmeter.process(cp, len);
            pos.store(p + len);
            done += len;
            if (p + len >= frames + lat) {  // fine brano
                for (int c = 0; c < nOut; ++c)
                    for (int i = done; i < n; ++i) out[c][i] = 0;
                playing.store(false);
                pos.store(0);
                mchain.reset();
                ended.store(true);
                break;
            }
        }
        mM.store(mmeter.momentary());
        mS.store(mmeter.shortTerm());
        tpHold.store(std::max(tpHold.load(), dbToLin(mmeter.truePeakDb())));
        Meters m = mchain.meters();
        gr0.store(m.compGrDb[0]); gr1.store(m.compGrDb[1]); gr2.store(m.compGrDb[2]); lim.store(m.limiterGrDb);
        double dv[kDynCount];
        metersToDyn(m, dv);
        for (int kk = 0; kk < kDynCount; ++kk) dyn[kk].store(dv[kk], std::memory_order_relaxed);
        abMode.store(mchain.params().msMode >= 0.5 ? 1 : 0);
    }

    // Chiamata dal thread audio: riempie n campioni stereo non interleaved.
    // 1.6: con un brano multicanale suona la coppia frontale L/R (uscite stereo; niente downmix).
    void render(float* outL, float* outR, int n) {
        if (mbuf) {
            float* o[2] = {outL, outR};
            renderMultiCore(o, outL == outR ? 1 : 2, n);
            return;
        }
        if (paramsDirty.load(std::memory_order_acquire) && paramMx.try_lock()) {
            chain.setParams(pending);
            paramsDirty.store(false, std::memory_order_release);
            paramMx.unlock();
        }
        long long s = seekTo.exchange(-1);
        if (s >= 0) { pos.store(s); chain.reset(); meter.reset(); tpHold.store(0); }
        if (resetMeters.exchange(false)) { meter.reset(); tpHold.store(0); }

        const Buffer* b = buf.get();
        if (!playing.load() || !b) {
            std::memset(outL, 0, sizeof(float) * size_t(n));
            std::memset(outR, 0, sizeof(float) * size_t(n));
            return;
        }
        const long long frames = (long long)b->frames(), lat = chain.latency();
        const double targetMix = bypass.load() ? 0.0 : 1.0;
        const double targetMatch = match.load() ? dbToLin(matchGainDb.load()) : 1.0;
        const double k = 1.0 - std::exp(-1.0 / (0.010 * fs));  // 10 ms
        int done = 0;
        while (done < n) {
            int len = std::min(kMaxBlock, n - done);
            long long p = pos.load();
            for (int i = 0; i < len; ++i) {
                long long idx = p + i;
                tl[i] = idx < frames ? b->l[size_t(idx)] : 0.0f;
                tr[i] = idx < frames ? b->r[size_t(idx)] : 0.0f;
            }
            chain.process(tl, tr, len);
            for (int i = 0; i < len; ++i) {
                long long d = p + i - lat;
                float dl = (d >= 0 && d < frames) ? b->l[size_t(d)] : 0.0f;
                float dr = (d >= 0 && d < frames) ? b->r[size_t(d)] : 0.0f;
                mix += (targetMix - mix) * k;
                matchLin += (targetMatch - matchLin) * k;
                double wet = mix * matchLin;
                outL[done + i] = float(tl[i] * wet + dl * (1.0 - mix));
                outR[done + i] = float(tr[i] * wet + dr * (1.0 - mix));
                size_t w = size_t((ringW.load(std::memory_order_relaxed) + (unsigned long long)i) % kRing);
                preL[w] = dl; preR[w] = dr; outRingL[w] = outL[done + i]; outRingR[w] = outR[done + i];
            }
            ringW.fetch_add((unsigned long long)len, std::memory_order_release);
            meter.process(outL + done, outR + done, len);
            pos.store(p + len);
            done += len;
            if (p + len >= frames + lat) {  // fine brano
                for (int i = done; i < n; ++i) outL[i] = outR[i] = 0;
                playing.store(false);
                pos.store(0);
                chain.reset();
                ended.store(true);
                break;
            }
        }
        mM.store(meter.momentary());
        mS.store(meter.shortTerm());
        tpHold.store(std::max(tpHold.load(), dbToLin(meter.truePeakDb())));
        Meters m = chain.meters();
        gr0.store(m.compGrDb[0]); gr1.store(m.compGrDb[1]); gr2.store(m.compGrDb[2]); lim.store(m.limiterGrDb);
        double dv[kDynCount];
        metersToDyn(m, dv);
        for (int k = 0; k < kDynCount; ++k) dyn[k].store(dv[k], std::memory_order_relaxed);
        abMode.store(chain.params().msMode >= 0.5 ? 1 : 0);
    }
};

// ---------- uscite audio
struct DeviceInfo {
    std::string id, name;
    bool isDefault = false;
};
struct DriverInfo {
    std::string id, name;
};
struct Output {
    virtual ~Output() {}
    virtual bool open(double fs, std::string& err) = 0;  // (ri)apre al nuovo tasso: il callback è fermo durante
    virtual void close() = 0;
    virtual std::string device() const = 0;
    // scelta dell'uscita: driver ("" = il primo disponibile) e dispositivo ("" = predefinito del sistema)
    virtual std::vector<DriverInfo> drivers() { return {}; }
    virtual std::vector<DeviceInfo> devices(const std::string& /*driver*/) { return {}; }
    virtual void select(const std::string& /*driver*/, const std::string& /*id*/) {}
    virtual std::string driver() const { return ""; }
    virtual bool lost() { return false; }  // il dispositivo aperto è sparito (scollegato)
    // 1.6: canali richiesti (brano multicanale) e canali aperti davvero (2 se il dispositivo ne ha meno o se l'uscita
    // non sa fare di piu': allora suona solo la coppia frontale L/R)
    virtual void setWantChannels(int /*n*/) {}
    virtual int openChannels() const { return 2; }
};

class NullOutput : public Output {
public:
    NullOutput(Player& p, bool fast) : p_(p), fast_(fast) {}
    ~NullOutput() override { close(); }
    bool open(double fs, std::string&) override {
        close();
        fs_ = fs;
        run_ = true;
        th_ = std::thread([this] {
            float l[512], r[512];
            auto next = std::chrono::steady_clock::now();
            while (run_) {
                p_.render(l, r, 512);
                if (fast_) { if (!p_.playing.load()) std::this_thread::sleep_for(std::chrono::milliseconds(2)); continue; }
                next += std::chrono::microseconds(long(512e6 / fs_));
                std::this_thread::sleep_until(next);
            }
        });
        return true;
    }
    void close() override { run_ = false; if (th_.joinable()) th_.join(); }
    std::string device() const override { return "none (test)"; }

private:
    Player& p_;
    bool fast_;
    double fs_ = 48000;
    std::atomic<bool> run_{false};
    std::thread th_;
};

#ifdef __APPLE__
static std::string cfToString(CFStringRef c) {
    if (!c) return "";
    char buf[512] = {0};
    CFStringGetCString(c, buf, sizeof buf, kCFStringEncodingUTF8);
    return buf;
}
static std::string caDeviceString(AudioDeviceID id, AudioObjectPropertySelector sel) {
    AudioObjectPropertyAddress a = {sel, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain};
    CFStringRef c = nullptr;
    UInt32 sz = sizeof c;
    if (AudioObjectGetPropertyData(id, &a, 0, nullptr, &sz, &c) || !c) return "";
    std::string r = cfToString(c);
    CFRelease(c);
    return r;
}
static int caOutputChannels(AudioDeviceID id) {
    AudioObjectPropertyAddress a = {kAudioDevicePropertyStreamConfiguration, kAudioObjectPropertyScopeOutput, kAudioObjectPropertyElementMain};
    UInt32 sz = 0;
    if (AudioObjectGetPropertyDataSize(id, &a, 0, nullptr, &sz) || !sz) return 0;
    std::vector<char> mem(sz);
    auto* l = reinterpret_cast<AudioBufferList*>(mem.data());
    if (AudioObjectGetPropertyData(id, &a, 0, nullptr, &sz, l)) return 0;
    int n = 0;
    for (UInt32 i = 0; i < l->mNumberBuffers; ++i) n += int(l->mBuffers[i].mNumberChannels);
    return n;
}
static AudioDeviceID caDefaultOutput() {
    AudioObjectPropertyAddress a = {kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain};
    AudioDeviceID id = 0;
    UInt32 sz = sizeof id;
    if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, 0, nullptr, &sz, &id)) return 0;
    return id;
}
static std::vector<AudioDeviceID> caAllDevices() {
    AudioObjectPropertyAddress a = {kAudioHardwarePropertyDevices, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain};
    UInt32 sz = 0;
    if (AudioObjectGetPropertyDataSize(kAudioObjectSystemObject, &a, 0, nullptr, &sz)) return {};
    std::vector<AudioDeviceID> ids(sz / sizeof(AudioDeviceID));
    if (ids.empty() || AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, 0, nullptr, &sz, ids.data())) return {};
    ids.resize(sz / sizeof(AudioDeviceID));
    return ids;
}
static AudioDeviceID caFindByUID(const std::string& uid) {
    for (AudioDeviceID id : caAllDevices())
        if (caOutputChannels(id) > 0 && caDeviceString(id, kAudioDevicePropertyDeviceUID) == uid) return id;
    return 0;
}

// Core Audio: uscita predefinita (segue il sistema) oppure un dispositivo scelto (AUHAL, converte il tasso da sé)
class CoreAudioOutput : public Output {
public:
    explicit CoreAudioOutput(Player& p) : p_(p) {}
    ~CoreAudioOutput() override { close(); }
    bool open(double fs, std::string& err) override {
        close();
        AudioDeviceID dev = 0;
        if (!uid_.empty()) {
            dev = caFindByUID(uid_);
            if (!dev) { err = "the chosen audio output is not connected"; return false; }
        }
        AudioComponentDescription d = {kAudioUnitType_Output, dev ? kAudioUnitSubType_HALOutput : kAudioUnitSubType_DefaultOutput,
                                       kAudioUnitManufacturer_Apple, 0, 0};
        AudioComponent c = AudioComponentFindNext(nullptr, &d);
        if (!c || AudioComponentInstanceNew(c, &unit_) != noErr) { err = "audio output not available"; unit_ = nullptr; return false; }
        AudioStreamBasicDescription f = {};
        f.mSampleRate = fs;
        f.mFormatID = kAudioFormatLinearPCM;
        f.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked | kAudioFormatFlagIsNonInterleaved;
        // 1.6: canali separati se il dispositivo ne ha abbastanza (mappa dei canali predefinita: 1..N)
        int devCh = caOutputChannels(dev ? dev : caDefaultOutput());
        openCh_ = (want_ > 2 && devCh >= want_) ? want_ : 2;
        f.mBytesPerPacket = 4; f.mFramesPerPacket = 1; f.mBytesPerFrame = 4; f.mChannelsPerFrame = UInt32(openCh_); f.mBitsPerChannel = 32;
        UInt32 maxFrames = kMaxBlock;
        AURenderCallbackStruct cb = {&CoreAudioOutput::cb, this};
        OSStatus st = noErr;
        if (dev) st = AudioUnitSetProperty(unit_, kAudioOutputUnitProperty_CurrentDevice, kAudioUnitScope_Global, 0, &dev, sizeof dev);
        if (st || (st = AudioUnitSetProperty(unit_, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &f, sizeof f)) ||
            (st = AudioUnitSetProperty(unit_, kAudioUnitProperty_MaximumFramesPerSlice, kAudioUnitScope_Global, 0, &maxFrames, sizeof maxFrames)) ||
            (st = AudioUnitSetProperty(unit_, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &cb, sizeof cb)) ||
            (st = AudioUnitInitialize(unit_)) || (st = AudioOutputUnitStart(unit_))) {
            err = "could not open the audio output (error " + std::to_string(int(st)) + ")";
            close();
            return false;
        }
        dev_ = dev;
        return true;
    }
    void close() override {
        dev_ = 0;
        if (!unit_) return;
        AudioOutputUnitStop(unit_);
        AudioUnitUninitialize(unit_);
        AudioComponentInstanceDispose(unit_);
        unit_ = nullptr;
    }
    std::string device() const override {
        std::string n = caDeviceString(dev_ ? dev_ : caDefaultOutput(), kAudioObjectPropertyName);
        return n.empty() ? "default output" : n;
    }
    std::vector<DriverInfo> drivers() override { return {{"coreaudio", "Core Audio"}}; }
    std::vector<DeviceInfo> devices(const std::string&) override {
        std::vector<DeviceInfo> v;
        AudioDeviceID def = caDefaultOutput();
        for (AudioDeviceID id : caAllDevices()) {
            if (caOutputChannels(id) <= 0) continue;
            DeviceInfo d;
            d.id = caDeviceString(id, kAudioDevicePropertyDeviceUID);
            d.name = caDeviceString(id, kAudioObjectPropertyName);
            d.isDefault = id == def;
            if (!d.id.empty()) v.push_back(d);
        }
        return v;
    }
    void select(const std::string&, const std::string& id) override { uid_ = id; }
    std::string driver() const override { return "coreaudio"; }
    void setWantChannels(int n) override { want_ = n; }
    int openChannels() const override { return openCh_; }
    bool lost() override {
        if (!unit_ || !dev_) return false;
        AudioObjectPropertyAddress a = {kAudioDevicePropertyDeviceIsAlive, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain};
        UInt32 alive = 0, sz = sizeof alive;
        if (AudioObjectGetPropertyData(dev_, &a, 0, nullptr, &sz, &alive)) return true;  // non esiste più
        return !alive;
    }

private:
    static OSStatus cb(void* self, AudioUnitRenderActionFlags*, const AudioTimeStamp*, UInt32, UInt32 n, AudioBufferList* io) {
        auto* o = static_cast<CoreAudioOutput*>(self);
        if (o->openCh_ > 2) {
            float* ch[ChannelLayout::kMaxChannels];
            int nb = std::min<int>(int(io->mNumberBuffers), ChannelLayout::kMaxChannels);
            for (int c = 0; c < nb; ++c) ch[c] = static_cast<float*>(io->mBuffers[c].mData);
            o->p_.renderN(ch, nb, int(n));
            return noErr;
        }
        float* l = static_cast<float*>(io->mBuffers[0].mData);
        float* r = io->mNumberBuffers > 1 ? static_cast<float*>(io->mBuffers[1].mData) : l;
        o->p_.render(l, r, int(n));
        return noErr;
    }
    Player& p_;
    int want_ = 2, openCh_ = 2;
    AudioUnit unit_ = nullptr;
    AudioDeviceID dev_ = 0;
    std::string uid_;
};
#endif

#ifndef __APPLE__
// Windows (WASAPI, DirectSound, MME) e Linux (PulseAudio/PipeWire, ALSA, JACK) con miniaudio.
// Il dispositivo si riconosce dal nome (resta uguale fra un avvio e l'altro).
struct MaDriver { const char* id; const char* name; ma_backend backend; };
#ifdef _WIN32
static const MaDriver kMaDrivers[] = {{"wasapi", "WASAPI", ma_backend_wasapi}, {"dsound", "DirectSound", ma_backend_dsound},
                                      {"winmm", "MME", ma_backend_winmm}};
#else
static const MaDriver kMaDrivers[] = {{"pulseaudio", "PulseAudio / PipeWire", ma_backend_pulseaudio}, {"alsa", "ALSA", ma_backend_alsa},
                                      {"jack", "JACK", ma_backend_jack}};
#endif
static const MaDriver* maFindDriver(const std::string& id) {
    for (const auto& d : kMaDrivers) if (id == d.id) return &d;
    return nullptr;
}

class MiniaudioOutput : public Output {
public:
    explicit MiniaudioOutput(Player& p) : p_(p), l_(kMaxBlock), r_(kMaxBlock) {}
    ~MiniaudioOutput() override { close(); }
    bool open(double fs, std::string& err) override {
        close();
        const MaDriver* drv = maFindDriver(driver_);
        ma_backend be = drv ? drv->backend : ma_backend_null;
        if (ma_context_init(drv ? &be : nullptr, drv ? 1 : 0, nullptr, &ctx_) != MA_SUCCESS) {
            err = std::string("the audio driver is not available") + (drv ? std::string(" (") + drv->name + ")" : std::string());
            return false;
        }
        ctxOpen_ = true;
        ma_device_config c = ma_device_config_init(ma_device_type_playback);
        c.playback.format = ma_format_f32;
        c.playback.channels = 2;
        c.sampleRate = ma_uint32(fs);
        c.dataCallback = &MiniaudioOutput::cb;
        c.notificationCallback = &MiniaudioOutput::note;
        c.pUserData = this;
        c.noPreSilencedOutputBuffer = MA_TRUE;
        ma_device_id id{};
        if (!name_.empty()) {
            bool found = false;
            ma_device_info* infos = nullptr;
            ma_uint32 n = 0;
            if (ma_context_get_devices(&ctx_, &infos, &n, nullptr, nullptr) == MA_SUCCESS)
                for (ma_uint32 i = 0; i < n; ++i)
                    if (name_ == infos[i].name) { id = infos[i].id; found = true; break; }
            if (!found) { err = "the chosen audio output is not connected"; close(); return false; }
            c.playback.pDeviceID = &id;
        }
        if (ma_device_init(&ctx_, &c, &dev_) != MA_SUCCESS) { err = "audio output not available"; close(); return false; }
        open_ = true;
        lost_ = false;
        if (ma_device_start(&dev_) != MA_SUCCESS) { err = "could not start the audio output"; close(); return false; }
        return true;
    }
    void close() override {
        closing_ = true;
        if (open_) { ma_device_uninit(&dev_); open_ = false; }
        if (ctxOpen_) { ma_context_uninit(&ctx_); ctxOpen_ = false; }
        closing_ = false;
    }
    std::string device() const override {
        if (!open_) return "default output";
        const char* n = dev_.playback.name;
        return n && *n ? std::string(n) : std::string("default output");
    }
    std::vector<DriverInfo> drivers() override {
        std::vector<DriverInfo> v;
        for (const auto& d : kMaDrivers) {
            ma_context ctx;
            ma_backend be = d.backend;
            if (ma_context_init(&be, 1, nullptr, &ctx) != MA_SUCCESS) continue;  // driver non presente su questo sistema
            ma_context_uninit(&ctx);
            v.push_back({d.id, d.name});
        }
        return v;
    }
    std::vector<DeviceInfo> devices(const std::string& driver) override {
        std::vector<DeviceInfo> v;
        const MaDriver* drv = maFindDriver(driver);
        ma_backend be = drv ? drv->backend : ma_backend_null;
        ma_context ctx;
        if (ma_context_init(drv ? &be : nullptr, drv ? 1 : 0, nullptr, &ctx) != MA_SUCCESS) return v;
        ma_device_info* infos = nullptr;
        ma_uint32 n = 0;
        if (ma_context_get_devices(&ctx, &infos, &n, nullptr, nullptr) == MA_SUCCESS)
            for (ma_uint32 i = 0; i < n; ++i) {
                DeviceInfo d;
                d.id = d.name = infos[i].name;
                d.isDefault = infos[i].isDefault != 0;
                if (!d.id.empty()) v.push_back(d);
            }
        ma_context_uninit(&ctx);
        return v;
    }
    void select(const std::string& driver, const std::string& id) override { driver_ = maFindDriver(driver) ? driver : ""; name_ = id; }
    std::string driver() const override {
        if (ctxOpen_)
            for (const auto& d : kMaDrivers) if (d.backend == ctx_.backend) return d.id;
        return driver_;
    }
    bool lost() override { return open_ && lost_.load(); }

private:
    static void note(const ma_device_notification* n) {
        auto* o = static_cast<MiniaudioOutput*>(n->pDevice->pUserData);
        if (n->type == ma_device_notification_type_stopped && !o->closing_.load()) o->lost_.store(true);
    }
    static void cb(ma_device* d, void* out, const void*, ma_uint32 n) {
        auto* o = static_cast<MiniaudioOutput*>(d->pUserData);
        float* io = static_cast<float*>(out);
        for (ma_uint32 done = 0; done < n;) {
            const int len = int(std::min<ma_uint32>(n - done, ma_uint32(kMaxBlock)));
            o->p_.render(o->l_.data(), o->r_.data(), len);
            for (int i = 0; i < len; ++i) {
                io[2 * (done + ma_uint32(i))] = o->l_[size_t(i)];
                io[2 * (done + ma_uint32(i)) + 1] = o->r_[size_t(i)];
            }
            done += ma_uint32(len);
        }
    }
    Player& p_;
    std::vector<float> l_, r_;
    ma_context ctx_{};
    ma_device dev_{};
    bool open_ = false, ctxOpen_ = false;
    std::atomic<bool> lost_{false}, closing_{false};
    std::string driver_, name_;
};
#endif

#ifdef _WIN32
// ---------- ASIO (Windows): ogni driver ASIO installato è un "dispositivo". Il driver vive su un thread suo con COM
// (molti driver vogliono le chiamate tutte dallo stesso thread e i messaggi di Windows); il suono arriva da
// bufferSwitch sul thread del driver. I primi due canali d'uscita, al tasso del brano (ASIO non converte).
static std::vector<std::string> asioDriverNames() {
    std::vector<std::string> v;
    AsioDriverList list;
    for (int i = 0; i < list.asioGetNumDev(); ++i) {
        char name[MAXDRVNAMELEN] = {0};
        if (list.asioGetDriverName(i, name, MAXDRVNAMELEN) == 0 && name[0]) v.push_back(name);
    }
    return v;
}
class AsioOutput;
static std::atomic<AsioOutput*> gAsio{nullptr};  // ASIO non passa un puntatore ai callback: uno alla volta

class AsioOutput : public Output {
public:
    explicit AsioOutput(Player& p) : p_(p) {}
    ~AsioOutput() override { close(); }
    bool open(double fs, std::string& err) override {
        close();
        std::string name = name_;
        if (name.empty()) {
            auto all = asioDriverNames();
            if (all.empty()) { err = "no ASIO driver installed"; return false; }
            name = all[0];
        }
        std::mutex m;
        std::condition_variable cv;
        bool done = false, ok = false;
        std::string e;
        stop_ = false;
        th_ = std::thread([&, name, fs] {
            CoInitialize(nullptr);
            AsioDriverList list;
            int idx = -1;
            for (int i = 0; i < list.asioGetNumDev(); ++i) {
                char n[MAXDRVNAMELEN] = {0};
                if (list.asioGetDriverName(i, n, MAXDRVNAMELEN) == 0 && name == n) { idx = i; break; }
            }
            IASIO* drv = nullptr;
            std::string why;
            bool started = false, buffers = false;
            if (idx < 0) why = "the chosen audio output is not connected";
            else if (list.asioOpenDriver(idx, reinterpret_cast<void**>(&drv)) != 0 || !drv) why = "could not open the ASIO driver";
            else if (!drv->init(GetDesktopWindow())) {
                char msg[128] = {0};
                drv->getErrorMessage(msg);
                why = std::string("the ASIO driver did not start") + (msg[0] ? std::string(": ") + msg : std::string());
            } else {
                why = setup(drv, fs);
                buffers = why.empty();
                if (buffers) {
                    gAsio.store(this);
                    if (drv->start() == ASE_OK) started = true;
                    else why = "could not start the ASIO driver";
                }
            }
            {
                std::lock_guard<std::mutex> g(m);
                ok = started;
                e = why;
                done = true;
            }
            cv.notify_all();
            // finché è aperto: messaggi di Windows per il driver
            while (started && !stop_.load()) {
                MSG msg;
                while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessage(&msg); }
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
            if (started) drv->stop();
            gAsio.store(nullptr);
            if (buffers) drv->disposeBuffers();
            if (drv) list.asioCloseDriver(idx);
            CoUninitialize();
        });
        {
            std::unique_lock<std::mutex> l(m);
            cv.wait(l, [&] { return done; });
        }
        if (!ok) { err = e; close(); return false; }
        open_ = true;
        lost_ = false;
        devName_ = name;
        return true;
    }
    void close() override {
        stop_ = true;
        if (th_.joinable()) th_.join();
        open_ = false;
        drv_ = nullptr;
    }
    std::string device() const override { return open_ ? devName_ : std::string("ASIO"); }
    std::vector<DriverInfo> drivers() override {
        if (asioDriverNames().empty()) return {};
        return {{"asio", "ASIO"}};
    }
    std::vector<DeviceInfo> devices(const std::string&) override {
        std::vector<DeviceInfo> v;
        auto all = asioDriverNames();
        for (size_t i = 0; i < all.size(); ++i) {
            DeviceInfo d;
            d.id = d.name = all[i];
            d.isDefault = i == 0;
            v.push_back(d);
        }
        return v;
    }
    void select(const std::string&, const std::string& id) override { name_ = id; }
    std::string driver() const override { return "asio"; }
    bool lost() override { return open_ && lost_.load(); }

private:
    // canali, tasso, buffer; "" se va tutto bene
    std::string setup(IASIO* drv, double fs) {
        long nin = 0, nout = 0;
        if (drv->getChannels(&nin, &nout) != ASE_OK || nout < 1) return "the ASIO driver has no outputs";
        if (drv->canSampleRate(fs) != ASE_OK) return "the ASIO driver does not support " + std::to_string(long(fs)) + " Hz";
        ASIOSampleRate cur = 0;
        if (drv->getSampleRate(&cur) != ASE_OK || cur != fs)
            if (drv->setSampleRate(fs) != ASE_OK) return "the ASIO driver could not switch to " + std::to_string(long(fs)) + " Hz";
        long mn = 0, mx = 0, pref = 0, gran = 0;
        if (drv->getBufferSize(&mn, &mx, &pref, &gran) != ASE_OK || pref <= 0) return "the ASIO driver gave no buffer size";
        nch_ = nout >= 2 ? 2 : 1;
        ASIOChannelInfo ci = {};
        ci.channel = 0;
        ci.isInput = ASIOFalse;
        if (drv->getChannelInfo(&ci) != ASE_OK) return "the ASIO driver gave no channel information";
        type_ = ci.type;
        switch (type_) {
            case ASIOSTInt16LSB: case ASIOSTInt24LSB: case ASIOSTInt32LSB: case ASIOSTFloat32LSB: case ASIOSTFloat64LSB:
            case ASIOSTInt32LSB16: case ASIOSTInt32LSB18: case ASIOSTInt32LSB20: case ASIOSTInt32LSB24: break;
            default: return "unsupported ASIO sample format (" + std::to_string(long(type_)) + ")";
        }
        frames_ = pref;
        l_.assign(size_t(pref), 0.0f);
        r_.assign(size_t(pref), 0.0f);
        for (long c = 0; c < nch_; ++c) {
            info_[c] = {};
            info_[c].isInput = ASIOFalse;
            info_[c].channelNum = c;
        }
        cbs_.bufferSwitch = &AsioOutput::bufferSwitch;
        cbs_.sampleRateDidChange = &AsioOutput::rateChanged;
        cbs_.asioMessage = &AsioOutput::message;
        cbs_.bufferSwitchTimeInfo = &AsioOutput::bufferSwitchTimeInfo;
        if (drv->createBuffers(info_, nch_, pref, &cbs_) != ASE_OK) return "the ASIO driver could not create its buffers";
        outputReady_ = drv->outputReady() == ASE_OK;
        drv_ = drv;
        return "";
    }
    static void write(void* dst, const float* src, long n, ASIOSampleType t) {
        auto clip = [](float x) { return x > 1.0f ? 1.0f : (x < -1.0f ? -1.0f : x); };
        switch (t) {
            case ASIOSTFloat32LSB: std::memcpy(dst, src, sizeof(float) * size_t(n)); break;
            case ASIOSTFloat64LSB: { auto* d = static_cast<double*>(dst); for (long i = 0; i < n; ++i) d[i] = src[i]; } break;
            case ASIOSTInt16LSB: { auto* d = static_cast<int16_t*>(dst); for (long i = 0; i < n; ++i) d[i] = int16_t(std::lrint(clip(src[i]) * 32767.0f)); } break;
            case ASIOSTInt24LSB: {
                auto* d = static_cast<unsigned char*>(dst);
                for (long i = 0; i < n; ++i) {
                    int32_t v = int32_t(std::lrint(double(clip(src[i])) * 8388607.0));
                    d[3 * i] = (unsigned char)(v & 0xff); d[3 * i + 1] = (unsigned char)((v >> 8) & 0xff); d[3 * i + 2] = (unsigned char)((v >> 16) & 0xff);
                }
            } break;
            default: {  // interi a 32 bit, allineati a 32/16/18/20/24 bit
                int bits = t == ASIOSTInt32LSB16 ? 16 : t == ASIOSTInt32LSB18 ? 18 : t == ASIOSTInt32LSB20 ? 20 : t == ASIOSTInt32LSB24 ? 24 : 32;
                double scale = double((1u << (bits - 1)) - 1u);
                if (bits == 32) scale = 2147483647.0;
                auto* d = static_cast<int32_t*>(dst);
                for (long i = 0; i < n; ++i) d[i] = int32_t(std::llrint(double(clip(src[i])) * scale));
            } break;
        }
    }
    void fill(long index) {
        const long n = frames_;
        p_.render(l_.data(), r_.data(), int(n));
        write(info_[0].buffers[index], l_.data(), n, type_);
        if (nch_ > 1) write(info_[1].buffers[index], r_.data(), n, type_);
        if (outputReady_ && drv_) drv_->outputReady();
    }
    static void bufferSwitch(long index, ASIOBool) { if (AsioOutput* o = gAsio.load()) o->fill(index); }
    static ASIOTime* bufferSwitchTimeInfo(ASIOTime* t, long index, ASIOBool) { if (AsioOutput* o = gAsio.load()) o->fill(index); return t; }
    static void rateChanged(ASIOSampleRate) { if (AsioOutput* o = gAsio.load()) o->lost_.store(true); }
    static long message(long selector, long value, void*, double*) {
        switch (selector) {
            case kAsioSelectorSupported:
                return (value == kAsioResetRequest || value == kAsioEngineVersion || value == kAsioResyncRequest ||
                        value == kAsioLatenciesChanged || value == kAsioSupportsTimeInfo) ? 1L : 0L;
            case kAsioResetRequest: if (AsioOutput* o = gAsio.load()) o->lost_.store(true); return 1L;  // si riapre al prossimo controllo
            case kAsioResyncRequest: case kAsioLatenciesChanged: return 1L;
            case kAsioEngineVersion: return 2L;
            case kAsioSupportsTimeInfo: return 0L;
        }
        return 0L;
    }
    Player& p_;
    std::thread th_;
    std::atomic<bool> stop_{false}, lost_{false};
    bool open_ = false, outputReady_ = false;
    std::string name_, devName_;
    IASIO* drv_ = nullptr;
    ASIOBufferInfo info_[2] = {};
    ASIOCallbacks cbs_ = {};
    ASIOSampleType type_ = ASIOSTFloat32LSB;
    long nch_ = 2, frames_ = 512;
    std::vector<float> l_, r_;
};

// Windows: WASAPI, DirectSound, MME (miniaudio) e ASIO dietro la stessa uscita
class WinOutput : public Output {
public:
    explicit WinOutput(Player& p) : ma_(p), asio_(p) {}
    ~WinOutput() override { close(); }
    bool open(double fs, std::string& err) override {
        close();
        cur_ = drv_ == "asio" ? static_cast<Output*>(&asio_) : static_cast<Output*>(&ma_);
        return cur_->open(fs, err);
    }
    void close() override { ma_.close(); asio_.close(); }
    std::string device() const override { return cur_->device(); }
    std::vector<DriverInfo> drivers() override {
        auto v = ma_.drivers();
        for (auto& d : asio_.drivers()) v.push_back(d);
        return v;
    }
    std::vector<DeviceInfo> devices(const std::string& driver) override { return driver == "asio" ? asio_.devices(driver) : ma_.devices(driver); }
    void select(const std::string& driver, const std::string& id) override {
        drv_ = driver;
        ma_.select(driver == "asio" ? std::string() : driver, id);
        asio_.select(driver, id);
    }
    std::string driver() const override { return cur_->driver(); }
    bool lost() override { return cur_->lost(); }

private:
    MiniaudioOutput ma_;
    AsioOutput asio_;
    Output* cur_ = &ma_;
    std::string drv_;
};
#endif

// ---------- thread di lavoro (un lavoro alla volta; l'anteprima tiene solo la richiesta più recente)
class Worker {
public:
    Worker() : th_([this] { loop(); }) {}
    ~Worker() {
        { std::lock_guard<std::mutex> g(mx_); stop_ = true; }
        cv_.notify_all();
        th_.join();
    }
    void post(std::function<void()> job) {
        { std::lock_guard<std::mutex> g(mx_); q_.push_back(std::move(job)); }
        cv_.notify_all();
    }

private:
    void loop() {
        for (;;) {
            std::function<void()> job;
            {
                std::unique_lock<std::mutex> l(mx_);
                cv_.wait(l, [&] { return stop_ || !q_.empty(); });
                if (stop_ && q_.empty()) return;
                job = std::move(q_.front());
                q_.pop_front();
            }
            job();
        }
    }
    std::mutex mx_;
    std::condition_variable cv_;
    std::deque<std::function<void()>> q_;
    bool stop_ = false;
    std::thread th_;
};

// ---------- servizio
static bool s_fastEvals = false;  // --fast (prove): ottimizzatore breve
struct Service {
    Yamnet net;  // riconoscimento dei suoni (facoltativo: senza modello si usa la stima euristica)
    MasterModel learned;  // 1.3: modello appreso dai master (facoltativo: senza, solo l'assistente a stadi)
    Player player;
    std::unique_ptr<Output> out;     // uscita vera (Core Audio / miniaudio)
    std::unique_ptr<Output> silent;  // senza dispositivo: il tempo scorre lo stesso
    bool testNull = false, nullOut = false, fast = false;  // testNull: --null-output; nullOut: in questo momento senza suono
    std::string devName, path;
    std::string selDriver, selDevice;  // scelta dell'utente ("" = predefinito)
    double outFs = 48000;
    std::recursive_mutex mx;  // params, before, reference, player.buf (lato comandi)
    Params params;
    Analysis before, reference;
    bool hasBefore = false, hasReference = false;
    std::string referencePath;
    std::shared_ptr<const MultiBuffer> source;  // 1.6: brano con tutti i canali (anche mono/stereo), per l'export
    std::atomic<int> srcChannels{2};  // 1.6: canali del brano per la vista dal vivo per canale (mono: nessuna)
    std::atomic<unsigned> previewGen{0};
    std::atomic<bool> running{true};
    Worker worker;
    std::thread meterThread;

    void closeOutput() {
        if (out) out->close();
        if (silent) silent->close();
    }
    Output* makeOutput() {
#ifdef __APPLE__
        return new CoreAudioOutput(player);
#elif defined(_WIN32)
        return new WinOutput(player);
#else
        return new MiniaudioOutput(player);
#endif
    }
    // Apre l'uscita scelta; se non c'è, quella predefinita; se manca anche quella, nessun suono (analisi ed export vanno).
    void openOutput(double fs) {
        outFs = fs;
        closeOutput();
        std::string err;
        bool ok = false, fallback = false;
        if (!testNull) {
            if (!out) out.reset(makeOutput());
            out->select(selDriver, selDevice);
            out->setWantChannels(player.channels());
            ok = out->open(fs, err);
            if (!ok && (!selDriver.empty() || !selDevice.empty())) {
                std::string e2;
                out->select("", "");
                ok = out->open(fs, e2);
                fallback = ok;
            }
        }
        if (!ok) {
            if (!silent) silent.reset(new NullOutput(player, testNull && fast));
            std::string e2;
            silent->open(fs, e2);
        }
        nullOut = !ok;
        devName = ok ? out->device() : silent->device();
        JsonWriter w;
        w.begin();
        w.text("type", "audio");
        w.raw("ok", ok ? "true" : "false");
        w.text("device", devName);
        w.text("driver", ok ? out->driver() : std::string());
        w.text("selectedDriver", selDriver);
        w.text("selectedDevice", selDevice);
        w.raw("fallback", fallback ? "true" : "false");
        w.num("sampleRate", fs);
        const int openCh = ok ? out->openChannels() : 2;
        w.num("channels", openCh);
        if (!err.empty()) w.text("error", err);
        w.end();
        emitRaw(w.str());
        // 1.6: brano multicanale su un'uscita con meno canali: suona solo la coppia frontale, l'export resta completo
        if (player.channels() > 2 && openCh < player.channels()) {
            JsonWriter n;
            n.begin();
            n.text("type", "notice");
            n.text("code", "multichannelFrontPair");
            n.num("channels", player.channels());
            n.num("outputChannels", openCh);
            n.text("message", "This output plays " + std::to_string(openCh) + " channels: you are hearing only the front L/R pair of the " +
                                  std::to_string(player.channels()) + "-channel track (no downmix). Processing and export keep all channels.");
            n.end();
            emitRaw(n.str());
        }
    }
    void emitDevices(const std::string& driver) {
        JsonWriter w;
        w.begin();
        w.text("type", "devices");
        std::vector<DriverInfo> drv;
        if (!testNull) {
            if (!out) out.reset(makeOutput());
            drv = out->drivers();
        }
        std::string d = driver;
        if (d.empty()) d = !selDriver.empty() ? selDriver : (!drv.empty() ? drv[0].id : std::string());
        w.beginArray("drivers");
        for (const auto& x : drv) {
            w.begin(nullptr);
            w.text("id", x.id);
            w.text("name", x.name);
            w.end();
        }
        w.endArray();
        w.text("driver", d);
        w.beginArray("devices");
        if (!testNull)
            for (const auto& x : out->devices(d)) {
                w.begin(nullptr);
                w.text("id", x.id);
                w.text("name", x.name);
                w.raw("default", x.isDefault ? "true" : "false");
                w.end();
            }
        w.endArray();
        w.text("selectedDriver", selDriver);
        w.text("selectedDevice", selDevice);
        w.text("device", devName);
        w.end();
        emitRaw(w.str());
    }

    void emitState() {
        std::lock_guard<std::recursive_mutex> g(mx);
        JsonWriter w;
        w.begin();
        w.text("type", "state");
        w.raw("playing", player.playing.load() ? "true" : "false");
        w.raw("bypass", player.bypass.load() ? "true" : "false");
        w.raw("match", player.match.load() ? "true" : "false");
        w.num("t", double(player.pos.load()) / player.fs);
        w.raw("params", paramsToJson(params));
        w.end();
        emitRaw(w.str());
    }

    void setParams(const Params& p) {
        std::lock_guard<std::recursive_mutex> lk(mx);
        params = p;
        clampParams(params);
        {
            std::lock_guard<std::mutex> g(player.paramMx);
            player.pending = params;
            player.paramsDirty.store(true, std::memory_order_release);
        }
        schedulePreview();
    }

    // Anteprima: rende tutto il brano con i parametri attuali (dopo 350 ms di quiete) e misura il risultato.
    void schedulePreview() {
        std::lock_guard<std::recursive_mutex> lk(mx);
        auto b = player.buf;
        if (!b) return;
        auto mb = player.mbuf;
        const int srcCh = source ? source->channels() : 2;
        unsigned gen = ++previewGen;
        Params p = params;
        std::thread([this, gen, p, b, mb, srcCh] {
            std::this_thread::sleep_for(std::chrono::milliseconds(350));
            if (gen != previewGen.load()) return;
            worker.post([this, gen, p, b, mb, srcCh] {
                if (gen != previewGen.load()) return;
                // 1.6: multicanale: tutta la catena multicanale (limiter collegato), misure sulla coppia frontale
                MultiBuffer mo;
                std::string merr;
                const bool multi = mb && renderMulti(*mb, p, mo, merr);
                Buffer o = multi ? frontPair(mo) : render(*b, p);
                if (gen != previewGen.load()) return;
                Analysis a = analyze(o);
                if (gen != previewGen.load()) return;
                std::lock_guard<std::recursive_mutex> lk(mx);
                double mg = (hasBefore && std::isfinite(a.integrated) && std::isfinite(before.integrated))
                                ? clampd(before.integrated - a.integrated, -30, 6) : 0;
                player.matchGainDb.store(mg);
                JsonWriter w;
                w.begin();
                w.text("type", "preview");
                w.raw("after", analysisToJson(a));
                w.num("matchGainDb", mg);
                w.raw("peaks", peaksJson(o));
                if (multi) {
                    w.raw("peaksCh", peaksChJson(mo));
                    w.raw("multichannel", multiMeasureToJson(measureMulti(mo)));
                    w.raw("spectrogramCh", spectrogramChJson(mo));  // 1.6: una corsia per canale
                } else {
                    MultiBuffer vc = viewChannels(o, srcCh);  // mono: un canale, stereo: L e R
                    w.raw("peaksCh", peaksChJson(vc));
                    if (vc.channels() > 1) w.raw("spectrogramCh", spectrogramChJson(vc));
                }
                w.raw("spectrogram", spectrogramJson(spectrogram(o)));
                w.raw("loudness", loudnessCurveJson(loudnessCurve(o)));
                w.end();
                emitRaw(w.str());
            });
        }).detach();
    }

    void busy(const std::string& what, bool on) {
        JsonWriter w;
        w.begin();
        w.text("type", "busy");
        w.text("what", what);
        w.raw("on", on ? "true" : "false");
        w.end();
        emitRaw(w.str());
    }

    void handle(const JsonValue& c) {
        std::lock_guard<std::recursive_mutex> lk(mx);
        std::string cmd = c.string("cmd");
        if (cmd == "hello") {
            JsonWriter w;
            w.begin();
            w.text("type", "hello");
            w.text("version", kVersion);
            w.raw("paramTable", paramTableJson());
            w.raw("params", paramsToJson(params));
            w.raw("legacyDefaults", legacyDefaultsJson());  // 1.6: migrazione di impostazioni e preset vecchi
            w.num("stateVersion", kStateVersion);
            w.text("device", devName);
            w.raw("audioOk", nullOut ? "false" : "true");
            w.raw("model", net.ok() ? "true" : "false");
            w.end();
            emitRaw(w.str());
        } else if (cmd == "load") {
            std::string p = c.string("path");
            busy("load", true);
            worker.post([this, p] {
                // 1.6: tutti i canali. Stereo e mono: percorso di sempre (mono = stereo con l = r); quad, 5.1, 7.1,
                // 7.1.4: catena multicanale, con la coppia frontale L/R per analisi, anteprima e assistente
                auto mb = std::make_shared<MultiBuffer>();
                std::string err;
                WavInfo info;
                if (!readAudioMulti(p, *mb, err, &info)) { busy("load", false); emitError(err, "load"); return; }
                if (!formatMasterable(mb->format)) { busy("load", false); emitError(notMasterableReason(mb->format, mb->channels()), "load"); return; }
                const bool multi = mb->channels() > 2;
                std::shared_ptr<const Buffer> sb = std::make_shared<Buffer>(frontPair(*mb));
                Analysis a = analyze(*sb);
                // cambio di brano: audio fermo, nuovo tasso, nuova catena
                std::lock_guard<std::recursive_mutex> lk(mx);
                player.playing.store(false);
                closeOutput();
                player.buf = sb;
                player.mbuf = multi ? std::shared_ptr<const MultiBuffer>(mb) : nullptr;
                source = mb;
                srcChannels.store(mb->channels());
                player.prepare(sb->sampleRate);
                player.chain.setParams(params);
                if (multi) player.mchain.setParams(params);
                player.pos.store(0);
                openOutput(sb->sampleRate);
                path = p;
                before = a;
                hasBefore = true;
                JsonWriter w;
                w.begin();
                w.text("type", "loaded");
                w.text("path", p);
                w.num("seconds", sb->seconds());
                w.num("sampleRate", sb->sampleRate);
                w.num("channels", info.channels);
                w.text("layout", channelLayout(mb->format).key);       // 1.6: "mono" "stereo" "quad" "5.1" "7.1" "7.1.4"
                w.text("channelOrder", channelLayout(mb->format).order); // es. "L R C LFE Ls Rs"
                w.num("bits", info.bits);
                w.raw("float", info.isFloat ? "true" : "false");
                w.raw("analysis", analysisToJson(a));
                w.raw("peaks", peaksJson(*sb));
                w.raw("peaksCh", peaksChJson(*mb));  // 1.6: forma d'onda per canale ([min,max])
                if (mb->channels() > 1) w.raw("spectrogramCh", spectrogramChJson(*mb));  // 1.6: spettrogramma per canale
                if (multi) w.raw("multichannel", multiMeasureToJson(measureMulti(*mb)));
                w.raw("spectrogram", spectrogramJson(spectrogram(*sb)));
                w.raw("loudness", loudnessCurveJson(loudnessCurve(*sb)));
                w.end();
                emitRaw(w.str());
                busy("load", false);
                schedulePreview();
                if (net.ok()) {
                    worker.post([this, sb, a] {
                        busy("recognize", true);
                        StyleGuess g = guessStyle(*sb, a, &net);
                        emitRaw("{\"type\":\"recognized\",\"path\":" + JsonWriter::quote(path) + ",\"recognition\":" + recognitionJson(g) + "}");
                        busy("recognize", false);
                    });
                }
            });
        } else if (cmd == "play") {
            if (!player.buf) { emitError("no track loaded", cmd); return; }
            player.playing.store(true);
            emitState();
        } else if (cmd == "pause") {
            player.playing.store(false);
            emitState();
        } else if (cmd == "seek") {
            if (!player.buf) return;
            double t = clampd(c.number("t", 0), 0, player.buf->seconds());
            player.seekTo.store((long long)(t * player.fs));
            player.pos.store((long long)(t * player.fs));
            emitState();
        } else if (cmd == "params") {
            const JsonValue* pv = c.get("params");
            if (!pv || pv->type != JsonValue::Object) { emitError("missing params object", cmd); return; }
            Params p = params;
            for (const auto& kv : pv->obj)
                if (kv.second.type == JsonValue::Number) setParam(p, kv.first, kv.second.num);
            setParams(p);
            emitState();
        } else if (cmd == "bypass") {
            player.bypass.store(c.boolean("on", !player.bypass.load()));
            emitState();
        } else if (cmd == "match") {
            player.match.store(c.boolean("on", !player.match.load()));
            emitState();
        } else if (cmd == "resetMeters") {
            player.resetMeters.store(true);
        } else if (cmd == "reference") {
            std::string p = c.string("path");
            busy("reference", true);
            worker.post([this, p] {
                Buffer rb;
                std::string err;
                if (!readAudio(p, rb, err)) { busy("reference", false); emitError(err, "reference"); return; }
                Analysis ra = analyze(rb);
                std::lock_guard<std::recursive_mutex> lk(mx);
                reference = ra;
                hasReference = true;
                referencePath = p;
                JsonWriter w;
                w.begin();
                w.text("type", "reference");
                w.text("path", p);
                w.raw("analysis", analysisToJson(reference));
                w.end();
                emitRaw(w.str());
                busy("reference", false);
            });
        } else if (cmd == "clearReference") {
            worker.post([this] {
                std::lock_guard<std::recursive_mutex> lk(mx);
                hasReference = false;
                referencePath.clear();
                emitRaw("{\"type\":\"reference\",\"path\":null}");
            });
        } else if (cmd == "auto") {
            auto b = player.buf;
            if (!b) { emitError("no track loaded", cmd); return; }
            AutoOptions opt;
            opt.style = styleFromKey(c.string("style", "neutral"));
            opt.targetLufs = c.number("target", NAN);  // assente = obiettivo del profilo
            opt.classifier = net.ok() ? &net : nullptr;
            opt.ceiling = c.number("ceiling", -1);
            opt.model = learned.loaded ? &learned : nullptr;
            opt.optimize = c.boolean("ml", true);
            opt.optimizeEvals = s_fastEvals ? 48 : 256;
            opt.progress = [](double v) {
                char b[96];
                std::snprintf(b, sizeof b, "{\"type\":\"progress\",\"task\":\"auto\",\"value\":%.3f}", v);
                emitRaw(b);
            };
            bool useRef = c.boolean("useReference", true);
            bool refLoud = c.boolean("referenceLoudness", false);
            Params base = params;
            busy("auto", true);
            worker.post([this, b, opt, useRef, refLoud, base]() mutable {
                Analysis ref;
                bool haveRef;
                { std::lock_guard<std::recursive_mutex> lk(mx); ref = reference; haveRef = hasReference; }
                if (useRef && haveRef) { opt.reference = &ref; opt.useReferenceLoudness = refLoud; }
                opt.separator = sharedDemucs();  // voce isolata per la protezione della voce (Resources/demucs-vocals.fcpm)
                AutoResult r = autoMaster(*b, opt, base);
                const bool multi = player.mbuf != nullptr;
                if (multi)
                    r.notes.push_back(std::string("Multichannel ") + channelLayout(player.mbuf->format).key +
                                      ": settings decided on the front L/R pair and applied to every pair (centre in mono, LFE " +
                                      (r.params.mcLfe >= 0.5 ? "with the full chain" : "trim and limiter only") +
                                      "); the loudness target refers to the L/R pair, the limiter is linked on all channels.");
                setParams(r.params);
                if (!multi) ++previewGen;  // l'automatico ha già il risultato: niente anteprima doppia
                // multicanale: l'anteprima (setParams) rende tutti i canali con il limiter collegato
                double mg = (std::isfinite(r.after.integrated) && std::isfinite(r.before.integrated))
                                ? clampd(r.before.integrated - r.after.integrated, -30, 6) : 0;
                player.matchGainDb.store(mg);
                JsonWriter w;
                w.begin();
                w.text("type", "auto");
                w.raw("params", paramsToJson(r.params));
                w.raw("before", analysisToJson(r.before));
                w.raw("after", analysisToJson(r.after));
                w.num("matchGainDb", mg);
                w.raw("peaks", peaksJson(r.output));
                if (!multi) {  // 1.6: stereo e mono non hanno l'anteprima dopo l'automatico: corsie per canale qui
                    MultiBuffer vc = viewChannels(r.output, source ? source->channels() : 2);
                    w.raw("peaksCh", peaksChJson(vc));
                    if (vc.channels() > 1) w.raw("spectrogramCh", spectrogramChJson(vc));
                }
                w.raw("spectrogram", spectrogramJson(spectrogram(r.output)));
                w.raw("loudness", loudnessCurveJson(loudnessCurve(r.output)));
                w.raw("usedReference", opt.reference ? "true" : "false");
                w.text("style", styleKey(r.style));
                if (r.styleGuessed) { w.text("detectedStyle", styleKey(r.style)); w.raw("recognition", recognitionJson(r.guess)); }
                w.num("voice", r.voice);
                w.num("target", r.targetLufs);
                w.raw("ml", r.optimized ? "true" : "false");
                if (r.optimized) { w.num("mlStart", r.lossStart); w.num("mlEnd", r.lossEnd); }
                w.beginArray("notes");
                for (const auto& n : r.notes) w.text(nullptr, n);
                w.endArray();
                w.end();
                emitRaw(w.str());
                busy("auto", false);
            });
        } else if (cmd == "export") {
            auto b = player.buf;
            if (!b) { emitError("no track loaded", cmd); return; }
            std::string p = c.string("path");
            int bits = int(c.number("bits", 24));
            bool dither = c.boolean("dither", true);
            bool shaping = c.boolean("noiseShaping", false);
            double rate = c.number("sampleRate", 0);
            Params pr = params;
            auto src = source;
            busy("export", true);
            worker.post([this, b, src, p, bits, dither, shaping, rate, pr] {
                std::string err;
                // 1.6 render: come il render di una DAW (catena in doppia precisione, latenza compensata al campione),
                // poi conversione di frequenza (sinc) e solo alla fine quantizzazione con dither. Stesso percorso della
                // riga di comando (writeMasterFile, Multi.h). Stereo: render della 1.5, stessi byte di prima; mono e
                // multicanale: tutti i canali (mono resta mono), stesso formato e ordine dei canali, maschera WAV.
                MultiBuffer mo;
                if (src && src->format != ChannelFormat::Stereo) {
                    if (!renderMulti(*src, pr, mo, err)) { busy("export", false); emitError(err, "export"); return; }
                } else {
                    mo = fromStereo(render(*b, pr));
                }
                MasterFileOptions fo;
                fo.bits = bits;
                fo.dither = dither;
                fo.noiseShaping = shaping;
                fo.sampleRate = rate;
                MultiBuffer wr;
                if (!writeMasterFile(p, mo, fo, err, &wr)) { busy("export", false); emitError(err, "export"); return; }
                const bool multi = wr.format != ChannelFormat::Stereo;
                Analysis a = analyze(frontPair(wr));
                JsonWriter w;
                w.begin();
                w.text("type", "exported");
                w.text("path", p);
                w.num("bits", bits);
                w.raw("dither", dither && bits != 32 ? "true" : "false");
                w.raw("noiseShaping", shaping && dither && bits != 32 ? "true" : "false");
                w.num("sampleRate", wr.sampleRate);
                if (multi) {
                    w.num("channels", wr.channels());
                    w.text("layout", channelLayout(wr.format).key);
                }
                w.raw("after", analysisToJson(a));
                if (multi) w.raw("multichannel", multiMeasureToJson(measureMulti(wr)));
                w.end();
                emitRaw(w.str());
                busy("export", false);
            });
        } else if (cmd == "devices") {
            emitDevices(c.string("driver"));
        } else if (cmd == "setDevice") {
            selDriver = c.string("driver");
            selDevice = c.string("id");
            openOutput(outFs);
        } else if (cmd == "quit") {
            running.store(false);
        } else {
            emitError("unknown command: " + cmd, cmd);
        }
    }

    ScopeBuilder scope;
    std::unique_ptr<LogSpectrum> chSpec;  // 1.6: spettro dal vivo di ogni canale (96 bande, FFT 2048)
    std::vector<float> chFrame, chDb;
    // Visualizzazioni dal vivo: spettro prima/dopo, picco e RMS per canale, correlazione, vettorscopio.
    // 1.6: con due o piu' canali anche "chPre"/"chPost", lo spettro di ogni canale (per sonogramma e analizzatore a corsie).
    void emitScope() {
        Player& P = player;
        const unsigned long long w = P.ringW.load(std::memory_order_acquire);
        std::string s = scope.build(P.preL, P.preR, P.outRingL, P.outRingR, kRing, w, P.fs, P.abMode.load());
        const int N = P.channels();
        const bool multi = P.mbuf != nullptr;
        if (N >= 2 && srcChannels.load() >= 2 && s.size() > 2 && s.back() == '}') {
            if (!chSpec || chSpec->sampleRate() != P.fs) { chSpec.reset(new LogSpectrum(2048, 96, P.fs)); chFrame.assign(2048, 0.0f); chDb.assign(96, 0.0f); }
            const unsigned long long R = kRing;
            std::string add;
            add.reserve(size_t(N) * 2 * 96 * 5 + 32);
            char b[16];
            for (int pass = 0; pass < 2; ++pass) {
                add += pass ? ",\"chPost\":[" : ",\"chPre\":[";
                for (int c = 0; c < N; ++c) {
                    const float* ring = multi ? (pass ? P.chOut.data() : P.chPre.data()) + size_t(c) * kRing
                                              : (pass ? (c ? P.outRingR : P.outRingL) : (c ? P.preR : P.preL));
                    for (int i = 0; i < 2048; ++i) chFrame[size_t(i)] = ring[size_t((w + R * 4 - (unsigned long long)(2048 - i)) % R)];
                    chSpec->compute(chFrame.data(), chDb.data());
                    add += c ? ",[" : "[";
                    for (int k = 0; k < 96; ++k) { std::snprintf(b, sizeof b, "%s%.0f", k ? "," : "", chDb[size_t(k)]); add += b; }
                    add += "]";
                }
                add += "]";
            }
            if (multi && N > 2) add += channelLevelsJson(P.chOut.data(), N, kRing, w, P.fs);  // misuratori LEVELS per canale
            s.pop_back();
            s += add + "}";
        }
        emitRaw(s);
    }

    void meterLoop() {
        bool wasPlaying = false;
        int tick = 0;
        while (running.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(33));
            if (++tick % 30 == 0) {  // ogni secondo: se l'uscita scelta è stata scollegata, si torna a quella predefinita
                std::lock_guard<std::recursive_mutex> lk(mx);
                if (out && !nullOut && out->lost()) openOutput(outFs);
            }
            bool pl = player.playing.load();
            if (player.ended.exchange(false)) {
                emitRaw("{\"type\":\"ended\"}");
                emitState();
            }
            if (!pl && !wasPlaying) continue;
            wasPlaying = pl;
            JsonWriter w;
            w.begin();
            w.text("type", "meters");
            w.num("t", std::max(0.0, double(player.pos.load() - player.chain.latency()) / player.fs));  // stessa latenza anche multicanale
            w.raw("playing", pl ? "true" : "false");
            w.num("momentary", player.mM.load());
            w.num("shortTerm", player.mS.load());
            w.num("truePeak", linToDb(player.tpHold.load()));
            w.beginArray("gr");
            w.num(nullptr, player.gr0.load());
            w.num(nullptr, player.gr1.load());
            w.num(nullptr, player.gr2.load());
            w.endArray();
            w.num("limiter", player.lim.load());
            w.beginArray("dyn");
            for (auto& d : player.dyn) w.num(nullptr, d.load());
            w.endArray();
            w.end();
            emitRaw(w.str());
            emitScope();
        }
    }
};

int main(int argc, char** argv) {
#ifdef _WIN32
    // righe JSON: niente \r\n aggiunti da Windows su stdout, niente \r lasciati su stdin
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    Service s;
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--null-output")) s.testNull = true;
        else if (!std::strcmp(argv[i], "--fast")) { s.fast = true; s_fastEvals = true; }
        else if (!std::strcmp(argv[i], "--version")) { std::printf("%s\n", kVersion); return 0; }
    }
    {
        std::string exe = platform::exePath();
        if (exe.empty()) exe = argv[0];
        std::string model = findYamnetModel(exe), err;
        if (!model.empty() && !s.net.load(model, err)) std::fprintf(stderr, "precisiond: %s\n", err.c_str());
        std::string mm = findMasterModel(exe.c_str());
        if (!mm.empty() && !s.learned.load(mm, err)) std::fprintf(stderr, "precisiond: %s\n", err.c_str());
    }
    s.player.prepare(48000);
    s.player.chain.setParams(s.params);
    s.openOutput(48000);
    s.meterThread = std::thread([&s] { s.meterLoop(); });

    std::string line;
    while (s.running.load() && std::getline(std::cin, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        JsonValue v;
        std::string err;
        if (!JsonValue::parse(line, v, err) || v.type != JsonValue::Object) { emitError("invalid JSON: " + err); continue; }
        s.handle(v);
    }
    s.running.store(false);
    s.player.playing.store(false);
    {
        std::lock_guard<std::recursive_mutex> lk(s.mx);
        s.closeOutput();
    }
    s.meterThread.join();
    std::fflush(stdout);
    std::_Exit(0);  // i thread di anteprima staccati non devono trattenere l'uscita
}
