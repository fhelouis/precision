#include <algorithm>
// FCP PRECISION - prove del motore (nessun file esterno, nessun hardware).
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>
#include <complex>

#include "precision/Analysis.h"
#include "precision/Features.h"
#include "precision/Learn.h"
#include "precision/Optimize.h"
#include "precision/Resample.h"
#include "precision/Classifier.h"
#include "precision/Separate.h"
#include "precision/Chain.h"
#include "precision/InputStage.h"
#include "precision/Loudness.h"
#include "precision/Spectrum.h"

using namespace precision;

static int failures = 0, checks = 0;
#define CHECK(cond, ...)                                                   \
    do {                                                                   \
        ++checks;                                                          \
        if (!(cond)) {                                                     \
            ++failures;                                                    \
            std::printf("  FALLITO %s:%d  ", __FILE__, __LINE__);          \
            std::printf(__VA_ARGS__);                                      \
            std::printf("\n");                                             \
        } else if (std::getenv("PRECISION_VERBOSE")) {                     \
            std::printf("  ok  ");                                         \
            std::printf(__VA_ARGS__);                                      \
            std::printf("\n");                                             \
        }                                                                  \
    } while (0)

static AudioBuffer sine(double fs, double seconds, double freq, double ampDb, double phase = 0) {
    AudioBuffer b;
    b.sampleRate = fs;
    size_t n = size_t(fs * seconds);
    b.l.resize(n);
    b.r.resize(n);
    double a = dbToLin(ampDb);
    for (size_t i = 0; i < n; ++i) b.l[i] = b.r[i] = float(a * std::sin(2 * kPi * freq * i / fs + phase));
    return b;
}

static uint64_t rng = 88172645463325252ull;
static double white() {
    rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17;
    return double(rng >> 11) / 4503599627370496.0 - 1.0;
}

// Segnale simile a musica: rumore rosa, battuta di cassa ogni 0,5 s, accordo a 220/330/440 Hz, stereo leggero.
static AudioBuffer music(double fs, double seconds) {
    AudioBuffer b;
    b.sampleRate = fs;
    size_t n = size_t(fs * seconds);
    b.l.resize(n);
    b.r.resize(n);
    double p[7] = {0};
    for (size_t i = 0; i < n; ++i) {
        double w = white();  // filtro rosa di Paul Kellet
        p[0] = 0.99886 * p[0] + w * 0.0555179; p[1] = 0.99332 * p[1] + w * 0.0750759;
        p[2] = 0.96900 * p[2] + w * 0.1538520; p[3] = 0.86650 * p[3] + w * 0.3104856;
        p[4] = 0.55000 * p[4] + w * 0.5329522; p[5] = -0.7616 * p[5] - w * 0.0168980;
        double pink = (p[0] + p[1] + p[2] + p[3] + p[4] + p[5] + p[6] + w * 0.5362) * 0.05;
        p[6] = w * 0.115926;
        double t = double(i) / fs, beat = std::fmod(t, 0.5);
        double kick = std::exp(-beat * 18) * std::sin(2 * kPi * (50 + 80 * std::exp(-beat * 30)) * beat) * 0.6;
        double chord = 0.08 * (std::sin(2 * kPi * 220 * t) + std::sin(2 * kPi * 330 * t) + std::sin(2 * kPi * 440 * t));
        double side = 0.03 * white();
        double m = pink + kick + chord;
        b.l[i] = float(m + side);
        b.r[i] = float(m - side);
    }
    return b;
}

static void testLoudness() {
    std::printf("Loudness EBU R128\n");
    for (double fs : {44100.0, 48000.0, 96000.0}) {
        Analysis a = analyze(sine(fs, 20, 1000, -23));
        CHECK(std::fabs(a.integrated + 23) < 0.1, "fs %.0f: seno 1 kHz -23 dBFS -> %.3f LUFS (atteso -23)", fs, a.integrated);
        Analysis b = analyze(sine(fs, 20, 1000, -20));
        CHECK(std::fabs(b.integrated + 20) < 0.1, "fs %.0f: seno -20 dBFS -> %.3f LUFS", fs, b.integrated);
    }
    // EBU Tech 3341 caso 3: -36 / -23 / -36 dBFS per 10/60/10 s -> -23 LUFS (il gate relativo esclude i tratti a -36)
    {
        AudioBuffer a = sine(48000, 10, 1000, -36), m = sine(48000, 60, 1000, -23), c = sine(48000, 10, 1000, -36);
        a.l.insert(a.l.end(), m.l.begin(), m.l.end()); a.r.insert(a.r.end(), m.r.begin(), m.r.end());
        a.l.insert(a.l.end(), c.l.begin(), c.l.end()); a.r.insert(a.r.end(), c.r.begin(), c.r.end());
        Analysis r = analyze(a);
        CHECK(std::fabs(r.integrated + 23) < 0.1, "gate relativo: %.3f LUFS (atteso -23)", r.integrated);
    }
    // LRA (EBU Tech 3342 caso 1): -20 dBFS 20 s poi -30 dBFS 20 s -> LRA 10 LU
    {
        AudioBuffer a = sine(48000, 20, 1000, -20), b = sine(48000, 20, 1000, -30);
        a.l.insert(a.l.end(), b.l.begin(), b.l.end()); a.r.insert(a.r.end(), b.r.begin(), b.r.end());
        Analysis r = analyze(a);
        CHECK(std::fabs(r.lra - 10) < 1.0, "LRA %.2f LU (atteso 10)", r.lra);
    }
}

static void testTruePeak() {
    std::printf("True peak\n");
    // seno a fs/4 sfasato di 45°: i campioni valgono 0,707 ma il picco vero è 1 (0 dBTP)
    Analysis a = analyze(sine(48000, 2, 12000, 0, kPi / 4));
    CHECK(a.samplePeak < -2.9 && a.samplePeak > -3.1, "picco campione %.2f dBFS (atteso -3)", a.samplePeak);
    CHECK(std::fabs(a.truePeak) < 0.2, "true peak %.2f dBTP (atteso 0)", a.truePeak);
    Analysis b = analyze(sine(48000, 2, 997, -6));
    CHECK(std::fabs(b.truePeak + 6) < 0.1, "true peak seno 997 Hz %.2f (atteso -6)", b.truePeak);
}

static void testFilters() {
    std::printf("Filtri ed equalizzatore\n");
    Biquad b;
    b.setPeak(48000, 1000, 1.0, 6);
    CHECK(std::fabs(linToDb(std::abs(b.response(48000, 1000))) - 6) < 0.01, "campana +6 dB a 1 kHz");
    b.setLowShelf(48000, 100, M_SQRT1_2, -4);
    CHECK(std::fabs(linToDb(std::abs(b.response(48000, 20))) + 4) < 0.2, "mensola bassa -4 dB a 20 Hz: %.2f",
          linToDb(std::abs(b.response(48000, 20))));
    // crossover: somma delle tre bande piatta in ampiezza (risposta all'impulso, DFT)
    Crossover3 xo;
    xo.set(48000, 150, 3000);
    const int N = 16384;
    static double h[N];
    for (int i = 0; i < N; ++i) {
        double lo, mi, hi;
        xo.split(0, i == 0 ? 1.0 : 0.0, lo, mi, hi);
        h[i] = lo + mi + hi;
    }
    double worst = 0;
    for (double f : {20.0, 60.0, 150.0, 400.0, 1000.0, 3000.0, 8000.0, 16000.0}) {
        std::complex<double> s = 0;
        for (int i = 0; i < N; ++i) s += h[i] * std::polar(1.0, -2 * kPi * f * i / 48000);
        worst = std::max(worst, std::fabs(linToDb(std::abs(s))));
    }
    CHECK(worst < 0.05, "crossover a 3 bande: scarto massimo %.3f dB (atteso < 0,05)", worst);
}

static void testLimiter() {
    std::printf("Limitatore\n");
    AudioBuffer in = music(48000, 15);
    Params p;
    p.eqOn = p.compOn = p.widthOn = 0;
    p.gain = 14;
    p.ceiling = -1;
    AudioBuffer out = render(in, p);
    Analysis a = analyze(out);
    CHECK(a.truePeak <= -1 + 0.1, "true peak in uscita %.3f dBTP con tetto -1", a.truePeak);
    p.ceiling = -0.3;
    a = analyze(render(in, p));
    CHECK(a.truePeak <= -0.3 + 0.1, "true peak in uscita %.3f dBTP con tetto -0,3", a.truePeak);

    // latenza dichiarata corretta e catena trasparente con tutto spento
    Chain c;
    c.prepare(48000);
    Params q;
    q.eqOn = q.compOn = q.widthOn = q.limiterOn = q.msOn = 0;
    c.setParams(q);
    int lat = c.latency();
    std::vector<float> l(4096, 0.0f), r(4096, 0.0f);
    l[10] = 0.5f; r[10] = -0.25f;
    c.process(l.data(), r.data(), 4096);
    CHECK(l[10 + lat] == 0.5f && r[10 + lat] == -0.25f, "impulso ritardato di %d campioni (latenza dichiarata)", lat);
    double rest = 0;
    for (int i = 0; i < 4096; ++i) if (i != 10 + lat) rest += std::fabs(l[i]) + std::fabs(r[i]);
    CHECK(rest == 0, "catena spenta trasparente (residuo %.3g)", rest);
    CHECK(lat == 459, "latenza a 48 kHz: %d campioni (attesi 459 = 8 ms + 12 + 16 del clipper + 3 x 16 dei moduli sovracampionati)", lat);
}

static void testWidth() {
    std::printf("Immagine stereo\n");
    AudioBuffer in = music(48000, 5);
    Params p;
    p.eqOn = p.compOn = p.limiterOn = 0;
    p.width = 0;
    p.bassMono = 0;
    Analysis a = analyze(render(in, p));
    CHECK(a.correlation > 0.999, "ampiezza 0 -> mono (correlazione %.4f)", a.correlation);
    p.width = 2;
    Analysis b = analyze(render(in, p)), o = analyze(in);
    CHECK(std::fabs(b.sideToMid - o.sideToMid - 6.02) < 0.3, "ampiezza 2 -> laterale +6 dB (%.2f)", b.sideToMid - o.sideToMid);
}

static void testAuto() {
    std::printf("Mastering automatico\n");
    AudioBuffer in = music(44100, 30);
    for (size_t i = 0; i < in.frames(); ++i) { in.l[i] *= 0.3f; in.r[i] *= 0.3f; }  // brano registrato basso
    for (double target : {-14.0, -9.0, -16.0}) {
        AutoOptions opt;
        opt.targetLufs = target;
        opt.ceiling = -1;
        AutoResult r = autoMaster(in, opt);
        CHECK(std::fabs(r.after.integrated - target) < 0.5, "obiettivo %.0f LUFS -> %.2f LUFS", target, r.after.integrated);
        CHECK(r.after.truePeak <= -1 + 0.1, "obiettivo %.0f: true peak %.2f dBTP", target, r.after.truePeak);
        CHECK(r.output.frames() == in.frames(), "stessa durata");
    }
    // con riferimento: il bilanciamento si avvicina a quello del riferimento
    AudioBuffer ref = music(44100, 20);
    Params bright;
    bright.compOn = bright.widthOn = bright.limiterOn = 0;
    bright.highShelfGain = 6;
    bright.highShelfFreq = 6000;
    AudioBuffer refB = render(ref, bright);
    Analysis ra = analyze(refB);
    AutoOptions opt;
    opt.reference = &ra;
    AutoResult r = autoMaster(in, opt);
    CHECK(r.params.highShelfGain > 1.0 || r.params.peqHbBoost > 1.0, "riferimento più brillante -> mensola alta %+.1f dB / passivo HF %+.1f dB", r.params.highShelfGain, r.params.peqHbBoost);
    CHECK(std::fabs(r.before.balance[4] - ra.balance[4]) > std::fabs(r.after.balance[4] - ra.balance[4]),
          "aria più vicina al riferimento (%.1f -> %.1f, rif %.1f)", r.before.balance[4], r.after.balance[4], ra.balance[4]);
}

static void testStyles() {
    std::printf("Profili per genere\n");
    for (Style st : {Style::Neutral, Style::Rap, Style::Electronic, Style::Ambient, Style::Classical})
        CHECK(styleFromKey(styleKey(st)) == st, "chiave del profilo %s", styleKey(st));
    CHECK(styleFromKey("polka") == Style::Auto && std::string(styleKey(Style::Auto)) == "auto", "chiave sconosciuta -> auto");
    AudioBuffer in = music(44100, 20);
    for (size_t i = 0; i < in.frames(); ++i) { in.l[i] *= 0.3f; in.r[i] *= 0.3f; }
    for (Style st : {Style::Neutral, Style::Rap, Style::Electronic, Style::Ambient, Style::Classical}) {
        AutoOptions opt;
        opt.style = st;  // obiettivo dal profilo
        AutoResult r = autoMaster(in, opt);
        const StyleProfile& pf = styleProfile(st);
        // 1.5: la guardia della saturazione puo' fermarsi sotto l'obiettivo piuttosto che sporcare i bassi
        // (targetLufs e' l'obiettivo effettivo: allora e' piu' basso di quello del profilo)
        bool guarded = false;
        for (auto& n : r.notes) if (n.find("Saturation guard") != std::string::npos) guarded = true;
        CHECK(r.style == st && !r.styleGuessed && (r.targetLufs == pf.targetLufs || (guarded && r.targetLufs < pf.targetLufs)),
              "%s: profilo e obiettivo %.1f LUFS (profilo %.0f)", pf.key, r.targetLufs, pf.targetLufs);
        CHECK(std::fabs(r.after.integrated - pf.targetLufs) < 0.5 || (guarded && r.after.integrated < pf.targetLufs && r.after.integrated > pf.targetLufs - 2.5),
              "%s: %.2f LUFS (atteso %.0f%s)", pf.key, r.after.integrated, pf.targetLufs, guarded ? ", guardia" : "");
        CHECK(r.after.truePeak <= -1 + 0.1, "%s: true peak %.2f dBTP", pf.key, r.after.truePeak);
        CHECK(r.params.bassMono == pf.bassMono && r.params.limiterRelease >= 100 && ((r.params.compOn >= 0.5) || (r.params.glueOn >= 0.5) || (r.params.colorOn >= 0.5)) == pf.compress,
              "%s: bassi mono %.0f Hz, rilascio %.0f ms, compressione %s", pf.key, r.params.bassMono, r.params.limiterRelease, pf.compress ? "si" : "no");
    }
    // modulazione da voce: rumore nei medi modulato a 5 Hz (sillabe) contro lo stesso rumore costante
    auto band = [](bool syll) {
        AudioBuffer b; b.sampleRate = 44100; size_t n = 44100 * 12; b.l.resize(n); b.r.resize(n);
        Biquad bp; bp.setPeak(44100, 1000, 0.5, 0);
        LR4 hp, lp; hp.setHighpass(44100, 300); lp.setLowpass(44100, 3000);
        for (size_t i = 0; i < n; ++i) {
            double env = syll ? std::pow(std::max(0.0, std::sin(2 * M_PI * 5.0 * double(i) / 44100)), 2) : 0.5;
            double x = lp.process(hp.process(white())) * env * 0.5;
            b.l[i] = b.r[i] = float(x);
        }
        return b;
    };
    AudioBuffer voc = band(true), steady = band(false);
    StyleGuess gv = guessStyle(voc, analyze(voc)), gs = guessStyle(steady, analyze(steady));
    CHECK(gv.voice > 0.45 && gs.voice < 0.35, "voce: sillabe %.2f, costante %.2f", gv.voice, gs.voice);
    // brano molto dinamico (passaggi piano e forte) e senza sub-bassi -> classica
    AudioBuffer dyn = sine(44100, 30, 440, -26);
    for (size_t i = 0; i < dyn.frames(); ++i) { double g = (i / 44100 / 5) % 2 ? 15.0 : 0.0; dyn.l[i] *= float(dbToLin(g)); dyn.r[i] *= float(dbToLin(g)); }
    StyleGuess gd = guessStyle(dyn, analyze(dyn), nullptr, 15);
    CHECK(gd.style == Style::Classical, "brano dinamico -> %s", styleKey(gd.style));
    // 1.6 ML: su meno di 60 s la stima a regole non sceglie piu' classica/ambient (gli intro rap catturati dal plugin
    // finivano a -18 LUFS); su un brano intero si'
    StyleGuess gd16 = guessStyle(dyn, analyze(dyn), nullptr, 16);
    AudioBuffer dynLong = sine(44100, 70, 440, -26);
    for (size_t i = 0; i < dynLong.frames(); ++i) { double g = (i / 44100 / 5) % 2 ? 15.0 : 0.0; dynLong.l[i] *= float(dbToLin(g)); dynLong.r[i] *= float(dbToLin(g)); }
    StyleGuess gl16 = guessStyle(dynLong, analyze(dynLong), nullptr, 16);
    CHECK(gd16.style == Style::Neutral && gl16.style == Style::Classical, "1.6: dinamico 30 s -> %s, 70 s -> %s", styleKey(gd16.style), styleKey(gl16.style));
    AutoOptions oa; oa.style = Style::Auto;
    AutoResult ra = autoMaster(in, oa);
    CHECK(ra.styleGuessed && ra.style != Style::Auto && !ra.notes.empty() && ra.notes[0].find("Genre estimated") == 0, "automatico: genere stimato %s", styleKey(ra.style));
}

// EQ Mid/Side: il taglio del Side toglie i bassi solo ai lati; la campana sul Mid non tocca un segnale solo Side
static void testMidSide() {
    std::printf("EQ Mid/Side\n");
    auto tone = [](double f, bool side) {
        AudioBuffer b; b.sampleRate = 48000; b.l.resize(48000); b.r.resize(48000);
        for (size_t i = 0; i < 48000; ++i) { float v = float(0.25 * std::sin(2 * M_PI * f * double(i) / 48000)); b.l[i] = v; b.r[i] = side ? -v : v; }
        return b;
    };
    auto rms = [](const AudioBuffer& b) { double s = 0; for (size_t i = 24000; i < b.frames(); ++i) s += double(b.l[i]) * b.l[i]; return std::sqrt(s / 24000); };
    Params p; p.eqOn = p.compOn = p.widthOn = p.limiterOn = 0; p.msOn = 1; p.bassMono = 150;
    AudioBuffer s50 = tone(50, true), m50 = tone(50, false);
    double gs = linToDb(rms(render(s50, p)) / rms(s50)), gm = linToDb(rms(render(m50, p)) / rms(m50));
    CHECK(gs < -20, "Side 50 Hz tagliato: %.1f dB", gs);
    CHECK(std::fabs(gm) < 0.05, "Mid 50 Hz intatto: %.2f dB", gm);
    p.bassMono = 0; p.msMidFreq = 1000; p.msMidGain = 6;
    AudioBuffer s1k = tone(1000, true), m1k = tone(1000, false);
    double a = linToDb(rms(render(m1k, p)) / rms(m1k)), b = linToDb(rms(render(s1k, p)) / rms(s1k));
    CHECK(std::fabs(a - 6) < 0.1 && std::fabs(b) < 0.05, "campana Mid +6 dB: Mid %.2f dB, Side %.2f dB", a, b);
    p.msMidGain = 0; p.msSideHighGain = 4; p.msSideHighFreq = 8000;
    AudioBuffer s15 = tone(15000, true), m15 = tone(15000, false);
    a = linToDb(rms(render(s15, p)) / rms(s15)); b = linToDb(rms(render(m15, p)) / rms(m15));
    CHECK(a > 3.5 && std::fabs(b) < 0.05, "mensola alta Side: Side %.2f dB, Mid %.2f dB", a, b);
}

