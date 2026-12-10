// FCP PRECISION - processori della catena: EQ, compressore multibanda, immagine stereo, limitatore true peak.
// Tutti senza allocazioni in process(): utilizzabili nel thread audio di un plugin.
#pragma once
#include <complex>
#include <vector>

#include "precision/Dsp.h"
#include "precision/Params.h"
#include "precision/TruePeak.h"

namespace precision {

// Banda di EQ dinamico (come i Pro-Q): filtro con guadagno statico piu' una parte dinamica.
// Il rivelatore ascolta la banda (passa-banda alla frequenza della campana, passa-basso/passa-alto per le mensole):
// quando il suo livello supera la soglia il guadagno si sposta verso l'escursione "range"
// (negativa = attenua quando la banda e' forte, positiva = esalta), 1 dB ogni 2 dB oltre la soglia, al massimo range.
// I coefficienti si ricalcolano ogni 16 campioni, solo se il guadagno e' cambiato.
class DynBand {
public:
    enum Type { LowShelf, Peak, HighShelf };
    void set(double fs, Type t, double f, double q, double gainDb, double rangeDb, double thrDb, double attCoef, double relCoef) {
        bool moved = fs != fs_ || t != t_ || f != f_ || q != q_;
        fs_ = fs; t_ = t; f_ = f; q_ = q; g_ = gainDb; range_ = rangeDb; thr_ = thrDb; att_ = attCoef; rel_ = relCoef;
        if (moved || range_ == 0) {
            if (t_ == Peak) det_.setBandpass(fs_, f_, q_);
            else if (t_ == LowShelf) det_.setLowpass(fs_, f_, M_SQRT1_2);
            else det_.setHighpass(fs_, f_, M_SQRT1_2);
        }
        if (range_ == 0) { dyn_ = 0; env_ = 0; }
        coefs(g_ + dyn_);
    }
    void reset() { for (auto& b : flt_) b.reset(); det_.reset(); env_ = 0; dyn_ = 0; cnt_ = 0; coefs(g_); }
    // n canali (1 o 2) con lo stesso guadagno; det: segnale ascoltato dal rivelatore
    inline void process(double* x, int n, double det) {
        if (range_ != 0) {
            double d = det_.process(det), a = d * d;
            env_ = a + (a > env_ ? att_ : rel_) * (env_ - a);
            if (++cnt_ >= 16) {
                cnt_ = 0;
                double over = std::max(0.0, 10.0 * std::log10(env_ + 1e-20) - thr_);
                double t = range_ < 0 ? std::max(range_, -0.5 * over) : std::min(range_, 0.5 * over);
                if (std::fabs(t - dyn_) > 0.02) { dyn_ = t; coefs(g_ + dyn_); }
            }
        }
        for (int c = 0; c < n; ++c) x[c] = flt_[c].process(x[c]);
    }
    double dynDb() const { return dyn_; }
    std::complex<double> response(double f) const { return flt_[0].response(fs_, f); }

private:
    void coefs(double db) {
        double f = clampd(f_, 10.0, 0.45 * fs_);
        if (t_ == Peak) flt_[0].setPeak(fs_, f, q_, db);
        else if (t_ == LowShelf) flt_[0].setLowShelf(fs_, f, M_SQRT1_2, db);
        else flt_[0].setHighShelf(fs_, f, M_SQRT1_2, db);
        flt_[1].copyCoefs(flt_[0]);
    }
    Type t_ = Peak;
    double fs_ = 0, f_ = 1000, q_ = 0.7, g_ = 0, range_ = 0, thr_ = -30, att_ = 0, rel_ = 0, env_ = 0, dyn_ = 0;
    int cnt_ = 0;
    Biquad flt_[2], det_;
};

class Equalizer {
public:
    void prepare(double fs) { fs_ = fs; reset(); }
    void update(const Params& p);
    void reset();
    inline void process(double& l, double& r) {
        if (!on_) return;
        if (hpfOn_) {
            l = hpfB_[0].process(hpfA_[0].process(l));
            r = hpfB_[1].process(hpfA_[1].process(r));
        }
        double x[2] = {l, r};
        for (auto* b : {&ls_, &p1_, &p2_, &hs_}) b->process(x, 2, 0.5 * (x[0] + x[1]));  // rivelatore collegato (Mid)
        l = x[0];
        r = x[1];
    }
    std::complex<double> response(double f) const;  // per il grafico dell'interfaccia
    void dynDb(double* out) const { out[0] = ls_.dynDb(); out[1] = p1_.dynDb(); out[2] = p2_.dynDb(); out[3] = hs_.dynDb(); }

private:
    double fs_ = 48000;
    bool on_ = true, hpfOn_ = false;
    Biquad hpfA_[2], hpfB_[2];
    DynBand ls_, p1_, p2_, hs_;
};

// EQ stereo prima dell'EQ: modalita' M/S (A = Mid (L+R)/2, B = Side (L-R)/2) oppure L/R (A = sinistro, B = destro).
// A: mensola bassa, campana, mensola alta. B: taglio bassi (Butterworth 4° ordine, bassMono), campana, mensola alta.
// Ogni banda puo' essere dinamica. Poi di nuovo L/R.
class MidSideEq {
public:
    void prepare(double fs) { fs_ = fs; reset(); }
    void update(const Params& p);
    void reset() {
        sHpA_.reset(); sHpB_.reset();
        for (auto* b : {&mLs_, &mPk_, &mHs_, &sPk_, &sHs_}) b->reset();
    }
    inline void process(double& l, double& r) {
        if (!on_) return;
        double a = lr_ ? l : 0.5 * (l + r), b = lr_ ? r : 0.5 * (l - r);
        for (auto* k : {&mLs_, &mPk_, &mHs_}) k->process(&a, 1, a);
        if (cutOn_) b = sHpB_.process(sHpA_.process(b));
        for (auto* k : {&sPk_, &sHs_}) k->process(&b, 1, b);
        if (lr_) { l = a; r = b; }
        else { l = a + b; r = a - b; }
    }
    std::complex<double> midResponse(double f) const { return mLs_.response(f) * mPk_.response(f) * mHs_.response(f); }
    std::complex<double> sideResponse(double f) const {
        std::complex<double> h = sPk_.response(f) * sHs_.response(f);
        if (cutOn_) h *= sHpA_.response(fs_, f) * sHpB_.response(fs_, f);
        return h;
    }
    void dynDb(double* out) const {
        out[0] = mLs_.dynDb(); out[1] = mPk_.dynDb(); out[2] = mHs_.dynDb(); out[3] = sPk_.dynDb(); out[4] = sHs_.dynDb();
    }

private:
    double fs_ = 48000;
    bool on_ = true, cutOn_ = false, lr_ = false;
    Biquad sHpA_, sHpB_;
    DynBand mLs_, mPk_, mHs_, sPk_, sHs_;
};

// 1.5: ginocchio regolabile (compKnee), escursione massima (range: la riduzione non supera mai questi dB) ed espansione
// verso il basso: sotto la soglia il livello scende di (rapporto - 1) dB per ogni dB sotto, fino a range.
// Nell'espansione l'attacco e' l'apertura (il guadagno che risale) e il rilascio la chiusura.
struct BandCompressor {
    double thr = -18, ratio = 1.5, knee = 6, range = 30, att = 0, rel = 0, makeup = 1, env[2] = {0, 0};
    bool expand = false;
    void set(double fs, double thresholdDb, double r, double attackMs, double releaseMs, double makeupDb,
             double kneeDb = 6, double rangeDb = 30, bool exp = false) {
        thr = thresholdDb; ratio = r; att = timeCoef(attackMs, fs); rel = timeCoef(releaseMs, fs); makeup = dbToLin(makeupDb);
        knee = kneeDb; range = rangeDb; expand = exp;
    }
    inline double gain(int c, double peak) {
        double over = linToDb(peak) - thr, gr;
        if (!expand) {
            double slope = 1.0 - 1.0 / ratio;
            if (2 * over <= -knee) gr = 0;
            else if (2 * over >= knee) gr = slope * over;
            else { double t = over + knee / 2; gr = slope * t * t / (2 * knee); }
        } else {
            double slope = ratio - 1.0;
            if (2 * over >= knee) gr = 0;
            else if (2 * over <= -knee) gr = -slope * over;
            else { double t = knee / 2 - over; gr = slope * t * t / (2 * knee); }
        }
        gr = std::min(gr, range);
        double& e = env[c];
        double k = (gr > e) != expand ? att : rel;
        e = gr + k * (e - gr);
        return makeup * dbToLin(-e);
    }
    double grDb() const { return std::max(env[0], env[1]); }
};

// Compressore a 3 bande (incroci Linkwitz-Riley) oppure a banda singola (compMode = 1: usa i comandi della banda
// centrale su tutto il segnale). Collegamento stereo compLink: 100 % = sinistro e destro con lo stesso guadagno,
// 0 % = ogni canale per conto suo.
// 1.5: il rivelatore e' un RMS (media dei quadrati con costante di tempo di almeno un periodo della banda) riportato
// al picco di un seno (+3 dB): stesse soglie di prima su un seno, ma il guadagno non ondeggia dentro il ciclo dei bassi.
class MultibandCompressor {
public:
    void prepare(double fs) { fs_ = fs; reset(); }
    void update(const Params& p);
    void reset() { xo_.reset(); for (auto& b : band_) b.env[0] = b.env[1] = 0; for (auto& m : ms_) m[0] = m[1] = 0; }
    // quadrato del valore ascoltato dal canale c (collegamento stereo sui quadrati)
    inline double det2(double a, double b, int c) const {
        double a2 = a * a, b2 = b * b, m = std::max(a2, b2), own = c ? b2 : a2;
        return link_ * m + (1 - link_) * own;
    }
    // media dei quadrati della banda k, canale c -> livello equivalente di picco (lineare)
    inline double rms(int k, int c, double x2) {
        double& m = ms_[k][c];
        m = x2 + rmsK_[k] * (m - x2);
        return std::sqrt(2 * m);
    }
    inline void process(double& l, double& r) {
        if (!on_) return;
        if (single_) {
            BandCompressor& B = band_[1];
            double gl = B.gain(0, rms(1, 0, det2(l, r, 0))), gr = B.gain(1, rms(1, 1, det2(l, r, 1)));
            l *= gl;
            r *= gr;
            return;
        }
        double lo[2], mi[2], hi[2];
        xo_.split(0, l, lo[0], mi[0], hi[0]);
        xo_.split(1, r, lo[1], mi[1], hi[1]);
        double g[3][2];
        for (int c = 0; c < 2; ++c) {
            g[0][c] = band_[0].gain(c, rms(0, c, det2(lo[0], lo[1], c)));
            g[1][c] = band_[1].gain(c, rms(1, c, det2(mi[0], mi[1], c)));
            g[2][c] = band_[2].gain(c, rms(2, c, det2(hi[0], hi[1], c)));
        }
        l = lo[0] * g[0][0] + mi[0] * g[1][0] + hi[0] * g[2][0];
        r = lo[1] * g[0][1] + mi[1] * g[1][1] + hi[1] * g[2][1];
    }
    double gainReductionDb(int b) const { return on_ && (!single_ || b == 1) ? band_[b].grDb() : 0; }

private:
    double fs_ = 48000, link_ = 1;
    double ms_[3][2] = {{0, 0}, {0, 0}, {0, 0}}, rmsK_[3] = {0, 0, 0};
    bool on_ = true, single_ = false;
    Crossover3 xo_;
    BandCompressor band_[3];
};

// Immagine stereo: larghezza globale e su 3 bande. 1.5: trim d'ingresso e d'uscita, "shuffle" da console: mensola bassa
// sul Side (stSpace dB sotto stShuffleFreq), allarga o stringe solo i bassi. Mid e Side passano per lo stesso crossover (stessa fase),
// solo le bande del Side vengono scalate: con tutte le larghezze a 1 il suono resta identico.
class StereoWidth {
public:
    void prepare(double fs) { fs_ = fs; inTrim_.setTime(20, fs); outTrim_.setTime(20, fs); reset(); }
    void update(const Params& p);
    void reset() { xo_.reset(); shuffle_.reset(); inTrim_.snap(); outTrim_.snap(); }
    inline void process(double& l, double& r) {
        if (!on_) return;
        const double ti = inTrim_.next(), to = outTrim_.next();
        l *= ti; r *= ti;
        double m = 0.5 * (l + r), s = 0.5 * (l - r);
        if (shuffleOn_) s = shuffle_.process(s);  // 1.5: "shuffle" = mensola bassa sul Side
        if (bands_) {
            double sl, sm, sh, ml, mm, mh;
            xo_.split(0, s, sl, sm, sh);
            xo_.split(1, m, ml, mm, mh);
            s = sl * wl_ + sm * wm_ + sh * wh_;
            m = ml + mm + mh;
        }
        s *= width_;
        l = (m + s) * to;
        r = (m - s) * to;
    }

private:
    double fs_ = 48000, width_ = 1, wl_ = 1, wm_ = 1, wh_ = 1;
    Smoothed inTrim_, outTrim_;
    bool on_ = true, bands_ = false, shuffleOn_ = false;
    Crossover3 xo_;
    Biquad shuffle_;
};

// Funzioni di saturazione con anti-aliasing a primitiva (ADAA del primo ordine): niente aliasing udibile
// senza sovracampionare. f(x) = tanh(x + b) - tanh(b), con b = 0 (nastro, simmetrica) o b > 0 (valvola, armoniche pari).
struct AdaaTanh {
    double b = 0, tb = 0, x1 = 0, F1 = 0;
    static inline double lncosh(double x) { double a = std::fabs(x); return a + std::log1p(std::exp(-2 * a)) - 0.6931471805599453; }
    inline double F(double x) const { return lncosh(x + b) - tb * x; }
    void setBias(double bias) { b = bias; tb = std::tanh(b); x1 = 0; F1 = F(0); }
    void reset() { x1 = 0; F1 = F(0); }
    inline double process(double x) {
        double Fx = F(x), d = x - x1, y;
        if (std::fabs(d) < 1e-6) { double xm = 0.5 * (x + x1); y = std::tanh(xm + b) - tb; }
        else y = (Fx - F1) / d;
        x1 = x; F1 = Fx;
        return y;
    }
};

// Saturazione da master, livello compensato (stessa resa a basso livello), mix parallelo. Cinque caratteri:
//  0 nastro: enfasi delle alte prima della curva e de-enfasi dopo (le alte saturano e si comprimono per prime,
//    come sul nastro), head bump sui bassi, leggera perdita di alte;
//  1 valvola: curva asimmetrica (armoniche pari), continua tolta;
//  2 trasformatore: satura soprattutto i bassi (ferro), con un filo di estensione sotto i 40 Hz;
//  3 console (1.5): curva simmetrica dolce (dispari, poche), un filo di brillantezza sopra gli 8 kHz;
//  4 pentodo (1.5): aggressivo, +6 dB di spinta e forte asimmetria (pari e dispari), continua tolta.
// 1.5: la curva gira sovracampionata 4x (FIR a fase lineare, latenza fissa di 16 campioni anche da spenta: niente
// aliasing e nessuna perdita di alte); il ramo asciutto e la banda tenuta dal focus passano per lo stesso ritardo.
// Come i saturatori analogici moderni: Punish (+12 dB di drive), filtri solo sul ramo saturato (taglio bassi
// 12 dB/ott con "thump" = risonanza sul taglio, tono a inclinazione intorno a 800 Hz, taglio alti 12 o 24 dB/ott),
// uscita, compensazione automatica (satAuto = 0: niente compensazione del drive), focus: con un incrocio
// Linkwitz-Riley a satFocusFreq satura solo i bassi (1, "tieni gli alti") o solo gli alti (2, "tieni i bassi");
// la banda tenuta passa pulita e il ramo asciutto del mix e' la somma delle due bande (stessa fase).
// Drive, mix e uscita cambiano senza scalini.
class Saturation {
public:
    static constexpr int latency() { return Oversampler4::kTaps; }
    void prepare(double fs) {
        fs_ = fs; type_ = -1;
        for (auto* g : {&drive_, &mix_, &out_}) g->setTime(20, fs * (g == &drive_ ? Oversampler4::M : 1));
        reset();
    }
    void update(const Params& p);
    void reset() {
        for (int c = 0; c < 2; ++c) {
            dc_[c].reset(); pre_[c].reset(); de_[c].reset(); bump_[c].reset(); air_[c].reset(); ext_[c].reset(); lo_[c] = 0;
            lc_[c].reset(); tl_[c].reset(); th_[c].reset(); hc1_[c].reset(); hc2_[c].reset(); fLo_[c].reset(); fHi_[c].reset();
        }
        os_.reset(); dry_.reset(); keep_.reset();
        drive_.snap(); mix_.snap(); out_.snap();
    }
    inline void process(double& l, double& r) {
        if (!on_) { l = os_.delay(0, l); r = os_.delay(1, r); return; }
        double x[2] = {l, r};
        const double mx = mix_.next(), og = out_.next();
        for (int c = 0; c < 2; ++c) {
            double in = x[c], src = in, keep = 0, dry = in;
            if (focus_) {
                double lo = fLo_[c].process(in), hi = fHi_[c].process(in);
                dry = lo + hi;
                src = focus_ == 1 ? lo : hi;
                keep = keep_.process(c, focus_ == 1 ? hi : lo);
            }
            dry = dry_.process(c, dry);
            double y = shape(c, src);
            if (lcOn_) y = lc_[c].process(y);
            if (toneOn_) y = th_[c].process(tl_[c].process(y));
            if (hcOn_) { y = hc1_[c].process(y); if (steep_) y = hc2_[c].process(y); }
            y += keep;
            x[c] = (dry + mx * (y - dry)) * og;
        }
        l = x[0];
        r = x[1];
    }

private:
    // curva (al tasso 4x): tanh(x d + b) - tanh(b), normalizzata a pendenza 1 nell'origine; con satAuto anche il
    // drive e' compensato (stesso livello a basso livello), senza satAuto il drive alza il livello
    inline double curve(double v, double d) const {
        double y = (std::tanh(v * d + bias_) - tb_) * norm_;
        return autoGain_ ? y / d : y;
    }
    inline double shape(int c, double in) {
        switch (type_) {
            case 0: {
                double u = pre_[c].process(in);
                double y = os_.process(c, u, [&](double v) { return curve(v, drive_.next() * dScale_); });
                return air_[c].process(bump_[c].process(de_[c].process(y)));
            }
            case 1: case 4:
                return dc_[c].process(os_.process(c, in, [&](double v) { return curve(v, drive_.next() * dScale_); }));
            case 3:
                return air_[c].process(os_.process(c, in, [&](double v) { return curve(v, drive_.next() * dScale_); }));
            default:
                return ext_[c].process(os_.process(c, in, [&](double v) {
                    double d = drive_.next() * dScale_, dl = d * kLoBoost;
                    lo_[c] += loK_ * (v - lo_[c]);  // passa-basso a un polo: la parte che "entra nel ferro"
                    double hi = v - lo_[c];
                    double low = std::tanh(lo_[c] * dl) / dl;  // i bassi saturano 6 dB prima, guadagno 1
                    return curve(hi + low, d);
                }));
        }
    }
    static constexpr double kLoBoost = 1.9952623149688795;  // +6 dB nei bassi del trasformatore
    double fs_ = 48000, loK_ = 0.02, bias_ = 0, tb_ = 0, norm_ = 1, dScale_ = 1;
    Smoothed drive_, mix_, out_;
    bool on_ = false, lcOn_ = false, toneOn_ = false, hcOn_ = false, steep_ = false, autoGain_ = true;
    int type_ = -1, focus_ = 0;
    Biquad dc_[2], pre_[2], de_[2], bump_[2], air_[2], ext_[2];
    Biquad lc_[2], tl_[2], th_[2], hc1_[2], hc2_[2];
    LR4 fLo_[2], fHi_[2];
    double lo_[2] = {0, 0};
    Oversampler4 os_;
    FixedDelay<Oversampler4::kTaps> dry_, keep_;
};

// Compressore da bus ("glue", stile VCA da console): rivelatore di picco collegato sui due canali, con passa-alto
// (i bassi non fanno pompare), ginocchio morbido di 4 dB. Rilascio automatico a due tempi: un inviluppo veloce
// (100 ms) e uno lento (1,2 s) che lo segue con attacco lento: sui colpi isolati torna in fretta, sulle parti dense
// resta fermo e non pompa. Mix parallelo e guadagno d'uscita.
// 1.5 glueOs (2x/4x): il rivelatore lavora su sotto-campioni interpolati (Hermite cubica tra i campioni) e il guadagno
// applicato e' la media dei guadagni dei sotto-campioni: vede i picchi tra i campioni e smussa la modulazione del
// guadagno (meno aliasing con attacchi rapidi). Il rivelatore e' in ritardo di un campione; nessuna latenza in piu'.
class GlueCompressor {
public:
    void prepare(double fs) { fs_ = fs; update(Params()); reset(); }
    void update(const Params& p);
    void reset() { gF_ = gS_ = gr_ = 0; for (auto& h : hp_) h.reset(); for (auto& h : hist_) h[0] = h[1] = h[2] = 0; }
    inline void process(double& l, double& r) {
        if (!on_) { gr_ = 0; return; }
        double dl = hpOn_ ? hp_[0].process(l) : l, dr = hpOn_ ? hp_[1].process(r) : r;
        double k;
        if (os_ <= 1) {
            k = dbToLin(step(std::max(std::fabs(dl), std::fabs(dr))));
        } else {
            // sotto-campioni tra x[n-2] e x[n-1] (Hermite su x[n-3..n])
            double sum = 0;
            for (int j = 1; j <= os_; ++j) {
                double t = double(j) / os_;
                double a = hermite(hist_[0], dl, t), b = hermite(hist_[1], dr, t);
                sum += dbToLin(step(std::max(std::fabs(a), std::fabs(b))));
            }
            k = sum / os_;
            for (int c = 0; c < 2; ++c) { double* h = hist_[c]; h[0] = h[1]; h[1] = h[2]; h[2] = c ? dr : dl; }
        }
        k *= makeup_;
        l = l + mix_ * (l * k - l);
        r = r + mix_ * (r * k - r);
    }
    double grDb() const { return -gr_; }

private:
    static constexpr double kKnee = 4.0;
    static inline double hermite(const double* h, double x3, double t) {
        double x0 = h[0], x1 = h[1], x2 = h[2];
        double c1 = 0.5 * (x2 - x0), c2 = x0 - 2.5 * x1 + 2 * x2 - 0.5 * x3, c3 = 0.5 * (x3 - x0) + 1.5 * (x1 - x2);
        return ((c3 * t + c2) * t + c1) * t + x1;
    }
    // un passo del rivelatore: livello di picco -> riduzione in dB (<= 0)
    inline double step(double pk) {
        double lev = linToDb(pk);
        double over = lev - thr_, t;  // riduzione voluta (dB, <= 0)
        if (over <= -0.5 * kKnee) t = 0;
        else if (over < 0.5 * kKnee) { double z = over + 0.5 * kKnee; t = slope_ * z * z / (2 * kKnee); }
        else t = slope_ * over;
        // inviluppo veloce: attacco, rilascio (fisso o 100 ms in automatico)
        gF_ = t < gF_ ? t + att_ * (gF_ - t) : t + relF_ * (gF_ - t);
        double g = gF_;
        if (auto_) {  // inviluppo lento: segue il veloce con attacco di 400 ms e rilascio di 1,2 s
            gS_ = gF_ < gS_ ? gF_ + slowA_ * (gS_ - gF_) : gF_ + slowR_ * (gS_ - gF_);
            g = std::min(gF_, gS_);
        }
        gr_ = g;
        return g;
    }
    double fs_ = 48000, thr_ = -12, slope_ = -0.5, att_ = 0, relF_ = 0, slowA_ = 0, slowR_ = 0, mix_ = 1, makeup_ = 1;
    double gF_ = 0, gS_ = 0, gr_ = 0;
    double hist_[2][3] = {{0, 0, 0}, {0, 0, 0}};
    int os_ = 1;
    bool on_ = false, auto_ = true, hpOn_ = true;
    Biquad hp_[2];
};

// Clipper morbido prima del limitatore: tanh con ADAA sopra la soglia, lineare sotto (ginocchio morbido)
class Clipper {
public:
    // 1.3: clipper da mastering. Lineare sotto il ginocchio, curva morbida fino a un tetto esatto (la soglia),
    // sovracampionato 4x o 8x (FIR polifase a fase lineare). Carattere "Analog": armoniche pari solo vicino al tetto.
    // Latenza costante kTaps campioni, anche da spento (passa da una linea di ritardo).
    static constexpr int kTaps = 16;
    void prepare(double fs);
    void update(const Params& p);
    void reset();
    int latency() const { return kTaps; }
    // 1.5: guadagno d'ingresso (clipGain) contro il tetto, uscita (clipOut), misure: riduzione, over L/R, picchi in/out
    inline void process(double& l, double& r) {
        if (!on_) {
            double dl = dly_[0][size_t(dp_)], dr = dly_[1][size_t(dp_)];
            dly_[0][size_t(dp_)] = l; dly_[1][size_t(dp_)] = r;
            if (++dp_ == kTaps) dp_ = 0;
            l = dl; r = dr;
            return;
        }
        const double dv = drive_.next(), og = out_.next();
        l *= dv;
        r *= dv;
        double al = std::fabs(l), ar = std::fabs(r), pk = std::max(al, ar);
        inPk_ = pk > inPk_ ? pk : pk + mRel_ * (inPk_ - pk);
        if (al > thr_) overL_ = overHold_;
        else if (overL_ > 0) --overL_;
        if (ar > thr_) overR_ = overHold_;
        else if (overR_ > 0) --overR_;
        l = run(0, l) * og;
        r = run(1, r) * og;
        double po = std::max(std::fabs(l), std::fabs(r));
        outPk_ = po > outPk_ ? po : po + mRel_ * (outPk_ - po);
    }
    double grDb() const { return on_ ? std::max(0.0, linToDb(inPk_) - linToDb(thr_)) : 0.0; }
    bool over(int c) const { return on_ && (c ? overR_ : overL_) > 0; }
    double inPeakDb() const { return on_ ? std::max(-120.0, linToDb(inPk_)) : -120.0; }
    double outPeakDb() const { return on_ ? std::max(-120.0, linToDb(outPk_)) : -120.0; }

private:
    struct Ch {
        double in[2 * (kTaps + 1)] = {};
        int ip = 0;
        std::vector<double> os;  // ultimi N campioni sovracampionati (anello doppio)
        int op = 0;
        double dcx = 0, dcy = 0;
    };
    double fs_ = 48000, thr_ = 1, inv_ = 1, k_ = 0.2, asym_ = 0, dcR_ = 0.9995;
    // 1.5: misure (picchi con rilascio di 300 ms; un over resta acceso 200 ms per farsi vedere)
    Smoothed drive_, out_;
    double inPk_ = 0, outPk_ = 0, mRel_ = 0;
    int overL_ = 0, overR_ = 0, overHold_ = 9600;
    bool on_ = false;
    int M_ = 8, N_ = 129, type_ = 0;
    std::vector<double> h_;  // prototipo passa-basso, N_ prese, guadagno 1 in continua
    Ch ch_[2];
    std::vector<double> dly_[2];
    int dp_ = 0;
    void design(int M);
    inline double shape(double u) const {
        // carattere analogico: la semionda positiva entra prima in saturazione (ginocchio piu' largo) -> armoniche pari,
        // ma il tetto resta 1 su entrambe le semionde
        double a = std::fabs(u), s = u < 0 ? -1.0 : 1.0, k = u > 0 ? std::min(0.5, k_ + asym_) : k_;
        if (a <= 1 - k) return u;
        if (a >= 1 + k) return s;
        double d = a - (1 - k);
        return s * (a - d * d / (4 * k));  // ginocchio quadratico: continuo con la sua pendenza
    }
    inline double run(int c, double x) {
        Ch& h = ch_[c];
        const int T = kTaps + 1;
        h.ip = h.ip == 0 ? T - 1 : h.ip - 1;
        h.in[h.ip] = h.in[h.ip + T] = x;
        const double* xi = h.in + h.ip;
        for (int p = 0; p < M_; ++p) {
            double acc = 0;
            for (int j = 0; p + j * M_ < N_; ++j) acc += h_[size_t(p + j * M_)] * xi[j];
            double v = shape(acc * M_ * inv_) * thr_;
            h.op = h.op == 0 ? N_ - 1 : h.op - 1;
            h.os[size_t(h.op)] = h.os[size_t(h.op + N_)] = v;
            if (p == 0) {  // decimazione: l'uscita usa il campione di fase 0 piu' recente
                const double* vo = h.os.data() + h.op;
                double y = 0;
                for (int k = 0; k < N_; ++k) y += h_[size_t(k)] * vo[k];
                h.dcy = asym_ > 0 ? y - h.dcx + dcR_ * h.dcy : y;  // via la continua dell'asimmetria
                h.dcx = y;
            }
        }
        return h.dcy;
    }
};

// Modellatore di transienti: inviluppo veloce contro inviluppo lento (rivelatore collegato).
// Attacco > 0 esalta l'inizio dei colpi, < 0 lo ammorbidisce; sustain > 0 allunga le code, < 0 le asciuga.
// 1.5: pump agisce sulla parte centrale, subito dopo l'attacco (inviluppo a rilascio medio contro quello veloce);
// speed scala tutte le costanti di tempo (50 = come prima, 0 = 4 volte piu' lente, 100 = 4 volte piu' rapide);
// clip: curva morbida con tetto esatto a 0 dBFS (ginocchio da -0,9 dBFS) sull'uscita, sovracampionata 4x (latenza fissa
// di 16 campioni anche da spento); mix parallelo senza scalini.
// Per il grafico tiene un anello degli ultimi ~2,5 s in kScopeCols colonne: picco prima, picco dopo (lineari)
// e guadagno medio in dB.
class TransientShaper {
public:
    static constexpr int kScopeCols = 128;
    static constexpr int latency() { return Oversampler4::kTaps; }
    void prepare(double fs) {
        fs_ = fs;
        mix_.setTime(20, fs);
        colLen_ = std::max(1, int(std::lround(2.5 * fs / kScopeCols)));
        update(Params());
        reset();
    }
    void update(const Params& p);
    void reset() {
        eF_ = eS_ = eR_ = eM_ = 0; g_ = 1; gNow_ = 0;
        os_.reset();
        mix_.snap();
        for (auto& c : scope_) std::fill(std::begin(c), std::end(c), 0.0f);
        sPos_ = sCnt_ = 0; sPre_ = sPost_ = sDb_ = 0;
    }
    inline void process(double& l, double& r) {
        if (!on_) { l = os_.delay(0, l); r = os_.delay(1, r); return; }
        double x = std::max(std::fabs(l), std::fabs(r)), x2 = x * x;
        eF_ = x2 + (x2 > eF_ ? aF_ : rF_) * (eF_ - x2);
        eS_ = x2 + (x2 > eS_ ? aS_ : rF_) * (eS_ - x2);
        eR_ = x2 + (x2 > eR_ ? aF_ : rS_) * (eR_ - x2);
        double lf = 10 * std::log10(eF_ + 1e-20), ls = 10 * std::log10(eS_ + 1e-20), lr = 10 * std::log10(eR_ + 1e-20);
        double db = att_ * std::max(0.0, lf - ls) + sus_ * std::max(0.0, lr - lf);
        if (pump_ != 0) {
            eM_ = x2 + (x2 > eM_ ? aF_ : rM_) * (eM_ - x2);
            db += pump_ * std::max(0.0, 10 * std::log10(eM_ + 1e-20) - lf);
        }
        db = clampd(db, -12.0, 12.0);
        double tg = dbToLin(db);
        g_ = tg + sm_ * (g_ - tg);
        double g = 1.0 + mix_.next() * (g_ - 1.0);
        double yl = l * g, yr = r * g;
        if (clip_) {
            yl = os_.process(0, yl, [](double u) { return softClip(u); });
            yr = os_.process(1, yr, [](double u) { return softClip(u); });
        } else { yl = os_.delay(0, yl); yr = os_.delay(1, yr); }
        gNow_ = linToDb(g);
        // anello del grafico
        sPre_ = std::max(sPre_, x);
        sPost_ = std::max(sPost_, std::max(std::fabs(yl), std::fabs(yr)));
        sDb_ += gNow_;
        if (++sCnt_ >= colLen_) {
            scope_[0][sPos_] = float(sPre_); scope_[1][sPos_] = float(sPost_); scope_[2][sPos_] = float(sDb_ / sCnt_);
            if (++sPos_ == kScopeCols) sPos_ = 0;
            sCnt_ = 0; sPre_ = sPost_ = sDb_ = 0;
        }
        l = yl;
        r = yr;
    }
    double gainDb() const { return on_ ? gNow_ : 0.0; }
    // 3 x kScopeCols valori, dal piu' vecchio: picchi prima, picchi dopo, guadagno dB
    void scope(float* out) const {
        for (int k = 0; k < 3; ++k)
            for (int i = 0; i < kScopeCols; ++i) out[k * kScopeCols + i] = on_ ? scope_[k][(sPos_ + i) % kScopeCols] : 0.0f;
    }

private:
    static inline double softClip(double x) {
        const double k = 0.1;  // ginocchio quadratico da 1 - k a 1 + k: tetto esatto a 1, pendenza continua
        double a = std::fabs(x), s = x < 0 ? -1.0 : 1.0;
        if (a <= 1 - k) return x;
        if (a >= 1 + k) return s;
        double d = a - (1 - k);
        return s * (a - d * d / (4 * k));
    }
    Smoothed mix_;
    Oversampler4 os_;
    double fs_ = 48000, att_ = 0, sus_ = 0, pump_ = 0, eF_ = 0, eS_ = 0, eR_ = 0, eM_ = 0, g_ = 1, gNow_ = 0;
    double aF_ = 0, aS_ = 0, rF_ = 0, rS_ = 0, rM_ = 0, sm_ = 0;
    bool on_ = false, clip_ = false;
    int colLen_ = 1, sPos_ = 0, sCnt_ = 0;
    double sPre_ = 0, sPost_ = 0, sDb_ = 0;
    float scope_[3][kScopeCols] = {};
};

// De-esser v2 (1.5), "intelligente": un rivelatore classifica di continuo quanto il segnale e' sibilante (0..1)
// dal rapporto tra l'energia 4-12 kHz e quella 200 Hz-3 kHz. Sensibilita' sposta la soglia del rapporto; Auto la fa
// seguire alla media mobile del rapporto (~0,5 s), cosi' funziona a ogni livello e un suono acuto costante (piatti,
// un tono fisso) non viene tagliato: agisce solo sulle sibilanti vere, che salgono di colpo sopra la media.
// Il segnale viene diviso dalla rilevazione: le parti sibilanti passano per l'EQ delle sibilanti (campana a deessFreq,
// taglio = rilevazione x Amount x deessRange: con i valori di partenza al massimo 3 dB), le parti sonore per l'EQ delle
// parti sonore (mensola alta morbida a max(2,5 kHz, deessFreq / 2), deessVoiced x (1 - rilevazione)).
// Smooth regola i tempi del rivelatore (attacco 0,5-5 ms, rilascio 15-150 ms). Modalita' mix completo: rivelatore
// sul Mid, campana stretta (Q 1,4), taglio solo sulla banda; voce sola: rivelatore su L e R, campana larga (Q 0,7).
// Ascolto (solo monitor): 1 parti sonore, 2 sibilanti (la banda a deessFreq per la rilevazione).
// Uscita e mix parallelo senza scalini.
class DeEsser {
public:
    void prepare(double fs) { fs_ = fs; out_.setTime(20, fs); mix_.setTime(20, fs); update(Params()); reset(); }
    void update(const Params& p);
    void reset();
    inline void process(double& l, double& r) {
        if (!on_) return;
        if (v3_) { processV3(l, r); return; }  // 1.6: v3 (deessAlgo = 1); sotto la v2 della 1.5, invariata
        // rivelatore: energia delle due bande
        double hEn = 0, lEn = 0;
        const int nc = solo_ ? 2 : 1;
        for (int c = 0; c < nc; ++c) {
            double d = solo_ ? (c ? r : l) : 0.5 * (l + r);
            double h = dLp_[c].process(dHp_[c].process(d)), lo = dLp2_[c].process(dHp2_[c].process(d));
            hEn += h * h;
            lEn += lo * lo;
        }
        eH_ = hEn + (hEn > eH_ ? att_ : rel_) * (eH_ - hEn);
        eL_ = lEn + (lEn > eL_ ? att_ : rel_) * (eL_ - lEn);
        double det = 0;
        if (eH_ > 1e-8) {  // sotto -80 dB di acuti niente sibilanti
            double ratio = 10 * std::log10((eH_ + 1e-14) / (eL_ + 1e-14));
            double thr = fixedThr_;
            if (auto_) {
                avg_ += avgK_ * (ratio - avg_);
                avg_ = std::max(avg_, -40.0);
                thr = std::max(avg_ + margin_, -30.0);
            }
            det = clampd((ratio - thr) / 6.0, 0.0, 1.0);
        }
        det_ = det + (det > det_ ? detA_ : detR_) * (det_ - det);
        if (++cnt_ >= 16) { cnt_ = 0; coefs(); }
        double x[2] = {l, r};
        const double mx = mix_.next(), og = out_.next();
        for (int c = 0; c < 2; ++c) {
            double in = x[c], y = sib_[c].process(voi_[c].process(in));
            if (listen_ == 1) y = lv_[c].process(in) * (1 - det_);
            else if (listen_ == 2) y = lb_[c].process(in) * det_;
            else y = in + mx * (y - in);
            x[c] = y * og;
        }
        l = x[0];
        r = x[1];
    }
    double reductionDb() const { return on_ ? (v3_ ? v3s_.cut : cutDb_) : 0.0; }
    double detection() const { return on_ ? (v3_ ? v3s_.det : det_) : 0.0; }

private:
    void coefs();

