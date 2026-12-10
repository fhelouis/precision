// FCP PRECISION - prove del plugin: nucleo comune (ascolto, assistente, anteprima, confronto, stato) e Audio Unit
// caricata dal bundle compilato, come farebbe una DAW (senza registrazione di sistema).
//   build/plugin_test [percorso del bundle .component]
#include <AudioToolbox/AudioToolbox.h>
#include <dlfcn.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "../plugin/core/PluginCore.h"
#include "precision/Dsp.h"
#include "precision/Loudness.h"

using namespace precision;
using Buffer = precision::AudioBuffer;

static int failures = 0, checks = 0;
#define CHECK(cond, ...)                                          \
    do {                                                          \
        ++checks;                                                 \
        if (!(cond)) {                                            \
            ++failures;                                           \
            std::printf("  FALLITO %s:%d  ", __FILE__, __LINE__); \
            std::printf(__VA_ARGS__);                             \
            std::printf("\n");                                    \
        }                                                         \
    } while (0)

// Brano di prova: cassa, basso, accordo e rumore filtrato (stereo), circa -20 LUFS
static Buffer song(double fs, double seconds) {
    Buffer b;
    b.sampleRate = fs;
    size_t n = size_t(fs * seconds);
    b.l.resize(n);
    b.r.resize(n);
    unsigned long long r = 1234567;
    double lp = 0;
    for (size_t i = 0; i < n; ++i) {
        double t = double(i) / fs, beat = std::fmod(t, 0.5);
        double kick = std::exp(-beat * 18) * std::sin(2 * kPi * (50 + 80 * std::exp(-beat * 30)) * beat);
        double bass = 0.25 * std::sin(2 * kPi * 55 * t);
        double chord = 0.07 * (std::sin(2 * kPi * 220 * t) + std::sin(2 * kPi * 277.2 * t) + std::sin(2 * kPi * 329.6 * t));
        r = r * 6364136223846793005ull + 1442695040888963407ull;
        double w = double(r >> 11) / double(1ull << 53) * 2 - 1;
        lp += 0.3 * (w - lp);
        double hat = std::fmod(t, 0.25) < 0.03 ? 0.15 * (w - lp) : 0;
        double m = 0.18 * (0.6 * kick + bass + chord + hat);
        b.l[i] = float(m + 0.02 * std::sin(2 * kPi * 440 * t));
        b.r[i] = float(m - 0.02 * std::sin(2 * kPi * 440 * t));
    }
    return b;
}

// ---------- eventi dell'interfaccia raccolti per le prove
struct Events {
    std::mutex m;
    std::condition_variable cv;
    std::vector<std::string> all;
    void push(const std::string& s) {
        std::lock_guard<std::mutex> g(m);
        all.push_back(s);
        cv.notify_all();
    }
    static std::string typeOf(const std::string& s) {
        JsonValue v;
        std::string err;
        return JsonValue::parse(s, v, err) ? v.string("type") : "";
    }
    // aspetta un evento del tipo dato (dopo la posizione from); restituisce il JSON o ""
    std::string waitFor(const std::string& type, size_t& from, int ms = 20000) {
        std::unique_lock<std::mutex> l(m);
        auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
        for (;;) {
            for (; from < all.size(); ++from)
                if (typeOf(all[from]) == type) return all[from++];
            if (cv.wait_until(l, until) == std::cv_status::timeout) return "";
        }
    }
    size_t size() {
        std::lock_guard<std::mutex> g(m);
        return all.size();
    }
};

static size_t paramIndex(const char* id) {
    for (size_t i = 0; i < PluginCore::paramCount(); ++i)
        if (std::string(PluginCore::paramInfo(i).id) == id) return i;
    return size_t(-1);
}

static void processBuffer(PluginCore& c, const Buffer& in, Buffer& out, int block) {
    out.sampleRate = in.sampleRate;
    out.l.assign(in.frames(), 0);
    out.r.assign(in.frames(), 0);
    for (size_t p = 0; p < in.frames(); p += size_t(block)) {
        int n = int(std::min(in.frames() - p, size_t(block)));
        c.process(in.l.data() + p, in.r.data() + p, out.l.data() + p, out.r.data() + p, n);
    }
}

static double lufs(const Buffer& b, size_t skip = 0) {
    LoudnessMeter m;
    m.prepare(b.sampleRate);
    m.process(b.l.data() + skip, b.r.data() + skip, int(b.frames() - skip));
    return m.integrated();
}

// 1.6: vista per canale con bus mono e 5.1 (il plug-in registra la coppia frontale: gli altri canali sono null)
static void testViewChannels() {
    std::printf("Vista per canale (mono, 5.1)\n");
    const double fs = 48000;
    for (int k = 0; k < 2; ++k) {
        const ChannelFormat f = k ? ChannelFormat::S51 : ChannelFormat::Mono;
        const int n = channelLayout(f).n;
        PluginCore core("TEST");
        CHECK(core.setChannelFormat(f), "formato %s non accettato", channelLayout(f).key);
        core.prepare(fs, 512);
        Events ev;
        size_t pos = 0;
        core.attachUi([&](const std::string& s) { ev.push(s); });
        std::string hello = ev.waitFor("hello", pos, 2000);
        JsonValue h, L;
        std::string err;
        CHECK(JsonValue::parse(hello, h, err) && h.string("busLayout") == channelLayout(f).key && h.string("busOrder") == channelLayout(f).order,
              "hello: busLayout %s", h.string("busLayout").c_str());
        Buffer s = song(fs, 5);
        std::vector<std::vector<float>> in(size_t(n), std::vector<float>(512)), out(size_t(n), std::vector<float>(512));
        std::vector<const float*> ip(static_cast<size_t>(n));
        std::vector<float*> op(static_cast<size_t>(n));
        core.handle("{\"cmd\":\"learn\",\"on\":true}");
        for (size_t p = 0; p + 512 <= s.frames(); p += 512) {
            for (int c = 0; c < n; ++c) {
                for (int i = 0; i < 512; ++i) in[size_t(c)][size_t(i)] = (c == 1 ? s.r : s.l)[p + size_t(i)] * (c == 3 ? 0.5f : 1.0f);
                ip[size_t(c)] = in[size_t(c)].data();
                op[size_t(c)] = out[size_t(c)].data();
            }
            core.processMulti(ip.data(), op.data(), n, 512);
        }
        core.handle("{\"cmd\":\"learn\",\"on\":false}");
        std::string loaded = ev.waitFor("loaded", pos, 20000);
        CHECK(JsonValue::parse(loaded, L, err), "%s: evento loaded mancante", channelLayout(f).key);
        const JsonValue* pc = L.get("peaksCh");
        CHECK(L.string("layout") == channelLayout(f).key && L.string("channelOrder") == channelLayout(f).order, "%s: layout %s", channelLayout(f).key, L.string("layout").c_str());
        CHECK(pc && int(pc->arr.size()) == n, "%s: peaksCh con %d canali", channelLayout(f).key, pc ? int(pc->arr.size()) : -1);
        if (pc && int(pc->arr.size()) == n) {
            int withData = 0;
            for (const auto& c : pc->arr) withData += c.type == JsonValue::Array && c.arr.size() == 1200;
            CHECK(withData == (k ? 2 : 1), "%s: %d canali con dati (attesi %d)", channelLayout(f).key, withData, k ? 2 : 1);
            if (k) CHECK(pc->arr[2].type == JsonValue::Null && pc->arr[5].type == JsonValue::Null, "5.1: canali non ascoltati non null");
        }
        CHECK(k ? L.boolean("frontPairOnly", false) : !L.get("spectrogramCh"), "%s: frontPairOnly / spectrogramCh", channelLayout(f).key);
        if (k) { const JsonValue* sc = L.get("spectrogramCh"); CHECK(sc && sc->arr.size() == 6 && sc->arr[0].type == JsonValue::Object && sc->arr[4].type == JsonValue::Null, "5.1: spectrogramCh 6 con null"); }
        core.handle("{\"cmd\":\"params\",\"params\":{\"width\":1.2}}");
        std::string pv = ev.waitFor("preview", pos, 20000);
        JsonValue PV;
        CHECK(JsonValue::parse(pv, PV, err) && PV.get("peaksCh") && int(PV.get("peaksCh")->arr.size()) == n, "%s: anteprima senza peaksCh per canale", channelLayout(f).key);
        core.detachUi();
    }
}

