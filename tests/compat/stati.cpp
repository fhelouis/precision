// FCP PRECISION - prova di retrocompatibilita' degli stati del plugin (sessioni delle DAW).
// Lo stesso sorgente si compila con il codice della 1.5.0 (tag precision-1.5.0) e con quello nuovo:
//   stati genera  CARTELLA   (codice 1.5.0) salva stati veri del plugin e l'audio che producono
//   stati verifica CARTELLA  (codice nuovo) riapre gli stati della 1.5.0 e controlla che:
//       - ogni parametro salvato torni identico;
//       - i parametri nati dopo prendano il default o il valore legacy (stessa resa della 1.5);
//       - l'audio sia uguale a quello della 1.5.0 (differenza massima sotto -120 dBFS);
//       - salvare di nuovo e riaprire non perda niente.
// Usa solo l'API di PluginCore che esiste in entrambe le versioni.
#include <algorithm>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "../../plugin/core/PluginCore.h"
#include "precision/Json.h"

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

static const double kFs = 48000, kSeconds = 8;
static const int kBlock = 512;

// Brano di prova deterministico: cassa, basso, accordo, charleston, "voce" con sibilanti a raffiche
static void song(std::vector<float>& l, std::vector<float>& r) {
    const double pi = 3.14159265358979323846;
    size_t n = size_t(kFs * kSeconds);
    l.resize(n);
    r.resize(n);
    unsigned long long s = 1234567;
    double lp = 0;
    for (size_t i = 0; i < n; ++i) {
        double t = double(i) / kFs, beat = std::fmod(t, 0.5);
        double kick = std::exp(-beat * 18) * std::sin(2 * pi * (50 + 80 * std::exp(-beat * 30)) * beat);
        double bass = 0.25 * std::sin(2 * pi * 55 * t);
        double chord = 0.07 * (std::sin(2 * pi * 220 * t) + std::sin(2 * pi * 277.2 * t) + std::sin(2 * pi * 329.6 * t));
        s = s * 6364136223846793005ull + 1442695040888963407ull;
        double w = double(s >> 11) / double(1ull << 53) * 2 - 1;
        lp += 0.3 * (w - lp);
        double hat = std::fmod(t, 0.25) < 0.03 ? 0.15 * (w - lp) : 0;
        double ess = std::fmod(t, 1.3) < 0.12 ? 0.12 * (w - lp) : 0;  // sibilanti
        double voice = 0.08 * std::sin(2 * pi * 180 * t + 2 * std::sin(2 * pi * 5 * t));
        double m = 0.18 * (0.6 * kick + bass + chord + hat) + voice + ess;
        l[i] = float(m + 0.02 * std::sin(2 * pi * 440 * t));
        r[i] = float(0.97 * m - 0.02 * std::sin(2 * pi * 440 * t));
    }
}

static size_t idx(const char* id) {
    for (size_t i = 0; i < PluginCore::paramCount(); ++i)
        if (std::string(PluginCore::paramInfo(i).id) == id) return i;
    return size_t(-1);
}
static void set(PluginCore& c, const char* id, double v) {
    size_t i = idx(id);
    if (i != size_t(-1)) c.setParamFromHost(i, v);
}

// Stati di prova: impostazioni realistiche di sessioni vere (tutti i moduli 1.5 usati almeno una volta)
struct Case {
    const char* name;
    void (*fill)(PluginCore&);
};
static const Case kCases[] = {
    {"default", [](PluginCore&) {}},
    {"rap-master", [](PluginCore& c) {
         set(c, "inputGain", 4); set(c, "eqOn", 1); set(c, "lowShelfGain", 1.5); set(c, "highShelfGain", 1);
         set(c, "glueOn", 1); set(c, "glueThreshold", -20); set(c, "glueRatio", 4);
         set(c, "colorOn", 1); set(c, "colorThreshold", -22); set(c, "colorDrive", 40);
         set(c, "clipOn", 1); set(c, "clipGain", 2); set(c, "widthOn", 1); set(c, "width", 1.15);
         set(c, "gain", 6); set(c, "ceiling", -1); set(c, "limiterRelease", 60);
     }},
    {"deesser-on", [](PluginCore& c) {  // il de-esser della 1.5 deve restare quello (deessAlgo legacy = 0)
         set(c, "deessOn", 1); set(c, "deessSens", 70); set(c, "deessAmount", 60); set(c, "deessFreq", 7000);
         set(c, "gain", 3);
     }},
    {"passive-eq", [](PluginCore& c) {
         set(c, "peqOn", 1); set(c, "peqLfBoost", 4); set(c, "peqLfFreq", 60); set(c, "peqLcCut", 3);
         set(c, "peqMcCut", 2); set(c, "peqMbBoost", 2.5); set(c, "peqHbBoost", 3); set(c, "peqHcCut", 1.5);
         set(c, "peqOut", -1); set(c, "peqPos", 4);
     }},
    {"all-modules", [](PluginCore& c) {
         set(c, "msOn", 1); set(c, "msMidGain", 1); set(c, "compOn", 1); set(c, "transOn", 1); set(c, "transAttack", 30);
         set(c, "satOn", 1); set(c, "satDrive", 4); set(c, "satType", 3); set(c, "deessOn", 1); set(c, "glueOn", 1);
         set(c, "peqOn", 1); set(c, "peqMbBoost", 2); set(c, "colorOn", 1); set(c, "colorMs", 1); set(c, "clipOn", 1);
         set(c, "widthOn", 1); set(c, "chainOrder", 12345); set(c, "colorPos", 3); set(c, "gain", 2);
     }},
};

