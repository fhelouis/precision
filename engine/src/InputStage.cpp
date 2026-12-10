// FCP PRECISION 1.6 - sezione d'ingresso da console (vedi InputStage.h).
#include "precision/InputStage.h"

#include <complex>

namespace precision {

// ---------------------------------------------------------------------------------------------------------------
// Mezzabanda IIR polifase: coefficienti del progetto ellittico a due rami di passa-tutto (formule classiche dei
// filtri mezzabanda a fase quasi lineare in banda, con funzioni theta di Jacobi). Il numero di coefficienti si sceglie
// misurando la risposta: il piu' piccolo che da' almeno minAttDb di reiezione in tutta la banda d'arresto.
static double ipow(double x, int n) {
    double r = 1;
    while (n > 0) { if (n & 1) r *= x; x *= x; n >>= 1; }
    return r;
}

static void designCoefs(double* c, int n, double tbw) {
    double k = std::tan((1 - tbw * 2) * kPi / 4);
    k *= k;
    const double kk = std::pow(1 - k * k, 0.25), e = 0.5 * (1 - kk) / (1 + kk), e2 = e * e, e4 = e2 * e2;
    const double q = e * (1 + e4 * (2 + e4 * (15 + 150 * e4)));
    const int order = n * 2 + 1;
    for (int idx = 0; idx < n; ++idx) {
        const int cc = idx + 1;
        double num = 0, den = 0, t;
        int i = 0, j = 1;
        do { t = ipow(q, i * (i + 1)) * std::sin((i * 2 + 1) * cc * kPi / order) * j; num += t; j = -j; ++i; } while (std::fabs(t) > 1e-100);
        i = 1; j = -1;
        do { t = ipow(q, i * i) * std::cos(i * 2 * cc * kPi / order) * j; den += t; j = -j; ++i; } while (std::fabs(t) > 1e-100);
        const double ww = num * std::pow(q, 0.25) / (den + 0.5), w2 = ww * ww;
        const double x = std::sqrt((1 - w2 * k) * (1 - w2 / k)) / (1 + w2);
        c[idx] = (1 - x) / (1 + x);
    }
}

double HalfbandDesign::magnitude(double f) const {
    const std::complex<double> z1 = std::polar(1.0, -2 * kPi * f), z2 = z1 * z1;
    std::complex<double> a0 = 1, a1 = 1;
    for (int i = 0; i < n; ++i) {
        const std::complex<double> s = (c[i] + z2) / (1.0 + c[i] * z2);
        if (i % 2 == 0) a0 *= s; else a1 *= s;
    }
    return std::abs(0.5 * (a0 + z1 * a1));
}

void HalfbandDesign::design(double passband, double minAttDb) {
    const double tbw = clampd(0.25 - passband, 0.005, 0.24);
    const double lim = dbToLin(-minAttDb);
    for (n = 1; n <= kMax; ++n) {
        designCoefs(c, n, tbw);
        double worst = 0;
        for (int i = 0; i <= 256; ++i) worst = std::max(worst, magnitude(0.25 + tbw + (0.25 - tbw) * i / 256.0));
        if (worst <= lim) return;
    }
    n = kMax;
}

// ---------------------------------------------------------------------------------------------------------------
// Caratteri del preamplificatore
const char* InputStage::modelName(int m) {
    static const char* const names[ModelCount] = {"Clean", "Class A", "VCA", "Discrete op-amp", "Tube", "Vintage broadcast"};
    return names[m < 0 || m >= ModelCount ? 0 : m];
}

const InputStage::Spec& InputStage::spec(int m) {
    //                                      k     bias  curva ferro(Hz) ferro(k)
    static const Spec s[ModelCount] = {{1.00, 0.00, 0, 0, 0},       // Clean (non usato)
                                       {0.70, 0.04, 0, 150, 2.0},   // Class A: trasformatore d'ingresso
                                       {0.35, 0.00, 1, 0, 0},       // VCA
                                       {0.80, 0.00, 2, 90, 1.6},    // Discrete op-amp: trasformatore d'uscita
                                       {0.90, 0.07, 0, 0, 0},       // Tube (triodo)
                                       {0.80, 0.04, 0, 0, 0}};      // Vintage broadcast
    return s[m < 0 || m >= ModelCount ? 0 : m];
}

double InputStage::curveGain(int model, double amp) {
    const Spec& s = spec(model);
    const double tb = std::tanh(s.bias), nb = 1.0 / (1.0 - tb * tb);
    if (amp < 1e-9) return 1.0;
    constexpr int N = 256;
    double acc = 0;
    for (int i = 0; i < N; ++i) {
        const double sn = std::sin(2 * kPi * (i + 0.5) / N);
        acc += curve(s, amp * sn, tb, nb) * sn;
    }
    return acc * 2.0 / N / amp;
}

// Compensazione del livello: con qualsiasi drive un seno a -18 dBFS esce allo stesso livello (cambia il colore, non il volume).
static constexpr double kRefDb = -18, kDriveMax = 24, kDriveStep = 0.25;
static constexpr int kDriveN = int(kDriveMax / kDriveStep) + 1;
double InputStage::compensation(int model, double driveDb) {
    static const auto table = [] {
        struct T { double v[ModelCount][kDriveN]; } t{};
        for (int m = 0; m < ModelCount; ++m)
            for (int i = 0; i < kDriveN; ++i) {
                const double a = dbToLin(kRefDb) * spec(m).k * dbToLin(i * kDriveStep);
                t.v[m][i] = m == Clean ? 1.0 : 1.0 / curveGain(m, a);
            }
        return t;
    }();
    if (model <= Clean || model >= ModelCount) return 1.0;
    const double x = clampd(driveDb, 0, kDriveMax) / kDriveStep;
    const int i = std::min(kDriveN - 2, int(x));
    const double f = x - i;
    return table.v[model][i] + f * (table.v[model][i + 1] - table.v[model][i]);
}

void InputStage::Preamp::setModel(int m, double fs, double fsOs, int stages) {
    (void)stages;
    model = m;
    const Spec& s = spec(m);
    tb = std::tanh(s.bias);
    nb = 1.0 / (1.0 - tb * tb);
    ironK = s.ironHz > 0 ? 1.0 - std::exp(-2 * kPi * s.ironHz / fsOs) : 0;
    dcR = std::exp(-2 * kPi * 2.0 / fs);  // blocco della continua a 2 Hz (solo con la curva asimmetrica)
    // colore lineare dopo la curva (stesso per i due canali)
    Biquad e[4];
    neq = 0;
    const double nyq = 0.42 * fs;
    auto add = [&](const Biquad& b) { if (neq < 4) e[neq++] = b; };
    Biquad b;
    switch (m) {
        case ClassA:   // spinta del trasformatore sotto i 60 Hz, leggero calo sopra i 20 kHz
            designMatched(b, AnalogType::LowShelf, fs, 55, 0.6, 0.6); add(b);
            designMatched(b, AnalogType::HighShelf, fs, std::min(20000.0, nyq), 0.5, -1.0); add(b);
            break;
        case Vca:      // coda alta aperta
            designMatched(b, AnalogType::HighShelf, fs, std::min(14000.0, nyq), 0.5, 0.3); add(b);
            break;
        case OpAmp:    // medi in avanti, un filo di corpo, trasformatore d'uscita sugli ultimi alti
            designMatched(b, AnalogType::Peak, fs, 1800, 0.6, 0.6); add(b);
            designMatched(b, AnalogType::LowShelf, fs, 80, 0.6, 0.3); add(b);
            designMatched(b, AnalogType::HighShelf, fs, std::min(18000.0, nyq), 0.5, -0.4); add(b);
            break;
        case Tube:     // calore sui bassi, alti un po' piu' morbidi
            designMatched(b, AnalogType::LowShelf, fs, 90, 0.6, 0.5); add(b);
            designMatched(b, AnalogType::HighShelf, fs, std::min(12000.0, nyq), 0.5, -0.7); add(b);
            break;
        case Broadcast:  // banda chiusa: passa-alto e passa-basso dolci, medio-bassi caldi, alti morbidi
            b.setHighpass(fs, 24, 0.6); add(b);
            designMatched(b, AnalogType::Peak, fs, 220, 0.5, 0.8); add(b);
            designMatched(b, AnalogType::HighShelf, fs, std::min(10000.0, nyq), 0.5, -1.5); add(b);
            b.setLowpass(fs, std::min(18000.0, 0.45 * fs), 0.6); add(b);
            break;
        default: break;
    }
    colorComp = 1.0;  // i filtri di colore sono deboli a 1 kHz: la compensazione riguarda solo la curva
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < 4; ++i) { eq[c][i] = i < neq ? e[i] : Biquad(); eq[c][i].reset(); }
    reset();
}

