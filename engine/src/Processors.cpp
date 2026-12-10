#include "precision/Processors.h"

namespace precision {

static double safeFreq(double f, double fs) { return clampd(f, 10.0, 0.45 * fs); }

void Equalizer::update(const Params& p) {
    on_ = p.eqOn >= 0.5;
    hpfOn_ = p.hpfFreq >= 10;
    for (int c = 0; c < 2; ++c) {
        if (hpfOn_) {  // Butterworth 4° ordine
            hpfA_[c].setHighpass(fs_, safeFreq(p.hpfFreq, fs_), 0.5411961);
            hpfB_[c].setHighpass(fs_, safeFreq(p.hpfFreq, fs_), 1.3065630);
        }
    }
    double at = timeCoef(p.dynAttack, fs_), rt = timeCoef(p.dynRelease, fs_);
    ls_.set(fs_, DynBand::LowShelf, p.lowShelfFreq, M_SQRT1_2, p.lowShelfGain, p.lowShelfDyn, p.lowShelfThr, at, rt);
    p1_.set(fs_, DynBand::Peak, p.lowMidFreq, p.lowMidQ, p.lowMidGain, p.lowMidDyn, p.lowMidThr, at, rt);
    p2_.set(fs_, DynBand::Peak, p.highMidFreq, p.highMidQ, p.highMidGain, p.highMidDyn, p.highMidThr, at, rt);
    hs_.set(fs_, DynBand::HighShelf, p.highShelfFreq, M_SQRT1_2, p.highShelfGain, p.highShelfDyn, p.highShelfThr, at, rt);
}

void Equalizer::reset() {
    for (int c = 0; c < 2; ++c) { hpfA_[c].reset(); hpfB_[c].reset(); }
    for (auto* b : {&ls_, &p1_, &p2_, &hs_}) b->reset();
}

std::complex<double> Equalizer::response(double f) const {
    if (!on_) return 1.0;
    std::complex<double> h = ls_.response(f) * p1_.response(f) * p2_.response(f) * hs_.response(f);
    if (hpfOn_) h *= hpfA_[0].response(fs_, f) * hpfB_[0].response(fs_, f);
    return h;
}

void MultibandCompressor::update(const Params& p) {
    on_ = p.compOn >= 0.5;
    double fl = safeFreq(p.xoverLow, fs_), fh = safeFreq(std::max(p.xoverHigh, p.xoverLow * 2), fs_);
    xo_.set(fs_, fl, fh);
    band_[0].set(fs_, p.lowThreshold, p.lowRatio, p.lowAttack, p.lowRelease, p.lowMakeup, p.compKnee, p.lowRange, p.lowExpand >= 0.5);
    band_[1].set(fs_, p.midThreshold, p.midRatio, p.midAttack, p.midRelease, p.midMakeup, p.compKnee, p.midRange, p.midExpand >= 0.5);
    band_[2].set(fs_, p.highThreshold, p.highRatio, p.highAttack, p.highRelease, p.highMakeup, p.compKnee, p.highRange, p.highExpand >= 0.5);
    bool single = p.compMode >= 0.5;
    // 1.5: rivelatore RMS su almeno un periodo della frequenza piu' bassa della banda: niente ondulazione del guadagno
    // dentro il ciclo (era la distorsione sull'808). Bassi 25 ms (un periodo a 40 Hz), medi due periodi dell'incrocio
    // basso, alti due periodi dell'incrocio alto; banda singola 25 ms.
    rmsK_[0] = timeCoef(25.0, fs_);
    rmsK_[1] = timeCoef(single ? 25.0 : 2000.0 / fl, fs_);
    rmsK_[2] = timeCoef(2000.0 / fh, fs_);
    if (single != single_) reset();
    single_ = single;
    link_ = clampd(p.compLink / 100.0, 0.0, 1.0);
}

void StereoWidth::update(const Params& p) {
    bool on = p.widthOn >= 0.5;
    inTrim_.set(dbToLin(p.stInTrim));
    outTrim_.set(dbToLin(p.stOutTrim));
    if (on && !on_) { inTrim_.snap(); outTrim_.snap(); }
    on_ = on;
    shuffleOn_ = std::fabs(p.stSpace) > 1e-3;
    if (shuffleOn_) designMatched(shuffle_, AnalogType::LowShelf, fs_, safeFreq(p.stShuffleFreq, fs_), M_SQRT1_2, p.stSpace);
    width_ = p.width;
    wl_ = p.widthLow; wm_ = p.widthMid; wh_ = p.widthHigh;
    bool bands = std::fabs(wl_ - 1) > 1e-6 || std::fabs(wm_ - 1) > 1e-6 || std::fabs(wh_ - 1) > 1e-6;
    if (bands && !bands_) xo_.reset();
    bands_ = bands;
    double fl = safeFreq(p.widthXLow, fs_), fh = safeFreq(std::max(p.widthXHigh, p.widthXLow * 2), fs_);
    xo_.set(fs_, fl, fh);
}

void Saturation::update(const Params& p) {
    bool on = std::lround(p.satOn) == 1;
    int type = int(clampd(std::lround(p.satType), 0, 4));
    int focus = int(clampd(std::lround(p.satFocus), 0, 2));
    // polarizzazione della curva: valvola 0,35, pentodo 0,6 (piu' pari), le altre simmetriche
    bias_ = type == 1 ? 0.35 : type == 4 ? 0.6 : 0.0;
    tb_ = std::tanh(bias_);
    norm_ = 1.0 / (1 - tb_ * tb_);
    dScale_ = type == 3 ? 0.6 : 1.0;  // console: curva piu' dolce
    autoGain_ = p.satAuto >= 0.5;
    // Punish: +12 dB su tutti; pentodo: +6 dB
    double driveDb = p.satDrive + (p.satPunish >= 0.5 ? 12.0 : 0.0) + (type == 4 ? 6.0 : 0.0);
    drive_.set(dbToLin(driveDb));
    mix_.set(clampd(p.satMix / 100.0, 0.0, 1.0));
    out_.set(dbToLin(p.satOut));
    const bool restart = (on && !on_) || type != type_ || focus != focus_;
    type_ = type;
    focus_ = focus;
    on_ = on;
    const double fo = fs_ * Oversampler4::M;
    for (int c = 0; c < 2; ++c) {
        dc_[c].setHighpass(fs_, 10.0, M_SQRT1_2);
        // nastro: +4 dB sopra i 5 kHz prima della curva, -4 dB dopo (inverso esatto); head bump +0,8 dB a 60 Hz
        // con un piccolo avvallamento sopra; alte -0,6 dB sopra i 16 kHz
        pre_[c].setHighShelf(fs_, 5000, 0.7, 4.0);
        de_[c].setHighShelf(fs_, 5000, 0.7, -4.0);
        bump_[c].setPeak(fs_, 60, 1.1, 0.8);
        if (type_ == 3) designMatched(air_[c], AnalogType::HighShelf, fs_, std::min(8000.0, 0.3 * fs_), 0.7, 1.0);  // console: +1 dB di aria
        else designMatched(air_[c], AnalogType::HighShelf, fs_, std::min(16000.0, 0.36 * fs_), 0.7, -0.6);
        // trasformatore: +0,6 dB sotto i 40 Hz
        ext_[c].setLowShelf(fs_, 40, 0.7, 0.6);
    }
    loK_ = 1.0 - std::exp(-2 * M_PI * 150.0 / fo);  // al tasso 4x
    // filtri del ramo saturato
    lcOn_ = p.satLowCut > 20.5;
    steep_ = p.satSteep >= 0.5;
    hcOn_ = p.satHighCut < 19999 && p.satHighCut < 0.45 * fs_;
    double tone = clampd(p.satTone / 100.0, -1.0, 1.0) * 4.0;  // inclinazione: +-4 dB sopra, -+4 dB sotto 800 Hz
    toneOn_ = std::fabs(tone) > 1e-3;
    for (int c = 0; c < 2; ++c) {
        if (lcOn_) lc_[c].setHighpass(fs_, safeFreq(p.satLowCut, fs_), p.satThump >= 0.5 ? 1.5 : M_SQRT1_2);
        if (hcOn_) {
            if (steep_) {  // Butterworth 4° ordine
                hc1_[c].setLowpass(fs_, safeFreq(p.satHighCut, fs_), 0.5411961);
                hc2_[c].setLowpass(fs_, safeFreq(p.satHighCut, fs_), 1.3065630);
            } else hc1_[c].setLowpass(fs_, safeFreq(p.satHighCut, fs_), M_SQRT1_2);
        }
        if (toneOn_) {
            designMatched(tl_[c], AnalogType::LowShelf, fs_, 800, 0.5, -tone);
            designMatched(th_[c], AnalogType::HighShelf, fs_, 800, 0.5, tone);
        }
        if (focus_) { fLo_[c].setLowpass(fs_, safeFreq(p.satFocusFreq, fs_)); fHi_[c].setHighpass(fs_, safeFreq(p.satFocusFreq, fs_)); }
    }
    if (restart) reset();
}

void GlueCompressor::update(const Params& p) {
    bool on = std::lround(p.glueOn) == 1;
    if (on && !on_) reset();
    on_ = on;
    thr_ = p.glueThreshold;
    slope_ = 1.0 / std::max(1.0, p.glueRatio) - 1.0;
    auto_ = p.glueAuto >= 0.5;
    int os = int(clampd(std::lround(p.glueOs), 0, 2));
    os = os == 2 ? 4 : os == 1 ? 2 : 1;
    if (os != os_) for (auto& h : hist_) h[0] = h[1] = h[2] = 0;
    os_ = os;
    const double fr = fs_ * os_;  // le costanti di tempo valgono per i sotto-campioni
    att_ = timeCoef(std::max(0.05, p.glueAttack), fr);
    relF_ = timeCoef(auto_ ? 100.0 : p.glueRelease, fr);
    slowA_ = timeCoef(400.0, fr);
    slowR_ = timeCoef(1200.0, fr);
    hpOn_ = p.glueHpf >= 10;
    for (auto& h : hp_) h.setHighpass(fs_, std::max(10.0, p.glueHpf), M_SQRT1_2);
    mix_ = clampd(p.glueMix / 100.0, 0.0, 1.0);
    makeup_ = dbToLin(p.glueMakeup);
}

void Clipper::design(int M) {
    M_ = M;
    N_ = M * kTaps + 1;  // ritardo di gruppo (N-1)/2 per filtro: in tutto M*kTaps campioni veloci = kTaps campioni
    h_.assign(size_t(N_), 0.0);
    const double centre = (N_ - 1) / 2.0, beta = 7.0, fc = 0.92 / (2.0 * M);  // taglio a 0,92 di Nyquist originale
    auto i0 = [](double x) { double s = 1, t = 1, q = x * x / 4; for (int k = 1; k < 40; ++k) { t *= q / (double(k) * k); s += t; } return s; };
    double sum = 0;
    for (int k = 0; k < N_; ++k) {
        double t = k - centre, r = t / centre;
        double sinc = t == 0 ? 2 * fc : std::sin(2 * M_PI * fc * t) / (M_PI * t);
        h_[size_t(k)] = sinc * i0(beta * std::sqrt(std::max(0.0, 1 - r * r))) / i0(beta);
        sum += h_[size_t(k)];
    }
    for (double& v : h_) v /= sum;
    for (auto& c : ch_) { c.os.assign(size_t(2 * N_), 0.0); c.op = 0; }
}

void Clipper::prepare(double fs) {
    fs_ = fs;
    dcR_ = 1 - 2 * M_PI * 5 / fs;
    mRel_ = timeCoef(300, fs);
    drive_.setTime(20, fs);
    out_.setTime(20, fs);
    overHold_ = int(0.2 * fs);
    for (auto& d : dly_) d.assign(size_t(kTaps), 0.0);
    design(8);
    reset();
}

void Clipper::reset() {
    for (auto& c : ch_) {
        std::fill(std::begin(c.in), std::end(c.in), 0.0);
        std::fill(c.os.begin(), c.os.end(), 0.0);
        c.ip = c.op = 0;
        c.dcx = c.dcy = 0;
    }
    for (auto& d : dly_) std::fill(d.begin(), d.end(), 0.0);
    dp_ = 0;
    inPk_ = outPk_ = 0;
    overL_ = overR_ = 0;
    drive_.snap();
    out_.snap();
}

void Clipper::update(const Params& p) {
    bool on = std::lround(p.clipOn) == 1;
    drive_.set(dbToLin(p.clipGain));
    out_.set(dbToLin(p.clipOut));
    int M = p.clipOs >= 0.5 ? 8 : 4;
    if (M != M_) { design(M); reset(); }
    else if (on != on_) reset();
    on_ = on;
    thr_ = dbToLin(p.clipThreshold);
    inv_ = 1 / thr_;
    k_ = clampd(p.clipKnee / 100.0, 0.0, 1.0) * 0.5 + 1e-4;
    type_ = int(std::lround(p.clipType));
    asym_ = type_ == 1 ? 0.25 : 0.0;
}

void TransientShaper::update(const Params& p) {
    bool on = std::lround(p.transOn) == 1;
    if (on != on_) { eF_ = eS_ = eR_ = eM_ = 0; g_ = 1; os_.reset(); }
    on_ = on;
    att_ = clampd(p.transAttack / 100.0, -1.0, 1.0) * 1.0;  // fino a ±12 dB sui colpi
    sus_ = clampd(p.transSustain / 100.0, -1.0, 1.0) * 0.8;
    pump_ = clampd(p.transPump / 100.0, -1.0, 1.0) * 0.8;
    mix_.set(clampd(p.transMix / 100.0, 0.0, 1.0));
    clip_ = p.transClip >= 0.5;
    const double k = std::pow(2.0, (50.0 - clampd(p.transSpeed, 0, 100)) / 25.0);  // 50 -> 1
    aF_ = timeCoef(0.5 * k, fs_); aS_ = timeCoef(25 * k, fs_);
    rF_ = timeCoef(60 * k, fs_); rS_ = timeCoef(400 * k, fs_); rM_ = timeCoef(180 * k, fs_);
    sm_ = timeCoef(2, fs_);
}

void DeEsser::reset() {
    for (int c = 0; c < 2; ++c)
        for (auto* b : {&dHp_[c], &dLp_[c], &dHp2_[c], &dLp2_[c], &sib_[c], &voi_[c], &lv_[c], &lb_[c]}) b->reset();
    eH_ = eL_ = det_ = 0;
    avg_ = -15;
    cnt_ = 0;
    out_.snap();
    mix_.snap();
    coefs();
    resetV3();
}

void DeEsser::update(const Params& p) {
    bool on = std::lround(p.deessOn) == 1;
    bool restart = on && !on_;
    on_ = on;
    {   // 1.6: algoritmo; al cambio si riparte da zero (la v2 non usa niente della v3)
        bool v3 = std::lround(p.deessAlgo) == 1;
        if (v3 != v3_) restart = restart || on;
        v3_ = v3;
    }
    updateV3(p);
    solo_ = p.deessMode >= 0.5;
    auto_ = p.deessAuto >= 0.5;
    listen_ = int(clampd(std::lround(p.deessListen), 0, 2));
    // compatibilita': con la sensibilita' al valore di partenza vale la soglia della 1.2 (-30 dB = 50 %)
    double sens = std::fabs(p.deessSens - 50) < 1e-9 ? clampd(-p.deessThr * 100.0 / 60.0, 0, 100) : p.deessSens;
    fixedThr_ = 6 - 0.3 * sens;   // soglia del rapporto acuti/medi: 50 % -> -9 dB
    margin_ = 12 - 0.16 * sens;   // Auto: dB sopra la media mobile; 50 % -> +4 dB
    const double sm = clampd(p.deessSmooth / 100.0, 0.0, 1.0);
    att_ = timeCoef(0.5 + 4.5 * sm, fs_);
    rel_ = timeCoef(15 + 135 * sm, fs_);
    detA_ = timeCoef(0.5 + 2 * sm, fs_);
    detR_ = timeCoef(10 + 60 * sm, fs_);
    avgK_ = 1 - timeCoef(500, fs_);
    freq_ = safeFreq(p.deessFreq, fs_);
    q_ = solo_ ? 0.7 : 1.4;
    maxCut_ = clampd(p.deessAmount / 100.0, 0.0, 1.0) * p.deessRange;
    voiced_ = p.deessVoiced;
    out_.set(dbToLin(p.deessOut));
    mix_.set(clampd(p.deessMix / 100.0, 0.0, 1.0));
    for (int c = 0; c < 2; ++c) {
        dHp_[c].setHighpass(fs_, safeFreq(4000, fs_), M_SQRT1_2);
        dLp_[c].setLowpass(fs_, safeFreq(12000, fs_), M_SQRT1_2);
        dHp2_[c].setHighpass(fs_, 200, M_SQRT1_2);
        dLp2_[c].setLowpass(fs_, 3000, M_SQRT1_2);
        lb_[c].setBandpass(fs_, freq_, q_);
        designMatched(lv_[c], AnalogType::HighShelf, fs_, std::max(2500.0, 0.5 * freq_), M_SQRT1_2, voiced_);
    }
    if (restart) reset();
    else { cutDb_ = voiDb_ = 1e9; coefs(); }
}

// ---------- 1.6: de-esser v3 (vedi Processors.h) ----------
void DeEsser::updateV3(const Params& p) {
    V3& s = v3s_;
    const double fs = fs_;
    double lo = clampd(p.deessBandLo, 2000, 0.4 * fs), hi = clampd(p.deessBandHi, lo * 1.25, 0.45 * fs);
    if (hi < lo * 1.25) lo = hi / 1.25;  // frequenze di campionamento basse: la banda si stringe ma resta una banda
    s.dHp.setHighpass(fs, lo, M_SQRT1_2);
    s.dLp.setLowpass(fs, hi, M_SQRT1_2);
    s.qHp.copyCoefs(s.dHp);
    s.qLp.copyCoefs(s.dLp);
    // voce (vocali): 500 Hz - 0,55 x deessBandLo (2,5 kHz con la banda di partenza), lontano dalla coda bassa delle "s"
    const double vHi = std::max(1200.0, 0.55 * lo);
    s.vHp.setHighpass(fs, std::min(500.0, 0.4 * vHi), M_SQRT1_2);
    s.vLp.setLowpass(fs, vHi, M_SQRT1_2);
    s.aHp.setHighpass(fs, std::min(hi * 1.1, 0.45 * fs), M_SQRT1_2);
    // 4 sottobande logaritmiche dentro la banda: piattezza (rumore contro tono); peso = 1 / larghezza di banda
    const double r = std::pow(hi / lo, 0.25), q = std::sqrt(r) / (r - 1);
    for (int b = 0; b < 4; ++b) {
        double fc = lo * std::pow(r, b + 0.5);
        s.sub[b].setBandpass(fs, safeFreq(fc, fs), q);
        s.subW[b] = 1000.0 / fc;
    }
    // banda della riduzione: passa-banda a 0 dB centrato su deessFreq (dentro la banda), larghezza della banda
    const double fc = clampd(p.deessFreq, lo, hi);
    const double bq = clampd(fc / (hi - lo), 0.5, 3.0);
    for (int c = 0; c < 2; ++c) s.bp[c].setBandpass(fs, safeFreq(fc, fs), bq);
    // EQ delle parti sonore: mensola del primo ordine x + c x HP1(x) (a fase minima, senza ondulazioni)
    {
        const double K = std::tan(kPi * std::max(2500.0, 0.5 * fc) / fs);
        for (int c = 0; c < 2; ++c) s.sh[c].setNormalized(1, -1, 0, 1 + K, K - 1, 0);
        s.voiced = dbToLin(clampd(p.deessVoiced, -6, 6)) - 1;
    }
    s.hop = std::max(1, int(std::lround(fs / 1000.0)));
    const double hopMs = 1000.0 * s.hop / fs;
    s.percHops = int(std::lround(25 / hopMs));
    s.durHops = int(std::lround(300 / hopMs));
    s.kE = timeCoef(3, fs);
    s.kF = timeCoef(0.5, fs);
    s.holdK = std::exp(-hopMs / 250.0);
    const double sm = clampd(p.deessSmooth / 100.0, 0.0, 1.0);
    s.kA = timeCoef(2 + 4 * sm, fs);     // attacco 2-6 ms (4 ms a 50 %)
    s.kR = timeCoef(20 + 100 * sm, fs);  // rilascio 20-120 ms (70 ms a 50 %)
    s.kS = timeCoef(2, fs);              // secondo polo: niente spigoli nella curva del guadagno
    s.kD = timeCoef(5, fs);
    const double sens = clampd(p.deessSens, 0, 100);
    s.N = 18 - 0.12 * sens;              // livello naturale delle "s" sopra la mediana: 50 % -> 12 dB (rap italiano 11,7-14,5)
    s.fixedB = (6 - 0.3 * sens) - s.N;   // Auto spento: soglia fissa del rapporto come nella v2 (50 % -> -9 dB)
    s.slope = clampd(p.deessAmount / 100.0, 0.0, 1.0);
    s.maxCut = clampd(p.deessRange, 0, 12);
    s.thrLvl = clampd(p.deessThr, -60, 0);
}

void DeEsser::resetV3() {
    V3& s = v3s_;
    for (auto* b : {&s.dHp, &s.dLp, &s.qHp, &s.qLp, &s.vHp, &s.vLp, &s.aHp, &s.bp[0], &s.bp[1], &s.sh[0], &s.sh[1]}) b->reset();
    for (auto& b : s.sub) b.reset();
    s.eS = s.eQ = s.eV = s.eA = s.eSf = s.eVh = 0;
    for (auto& e : s.eSub) e = 0;
    s.B = s.TA = s.L = s.SQ = 0;
    s.T = s.N;
    s.cutTgt = s.detTgt = s.cut1 = s.cut = s.det = 0;
    s.cnt = s.perc = s.evtLen = s.active = s.hi = 0;
    s.bb = false;
    s.vAcc = s.mHp = s.mLp = s.vMod = 0;
    s.vPrev = -200;
    s.vCnt = 0;
    for (auto& h : s.hist) h = -200;
    for (auto& h : s.histV) h = -200;
    for (auto& h : s.held) h = 0;
    s.init = false;
}

// una misura ogni ~1 ms: rilevazione, soglie adattive, taglio voluto
void DeEsser::frameV3() {
    V3& s = v3s_;
    const double tiny = 1e-14;
    // presenza della voce (mix completo): modulazione sillabica delle vocali. Livello della banda 500 Hz - 2,5 kHz ogni
    // 10 ms, contorno filtrato 2,5-12 Hz, valore efficace su ~1 s. Rap e canto: 2-6 dB; beat e pad senza voce: ~1 dB
    s.vAcc += s.eV;
    if (++s.vCnt >= 10) {
        const double d = 10 * std::log10(s.vAcc / s.vCnt + tiny);
        s.vAcc = 0;
        s.vCnt = 0;
        if (s.vPrev < -150) s.vPrev = d;
        s.mHp = 0.8546 * (s.mHp + d - s.vPrev);  // passa-alto 2,5 Hz a 100 Hz
        s.vPrev = d;
        s.mLp = 0.4704 * s.mHp + 0.5296 * s.mLp;  // passa-basso 12 Hz
        s.vMod = s.mLp * s.mLp + 0.99 * (s.vMod - s.mLp * s.mLp);  // ~1 s
    }
    // riferimento delle vocali: massimo recente, ma durante una "s" solo in discesa (la "s" non alza il proprio riferimento)
    // (al massimo per la durata massima di una "s", poi si sblocca: niente deriva nelle pause lunghe)
    s.eVh = s.evtLen > 0 && s.evtLen < s.durHops ? s.eVh * s.holdK : std::max(s.eV, s.eVh * s.holdK);
    const double lvl = 10 * std::log10(s.eS + tiny);
    if (lvl < -85 || s.eVh < 1e-10) {  // silenzio o niente voce/medi: niente da fare
        s.cutTgt = s.detTgt = 0;
        s.evtLen = 0;
        return;
    }
    const double rS = 10 * std::log10((s.eS + tiny) / (std::max(s.eV, s.eVh) + tiny));
    const double tilt = 10 * std::log10((s.eA + tiny) / (s.eS + tiny));
    const double side = 10 * std::log10((s.eQ + tiny) / (s.eS + tiny));  // Side contro Mid nella banda
    if (!s.init) { s.B = rS - 3; s.TA = tilt; s.L = lvl; s.SQ = side; s.init = true; }
    ++s.active;
    const double base = auto_ ? s.B : s.fixedB;
    const double x = rS - base;               // prominenza sopra il fondo (dB)
    const double evtThr = s.N - 6;
    // forma: piattezza (media geometrica / aritmetica delle densita' delle 4 sottobande)
    double gm = 0, am = 0;
    for (int b = 0; b < 4; ++b) { double d = s.eSub[b] * s.subW[b] + tiny; gm += std::log(d); am += d; }
    const double flat = std::exp(gm / 4) / (am / 4);
    const double wFlat = clampd((flat - 0.15) / 0.25, 0.0, 1.0);
    // inclinazione: le "s" stanno sotto deessBandHi, piatti e hi-hat salgono oltre. Riferimento = fondo del brano,
    // limitato a [-4, 0] dB: un fondo molto brillante (hi-hat fitti) non deve far passare gli hi-hat come "s"
    const double wTilt = clampd(1.0 - (tilt - clampd(s.TA, -4.0, 0.0)) / 6.0, 0.0, 1.0);
    // attacco percussivo (hi-hat, rullante): l'energia della banda sale di oltre 15 dB in 3 ms quando e' gia' sopra
    // la soglia degli eventi (una fricativa impiega 10-40 ms). Peso basso finche' l'energia cala (al massimo 25 ms)
    const double lf = 10 * std::log10(s.eSf + tiny), lv = 10 * std::log10(s.eV + tiny);
    const double jump = lf - s.hist[(s.hi + 13) & 15];  // salita negli ultimi 3 ms
    const double dS = lf - s.hist[(s.hi + 1) & 15], dV = lv - s.histV[(s.hi + 1) & 15];  // ultimi 15 ms
    s.hist[s.hi] = lf;
    s.histV[s.hi] = lv;
    s.hi = (s.hi + 1) & 15;
    if (jump > 15 && x > evtThr && s.perc == 0) { s.perc = s.percHops; s.pk = lf; }
    // colpo a banda larga (rullante, clap, piatto): all'inizio dell'evento salgono insieme gli acuti e i medi delle
    // vocali (il rapporto acuti/medi quasi non cambia); in una "s" il rapporto sale di molto. Peso basso per tutto l'evento
    if (s.evtLen == 0) s.bb = false;
    if (x > evtThr && s.evtLen < 15 && dS > 6 && dV > 3 && dS - dV < 6) s.bb = true;
    if (s.perc > 0) {
        s.pk = std::max(s.pk, lf);
        // una "s" che coincide con un colpo resta forte: dopo 6 ms senza calo il peso torna pieno
        if (s.percHops - s.perc >= s.percHops / 4 && lf > s.pk - 1.0) s.perc = 0;
    }
    const double wPerc = s.perc > 0 ? 0.4 : 1.0;
    if (s.perc > 0) --s.perc;
    const bool inEvt = x > evtThr;
    s.evtLen = inEvt ? std::min(s.evtLen + 1, 4 * s.durHops) : 0;
    const double wDur = s.evtLen <= s.durHops ? 1.0 : clampd(1.0 - double(s.evtLen - s.durHops) / (0.66 * s.durHops), 0.0, 1.0);
    // mix completo: la voce sta al centro. Una "s" rende la banda piu' centrale del solito (Side/Mid sotto la sua
    // mediana), piatti e hi-hat larghi no. Sul brano di prova: "s" -10,5 dB sotto la mediana, il resto -0,1 dB
    // (una banda gia' molto centrale, Side/Mid sotto -12 dB, conta come centro anche senza beat intorno)
    const double ctr = std::min(side - s.SQ, side + 12.0);
    const double wC = solo_ ? 1.0 : clampd(0.25 - ctr / 6.0, 0.0, 1.0);
    // senza voce (modulazione sillabica sotto 1,2 dB: intro e finali col solo beat) il peso scende a 0,25
    const double wV = solo_ ? 1.0 : 0.25 + 0.75 * clampd((std::sqrt(s.vMod) - 1.2) / 1.0, 0.0, 1.0);
    const double w = wFlat * wTilt * wPerc * wDur * wC * wV * (s.bb ? 0.2 : 1.0);
    // soglie adattive: mediana del fondo e dell'inclinazione sui frame non sibilanti, livello tipico delle "s" su quelli sibilanti
    const double step = s.active < 1000 ? 0.1 : 0.02;  // dB per misura: veloce nel primo secondo, poi ~20 dB/s
    // fondo B: solo frame con le vocali presenti (medi entro 6 dB dal loro massimo recente): la scelta non dipende
    // dalla soglia (niente circolo vizioso) e le "s", dove le vocali spariscono, non lo sporcano
    const bool vowel = s.eV > 0.25 * s.eVh;
    if (vowel && !inEvt) s.B += step * (rS > s.B ? 0.5 : -0.5);
    s.L += step * (lvl > s.L ? 0.5 : -0.5);                   // livello tipico della banda (hi-hat e piatti fitti)
    if (!inEvt) s.SQ += step * (side > s.SQ ? 0.5 : -0.5);  // Side/Mid tipico della banda
    if (!inEvt || w < 0.3) {
        s.TA += step * (tilt > s.TA ? 0.5 : -0.5);
    } else if (w > 0.5) {
        s.T += 0.02 * (x > s.T ? 0.75 : -0.25);  // 75° percentile della prominenza delle "s" di questa voce
        s.T = clampd(s.T, evtThr, s.N + 12);
    }
    const double thrCut = auto_ ? clampd(s.T + 3, s.N - 3, s.N) : s.N;
    // ginocchio morbido di 4 dB, poi rapporto
    const double o = x - thrCut, K = 4;
    const double over = o <= -K / 2 ? 0.0 : o >= K / 2 ? o : (o + K / 2) * (o + K / 2) / (2 * K);
    // livello: soglia deessThr con ginocchio di 6 dB sotto (pieno alla soglia); e la "s" deve uscire dal livello tipico
    // della banda (sotto gli hi-hat non si sente)
    const double gate = clampd((lvl - (s.thrLvl - 6)) / 6.0, 0.0, 1.0) * clampd((lvl - s.L - 3) / 6.0, 0.0, 1.0);
    // tenuta di 8 ms sul massimo: il taglio voluto non segue la grana del rumore della "s" (niente tremolio del guadagno)
    s.held[s.hi & 7] = std::min(s.maxCut, s.slope * over) * w * gate;
    s.cutTgt = 0;
    for (double h : s.held) s.cutTgt = std::max(s.cutTgt, h);
    s.detTgt = clampd((x - evtThr) / 6.0, 0.0, 1.0) * w * gate;
}

// ricalcola le due curve dalla rilevazione (ogni 16 campioni, solo se cambiano di almeno 0,02 dB)
void DeEsser::coefs() {
    double cut = det_ * maxCut_, vo = (1 - det_) * voiced_;
    if (std::fabs(cut - cutDb_) > 0.02) {
        cutDb_ = cut;
        designMatched(sib_[0], AnalogType::Peak, fs_, freq_, q_, -cut);
        sib_[1].copyCoefs(sib_[0]);
    }
    if (std::fabs(vo - voiDb_) > 0.02) {
        voiDb_ = vo;
        designMatched(voi_[0], AnalogType::HighShelf, fs_, std::max(2500.0, 0.5 * freq_), M_SQRT1_2, vo);
        voi_[1].copyCoefs(voi_[0]);
    }
}

// 1.6: medio-bassi e medio-alti "passivi": un risonatore con Q = 2 x 0,2^larghezza. Esaltazione a poli fissi (in
// designMatched la campana ha i poli con Q = q A: con q = Qr / A restano a Qr qualunque sia il guadagno), taglio a zeri
// fissi con Q meta' (il taglio e' l'inverso esatto di un'esaltazione, quindi i suoi zeri sono i poli di quella).
static void passivePair(PassiveEq::Spec* s, double f, double boost, double cut, double width) {
    const double qr = 2.0 * std::pow(0.2, clampd(width, 0.1, 1.0));
    s[0] = {AnalogType::Peak, f, qr / std::pow(10.0, boost / 40.0), boost};
    s[1] = {AnalogType::Peak, f, 0.5 * qr / std::pow(10.0, cut / 40.0), -cut};
}

double PassiveEq::specs(const Params& p, int ch, Spec* s) {
    const bool R = ch == 1 && std::lround(p.peqMode) == 1 && std::lround(p.peqRLink) == 0;
    // ordine della cascata: le sei sezioni della 1.5 restano nello stesso ordine relativo (0, 1, 4, 5, 8, 9)
    s[0] = {AnalogType::LowShelf, R ? p.peqRLfFreq : p.peqLfFreq, 0.9, R ? p.peqRLfBoost : p.peqLfBoost};
    s[1] = {AnalogType::LowShelf, R ? p.peqRLcFreq : p.peqLcFreq, 0.5, -(R ? p.peqRLcCut : p.peqLcCut)};
    if (R) passivePair(s + 2, p.peqRLmFreq, p.peqRLmBoost, p.peqRLmCut, p.peqRLmQ);
    else passivePair(s + 2, p.peqLmFreq, p.peqLmBoost, p.peqLmCut, p.peqLmQ);
    s[4] = {AnalogType::Peak, R ? p.peqRMcFreq : p.peqMcFreq, 1.0, -(R ? p.peqRMcCut : p.peqMcCut)};
    s[5] = {AnalogType::Peak, R ? p.peqRMbFreq : p.peqMbFreq, 0.9, R ? p.peqRMbBoost : p.peqMbBoost};
    if (R) passivePair(s + 6, p.peqRHmFreq, p.peqRHmBoost, p.peqRHmCut, p.peqRHmQ);
    else passivePair(s + 6, p.peqHmFreq, p.peqHmBoost, p.peqHmCut, p.peqHmQ);
    s[8] = {AnalogType::Peak, R ? p.peqRHbFreq : p.peqHbFreq, 2.0 * std::pow(0.2, clampd(R ? p.peqRHbQ : p.peqHbQ, 0.1, 1.0)),
            R ? p.peqRHbBoost : p.peqHbBoost};
    s[9] = {AnalogType::HighShelf, R ? p.peqRHcFreq : p.peqHcFreq, 0.6, -(R ? p.peqRHcCut : p.peqHcCut)};
    return R ? p.peqROut : p.peqOut;
}

void PassiveEq::designSection(Biquad& b, const Spec& s, double fs) {
    designMatched(b, s.t, fs, clampd(s.f, 10.0, 0.49 * fs), s.q, s.db);
}

static bool sameSpec(const PassiveEq::Spec& a, const PassiveEq::Spec& b) { return a.f == b.f && a.q == b.q && a.db == b.db; }

std::complex<double> PassiveEq::responseOf(const Params& p, int ch, double fs, double f) {
    Spec s[kBands];
    std::complex<double> h = dbToLin(specs(p, ch, s));
    for (const Spec& x : s) {
        if (!(std::fabs(x.db) > 1e-4)) continue;
        Biquad b;
        designSection(b, x, fs);
        h *= b.response(fs, f);
    }
    return h;
}

std::complex<double> PassiveEq::response(double f, int ch) const {
    ch = ch ? 1 : 0;
    std::complex<double> h = out_[ch].tgt;
    for (const Spec& x : tgt_[ch]) {
        if (!(std::fabs(x.db) > 1e-4)) continue;
        Biquad b;
        designSection(b, x, fs_);
        h *= b.response(fs_, f);
    }
    return h;
}

void PassiveEq::designAll(bool snap) {
    for (int c = 0; c < 2; ++c)
        for (int k = 0; k < kBands; ++k) {
            if (snap) cur_[c][k] = tgt_[c][k];
            if (c == 1 && sameSpec(cur_[1][k], cur_[0][k])) band_[k][1].copyCoefs(band_[k][0]);
            else designSection(band_[k][c], cur_[c][k], fs_);
            act_[c][k] = std::fabs(cur_[c][k].db) > 1e-4 || std::fabs(tgt_[c][k].db) > 1e-4;
        }
}

void PassiveEq::reset() {
    for (auto& b : band_) for (auto& q : b) q.reset();
    for (auto& d : dc_) d.reset();
    out_[0].snap();
    out_[1].snap();
    if (moving_) designAll(true);
    moving_ = syncPending_ = false;
}

// un passo della corsa delle manopole (ogni kGlideBlock campioni): frequenza e Q in scala logaritmica, dB lineari
void PassiveEq::glide() {
    glideCnt_ = kGlideBlock;
    bool any = false;
    for (int c = 0; c < 2; ++c)
        for (int k = 0; k < kBands; ++k) {
            Spec& s = cur_[c][k];
            const Spec& t = tgt_[c][k];
            if (sameSpec(s, t)) continue;
            const double lf = glideK_ * std::log(s.f / t.f), lq = glideK_ * std::log(s.q / t.q), d = glideK_ * (s.db - t.db);
            if (std::fabs(lf) < 1e-4 && std::fabs(lq) < 1e-4 && std::fabs(d) < 0.005) s = t;
            else {
                s.f = t.f * std::exp(lf);
                s.q = t.q * std::exp(lq);
                s.db = t.db + d;
                any = true;
            }
            if (c == 1 && sameSpec(s, cur_[0][k])) band_[k][1].copyCoefs(band_[k][0]);
            else designSection(band_[k][c], s, fs_);
            act_[c][k] = std::fabs(s.db) > 1e-4 || std::fabs(t.db) > 1e-4;
        }
    moving_ = any;
    if (!any && syncPending_) syncRight();
}

// ritorno allo Stereo (o destro ricollegato): finita la corsa i coefficienti sono uguali, si allinea anche lo stato del
// canale destro, cosi' da qui in poi l = r in ingresso da' di nuovo l = r esatto in uscita
void PassiveEq::syncRight() {
    syncPending_ = false;
    if (sep_) return;
    for (int k = 0; k < kBands; ++k) {
        if (!sameSpec(cur_[1][k], cur_[0][k])) return;
    }
    for (int k = 0; k < kBands; ++k) {
        band_[k][1].z1 = band_[k][0].z1;
        band_[k][1].z2 = band_[k][0].z2;
        act_[1][k] = act_[0][k];
    }
    dc_[1].z1 = dc_[0].z1;
    dc_[1].z2 = dc_[0].z2;
    out_[1].cur = out_[0].cur;
}

void PassiveEq::update(const Params& p) {
    bool on = std::lround(p.peqOn) == 1;
    const bool sep = std::lround(p.peqMode) == 1 && std::lround(p.peqRLink) == 0;
    out_[0].set(dbToLin(specs(p, 0, tgt_[0])));
    out_[1].set(dbToLin(specs(p, 1, tgt_[1])));
    glideK_ = std::exp(-double(kGlideBlock) / (0.015 * fs_));
    const bool live = on && on_;  // acceso e gia' in funzione: i valori nuovi si raggiungono con la corsa
    if (live && sep_ && !sep) syncPending_ = true;
    sep_ = sep;
    if (on && !on_) reset();
    on_ = on;
    if (!live) {
        designAll(true);
        moving_ = syncPending_ = false;
    } else {
        bool diff = syncPending_;
        for (int c = 0; c < 2; ++c)
            for (int k = 0; k < kBands; ++k) diff = diff || !sameSpec(cur_[c][k], tgt_[c][k]);
        if (diff && !moving_) glideCnt_ = 1;
        moving_ = moving_ || diff;
    }
    for (auto& d : dc_) d.setHighpass(fs_, 5.0, M_SQRT1_2);
}

void ColorCompressor::update(const Params& p) {
    bool on = std::lround(p.colorOn) == 1;
    bool restart = on && !on_;
    on_ = on;
    thr_ = p.colorThreshold;
    ratio_ = std::max(1.0, p.colorRatio);
    slope0_ = 1 - 1 / ratio_;
    att_ = timeCoef(std::max(0.05, p.colorAttack), fs_);
    auto_ = p.colorAuto >= 0.5;
    relF_ = timeCoef(auto_ ? 80.0 : p.colorRelease, fs_);
    slowA_ = timeCoef(600.0, fs_);
    slowR_ = timeCoef(1500.0, fs_);
    ms_ = p.colorMs >= 0.5;
    for (auto& h : hp_) h.setHighpass(fs_, safeFreq(p.colorHpf, fs_), M_SQRT1_2);
    // colore: spinta fino a +12 dB nella curva, compensata (pendenza 1 nell'origine), dosata da colorDrive
    colour_ = clampd(p.colorDrive / 100.0, 0.0, 1.0);
    drive_ = dbToLin(12.0 * colour_);
    tb_ = std::tanh(kBias);
    comp_ = 1.0 / ((1 - tb_ * tb_) * drive_);
    for (auto& d : dc_) d.setHighpass(fs_ * Oversampler4::M, 5.0, M_SQRT1_2);
    mix_.set(clampd(p.colorMix / 100.0, 0.0, 1.0));
    makeup_.set(dbToLin(p.colorMakeup));
    if (restart) reset();
}

void MidSideEq::update(const Params& p) {
    on_ = p.msOn >= 0.5;
    bool lr = p.msMode >= 0.5;
    if (lr != lr_) reset();
    lr_ = lr;
    cutOn_ = p.bassMono >= 10;
    if (cutOn_) {  // Butterworth 4° ordine sul canale B (Side o destro)
        sHpA_.setHighpass(fs_, safeFreq(p.bassMono, fs_), 0.5411961);
        sHpB_.setHighpass(fs_, safeFreq(p.bassMono, fs_), 1.3065630);
    }
    double at = timeCoef(p.dynAttack, fs_), rt = timeCoef(p.dynRelease, fs_);
    mLs_.set(fs_, DynBand::LowShelf, p.msMidLowFreq, M_SQRT1_2, p.msMidLowGain, p.msMidLowDyn, p.msMidLowThr, at, rt);
    mPk_.set(fs_, DynBand::Peak, p.msMidFreq, p.msMidQ, p.msMidGain, p.msMidDyn, p.msMidThr, at, rt);
    mHs_.set(fs_, DynBand::HighShelf, p.msMidHighFreq, M_SQRT1_2, p.msMidHighGain, p.msMidHighDyn, p.msMidHighThr, at, rt);
    sPk_.set(fs_, DynBand::Peak, p.msSideFreq, p.msSideQ, p.msSideGain, p.msSideDyn, p.msSideThr, at, rt);
    sHs_.set(fs_, DynBand::HighShelf, p.msSideHighFreq, M_SQRT1_2, p.msSideHighGain, p.msSideHighDyn, p.msSideHighThr, at, rt);
}

void Limiter::prepare(double fs) {
    fs_ = fs;
    Lmax_ = std::max(1, int(std::lround(0.008 * fs)));  // anticipo massimo 8 ms: la latenza non cambia con il carattere
    delay_ = Lmax_ - 1 + kDet;
    dlSize_ = delay_ + 1;
    for (auto& d : dl_) d.assign(size_t(dlSize_), 0.0);
    dqCap_ = Lmax_ + 2;
    dqVal_.assign(size_t(dqCap_), 1.0);
    dqIdx_.assign(size_t(dqCap_), 0);
    box_.assign(size_t(Lmax_), 1.0);
    pkDl_.assign(size_t(Lmax_), 1.0);
    L_ = 0;
    setWindow(std::max(1, int(std::lround(0.005 * fs))));
    reset();
}

void Limiter::setWindow(int L) {
    L = std::clamp(L, 1, Lmax_);
    if (L == L_) return;
    L_ = L;
    D_ = Lmax_ - L_;
    std::fill(pkDl_.begin(), pkDl_.end(), 1.0);
    pkPos_ = 0;
    dqHead_ = dqTail_ = 0;
    std::fill(box_.begin(), box_.end(), 1.0);
    boxPos_ = 0;
    boxSum_ = L_;
}

void Limiter::update(const Params& p) {
    active_ = p.limiterOn >= 0.5;
    tpMode_ = int(std::lround(clampd(p.limiterTp, 0, 2)));
    for (auto& t : tpd_) t.setPhases(tpMode_ == 2 ? 8 : 4);
    type_ = int(std::lround(clampd(p.limiterType, 0, 2)));
    setWindow(int(std::lround((type_ == 1 ? 0.0015 : type_ == 2 ? 0.008 : 0.005) * fs_)));
    ceil_ = dbToLin(p.ceiling);
    relCoef_ = timeCoef(p.limiterRelease, fs_);
    auto_ = p.limiterAuto >= 0.5;
    susAtt_ = timeCoef(150, fs_);
    susRel_ = timeCoef(std::max(300.0, p.limiterRelease * 6), fs_);
    fastCoef_ = timeCoef(std::max(5.0, p.limiterRelease * 0.3), fs_);
    slowCoef_ = timeCoef(p.limiterRelease * 2.5, fs_);
}

void Limiter::reset() {
    for (auto& d : dl_) std::fill(d.begin(), d.end(), 0.0);
    for (auto& t : tpd_) t.reset();
    prevDet_[0] = prevDet_[1] = 0;
    dlPos_ = 0;
    dqHead_ = dqTail_ = 0;
    n_ = 0;
    std::fill(box_.begin(), box_.end(), 1.0);
    std::fill(pkDl_.begin(), pkDl_.end(), 1.0);
    pkPos_ = 0;
    boxPos_ = 0;
    boxSum_ = L_;
    rel_ = 1;
    sus_ = 1;
    lastGain_ = 1;
}

}  // namespace precision