static void testCore() {
    std::printf("Nucleo del plugin\n");
    const double fs = 48000;
    PluginCore core("TEST");
    int uiParamCalls = 0;
    core.onParamFromUi = [&](size_t, double) { ++uiParamCalls; };
    core.prepare(fs, 512);
    Events ev;
    size_t pos = 0;
    core.attachUi([&](const std::string& s) { ev.push(s); });

    std::string hello = ev.waitFor("hello", pos, 2000);
    JsonValue h;
    std::string err;
    CHECK(JsonValue::parse(hello, h, err), "hello non valido: %s", err.c_str());
    CHECK(h.boolean("plugin", false), "hello senza plugin:true");
    CHECK(h.get("paramTable") && h.get("paramTable")->arr.size() == PluginCore::paramCount(), "tabella dei parametri");
    CHECK(h.string("device").find("TEST") == 0, "dispositivo: %s", h.string("device").c_str());

    // ascolto: solo i blocchi con segnale
    Buffer s = song(fs, 14), out;
    core.handle("{\"cmd\":\"learn\",\"on\":true}");
    Buffer silence;
    silence.sampleRate = fs;
    silence.l.assign(size_t(fs * 2), 0);
    silence.r.assign(size_t(fs * 2), 0);
    processBuffer(core, silence, out, 512);
    processBuffer(core, s, out, 512);
    processBuffer(core, silence, out, 512);
    core.handle("{\"cmd\":\"learn\",\"on\":false}");
    std::string loaded = ev.waitFor("loaded", pos);
    JsonValue L;
    CHECK(JsonValue::parse(loaded, L, err), "evento loaded mancante");
    CHECK(std::fabs(L.number("seconds", 0) - 14) < 0.1, "ascolto: %.2f s invece di 14 (il silenzio non conta)", L.number("seconds", 0));
    CHECK(L.string("path").find("Listened from the DAW") == 0, "nome della sorgente: %s", L.string("path").c_str());
    {  // 1.6: vista per canale, bus stereo: corsie L e R
        const JsonValue* pc = L.get("peaksCh");
        const JsonValue* sc = L.get("spectrogramCh");
        CHECK(L.string("layout") == "stereo" && L.string("channelOrder") == "L R", "stereo: layout %s, ordine %s", L.string("layout").c_str(), L.string("channelOrder").c_str());
        CHECK(pc && pc->arr.size() == 2 && pc->arr[0].arr.size() == 1200 && pc->arr[0].arr[0].arr.size() == 2, "stereo: peaksCh 2 x 1200 x [min,max]");
        CHECK(sc && sc->arr.size() == 2 && sc->arr[1].number("cols", 0) == 600 && sc->arr[1].number("bands", 0) == 128, "stereo: spectrogramCh 2 x 600 x 128");
    }
    const JsonValue* an = L.get("analysis");
    double before = an ? an->number("integratedLufs", 0) : 0;
    CHECK(before < -15 && before > -30, "loudness del brano di prova %.1f LUFS", before);

    std::string rec = ev.waitFor("recognized", pos, 30000);
    CHECK(core.modelAvailable() ? !rec.empty() : true, "riconoscimento mancante con il modello presente");

    // ascolto troppo breve: errore chiaro
    size_t p2 = ev.size();
    core.handle("{\"cmd\":\"learn\",\"on\":true}");
    core.handle("{\"cmd\":\"learn\",\"on\":false}");
    std::string e = ev.waitFor("error", p2, 2000);
    CHECK(e.find("too short") != std::string::npos, "nessun errore per l'ascolto vuoto");

    // assistente: genere rap (-9 LUFS)
    uiParamCalls = 0;
    core.handle("{\"cmd\":\"auto\",\"style\":\"rap\",\"ceiling\":-1}");
    std::string au = ev.waitFor("auto", pos, 240000);
    JsonValue A;
    CHECK(JsonValue::parse(au, A, err), "evento auto mancante");
    const JsonValue* after = A.get("after");
    double afterLufs = after ? after->number("integratedLufs", 0) : 0;
    CHECK(std::fabs(afterLufs - (-9)) < 0.7, "auto rap: %.2f LUFS invece di -9", afterLufs);
    CHECK(uiParamCalls > 3, "l'assistente non ha avvisato l'host dei parametri (%d)", uiParamCalls);
    const JsonValue* ap = A.get("params");
    size_t gi = paramIndex("gain");
    CHECK(ap && std::fabs(ap->number("gain", -99) - core.param(gi)) < 0.01, "parametri dell'assistente non applicati");
    CHECK(A.get("notes") && !A.get("notes")->arr.empty(), "note dell'assistente vuote");

    // la catena in tempo reale da' lo stesso risultato del rendering dell'assistente
    core.reset();
    processBuffer(core, s, out, 512);
    processBuffer(core, s, out, 333);  // seconda passata a regime, blocchi irregolari
    double live = lufs(out, size_t(fs * 3));
    CHECK(std::fabs(live - afterLufs) < 0.6, "in tempo reale %.2f LUFS, assistente %.2f", live, afterLufs);
    double tp = -200;
    for (size_t i = size_t(fs * 3); i < out.frames(); ++i) tp = std::max(tp, linToDb(std::max(std::fabs(out.l[i]), std::fabs(out.r[i]))));
    CHECK(tp <= -0.9, "picco campione %.2f dBFS oltre il tetto", tp);

    // misure e visualizzazioni mentre l'audio scorre
    size_t p3 = ev.size();
    for (int k = 0; k < 12; ++k) {
        Buffer part;
        part.sampleRate = fs;
        part.l.assign(s.l.begin(), s.l.begin() + 2400);
        part.r.assign(s.r.begin(), s.r.begin() + 2400);
        processBuffer(core, part, out, 480);
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    size_t p4 = p3;
    CHECK(!ev.waitFor("meters", p3, 1000).empty(), "nessun evento meters");
    CHECK(!ev.waitFor("scope", p4, 1000).empty(), "nessun evento scope");

    // cambio dall'host -> l'interfaccia lo riceve; cambio dall'interfaccia -> anteprima
    size_t p5 = ev.size(), p6 = p5;
    core.setParamFromHost(paramIndex("width"), 1.3);
    std::string pe = ev.waitFor("params", p5, 1000);
    JsonValue PE;
    CHECK(JsonValue::parse(pe, PE, err) && PE.get("params") && std::fabs(PE.get("params")->number("width", 0) - 1.3) < 1e-6, "evento params dall'host");
    core.handle("{\"cmd\":\"params\",\"params\":{\"width\":0.9}}");
    CHECK(std::fabs(core.param(paramIndex("width")) - 0.9) < 1e-9, "parametro dall'interfaccia");
    CHECK(!ev.waitFor("preview", p6, 20000).empty(), "nessuna anteprima dopo il cambio di parametro");

    // confronto A/B: originale ritardato della latenza, senza differenze
    core.handle("{\"cmd\":\"bypass\",\"on\":true}");
    processBuffer(core, s, out, 512);
    int lat = core.latencySamples();
    double maxDiff = 0;
    for (size_t i = size_t(fs); i < out.frames(); ++i) maxDiff = std::max(maxDiff, double(std::fabs(out.l[i] - s.l[i - size_t(lat)])));
    CHECK(maxDiff < 1e-6, "confronto: originale diverso di %.2g (latenza %d)", maxDiff, lat);
    core.handle("{\"cmd\":\"bypass\",\"on\":false}");
    core.setHostBypass(true);
    processBuffer(core, s, out, 512);
    maxDiff = 0;
    for (size_t i = size_t(fs); i < out.frames(); ++i) maxDiff = std::max(maxDiff, double(std::fabs(out.r[i] - s.r[i - size_t(lat)])));
    CHECK(maxDiff < 1e-6, "bypass dell'host: differenza %.2g", maxDiff);
    core.setHostBypass(false);

    // stato del progetto
    core.setUiSettings("{\"style\":\"rap\",\"theme\":\"light\"}");
    std::string st = core.saveState();
    PluginCore other("TEST");
    CHECK(other.loadState(st), "stato non leggibile");
    double maxPd = 0;
    for (size_t i = 0; i < PluginCore::paramCount(); ++i) maxPd = std::max(maxPd, std::fabs(other.param(i) - core.param(i)));
    CHECK(maxPd < 1e-6, "parametri diversi dopo il ripristino (%.2g)", maxPd);
    CHECK(other.uiSettings() == core.uiSettings(), "impostazioni dell'interfaccia perse");
    CHECK(!other.loadState("non json"), "stato non valido accettato");

    // tasso diverso e blocchi grandi
    core.prepare(96000, 256);
    Buffer s96 = song(96000, 3);
    processBuffer(core, s96, out, 2048);
    bool finite = true;
    for (float x : out.l) finite = finite && std::isfinite(x);
    CHECK(finite, "uscita non finita a 96 kHz con blocchi oltre il massimo");
    core.detachUi();
}

// ---------- Audio Unit dal bundle
typedef OSStatus (*FnInit)(void*);
typedef OSStatus (*FnGetInfo)(void*, AudioUnitPropertyID, AudioUnitScope, AudioUnitElement, UInt32*, Boolean*);
typedef OSStatus (*FnGetProp)(void*, AudioUnitPropertyID, AudioUnitScope, AudioUnitElement, void*, UInt32*);
typedef OSStatus (*FnSetProp)(void*, AudioUnitPropertyID, AudioUnitScope, AudioUnitElement, const void*, UInt32);
typedef OSStatus (*FnGetParam)(void*, AudioUnitParameterID, AudioUnitScope, AudioUnitElement, AudioUnitParameterValue*);
typedef OSStatus (*FnSetParam)(void*, AudioUnitParameterID, AudioUnitScope, AudioUnitElement, AudioUnitParameterValue, UInt32);
typedef OSStatus (*FnRender)(void*, AudioUnitRenderActionFlags*, const AudioTimeStamp*, UInt32, UInt32, AudioBufferList*);

struct Src {
    const Buffer* b;
    size_t pos = 0;
};
static OSStatus feed(void* ref, AudioUnitRenderActionFlags*, const AudioTimeStamp*, UInt32, UInt32 n, AudioBufferList* io) {
    Src* s = static_cast<Src*>(ref);
    float* l = (float*)io->mBuffers[0].mData;
    float* r = (float*)io->mBuffers[1].mData;
    for (UInt32 i = 0; i < n; ++i) {
        size_t k = (s->pos + i) % s->b->frames();
        l[i] = s->b->l[k];
        r[i] = s->b->r[k];
    }
    s->pos += n;
    return noErr;
}

// pagine per i controller (Push): ogni parametro vero sta in una pagina (tranne l'ordine della catena), le manopole
// muovono il parametro giusto, i valori tornano indietro, la pagina resta nel progetto
static void testRemote() {
    std::printf("Pagine per i controller\n");
    std::vector<int> seen(PluginCore::paramCount(), 0);
    for (size_t p = 0; p < PluginCore::remotePageCount(); ++p)
        for (size_t k = 0; k < PluginCore::kRemoteSlots; ++k) { int t = PluginCore::remoteTarget(p, k); if (t >= 0) seen[size_t(t)]++; }
    int missing = 0;
    for (size_t i = 0; i < seen.size(); ++i) {
        std::string id = PluginCore::paramInfo(i).id;
        if (!seen[i] && id != "chainOrder" && !(id.size() > 3 && id.compare(id.size() - 3, 3, "Pos") == 0)) { ++missing; std::printf("  fuori dalle pagine: %s\n", id.c_str()); }
    }
    CHECK(missing == 0, "%d parametri senza pagina", missing);
    std::printf("  %zu pagine\n", PluginCore::remotePageCount());
    PluginCore c("VST3");
    for (size_t p = 0; p < PluginCore::remotePageCount(); ++p) {
        c.setRemotePage(double(p));
        for (size_t k = 0; k < PluginCore::kRemoteSlots; ++k) {
            int t = c.remoteSlotTarget(k);
            if (t < 0) continue;
            const ParamInfo& pi = PluginCore::paramInfo(size_t(t));
            for (double n : {0.0, 0.37, 1.0}) {
                c.setRemoteSlotNorm(k, n);
                double want = PluginCore::fromNorm(size_t(t), n);
                CHECK(std::fabs(c.param(size_t(t)) - want) <= 1e-6 * (pi.max - pi.min) + 1e-9, "pagina %zu manopola %zu (%s): %.4f invece di %.4f", p, k, pi.id, c.param(size_t(t)), want);
                CHECK(std::fabs(PluginCore::toNorm(size_t(t), want) - c.remoteSlotNorm(k)) < 1e-9, "valore della manopola %s", pi.id);
            }
            c.setParamFromHost(size_t(t), pi.def);
            CHECK(!c.remoteSlotName(k).empty() && !c.remoteSlotText(k, 0.5).empty(), "nome / testo vuoti (%s)", pi.id);
        }
    }
    c.setRemotePage(3);
    std::string st = c.saveState();
    PluginCore d("VST3");
    CHECK(d.loadState(st) && d.remotePage() == 3, "la pagina non resta nel progetto (%d)", d.remotePage());
    c.setRemotePage(999);
    CHECK(c.remotePage() == int(PluginCore::remotePageCount()) - 1, "pagina fuori scala");
    // cambio di pagina -> la DAW viene avvisata (callback dall'orologio, con pageChanged)
    std::atomic<int> calls{0}, pages{0};
    c.setRemoteCallback([&](bool pg) { calls++; if (pg) pages++; });
    c.setRemotePage(1);
    std::this_thread::sleep_for(std::chrono::milliseconds(150));
    CHECK(pages.load() >= 1, "nessun avviso di cambio pagina");
    int before = calls.load();
    int t = c.remoteSlotTarget(1);
    if (t >= 0) c.setParamFromHost(size_t(t), PluginCore::paramInfo(size_t(t)).max);  // cambio da altre parti (automazione)
    std::this_thread::sleep_for(std::chrono::milliseconds(150));
    CHECK(calls.load() > before, "nessun avviso quando cambia il parametro dietro la manopola");
    c.setRemoteCallback(nullptr);
}

static void testAU(const std::string& bundle) {
    std::printf("Audio Unit (%s)\n", bundle.c_str());
    std::string bin = bundle + "/Contents/MacOS/FCP PRECISION";
    void* lib = dlopen(bin.c_str(), RTLD_NOW | RTLD_LOCAL);
    CHECK(lib != nullptr, "dlopen: %s", dlerror());
    if (!lib) return;
    typedef void* (*Factory)(const AudioComponentDescription*);
    Factory f = (Factory)dlsym(lib, "PrecisionAUFactory");
    CHECK(f != nullptr, "PrecisionAUFactory non esportata");
    if (!f) return;
    AudioComponentDescription desc = {'aufx', 'Prcs', 'Fcpl', 0, 0};
    auto* iface = (AudioComponentPlugInInterface*)f(&desc);
    CHECK(iface && iface->Open && iface->Lookup && iface->Close, "interfaccia AU incompleta");
    if (!iface) return;
    CHECK(iface->Open(iface, (AudioComponentInstance)(void*)0x1) == noErr, "Open");
    auto initFn = (FnInit)iface->Lookup(kAudioUnitInitializeSelect);
    auto getInfo = (FnGetInfo)iface->Lookup(kAudioUnitGetPropertyInfoSelect);
    auto getProp = (FnGetProp)iface->Lookup(kAudioUnitGetPropertySelect);
    auto setProp = (FnSetProp)iface->Lookup(kAudioUnitSetPropertySelect);
    auto getParam = (FnGetParam)iface->Lookup(kAudioUnitGetParameterSelect);
    auto setParam = (FnSetParam)iface->Lookup(kAudioUnitSetParameterSelect);
    auto render = (FnRender)iface->Lookup(kAudioUnitRenderSelect);
    CHECK(initFn && getInfo && getProp && setProp && getParam && setParam && render, "selettori mancanti");
    CHECK(iface->Lookup(kAudioUnitResetSelect) && iface->Lookup(kAudioUnitAddPropertyListenerSelect) && iface->Lookup(kAudioUnitAddRenderNotifySelect), "selettori secondari mancanti");

    // parametri
    UInt32 sz = 0;
    Boolean w = false;
    CHECK(getInfo(iface, kAudioUnitProperty_ParameterList, kAudioUnitScope_Global, 0, &sz, &w) == noErr, "ParameterList");
    UInt32 nParams = sz / sizeof(AudioUnitParameterID);
    const size_t nWant = PluginCore::paramCount() + 1 + PluginCore::kRemoteSlots;  // + pagine per i controller
    CHECK(nParams == nWant, "parametri AU %u invece di %zu", nParams, nWant);
    std::vector<AudioUnitParameterID> ids(nParams);
    UInt32 idsz = nParams * sizeof(AudioUnitParameterID);
    CHECK(getProp(iface, kAudioUnitProperty_ParameterList, kAudioUnitScope_Global, 0, ids.data(), &idsz) == noErr, "ParameterList (valori)");
    int bad = 0;
    for (UInt32 i = 0; i < nParams; ++i) {
        AudioUnitParameterInfo pi;
        UInt32 isz = sizeof pi;
        if (getProp(iface, kAudioUnitProperty_ParameterInfo, kAudioUnitScope_Global, ids[i], &pi, &isz) != noErr || !(pi.maxValue > pi.minValue) ||
            pi.defaultValue < pi.minValue || pi.defaultValue > pi.maxValue || !pi.cfNameString) ++bad;
        if (pi.cfNameString) CFRelease(pi.cfNameString);
    }
    CHECK(bad == 0, "%d ParameterInfo non validi", bad);
    CHECK(ids[PluginCore::paramCount()] == PluginCore::kRemotePageTag, "AU: selettore di pagina non in lista");

    // pagine per i controller dall'AU: pagina "EQ High-mid", la 3a manopola muove highMidGain, nome e testo giusti
    {
        size_t pHm = 0;
        for (size_t i = 0; i < PluginCore::remotePageCount(); ++i) if (std::string(PluginCore::remotePageName(i)) == "EQ High-mid") pHm = i;
        CHECK(setParam(iface, PluginCore::kRemotePageTag, kAudioUnitScope_Global, 0, AudioUnitParameterValue(pHm), 0) == noErr, "AU: pagina");
        AudioUnitParameterInfo pi;
        UInt32 isz = sizeof pi;
        getProp(iface, kAudioUnitProperty_ParameterInfo, kAudioUnitScope_Global, PluginCore::kRemoteSlotTag0 + 2, &pi, &isz);
        char nm[128] = {};
        if (pi.cfNameString) { CFStringGetCString(pi.cfNameString, nm, sizeof nm, kCFStringEncodingUTF8); CFRelease(pi.cfNameString); }
        CHECK(std::string(nm) == "High-mid gain", "AU: nome della manopola 3 = '%s'", nm);
        setParam(iface, PluginCore::kRemoteSlotTag0 + 2, kAudioUnitScope_Global, 0, 0.75f, 0);  // -12..12 dB -> +6 dB
        size_t ihm = 0;
        for (size_t i = 0; i < PluginCore::paramCount(); ++i) if (std::string(PluginCore::paramInfo(i).id) == "highMidGain") ihm = i;
        AudioUnitParameterValue v = 0;
        getParam(iface, AudioUnitParameterID(ihm), kAudioUnitScope_Global, 0, &v);
        CHECK(std::fabs(v - 6.0f) < 1e-3, "AU: la manopola non muove highMidGain (%.3f)", double(v));
        AudioUnitParameterStringFromValue sv = {PluginCore::kRemoteSlotTag0 + 2, nullptr, nullptr};
        UInt32 ssz = sizeof sv;
        CHECK(getProp(iface, kAudioUnitProperty_ParameterStringFromValue, kAudioUnitScope_Global, 0, &sv, &ssz) == noErr && sv.outString, "AU: testo del valore");
        if (sv.outString) { CFStringGetCString(sv.outString, nm, sizeof nm, kCFStringEncodingUTF8); CFRelease(sv.outString); }
        CHECK(std::string(nm) == "6.0 dB", "AU: testo '%s'", nm);
        CFArrayRef names = nullptr;
        UInt32 asz = sizeof names;
        CHECK(getProp(iface, kAudioUnitProperty_ParameterValueStrings, kAudioUnitScope_Global, PluginCore::kRemotePageTag, &names, &asz) == noErr && names &&
                  size_t(CFArrayGetCount(names)) == PluginCore::remotePageCount(), "AU: nomi delle pagine");
        if (names) CFRelease(names);
        setParam(iface, AudioUnitParameterID(ihm), kAudioUnitScope_Global, 0, 0, 0);
    }

    // formato, frequenza, blocchi
    Float64 fs = 44100;
    CHECK(setProp(iface, kAudioUnitProperty_SampleRate, kAudioUnitScope_Output, 0, &fs, sizeof fs) == noErr, "SampleRate");
    AudioStreamBasicDescription mono = {};
    UInt32 fsz = sizeof mono;
    getProp(iface, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &mono, &fsz);
    CHECK(mono.mSampleRate == 44100 && mono.mChannelsPerFrame == 2, "StreamFormat %.0f Hz %u canali", mono.mSampleRate, mono.mChannelsPerFrame);
    // 1.6: 3 canali non esistono come formato; mono si' (vedi testAUMulti)
    mono.mChannelsPerFrame = 3;
    CHECK(setProp(iface, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &mono, sizeof mono) == kAudioUnitErr_FormatNotSupported, "formato a 3 canali accettato");
    mono.mChannelsPerFrame = 2;
    UInt32 maxF = 1024;
    CHECK(setProp(iface, kAudioUnitProperty_MaximumFramesPerSlice, kAudioUnitScope_Global, 0, &maxF, sizeof maxF) == noErr, "MaximumFramesPerSlice");
    Buffer s = song(44100, 6);
    Src src{&s};
    AURenderCallbackStruct cb = {feed, &src};
    CHECK(setProp(iface, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &cb, sizeof cb) == noErr, "SetRenderCallback");
    CHECK(initFn(iface) == noErr, "Initialize");
    Float64 lat = 0;
    UInt32 lsz = sizeof lat;
    getProp(iface, kAudioUnitProperty_Latency, kAudioUnitScope_Global, 0, &lat, &lsz);
    CHECK(lat > 0 && lat < 0.05, "latenza %.4f s", lat);
    AudioUnitCocoaViewInfo vi;
    UInt32 vsz = sizeof vi;
    // CocoaUI richiede il bundle registrato nel sistema: qui basta che la proprieta' esista
    Boolean vw;
    CHECK(getInfo(iface, kAudioUnitProperty_CocoaUI, kAudioUnitScope_Global, 0, &vsz, &vw) == noErr, "CocoaUI");
    (void)vi;

    // render
    std::vector<float> ol(1024), orr(1024);
    struct { AudioBufferList l; ::AudioBuffer extra; } out;
    Buffer rec;
    rec.sampleRate = 44100;
    AudioTimeStamp ts = {};
    ts.mFlags = kAudioTimeStampSampleTimeValid;
    OSStatus rs = noErr;
    for (int k = 0; k < 400 && rs == noErr; ++k) {
        out.l.mNumberBuffers = 2;
        out.l.mBuffers[0] = {1, 512 * 4, ol.data()};
        out.l.mBuffers[1] = {1, 512 * 4, nullptr};  // l'AU deve fornire il suo buffer
        AudioUnitRenderActionFlags fl = 0;
        rs = render(iface, &fl, &ts, 0, 512, &out.l);
        ts.mSampleTime += 512;
        const float* r = (const float*)out.l.mBuffers[1].mData;
        for (int i = 0; i < 512; ++i) { rec.l.push_back(ol[size_t(i)]); rec.r.push_back(r ? r[i] : 0); }
    }
    CHECK(rs == noErr, "Render: errore %d", int(rs));
    double l1 = lufs(rec, 44100);
    CHECK(std::fabs(l1 - lufs(s, 0)) < 1.5 && std::isfinite(l1), "AU con parametri predefiniti: %.2f LUFS (ingresso %.2f)", l1, lufs(s, 0));
    out.l.mBuffers[0] = {1, 2048 * 4, ol.data()};
    out.l.mBuffers[1] = {1, 2048 * 4, orr.data()};
    AudioUnitRenderActionFlags fl = 0;
    CHECK(render(iface, &fl, &ts, 0, 2048, &out.l) == kAudioUnitErr_TooManyFramesToProcess, "blocco oltre il massimo accettato");

    // +6 dB di guadagno -> circa +6 LU (il limitatore lascia passare: brano a -20 LUFS)
    size_t gi = paramIndex("gain");
    CHECK(setParam(iface, AudioUnitParameterID(gi), kAudioUnitScope_Global, 0, 6, 0) == noErr, "SetParameter");
    AudioUnitParameterValue gv = 0;
    getParam(iface, AudioUnitParameterID(gi), kAudioUnitScope_Global, 0, &gv);
    CHECK(std::fabs(gv - 6) < 1e-5, "GetParameter %.3f", gv);
    Buffer rec2;
    rec2.sampleRate = 44100;
    for (int k = 0; k < 400; ++k) {
        out.l.mBuffers[0] = {1, 512 * 4, ol.data()};
        out.l.mBuffers[1] = {1, 512 * 4, orr.data()};
        fl = 0;
        render(iface, &fl, &ts, 0, 512, &out.l);
        for (int i = 0; i < 512; ++i) { rec2.l.push_back(ol[size_t(i)]); rec2.r.push_back(orr[size_t(i)]); }
    }
    double l2 = lufs(rec2, 44100);
    CHECK(std::fabs((l2 - l1) - 6) < 0.8, "guadagno +6 dB: %+.2f LU", l2 - l1);

    // ClassInfo: salva, cambia, ripristina
    CFPropertyListRef ci = nullptr;
    UInt32 csz = sizeof ci;
    CHECK(getProp(iface, kAudioUnitProperty_ClassInfo, kAudioUnitScope_Global, 0, &ci, &csz) == noErr && ci, "ClassInfo");
    setParam(iface, AudioUnitParameterID(gi), kAudioUnitScope_Global, 0, -3, 0);
    CHECK(ci && setProp(iface, kAudioUnitProperty_ClassInfo, kAudioUnitScope_Global, 0, &ci, sizeof ci) == noErr, "ripristino ClassInfo");
    getParam(iface, AudioUnitParameterID(gi), kAudioUnitScope_Global, 0, &gv);
    CHECK(std::fabs(gv - 6) < 1e-4, "dopo il ripristino gain = %.3f invece di 6", gv);
    if (ci) CFRelease(ci);

    // bypass dell'host: l'uscita e' l'ingresso ritardato della latenza
    UInt32 by = 1;
    CHECK(setProp(iface, kAudioUnitProperty_BypassEffect, kAudioUnitScope_Global, 0, &by, sizeof by) == noErr, "BypassEffect");
    double maxDiff = 0;
    int latS = int(std::lround(lat * 44100));
    for (int k = 0; k < 200; ++k) {
        size_t start = src.pos;
        out.l.mBuffers[0] = {1, 512 * 4, ol.data()};
        out.l.mBuffers[1] = {1, 512 * 4, orr.data()};
        fl = 0;
        render(iface, &fl, &ts, 0, 512, &out.l);
        if (k < 40) continue;  // dissolvenza
        for (int i = 0; i < 512; ++i) {
            size_t idx = (start + size_t(i) + s.frames() - size_t(latS)) % s.frames();
            maxDiff = std::max(maxDiff, double(std::fabs(ol[size_t(i)] - s.l[idx])));
        }
    }
    CHECK(maxDiff < 1e-6, "bypass AU: differenza %.2g", maxDiff);
    CHECK(iface->Close(iface) == noErr, "Close");
}

// 1.6: AU multicanale. 5.1 con il layout dell'host MPEG_5_1_C (L C R Ls Rs LFE, ordine diverso dal nostro): un
// impulso per canale dell'host a tempi diversi deve uscire sullo stesso canale dell'host, al suo tempo + latenza.
static void testAUMulti(const std::string& bundle) {
    std::printf("Audio Unit multicanale\n");
    void* lib = dlopen((bundle + "/Contents/MacOS/FCP PRECISION").c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!lib) { CHECK(false, "dlopen"); return; }
    typedef void* (*Factory)(const AudioComponentDescription*);
    Factory f = (Factory)dlsym(lib, "PrecisionAUFactory");
    AudioComponentDescription desc = {'aufx', 'Prcs', 'Fcpl', 0, 0};
    auto* iface = (AudioComponentPlugInInterface*)f(&desc);
    iface->Open(iface, (AudioComponentInstance)(void*)0x1);
    auto initFn = (FnInit)iface->Lookup(kAudioUnitInitializeSelect);
    auto getInfo = (FnGetInfo)iface->Lookup(kAudioUnitGetPropertyInfoSelect);
    auto getProp = (FnGetProp)iface->Lookup(kAudioUnitGetPropertySelect);
    auto setProp = (FnSetProp)iface->Lookup(kAudioUnitSetPropertySelect);
    auto render = (FnRender)iface->Lookup(kAudioUnitRenderSelect);
    UInt32 sz = 0;
    Boolean w = false;
    CHECK(getInfo(iface, kAudioUnitProperty_SupportedNumChannels, kAudioUnitScope_Global, 0, &sz, &w) == noErr && sz == 6 * sizeof(AUChannelInfo),
          "SupportedNumChannels: 6 configurazioni");
    std::vector<AUChannelInfo> ci(6);
    getProp(iface, kAudioUnitProperty_SupportedNumChannels, kAudioUnitScope_Global, 0, ci.data(), &sz);
    CHECK(ci[0].inChannels == 1 && ci[1].inChannels == 2 && ci[3].inChannels == 6 && ci[5].outChannels == 12, "{1,1} {2,2} {4,4} {6,6} {8,8} {12,12}");
    CHECK(getInfo(iface, kAudioUnitProperty_SupportedChannelLayoutTags, kAudioUnitScope_Output, 0, &sz, &w) == noErr && sz >= 6 * sizeof(AudioChannelLayoutTag),
          "SupportedChannelLayoutTags");
    const double fs = 48000;
    AudioStreamBasicDescription fmt = {};
    UInt32 fsz = sizeof fmt;
    getProp(iface, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &fmt, &fsz);
    fmt.mSampleRate = fs;
    fmt.mChannelsPerFrame = 6;
    CHECK(setProp(iface, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &fmt, sizeof fmt) == noErr &&
              setProp(iface, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Output, 0, &fmt, sizeof fmt) == noErr, "StreamFormat a 6 canali");
    AudioChannelLayout lay = {};
    lay.mChannelLayoutTag = kAudioChannelLayoutTag_MPEG_5_1_C;  // L C R Ls Rs LFE
    CHECK(setProp(iface, kAudioUnitProperty_AudioChannelLayout, kAudioUnitScope_Input, 0, &lay, sizeof lay) == noErr, "layout MPEG_5_1_C accettato");
    AudioChannelLayout got = {};
    UInt32 lsz = sizeof got;
    getProp(iface, kAudioUnitProperty_AudioChannelLayout, kAudioUnitScope_Input, 0, &got, &lsz);
    CHECK(got.mChannelLayoutTag == kAudioChannelLayoutTag_MPEG_5_1_C, "layout riletto");
    lay.mChannelLayoutTag = kAudioChannelLayoutTag_Hexagonal;  // 6 canali senza LFE: non e' un 5.1
    CHECK(setProp(iface, kAudioUnitProperty_AudioChannelLayout, kAudioUnitScope_Input, 0, &lay, sizeof lay) == kAudioUnitErr_FormatNotSupported, "esagonale rifiutato");
    UInt32 maxF = 512;
    setProp(iface, kAudioUnitProperty_MaximumFramesPerSlice, kAudioUnitScope_Global, 0, &maxF, sizeof maxF);
    // sorgente: 6 canali dell'host, impulso del canale k a 3000 + 4000 k
    struct MSrc { size_t pos = 0; } msrc;
    AURenderCallbackStruct cb = {[](void* ref, AudioUnitRenderActionFlags*, const AudioTimeStamp*, UInt32, UInt32 n, AudioBufferList* io) -> OSStatus {
                                     auto* m = (MSrc*)ref;
                                     for (UInt32 c = 0; c < io->mNumberBuffers; ++c) {
                                         float* d = (float*)io->mBuffers[c].mData;
                                         for (UInt32 i = 0; i < n; ++i) d[i] = (m->pos + i == 3000 + 4000 * c) ? 0.25f : 0.0f;
                                     }
                                     m->pos += n;
                                     return noErr;
                                 },
                                 &msrc};
    setProp(iface, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &cb, sizeof cb);
    CHECK(initFn(iface) == noErr, "Initialize a 6 canali");
    Float64 lat = 0;
    UInt32 latsz = sizeof lat;
    getProp(iface, kAudioUnitProperty_Latency, kAudioUnitScope_Global, 0, &lat, &latsz);
    const int latS = int(std::lround(lat * fs));
    std::vector<std::vector<float>> rec(6), ob(6, std::vector<float>(512));
    struct { AudioBufferList l; ::AudioBuffer extra[5]; } out;
    AudioTimeStamp ts = {};
    ts.mFlags = kAudioTimeStampSampleTimeValid;
    OSStatus rs = noErr;
    for (int k = 0; k < 64 && rs == noErr; ++k) {
        out.l.mNumberBuffers = 6;
        for (int c = 0; c < 6; ++c) out.l.mBuffers[c] = {1, 512 * 4, ob[size_t(c)].data()};
        AudioUnitRenderActionFlags fl = 0;
        rs = render(iface, &fl, &ts, 0, 512, &out.l);
        ts.mSampleTime += 512;
        for (int c = 0; c < 6; ++c) rec[size_t(c)].insert(rec[size_t(c)].end(), ob[size_t(c)].begin(), ob[size_t(c)].end());
    }
    CHECK(rs == noErr, "Render a 6 canali: errore %d", int(rs));
    bool ok = true;
    for (int c = 0; c < 6; ++c) {
        size_t at = 0;
        float pk = 0;
        for (size_t i = 0; i < rec[size_t(c)].size(); ++i) if (std::fabs(rec[size_t(c)][i]) > pk) { pk = std::fabs(rec[size_t(c)][i]); at = i; }
        size_t want = size_t(3000 + 4000 * c + latS);
        if (pk < 0.05f || at + 40 < want || at > want + 40) { std::printf("    canale host %d: picco %.3f a %zu (atteso %zu)\n", c, pk, at, want); ok = false; }
    }
    CHECK(ok, "5.1 dall'host in ordine MPEG_5_1_C: ogni impulso esce sul suo canale dell'host al suo tempo (latenza %d)", latS);
    iface->Close(iface);
}

// 1.6 render: ogni layout dell'host (tag, bitmap) in ogni formato: accettato o rifiutato, ordine dei canali dell'host ->
// VIXER e ritorno, e render della DAW identico al render del motore (renderMulti) sugli stessi parametri
struct AULayoutCase {
    const char* name;
    AudioChannelLayoutTag tag;
    UInt32 bitmap;            // con tag = UseChannelBitmap
    int n;
    ChannelFormat f;
    int map[12];              // posizione VIXER -> canale dell'host
    bool accept;
};

static void testAURender(const std::string& bundle) {
    std::printf("Audio Unit: render per formato e layout dell'host\n");
    void* lib = dlopen((bundle + "/Contents/MacOS/FCP PRECISION").c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!lib) { CHECK(false, "dlopen"); return; }
    typedef void* (*Factory)(const AudioComponentDescription*);
    Factory fac = (Factory)dlsym(lib, "PrecisionAUFactory");
    const AudioChannelLayoutTag BM = kAudioChannelLayoutTag_UseChannelBitmap;
    const AULayoutCase cases[] = {
        {"Mono", kAudioChannelLayoutTag_Mono, 0, 1, ChannelFormat::Mono, {0}, true},
        {"Stereo", kAudioChannelLayoutTag_Stereo, 0, 2, ChannelFormat::Stereo, {0, 1}, true},
        {"Quadraphonic (L R Ls Rs)", kAudioChannelLayoutTag_Quadraphonic, 0, 4, ChannelFormat::Quad, {0, 1, 3, 2}, true},
        {"bitmap 0x33 (quad WAV)", BM, 0x33, 4, ChannelFormat::Quad, {0, 1, 3, 2}, true},
        {"MPEG_5_1_A (L R C LFE Ls Rs)", kAudioChannelLayoutTag_MPEG_5_1_A, 0, 6, ChannelFormat::S51, {0, 1, 2, 3, 4, 5}, true},
        {"MPEG_5_1_C (L C R Ls Rs LFE)", kAudioChannelLayoutTag_MPEG_5_1_C, 0, 6, ChannelFormat::S51, {0, 2, 1, 5, 3, 4}, true},
        {"MPEG_5_1_D (C L R Ls Rs LFE)", kAudioChannelLayoutTag_MPEG_5_1_D, 0, 6, ChannelFormat::S51, {1, 2, 0, 5, 3, 4}, true},
        {"WAVE_5_1_B (L R C LFE Rls Rrs)", kAudioChannelLayoutTag_WAVE_5_1_B, 0, 6, ChannelFormat::S51, {0, 1, 2, 3, 4, 5}, true},
        {"bitmap 0x3F (5.1 WAV)", BM, 0x3F, 6, ChannelFormat::S51, {0, 1, 2, 3, 4, 5}, true},
        {"bitmap 0x60F (5.1 side WAV)", BM, 0x60F, 6, ChannelFormat::S51, {0, 1, 2, 3, 4, 5}, true},
        {"MPEG_7_1_C (L R C LFE Ls Rs Rls Rrs)", kAudioChannelLayoutTag_MPEG_7_1_C, 0, 8, ChannelFormat::S71, {0, 1, 2, 3, 4, 5, 6, 7}, true},
        {"WAVE_7_1 (L R C LFE Rls Rrs Ls Rs)", kAudioChannelLayoutTag_WAVE_7_1, 0, 8, ChannelFormat::S71, {0, 1, 2, 3, 6, 7, 4, 5}, true},
        {"Logic_7_1_B (L R Ls Rs Rls Rrs C LFE)", kAudioChannelLayoutTag_Logic_7_1_B, 0, 8, ChannelFormat::S71, {0, 1, 6, 7, 2, 3, 4, 5}, true},
        {"bitmap 0x63F (7.1 WAV)", BM, 0x63F, 8, ChannelFormat::S71, {0, 1, 2, 3, 6, 7, 4, 5}, true},
        {"Atmos_7_1_4", kAudioChannelLayoutTag_Atmos_7_1_4, 0, 12, ChannelFormat::S714, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}, true},
        {"Logic_Atmos_7_1_4_B (L R Rls Rrs Ls Rs C LFE ...)", kAudioChannelLayoutTag_Logic_Atmos_7_1_4_B, 0, 12, ChannelFormat::S714,
         {0, 1, 6, 7, 4, 5, 2, 3, 8, 9, 10, 11}, true},
        {"bitmap 0x2D63F (7.1.4 WAV)", BM, 0x2D63F, 12, ChannelFormat::S714, {0, 1, 2, 3, 6, 7, 4, 5, 8, 9, 10, 11}, true},
        // rifiuti: stessi numeri di canali, altoparlanti che non sono un formato di PRECISION
        {"AudioUnit_6_0 (6.0 senza LFE)", kAudioChannelLayoutTag_AudioUnit_6_0, 0, 6, ChannelFormat::Unknown, {}, false},
        {"MPEG_7_1_A (Lc Rc)", kAudioChannelLayoutTag_MPEG_7_1_A, 0, 8, ChannelFormat::Unknown, {}, false},
        {"Octagonal", kAudioChannelLayoutTag_Octagonal, 0, 8, ChannelFormat::Unknown, {}, false},
        {"Ambisonic B-format (W X Y Z)", kAudioChannelLayoutTag_Ambisonic_B_Format, 0, 4, ChannelFormat::Unknown, {}, false},
        {"HOA ACN SN3D 1° ordine", kAudioChannelLayoutTag_HOA_ACN_SN3D | 4, 0, 4, ChannelFormat::Unknown, {}, false},
        {"HOA ACN SN3D 2° ordine (9 canali)", kAudioChannelLayoutTag_HOA_ACN_SN3D | 9, 0, 9, ChannelFormat::Unknown, {}, false},
    };
    const double fs = 48000;
    const UInt32 maxF = 512;
    for (const AULayoutCase& c : cases) {
        AudioComponentDescription desc = {'aufx', 'Prcs', 'Fcpl', 0, 0};
        auto* iface = (AudioComponentPlugInInterface*)fac(&desc);
        iface->Open(iface, (AudioComponentInstance)(void*)0x1);
        auto initFn = (FnInit)iface->Lookup(kAudioUnitInitializeSelect);
        auto getProp = (FnGetProp)iface->Lookup(kAudioUnitGetPropertySelect);
        auto setProp = (FnSetProp)iface->Lookup(kAudioUnitSetPropertySelect);
        auto render = (FnRender)iface->Lookup(kAudioUnitRenderSelect);
        AudioStreamBasicDescription fmt = {};
        UInt32 fsz = sizeof fmt;
        getProp(iface, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &fmt, &fsz);
        fmt.mSampleRate = fs;
        fmt.mChannelsPerFrame = UInt32(c.n);
        OSStatus sf = setProp(iface, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &fmt, sizeof fmt);
        sf |= setProp(iface, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Output, 0, &fmt, sizeof fmt);
        AudioChannelLayout lay = {};
        lay.mChannelLayoutTag = c.tag;
        lay.mChannelBitmap = c.bitmap;
        OSStatus li = sf ? sf : setProp(iface, kAudioUnitProperty_AudioChannelLayout, kAudioUnitScope_Input, 0, &lay, sizeof lay);
        OSStatus lo = sf ? sf : setProp(iface, kAudioUnitProperty_AudioChannelLayout, kAudioUnitScope_Output, 0, &lay, sizeof lay);
        if (!c.accept) {
            CHECK(sf != noErr || (li == kAudioUnitErr_FormatNotSupported && lo == kAudioUnitErr_FormatNotSupported),
                  "%s: rifiutato (formato %d, layout %d/%d)", c.name, int(sf), int(li), int(lo));
            iface->Close(iface);
            continue;
        }
        CHECK(sf == noErr && li == noErr && lo == noErr, "%s: accettato (formato %d, layout %d/%d)", c.name, int(sf), int(li), int(lo));
        setProp(iface, kAudioUnitProperty_MaximumFramesPerSlice, kAudioUnitScope_Global, 0, &maxF, sizeof maxF);
        // ingresso nell'ordine dell'host: host[map[p]] = canale VIXER p (rumore + un tono diverso per canale)
        const size_t n = size_t(fs * 1.5);
        MultiBuffer vin;
        vin.sampleRate = fs;
        vin.format = c.f;
        vin.ch.assign(size_t(c.n), std::vector<float>(n));
        unsigned long long rs = 99;
        for (int k = 0; k < c.n; ++k)
            for (size_t i = 0; i < n; ++i) {
                rs = rs * 6364136223846793005ull + 1442695040888963407ull;
                double w = double(rs >> 11) / double(1ull << 53) * 2 - 1;
                vin.ch[size_t(k)][i] = float(0.15 * w + 0.45 * std::sin(2 * kPi * (120.0 + 90.0 * k) * double(i) / fs));
            }
        struct Src { std::vector<std::vector<float>> host; size_t pos = 0; } src;
        src.host.assign(size_t(c.n), std::vector<float>(n, 0.0f));
        for (int k = 0; k < c.n; ++k) src.host[size_t(c.map[k])] = vin.ch[size_t(k)];
        AURenderCallbackStruct cb = {[](void* ref, AudioUnitRenderActionFlags*, const AudioTimeStamp*, UInt32, UInt32 len, AudioBufferList* io) -> OSStatus {
                                         auto* s = (Src*)ref;
                                         for (UInt32 ch = 0; ch < io->mNumberBuffers; ++ch) {
                                             float* d = (float*)io->mBuffers[ch].mData;
                                             for (UInt32 i = 0; i < len; ++i) d[i] = s->pos + i < s->host[ch].size() ? s->host[ch][s->pos + i] : 0.0f;
                                         }
                                         s->pos += len;
                                         return noErr;
                                     },
                                     &src};
        setProp(iface, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &cb, sizeof cb);
        CHECK(initFn(iface) == noErr, "%s: Initialize", c.name);
        Float64 lat = 0;
        UInt32 latsz = sizeof lat;
        getProp(iface, kAudioUnitProperty_Latency, kAudioUnitScope_Global, 0, &lat, &latsz);
        const size_t latS = size_t(std::lround(lat * fs));
        std::vector<std::vector<float>> rec(size_t(c.n)), ob(size_t(c.n), std::vector<float>(maxF));
        std::vector<unsigned char> abl(offsetof(AudioBufferList, mBuffers) + sizeof(::AudioBuffer) * size_t(c.n));
        auto* io = reinterpret_cast<AudioBufferList*>(abl.data());
        AudioTimeStamp ts = {};
        ts.mFlags = kAudioTimeStampSampleTimeValid;
        const UInt32 sizes[] = {512, 37, 256, 1, 480, 129, 64};
        OSStatus rr = noErr;
        for (int b = 0; rec[0].size() < n + latS && rr == noErr; ++b) {
            UInt32 len = sizes[b % 7];
            io->mNumberBuffers = UInt32(c.n);
            for (int ch = 0; ch < c.n; ++ch) io->mBuffers[ch] = {1, len * 4, ob[size_t(ch)].data()};
            AudioUnitRenderActionFlags fl = 0;
            rr = render(iface, &fl, &ts, 0, len, io);
            ts.mSampleTime += len;
            for (int ch = 0; ch < c.n; ++ch) rec[size_t(ch)].insert(rec[size_t(ch)].end(), ob[size_t(ch)].begin(), ob[size_t(ch)].begin() + len);
        }
        CHECK(rr == noErr, "%s: Render %d", c.name, int(rr));
        MultiBuffer ref;
        std::string err;
        renderMulti(vin, Params(), ref, err);
        double maxDiff = 0;
        for (int k = 0; k < c.n; ++k) {
            const std::vector<float>& o = rec[size_t(c.map[k])];
            for (size_t i = 0; i < n && i + latS < o.size(); ++i) maxDiff = std::max(maxDiff, double(std::fabs(o[i + latS] - ref.ch[size_t(k)][i])));
        }
        std::printf("  %-48s %2d canali, latenza %zu, differenza max dal motore %.3g\n", c.name, c.n, latS, maxDiff);
        CHECK(maxDiff < 1e-6, "%s: render della DAW = render del motore, ogni canale dell'host al suo posto (%.2e)", c.name, maxDiff);
        iface->Close(iface);
    }
}