void InputStage::Preamp::reset() {
    for (int c = 0; c < 2; ++c) {
        for (int s = 0; s < kMaxStages; ++s) { up[c][s].reset(); downWet[c][s].reset(); downDry[c][s].reset(); }
        for (auto& b : eq[c]) b.reset();
        iron[c] = dcX[c] = dcY[c] = 0;
    }
    uPeak = 0;
}

static inline void flushBq(Biquad& b) {
    if (std::fabs(b.z1) < 1e-30) b.z1 = 0;
    if (std::fabs(b.z2) < 1e-30) b.z2 = 0;
}
static inline bool subn(double v) { return std::fpclassify(v) == FP_SUBNORMAL; }

void InputStage::Preamp::flush() {
    for (int c = 0; c < 2; ++c) {
        for (int s = 0; s < kMaxStages; ++s) { up[c][s].flush(); downWet[c][s].flush(); downDry[c][s].flush(); }
        for (auto& b : eq[c]) flushBq(b);
        for (double* v : {&iron[c], &dcX[c], &dcY[c]}) if (std::fabs(*v) < 1e-30) *v = 0;
    }
}

bool InputStage::Preamp::clean() const {
    for (int c = 0; c < 2; ++c) {
        for (int s = 0; s < kMaxStages; ++s) if (!up[c][s].clean() || !downWet[c][s].clean() || !downDry[c][s].clean()) return false;
        for (const auto& b : eq[c]) if (subn(b.z1) || subn(b.z2)) return false;
        if (subn(iron[c]) || subn(dcX[c]) || subn(dcY[c])) return false;
    }
    return true;
}

