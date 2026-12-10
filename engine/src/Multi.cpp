// FCP PRECISION 1.6 - multicanale (vedi Multi.h)
#include "precision/Multi.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

#include "precision/Analysis.h"
#include "precision/Json.h"
#include "precision/Loudness.h"
#include "precision/Resample.h"

namespace precision {

// ---------- formati
namespace {
using R = ChannelRole;

// peso BS.1770-4 (tabella 4) dalla posizione dell'altoparlante: 1,41 se |elevazione| < 30° e 60° <= |azimut| <= 120°
double bs1770Weight(double az, double el) {
    az = std::fabs(az);
    return (std::fabs(el) < 30 && az >= 60 && az <= 120) ? 1.41 : 1.0;
}

struct Spk { ChannelRole role; double az, el; bool lfe; };

ChannelLayout make(ChannelFormat f, const char* key, const char* order, bool masterable, std::initializer_list<Spk> spk) {
    ChannelLayout l;
    l.format = f;
    l.key = key;
    l.order = order;
    l.masterable = masterable;
    int i = 0;
    for (const Spk& s : spk) {
        l.role[i] = s.role;
        l.weight[i] = s.lfe ? 0.0 : bs1770Weight(s.az, s.el);
        if (s.role == R::C) l.centre = i;
        if (s.role == R::LFE) l.lfe = i;
        ++i;
    }
    l.n = i;
    auto idx = [&](ChannelRole r) { for (int k = 0; k < l.n; ++k) if (l.role[k] == r) return k; return -1; };
    // coppie simmetriche (sinistra, destra), nell'ordine del formato
    const ChannelRole pr[][2] = {{R::L, R::R}, {R::FL, R::FR}, {R::Ls, R::Rs}, {R::RL, R::RR}, {R::Lrs, R::Rrs}, {R::Ltf, R::Rtf}, {R::Ltr, R::Rtr}};
    for (auto& p : pr) {
        int a = idx(p[0]), b = idx(p[1]);
        if (a >= 0 && b >= 0) { l.pairL[l.pairs] = a; l.pairR[l.pairs] = b; ++l.pairs; }
    }
    return l;
}

ChannelLayout makeOther(ChannelFormat f, const char* key, const char* order, int n) {
    ChannelLayout l;
    l.format = f;
    l.key = key;
    l.order = order;
    l.n = n;
    for (int i = 0; i < n; ++i) { l.role[i] = R::Other; l.weight[i] = 1.0; }
    return l;
}

// posizioni [azimut, elevazione] di VIXER (SPK in src-spatial.js; azimut positivo = sinistra)
const ChannelLayout kLayouts[] = {
    makeOther(ChannelFormat::Unknown, "", "", 0),
    make(ChannelFormat::Mono, "mono", "C", true, {{R::C, 0, 0, false}}),
    make(ChannelFormat::Stereo, "stereo", "L R", true, {{R::L, 30, 0, false}, {R::R, -30, 0, false}}),
    make(ChannelFormat::Quad, "quad", "FL FR RR RL", true,
         {{R::FL, 45, 0, false}, {R::FR, -45, 0, false}, {R::RR, -135, 0, false}, {R::RL, 135, 0, false}}),
    make(ChannelFormat::S51, "5.1", "L R C LFE Ls Rs", true,
         {{R::L, 30, 0, false}, {R::R, -30, 0, false}, {R::C, 0, 0, false}, {R::LFE, 0, 0, true},
          {R::Ls, 110, 0, false}, {R::Rs, -110, 0, false}}),
    make(ChannelFormat::S71, "7.1", "L R C LFE Ls Rs Lrs Rrs", true,
         {{R::L, 30, 0, false}, {R::R, -30, 0, false}, {R::C, 0, 0, false}, {R::LFE, 0, 0, true},
          {R::Ls, 90, 0, false}, {R::Rs, -90, 0, false}, {R::Lrs, 150, 0, false}, {R::Rrs, -150, 0, false}}),
    make(ChannelFormat::S714, "7.1.4", "L R C LFE Ls Rs Lrs Rrs Ltf Rtf Ltr Rtr", true,
         {{R::L, 30, 0, false}, {R::R, -30, 0, false}, {R::C, 0, 0, false}, {R::LFE, 0, 0, true},
          {R::Ls, 90, 0, false}, {R::Rs, -90, 0, false}, {R::Lrs, 150, 0, false}, {R::Rrs, -150, 0, false},
          {R::Ltf, 45, 45, false}, {R::Rtf, -45, 45, false}, {R::Ltr, 135, 45, false}, {R::Rtr, -135, 45, false}}),
    makeOther(ChannelFormat::Hexa, "hexa", "1 FL 2 FR 3 R 4 RR 5 RL 6 L", 6),
    makeOther(ChannelFormat::Octo, "octo", "1-8 clockwise from front left", 8),
    makeOther(ChannelFormat::Foa, "foa", "W Y Z X (AmbiX)", 4),
    makeOther(ChannelFormat::Fuma, "fuma", "W X Y Z (FuMa)", 4),
    makeOther(ChannelFormat::Hoa2, "hoa2", "ACN 0-8 (AmbiX)", 9),
    makeOther(ChannelFormat::Hoa3, "hoa3", "ACN 0-15 (AmbiX)", 16),
};
}  // namespace

const ChannelLayout& channelLayout(ChannelFormat f) {
    int i = int(f);
    if (i < 0 || i >= int(sizeof kLayouts / sizeof kLayouts[0])) i = 0;
    return kLayouts[i];
}

ChannelFormat formatFromKey(const std::string& key) {
    for (const auto& l : kLayouts)
        if (l.format != ChannelFormat::Unknown && key == l.key) return l.format;
    if (key == "5-1") return ChannelFormat::S51;
    if (key == "7-1") return ChannelFormat::S71;
    if (key == "7-1-4") return ChannelFormat::S714;
    return ChannelFormat::Unknown;
}

ChannelFormat formatForCount(int n) {
    switch (n) {
        case 1: return ChannelFormat::Mono;
        case 2: return ChannelFormat::Stereo;
        case 4: return ChannelFormat::Quad;
        case 6: return ChannelFormat::S51;
        case 8: return ChannelFormat::S71;
        case 12: return ChannelFormat::S714;
        default: return ChannelFormat::Unknown;
    }
}

const char* roleName(ChannelRole r) {
    static const char* const k[] = {"C", "L", "R", "LFE", "Ls", "Rs", "Lrs", "Rrs", "Ltf", "Rtf", "Ltr", "Rtr", "FL", "FR", "RR", "RL", "?"};
    int i = int(r);
    return (i >= 0 && i <= int(ChannelRole::Other)) ? k[i] : "?";
}

std::string notMasterableReason(ChannelFormat f, int channels) {
    switch (f) {
        case ChannelFormat::Mono: case ChannelFormat::Stereo: case ChannelFormat::Quad:
        case ChannelFormat::S51: case ChannelFormat::S71: case ChannelFormat::S714:
            return "";
        case ChannelFormat::Hexa: case ChannelFormat::Octo:
            return std::string("This file is a ") + channelLayout(f).key +
                   " ring: PRECISION masters mono, stereo, quad, 5.1, 7.1 and 7.1.4 only (no channel pairing is defined for rings).";
        case ChannelFormat::Foa: case ChannelFormat::Fuma: case ChannelFormat::Hoa2: case ChannelFormat::Hoa3:
            return "This file is Ambisonics (B-format): a mastering chain would damage the spatial encoding. "
                   "Master the decoded speaker feeds instead.";
        default:
            return "Unsupported channel count (" + std::to_string(channels) +
                   "): PRECISION reads mono, stereo, quad (4), 5.1 (6), 7.1 (8) and 7.1.4 (12).";
    }
}

// ---------- maschere WAV
namespace {
constexpr uint32_t kFL = 0x1, kFR = 0x2, kFC = 0x4, kLF = 0x8, kBL = 0x10, kBR = 0x20, kSL = 0x200, kSR = 0x400;
constexpr uint32_t kTFL = 0x1000, kTFR = 0x4000, kTBL = 0x8000, kTBR = 0x20000;
constexpr uint32_t kMask51 = kFL | kFR | kFC | kLF | kBL | kBR;               // 0x3F
constexpr uint32_t kMask51Side = kFL | kFR | kFC | kLF | kSL | kSR;           // 0x60F
constexpr uint32_t kMask71 = kMask51 | kSL | kSR;                             // 0x63F: FL FR FC LFE BL BR SL SR
constexpr uint32_t kMask714 = kMask71 | kTFL | kTFR | kTBL | kTBR;            // 0x2D63F
constexpr uint32_t kMaskQuad = kFL | kFR | kBL | kBR;                         // 0x33: FL FR BL BR
constexpr uint32_t kMaskQuadSide = kFL | kFR | kSL | kSR;                     // 0x603
}  // namespace

bool formatFromWavMask(int channels, uint32_t mask, ChannelFormat& f, int* perm) {
    for (int i = 0; i < channels && i < ChannelLayout::kMaxDescribed; ++i) perm[i] = i;
    if (channels == 1) { f = ChannelFormat::Mono; return true; }
    if (channels == 2) { f = ChannelFormat::Stereo; return true; }  // come nella 1.5: due canali sono stereo
    if (mask == 0) { f = formatForCount(channels); return f != ChannelFormat::Unknown; }
    if (channels == 4 && (mask == kMaskQuad || mask == kMaskQuadSide)) {
        // file FL FR BL BR -> anello di VIXER FL FR RR RL
        f = ChannelFormat::Quad;
        perm[2] = 3; perm[3] = 2;
        return true;
    }
    if (channels == 6 && (mask == kMask51 || mask == kMask51Side)) { f = ChannelFormat::S51; return true; }
    if (channels == 8 && mask == kMask71) {
        // file L R C LFE BL BR SL SR: BL/BR = Lrs/Rrs, SL/SR = Ls/Rs
        f = ChannelFormat::S71;
        perm[4] = 6; perm[5] = 7; perm[6] = 4; perm[7] = 5;
        return true;
    }
    if (channels == 12 && mask == kMask714) {
        f = ChannelFormat::S714;
        perm[4] = 6; perm[5] = 7; perm[6] = 4; perm[7] = 5;
        return true;
    }
    f = ChannelFormat::Unknown;
    return false;
}

uint32_t wavMaskFor(ChannelFormat f, int* fileToVixer) {
    const int n = channelLayout(f).n;
    for (int i = 0; i < n; ++i) fileToVixer[i] = i;
    switch (f) {
        case ChannelFormat::S51: return kMask51;
        case ChannelFormat::S71:
            fileToVixer[4] = 6; fileToVixer[5] = 7; fileToVixer[6] = 4; fileToVixer[7] = 5;
            return kMask71;
        case ChannelFormat::S714:
            fileToVixer[4] = 6; fileToVixer[5] = 7; fileToVixer[6] = 4; fileToVixer[7] = 5;
            return kMask714;
        case ChannelFormat::Quad:
            // 1.6 render: maschera standard FL FR BL BR (0x33), come la leggono le DAW; nel file BL = RL (posizione
            // VIXER 3) e BR = RR (posizione 2). readWavMulti la riporta all'anello di VIXER.
            fileToVixer[2] = 3; fileToVixer[3] = 2;
            return kMaskQuad;
        default: return 0;  // mono, stereo, anelli e Ambisonics
    }
}

AudioBuffer frontPair(const MultiBuffer& m) {
    AudioBuffer a;
    a.sampleRate = m.sampleRate;
    if (m.ch.empty()) return a;
    const ChannelLayout& lay = channelLayout(m.format);
    int il = 0, ir = m.channels() > 1 ? 1 : 0;
    if (lay.pairs > 0) { il = lay.pairL[0]; ir = lay.pairR[0]; }
    else if (lay.centre >= 0) il = ir = lay.centre;
    a.l = m.ch[size_t(il)];
    a.r = m.ch[size_t(ir)];
    return a;
}

// ---------- limiter collegato: stesso algoritmo di Limiter (Processors.cpp), N canali
void MultiLimiter::prepare(double fs, int channels) {
    nch_ = std::max(1, std::min(kMaxCh, channels));
    fs_ = fs;
    Lmax_ = std::max(1, int(std::lround(0.008 * fs)));
    delay_ = Lmax_ - 1 + kDet;
    dlSize_ = delay_ + 1;
    for (int c = 0; c < kMaxCh; ++c) dl_[c].assign(c < nch_ ? size_t(dlSize_) : 0, 0.0);
    dqCap_ = Lmax_ + 2;
    dqVal_.assign(size_t(dqCap_), 1.0);
    dqIdx_.assign(size_t(dqCap_), 0);
    box_.assign(size_t(Lmax_), 1.0);
    pkDl_.assign(size_t(Lmax_), 1.0);
    L_ = 0;
    setWindow(std::max(1, int(std::lround(0.005 * fs))));
    reset();
}

void MultiLimiter::setWindow(int L) {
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

void MultiLimiter::update(const Params& p) {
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

void MultiLimiter::reset() {
    for (int c = 0; c < nch_; ++c) std::fill(dl_[c].begin(), dl_[c].end(), 0.0);
    for (auto& t : tpd_) t.reset();
    std::fill(prevDet_, prevDet_ + kMaxCh, 0.0);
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

void MultiLimiter::process(double* x) {
    double pk = 0;
    if (tpMode_ > 0) {
        for (int c = 0; c < nch_; ++c) {
            double d = tpd_[c].process(x[c]);
            pk = std::max(pk, std::max(d, prevDet_[c]));
            prevDet_[c] = d;
        }
    }
    int k = dlPos_ - kDet; if (k < 0) k += dlSize_;
    for (int c = 0; c < nch_; ++c) dl_[c][size_t(dlPos_)] = x[c];
    for (int c = 0; c < nch_; ++c) pk = std::max(pk, std::fabs(dl_[c][size_t(k)]));
    double gt = (active_ && pk > ceil_) ? ceil_ / pk : 1.0;
    if (D_ > 0) {
        double d = pkDl_[size_t(pkPos_)];
        pkDl_[size_t(pkPos_)] = gt;
        if (++pkPos_ == D_) pkPos_ = 0;
        gt = d;
    }
    while (dqTail_ != dqHead_) {
        int last = dqTail_ == 0 ? dqCap_ - 1 : dqTail_ - 1;
        if (dqVal_[size_t(last)] >= gt) dqTail_ = last; else break;
    }
    dqVal_[size_t(dqTail_)] = gt;
    dqIdx_[size_t(dqTail_)] = n_;
    dqTail_ = (dqTail_ + 1) % dqCap_;
    while (dqIdx_[size_t(dqHead_)] <= n_ - L_) dqHead_ = (dqHead_ + 1) % dqCap_;
    double mn = dqVal_[size_t(dqHead_)];

    double rr;
    if (auto_) {
        sus_ = mn + (mn < sus_ ? susAtt_ : susRel_) * (sus_ - mn);
        rr = rel_ < sus_ ? sus_ - (sus_ - rel_) * fastCoef_ : 1.0 - (1.0 - rel_) * slowCoef_;
    } else {
        rr = 1.0 - (1.0 - rel_) * relCoef_;
    }
    rel_ = std::min(rr, mn);

    boxSum_ += rel_ - box_[size_t(boxPos_)];
    box_[size_t(boxPos_)] = rel_;
    if (++boxPos_ == L_) boxPos_ = 0;
    if ((n_ & 0xFFFF) == 0) { boxSum_ = 0; for (int i = 0; i < L_; ++i) boxSum_ += box_[size_t(i)]; }
    double g = std::min(1.0, boxSum_ / L_);
    lastGain_ = g;

    int o = dlPos_ - delay_; if (o < 0) o += dlSize_;
    for (int c = 0; c < nch_; ++c) x[c] = dl_[c][size_t(o)] * g;
    if (++dlPos_ == dlSize_) dlPos_ = 0;
    ++n_;
}

// ---------- catena multicanale
MultiChain::MultiChain() = default;
MultiChain::~MultiChain() = default;

bool MultiChain::prepare(double fs, ChannelFormat f, int maxBlock, std::string* err) {
    ready_ = false;
    const ChannelLayout& lay = channelLayout(f);
    if (!lay.masterable || f == ChannelFormat::Stereo || lay.n > ChannelLayout::kMaxChannels) {
        if (err) *err = f == ChannelFormat::Stereo ? "stereo uses Chain" : notMasterableReason(f, lay.n);
        return false;
    }
    lay_ = lay;
    fs_ = fs > 0 ? fs : 48000;
    maxBlock_ = std::max(16, maxBlock);
    mono_ = f == ChannelFormat::Mono;
    pairs_.clear();
    for (int k = 0; k < lay_.pairs; ++k) {
        pairs_.emplace_back(new Chain());
        pairs_.back()->setEditionModule(edMod_);
        pairs_.back()->setExternalLimiter(true);
        pairs_.back()->prepare(fs_);
    }
    centre_.reset();
    lfe_.reset();
    if (lay_.centre >= 0) {
        centre_.reset(new Chain());
        centre_->setEditionModule(edMod_);
        centre_->setExternalLimiter(!mono_);  // mono: Chain completa con il suo limiter (l = r)
        centre_->prepare(fs_);
    }
    if (lay_.lfe >= 0) {
        lfe_.reset(new Chain());
        lfe_->setEditionModule(edMod_);
        lfe_->setExternalLimiter(true);
        lfe_->prepare(fs_);
    }
    if (!mono_) lim_.prepare(fs_, lay_.n);
    scratch_.assign(size_t(maxBlock_), 0.0f);
    Chain probe;
    probe.setEditionModule(edMod_);
    probe.setExternalLimiter(true);
    probe.prepare(fs_);
    preLat_ = probe.latencyBeforeLimiter();
    // 1.6: la latenza cresce con le istanze 2 e 3 sovracampionate (Chain::latency): ritardo dell'LFE della misura massima,
    // letto a preLat_ campioni (stessa uscita di prima quando preLat_ non cambia)
    preLatMax_ = preLat_ + Chain::kMaxExtraLatency;
    lfeDl_.assign(size_t(preLatMax_ + 1), 0.0f);
    lfeDlPos_ = 0;
    ready_ = true;
    setParams(p_);
    return true;
}

void MultiChain::setParams(const Params& p) {
    p_ = p;
    clampParams(p_);
    const double* tr[12] = {&p_.mcTrim1, &p_.mcTrim2, &p_.mcTrim3, &p_.mcTrim4, &p_.mcTrim5, &p_.mcTrim6,
                            &p_.mcTrim7, &p_.mcTrim8, &p_.mcTrim9, &p_.mcTrim10, &p_.mcTrim11, &p_.mcTrim12};
    for (int c = 0; c < ChannelLayout::kMaxChannels; ++c) trim_[c] = dbToLin(*tr[c]);
    lfeFull_ = p_.mcLfe >= 0.5;
    solo_ = monitor_ ? int(std::lround(p_.msSolo)) : 0;
    soloLr_ = p_.msMode >= 0.5;
    if (!ready_) return;
    for (auto& c : pairs_) c->setParams(p_);
    if (centre_) centre_->setParams(p_);
    if (lfe_) lfe_->setParams(p_);
    if (!mono_) lim_.update(p_);
    // 1.6: stessa latenza su tutte le Chain (stessi parametri); cambia solo con le istanze 2 e 3
    if (!pairs_.empty()) preLat_ = pairs_[0]->latencyBeforeLimiter();
    else if (centre_) preLat_ = centre_->latencyBeforeLimiter();
}

void MultiChain::setMonitorSolo(bool on) {
    monitor_ = on;
    for (auto& c : pairs_) c->setMonitorSolo(on);
    if (centre_) centre_->setMonitorSolo(on);
    if (lfe_) lfe_->setMonitorSolo(on);
    setParams(p_);
}

void MultiChain::reset() {
    for (auto& c : pairs_) c->reset();
    if (centre_) centre_->reset();
    if (lfe_) lfe_->reset();
    if (!mono_ && ready_) lim_.reset();
    std::fill(lfeDl_.begin(), lfeDl_.end(), 0.0f);
    lfeDlPos_ = 0;
}

int MultiChain::latency() const {
    if (centre_ && mono_) return centre_->latency();
    return preLat_ + (linkedLimiter() ? lim_.latency() : 0);
}

int MultiChain::maxLatency() const {
    if (centre_ && mono_) return centre_->maxLatency();
    return preLatMax_ + (linkedLimiter() ? lim_.latency() : 0);
}

void MultiChain::process(float* const* ch, int n) {
    if (!ready_) return;
    float* sub[ChannelLayout::kMaxChannels];
    for (int done = 0; done < n;) {
        int len = std::min(maxBlock_, n - done);
        for (int c = 0; c < lay_.n; ++c) sub[c] = ch[c] + done;
        processBlock(sub, len);
        done += len;
    }
}

void MultiChain::processBlock(float* const* ch, int n) {
    const int N = lay_.n;
    // livello di ogni canale (mcTrim, ordine del formato)
    for (int c = 0; c < N; ++c)
        if (trim_[c] != 1.0)
            for (int i = 0; i < n; ++i) ch[c][i] = float(ch[c][i] * trim_[c]);
    // coppie simmetriche: una Chain stereo ciascuna (senza limiter)
    for (int k = 0; k < lay_.pairs; ++k) pairs_[size_t(k)]->process(ch[lay_.pairL[k]], ch[lay_.pairR[k]], n);
    // centro in mono: l = r = C, si tiene l
    if (centre_) {
        float* c = ch[lay_.centre];
        std::copy(c, c + n, scratch_.begin());
        centre_->process(c, scratch_.data(), n);
    }
    if (mono_) return;  // mono: la Chain del centro ha gia' fatto limiter e ascolto solo
    // LFE: catena mono completa (mcLfe = 1) oppure solo ritardo pari alla latenza prima del limiter
    if (lay_.lfe >= 0) {
        float* x = ch[lay_.lfe];
        if (lfeFull_) {
            std::copy(x, x + n, scratch_.begin());
            lfe_->process(x, scratch_.data(), n);
        } else if (preLat_ > 0) {
            const int S = int(lfeDl_.size());
            for (int i = 0; i < n; ++i) {
                lfeDl_[size_t(lfeDlPos_)] = x[i];
                int r = lfeDlPos_ - preLat_;
                if (r < 0) r += S;
                x[i] = lfeDl_[size_t(r)];
                if (++lfeDlPos_ == S) lfeDlPos_ = 0;
            }
        }
    }
    // limiter collegato: stesso guadagno su tutti i canali, poi l'ascolto solo (Mid/Side o L/R) per coppia
    double fr[ChannelLayout::kMaxChannels];
    for (int i = 0; i < n; ++i) {
        for (int c = 0; c < N; ++c) fr[c] = ch[c][i];
        if (linkedLimiter()) lim_.process(fr);  // Suite: solo l'edizione Limiter (e la catena completa)
        if (solo_) {
            for (int k = 0; k < lay_.pairs; ++k) {
                double a = fr[lay_.pairL[k]], b = fr[lay_.pairR[k]];
                double m = soloLr_ ? (solo_ == 1 ? a : b) : (solo_ == 1 ? 0.5 * (a + b) : 0.5 * (a - b));
                fr[lay_.pairL[k]] = fr[lay_.pairR[k]] = m;
            }
            // centro e LFE come una coppia con l = r: Side = 0
            if (!soloLr_ && solo_ == 2) {
                if (lay_.centre >= 0) fr[lay_.centre] = 0;
                if (lay_.lfe >= 0) fr[lay_.lfe] = 0;
            }
        }
        for (int c = 0; c < N; ++c) {
            double v = fr[c];
            if (std::fabs(v) < 1e-25) v = 0;
            ch[c][i] = float(v);
        }
    }
}

Meters MultiChain::meters() const {
    Meters m;
    if (!pairs_.empty()) m = pairs_[0]->meters();
    else if (centre_) m = centre_->meters();
    if (!mono_) m.limiterGrDb = lim_.gainReductionDb();
    return m;
}

double MultiChain::limiterGainDb() const {
    if (mono_ && centre_) return centre_->meters().limiterGrDb;
    return lim_.gainReductionDb();
}

// ---------- rendering offline
bool renderMulti(const MultiBuffer& in, const Params& p, MultiBuffer& out, std::string& err) {
    if (in.format == ChannelFormat::Stereo && in.channels() == 2) {
        AudioBuffer a, o;
        if (!toStereo(in, a, err)) return false;
        o = render(a, p);  // percorso 1.5
        out = fromStereo(o);
        return true;
    }
    if (in.channels() != channelLayout(in.format).n) { err = "channel count does not match the layout"; return false; }
    MultiChain mc;
    mc.setMonitorSolo(false);  // l'ascolto solo non finisce mai nel file
    if (!mc.prepare(in.sampleRate, in.format, 4096, &err)) return false;
    mc.setParams(p);
    const int N = in.channels();
    const size_t n = in.frames(), lat = size_t(mc.latency());
    out = MultiBuffer();
    out.sampleRate = in.sampleRate;
    out.format = in.format;
    out.ch.assign(size_t(N), std::vector<float>(n, 0.0f));
    const size_t block = 4096;
    std::vector<std::vector<float>> buf(static_cast<size_t>(N), std::vector<float>(block));
    float* ptr[ChannelLayout::kMaxChannels];
    for (int c = 0; c < N; ++c) ptr[c] = buf[size_t(c)].data();
    for (size_t pos = 0; pos < n + lat; pos += block) {
        size_t len = std::min(block, n + lat - pos);
        for (int c = 0; c < N; ++c)
            for (size_t i = 0; i < len; ++i) { size_t k = pos + i; buf[size_t(c)][i] = k < n ? in.ch[size_t(c)][k] : 0.0f; }
        mc.process(ptr, int(len));
        for (int c = 0; c < N; ++c)
            for (size_t i = 0; i < len; ++i) {
                size_t k = pos + i;
                if (k >= lat && k - lat < n) out.ch[size_t(c)][k - lat] = buf[size_t(c)][i];
            }
    }
    return true;
}

// ---------- render su file
bool resampleMulti(const MultiBuffer& in, double outRate, MultiBuffer& out, std::string& err) {
    MultiBuffer rs;
    rs.format = in.format;
    rs.sampleRate = in.sampleRate;
    // a coppie con il convertitore stereo (canali indipendenti: la coppia serve solo a riusarlo; mono e canale
    // dispari: l = r, si tiene l)
    for (int c = 0; c < in.channels(); c += 2) {
        AudioBuffer pin, pout;
        pin.sampleRate = in.sampleRate;
        pin.l = in.ch[size_t(c)];
        pin.r = c + 1 < in.channels() ? in.ch[size_t(c + 1)] : in.ch[size_t(c)];
        if (!resample(pin, outRate, pout, err)) return false;
        rs.sampleRate = pout.sampleRate;
        rs.ch.push_back(std::move(pout.l));
        if (c + 1 < in.channels()) rs.ch.push_back(std::move(pout.r));
    }
    out = std::move(rs);
    return true;
}

bool isWavOutputPath(const std::string& path) {
    size_t slash = path.find_last_of("/\\"), dot = path.find_last_of('.');
    if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) return false;
    std::string e = path.substr(dot + 1);
    for (char& c : e) c = char(std::tolower((unsigned char)c));
    return e == "wav" || e == "wave";
}

bool writeMasterFile(const std::string& path, const MultiBuffer& rendered, const MasterFileOptions& o, std::string& err,
                     MultiBuffer* written) {
    if (!isWavOutputPath(path)) {
        err = "PRECISION writes WAV files only (multichannel as WAVE_FORMAT_EXTENSIBLE with the channel mask): "
              "name the output .wav";
        return false;
    }
    if (o.bits != 16 && o.bits != 24 && o.bits != 32) { err = "output bit depth: 16, 24 or 32 (float)"; return false; }
    if (rendered.ch.empty() || rendered.frames() == 0) { err = "no audio"; return false; }
    if (!formatMasterable(rendered.format)) { err = notMasterableReason(rendered.format, rendered.channels()); return false; }
    if (rendered.channels() != channelLayout(rendered.format).n) { err = "channel count does not match the layout"; return false; }
    const MultiBuffer* src = &rendered;
    MultiBuffer rs;
    if (o.sampleRate > 0 && std::lround(o.sampleRate) != std::lround(rendered.sampleRate)) {
        if (!resampleMulti(rendered, o.sampleRate, rs, err)) return false;
        src = &rs;
    }
    if (!writeWavMulti(path, *src, o.bits, o.dither, err, o.noiseShaping)) return false;
    if (written) *written = src == &rs ? std::move(rs) : rendered;
    return true;
}

// ---------- misure
MultiMeasure measureMulti(const MultiBuffer& m) {
    MultiMeasure r;
    r.format = m.format;
    r.channels = m.channels();
    if (m.ch.empty() || m.frames() == 0) return r;
    const ChannelLayout& lay = channelLayout(m.format);
    const int N = std::min(m.channels(), MultiLoudnessMeter::kMaxCh);
    double w[MultiLoudnessMeter::kMaxCh];
    for (int c = 0; c < N; ++c) w[c] = lay.n == m.channels() ? lay.weight[c] : 1.0;
    std::vector<const float*> ptr(static_cast<size_t>(N));
    for (int c = 0; c < N; ++c) ptr[size_t(c)] = m.ch[size_t(c)].data();
    {
        MultiLoudnessMeter mm;
        mm.prepare(m.sampleRate, N, w);
        mm.process(ptr.data(), int(m.frames()));
        r.integrated = mm.integrated();
        r.shortTermMax = mm.shortTermMax();
        r.lra = mm.loudnessRange();
        r.truePeakDb = mm.truePeakDb();
        r.samplePeakDb = mm.samplePeakDb();
    }
    for (int c = 0; c < N; ++c) {
        MultiLoudnessMeter one;
        double w1 = 1.0;
        one.prepare(m.sampleRate, 1, &w1);
        const float* p1 = m.ch[size_t(c)].data();
        one.process(&p1, int(m.frames()));
        ChannelStats s;
        s.samplePeakDb = one.channelSamplePeakDb(0);
        s.truePeakDb = one.channelTruePeakDb(0);
        s.integrated = one.integrated();
        r.perChannel.push_back(s);
    }
    return r;
}

std::string multiMeasureToJson(const MultiMeasure& m) {
    auto num = [](double v) {
        char b[32];
        if (!std::isfinite(v)) return std::string("null");
        std::snprintf(b, sizeof b, "%.2f", v);
        return std::string(b);
    };
    const ChannelLayout& lay = channelLayout(m.format);
    std::string s = "{\"layout\":" + JsonWriter::quote(lay.key) + ",\"channels\":" + std::to_string(m.channels) +
                    ",\"integrated\":" + num(m.integrated) + ",\"shortTermMax\":" + num(m.shortTermMax) +
                    ",\"lra\":" + num(m.lra) + ",\"truePeak\":" + num(m.truePeakDb) + ",\"samplePeak\":" + num(m.samplePeakDb) +
                    ",\"perChannel\":[";
    for (size_t c = 0; c < m.perChannel.size(); ++c) {
        const ChannelStats& x = m.perChannel[c];
        std::string name = (lay.n == m.channels && int(c) < lay.n && lay.role[c] != ChannelRole::Other) ? roleName(lay.role[c]) : std::to_string(c + 1);
        s += std::string(c ? "," : "") + "{\"name\":" + JsonWriter::quote(name) + ",\"samplePeak\":" + num(x.samplePeakDb) +
             ",\"truePeak\":" + num(x.truePeakDb) + ",\"integrated\":" + num(x.integrated) + "}";
    }
    return s + "]}";
}

}  // namespace precision
