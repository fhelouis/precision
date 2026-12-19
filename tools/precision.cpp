#include <algorithm>
#include <chrono>
// FCP PRECISION - riga di comando: analisi e mastering di file WAV.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "precision/Analysis.h"
#include "precision/Chain.h"
#include "precision/Classifier.h"
#include "precision/Dsp.h"
#include <cmath>
#include "precision/Json.h"
#include "precision/Learn.h"
#include "precision/Multi.h"
#include "precision/Optimize.h"
#include "precision/Separate.h"
#include "precision/Spectrum.h"

using namespace precision;

static const char* kVersion = "1.6.2";

static void usage() {
    std::printf(
        "FCP PRECISION %s - mastering\n\n"
        "  precision analyze BRANO.wav [--json FILE]\n"
        "  precision master BRANO.wav USCITA.wav [opzioni]\n"
        "  precision classify BRANO.wav [--top N]   riconoscimento dei suoni (YAMNet, 521 classi)\n"
        "  precision separate MIX.wav VOCE.wav [--rest RESTO.wav] [--shifts N] [--threads N] [--bits 16|24|32]\n"
        "                              voce isolata con HTDemucs (Meta, MIT); --rest: mix meno voce\n"
        "  precision params            tabella dei parametri (JSON)\n"
        "  precision features BRANO    descrittore usato dall'apprendimento (JSON)\n"
        "  precision learn MODELLO.json --list ELENCO.tsv\n"
        "                              addestra il modello dai master: righe \"ref<TAB>master\" o \"pair<TAB>mix<TAB>master\"\n"
        "                              (genere: colonna finale facoltativa, altrimenti riconosciuto con YAMNet)\n"
        "  precision match A B         somiglianza di contenuto fra due file (0..1): stesso brano?\n"
        "  precision sibilance FILE [--vocal VOCE.wav] [--ref INGRESSO.wav] [--events N] [--deess v2|v3 [--set id=v]]\n"
        "                              sibilanti: prominenza (5-11k / 1-4k, p95 - mediana), eventi \"s\";\n"
        "                              con --ref (FILE = elaborato, INGRESSO = originale allineato): riduzione delle \"s\",\n"
        "                              effetto sugli acuti fuori dalle \"s\" e misure di artefatti del de-esser;\n"
        "                              --deess: elabora FILE col solo de-esser v2 o v3 e misura anche la curva della riduzione\n\n"
        "Opzioni di master:\n"
        "  --mode auto|manual    auto (predefinito): analisi e impostazioni automatiche\n"
        "                        manual: usa solo i parametri dati con --params/--set\n"
        "  --style GENERE        auto | neutral | rap | electronic | ambient | classical (predefinito neutral)\n"
        "  --target LUFS         loudness obiettivo in auto (predefinito: quello del genere)\n"
        "  --ceiling DBTP        tetto del limitatore (predefinito -1)\n"
        "  --reference RIF.wav   in auto: copia bilanciamento, ampiezza e loudness del riferimento\n"
        "                        (con --target esplicito il loudness resta quello dato)\n"
        "  --params FILE.json    parametri di partenza (oggetto JSON piatto)\n"
        "  --set id=valore       cambia un parametro (ripetibile; in auto vale dopo l'automatico)\n"
        "  --bits 16|24|32       profondità d'uscita (predefinito 24; 32 = float); dither TPDF su 16/24\n"
        "  --no-dither           senza dither\n"
        "  --noise-shaping       dither con noise shaping (16/24 bit)\n"
        "  --rate HZ             frequenza d'uscita (conversione sinc di tutti i canali; predefinito: quella del brano)\n"
        "  --json FILE           resoconto: parametri, analisi prima e dopo, note\n"
        "  --model FILE.json     modello appreso (predefinito: master-model.json in models/)\n"
        "  --no-ml               senza l'ottimizzazione con il modello appreso\n"
        "  --no-sep              protezione della voce senza la voce isolata (Demucs)\n"
        "  --evals N             prove dell'ottimizzatore (predefinito 256)\n"
        "  --ml-version 1.5|1.6  algoritmi di machine learning (predefinito 1.6, o PRECISION_ML_VERSION)\n"
        "  --excerpt SEC         durata degli estratti dell'ottimizzatore (predefinito 16)\n"
        "  --layout FORMATO      formato dei canali se il file non lo dice: mono stereo quad 5.1 7.1 7.1.4\n"
        "                        (predefinito: dalla maschera WAV o dal numero di canali, ordine di VIXER)\n\n"
        "Multicanale (1.6): mono, quad, 5.1, 7.1, 7.1.4. Una catena per coppia simmetrica, il centro in mono,\n"
        "l'LFE solo trim e limiter (mcLfe=1: catena completa), limiter true peak collegato su tutti i canali.\n"
        "In auto le impostazioni vengono decise sulla coppia frontale L/R e applicate a tutte le coppie.\n"
        "Uscita solo WAV: mono a 1 canale, stereo, multicanale WAVE_FORMAT_EXTENSIBLE con la maschera del formato\n"
        "(quad 0x33, 5.1 0x3F, 7.1 0x63F, 7.1.4 0x2D63F). Anelli hexa/octo e Ambisonics vengono rifiutati.\n\n"
        "Altri comandi:\n"
        "  precision describe BRANO [--mix MIX] [--sep]   descrittore della produzione (JSON)\n"
        "  precision genre BRANO [--start S] [--dur D] [--ml-version V]   genere stimato (JSON)\n",
        kVersion);
}

static void printAnalysis(const char* title, const Analysis& a) {
    std::printf("%s\n", title);
    std::printf("  durata            %.1f s a %.0f Hz\n", a.seconds, a.sampleRate);
    std::printf("  loudness integr.  %.1f LUFS   (max breve %.1f LUFS)\n", a.integrated, a.shortTermMax);
    std::printf("  range (LRA)       %.1f LU\n", a.lra);
    std::printf("  true peak         %.2f dBTP   (picco campione %.2f dBFS)\n", a.truePeak, a.samplePeak);
    std::printf("  dinamica (PLR)    %.1f dB\n", a.plr);
    std::printf("  correlazione      %.2f   laterale/centrale %.1f dB\n", a.correlation, a.sideToMid);
    std::printf("  bilanciamento    ");
    for (int b = 0; b < kBalanceBands; ++b) std::printf(" %s %+.1f", kBalanceNames[b], a.balance[b]);
    std::printf(" dB\n");
}

// 1.6: formato dei canali e misure per canale (BS.1770-4 multicanale, LFE escluso)
static void printMulti(const char* title, const MultiMeasure& m) {
    const ChannelLayout& lay = channelLayout(m.format);
    std::printf("%s\n", title);
    std::printf("  formato           %s, %d canali (%s)\n", lay.key[0] ? lay.key : "?", m.channels, lay.order);
    if (m.channels > 2)
        std::printf("  loudness BS.1770  %.1f LUFS multicanale (pesi del formato, LFE escluso)   LRA %.1f LU   true peak %.2f dBTP\n",
                    m.integrated, m.lra, m.truePeakDb);
    for (size_t c = 0; c < m.perChannel.size(); ++c) {
        const ChannelStats& x = m.perChannel[c];
        const char* nm = (lay.n == m.channels && lay.role[c] != ChannelRole::Other) ? roleName(lay.role[c]) : "";
        std::printf("  %2zu %-4s  picco %7.2f dBFS  true peak %7.2f dBTP  loudness %6.1f LUFS\n", c + 1, nm, x.samplePeakDb, x.truePeakDb, x.integrated);
    }
}

static bool readFile(const std::string& path, std::string& out) {
    std::ifstream f(path);
    if (!f) return false;
    std::stringstream ss;
    ss << f.rdbuf();
    out = ss.str();
    return true;
}

static bool writeFile(const std::string& path, const std::string& s) {
    std::ofstream f(path);
    f << s;
    return bool(f);
}

static int fail(const std::string& msg) {
    std::fprintf(stderr, "precision: %s\n", msg.c_str());
    return 1;
}

