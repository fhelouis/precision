// FCP PRECISION Suite - prove delle edizioni (docs/beta/SUITE.md).
//   make suite build/suite_test && ./build/suite_test build/plugins/suite
// 1. tabella delle identita': subtype AU, FUID VST3, bundle id unici; la madre non cambia mai
// 2. nucleo di ogni edizione-modulo = catena del motore (renderMulti) con il solo modulo acceso, parametri non
//    predefiniti, blocchi irregolari, mono/stereo/quad/5.1/7.1/7.1.4; latenza dichiarata = vera (allineamento esatto)
// 3. Meter e viste: uscita identica bit per bit all'ingresso, latenza 0; integrato e LRA dal vivo = misura offline
// 4. parametri esposti = solo quelli del modulo (+ bypass); stato salvato e riaperto; stato di altre edizioni rifiutato
// 5. bundle compilati: AU (dlopen, parametri, latenza, render con parametri non predefiniti, ClassInfo) e VST3
//    (bus 2 e 6 canali, stato dal nucleo, render a blocchi irregolari = motore)
#include <AudioToolbox/AudioToolbox.h>
#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <random>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "../plugin/core/Edition.h"
#include "../plugin/core/PluginCore.h"
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/base/ipluginbase.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivstcomponent.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "pluginterfaces/vst/vstspeaker.h"
#include "precision/Json.h"
#include "precision/Loudness.h"
#include "precision/Multi.h"

using namespace precision;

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

static const double kTol = 1e-7;  // -140 dBFS
// Bundle compilati: il motore dentro il plugin e quello di questa prova sono lo stesso sorgente compilato in binari
// diversi; il compilatore puo' fondere moltiplicazioni e somme (FMA) in modo diverso, e l'ultimo bit del float d'uscita
// puo' cambiare. Misura: scarto in "passi del float" (ULP) riferiti al fondo scala (1.0, cioe' 2^-23 = -138 dBFS) o al
// campione se piu' grande: 0 = identico, 1-2 = arrotondamento del float. Vicino allo zero il passo del campione e'
// minuscolo e non dice nulla sull'udibile, per questo il riferimento minimo e' il fondo scala.
static double ulpDiff(float a, float b) {
    if (a == b) return 0;
    const float m = std::max(1.0f, std::max(std::fabs(a), std::fabs(b)));
    const float u = std::nextafter(m, INFINITY) - m;
    return std::fabs(double(a) - double(b)) / double(u);
}
static const double kMaxUlp = 2;
static double toDb(double x) { return x > 0 ? 20 * std::log10(x) : -999; }

static std::vector<const EditionInfo*> editions(bool withMother = false) {
    size_t n = 0;
    const EditionInfo* t = editionTable(n);
    std::vector<const EditionInfo*> v;
    for (size_t i = withMother ? 0 : 1; i < n; ++i) v.push_back(&t[i]);
    return v;
}

static size_t paramIndex(const std::string& id) {
    for (size_t i = 0; i < PluginCore::paramCount(); ++i)
        if (id == PluginCore::paramInfo(i).id) return i;
    return size_t(-1);
}

static bool monitorOnly(const std::string& id) {
    return id.find("Solo") != std::string::npos || id.find("Listen") != std::string::npos;
}

// valore non predefinito e deterministico per il parametro i (tra il 30% e il 70% della scala; scelte intere arrotondate)
static double testValue(size_t i, unsigned salt) {
    const ParamInfo& pi = PluginCore::paramInfo(i);
    unsigned h = unsigned(i) * 2654435761u ^ (salt * 40503u);
    h ^= h >> 13;
    h *= 0x5bd1e995u;
    h ^= h >> 15;
    const double frac = 0.3 + 0.4 * double(h % 1000) / 999.0;
    double v = pi.min + (pi.max - pi.min) * frac;
    const bool integer = pi.min == std::floor(pi.min) && pi.max == std::floor(pi.max) && pi.def == std::floor(pi.def) && pi.max - pi.min <= 12;
    if (integer) {
        v = std::round(v);
        if (v == pi.def) v = v + 1 <= pi.max ? v + 1 : v - 1;
    }
    return v;
}

static const char* kAllOn[] = {"eqOn", "compOn", "widthOn", "msOn", "limiterOn", "deessOn", "transOn", "satOn", "clipOn", "glueOn", "peqOn", "colorOn"};

// parametri del motore equivalenti all'edizione: tutti i moduli spenti, il suo acceso, i suoi parametri come nel nucleo
static Params referenceParams(const EditionInfo& e, const PluginCore& c) {
    Params p;
    for (const char* id : kAllOn) setParam(p, id, 0);
    if (e.onParam && *e.onParam) setParam(p, e.onParam, 1);
    for (size_t i : c.hostParams()) {
        const std::string id = PluginCore::paramInfo(i).id;
        if (e.onParam && id == e.onParam) continue;
        setParam(p, id, c.param(i));
    }
    return p;
}

static void setTestValues(const EditionInfo& e, PluginCore& c, unsigned salt) {
    for (size_t i : c.hostParams()) {
        const std::string id = PluginCore::paramInfo(i).id;
        if ((e.onParam && id == e.onParam) || monitorOnly(id)) continue;
        c.setParamFromHost(i, testValue(i, salt));
    }
}

