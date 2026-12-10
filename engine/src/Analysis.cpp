#include "precision/Analysis.h"

#include <algorithm>
#include <cstdio>
#include <atomic>
#include <chrono>
#include <cstring>
#include <future>
#include <thread>

#include "precision/Chain.h"
#include "precision/Classifier.h"
#include "precision/Json.h"
#include "precision/Loudness.h"
#include "precision/Optimize.h"
#include "precision/Separate.h"
#include "precision/Spectrum.h"

namespace precision {

const double kBalanceEdges[kBalanceBands + 1] = {20, 120, 500, 2000, 6000, 16000};
const char* const kBalanceNames[kBalanceBands] = {"sub-bassi", "bassi", "medi", "presenza", "aria"};

// 1.6: le bande non misurabili (NaN: frequenza di campionamento troppo bassa per la banda) restano NaN e non
// entrano nella media; prima un riferimento a 11 kHz rendeva NaN tutto il bilanciamento (e l'EQ automatico).
static void normalizeBalance(double* b) {
    double m = 0;
    int k = 0;
    for (int i = 0; i < kBalanceBands; ++i)
        if (std::isfinite(b[i])) { m += b[i]; ++k; }
    if (k == 0) return;
    m /= k;
    for (int i = 0; i < kBalanceBands; ++i)
        if (std::isfinite(b[i])) b[i] -= m;
}

// 1.6: le misure indipendenti (loudness e true peak, 5 bande del bilanciamento, correlazione) girano in parallelo,
// ognuna con lo stesso codice e lo stesso ordine delle somme della 1.5: risultati identici bit per bit, molto piu' veloce
// (l'assistente rimisura il brano intero decine di volte). Dentro i pool gia' paralleli (ottimizzatore) resta in serie.
static thread_local bool tlSerialRender = false;
// profilo (solo con PRECISION_DEBUG): quante volte e quanto tempo per render e misure del brano intero
static std::atomic<int> gProfRender{0}, gProfAnalyze{0};
static std::atomic<long long> gProfRenderUs{0}, gProfAnalyzeUs{0};
struct ProfTimer {
    std::atomic<int>& n; std::atomic<long long>& us; std::chrono::steady_clock::time_point t = std::chrono::steady_clock::now();
    ~ProfTimer() { ++n; us += std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t).count(); }
};
Analysis analyze(const AudioBuffer& in) {
    ProfTimer prof{gProfAnalyze, gProfAnalyzeUs};
    Analysis a;
    a.sampleRate = in.sampleRate;
    a.seconds = in.seconds();
    const size_t n = in.frames();
    if (n == 0) return a;

    auto loud = [&]() {
        LoudnessMeter m;
        m.prepare(in.sampleRate);
        m.process(in.l.data(), in.r.data(), int(n));
        a.integrated = m.integrated();
        a.shortTermMax = m.shortTermMax();
        a.lra = m.loudnessRange();
        a.truePeak = m.truePeakDb();
        a.samplePeak = m.samplePeakDb();
        a.plr = std::isfinite(a.integrated) ? a.truePeak - a.integrated : 0;
    };
    auto stereo = [&]() {
        double ll = 0, rr = 0, lr = 0, mm = 0, ss = 0;
        for (size_t i = 0; i < n; ++i) {
            double l = in.l[i], r = in.r[i], mid = 0.5 * (l + r), side = 0.5 * (l - r);
            ll += l * l; rr += r * r; lr += l * r; mm += mid * mid; ss += side * side;
        }
        a.correlation = (ll > 0 && rr > 0) ? lr / std::sqrt(ll * rr) : 1;
        a.sideToMid = mm > 0 ? (ss > 0 ? 10 * std::log10(ss / mm) : -120.0) : -INFINITY;
    };
    auto band = [&](int b) {
        double lo = kBalanceEdges[b], hi = std::min(kBalanceEdges[b + 1], 0.45 * in.sampleRate);
        if (hi <= lo * 1.05) { a.balance[b] = NAN; return; }  // 1.6: banda oltre Nyquist: non misurabile
        LR4 hp[2], lp[2];
        for (int c = 0; c < 2; ++c) { hp[c].setHighpass(in.sampleRate, lo); lp[c].setLowpass(in.sampleRate, hi); }
        double e = 0;
        for (size_t i = 0; i < n; ++i) {
            double x = lp[0].process(hp[0].process(in.l[i]));
            double y = lp[1].process(hp[1].process(in.r[i]));
            e += x * x + y * y;
        }
        e /= double(n);
        double octaves = std::log2(hi / lo);
        a.balance[b] = e > 0 ? 10 * std::log10(e / octaves) : -120.0;
    };
    unsigned hw = std::thread::hardware_concurrency();
    if (tlSerialRender || n < size_t(5 * in.sampleRate) || hw < 2) {
        loud();
        stereo();
        for (int b = 0; b < kBalanceBands; ++b) band(b);
    } else {
        std::vector<std::thread> th;
        th.emplace_back(loud);
        for (int b = 0; b < kBalanceBands; ++b) th.emplace_back(band, b);
        stereo();
        for (auto& t : th) t.join();
    }
    normalizeBalance(a.balance);
    return a;
}

AudioBuffer render(const AudioBuffer& in, const Params& p) {
    Chain chain;
    chain.setMonitorSolo(false);  // l'ascolto solo Mid/Side non finisce mai nel file
    chain.prepare(in.sampleRate);
    chain.setParams(p);
    const size_t n = in.frames(), lat = size_t(chain.latency());
    AudioBuffer out;
    out.sampleRate = in.sampleRate;
    out.l.assign(n, 0.0f);
    out.r.assign(n, 0.0f);
    const size_t block = 4096;
    std::vector<float> bl(block), br(block);
    for (size_t pos = 0; pos < n + lat; pos += block) {
        size_t len = std::min(block, n + lat - pos);
        for (size_t i = 0; i < len; ++i) {
            size_t k = pos + i;
            bl[i] = k < n ? in.l[k] : 0.0f;
            br[i] = k < n ? in.r[k] : 0.0f;
        }
        chain.process(bl.data(), br.data(), int(len));
        for (size_t i = 0; i < len; ++i) {
            size_t k = pos + i;
            if (k >= lat && k - lat < n) { out.l[k - lat] = bl[i]; out.r[k - lat] = br[i]; }
        }
    }
    return out;
}

// p da 0 a 1 (0,95 = 95° percentile)
// Rendering per le misure interne (assistente, ottimizzatore): clipper a 4x invece di 8x, quasi uguale e due volte piu' veloce
RenderSerialScope::RenderSerialScope() : prev_(tlSerialRender) { tlSerialRender = true; }
RenderSerialScope::~RenderSerialScope() { tlSerialRender = prev_; }

// Brani lunghi: spezzoni in parallelo (uno per core), ognuno preceduto da 3 s del brano come rincorsa (compressori,
// limitatore e Glue arrivano a regime), poi si tiene solo la parte propria. Differenze ai bordi trascurabili per le misure;
// il render finale (render) resta sempre intero. Dentro l'ottimizzatore (gia' parallelo) si rende in serie.
AudioBuffer renderFast(const AudioBuffer& in, Params p) {
    ProfTimer prof{gProfRender, gProfRenderUs};
    p.clipOs = 0;
    const size_t n = in.frames();
    const size_t pre = size_t(3.0 * in.sampleRate), minChunk = size_t(12.0 * in.sampleRate);
    unsigned hw = std::thread::hardware_concurrency();
    size_t parts = std::min<size_t>(hw ? hw : 4, 12);
    if (tlSerialRender || n < 2 * minChunk || parts < 2) return render(in, p);
    parts = std::min(parts, n / minChunk);
    AudioBuffer out;
    out.sampleRate = in.sampleRate;
    out.l.assign(n, 0.0f);
    out.r.assign(n, 0.0f);
    std::vector<std::thread> th;
    for (size_t k = 0; k < parts; ++k) {
        th.emplace_back([&, k]() {
            size_t a = n * k / parts, b = n * (k + 1) / parts, s0 = a > pre ? a - pre : 0;
            AudioBuffer seg;
            seg.sampleRate = in.sampleRate;
            seg.l.assign(in.l.begin() + long(s0), in.l.begin() + long(b));
            seg.r.assign(in.r.begin() + long(s0), in.r.begin() + long(b));
            AudioBuffer o = render(seg, p);
            std::copy(o.l.begin() + long(a - s0), o.l.end(), out.l.begin() + long(a));
            std::copy(o.r.begin() + long(a - s0), o.r.end(), out.r.begin() + long(a));
        });
    }
    for (auto& t : th) t.join();
    return out;
}

static double percentile(std::vector<double> v, double p) {
    if (v.empty()) return -INFINITY;
    std::sort(v.begin(), v.end());
    p = clampd(p, 0, 1);
    return v[size_t(std::lround(p * double(v.size() - 1)))];
}

static std::string fmt(const char* f, double a, double b = 0) {
    char buf[256];
    std::snprintf(buf, sizeof buf, f, a, b);  // note in inglese con il punto decimale: l'interfaccia le traduce
    return buf;
}

// Profili per genere: valori di partenza scelti da me (provvisori, da tarare all'ascolto), non presi da altri software.
// Rap (1.5): bilanciamento fra i master rap di GEDEM (17 marzo, AREL X GEDEM, LUDWIG, SOUTHSIDE) e i master rap italiani
// misurati (Salmo, Marracash). L'aria resta a -3: i file di riferimento compressi (mp3, video) perdono gli alti e
// spingerebbero a tagliare le "s"; il master del 17 marzo di Feliciano ha aria -2,1.
static const StyleProfile kProfiles[] = {
    // id                 key           nome                     LUFS  bilanciamento               soglia max  comp  xRapp perc  attacco        rilascio         largh  mono  rilLim hpf
    {Style::Neutral,    "neutral",    "Neutral",               -14, {2.0, 1.0, 0, -4.5, -9.0},  1.5, 3.0, true, 1.00, 0.80, {30, 15, 5},  {200, 120, 80},  1.15, 120,  80, 25},
    {Style::Rap,        "rap",        "Rap / Hip hop",          -9, {5.0, 3.0, 0, -4.5, -3.0},  1.5, 3.0, true, 1.15, 0.75, {30, 10, 5},  {150, 100, 60},  1.10, 150,  60, 25},
    {Style::Electronic, "electronic", "Electronic",             -8, {3.5, 1.0, 0, -4.5, -8.5},  1.5, 3.0, true, 1.10, 0.75, {30, 15, 5},  {150, 100, 60},  1.20, 140,  50, 22},
    {Style::Ambient,    "ambient",    "Experimental ambient",  -16, {1.0, 0.5, 0, -4.0, -8.0},  2.0, 2.0, true, 0.70, 0.90, {50, 40, 20}, {400, 300, 200}, 1.25,  80, 200, 20},
    {Style::Classical,  "classical",  "Classical",             -18, {0.0, 0.5, 0, -5.0, -10.0}, 2.5, 1.5, false, 1.00, 0.95, {50, 40, 20}, {400, 300, 200}, 1.00,   0, 300, 20},
};

const StyleProfile& styleProfile(Style s) {
    for (const auto& p : kProfiles) if (p.id == s) return p;
    return kProfiles[0];
}
const char* styleKey(Style s) { return s == Style::Auto ? "auto" : styleProfile(s).key; }
Style styleFromKey(const std::string& k) {
    for (const auto& p : kProfiles) if (k == p.key) return p.id;
    return Style::Auto;
}

// Modulazione "da voce": inviluppo dei medi (300-3400 Hz) ogni 10 ms; in finestre da 2,56 s si misura quanta
// energia della modulazione cade tra 3 e 8 Hz (ritmo delle sillabe) rispetto a tutta quella fino a 25 Hz.
static double voiceActivity(const AudioBuffer& in) {
    const size_t n = in.frames();
    const double fs = in.sampleRate;
    const size_t hop = std::max<size_t>(1, size_t(0.01 * fs));
    if (n < hop * 300) return 0;
    LR4 hp, lp;
    hp.setHighpass(fs, 300);
    lp.setLowpass(fs, 3400);
    std::vector<double> env;
    env.reserve(n / hop + 1);
    double acc = 0;
    for (size_t i = 0; i < n; ++i) {
        double x = lp.process(hp.process(0.5 * (in.l[i] + in.r[i])));
        acc += x * x;
        if ((i + 1) % hop == 0) { env.push_back(std::sqrt(acc / double(hop))); acc = 0; }
    }
    const size_t W = 256, H = 128;
    const double kPi = 3.14159265358979323846;
    double num = 0, den = 0;
    for (size_t s0 = 0; s0 + W <= env.size(); s0 += H) {
        double mean = 0;
        for (size_t i = 0; i < W; ++i) mean += env[s0 + i];
        mean /= double(W);
        if (mean < 1e-5) continue;  // finestra silenziosa
        double band = 0, all = 0;
        for (int k = 1; k <= 64; ++k) {  // risoluzione 100/256 = 0,39 Hz; k = 64 -> 25 Hz
            double re = 0, im = 0;
            for (size_t i = 0; i < W; ++i) {
                double hann = 0.5 - 0.5 * std::cos(2 * kPi * double(i) / double(W - 1));
                double v = (env[s0 + i] - mean) * hann, a = 2 * kPi * k * double(i) / double(W);
                re += v * std::cos(a); im -= v * std::sin(a);
            }
            double pw = re * re + im * im;
            all += pw;
            if (k >= 8 && k <= 20) band += pw;  // 3,1 - 7,8 Hz
        }
        if (all > 0) { num += band; den += all; }
    }
    return den > 0 ? num / den : 0;
}