static void render(PluginCore& c, const std::vector<float>& l, const std::vector<float>& r, std::vector<float>& ol,
                   std::vector<float>& orr) {
    c.prepare(kFs, kBlock);
    ol.assign(l.size(), 0);
    orr.assign(r.size(), 0);
    for (size_t p = 0; p < l.size(); p += kBlock) {
        int n = int(std::min(l.size() - p, size_t(kBlock)));
        c.process(l.data() + p, r.data() + p, ol.data() + p, orr.data() + p, n);
    }
}

static bool writeFile(const std::string& path, const std::string& data) {
    std::ofstream f(path, std::ios::binary);
    f << data;
    return bool(f);
}
static std::string readFile(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    std::stringstream s;
    s << f.rdbuf();
    return s.str();
}
static std::string floats(const std::vector<float>& a, const std::vector<float>& b) {
    std::string s;
    s.resize((a.size() + b.size()) * sizeof(float));
    std::memcpy(&s[0], a.data(), a.size() * sizeof(float));
    std::memcpy(&s[a.size() * sizeof(float)], b.data(), b.size() * sizeof(float));
    return s;
}

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr, "uso: stati genera|verifica CARTELLA\n");
        return 2;
    }
    std::string mode = argv[1], dir = argv[2];
    // email obbligatoria: cartella di prova con un'email, server finto
    {
        std::string acc = dir + "/account";
        std::system(("mkdir -p '" + acc + "'").c_str());
        setenv("FCP_PRECISION_DIR", acc.c_str(), 1);
        setenv("FCP_REGISTER_URL", "http://127.0.0.1:9/exec", 1);
        writeFile(acc + "/account.json", "{\"email\":\"test@example.com\",\"device\":\"test0001\",\"registered\":true}\n");
    }
    std::vector<float> l, r, ol, orr;
    song(l, r);
    for (const Case& k : kCases) {
        std::string base = dir + "/" + k.name;
        if (mode == "genera") {
            PluginCore c("AU");
            k.fill(c);
            c.setUiSettings("{\"version\":2,\"style\":\"rap\",\"theme\":\"dark\",\"mod\":\"glue\"}");
            std::string st = c.saveState();
            render(c, l, r, ol, orr);
            CHECK(writeFile(base + ".state.json", st) && writeFile(base + ".out.f32", floats(ol, orr)), "scrittura %s", k.name);
            std::printf("%s: %zu parametri salvati\n", k.name, PluginCore::paramCount());
        } else {
            std::string st = readFile(base + ".state.json");
            std::string ref = readFile(base + ".out.f32");
            CHECK(!st.empty() && !ref.empty(), "%s: file della 1.5.0 mancanti", k.name);
            if (st.empty() || ref.empty()) continue;
            PluginCore c("AU");
            CHECK(c.loadState(st), "%s: stato 1.5.0 non letto", k.name);
            // 1. ogni parametro salvato torna identico; quelli nuovi al default o al valore legacy
            JsonValue v;
            std::string err;
            JsonValue::parse(st, v, err);
            const JsonValue* ps = v.get("params");
            int restored = 0, added = 0;
            for (size_t i = 0; i < PluginCore::paramCount(); ++i) {
                const ParamInfo& info = PluginCore::paramInfo(i);
                const JsonValue* x = ps ? ps->get(info.id) : nullptr;
                if (x) {
                    CHECK(std::fabs(c.param(i) - x->num) < 1e-9, "%s: %s salvato %.9g, riaperto %.9g", k.name, info.id, x->num, c.param(i));
                    ++restored;
                } else {
                    ++added;
                }
            }
            CHECK(restored == 174, "%s: parametri della 1.5.0 ripristinati %d su 174", k.name, restored);
            size_t da = idx("deessAlgo");
            if (da != size_t(-1)) CHECK(c.param(da) == 0, "%s: deessAlgo di una sessione 1.5 = %g (atteso 0, de-esser della 1.5)", k.name, c.param(da));
            CHECK(c.uiSettings().find("\"style\":\"rap\"") != std::string::npos, "%s: impostazioni dell'interfaccia perse", k.name);
            // 2. stesso audio della 1.5.0
            render(c, l, r, ol, orr);
            std::string out = floats(ol, orr);
            double maxd = 0;
            size_t nf = std::min(out.size(), ref.size()) / sizeof(float);
            const float* a = reinterpret_cast<const float*>(out.data());
            const float* b = reinterpret_cast<const float*>(ref.data());
            for (size_t i = 0; i < nf; ++i) maxd = std::max(maxd, double(std::fabs(a[i] - b[i])));
            double db = maxd > 0 ? 20 * std::log10(maxd) : -400;
            CHECK(out.size() == ref.size() && db < -120, "%s: audio diverso dalla 1.5.0 (differenza massima %.1f dBFS)", k.name, db);
            // 3. salva e riapri con la versione nuova: niente perso, versione aggiornata
            std::string st2 = c.saveState();
            PluginCore d("AU");
            CHECK(d.loadState(st2), "%s: stato nuovo non letto", k.name);
            double maxp = 0;
            for (size_t i = 0; i < PluginCore::paramCount(); ++i) maxp = std::max(maxp, std::fabs(d.param(i) - c.param(i)));
            CHECK(maxp < 1e-9, "%s: parametri diversi dopo salva/riapri (%.3g)", k.name, maxp);
            std::printf("%s: %d parametri 1.5.0 ripristinati, %d nuovi, audio %s (%.1f dBFS)\n", k.name, restored, added,
                        db < -120 ? "identico" : "DIVERSO", db);
        }
    }
    std::printf("\n%s: %d prove, %d fallite\n", failures ? "FALLITO" : "PASS", checks, failures);
    return failures ? 1 : 0;
}
