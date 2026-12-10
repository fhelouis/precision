// FCP PRECISION 1.6 - prova del VST3 caricato dal bundle compilato, come farebbe una DAW (senza installarlo):
// trattativa dei bus (mono, stereo, quad, 5.1, 7.1, 7.1.4 e rifiuti), ordine dei canali VST3 -> VIXER e ritorno,
// render a blocchi irregolari confrontato campione per campione con il render del motore (renderMulti).
//   make build/vst3_test && ./build/vst3_test "build/plugins/FCP PRECISION.vst3"
#include <CoreFoundation/CoreFoundation.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>
#include <vector>

#include "pluginterfaces/base/ipluginbase.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivstcomponent.h"
#include "pluginterfaces/vst/vstspeaker.h"
#include "precision/Multi.h"

using namespace Steinberg;
using namespace Steinberg::Vst;
using precision::ChannelFormat;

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

struct Plugin {
    IComponent* comp = nullptr;
    IAudioProcessor* proc = nullptr;
    ~Plugin() {
        if (proc) proc->release();
        if (comp) { comp->terminate(); comp->release(); }
    }
};

static IPluginFactory* gFactory = nullptr;
static TUID gCid;

static bool loadBundle(const std::string& path) {
    CFURLRef url = CFURLCreateFromFileSystemRepresentation(nullptr, (const UInt8*)path.c_str(), CFIndex(path.size()), true);
    CFBundleRef b = url ? CFBundleCreate(nullptr, url) : nullptr;
    if (url) CFRelease(url);
    if (!b || !CFBundleLoadExecutable(b)) return false;
    typedef bool (*BundleEntry)(CFBundleRef);
    typedef IPluginFactory* (*GetFactory)();
    auto entry = (BundleEntry)CFBundleGetFunctionPointerForName(b, CFSTR("bundleEntry"));
    auto get = (GetFactory)CFBundleGetFunctionPointerForName(b, CFSTR("GetPluginFactory"));
    if (!entry || !get || !entry(b)) return false;
    gFactory = get();
    if (!gFactory) return false;
    for (int32 i = 0; i < gFactory->countClasses(); ++i) {
        PClassInfo ci;
        if (gFactory->getClassInfo(i, &ci) == kResultOk && std::string(ci.category) == kVstAudioEffectClass) {
            std::copy(ci.cid, ci.cid + sizeof(TUID), gCid);
            return true;
        }
    }
    return false;
}

static bool create(Plugin& p) {
    if (gFactory->createInstance(gCid, IComponent::iid, (void**)&p.comp) != kResultOk || !p.comp) return false;
    if (p.comp->initialize(nullptr) != kResultOk) return false;
    return p.comp->queryInterface(IAudioProcessor::iid, (void**)&p.proc) == kResultOk && p.proc;
}