// brano di prova per canale: rumore filtrato, cassa, toni diversi per canale (cosi' uno scambio si vede)
// kPreroll: silenzio iniziale. Dopo prepare alcune rampe dei parametri (transMix, stInTrim/stOutTrim...) partono dai
// predefiniti anche nel render del motore; nella catena completa i moduli spenti prima del modulo (ritardi puri di
// clipper, saturazione, transienti, Color) spostano quella rampa rispetto al segnale. Con 0,5 s di silenzio le rampe
// sono finite quando arriva il segnale: si confronta il suono a regime, campione per campione (docs/beta/SUITE.md).
static const double kPreroll = 0.5;
static MultiBuffer testInput(ChannelFormat f, double fs, double seconds, double level = 1.0, double preroll = 0) {
    const ChannelLayout& lay = channelLayout(f);
    MultiBuffer m;
    m.sampleRate = fs;
    m.format = f;
    const size_t n = size_t(fs * seconds), pre = size_t(fs * preroll);
    m.ch.assign(size_t(lay.n), std::vector<float>(n + pre, 0.0f));
    for (int k = 0; k < lay.n; ++k) {
        std::mt19937 g(unsigned(11 + k));
        std::normal_distribution<double> d(0, 1);
        double lp = 0;
        for (size_t i = 0; i < n; ++i) {
            const double t = double(i) / fs, beat = std::fmod(t + 0.07 * k, 0.5);
            lp += 0.2 * (d(g) - lp);
            const double kick = std::exp(-beat * 16) * std::sin(2 * M_PI * (50 + 80 * std::exp(-beat * 30)) * beat);
            const double tone = 0.2 * std::sin(2 * M_PI * (110.0 + 73.0 * k) * t) + 0.08 * std::sin(2 * M_PI * (2500.0 + 900.0 * k) * t);
            const double ess = std::fmod(t, 1.0) < 0.12 ? 0.12 * d(g) : 0;  // sibilanti: il de-esser lavora
            m.ch[size_t(k)][pre + i] = float(level * (0.35 * kick + 0.12 * lp + tone + ess) * (1.0 + 0.15 * k) * (0.6 + 0.4 * std::sin(2 * M_PI * 0.3 * t)));
        }
    }
    return m;
}

static const int kSizes[] = {256, 3, 100, 255, 1, 64, 177};

// nucleo a blocchi irregolari; l'uscita contiene latenza + n campioni
static std::vector<std::vector<float>> runCore(PluginCore& c, const MultiBuffer& in, int lat) {
    const int nch = int(in.ch.size());
    const size_t n = in.frames(), total = n + size_t(std::max(lat, 0));
    std::vector<std::vector<float>> xin(size_t(nch), std::vector<float>(total, 0.0f)), xout = xin;
    for (int k = 0; k < nch; ++k) std::copy(in.ch[size_t(k)].begin(), in.ch[size_t(k)].end(), xin[size_t(k)].begin());
    const float* ip[12];
    float* op[12];
    for (size_t pos = 0, b = 0; pos < total; ++b) {
        const int len = int(std::min(size_t(kSizes[b % 7]), total - pos));
        for (int k = 0; k < nch; ++k) { ip[k] = xin[size_t(k)].data() + pos; op[k] = xout[size_t(k)].data() + pos; }
        c.processMulti(ip, op, nch, len);
        pos += size_t(len);
    }
    return xout;
}

static const ChannelFormat kFormats[] = {ChannelFormat::Mono, ChannelFormat::Stereo, ChannelFormat::Quad, ChannelFormat::S51, ChannelFormat::S71, ChannelFormat::S714};

// ---------------------------------------------------------------- 1. identita'
static void testTable() {
    std::printf("Tabella delle edizioni\n");
    auto all = editions(true);
    CHECK(all.size() == 21, "edizioni %zu (madre + 13 moduli + Meter + 6 viste)", all.size());
    const EditionInfo& m = *all[0];
    CHECK(isMother(m) && std::string(m.auSubtype) == "Prcs" && m.fuid[0] == 0x5C1E7A42 && m.fuid[1] == 0x9B3D4F61 && m.fuid[2] == 0xA8C2E0F4 &&
              m.fuid[3] == 0x17D6B395, "madre: subtype Prcs e FUID 5C1E7A42-9B3D4F61-A8C2E0F4-17D6B395 invariati");
    CHECK(editionBundleId(m, "au") == "it.felicianochiriaco.precision.au" && editionBundleId(m, "vst3") == "it.felicianochiriaco.precision.vst3",
          "madre: bundle id invariati");
    CHECK(&currentEdition() == &m, "senza PRECISION_EDITION il nucleo e' la madre");
    std::set<std::string> sub, fuid, bid, key, bundle;
    int modules = 0, viewers = 0, meters = 0;
    for (const EditionInfo* e : all) {
        sub.insert(e->auSubtype);
        char f[40];
        std::snprintf(f, sizeof f, "%08X%08X%08X%08X", e->fuid[0], e->fuid[1], e->fuid[2], e->fuid[3]);
        fuid.insert(f);
        bid.insert(editionBundleId(*e, "au"));
        bid.insert(editionBundleId(*e, "vst3"));
        key.insert(e->key);
        bundle.insert(e->bundle);
        CHECK(std::strlen(e->auSubtype) == 4, "%s: subtype di 4 caratteri", e->name);
        CHECK(!std::strchr(e->bundle, '/'), "%s: bundle senza '/'", e->name);
        CHECK(findEdition(e->key) == e, "%s: findEdition", e->name);
        if (e->kind == EditionKind::Module) ++modules;
        if (e->kind == EditionKind::Viewer) ++viewers;
        if (e->kind == EditionKind::Meter) ++meters;
        if (!isMother(*e)) CHECK(editionVersion(*e) == "1.6.2", "%s: versione %s", e->name, editionVersion(*e).c_str());
    }
    CHECK(sub.size() == all.size() && fuid.size() == all.size() && bid.size() == 2 * all.size() && key.size() == all.size() && bundle.size() == all.size(),
          "subtype, FUID, bundle id, chiavi e bundle tutti diversi");
    CHECK(modules == 13 && meters == 1 && viewers == 6, "13 moduli, 1 Meter, 6 viste (%d %d %d)", modules, meters, viewers);
}