// Somiglianza di contenuto (0..1): inviluppi a 4 bande ogni 50 ms, correlazione normalizzata massima su +-20 s di scarto.
// Mix e master dello stesso brano danno > 0,8; brani diversi restano bassi.
static std::vector<std::vector<double>> envelopes(const AudioBuffer& a) {
    const double fs = a.sampleRate, edges[5] = {40, 200, 1000, 4000, 12000};
    const size_t hop = size_t(0.05 * fs);
    std::vector<std::vector<double>> e(4);
    for (int b = 0; b < 4; ++b) {
        LR4 hp, lp;
        hp.setHighpass(fs, edges[b]); lp.setLowpass(fs, std::min(edges[b + 1], 0.45 * fs));
        double acc = 0;
        for (size_t i = 0; i < a.frames(); ++i) {
            double x = lp.process(hp.process(0.5 * (a.l[i] + a.r[i])));
            acc += x * x;
            if ((i + 1) % hop == 0) { e[size_t(b)].push_back(std::log10(acc / double(hop) + 1e-10)); acc = 0; }
        }
        // differenza prima: conta come cambia il suono, non il livello (il master e' piu' forte)
        for (size_t k = e[size_t(b)].size(); k-- > 1;) e[size_t(b)][k] -= e[size_t(b)][k - 1];
        if (!e[size_t(b)].empty()) e[size_t(b)][0] = 0;
    }
    return e;
}
static double contentMatch(const AudioBuffer& a, const AudioBuffer& b, double* lagSec = nullptr) {
    auto ea = envelopes(a), eb = envelopes(b);
    int maxLag = 400, best = 0;
    double bestC = -1;
    for (int lag = -maxLag; lag <= maxLag; ++lag) {
        double num = 0, da = 0, db = 0;
        for (int k = 0; k < 4; ++k) {
            const auto& x = ea[size_t(k)];
            const auto& y = eb[size_t(k)];
            for (size_t i = 0; i < x.size(); ++i) {
                long j = long(i) + lag;
                if (j < 0 || j >= long(y.size())) continue;
                num += x[i] * y[size_t(j)]; da += x[i] * x[i]; db += y[size_t(j)] * y[size_t(j)];
            }
        }
        double c = (da > 0 && db > 0) ? num / std::sqrt(da * db) : 0;
        if (c > bestC) { bestC = c; best = lag; }
    }
    if (lagSec) *lagSec = best * 0.05;
    return std::max(0.0, bestC);
}

static Style styleOf(const AudioBuffer& a, const Yamnet* net, const std::string& given, int mlVersion = 0) {
    if (!given.empty()) { Style s = styleFromKey(given); if (s != Style::Auto) return s; }
    Analysis an = analyze(a);
    return guessStyle(a, an, net, mlVersion).style;
}

// 1.6 ML: cache delle misure di learn (variabile PRECISION_LEARN_CACHE = cartella), per la validazione leave-one-out:
// chiave = riga dell'elenco + dimensione e data dei file + versione del riconoscimento
static std::string learnCacheFile(const std::string& line, int mlVersion) {
    const char* dir = std::getenv("PRECISION_LEARN_CACHE");
    if (!dir || !*dir) return "";
    std::string key = line + "|" + std::to_string(mlVersion);
    std::stringstream ss(line);
    std::string cell;
    while (std::getline(ss, cell, '\t')) {
        std::ifstream f(cell, std::ios::binary | std::ios::ate);
        if (f) key += "|" + std::to_string(static_cast<long long>(f.tellg()));
    }
    unsigned long long h = 1469598103934665603ull;
    for (unsigned char c : key) { h ^= c; h *= 1099511628211ull; }
    char b[40];
    std::snprintf(b, sizeof b, "/learn-%016llx.txt", h);
    return std::string(dir) + b;
}