// ---------------------------------------------------------------------------------------------------------------
void InputStage::prepare(double fs) {
    fs_ = fs > 0 ? fs : 48000;
    stages_ = fs_ < 70000 ? 3 : fs_ < 140000 ? 2 : 1;
    for (int s = 0; s < stages_; ++s) {
        const double fast = fs_ * double(2 << s);
        hb_[s].design(std::min(20000.0, 0.45 * fs_) / fast, 100);
    }
    compensation(ClassA, 0);  // prepara la tabella fuori dal thread audio
    peakFall_ = std::pow(10.0, -20.0 / 20.0 / (1.5 * fs_));  // 20 dB in 1,5 s
    driveFall_ = peakFall_;
    vuK_ = 1.0 - std::exp(-1.0 / (0.3 * fs_));
    clipSamples_ = int(fs_);
    const double fsOs = fs_ * (1 << stages_);
    for (auto& p : pre_) p.setModel(p.model, fs_, fsOs, stages_);
    snapNext_ = true;
    reset();
}

static inline int ms(double t, double fs) { return std::max(1, int(t * 0.001 * fs)); }

void InputStage::setHpf(double hz, double slopeMix) {
    (void)slopeMix;
    const double f = clampd(hz, 10, 0.45 * fs_);
    for (auto& b : hpf2_) b.setHighpass(fs_, f, M_SQRT1_2);
    for (auto& b : hpf3b_) b.setHighpass(fs_, f, 1.0);  // 3o ordine di Butterworth = 1o ordine + biquad con Q 1
    hpf3aK_ = std::tan(kPi * f / fs_);
}