// ---------------------------------------------------------------- 2. nucleo delle edizioni-modulo = motore
static void testModuleRender() {
    std::printf("Edizioni-modulo: nucleo = motore con il solo modulo acceso\n");
    const double fs = 48000;
    for (const EditionInfo* e : editions()) {
        if (e->kind != EditionKind::Module) continue;
        std::printf("  %-28s", e->name);
        double worst = 0;
        std::string lats;
        for (ChannelFormat f : kFormats) {
            const ChannelLayout& lay = channelLayout(f);
            // come una DAW: stato (parametri) prima di avviare l'elaborazione; i cambi durante il play hanno la loro
            // rampa (smoothing dei guadagni), uguale alla PRECISION completa
            PluginCore c("VST3", *e);
            setTestValues(*e, c, unsigned(f) + 1);
            c.prepare(fs, 256);
            CHECK(c.setChannelFormat(f), "%s %s: formato", e->name, lay.key);
            const Params p = referenceParams(*e, c);
            MultiBuffer in = testInput(f, fs, 1.5, 0.8, kPreroll);
            MultiBuffer ref;
            std::string err;
            CHECK(renderMulti(in, p, ref, err), "%s %s: renderMulti (%s)", e->name, lay.key, err.c_str());
            const int lat = c.latencySamples();
            auto out = runCore(c, in, lat);
            double maxDiff = 0, energyIn = 0, energyDiff = 0;
            for (int k = 0; k < lay.n; ++k)
                for (size_t i = 0; i < in.frames(); ++i) {
                    const double d = std::fabs(double(out[size_t(k)][i + size_t(lat)]) - double(ref.ch[size_t(k)][i]));
                    maxDiff = std::max(maxDiff, d);
                    energyIn += double(in.ch[size_t(k)][i]) * in.ch[size_t(k)][i];
                    const double dd = double(ref.ch[size_t(k)][i]) - double(in.ch[size_t(k)][i]);
                    energyDiff += dd * dd;
                }
            worst = std::max(worst, maxDiff);
            lats += std::string(lats.empty() ? "" : "/") + std::to_string(lat);
            CHECK(maxDiff < kTol, "%s %s: differenza dal motore %.3g (%.1f dBFS), latenza %d", e->name, lay.key, maxDiff, toDb(maxDiff), lat);
            // il modulo lavora davvero (altrimenti la prova non direbbe niente): l'uscita non e' l'ingresso.
            // Il ritardo dell'allineamento non conta: renderMulti e' gia' allineato.
            if (f == ChannelFormat::Stereo) CHECK(energyDiff > 1e-6 * energyIn, "%s: il modulo con questi parametri cambia il suono", e->name);
            // bypass dell'host: ingresso ritardato della latenza, identico
            if (f == ChannelFormat::Stereo || f == ChannelFormat::S51) {
                c.reset();
                c.setHostBypass(true);
                auto byp = runCore(c, in, lat);
                double bd = 0;
                for (int k = 0; k < lay.n; ++k)
                    for (size_t i = size_t(fs * 0.3); i < in.frames(); ++i)
                        bd = std::max(bd, double(std::fabs(byp[size_t(k)][i + size_t(lat)] - in.ch[size_t(k)][i])));
                CHECK(bd == 0, "%s %s: bypass = ingresso ritardato di %d campioni (diff %.3g)", e->name, lay.key, lat, bd);
            }
        }
        std::printf(" latenza %-24s diff max %.3g (%.0f dBFS)\n", lats.c_str(), worst, toDb(worst));
    }
}

// diagnosi (SUITE_BISECT=chiave): quale parametro, da solo, separa il nucleo dal motore
static void bisect(const std::string& key) {
    const EditionInfo* e = findEdition(key);
    if (!e) return;
    const double fs = 48000;
    PluginCore probe("VST3", *e);
    for (size_t i : probe.hostParams()) {
        const std::string id = PluginCore::paramInfo(i).id;
        if ((e->onParam && id == e->onParam) || monitorOnly(id)) continue;
        PluginCore c("VST3", *e);
        if (std::getenv("SUITE_BISECT_ALL")) {  // tutti i valori di prova tranne questo
            setTestValues(*e, c, unsigned(ChannelFormat::Stereo) + 1);
            c.setParamFromHost(i, PluginCore::paramInfo(i).def);
        } else c.setParamFromHost(i, testValue(i, unsigned(ChannelFormat::Stereo) + 1));
        c.prepare(fs, 256);
        MultiBuffer in = testInput(ChannelFormat::Stereo, fs, 0.6, 0.8, kPreroll), ref;
        std::string err;
        renderMulti(in, referenceParams(*e, c), ref, err);
        const int lat = c.latencySamples();
        auto out = runCore(c, in, lat);
        double md = 0;
        for (int k = 0; k < 2; ++k)
            for (size_t j = 0; j < in.frames(); ++j) md = std::max(md, double(std::fabs(out[size_t(k)][j + size_t(lat)] - ref.ch[size_t(k)][j])));
        size_t first = 0, last = 0;
        for (size_t j = 0; j < in.frames(); ++j)
            if (std::fabs(out[0][j + size_t(lat)] - ref.ch[0][j]) > 1e-6) { if (!first) first = j; last = j; }
        if (md > kTol) std::printf("  %s = %g (def %g): diff %.3g, campioni %zu..%zu di %zu\n", id.c_str(), c.param(i), PluginCore::paramInfo(i).def, md, first, last, in.frames());
    }
}

// ---------------------------------------------------------------- 3. Meter e viste: passthrough
static void testPassThrough() {
    std::printf("Meter e viste: uscita = ingresso bit per bit, latenza 0\n");
    const double fs = 44100;
    for (const EditionInfo* e : editions()) {
        if (!isPassThrough(*e)) continue;
        bool same = true;
        int latMax = 0;
        for (ChannelFormat f : kFormats) {
            PluginCore c("AU", *e);
            c.prepare(fs, 256);
            CHECK(c.setChannelFormat(f), "%s: formato %s", e->name, channelLayout(f).key);
            latMax = std::max(latMax, c.latencySamples());
            MultiBuffer in = testInput(f, fs, 0.7, 1.6);  // anche oltre 0 dBFS: niente limiter, niente clip
            auto out = runCore(c, in, 0);
            for (size_t k = 0; k < in.ch.size(); ++k)
                if (std::memcmp(out[k].data(), in.ch[k].data(), in.frames() * sizeof(float)) != 0) same = false;
            c.setHostBypass(true);
            auto byp = runCore(c, in, 0);
            for (size_t k = 0; k < in.ch.size(); ++k)
                if (std::memcmp(byp[k].data(), in.ch[k].data(), in.frames() * sizeof(float)) != 0) same = false;
        }
        std::printf("  %-28s identico %s, latenza %d\n", e->name, same ? "si" : "NO", latMax);
        CHECK(same && latMax == 0, "%s: passthrough bit per bit e latenza 0 in tutti i formati", e->name);
        PluginCore c("AU", *e);
        CHECK(c.hostParams().empty(), "%s: nessun parametro esposto (%zu)", e->name, c.hostParams().size());
    }
}