static Style heuristicStyle(const Analysis& a, double voice, double subVsMid) {
    // Soglie provvisorie, da tarare su brani veri.
    // 04/12: solo la macrodinamica (LRA) indica ambient/classica. Un PLR alto da solo e' il segno di un mix non ancora
    // masterizzato (17 MARZO: PLR 18, LRA 9), non di un brano ambient: in Ableton il plugin lo prendeva per ambient a -16 LUFS.
    if (a.lra >= 10 && voice < 0.3) return subVsMid < 1.0 ? Style::Classical : Style::Ambient;
    if (voice >= 0.45 && subVsMid >= 1.0) return Style::Rap;
    if (subVsMid >= 2.5) return Style::Electronic;
    return Style::Neutral;
}

// ======== 1.6 ML (agente 4B): versione degli algoritmi ========
int mlVersionFromString(const std::string& s) {
    if (s == "1.5" || s == "15") return 15;
    if (s == "1.6" || s == "16") return 16;
    return 0;
}
int mlVersionDefault() {
    static const int v = [] {
        const char* e = std::getenv("PRECISION_ML_VERSION");
        int x = e ? mlVersionFromString(e) : 0;
        return x ? x : kMlVersionDefault;
    }();
    return v;
}
static StyleGuess guessStyle15(const AudioBuffer& in, const Analysis& a, const Yamnet* net);
static StyleGuess guessStyle16(const AudioBuffer& in, const Analysis& a, const Yamnet* net);
StyleGuess guessStyle(const AudioBuffer& in, const Analysis& a, const Yamnet* net, int mlVersion) {
    if (mlVersion == 0) mlVersion = mlVersionDefault();
    return mlVersion >= 16 ? guessStyle16(in, a, net) : guessStyle15(in, a, net);
}
// ======== fine 1.6 ML ========

// Riconoscimento della 1.5 (resta identico: --ml-version 1.5)
static StyleGuess guessStyle15(const AudioBuffer& in, const Analysis& a, const Yamnet* net) {
    StyleGuess g;
    g.subVsMid = a.balance[0] - a.balance[2];
    if (net && net->ok()) {
        Yamnet::Result r = net->classify(in);
        if (r.patches > 0) {
            auto score = [&](std::initializer_list<const char*> names) {
                double m = 0;
                for (const char* n : names) { int k = net->index(n); if (k >= 0) m = std::max(m, double(r.mean[size_t(k)])); }
                return m;
            };
            g.model = true;
            g.speech = score({"Speech", "Narration, monologue", "Conversation"});
            g.singing = score({"Singing", "Choir", "Male singing", "Female singing"});
            g.rapping = score({"Rapping"});
            g.voice = std::max(g.speech, std::max(g.singing, g.rapping));
            double rap = std::max(score({"Hip hop music"}), 0.7 * g.rapping);
            double elec = score({"Electronic music", "Electronica", "Electronic dance music", "Techno", "House music", "Dubstep",
                                 "Drum and bass", "Trance music"});
            double amb = score({"Ambient music", "New-age music"});
            double cla = score({"Classical music", "Orchestra", "Opera"});
            g.genre[int(Style::Rap)] = rap;
            g.genre[int(Style::Electronic)] = elec;
            g.genre[int(Style::Ambient)] = amb;
            g.genre[int(Style::Classical)] = cla;
            // 04/12: YAMNet da' quasi tutto a "Music" (70-95 %), i generi restano bassi anche quando sono netti: nei rap di
            // GEDEM e in 17 MARZO Hip hop/Rapping 0,02-0,05 contro meno di 0,006 per gli altri generi. La vecchia soglia
            // assoluta 0,06 non scattava mai. Ora vince il genere che supera di 1,5 volte tutti gli altri (pop, rock, folk... =
            // "altro": profilo neutro), con un minimo di 0,006 (anche i 30 s di intro di 17 MARZO: rap 0,008).
            const double other = score({"Pop music", "Rock music", "Folk music", "Country", "Jazz", "Blues", "Reggae",
                                        "Heavy metal", "Punk rock", "Music of Latin America", "Soul music"});
            Style best = Style::Neutral;
            double bs = 0, second = other;
            for (Style st : {Style::Rap, Style::Electronic, Style::Ambient, Style::Classical}) {
                const double v = g.genre[int(st)];
                if (v > bs) { second = std::max(second, bs); bs = v; best = st; } else second = std::max(second, v);
            }
            // rap sopra una base elettronica: se si sente rappare, vince il rap
            if (best == Style::Electronic && g.rapping >= 0.02 && rap >= 0.6 * bs) { best = Style::Rap; bs = rap; second = std::max(other, std::max(amb, cla)); }
            if (bs < 0.006 || bs < 1.5 * second) best = Style::Neutral;
            // un altro genere riconosciuto (rock, folk, pop...) sopra i nostri quattro: profilo neutro, senza la stima a regole
            // (STESA, folk con LRA 10,7, diventava "classica"; un rock con tanti bassi "elettronica")
            const bool otherGenre = other >= 0.005 && other >= bs;
            g.style = best != Style::Neutral ? best : otherGenre ? Style::Neutral : heuristicStyle(a, g.voice, g.subVsMid);
            g.byModel = best != Style::Neutral; g.otherGenre = best == Style::Neutral && otherGenre;
            std::vector<int> idx(Yamnet::kClasses);
            for (int k = 0; k < Yamnet::kClasses; ++k) idx[size_t(k)] = k;
            std::partial_sort(idx.begin(), idx.begin() + 8, idx.end(), [&](int x, int y) { return r.mean[size_t(x)] > r.mean[size_t(y)]; });
            for (int k = 0; k < 8; ++k) g.top.emplace_back(net->names()[size_t(idx[size_t(k)])], r.mean[size_t(idx[size_t(k)])]);
            return g;
        }
    }
    g.voice = voiceActivity(in);
    g.style = heuristicStyle(a, g.voice, g.subVsMid);
    return g;
}

// ======== 1.6 ML (agente 4B): riconoscimento del genere 1.6 ========
// Misurato sul banco di prova (tools/bench-ml.py genre, 21 brani rap e 16 folk/pop, brano intero e spezzoni da 15-60 s
// come la cattura del plugin): con la 1.5 gli intro rap (pianoforte, archi) diventavano "classica" e i mix folk molto
// dinamici "classica" dalla stima a regole: master 7-9 dB piu' basso e senza compressione. Errori asimmetrici: un brano
// classico trattato da neutro esce un po' piu' compresso; un rap trattato da classica e' inservibile. Quindi:
//  - rap: oltre alla media, conta quante finestre (0,96 s) sono rappate davvero (Rapping o Hip hop >= 0,1);
//  - classica e ambient dal modello solo con prove forti (>= 0,02, il doppio degli altri, almeno 30 s, nessuna voce rap);
//  - stima a regole: ambient/classica solo su almeno 60 s, LRA >= 10 e nessuna voce sentita dal modello.
static Style heuristicStyle16(const Analysis& a, double voice, double subVsMid, bool model, double seconds) {
    const bool quietVoice = model ? voice < 0.02 : voice < 0.3;
    if (a.lra >= 10 && quietVoice && seconds >= 60) return subVsMid < 1.0 ? Style::Classical : Style::Ambient;
    if (model) return Style::Neutral;  // con il modello voce e bassi da soli non bastano per il rap (folk e pop hanno voce)
    if (voice >= 0.45 && subVsMid >= 1.0) return Style::Rap;
    if (subVsMid >= 2.5) return Style::Electronic;
    return Style::Neutral;
}

static StyleGuess guessStyle16(const AudioBuffer& in, const Analysis& a, const Yamnet* net) {
    StyleGuess g;
    g.subVsMid = a.balance[0] - a.balance[2];
    const double seconds = in.seconds();
    if (!(net && net->ok())) {
        g.voice = voiceActivity(in);
        g.style = heuristicStyle16(a, g.voice, g.subVsMid, false, seconds);
        return g;
    }
    Yamnet::Result r = net->classify(in);
    if (r.patches <= 0) {
        g.voice = voiceActivity(in);
        g.style = heuristicStyle16(a, g.voice, g.subVsMid, false, seconds);
        return g;
    }
    auto ids = [&](std::initializer_list<const char*> names) {
        std::vector<int> v;
        for (const char* n : names) { int k = net->index(n); if (k >= 0) v.push_back(k); }
        return v;
    };
    auto score = [&](const std::vector<int>& v) { double m = 0; for (int k : v) m = std::max(m, double(r.mean[size_t(k)])); return m; };
    const auto iSpeech = ids({"Speech", "Narration, monologue", "Conversation"}), iSing = ids({"Singing", "Choir", "Male singing", "Female singing"});
    const auto iRapping = ids({"Rapping"}), iHip = ids({"Hip hop music"});
    const auto iElec = ids({"Electronic music", "Electronica", "Electronic dance music", "Techno", "House music", "Dubstep", "Drum and bass", "Trance music"});
    const auto iAmb = ids({"Ambient music", "New-age music"}), iCla = ids({"Classical music", "Orchestra", "Opera"});
    const auto iOther = ids({"Pop music", "Rock music", "Folk music", "Country", "Jazz", "Blues", "Reggae", "Heavy metal", "Punk rock",
                             "Music of Latin America", "Soul music"});
    g.model = true;
    g.speech = score(iSpeech); g.singing = score(iSing); g.rapping = score(iRapping);
    g.voice = std::max(g.speech, std::max(g.singing, g.rapping));
    const double rap = std::max(score(iHip), 0.7 * g.rapping), elec = score(iElec), amb = score(iAmb), cla = score(iCla), other = score(iOther);
    g.genre[int(Style::Rap)] = rap; g.genre[int(Style::Electronic)] = elec; g.genre[int(Style::Ambient)] = amb; g.genre[int(Style::Classical)] = cla;
    // finestre rappate davvero
    int rapWin = 0;
    for (int k = 0; k < r.patches; ++k) {
        const float* pp = &r.perPatch[size_t(k) * Yamnet::kClasses];
        double v = 0;
        for (int c : iRapping) v = std::max(v, double(pp[c]));
        for (int c : iHip) v = std::max(v, double(pp[c]));
        rapWin += v >= 0.1;
    }
    const double rapShare = double(rapWin) / r.patches;
    g.rapShare = rapShare;
    Style best = Style::Neutral;
    double bs = 0, second = other;
    for (Style st : {Style::Rap, Style::Electronic, Style::Ambient, Style::Classical}) {
        const double v = g.genre[int(st)];
        if (v > bs) { second = std::max(second, bs); bs = v; best = st; } else second = std::max(second, v);
    }
    if (best == Style::Electronic && g.rapping >= 0.02 && rap >= 0.6 * bs) { best = Style::Rap; bs = rap; second = std::max(other, std::max(amb, cla)); }
    if (bs < 0.006 || bs < 1.5 * second) best = Style::Neutral;
    // classica e ambient: prove forti, abbastanza materiale, nessun rap
    if ((best == Style::Classical || best == Style::Ambient) && (bs < 0.02 || bs < 2 * second || seconds < 45 || rapShare > 0)) best = Style::Neutral;
    // rap sentito in modo netto (anche se un altro genere "pop" o un intro "classico" sta un po' sopra nella media):
    // piu' finestre rappate, oppure Rapping medio >= 0,015 (folk e pop misurati: <= 0,006)
    if (best != Style::Rap && (rapShare >= 0.08 || g.rapping >= 0.015) && rap >= 0.6 * std::max(elec, other)) { best = Style::Rap; }
    const bool otherGenre = other >= 0.005 && other >= bs;
    g.style = best != Style::Neutral ? best : otherGenre ? Style::Neutral : heuristicStyle16(a, g.voice, g.subVsMid, true, seconds);
    g.byModel = best != Style::Neutral;
    g.otherGenre = best == Style::Neutral && otherGenre;
    std::vector<int> idx(Yamnet::kClasses);
    for (int k = 0; k < Yamnet::kClasses; ++k) idx[size_t(k)] = k;
    std::partial_sort(idx.begin(), idx.begin() + 8, idx.end(), [&](int x, int y) { return r.mean[size_t(x)] > r.mean[size_t(y)]; });
    for (int k = 0; k < 8; ++k) g.top.emplace_back(net->names()[size_t(idx[size_t(k)])], r.mean[size_t(idx[size_t(k)])]);
    return g;
}

ReferenceProfile describeReference(const AudioBuffer& ref) {
    ReferenceProfile r;
    r.feat = extractFeatures(ref);
    r.prod = describeProduction(ref);
    r.valid = r.feat.valid;
    return r;
}
// ======== fine 1.6 ML ========