// 1.6 render: il nucleo del plugin (comune ad AU e VST3) rende come il motore in ogni formato, anche con parametri non
// predefiniti, blocchi irregolari e formato cambiato dopo prepare
static void testCoreRender() {
    std::printf("Nucleo: render per formato = render del motore\n");
    const double fs = 44100;
    for (ChannelFormat f : {ChannelFormat::Mono, ChannelFormat::Stereo, ChannelFormat::Quad, ChannelFormat::S51, ChannelFormat::S71, ChannelFormat::S714}) {
        const ChannelLayout& lay = channelLayout(f);
        PluginCore c("VST3");
        c.prepare(fs, 256);  // prima stereo, poi il formato (come un host che cambia i bus dopo setupProcessing)
        CHECK(c.setChannelFormat(f), "%s: setChannelFormat", lay.key);
        for (auto kv : {std::make_pair("ceiling", -2.0), std::make_pair("satOn", 1.0), std::make_pair("mcLfe", 1.0), std::make_pair("mcTrim5", -3.0),
                        std::make_pair("width", 1.3)}) {
            size_t i = paramIndex(kv.first);
            if (i != size_t(-1)) c.setParamFromHost(i, kv.second);
        }
        Params p;
        for (size_t i = 0; i < PluginCore::paramCount(); ++i) setParam(p, PluginCore::paramInfo(i).id, c.param(i));
        const size_t n = size_t(fs * 1.2);
        MultiBuffer in;
        in.sampleRate = fs;
        in.format = f;
        Buffer sng = song(fs, 1.2);
        for (int k = 0; k < lay.n; ++k) {
            std::vector<float> x = (k & 1) ? sng.r : sng.l;
            for (size_t i = 0; i < n; ++i) x[i] = float(x[i] * (1.0 + 0.3 * k) + 0.05 * std::sin(2 * kPi * (300.0 + 70.0 * k) * double(i) / fs));
            in.ch.push_back(x);
        }
        MultiBuffer ref;
        std::string err;
        renderMulti(in, p, ref, err);
        const int lat = c.latencySamples();
        std::vector<std::vector<float>> xin(size_t(lay.n), std::vector<float>(n + size_t(lat), 0.0f)), xout = xin;
        for (int k = 0; k < lay.n; ++k) std::copy(in.ch[size_t(k)].begin(), in.ch[size_t(k)].end(), xin[size_t(k)].begin());
        const int sizes[] = {256, 3, 100, 255, 1, 64};
        const float* ip[12];
        float* op[12];
        for (size_t pos = 0, b = 0; pos < n + size_t(lat); ++b) {
            int len = int(std::min(size_t(sizes[b % 6]), n + size_t(lat) - pos));
            for (int k = 0; k < lay.n; ++k) { ip[k] = xin[size_t(k)].data() + pos; op[k] = xout[size_t(k)].data() + pos; }
            c.processMulti(ip, op, lay.n, len);
            pos += size_t(len);
        }
        double maxDiff = 0;
        for (int k = 0; k < lay.n; ++k)
            for (size_t i = 0; i < n; ++i) maxDiff = std::max(maxDiff, double(std::fabs(xout[size_t(k)][i + size_t(lat)] - ref.ch[size_t(k)][i])));
        std::printf("  %-6s latenza %d, differenza max dal motore %.3g\n", lay.key, lat, maxDiff);
        CHECK(maxDiff < 1e-6, "%s: nucleo = renderMulti con gli stessi parametri (%.2e)", lay.key, maxDiff);
    }
    // i valori predefiniti del plugin sono quelli del motore (le prove AU/VST3 confrontano con Params())
    PluginCore d("VST3");
    Params def;
    bool same = true;
    for (size_t i = 0; i < PluginCore::paramCount(); ++i) {
        Params q = def;
        setParam(q, PluginCore::paramInfo(i).id, d.param(i));
        if (paramsToJson(q) != paramsToJson(def)) { same = false; std::printf("    %s diverso\n", PluginCore::paramInfo(i).id); }
    }
    CHECK(same, "parametri predefiniti del plugin = Params() del motore");
    // formati non masterizzabili: rifiutati, il nucleo resta com'era
    PluginCore e("AU");
    CHECK(!e.setChannelFormat(ChannelFormat::Hexa) && !e.setChannelFormat(ChannelFormat::Foa) && !e.setChannelFormat(ChannelFormat::Unknown) &&
              e.channelFormat() == ChannelFormat::Stereo, "hexa, FOA e formati sconosciuti rifiutati dal nucleo");
}