// integrato e LRA dal vivo (thread dell'orologio, evento meters.suite) = misura offline dello stesso audio
static void testMeterLive() {
    std::printf("PRECISION Meter: integrato e LRA dal vivo = misura offline\n");
    const EditionInfo* e = findEdition("meter");
    if (!e) { CHECK(false, "edizione meter"); return; }
    const double fs = 48000;
    for (ChannelFormat f : {ChannelFormat::Stereo, ChannelFormat::S51}) {
        const ChannelLayout& lay = channelLayout(f);
        PluginCore c("VST3", *e);
        c.prepare(fs, 512);
        c.setChannelFormat(f);
        std::mutex mx;
        std::string last;
        c.attachUi([&](const std::string& s) {
            if (s.find("\"meters\"") != std::string::npos && s.find("\"suite\"") != std::string::npos) { std::lock_guard<std::mutex> g(mx); last = s; }
        });
        MultiBuffer in = testInput(f, fs, 12, 0.5);
        runCore(c, in, 0);
        double I = -999, lra = -999, secs = 0;
        size_t nTp = 0;
        for (int t = 0; t < 50; ++t) {
            std::this_thread::sleep_for(std::chrono::milliseconds(60));
            std::string s;
            { std::lock_guard<std::mutex> g(mx); s = last; }
            JsonValue v;
            std::string err;
            if (!s.empty() && JsonValue::parse(s, v, err) && v.get("suite")) {
                const JsonValue& su = *v.get("suite");
                I = su.number("integrated", -999);
                lra = su.number("lra", -999);
                secs = su.number("seconds", 0);
                nTp = su.get("chTp") ? su.get("chTp")->arr.size() : 0;
                if (secs > 11.5) break;
            }
        }
        c.detachUi();
        double wantI, wantL;
        if (f == ChannelFormat::Stereo) {
            LoudnessMeter m;
            m.prepare(fs);
            m.process(in.ch[0].data(), in.ch[1].data(), int(in.frames()));
            wantI = m.integrated();
            wantL = m.loudnessRange();
        } else {
            MultiLoudnessMeter m;
            m.prepare(fs, lay.n, lay.weight);
            const float* p[12];
            for (int k = 0; k < lay.n; ++k) p[k] = in.ch[size_t(k)].data();
            m.process(p, int(in.frames()));
            wantI = m.integrated();
            wantL = m.loudnessRange();
        }
        std::printf("  %-6s integrato %.3f (offline %.3f), LRA %.3f (offline %.3f), %.1f s, true peak per %zu canali\n", lay.key, I, wantI, lra, wantL, secs,
                    nTp);
        CHECK(std::fabs(I - wantI) < 0.01, "%s: integrato dal vivo %.3f, offline %.3f", lay.key, I, wantI);
        CHECK(std::fabs(lra - wantL) < 0.05, "%s: LRA dal vivo %.3f, offline %.3f", lay.key, lra, wantL);
        CHECK(int(nTp) == lay.n, "%s: true peak per canale (%zu)", lay.key, nTp);
    }
}

// ---------------------------------------------------------------- 4. parametri e stato
static void testParamsAndState() {
    std::printf("Parametri esposti e stato\n");
    std::set<std::string> powers(std::begin(kAllOn), std::end(kAllOn));
    for (const EditionInfo* e : editions()) {
        PluginCore c("VST3", *e);
        const auto& hp = c.hostParams();
        CHECK(hp == editionParamIndices(*e), "%s: parametri esposti = tabella dell'edizione", e->name);
        if (e->kind != EditionKind::Module) continue;
        CHECK(!hp.empty(), "%s: ha parametri", e->name);
        // nessun interruttore di altri moduli; il suo si' (diventa il bypass)
        for (size_t i : hp) {
            const std::string id = PluginCore::paramInfo(i).id;
            CHECK(!powers.count(id), "%s: interruttore esposto %s", e->name, id.c_str());
            CHECK(id != "chainOrder", "%s: chainOrder esposto", e->name);
        }
        // l'interruttore del modulo non e' un parametro: per la DAW e' il bypass (VST3 kIsBypass, AU BypassEffect)
        if (e->onParam && *e->onParam) CHECK(!c.isHostParam(paramIndex(e->onParam)), "%s: %s non esposto (e' il bypass)", e->name, e->onParam);
        // un parametro non esposto non si muove dall'host
        size_t foreign = paramIndex("chainOrder");
        const double before = c.param(foreign);
        c.setParamFromHost(foreign, before + 3);
        CHECK(c.param(foreign) == before, "%s: parametro non esposto ignorato", e->name);
        // stato: valori, bypass, chiave dell'edizione
        setTestValues(*e, c, 77);
        c.setHostBypass(true);
        const std::string st = c.saveState();
        CHECK(st.find(std::string("\"edition\":\"") + e->key + "\"") != std::string::npos, "%s: chiave dell'edizione nello stato", e->name);
        PluginCore d("VST3", *e);
        CHECK(d.loadState(st), "%s: stato riaperto", e->name);
        double maxPd = 0;
        for (size_t i : hp) maxPd = std::max(maxPd, std::fabs(d.param(i) - c.param(i)) / std::max(1.0, std::fabs(c.param(i))));
        CHECK(maxPd < 1e-8 && d.hostBypass(), "%s: valori (diff %.2g) e bypass riaperti", e->name, maxPd);
        // stato di un'altra edizione o della madre: rifiutato, nulla cambia
        const EditionInfo* other = findEdition(std::string(e->key) == "limiter" ? "saturator" : "limiter");
        PluginCore o("VST3", *other);
        PluginCore fresh("VST3", *e);
        CHECK(!fresh.loadState(o.saveState()), "%s: stato di %s rifiutato", e->name, other->name);
        PluginCore mother("VST3");
        CHECK(!fresh.loadState(mother.saveState()), "%s: stato della madre rifiutato", e->name);
        bool untouched = true;
        for (size_t i : hp) if (fresh.param(i) != PluginCore::paramInfo(i).def) untouched = false;
        CHECK(untouched, "%s: stato rifiutato, valori predefiniti", e->name);
    }
    for (const EditionInfo* e : editions()) {
        if (!isPassThrough(*e)) continue;
        PluginCore c("AU", *e);
        const std::string st = c.saveState();
        PluginCore d("AU", *e);
        CHECK(d.loadState(st), "%s: stato (impostazioni della vista) riaperto", e->name);
    }
}