// Esportazione: conversione di frequenza (sinc) e dither con noise shaping
static void testExport() {
    std::printf("Esportazione (ricampionamento, dither)\n");
    AudioBuffer in; in.sampleRate = 48000; in.l.resize(48000 * 2); in.r.resize(48000 * 2);
    for (size_t i = 0; i < in.frames(); ++i) { double t = double(i) / 48000; in.l[i] = float(0.5 * std::sin(2 * M_PI * 1000 * t)); in.r[i] = float(0.5 * std::sin(2 * M_PI * 15000 * t)); }
    AudioBuffer o; std::string err;
    CHECK(resample(in, 44100, o, err), "48 -> 44,1 kHz: %s", err.c_str());
    CHECK(o.sampleRate == 44100 && std::llabs((long long)o.frames() - 88200) <= 1, "durata conservata: %zu campioni", o.frames());
    // ampiezza e frequenza: confronto con il seno ideale a 44,1 kHz (fase zero, nessun ritardo)
    double el = 0, er = 0, pl = 0;
    for (size_t i = 4410; i < o.frames() - 4410; ++i) {
        double t = double(i) / 44100, il = 0.5 * std::sin(2 * M_PI * 1000 * t), ir = 0.5 * std::sin(2 * M_PI * 15000 * t);
        el = std::max(el, std::fabs(o.l[i] - il)); er = std::max(er, std::fabs(o.r[i] - ir)); pl = std::max(pl, std::fabs(double(o.l[i])));
    }
    CHECK(linToDb(el / 0.5) < -100 && linToDb(er / 0.5) < -100, "errore rispetto al seno ideale: 1 kHz %.1f dB, 15 kHz %.1f dB", linToDb(el / 0.5), linToDb(er / 0.5));
    // 20 kHz -> 44,1: deve passare; 23 kHz da 48 kHz -> 44,1: sopra Nyquist, deve sparire (niente aliasing a 21,1 kHz)
    AudioBuffer a; a.sampleRate = 48000; a.l.resize(48000); a.r.resize(48000);
    for (size_t i = 0; i < a.frames(); ++i) { a.l[i] = float(0.5 * std::sin(2 * M_PI * 23000 * double(i) / 48000)); a.r[i] = float(0.5 * std::sin(2 * M_PI * 19500 * double(i) / 48000)); }
    resample(a, 44100, o, err);
    double ml = 0, mr = 0; for (size_t i = 4410; i < o.frames() - 4410; ++i) { ml = std::max(ml, std::fabs(double(o.l[i]))); mr = std::max(mr, std::fabs(double(o.r[i]))); }
    CHECK(linToDb(ml / 0.5) < -130, "23 kHz rimosso (anti-aliasing): %.1f dB", linToDb(ml / 0.5));
    CHECK(std::fabs(linToDb(mr / 0.5)) < 0.01, "19,5 kHz in banda passante: %.3f dB", linToDb(mr / 0.5));
    CHECK(resample(in, 96000, o, err) && o.frames() == 192000, "48 -> 96 kHz: %zu campioni", o.frames());

    // noise shaping: il rumore del dither a 16 bit si sposta dagli 3-4 kHz verso le alte
    AudioBuffer z; z.sampleRate = 44100; z.l.assign(44100 * 2, 0.0f); z.r.assign(44100 * 2, 0.0f);
    for (size_t i = 0; i < z.frames(); ++i) z.l[i] = z.r[i] = float(1e-6 * std::sin(double(i)));  // quasi silenzio
    auto band = [](const std::string& path, double f0, double f1) {
        AudioBuffer w; std::string e; readWav(path, w, e);
        Biquad hp, lp; hp.setHighpass(44100, f0, M_SQRT1_2); lp.setLowpass(44100, f1, M_SQRT1_2);
        double s = 0; for (size_t i = 2000; i < w.frames(); ++i) { double y = lp.process(hp.process(w.l[i])); s += y * y; }
        return 10 * std::log10(s / double(w.frames() - 2000) + 1e-30);
    };
    std::string f1 = "build/test-tpdf.wav", f2 = "build/test-shaped.wav";
    writeWav(f1, z, 16, true, err, false);
    writeWav(f2, z, 16, true, err, true);
    double t3 = band(f1, 2500, 5000), s3 = band(f2, 2500, 5000), s18 = band(f2, 16000, 20000), t18 = band(f1, 16000, 20000);
    CHECK(s3 < t3 - 6, "noise shaping: 2,5-5 kHz %.1f dB contro %.1f dB senza", s3, t3);
    CHECK(s18 > t18, "noise shaping: rumore spostato sopra 16 kHz (%.1f contro %.1f dB)", s18, t18);
}

static void testWav() {
    std::printf("WAV\n");
    AudioBuffer in = music(48000, 1);
    for (auto& v : in.l) v *= 0.5f;
    for (auto& v : in.r) v *= 0.5f;
    std::string err, dir = std::getenv("TMPDIR") ? std::getenv("TMPDIR") : "/tmp";
    for (int bits : {16, 24, 32}) {
        std::string path = dir + "/precision_test_" + std::to_string(bits) + ".wav";
        CHECK(writeWav(path, in, bits, bits != 32, err), "scrittura %d bit: %s", bits, err.c_str());
        AudioBuffer back;
        WavInfo info;
        CHECK(readWav(path, back, err, &info), "lettura %d bit: %s", bits, err.c_str());
        double maxErr = 0;
        for (size_t i = 0; i < in.frames() && i < back.frames(); ++i)
            maxErr = std::max(maxErr, double(std::fabs(in.l[i] - back.l[i])) + std::fabs(in.r[i] - back.r[i]));
        double tol = bits == 16 ? 2.5 / 32768 * 2 : bits == 24 ? 2.5 / 8388608 * 2 : 1e-7;
        CHECK(back.frames() == in.frames() && back.sampleRate == 48000 && info.bits == bits, "formato %d bit", bits);
        CHECK(maxErr < tol, "%d bit: errore massimo %.3g", bits, maxErr);
        std::remove(path.c_str());
    }
}

static void testParams() {
    std::printf("Parametri\n");
    Params p;
    std::string err;
    CHECK(paramsFromJson("{\"gain\": 3.5, \"width\": 9, \"sconosciuto\": 1, \"mode\": \"x\", \"ceiling\": -0.5}", p, err),
          "lettura JSON: %s", err.c_str());
    CHECK(p.gain == 3.5 && p.width == 2 && p.ceiling == -0.5, "valori letti e limitati (width %.1f)", p.width);
    Params q;
    CHECK(paramsFromJson(paramsToJson(p), q, err) && q.gain == p.gain && q.width == p.width, "andata e ritorno JSON");
    size_t n;
    const ParamInfo* t = paramTable(n);
    bool defaults = true;
    Params d;
    for (size_t i = 0; i < n; ++i) defaults &= d.*(t[i].field) == t[i].def;
    CHECK(defaults, "valori predefiniti della tabella uguali a Params");
}


static void testSpectrum() {
    std::printf("Spettro e spettrogramma\n");
    {
        LogSpectrum ls(4096, 240, 48000);
        AudioBuffer s = sine(48000, 0.2, 1000, -6);
        std::vector<float> db(240);
        ls.compute(s.l.data(), db.data());
        int best = 0;
        for (int b = 1; b < 240; ++b) if (db[size_t(b)] > db[size_t(best)]) best = b;
        double fc = 20 * std::pow(1000.0, (best + 0.5) / 240);
        CHECK(std::fabs(db[size_t(best)] + 6) < 1.5, "seno -6 dB -> picco %.2f dB", db[size_t(best)]);
        CHECK(fc > 950 && fc < 1050, "picco a %.0f Hz (atteso 1000)", fc);
        CHECK(db[0] < -80 && db[239] < -80, "lontano dal seno: %.0f / %.0f dB", db[0], db[239]);
    }
    {
        AudioBuffer a = sine(44100, 2, 200, -3), b = sine(44100, 2, 5000, -3);
        a.l.insert(a.l.end(), b.l.begin(), b.l.end()); a.r.insert(a.r.end(), b.r.begin(), b.r.end());
        Spectrogram sg = spectrogram(a, 100, 128);
        auto peakBand = [&](int col) { int best = 0; for (int k = 1; k < sg.bands; ++k) if (sg.data[size_t(col * sg.bands + k)] > sg.data[size_t(col * sg.bands + best)]) best = k; return sg.minHz * std::pow(sg.maxHz / sg.minHz, (best + 0.5) / sg.bands); };
        double f1 = peakBand(25), f2 = peakBand(75);
        CHECK(f1 > 180 && f1 < 225, "spettrogramma: prima metà a %.0f Hz (atteso 200)", f1);
        CHECK(f2 > 4600 && f2 < 5400, "spettrogramma: seconda metà a %.0f Hz (atteso 5000)", f2);
        CHECK(sg.data.size() == size_t(100 * 128), "dimensione dello spettrogramma");
    }
    {
        LoudnessCurve c = loudnessCurve(sine(48000, 10, 1000, -23), 0.25);
        CHECK(c.shortTerm.size() == 40, "curva: %zu punti (attesi 40)", c.shortTerm.size());
        CHECK(std::fabs(c.shortTerm.back() + 23) < 0.15, "curva: breve finale %.2f LUFS", c.shortTerm.back());
    }
    const uint8_t man[] = {'M', 'a', 'n', 'M', 'a'};
    CHECK(base64(man, 3) == "TWFu" && base64(man, 5) == "TWFuTWE=", "base64");
}

// Modello YAMNet: prove solo se models/yamnet.fcpm c'e' (non fa parte del sorgente: tools/convert-yamnet.py)
static void testClassifier(const char* argv0) {
    std::printf("Riconoscimento (YAMNet)\n");
    std::string model = findYamnetModel(argv0), err;
    if (model.empty()) { std::printf("  modello assente: prove saltate\n"); return; }
    Yamnet net;
    CHECK(net.load(model, err), "caricamento del modello: %s", err.c_str());
    if (!net.ok()) return;
    auto top = [&](const AudioBuffer& a) {
        Yamnet::Result r = net.classify(a);
        int b = int(std::max_element(r.mean.begin(), r.mean.end()) - r.mean.begin());
        return std::make_pair(net.names()[size_t(b)], r);
    };
    AudioBuffer sil; sil.sampleRate = 48000; sil.l.assign(48000 * 3, 0.0f); sil.r = sil.l;
    auto s = top(sil);
    CHECK(s.first == "Silence", "silenzio -> %s", s.first.c_str());
    AudioBuffer tone = sine(44100, 3, 440, -6);  // 440 Hz: il tono di linea telefonico
    auto t = top(tone);
    CHECK(t.second.mean[size_t(net.index("Dial tone"))] > 0.9, "seno 440 Hz -> Dial tone %.3f (prima classe %s)",
          t.second.mean[size_t(net.index("Dial tone"))], t.first.c_str());
    AudioBuffer nz; nz.sampleRate = 48000; nz.l.resize(48000 * 3); nz.r.resize(48000 * 3);
    for (size_t i = 0; i < nz.l.size(); ++i) nz.l[i] = nz.r[i] = float(0.2 * white());
    auto n = top(nz);
    CHECK(n.first == "White noise" || n.first == "Static" || n.first == "Noise" || n.first == "Pink noise", "rumore bianco -> %s (una classe di rumore)", n.first.c_str());
    std::vector<float> r16 = Yamnet::resampleTo16k(tone);
    CHECK(std::abs(int(r16.size()) - 48000) <= 1, "ricampionamento 44,1 -> 16 kHz: %zu campioni", r16.size());
}

// 1.2: EQ dinamico, modalita' L/R, ascolto solo, compressore a banda singola, nuovi moduli, ordine della catena
static void testV12() {
    std::printf("1.2: EQ dinamico, L/R, solo, moduli, ordine\n");
    auto rmsR = [](const AudioBuffer& b, size_t from, bool right = false) {
        double s = 0; size_t n = 0;
        for (size_t i = from; i < b.frames(); ++i) { double v = right ? b.r[i] : b.l[i]; s += v * v; ++n; }
        return std::sqrt(s / double(n));
    };
    Params off; off.eqOn = off.compOn = off.widthOn = off.limiterOn = off.msOn = 0;
    // EQ dinamico: campana a 1 kHz con escursione -6 dB, soglia -30: forte = attenuato, piano = intatto
    {
        Params p = off; p.eqOn = 1; p.hpfFreq = 0; p.highMidFreq = 1000; p.highMidQ = 1; p.highMidGain = 0; p.highMidDyn = -6; p.highMidThr = -30;
        AudioBuffer loud = sine(48000, 1.0, 1000, -6), soft = sine(48000, 1.0, 1000, -50);
        double gl = linToDb(rmsR(render(loud, p), 24000) / rmsR(loud, 24000)), gs = linToDb(rmsR(render(soft, p), 24000) / rmsR(soft, 24000));
        CHECK(gl < -5 && gl > -6.5, "EQ dinamico, segnale forte: %.2f dB (atteso circa -6)", gl);
        CHECK(std::fabs(gs) < 0.1, "EQ dinamico, segnale piano: %.2f dB (atteso 0)", gs);
        p.highMidDyn = 0; double g0 = linToDb(rmsR(render(loud, p), 24000) / rmsR(loud, 24000));
        CHECK(std::fabs(g0) < 0.05, "escursione 0 = EQ statico trasparente: %.2f dB", g0);
    }
    // modalita' L/R: campana +6 dB su A tocca solo il sinistro
    {
        Params p = off; p.msOn = 1; p.msMode = 1; p.bassMono = 0; p.msMidFreq = 1000; p.msMidGain = 6;
        AudioBuffer in = sine(48000, 1.0, 1000, -12);
        AudioBuffer o = render(in, p);
        double gl = linToDb(rmsR(o, 24000) / rmsR(in, 24000)), gr = linToDb(rmsR(o, 24000, true) / rmsR(in, 24000, true));
        CHECK(std::fabs(gl - 6) < 0.1 && std::fabs(gr) < 0.05, "L/R: sinistro %+.2f dB, destro %+.2f dB", gl, gr);
    }
    // ascolto solo Side: nel monitor si sente solo il Side, nell'esportazione no
    {
        Params p = off; p.msSolo = 2;
        AudioBuffer in = sine(48000, 0.5, 1000, -12);  // tutto Mid
        Chain c; c.prepare(48000); c.setParams(p);
        std::vector<float> l(in.l), r(in.r); c.process(l.data(), r.data(), int(l.size()));
        double mx = 0; for (size_t i = 0; i < l.size(); ++i) mx = std::max(mx, double(std::fabs(l[i])));
        CHECK(mx < 1e-6, "solo Side su un segnale tutto Mid: silenzio (%.2g)", mx);
        AudioBuffer o = render(in, p);
        CHECK(std::fabs(linToDb(rmsR(o, 1000) / rmsR(in, 1000))) < 0.01, "l'esportazione ignora l'ascolto solo");
    }
    // compressore a banda singola, collegamento stereo
    {
        Params p = off; p.compOn = 1; p.compMode = 1; p.midThreshold = -30; p.midRatio = 4; p.midAttack = 1; p.midRelease = 50;
        AudioBuffer in = sine(48000, 1.0, 100, -6);
        double g = linToDb(rmsR(render(in, p), 24000) / rmsR(in, 24000));
        CHECK(g < -10, "banda singola comprime anche i bassi (100 Hz): %.1f dB", g);
        p.compLink = 0;
        AudioBuffer st = in; for (auto& v : st.r) v *= 0.01f;  // destro quasi muto
        AudioBuffer o = render(st, p);
        double gr = linToDb(rmsR(o, 24000, true) / rmsR(st, 24000, true));
        CHECK(std::fabs(gr) < 0.5, "collegamento 0 %%: il destro piano non viene compresso dal sinistro (%.2f dB)", gr);
    }
    // immagine stereo su bande: con larghezze a 1 nessun cambiamento; Side basso a 0 = bassi mono
    {
        Params p = off; p.widthOn = 1; p.widthLow = 1.0000001;
        AudioBuffer in = sine(48000, 0.5, 1000, -12); for (size_t i = 0; i < in.frames(); ++i) in.r[i] = -in.l[i] * 0.5f;
        AudioBuffer o = render(in, p);
        double e = 0; for (size_t i = 4800; i < o.frames(); ++i) e = std::max(e, double(std::fabs(o.l[i] - in.l[i])));
        CHECK(e < 1e-3, "larghezze a 1: uscita identica (errore %.2g)", e);
        p.widthLow = 0; AudioBuffer s = sine(48000, 1, 60, -12); for (auto& v : s.r) v = -v;  // tutto Side
        double g = linToDb(rmsR(render(s, p), 24000) / rmsR(s, 24000));
        CHECK(g < -20, "larghezza bassi 0: Side a 60 Hz tolto (%.1f dB)", g);
    }
    // saturazione: a basso livello trasparente; il clipper tiene i picchi
    {
        Params p = off; p.satOn = 1; p.satDrive = 12;
        AudioBuffer q = sine(48000, 0.5, 1000, -60);
        double g = linToDb(rmsR(render(q, p), 12000) / rmsR(q, 12000));
        CHECK(std::fabs(g) < 0.3, "saturazione a -60 dBFS: livello compensato (%.2f dB)", g);
        p = off; p.clipOn = 1; p.clipThreshold = -6;
        AudioBuffer h = sine(48000, 0.5, 100, 0);
        AudioBuffer o = render(h, p); double mx = 0; for (float v : o.l) mx = std::max(mx, double(std::fabs(v)));
        CHECK(linToDb(mx) < -5.5, "clipper a -6 dB: picco %.2f dBFS", linToDb(mx));
        p.clipOn = 2; o = render(h, p); mx = 0; for (float v : o.l) mx = std::max(mx, double(std::fabs(v)));
        CHECK(linToDb(mx) > -0.1, "clipper nella catena ma spento: nessun effetto (%.2f dBFS)", linToDb(mx));
    }
    // ordine della catena: codifica e decodifica di tutte le permutazioni campione
    {
        int ord[kLegacyModCount], back[kLegacyModCount]; bool ok = true;
        for (double code : {0.0, 1.0, 5039.0, 12345.0, 40319.0, 40320.0, 200000.0, 362879.0}) {
            decodeOrder(code, ord); if (encodeOrder(ord) != code) ok = false;
            bool seen[kLegacyModCount] = {}; for (int i = 0; i < kLegacyModCount; ++i) { if (seen[ord[i]]) ok = false; seen[ord[i]] = true; }
        }
        decodeOrder(0, back); for (int i = 0; i < kLegacyModCount; ++i) if (back[i] != i) ok = false;
        CHECK(ok, "ordine della catena: 0 = ordine standard, codifica reversibile");
        // EQ (+12 dB) prima o dopo il clipper: risultati diversi
        Params p = off; p.eqOn = 1; p.hpfFreq = 0; p.lowMidFreq = 200; p.lowMidGain = 12; p.clipOn = 1; p.clipThreshold = -12;
        AudioBuffer h = sine(48000, 0.3, 200, -6);
        AudioBuffer a = render(h, p);
        int o2[kLegacyModCount] = {ModMs, ModClip, ModDeess, ModComp, ModTrans, ModSat, ModWidth, ModEq, ModGlue}; p.chainOrder = encodeOrder(o2);
        AudioBuffer b = render(h, p);
        double d = 0; for (size_t i = 0; i < a.frames(); ++i) d = std::max(d, double(std::fabs(a.l[i] - b.l[i])));
        CHECK(d > 0.01, "spostare un modulo cambia il suono (differenza %.3f)", d);
        // 1.3: codici della 1.2 (< 40320) = stesso ordine di prima, con il Glue in fondo
        decodeOrder(12345, ord); CHECK(ord[8] == ModGlue, "ordine 1.2: il Glue va in fondo");
        int o3[kLegacyModCount] = {ModMs, ModEq, ModGlue, ModDeess, ModComp, ModTrans, ModSat, ModWidth, ModClip};
        decodeOrder(encodeOrder(o3), back); bool same = true; for (int i = 0; i < kLegacyModCount; ++i) same = same && back[i] == o3[i];
        CHECK(same, "Glue dopo l'EQ: codifica reversibile");
    }
    // 1.3: Glue (compressore da bus): riduce un segnale forte, rilascio automatico, mix
    {
        Params p = off; p.glueOn = 1; p.glueThreshold = -20; p.glueRatio = 4; p.glueAttack = 1; p.glueHpf = 0;
        AudioBuffer h = sine(48000, 1, 1000, -6);
        AudioBuffer o = render(h, p);
        double rIn = 0, rOut = 0; for (size_t i = 24000; i < 48000; ++i) { rIn += h.l[i] * h.l[i]; rOut += o.l[i] * o.l[i]; }
        double gr = 10 * std::log10(rIn / rOut);
        CHECK(gr > 9 && gr < 13, "Glue 4:1 a -20 dB su un seno a -6 dB (picco): riduzione %.1f dB (attesi ~10,5)", gr);
        p.glueMix = 0; o = render(h, p);
        double d = 0; for (size_t i = 0; i < o.frames(); ++i) d = std::max(d, double(std::fabs(o.l[i] - h.l[i])));
        CHECK(d < 1e-4, "Glue con mix 0: segnale invariato (%.6f)", d);
        p.glueMix = 100; p.glueOn = 2; o = render(h, p); d = 0;
        for (size_t i = 0; i < o.frames(); ++i) d = std::max(d, double(std::fabs(o.l[i] - h.l[i])));
        CHECK(d < 1e-4, "Glue nella catena ma spento: nessun effetto (%.6f)", d);
        // passa-alto del rivelatore: un basso a 40 Hz comprime molto meno con il filtro a 150 Hz
        p.glueOn = 1; p.glueHpf = 150; AudioBuffer bass = sine(48000, 1, 40, -6); o = render(bass, p);
        double bi = 0, bo = 0; for (size_t i = 24000; i < 48000; ++i) { bi += bass.l[i] * bass.l[i]; bo += o.l[i] * o.l[i]; }
        CHECK(10 * std::log10(bi / bo) < 3, "Glue: i bassi non fanno pompare con il passa-alto (%.1f dB)", 10 * std::log10(bi / bo));
    }
    // 1.3: nastro (head bump, alte che saturano prima) e trasformatore (satura i bassi)
    {
        Params p = off; p.satOn = 1; p.satType = 0; p.satDrive = 0.01;
        auto gainAt = [&](double f, double lvl) {
            AudioBuffer h = sine(48000, 0.5, f, lvl); AudioBuffer o = render(h, p);
            double a = 0, b = 0; for (size_t i = 12000; i < 24000; ++i) { a += h.l[i] * h.l[i]; b += o.l[i] * o.l[i]; }
            return 10 * std::log10(b / a);
        };
        double bump = gainAt(60, -30), mid = gainAt(1000, -30);
        CHECK(bump > 0.5 && std::fabs(mid) < 0.2, "nastro a basso livello: head bump %.2f dB a 60 Hz, 1 kHz %.2f dB", bump, mid);
        p.satDrive = 12;
        double hiLoud = gainAt(8000, -3) - gainAt(8000, -40), loLoud = gainAt(1000, -3) - gainAt(1000, -40);
        CHECK(hiLoud < loLoud - 0.3, "nastro: le alte si comprimono prima (8 kHz %.2f dB, 1 kHz %.2f dB)", hiLoud, loLoud);
        p.satType = 2; p.satDrive = 6;
        double bassC = gainAt(60, -3) - gainAt(60, -40), midC = gainAt(2000, -3) - gainAt(2000, -40);
        CHECK(bassC < midC - 0.3, "trasformatore: i bassi saturano piu' dei medi (60 Hz %.2f dB, 2 kHz %.2f dB)", bassC, midC);
    }
    // limitatore con rilascio automatico: stessa sicurezza sul tetto
    {
        Params p = off; p.limiterOn = 1; p.limiterAuto = 1; p.gain = 12; p.ceiling = -1;
        AudioBuffer n = sine(48000, 1, 80, -6);
        AudioBuffer o = render(n, p); double mx = 0; for (float v : o.l) mx = std::max(mx, double(std::fabs(v)));
        CHECK(linToDb(mx) <= -0.99, "rilascio automatico: picco %.2f dBFS sotto il tetto", linToDb(mx));
    }
}