// 1.3: lavoro a stadi, come in una catena analogica da mastering: tanti piccoli interventi invece di uno grande.
// Per genere: riduzione media del Glue sulle parti forti, attacco del Glue, drive del nastro, quanti dB di picchi
// prende il clipper prima del limitatore, percentile e rapporto massimo del multibanda (solo controllo).
// limBudget: dB medi che il limitatore puo' togliere nelle parti forti (oltre, il loudness lo fanno clipper e stadi prima);
// glueHpf: passa-alto del rivelatore del Glue (cassa e 808 non fanno pompare voce e mix); limRelease: rilascio minimo (ms);
// lraKeep: quota della LRA del mix che il master deve conservare (macrodinamica)
// 1.5: colorGr = riduzione del compressore colorato (stile vari-mu da mastering); mb = multibanda solo se serve davvero.
// Studio sul 17 marzo (coerenza mix -> master per banda): il multibanda con attacco 30 ms / rilascio 150 ms distorceva
// l'808 (residuo 60-150 Hz -9,7 dB contro -13,3 del master di Feliciano, -16 senza multibanda); clipper a 6 dB e nastro
// sommavano saturazione. Ora il loudness viene dai compressori lenti (Glue + Colore, ~2 dB ciascuno, come la catena
// BC2 + vari-mu di Feliciano), il clipper prende al massimo 3 dB e il limitatore 4.
struct StageProfile { double glueGr, glueAttack, glueRatio, tapeDrive, tapeMix, clipDb, mbPercentile, mbRatioMax, limBudget, glueHpf, limRelease, lraKeep, colorGr; bool mb; };
static StageProfile stageProfile(Style s) {
    switch (s) {
        case Style::Rap:        return {2.0, 30, 4.0, 0.0, 0, 3.0, 95, 1.5, 4.0, 120, 100, 0.8, 1.5, false};
        case Style::Electronic: return {2.0, 10, 4.0, 0.0, 0, 3.0, 95, 1.5, 4.0, 110, 100, 0.8, 1.5, false};
        case Style::Ambient:    return {1.0, 30, 1.5, 0.0, 0, 1.0, 97, 1.2, 1.0, 60, 200, 0.85, 1.0, false};
        case Style::Classical:  return {0.5, 30, 1.5, 0.0, 0, 0.0, 99, 1.2, 0.5, 40, 300, 0.9, 0.0, false};
        default:                return {1.5, 30, 2.0, 0.0, 0, 2.0, 97, 1.3, 3.0, 90, 120, 0.8, 1.5, true};
    }
}

// Riduzione media del Glue (dB) sulle parti forti del brano (meta' piu' forte delle finestre da 400 ms)
static double glueAverageGr(const AudioBuffer& e, Params p) {
    GlueCompressor g;
    g.prepare(e.sampleRate);
    p.glueOn = 1; p.glueMix = 100; p.glueMakeup = 0;
    g.update(p);
    const size_t win = std::max<size_t>(1, size_t(0.4 * e.sampleRate));
    std::vector<std::pair<double, double>> w;  // (energia, riduzione media) per finestra
    double en = 0, gr = 0;
    for (size_t i = 0; i < e.frames(); ++i) {
        double a = e.l[i], b = e.r[i];
        en += a * a + b * b;
        g.process(a, b);
        gr += g.grDb();
        if ((i + 1) % win == 0) { w.emplace_back(en, gr / double(win)); en = gr = 0; }
    }
    if (w.empty()) return 0;
    std::sort(w.begin(), w.end(), [](const auto& x, const auto& y) { return x.first > y.first; });
    size_t n = std::max<size_t>(1, w.size() / 2);
    double s = 0;
    for (size_t i = 0; i < n; ++i) s += w[i].second;
    return s / double(n);
}

// Lavoro del limitatore (dB): media, sulle parti forti (meta' piu' forte delle finestre da 400 ms), di quanto il picco
// di ogni finestra supera il tetto prima del limitatore. Misura quanto il master viene "schiacciato" dall'ultimo stadio.
// Livelli (dB) per finestre da 1 s: banda della voce (300 Hz - 4 kHz, Mid) e bassi del beat (sotto 150 Hz)
struct BandLevels { std::vector<double> voice, low; };
static BandLevels bandLevels(const AudioBuffer& a) {
    LR4 hp, lp, lo;
    hp.setHighpass(a.sampleRate, 300); lp.setLowpass(a.sampleRate, 4000); lo.setLowpass(a.sampleRate, 150);
    const size_t win = std::max<size_t>(1, size_t(a.sampleRate));
    BandLevels v;
    double e = 0, el = 0;
    for (size_t i = 0; i < a.frames(); ++i) {
        double m = 0.5 * (a.l[i] + a.r[i]);
        double x = lp.process(hp.process(m)), y = lo.process(m);
        e += x * x; el += y * y;
        if ((i + 1) % win == 0) {
            v.voice.push_back(10 * std::log10(e / double(win) + 1e-14));
            v.low.push_back(10 * std::log10(el / double(win) + 1e-14));
            e = el = 0;
        }
    }
    return v;
}

// Stessi livelli dalla separazione: voce = voce isolata (Mid, 300 Hz - 4 kHz), "low" = il resto del mix (tutta la banda).
// Con gli stem le parti a voce sola si riconoscono anche se synth o chitarre stanno nella banda della voce.
static BandLevels stemLevels(const AudioBuffer& mix, const AudioBuffer& voc) {
    AudioBuffer rest;
    rest.sampleRate = mix.sampleRate;
    size_t n = std::min(mix.frames(), voc.frames());
    rest.l.resize(n); rest.r.resize(n);
    for (size_t i = 0; i < n; ++i) { rest.l[i] = mix.l[i] - voc.l[i]; rest.r[i] = mix.r[i] - voc.r[i]; }
    BandLevels v;
    v.voice = bandLevels(voc).voice;
    const size_t win = std::max<size_t>(1, size_t(mix.sampleRate));
    double e = 0;
    for (size_t i = 0; i < n; ++i) {
        double m = 0.5 * (rest.l[i] + rest.r[i]);
        e += m * m;
        if ((i + 1) % win == 0) { v.low.push_back(10 * std::log10(e / double(win) + 1e-14)); e = 0; }
    }
    v.voice.resize(std::min(v.voice.size(), v.low.size()));
    v.low.resize(v.voice.size());
    return v;
}

// Abbassamento della voce (dB): quanto i moduli dinamici (Glue, multibanda, clipper, limitatore) abbassano la banda della voce
// nelle parti dove entra il beat (bassi forti) rispetto a quelle a voce sola o con pochi bassi. ref = stessa catena senza dinamica.
// In mastering non deve succedere: i rapporti fra le sezioni (macrodinamica) restano quelli del mix (Katz, Mastering Audio, cap. 9;
// Bob Olhsson su Mix: lo spostamento della voce va tenuto entro circa 0,5 dB).
// Finestre (indici da 1 s) "a voce sola" (beat assente: bassi almeno 8 dB sotto la mediana) e "con il beat";
// solo finestre con la voce presente (banda della voce entro 20 dB dal massimo).
static void sparseDense(const BandLevels& ref, std::vector<size_t>& sparse, std::vector<size_t>& dense) {
    size_t n = ref.voice.size();
    double mx = -300;
    for (size_t i = 0; i < n; ++i) mx = std::max(mx, ref.voice[i]);
    std::vector<double> raw(n, -100), sm(n, -100), beat;
    for (size_t i = 0; i < n; ++i) raw[i] = ref.low[i] - ref.voice[i];
    for (size_t i = 0; i < n; ++i) {  // mediana su 3 s: un colpo isolato di basso non e' "il beat"
        double a = raw[i > 0 ? i - 1 : i], b = raw[i], c = raw[i + 1 < n ? i + 1 : i];
        sm[i] = std::max(std::min(a, b), std::min(std::max(a, b), c));
        if (ref.voice[i] > mx - 20) beat.push_back(sm[i]);
    }
    if (beat.size() < 8) return;
    std::sort(beat.begin(), beat.end());
    double med = beat[beat.size() / 2];
    for (size_t i = 1; i < n; ++i) {
        if (ref.voice[i] <= mx - 20) continue;
        if (sm[i] < med - 8) sparse.push_back(i); else if (sm[i] > med - 3) dense.push_back(i);
    }
}

static double voiceDucking(const BandLevels& ref, const AudioBuffer& out, const std::vector<size_t>& sparse,
                           const std::vector<size_t>& dense) {
    if (sparse.size() < 3 || dense.size() < 3) return 0;
    std::vector<double> o = bandLevels(out).voice;
    double s = 0, d = 0; int ns = 0, nd = 0;
    for (size_t i : sparse) if (i < o.size()) { s += o[i] - ref.voice[i]; ++ns; }
    for (size_t i : dense) if (i < o.size()) { d += o[i] - ref.voice[i]; ++nd; }
    if (ns < 3 || nd < 3) return 0;
    return std::max(0.0, s / ns - d / nd);
}

// ---------- 1.6: de-esser v3 e voce (agente de-esser: solo questo blocco, lo stadio 1b e lo stadio 7a) ----------
// Prominenza delle sibilanti con la stessa misura dei master di riferimento: frame da 20 ms del Mid, 5-11 kHz contro
// 1-4 kHz, p95 - mediana. Master rap italiani misurati (Salmo, Marracash, Gue' Pequeno): 11,7-14,5 dB. Il de-esser
// interviene solo sopra: le "s" presenti sono il suono del genere, si toccano solo quelle dure.
constexpr double kSibRefLo = 11.7, kSibRefHi = 14.5;

// energia media per frame (hop campioni) del Mid filtrato in [lo, hi] (2° ordine per lato)
static std::vector<double> sibFrames(const AudioBuffer& a, double lo, double hi, size_t hop) {
    Biquad h1, h2, l1, l2;
    const double fs = a.sampleRate;
    h1.setHighpass(fs, clampd(lo, 20, 0.45 * fs), M_SQRT1_2); h2.copyCoefs(h1);
    l1.setLowpass(fs, clampd(hi, 40, 0.45 * fs), M_SQRT1_2); l2.copyCoefs(l1);
    std::vector<double> e(hop ? a.frames() / hop : 0, 0.0);
    for (size_t i = 0; i < e.size() * hop; ++i) {
        double y = l2.process(l1.process(h2.process(h1.process(0.5 * (a.l[i] + a.r[i])))));
        e[i / hop] += y * y / double(hop);
    }
    return e;
}
static double sibDb(double e) { return 10 * std::log10(e + 1e-20); }

struct SibEvent { size_t a, b; };  // campioni