// 1.6: istanze 2 e 3 dei moduli facoltativi (docs/beta/ISTANZE.md): parametri nel limite, stato salvato e riaperto,
// latenza che cambia quando un'istanza sovracampionata entra nella catena (la DAW viene avvisata), multicanale
static void testInstances() {
    std::printf("Istanze 2 e 3 dei moduli\n");
    CHECK(PluginCore::paramCount() <= size_t(PluginCore::kMaxParams), "%zu parametri oltre kMaxParams %d", PluginCore::paramCount(), PluginCore::kMaxParams);
    auto idx = [](const char* id) { for (size_t i = 0; i < PluginCore::paramCount(); ++i) if (std::string(PluginCore::paramInfo(i).id) == id) return int(i); return -1; };
    const int sat2 = idx("sat2On"), deess3 = idx("deess3On"), deess3Sens = idx("deess3Sens"), peq2Pos = idx("peq2Pos");
    CHECK(sat2 > 231 && deess3 > 231 && deess3Sens > 231 && peq2Pos > 231, "istanze in coda alla tabella");
    PluginCore c("VST3");
    std::atomic<int> latCalls{0};
    c.setLatencyCallback([&] { ++latCalls; });
    c.prepare(48000, 512);
    Buffer in;
    in.sampleRate = 48000;
    in.l.assign(4800, 0.1f);
    in.r.assign(4800, -0.1f);
    Buffer out;
    processBuffer(c, in, out, 512);
    const int lat0 = c.latencySamples();
    c.setParamFromHost(size_t(sat2), 1);
    processBuffer(c, in, out, 512);
    const int lat1 = c.latencySamples();
    CHECK(lat1 == lat0 + Saturation::latency(), "latenza %d -> %d con la saturazione 2 nella catena", lat0, lat1);
    for (int i = 0; i < 40 && latCalls.load() == 0; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(25));
    CHECK(latCalls.load() >= 1, "la DAW non e' stata avvisata del cambio di latenza");
    bool fin = true;
    for (size_t i = 0; i < out.frames(); ++i) fin = fin && std::isfinite(out.l[i]) && std::isfinite(out.r[i]);
    CHECK(fin, "uscita finita con la saturazione 2");
    // stato: le istanze tornano uguali, uno stato senza le chiavi nuove le lascia fuori dalla catena
    c.setParamFromHost(size_t(deess3), 2);
    c.setParamFromHost(size_t(deess3Sens), 81);
    c.setParamFromHost(size_t(peq2Pos), 3);
    PluginCore d("VST3");
    CHECK(d.loadState(c.saveState()), "stato con le istanze non leggibile");
    CHECK(d.param(size_t(sat2)) == 1 && d.param(size_t(deess3)) == 2 && d.param(size_t(deess3Sens)) == 81 && d.param(size_t(peq2Pos)) == 3,
          "istanze non ripristinate dallo stato");
    PluginCore e("VST3");
    CHECK(e.loadState("{\"version\":2,\"params\":{\"deessOn\":1,\"chainOrder\":12345}}"), "stato senza istanze non leggibile");
    CHECK(e.param(size_t(sat2)) == 0 && e.param(size_t(deess3)) == 0 && e.param(size_t(peq2Pos)) == PluginCore::paramInfo(size_t(peq2Pos)).def,
          "stato senza istanze: istanze non fuori dalla catena");
    // multicanale 5.1 con le istanze: latenza uguale allo stereo, uscita finita
    PluginCore m("VST3");
    CHECK(m.setChannelFormat(ChannelFormat::S51), "5.1");
    m.setParamFromHost(size_t(sat2), 1);
    m.setParamFromHost(size_t(deess3), 1);
    m.prepare(48000, 512);
    std::vector<std::vector<float>> mi(6, std::vector<float>(2048, 0.05f)), mo(6, std::vector<float>(2048, 0.0f));
    const float* ip[6]; float* op[6];
    for (int k = 0; k < 6; ++k) { ip[k] = mi[size_t(k)].data(); op[k] = mo[size_t(k)].data(); }
    m.processMulti(ip, op, 6, 512);
    m.processMulti(ip, op, 6, 512);
    CHECK(m.latencySamples() == lat1, "5.1 con la saturazione 2: latenza %d (stereo %d)", m.latencySamples(), lat1);
    bool mf = true;
    for (auto& ch : mo) for (float v : ch) mf = mf && std::isfinite(v);
    CHECK(mf, "5.1 con le istanze: uscita finita");
}