    // ---------- 1.6: de-esser v3 ----------
    // Rivelatore sul Mid, filtri fissi, una misura ogni ~1 ms (frameV3):
    //  - prominenza x = banda delle sibilanti [deessBandLo, deessBandHi] contro le vocali (500 Hz - 0,55 x deessBandLo)
    //    tenute al loro massimo recente (~250 ms, congelato durante la "s"), meno il fondo B. Una "s" si giudica
    //    rispetto alle vocali che la circondano;
    //  - fondo adattivo B: mediana del rapporto nei soli frame con le vocali presenti e fuori dalle "s" (le "s" non lo
    //    sporcano; hi-hat, piatti e aria costanti ne fanno parte);
    //  - pesi di forma (0..1, moltiplicati): piattezza in 4 sottobande (rumore = "s", tono acuto = no); inclinazione
    //    verso l'aria sopra la banda (piatti e hi-hat salgono oltre, le "s" no); attacco percussivo (> 15 dB in 3 ms,
    //    peso basso finche' l'energia cala, al massimo 25 ms); colpo a banda larga (acuti e medi salgono insieme:
    //    rullante, clap); durata (oltre 300 ms non e' una "s"). Solo nel mix completo: centro (la banda diventa piu'
    //    centrale del solito: e' la voce, non piatti larghi) e presenza della voce (modulazione sillabica delle vocali;
    //    nelle parti col solo beat il peso scende a 0,25);
    //  - livello: soglia deessThr sulla banda (6 dB di ginocchio sotto) e almeno 3 dB sopra il livello tipico della banda;
    //  - profondita' proporzionale a quanto la "s" supera il livello naturale delle sibilanti N = 18 - 0,12 x
    //    sensibilita' (dB sopra il fondo; 50 % -> 12 dB; con Auto si avvicina fino a 3 dB sotto, verso il livello tipico
    //    delle "s" di questa voce): ginocchio morbido di 4 dB, rapporto da Amount (50 % = 2:1), al massimo deessRange.
    // Riduzione senza scalini: out = x - k x BP(x), BP passa-banda a 0 dB al centro (deessFreq, larghezza della banda)
    // con coefficienti fissi; k = 1 - 10^(-taglio/20) varia con continuita' (tenuta di 8 ms, attacco 2-6 ms, rilascio
    // 20-120 ms, secondo polo di 2 ms). k = 0: uscita identica all'ingresso. Equivale a una campana a fase minima, ma
    // senza cambiare i coefficienti mentre suona. Mix completo: la riduzione e' solo sul Mid (piatti e hi-hat sul Side
    // restano intatti); voce sola: L e R.
    // Latenza zero: la catena ha una latenza fissa (459 campioni a 48 kHz) che le sessioni salvate compensano; cambiarla
    // cambierebbe l'audio dei progetti 1.5. Il rivelatore e' causale e l'attacco segue la salita delle fricative
    // (10-40 ms); deessLookahead e' accettato ma oggi non ritarda l'audio.
    struct V3 {
        Biquad dHp, dLp, qHp, qLp, vHp, vLp, aHp, sub[4], bp[2], sh[2];
        double kE = 0, kF = 0, kA = 0, kR = 0, kS = 0, kD = 0, holdK = 0;
        double eS = 0, eQ = 0, eV = 0, eA = 0, eSf = 0, eVh = 0, eSub[4] = {0, 0, 0, 0}, subW[4] = {1, 1, 1, 1};
        double B = 0, TA = 0, L = 0, SQ = 0, T = 12, N = 12, slope = 0.5, maxCut = 6, thrLvl = -30, fixedB = -21;
        double cutTgt = 0, detTgt = 0, cut1 = 0, cut = 0, det = 0, voiced = 0;
        double hist[16], histV[16], held[8] = {0, 0, 0, 0, 0, 0, 0, 0}, pk = -200;
        double vAcc = 0, vPrev = -200, mHp = 0, mLp = 0, vMod = 0;
        int vCnt = 0;
        bool bb = false;
        int hop = 48, cnt = 0, perc = 0, evtLen = 0, percHops = 40, durHops = 300, active = 0, hi = 0;
        bool init = false;
    };
    void updateV3(const Params& p);
    void frameV3();
    void resetV3();
    inline void processV3(double& l, double& r) {
        V3& s = v3s_;
        const double m = 0.5 * (l + r);
        const double xs = s.dLp.process(s.dHp.process(m)), xv = s.vLp.process(s.vHp.process(m)), xa = s.aHp.process(m);
        const double xq = s.qLp.process(s.qHp.process(0.5 * (l - r)));  // banda delle sibilanti sul Side
        const double ps = xs * xs;
        s.eQ = xq * xq + s.kE * (s.eQ - xq * xq);
        s.eS = ps + s.kE * (s.eS - ps);
        s.eV = xv * xv + s.kE * (s.eV - xv * xv);
        s.eA = xa * xa + s.kE * (s.eA - xa * xa);
        s.eSf = ps + s.kF * (s.eSf - ps);
        for (int b = 0; b < 4; ++b) { double y = s.sub[b].process(m); s.eSub[b] = y * y + s.kE * (s.eSub[b] - y * y); }
        if (++s.cnt >= s.hop) { s.cnt = 0; frameV3(); }
        // guadagno: attacco/rilascio sul taglio in dB, poi un secondo polo (curva senza spigoli)
        s.cut1 = s.cutTgt + (s.cutTgt > s.cut1 ? s.kA : s.kR) * (s.cut1 - s.cutTgt);
        s.cut = s.cut1 + s.kS * (s.cut - s.cut1);
        s.det = s.detTgt + s.kD * (s.det - s.detTgt);
        const double k = s.cut > 1e-6 ? 1.0 - std::exp(-s.cut * 0.11512925464970229) : 0.0;  // ln(10)/20
        double x[2] = {l, r}, band[2];
        if (solo_) { band[0] = s.bp[0].process(l); band[1] = s.bp[1].process(r); }
        else band[0] = band[1] = s.bp[0].process(m);
        const double vc = s.voiced * (1 - s.det);
        const double mx = mix_.next(), og = out_.next();
        for (int c = 0; c < 2; ++c) {
            const double in = x[c];
            const double hs = s.sh[c].process(in);
            double y = in - k * band[c] + vc * hs;
            if (listen_ == 1) y = in - band[c];
            else if (listen_ == 2) y = band[c] * s.det;
            else y = in + mx * (y - in);
            x[c] = y * og;
        }
        l = x[0];
        r = x[1];
    }
    bool v3_ = false;
    V3 v3s_;
    // ---------- fine v3 ----------
    double fs_ = 48000, att_ = 0, rel_ = 0, detA_ = 0, detR_ = 0, avgK_ = 0, eH_ = 0, eL_ = 0, avg_ = -15, det_ = 0;
    double fixedThr_ = -9, margin_ = 4, freq_ = 6500, q_ = 1.4, maxCut_ = 3, voiced_ = 0, cutDb_ = 0, voiDb_ = 0;
    bool on_ = false, auto_ = true, solo_ = false;
    int listen_ = 0, cnt_ = 0;
    Smoothed out_, mix_;
    Biquad dHp_[2], dLp_[2], dHp2_[2], dLp2_[2], sib_[2], voi_[2], lv_[2], lb_[2];
};

// 1.5: EQ passivo (stile valvolare con bande di esaltazione e di taglio separate). Curve larghe a fase minima con
// progetto accoppiato (designMatched: niente schiacciamento vicino a Nyquist): esaltazione bassi = mensola Q 0,9 a
// peqLfFreq (leggera risonanza), taglio bassi = mensola Q 0,5 a peqLcFreq: insieme danno la classica mensola con la
// "buca" sopra. Medi: taglio a campana Q 1,0, esaltazione Q 0,9. Alti: esaltazione a campana con larghezza peqHbQ
// (Q = 2 x 0,2^peqHbQ), taglio a mensola alta Q 0,6. Poi un filo di trasformatore: armoniche pari sotto -60 dB a
// livello nominale (termine x^2 con la sua continua tolta, il segnale pulito non passa da nessun filtro in piu').
// 1.6: dieci sezioni per canale. Si aggiungono i medio-bassi (peqLm*, 100-1000 Hz) e i medio-alti (peqHm*, 2-10 kHz),
// ciascuno con esaltazione e taglio alla STESSA frequenza, come una rete LC passiva con un solo risonatore:
// - esaltazione: poli fissi (Q del risonatore = 2 x 0,2^larghezza), il potenziometro sposta solo gli zeri
//   (s^2 + s G/Q + 1)/(s^2 + s/Q + 1): poca esaltazione = curva larga e dolce, tanta = punta piu' stretta;
// - taglio: zeri fissi con Q meta' (rete di taglio piu' larga), il potenziometro smorza i poli;
// - esaltazione e taglio insieme non si annullano: al centro restano boost - cut dB, ma il taglio piu' largo scava i
//   fianchi (la "buca" del Pultec, qui sulle campane).
// Le sei sezioni della 1.5 restano identiche e nello stesso ordine: con le bande nuove a 0 dB e peqMode = 0 l'audio e'
// identico alla 1.5, campione per campione.
// Modo: peqMode 0 Stereo (stesse impostazioni e stessi coefficienti sui due canali: un segnale con l = r resta l = r
// esatto), 1 Dual mono (ogni canale e' un'unita' mono indipendente; il destro usa i peqR* se peqRLink = 0, altrimenti
// segue il sinistro e il risultato e' identico allo Stereo).
// Manopole senza scalini: frequenza, Q e dB di ogni sezione seguono il valore nuovo in circa 15 ms (coefficienti
// ricalcolati ogni 32 campioni); a fine corsa il valore e' quello esatto, quindi il risultato statico non cambia.
class PassiveEq {
public:
    static constexpr int kBands = 10;
    // una sezione: tipo del prototipo analogico, frequenza (non ancora limitata), Q, dB (come designMatched)
    struct Spec { AnalogType t = AnalogType::Peak; double f = 1000, q = 1, db = 0; };
    // le sezioni di un canale (ch 0 = sinistro / stereo, 1 = destro), nell'ordine della cascata; restituisce l'uscita in dB.
    // E' l'unica fonte delle curve: audio, response() e l'interfaccia (stesse formule in modules.js, verificate dai test).
    static double specs(const Params& p, int ch, Spec* s);
    static void designSection(Biquad& b, const Spec& s, double fs);
    // risposta in frequenza a regime (sezioni progettate dai parametri, uscita compresa, senza il trasformatore)
    static std::complex<double> responseOf(const Params& p, int ch, double fs, double f);