void InputStage::setLpf(double hz) {
    const double f = clampd(hz, 1000, 0.45 * fs_);
    for (auto& b : lpf_) b.setLowpass(fs_, f, M_SQRT1_2);
}

bool InputStage::neutralNow() const {
    return model_ == Clean && !fading_ && pre_[cur_].model == Clean && phase_[0].cur == 1 && phase_[1].cur == 1 &&
           !phase_[0].moving() && !phase_[1].moving() && hpfWet_.cur == 0 && !hpfWet_.moving() && lpfWet_.cur == 0 &&
           !lpfWet_.moving();
}

void InputStage::update(const Params& p) {
    g_ = dbToLin(p.inputGain);  // come la 1.5: il trim d'ingresso non ha rampa
    const bool snap = snapNext_;
    const double fsOs = fs_ * (1 << stages_);
    const int r10 = snap ? 0 : ms(10, fs_), r20 = snap ? 0 : ms(20, fs_), r30 = snap ? 0 : ms(30, fs_);
    phase_[0].to(p.inPhaseL >= 0.5 ? -1.0 : 1.0, r10);
    phase_[1].to(p.inPhaseR >= 0.5 ? -1.0 : 1.0, r10);
    const bool hpfOn = p.inHpf > 10.0 + 1e-6, lpfOn = p.inLpf < 20000.0 - 1e-6;
    if (hpfOn) hpfLog_.to(std::log2(p.inHpf), hpfWet_.cur > 0 ? r30 : 0);  // da spento: subito alla frequenza nuova
    if (lpfOn) lpfLog_.to(std::log2(p.inLpf), lpfWet_.cur > 0 ? r30 : 0);
    hpfWet_.to(hpfOn ? 1 : 0, r20);
    lpfWet_.to(lpfOn ? 1 : 0, r20);
    hpfSlope_.to(p.inHpfSlope >= 0.5 ? 1 : 0, r20);
    mix_.to(clampd(p.inMix, 0, 100) / 100.0, r20);
    driveDb_.to(clampd(p.inDrive, 0, kDriveMax), r20);
    if (!hpfLog_.moving()) setHpf(std::exp2(hpfLog_.cur), 0);
    if (!lpfLog_.moving()) setLpf(std::exp2(lpfLog_.cur));
    const int m = int(clampd(std::lround(p.inModel), 0, ModelCount - 1));
    if (snap) {
        model_ = pending_ = m;
        fading_ = false;
        fade_.snap(0);
        if (pre_[cur_].model != m) pre_[cur_].setModel(m, fs_, fsOs, stages_);
    } else if (m != model_) {
        model_ = pending_ = m;
        if (!fading_ && pre_[cur_].model != m) {
            pre_[1 - cur_].setModel(m, fs_, fsOs, stages_);
            fade_.snap(0);
            fade_.to(1, r30);
            fading_ = true;
        }
    }
    const bool wasActive = active_;
    active_ = !neutralNow() || m != Clean || hpfOn || lpfOn || p.inPhaseL >= 0.5 || p.inPhaseR >= 0.5;
    if (active_ && !wasActive) {  // si rientra nel percorso completo: filtri da zero
        for (int c = 0; c < 2; ++c) { hpf2_[c].reset(); hpf3b_[c].reset(); lpf_[c].reset(); hpf3a_[c][0] = hpf3a_[c][1] = 0; }
    }
}