// 1.3 machine learning: descrittore, modello appreso, ottimizzatore CMA-ES
static void testLearning() {
    // descrittore: un mix piu' scuro ha meno alte; un mono ha ampiezza stereo bassissima
    AudioBuffer a = music(48000, 12);
    Params dark; dark.compOn = dark.widthOn = dark.limiterOn = dark.msOn = 0; dark.highShelfGain = -6; dark.highShelfFreq = 6000;
    AudioBuffer d = render(a, dark);
    Features fa = extractFeatures(a), fd = extractFeatures(d);
    CHECK(fa.valid && fd.valid, "descrittore valido");
    CHECK(fd.v[kFiSpec + 17] < fa.v[kFiSpec + 17] - 3, "descrittore: mensola -6 dB a 6 kHz abbassa 11 kHz (%.1f -> %.1f)", fa.v[kFiSpec + 17], fd.v[kFiSpec + 17]);
    AudioBuffer mono = a; mono.r = mono.l;
    Features fm = extractFeatures(mono);
    CHECK(fm.v[kFiWidth + 2] < -35 && fm.v[kFiCorrelation] > 0.99, "descrittore: mono -> laterale %.1f dB, correlazione %.2f", fm.v[kFiWidth + 2], fm.v[kFiCorrelation]);

    // modello: master tutti "chiari"; coppie in cui il master e' chiaro anche se il mix e' scuro -> a basso sulle alte
    std::vector<TrainingItem> items;
    for (int k = 0; k < 6; ++k) {
        TrainingItem it; it.style = Style::Electronic; it.master = fa; it.master.v[kFiSpec + 17] += 0.3 * k;
        it.hasMix = true; it.mix = fd; it.mix.v[kFiSpec + 17] += 0.5 * k;
        items.push_back(it);
    }
    MasterModel m = trainModel(items);
    CHECK(m.loaded && m.pairs == 6 && m.masters[0] == 6 && m.masters[int(Style::Electronic)] == 6, "modello: 6 master, 6 coppie");
    LearnTarget t = m.predict(fd, Style::Electronic);
    CHECK(t.valid && t.mu[kFiSpec + 17] > fd.v[kFiSpec + 17] + 1.5, "modello: per un mix scuro chiede alte piu' alte (%.1f vs mix %.1f)", t.mu[kFiSpec + 17], fd.v[kFiSpec + 17]);
    std::string err;
    MasterModel m2;
    CHECK(m2.fromJson(m.toJson(), err) && std::fabs(m2.a[3] - m.a[3]) < 1e-3 && std::fabs(m2.mean[0][5] - m.mean[0][5]) < 1e-3, "modello: salvataggio e lettura JSON (%s)", err.c_str());

    // ottimizzatore: il bersaglio (master chiari) deve spingere a schiarire il mix scuro
    Params start; start.eqOn = 1; start.compOn = 0; start.widthOn = 1; start.msOn = 1; start.limiterOn = 1; start.ceiling = -1;
    start.gain = 6;
    OptimizeOptions oo; oo.model = &m; oo.targetLufs = fd.v[kFiIntegrated] + 6; oo.maxEvals = 96; oo.excerptSec = 10;
    OptimizeResult r = optimizeMaster(d, start, Style::Electronic, oo);
    CHECK(r.ran && r.lossEnd < r.lossStart, "ottimizzatore: distanza %.2f -> %.2f", r.lossStart, r.lossEnd);
    CHECK(r.params.highShelfGain > start.highShelfGain + 0.3, "ottimizzatore: alza le alte su un mix scuro (mensola %+.1f dB)", r.params.highShelfGain);
    // senza modello non fa nulla
    OptimizeOptions none;
    OptimizeResult r0 = optimizeMaster(d, start, Style::Electronic, none);
    CHECK(!r0.ran && r0.params.highShelfGain == start.highShelfGain, "ottimizzatore senza modello: parametri invariati");
}

// 1.3: clipper sovracampionato con ginocchio, limitatore con rilevamento e carattere
static void testClipLimit13() {
    Params off; off.eqOn = off.compOn = off.widthOn = off.msOn = off.limiterOn = 0; off.bassMono = 0;
    auto peakOf = [](const AudioBuffer& o) { double m = 0; for (size_t i = 4800; i < o.frames(); ++i) m = std::max(m, double(std::fabs(o.l[i]))); return m; };
    // sotto il ginocchio il clipper e' trasparente
    {
        Params p = off; p.clipOn = 1; p.clipThreshold = -1; p.clipKnee = 40;
        AudioBuffer s = sine(48000, 1, 1000, -12), o = render(s, p);
        double err = 0;
        for (size_t i = 4800; i < o.frames(); ++i) err = std::max(err, double(std::fabs(o.l[i] - s.l[i])));
        CHECK(err < 3e-3, "clipper: segnale a -12 dBFS invariato (errore %.2g)", err);
    }
    // sopra la soglia il tetto e' rispettato (Clean e Analog, ginocchio duro e morbido)
    for (int type = 0; type < 2; ++type)
        for (double knee : {0.0, 100.0}) {
            Params p = off; p.clipOn = 1; p.clipThreshold = -3; p.clipKnee = knee; p.clipType = type;
            AudioBuffer s = sine(48000, 1, 100, 3), o = render(s, p);
            double pk = linToDb(peakOf(o));
            CHECK(pk < (type ? -2.4 : -2.6) && pk > -4.5, "clipper tipo %d ginocchio %.0f: picco %.2f dBFS (tetto -3)", type, knee, pk);
        }
    // 8x: meno aliasing di un seno alto tagliato forte (energia sotto 1 kHz, dove non ci sono armoniche vere)
    {
        double lowE[2];
        for (int os = 0; os < 2; ++os) {
            Params p = off; p.clipOn = 1; p.clipThreshold = -6; p.clipKnee = 0; p.clipOs = os;
            AudioBuffer s = sine(48000, 1, 7919, 0), o = render(s, p);
            LR4 lp; lp.setLowpass(48000, 1000);
            double e = 0;
            for (size_t i = 0; i < o.frames(); ++i) { double y = lp.process(o.l[i]); if (i > 4800) e += y * y; }
            lowE[os] = 10 * std::log10(e / double(o.frames()) + 1e-30);
        }
        CHECK(lowE[1] < -70, "clipper 8x: aliasing sotto 1 kHz %.1f dB (4x %.1f dB)", lowE[1], lowE[0]);
    }
    // limitatore: tre caratteri e tre rilevamenti, sempre sotto il tetto (true peak con 4x e 8x)
    for (int type = 0; type < 3; ++type)
        for (int tp = 0; tp < 3; ++tp) {
            Params p = off; p.limiterOn = 1; p.gain = 12; p.ceiling = -1; p.limiterType = type; p.limiterTp = tp;
            AudioBuffer s = music(48000, 4), o = render(s, p);
            Analysis a = analyze(o);
            double lim = tp == 0 ? a.samplePeak : a.truePeak;
            CHECK(lim <= -0.95 + (tp == 1 ? 0.0 : 0.05), "limitatore carattere %d rilevamento %d: %s %.2f (tetto -1)", type, tp, tp ? "true peak" : "picco campione", lim);
        }
}

static void testSeparate(const char* argv0) {
    std::printf("Separazione della voce (HTDemucs)\n");
    std::string model = findDemucsModel(argv0), err;
    if (model.empty()) { std::printf("  modello assente: prove saltate\n"); return; }
    DemucsVocals net;
    CHECK(net.load(model, err), "caricamento del modello: %s", err.c_str());
    if (!net.ok()) return;
    AudioBuffer sil, v;
    sil.sampleRate = 48000; sil.l.assign(48000 * 2, 0.0f); sil.r = sil.l;
    CHECK(net.separate(sil, v, err) && v.frames() == sil.frames(), "silenzio: %s", err.c_str());
    float mx = 0;
    for (size_t i = 0; i < v.frames(); ++i) mx = std::max({mx, std::abs(v.l[i]), std::abs(v.r[i])});
    CHECK(mx == 0.0f, "silenzio -> voce %.3g", mx);
    AudioBuffer nz = sine(48000, 3.3, 220, -12);
    for (size_t i = 0; i < nz.frames(); ++i) { nz.l[i] += float(0.05 * white()); nz.r[i] += float(0.05 * white()); }
    bool ok = net.separate(nz, v, err);
    CHECK(ok && v.frames() == nz.frames() && v.sampleRate == 48000, "lunghezza: %zu invece di %zu", v.frames(), nz.frames());
    bool finite = true;
    double ev = 0, en = 0;
    for (size_t i = 0; i < v.frames(); ++i) {
        finite = finite && std::isfinite(v.l[i]) && std::isfinite(v.r[i]);
        ev += double(v.l[i]) * v.l[i];
        en += double(nz.l[i]) * nz.l[i];
    }
    CHECK(finite, "uscita non finita");
    CHECK(ev < en, "la voce di un seno con rumore non supera il mix (%.3g >= %.3g)", ev, en);
}