// ---------------------------------------------------------------- 5a. Audio Unit dai bundle
typedef OSStatus (*FnInit)(void*);
typedef OSStatus (*FnGetInfo)(void*, AudioUnitPropertyID, AudioUnitScope, AudioUnitElement, UInt32*, Boolean*);
typedef OSStatus (*FnGetProp)(void*, AudioUnitPropertyID, AudioUnitScope, AudioUnitElement, void*, UInt32*);
typedef OSStatus (*FnSetProp)(void*, AudioUnitPropertyID, AudioUnitScope, AudioUnitElement, const void*, UInt32);
typedef OSStatus (*FnGetParam)(void*, AudioUnitParameterID, AudioUnitScope, AudioUnitElement, AudioUnitParameterValue*);
typedef OSStatus (*FnSetParam)(void*, AudioUnitParameterID, AudioUnitScope, AudioUnitElement, AudioUnitParameterValue, UInt32);
typedef OSStatus (*FnRender)(void*, AudioUnitRenderActionFlags*, const AudioTimeStamp*, UInt32, UInt32, AudioBufferList*);

struct Src {
    const MultiBuffer* b;
    size_t pos = 0;
};
static OSStatus feed(void* ref, AudioUnitRenderActionFlags*, const AudioTimeStamp*, UInt32, UInt32 n, AudioBufferList* io) {
    Src* s = static_cast<Src*>(ref);
    for (UInt32 c = 0; c < io->mNumberBuffers; ++c) {
        float* d = (float*)io->mBuffers[c].mData;
        for (UInt32 i = 0; i < n; ++i) {
            const size_t k = s->pos + i;
            d[i] = k < s->b->frames() ? s->b->ch[c][k] : 0.0f;
        }
    }
    s->pos += n;
    return noErr;
}

struct AUInst {
    AudioComponentPlugInInterface* iface = nullptr;
    FnInit init = nullptr;
    FnGetInfo getInfo = nullptr;
    FnGetProp getProp = nullptr;
    FnSetProp setProp = nullptr;
    FnGetParam getParam = nullptr;
    FnSetParam setParam = nullptr;
    FnRender render = nullptr;
    ~AUInst() { if (iface) iface->Close(iface); }
};

static bool openAU(void* lib, const EditionInfo& e, AUInst& a) {
    typedef void* (*Factory)(const AudioComponentDescription*);
    Factory f = (Factory)dlsym(lib, "PrecisionAUFactory");
    if (!f) return false;
    AudioComponentDescription desc = {'aufx', 0, 'Fcpl', 0, 0};
    desc.componentSubType = (OSType(e.auSubtype[0]) << 24) | (OSType(e.auSubtype[1]) << 16) | (OSType(e.auSubtype[2]) << 8) | OSType(e.auSubtype[3]);
    a.iface = (AudioComponentPlugInInterface*)f(&desc);
    if (!a.iface || a.iface->Open(a.iface, (AudioComponentInstance)(void*)0x1) != noErr) return false;
    a.init = (FnInit)a.iface->Lookup(kAudioUnitInitializeSelect);
    a.getInfo = (FnGetInfo)a.iface->Lookup(kAudioUnitGetPropertyInfoSelect);
    a.getProp = (FnGetProp)a.iface->Lookup(kAudioUnitGetPropertySelect);
    a.setProp = (FnSetProp)a.iface->Lookup(kAudioUnitSetPropertySelect);
    a.getParam = (FnGetParam)a.iface->Lookup(kAudioUnitGetParameterSelect);
    a.setParam = (FnSetParam)a.iface->Lookup(kAudioUnitSetParameterSelect);
    a.render = (FnRender)a.iface->Lookup(kAudioUnitRenderSelect);
    return a.init && a.getInfo && a.getProp && a.setProp && a.getParam && a.setParam && a.render;
}

// render AU a N canali (non interleaved) con blocchi irregolari; restituisce latenza + n campioni
static std::vector<std::vector<float>> renderAU(AUInst& a, const MultiBuffer& in, int nch, double& latSec, bool& ok) {
    ok = false;
    Float64 fs = in.sampleRate;
    a.setProp(a.iface, kAudioUnitProperty_SampleRate, kAudioUnitScope_Output, 0, &fs, sizeof fs);
    a.setProp(a.iface, kAudioUnitProperty_SampleRate, kAudioUnitScope_Input, 0, &fs, sizeof fs);
    AudioStreamBasicDescription d = {};
    UInt32 sz = sizeof d;
    a.getProp(a.iface, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &d, &sz);
    d.mChannelsPerFrame = UInt32(nch);
    if (a.setProp(a.iface, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &d, sizeof d) != noErr) return {};
    if (a.setProp(a.iface, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Output, 0, &d, sizeof d) != noErr) return {};
    if (nch == 6) {  // 5.1 in ordine L R C LFE Ls Rs (= ordine di VIXER)
        AudioChannelLayout lay = {};
        lay.mChannelLayoutTag = kAudioChannelLayoutTag_MPEG_5_1_A;
        if (a.setProp(a.iface, kAudioUnitProperty_AudioChannelLayout, kAudioUnitScope_Input, 0, &lay, sizeof lay) != noErr) return {};
        a.setProp(a.iface, kAudioUnitProperty_AudioChannelLayout, kAudioUnitScope_Output, 0, &lay, sizeof lay);
    }
    UInt32 maxF = 512;
    a.setProp(a.iface, kAudioUnitProperty_MaximumFramesPerSlice, kAudioUnitScope_Global, 0, &maxF, sizeof maxF);
    static Src src;
    src = Src{&in, 0};
    AURenderCallbackStruct cb = {feed, &src};
    a.setProp(a.iface, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &cb, sizeof cb);
    if (a.init(a.iface) != noErr) return {};
    Float64 lat = 0;
    UInt32 lsz = sizeof lat;
    a.getProp(a.iface, kAudioUnitProperty_Latency, kAudioUnitScope_Global, 0, &lat, &lsz);
    latSec = lat;
    const size_t latS = size_t(std::llround(lat * fs)), total = in.frames() + latS;
    std::vector<std::vector<float>> out(size_t(nch), std::vector<float>(total, 0.0f));
    std::vector<char> blBuf(sizeof(AudioBufferList) + sizeof(::AudioBuffer) * 12);
    AudioBufferList* bl = (AudioBufferList*)blBuf.data();
    AudioTimeStamp ts = {};
    ts.mFlags = kAudioTimeStampSampleTimeValid;
    const int sizes[] = {512, 37, 256, 1, 480, 129, 64};
    for (size_t pos = 0, b = 0; pos < total; ++b) {
        const UInt32 len = UInt32(std::min(size_t(sizes[b % 7]), total - pos));
        bl->mNumberBuffers = UInt32(nch);
        for (int c = 0; c < nch; ++c) bl->mBuffers[c] = {1, len * 4, out[size_t(c)].data() + pos};
        AudioUnitRenderActionFlags fl = 0;
        if (a.render(a.iface, &fl, &ts, 0, len, bl) != noErr) return out;
        // l'AU puo' restituire i suoi buffer: copia nei nostri
        for (int c = 0; c < nch; ++c)
            if (bl->mBuffers[c].mData != out[size_t(c)].data() + pos) std::memcpy(out[size_t(c)].data() + pos, bl->mBuffers[c].mData, len * 4);
        ts.mSampleTime += len;
        pos += len;
    }
    ok = true;
    return out;
}