void InputStage::reset() {
    for (auto* r : {&phase_[0], &phase_[1], &hpfWet_, &hpfSlope_, &lpfWet_, &mix_, &driveDb_, &hpfLog_, &lpfLog_}) r->snap(r->tgt);
    if (fading_ || pre_[cur_].model != model_) {
        if (pre_[1 - cur_].model == model_) cur_ = 1 - cur_;
        else pre_[cur_].setModel(model_, fs_, fs_ * (1 << stages_), stages_);
    }
    fading_ = false;
    fade_.snap(0);
    pre_[0].reset();
    pre_[1].reset();
    for (int c = 0; c < 2; ++c) { hpf2_[c].reset(); hpf3b_[c].reset(); lpf_[c].reset(); hpf3a_[c][0] = hpf3a_[c][1] = 0; }
    setHpf(std::exp2(hpfLog_.cur), 0);
    setLpf(std::exp2(lpfLog_.cur));
    peak_ = vu_ = driveMeter_ = 0;
    clipHold_ = 0;
    snapNext_ = true;
    active_ = !neutralNow();
}

double InputStage::runPreamp(Preamp& pa, int c, double x, double s, double comp, double mix) {
    if (pa.model == Clean) return x;
    const Spec& sp = spec(pa.model);
    double a[kMaxOs], b[kMaxOs];
    int n = 1;
    a[0] = x;
    for (int st = 0; st < stages_; ++st) {  // interpolazione: 1 -> 2 -> 4 -> 8 campioni, in ordine di tempo
        for (int i = 0; i < n; ++i) pa.up[c][st].up(hb_[st], a[i], b[2 * i], b[2 * i + 1]);
        n *= 2;
        for (int i = 0; i < n; ++i) a[i] = b[i];
    }
    // curva al tasso veloce: a = ramo asciutto (solo filtri), b = ramo colorato
    const double inv = 1.0 / s;
    double up = 0;
    for (int i = 0; i < n; ++i) {
        double v = a[i];
        if (pa.ironK > 0) {  // il ferro: la parte bassa del segnale satura prima
            double& lo = pa.iron[c];
            lo += pa.ironK * (v - lo);
            const double kl = s * sp.ironK;
            v = (v - lo) + std::tanh(lo * kl) / kl;
        }
        const double u = v * s;
        up = std::max(up, std::fabs(u));
        b[i] = curve(sp, u, pa.tb, pa.nb) * inv;
    }
    pa.uPeak = std::max(pa.uPeak, up);
    for (int st = stages_ - 1; st >= 0; --st) {  // decimazione dei due rami
        n /= 2;
        for (int i = 0; i < n; ++i) {
            b[i] = pa.downWet[c][st].down(hb_[st], b[2 * i], b[2 * i + 1]);
            a[i] = pa.downDry[c][st].down(hb_[st], a[2 * i], a[2 * i + 1]);
        }
    }
    double y = b[0] * comp * pa.colorComp;
    for (int i = 0; i < pa.neq; ++i) y = pa.eq[c][i].process(y);
    if (sp.bias != 0) {
        const double o = y - pa.dcX[c] + pa.dcR * pa.dcY[c];
        pa.dcX[c] = y;
        pa.dcY[c] = o;
        y = o;
    }
    return a[0] + mix * (y - a[0]);
}