static void setup(Plugin& p, double fs, int maxBlock) {
    ProcessSetup s = {kOffline, kSample32, maxBlock, fs};
    p.proc->setupProcessing(s);
}

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    // email obbligatoria: cartella di prova con un'email e server finto (come plugin_test)
    {
        const char* tmp = std::getenv("TMPDIR");
        std::string base = std::string(tmp && *tmp ? tmp : "/tmp") + "/precision-vst3-XXXXXX";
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
    std::string bundle = argc > 1 ? argv[1] : "build/plugins/FCP PRECISION.vst3";
    std::printf("VST3 (%s)\n", bundle.c_str());
    if (!loadBundle(bundle)) { std::printf("FALLITO: bundle non caricato\n"); return 1; }

    const double fs = 48000;
    const int maxBlock = 512;
    // formati: arrangiamento VST3, formato di VIXER e mappa attesa posizione VIXER -> canale VST3 (ordine dei bit)
    struct Case { const char* name; SpeakerArrangement a; ChannelFormat f; int map[12]; bool setupFirst; };
    const Case cases[] = {
        {"mono", SpeakerArr::kMono, ChannelFormat::Mono, {0}, false},
        {"stereo", SpeakerArr::kStereo, ChannelFormat::Stereo, {0, 1}, false},
        {"quad (k40Music L R Ls Rs)", SpeakerArr::k40Music, ChannelFormat::Quad, {0, 1, 3, 2}, false},
        {"5.1 (k51)", SpeakerArr::k51, ChannelFormat::S51, {0, 1, 2, 3, 4, 5}, false},
        // 7.1 Music: L R C Lfe Ls Rs Sl Sr; Sl/Sr = laterali (Ls/Rs di VIXER), Ls/Rs = posteriori (Lrs/Rrs)
        {"7.1 (k71Music)", SpeakerArr::k71Music, ChannelFormat::S71, {0, 1, 2, 3, 6, 7, 4, 5}, false},
        {"7.1.4 (k71_4)", SpeakerArr::k71_4, ChannelFormat::S714, {0, 1, 2, 3, 6, 7, 4, 5, 8, 9, 10, 11}, false},
        // bus cambiati dopo setupProcessing: il nucleo si deve preparare di nuovo
        {"5.1 dopo setupProcessing", SpeakerArr::k51, ChannelFormat::S51, {0, 1, 2, 3, 4, 5}, true},
        {"7.1.4 dopo setupProcessing", SpeakerArr::k71_4, ChannelFormat::S714, {0, 1, 2, 3, 6, 7, 4, 5, 8, 9, 10, 11}, true},
    };
    for (const Case& c : cases) {
        Plugin p;
        if (!create(p)) { CHECK(false, "%s: istanza", c.name); continue; }
        const int N = SpeakerArr::getChannelCount(c.a);
        if (c.setupFirst) setup(p, fs, maxBlock);
        SpeakerArrangement a = c.a;
        CHECK(p.proc->setBusArrangements(&a, 1, &a, 1) == kResultTrue, "%s: setBusArrangements accettato", c.name);
        SpeakerArrangement gi = 0, go = 0;
        p.proc->getBusArrangement(kInput, 0, gi);
        p.proc->getBusArrangement(kOutput, 0, go);
        CHECK(gi == c.a && go == c.a, "%s: getBusArrangement restituisce il formato", c.name);
        BusInfo bi;
        p.comp->getBusInfo(kAudio, kOutput, 0, bi);
        CHECK(bi.channelCount == N, "%s: bus d'uscita a %d canali", c.name, int(bi.channelCount));
        if (!c.setupFirst) setup(p, fs, maxBlock);
        p.comp->setActive(true);
        p.proc->setProcessing(true);
        const int lat = int(p.proc->getLatencySamples());
        // ingresso: rumore + un tono diverso per canale VIXER (cosi' uno scambio di canali si vede)
        const size_t n = size_t(fs * 1.5);
        precision::MultiBuffer vin;
        vin.sampleRate = fs;
        vin.format = c.f;
        vin.ch.assign(size_t(N), std::vector<float>(n));
        for (int k = 0; k < N; ++k) {
            std::mt19937 g(unsigned(50 + k));
            std::normal_distribution<double> d(0, 0.1);
            for (size_t i = 0; i < n; ++i) vin.ch[size_t(k)][i] = float(d(g) + 0.45 * std::sin(2 * M_PI * (120.0 + 90.0 * k) * double(i) / fs));
        }
        precision::MultiBuffer ref;
        std::string err;
        CHECK(precision::renderMulti(vin, precision::Params(), ref, err), "%s: render del motore (%s)", c.name, err.c_str());
        // canali VST3: host[map[p]] = vin[p]
        std::vector<std::vector<float>> hin(size_t(N), std::vector<float>(n + size_t(lat), 0.0f)), hout(size_t(N), std::vector<float>(n + size_t(lat), 0.0f));
        for (int k = 0; k < N; ++k) std::copy(vin.ch[size_t(k)].begin(), vin.ch[size_t(k)].end(), hin[size_t(c.map[k])].begin());
        const int sizes[] = {512, 37, 256, 1, 480, 512, 129, 64};
        std::vector<float*> ip(static_cast<size_t>(N)), op(static_cast<size_t>(N));
        size_t pos = 0;
        int bi2 = 0;
        tresult pr = kResultOk;
        while (pos < n + size_t(lat) && pr == kResultOk) {
            int len = int(std::min(size_t(sizes[bi2++ % 8]), n + size_t(lat) - pos));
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
            pr = p.proc->process(d);
            pos += size_t(len);
        }
        CHECK(pr == kResultOk, "%s: process", c.name);
        double maxDiff = 0;
        bool wrongPlace = false;
        for (int k = 0; k < N; ++k) {
            const std::vector<float>& o = hout[size_t(c.map[k])];
            for (size_t i = 0; i < n; ++i) maxDiff = std::max(maxDiff, double(std::fabs(o[i + size_t(lat)] - ref.ch[size_t(k)][i])));
            // nessun canale perso o duplicato: l'uscita del canale k non e' quella di un altro canale
            for (int j = 0; j < N; ++j)
                if (j != k && ref.ch[size_t(j)] == std::vector<float>(o.begin() + lat, o.begin() + lat + long(n))) wrongPlace = true;
        }
        std::printf("  %-28s %2d canali, latenza %d, differenza max dal motore %.3g\n", c.name, N, lat, maxDiff);
        CHECK(maxDiff < 1e-6 && !wrongPlace, "%s: render della DAW = render del motore, ogni canale al suo posto (latenza %d, differenza max %.2e)",
              c.name, lat, maxDiff);
        p.proc->setProcessing(false);
        p.comp->setActive(false);
    }

    std::printf("VST3: trattativa dei bus e rifiuti\n");
    {
        struct Neg { const char* name; SpeakerArrangement ask, in; SpeakerArrangement want; };
        const Neg negs[] = {
            {"7.1 Cine (Lc Rc) -> 7.1 Music", SpeakerArr::k71Cine, SpeakerArr::k71Cine, SpeakerArr::k71Music},
            {"7.0 (7 canali) -> stereo", SpeakerArr::k70Music, SpeakerArr::k70Music, SpeakerArr::kStereo},
            {"6.0 Music -> 5.1", SpeakerArr::k60Music, SpeakerArr::k60Music, SpeakerArr::k51},
            {"mono -> stereo (ingresso diverso dall'uscita)", SpeakerArr::kStereo, SpeakerArr::kMono, SpeakerArr::kStereo},
            {"5.0.2 / 7.1.2 (10 canali) -> stereo", SpeakerArr::k71_2, SpeakerArr::k71_2, SpeakerArr::kStereo},
        };
        for (const Neg& g : negs) {
            Plugin p;
            if (!create(p)) continue;
            SpeakerArrangement o = g.ask, i = g.in;
            CHECK(p.proc->setBusArrangements(&i, 1, &o, 1) == kResultFalse, "%s: rifiutato", g.name);
            SpeakerArrangement go = 0, gi = 0;
            p.proc->getBusArrangement(kOutput, 0, go);
            p.proc->getBusArrangement(kInput, 0, gi);
            CHECK(go == g.want && gi == g.want, "%s: proposta %llx (attesa %llx)", g.name, (unsigned long long)go, (unsigned long long)g.want);
            // la proposta e' accettata se l'host la riprende
            SpeakerArrangement w = g.want;
            CHECK(p.proc->setBusArrangements(&w, 1, &w, 1) == kResultTrue, "%s: proposta riaccettata", g.name);
        }
        // Ambisonics: rifiutato senza proposte (i bus restano come prima)
        Plugin p;
        if (create(p)) {
            SpeakerArrangement s51 = SpeakerArr::k51;
            p.proc->setBusArrangements(&s51, 1, &s51, 1);
            SpeakerArrangement amb = SpeakerArr::kAmbi1stOrderACN;
            CHECK(p.proc->setBusArrangements(&amb, 1, &amb, 1) == kResultFalse, "Ambisonics 1° ordine rifiutato");
            SpeakerArrangement go = 0;
            p.proc->getBusArrangement(kOutput, 0, go);
            CHECK(go == SpeakerArr::k51, "Ambisonics: nessun quad proposto al posto del B-format (bus resta 5.1)");
        }
    }
    std::printf("\n%s: %d prove, %d fallite\n", failures ? "FALLITO" : "PASS", checks, failures);
    return failures ? 1 : 0;
}