static void testAUBundles(const std::string& dir) {
    std::printf("Audio Unit dai bundle (%s)\n", dir.c_str());
    for (const EditionInfo* e : editions()) {
        const std::string bin = dir + "/" + e->bundle + ".component/Contents/MacOS/" + e->bundle;
        void* lib = dlopen(bin.c_str(), RTLD_NOW | RTLD_LOCAL);
        CHECK(lib != nullptr, "%s: dlopen (%s)", e->name, lib ? "" : dlerror());
        if (!lib) continue;
        PluginCore core("AU", *e);
        // parametri: quelli dell'edizione, stessi id della tabella
        AUInst a;
        if (!openAU(lib, *e, a)) { CHECK(false, "%s: Open AU", e->name); continue; }
        UInt32 sz = 0;
        Boolean w = false;
        a.getInfo(a.iface, kAudioUnitProperty_ParameterList, kAudioUnitScope_Global, 0, &sz, &w);
        std::vector<AudioUnitParameterID> ids(sz / sizeof(AudioUnitParameterID));
        if (sz) a.getProp(a.iface, kAudioUnitProperty_ParameterList, kAudioUnitScope_Global, 0, ids.data(), &sz);
        std::vector<size_t> want = core.hostParams();
        CHECK(ids.size() == want.size() && std::equal(ids.begin(), ids.end(), want.begin(), [](AudioUnitParameterID x, size_t y) { return size_t(x) == y; }),
              "%s: AU espone %zu parametri (attesi %zu)", e->name, ids.size(), want.size());
        // valori non predefiniti dall'host, poi render stereo = motore
        setTestValues(*e, core, 5);
        for (size_t i : core.hostParams()) a.setParam(a.iface, AudioUnitParameterID(i), kAudioUnitScope_Global, 0, AudioUnitParameterValue(core.param(i)), 0);
        // il core di riferimento usa i valori arrotondati a float come l'AU
        for (size_t i : core.hostParams()) core.setParamFromHost(i, double(float(core.param(i))));
        MultiBuffer in = testInput(ChannelFormat::Stereo, 44100, 1.0, isPassThrough(*e) ? 1.4 : 0.8, kPreroll);
        double latSec = 0;
        bool ok = false;
        auto out = renderAU(a, in, 2, latSec, ok);
        CHECK(ok, "%s: render AU", e->name);
        if (!ok) continue;
        const int lat = int(std::llround(latSec * 44100));
        PluginCore cl("AU", *e);
        cl.prepare(44100, 512);
        const int coreLat = cl.latencySamples();
        CHECK(lat == coreLat, "%s: latenza AU %d = nucleo %d", e->name, lat, coreLat);
        MultiBuffer ref;
        std::string err;
        if (isPassThrough(*e)) ref = in;
        else renderMulti(in, referenceParams(*e, core), ref, err);
        double md = 0, mu = 0;
        for (int k = 0; k < 2; ++k)
            for (size_t i = 0; i < in.frames(); ++i) {
                md = std::max(md, double(std::fabs(out[size_t(k)][i + size_t(lat)] - ref.ch[size_t(k)][i])));
                mu = std::max(mu, ulpDiff(out[size_t(k)][i + size_t(lat)], ref.ch[size_t(k)][i]));
            }
        CHECK(isPassThrough(*e) ? md == 0 : mu <= kMaxUlp, "%s: render AU = motore (diff %.3g, %.0f ULP)", e->name, md, mu);
        // stato (ClassInfo) in una nuova istanza
        CFPropertyListRef pl = nullptr;
        UInt32 psz = sizeof pl;
        CHECK(a.getProp(a.iface, kAudioUnitProperty_ClassInfo, kAudioUnitScope_Global, 0, &pl, &psz) == noErr && pl, "%s: ClassInfo", e->name);
        AUInst b;
        bool same = pl && openAU(lib, *e, b) && b.setProp(b.iface, kAudioUnitProperty_ClassInfo, kAudioUnitScope_Global, 0, &pl, sizeof pl) == noErr;
        for (size_t i : core.hostParams()) {
            AudioUnitParameterValue va = 0, vb = 0;
            a.getParam(a.iface, AudioUnitParameterID(i), kAudioUnitScope_Global, 0, &va);
            b.getParam(b.iface, AudioUnitParameterID(i), kAudioUnitScope_Global, 0, &vb);
            if (std::fabs(va - vb) > 1e-6f) same = false;
        }
        if (pl) CFRelease(pl);
        CHECK(same, "%s: ClassInfo riaperto con gli stessi valori", e->name);
        std::printf("  %-28s %2zu parametri, latenza %4d, diff %.3g (%.0f dBFS, %.0f ULP)\n", e->name, ids.size(), lat, md, toDb(md), mu);
        // 6 canali (5.1) sull'AU: render = motore
        if (std::string(e->key) == "saturator" || std::string(e->key) == "limiter" || std::string(e->key) == "meter" || std::string(e->key) == "gluecomp") {
            AUInst m6;
            if (!openAU(lib, *e, m6)) continue;
            for (size_t i : core.hostParams()) m6.setParam(m6.iface, AudioUnitParameterID(i), kAudioUnitScope_Global, 0, AudioUnitParameterValue(core.param(i)), 0);
            MultiBuffer in6 = testInput(ChannelFormat::S51, 44100, 1.0, 0.8, kPreroll);
            bool ok6 = false;
            double ls = 0;
            auto o6 = renderAU(m6, in6, 6, ls, ok6);
            CHECK(ok6, "%s: render AU 6 canali", e->name);
            if (!ok6) continue;
            MultiBuffer ref6;
            if (isPassThrough(*e)) ref6 = in6;
            else renderMulti(in6, referenceParams(*e, core), ref6, err);
            const int l6 = int(std::llround(ls * 44100));
            double d6 = 0, u6 = 0;
            // ordine dei canali AU 5.1 (L R C LFE Ls Rs) = ordine di VIXER
            for (int k = 0; k < 6; ++k)
                for (size_t i = 0; i < in6.frames(); ++i) {
                    d6 = std::max(d6, double(std::fabs(o6[size_t(k)][i + size_t(l6)] - ref6.ch[size_t(k)][i])));
                    u6 = std::max(u6, ulpDiff(o6[size_t(k)][i + size_t(l6)], ref6.ch[size_t(k)][i]));
                }
            std::printf("  %-28s 5.1: latenza %d, diff %.3g (%.0f dBFS, %.0f ULP)\n", e->name, l6, d6, toDb(d6), u6);
            CHECK(isPassThrough(*e) ? d6 == 0 : u6 <= kMaxUlp, "%s: render AU 5.1 = motore (diff %.3g, %.0f ULP)", e->name, d6, u6);
        }
    }
}

