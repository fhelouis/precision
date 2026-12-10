// FCP PRECISION 1.6 - prove del multicanale (formati, WAV, catena, limiter collegato, loudness BS.1770-4).
// make build/multi_test && ./build/multi_test     (file temporanei in $TMPDIR)
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <random>
#include <string>
#include <vector>

#include "precision/Analysis.h"
#include "precision/Audio.h"
#include "precision/Chain.h"
#include "precision/Loudness.h"
#include "precision/Multi.h"
#include "precision/Resample.h"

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

static std::string tmp(const std::string& name) {
    const char* t = std::getenv("TMPDIR");
    std::string d = t && *t ? t : "/tmp";
    if (d.back() != '/') d += '/';
    return d + "precision_multi_" + name;
}

// tutti i moduli spenti tranne (se limiter) il limiter: la catena e' un ritardo puro
static Params clean(bool limiter) {
    Params p;
    for (const char* id : {"eqOn", "compOn", "widthOn", "msOn", "deessOn", "transOn", "satOn", "clipOn", "glueOn", "peqOn", "colorOn"})
        setParam(p, id, 0);
    setParam(p, "limiterOn", limiter ? 1 : 0);
    return p;
}

static MultiBuffer silence(ChannelFormat f, double fs, size_t n) {
    MultiBuffer m;
    m.sampleRate = fs;
    m.format = f;
    m.ch.assign(size_t(channelLayout(f).n), std::vector<float>(n, 0.0f));
    return m;
}

static void fillSine(std::vector<float>& x, double fs, double freq, double amp, double phase = 0) {
    for (size_t i = 0; i < x.size(); ++i) x[i] = float(amp * std::sin(2 * M_PI * freq * double(i) / fs + phase));
}

static void fillNoise(std::vector<float>& x, double amp, unsigned seed) {
    std::mt19937 g(seed);
    std::normal_distribution<double> d(0, 1);
    for (auto& v : x) v = float(amp * d(g));
}