// 1.5: nuovi moduli (clipper, stereo, de-esser v2, glue 4x, multibanda, saturazione 5 stili, transienti, EQ passivo, Color)
static void testV15() {
    std::printf("Moduli 1.5\n");
    Params off; off.eqOn = off.compOn = off.widthOn = off.msOn = off.limiterOn = 0; off.bassMono = 0;
    auto rmsDb = [](const std::vector<float>& v, size_t a, size_t b) {
        double e = 0; for (size_t i = a; i < b && i < v.size(); ++i) e += double(v[i]) * v[i];
        return 10 * std::log10(e / double(b - a) + 1e-30);
    };
    auto peakOf = [](const AudioBuffer& o, size_t from = 4800) { double m = 0; for (size_t i = from; i < o.frames(); ++i) m = std::max({m, double(std::fabs(o.l[i])), double(std::fabs(o.r[i]))}); return m; };
    auto finite = [](const AudioBuffer& o) { for (size_t i = 0; i < o.frames(); ++i) if (!std::isfinite(o.l[i]) || !std::isfinite(o.r[i])) return false; return true; };

    {
        Params p; CHECK(setParam(p, "satType", 4) && p.satType == 4 && setParam(p, "glueRatio", 20) && p.glueRatio == 20,
                        "parametri: satType fino a 4 (pentodo), glueRatio fino a 20:1");
    }
    // ordine a 11 moduli: standard, andata e ritorno, codici della 1.2/1.3 validi
    {
        Params d; int o[ModCount];
        decodeChain(d, o);
        int std11[kBaseModCount] = {ModMs, ModEq, ModPeq, ModDeess, ModComp, ModColor, ModTrans, ModSat, ModWidth, ModClip, ModGlue};
        bool same = true; for (int i = 0; i < kBaseModCount; ++i) same = same && o[i] == std11[i];
        for (int i = kBaseModCount; i < ModCount; ++i) same = same && o[i] == i;  // 1.6: istanze 2 e 3 in fondo
        CHECK(same, "ordine 1.5 standard: EQ passivo dopo l'EQ, Color dopo il compressore");
        bool ok = true;
        for (double code : {0.0, 12345.0, 40320.0, 362879.0})
            for (int pp = 0; pp <= 9; ++pp)
                for (int cp = 0; cp <= 10; ++cp) {
                    decodeOrder(code, pp, cp, o);
                    bool seen[kBaseModCount] = {}; for (int i = 0; i < kBaseModCount; ++i) { if (o[i] < 0 || o[i] >= kBaseModCount || seen[o[i]]) ok = false; else seen[o[i]] = true; }
                    double c2 = -1, p2 = -1, q2 = -1;
                    if (!encodeChain(o, c2, p2, q2) || c2 != code || p2 != pp || q2 != cp) ok = false;
                    int o9[kLegacyModCount], j = 0; decodeOrder(code, o9);
                    for (int i = 0; i < kBaseModCount; ++i) if (o[i] != ModPeq && o[i] != ModColor && o[i] != o9[j++]) ok = false;
                }
        CHECK(ok, "ordine 1.5: codifica reversibile e compatibile con chainOrder della 1.2/1.3");
        int bad[kBaseModCount] = {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
        double c, pp, cp; CHECK(!encodeChain(bad, c, pp, cp), "ordine 1.5: una non permutazione e' rifiutata");
    }
    // latenza dichiarata giusta anche con i moduli sovracampionati accesi (transienti neutri = identita')
    {
        Params p = off; p.transOn = 1;
        AudioBuffer s = sine(48000, 0.5, 1000, -12), o = render(s, p);
        double e = 0; for (size_t i = 4800; i < o.frames() - 100; ++i) e = std::max(e, double(std::fabs(o.l[i] - s.l[i])));
        CHECK(e < 2e-3, "transienti a zero: identita' allineata alla latenza (errore %.2g)", e);
    }
    // clipper: guadagno contro il tetto, uscita, misure
    {
        Params p = off; p.clipOn = 1; p.clipThreshold = -3; p.clipGain = 12;
        AudioBuffer s = sine(48000, 1, 200, -6);
        double pk = linToDb(peakOf(render(s, p)));
        CHECK(pk < -2.5 && pk > -4, "clipper +12 dB: picco %.2f dBFS al tetto (-3)", pk);
        p.clipOut = -6; double pk2 = linToDb(peakOf(render(s, p)));
        CHECK(std::fabs(pk2 - pk + 6) < 0.2, "clipper: uscita -6 dB (%.2f -> %.2f)", pk, pk2);
        Chain c; c.prepare(48000); c.setParams(p);
        std::vector<float> l(s.l), r(s.r); c.process(l.data(), r.data(), int(l.size()));
        Meters m = c.meters();
        CHECK(m.clipGrDb > 8 && m.clipGrDb < 10 && m.clipOver[0] == 1 && m.clipOver[1] == 1 && std::fabs(m.clipInDb - 6) < 0.5,
              "clipper: misure riduzione %.1f dB, over %g/%g, ingresso %.1f dBFS", m.clipGrDb, m.clipOver[0], m.clipOver[1], m.clipInDb);
        double d[kDynCount]; metersToDyn(m, d);
        CHECK(d[11] == m.clipGrDb && d[12] == 1 && d[16] == m.clipInDb && d[17] == m.clipOutDb, "dyn: indici del clipper");
    }
    // stereo: shuffle +6 dB sul Side basso, Mid invariato; trim
    {
        Params p = off; p.widthOn = 1; p.stSpace = 6; p.stShuffleFreq = 220;
        AudioBuffer side = sine(48000, 1, 50, -12); for (auto& v : side.r) v = -v;
        AudioBuffer mid = sine(48000, 1, 50, -12);
        double gs = rmsDb(render(side, p).l, 24000, 48000) - rmsDb(side.l, 24000, 48000);
        double gm = rmsDb(render(mid, p).l, 24000, 48000) - rmsDb(mid.l, 24000, 48000);
        CHECK(gs > 5 && gs < 6.5 && std::fabs(gm) < 0.01, "shuffle: Side a 50 Hz %+.2f dB, Mid %+.3f dB", gs, gm);
        p.stSpace = 0; p.stInTrim = -3; p.stOutTrim = 1;
        double gt = rmsDb(render(mid, p).l, 24000, 48000) - rmsDb(mid.l, 24000, 48000);
        CHECK(std::fabs(gt + 2) < 0.02, "stereo: trim -3 / +1 dB -> %+.2f dB", gt);
    }
    // de-esser v2: un tono acuto costante non viene tagliato (Auto), le sibilanti brevi si'
    // (1.6: la v2 resta quella della 1.5 con deessAlgo = 0; la v3 ha le sue prove in testDeessV3)
    {
        Params p = off; p.deessOn = 1; p.deessAlgo = 0;
        AudioBuffer t = sine(48000, 5, 7000, -12);
        AudioBuffer o = render(t, p);
        double g = rmsDb(o.l, 48000 * 3, 48000 * 5) - rmsDb(t.l, 48000 * 3, 48000 * 5);
        CHECK(g > -1.0, "de-esser: tono costante a 7 kHz tagliato di %.2f dB (al massimo ~1)", g);
        // voce: 300 Hz a -18 dBFS + raffiche di rumore 5-10 kHz da 150 ms ogni 600 ms
        AudioBuffer v = sine(48000, 6, 300, -18);
        Biquad h1, h2; h1.setHighpass(48000, 5000, 0.7); h2.setLowpass(48000, 10000, 0.7);
        std::vector<char> burst(v.frames(), 0);
        for (size_t i = 0; i < v.frames(); ++i) {
            double n = h2.process(h1.process(white())) * 0.25;
            bool on = (i % 28800) < 7200 && i > 48000;
            burst[i] = on;
            if (on) { v.l[i] += float(n); v.r[i] += float(n); }
        }
        AudioBuffer ov = render(v, p);
        Biquad a1, a2; a1.setHighpass(48000, 4000, 0.7); a2.setHighpass(48000, 4000, 0.7);
        double ei = 0, eo = 0, gi = 0, go = 0;
        for (size_t i = 0; i < v.frames(); ++i) {
            double x = a1.process(v.l[i]), y = a2.process(ov.l[i]);
            if (burst[i] && (i % 28800) > 960) { ei += x * x; eo += y * y; }
            if (!burst[i] && (i % 28800) > 7200 + 4800 && i > 48000) { gi += double(v.l[i]) * v.l[i]; go += double(ov.l[i]) * ov.l[i]; }
        }
        double cut = 10 * std::log10(eo / ei), voiced = 10 * std::log10(go / gi);
        CHECK(cut < -1.0 && cut > -4.5, "de-esser: raffiche sibilanti ridotte di %.2f dB (taglio massimo di partenza 3 dB)", cut);
        CHECK(std::fabs(voiced) < 0.2, "de-esser: parte sonora tra le sibilanti invariata (%.2f dB)", voiced);
        Chain c; c.prepare(48000); c.setParams(p);
        std::vector<float> l(v.l.begin(), v.l.begin() + 86400 + 4000), r(l);  // dentro la seconda raffica
        c.process(l.data(), r.data(), int(l.size()));
        CHECK(c.meters().deessDetect > 0.5, "de-esser: rilevazione durante una sibilante %.2f", c.meters().deessDetect);
        // l'ascolto delle sibilanti e' solo per il monitor: l'esportazione lo ignora
        Params q = p; q.deessListen = 2;
        AudioBuffer oq = render(v, q);
        double dd = 0; for (size_t i = 0; i < ov.frames(); ++i) dd = std::max(dd, double(std::fabs(ov.l[i] - oq.l[i])));
        CHECK(dd == 0, "de-esser: l'esportazione ignora l'ascolto (%.2g)", dd);
    }
    // progetto accoppiato: campana a 15 kHz uguale all'analogica anche vicino a Nyquist
    {
        Biquad b; designMatched(b, AnalogType::Peak, 48000, 15000, 1.0, 6);
        double err = 0;
        for (double f : {1000.0, 5000.0, 10000.0, 15000.0, 18000.0, 20000.0})
            err = std::max(err, std::fabs(linToDb(std::abs(b.response(48000, f))) - linToDb(std::abs(analogResponse(AnalogType::Peak, f, 15000, 1.0, 6)))));
        CHECK(err < 0.75, "campana accoppiata a 15 kHz: scarto dall'analogica %.2f dB", err);
        Biquad hs; designMatched(hs, AnalogType::HighShelf, 48000, 8000, 0.7, -6);
        double e2 = 0;
        for (double f : {100.0, 2000.0, 8000.0, 16000.0, 22000.0})
            e2 = std::max(e2, std::fabs(linToDb(std::abs(hs.response(48000, f))) - linToDb(std::abs(analogResponse(AnalogType::HighShelf, f, 8000, 0.7, -6)))));
        CHECK(e2 < 0.6, "mensola alta accoppiata: scarto dall'analogica %.2f dB", e2);
    }
    // EQ passivo: neutro a zero, esaltazioni dove devono essere
    {
        Params p = off; p.peqOn = 1;
        AudioBuffer s = sine(48000, 1, 1000, -18), o = render(s, p);
        double e = 0; for (size_t i = 4800; i < o.frames(); ++i) e = std::max(e, double(std::fabs(o.l[i] - s.l[i])));
        CHECK(linToDb(e / dbToLin(-18)) < -60, "EQ passivo a zero: trasparente (residuo %.1f dB, solo il trasformatore)", linToDb(e / dbToLin(-18)));
        p.peqLfBoost = 10; p.peqLfFreq = 54;
        auto gainAt = [&](double f) { AudioBuffer h = sine(48000, 1, f, -30); return rmsDb(render(h, p).l, 24000, 48000) - rmsDb(h.l, 24000, 48000); };
        double g20 = gainAt(20), g1k = gainAt(1000);
        CHECK(g20 > 6.5 && g20 < 11 && std::fabs(g1k) < 0.5, "EQ passivo: bassi +10 dB a 54 Hz -> 20 Hz %+.1f dB, 1 kHz %+.2f dB", g20, g1k);
        p.peqLcCut = 10; p.peqLcFreq = 180;
        double g120 = gainAt(120), g20b = gainAt(20);
        CHECK(g120 < g20b - 3, "EQ passivo: esaltazione + taglio = mensola con la buca (20 Hz %+.1f, 120 Hz %+.1f dB)", g20b, g120);
        p = off; p.peqOn = 1; p.peqHbBoost = 10; p.peqHbFreq = 12000;
        double g12 = gainAt(12000), g1 = gainAt(1000);
        CHECK(g12 > 9 && g12 < 10.5 && std::fabs(g1) < 0.5, "EQ passivo: alti +10 dB a 12 kHz -> %+.1f dB (1 kHz %+.2f dB)", g12, g1);
    }
    // Color: riduce sopra la soglia, trasparente sotto
    {
        Params p = off; p.colorOn = 1; p.colorThreshold = -20; p.colorRatio = 4; p.colorDrive = 0; p.colorAttack = 1;
        AudioBuffer s = sine(48000, 1, 1000, -6);
        double g = rmsDb(render(s, p).l, 24000, 48000) - rmsDb(s.l, 24000, 48000);
        CHECK(g < -8, "Color 4:1 a -20 dB su un seno a -6 dB: %.1f dB", g);
        p.colorThreshold = -18; p.colorRatio = 2;
        AudioBuffer q = sine(48000, 1, 1000, -40), o = render(q, p);
        double e = 0; for (size_t i = 4800; i < o.frames(); ++i) e = std::max(e, double(std::fabs(o.l[i] - q.l[i])));
        CHECK(e < 1e-4, "Color sotto la soglia senza colore: trasparente (%.2g)", e);
        p.colorDrive = 100; p.colorMs = 1;
        o = render(music(48000, 3), p);
        CHECK(finite(o), "Color M/S con colore al massimo: uscita finita");
        Chain c; c.prepare(48000); p.colorDrive = 30; p.colorMs = 0; p.colorThreshold = -20; c.setParams(p);
        std::vector<float> l(s.l), r(s.r); c.process(l.data(), r.data(), int(l.size()));
        CHECK(c.meters().colorGrDb > 5, "Color: misura della riduzione %.1f dB", c.meters().colorGrDb);
    }
    // multibanda: un 808 a 50 Hz con ~3 dB di riduzione non distorce (THD < -40 dB)
    {
        Params p = off; p.compOn = 1;  // valori di partenza: bassi soglia -18, 1,5:1, attacco 50 ms, rilascio 300 ms
        AudioBuffer s = sine(48000, 3, 50, -9), o = render(s, p);
        auto goertzel = [&](double f) {
            double re = 0, im = 0; size_t a = 96000, n = 48000;
            for (size_t i = a; i < a + n; ++i) { double w = 2 * kPi * f * i / 48000; re += o.l[i] * std::cos(w); im += o.l[i] * std::sin(w); }
            return std::sqrt(re * re + im * im);
        };
        double h1 = goertzel(50), hs = 0;
        for (int k = 2; k <= 9; ++k) { double h = goertzel(50.0 * k); hs += h * h; }
        double thd = 10 * std::log10(hs / (h1 * h1) + 1e-30), gr = -(rmsDb(o.l, 96000, 144000) - rmsDb(s.l, 96000, 144000));
        CHECK(gr > 2 && gr < 4.5 && thd < -40, "multibanda: 50 Hz con %.1f dB di riduzione, THD %.1f dB", gr, thd);
        // escursione massima ed espansione
        p.compMode = 1; p.midThreshold = -40; p.midRatio = 10; p.midRange = 3;
        AudioBuffer k = sine(48000, 1, 1000, -6);
        double g = rmsDb(render(k, p).l, 24000, 48000) - rmsDb(k.l, 24000, 48000);
        CHECK(g > -3.3 && g < -2.5, "multibanda: escursione 3 dB -> riduzione %.2f dB", g);
        p.midRange = 30; p.midThreshold = -30; p.midRatio = 2; p.midExpand = 1;
        AudioBuffer qk = sine(48000, 1, 1000, -46);
        double ge = rmsDb(render(qk, p).l, 24000, 48000) - rmsDb(qk.l, 24000, 48000);
        CHECK(ge < -8, "multibanda: espansione 1:2 sotto la soglia -> %.1f dB", ge);
        AudioBuffer lk = sine(48000, 1, 1000, -10);
        double gl = rmsDb(render(lk, p).l, 24000, 48000) - rmsDb(lk.l, 24000, 48000);
        CHECK(std::fabs(gl) < 0.1, "multibanda: espansione sopra la soglia nessun effetto (%.2f dB)", gl);
    }
    // Glue 4x: stessa riduzione, nessun problema
    {
        Params p = off; p.glueOn = 1; p.glueThreshold = -20; p.glueRatio = 4; p.glueAttack = 1; p.glueHpf = 0;
        AudioBuffer h = sine(48000, 1, 1000, -6);
        double g0 = rmsDb(render(h, p).l, 24000, 48000);
        p.glueOs = 2; AudioBuffer o = render(h, p);
        double g4 = rmsDb(o.l, 24000, 48000);
        CHECK(finite(o) && std::fabs(g4 - g0) < 0.7, "Glue 4x: livello %.2f dB contro %.2f dB", g4, g0);
    }
    // saturazione: 5 stili compensati a basso livello, Punish, filtri del ramo saturato, aliasing basso
    {
        for (int t = 0; t < 5; ++t) {
            Params p = off; p.satOn = 1; p.satType = t; p.satDrive = 12;
            AudioBuffer q = sine(48000, 0.5, 1000, -60);
            double g = rmsDb(render(q, p).l, 12000, 24000) - rmsDb(q.l, 12000, 24000);
            CHECK(std::fabs(g) < (t == 3 ? 0.4 : 0.3), "saturazione stile %d a -60 dBFS: %.2f dB", t, g);
        }
        Params p = off; p.satOn = 1; p.satType = 0; p.satDrive = 0.01;
        AudioBuffer hf = sine(48000, 0.5, 15000, -40);
        double ghf = rmsDb(render(hf, p).l, 12000, 24000) - rmsDb(hf.l, 12000, 24000);
        CHECK(ghf > -1.2, "saturazione 4x: niente perdita di alte a 15 kHz (%.2f dB, nastro con -0,6 dB di aria)", ghf);
        p.satLowCut = 200; p.satMix = 100;
        AudioBuffer lo = sine(48000, 0.5, 50, -30);
        double glc = rmsDb(render(lo, p).l, 12000, 24000) - rmsDb(lo.l, 12000, 24000);
        CHECK(glc < -20, "saturazione: taglio bassi a 200 Hz sul ramo saturato -> 50 Hz %.1f dB", glc);
        p.satLowCut = 20; p.satFocus = 2; p.satFocusFreq = 400; p.satDrive = 18;  // tieni i bassi: 50 Hz pulito
        AudioBuffer lb = sine(48000, 1, 50, -3), ob = render(lb, p);
        double e = rmsDb(ob.l, 24000, 48000) - rmsDb(lb.l, 24000, 48000);
        CHECK(std::fabs(e) < 0.1, "saturazione focus 'tieni i bassi': 50 Hz a -3 dBFS con drive 18 dB intatto (%.2f dB)", e);
        Params a = off; a.satOn = 1; a.satType = 4; a.satDrive = 18; a.satPunish = 1;
        AudioBuffer s = sine(48000, 1, 7919, -3), o = render(s, a);
        CHECK(finite(o), "saturazione pentodo + Punish: uscita finita");
        Biquad h1, h2, l1, l2; h1.setHighpass(48000, 100, 0.7); h2.setHighpass(48000, 100, 0.7); l1.setLowpass(48000, 1000, 0.7); l2.setLowpass(48000, 1000, 0.7);
        double ea = 0; for (size_t i = 0; i < o.frames(); ++i) { double y = l2.process(l1.process(h2.process(h1.process(o.l[i])))); if (i > 4800) ea += y * y; }
        double ald = 10 * std::log10(ea / double(o.frames()) + 1e-30);
        CHECK(ald < -60, "saturazione 4x: aliasing sotto 1 kHz %.1f dB", ald);
    }
    // transienti: attacco, clip a 0 dBFS, grafico e misura del guadagno
    {
        AudioBuffer d; d.sampleRate = 48000; d.l.resize(48000 * 3); d.r.resize(d.l.size());
        for (size_t i = 0; i < d.frames(); ++i) { double t = std::fmod(double(i) / 48000, 0.5); d.l[i] = d.r[i] = float(0.7 * std::exp(-t * 12) * std::sin(2 * kPi * 120 * t)); }
        Params p = off; p.transOn = 1; p.transAttack = 100;
        double pk0 = peakOf(d), pk1 = peakOf(render(d, p));
        CHECK(pk1 > pk0 * 1.2, "transienti: attacco +100 alza i colpi (%.2f -> %.2f)", pk0, pk1);
        p.transClip = 1; double pk2 = peakOf(render(d, p));
        CHECK(pk2 <= 1.0001 && pk2 > 0.8, "transienti: clip a 0 dBFS (picco %.3f)", pk2);
        p.transPump = 100; p.transSustain = -50; p.transSpeed = 90; p.transMix = 50;
        Chain c; c.prepare(48000); c.setParams(p);
        std::vector<float> l(d.l), r(d.r); c.process(l.data(), r.data(), int(l.size()));
        Meters m = c.meters();
        int nz = 0; bool fin = true;
        for (int i = 0; i < 3 * TransientShaper::kScopeCols; ++i) { fin = fin && std::isfinite(m.transScope[i]); if (m.transScope[i] != 0) ++nz; }
        CHECK(fin && nz > 300 && std::isfinite(m.transGainDb), "transienti: grafico pieno (%d valori) e misura del guadagno %.2f dB", nz, m.transGainDb);
    }
    // tutto acceso con valori estremi: niente NaN
    {
        Params p; p.deessOn = p.transOn = p.satOn = p.clipOn = p.glueOn = p.peqOn = p.colorOn = 1;
        p.deessAmount = 100; p.deessRange = 12; p.deessVoiced = 6; p.satType = 4; p.satPunish = 1; p.satDrive = 24; p.satThump = 1; p.satLowCut = 300;
        p.satHighCut = 3000; p.satSteep = 1; p.satTone = 100; p.satFocus = 1; p.transAttack = 100; p.transPump = -100; p.transClip = 1;
        p.peqLfBoost = 17; p.peqLcCut = 22; p.peqHbBoost = 12.5; p.peqHbFreq = 20000; p.peqHbQ = 0.1; p.peqHcCut = 14.5; p.peqHcFreq = 19500;
        p.colorDrive = 100; p.colorRatio = 10; p.colorThreshold = -40; p.colorMs = 1; p.clipGain = 18; p.glueOs = 2; p.stSpace = 12;
        p.lowExpand = 1; p.compKnee = 0; p.lowRange = 0;
        AudioBuffer o = render(music(48000, 3), p);
        CHECK(finite(o), "tutti i moduli 1.5 al massimo: uscita finita");
        p.peqPos = 0; p.colorPos = 10; o = render(music(48000, 1), p);
        CHECK(finite(o), "moduli 1.5 spostati: uscita finita");
    }
}


// ---------- 1.6: il riferimento non abbassa mai il brano (bug dello standalone) e migrazione degli stati
static AudioBuffer scaled(const AudioBuffer& in, double db) {
    AudioBuffer o = in;
    float g = float(std::pow(10.0, db / 20));
    for (auto& x : o.l) x *= g;
    for (auto& x : o.r) x *= g;
    return o;
}
static double integratedOf(const AudioBuffer& b) { return analyze(b).integrated; }

// 1.6: avanzamento complessivo del mastering automatico per la barra in percentuale dell'interfaccia
static void testAutoProgress() {
    std::printf("Avanzamento del mastering automatico\n");
    AudioBuffer in = music(44100, 20);
    AutoOptions opt;
    opt.targetLufs = -12;
    std::vector<double> v;
    opt.progress = [&](double x) { v.push_back(x); };
    AutoResult r = autoMaster(in, opt);
    bool mono = true, finite = true;
    for (size_t i = 0; i < v.size(); ++i) {
        finite = finite && std::isfinite(v[i]) && v[i] >= 0 && v[i] <= 1;
        if (i && v[i] < v[i - 1]) mono = false;
    }
    CHECK(v.size() >= 5, "avanzamento: solo %zu aggiornamenti", v.size());
    CHECK(mono && finite, "avanzamento non monotono o fuori da 0..1");
    CHECK(!v.empty() && v.front() < 0.05, "avanzamento: il primo valore %.3f non parte da 0", v.empty() ? -1.0 : v.front());
    CHECK(!v.empty() && v.back() >= 0.93, "avanzamento: l'ultimo valore %.3f non arriva al render finale", v.empty() ? -1.0 : v.back());
    CHECK(std::isfinite(r.after.integrated), "avanzamento: mastering riuscito");
}

static void testV16() {
    std::printf("1.6: riferimento e migrazione\n");
    // migrazione: deessAlgo = 0 per gli stati 1.0-1.5, 1 per i nuovi; tabella solo allungata in coda
    {
        size_t n = 0;
        const ParamInfo* t = paramTable(n);
        const ParamInfo* da = findParam("deessAlgo");
        CHECK(da && missingParamValue(*da, 1) == 0 && missingParamValue(*da, kStateVersion) == 1, "valore legacy di deessAlgo");
        CHECK(std::string(t[173].id) == "colorMs", "indice 173 non e' piu' colorMs: id AU/VST3 spostati");
        CHECK(n > 174 && n < 512, "tabella: %zu parametri", n);
        const ParamInfo* pm = findParam("peqMode");
        CHECK(pm && missingParamValue(*pm, 1) == 0, "peqMode per gli stati vecchi");
        Params def;
        for (size_t i = 174; i < n; ++i) CHECK(std::isfinite(def.*(t[i].field)), "%s", t[i].id);
    }
    // riferimento: brano a circa -22 LUFS, riferimenti forte, silenzioso, mono, a 11,025 kHz
    const double fs = 48000;
    AudioBuffer track = scaled(music(fs, 12), 0);
    double trackLufs = integratedOf(track);
    track = scaled(track, -22 - trackLufs);
    trackLufs = integratedOf(track);
    AudioBuffer loud = scaled(music(fs, 12), 0);
    loud = scaled(loud, -9 - integratedOf(loud));
    AudioBuffer quiet = scaled(loud, -31);
    AudioBuffer mono = loud;
    mono.r = mono.l;
    AudioBuffer low;
    std::string err;
    resample(loud, 11025, low, err);
    AutoOptions base;
    base.optimize = false;
    AutoResult none = autoMaster(track, base);
    struct R { const char* name; const AudioBuffer* b; };
    const R refs[] = {{"forte", &loud}, {"silenzioso", &quiet}, {"mono", &mono}, {"11 kHz", &low}};
    for (const R& r : refs) {
        Analysis ra = analyze(*r.b);
        for (int useLoud = 0; useLoud < 2; ++useLoud) {
            AutoOptions o = base;
            o.reference = &ra;
            o.useReferenceLoudness = useLoud;
            AutoResult res = autoMaster(track, o);
            bool finite = true;
            size_t n = 0;
            const ParamInfo* t = paramTable(n);
            for (size_t i = 0; i < n; ++i) finite = finite && std::isfinite(res.params.*(t[i].field));
            CHECK(finite, "riferimento %s (loudness %d): parametri non finiti (NaN)", r.name, useLoud);
            CHECK(res.params.inputGain == none.params.inputGain, "riferimento %s: il gain d'ingresso cambia (%g contro %g)", r.name,
                  res.params.inputGain, none.params.inputGain);
            CHECK(res.after.integrated >= trackLufs - 0.5, "riferimento %s (loudness %d): master %.1f LUFS sotto l'originale %.1f",
                  r.name, useLoud, res.after.integrated, trackLufs);
            if (!useLoud)
                CHECK(std::fabs(res.after.integrated - none.after.integrated) < 1.0, "riferimento %s senza loudness: %.1f contro %.1f LUFS",
                      r.name, res.after.integrated, none.after.integrated);
            if (r.b == &mono) CHECK(std::fabs(res.params.width - none.params.width) < 1e-9, "riferimento mono: width %g (senza: %g)", res.params.width, none.params.width);
        }
    }
}

// 1.6: EQ passivo a 8 bande, Stereo / Dual mono, curve misurate, manopole senza scalini.
// Scrive build/peq-curve-ref.json: le curve del motore per tests/peq-curva.js (stesse formule nell'interfaccia).
static void testPassiveEq16() {
    std::printf("1.6: EQ passivo (8 bande, dual mono, curve)\n");
    const bool verbose = std::getenv("PRECISION_VERBOSE") != nullptr;
    // risposta misurata: impulso piccolo (il trasformatore resta sotto -120 dB) e DFT diretta alle frequenze volute
    auto measure = [](const Params& p, double fs, const std::vector<double>& fr, std::vector<double>& dbL, std::vector<double>& dbR) {
        PassiveEq e;
        e.prepare(fs);
        e.update(p);
        e.reset();
        const int n = 1 << 16;
        const double amp = 1e-4;
        std::vector<double> hl(n), hr(n);
        for (int i = 0; i < n; ++i) {
            double l = i ? 0.0 : amp, r = l;
            e.process(l, r);
            hl[i] = l / amp;
            hr[i] = r / amp;
        }
        dbL.clear();
        dbR.clear();
        for (double f : fr) {
            std::complex<double> L = 0, R = 0;
            const std::complex<double> w = std::polar(1.0, -2 * kPi * f / fs);
            std::complex<double> z = 1;
            for (int i = 0; i < n; ++i) { L += hl[i] * z; R += hr[i] * z; z *= w; if ((i & 1023) == 1023) z /= std::abs(z); }
            dbL.push_back(linToDb(std::abs(L)));
            dbR.push_back(linToDb(std::abs(R)));
        }
    };
    // il prototipo analogico delle stesse sezioni (il "progetto")
    auto analogDb = [](const Params& p, int ch, double f) {
        PassiveEq::Spec s[PassiveEq::kBands];
        std::complex<double> h = dbToLin(PassiveEq::specs(p, ch, s));
        for (const auto& x : s) if (std::fabs(x.db) > 1e-4) h *= analogResponse(x.t, f, x.f, x.q, x.db);
        return linToDb(std::abs(h));
    };
    auto engDb = [](const Params& p, int ch, double fs, double f) { return linToDb(std::abs(PassiveEq::responseOf(p, ch, fs, f))); };
    std::vector<double> fr;
    for (int i = 0; i < 64; ++i) fr.push_back(20 * std::pow(1000.0, i / 63.0));
    // parametri casuali (ripetibili) di tutte le bande, L e R
    size_t nt = 0;
    const ParamInfo* tab = paramTable(nt);
    uint64_t seed = 0x9E3779B97F4A7C15ull;
    auto rnd = [&]() { seed ^= seed << 13; seed ^= seed >> 7; seed ^= seed << 17; return double(seed >> 11) / 9007199254740992.0; };
    auto randomPeq = [&](int mode, int link) {
        Params p;
        p.peqOn = 1;
        for (size_t i = 0; i < nt; ++i) {
            std::string id = tab[i].id;
            if (id.rfind("peq", 0) != 0 || std::isdigit((unsigned char)id[3]) || id == "peqPos" || id == "peqOn" || id == "peqMode" || id == "peqRLink") continue;
            const ParamInfo& t = tab[i];
            double v;
            if (t.unit == std::string("Hz")) v = t.min * std::pow(t.max / t.min, rnd());
            else if (id.find("Out") != std::string::npos) v = t.min + (t.max - t.min) * rnd();
            else if (t.unit == std::string("dB")) v = rnd() < 0.35 ? 0.0 : t.max * rnd();
            else v = t.min + (t.max - t.min) * rnd();
            p.*(t.field) = v;
        }
        p.peqMode = mode;
        p.peqRLink = link;
        return p;
    };
    // 1. curve: misura (impulso) contro coefficienti, coefficienti contro prototipo analogico
    {
        double eMeas = 0, eLo = 0, eHi = 0;
        std::string js = "{\"cases\":[";
        for (int c = 0; c < 24; ++c) {
            const double fs = c % 3 == 2 ? 44100 : c % 3 == 1 ? 96000 : 48000;
            Params p = randomPeq(c % 2, 0);
            std::vector<double> mL, mR;
            measure(p, fs, fr, mL, mR);
            js += c ? ",{" : "{";
            js += "\"fs\":" + std::to_string(int(fs)) + ",\"params\":{";
            bool first = true;
            for (size_t i = 0; i < nt; ++i) {
                if (std::string(tab[i].id).rfind("peq", 0) != 0) continue;
                char b[96];
                std::snprintf(b, sizeof b, "%s\"%s\":%.17g", first ? "" : ",", tab[i].id, p.*(tab[i].field));
                js += b;
                first = false;
            }
            for (int ch = 0; ch < 2; ++ch) {
                js += ch ? "],\"R\":[" : "},\"L\":[";
                for (size_t i = 0; i < fr.size(); ++i) {
                    const double f = fr[i], e = engDb(p, ch, fs, f);
                    eMeas = std::max(eMeas, std::fabs((ch ? mR[i] : mL[i]) - e));
                    if (f < fs / 2) (f <= 10000 ? eLo : eHi) = std::max(f <= 10000 ? eLo : eHi, std::fabs(e - analogDb(p, ch, f)));
                    char b[40];
                    std::snprintf(b, sizeof b, "%s%.12g", i ? "," : "", e);
                    js += b;
                }
            }
            js += "]}";
        }
        js += "],\"freqs\":[";
        for (size_t i = 0; i < fr.size(); ++i) js += (i ? "," : "") + std::to_string(fr[i]);
        js += "]}\n";
        if (FILE* f = std::fopen("build/peq-curve-ref.json", "w")) { std::fputs(js.c_str(), f); std::fclose(f); }
        std::printf("  curve EQ passivo (24 casi casuali, 44,1/48/96 kHz, L e R): misura-coefficienti %.4f dB, "
                    "coefficienti-analogico %.3f dB fino a 10 kHz, %.3f dB 10-20 kHz\n", eMeas, eLo, eHi);
        CHECK(eMeas < 0.01, "risposta misurata con l'impulso diversa da response(): %.4f dB", eMeas);
        // le sezioni nuove (medio-bassi, medio-alti) da sole contro il loro prototipo, agli estremi dei comandi
        double eNew = 0, eNewHi = 0;
        for (double fs : {44100.0, 48000.0, 96000.0})
            for (double f0 : {100.0, 1000.0, 2000.0, 10000.0})
                for (double w : {0.1, 0.5, 1.0})
                    for (int cut = 0; cut < 2; ++cut) {
                        Params p;
                        p.peqOn = 1;
                        (f0 < 1500 ? p.peqLmFreq : p.peqHmFreq) = f0;
                        (f0 < 1500 ? p.peqLmQ : p.peqHmQ) = w;
                        (f0 < 1500 ? (cut ? p.peqLmCut : p.peqLmBoost) : (cut ? p.peqHmCut : p.peqHmBoost)) = cut ? 12 : 10;
                        for (double f : fr) {
                            if (f >= fs / 2) continue;
                            double e = std::fabs(engDb(p, 0, fs, f) - analogDb(p, 0, f));
                            (f <= 10000 ? eNew : eNewHi) = std::max(f <= 10000 ? eNew : eNewHi, e);
                        }
                    }
        std::printf("  bande nuove contro il prototipo analogico: %.3f dB fino a 10 kHz, %.3f dB sopra\n", eNew, eNewHi);
        CHECK(eNew < 0.5, "medio-bassi / medio-alti lontani dal prototipo analogico: %.3f dB", eNew);
    }
    // 2. bande nuove: dove devono essere, e l'interazione esaltazione + taglio (non si annullano)
    {
        Params p;
        p.peqOn = 1;
        p.peqLmFreq = 300; p.peqLmBoost = 6;
        double c300 = engDb(p, 0, 48000, 300), c3k = engDb(p, 0, 48000, 3000), c30 = engDb(p, 0, 48000, 30);
        CHECK(std::fabs(c300 - 6) < 0.05 && std::fabs(c3k) < 0.3 && std::fabs(c30) < 0.3, "medio-bassi +6 dB a 300 Hz: %.2f / 30 Hz %.2f / 3 kHz %.2f", c300, c30, c3k);
        p.peqLmCut = 6;
        double m300 = engDb(p, 0, 48000, 300), m100 = engDb(p, 0, 48000, 100), m900 = engDb(p, 0, 48000, 900);
        CHECK(std::fabs(m300) < 0.05 && m100 < -1.2 && m900 < -1.2, "medio-bassi +6 / -6: centro %.2f dB, fianchi %.2f / %.2f dB (la buca)", m300, m100, m900);
        p = Params(); p.peqOn = 1; p.peqHmFreq = 4500; p.peqHmCut = 8; p.peqHmQ = 0.1;
        double h = engDb(p, 0, 48000, 4500), h1 = engDb(p, 0, 48000, 1000);
        CHECK(std::fabs(h + 8) < 0.05 && h1 > -1.5, "medio-alti -8 dB a 4,5 kHz: %.2f dB (1 kHz %.2f dB)", h, h1);
        p.peqHmCut = 0; p.peqHmBoost = 10;
        double bs = engDb(p, 0, 48000, 2250); p.peqHmQ = 1; double bb = engDb(p, 0, 48000, 2250);
        CHECK(bb > bs + 2, "larghezza dei medio-alti: un'ottava sotto %.2f dB (stretta) contro %.2f dB (larga)", bs, bb);
    }
    // 3. Stereo / Dual mono
    {
        AudioBuffer m = music(48000, 2);
        auto run = [](const Params& p, const std::vector<float>& L, const std::vector<float>& R, std::vector<double>& oL, std::vector<double>& oR) {
            PassiveEq e;
            e.prepare(48000);
            e.update(p);
            e.reset();
            oL.resize(L.size());
            oR.resize(L.size());
            for (size_t i = 0; i < L.size(); ++i) {
                double l = L[i], r = R[i];
                e.process(l, r);
                oL[i] = l;
                oR[i] = r;
            }
        };
        Params p = randomPeq(0, 0);
        std::vector<double> sL, sR, dL, dR;
        run(p, m.l, m.l, sL, sR);
        bool same = true;
        for (size_t i = 0; i < sL.size(); ++i) same = same && sL[i] == sR[i];
        CHECK(same, "Stereo con l = r: l e r non sono identici");
        Params q = p; q.peqMode = 1; q.peqRLink = 1;
        run(q, m.l, m.r, dL, dR);
        run(p, m.l, m.r, sL, sR);
        same = true;
        for (size_t i = 0; i < sL.size(); ++i) same = same && sL[i] == dL[i] && sR[i] == dR[i];
        CHECK(same, "Dual mono collegato diverso dallo Stereo");
        // Dual mono staccato: ogni canale ha la sua curva, misurata
        q.peqRLink = 0;
        std::vector<double> mL, mR;
        measure(q, 48000, fr, mL, mR);
        double eL = 0, eR = 0, diff = 0;
        for (size_t i = 0; i < fr.size(); ++i) {
            eL = std::max(eL, std::fabs(mL[i] - engDb(q, 0, 48000, fr[i])));
            eR = std::max(eR, std::fabs(mR[i] - engDb(q, 1, 48000, fr[i])));
            diff = std::max(diff, std::fabs(mL[i] - mR[i]));
        }
        Params onlyR = q; onlyR.peqMode = 0;  // il sinistro del dual mono e' il canale stereo con i parametri L
        double eS = 0;
        for (size_t i = 0; i < fr.size(); ++i) eS = std::max(eS, std::fabs(mL[i] - engDb(onlyR, 0, 48000, fr[i])));
        CHECK(eL < 0.01 && eR < 0.01 && eS < 0.01 && diff > 1, "Dual mono: L %.4f dB, R %.4f dB dalle curve; L = stereo L %.4f dB; L-R fino a %.1f dB", eL, eR, eS, diff);
        // il destro con i parametri peqR* uguali a quelli L da' esattamente il sinistro (stesso ingresso)
        Params mir = randomPeq(1, 0);
        const char* pairs[][2] = {{"peqLfFreq", "peqRLfFreq"}, {"peqLfBoost", "peqRLfBoost"}, {"peqLcFreq", "peqRLcFreq"}, {"peqLcCut", "peqRLcCut"},
            {"peqLmFreq", "peqRLmFreq"}, {"peqLmBoost", "peqRLmBoost"}, {"peqLmCut", "peqRLmCut"}, {"peqLmQ", "peqRLmQ"}, {"peqMcFreq", "peqRMcFreq"},
            {"peqMcCut", "peqRMcCut"}, {"peqMbFreq", "peqRMbFreq"}, {"peqMbBoost", "peqRMbBoost"}, {"peqHmFreq", "peqRHmFreq"}, {"peqHmBoost", "peqRHmBoost"},
            {"peqHmCut", "peqRHmCut"}, {"peqHmQ", "peqRHmQ"}, {"peqHbFreq", "peqRHbFreq"}, {"peqHbBoost", "peqRHbBoost"}, {"peqHbQ", "peqRHbQ"},
            {"peqHcFreq", "peqRHcFreq"}, {"peqHcCut", "peqRHcCut"}, {"peqOut", "peqROut"}};
        for (auto& pr : pairs) mir.*(findParam(pr[1])->field) = mir.*(findParam(pr[0])->field);
        run(mir, m.l, m.l, dL, dR);
        same = true;
        for (size_t i = 0; i < dL.size(); ++i) same = same && dL[i] == dR[i];
        CHECK(same, "Dual mono con R = L: uscite diverse");
        // ritorno allo Stereo durante la riproduzione: dopo la corsa l = r di nuovo esatto
        {
            PassiveEq e;
            e.prepare(48000);
            e.update(q);
            e.reset();
            size_t bad = 0, half = m.frames() / 2;
            for (size_t i = 0; i < m.frames(); ++i) {
                if (i == 4800) { Params s = q; s.peqMode = 0; e.update(s); }
                double l = m.l[i], r = m.l[i];
                e.process(l, r);
                if (i > half && l != r) ++bad;
            }
            CHECK(bad == 0, "da Dual mono a Stereo: %zu campioni con l != r dopo 1 s", bad);
        }
    }
    // 4. manopole senza scalini: +10 dB di colpo sui medio-bassi a 1 kHz; la corsa dura qualche ms e finisce sul valore esatto
    {
        const double fs = 48000;
        AudioBuffer s = sine(fs, 1.5, 1000, -20);
        Params a; a.peqOn = 1; a.peqLmFreq = 1000;
        Params b = a; b.peqLmBoost = 10;
        PassiveEq e, ref;
        e.prepare(fs); e.update(a); e.reset();
        ref.prepare(fs); ref.update(b); ref.reset();
        std::vector<double> y(s.frames()), yr(s.frames());
        for (size_t i = 0; i < s.frames(); ++i) {
            if (i == size_t(fs / 2)) e.update(b);
            double l = s.l[i], r = l, l2 = l, r2 = l;
            e.process(l, r);
            ref.process(l2, r2);
            y[i] = l;
            yr[i] = l2;
        }
        // livello per millisecondo (48 campioni = 48 periodi... un periodo a 1 kHz): salto massimo tra due ms consecutivi
        double maxStep = 0, prev = 0;
        for (size_t i = size_t(fs / 2) - 480; i + 48 < size_t(fs / 2) + 4800; i += 48) {
            double acc = 0;
            for (size_t j = i; j < i + 48; ++j) acc += y[j] * y[j];
            double db = 10 * std::log10(acc / 48 + 1e-30);
            if (i > size_t(fs / 2) - 480) maxStep = std::max(maxStep, std::fabs(db - prev));
            prev = db;
        }
        double tail = 0;
        for (size_t i = size_t(fs); i < s.frames(); ++i) tail = std::max(tail, std::fabs(y[i] - yr[i]));
        std::complex<double> h1 = e.response(1000), h2 = ref.response(1000);
        std::printf("  corsa delle manopole: +10 dB di colpo -> salto massimo %.2f dB per ms; dopo 0,5 s scarto %.1e dal valore fisso\n", maxStep, tail);
        CHECK(maxStep < 3.0, "cambio di guadagno a scalino: %.2f dB in 1 ms", maxStep);
        CHECK(tail < 1e-7 && h1 == h2, "dopo la corsa il filtro non e' quello del valore impostato (scarto %.1e)", tail);
    }
    if (verbose) std::printf("  (curve di riferimento in build/peq-curve-ref.json)\n");
}

// ---------- 1.6: de-esser v3 ----------
// voce sintetica: impulsi glottali con tre formanti, sillabe da 0,3 s; dopo ogni quarta sillaba una "s" (rumore 4-10,5 kHz,
// salita 15 ms), dura (+8,5 dB) ogni terza "s". Mask: 1 = "s" normale, 2 = "s" dura. Beat facoltativo: hi-hat chiusi
// ogni 1/8 a 140 bpm (rumore sopra 7 kHz, L e R indipendenti) e aria costante sopra 12 kHz.
static AudioBuffer sibVoice(double fs, double seconds, bool beat, std::vector<char>& mask, AudioBuffer* beatOnly = nullptr) {
    AudioBuffer b;
    b.sampleRate = fs;
    size_t n = size_t(fs * seconds);
    b.l.assign(n, 0); b.r.assign(n, 0);
    mask.assign(n, 0);
    if (beatOnly) { *beatOnly = b; }
    Biquad f1, f2, f3, sH, sL, sP, hH, hH2, aH;
    f1.setBandpass(fs, 700, 4); f2.setBandpass(fs, 1200, 5); f3.setBandpass(fs, 2600, 6);
    sH.setHighpass(fs, 4000, 0.7); sL.setLowpass(fs, 10500, 0.7); sP.setPeak(fs, 6500, 1.2, 6);
    hH.setHighpass(fs, 7000, 0.7); hH2.setHighpass(fs, 7000, 0.7); aH.setHighpass(fs, 12000, 0.7);
    double ph = 0;
    for (size_t i = 0; i < n; ++i) {
        double t = double(i) / fs, v = 0, s = 0;
        if (t >= 1) {
            double ts = std::fmod(t - 1, 0.3);
            int syl = int((t - 1) / 0.3);
            ph += (130 + 25 * std::sin(0.7 * t)) / fs;
            double pulse = 0;
            if (ph >= 1) { ph -= 1; pulse = 4; }
            double env = ts < 0.22 ? std::sin(kPi * ts / 0.22) : 0, src = pulse + 0.02 * white();
            v = env * (f1.process(src) + 0.6 * f2.process(src) + 0.25 * f3.process(src)) * 0.5;
            double nz = sP.process(sL.process(sH.process(white())));
            if (syl % 4 == 3) {
                int k = syl / 4;
                double d = 0.08 + 0.04 * (k % 4), u = ts - 0.2, a = 0;
                if (u >= 0 && u < d) a = std::min(1.0, u / 0.015) * std::min(1.0, (d - u) / 0.02);
                bool hard = k % 3 == 2;
                s = a * (hard ? 0.16 : 0.06) * nz;
                if (a > 0.5) mask[i] = hard ? 2 : 1;
            }
        }
        double bl = 0, br = 0;
        if (beat) {
            double tb = std::fmod(t, 60.0 / 140 / 2), hat = std::exp(-tb / 0.03) * 0.12, air = 0.004 * aH.process(white());
            bl = hat * hH.process(white()) + air;
            br = hat * 0.8 * hH2.process(white()) + air;
            if (beatOnly) { beatOnly->l[i] = float(bl); beatOnly->r[i] = float(br); }
        }
        b.l[i] = float(v + s + bl);
        b.r[i] = float(v + s + br);
    }
    return b;
}

static void testDeessV3() {
    std::printf("1.6: de-esser v3\n");
    const double fs = 48000;
    Params off; off.eqOn = off.compOn = off.widthOn = off.msOn = off.limiterOn = 0; off.bassMono = 0;
    Params p3 = off; p3.deessOn = 1; p3.deessAlgo = 1;
    // energia in una banda (Mid, 2° ordine per lato) sui campioni scelti
    auto bandE = [fs](const AudioBuffer& b, double lo, double hi, const std::function<bool(size_t)>& use) {
        Biquad h1, h2, l1, l2;
        h1.setHighpass(fs, lo, M_SQRT1_2); h2.copyCoefs(h1); l1.setLowpass(fs, hi, M_SQRT1_2); l2.copyCoefs(l1);
        double e = 0;
        for (size_t i = 0; i < b.frames(); ++i) {
            double y = l2.process(l1.process(h2.process(h1.process(0.5 * (b.l[i] + b.r[i])))));
            if (use(i)) e += y * y;
        }
        return e;
    };
    auto db = [](double a, double b) { return 10 * std::log10((a + 1e-30) / (b + 1e-30)); };
    // 1. trasparenza: con riduzione zero l'uscita e' identica all'ingresso, campione per campione
    {
        DeEsser d;
        d.prepare(fs);
        Params q = p3; q.deessAmount = 0;
        d.update(q);
        std::vector<char> m;
        AudioBuffer in = sibVoice(fs, 4, true, m);
        double maxd = 0;
        for (size_t i = 0; i < in.frames(); ++i) {
            double l = in.l[i], r = in.r[i];
            d.process(l, r);
            maxd = std::max(maxd, std::max(std::fabs(l - in.l[i]), std::fabs(r - in.r[i])));
        }
        CHECK(maxd == 0, "v3 senza riduzione: uscita identica all'ingresso (scarto %.3g)", maxd);
    }
    // 2. latenza della catena invariata con v2, v3, acceso o spento
    {
        Chain c; c.prepare(fs);
        Params q = off; c.setParams(q); int l0 = c.latency();
        q.deessOn = 1; q.deessAlgo = 0; c.setParams(q); int l2 = c.latency();
        q.deessAlgo = 1; c.setParams(q); int l3 = c.latency();
        CHECK(l0 == l2 && l2 == l3, "latenza: spento %d, v2 %d, v3 %d (deve restare uguale)", l0, l2, l3);
    }
    // 3. tono acuto costante (7 kHz) e hi-hat/aria del beat da soli: niente riduzione
    {
        AudioBuffer t = sine(fs, 5, 7000, -12);
        AudioBuffer o = render(t, p3);
        double g = db(bandE(o, 4500, 11000, [](size_t i) { return i > 48000 * 2; }), bandE(t, 4500, 11000, [](size_t i) { return i > 48000 * 2; }));
        CHECK(std::fabs(g) < 0.1, "v3: tono costante a 7 kHz %.2f dB (deve restare invariato)", g);
        std::vector<char> m;
        AudioBuffer beat;
        sibVoice(fs, 6, true, m, &beat);
        for (size_t i = 0; i < beat.frames(); ++i) {  // pad nei medi: il rivelatore lavora davvero
            float pad = float(0.03 * (std::sin(2 * kPi * 440 * double(i) / fs) + std::sin(2 * kPi * 1320 * double(i) / fs)));
            beat.l[i] += pad; beat.r[i] += pad;
        }
        beat.r = beat.l;  // caso peggiore: hi-hat al centro come la voce
        AudioBuffer ob = render(beat, p3);
        double gb = db(bandE(ob, 5000, 16000, [](size_t) { return true; }), bandE(beat, 5000, 16000, [](size_t) { return true; }));
        CHECK(std::fabs(gb) < 0.3, "v3: hi-hat, aria e pad senza voce %.2f dB (entro 0,3 dB)", gb);
    }
    // 4. voce con "s" e beat: le "s" dure ridotte di piu' delle normali, acuti fuori dalle "s" e parti sonore intatti
    {
        std::vector<char> m;
        AudioBuffer in = sibVoice(fs, 16, true, m);
        Chain c; c.setMonitorSolo(false); c.prepare(fs); c.setParams(p3);
        const size_t lat = size_t(c.latency()), n = in.frames();
        AudioBuffer o; o.sampleRate = fs; o.l.assign(n, 0); o.r.assign(n, 0);
        std::vector<double> curve;
        std::vector<float> bl(16), br(16);
        for (size_t pos = 0; pos < n + lat; pos += 16) {
            for (size_t i = 0; i < 16; ++i) { size_t k = pos + i; bl[i] = k < n ? in.l[k] : 0.0f; br[i] = k < n ? in.r[k] : 0.0f; }
            c.process(bl.data(), br.data(), 16);
            curve.push_back(c.meters().deessDb);
            for (size_t i = 0; i < 16; ++i) { size_t k = pos + i; if (k >= lat && k - lat < n) { o.l[k - lat] = bl[i]; o.r[k - lat] = br[i]; } }
        }
        std::vector<char> nearS(n, 0);
        for (size_t i = 0; i < n; ++i) if (m[i]) for (size_t k = i > 4800 ? i - 4800 : 0; k < std::min(n, i + 4800); k += 480) nearS[k / 480 * 480] = 1;
        auto isNear = [&](size_t i) { return nearS[i / 480 * 480] != 0; };
        double hard = db(bandE(o, 4500, 11000, [&](size_t i) { return m[i] == 2; }), bandE(in, 4500, 11000, [&](size_t i) { return m[i] == 2; }));
        double soft = db(bandE(o, 4500, 11000, [&](size_t i) { return m[i] == 1; }), bandE(in, 4500, 11000, [&](size_t i) { return m[i] == 1; }));
        double hf = db(bandE(o, 5000, 16000, [&](size_t i) { return !isNear(i); }), bandE(in, 5000, 16000, [&](size_t i) { return !isNear(i); }));
        double vo = db(bandE(o, 200, 3000, [&](size_t i) { return !isNear(i); }), bandE(in, 200, 3000, [&](size_t i) { return !isNear(i); }));
        CHECK(hard < -1.5 && hard > -6.5, "v3: \"s\" dure ridotte di %.2f dB (tra 1,5 e 6,5)", hard);
        CHECK(soft > hard + 1.0 && soft < 0.05, "v3: \"s\" normali %.2f dB, meno delle dure (%.2f dB): profondita' proporzionale", soft, hard);
        CHECK(std::fabs(hf) < 0.3, "v3: acuti lontano dalle \"s\" (hi-hat, aria) %.2f dB (entro 0,3)", hf);
        CHECK(std::fabs(vo) < 0.05, "v3: parti sonore %.3f dB (invariate)", vo);
        // curva del guadagno senza scalini: al massimo 1 dB/ms, e nessun salto in un blocco da 16 campioni oltre 0,4 dB
        double mxs = 0;
        for (size_t k = 1; k < curve.size(); ++k) mxs = std::max(mxs, std::fabs(curve[k] - curve[k - 1]));
        CHECK(mxs / (16000.0 / fs) < 1.0, "v3: velocita' massima della riduzione %.3f dB/ms (< 1)", mxs / (16000.0 / fs));
        double mx = *std::max_element(curve.begin(), curve.end());
        CHECK(mx > 1 && mx <= 6.0 + 1e-9, "v3: riduzione massima %.2f dB (deessRange 6)", mx);
    }
    // 5. voce sola (deessMode 1) e ascolto: l'esportazione ignora l'ascolto, misure attive
    {
        std::vector<char> m;
        AudioBuffer in = sibVoice(fs, 8, false, m);
        Params q = p3; q.deessMode = 1;
        AudioBuffer o = render(in, q);
        double hard = db(bandE(o, 4500, 11000, [&](size_t i) { return m[i] == 2; }), bandE(in, 4500, 11000, [&](size_t i) { return m[i] == 2; }));
        CHECK(hard < -1.0, "v3 voce sola: \"s\" dure ridotte di %.2f dB", hard);
        Params ql = q; ql.deessListen = 2;
        AudioBuffer ol = render(in, ql);
        double dd = 0; for (size_t i = 0; i < o.frames(); ++i) dd = std::max(dd, double(std::fabs(o.l[i] - ol.l[i])));
        CHECK(dd == 0, "v3: l'esportazione ignora l'ascolto (%.2g)", dd);
        bool fin = true; for (size_t i = 0; i < o.frames(); ++i) fin = fin && std::isfinite(o.l[i]) && std::isfinite(o.r[i]);
        CHECK(fin, "v3: uscita finita");
        // valori estremi e frequenze di campionamento diverse: niente NaN
        for (double f2 : {22050.0, 44100.0, 96000.0}) {
            Params e = p3; e.deessBandLo = 8000; e.deessBandHi = 16000; e.deessFreq = 12000; e.deessRange = 12; e.deessAmount = 100;
            e.deessSens = 100; e.deessVoiced = 6; e.deessSmooth = 0;
            AudioBuffer x = music(f2, 2);
            AudioBuffer y = render(x, e);
            bool ok = true; for (size_t i = 0; i < y.frames(); ++i) ok = ok && std::isfinite(y.l[i]) && std::isfinite(y.r[i]);
            CHECK(ok, "v3 a %.0f Hz con valori estremi: uscita finita", f2);
        }
    }
    // 6. v2 con deessAlgo = 0 resta diversa dalla v3 (la scelta dell'algoritmo conta) e passare da una all'altra non da' NaN
    {
        std::vector<char> m;
        AudioBuffer in = sibVoice(fs, 4, true, m);
        Params q2 = p3; q2.deessAlgo = 0;
        AudioBuffer a = render(in, q2), b = render(in, p3);
        double dd = 0; for (size_t i = 0; i < a.frames(); ++i) dd = std::max(dd, double(std::fabs(a.l[i] - b.l[i])));
        CHECK(dd > 1e-4, "deessAlgo 0 e 1 danno lo stesso audio (%.2g)", dd);
        Chain c; c.prepare(fs); c.setParams(p3);
        std::vector<float> l(in.l), r(in.r);
        c.process(l.data(), r.data(), 48000);
        c.setParams(q2);
        c.process(l.data() + 48000, r.data() + 48000, 48000);
        c.setParams(p3);
        c.process(l.data() + 96000, r.data() + 96000, int(l.size()) - 96000);
        bool ok = true; for (size_t i = 0; i < l.size(); ++i) ok = ok && std::isfinite(l[i]) && std::isfinite(r[i]);
        CHECK(ok, "cambio v3 -> v2 -> v3 mentre suona: uscita finita");
    }
    // 7. assistente: rap con "s" dure (senza voce isolata) -> de-esser v3 acceso, parametri finiti
    {
        std::vector<char> m;
        AudioBuffer in = sibVoice(fs, 20, true, m);
        AutoOptions o; o.optimize = false; o.style = Style::Rap;
        AutoResult r = autoMaster(in, o);
        bool fin = true;
        size_t n = 0;
        const ParamInfo* t = paramTable(n);
        for (size_t i = 0; i < n; ++i) fin = fin && std::isfinite(r.params.*(t[i].field));
        CHECK(fin && std::isfinite(r.after.integrated), "assistente con le sibilanti: parametri e loudness finiti");
        if (r.params.deessOn >= 0.5)
            CHECK(std::lround(r.params.deessAlgo) == 1, "assistente: il de-esser acceso e' la v3 (deessAlgo %g)", r.params.deessAlgo);
        std::string notes;
        for (auto& s : r.notes) notes += s + "\n";
        CHECK(r.params.deessOn < 0.5 || notes.find("De-esser v3") != std::string::npos, "assistente: nota del de-esser mancante");
    }
}

// 1.6: sezione d'ingresso da console (InputStage). Esegui da sola con: ./build/engine_test input
// Con PRECISION_VERBOSE=1 stampa anche le misure (THD, armoniche, risposta, aliasing, ritardo) usate nella documentazione.
static double toneAmp(const std::vector<double>& x, double f, double fs) {  // ampiezza di una componente (finestra Blackman-Harris)
    const size_t n = x.size();
    double re = 0, im = 0, ws = 0;
    for (size_t i = 0; i < n; ++i) {
        const double t = 2 * kPi * double(i) / double(n - 1);
        const double w = 0.35875 - 0.48829 * std::cos(t) + 0.14128 * std::cos(2 * t) - 0.01168 * std::cos(3 * t);
        ws += w;
        re += w * x[i] * std::cos(2 * kPi * f * double(i) / fs);
        im += w * x[i] * std::sin(2 * kPi * f * double(i) / fs);
    }
    return 2 * std::sqrt(re * re + im * im) / ws;
}
static std::vector<double> inputRun(const Params& p, double f, double db, double fs = 48000, double seconds = 0.5) {
    InputStage st;
    st.prepare(fs);
    st.update(p);
    const size_t skip = size_t(fs * 0.2), n = size_t(fs * seconds);
    std::vector<double> out;
    out.reserve(n);
    const double a = dbToLin(db);
    for (size_t i = 0; i < skip + n; ++i) {
        double l = a * std::sin(2 * kPi * f * double(i) / fs), r = l;
        st.process(l, r);
        if (i >= skip) out.push_back(l);
    }
    return out;
}
// residuo dopo l'annullamento di un seno puro alla frequenza f: un click (salto) ne fa un picco
static double clickResidual(const std::vector<double>& y, size_t from, size_t to, double f, double fs) {
    const double c = 2 * std::cos(2 * kPi * f / fs);
    double m = 0;
    for (size_t i = std::max<size_t>(from, 2); i < to && i < y.size(); ++i) m = std::max(m, std::fabs(y[i] - c * y[i - 1] + y[i - 2]));
    return m;
}

static void testInputStage() {
    std::printf("1.6: sezione d'ingresso (InputStage)\n");
    const double fs = 48000;
    const bool verbose = std::getenv("PRECISION_VERBOSE") != nullptr;
    // parametri: in coda alla tabella, neutri al default
    {
        size_t n = 0;
        const ParamInfo* t = paramTable(n);
        const char* ids[] = {"inModel", "inDrive", "inPhaseL", "inPhaseR", "inHpf", "inHpfSlope", "inLpf", "inMix"};
        for (const char* id : ids) {
            const ParamInfo* pi = findParam(id);
            CHECK(pi && pi >= t + 174, "%s esiste ed e' in coda alla tabella", id);
            if (pi) CHECK(missingParamValue(*pi, 1) == pi->def, "%s: nessun valore legacy (default neutro)", id);
        }
        CHECK(std::string(t[173].id) == "colorMs", "gli id 1.5 non si spostano");
        CHECK(InputStage::latency() == 0, "latenza dichiarata 0");
    }
    // 1. default: bit per bit uguale al vecchio "x * dbToLin(inputGain)", anche dopo un giro nel percorso completo
    {
        InputStage st;
        st.prepare(fs);
        Params p;
        p.inputGain = 3.7;
        st.update(p);
        const double g = dbToLin(p.inputGain);
        bool same = true;
        for (int i = 0; i < 48000; ++i) {
            const float x = float(0.5 * white()), y = float(0.5 * white());
            double l = x, r = y;
            st.process(l, r);
            same = same && l == x * g && r == y * g;
        }
        CHECK(same && !st.active(), "default: uscita identica a x * dbToLin(inputGain) (percorso neutro)");
        // polarita' accesa e poi spenta: dopo la rampa si torna esattamente al percorso neutro
        p.inPhaseL = 1;
        st.update(p);
        CHECK(st.active(), "con la polarita' invertita il percorso completo e' attivo");
        for (int i = 0; i < 4800; ++i) { double l = 0.3, r = 0.3; st.process(l, r); }
        double l = 0.25, r = 0.25;
        st.process(l, r);
        CHECK(l == -0.25 * g && r == 0.25 * g, "polarita' L: L invertito esattamente (%g), R intatto (%g)", l, r);
        p.inPhaseL = 0;
        p.inPhaseR = 1;
        st.update(p);
        for (int i = 0; i < 4800; ++i) { double a = 0.3, b = 0.3; st.process(a, b); }
        l = r = 0.25;
        st.process(l, r);
        CHECK(l == 0.25 * g && r == -0.25 * g, "polarita' R: R invertito esattamente (%g), L intatto (%g)", r, l);
        p.inPhaseR = 0;
        st.update(p);
        for (int i = 0; i < 4800; ++i) { double a = 0.3, b = 0.3; st.process(a, b); }
        same = true;
        for (int i = 0; i < 4800; ++i) {
            const float x = float(0.5 * white());
            double a = x, b = x;
            st.process(a, b);
            same = same && a == x * g && b == x * g;
        }
        CHECK(same && !st.active(), "di nuovo neutro: uscita identica e percorso neutro");
        // Chain con tutti i default: l'ingresso non cambia nulla (stesso risultato di prima, latenza invariata)
        Chain c1, c2;
        c1.prepare(fs);
        c2.prepare(fs);
        Params q;
        q.inModel = 4;
        c1.setParams(Params());
        c2.setParams(q);
        CHECK(c1.latency() == c2.latency(), "latenza della catena invariata anche con un carattere colorato");
    }
    // 2. caratteri: livello compensato a -18 dBFS, armoniche, THD che cresce con il drive, risposta a basso livello
    double thdAt[InputStage::ModelCount][5] = {};
    for (int m = 0; m < InputStage::ModelCount; ++m) {
        const double drives[5] = {0, 6, 12, 18, 24};
        for (int k = 0; k < 5; ++k) {
            Params p;
            p.inModel = m;
            p.inDrive = drives[k];
            const auto y = inputRun(p, 1000, -18, fs);
            const double f1 = toneAmp(y, 1000, fs), lvl = linToDb(f1 / dbToLin(-18));
            double thd = 0;
            for (int h = 2; h <= 15; ++h) { const double a = toneAmp(y, 1000.0 * h, fs) / f1; thd += a * a; }
            thd = std::sqrt(thd);
            thdAt[m][k] = thd;
            CHECK(std::fabs(lvl) <= 0.5, "%s drive %g: livello a -18 dBFS %+.3f dB (compensato entro 0,5 dB)", InputStage::modelName(m), drives[k], lvl);
            const double h2 = linToDb(toneAmp(y, 2000, fs) / f1), h3 = linToDb(toneAmp(y, 3000, fs) / f1), h5 = linToDb(toneAmp(y, 5000, fs) / f1);
            if (verbose && (k == 0 || k == 3 || k == 4))
                std::printf("    %-18s drive %2.0f dB: THD %.4f %%  2a %.1f  3a %.1f  5a %.1f dBc\n", InputStage::modelName(m), drives[k], thd * 100, h2, h3, h5);
            if (m == InputStage::Clean) CHECK(thd < 1e-6, "Clean: nessuna armonica (THD %.2e)", thd);
            if (m == InputStage::ClassA && k == 0) CHECK(h2 > h3, "Class A a drive 0: 2a (%.1f) sopra la 3a (%.1f)", h2, h3);
            if (m == InputStage::Tube && k == 0) CHECK(h2 > h3 + 6, "Tube: 2a armonica dominante (%.1f contro %.1f dBc)", h2, h3);
            if (m == InputStage::Vca) CHECK(h2 < -150 && h3 > h5, "VCA: solo dispari (2a %.1f dBc), 3a sopra la 5a", h2);
            if (m == InputStage::OpAmp) CHECK(h2 < -150 && h3 > h2, "Discrete op-amp: dispari (2a %.1f, 3a %.1f dBc)", h2, h3);
        }
        if (m != InputStage::Clean) {
            for (int k = 1; k < 5; ++k) CHECK(thdAt[m][k] > thdAt[m][k - 1], "%s: piu' drive = piu' armoniche (%g -> %g)", InputStage::modelName(m), thdAt[m][k - 1], thdAt[m][k]);
            CHECK(thdAt[m][4] > 0.01 && thdAt[m][0] < 0.006, "%s: THD %.3f %% a drive 0, %.2f %% a drive 24", InputStage::modelName(m), thdAt[m][0] * 100, thdAt[m][4] * 100);
        }
    }
    CHECK(thdAt[InputStage::Vca][0] < thdAt[InputStage::ClassA][0] && thdAt[InputStage::Vca][0] < thdAt[InputStage::Tube][0], "il VCA e' il piu' pulito a drive 0");
    CHECK(thdAt[InputStage::OpAmp][4] / thdAt[InputStage::OpAmp][2] > thdAt[InputStage::Vca][4] / thdAt[InputStage::Vca][2],
          "Discrete op-amp: clip piu' rapido del VCA quando lo si spinge");
    {   // risposta in frequenza a -40 dBFS
        const double fr[] = {20, 40, 100, 1000, 5000, 10000, 15000, 20000};
        for (int m = 1; m < InputStage::ModelCount; ++m) {
            double r[8];
            Params p;
            p.inModel = m;
            for (int i = 0; i < 8; ++i) r[i] = linToDb(toneAmp(inputRun(p, fr[i], -40, fs, 0.5), fr[i], fs) / dbToLin(-40));
            if (verbose) {
                std::printf("    %-18s -40 dBFS:", InputStage::modelName(m));
                for (int i = 0; i < 8; ++i) std::printf(" %g Hz %+.2f", fr[i], r[i]);
                std::printf("\n");
            }
            CHECK(std::fabs(r[3]) < 0.5, "%s: 1 kHz a basso livello %+.2f dB", InputStage::modelName(m), r[3]);
            if (m != InputStage::Broadcast) for (int i = 0; i < 8; ++i) CHECK(std::fabs(r[i]) < 1.0, "%s: %g Hz %+.2f dB (colore leggero)", InputStage::modelName(m), fr[i], r[i]);
            else CHECK(r[0] < -3 && r[6] < -2 && r[7] < -6, "Vintage broadcast: banda chiusa (20 Hz %+.1f, 15 kHz %+.1f, 20 kHz %+.1f dB)", r[0], r[6], r[7]);
            if (m == InputStage::ClassA) CHECK(r[0] > 0.2 && r[7] < -0.2, "Class A: spinta sui bassi (%+.2f) e calo sopra i 20 kHz (%+.2f)", r[0], r[7]);
        }
    }
    // 3. aliasing: seno a 10 kHz spinto, nessuna componente non armonica sopra -90 dBc tra 20 Hz e 19,5 kHz
    for (double rate : {48000.0, 44100.0}) {
        for (int m = 1; m < InputStage::ModelCount; ++m) {
            Params p;
            p.inModel = m;
            p.inDrive = 24;
            const int N = 1 << 16;
            InputStage st;
            st.prepare(rate);
            st.update(p);
            std::vector<std::complex<double>> buf(N);
            const double a = dbToLin(-12);
            for (int i = 0; i < N + 9600; ++i) {
                double l = a * std::sin(2 * kPi * 10000 * i / rate), r = l;
                st.process(l, r);
                if (i >= 9600) {
                    const int j = i - 9600;
                    const double t = 2 * kPi * j / (N - 1);  // Blackman-Harris a 7 termini: lobi laterali sotto -180 dB
                    const double w = 0.27105140069342 - 0.43329793923448 * std::cos(t) + 0.21812299954311 * std::cos(2 * t) -
                                     0.06592544638803 * std::cos(3 * t) + 0.01081174209837 * std::cos(4 * t) -
                                     0.00077658482522 * std::cos(5 * t) + 0.00001388721735 * std::cos(6 * t);
                    buf[size_t(j)] = l * w;
                }
            }
            Fft fft(N);
            fft.transform(buf.data());
            const double bin = rate / N;
            double fund = 0;
            for (int k = int(9900 / bin); k < int(10100 / bin); ++k) fund = std::max(fund, std::abs(buf[size_t(k)]));
            double worst = 0, wf = 0;
            for (int k = int(20 / bin); k < int(19500 / bin); ++k) {
                const double f = k * bin;
                if (std::fabs(f - 10000) < 150) continue;
                const double v = std::abs(buf[size_t(k)]);
                if (v > worst) { worst = v; wf = f; }
            }
            const double dbc = linToDb(worst / fund);
            if (verbose) std::printf("    aliasing %-18s %.1f kHz, 10 kHz a -12 dBFS, drive 24: peggiore %.1f dBc a %.0f Hz (%dx)\n",
                                     InputStage::modelName(m), rate / 1000, dbc, wf, st.oversampling());
            CHECK(dbc < -90, "%s a %.1f kHz: aliasing %.1f dBc a %.0f Hz (sotto -90)", InputStage::modelName(m), rate / 1000, dbc, wf);
        }
    }
    // 4. ritardo di gruppo dei caratteri colorati (nessuna latenza dichiarata: solo sfasamento, pochi campioni)
    for (int m = 1; m < InputStage::ModelCount; ++m) {
        Params p;
        p.inModel = m;
        const auto y = inputRun(p, 1000, -40, fs, 0.5);
        std::complex<double> s = 0, s0 = 0;
        const size_t skip = size_t(fs * 0.2);
        for (size_t i = 0; i < y.size(); ++i) {
            const std::complex<double> e = std::polar(1.0, -2 * kPi * 1000.0 * double(i + skip) / fs);
            s += y[i] * e;
            s0 += dbToLin(-40) * std::sin(2 * kPi * 1000.0 * double(i + skip) / fs) * e;
        }
        const double d = -std::arg(s / s0) / (2 * kPi * 1000) * fs;
        if (verbose) std::printf("    ritardo di gruppo %-18s a 1 kHz: %.2f campioni a 48 kHz\n", InputStage::modelName(m), d);
        CHECK(d >= 0 && d < 8, "%s: ritardo a 1 kHz %.2f campioni (sfasamento, non latenza)", InputStage::modelName(m), d);
    }
    // 5. HPF: -3 dB alla frequenza, pendenza 12 o 18 dB/ott; LPF: -3 dB alla frequenza
    for (int slope = 0; slope < 2; ++slope) {
        Params p;
        p.inHpf = 200;
        p.inHpfSlope = slope;
        const double at = linToDb(toneAmp(inputRun(p, 200, -20, fs, 1.0), 200, fs) / dbToLin(-20));
        const double a25 = linToDb(toneAmp(inputRun(p, 25, -20, fs, 2.0), 25, fs) / dbToLin(-20));
        const double a50 = linToDb(toneAmp(inputRun(p, 50, -20, fs, 2.0), 50, fs) / dbToLin(-20));
        const double want = slope ? 18 : 12;
        if (verbose) std::printf("    HPF 200 Hz %g dB/ott: %+.2f dB a 200 Hz, %+.1f a 50 Hz, %+.1f a 25 Hz\n", want, at, a50, a25);
        CHECK(std::fabs(at + 3.01) < 0.3, "HPF %g dB/ott: %.2f dB alla frequenza (-3)", want, at);
        CHECK(std::fabs((a50 - a25) - want) < 1.0, "HPF %g dB/ott: pendenza misurata %.1f dB/ott", want, a50 - a25);
    }
    {
        Params p;
        p.inLpf = 8000;
        const double at = linToDb(toneAmp(inputRun(p, 8000, -20, fs, 0.5), 8000, fs) / dbToLin(-20));
        const double lo = linToDb(toneAmp(inputRun(p, 1000, -20, fs, 0.5), 1000, fs) / dbToLin(-20));
        CHECK(std::fabs(at + 3.01) < 0.3 && std::fabs(lo) < 0.1, "LPF 8 kHz: %.2f dB alla frequenza, %.2f a 1 kHz", at, lo);
    }
    // 6. nessun click: cambi di carattere, drive, polarita', HPF e mix mentre suona un seno a 1 kHz
    {
        struct Ch { const char* what; void (*set)(Params&); };
        const Ch changes[] = {
            {"carattere Clean -> Tube", [](Params& p) { p.inModel = 4; }},
            {"carattere Class A -> Discrete op-amp", [](Params& p) { p.inModel = 3; }},
            {"drive 0 -> 24 dB", [](Params& p) { p.inDrive = 24; }},
            {"polarita' L e R", [](Params& p) { p.inPhaseL = 1; p.inPhaseR = 1; }},
            {"HPF acceso a 120 Hz", [](Params& p) { p.inHpf = 120; }},
            {"pendenza HPF 12 -> 18", [](Params& p) { p.inHpfSlope = 1; }},
            {"LPF acceso a 6 kHz", [](Params& p) { p.inLpf = 6000; }},
            {"mix 100 -> 0 %", [](Params& p) { p.inMix = 0; }},
        };
        int idx = 0;
        for (const Ch& c : changes) {
            Params p;
            if (idx == 1) p.inModel = 1;
            if (idx == 2 || idx == 7) p.inModel = 2;
            if (idx == 7) p.inDrive = 18;
            if (idx == 5) p.inHpf = 120;
            ++idx;
            InputStage st;
            st.prepare(fs);
            st.update(p);
            std::vector<double> y;
            const size_t n = size_t(fs * 0.6), at = size_t(fs * 0.3);
            const double a = dbToLin(-18);
            for (size_t i = 0; i < n; ++i) {
                if (i == at) { c.set(p); st.update(p); }
                double l = a * std::sin(2 * kPi * 1000 * double(i) / fs), r = l;
                st.process(l, r);
                y.push_back(l);
            }
            const double before = clickResidual(y, size_t(fs * 0.2), at, 1000, fs);
            const double after = clickResidual(y, at + size_t(fs * 0.1), n, 1000, fs);
            const double during = clickResidual(y, at, at + size_t(fs * 0.1), 1000, fs);
            const double limit = 2 * std::max(before, after) + 0.002 * a;
            if (verbose) std::printf("    %-36s residuo prima %.2e, durante %.2e, dopo %.2e\n", c.what, before, during, after);
            CHECK(during <= limit, "nessun click: %s (residuo %.2e, limite %.2e)", c.what, during, limit);
        }
        // controllo del metodo: un salto di polarita' immediato verrebbe visto
        std::vector<double> y;
        for (int i = 0; i < 4800; ++i) y.push_back((i < 2400 ? 1 : -1) * 0.125 * std::sin(2 * kPi * 1000 * (i + 0.3) / fs));
        CHECK(clickResidual(y, 2300, 2500, 1000, fs) > 10 * clickResidual(y, 100, 2300, 1000, fs) + 0.002 * 0.125, "il metodo vede un click vero");
    }
    // 7. mix parallelo senza filtro a pettine: mix 0 % = segnale pulito (solo i filtri di sovracampionamento)
    {
        Params p;
        p.inModel = InputStage::Tube;
        p.inDrive = 18;
        p.inMix = 0;
        double worst = 0;
        for (double f : {100.0, 1000.0, 5000.0, 10000.0, 18000.0}) {
            const auto y = inputRun(p, f, -18, fs, 0.5);
            worst = std::max(worst, std::fabs(linToDb(toneAmp(y, f, fs) / dbToLin(-18))));
            CHECK(toneAmp(y, 3 * f < 20000 ? 3 * f : 2 * f, fs) < 1e-6 * dbToLin(-18) || 3 * f >= 24000, "mix 0 %%: niente armoniche a %g Hz", f);
        }
        CHECK(worst < 0.01, "mix 0 %%: risposta piatta (scarto massimo %.4f dB)", worst);
        p.inMix = 50;
        const auto y = inputRun(p, 10000, -18, fs, 0.5);
        CHECK(std::fabs(linToDb(toneAmp(y, 10000, fs) / dbToLin(-18))) < 0.6, "mix 50 %% a 10 kHz: nessun pettine");
    }
    // 8. niente NaN ne' denormali: segnale forte, poi 20 s di silenzio
    {
        Params p;
        p.inModel = InputStage::ClassA;
        p.inDrive = 24;
        p.inHpf = 80;
        p.inLpf = 12000;
        p.inPhaseR = 1;
        p.inMix = 70;
        InputStage st;
        st.prepare(fs);
        st.update(p);
        bool finite = true, subnormal = false;
        for (int i = 0; i < int(fs * 21); ++i) {
            const double x = i < int(fs) ? 4.0 * white() : 0.0;  // +12 dBFS di rumore, poi silenzio
            double l = x, r = x;
            st.process(l, r);
            finite = finite && std::isfinite(l) && std::isfinite(r);
            const float fl = float(l), fr = float(r);
            subnormal = subnormal || std::fpclassify(fl) == FP_SUBNORMAL || std::fpclassify(fr) == FP_SUBNORMAL;
        }
        CHECK(finite, "nessun NaN/inf con +12 dBFS e drive 24");
        CHECK(!subnormal && st.stateClean(), "nessun denormale nelle uscite e negli stati dopo 20 s di silenzio");
        CHECK(st.clip() == 0, "il LED di clip si spegne dopo il silenzio");
    }
    // 9. meter: picco e VU di un seno a -18 dBFS, clip sopra 0 dBFS, spinta del preamp
    {
        Params p;
        p.inModel = InputStage::Tube;
        p.inDrive = 12;
        InputStage st;
        st.prepare(fs);
        st.update(p);
        for (int i = 0; i < int(fs); ++i) { double l = dbToLin(-18) * std::sin(2 * kPi * 1000 * i / fs), r = l; st.process(l, r); }
        CHECK(std::fabs(st.peakDb() + 18) < 0.3 && std::fabs(st.vuDb() + 18) < 0.3, "meter: picco %.2f, VU %.2f dBFS", st.peakDb(), st.vuDb());
        CHECK(st.drive() > 0.3 && st.clip() == 0, "meter: spinta del preamp %.2f, niente clip", st.drive());
        InputStage cl;  // clip: uscita della sezione sopra 0 dBFS (il preamp colorato comprime e non ci arriva)
        cl.prepare(fs);
        Params pc;
        pc.inputGain = 6;
        cl.update(pc);
        for (int i = 0; i < 100; ++i) { double l = 0.3, r = 0.3; cl.process(l, r); }
        CHECK(cl.clip() == 0, "meter: niente clip a -4,5 dBFS");
        for (int i = 0; i < 100; ++i) { double l = 0.6, r = 0.6; cl.process(l, r); }
        CHECK(cl.clip() == 1, "meter: clip sopra 0 dBFS (anche nel percorso neutro)");
        Chain ch;
        ch.prepare(fs);
        ch.setParams(Params());
        std::vector<float> L(4800), R(4800);
        for (int i = 0; i < 4800; ++i) L[size_t(i)] = R[size_t(i)] = float(0.5 * std::sin(2 * kPi * 440 * i / fs));
        ch.process(L.data(), R.data(), 4800);
        double d[kDynCount];
        metersToDyn(ch.meters(), d);
        CHECK(std::fabs(d[kDynInput] - linToDb(0.5)) < 0.5, "dyn: picco d'ingresso %.2f dBFS nel vettore dei meter", d[kDynInput]);
    }
}

// ---------- 1.6: istanze 2 e 3 dei moduli facoltativi (docs/beta/ISTANZE.md)
static Params instClean() {  // catena neutra: solo ritardi puri (moduli sovracampionati spenti, limiter spento)
    Params p;
    p.eqOn = p.msOn = p.compOn = p.widthOn = p.limiterOn = 0;
    p.deessOn = p.transOn = p.satOn = p.clipOn = p.glueOn = p.peqOn = p.colorOn = 0;
    return p;
}
static double maxDiff(const AudioBuffer& a, const AudioBuffer& b) {
    double d = a.frames() == b.frames() ? 0 : 1e9;
    for (size_t i = 0; i < std::min(a.frames(), b.frames()); ++i)
        d = std::max({d, std::fabs(double(a.l[i]) - b.l[i]), std::fabs(double(a.r[i]) - b.r[i])});
    return d;
}
// imposta i parametri dell'istanza n del modulo di tipo kind (prefisso + numero + resto) con valori di prova
static void instSet(Params& p, int kind, int n, const char* rest, double v) {
    const std::string pre = modulePrefix(kind), id = pre + (n == 1 ? std::string() : std::to_string(n)) + rest;
    CHECK(setParam(p, id, v), "istanze: parametro %s", id.c_str());
}

static void testInstances() {
    std::printf("1.6: istanze 2 e 3 dei moduli facoltativi\n");
    const double fs = 48000;
    size_t n = 0;
    const ParamInfo* t = paramTable(n);
    // tabella: solo in coda, istanze = copie dell'istanza 1 (stessi limiti, unita' e default)
    {
        CHECK(n == 472, "tabella: %zu parametri (232 + 14 posizioni + 2 x 113)", n);
        CHECK(std::string(t[231].id) == "inMix" && std::string(t[232].id) == "deess2Pos", "tabella: le istanze iniziano dopo inMix (id AU/VST3 vecchi fermi)");
        int perInst[2] = {0, 0}, bad = 0;
        for (size_t i = 232; i < n; ++i) {
            std::string id = t[i].id;
            int kind = -1, inst = 0;
            for (int k = 0; k < kDupModules; ++k) {
                std::string pre = modulePrefix(k);
                if (id.compare(0, pre.size(), pre) == 0 && id.size() > pre.size() && (id[pre.size()] == '2' || id[pre.size()] == '3')) { kind = k; inst = id[pre.size()] - '0'; }
            }
            if (kind < 0) { ++bad; std::printf("  parametro in coda non di un'istanza: %s\n", id.c_str()); continue; }
            std::string pre = modulePrefix(kind), rest = id.substr(pre.size() + 1);
            if (rest == "Pos") continue;
            ++perInst[inst - 2];
            const ParamInfo* one = findParam(pre + rest);
            if (!one || one >= t + 232 || one->min != t[i].min || one->max != t[i].max || one->def != t[i].def || std::string(one->unit) != t[i].unit) {
                ++bad; std::printf("  %s non corrisponde a %s\n", id.c_str(), (pre + rest).c_str());
            }
        }
        CHECK(bad == 0 && perInst[0] == 113 && perInst[1] == 113, "istanze: 113 + 113 parametri uguali all'istanza 1 (%d, %d, errori %d)", perInst[0], perInst[1], bad);
        Params d;
        bool off = true;
        for (int m = kBaseModCount; m < ModCount; ++m) off = off && instanceOnField(m) && d.*(instanceOnField(m)) == 0 && !moduleInChain(d, m);
        CHECK(off, "istanze: fuori dalla catena per default");
        CHECK(moduleKind(ModPeq3) == 5 && moduleInstance(ModPeq3) == 3 && extraModule(5, 3) == ModPeq3 && moduleKind(ModWidth) == -1 &&
              moduleKind(ModDeess2) == 0 && moduleInstance(ModClip) == 1, "istanze: numerazione dei moduli");
    }
    // ordine: default = 11 della 1.5 poi le istanze; andata e ritorno su permutazioni a caso; stati vecchi identici
    {
        Params d; int o[ModCount], back[ModCount];
        decodeChain(d, o);
        bool ok = true;
        for (int i = kBaseModCount; i < ModCount; ++i) ok = ok && o[i] == i;
        CHECK(ok, "ordine 1.6 di default: le istanze in fondo, nell'ordine di inserimento");
        uint64_t s = 0x2545F4914F6CDD1Dull;
        auto rnd = [&](int k) { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return int(s % uint64_t(k)); };
        int fails = 0;
        for (int it = 0; it < 5000; ++it) {
            for (int i = 0; i < ModCount; ++i) o[i] = i;
            for (int i = ModCount - 1; i > 0; --i) std::swap(o[i], o[rnd(i + 1)]);
            Params p;
            if (!encodeChain(o, p)) { ++fails; continue; }
            decodeChain(p, back);
            for (int i = 0; i < ModCount; ++i) if (back[i] != o[i]) { ++fails; break; }
            // i valori codificati stanno nei limiti della tabella (salvati e automatizzati senza perdite)
            Params c = p; clampParams(c);
            if (c.chainOrder != p.chainOrder || c.peqPos != p.peqPos || c.colorPos != p.colorPos) ++fails;
            for (int k = 0; k < kExtraModCount; ++k) if (c.*(extraPosField(k)) != p.*(extraPosField(k))) ++fails;
        }
        CHECK(fails == 0, "ordine 1.6: codifica e decodifica di 5000 permutazioni a caso dei 25 moduli (%d errori)", fails);
        int bad[ModCount]; for (int i = 0; i < ModCount; ++i) bad[i] = i; bad[24] = 3;
        Params pb; CHECK(!encodeChain(bad, pb), "ordine 1.6: una non permutazione e' rifiutata");
        // stato della 1.5 / beta (senza chiavi nuove): gli 11 moduli come prima, istanze in fondo e fuori dalla catena
        int fails2 = 0;
        for (double code : {0.0, 12345.0, 40320.0, 362879.0})
            for (int pp = 0; pp <= 9; ++pp)
                for (int cp = 0; cp <= 10; ++cp) {
                    char js[160];
                    std::snprintf(js, sizeof js, "{\"chainOrder\": %g, \"peqPos\": %d, \"colorPos\": %d, \"deessOn\": 1}", code, pp, cp);
                    Params p; std::string err;
                    paramsFromJson(js, p, err);
                    int o11[kBaseModCount];
                    decodeOrder(code, pp, cp, o11);
                    decodeChain(p, o);
                    for (int i = 0; i < kBaseModCount; ++i) if (o[i] != o11[i]) ++fails2;
                    for (int i = kBaseModCount; i < ModCount; ++i) if (o[i] != i || moduleInChain(p, i)) ++fails2;
                }
        CHECK(fails2 == 0, "stati vecchi: ordine degli 11 moduli identico, istanze fuori (%d differenze)", fails2);
        // le posizioni fuori misura (automazione, stati a mano) restano dentro la catena
        Params w; w.deess2Pos = 0; w.color3Pos = 24; w.sat2Pos = 5;
        decodeChain(w, o);
        bool seen[ModCount] = {}; bool perm = true;
        for (int i = 0; i < ModCount; ++i) { if (o[i] < 0 || o[i] >= ModCount || seen[o[i]]) perm = false; else seen[o[i]] = true; }
        CHECK(perm && o[24] == ModColor3, "ordine 1.6: posizioni estreme, sempre una permutazione");
    }
    const AudioBuffer x = music(fs, 3);
    // istanze fuori dalla catena: audio identico anche con tutti i loro parametri cambiati
    {
        Params p;  // catena di default + qualche modulo 1.5 acceso
        p.deessOn = 1; p.satOn = 1; p.clipOn = 1; p.peqOn = 1; p.peqLfBoost = 3; p.colorOn = 1; p.glueOn = 1; p.transOn = 1;
        const AudioBuffer ref = render(x, p);
        Params q = p;
        uint64_t s = 0x9E3779B97F4A7C15ull;
        auto rnd = [&]() { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return double(s >> 11) / 9007199254740992.0; };
        for (size_t i = 232; i < n; ++i) q.*(t[i].field) = t[i].min + (t[i].max - t[i].min) * rnd();
        removeExtraInstances(q);  // tutto cambiato, ma fuori dalla catena
        Chain a, b;
        a.prepare(fs); a.setParams(p);
        b.prepare(fs); b.setParams(q);
        CHECK(a.latency() == b.latency(), "istanze fuori: latenza invariata (%d)", b.latency());
        const AudioBuffer out = render(x, q);
        CHECK(maxDiff(ref, out) == 0, "istanze fuori dalla catena: audio identico bit per bit (diff %.3g)", maxDiff(ref, out));
    }
    // ogni istanza N, al posto dell'istanza 1 e con gli stessi parametri, da' lo stesso audio (processori indipendenti
    // ma uguali); la latenza cresce solo con le istanze sovracampionate nella catena
    {
        int fails = 0;
        for (int kind = 0; kind < kDupModules; ++kind)
            for (int inst = 2; inst <= 3; ++inst) {
                Params one;
                const int base = kind == 0 ? ModDeess : kind == 1 ? ModTrans : kind == 2 ? ModSat : kind == 3 ? ModClip : kind == 4 ? ModGlue : kind == 5 ? ModPeq : ModColor;
                auto setup = [&](Params& p, int k) {
                    instSet(p, kind, k, "On", 1);
                    switch (kind) {
                        case 0: instSet(p, kind, k, "Sens", 80); instSet(p, kind, k, "Amount", 90); instSet(p, kind, k, "Mode", 1); break;
                        case 1: instSet(p, kind, k, "Attack", 60); instSet(p, kind, k, "Sustain", -40); break;
                        case 2: instSet(p, kind, k, "Drive", 12); instSet(p, kind, k, "Type", 1); break;
                        case 3: instSet(p, kind, k, "Gain", 8); instSet(p, kind, k, "Threshold", -3); break;
                        case 4: instSet(p, kind, k, "Threshold", -24); instSet(p, kind, k, "Ratio", 4); break;
                        case 5: instSet(p, kind, k, "LfBoost", 6); instSet(p, kind, k, "HbBoost", 5); instSet(p, kind, k, "Mode", 1);
                                instSet(p, kind, k, "RLink", 0); instSet(p, kind, k, "RMcCut", 4); break;
                        case 6: instSet(p, kind, k, "Threshold", -30); instSet(p, kind, k, "Drive", 80); break;
                    }
                };
                setup(one, 1);
                Params other;
                setup(other, inst);
                // l'istanza N prende il posto dell'istanza 1 nella catena (che resta fuori)
                int o[ModCount];
                decodeChain(other, o);
                const int m = extraModule(kind, inst);
                int ib = 0, im = 0;
                for (int i = 0; i < ModCount; ++i) { if (o[i] == base) ib = i; if (o[i] == m) im = i; }
                std::swap(o[ib], o[im]);
                encodeChain(o, other);
                const AudioBuffer a = render(x, one), b = render(x, other);
                const double d = maxDiff(a, b);
                Chain ca, cb; ca.prepare(fs); ca.setParams(one); cb.prepare(fs); cb.setParams(other);
                const int extra = cb.latency() - ca.latency();
                if (d > 1e-6 || extra != Chain::instanceLatency(m)) {
                    ++fails; std::printf("  istanza %s%d: diff %.3g, latenza in piu' %d\n", modulePrefix(kind), inst, d, extra);
                }
            }
        CHECK(fails == 0, "istanze 2 e 3 di ogni modulo: stesso audio dell'istanza 1 nello stesso posto (%d differenze)", fails);
    }
    // istanze indipendenti: Passive EQ 2 poi Passive EQ 3 (Dual mono, destro staccato) = due passaggi con l'istanza 1
    {
        Params p = instClean();
        p.peq2On = 1; p.peq2LfBoost = 6; p.peq2McCut = 3;
        p.peq3On = 1; p.peq3HbBoost = 6; p.peq3Mode = 1; p.peq3RLink = 0; p.peq3RLcCut = 8;
        Params a1 = instClean(); a1.peqOn = 1; a1.peqLfBoost = 6; a1.peqMcCut = 3;
        Params a2 = instClean(); a2.peqOn = 1; a2.peqHbBoost = 6; a2.peqMode = 1; a2.peqRLink = 0; a2.peqRLcCut = 8;
        const AudioBuffer series = render(x, p), twoPass = render(render(x, a1), a2);
        CHECK(maxDiff(series, twoPass) < 1e-6, "istanze indipendenti: peq2 poi peq3 = due passaggi (diff %.3g)", maxDiff(series, twoPass));
        Params q = p; q.peq3HbBoost = 0;  // cambia solo l'istanza 3
        Params q1 = a2; q1.peqHbBoost = 0;
        const AudioBuffer s2 = render(x, q), t2 = render(render(x, a1), q1);
        CHECK(maxDiff(s2, t2) < 1e-6 && maxDiff(s2, series) > 1e-3, "istanze indipendenti: l'istanza 3 cambia, l'istanza 2 no (diff %.3g)", maxDiff(s2, t2));
    }
    // due de-esser in serie = il secondo applicato all'uscita del primo
    {
        std::vector<char> mask;
        const AudioBuffer v = sibVoice(fs, 6, true, mask);
        Params p1 = instClean(); p1.deessOn = 1; p1.deessSens = 70; p1.deessAmount = 80;
        Params p2 = instClean(); p2.deessOn = 1; p2.deessSens = 40; p2.deessAmount = 100; p2.deessMode = 1;  // il secondo da solo
        Params both = p1;
        both.deess2On = 1; both.deess2Sens = 40; both.deess2Amount = 100; both.deess2Mode = 1;
        int o[ModCount];  // istanza 2 subito dopo l'istanza 1
        decodeChain(both, o);
        std::vector<int> ord(o, o + ModCount);
        ord.erase(std::find(ord.begin(), ord.end(), int(ModDeess2)));
        ord.insert(std::find(ord.begin(), ord.end(), int(ModDeess)) + 1, int(ModDeess2));
        encodeChain(ord.data(), both);
        const AudioBuffer series = render(v, both), twoPass = render(render(v, p1), p2), single = render(v, p1);
        const double d = maxDiff(series, twoPass), dd = maxDiff(series, single);
        CHECK(d < 1e-6, "due de-esser in serie = de-esser 1 poi de-esser 2 (diff %.3g)", d);
        CHECK(dd > 1e-3, "il secondo de-esser lavora davvero (diff dal singolo %.3g)", dd);
        // latenza: i de-esser non aggiungono latenza
        Chain c; c.prepare(fs); c.setParams(both);
        Chain c1; c1.prepare(fs); c1.setParams(p1);
        CHECK(c.latency() == c1.latency(), "de-esser 2: nessuna latenza in piu'");
    }
    // latenza: in catena (1 o 2) conta, fuori (0) no; tre saturazioni in serie
    {
        Params p; Chain c; c.prepare(fs); c.setParams(p);
        const int base = c.latency();
        p.sat2On = 2; c.setParams(p);
        const int l2 = c.latency();
        p.sat2On = 1; p.sat3On = 1; p.clip2On = 1; p.trans3On = 1; p.color2On = 2; c.setParams(p);
        const int l3 = c.latency();
        CHECK(l2 == base + Saturation::latency() && l3 == base + 2 * Saturation::latency() + Clipper::kTaps + TransientShaper::latency() + ColorCompressor::latency(),
              "latenza: %d senza istanze, %d con sat2 spenta nella catena, %d con 5 istanze sovracampionate", base, l2, l3);
        Params all; for (int m = kBaseModCount; m < ModCount; ++m) all.*(instanceOnField(m)) = 1;
        c.setParams(all);
        CHECK(c.latency() == c.maxLatency(), "latenza massima con tutte le istanze (%d)", c.maxLatency());
        // render allineato anche con le istanze: un impulso con la catena neutra resta al suo posto
        Params z = instClean(); z.sat2On = 2; z.clip3On = 2; z.color2On = 2;
        AudioBuffer imp; imp.sampleRate = fs; imp.l.assign(4800, 0); imp.r.assign(4800, 0); imp.l[1000] = imp.r[1000] = 0.5f;
        const AudioBuffer oi = render(imp, z);
        CHECK(std::fabs(oi.l[1000] - 0.5f) < 1e-6 && std::fabs(oi.l[999]) < 1e-9 && std::fabs(oi.l[1001]) < 1e-9, "istanze spente nella catena: ritardo puro compensato");
    }
    // tutte le istanze accese: niente NaN, meter delle istanze nel vettore dyn
    {
        Params p;
        for (int m = kBaseModCount; m < ModCount; ++m) p.*(instanceOnField(m)) = 1;
        p.glue2Threshold = -30; p.clip2Gain = 10; p.deess3Sens = 100;
        Chain c; c.prepare(fs); c.setParams(p);
        AudioBuffer y = x;
        c.process(y.l.data(), y.r.data(), int(y.frames()));
        bool fin = true;
        for (size_t i = 0; i < y.frames(); ++i) fin = fin && std::isfinite(y.l[i]) && std::isfinite(y.r[i]);
        CHECK(fin, "tutte le 14 istanze accese: uscita finita");
        double dv[kDynCount];
        metersToDyn(c.meters(), dv);
        const double glue2 = dv[kDynInst + (ModGlue2 - kBaseModCount) * Meters::kInstMeters];
        const double clip2 = dv[kDynInst + (ModClip2 - kBaseModCount) * Meters::kInstMeters];
        CHECK(glue2 > 0.1 && clip2 > 0.1, "meter delle istanze nel vettore dyn (glue 2 %.1f dB, clipper 2 %.1f dB)", glue2, clip2);
    }
    // l'assistente (mastering automatico) lavora solo sulle istanze 1: le istanze 2 e 3 restano come le ha messe l'utente
    {
        Params base;
        base.deess2On = 1; base.deess2Sens = 33; base.peq3On = 2; base.peq3LfBoost = 4; base.sat2On = 1; base.sat2Drive = 5;
        base.sat2Pos = 4;
        AutoOptions o; o.optimize = false;
        const AudioBuffer y = music(fs, 8);
        AutoResult r = autoMaster(y, o, base);
        bool same = true;
        for (size_t i = 232; i < n; ++i) same = same && r.params.*(t[i].field) == base.*(t[i].field);
        CHECK(same, "assistente: istanze 2 e 3 (e le loro posizioni) invariate");
    }
}

int main(int argc, char** argv) {
    if (argc > 1 && std::string(argv[1]) == "istanze") {  // solo le istanze 1.6 (sviluppo)
        testInstances();
        std::printf("\n%s: %d prove, %d fallite\n", failures ? "FALLITO" : "PASS", checks, failures);
        return failures ? 1 : 0;
    }
    if (argc > 1 && std::string(argv[1]) == "deess") {  // solo le prove del de-esser v3 (sviluppo)
        testDeessV3();
        std::printf("\n%s: %d prove, %d fallite\n", failures ? "FALLITO" : "PASS", checks, failures);
        return failures ? 1 : 0;
    }
    if (argc > 1 && std::string(argv[1]) == "1.6") {  // solo le prove 1.6 (sviluppo)
        testV16();
        testAutoProgress();
        std::printf("\n%s: %d prove, %d fallite\n", failures ? "FALLITO" : "PASS", checks, failures);
        return failures ? 1 : 0;
    }
    if (argc > 1 && std::string(argv[1]) == "input") {  // solo la sezione d'ingresso 1.6 (sviluppo)
        testInputStage();
        std::printf("\n%s: %d prove, %d fallite\n", failures ? "FALLITO" : "PASS", checks, failures);
        return failures ? 1 : 0;
    }
    if (argc > 1 && std::string(argv[1]) == "peq") {  // solo l'EQ passivo 1.6 (sviluppo)
        testPassiveEq16();
        std::printf("\n%s: %d prove, %d fallite\n", failures ? "FALLITO" : "PASS", checks, failures);
        return failures ? 1 : 0;
    }
    if (argc > 1 && std::string(argv[1]) == "1.5") {  // solo le prove dei moduli 1.5 (sviluppo)
        testV15();
        std::printf("\n%s: %d prove, %d fallite\n", failures ? "FALLITO" : "PASS", checks, failures);
        return failures ? 1 : 0;
    }
    testLoudness();
    testTruePeak();
    testFilters();
    testLimiter();
    testWidth();
    testAuto();
    testStyles();
    testClassifier(argv[0]);
    testSeparate(argv[0]);
    testMidSide();
    testExport();
    testV12();
    testWav();
    testParams();
    testSpectrum();
    testLearning();
    testClipLimit13();
    testV15();
    testV16();
    testPassiveEq16();
    testDeessV3();
    testInputStage();
    testAutoProgress();
    testInstances();
    std::printf("\n%s: %d prove, %d fallite\n", failures ? "FALLITO" : "PASS", checks, failures);
    return failures ? 1 : 0;
}