// 1.6 (08/12/2026): viste dal vivo a corsie anche nel plugin. L'evento "scope" porta "chPre"/"chPost" con lo spettro di
// ogni canale del bus: stereo = L e R, 5.1 = 6 canali nell'ordine del formato. Il canale con il segnale deve essere
// quello giusto (prima il sonogramma del plugin mostrava solo il mix, come se la traccia fosse mono).
static double bandMean(const JsonValue& a) { double s = 0; for (auto& x : a.arr) s += x.num; return a.arr.empty() ? -200 : s / double(a.arr.size()); }
static void testLiveChannels() {
    std::printf("Spettri dal vivo per canale (sonogramma e analizzatore a corsie)\n");
    struct Case { ChannelFormat f; int n; int hot; int twin; };  // twin: l'altro canale della coppia (catena stereo), -1 se nessuno
    for (const Case& k : { Case{ ChannelFormat::Stereo, 2, 0, 1 }, Case{ ChannelFormat::Stereo, 2, 1, 0 }, Case{ ChannelFormat::S51, 6, 2, -1 }, Case{ ChannelFormat::S714, 12, 9, 8 } }) {
        const char* key = channelLayout(k.f).key;
        PluginCore core("TEST");
        CHECK(core.setChannelFormat(k.f), "%s: formato", key);
        core.prepare(48000, 512);
        Events ev; size_t pos = 0;
        core.attachUi([&](const std::string& s) { ev.push(s); });
        ev.waitFor("hello", pos, 2000);
        std::vector<std::vector<float>> in(size_t(k.n), std::vector<float>(512, 0.0f)), out(size_t(k.n), std::vector<float>(512, 0.0f));
        const float* ip[12]; float* op[12];
        for (int c = 0; c < k.n; ++c) { ip[c] = in[size_t(c)].data(); op[c] = out[size_t(c)].data(); }
        uint32_t rng = 12345u;
        std::string sc;
        for (int blk = 0; blk < 200 && sc.empty(); ++blk) {
            for (float& v : in[size_t(k.hot)]) { rng = rng * 1664525u + 1013904223u; v = 0.25f * (float(rng >> 8) / 8388608.0f - 1.0f); }
            core.processMulti(ip, op, k.n, 512);
            if (blk > 20) { std::this_thread::sleep_for(std::chrono::milliseconds(5)); size_t p = pos;
                for (std::string e = ev.waitFor("scope", p, 50); !e.empty(); e = ev.waitFor("scope", p, 1)) if (e.find("\"chPre\"") != std::string::npos) sc = e; }
        }
        JsonValue v; std::string err;
        CHECK(!sc.empty() && JsonValue::parse(sc, v, err), "%s (segnale sul canale %d): nessun evento scope con chPre", key, k.hot);
        if (sc.empty()) continue;
        const JsonValue* pre = v.get("chPre"); const JsonValue* post = v.get("chPost");
        CHECK(pre && post && int(pre->arr.size()) == k.n && int(post->arr.size()) == k.n, "%s: %d canali attesi in chPre/chPost, trovati %d",
              key, k.n, pre ? int(pre->arr.size()) : -1);
        if (!pre || int(pre->arr.size()) != k.n) continue;
        int best = 0; double second = -300;
        for (int c = 0; c < k.n; ++c) { CHECK(pre->arr[size_t(c)].arr.size() == 96, "%s: canale %d con %zu bande", key, c, pre->arr[size_t(c)].arr.size());
            if (bandMean(pre->arr[size_t(c)]) > bandMean(pre->arr[size_t(best)])) best = c; }
        for (int c = 0; c < k.n; ++c) if (c != k.hot) second = std::max(second, bandMean(pre->arr[size_t(c)]));
        CHECK(best == k.hot && bandMean(pre->arr[size_t(k.hot)]) > second + 30, "%s: segnale sul canale %d, piu' forte il %d (%.1f contro %.1f dB)",
              key, k.hot, best, bandMean(pre->arr[size_t(k.hot)]), second);
        // misuratori LEVELS: in multicanale "chPeak"/"chRms" per ogni canale (dopo la catena); in stereo bastano peak/rms
        const JsonValue* cp = v.get("chPeak"); const JsonValue* cr = v.get("chRms");
        if (k.n == 2) { CHECK(!cp, "%s: chPeak non serve in stereo", key); continue; }
        CHECK(cp && cr && int(cp->arr.size()) == k.n && int(cr->arr.size()) == k.n, "%s: %d livelli attesi in chPeak/chRms", key, k.n);
        if (!cp || int(cp->arr.size()) != k.n || !cr || int(cr->arr.size()) != k.n) continue;
        // fuori dalla coppia del canale col segnale niente (dentro la coppia i moduli stereo, come width, lo spargono)
        double other = -300;
        for (int c = 0; c < k.n; ++c) if (c != k.hot && c != k.twin) other = std::max(other, cp->arr[size_t(c)].num);
        const double hp = cp->arr[size_t(k.hot)].num, hr = cr->arr[size_t(k.hot)].num;
        CHECK(hp > -30 && hp <= 0.5 && hr < hp && hp > other + 30, "%s: livello del canale %d %.1f dBFS (rms %.1f), altri al massimo %.1f",
              key, k.hot, hp, hr, other);
    }
}

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);  // niente righe perse se il processo si interrompe
    // email obbligatoria: senza account.json il plugin non elabora. Cartella di prova con un'email
    // (vale anche per l'AU caricata dal bundle) e server finto: nessuna chiamata al server vero.
    {
        const char* tmp = std::getenv("TMPDIR");
        std::string base = std::string(tmp && *tmp ? tmp : "/tmp") + "/precision-plugin-XXXXXX";
        std::vector<char> b(base.begin(), base.end());
        b.push_back(0);
        if (mkdtemp(b.data())) {
            std::string dir = b.data();
            setenv("FCP_PRECISION_DIR", dir.c_str(), 1);
            setenv("FCP_REGISTER_URL", "http://127.0.0.1:9/exec", 1);
            if (FILE* f = std::fopen((dir + "/account.json").c_str(), "w")) {
                std::fputs("{\"email\":\"test@example.com\",\"device\":\"test0001\",\"registered\":true}\n", f);
                std::fclose(f);
            }
        }
    }
    testCore();
    testViewChannels();
    testRemote();
    testInstances();
    testLiveChannels();
    std::string bundle = argc > 1 ? argv[1] : "build/plugins/FCP PRECISION.component";
    testAU(bundle);
    testAUMulti(bundle);
    testAURender(bundle);
    testCoreRender();
    std::printf("\n%s: %d prove, %d fallite\n", failures ? "FALLITO" : "PASS", checks, failures);
    return failures ? 1 : 0;
}