// ---------------------------------------------------------------- 5b. VST3 dai bundle
using namespace Steinberg;
using namespace Steinberg::Vst;

class MemStream : public IBStream {
public:
    std::string data;
    size_t pos = 0;
    tresult PLUGIN_API queryInterface(const TUID, void**) override { return kNoInterface; }
    uint32 PLUGIN_API addRef() override { return 1; }
    uint32 PLUGIN_API release() override { return 1; }
    tresult PLUGIN_API read(void* buffer, int32 n, int32* got) override {
        const size_t k = std::min(size_t(std::max(n, 0)), data.size() - pos);
        std::memcpy(buffer, data.data() + pos, k);
        pos += k;
        if (got) *got = int32(k);
        return kResultOk;
    }
    tresult PLUGIN_API write(void* buffer, int32 n, int32* wrote) override {
        data.append((const char*)buffer, size_t(n));
        if (wrote) *wrote = n;
        return kResultOk;
    }
    tresult PLUGIN_API seek(int64 p, int32 mode, int64* result) override {
        if (mode == kIBSeekSet) pos = size_t(p);
        else if (mode == kIBSeekCur) pos += size_t(p);
        else pos = data.size() + size_t(p);
        if (result) *result = int64(pos);
        return kResultOk;
    }
    tresult PLUGIN_API tell(int64* p) override { if (p) *p = int64(pos); return kResultOk; }
};