// eventi "s" sulla voce isolata (frame da 5 ms): banda 4,5-11 kHz oltre +3 dB sopra 1-4 kHz e a meno di 40 dB dal
// massimo; buchi < 15 ms uniti; tenuti gli eventi da 30 a 400 ms (la stessa regola di "precision sibilance")
static std::vector<SibEvent> sibEvents(const AudioBuffer& voc) {
    const size_t hop = std::max<size_t>(1, size_t(0.005 * voc.sampleRate));
    std::vector<double> s = sibFrames(voc, 4500, 11000, hop), v = sibFrames(voc, 1000, 4000, hop);
    double mx = -200;
    for (double e : s) mx = std::max(mx, sibDb(e));
    std::vector<char> on(s.size());
    for (size_t i = 0; i < s.size(); ++i) on[i] = sibDb(s[i]) - sibDb(v[i]) > 3 && sibDb(s[i]) > mx - 40;
    std::vector<SibEvent> ev;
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

struct SibPlan {
    bool on = false;
    double prom = NAN;      // p95 - mediana del mix (misura dei master di riferimento)
    double promS = NAN;     // mediana dei frame delle "s" della voce meno la mediana del mix
    double freq = 6500, lo = 4500, hi = 11000, thr = -30, sens = 35;
    double fromS = 0;       // quota del 5 % piu' brillante dei frame che sta nelle "s" della voce
    int events = 0;
    bool fromVoice = false;
};

// mixEq: il mix come lo sente il de-esser (guadagno d'ingresso ed EQ prima di lui). voc: voce isolata o nullptr.
static SibPlan planSibilance(const AudioBuffer& mixEq, const AudioBuffer* voc) {
    SibPlan pl;
    const double fs = mixEq.sampleRate;
    const size_t h20 = std::max<size_t>(1, size_t(0.02 * fs)), h5 = std::max<size_t>(1, size_t(0.005 * fs));
    std::vector<double> s20 = sibFrames(mixEq, 5000, 11000, h20), v20 = sibFrames(mixEq, 1000, 4000, h20);
    std::vector<double> r20;
    std::vector<char> act(s20.size(), 0);
    for (size_t i = 0; i < s20.size(); ++i)
        if (v20[i] > 1e-9) { r20.push_back(sibDb(s20[i]) - sibDb(v20[i])); act[i] = 1; }
    if (r20.size() < 50) return pl;
    const double med = percentile(r20, 0.5);
    pl.prom = percentile(r20, 0.95) - med;
    std::vector<SibEvent> ev;
    if (voc && voc->frames() > 0 && std::fabs(voc->sampleRate - fs) < 1) ev = sibEvents(*voc);
    pl.events = int(ev.size());
    pl.fromVoice = voc && ev.size() >= 8;
    if (!pl.fromVoice) {
        // senza voce isolata: si accende solo oltre il riferimento (+0,5 dB); soglia di livello sul livello tipico della
        // banda + 6 dB (gli acuti che non escono dal loro solito non si toccano)
        pl.promS = pl.prom;
        pl.on = pl.prom > kSibRefHi + 0.5;
        std::vector<double> lv;
        for (double e : sibFrames(mixEq, 4500, 11000, h5)) if (sibDb(e) > -80) lv.push_back(sibDb(e));
        pl.thr = lv.size() > 100 ? clampd(std::round(percentile(lv, 0.5) + 6), -60, 0) : -30;
        return pl;
    }
    // 1. quanto sporgono le "s" della voce nel mix: p95 dei frame da 20 ms dentro le "s" meno la mediana di tutto il mix
    std::vector<char> inS(s20.size(), 0), nearS(mixEq.frames() / h5 + 1, 0);
    for (const SibEvent& e : ev) {
        for (size_t k = e.a / h20; k < std::min(inS.size(), e.b / h20 + 1); ++k) inS[k] = 1;
        size_t m = size_t(0.06 * fs);
        for (size_t k = (e.a > m ? e.a - m : 0) / h5; k < std::min(nearS.size(), (e.b + m) / h5 + 1); ++k) nearS[k] = 1;
    }
    std::vector<double> rs;
    for (size_t i = 0; i < s20.size(); ++i) if (inS[i] && act[i]) rs.push_back(sibDb(s20[i]) - sibDb(v20[i]));
    pl.promS = rs.size() >= 8 ? percentile(rs, 0.5) - med : NAN;  // la "s" tipica della voce sopra la mediana del mix
    {   // quota del 5 % piu' alto dei frame che cade nelle "s" della voce (il resto: hi-hat, piatti, synth)
        const double p95 = med + pl.prom;
        int top = 0, topS = 0;
        for (size_t i = 0; i < s20.size(); ++i)
            if (act[i] && sibDb(s20[i]) - sibDb(v20[i]) >= p95) { ++top; topS += inS[i]; }
        pl.fromS = top ? double(topS) / top : 0;
    }
    // 2. banda: spettro medio della voce dentro le "s" (FFT 1024), picco tra 3 e 12 kHz, punti a -6 dB
    {
        const int N = 1024;
        Fft fft(N);
        std::vector<std::complex<double>> buf(N);
        std::vector<double> pw(N / 2, 0.0);
        int nf = 0;
        for (const SibEvent& e : ev)
            for (size_t st = e.a; st + N <= std::min(e.b + N / 2, voc->frames()); st += N / 2) {
                for (int i = 0; i < N; ++i) {
                    double w = 0.5 - 0.5 * std::cos(2 * kPi * i / N);
                    buf[size_t(i)] = w * 0.5 * (voc->l[st + size_t(i)] + voc->r[st + size_t(i)]);
                }
                fft.transform(buf.data());
                for (int b = 0; b < N / 2; ++b) pw[size_t(b)] += std::norm(buf[size_t(b)]);
                ++nf;
            }
        if (nf > 0) {
            // media su 1/3 di ottava
            auto band = [&](double f) {
                double lo = f / 1.122, hi = f * 1.122, e = 0; int n = 0;
                for (int b = std::max(1, int(lo * N / fs)); b <= std::min(N / 2 - 1, int(hi * N / fs)); ++b) { e += pw[size_t(b)]; ++n; }
                return n ? sibDb(e / n) : -200.0;
            };
            double fpk = 6500, pk = -200;
            for (double f = 3000; f <= std::min(12000.0, 0.45 * fs); f *= 1.0293) { double d = band(f); if (d > pk) { pk = d; fpk = f; } }
            double lo = fpk, hi = fpk;
            while (lo > 2000 && band(lo / 1.0293) > pk - 6) lo /= 1.0293;
            while (hi < std::min(16000.0, 0.45 * fs) && band(hi * 1.0293) > pk - 6) hi *= 1.0293;
            pl.lo = clampd(std::round(lo / 100) * 100, 3000, 8000);
            pl.hi = clampd(std::round(hi / 100) * 100, std::max(6000.0, pl.lo * 1.4), 16000);
            pl.freq = clampd(std::round(fpk / 100) * 100, std::max(3000.0, pl.lo), std::min(12000.0, pl.hi));
        }
    }
    // 3. soglia di livello: le "s" contano solo sopra gli acuti del beat. p95 della banda (frame da 5 ms) lontano
    //    dalle "s"; deessThr = p95 + 3 dB (il de-esser si spegne 6 dB sotto la soglia)
    {
        std::vector<double> e5 = sibFrames(mixEq, pl.lo, pl.hi, h5), bg;
        for (size_t k = 0; k < e5.size(); ++k) if (!nearS[k] && sibDb(e5[k]) > -80) bg.push_back(sibDb(e5[k]));
        double b95 = bg.size() > 100 ? percentile(bg, 0.95) : -60;
        pl.thr = clampd(std::round(b95 + 3), -60, 0);
    }
    // 4. decisione: sotto il riferimento niente; se il 5 % piu' brillante del mix non e' fatto dalle "s" della voce
    //    (meno di un terzo), la brillantezza viene dal beat e il de-esser non serve. La sensibilita' la sceglie
    //    autoMaster provando il de-esser (tuneSibilance).
    pl.on = pl.prom > kSibRefLo && pl.fromS >= 0.33;
    return pl;
}

// Sensibilita': dentro il riferimento solo le "s" piu' dure (35 %); oltre, la piu' bassa che riporta il mix (p95 -
// mediana) entro 14 dB, provata davvero col de-esser (bisezione 35-80 %). base: i parametri del mix con il piano applicato.
static double tuneSibilance(const AudioBuffer& in, Params q, const SibPlan& pl, double& promOut) {
    q.compOn = q.widthOn = q.limiterOn = q.glueOn = q.colorOn = q.satOn = q.transOn = q.clipOn = 0;
    q.gain = 0;
    auto measure = [&](double sens) {
        q.deessSens = sens;
        AudioBuffer o = renderFast(in, q);
        const size_t h20 = std::max<size_t>(1, size_t(0.02 * o.sampleRate));
        std::vector<double> s = sibFrames(o, 5000, 11000, h20), v = sibFrames(o, 1000, 4000, h20), r;
        for (size_t i = 0; i < s.size(); ++i) if (v[i] > 1e-9) r.push_back(sibDb(s[i]) - sibDb(v[i]));
        return r.size() < 50 ? 0.0 : percentile(r, 0.95) - percentile(r, 0.5);
    };
    double sens = 35;
    promOut = measure(sens);
    if (pl.prom <= kSibRefHi || promOut <= kSibRefHi - 0.5) return sens;
    double lo = 35, hi = 80, ph = measure(hi);
    if (ph > kSibRefHi - 0.5) { promOut = ph; return hi; }  // anche all'80 % resta sopra: si tiene l'80 % (dolce comunque)
    promOut = ph;
    for (int it = 0; it < 4; ++it) {
        double mid = 0.5 * (lo + hi), pm = measure(mid);
        if (pm <= kSibRefHi - 0.5) { hi = mid; promOut = pm; } else lo = mid;
    }
    return std::round(hi);
}

// imposta il de-esser v3 dal piano
static void applySibilance(Params& p, const SibPlan& pl) {
    p.deessOn = 1; p.deessAlgo = 1; p.deessMode = 0; p.deessAuto = 1;
    p.deessFreq = pl.freq; p.deessBandLo = pl.lo; p.deessBandHi = pl.hi; p.deessThr = pl.thr;
    p.deessSens = std::round(pl.sens); p.deessAmount = 50; p.deessRange = 6; p.deessSmooth = 50;
    p.deessVoiced = 0; p.deessMix = 100; p.deessOut = 0; p.deessLookahead = 2;
}
// ---------- fine del blocco de-esser v3 e voce ----------

static double limiterWork(const AudioBuffer& in, Params p) {
    p.limiterOn = 0;
    AudioBuffer o = renderFast(in, p);
    const size_t win = std::max<size_t>(1, size_t(0.4 * o.sampleRate));
    std::vector<std::pair<double, double>> w;
    double e = 0, pk = 0;
    for (size_t i = 0; i < o.frames(); ++i) {
        double a = o.l[i], b = o.r[i];
        e += a * a + b * b;
        pk = std::max(pk, std::max(std::fabs(a), std::fabs(b)));
        if ((i + 1) % win == 0) { w.emplace_back(e, std::max(0.0, linToDb(pk) - p.ceiling)); e = pk = 0; }
    }
    if (w.empty()) return 0;
    std::sort(w.begin(), w.end(), [](const auto& x, const auto& y) { return x.first > y.first; });
    size_t n = std::max<size_t>(1, w.size() / 2);
    double s = 0;
    for (size_t i = 0; i < n; ++i) s += w[i].second;
    return s / double(n);
}

// Picco (dBFS) davanti al clipper: 99 % dei picchi da 10 ms, senza guadagno finale, clipper e limitatore
static double preClipPeak(const AudioBuffer& in, Params p) {
    p.limiterOn = 0; p.clipOn = 0; p.gain = 0;
    AudioBuffer o = renderFast(in, p);
    const size_t win = std::max<size_t>(1, size_t(0.01 * o.sampleRate));
    std::vector<double> v;
    double pk = 0;
    for (size_t i = 0; i < o.frames(); ++i) {
        pk = std::max(pk, std::max(std::fabs(double(o.l[i])), std::fabs(double(o.r[i]))));
        if ((i + 1) % win == 0) { if (pk > 1e-5) v.push_back(linToDb(pk)); pk = 0; }
    }
    return percentile(v, 0.99);
}

// 1.5: riduzione media (dB) di un compressore sulle parti forti (meta' piu' forte delle finestre da 400 ms), misurata
// come differenza di livello fra ingresso e uscita con il solo modulo acceso (guadagno d'uscita 0).
static double moduleAverageGr(const AudioBuffer& e, const Params& only) {
    AudioBuffer o = renderFast(e, only);
    const size_t win = std::max<size_t>(1, size_t(0.4 * e.sampleRate));
    std::vector<std::pair<double, double>> w;
    double ei = 0, eo = 0;
    for (size_t i = 0; i < e.frames(); ++i) {
        ei += double(e.l[i]) * e.l[i] + double(e.r[i]) * e.r[i];
        eo += double(o.l[i]) * o.l[i] + double(o.r[i]) * o.r[i];
        if ((i + 1) % win == 0) { if (ei > 1e-9) w.emplace_back(ei, 10 * std::log10(ei / std::max(eo, 1e-20))); ei = eo = 0; }
    }
    if (w.empty()) return 0;
    std::sort(w.begin(), w.end(), [](const auto& x, const auto& y) { return x.first > y.first; });
    size_t n = std::max<size_t>(1, w.size() / 2);
    double s = 0;
    for (size_t i = 0; i < n; ++i) s += w[i].second;
    return s / double(n);
}
// Parametri con tutti i moduli spenti (EQ neutri, limitatore spento): base per accendere un modulo alla volta
static Params allOff(Params p) {
    p.inputGain = 0; p.gain = 0;
    p.eqOn = 0; p.msOn = 0; p.compOn = 0; p.widthOn = 0; p.limiterOn = 0;
    p.deessOn = 0; p.transOn = 0; p.satOn = 0; p.clipOn = 0; p.glueOn = 0; p.peqOn = 0; p.colorOn = 0;
    removeExtraInstances(p);  // 1.6: anche le istanze 2 e 3
    return p;
}

// 1.5: distorsione (non linearita') di una catena, per banda: coerenza fra un riferimento senza dinamica e l'uscita,
// calcolata su blocchi di 1 s (cosi' i movimenti lenti dei compressori non contano). Valore = energia dell'uscita non
// spiegata linearmente, in dB sotto il segnale (mediana dei blocchi). Piu' alto = piu' sporco. Bande: 50-150, 150-500,
// 500-4000, 4000-12000 Hz. Sul 17 marzo: master di Feliciano bassi -13,3; PRECISION 1.4 bassi -9,7 (808 distorto).
Distortion distortion(const AudioBuffer& ref, const AudioBuffer& out) {
    Distortion d;
    const int N = 2048, H = N / 2;
    const double fs = ref.sampleRate, edges[5] = {50, 150, 500, 4000, 12000};
    const size_t n = std::min(ref.frames(), out.frames());
    if (n < size_t(4 * fs)) return d;
    Fft fft(N);
    std::vector<double> w(N);
    for (int i = 0; i < N; ++i) w[size_t(i)] = 0.5 - 0.5 * std::cos(2 * M_PI * i / N);
    const int blk = std::max(8, int(fs / H));  // circa 1 s
    const int K = int(edges[4] * N / fs) + 1;
    std::vector<std::complex<double>> a(N), b(N);
    std::vector<std::complex<double>> sxy(static_cast<size_t>(K));
    std::vector<double> sxx(static_cast<size_t>(K)), syy(static_cast<size_t>(K));
    std::vector<double> res[4];
    int cnt = 0;
    auto flush = [&]() {
        for (int band = 0; band < 4; ++band) {
            int k0 = int(edges[band] * N / fs), k1 = int(edges[band + 1] * N / fs);
            double num = 0, den = 0;
            for (int k = k0; k < k1 && k < K; ++k) {
                double c = std::norm(sxy[size_t(k)]) / (sxx[size_t(k)] * syy[size_t(k)] + 1e-60);
                num += (1 - std::min(1.0, c)) * syy[size_t(k)];
                den += syy[size_t(k)];
            }
            if (den > 1e-9) res[band].push_back(10 * std::log10(std::max(1e-9, num / den)));
        }
        std::fill(sxy.begin(), sxy.end(), 0.0); std::fill(sxx.begin(), sxx.end(), 1e-30); std::fill(syy.begin(), syy.end(), 1e-30);
        cnt = 0;
    };
    std::fill(sxx.begin(), sxx.end(), 1e-30); std::fill(syy.begin(), syy.end(), 1e-30);
    for (size_t s0 = 0; s0 + size_t(N) <= n; s0 += size_t(H)) {
        for (int i = 0; i < N; ++i) {
            size_t j = s0 + size_t(i);
            a[size_t(i)] = 0.5 * (double(ref.l[j]) + ref.r[j]) * w[size_t(i)];
            b[size_t(i)] = 0.5 * (double(out.l[j]) + out.r[j]) * w[size_t(i)];
        }
        fft.transform(a.data());
        fft.transform(b.data());
        for (int k = 0; k < K; ++k) {
            sxy[size_t(k)] += std::conj(a[size_t(k)]) * b[size_t(k)];
            sxx[size_t(k)] += std::norm(a[size_t(k)]);
            syy[size_t(k)] += std::norm(b[size_t(k)]);
        }
        if (++cnt == blk) flush();
    }
    for (int band = 0; band < 4; ++band) { double m = percentile(res[band], 0.5); if (std::isfinite(m)) d.v[band] = m; }
    return d;
}

// 1.5: "se un EQ deve esaltare, che sia passivo". Ogni esaltazione dell'EQ pulito (mensola bassa, medio-bassi, presenza,
// aria) passa all'EQ passivo, con il guadagno che da' la stessa energia nella regione della banda (misurata su rumore).
// I tagli restano nell'EQ pulito.
static double regionGainDb(const AudioBuffer& noise, const AudioBuffer& outN, double f0, double f1) {
    // differenza di energia (dB) nella regione f0..f1 fra uscita e rumore d'ingresso, mediata su finestre da 8192
    const int N = 8192;
    Fft fft(N);
    std::vector<std::complex<double>> a(N), b(N);
    double ei = 1e-30, eo = 1e-30;
    int k0 = std::max(1, int(f0 * N / noise.sampleRate)), k1 = std::min(N / 2, int(f1 * N / noise.sampleRate));
    for (size_t s0 = size_t(N); s0 + size_t(N) <= noise.frames(); s0 += size_t(N)) {
        for (int i = 0; i < N; ++i) {
            double w = 0.5 - 0.5 * std::cos(2 * M_PI * i / N);
            a[size_t(i)] = double(noise.l[s0 + size_t(i)]) * w;
            b[size_t(i)] = double(outN.l[s0 + size_t(i)]) * w;
        }
        fft.transform(a.data()); fft.transform(b.data());
        for (int k = k0; k <= k1; ++k) { ei += std::norm(a[size_t(k)]); eo += std::norm(b[size_t(k)]); }
    }
    return 10 * std::log10(eo / ei);
}
static double nearestStep(double f, std::initializer_list<double> steps) {
    double best = *steps.begin();
    for (double s : steps) if (std::fabs(std::log(s / f)) < std::fabs(std::log(best / f))) best = s;
    return best;
}
static void boostsToPassive(Params& p, double fs, std::vector<std::string>& notes) {
    if (p.eqOn < 0.5) return;
    AudioBuffer noise;
    noise.sampleRate = fs;
    size_t n = size_t(3.0 * fs);
    noise.l.resize(n); noise.r.resize(n);
    uint32_t seed = 12345;
    for (size_t i = 0; i < n; ++i) { seed = seed * 1664525u + 1013904223u; noise.l[i] = noise.r[i] = float((double(seed) / 4294967296.0 - 0.5) * 0.1); }
    const Params off = allOff(p);
    auto cleanGain = [&](double Params::*g, double f0, double f1) {
        Params q = off; q.eqOn = 1; q.hpfFreq = 0;
        q.lowShelfGain = q.lowMidGain = q.highMidGain = q.highShelfGain = 0;
        q.lowShelfDyn = q.lowMidDyn = q.highMidDyn = q.highShelfDyn = 0;
        q.*g = p.*g;
        return regionGainDb(noise, render(noise, q), f0, f1);
    };
    auto passiveGain = [&](double Params::*bf, double fv, double Params::*bg, double gv, double f0, double f1, double q0 = -1) {
        Params q = off; q.peqOn = 1; q.peqOut = 0;
        q.peqLfBoost = q.peqLcCut = q.peqMcCut = q.peqMbBoost = q.peqHbBoost = q.peqHcCut = 0;
        q.*bf = fv; q.*bg = gv;
        if (q0 > 0) q.peqHbQ = q0;
        return regionGainDb(noise, render(noise, q), f0, f1);
    };
    // la stessa energia nella regione: bisezione sul guadagno passivo
    auto match = [&](double Params::*bf, double fv, double Params::*bg, double maxG, double want, double f0, double f1, double q0 = -1) {
        double lo = 0, hi = maxG;
        if (passiveGain(bf, fv, bg, hi, f0, f1, q0) < want) return hi;
        for (int it = 0; it < 12; ++it) {
            double m = 0.5 * (lo + hi);
            if (passiveGain(bf, fv, bg, m, f0, f1, q0) < want) lo = m; else hi = m;
        }
        return std::round(0.5 * (lo + hi) * 10) / 10;
    };
    bool any = false;
    std::string what;
    if (p.lowShelfGain > 0.2) {
        double f0 = 25, f1 = p.lowShelfFreq, want = cleanGain(&Params::lowShelfGain, f0, f1);
        p.peqLfFreq = nearestStep(0.7 * p.lowShelfFreq, {10, 15, 18, 26, 40, 54, 80, 120, 180, 240, 380, 550});
        p.peqLfBoost = match(&Params::peqLfFreq, p.peqLfFreq, &Params::peqLfBoost, 17, want, f0, f1);
        what += fmt(" low %+.1f dB", p.peqLfBoost) + fmt(" at %.0f Hz;", p.peqLfFreq);
        p.lowShelfGain = 0; any = true;
    }
    double mbF = 0;
    if (p.lowMidGain > 0.2) mbF = p.lowMidFreq;
    else if (p.highMidGain > 0.2 && p.highMidFreq <= 4800) mbF = p.highMidFreq;
    if (mbF > 0) {
        bool low = p.lowMidGain > 0.2;
        double Params::*g = low ? &Params::lowMidGain : &Params::highMidGain;
        double f0 = mbF / 1.6, f1 = mbF * 1.6, want = cleanGain(g, f0, f1);
        p.peqMbFreq = nearestStep(mbF, {220, 320, 470, 720, 1000, 1300, 1800, 2300, 2800, 3300, 4000, 4800});
        p.peqMbBoost = match(&Params::peqMbFreq, p.peqMbFreq, &Params::peqMbBoost, 10, want, f0, f1);
        what += fmt(" mids %+.1f dB", p.peqMbBoost) + fmt(" at %.0f Hz;", p.peqMbFreq);
        p.*g = 0; any = true;
    }
    if (p.highShelfGain > 0.2 || (p.highMidGain > 0.2 && p.highMidFreq > 4800)) {
        bool shelf = p.highShelfGain > 0.2;
        double fc = shelf ? p.highShelfFreq : p.highMidFreq;
        double Params::*g = shelf ? &Params::highShelfGain : &Params::highMidGain;
        double f0 = shelf ? fc : fc / 1.6, f1 = std::min(16000.0, shelf ? 16000.0 : fc * 1.6), want = cleanGain(g, f0, f1);
        p.peqHbFreq = nearestStep(shelf ? std::min(20000.0, fc * 1.3) : fc, {3000, 5000, 7000, 8600, 10000, 12000, 13000, 15000, 16000, 17000, 18000, 20000});
        double q0 = shelf ? 0.8 : 0.45;
        p.peqHbQ = q0;
        p.peqHbBoost = match(&Params::peqHbFreq, p.peqHbFreq, &Params::peqHbBoost, 12.5, want, f0, f1, q0);
        what += fmt(" highs %+.1f dB", p.peqHbBoost) + fmt(" at %.0f Hz;", p.peqHbFreq);
        p.*g = 0; any = true;
    }
    if (any) {
        p.peqOn = 1;
        if (!what.empty()) what.pop_back();
        notes.push_back("Boosts on the passive EQ (broad curves, a touch of colour), cuts on the clean EQ:" + what + ".");
    }
}

AutoResult autoMaster(const AudioBuffer& in, const AutoOptions& opt, const Params& base) {
    AutoResult res;
    const auto t0 = std::chrono::steady_clock::now();
    const bool dbgTime = std::getenv("PRECISION_DEBUG") != nullptr;
    // 1.6: avanzamento complessivo 0..1 per la barra in percentuale dell'interfaccia. Le tappe vengono dai tempi misurati
    // degli stadi (brano rap di 170 s: analisi ~7 %, stadio 5 ~16 %, machine learning ~55 %, voce ~10 %, render finale ~7 %).
    // Le fasce sono fisse, cosi' l'interfaccia sa che cosa sta facendo: 0,25-0,80 = machine learning (ottimizzatore),
    // 0,80-0,93 = voce (separazione e protezione), oltre 0,93 = render finale. L'avanzamento non torna mai indietro.
    double progLast = 0;
    auto report = [&](double v) {
        if (!opt.progress) return;
        v = std::min(1.0, std::max(progLast, v));
        if (v - progLast < 0.002 && v < 1.0 && progLast > 0) return;
        progLast = v;
        opt.progress(v);
    };
    auto tick = [&](const char* what) {  // tempi degli stadi (solo con PRECISION_DEBUG) e tappe dell'avanzamento
        if (dbgTime) std::fprintf(stderr, "time %6.1f s  %s   (render %d / %.1f s, analyze %d / %.1f s)\n", std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(), what,
                                  gProfRender.load(), gProfRenderUs.load() * 1e-6, gProfAnalyze.load(), gProfAnalyzeUs.load() * 1e-6);
        static const struct { const char* n; double v; } kSteps[] = {
            {"stage 0", 0.03}, {"stage 1", 0.04}, {"stage 2", 0.08}, {"stage 3", 0.085}, {"stage 4", 0.09}, {"stage 5", 0.10},
            {"stage 6", 0.25}, {"stage 7a", 0.80}, {"stage 7", 0.84}, {"final render", 0.93}};
        for (const auto& k : kSteps)
            if (std::strcmp(k.n, what) == 0) report(k.v);
    };
    report(0.005);
    Params p = base;
    res.before = analyze(in);
    const Analysis& A = res.before;
    const double fs = in.sampleRate;
    // 1.6 ML: versione degli algoritmi di machine learning (riconoscimento, uso del riferimento, ottimizzatore)
    const int mlv = opt.mlVersion ? opt.mlVersion : mlVersionDefault();
    const ReferenceProfile* refProf = (mlv >= 16 && opt.reference && opt.referenceProfile && opt.referenceProfile->valid) ? opt.referenceProfile : nullptr;

    if (!std::isfinite(A.integrated)) {
        res.notes.push_back("The track is silent: nothing processed.");
        p.eqOn = p.compOn = p.widthOn = p.msOn = 0;
        p.gain = 0;
        res.params = p;
        res.output = render(in, p);
        res.after = analyze(res.output);
        return res;
    }

    // separazione della voce in parallelo agli stadi (serve solo al passo 7)
    std::future<std::shared_ptr<AudioBuffer>> vocFut;
    auto sepProg = std::make_shared<std::atomic<double>>(0.0);
    if (opt.separator && opt.separator->ok()) {
        const DemucsVocals* sep = opt.separator;
        int th = opt.separateThreads;
        vocFut = std::async(std::launch::async, [&in, sep, th, sepProg]() -> std::shared_ptr<AudioBuffer> {
            auto v = std::make_shared<AudioBuffer>();
            std::string err;
            if (!sep->separate(in, *v, err, [sepProg](double x) { sepProg->store(x); }, 0, th)) {
                std::fprintf(stderr, "FCP PRECISION: voice separation: %s\n", err.c_str());
                return nullptr;
            }
            return v;
        });
    }

    Style st = opt.style;
    if (st == Style::Auto) {
        StyleGuess gs = guessStyle(in, A, opt.classifier, mlv);
        st = gs.style;
        res.styleGuessed = true;
        res.voice = gs.voice;
        res.guess = gs;
        if (gs.model) {
            res.notes.push_back(std::string("Genre recognized: ") + styleProfile(st).name
                                + (gs.byModel ? fmt(" (YAMNet model, %.0f %%).", 100 * gs.genre[int(st)])
                                   : gs.otherGenre ? std::string(" (the model hears another genre, such as pop, rock or folk: neutral profile).")
                                                   : std::string(" (no clear genre from the model: estimated from dynamics and bass).")));
            res.notes.push_back(fmt("Voice: speech %.0f %%, ", 100 * gs.speech) + fmt("singing %.0f %%, ", 100 * gs.singing)
                                + fmt("rap %.0f %%.", 100 * gs.rapping));
        } else {
            res.notes.push_back(std::string("Genre estimated: ") + styleProfile(st).name
                                + fmt(" (from dynamics, bass and voice: voice %.0f %%, sub-bass %+.1f dB vs mids).", 100 * gs.voice, gs.subVsMid));
        }
    } else {
        res.notes.push_back(std::string("Profile: ") + styleProfile(st).name + ".");
    }
    const StyleProfile& pf = styleProfile(st);
    const StageProfile sp = stageProfile(st);
    res.style = st;
    // ordine della catena dell'assistente (se l'utente non ne ha scelto uno), come una catena analogica da mastering:
    // EQ M/S, EQ pulito (tagli), EQ passivo (esaltazioni), de-esser, Glue (bus), compressore colorato, multibanda,
    // saturazione, transienti, stereo, clipper; poi guadagno e limitatore
    if (std::lround(base.chainOrder) == 0 && std::lround(base.peqPos) == 2 && std::lround(base.colorPos) == 5) {
        // 1.6: solo gli 11 moduli della 1.5; le istanze 2 e 3 restano dove le ha messe l'utente (docs/beta/ISTANZE.md)
        int o[kBaseModCount] = {ModMs, ModEq, ModPeq, ModDeess, ModGlue, ModColor, ModComp, ModSat, ModTrans, ModWidth, ModClip};
        encodeChain(o, p.chainOrder, p.peqPos, p.colorPos);
    }
    // 1.5: con la voce (rap, pop) l'EQ non toglie le "s": aria mai sotto -1 dB, presenza mai sotto -1,5 dB
    auto protectHighs = [&](Params& q) {
        if (res.voice < 0.35 && st != Style::Rap) return;
        q.highShelfGain = std::max(q.highShelfGain, -1.0);
        q.highMidGain = std::max(q.highMidGain, -1.5);
        q.msSideHighGain = std::max(q.msSideHighGain, -1.0);
    };
    tick("stage 0");
    // 0. Gain staging (come in analogico: la catena si colpisce a livello nominale, circa -18 LUFS = 0 VU):
    //    soglie di Glue, multibanda, nastro e clipper lavorano dove sono pensate e il limitatore non deve fare tutto.
    if (std::fabs(base.inputGain) < 1e-9) {
        p.inputGain = clampd(std::round(-18.0 - A.integrated), -12, 18);
        if (std::fabs(p.inputGain) >= 1) res.notes.push_back(fmt("Gain staging: input %+.0f dB, the chain works at about -18 LUFS (0 VU).", p.inputGain));
    }
    double target = std::isfinite(opt.targetLufs) ? opt.targetLufs : pf.targetLufs;
    // 1.6 (bug del riferimento nello standalone): il loudness del riferimento serve da obiettivo solo dentro un
    // intervallo da mastering e non porta mai il brano sotto il suo loudness originale. Prima un riferimento
    // silenzioso o non masterizzato (es. -40 LUFS) diventava l'obiettivo e il master usciva 10-20 dB piu' basso.
    if (opt.reference && opt.useReferenceLoudness && std::isfinite(opt.reference->integrated)) {
        const double ref = opt.reference->integrated;
        const double floor = std::max(kRefLoudnessMin, std::isfinite(A.integrated) ? A.integrated : kRefLoudnessMin);
        const double t = clampd(ref, std::min(floor, kRefLoudnessMax), kRefLoudnessMax);
        if (std::fabs(t - ref) > 0.05)
            res.notes.push_back(fmt("Reference loudness %.1f LUFS not used as is: target %.1f LUFS", ref, t) +
                                fmt(" (a reference never makes the master quieter than the track; range %.0f to %.0f LUFS).", kRefLoudnessMin, kRefLoudnessMax));
        else
            res.notes.push_back(fmt("Target loudness from the reference: %.1f LUFS.", t));
        target = t;
    }

    tick("stage 1");
    // 1. Equalizzazione: corregge a metà gli scarti oltre la soglia del profilo, entro il suo massimo.
    double want[kBalanceBands];
    // 1.6: una banda del riferimento non misurabile prende il valore del profilo (prima: NaN in tutto l'EQ)
    bool refBalance = false;
    if (opt.reference) {
        int ok = 0;
        for (int b = 0; b < kBalanceBands; ++b) ok += std::isfinite(opt.reference->balance[b]);
        refBalance = ok >= kBalanceBands - 1;
    }
    for (int b = 0; b < kBalanceBands; ++b) {
        double r = refBalance ? opt.reference->balance[b] : NAN;
        want[b] = std::isfinite(r) ? r : pf.balance[b];
    }
    // ======== 1.6 ML (agente 4B): riferimento compresso (mp3, AAC, video): gli alti mancano e l'EQ toglierebbe aria.
    // L'aria (6-16 kHz) segue la presenza del riferimento con lo scarto aria/presenza del profilo del genere.
    // Sul banco di prova (riferimenti tagliati a 14 kHz) l'effetto resta nel rumore: spento, si accende con PRECISION_ML_LOSSYGUARD=1.
    const char* lg = std::getenv("PRECISION_ML_LOSSYGUARD");
    if (refProf && refBalance && refProf->prod.lossy && std::isfinite(want[3]) && lg && std::string(lg) == "1") {
        want[4] = want[3] + (pf.balance[4] - pf.balance[3]);
        res.notes.push_back(fmt("The reference is band-limited (%.1f kHz, like an mp3 or a video): its highs are ignored.", refProf->prod.bandwidth / 1000));
    }
    // ======== fine 1.6 ML ========
    normalizeBalance(want);
    for (int b = 0; b < kBalanceBands; ++b)
        if (!std::isfinite(want[b]) || !std::isfinite(A.balance[b])) want[b] = std::isfinite(A.balance[b]) ? A.balance[b] : 0;
    auto move = [&pf](double diff) {
        if (!std::isfinite(diff) || std::fabs(diff) < pf.eqThreshold) return 0.0;
        return clampd(0.5 * diff, -pf.eqMax, pf.eqMax);
    };
    p.eqOn = 1;
    p.hpfFreq = pf.hpf;
    p.lowShelfFreq = 90;   p.lowShelfGain = move(want[0] - A.balance[0]);
    p.lowMidFreq = 250;    p.lowMidQ = 0.7;  p.lowMidGain = move(want[1] - A.balance[1]);
    p.highMidFreq = 3500;  p.highMidQ = 0.7; p.highMidGain = move(want[3] - A.balance[3]);
    p.highShelfFreq = 10000; p.highShelfGain = move(want[4] - A.balance[4]);
    protectHighs(p);
    {
        const char* names[] = {"sub-bass (90 Hz shelf)", "bass (250 Hz)", nullptr, "presence (3.5 kHz)", "air (10 kHz shelf)"};
        double gains[] = {p.lowShelfGain, p.lowMidGain, 0, p.highMidGain, p.highShelfGain};
        for (int b = 0; b < kBalanceBands; ++b)
            if (names[b] && gains[b] != 0) res.notes.push_back(fmt("EQ %+.1f dB: ", gains[b]) + names[b]);
    }

    // 1b. De-esser (1.6: v3). Qui solo dal mix (la voce isolata non e' ancora pronta): decisione provvisoria,
    //     rifatta allo stadio 7a sulla voce isolata. Si accende solo se le sibilanti sporgono oltre i master di
    //     riferimento del rap italiano (p95 - mediana > 15 dB).
    SibPlan sibMix;
    bool sibAuto = false;  // de-esser acceso dall'assistente (lo stadio 7a puo' spegnerlo)
    {
        Params eqOnly = p;
        eqOnly.compOn = eqOnly.widthOn = eqOnly.limiterOn = 0;
        eqOnly.gain = 0;
        sibMix = planSibilance(renderFast(in, eqOnly), nullptr);
        if (sibMix.on && pf.compress) {
            applySibilance(p, sibMix);
            double po = 0;
            p.deessSens = sibMix.sens = tuneSibilance(in, p, sibMix, po);
            sibAuto = true;
        }
    }

    // 1c. Glue: compressore da bus lento (attacco 30 ms, rilascio automatico, rivelatore senza i bassi),
    //     soglia cercata in modo da ridurre in media sp.glueGr dB sulle parti forti: tiene insieme il mix.
    if (sp.glueGr > 0 && pf.compress) {
        Params eqOnly = p;
        eqOnly.compOn = eqOnly.widthOn = eqOnly.limiterOn = 0;
        eqOnly.gain = 0;
        AudioBuffer e = renderFast(in, eqOnly);
        Params g = p;
        g.glueRatio = sp.glueRatio; g.glueAttack = sp.glueAttack; g.glueAuto = 1; g.glueHpf = sp.glueHpf; g.glueRelease = 300;
        double lo = -40, hi = 0;
        for (int it = 0; it < 9; ++it) {  // piu' bassa la soglia, piu' riduzione
            g.glueThreshold = 0.5 * (lo + hi);
            if (glueAverageGr(e, g) > sp.glueGr) lo = g.glueThreshold; else hi = g.glueThreshold;
        }
        g.glueThreshold = std::round(0.5 * (lo + hi) * 2) / 2;
        p.glueOn = 1; p.glueThreshold = g.glueThreshold; p.glueRatio = g.glueRatio; p.glueAttack = g.glueAttack;
        p.glueAuto = 1; p.glueHpf = sp.glueHpf; p.glueMix = 100; p.glueMakeup = 0;
        res.notes.push_back(fmt("Glue %.1f:1, ", p.glueRatio) + fmt("threshold %.1f dB: about ", p.glueThreshold)
                            + fmt("%.1f dB of gentle bus compression on the loud parts (attack %.0f ms, auto release).", sp.glueGr, p.glueAttack));
    }

    // 1d. 1.5: compressore colorato da mastering (vari-mu con colore valvola/trasformatore): altri ~2 dB lenti sulle parti
    //     forti, dopo il Glue. E' qui che nasce la densita' del master, non nel limitatore (come nella catena analogica).
    if (sp.colorGr > 0 && pf.compress) {
        Params eqOnly = p;
        eqOnly.compOn = eqOnly.widthOn = eqOnly.limiterOn = 0;
        eqOnly.colorOn = 0;
        eqOnly.gain = 0;
        AudioBuffer e = renderFast(in, eqOnly);  // con il Glue: il colore lavora dopo
        Params c = allOff(p);
        c.colorOn = 1; c.colorRatio = 2.0; c.colorAttack = 20; c.colorRelease = 400; c.colorAuto = 1; c.colorHpf = 100;
        c.colorDrive = 0; c.colorMix = 100; c.colorMakeup = 0; c.colorMs = 0;
        double lo = -40, hi = 0;
        for (int it = 0; it < 8; ++it) {
            c.colorThreshold = 0.5 * (lo + hi);
            if (moduleAverageGr(e, c) > sp.colorGr) lo = c.colorThreshold; else hi = c.colorThreshold;
        }
        p.colorOn = 1; p.colorThreshold = std::round(0.5 * (lo + hi) * 2) / 2; p.colorRatio = c.colorRatio;
        p.colorAttack = c.colorAttack; p.colorRelease = c.colorRelease; p.colorAuto = 1; p.colorHpf = c.colorHpf;
        p.colorDrive = st == Style::Rap || st == Style::Electronic ? 20 : 12; p.colorMix = 100; p.colorMakeup = 0; p.colorMs = 0;
        res.notes.push_back(fmt("Colour compressor %.1f:1, ", p.colorRatio) + fmt("threshold %.1f dB: about ", p.colorThreshold)
                            + fmt("%.1f dB of slow vari-mu compression with tube colour %.0f %% (density without crushing).", sp.colorGr, p.colorDrive));
    }

    tick("stage 2");
    // 2. Compressione multibanda: soglia al 80° percentile dei picchi di ogni banda (finestre da 50 ms),
    //    rapporto scelto dalla dinamica (PLR) del brano.
    p.compOn = (pf.compress && sp.mb) ? 1 : 0;
    p.compMode = 0;  // multibanda: una banda sola farebbe abbassare la voce a ogni colpo di basso
    p.compLink = 100;
    p.xoverLow = 150;
    p.xoverHigh = 3000;
    double ratio = A.plr > 15 ? 2.0 : A.plr > 12 ? 1.7 : A.plr > 9 ? 1.4 : 1.15;
    ratio = clampd(std::round(std::min(ratio * pf.ratioScale, sp.mbRatioMax) * 20) / 20, 1.05, 2.5);
    if (!pf.compress) res.notes.push_back("Multiband compression off: the profile keeps the natural dynamics.");
    else if (!sp.mb) res.notes.push_back("Multiband compression off: Glue and colour compressor hold the mix, the bass stays clean.");
    else {
        Params eqOnly = p;
        eqOnly.compOn = eqOnly.widthOn = eqOnly.limiterOn = 0;  // l'EQ M/S resta come nel brano
        eqOnly.gain = 0;
        AudioBuffer e = renderFast(in, eqOnly);
        Crossover3 xo;
        xo.set(fs, p.xoverLow, p.xoverHigh);
        size_t win = std::max<size_t>(1, size_t(0.05 * fs));
        std::vector<double> lv[3];
        double pk[3] = {0, 0, 0};
        for (size_t i = 0; i < e.frames(); ++i) {
            double b0[3], b1[3];
            xo.split(0, e.l[i], b0[0], b0[1], b0[2]);
            xo.split(1, e.r[i], b1[0], b1[1], b1[2]);
            for (int b = 0; b < 3; ++b) pk[b] = std::max(pk[b], std::max(std::fabs(b0[b]), std::fabs(b1[b])));
            if ((i + 1) % win == 0) {
                for (int b = 0; b < 3; ++b) {
                    double d = linToDb(pk[b]);
                    if (d > -60) lv[b].push_back(d);
                    pk[b] = 0;
                }
            }
        }
        double thr[3];
        for (int b = 0; b < 3; ++b) {
            double t = percentile(lv[b], std::max(pf.thrPercentile, sp.mbPercentile / 100.0));  // 1.3: solo i picchi delle bande
            thr[b] = std::isfinite(t) ? clampd(t, -60, 0) : -18;
        }
        // 1.5: tempi lenti (la banda bassa non segue il ciclo dell'808 e non lo distorce)
        p.lowThreshold = thr[0];  p.lowRatio = ratio;  p.lowAttack = std::max(60.0, pf.attack[0]);  p.lowRelease = std::max(400.0, pf.release[0]);  p.lowMakeup = 0;
        p.midThreshold = thr[1];  p.midRatio = ratio;  p.midAttack = std::max(25.0, pf.attack[1]);  p.midRelease = std::max(250.0, pf.release[1]);  p.midMakeup = 0;
        p.highThreshold = thr[2]; p.highRatio = ratio; p.highAttack = std::max(8.0, pf.attack[2]); p.highRelease = std::max(150.0, pf.release[2]); p.highMakeup = 0;
        res.notes.push_back(fmt("Multiband compression %.2f:1, only on the band peaks (track dynamics: PLR %.1f dB)", ratio, A.plr));
    }

    tick("stage 3");
    // 3. Immagine stereo: bassi mono sotto 120 Hz; ampiezza verso il riferimento o entro limiti prudenti.
    p.widthOn = 1;
    p.bassMono = pf.bassMono;
    if (opt.reference && std::isfinite(opt.reference->sideToMid) && opt.reference->sideToMid > -40 && std::isfinite(A.sideToMid) && A.sideToMid > -40) {  // 1.6: un riferimento mono non stringe l'immagine
        p.width = clampd(std::pow(10.0, (opt.reference->sideToMid - A.sideToMid) / 20.0), 0.7, 1.4);
    } else if (A.sideToMid < -40) {
        p.width = 1.0;  // praticamente mono: allargare non serve
        res.notes.push_back("The track is almost mono: stereo width left unchanged.");
    } else if (A.sideToMid < -18) {
        p.width = pf.maxWidth;
    } else if (A.sideToMid > -6 || A.correlation < 0.2) {
        p.width = 0.85;
        res.notes.push_back("Very wide or poorly mono-compatible stereo: width reduced to 0.85.");
    } else {
        p.width = 1.0;
    }

    // 3b. EQ Mid/Side: taglio dei bassi sul laterale (bassMono, sopra), voce chiara solo al centro,
    //     aria sui lati se gli alti del laterale sono piu' stretti del resto dell'immagine.
    p.msOn = 1;
    p.msMidLowGain = p.msMidGain = p.msMidHighGain = p.msSideGain = p.msSideHighGain = 0;
    if (res.voice > 0.35 && p.highMidGain > 0) {
        p.msMidFreq = 3000; p.msMidQ = 0.8; p.msMidGain = p.highMidGain;
        p.highMidGain = 0;
        res.notes.push_back(fmt("M/S EQ: presence %+.1f dB on the Mid only (3 kHz), for the voice.", p.msMidGain));
    }
    if (std::isfinite(A.sideToMid) && A.sideToMid > -30 && pf.maxWidth > 1.0) {
        Biquad hm, hs, hm2, hs2;
        hm.setHighpass(fs, 6000, 0.5411961); hm2.setHighpass(fs, 6000, 1.3065630);
        hs.copyCoefs(hm); hs2.copyCoefs(hm2);
        double em = 0, es = 0;
        for (size_t i = 0; i < in.frames(); ++i) {
            double m = hm2.process(hm.process(0.5 * (in.l[i] + in.r[i]))), sd = hs2.process(hs.process(0.5 * (in.l[i] - in.r[i])));
            em += m * m; es += sd * sd;
        }
        if (em > 1e-12 && es > 1e-14) {
            double topSide = 10 * std::log10(es / em), diff = topSide - A.sideToMid;
            if (diff < -3) {
                p.msSideHighFreq = 10000;
                p.msSideHighGain = clampd(std::round(-diff * 0.25 * 2) / 2, 0.5, 2.0);
                res.notes.push_back(fmt("M/S EQ: air on the Side %+.1f dB (10 kHz shelf): the highs were narrower than the mix.", p.msSideHighGain));
            }
        }
    }
    if (p.bassMono >= 10) res.notes.push_back(fmt("M/S EQ: Side cut below %.0f Hz (mono bass).", p.bassMono));

    // 3c. Colore: nastro (alte che si comprimono per prime, head bump), livello compensato.
    if (sp.tapeDrive > 0) {
        p.satOn = 1; p.satType = 0; p.satDrive = sp.tapeDrive; p.satMix = sp.tapeMix;
        res.notes.push_back(fmt("Tape colour: drive %.1f dB, ", p.satDrive) + fmt("mix %.0f %%.", p.satMix));
    }

    tick("stage 4");
    // 4. Loudness: il guadagno davanti al limitatore viene corretto finché il brano raggiunge l'obiettivo.
    p.limiterOn = 1;
    p.limiterAuto = 1;
    p.ceiling = clampd(opt.ceiling, -6, 0);
    p.limiterRelease = sp.limRelease;  // con l'ARC: veloce sui picchi (non tocca la LRA), lento sui passaggi pieni
    p.gain = 0;
    AudioBuffer out;
    Analysis after;
    for (int it = 0; it < 6; ++it) {
        out = renderFast(in, p);
        after = analyze(out);
        if (!std::isfinite(after.integrated)) break;
        double err = target - after.integrated;
        if (std::fabs(err) < 0.1) break;
        double next = clampd(p.gain + err, -12, 24);
        if (next == p.gain) break;
        p.gain = next;
    }
    if (std::isfinite(after.integrated) && std::fabs(target - after.integrated) >= 0.1) {
        out = renderFast(in, p);
        after = analyze(out);
    }

    // 4b. Lavoro del limitatore: al massimo sp.limBudget dB nelle parti forti. Il resto del loudness lo prende il clipper
    //     sovracampionato prima del guadagno (a passi di 0,5 dB, fino a sp.clipDb), poi si rifa' il livello.
    auto relevel = [&](int maxIt = 6) {
        for (int it = 0; it < maxIt; ++it) {
            out = renderFast(in, p);
            after = analyze(out);
            if (!std::isfinite(after.integrated)) break;
            double err = target - after.integrated;
            if (std::fabs(err) < 0.1) break;
            double next = clampd(p.gain + err, -12, 24);
            if (next == p.gain) break;
            p.gain = next;
        }
    };
    double work = limiterWork(in, p);
    if (work > sp.limBudget && sp.clipDb > 0) {
        double pk = preClipPeak(in, p), amount = 0;
        p.clipOn = 1; p.clipKnee = 30; p.clipType = (st == Style::Rap || st == Style::Electronic) ? 1 : 0; p.clipOs = 1;
        while (work > sp.limBudget && amount < sp.clipDb - 1e-9) {
            amount += std::min(1.0, std::max(0.5, 0.5 * (work - sp.limBudget)));
            amount = std::min(amount, sp.clipDb);
            p.clipThreshold = clampd(std::round((pk - amount) * 10) / 10, -12, 0);
            relevel(2);
            work = limiterWork(in, p);
        }
        res.notes.push_back(fmt("Clipper at %.1f dBFS before the limiter: it takes about ", p.clipThreshold)
                            + fmt("%.1f dB of the sharpest peaks, the limiter works less.", amount));
    }
    if (work > sp.limBudget + 0.5)
        res.notes.push_back(fmt("Limiter working %.1f dB on the loud parts: for this mix a cleaner master is around ", work)
                            + fmt("%.1f LUFS.", target - (work - sp.limBudget)));
    res.limiterWork = work;

    tick("stage 5");
    // 5. Verifica: la catena intera (Glue, nastro, clipper, limitatore) sposta un po' il bilanciamento tonale.
    //    Si rimisura il risultato e si corregge l'EQ (al massimo due volte), poi si rifa' il livello.
    for (int pass = 0; pass < 2 && std::isfinite(after.integrated); ++pass) {
        bool changed = false;
        double* gains[kBalanceBands] = {&p.lowShelfGain, &p.lowMidGain, nullptr, p.msMidGain != 0 ? &p.msMidGain : &p.highMidGain, &p.highShelfGain};
        for (int b = 0; b < kBalanceBands; ++b) {
            if (!gains[b]) continue;
            double diff = want[b] - after.balance[b];
            if (!std::isfinite(diff) || std::fabs(diff) < 0.5 * pf.eqThreshold) continue;
            double g = clampd(*gains[b] + 0.7 * diff, -pf.eqMax, pf.eqMax);
            g = std::round(g * 10) / 10;
            if (std::fabs(g - *gains[b]) >= 0.1) { *gains[b] = g; changed = true; }
        }
        if (!changed) break;
        for (int it = 0; it < 6; ++it) {
            out = renderFast(in, p);
            after = analyze(out);
            if (!std::isfinite(after.integrated)) break;
            double err = target - after.integrated;
            if (std::fabs(err) < 0.1) break;
            double next = clampd(p.gain + err, -12, 24);
            if (next == p.gain) break;
            p.gain = next;
        }
        protectHighs(p);
        if (pass == 0) res.notes.push_back("Tonal balance checked after the whole chain: EQ refined.");
    }

    tick("stage 6");
    // 6. Machine learning: l'ottimizzatore regola tutti i moduli insieme verso il master "atteso" per questo mix,
    //    imparato dai master veri (riferimenti e coppie mix -> master). Poi si rifa' il livello sul brano intero.
    if (opt.model && opt.optimize && std::isfinite(after.integrated)) {
        OptimizeOptions oo;
        oo.model = opt.model;
        oo.targetLufs = target;
        oo.ceiling = p.ceiling;
        oo.maxEvals = opt.optimizeEvals;
        oo.excerptSec = opt.optimizeExcerptSec;
        if (opt.progress) oo.progress = [&](double v) { report(0.25 + 0.55 * v); };  // machine learning: 25-80 %
        oo.minLra = A.lra * sp.lraKeep;
        // 1.6 ML: bersaglio verso il riferimento solo su richiesta (PRECISION_ML_REFTARGET=1): sul banco di prova
        // (7 coppie TITTOMME, riferimento = un altro master dell'album) non migliora spettro e ampiezza, quindi resta spento
        if (refProf && std::getenv("PRECISION_ML_REFTARGET") && std::string(std::getenv("PRECISION_ML_REFTARGET")) == "1") {
            oo.reference = &refProf->feat; oo.referenceLossy = refProf->prod.lossy;
        }
        OptimizeResult r = optimizeMaster(in, p, st, oo);
        for (const auto& s : r.notes) res.notes.push_back(s);
        if (r.ran) {
            res.optimized = true;
            res.lossStart = r.lossStart;
            res.lossEnd = r.lossEnd;
            p = r.params;
            p.gain = std::round(p.gain * 10) / 10;
            protectHighs(p);
            relevel();
            res.limiterWork = limiterWork(in, p);
        }
    }

    // 6b. 1.5: esaltazioni sull'EQ passivo, poi di nuovo il livello
    {
        Params before = p;
        boostsToPassive(p, fs, res.notes);
        if (p.peqOn != before.peqOn) relevel(4);
    }

    // 6c. 1.5: guardia della saturazione. Si misura quanto la catena sporca i bassi e i medio-bassi (coerenza con un
    //     riferimento senza dinamica, Distortion). Il master di Feliciano del 17 marzo sta a -13,3 dB nei bassi:
    //     oltre -13 dB (bassi) o -11 dB (medio-bassi) si toglie prima clipper, poi loudness, a passi di 0,5 dB (max 4).
    if (std::isfinite(after.integrated)) {
        // riferimento = il mix stesso: la coerenza non cambia con l'EQ lineare, e cosi' conta tutto quel che la catena
        // aggiunge (anche EQ dinamici e colore), come la misura fatta sul master di Feliciano
        const AudioBuffer& ref = in;
        auto dirty = [&](const Distortion& d) { return std::max(d.v[0] + 13.0, d.v[1] + 11.0); };
        Distortion d0 = distortion(ref, renderFast(in, p)), d = d0;
        if (std::getenv("PRECISION_DEBUG"))
            std::fprintf(stderr, "distortion %.1f %.1f %.1f %.1f\n", d.v[0], d.v[1], d.v[2], d.v[3]);
        double lowered = 0, clipBack = 0, lfBack = 0;
        bool mbOff = false;
        // rimedi in ordine: clipper, esaltazione passiva dei bassi, multibanda, loudness. Ogni passo deve pulire davvero
        // (almeno 0,25 dB): se non serve si annulla e si passa al rimedio successivo
        int remedy = 0;
        while (dirty(d) > 0 && remedy < 4) {
            const Params prev = p;
            const double prevClip = clipBack, prevLow = lowered, prevLf = lfBack;
            const bool prevMb = mbOff;
            bool can = true;
            if (remedy == 0) { if (p.clipOn >= 0.5 && p.clipOn < 1.5 && p.clipThreshold < -0.5) { p.clipThreshold += 1.0; clipBack += 1.0; } else can = false; }
            else if (remedy == 1) { if (p.peqOn >= 0.5 && p.peqOn < 1.5 && p.peqLfBoost > 2.0) { double s1 = std::min(1.5, p.peqLfBoost - 2.0); p.peqLfBoost -= s1; lfBack += s1; } else can = false; }
            else if (remedy == 2) { if (p.compOn >= 0.5 && !mbOff) { p.compOn = 0; mbOff = true; } else can = false; }
            else { if (lowered < 4.0) { p.gain -= 0.5; lowered += 0.5; } else can = false; }
            if (!can) { ++remedy; continue; }
            if (remedy != 3 && remedy != 0) relevel(2);  // stesso loudness: si misura la sola pulizia
            AudioBuffer o = renderFast(in, p);
            Distortion dn = distortion(ref, o);
            if (std::getenv("PRECISION_DEBUG"))
                std::fprintf(stderr, "distortion remedy %d -> %.1f %.1f\n", remedy, dn.v[0], dn.v[1]);
            if (dirty(dn) > dirty(d) - 0.25) { p = prev; clipBack = prevClip; lowered = prevLow; lfBack = prevLf; mbOff = prevMb; ++remedy; continue; }
            d = dn;
        }
        if (clipBack > 0 || lowered > 0 || lfBack > 0 || mbOff) {
            out = renderFast(in, p);
            after = analyze(out);
            if (std::isfinite(after.integrated)) target = std::min(target, std::round(after.integrated * 10) / 10);
            res.notes.push_back(fmt("Saturation guard: the bass was getting dirty (%.1f dB); ", d0.v[0])
                                + (clipBack > 0 ? fmt("clipper eased %.1f dB, ", clipBack) : std::string())
                                + (lfBack > 0 ? fmt("passive low boost reduced %.1f dB, ", lfBack) : std::string())
                                + (mbOff ? std::string("multiband off, ") : std::string())
                                + (lowered > 0 ? fmt("loudness lowered %.1f dB, ", lowered) : std::string())
                                + fmt("now %.1f dB. A clean low end matters more than the last dB.", d.v[0]));
        }
        res.distortionLow = d.v[0];
    }

    // 7a. 1.6: de-esser deciso sulla voce isolata (Demucs): le "s" si trovano sulla voce, si misura quanto sporgono
    //     nel mix (stessa misura dei master di riferimento), la banda viene dallo spettro delle "s" di questa voce e la
    //     soglia di livello sta sopra gli acuti del beat (hi-hat e piatti restano intatti). Presenza e aria dell'EQ
    //     restano protette (protectHighs). Senza voce isolata vale la decisione provvisoria dello stadio 1b.
    std::shared_ptr<AudioBuffer> voc;
    if (vocFut.valid()) {  // se la separazione non ha ancora finito, la barra segue lei (80-84 %)
        while (vocFut.wait_for(std::chrono::milliseconds(200)) != std::future_status::ready)
            report(0.80 + 0.04 * sepProg->load());
        voc = vocFut.get();
    }
    tick("stage 7a");
    if (pf.compress) {
        SibPlan pl = sibMix;
        if (voc) {
            Params q = p;  // il mix come lo sente il de-esser: EQ M/S, EQ e EQ passivo prima di lui
            q.compOn = q.widthOn = q.limiterOn = q.glueOn = q.colorOn = q.satOn = q.transOn = q.clipOn = q.deessOn = 0;
            q.gain = 0;
            pl = planSibilance(renderFast(in, q), voc.get());
        }
        if (pl.fromVoice) {
            if (pl.on) {
                applySibilance(p, pl);
                double po = pl.prom;
                p.deessSens = tuneSibilance(in, p, pl, po);
                sibAuto = true;
                res.notes.push_back(fmt("De-esser v3 set on the isolated voice (Demucs, %.0f sibilants): sibilance %.1f dB", double(pl.events), pl.prom)
                                    + fmt(" -> %.1f dB (p95 - median; Italian rap masters ", po) + fmt("%.1f-%.1f dB); ", kSibRefLo, kSibRefHi)
                                    + fmt("band %.0f-%.0f Hz", pl.lo, pl.hi) + fmt(" around %.0f Hz, only above %.0f dB, ", pl.freq, pl.thr)
                                    + "so hi-hats, cymbals and air stay as they are. Only the harsh sibilants are reduced.");
            } else {
                if (sibAuto) p.deessOn = 0;
                sibAuto = false;
                if (pl.prom > kSibRefLo)
                    res.notes.push_back(fmt("De-esser off: the brightest moments of the mix (sibilance %.1f dB) come from the beat, ", pl.prom)
                                        + fmt("not from the voice (%.0f %% are sibilants on the isolated voice).", 100 * pl.fromS));
                else
                    res.notes.push_back(fmt("De-esser off: sibilance %.1f dB (p95 - median), ", pl.prom)
                                        + fmt("below the Italian rap masters (%.1f-%.1f dB). The sibilants stay present.", kSibRefLo, kSibRefHi));
            }
        } else if (sibAuto) {
            res.notes.push_back(fmt("De-esser v3 on (sibilance %.1f dB, p95 - median; Italian rap masters up to %.1f dB), ", pl.prom, kSibRefHi)
                                + fmt("threshold %.0f dB, sensitivity %.0f %%. Only the harsh sibilants are reduced.", pl.thr, p.deessSens));
        }
    }

    tick("stage 7");
    // 7. Protezione della voce: se, quando entra il beat, la catena abbassa la voce rispetto alle parti
    //    a voce sola, il master e' spinto troppo (soglia 0,7 dB). Prima si alleggerisce il Glue, poi si abbassa il loudness finche' la voce
    //    resta ferma (Katz: si limita solo quel che non si sente; i rapporti fra le sezioni non si toccano).
    if (std::isfinite(after.integrated) && (p.limiterOn >= 0.5 || p.glueOn >= 0.5 || p.compOn >= 0.5)) {
        const double kDuckMax = 0.7;
        Params rp = p;
        rp.limiterOn = 0; rp.glueOn = 0; rp.compOn = 0; rp.clipOn = 0; rp.deessOn = 0; rp.transOn = 0; rp.colorOn = 0;
        BandLevels refAll = bandLevels(renderFast(in, rp));
        std::vector<size_t> sp0, de0;
        if (voc) {  // voce isolata: parti a voce sola e con il beat riconosciute dagli stem
            BandLevels st2 = stemLevels(in, *voc);
            sparseDense(st2, sp0, de0);
            res.voiceSeparated = true;
        }
        if (sp0.size() < 3 || de0.size() < 3) {
            sp0.clear(); de0.clear();
            sparseDense(refAll, sp0, de0);
            res.voiceSeparated = false;
        }
        // spezzone da misurare: 24 s attorno al primo passaggio voce sola -> beat (o tutto il brano se corto)
        size_t t0 = 0, t1 = refAll.voice.size();
        {
            // primo punto c con almeno 6 s di beat da c in poi e almeno 4 s di voce sola negli 8 s prima
            std::vector<char> isS(t1 + 1, 0), isD(t1 + 1, 0);
            for (size_t i : sp0) isS[i] = 1;
            for (size_t i : de0) isD[i] = 1;
            for (size_t c = 4; c + 6 <= t1; ++c) {
                int nd = 0, ns = 0;
                for (size_t k = c; k < c + 6; ++k) nd += isD[k];
                for (size_t k = c >= 8 ? c - 8 : 0; k < c; ++k) ns += isS[k];
                if (nd == 6 && ns >= 3) {
                    if (t1 > 30) { t0 = c > 14 ? c - 14 : 0; t1 = std::min(t1, c + 14); }
                    break;
                }
            }
        }
        AudioBuffer seg;
        seg.sampleRate = fs;
        size_t s0 = size_t(double(t0) * fs), s1 = std::min(in.frames(), size_t(double(t1) * fs));
        seg.l.assign(in.l.begin() + long(s0), in.l.begin() + long(s1));
        seg.r.assign(in.r.begin() + long(s0), in.r.begin() + long(s1));
        BandLevels ref = bandLevels(renderFast(seg, rp));
        std::vector<size_t> spIdx, deIdx;
        for (size_t i : sp0) if (i >= t0 + 2 && i < t1) spIdx.push_back(i - t0);
        for (size_t i : de0) if (i >= t0 + 2 && i < t1) deIdx.push_back(i - t0);
        if (std::getenv("PRECISION_DEBUG")) {
            std::fprintf(stderr, "duck seg %zu-%zu (%s) sparse:", t0, t1, res.voiceSeparated ? "stems" : "bands");
            for (size_t i : spIdx) std::fprintf(stderr, " %zu", i + t0);
            std::fprintf(stderr, " dense:");
            for (size_t i : deIdx) std::fprintf(stderr, " %zu", i + t0);
            std::fprintf(stderr, "\n");
        }
        AudioBuffer so = renderFast(seg, p);
        double duck = voiceDucking(ref, so, spIdx, deIdx), duck0 = duck, lowered = 0;
        double segLoud = analyze(so).integrated;
        bool glueEased = false;
        // prima il Glue (a parita' di loudness), poi la spinta nel limitatore: e' il limitatore, spinto forte, che abbassa la voce
        // quando entra il beat. Ricerca per bisezione del guadagno piu' alto con la voce entro kDuckMax (al massimo -16 dB).
        // 1.5: anche il compressore colorato (a banda intera) abbassa la voce quando entra il beat: si allentano insieme
        auto canEase = [&]() { return (p.glueOn >= 0.5 && p.glueThreshold < -8) || (p.colorOn >= 0.5 && p.colorThreshold < -6); };
        for (int step = 0; step < 8 && duck > kDuckMax && std::isfinite(segLoud) && canEase(); ++step) {
            if (p.glueOn >= 0.5) p.glueThreshold = std::min(-8.0, p.glueThreshold + 3);
            if (p.colorOn >= 0.5) p.colorThreshold = std::min(-6.0, p.colorThreshold + 3);
            glueEased = true;
            for (int it = 0; it < 3; ++it) {  // stesso loudness di prima: solo il Glue cambia
                so = renderFast(seg, p);
                double e = analyze(so).integrated - segLoud;
                if (!std::isfinite(e) || std::fabs(e) < 0.1) break;
                p.gain -= e;
            }
            duck = voiceDucking(ref, so, spIdx, deIdx);
            if (std::getenv("PRECISION_DEBUG"))
                std::fprintf(stderr, "duck glue %.1f gain %.1f duck %.2f\n", p.glueThreshold, p.gain, duck);
        }
        if (duck > kDuckMax && std::isfinite(segLoud)) {
            const double g0 = p.gain;
            double hi = 0, lo = 16, okDuck = duck;  // abbassamento: hi = troppo poco (voce giu'), lo = abbastanza
            auto tryDrop = [&](double d) {
                Params q = p;
                q.gain = g0 - d;
                double r = voiceDucking(ref, renderFast(seg, q), spIdx, deIdx);
                if (std::getenv("PRECISION_DEBUG")) std::fprintf(stderr, "duck lower %.2f dB -> duck %.2f\n", d, r);
                return r;
            };
            double dl = tryDrop(lo);
            if (dl <= kDuckMax) {
                okDuck = dl;
                while (lo - hi > 0.5) {
                    double mid = 0.5 * (lo + hi), dm = tryDrop(mid);
                    if (dm <= kDuckMax) { lo = mid; okDuck = dm; } else hi = mid;
                }
            } else okDuck = dl;  // anche -16 dB non basta: si tiene il massimo abbassamento
            lowered = std::round(lo * 10) / 10;
            p.gain = g0 - lowered;
            duck = okDuck;
        }
        if (lowered > 0 || glueEased) {  // il nuovo loudness e' quello che la voce sopporta (mai piu' forte dell'obiettivo)
            out = renderFast(in, p);
            after = analyze(out);
            if (std::isfinite(after.integrated)) {
                double t = std::min(target, std::round(after.integrated * 10) / 10);
                if (after.integrated > t + 0.1) {
                    double keep = target;
                    target = t;
                    relevel(4);
                    target = keep;
                }
                lowered = std::max(0.0, target - t);
                target = t;
            }
        }
        res.voiceDucking = duck;
        if (glueEased || lowered > 0) {
            std::string what = glueEased ? "Glue and colour compressor eased" : "";
            if (lowered > 0) what += std::string(glueEased ? ", " : "") + fmt("loudness lowered %.1f dB", lowered);
            res.notes.push_back(fmt("Voice protection: at full loudness the voice dropped %.1f dB when the beat comes in; ", duck0)
                                + what + fmt(" (now %.1f dB). Louder than this the limiter pushes the voice down.", duck)
                                + (res.voiceSeparated ? " Voice parts found on the isolated voice (Demucs)." : ""));
        }
    }

    tick("final render");
    out = render(in, p);  // il risultato corrisponde sempre ai parametri finali
    after = analyze(out);
    // ritocco finale: il render completo (oversampling del clipper, niente blocchi) puo' finire qualche decimo sotto
    if (std::isfinite(after.integrated) && p.limiterOn >= 0.5 && after.integrated < target - 0.3 && after.integrated > target - 1.5) {
        p.gain = clampd(p.gain + (target - after.integrated), -12, 24);
        out = render(in, p);
        after = analyze(out);
    }

    if (A.integrated > target + 0.5)
        res.notes.push_back(fmt("The track was already louder than the target (%.1f LUFS): the level was lowered.", A.integrated));
    if (std::fabs(after.integrated - target) > 0.5)
        res.notes.push_back(fmt("Target %.1f LUFS not reached: result %.1f LUFS.", target, after.integrated));
    if (after.plr < 8)
        res.notes.push_back(fmt("Final dynamics very reduced (PLR %.1f dB): consider a quieter target.", after.plr));
    res.notes.push_back(fmt("Limiter gain %+.1f dB, ceiling %.1f dBTP.", p.gain, p.ceiling));

    res.params = p;
    res.targetLufs = target;
    res.output = std::move(out);
    res.after = after;
    return res;
}

std::string analysisToJson(const Analysis& a) {
    JsonWriter w;
    w.begin();
    w.num("seconds", a.seconds);
    w.num("sampleRate", a.sampleRate);
    w.num("integratedLufs", a.integrated);
    w.num("shortTermMaxLufs", a.shortTermMax);
    w.num("lra", a.lra);
    w.num("truePeakDb", a.truePeak);
    w.num("samplePeakDb", a.samplePeak);
    w.num("plr", a.plr);
    w.num("correlation", a.correlation);
    w.num("sideToMidDb", a.sideToMid);
    w.begin("balance");
    for (int b = 0; b < kBalanceBands; ++b) w.num(kBalanceNames[b], a.balance[b]);
    w.end();
    w.end();
    return w.str();
}

}  // namespace precision