void InputStage::processActive(double& l, double& r) {
    snapNext_ = false;
    double x[2] = {l * g_, r * g_};
    x[0] *= phase_[0].next();
    x[1] *= phase_[1].next();
    // HPF e LPF: frequenze in rampa (coefficienti ricalcolati ogni 16 campioni), accensione e pendenza in dissolvenza
    const bool fMove = hpfLog_.moving() || lpfLog_.moving();
    const double hl = hpfLog_.next(), ll = lpfLog_.next();
    if (fMove && ((counter_ & 15) == 0 || (!hpfLog_.moving() && !lpfLog_.moving()))) { setHpf(std::exp2(hl), 0); setLpf(std::exp2(ll)); }
    const double hw = hpfWet_.next(), hs = hpfSlope_.next(), lw = lpfWet_.next(), mx = mix_.next(), dDb = driveDb_.next();
    if (hw > 0) {
        const double b0 = 1.0 / (1.0 + hpf3aK_), a1 = (hpf3aK_ - 1.0) / (hpf3aK_ + 1.0);
        for (int c = 0; c < 2; ++c) {
            const double y2 = hpf2_[c].process(x[c]);
            const double o1 = b0 * (x[c] - hpf3a_[c][0]) - a1 * hpf3a_[c][1];  // passa-alto del 1o ordine (bilineare)
            hpf3a_[c][0] = x[c];
            hpf3a_[c][1] = o1;
            const double y3 = hpf3b_[c].process(o1);
            const double y = y2 + hs * (y3 - y2);
            x[c] += hw * (y - x[c]);
        }
    }
    // preamplificatore (una o due istanze durante la dissolvenza tra caratteri)
    const double D = dbToLin(dDb);
    Preamp& A = pre_[cur_];
    const double sA = spec(A.model).k * D, cA = compensation(A.model, dDb);
    if (!fading_) {
        if (A.model != Clean) for (int c = 0; c < 2; ++c) x[c] = runPreamp(A, c, x[c], sA, cA, mx);
    } else {
        Preamp& B = pre_[1 - cur_];
        const double t = fade_.next(), sB = spec(B.model).k * D, cB = compensation(B.model, dDb);
        for (int c = 0; c < 2; ++c) {
            const double ya = runPreamp(A, c, x[c], sA, cA, mx), yb = runPreamp(B, c, x[c], sB, cB, mx);
            x[c] = ya + t * (yb - ya);
        }
        if (!fade_.moving()) {
            cur_ = 1 - cur_;
            fading_ = false;
            if (pending_ != pre_[cur_].model) {  // il carattere e' cambiato di nuovo durante la dissolvenza
                pre_[1 - cur_].setModel(pending_, fs_, fs_ * (1 << stages_), stages_);
                fade_.snap(0);
                fade_.to(1, ms(30, fs_));
                fading_ = true;
            }
        }
    }
    const double u = std::max(pre_[0].uPeak, pre_[1].uPeak);
    pre_[0].uPeak = pre_[1].uPeak = 0;
    driveMeter_ = u > driveMeter_ ? u : driveMeter_ * driveFall_;
    if (lw > 0)
        for (int c = 0; c < 2; ++c) x[c] += lw * (lpf_[c].process(x[c]) - x[c]);
    l = x[0];
    r = x[1];
    meter(l, r);
    if ((++counter_ & 1023) == 0) {  // niente denormali nelle code di silenzio
        for (auto& p : pre_) p.flush();
        for (int c = 0; c < 2; ++c) {
            flushBq(hpf2_[c]); flushBq(hpf3b_[c]); flushBq(lpf_[c]);
            for (double& v : hpf3a_[c]) if (std::fabs(v) < 1e-30) v = 0;
        }
        if (driveMeter_ < 1e-30) driveMeter_ = 0;
    }
    if (neutralNow()) active_ = false;  // tutto tornato neutro: di nuovo il percorso identico alla 1.5
}

bool InputStage::stateClean() const {
    if (!pre_[0].clean() || !pre_[1].clean()) return false;
    for (int c = 0; c < 2; ++c) {
        for (const Biquad* b : {&hpf2_[c], &hpf3b_[c], &lpf_[c]}) if (subn(b->z1) || subn(b->z2)) return false;
        if (subn(hpf3a_[c][0]) || subn(hpf3a_[c][1])) return false;
    }
    return !subn(peak_) && !subn(vu_) && !subn(driveMeter_);
}

}  // namespace precision