static int learnCmd(int argc, char** argv) {
    if (argc < 3) return fail("learn vuole il file del modello da scrivere");
    std::string out = argv[2], list;
    int mlVer = 0;
    for (int i = 3; i + 1 < argc; ++i) {
        if (!std::strcmp(argv[i], "--list")) list = argv[i + 1];
        else if (!std::strcmp(argv[i], "--ml-version")) mlVer = mlVersionFromString(argv[i + 1]);
    }
    if (!mlVer) mlVer = mlVersionDefault();
    std::string text, err;
    if (list.empty() || !readFile(list, text)) return fail("learn: elenco --list non leggibile");
    Yamnet net;
    const Yamnet* np = nullptr;
    std::string ym = findYamnetModel(argv[0]);
    if (!ym.empty() && net.load(ym, err)) np = &net;
    std::vector<TrainingItem> items;
    std::istringstream ls(text);
    std::string line;
    int n = 0;
    while (std::getline(ls, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::vector<std::string> c;
        std::stringstream ss(line);
        std::string cell;
        while (std::getline(ss, cell, '\t')) c.push_back(cell);
        TrainingItem it;
        AudioBuffer ma, mi;
        std::string genre;
        ++n;
        const std::string cf = learnCacheFile(line, mlVer);
        if (!cf.empty()) {  // 1.6 ML: misure gia' calcolate
            std::ifstream f(cf);
            int hm = 0, sv = 0;
            if (f && std::getline(f, it.name) && (f >> hm >> sv)) {
                it.hasMix = hm != 0; it.style = Style(sv); it.master.valid = true; it.mix.valid = it.hasMix;
                for (int i = 0; i < kFeatCount; ++i) f >> it.master.v[i];
                for (int i = 0; i < kFeatCount; ++i) f >> it.mix.v[i];
                if (f) { items.push_back(std::move(it)); continue; }
            }
            it = TrainingItem();
        }
        if (c.size() >= 2 && c[0] == "ref") {
            if (c.size() >= 3) genre = c[2];
            if (!readAudio(c[1], ma, err)) { std::fprintf(stderr, "  skip %s\n", err.c_str()); continue; }
            it.name = c[1];
        } else if (c.size() >= 3 && c[0] == "pair") {
            if (c.size() >= 4) genre = c[3];
            if (!readAudio(c[1], mi, err) || !readAudio(c[2], ma, err)) { std::fprintf(stderr, "  skip %s\n", err.c_str()); continue; }
            double lag = 0, sim = contentMatch(mi, ma, &lag);
            if (sim < 0.6) {
                std::fprintf(stderr, "  [%d] pair skipped: %s / %s are not the same song (match %.2f)\n", n, c[1].c_str(), c[2].c_str(), sim);
                // il master resta utile come riferimento
            } else {
                it.hasMix = true;
                it.mix = extractFeatures(mi);
            }
            it.name = c[2];
        } else continue;
        it.master = extractFeatures(ma);
        if (!it.master.valid) { std::fprintf(stderr, "  [%d] skip (silent or short): %s\n", n, it.name.c_str()); continue; }
        it.style = styleOf(it.hasMix ? mi : ma, np, genre, mlVer);
        if (!cf.empty()) {
            std::ofstream f(cf);
            f << it.name << "\n" << (it.hasMix ? 1 : 0) << " " << int(it.style) << "\n";
            for (int i = 0; i < kFeatCount; ++i) f << it.master.v[i] << " ";
            f << "\n";
            for (int i = 0; i < kFeatCount; ++i) f << it.mix.v[i] << " ";
            f << "\n";
        }
        std::fprintf(stderr, "  [%d] %-5s %-11s I %.1f LUFS PLR %.1f  %s\n", n, it.hasMix ? "pair" : "ref", styleKey(it.style),
                     it.master.v[kFiIntegrated], it.master.v[kFiPlr], it.name.c_str());
        items.push_back(std::move(it));
    }
    std::vector<std::string> rep;
    MasterModel m = trainModel(items, &rep);
    for (const auto& r : rep) std::printf("%s\n", r.c_str());
    if (!m.loaded) return fail("nessun master valido: modello non scritto");
    if (!writeFile(out, m.toJson())) return fail("impossibile scrivere " + out);
    std::printf("Scritto %s\n", out.c_str());
    return 0;
}

// ---------- 1.6: misura delle sibilanti e degli artefatti del de-esser (precision sibilance) ----------
namespace sib {

// energia per frame (somma dei quadrati / campioni) del Mid filtrato in [lo, hi] (2° ordine per lato; hi <= 0: solo passa-alto)
static std::vector<double> bandFrames(const AudioBuffer& a, double lo, double hi, size_t hop) {
    Biquad h1, h2, l1, l2;
    const double fs = a.sampleRate;
    h1.setHighpass(fs, lo, M_SQRT1_2); h2.copyCoefs(h1);
    if (hi > 0) { l1.setLowpass(fs, std::min(hi, 0.45 * fs), M_SQRT1_2); l2.copyCoefs(l1); }
    std::vector<double> e(a.frames() / hop, 0.0);
    for (size_t i = 0; i < e.size() * hop; ++i) {
        double y = h2.process(h1.process(0.5 * (a.l[i] + a.r[i])));
        if (hi > 0) y = l2.process(l1.process(y));
        e[i / hop] += y * y / double(hop);
    }
    return e;
}
static double db(double e) { return 10 * std::log10(e + 1e-20); }
static double pct(std::vector<double> v, double q) {
    if (v.empty()) return NAN;
    std::sort(v.begin(), v.end());
    return v[std::min(v.size() - 1, size_t(q * double(v.size() - 1) + 0.5))];
}
struct Event { size_t a, b; double prom = 0, lvl = -200, red = NAN; };

// prominenza "da master" (la misura usata per i master rap di riferimento): frame da 20 ms del Mid, 5-11k contro 1-4k
static void prominence(const AudioBuffer& a, double& p50, double& p95) {
    size_t hop = size_t(0.02 * a.sampleRate);
    auto s = bandFrames(a, 5000, 11000, hop), v = bandFrames(a, 1000, 4000, hop);
    std::vector<double> r;
    for (size_t i = 0; i < s.size(); ++i) if (v[i] > 1e-9) r.push_back(db(s[i]) - db(v[i]));
    p50 = pct(r, 0.5);
    p95 = pct(r, 0.95);
}

// eventi "s" da frame di 5 ms: sulla voce isolata (rapporto > +3 dB e banda entro 40 dB dal massimo) oppure sul mix
// (rapporto 10 dB sopra la mediana); buchi < 15 ms uniti; tenuti gli eventi da 30 a 400 ms
static std::vector<Event> events(const AudioBuffer& a, bool isVocal) {
    size_t hop = size_t(0.005 * a.sampleRate);
    auto s = bandFrames(a, 4500, 11000, hop), v = bandFrames(a, 1000, 4000, hop);
    std::vector<double> r(s.size());
    double mx = -200;
    for (size_t i = 0; i < s.size(); ++i) { r[i] = db(s[i]) - db(v[i]); mx = std::max(mx, db(s[i])); }
    double thr = isVocal ? 3.0 : pct(r, 0.5) + 10;
    std::vector<char> on(s.size());
    for (size_t i = 0; i < s.size(); ++i) on[i] = r[i] > thr && db(s[i]) > mx - 40;
    std::vector<Event> ev;
    for (size_t i = 0; i < on.size();) {
        if (!on[i]) { ++i; continue; }
        size_t j = i, gap = 0, last = i;
        while (j < on.size() && gap <= 3) { if (on[j]) { last = j; gap = 0; } else ++gap; ++j; }
        size_t len = last + 1 - i;
        if (len >= 6 && len <= 80) ev.push_back({i * hop, (last + 1) * hop});
        i = last + 1;
    }
    return ev;
}

// solo il de-esser (gli altri moduli fuori), latenza compensata; curva della riduzione ogni 16 campioni (dB)
static AudioBuffer deessOnly(const AudioBuffer& in, const Params& p0, std::vector<double>& curve) {
    Params p = p0;
    p.eqOn = p.compOn = p.widthOn = p.limiterOn = p.msOn = 0;
    p.deessOn = 1;
    Chain c;
    c.setMonitorSolo(false);
    c.prepare(in.sampleRate);
    c.setParams(p);
    const size_t n = in.frames(), lat = size_t(c.latency()), blk = 16;
    AudioBuffer out;
    out.sampleRate = in.sampleRate;
    out.l.assign(n, 0.0f);
    out.r.assign(n, 0.0f);
    float bl[16], br[16];
    for (size_t pos = 0; pos < n + lat; pos += blk) {
        size_t len = std::min(blk, n + lat - pos);
        for (size_t i = 0; i < len; ++i) { size_t k = pos + i; bl[i] = k < n ? in.l[k] : 0.0f; br[i] = k < n ? in.r[k] : 0.0f; }
        c.process(bl, br, int(len));
        curve.push_back(c.meters().deessDb);
        for (size_t i = 0; i < len; ++i) { size_t k = pos + i; if (k >= lat && k - lat < n) { out.l[k - lat] = bl[i]; out.r[k - lat] = br[i]; } }
    }
    return out;
}

static int run(int argc, char** argv) {
    std::string vocal, refPath, err, algo;
    std::vector<std::string> sets;
    int show = 12;
    for (int i = 3; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--vocal") && i + 1 < argc) vocal = argv[++i];
        else if (!std::strcmp(argv[i], "--ref") && i + 1 < argc) refPath = argv[++i];
        else if (!std::strcmp(argv[i], "--events") && i + 1 < argc) show = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--deess") && i + 1 < argc) algo = argv[++i];
        else if (!std::strcmp(argv[i], "--set") && i + 1 < argc) sets.push_back(argv[++i]);
        else { std::fprintf(stderr, "precision: opzione sconosciuta %s\n", argv[i]); return 1; }
    }
    AudioBuffer x, v, in;
    if (argc < 3 || !readAudio(argv[2], x, err)) { std::fprintf(stderr, "precision: %s\n", err.empty() ? "sibilance FILE" : err.c_str()); return 1; }
    if (!vocal.empty() && !readAudio(vocal, v, err)) { std::fprintf(stderr, "precision: %s\n", err.c_str()); return 1; }
    if (!refPath.empty() && !readAudio(refPath, in, err)) { std::fprintf(stderr, "precision: %s\n", err.c_str()); return 1; }
    std::vector<double> curve;
    if (!algo.empty()) {  // --deess v2|v3: FILE diventa l'ingresso, l'uscita e' FILE col solo de-esser
        if (algo != "v2" && algo != "v3") { std::fprintf(stderr, "precision: --deess vuole v2 o v3\n"); return 1; }
        Params p;
        p.deessAlgo = algo == "v3" ? 1 : 0;
        for (const auto& st : sets) {
            size_t eq = st.find('=');
            if (eq == std::string::npos || !setParam(p, st.substr(0, eq), std::atof(st.c_str() + eq + 1))) {
                std::fprintf(stderr, "precision: parametro non valido %s\n", st.c_str());
                return 1;
            }
        }
        in = x;
        if (std::fabs(p.inputGain) > 1e-9) {  // il guadagno d'ingresso vale anche per il confronto
            const float g = float(dbToLin(p.inputGain));
            for (auto& q : in.l) q *= g;
            for (auto& q : in.r) q *= g;
            p.inputGain = 0;
        }
        x = deessOnly(in, p, curve);
        std::printf("de-esser %s da solo su %s\n", algo.c_str(), argv[2]);
    }
    const double fs = x.sampleRate;
    double p50, p95;
    prominence(x, p50, p95);
    std::printf("%s\n  prominenza delle sibilanti (Mid, 20 ms, 5-11k / 1-4k): mediana %.1f dB, p95 %.1f dB, p95 - mediana %.1f dB"
                " (master rap italiani di riferimento: 11,7-14,5)\n", argv[2], p50, p95, p95 - p50);
    if (!in.l.empty()) {
        double q50, q95;
        prominence(in, q50, q95);
        std::printf("  ingresso: mediana %.1f dB, p95 %.1f dB, p95 - mediana %.1f dB\n", q50, q95, q95 - q50);
    }
    if (!v.l.empty()) {
        double v50, v95;
        prominence(v, v50, v95);
        std::printf("  voce isolata: mediana %.1f dB, p95 %.1f dB, p95 - mediana %.1f dB\n", v50, v95, v95 - v50);
    }
    const AudioBuffer& base = in.l.empty() ? x : in;  // gli eventi si cercano sull'originale (o sulla voce)
    const AudioBuffer& src = v.l.empty() ? base : v;
    std::vector<Event> ev = events(src, !v.l.empty());
    // livello di ogni evento nel mix (originale se c'e'); prominenza = "s" contro le vocali vicine (massimo 1-4k a 5 ms
    // entro 150 ms), misurata sulla voce isolata se c'e'
    size_t h5 = size_t(0.005 * fs);
    auto bs = bandFrames(base, 4500, 11000, h5);
    auto vs = bandFrames(src, 4500, 11000, h5), vv = bandFrames(src, 1000, 4000, h5);
    for (auto& e : ev) {
        double es = 0, ss = 0, vmax = 0;
        size_t a = e.a / h5, b = std::min(bs.size(), e.b / h5);
        for (size_t k = a; k < b; ++k) { es += bs[k]; ss += vs[k]; }
        for (size_t k = a > 30 ? a - 30 : 0; k < std::min(vv.size(), b + 30); ++k) vmax = std::max(vmax, vv[k]);
        e.lvl = db(es / double(std::max<size_t>(1, b - a)));
        e.prom = db(ss / double(std::max<size_t>(1, b - a))) - db(vmax);
    }
    std::vector<double> proms;
    for (auto& e : ev) proms.push_back(e.prom);
    double harshThr = pct(proms, 0.75);
    std::printf("  eventi \"s\": %zu (%s); prominenza (\"s\" contro le vocali vicine): mediana %.1f dB, p75 %.1f dB\n", ev.size(),
                v.l.empty() ? "dal mix" : "dalla voce isolata", pct(proms, 0.5), harshThr);
    // con l'ingresso: effetto dell'elaborazione
    std::vector<double> dAll, dHarsh, dSoft, dOnset, fluxR, flatD;
    if (!in.l.empty()) {
        size_t n = std::min(x.frames(), in.frames());
        size_t h1 = std::max<size_t>(1, size_t(0.001 * fs));
        auto so = bandFrames(x, 4500, 11000, h1), si = bandFrames(in, 4500, 11000, h1);
        n = std::min(n / h1, std::min(so.size(), si.size()));
        // FFT per flusso e piattezza nella banda
        const int N = 512, H = 128;
        Fft fft(N);
        std::vector<double> win(N);
        for (int i = 0; i < N; ++i) win[i] = 0.5 - 0.5 * std::cos(2 * kPi * i / N);
        int b0 = int(4500.0 * N / fs), b1 = std::min(N / 2 - 1, int(11000.0 * N / fs));
        auto spec = [&](const AudioBuffer& a, size_t st, std::vector<double>& pw) {
            std::vector<std::complex<double>> buf(N);
            for (int i = 0; i < N; ++i) { size_t k = st + size_t(i); double m = k < a.frames() ? 0.5 * (a.l[k] + a.r[k]) : 0; buf[size_t(i)] = m * win[size_t(i)]; }
            fft.transform(buf.data());
            pw.resize(size_t(b1 - b0 + 1));
            for (int b = b0; b <= b1; ++b) pw[size_t(b - b0)] = std::norm(buf[size_t(b)]);
        };
        auto fluxFlat = [&](const AudioBuffer& a, size_t s0, size_t s1, double& flux, double& flat) {
            std::vector<double> prev, cur;
            double fsum = 0, esum = 0, flsum = 0; int nf = 0;
            for (size_t st = s0; st + N <= s1; st += H) {
                spec(a, st, cur);
                double gm = 0, am = 0;
                for (double c : cur) { gm += std::log(c + 1e-20); am += c; }
                flsum += std::exp(gm / double(cur.size())) / (am / double(cur.size()) + 1e-30);
                if (!prev.empty()) for (size_t b = 0; b < cur.size(); ++b) { double d = std::sqrt(cur[b]) - std::sqrt(prev[b]); if (d > 0) fsum += d; esum += std::sqrt(cur[b]); }
                prev = cur; ++nf;
            }
            flux = esum > 0 ? fsum / esum : NAN;
            flat = nf ? flsum / nf : NAN;
        };
        for (auto& e : ev) {
            size_t a = e.a / h1, b = std::min(n, e.b / h1);
            if (b <= a + 10) continue;
            double eo = 0, ei = 0, oo = 0, oi = 0;
            for (size_t k = a; k < b; ++k) { eo += so[k]; ei += si[k]; }
            for (size_t k = a; k < std::min(b, a + 5); ++k) { oo += so[k]; oi += si[k]; }
            double d = db(eo) - db(ei);
            e.red = d;
            dAll.push_back(d);
            if (e.prom >= harshThr) dHarsh.push_back(d);
            if (e.prom <= pct(proms, 0.5)) dSoft.push_back(d);
            dOnset.push_back(db(oo) - db(oi) - d);  // > 0: l'attacco passa piu' forte del corpo della "s"
            double fo, fi, lo, li;
            fluxFlat(x, e.a, std::min(x.frames(), e.b + 2400), fo, lo);
            fluxFlat(in, e.a, std::min(in.frames(), e.b + 2400), fi, li);
            if (std::isfinite(fo) && std::isfinite(fi) && fi > 0) fluxR.push_back(fo / fi);
            if (std::isfinite(lo) && std::isfinite(li)) flatD.push_back(lo - li);
        }
        // acuti fuori dalle "s" (hi-hat, piatti, aria): frame lontani almeno 60 ms da ogni evento
        std::vector<char> near(n, 0);
        for (auto& e : ev) for (size_t k = e.a / h1 > 60 ? e.a / h1 - 60 : 0; k < std::min(n, e.b / h1 + 60); ++k) near[k] = 1;
        auto off = [&](double lo, double hi) {
            auto o = bandFrames(x, lo, hi, h1), i2 = bandFrames(in, lo, hi, h1);
            double eo = 0, ei = 0;
            for (size_t k = 0; k < std::min({n, o.size(), i2.size()}); ++k) if (!near[k]) { eo += o[k]; ei += i2[k]; }
            return db(eo) - db(ei);
        };
        auto mean = [](const std::vector<double>& u) { double s = 0; for (double q : u) s += q; return u.empty() ? NAN : s / double(u.size()); };
        std::printf("  effetto (FILE contro --ref):\n");
        std::printf("    riduzione nelle \"s\": media %.2f dB, \"s\" dure (prominenza >= p75) %.2f dB, \"s\" normali (<= mediana) %.2f dB,"
                    " la riduzione piu' forte %.2f dB\n",
                    mean(dAll), mean(dHarsh), mean(dSoft), dAll.empty() ? NAN : *std::min_element(dAll.begin(), dAll.end()));
        std::printf("    acuti fuori dalle \"s\": 4,5-11k %+.2f dB, aria 11-16k %+.2f dB, 5-16k %+.2f dB\n", off(4500, 11000), off(11000, 16000), off(5000, 16000));
        std::printf("    attacco delle \"s\" (primi 5 ms) rispetto al corpo: %+.2f dB (> 0: l'attacco sfugge)\n", mean(dOnset));
        std::printf("    flusso spettrale nella banda (uscita/ingresso) %.3f, piattezza nelle \"s\" (uscita - ingresso) %+.4f"
                    " (< 0: piu' tonale / metallico)\n", mean(fluxR), mean(flatD));
        if (curve.size() > 64) {
            // curva vera della riduzione (16 campioni): velocita' massima e parte "a scalini" (sopra ~50 Hz di modulazione)
            const double dt = 16000.0 / fs;  // ms per passo
            const int w = std::max(1, int(std::lround(10.0 / dt)));  // media mobile di ~20 ms
            std::vector<double> sl, hf;
            double act = 0, hfe = 0;
            int nact = 0;
            for (size_t k = size_t(w); k + size_t(w) < curve.size(); ++k) {
                double d = std::fabs(curve[k] - curve[k - 1]) / dt;
                double m = 0;
                for (size_t j = k - size_t(w); j <= k + size_t(w); ++j) m += curve[j];
                m /= double(2 * w + 1);
                if (curve[k] > 0.05 || m > 0.05) { sl.push_back(d); hfe += (curve[k] - m) * (curve[k] - m); act += curve[k]; ++nact; }
            }
            std::printf("    curva della riduzione: attiva %.1f s, riduzione media quando attiva %.2f dB, velocita' p99 %.3f dB/ms,"
                        " massima %.3f dB/ms, parte a scalini (rms sopra ~50 Hz) %.4f dB\n",
                        nact * dt / 1000, nact ? act / nact : 0.0, pct(sl, 0.99), sl.empty() ? 0.0 : *std::max_element(sl.begin(), sl.end()),
                        nact ? std::sqrt(hfe / nact) : 0.0);
        }
    }
    // elenco degli eventi piu' prominenti
    std::vector<size_t> idx(ev.size());
    for (size_t i = 0; i < idx.size(); ++i) idx[i] = i;
    std::sort(idx.begin(), idx.end(), [&](size_t a, size_t b) { return ev[a].prom > ev[b].prom; });
    if (show > 0 && !ev.empty()) {
        std::printf("  \"s\" piu' prominenti:\n     tempo   durata  livello  prominenza%s\n", in.l.empty() ? "" : "  riduzione");
        for (size_t i = 0; i < std::min(idx.size(), size_t(show)); ++i) {
            const Event& e = ev[idx[i]];
            std::printf("    %7.2f s  %4.0f ms  %6.1f  %6.1f dB", double(e.a) / fs, 1000.0 * double(e.b - e.a) / fs, e.lvl, e.prom);
            if (std::isfinite(e.red)) std::printf("   %6.2f dB", e.red);
            std::printf("\n");
        }
    }
    return 0;
}

}  // namespace sib

int main(int argc, char** argv) {
    if (argc < 2 || !std::strcmp(argv[1], "-h") || !std::strcmp(argv[1], "--help")) { usage(); return argc < 2; }
    std::string cmd = argv[1];
    if (cmd == "--version") { std::printf("%s\n", kVersion); return 0; }
    if (cmd == "params") { std::printf("%s", paramTableJson().c_str()); return 0; }
    if (cmd == "learn") return learnCmd(argc, argv);
    if (cmd == "sibilance") return sib::run(argc, argv);
    if (cmd == "features" || cmd == "match") {
        std::string err;
        AudioBuffer a, b;
        if (argc < 3 || !readAudio(argv[2], a, err)) return fail(err.empty() ? "manca il file" : err);
        if (cmd == "features") {
            Features f = extractFeatures(a);
            for (int i = 0; i < kFeatCount; ++i) std::printf("%-16s %8.2f\n", featName(i), f.v[i]);
            return f.valid ? 0 : 1;
        }
        if (argc < 4 || !readAudio(argv[3], b, err)) return fail(err.empty() ? "manca il secondo file" : err);
        double lag = 0, c = contentMatch(a, b, &lag);
        std::printf("%.3f (scarto %.2f s)\n", c, lag);
        return 0;
    }
    if (cmd == "sections") {
        // guadagno applicato dal master a ogni sezione (finestre di 3 s): un master non deve cambiare i rapporti fra le sezioni
        std::string err;
        AudioBuffer a, b;
        if (argc < 4 || !readAudio(argv[2], a, err) || !readAudio(argv[3], b, err)) return fail(err.empty() ? "sections MIX MASTER" : err);
        LoudnessCurve ca = loudnessCurve(a, 1.0), cb = loudnessCurve(b, 1.0);
        // livello dei bassi (<120 Hz) del mix in finestre da 3 s
        std::vector<double> bass;
        {
            Biquad f1, f2;
            f1.setLowpass(a.sampleRate, 120, M_SQRT1_2); f2.setLowpass(a.sampleRate, 120, M_SQRT1_2);
            size_t n = a.frames(), hop = size_t(a.sampleRate), win = 3 * hop;
            std::vector<double> e(n);
            for (size_t i = 0; i < n; ++i) {
                double m = 0.5 * (a.l[i] + a.r[i]);
                double y = f2.process(f1.process(m));
                e[i] = y * y;
            }
            for (size_t i = 0; i < ca.shortTerm.size(); ++i) {
                size_t end = std::min(n, (i + 1) * hop), st = end > win ? end - win : 0;
                double s = 0; for (size_t k = st; k < end; ++k) s += e[k];
                bass.push_back(10 * std::log10(s / double(std::max<size_t>(1, end - st)) + 1e-12));
            }
        }
        // livello della banda della voce (300 Hz - 4 kHz, centrale) di mix e master
        auto band = [](const AudioBuffer& x, size_t count) {
            Biquad h1, h2, l1, l2;
            h1.setHighpass(x.sampleRate, 300, M_SQRT1_2); h2.setHighpass(x.sampleRate, 300, M_SQRT1_2);
            l1.setLowpass(x.sampleRate, 4000, M_SQRT1_2); l2.setLowpass(x.sampleRate, 4000, M_SQRT1_2);
            size_t n = x.frames(), hop = size_t(x.sampleRate), win = 3 * hop;
            std::vector<double> e(n), out;
            for (size_t i = 0; i < n; ++i) { double y = l2.process(l1.process(h2.process(h1.process(0.5 * (x.l[i] + x.r[i]))))); e[i] = y * y; }
            for (size_t i = 0; i < count; ++i) {
                size_t end = std::min(n, (i + 1) * hop), st = end > win ? end - win : 0;
                double s = 0; for (size_t k = st; k < end; ++k) s += e[k];
                out.push_back(10 * std::log10(s / double(std::max<size_t>(1, end - st)) + 1e-12));
            }
            return out;
        };
        size_t n = std::min(ca.shortTerm.size(), cb.shortTerm.size());
        std::vector<double> va = band(a, n), vb = band(b, n), vg;
        std::vector<double> g, bl, lv;
        std::printf("   t    mix    master  guad.  bassi(rel)\n");
        double maxIn = -99;
        for (size_t i = 0; i < n; ++i) maxIn = std::max(maxIn, double(ca.shortTerm[i]));
        for (size_t i = 2; i < n; ++i) {
            double x = ca.shortTerm[i], y = cb.shortTerm[i];
            if (x < maxIn - 20) continue;
            double rb = bass[i] - x;
            g.push_back(y - x); bl.push_back(rb); lv.push_back(x); vg.push_back(vb[i] - va[i]);
            std::printf("%4zu  %6.1f  %6.1f  %5.1f  %6.1f  voce %5.1f\n", i, x, y, y - x, rb, vb[i] - va[i]);
        }
        auto corr = [](const std::vector<double>& u, const std::vector<double>& v) {
            double mu = 0, mv = 0; for (size_t i = 0; i < u.size(); ++i) { mu += u[i]; mv += v[i]; }
            mu /= u.size(); mv /= v.size();
            double su = 0, sv = 0, c = 0;
            for (size_t i = 0; i < u.size(); ++i) { c += (u[i] - mu) * (v[i] - mv); su += (u[i] - mu) * (u[i] - mu); sv += (v[i] - mv) * (v[i] - mv); }
            return c / std::sqrt(su * sv + 1e-12);
        };
        std::vector<double> gs = g; std::sort(gs.begin(), gs.end());
        if (gs.size() > 10)
            std::printf("guadagno per sezione: min %.1f  p10 %.1f  mediana %.1f  p90 %.1f  max %.1f dB (escursione p10-p90 %.1f dB)\n"
                        "correlazione guadagno/bassi %.2f, guadagno/livello %.2f\n",
                        gs.front(), gs[gs.size() / 10], gs[gs.size() / 2], gs[gs.size() * 9 / 10], gs.back(),
                        gs[gs.size() * 9 / 10] - gs[gs.size() / 10], corr(g, bl), corr(g, lv));
        { std::vector<double> v = vg; std::sort(v.begin(), v.end());
          if (v.size() > 10) std::printf("guadagno della voce (300-4k): p10 %.1f  mediana %.1f  p90 %.1f (escursione %.1f dB), correlazione con i bassi %.2f\n",
                                          v[v.size() / 10], v[v.size() / 2], v[v.size() * 9 / 10], v[v.size() * 9 / 10] - v[v.size() / 10], corr(vg, bl)); }
        return 0;
    }
    if (cmd == "separate") {
        if (argc < 4) return fail("separate vuole MIX.wav e VOCE.wav");
        std::string rest;
        int shifts = 0, threads = 0, obits = 32;
        for (int i = 4; i < argc; ++i) {
            const bool hasNext = i + 1 < argc;
            if (!std::strcmp(argv[i], "--rest") && hasNext) rest = argv[++i];
            else if (!std::strcmp(argv[i], "--shifts") && hasNext) shifts = std::atoi(argv[++i]);
            else if (!std::strcmp(argv[i], "--threads") && hasNext) threads = std::atoi(argv[++i]);
            else if (!std::strcmp(argv[i], "--bits") && hasNext) obits = std::atoi(argv[++i]);
            else return fail(std::string("opzione sconosciuta ") + argv[i]);
        }
        std::string err, model = findDemucsModel(argv[0]);
        if (model.empty()) return fail("modello demucs-vocals.fcpm non trovato (PRECISION_DEMUCS_MODEL, accanto al programma o in ../models)");
        DemucsVocals net;
        if (!net.load(model, err)) return fail(err);
        AudioBuffer in, voc;
        if (!readAudio(argv[2], in, err)) return fail(err);
        auto t0 = std::chrono::steady_clock::now();
        int lastPct = -1;
        bool okSep = net.separate(in, voc, err, [&](double p) {
            int pct = int(p * 100);
            if (pct / 10 != lastPct / 10) { lastPct = pct; std::fprintf(stderr, "\rseparazione %3d%%", pct); std::fflush(stderr); }
        }, shifts, threads);
        std::fprintf(stderr, "\n");
        if (!okSep) return fail(err);
        double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        if (!writeWav(argv[3], voc, obits, obits < 32, err)) return fail(err);
        if (!rest.empty()) {
            AudioBuffer r = in;
            for (size_t i = 0; i < r.frames(); ++i) { r.l[i] -= voc.l[i]; r.r[i] -= voc.r[i]; }
            if (!writeWav(rest, r, obits, obits < 32, err)) return fail(err);
        }
        std::printf("%s: %.1f s di audio separati in %.1f s\n", argv[3], in.seconds(), secs);
        return 0;
    }
    if (cmd == "classify") {
        if (argc < 3) return fail("classify vuole un file WAV");
        int top = 10;
        for (int i = 3; i + 1 < argc; ++i) if (!std::strcmp(argv[i], "--top")) top = std::atoi(argv[i + 1]);
        std::string err, model = findYamnetModel(argv[0]);
        if (model.empty()) return fail("modello yamnet.fcpm non trovato (PRECISION_MODEL, accanto al programma o in ../models)");
        Yamnet net;
        if (!net.load(model, err)) return fail(err);
        AudioBuffer in;
        if (!readAudio(argv[2], in, err)) return fail(err);
        Yamnet::Result r = net.classify(in);
        std::vector<int> idx(Yamnet::kClasses);
        for (int k = 0; k < Yamnet::kClasses; ++k) idx[size_t(k)] = k;
        std::sort(idx.begin(), idx.end(), [&](int a, int b) { return r.mean[size_t(a)] > r.mean[size_t(b)]; });
        std::printf("%s: %d finestre da 0,96 s\n", argv[2], r.patches);
        for (int k = 0; k < top && k < Yamnet::kClasses; ++k)
            std::printf("  %-34s media %.4f  max %.4f\n", net.names()[size_t(idx[size_t(k)])].c_str(), r.mean[size_t(idx[size_t(k)])], r.max[size_t(idx[size_t(k)])]);
        if (r.patches) {
            const float* p0 = r.perPatch.data();
            int b = int(std::max_element(p0, p0 + Yamnet::kClasses) - p0);
            std::printf("  prima finestra: %s %.4f\n", net.names()[size_t(b)].c_str(), p0[b]);
        }
        // 1.6 ML: --patches FILE.tsv scrive le probabilita' di ogni finestra (per tarare il riconoscimento del genere)
        for (int i = 3; i + 1 < argc; ++i)
            if (!std::strcmp(argv[i], "--patches")) {
                std::string s;
                for (int c = 0; c < Yamnet::kClasses; ++c) s += (c ? "\t" : "") + net.names()[size_t(c)];
                s += "\n";
                char nb[24];
                for (int k = 0; k < r.patches; ++k) {
                    for (int c = 0; c < Yamnet::kClasses; ++c) {
                        std::snprintf(nb, sizeof nb, "%s%.5f", c ? "\t" : "", r.perPatch[size_t(k) * Yamnet::kClasses + size_t(c)]);
                        s += nb;
                    }
                    s += "\n";
                }
                if (!writeFile(argv[i + 1], s)) return fail(std::string("impossibile scrivere ") + argv[i + 1]);
            }
        return 0;
    }
    if (cmd == "degrade") {
        // 1.6 ML, solo per il banco di prova: copia "come un mp3" (passa-basso ripido, 8 poli) per provare la guardia dei
        // riferimenti compressi senza codificatori (afconvert non codifica nella sandbox di sviluppo)
        if (argc < 5) return fail("degrade IN OUT HZ");
        std::string err;
        AudioBuffer a;
        if (!readAudio(argv[2], a, err)) return fail(err);
        const double hz = std::atof(argv[4]);
        Biquad f[2][4];
        const double q[4] = {0.5098, 0.6013, 0.8999, 2.5629};  // Butterworth di ordine 8
        for (int c = 0; c < 2; ++c) for (int k = 0; k < 4; ++k) f[c][k].setLowpass(a.sampleRate, hz, q[k]);
        for (size_t i = 0; i < a.frames(); ++i) {
            double l = a.l[i], r = a.r[i];
            for (int k = 0; k < 4; ++k) { l = f[0][k].process(l); r = f[1][k].process(r); }
            a.l[i] = float(l); a.r[i] = float(r);
        }
        if (!writeWav(argv[3], a, 24, false, err)) return fail(err);
        return 0;
    }
    if (cmd == "predict") {
        // 1.6 ML: master atteso dal modello appreso per un mix (validazione leave-one-out, tools/bench-ml.py)
        if (argc < 4) return fail("predict MODELLO.json MIX [--style GENERE] [--target LUFS]");
        std::string err;
        MasterModel mm;
        if (!mm.load(argv[2], err)) return fail(err);
        AudioBuffer in;
        if (!readAudio(argv[3], in, err)) return fail(err);
        Style st = Style::Neutral;
        double tl = NAN;
        for (int i = 4; i + 1 < argc; ++i) {
            if (!std::strcmp(argv[i], "--style")) { st = styleFromKey(argv[i + 1]); if (st == Style::Auto) st = Style::Neutral; }
            else if (!std::strcmp(argv[i], "--target")) tl = std::atof(argv[i + 1]);
        }
        LearnTarget t = mm.predict(extractFeatures(in), st, tl);
        if (!t.valid) return fail("nessuna previsione");
        std::string s = "{";
        char nb[96];
        for (int i = 0; i < kFeatCount; ++i) { std::snprintf(nb, sizeof nb, "%s\"%s\":[%.3f,%.3f]", i ? "," : "", featName(i), t.mu[i], t.sigma[i]); s += nb; }
        std::printf("%s}\n", s.c_str());
        return 0;
    }
    if (cmd == "describe") {
        // 1.6 ML: descrittore completo di un brano in JSON (misure dell'apprendimento + produzione); --mix MIX: sporcizia
        // della catena rispetto al mix (Distortion); --sep: voce isolata con HTDemucs per la voce rispetto al beat.
        if (argc < 3) return fail("describe vuole un file audio");
        std::string mixPath;
        bool sep = false;
        for (int i = 3; i < argc; ++i) {
            if (!std::strcmp(argv[i], "--mix") && i + 1 < argc) mixPath = argv[++i];
            else if (!std::strcmp(argv[i], "--sep")) sep = true;
        }
        std::string err;
        AudioBuffer in;
        if (!readAudio(argv[2], in, err)) return fail(err);
        AudioBuffer voc;
        bool hasVoc = false;
        if (sep) {
            const DemucsVocals* dm = sharedDemucs(argv[0]);
            if (!dm) return fail("modello di separazione non disponibile");
            hasVoc = dm->separate(in, voc, err, {}, 0, 3);
            if (!hasVoc) return fail(err);
        }
        Features f = extractFeatures(in);
        Production pr = describeProduction(in, hasVoc ? &voc : nullptr);
        Analysis an = analyze(in);
        std::string s = "{\"features\":{";
        char nb[64];
        for (int i = 0; i < kFeatCount; ++i) { std::snprintf(nb, sizeof nb, "%s\"%s\":%.3f", i ? "," : "", featName(i), f.v[i]); s += nb; }
        s += "},\"production\":" + productionToJson(pr) + ",\"analysis\":" + analysisToJson(an);
        if (!mixPath.empty()) {
            AudioBuffer mx;
            if (!readAudio(mixPath, mx, err)) return fail(err);
            Distortion d = distortion(mx, in);
            std::snprintf(nb, sizeof nb, ",\"distortion\":[%.2f,%.2f,%.2f,%.2f]", d.v[0], d.v[1], d.v[2], d.v[3]);
            s += nb;
        }
        std::printf("%s}\n", s.c_str());
        return f.valid ? 0 : 1;
    }
    if (cmd == "genre") {
        // 1.6 ML: stima del genere come nell'app e nel plugin, anche su uno spezzone (--start/--dur, secondi),
        // per il banco di prova (tools/bench-ml.py). Una riga JSON.
        if (argc < 3) return fail("genre vuole un file audio");
        double st0 = 0, dur = 0;
        int ver = 0;
        for (int i = 3; i + 1 < argc; ++i) {
            if (!std::strcmp(argv[i], "--start")) st0 = std::atof(argv[i + 1]);
            else if (!std::strcmp(argv[i], "--dur")) dur = std::atof(argv[i + 1]);
            else if (!std::strcmp(argv[i], "--ml-version")) ver = mlVersionFromString(argv[i + 1]);
        }
        std::string err, model = findYamnetModel(argv[0]);
        Yamnet net;
        const Yamnet* np = (!model.empty() && net.load(model, err)) ? &net : nullptr;
        AudioBuffer in;
        if (!readAudio(argv[2], in, err)) return fail(err);
        if (st0 > 0 || dur > 0) {
            size_t a = std::min(in.frames(), size_t(st0 * in.sampleRate));
            size_t b = dur > 0 ? std::min(in.frames(), a + size_t(dur * in.sampleRate)) : in.frames();
            in.l = std::vector<float>(in.l.begin() + long(a), in.l.begin() + long(b));
            in.r = std::vector<float>(in.r.begin() + long(a), in.r.begin() + long(b));
        }
        auto t0 = std::chrono::steady_clock::now();
        Analysis an = analyze(in);
        StyleGuess g = guessStyle(in, an, np, ver);
        double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        std::printf("{\"style\":\"%s\",\"byModel\":%s,\"otherGenre\":%s,\"voice\":%.4f,\"speech\":%.4f,\"singing\":%.4f,\"rapping\":%.4f,"
                    "\"rapShare\":%.3f,\"rap\":%.4f,\"electronic\":%.4f,\"ambient\":%.4f,\"classical\":%.4f,\"lra\":%.2f,\"subVsMid\":%.2f,\"seconds\":%.1f,\"time\":%.2f}\n",
                    styleKey(g.style), g.byModel ? "true" : "false", g.otherGenre ? "true" : "false", g.voice, g.speech, g.singing, g.rapping,
                    g.rapShare, g.genre[int(Style::Rap)], g.genre[int(Style::Electronic)], g.genre[int(Style::Ambient)], g.genre[int(Style::Classical)],
                    an.lra, g.subVsMid, in.seconds(), secs);
        return 0;
    }

    std::vector<std::string> pos;
    std::string mode = "auto", style = "neutral", reference, paramsFile, jsonOut;
    std::vector<std::string> sets;
    double target = -14, ceiling = -1;
    bool targetGiven = false, dither = true, ml = true, sepVoice = true;
    std::string modelFile;
    int evals = 256;
    double excerpt = 16;
    int mlVer = 0;  // 1.6 ML: 0 = predefinita (PRECISION_ML_VERSION o 1.6)
    int bits = 24;
    double outRate = 0;      // 1.6 render: --rate
    bool shaping = false;    // 1.6 render: --noise-shaping
    ChannelFormat force = ChannelFormat::Unknown;
    for (int i = 2; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&]() -> std::string {
            if (i + 1 >= argc) { std::fprintf(stderr, "precision: manca il valore di %s\n", a.c_str()); std::exit(1); }
            return argv[++i];
        };
        if (a == "--mode") mode = next();
        else if (a == "--style") style = next();
        else if (a == "--target") { target = std::atof(next().c_str()); targetGiven = true; }
        else if (a == "--ceiling") ceiling = std::atof(next().c_str());
        else if (a == "--reference") reference = next();
        else if (a == "--params") paramsFile = next();
        else if (a == "--set") sets.push_back(next());
        else if (a == "--bits") bits = std::atoi(next().c_str());
        else if (a == "--no-dither") dither = false;
        else if (a == "--noise-shaping") shaping = true;
        else if (a == "--rate") outRate = std::atof(next().c_str());
        else if (a == "--json") jsonOut = next();
        else if (a == "--model") modelFile = next();
        else if (a == "--no-ml") ml = false;
        else if (a == "--no-sep") sepVoice = false;
        else if (a == "--evals") evals = std::atoi(next().c_str());
        else if (a == "--excerpt") excerpt = std::atof(next().c_str());
        else if (a == "--layout") {
            std::string k = next();
            force = formatFromKey(k);
            if (force == ChannelFormat::Unknown) return fail("--layout sconosciuto: " + k + " (mono stereo quad 5.1 7.1 7.1.4)");
        }
        else if (a == "--ml-version") { mlVer = mlVersionFromString(next()); if (!mlVer) return fail("--ml-version vuole 1.5 o 1.6"); }
        else if (a.size() > 1 && a[0] == '-') return fail("opzione sconosciuta " + a);
        else pos.push_back(a);
    }

    std::string err;
    if (cmd == "analyze") {
        if (pos.size() != 1) { usage(); return 1; }
        MultiBuffer mb;
        if (!readAudioMulti(pos[0], mb, err, nullptr, force)) return fail(err);
        // stereo e mono: analisi di sempre; multicanale: analisi della coppia frontale L/R (non e' un downmix)
        Analysis a = analyze(frontPair(mb));
        MultiMeasure mm = measureMulti(mb);
        printAnalysis(mb.channels() > 2 ? (pos[0] + " (coppia frontale L/R)").c_str() : pos[0].c_str(), a);
        printMulti("Canali", mm);
        if (!formatMasterable(mb.format)) std::printf("  %s\n", notMasterableReason(mb.format, mb.channels()).c_str());
        if (!jsonOut.empty()) {
            std::string js = analysisToJson(a);
            // aggiunge "channels" all'oggetto dell'analisi (stessi campi di prima, piu' uno)
            size_t close = js.find_last_of('}');
            if (close != std::string::npos) js = js.substr(0, close) + ",\"channels\":" + multiMeasureToJson(mm) + "}";
            if (!writeFile(jsonOut, js + "\n")) return fail("impossibile scrivere " + jsonOut);
        }
        return 0;
    }

    if (cmd != "master") { usage(); return 1; }
    if (pos.size() != 2) { usage(); return 1; }
    if (mode != "auto" && mode != "manual") return fail("--mode vuole auto o manual");
    // 1.6 render: controlli dell'uscita prima del lavoro (l'automatico puo' durare minuti)
    if (!isWavOutputPath(pos[1])) return fail("uscita solo WAV: dai al file d'uscita l'estensione .wav (" + pos[1] + ")");
    if (bits != 16 && bits != 24 && bits != 32) return fail("--bits vuole 16, 24 o 32");
    if (outRate < 0 || (outRate > 0 && outRate < 8000)) return fail("--rate non valido");

    Params p;
    if (!paramsFile.empty()) {
        std::string s;
        if (!readFile(paramsFile, s)) return fail("impossibile leggere " + paramsFile);
        if (!paramsFromJson(s, p, err)) return fail(paramsFile + ": " + err);
    }
    auto applySets = [&](Params& q) -> bool {
        for (const auto& s : sets) {
            size_t eq = s.find('=');
            if (eq == std::string::npos || !setParam(q, s.substr(0, eq), std::atof(s.c_str() + eq + 1))) {
                fail("parametro non valido: " + s + " (elenco: precision params)");
                return false;
            }
        }
        return true;
    };

    // 1.6: tutti i canali. Stereo: percorso 1.5 invariato; mono e multicanale: MultiChain (renderMulti)
    MultiBuffer inM;
    if (!readAudioMulti(pos[0], inM, err, nullptr, force)) return fail(err);
    const bool multi = inM.format != ChannelFormat::Stereo;
    if (!formatMasterable(inM.format)) return fail(notMasterableReason(inM.format, inM.channels()));
    AudioBuffer in;
    if (multi) in = frontPair(inM);  // mono: l = r; multicanale: coppia frontale L/R (per l'analisi e l'automatico)
    else if (!toStereo(inM, in, err)) return fail(err);
    MultiBuffer outM;

    Analysis before, after;
    AudioBuffer out;
    std::vector<std::string> notes;
    std::string autoInfo;  // 1.6 ML: risultati dell'automatico per il banco di prova
    if (mode == "auto") {
        Analysis ref;
        ReferenceProfile refProf;  // 1.6 ML
        AutoOptions opt;
        opt.style = styleFromKey(style);
        Yamnet net;
        if (opt.style == Style::Auto) {
            std::string model = findYamnetModel(argv[0]), merr;
            if (!model.empty() && net.load(model, merr)) opt.classifier = &net;
            else std::fprintf(stderr, "precision: modello non disponibile (%s): stima euristica del genere\n", model.empty() ? "non trovato" : merr.c_str());
        }
        if (style != "auto" && opt.style == Style::Auto) return fail("--style sconosciuto: " + style);
        opt.targetLufs = targetGiven ? target : NAN;
        opt.ceiling = ceiling;
        if (!reference.empty()) {
            AudioBuffer rb;
            if (!readAudio(reference, rb, err)) return fail(err);
            ref = analyze(rb);
            refProf = describeReference(rb);  // 1.6 ML: usato solo con --ml-version 1.6
            opt.referenceProfile = &refProf;
            opt.reference = &ref;
            opt.useReferenceLoudness = !targetGiven;
            printAnalysis(("Riferimento: " + reference).c_str(), ref);
        }
        MasterModel mm;
        if (ml) {
            std::string mf = modelFile.empty() ? findMasterModel(argv[0], mlVer) : modelFile, merr;
            if (!mf.empty() && mm.load(mf, merr)) { opt.model = &mm; opt.optimizeEvals = evals; opt.optimizeExcerptSec = excerpt; }
            else std::fprintf(stderr, "precision: modello appreso non disponibile (%s): solo assistente a stadi\n", mf.empty() ? "non trovato" : merr.c_str());
        }
        if (sepVoice) {
            opt.separator = sharedDemucs(argv[0]);
            if (!opt.separator) std::fprintf(stderr, "precision: modello di separazione non disponibile: protezione della voce sulle bande\n");
        }
        opt.mlVersion = mlVer;
        const auto tAuto = std::chrono::steady_clock::now();
        AutoResult r = autoMaster(in, opt, p);
        autoInfo = "{\"style\":\"" + std::string(styleKey(r.style)) + "\"";
        {
            char ib[320];
            std::snprintf(ib, sizeof ib, ",\"mlVersion\":%d,\"targetLufs\":%.2f,\"voiceDucking\":%.3f,\"voiceSeparated\":%s,\"distortionLow\":%.2f,"
                          "\"limiterWork\":%.2f,\"optimized\":%s,\"lossStart\":%.3f,\"lossEnd\":%.3f,\"seconds\":%.1f}",
                          mlVer ? mlVer : mlVersionDefault(), r.targetLufs, r.voiceDucking, r.voiceSeparated ? "true" : "false", r.distortionLow,
                          r.limiterWork, r.optimized ? "true" : "false", r.lossStart, r.lossEnd,
                          std::chrono::duration<double>(std::chrono::steady_clock::now() - tAuto).count());
            autoInfo += ib;
        }
        p = r.params;
        notes = r.notes;
        before = r.before;
        if (sets.empty() && !multi) {
            out = std::move(r.output);
            after = r.after;
        } else {
            if (!sets.empty()) {
                if (!applySets(p)) return 1;
                notes.push_back("Parametri cambiati a mano dopo l'automatico: loudness non ricalcolato.");
            }
            if (multi) {
                if (inM.channels() > 1)
                    notes.push_back(std::string("Multichannel ") + channelLayout(inM.format).key +
                                    ": settings decided on the front L/R pair and applied to every pair (centre in mono, LFE " +
                                    (p.mcLfe >= 0.5 ? "with the full chain" : "trim and limiter only") +
                                    "); the loudness target refers to the L/R pair, the limiter is linked on all channels.");
                if (!renderMulti(inM, p, outM, err)) return fail(err);
                out = frontPair(outM);
            } else {
                out = render(in, p);
            }
            after = analyze(out);
        }
    } else {
        if (!applySets(p)) return 1;
        clampParams(p);
        before = analyze(in);
        if (multi) {
            if (!renderMulti(inM, p, outM, err)) return fail(err);
            out = frontPair(outM);
        } else {
            out = render(in, p);
        }
        after = analyze(out);
    }

    // 1.6 render: stesso percorso di scrittura dell'export dell'app (writeMasterFile, Multi.h). Stereo: stessi byte di
    // writeWav; mono e multicanale: tutti i canali con la maschera del formato.
    MasterFileOptions fo;
    fo.bits = bits;
    fo.dither = dither;
    fo.noiseShaping = shaping;
    fo.sampleRate = outRate;
    MultiBuffer written;
    if (!writeMasterFile(pos[1], multi ? outM : fromStereo(out), fo, err, &written)) return fail(err);
    const bool resampled = std::lround(written.sampleRate) != std::lround(inM.sampleRate);
    if (resampled) {
        after = analyze(frontPair(written));  // misure del file scritto, dopo la conversione di frequenza
        notes.push_back("Sample rate converted to " + std::to_string(long(std::lround(written.sampleRate))) + " Hz after the chain.");
    }

    printAnalysis(multi && inM.channels() > 2 ? "Prima (coppia frontale L/R)" : "Prima", before);
    printAnalysis(multi && inM.channels() > 2 ? "Dopo (coppia frontale L/R)" : "Dopo", after);
    MultiMeasure mBefore, mAfter;
    if (multi) {
        mBefore = measureMulti(inM);
        mAfter = measureMulti(written);
        printMulti("Canali prima", mBefore);
        printMulti("Canali dopo", mAfter);
    }
    if (!notes.empty()) {
        std::printf("Note\n");
        for (const auto& n : notes) std::printf("  - %s\n", n.c_str());
    }
    std::printf("Scritto %s (%d bit%s, %ld Hz, %d canali %s)\n", pos[1].c_str(), bits,
                bits == 32 ? " float" : dither ? (shaping ? ", dither TPDF con noise shaping" : ", dither TPDF") : "",
                long(std::lround(written.sampleRate)), written.channels(), channelLayout(written.format).key);

    if (!jsonOut.empty()) {
        JsonWriter w;
        w.begin();
        w.text("version", kVersion);
        w.text("mode", mode);
        if (mode == "auto") w.text("style", style);
        w.text("input", pos[0]);
        w.text("output", pos[1]);
        w.raw("params", paramsToJson(p));
        w.raw("before", analysisToJson(before));
        w.raw("after", analysisToJson(after));
        w.text("layout", channelLayout(inM.format).key);
        if (multi) {
            w.raw("channelsBefore", multiMeasureToJson(mBefore));
            w.raw("channelsAfter", multiMeasureToJson(mAfter));
        }
        if (!autoInfo.empty()) w.raw("auto", autoInfo);
        w.beginArray("notes");
        for (const auto& n : notes) w.text(nullptr, n);
        w.endArray();
        w.end();
        if (!writeFile(jsonOut, w.str() + "\n")) return fail("impossibile scrivere " + jsonOut);
    }
    return 0;
}
