#include "precision/Chain.h"

#include <cmath>

namespace precision {

int Chain::instanceLatency(int m) {
    switch (moduleKind(m)) {
        case 1: return TransientShaper::latency();
        case 2: return Saturation::latency();
        case 3: return Clipper::kTaps;
        case 6: return ColorCompressor::latency();
        default: return 0;
    }
}
const int Chain::kMaxExtraLatency = 2 * (TransientShaper::latency() + Saturation::latency() + Clipper::kTaps + ColorCompressor::latency());

void Chain::prepare(double fs) {
    fs_ = fs;
    in_.prepare(fs);
    ms_.prepare(fs);
    eq_.prepare(fs);
    comp_.prepare(fs);
    width_.prepare(fs);
    deess_.prepare(fs);
    trans_.prepare(fs);
    sat_.prepare(fs);
    clip_.prepare(fs);
    glue_.prepare(fs);
    peq_.prepare(fs);
    color_.prepare(fs);
    for (int i = 0; i < 2; ++i) {
        deessX_[i].prepare(fs); transX_[i].prepare(fs); satX_[i].prepare(fs); clipX_[i].prepare(fs);
        glueX_[i].prepare(fs); peqX_[i].prepare(fs); colorX_[i].prepare(fs);
    }
    for (bool& b : extraIn_) b = false;
    lim_.prepare(fs);
    setParams(p_);
}

void Chain::setParams(const Params& p) {
    p_ = p;
    clampParams(p_);
    in_.update(p_);
    gain_ = dbToLin(p_.gain);
    solo_ = monitor_ ? int(std::lround(p_.msSolo)) : 0;
    soloLr_ = p_.msMode >= 0.5;
    ms_.update(p_);
    eq_.update(p_);
    comp_.update(p_);
    width_.update(p_);
    {
        Params q = p_;
        if (!monitor_) q.deessListen = 0;  // l'ascolto del de-esser e' solo per il monitor, come msSolo
        deess_.update(q);
    }
    trans_.update(p_);
    sat_.update(p_);
    clip_.update(p_);
    glue_.update(p_);
    peq_.update(p_);
    color_.update(p_);
    lim_.update(p_);
    // 1.6: istanze 2 e 3. Fuori dalla catena: niente aggiornamento, niente elaborazione, niente latenza. Quando un'istanza
    // entra nella catena riparte da zero (nessuno stato vecchio). I processori sono quelli dell'istanza 1, alimentati con
    // una copia dei parametri in cui i campi dell'istanza 1 hanno i valori dell'istanza N (applyInstance).
    extraLat_ = 0;
    for (int m = kBaseModCount; m < ModCount; ++m) {
        const int e = m - kBaseModCount;
        const bool in = moduleInChain(p_, m);
        if (in) {
            Params q = p_;
            applyInstance(p_, m, q);
            if (!monitor_) q.deessListen = 0;
            const int x = moduleInstance(m) - 2;
            switch (moduleKind(m)) {
                case 0: deessX_[x].update(q); if (!extraIn_[e]) deessX_[x].reset(); break;
                case 1: transX_[x].update(q); if (!extraIn_[e]) transX_[x].reset(); break;
                case 2: satX_[x].update(q); if (!extraIn_[e]) satX_[x].reset(); break;
                case 3: clipX_[x].update(q); if (!extraIn_[e]) clipX_[x].reset(); break;
                case 4: glueX_[x].update(q); if (!extraIn_[e]) glueX_[x].reset(); break;
                case 5: peqX_[x].update(q); if (!extraIn_[e]) peqX_[x].reset(); break;
                case 6: colorX_[x].update(q); if (!extraIn_[e]) colorX_[x].reset(); break;
            }
            extraLat_ += instanceLatency(m);
        }
        extraIn_[e] = in;
    }
    decodeChain(p_, order_);
    nRun_ = 0;
    for (int k = 0; k < ModCount; ++k)
        if (!isExtraModule(order_[k]) || extraIn_[order_[k] - kBaseModCount]) run_[nRun_++] = order_[k];
}

void Chain::reset() {
    in_.reset();
    ms_.reset();
    eq_.reset();
    comp_.reset();
    width_.reset();
    deess_.reset();
    trans_.reset();
    sat_.reset();
    clip_.reset();
    glue_.reset();
    peq_.reset();
    color_.reset();
    for (int i = 0; i < 2; ++i) {
        deessX_[i].reset(); transX_[i].reset(); satX_[i].reset(); clipX_[i].reset();
        glueX_[i].reset(); peqX_[i].reset(); colorX_[i].reset();
    }
    lim_.reset();
}

// ---------- Suite (docs/beta/SUITE.md): un solo modulo
int Chain::editionLatency() const {
    switch (edMod_) {
        case ModTrans: return TransientShaper::latency();
        case ModSat: return Saturation::latency();
        case ModClip: return clip_.latency();
        case ModColor: return ColorCompressor::latency();
        case kEditionLimiter: return extLim_ ? 0 : lim_.latency();
        default: return 0;
    }
}

// Stesse operazioni della catena completa (process) per il solo modulo: ingresso in double, modulo, guadagno e limiter
// (solo il Limiter), ascolto solo (M/S EQ), denormali, ritorno a float. Gli altri moduli della catena completa, spenti,
// sono identita' o pure linee di ritardo: l'uscita e' quella della catena completa anticipata della loro latenza.
void Chain::processEdition(float* l, float* r, int n) {
    for (int i = 0; i < n; ++i) {
        double a = l[i], b = r[i];
        switch (edMod_) {
            case kEditionInput: in_.process(a, b); break;
            case ModMs: ms_.process(a, b); break;
            case ModEq: eq_.process(a, b); break;
            case ModDeess: deess_.process(a, b); break;
            case ModComp: comp_.process(a, b); break;
            case ModTrans: trans_.process(a, b); break;
            case ModSat: sat_.process(a, b); break;
            case ModWidth: width_.process(a, b); break;
            case ModClip: clip_.process(a, b); break;
            case ModGlue: glue_.process(a, b); break;
            case ModPeq: peq_.process(a, b); break;
            case ModColor: color_.process(a, b); break;
            case kEditionLimiter:
                a *= gain_;
                b *= gain_;
                if (!extLim_) lim_.process(a, b);
                break;
            default: break;
        }
        if (!extLim_ && solo_) {  // ascolto di controllo (solo l'M/S EQ lo espone): come nella catena completa
            double m = soloLr_ ? (solo_ == 1 ? a : b) : (solo_ == 1 ? 0.5 * (a + b) : 0.5 * (a - b));
            a = b = m;
        }
        if (std::fabs(a) < 1e-25) a = 0;
        if (std::fabs(b) < 1e-25) b = 0;
        l[i] = float(a);
        r[i] = float(b);
    }
}

void Chain::process(float* l, float* r, int n) {
    if (edMod_ != kEditionNone) { processEdition(l, r, n); return; }
    for (int i = 0; i < n; ++i) {
        double a = l[i], b = r[i];
        in_.process(a, b);  // default: a * dbToLin(inputGain), identico alla 1.5
        for (int k = 0; k < nRun_; ++k) {
            switch (run_[k]) {
                case ModMs: ms_.process(a, b); break;
                case ModEq: eq_.process(a, b); break;
                case ModDeess: deess_.process(a, b); break;
                case ModComp: comp_.process(a, b); break;
                case ModTrans: trans_.process(a, b); break;
                case ModSat: sat_.process(a, b); break;
                case ModWidth: width_.process(a, b); break;
                case ModClip: clip_.process(a, b); break;
                case ModGlue: glue_.process(a, b); break;
                case ModPeq: peq_.process(a, b); break;
                case ModColor: color_.process(a, b); break;
                case ModDeess2: deessX_[0].process(a, b); break;
                case ModTrans2: transX_[0].process(a, b); break;
                case ModSat2: satX_[0].process(a, b); break;
                case ModClip2: clipX_[0].process(a, b); break;
                case ModGlue2: glueX_[0].process(a, b); break;
                case ModPeq2: peqX_[0].process(a, b); break;
                case ModColor2: colorX_[0].process(a, b); break;
                case ModDeess3: deessX_[1].process(a, b); break;
                case ModTrans3: transX_[1].process(a, b); break;
                case ModSat3: satX_[1].process(a, b); break;
                case ModClip3: clipX_[1].process(a, b); break;
                case ModGlue3: glueX_[1].process(a, b); break;
                case ModPeq3: peqX_[1].process(a, b); break;
                case ModColor3: colorX_[1].process(a, b); break;
            }
        }
        a *= gain_;
        b *= gain_;
        if (!extLim_) {  // 1.6: con il limiter esterno (MultiChain) limiter e ascolto solo li fa la catena multicanale
            lim_.process(a, b);
            if (solo_) {  // ascolto di controllo, in mono: solo Mid (o L) / solo Side (o R)
                double m = soloLr_ ? (solo_ == 1 ? a : b) : (solo_ == 1 ? 0.5 * (a + b) : 0.5 * (a - b));
                a = b = m;
            }
        }
        // evita i numeri denormali nelle code di silenzio
        if (std::fabs(a) < 1e-25) a = 0;
        if (std::fabs(b) < 1e-25) b = 0;
        l[i] = float(a);
        r[i] = float(b);
    }
}

Meters Chain::meters() const {
    Meters m;
    for (int b = 0; b < 3; ++b) m.compGrDb[b] = comp_.gainReductionDb(b);
    m.limiterGrDb = lim_.gainReductionDb();
    eq_.dynDb(m.eqDynDb);
    ms_.dynDb(m.msDynDb);
    m.deessDb = deess_.reductionDb();
    m.glueDb = glue_.grDb();
    m.clipGrDb = clip_.grDb();
    m.clipOver[0] = clip_.over(0) ? 1 : 0;
    m.clipOver[1] = clip_.over(1) ? 1 : 0;
    m.clipInDb = clip_.inPeakDb();
    m.clipOutDb = clip_.outPeakDb();
    m.colorGrDb = color_.grDb();
    m.deessDetect = deess_.detection();
    m.transGainDb = trans_.gainDb();
    trans_.scope(m.transScope);
    m.inPeakDb = in_.peakDb();
    m.inVuDb = in_.vuDb();
    m.inClip = in_.clip();
    m.inDrive = in_.drive();
    for (int e = 0; e < kExtraModCount; ++e) {
        if (!extraIn_[e]) continue;
        const int mod = kBaseModCount + e, x = moduleInstance(mod) - 2;
        double* d = m.inst[e];
        switch (moduleKind(mod)) {
            case 0: d[0] = deessX_[x].reductionDb(); d[1] = deessX_[x].detection(); break;
            case 1: d[0] = transX_[x].gainDb(); break;
            case 3:
                d[0] = clipX_[x].grDb(); d[2] = clipX_[x].over(0) ? 1 : 0; d[3] = clipX_[x].over(1) ? 1 : 0;
                d[4] = clipX_[x].inPeakDb(); d[5] = clipX_[x].outPeakDb();
                break;
            case 4: d[0] = glueX_[x].grDb(); break;
            case 6: d[0] = colorX_[x].grDb(); break;
            default: break;
        }
    }
    return m;
}

void metersToDyn(const Meters& m, double* d) {
    for (int k = 0; k < 4; ++k) d[k] = m.eqDynDb[k];
    for (int k = 0; k < 5; ++k) d[4 + k] = m.msDynDb[k];
    d[9] = m.deessDb;
    d[10] = m.glueDb;
    d[11] = m.clipGrDb;
    d[12] = m.clipOver[0];
    d[13] = m.clipOver[1];
    d[14] = m.colorGrDb;
    d[15] = m.deessDetect;
    d[16] = m.clipInDb;
    d[17] = m.clipOutDb;
    d[18] = m.transGainDb;
    for (int k = 0; k < 3 * TransientShaper::kScopeCols; ++k) d[19 + k] = m.transScope[k];
    d[kDynInput] = m.inPeakDb;
    d[kDynInput + 1] = m.inVuDb;
    d[kDynInput + 2] = m.inClip;
    d[kDynInput + 3] = m.inDrive;
    for (int e = 0; e < kExtraModCount; ++e)
        for (int k = 0; k < Meters::kInstMeters; ++k) d[kDynInst + e * Meters::kInstMeters + k] = m.inst[e][k];
}

}  // namespace precision