    void prepare(double fs) { fs_ = fs; out_[0].setTime(20, fs); out_[1].setTime(20, fs); update(Params()); reset(); }
    void update(const Params& p);
    void reset();
    inline void process(double& l, double& r) {
        if (!on_) return;
        if (moving_ && --glideCnt_ <= 0) glide();
        const double og[2] = {out_[0].next(), out_[1].next()};
        double x[2] = {l, r};
        for (int c = 0; c < 2; ++c) {
            double y = x[c];
            for (int k = 0; k < kBands; ++k) if (act_[c][k]) y = band_[k][c].process(y);
            y += dc_[c].process(kColor * y * y);
            x[c] = y * og[c];
        }
        l = x[0];
        r = x[1];
    }
    // risposta dei valori impostati (a fine corsa) del canale ch
    std::complex<double> response(double f, int ch = 0) const;
    bool dualMono() const { return sep_; }

private:
    static constexpr double kColor = 0.004;
    static constexpr int kGlideBlock = 32;
    void glide();
    void designAll(bool snap);
    void syncRight();
    double fs_ = 48000;
    bool on_ = false, sep_ = false, act_[2][kBands] = {}, moving_ = false, syncPending_ = false;
    int glideCnt_ = 0;
    double glideK_ = 0;
    Spec tgt_[2][kBands], cur_[2][kBands];
    Smoothed out_[2];
    Biquad band_[kBands][2], dc_[2];
};

// 1.5: compressore da mastering "colorato" (ibrido vari-mu / VCA). Rivelatore di picco con passa-alto (colorHpf: i bassi
// non fanno pompare), collegato in stereo (stesso guadagno su L e R) oppure M/S (Mid e Side rilevati e compressi ciascuno
// per conto suo, il Side al 60 %). Ginocchio morbido fisso di 8 dB; rapporto che cresce con il livello oltre la soglia
// (vari-mu: da colorRatio fino a 4 volte tanto, al massimo 20:1). Rilascio automatico a due tempi come il Glue (veloce
// 80 ms, lento che segue con attacco 600 ms e rilascio 1,5 s: niente pompaggio sui passaggi pieni). Colore: curva a
// valvola asimmetrica sovracampionata 4x (latenza fissa), compensata in livello, dosata con colorDrive. Mix e guadagno
// senza scalini.
class ColorCompressor {
public:
    void prepare(double fs) { fs_ = fs; mix_.setTime(20, fs); makeup_.setTime(20, fs); update(Params()); mix_.snap(); makeup_.snap(); reset(); }
    void update(const Params& p);
    void reset() {
        for (auto& e : env_) { e[0] = e[1] = 0; }
        for (auto& h : hp_) h.reset();
        for (auto& d : dc_) d.reset();
        os_.reset();
        dry_.reset();
        gr_ = 0;
    }
    static constexpr int latency() { return Oversampler4::kTaps; }
    inline void process(double& l, double& r) {
        if (!on_) { gr_ = 0; l = os_.delay(0, l); r = os_.delay(1, r); return; }
        double dl = hp_[0].process(l), dr = hp_[1].process(r);
        double wl, wr;
        if (ms_) {
            double gm = stage(0, linToDb(std::fabs(0.5 * (dl + dr)))), gs = 0.6 * stage(1, linToDb(std::fabs(0.5 * (dl - dr))));
            gr_ = -gm;
            double m = 0.5 * (l + r) * dbToLin(gm), s = 0.5 * (l - r) * dbToLin(gs);
            wl = m + s; wr = m - s;
        } else {
            double g = stage(0, linToDb(std::max(std::fabs(dl), std::fabs(dr))));
            gr_ = -g;
            double k = dbToLin(g);
            wl = l * k; wr = r * k;
        }
        double dry[2] = {dry_.process(0, l), dry_.process(1, r)};
        double w[2] = {wl, wr};
        const double mx = mix_.next(), mk = makeup_.next();
        for (int c = 0; c < 2; ++c) {
            double y = colour_ > 0 ? os_.process(c, w[c], [&](double u) {
                double sat = comp_ * (std::tanh(u * drive_ + kBias) - tb_);
                return u + dc_[c].process(colour_ * (sat - u));
            }) : os_.delay(c, w[c]);
            y *= mk;
            w[c] = dry[c] + mx * (y - dry[c]);
        }
        l = w[0];
        r = w[1];
    }
    double grDb() const { return on_ ? gr_ : 0.0; }

private:
    // rivelatore k (0 stereo/Mid, 1 Side): livello in dB -> guadagno in dB (<= 0)
    inline double stage(int k, double lev) {
        double over = lev - thr_, t;
        if (over <= -4) t = 0;
        else if (over < 4) { double z = over + 4; t = slope0_ * z * z / 16; }
        else {
            double re = std::min(20.0, std::min(4 * ratio_, ratio_ * (1 + (over - 4) / 12)));
            t = 4 * slope0_ + (1 - 1 / re) * (over - 4);
        }
        t = -t;
        double* e = env_[k];
        e[0] = t < e[0] ? t + att_ * (e[0] - t) : t + relF_ * (e[0] - t);
        double g = e[0];
        if (auto_) {
            e[1] = e[0] < e[1] ? e[0] + slowA_ * (e[1] - e[0]) : e[0] + slowR_ * (e[1] - e[0]);
            g = std::min(e[0], e[1]);
        }
        return g;
    }
    static constexpr double kBias = 0.2;
    double fs_ = 48000, thr_ = -18, ratio_ = 2, slope0_ = 0.5, att_ = 0, relF_ = 0, slowA_ = 0, slowR_ = 0;
    double drive_ = 1, comp_ = 1, colour_ = 0, tb_ = 0, gr_ = 0;
    double env_[2][2] = {{0, 0}, {0, 0}};
    bool on_ = false, auto_ = true, ms_ = false;
    Smoothed mix_, makeup_;
    Biquad hp_[2], dc_[2];
    Oversampler4 os_;
    FixedDelay<Oversampler4::kTaps> dry_;
};

// Limitatore a guadagno anticipato (lookahead 5 ms) con rilevamento true peak 4x.
// Il guadagno di ogni campione non supera mai quello richiesto dal picco che sta per uscire:
// minimo scorrevole sulla finestra di anticipo, poi media a scatola della stessa lunghezza.
class Limiter {
public:
    void prepare(double fs);
    void update(const Params& p);
    void reset();
    inline void process(double& l, double& r);
    int latency() const { return delay_; }
    double gainReductionDb() const { return -linToDb(lastGain_); }

private:
    static constexpr int kDet = TruePeakDetector::kDelay;
    double fs_ = 48000;
    int L_ = 1, delay_ = 0, dlSize_ = 1, dlPos_ = 0;
    TruePeakDetector tpd_[2];
    double prevDet_[2] = {0, 0};
    std::vector<double> dl_[2];
    std::vector<double> dqVal_;
    std::vector<long long> dqIdx_;
    int dqHead_ = 0, dqTail_ = 0, dqCap_ = 1;
    long long n_ = 0;
    std::vector<double> box_;
    int boxPos_ = 0;
    double boxSum_ = 0;
    double rel_ = 1, relCoef_ = 0, ceil_ = 1, lastGain_ = 1;
    double sus_ = 1, susAtt_ = 0, susRel_ = 0, fastCoef_ = 0, slowCoef_ = 0;
    bool active_ = true, auto_ = true;
    // 1.3: latenza fissa = anticipo massimo; con un anticipo piu' corto i picchi entrano nella finestra con D campioni di ritardo
    int Lmax_ = 1, D_ = 0, pkPos_ = 0, tpMode_ = 1, type_ = 0;
    std::vector<double> pkDl_;
    void setWindow(int L);
};

inline void Limiter::process(double& l, double& r) {
    double pk = 0;
    if (tpMode_ > 0) {
        double dL = tpd_[0].process(l), dR = tpd_[1].process(r);
        pk = std::max(std::max(dL, prevDet_[0]), std::max(dR, prevDet_[1]));
        prevDet_[0] = dL;
        prevDet_[1] = dR;
    }
    dl_[0][dlPos_] = l;
    dl_[1][dlPos_] = r;
    int k = dlPos_ - kDet; if (k < 0) k += dlSize_;
    pk = std::max(pk, std::max(std::fabs(dl_[0][k]), std::fabs(dl_[1][k])));
    double gt = (active_ && pk > ceil_) ? ceil_ / pk : 1.0;
    if (D_ > 0) {  // anticipo piu' corto: il picco entra nella finestra piu' tardi
        double d = pkDl_[size_t(pkPos_)];
        pkDl_[size_t(pkPos_)] = gt;
        if (++pkPos_ == D_) pkPos_ = 0;
        gt = d;
    }

    // minimo scorrevole (coda monotona su anello)
    while (dqTail_ != dqHead_) {
        int last = dqTail_ == 0 ? dqCap_ - 1 : dqTail_ - 1;
        if (dqVal_[last] >= gt) dqTail_ = last; else break;
    }
    dqVal_[dqTail_] = gt;
    dqIdx_[dqTail_] = n_;
    dqTail_ = (dqTail_ + 1) % dqCap_;
    while (dqIdx_[dqHead_] <= n_ - L_) dqHead_ = (dqHead_ + 1) % dqCap_;
    double mn = dqVal_[dqHead_];

    double rr;
    if (auto_) {
        // rilascio automatico a due stadi (come l'ARC dei maximizer): sus_ segue la riduzione "di fondo" della musica;
        // sotto sus_ il guadagno risale in fretta (transienti), sopra risale lento (niente pompaggio sui passaggi pieni)
        sus_ = mn + (mn < sus_ ? susAtt_ : susRel_) * (sus_ - mn);
        rr = rel_ < sus_ ? sus_ - (sus_ - rel_) * fastCoef_ : 1.0 - (1.0 - rel_) * slowCoef_;
    } else {
        rr = 1.0 - (1.0 - rel_) * relCoef_;  // rilascio verso 1
    }
    rel_ = std::min(rr, mn);

    boxSum_ += rel_ - box_[boxPos_];
    box_[boxPos_] = rel_;
    if (++boxPos_ == L_) boxPos_ = 0;
    if ((n_ & 0xFFFF) == 0) { boxSum_ = 0; for (int i = 0; i < L_; ++i) boxSum_ += box_[size_t(i)]; }
    double g = std::min(1.0, boxSum_ / L_);
    lastGain_ = g;

    int o = dlPos_ - delay_; if (o < 0) o += dlSize_;
    l = dl_[0][o] * g;
    r = dl_[1][o] * g;
    if (++dlPos_ == dlSize_) dlPos_ = 0;
    ++n_;
}

}  // namespace precision