static uint32_t fileMask(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    std::vector<unsigned char> d((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (d.size() < 60) return 0xFFFFFFFF;
    return d[40] | (d[41] << 8) | (d[42] << 16) | (uint32_t(d[43]) << 24);  // RIFF(12) + "fmt "(8) + 20 -> dwChannelMask
}

int main() {
    const double fs = 48000;

    std::printf("Formati e pesi\n");
    {
        const ChannelLayout& s51 = channelLayout(ChannelFormat::S51);
        CHECK(s51.n == 6 && s51.pairs == 2 && s51.centre == 2 && s51.lfe == 3, "5.1: 6 canali, 2 coppie, C=2, LFE=3");
        CHECK(s51.pairL[0] == 0 && s51.pairR[0] == 1 && s51.pairL[1] == 4 && s51.pairR[1] == 5, "5.1: coppie L/R e Ls/Rs");
        CHECK(s51.weight[4] == 1.41 && s51.weight[5] == 1.41 && s51.weight[3] == 0 && s51.weight[2] == 1.0, "5.1: pesi BS.1770 Ls/Rs 1,41, LFE 0");
        const ChannelLayout& s71 = channelLayout(ChannelFormat::S71);
        CHECK(s71.pairs == 3 && s71.weight[4] == 1.41 && s71.weight[6] == 1.0, "7.1: Ls/Rs (90°) 1,41, Lrs/Rrs (150°) 1,0");
        const ChannelLayout& s714 = channelLayout(ChannelFormat::S714);
        CHECK(s714.n == 12 && s714.pairs == 5 && s714.weight[8] == 1.0, "7.1.4: 5 coppie, altezze peso 1,0");
        const ChannelLayout& q = channelLayout(ChannelFormat::Quad);
        CHECK(q.pairs == 2 && q.pairL[0] == 0 && q.pairR[0] == 1 && q.pairL[1] == 3 && q.pairR[1] == 2 && q.centre < 0,
              "quad FL FR RR RL: coppie FL/FR e RL(3)/RR(2)");
        CHECK(formatForCount(6) == ChannelFormat::S51 && formatForCount(8) == ChannelFormat::S71 && formatForCount(12) == ChannelFormat::S714 &&
                  formatForCount(4) == ChannelFormat::Quad && formatForCount(1) == ChannelFormat::Mono && formatForCount(5) == ChannelFormat::Unknown,
              "formato dal numero di canali");
        CHECK(!formatMasterable(ChannelFormat::Hexa) && !formatMasterable(ChannelFormat::Foa) && !formatMasterable(ChannelFormat::Hoa3) &&
                  formatMasterable(ChannelFormat::S714),
              "anelli e Ambisonics riconosciuti ma non masterizzabili");
        CHECK(formatFromKey("7.1.4") == ChannelFormat::S714 && formatFromKey("7-1") == ChannelFormat::S71, "chiavi di VIXER");
    }

    std::printf("WAV multicanale: maschere, ordine, andata e ritorno\n");
    {
        struct Case { ChannelFormat f; uint32_t mask; };
        for (Case c : {Case{ChannelFormat::S51, 0x3F}, Case{ChannelFormat::S71, 0x63F}, Case{ChannelFormat::S714, 0x2D63F}, Case{ChannelFormat::Quad, 0x33}}) {
            const ChannelLayout& lay = channelLayout(c.f);
            MultiBuffer m = silence(c.f, fs, 1000);
            for (int k = 0; k < lay.n; ++k) std::fill(m.ch[size_t(k)].begin(), m.ch[size_t(k)].end(), float(0.01 * (k + 1)));
            std::string path = tmp(std::string("rt_") + lay.key + ".wav"), err;
            CHECK(writeWavMulti(path, m, 32, false, err), "%s: scrittura (%s)", lay.key, err.c_str());
            CHECK(fileMask(path) == c.mask, "%s: maschera nel file 0x%X (attesa 0x%X)", lay.key, fileMask(path), c.mask);
            MultiBuffer back;
            WavInfo info;
            CHECK(readWavMulti(path, back, err, &info), "%s: lettura (%s)", lay.key, err.c_str());
            CHECK(back.format == c.f && back.channels() == lay.n && info.channelMask == c.mask, "%s: formato riconosciuto", lay.key);
            bool same = back.frames() == 1000;
            for (int k = 0; k < lay.n && same; ++k) same = back.ch[size_t(k)][500] == m.ch[size_t(k)][500];
            CHECK(same, "%s: ogni canale torna nella sua posizione", lay.key);
            if (c.f == ChannelFormat::S71) {
                // nel file 7.1 (maschera 0x63F) il quinto canale e' BL = Lrs (posizione VIXER 6)
                std::ifstream f(path, std::ios::binary);
                std::vector<unsigned char> d((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
                size_t dataPos = 0;
                for (size_t p = 12; p + 8 <= d.size();) {
                    uint32_t len = d[p + 4] | (d[p + 5] << 8) | (d[p + 6] << 16) | (uint32_t(d[p + 7]) << 24);
                    if (!std::memcmp(&d[p], "data", 4)) { dataPos = p + 8; break; }
                    p += 8 + len + (len & 1);
                }
                float v4;
                std::memcpy(&v4, &d[dataPos + 4 * 4], 4);
                CHECK(std::fabs(v4 - 0.07f) < 1e-7, "7.1 nel file: canale 5 = Lrs (%.3f)", v4);
            }
            // senza maschera: ordine di VIXER dal numero di canali
            std::remove(path.c_str());
        }
        // 1.6 render: il quad si scrive con la maschera standard 0x33 nell'ordine FL FR BL BR (BL = RL, BR = RR) e si rilegge
        // nell'anello FL FR RR RL; un file senza maschera (come quelli di VIXER) resta nell'ordine ad anello
        {
            MultiBuffer q = silence(ChannelFormat::Quad, fs, 100);
            for (int k = 0; k < 4; ++k) std::fill(q.ch[size_t(k)].begin(), q.ch[size_t(k)].end(), float(0.1 * (k + 1)));
            std::string path = tmp("quad33.wav"), err;
            writeWavMulti(path, q, 32, false, err);
            std::ifstream rf(path, std::ios::binary);
            std::vector<unsigned char> d((std::istreambuf_iterator<char>(rf)), std::istreambuf_iterator<char>());
            rf.close();
            float fr[4] = {};
            std::memcpy(fr, &d[d.size() - 16], 16);  // ultimo fotogramma (float 32, 4 canali)
            CHECK(fileMask(path) == 0x33 && std::fabs(fr[2] - 0.4f) < 1e-7 && std::fabs(fr[3] - 0.3f) < 1e-7,
                  "quad nel file: maschera 0x33, canale 3 = BL = RL (%.1f), canale 4 = BR = RR (%.1f)", fr[2], fr[3]);
            MultiBuffer back;
            CHECK(readWavMulti(path, back, err) && back.format == ChannelFormat::Quad && back.ch == q.ch, "quad 0x33 riletto nell'anello FL FR RR RL");
            std::fstream f(path, std::ios::binary | std::ios::in | std::ios::out);
            f.seekp(40);
            unsigned char z[4] = {0, 0, 0, 0};
            f.write((const char*)z, 4);
            f.close();
            CHECK(readWavMulti(path, back, err) && back.format == ChannelFormat::Quad && std::fabs(back.ch[2][10] - 0.4f) < 1e-7,
                  "quad senza maschera: ordine dei canali del file tenuto come anello di VIXER");
            std::remove(path.c_str());
        }
        // nomi dei file di VIXER, numeri non supportati, lettura stereo che rifiuta il multicanale
        {
            MultiBuffer h;
            h.sampleRate = fs;
            h.format = ChannelFormat::S51;
            h.ch.assign(6, std::vector<float>(100, 0.1f));
            std::string err, hexa = tmp("take_hexa.wav");
            // scritto come 6 canali con maschera 0 (come VIXER): 5.1 usa 0x3F, quindi si azzera la maschera
            writeWavMulti(hexa, h, 24, false, err);
            std::fstream f(hexa, std::ios::binary | std::ios::in | std::ios::out);
            f.seekp(40);
            unsigned char z[4] = {0, 0, 0, 0};
            f.write((const char*)z, 4);
            f.close();
            MultiBuffer back;
            CHECK(readWavMulti(hexa, back, err) && back.format == ChannelFormat::Hexa, "nome _hexa: anello riconosciuto");
            CHECK(!formatMasterable(back.format) && !notMasterableReason(back.format, 6).empty(), "hexa rifiutato dal mastering con un messaggio");
            MultiBuffer forced;
            CHECK(readWavMulti(hexa, forced, err, nullptr, ChannelFormat::S51) && forced.format == ChannelFormat::S51, "--layout 5.1 forza il formato");
            AudioBuffer st;
            CHECK(!readWav(hexa, st, err) && !err.empty(), "readWav stereo rifiuta 6 canali: %s", err.c_str());
            std::remove(hexa.c_str());
            // 5 canali: errore
            MultiBuffer five;
            five.sampleRate = fs;
            five.format = ChannelFormat::Hexa;  // qualsiasi: si scrive a mano sotto
            five.ch.assign(5, std::vector<float>(10, 0.0f));
            std::string p5 = tmp("five.wav");
            // writeWavMulti rifiuta 5 canali senza formato: si scrive un file valido con la funzione stereo e si cambia il numero
            AudioBuffer two;
            two.sampleRate = fs;
            two.l.assign(50, 0.0f);
            two.r.assign(50, 0.0f);
            writeWav(p5, two, 16, false, err);
            std::fstream g(p5, std::ios::binary | std::ios::in | std::ios::out);
            g.seekp(22);
            unsigned char c5[2] = {5, 0};
            g.write((const char*)c5, 2);
            g.close();
            MultiBuffer b5;
            CHECK(!readWavMulti(p5, b5, err), "5 canali: errore (%s)", err.c_str());
            std::remove(p5.c_str());
        }
    }

    std::printf("Stereo e mono: percorso 1.5\n");
    {
        AudioBuffer a;
        a.sampleRate = fs;
        a.l.resize(size_t(fs * 2));
        a.r.resize(size_t(fs * 2));
        fillNoise(a.l, 0.3, 1);
        fillNoise(a.r, 0.3, 2);
        Params p;  // impostazioni predefinite: tutta la catena di serie
        AudioBuffer ref = render(a, p);
        MultiBuffer out;
        std::string err;
        CHECK(renderMulti(fromStereo(a), p, out, err), "renderMulti stereo (%s)", err.c_str());
        bool same = out.channels() == 2;
        for (size_t i = 0; same && i < ref.frames(); ++i) same = out.ch[0][i] == ref.l[i] && out.ch[1][i] == ref.r[i];
        CHECK(same, "stereo: renderMulti = render, identico campione per campione");
        // mono = canale sinistro della stereo con l = r
        MultiBuffer mono;
        mono.sampleRate = fs;
        mono.format = ChannelFormat::Mono;
        mono.ch = {a.l};
        AudioBuffer dual = a;
        dual.r = a.l;
        AudioBuffer refd = render(dual, p);
        CHECK(renderMulti(mono, p, out, err) && out.channels() == 1, "renderMulti mono (%s)", err.c_str());
        same = true;
        for (size_t i = 0; same && i < refd.frames(); ++i) same = out.ch[0][i] == refd.l[i];
        CHECK(same, "mono: uscita = l della catena stereo con l = r, identica");
    }

    std::printf("Latenza, niente canali persi ne' invertiti\n");
    for (ChannelFormat f : {ChannelFormat::Quad, ChannelFormat::S51, ChannelFormat::S71, ChannelFormat::S714}) {
        const ChannelLayout& lay = channelLayout(f);
        MultiChain mc;
        mc.prepare(fs, f, 512);
        Chain st;
        st.prepare(fs);
        CHECK(mc.latency() == st.latency(), "%s: latenza %d = stereo %d", lay.key, mc.latency(), st.latency());
        // un impulso per canale a tempi diversi
        const size_t n = size_t(fs * 1.0);
        MultiBuffer in = silence(f, fs, n);
        for (int c = 0; c < lay.n; ++c) in.ch[size_t(c)][size_t(2000 + 3000 * c)] = 0.25f;
        std::string err;
        // (a) catena neutra (moduli spenti, limiter acceso ma fermo): l'impulso esce identico, sul suo canale, al suo tempo
        MultiBuffer out;
        CHECK(renderMulti(in, clean(true), out, err), "%s: render (%s)", lay.key, err.c_str());
        bool ok = true;
        for (int c = 0; c < lay.n; ++c)
            for (int d = 0; d < lay.n; ++d)
                for (size_t i = 0; i < n; ++i) {
                    float want = (d == c && i == size_t(2000 + 3000 * c)) ? 0.25f : 0.0f;
                    if (in.ch[size_t(c)][i] == 0 && d == c && want == 0 && out.ch[size_t(d)][i] != 0 && i % 3000 != 2000) { ok = false; }
                    if (want != 0 && out.ch[size_t(d)][i] != want) ok = false;
                }
        for (int c = 0; c < lay.n; ++c) {
            double e = 0;
            for (size_t i = 0; i < n; ++i) e += std::fabs(out.ch[size_t(c)][i]);
            if (std::fabs(e - 0.25) > 1e-9) ok = false;
        }
        CHECK(ok, "%s: catena neutra, ogni impulso esce identico sul suo canale e al suo tempo (niente perdite ne' inversioni)", lay.key);
        // (b) catena predefinita (moduli di serie): l'impulso di un canale resta nel canale o nella sua coppia
        MultiBuffer outd;
        renderMulti(in, Params(), outd, err);
        auto partner = [&](int c) {
            for (int k = 0; k < lay.pairs; ++k) {
                if (lay.pairL[k] == c) return lay.pairR[k];
                if (lay.pairR[k] == c) return lay.pairL[k];
            }
            return -1;
        };
        // togliere l'impulso di c non deve cambiare nulla sui canali fuori dalla coppia di c (identico al bit)
        bool okd = true;
        for (int c = 0; c < lay.n; ++c) {
            MultiBuffer in2 = in, o2;
            in2.ch[size_t(c)][size_t(2000 + 3000 * c)] = 0;
            renderMulti(in2, Params(), o2, err);
            double own = 0;
            for (size_t i = 0; i < n; ++i) own = std::max(own, double(std::fabs(outd.ch[size_t(c)][i] - o2.ch[size_t(c)][i])));
            bool others = true;
            for (int d = 0; d < lay.n; ++d)
                if (d != c && d != partner(c) && outd.ch[size_t(d)] != o2.ch[size_t(d)]) others = false;
            if (own < 0.05 || !others) { std::printf("    canale %d: proprio %.3f, altri canali cambiati: %s\n", c, own, others ? "no" : "si'"); okd = false; }
        }
        CHECK(okd, "%s: catena predefinita, nessun passaggio di segnale fuori dalla coppia", lay.key);
    }

    std::printf("Coppie indipendenti, centro mono, LFE\n");
    {
        const size_t n = size_t(fs * 3);
        // coppie indipendenti: compressore acceso, limiter spento; L/R forti non toccano Ls/Rs
        Params p = clean(false);
        setParam(p, "compOn", 1);
        setParam(p, "glueOn", 1);
        MultiBuffer a = silence(ChannelFormat::S51, fs, n), b;
        fillNoise(a.ch[0], 0.5, 3);
        fillNoise(a.ch[1], 0.5, 4);
        fillNoise(a.ch[4], 0.05, 5);
        fillNoise(a.ch[5], 0.05, 6);
        b = a;
        std::fill(b.ch[0].begin(), b.ch[0].end(), 0.0f);
        std::fill(b.ch[1].begin(), b.ch[1].end(), 0.0f);
        MultiBuffer oa, ob;
        std::string err;
        renderMulti(a, p, oa, err);
        renderMulti(b, p, ob, err);
        CHECK(oa.ch[4] == ob.ch[4] && oa.ch[5] == ob.ch[5], "Ls/Rs identici con o senza L/R forti (dinamiche per coppia)");

        // centro: uguale alla catena stereo con l = r (limiter spento: ritardo puro in entrambe)
        Params pc;
        setParam(pc, "limiterOn", 0);
        MultiBuffer c = silence(ChannelFormat::S51, fs, n);
        fillNoise(c.ch[2], 0.2, 7);
        MultiBuffer oc;
        renderMulti(c, pc, oc, err);
        AudioBuffer dual;
        dual.sampleRate = fs;
        dual.l = c.ch[2];
        dual.r = c.ch[2];
        AudioBuffer rd = render(dual, pc);
        CHECK(oc.ch[2] == rd.l, "centro = l della catena stereo con l = r (identico)");
        // moduli solo stereo neutri sul centro: width, shuffle, EQ del Side
        Params pw = pc;
        setParam(pw, "widthOn", 1);
        setParam(pw, "width", 2.0);
        setParam(pw, "stSpace", 4);
        MultiBuffer ow;
        renderMulti(c, pw, ow, err);
        Params pw0 = pw;
        setParam(pw0, "widthOn", 0);
        MultiBuffer ow0;
        renderMulti(c, pw0, ow0, err);
        double dmax = 0;
        for (size_t i = 0; i < n; ++i) dmax = std::max(dmax, double(std::fabs(ow.ch[2][i] - ow0.ch[2][i])));
        CHECK(dmax < 1e-6, "width 2 e shuffle neutri sul centro (differenza max %.2e)", dmax);

        // LFE: solo trim e limiter (catena completa sugli altri canali)
        Params pl;
        setParam(pl, "mcTrim4", 6.0);
        MultiBuffer l = silence(ChannelFormat::S51, fs, n);
        fillSine(l.ch[3], fs, 60, 0.1);
        fillNoise(l.ch[0], 0.05, 8);
        MultiBuffer ol;
        renderMulti(l, pl, ol, err);
        double g = dbToLin(6.0), e = 0;
        for (size_t i = 0; i < n; ++i) e = std::max(e, std::fabs(double(ol.ch[3][i]) - double(float(l.ch[3][i] * g))));
        CHECK(e < 1e-6, "LFE = ingresso x trim (+6 dB), allineato, nessun altro modulo (errore %.2e)", e);
        Params plf = pl;
        setParam(plf, "mcLfe", 1);
        setParam(plf, "eqOn", 1);
        setParam(plf, "satOn", 1);
        setParam(plf, "satDrive", 12);
        MultiBuffer olf;
        renderMulti(l, plf, olf, err);
        double e2 = 0;
        for (size_t i = 0; i < n; ++i) e2 = std::max(e2, std::fabs(double(olf.ch[3][i]) - double(float(l.ch[3][i] * g))));
        CHECK(e2 > 1e-3, "mcLfe = 1: l'LFE passa per la catena (differenza %.3f)", e2);
        // trim per canale nell'ordine del formato
        Params pt = clean(false);
        setParam(pt, "mcTrim5", -6.0);
        MultiBuffer t = silence(ChannelFormat::S51, fs, 2000);
        std::fill(t.ch[4].begin(), t.ch[4].end(), 0.5f);
        MultiBuffer ot;
        renderMulti(t, pt, ot, err);
        CHECK(std::fabs(ot.ch[4][1500] - 0.5 * dbToLin(-6)) < 1e-6 && ot.ch[5][1500] == 0, "mcTrim5 agisce solo su Ls");
    }

    std::printf("Istanze 2 e 3 dei moduli facoltativi (5.1, 7.1.4)\n");
    {
        // 2-3 istanze in catena: tre Passive EQ (il secondo in Dual mono con il destro staccato), due de-esser,
        // due saturazioni, clipper 2, Color 2 e Glue 3; limiter spento (ritardo puro) per confrontare ogni coppia con lo stereo
        Params p = clean(false);
        for (const char* id : {"peqOn", "peq2On", "peq3On", "deessOn", "deess2On", "satOn", "sat2On", "clip2On", "color2On", "glue3On"}) setParam(p, id, 1);
        setParam(p, "peqLfBoost", 4); setParam(p, "peq2HbBoost", 6); setParam(p, "peq3McCut", 5);
        setParam(p, "peq2Mode", 1); setParam(p, "peq2RLink", 0); setParam(p, "peq2RLfBoost", 8);
        setParam(p, "deess2Sens", 90); setParam(p, "deess2Mode", 1); setParam(p, "sat2Drive", 9); setParam(p, "sat2Type", 3);
        setParam(p, "clip2Gain", 6); setParam(p, "color2Threshold", -30); setParam(p, "glue3Threshold", -30);
        setParam(p, "deess2Pos", 0);  // de-esser 2 in testa alla catena
        Chain probe, probe0;
        probe.prepare(fs); probe.setParams(p);
        probe0.prepare(fs); probe0.setParams(clean(false));
        CHECK(probe.latency() == probe0.latency() + Saturation::latency() + Clipper::kTaps + ColorCompressor::latency(),
              "istanze: latenza della Chain %d (senza istanze %d)", probe.latency(), probe0.latency());
        const size_t n = size_t(fs * 2);
        std::string err;
        for (ChannelFormat f : {ChannelFormat::S51, ChannelFormat::S714}) {
            const ChannelLayout& lay = channelLayout(f);
            MultiBuffer a = silence(f, fs, n), o;
            for (int c = 0; c < lay.n; ++c) fillNoise(a.ch[size_t(c)], 0.15, 40u + unsigned(c));
            MultiChain mc;
            mc.prepare(fs, f, 4096, &err);
            mc.setParams(p);
            CHECK(mc.latency() == probe.latency(), "%s: latenza multicanale %d = stereo %d", lay.key, mc.latency(), probe.latency());
            CHECK(renderMulti(a, p, o, err), "%s con le istanze: %s", lay.key, err.c_str());
            // ogni coppia simmetrica = la catena stereo con le stesse istanze
            double dPair = 0;
            for (int k = 0; k < lay.pairs; ++k) {
                AudioBuffer s; s.sampleRate = fs; s.l = a.ch[size_t(lay.pairL[k])]; s.r = a.ch[size_t(lay.pairR[k])];
                AudioBuffer r = render(s, p);
                for (size_t i = 0; i < n; ++i)
                    dPair = std::max({dPair, std::fabs(double(o.ch[size_t(lay.pairL[k])][i]) - r.l[i]), std::fabs(double(o.ch[size_t(lay.pairR[k])][i]) - r.r[i])});
            }
            CHECK(dPair < 1e-6, "%s: %d coppie = catena stereo con le istanze (diff %.2e)", lay.key, lay.pairs, dPair);
            // centro in mono: l della catena stereo con l = r
            AudioBuffer cm; cm.sampleRate = fs; cm.l = a.ch[size_t(lay.centre)]; cm.r = cm.l;
            AudioBuffer rc = render(cm, p);
            double dC = 0;
            for (size_t i = 0; i < n; ++i) dC = std::max(dC, std::fabs(double(o.ch[size_t(lay.centre)][i]) - rc.l[i]));
            CHECK(dC < 1e-6, "%s: centro = catena stereo con l = r anche con le istanze (diff %.2e)", lay.key, dC);
            // LFE con mcLfe = 0: solo ritardo, allineato alla latenza cresciuta con le istanze
            double dL = 0;
            for (size_t i = 0; i < n; ++i) dL = std::max(dL, std::fabs(double(o.ch[size_t(lay.lfe)][i]) - a.ch[size_t(lay.lfe)][i]));
            CHECK(dL < 1e-6, "%s: LFE allineato con le istanze nella catena (diff %.2e)", lay.key, dL);
            // LFE con mcLfe = 1: tutta la catena, istanze comprese (= catena stereo con l = r)
            Params pl = p; setParam(pl, "mcLfe", 1);
            MultiBuffer ol;
            renderMulti(a, pl, ol, err);
            AudioBuffer lm; lm.sampleRate = fs; lm.l = a.ch[size_t(lay.lfe)]; lm.r = lm.l;
            AudioBuffer rl = render(lm, pl);
            double dLf = 0;
            for (size_t i = 0; i < n; ++i) dLf = std::max(dLf, std::fabs(double(ol.ch[size_t(lay.lfe)][i]) - rl.l[i]));
            CHECK(dLf < 1e-6, "%s: mcLfe = 1, LFE con tutte le istanze (diff %.2e)", lay.key, dLf);
            // Dual mono del Passive EQ 2 su ogni coppia: stesso segnale a sinistra e a destra, uscite diverse
            Params pd = clean(false);
            setParam(pd, "peq2On", 1); setParam(pd, "peq2Mode", 1); setParam(pd, "peq2RLink", 0); setParam(pd, "peq2RLfBoost", 8);
            MultiBuffer same = silence(f, fs, n), od;
            for (int c = 0; c < lay.n; ++c) fillNoise(same.ch[size_t(c)], 0.1, 99);
            renderMulti(same, pd, od, err);
            int dualOk = 0;
            for (int k = 0; k < lay.pairs; ++k) {
                double e = 0;
                for (size_t i = 0; i < n; ++i) e = std::max(e, std::fabs(double(od.ch[size_t(lay.pairL[k])][i]) - od.ch[size_t(lay.pairR[k])][i]));
                if (e > 1e-3) ++dualOk;
            }
            CHECK(dualOk == lay.pairs, "%s: Dual mono del Passive EQ 2 su %d coppie su %d", lay.key, dualOk, lay.pairs);
        }
        // mono: una Chain con l = r e il suo limiter, istanze comprese
        MultiBuffer m = silence(ChannelFormat::Mono, fs, n), om;
        fillNoise(m.ch[0], 0.2, 77);
        Params pm = p; setParam(pm, "limiterOn", 1);
        renderMulti(m, pm, om, err);
        AudioBuffer d; d.sampleRate = fs; d.l = m.ch[0]; d.r = d.l;
        AudioBuffer rm = render(d, pm);
        double dm = 0;
        for (size_t i = 0; i < n; ++i) dm = std::max(dm, std::fabs(double(om.ch[0][i]) - rm.l[i]));
        CHECK(dm < 1e-6, "mono con le istanze = catena stereo con l = r (diff %.2e)", dm);
        // quad e 7.1: le istanze valgono per ogni coppia (FL/FR e RL/RR; L/R, Ls/Rs, Lrs/Rrs)
        for (ChannelFormat f : {ChannelFormat::Quad, ChannelFormat::S71}) {
            const ChannelLayout& lay = channelLayout(f);
            MultiBuffer a = silence(f, fs, n), o;
            for (int c = 0; c < lay.n; ++c) fillNoise(a.ch[size_t(c)], 0.15, 140u + unsigned(c));
            renderMulti(a, p, o, err);
            double dPair = 0;
            for (int k = 0; k < lay.pairs; ++k) {
                AudioBuffer s; s.sampleRate = fs; s.l = a.ch[size_t(lay.pairL[k])]; s.r = a.ch[size_t(lay.pairR[k])];
                AudioBuffer r = render(s, p);
                for (size_t i = 0; i < n; ++i)
                    dPair = std::max({dPair, std::fabs(double(o.ch[size_t(lay.pairL[k])][i]) - r.l[i]), std::fabs(double(o.ch[size_t(lay.pairR[k])][i]) - r.r[i])});
            }
            CHECK(dPair < 1e-6, "%s: coppie = catena stereo con le istanze (diff %.2e)", lay.key, dPair);
        }
        // latenza che cambia a catena avviata (istanza aggiunta durante l'ascolto): l'LFE resta allineato agli altri canali
        MultiChain mc;
        mc.prepare(fs, ChannelFormat::S51, 512, &err);
        Params q = clean(false);
        mc.setParams(q);
        const int lat0 = mc.latency();
        setParam(q, "sat2On", 2);  // spenta ma nella catena: ritardo puro di Saturation::latency()
        mc.setParams(q);
        CHECK(mc.latency() == lat0 + Saturation::latency() && mc.maxLatency() >= mc.latency(), "multicanale: latenza %d -> %d", lat0, mc.latency());
        MultiBuffer imp = silence(ChannelFormat::S51, fs, 4096);
        for (auto& c : imp.ch) c[1000] = 0.5f;
        float* ptr[6];
        for (int c = 0; c < 6; ++c) ptr[c] = imp.ch[size_t(c)].data();
        mc.reset();
        mc.process(ptr, 4096);
        int okAll = 0;
        for (int c = 0; c < 6; ++c) if (std::fabs(imp.ch[size_t(c)][size_t(1000 + mc.latency())] - 0.5f) < 1e-6) ++okAll;
        CHECK(okAll == 6, "multicanale: impulso su tutti i 6 canali a %d campioni (%d su 6)", mc.latency(), okAll);
    }

    std::printf("Limiter collegato\n");
    {
        // MultiLimiter a 2 canali = Limiter della catena stereo
        Params p;
        setParam(p, "ceiling", -3);
        Limiter ref;
        ref.prepare(fs);
        ref.update(p);
        MultiLimiter ml;
        ml.prepare(fs, 2);
        ml.update(p);
        std::vector<float> l(static_cast<size_t>(fs)), r(static_cast<size_t>(fs));
        fillNoise(l, 0.6, 9);
        fillNoise(r, 0.6, 10);
        bool same = true;
        for (size_t i = 0; i < l.size(); ++i) {
            double a = l[i], b = r[i], x[2] = {l[i], r[i]};
            ref.process(a, b);
            ml.process(x);
            if (a != x[0] || b != x[1]) { same = false; break; }
        }
        CHECK(same, "MultiLimiter a 2 canali identico al Limiter stereo");
        // stesso guadagno su tutti i canali: picchi forti solo su L, sinusoide costante su Ls e C
        Params pl = clean(true);
        setParam(pl, "ceiling", -1);
        const size_t n = size_t(fs * 2);
        MultiBuffer in = silence(ChannelFormat::S71, fs, n);
        fillNoise(in.ch[0], 0.9, 11);
        fillSine(in.ch[4], fs, 440, 0.2);
        fillSine(in.ch[2], fs, 220, 0.3);
        MultiBuffer out;
        std::string err;
        renderMulti(in, pl, out, err);
        double minG = 1, maxDiff = 0;
        for (size_t i = 0; i < n; ++i) {
            if (std::fabs(in.ch[4][i]) < 0.05 || std::fabs(in.ch[2][i]) < 0.05) continue;
            double gLs = out.ch[4][i] / in.ch[4][i], gC = out.ch[2][i] / in.ch[2][i];
            minG = std::min(minG, gLs);
            maxDiff = std::max(maxDiff, std::fabs(gLs - gC));
        }
        CHECK(minG < 0.8, "il limiter riduce anche Ls quando picca L (guadagno minimo %.3f)", minG);
        CHECK(maxDiff < 1e-5, "stesso guadagno su Ls e C in ogni istante (differenza max %.2e)", maxDiff);
        MultiMeasure mm = measureMulti(out);
        CHECK(mm.truePeakDb <= -0.9, "true peak su tutti i canali sotto il tetto: %.2f dBTP", mm.truePeakDb);
    }

    std::printf("Loudness BS.1770-4 multicanale\n");
    {
        // ITU-R BS.1770-4: sinusoide 997 Hz a 0 dBFS su L, C o R = -3,01 LKFS; sui surround (G = 1,41) +1,5 dB
        const size_t n = size_t(fs * 5);
        auto one = [&](ChannelFormat f, int ch) {
            MultiBuffer m = silence(f, fs, n);
            fillSine(m.ch[size_t(ch)], fs, 997, 1.0);
            return measureMulti(m).integrated;
        };
        double vL = one(ChannelFormat::S51, 0), vC = one(ChannelFormat::S51, 2), vLs = one(ChannelFormat::S51, 4);
        double vLfe = one(ChannelFormat::S51, 3), vLrs = one(ChannelFormat::S71, 6), vTop = one(ChannelFormat::S714, 9);
        CHECK(std::fabs(vL + 3.01) < 0.05, "5.1 L: %.3f LKFS (atteso -3,01)", vL);
        CHECK(std::fabs(vC + 3.01) < 0.05, "5.1 C: %.3f LKFS (atteso -3,01)", vC);
        CHECK(std::fabs(vLs - (-3.01 + 10 * std::log10(1.41))) < 0.05, "5.1 Ls: %.3f LKFS (atteso -1,52)", vLs);
        CHECK(!std::isfinite(vLfe), "LFE escluso: %.1f", vLfe);
        CHECK(std::fabs(vLrs + 3.01) < 0.05, "7.1 Lrs (150°): %.3f LKFS (peso 1,0)", vLrs);
        CHECK(std::fabs(vTop + 3.01) < 0.05, "7.1.4 Rtf: %.3f LKFS (peso 1,0)", vTop);
        // tre canali frontali coerenti: energie sommate (+4,77 dB)
        MultiBuffer m = silence(ChannelFormat::S51, fs, n);
        for (int c : {0, 1, 2}) fillSine(m.ch[size_t(c)], fs, 997, 1.0);
        double v3 = measureMulti(m).integrated;
        CHECK(std::fabs(v3 - (-3.01 + 10 * std::log10(3.0))) < 0.05, "L+R+C: %.3f LKFS (atteso 1,76)", v3);
        // calcolo di riferimento indipendente sullo stesso segnale: somma pesata delle energie K dei canali
        MultiBuffer r = silence(ChannelFormat::S51, fs, n);
        for (int c = 0; c < 6; ++c) fillNoise(r.ch[size_t(c)], 0.1 * (c + 1), 20u + unsigned(c));
        double got = measureMulti(r).integrated, sum = 0;
        const ChannelLayout& lay = channelLayout(ChannelFormat::S51);
        for (int c = 0; c < 6; ++c) {
            if (lay.weight[c] == 0) continue;
            AudioBuffer a;
            a.sampleRate = fs;
            a.l = r.ch[size_t(c)];
            a.r.assign(n, 0.0f);
            LoudnessMeter lm;
            lm.prepare(fs);
            lm.process(a.l.data(), a.r.data(), int(n));
            sum += lay.weight[c] * std::pow(10.0, (lm.integrated() + 0.691) / 10);  // rumore stazionario: nessun blocco escluso
        }
        double refv = -0.691 + 10 * std::log10(sum);
        CHECK(std::fabs(got - refv) < 0.05, "rumore 5.1: %.3f LUFS, riferimento per canale %.3f", got, refv);
        // stereo: stessa misura di LoudnessMeter
        MultiBuffer s = silence(ChannelFormat::Stereo, fs, n);
        fillNoise(s.ch[0], 0.2, 30);
        fillNoise(s.ch[1], 0.3, 31);
        LoudnessMeter lm;
        lm.prepare(fs);
        lm.process(s.ch[0].data(), s.ch[1].data(), int(n));
        CHECK(std::fabs(measureMulti(s).integrated - lm.integrated()) < 1e-9, "stereo: uguale a LoudnessMeter");
    }

    // 1.6 render: render su file (writeMasterFile, comune a precision master e all'export dell'app), per ogni formato e
    // profondita': rilettura del file e confronto canale per canale con il buffer del motore
    std::printf("Render su file: tutti i formati, 16/24/32 bit, conversione di frequenza\n");
    {
        auto readAll = [](const std::string& path) {
            std::ifstream f(path, std::ios::binary);
            return std::vector<unsigned char>((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        };
        struct Fmt { ChannelFormat f; uint32_t mask; int fmtTag; };  // fmtTag: 1 PCM, 3 float, 0xFFFE extensible
        const size_t n = size_t(fs * 2);
        for (Fmt F : {Fmt{ChannelFormat::Mono, 0, 1}, Fmt{ChannelFormat::Stereo, 0, 1}, Fmt{ChannelFormat::Quad, 0x33, 0xFFFE},
                      Fmt{ChannelFormat::S51, 0x3F, 0xFFFE}, Fmt{ChannelFormat::S71, 0x63F, 0xFFFE}, Fmt{ChannelFormat::S714, 0x2D63F, 0xFFFE}}) {
            const ChannelLayout& lay = channelLayout(F.f);
            MultiBuffer in = silence(F.f, fs, n);
            for (int c = 0; c < lay.n; ++c) {
                fillNoise(in.ch[size_t(c)], 0.12, 100u + unsigned(c));
                std::vector<float> t(n);
                fillSine(t, fs, 150.0 + 97.0 * c, 0.5);  // un tono diverso per canale, forte: il limiter lavora
                for (size_t i = 0; i < n; ++i) in.ch[size_t(c)][i] += t[i];
            }
            Params p;  // catena di serie (tutti i moduli predefiniti), tetto -1 dBTP
            MultiBuffer out;
            std::string err;
            CHECK(renderMulti(in, p, out, err) && out.channels() == lay.n && out.frames() == n, "%s: render (%s)", lay.key, err.c_str());
            // tetto true peak collegato: nessun canale sopra il tetto
            MultiMeasure mm = measureMulti(out);
            double worst = -INFINITY;
            for (const auto& cs : mm.perChannel) worst = std::max(worst, cs.truePeakDb);
            CHECK(worst <= p.ceiling + 0.05, "%s: true peak di ogni canale sotto il tetto collegato (%.2f dBTP, tetto %.1f)", lay.key, worst, p.ceiling);
            for (int bits : {16, 24, 32}) {
                std::string path = tmp(std::string("render_") + lay.key + "_" + std::to_string(bits) + ".wav");
                MasterFileOptions o;
                o.bits = bits;
                o.dither = bits != 32;
                MultiBuffer written;
                CHECK(writeMasterFile(path, out, o, err, &written), "%s %d bit: scrittura (%s)", lay.key, bits, err.c_str());
                std::vector<unsigned char> d = readAll(path);
                int tag = d.size() > 22 ? d[20] | (d[21] << 8) : -1, nch = d.size() > 24 ? d[22] | (d[23] << 8) : -1;
                int wantTag = F.fmtTag == 0xFFFE ? 0xFFFE : (bits == 32 ? 3 : 1);
                CHECK(tag == wantTag && nch == lay.n, "%s %d bit: intestazione formato 0x%X, %d canali", lay.key, bits, tag, nch);
                if (F.fmtTag == 0xFFFE) CHECK(fileMask(path) == F.mask, "%s %d bit: maschera 0x%X (attesa 0x%X)", lay.key, bits, fileMask(path), F.mask);
                MultiBuffer back;
                WavInfo wi;
                CHECK(readWavMulti(path, back, err, &wi) && back.format == F.f && back.channels() == lay.n && back.frames() == n && wi.bits == bits,
                      "%s %d bit: riletto come %s, %d canali, %zu campioni", lay.key, bits, channelLayout(back.format).key, back.channels(), back.frames());
                if (back.channels() != lay.n || back.frames() != n) continue;
                // canale per canale: 32 bit identico; 16/24 entro dither TPDF (+-1 LSB) + arrotondamento
                const double lsb = bits == 16 ? 1.0 / 32768 : 1.0 / 8388608;
                // writeWav quantizza con x * 32767 (8388607) e la lettura divide per 32768 (8388608): si riporta la scala
                const double ks = bits == 16 ? 32768.0 / 32767.0 : bits == 24 ? 8388608.0 / 8388607.0 : 1.0;
                double maxErr = 0;
                bool same = true;
                for (int c = 0; c < lay.n; ++c)
                    for (size_t i = 0; i < n; ++i) {
                        double e = std::fabs(double(back.ch[size_t(c)][i]) * ks - double(out.ch[size_t(c)][i]));
                        maxErr = std::max(maxErr, e);
                        if (back.ch[size_t(c)][i] != out.ch[size_t(c)][i]) same = false;
                    }
                if (bits == 32) CHECK(same, "%s 32 bit: ogni canale identico al buffer del motore", lay.key);
                else CHECK(maxErr <= 2.0 * lsb, "%s %d bit: ogni canale entro %.2f LSB dal motore (dither TPDF)", lay.key, bits, maxErr / lsb);
                // dither per canale: rumore di quantizzazione non correlato fra i canali, ~0,5 LSB rms
                if (bits == 16 && lay.n > 1) {
                    std::vector<std::vector<double>> e(size_t(lay.n), std::vector<double>(n));
                    double rmsMin = 1e9, rmsMax = 0, corrMax = 0;
                    for (int c = 0; c < lay.n; ++c) {
                        double r = 0;
                        for (size_t i = 0; i < n; ++i) { e[size_t(c)][i] = (double(back.ch[size_t(c)][i]) * ks - double(out.ch[size_t(c)][i])) / lsb; r += e[size_t(c)][i] * e[size_t(c)][i]; }
                        r = std::sqrt(r / double(n));
                        rmsMin = std::min(rmsMin, r);
                        rmsMax = std::max(rmsMax, r);
                    }
                    for (int a = 0; a < lay.n; ++a)
                        for (int b = a + 1; b < lay.n; ++b) {
                            double sab = 0, saa = 0, sbb = 0;
                            for (size_t i = 0; i < n; ++i) { sab += e[size_t(a)][i] * e[size_t(b)][i]; saa += e[size_t(a)][i] * e[size_t(a)][i]; sbb += e[size_t(b)][i] * e[size_t(b)][i]; }
                            corrMax = std::max(corrMax, std::fabs(sab / std::sqrt(saa * sbb)));
                        }
                    CHECK(rmsMin > 0.4 && rmsMax < 0.6 && corrMax < 0.02, "%s 16 bit: dither TPDF per canale %.2f-%.2f LSB rms, correlazione max fra canali %.3f",
                          lay.key, rmsMin, rmsMax, corrMax);
                }
                // stereo: stessi byte di writeWav (percorso 1.5)
                if (F.f == ChannelFormat::Stereo) {
                    AudioBuffer a;
                    toStereo(out, a, err);
                    std::string p15 = tmp("render_stereo_15.wav");
                    writeWav(p15, a, bits, bits != 32, err);
                    CHECK(readAll(p15) == d, "stereo %d bit: file identico byte per byte a writeWav della 1.5", bits);
                    std::remove(p15.c_str());
                }
                std::remove(path.c_str());
            }
            // conversione di frequenza: ogni canale = convertitore stereo sul suo canale, allineato, stesso formato
            {
                std::string path = tmp(std::string("render_") + lay.key + "_44k.wav");
                MasterFileOptions o;
                o.bits = 32;
                o.dither = false;
                o.sampleRate = 44100;
                MultiBuffer written, back;
                CHECK(writeMasterFile(path, out, o, err, &written) && readWavMulti(path, back, err), "%s 44,1 kHz: scrittura e rilettura (%s)", lay.key, err.c_str());
                bool ok = back.sampleRate == 44100 && back.format == F.f && back.channels() == lay.n && back.ch == written.ch;
                for (int c = 0; ok && c < lay.n; ++c) {
                    AudioBuffer one, rs;
                    one.sampleRate = fs;
                    one.l = out.ch[size_t(c)];
                    one.r = out.ch[size_t(c)];
                    resample(one, 44100, rs, err);
                    ok = rs.l == back.ch[size_t(c)];
                }
                CHECK(ok, "%s 44,1 kHz: %d canali, ognuno identico alla conversione del suo canale (nessuno perso, scambiato o duplicato)", lay.key, back.channels());
                if (F.f == ChannelFormat::Stereo) {
                    AudioBuffer a, rs;
                    toStereo(out, a, err);
                    resample(a, 44100, rs, err);
                    std::string p15 = tmp("render_stereo_15_44k.wav");
                    MasterFileOptions o16 = o;
                    o16.bits = 16;
                    o16.dither = true;
                    o16.noiseShaping = true;
                    writeMasterFile(path, out, o16, err);
                    writeWav(p15, rs, 16, true, err, true);
                    CHECK(readAll(p15) == readAll(path), "stereo 44,1 kHz 16 bit con noise shaping: identico all'export della 1.5");
                    std::remove(p15.c_str());
                }
                std::remove(path.c_str());
            }
        }
        // mono resta mono anche dal file: 1 canale, formato PCM semplice
        // rifiuti chiari anche nel render
        std::string err;
        MultiBuffer h = silence(ChannelFormat::Hexa, fs, 1000), o;
        CHECK(!renderMulti(h, Params(), o, err) && err.find("ring") != std::string::npos, "render hexa rifiutato: %s", err.c_str());
        CHECK(!writeMasterFile(tmp("x_hexa.wav"), h, MasterFileOptions(), err) && err.find("ring") != std::string::npos, "scrittura hexa rifiutata");
        MultiBuffer oc = silence(ChannelFormat::Octo, fs, 1000);
        CHECK(!renderMulti(oc, Params(), o, err) && err.find("octo") != std::string::npos, "render octo rifiutato: %s", err.c_str());
        MultiBuffer fo = silence(ChannelFormat::Foa, fs, 1000);
        CHECK(!renderMulti(fo, Params(), o, err) && err.find("Ambisonics") != std::string::npos, "render FOA rifiutato: %s", err.c_str());
        CHECK(!writeMasterFile(tmp("x_foa.wav"), fo, MasterFileOptions(), err) && err.find("Ambisonics") != std::string::npos, "scrittura FOA rifiutata");
        MultiBuffer h3 = silence(ChannelFormat::Hoa3, fs, 100);
        CHECK(!renderMulti(h3, Params(), o, err) && !err.empty(), "render HOA3 (16 canali) rifiutato: %s", err.c_str());
        MultiBuffer bad = silence(ChannelFormat::S51, fs, 100);
        bad.ch.pop_back();
        CHECK(!renderMulti(bad, Params(), o, err) && !writeMasterFile(tmp("x_bad.wav"), bad, MasterFileOptions(), err), "5.1 con 5 canali rifiutato: %s", err.c_str());
        MultiBuffer s51 = silence(ChannelFormat::S51, fs, 100);
        CHECK(!writeMasterFile(tmp("x.aiff"), s51, MasterFileOptions(), err) && err.find("WAV") != std::string::npos, "uscita .aiff rifiutata: %s", err.c_str());
        MasterFileOptions b20;
        b20.bits = 20;
        CHECK(!writeMasterFile(tmp("x20.wav"), s51, b20, err), "20 bit rifiutati: %s", err.c_str());
        CHECK(isWavOutputPath("/a/b.WAV") && isWavOutputPath("c.wave") && !isWavOutputPath("/a.wav/b") && !isWavOutputPath("x.flac"), "nomi .wav");
    }

    std::printf("\n%s: %d prove, %d fallite\n", failures ? "FALLITO" : "PASS", checks, failures);
    return failures ? 1 : 0;
}