static void testVST3Bundles(const std::string& dir) {
    std::printf("VST3 dai bundle (%s)\n", dir.c_str());
    for (const EditionInfo* e : editions()) {
        const std::string path = dir + "/" + e->bundle + ".vst3";
        CFURLRef url = CFURLCreateFromFileSystemRepresentation(nullptr, (const UInt8*)path.c_str(), CFIndex(path.size()), true);
        CFBundleRef b = url ? CFBundleCreate(nullptr, url) : nullptr;
        if (url) CFRelease(url);
        if (!b || !CFBundleLoadExecutable(b)) { CHECK(false, "%s: bundle VST3 non caricato", e->name); continue; }
        typedef bool (*BundleEntry)(CFBundleRef);
        typedef IPluginFactory* (*GetFactory)();
        auto entry = (BundleEntry)CFBundleGetFunctionPointerForName(b, CFSTR("bundleEntry"));
        auto get = (GetFactory)CFBundleGetFunctionPointerForName(b, CFSTR("GetPluginFactory"));
        IPluginFactory* fac = entry && get && entry(b) ? get() : nullptr;
        if (!fac) { CHECK(false, "%s: fabbrica VST3", e->name); continue; }
        PFactoryInfo fi;
        fac->getFactoryInfo(&fi);
        TUID cid = {};
        std::string cname;
        for (int32 i = 0; i < fac->countClasses(); ++i) {
            PClassInfo ci;
            if (fac->getClassInfo(i, &ci) == kResultOk && std::string(ci.category) == kVstAudioEffectClass) { std::memcpy(cid, ci.cid, sizeof(TUID)); cname = ci.name; }
        }
        const FUID want(e->fuid[0], e->fuid[1], e->fuid[2], e->fuid[3]);
        CHECK(FUID::fromTUID(cid) == want, "%s: FUID della classe", e->name);
        CHECK(cname == e->name, "%s: nome della classe '%s'", e->name, cname.c_str());
        PluginCore core("VST3", *e);
        setTestValues(*e, core, 9);
        MemStream st;
        st.data = core.saveState();
        struct Case { SpeakerArrangement a; ChannelFormat f; int map[6]; };
        const Case cases[] = {{SpeakerArr::kStereo, ChannelFormat::Stereo, {0, 1}}, {SpeakerArr::k51, ChannelFormat::S51, {0, 1, 2, 3, 4, 5}}};
        std::string line;
        for (const Case& cs : cases) {
            IComponent* comp = nullptr;
            IAudioProcessor* proc = nullptr;
            if (fac->createInstance(cid, IComponent::iid, (void**)&comp) != kResultOk || !comp || comp->initialize(nullptr) != kResultOk ||
                comp->queryInterface(IAudioProcessor::iid, (void**)&proc) != kResultOk) { CHECK(false, "%s: istanza VST3", e->name); continue; }
            IEditController* ec = nullptr;
            if (comp->queryInterface(IEditController::iid, (void**)&ec) == kResultOk && ec) {
                const int32 np = ec->getParameterCount();
                CHECK(np == int32(core.hostParams().size()) + 1, "%s: VST3 espone %d parametri (attesi %zu + bypass)", e->name, np, core.hostParams().size());
                bool hasBypass = false, foreign = false;
                for (int32 i = 0; i < np; ++i) {
                    ParameterInfo pi;
                    ec->getParameterInfo(i, pi);
                    if (pi.flags & ParameterInfo::kIsBypass) hasBypass = true;
                    else if (!core.isHostParam(size_t(pi.id))) foreign = true;
                }
                CHECK(hasBypass && !foreign, "%s: bypass presente, nessun parametro estraneo", e->name);
                ec->release();
            }
            st.pos = 0;
            CHECK(comp->setState(&st) == kResultOk, "%s: setState", e->name);
            MemStream back;
            comp->getState(&back);
            PluginCore chk("VST3", *e);
            CHECK(chk.loadState(back.data), "%s: getState riapribile", e->name);
            double pd = 0;
            for (size_t i : core.hostParams()) pd = std::max(pd, std::fabs(chk.param(i) - core.param(i)) / std::max(1.0, std::fabs(core.param(i))));
            CHECK(pd < 1e-8, "%s: getState = stato caricato (diff %.2g)", e->name, pd);
            SpeakerArrangement a = cs.a;
            CHECK(proc->setBusArrangements(&a, 1, &a, 1) == kResultTrue, "%s: bus %s", e->name, channelLayout(cs.f).key);
            ProcessSetup ps = {kOffline, kSample32, 512, 48000};
            proc->setupProcessing(ps);
            comp->setActive(true);
            proc->setProcessing(true);
            const int lat = int(proc->getLatencySamples());
            const int N = channelLayout(cs.f).n;
            MultiBuffer in = testInput(cs.f, 48000, 1.2, isPassThrough(*e) ? 1.3 : 0.8, kPreroll);
            MultiBuffer ref;
            std::string err;
            if (isPassThrough(*e)) ref = in;
            else renderMulti(in, referenceParams(*e, core), ref, err);
            const size_t n = in.frames(), total = n + size_t(lat);
            std::vector<std::vector<float>> hin(size_t(N), std::vector<float>(total, 0.0f)), hout = hin;
            for (int k = 0; k < N; ++k) std::copy(in.ch[size_t(k)].begin(), in.ch[size_t(k)].end(), hin[size_t(cs.map[k])].begin());
            const int sizes[] = {512, 37, 256, 1, 480, 512, 129, 64};
            std::vector<float*> ip(static_cast<size_t>(N)), op(static_cast<size_t>(N));
            tresult pr = kResultOk;
            for (size_t pos = 0, bi = 0; pos < total && pr == kResultOk; ++bi) {
                const int len = int(std::min(size_t(sizes[bi % 8]), total - pos));
                for (int k = 0; k < N; ++k) { ip[size_t(k)] = hin[size_t(k)].data() + pos; op[size_t(k)] = hout[size_t(k)].data() + pos; }
                AudioBusBuffers ib = {}, ob = {};
                ib.numChannels = N;
                ib.channelBuffers32 = ip.data();
                ob.numChannels = N;
                ob.channelBuffers32 = op.data();
                ProcessData d;
                d.processMode = kOffline;
                d.symbolicSampleSize = kSample32;
                d.numSamples = len;
                d.numInputs = 1;
                d.numOutputs = 1;
                d.inputs = &ib;
                d.outputs = &ob;
                pr = proc->process(d);
                pos += size_t(len);
            }
            double md = 0, mu = 0;
            for (int k = 0; k < N; ++k)
                for (size_t i = 0; i < n; ++i) {
                    md = std::max(md, double(std::fabs(hout[size_t(cs.map[k])][i + size_t(lat)] - ref.ch[size_t(k)][i])));
                    mu = std::max(mu, ulpDiff(hout[size_t(cs.map[k])][i + size_t(lat)], ref.ch[size_t(k)][i]));
                }
            CHECK(pr == kResultOk && (isPassThrough(*e) ? md == 0 : mu <= kMaxUlp), "%s %s: render VST3 = motore (latenza %d, diff %.3g, %.0f ULP)", e->name,
                  channelLayout(cs.f).key, lat, md, mu);
            char buf[96];
            std::snprintf(buf, sizeof buf, "  %s: latenza %d diff %.2g/%.0f ULP", channelLayout(cs.f).key, lat, md, mu);
            line += buf;
            proc->setProcessing(false);
            comp->setActive(false);
            proc->release();
            comp->terminate();
            comp->release();
        }
        std::printf("  %-28s%s\n", e->name, line.c_str());
    }
}

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    // email obbligatoria: cartella di prova con un'email e server finto (come plugin_test)
    {
        const char* tmp = std::getenv("TMPDIR");
        std::string base = std::string(tmp && *tmp ? tmp : "/tmp") + "/precision-suite-XXXXXX";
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
    const std::string only = std::getenv("SUITE_ONLY") ? std::getenv("SUITE_ONLY") : "";
    if (std::getenv("SUITE_BISECT")) { bisect(std::getenv("SUITE_BISECT")); return 0; }
    testTable();
    if (only.empty() || only == "core") {
        testModuleRender();
        testPassThrough();
        testMeterLive();
        testParamsAndState();
    }
    if (argc > 1 && (only.empty() || only == "bundle")) {
        testAUBundles(argv[1]);
        testVST3Bundles(argv[1]);
    }
    std::printf("\n%s: %d prove, %d fallite\n", failures ? "FALLITO" : "PASS", checks, failures);
    return failures ? 1 : 0;
}
