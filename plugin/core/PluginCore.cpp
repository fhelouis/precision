#include "PluginCore.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>


#include "Account.h"
#include "precision/Classifier.h"
#include "precision/Learn.h"
#include "precision/Platform.h"
#include "precision/Separate.h"
#include "precision/Spectrum.h"

namespace precision {

static const char* kPluginVersion = "1.6.2";

// ---------- modello YAMNet: uno solo per processo, caricato alla prima richiesta
static void modelAnchor() {}
static std::string modelPath() {
    static std::string path = [] {
        const std::string exe = platform::modulePath((const void*)&modelAnchor);
        return exe.empty() ? std::string() : findYamnetModel(exe);
    }();
    return path;
}
static std::mutex gNetMx;
static std::unique_ptr<Yamnet> gNet;
static bool gNetTried = false;

bool PluginCore::modelAvailable() const { return !modelPath().empty(); }

const Yamnet* PluginCore::net() {
    std::lock_guard<std::mutex> g(gNetMx);
    if (!gNetTried) {
        gNetTried = true;
        std::string p = modelPath(), err;
        if (!p.empty()) {
            std::unique_ptr<Yamnet> n(new Yamnet);
            if (n->load(p, err)) gNet = std::move(n);
            else std::fprintf(stderr, "FCP PRECISION: %s\n", err.c_str());
        }
    }
    return gNet.get();
}

// ---------- modello appreso dai master (1.3): uno per processo, caricato alla prima richiesta
static const MasterModel* learnedModel() {
    static std::mutex mx;
    static std::unique_ptr<MasterModel> m;
    static bool tried = false;
    std::lock_guard<std::mutex> g(mx);
    if (!tried) {
        tried = true;
        const std::string exe = platform::modulePath((const void*)&modelAnchor);
        std::string p = exe.empty() ? std::string() : findMasterModel(exe.c_str()), err;
        if (!p.empty()) {
            std::unique_ptr<MasterModel> n(new MasterModel);
            if (n->load(p, err)) m = std::move(n);
            else std::fprintf(stderr, "FCP PRECISION: %s\n", err.c_str());
        }
    }
    return m.get();
}

// ---------- parametri
size_t PluginCore::paramCount() {
    size_t n = 0;
    paramTable(n);
    return n;
}
const ParamInfo& PluginCore::paramInfo(size_t i) {
    size_t n = 0;
    return paramTable(n)[i];
}

// ---------- pagine per i controller (vedi PluginCore.h). Un modulo per pagina, i controlli principali per primi;
// i moduli lunghi hanno una seconda pagina. Restano fuori solo l'ordine della catena (chainOrder, peqPos, colorPos e,
// 1.6, le posizioni delle istanze deess2Pos ... color3Pos).
namespace {
struct RemotePageDef {
    const char* name;
    const char* ids[PluginCore::kRemoteSlots];
};
const RemotePageDef kRemotePages[] = {
    {"Input", {"inputGain", "inModel", "inDrive", "inMix", "inPhaseL", "inPhaseR", "inHpf", "inLpf"}},
    {"EQ Low", {"eqOn", "hpfFreq", "lowShelfFreq", "lowShelfGain", "lowShelfDyn", "lowShelfThr", "dynAttack", "dynRelease"}},
    {"EQ Low-mid", {"eqOn", "lowMidFreq", "lowMidGain", "lowMidQ", "lowMidDyn", "lowMidThr", "dynAttack", "dynRelease"}},
    {"EQ High-mid", {"eqOn", "highMidFreq", "highMidGain", "highMidQ", "highMidDyn", "highMidThr", "dynAttack", "dynRelease"}},
    {"EQ High", {"eqOn", "highShelfFreq", "highShelfGain", "highShelfDyn", "highShelfThr", "dynAttack", "dynRelease"}},
    {"M/S Mid", {"msOn", "msMidLowFreq", "msMidLowGain", "msMidFreq", "msMidGain", "msMidQ", "msMidHighFreq", "msMidHighGain"}},
    {"M/S Side", {"msMode", "msSideFreq", "msSideGain", "msSideQ", "msSideHighFreq", "msSideHighGain", "bassMono", "msSolo"}},
    {"M/S Dyn Mid", {"msMidLowDyn", "msMidLowThr", "msMidDyn", "msMidThr", "msMidHighDyn", "msMidHighThr", "dynAttack", "dynRelease"}},
    {"M/S Dyn Side", {"msSideDyn", "msSideThr", "msSideHighDyn", "msSideHighThr", "dynAttack", "dynRelease"}},
    {"Dynamics", {"compOn", "compMode", "xoverLow", "xoverHigh", "compLink", "compKnee"}},
    {"Dyn Low", {"lowThreshold", "lowRatio", "lowAttack", "lowRelease", "lowMakeup", "lowRange", "lowExpand"}},
    {"Dyn Mid", {"midThreshold", "midRatio", "midAttack", "midRelease", "midMakeup", "midRange", "midExpand"}},
    {"Dyn High", {"highThreshold", "highRatio", "highAttack", "highRelease", "highMakeup", "highRange", "highExpand"}},
    {"Stereo", {"widthOn", "width", "widthLow", "widthMid", "widthHigh", "widthXLow", "widthXHigh", "bassMono"}},
    {"Stereo 2", {"stShuffleFreq", "stSpace", "stInTrim", "stOutTrim"}},
    {"De-esser", {"deessOn", "deessFreq", "deessThr", "deessRange", "deessAmount", "deessSens", "deessAuto", "deessMode"}},
    {"De-esser 2", {"deessSmooth", "deessVoiced", "deessOut", "deessMix", "deessListen"}},
    {"Transient", {"transOn", "transAttack", "transSustain", "transPump", "transSpeed", "transClip", "transMix"}},
    {"Saturation", {"satOn", "satType", "satDrive", "satMix", "satTone", "satOut", "satAuto", "satPunish"}},
    {"Saturation 2", {"satLowCut", "satHighCut", "satSteep", "satThump", "satFocus", "satFocusFreq"}},
    {"Clipper", {"clipOn", "clipGain", "clipThreshold", "clipKnee", "clipType", "clipOs", "clipOut"}},
    {"Glue", {"glueOn", "glueThreshold", "glueRatio", "glueAttack", "glueRelease", "glueAuto", "glueMakeup", "glueMix"}},
    {"Glue 2", {"glueHpf", "glueOs"}},
    {"Passive EQ Low", {"peqOn", "peqLfFreq", "peqLfBoost", "peqLcFreq", "peqLcCut", "peqOut"}},
    {"Passive EQ Mid", {"peqMcFreq", "peqMcCut", "peqMbFreq", "peqMbBoost"}},
    {"Passive EQ High", {"peqHbFreq", "peqHbBoost", "peqHbQ", "peqHcFreq", "peqHcCut"}},
    {"Color", {"colorOn", "colorThreshold", "colorRatio", "colorAttack", "colorRelease", "colorAuto", "colorDrive", "colorMakeup"}},
    {"Color 2", {"colorHpf", "colorMix", "colorMs"}},
    {"Limiter", {"limiterOn", "gain", "ceiling", "limiterRelease", "limiterAuto", "limiterTp", "limiterType"}},
    // 1.6: pagine nuove solo in coda (il numero della pagina si salva nello stato: quelle vecchie non si spostano)
    {"Passive EQ Mid 2", {"peqLmFreq", "peqLmBoost", "peqLmCut", "peqLmQ", "peqHmFreq", "peqHmBoost", "peqHmCut", "peqHmQ"}},
    {"Passive EQ Mode", {"peqMode", "peqRLink", "peqROut"}},
    {"Passive EQ R Low", {"peqRLfFreq", "peqRLfBoost", "peqRLcFreq", "peqRLcCut", "peqRLmFreq", "peqRLmBoost", "peqRLmCut", "peqRLmQ"}},
    {"Passive EQ R Mid", {"peqRMcFreq", "peqRMcCut", "peqRMbFreq", "peqRMbBoost", "peqRHmFreq", "peqRHmBoost", "peqRHmCut", "peqRHmQ"}},
    {"Passive EQ R High", {"peqRHbFreq", "peqRHbBoost", "peqRHbQ", "peqRHcFreq", "peqRHcCut"}},
    {"De-esser 3", {"deessAlgo", "deessLookahead", "deessBandLo", "deessBandHi"}},
    {"Channels 1-8", {"mcTrim1", "mcTrim2", "mcTrim3", "mcTrim4", "mcTrim5", "mcTrim6", "mcTrim7", "mcTrim8"}},
    {"Channels 9-12", {"mcTrim9", "mcTrim10", "mcTrim11", "mcTrim12", "mcLfe", "mcLink"}},
    {"Input 2", {"inHpfSlope"}},
    // 1.6: istanze 2 e 3 dei moduli facoltativi (docs/beta/ISTANZE.md): le stesse pagine dell'istanza 1, in coda.
    // "De-esser #2 (2)" = seconda pagina del De-esser 2.
    {"De-esser #2", {"deess2On", "deess2Freq", "deess2Thr", "deess2Range", "deess2Amount", "deess2Sens", "deess2Auto", "deess2Mode"}},
    {"De-esser #2 (2)", {"deess2Smooth", "deess2Voiced", "deess2Out", "deess2Mix", "deess2Listen"}},
    {"De-esser #2 (3)", {"deess2Algo", "deess2Lookahead", "deess2BandLo", "deess2BandHi"}},
    {"Transient #2", {"trans2On", "trans2Attack", "trans2Sustain", "trans2Pump", "trans2Speed", "trans2Clip", "trans2Mix"}},
    {"Saturation #2", {"sat2On", "sat2Type", "sat2Drive", "sat2Mix", "sat2Tone", "sat2Out", "sat2Auto", "sat2Punish"}},
    {"Saturation #2 (2)", {"sat2LowCut", "sat2HighCut", "sat2Steep", "sat2Thump", "sat2Focus", "sat2FocusFreq"}},
    {"Clipper #2", {"clip2On", "clip2Gain", "clip2Threshold", "clip2Knee", "clip2Type", "clip2Os", "clip2Out"}},
    {"Glue #2", {"glue2On", "glue2Threshold", "glue2Ratio", "glue2Attack", "glue2Release", "glue2Auto", "glue2Makeup", "glue2Mix"}},
    {"Glue #2 (2)", {"glue2Hpf", "glue2Os"}},
    {"Passive EQ #2 Low", {"peq2On", "peq2LfFreq", "peq2LfBoost", "peq2LcFreq", "peq2LcCut", "peq2Out"}},
    {"Passive EQ #2 Mid", {"peq2McFreq", "peq2McCut", "peq2MbFreq", "peq2MbBoost"}},
    {"Passive EQ #2 High", {"peq2HbFreq", "peq2HbBoost", "peq2HbQ", "peq2HcFreq", "peq2HcCut"}},
    {"Passive EQ #2 Mid 2", {"peq2LmFreq", "peq2LmBoost", "peq2LmCut", "peq2LmQ", "peq2HmFreq", "peq2HmBoost", "peq2HmCut", "peq2HmQ"}},
    {"Passive EQ #2 Mode", {"peq2Mode", "peq2RLink", "peq2ROut"}},
    {"Passive EQ #2 R Low", {"peq2RLfFreq", "peq2RLfBoost", "peq2RLcFreq", "peq2RLcCut", "peq2RLmFreq", "peq2RLmBoost", "peq2RLmCut", "peq2RLmQ"}},
    {"Passive EQ #2 R Mid", {"peq2RMcFreq", "peq2RMcCut", "peq2RMbFreq", "peq2RMbBoost", "peq2RHmFreq", "peq2RHmBoost", "peq2RHmCut", "peq2RHmQ"}},
    {"Passive EQ #2 R High", {"peq2RHbFreq", "peq2RHbBoost", "peq2RHbQ", "peq2RHcFreq", "peq2RHcCut"}},
    {"Color #2", {"color2On", "color2Threshold", "color2Ratio", "color2Attack", "color2Release", "color2Auto", "color2Drive", "color2Makeup"}},
    {"Color #2 (2)", {"color2Hpf", "color2Mix", "color2Ms"}},
    {"De-esser #3", {"deess3On", "deess3Freq", "deess3Thr", "deess3Range", "deess3Amount", "deess3Sens", "deess3Auto", "deess3Mode"}},
    {"De-esser #3 (2)", {"deess3Smooth", "deess3Voiced", "deess3Out", "deess3Mix", "deess3Listen"}},
    {"De-esser #3 (3)", {"deess3Algo", "deess3Lookahead", "deess3BandLo", "deess3BandHi"}},
    {"Transient #3", {"trans3On", "trans3Attack", "trans3Sustain", "trans3Pump", "trans3Speed", "trans3Clip", "trans3Mix"}},
    {"Saturation #3", {"sat3On", "sat3Type", "sat3Drive", "sat3Mix", "sat3Tone", "sat3Out", "sat3Auto", "sat3Punish"}},
    {"Saturation #3 (2)", {"sat3LowCut", "sat3HighCut", "sat3Steep", "sat3Thump", "sat3Focus", "sat3FocusFreq"}},
    {"Clipper #3", {"clip3On", "clip3Gain", "clip3Threshold", "clip3Knee", "clip3Type", "clip3Os", "clip3Out"}},
    {"Glue #3", {"glue3On", "glue3Threshold", "glue3Ratio", "glue3Attack", "glue3Release", "glue3Auto", "glue3Makeup", "glue3Mix"}},
    {"Glue #3 (2)", {"glue3Hpf", "glue3Os"}},
    {"Passive EQ #3 Low", {"peq3On", "peq3LfFreq", "peq3LfBoost", "peq3LcFreq", "peq3LcCut", "peq3Out"}},
    {"Passive EQ #3 Mid", {"peq3McFreq", "peq3McCut", "peq3MbFreq", "peq3MbBoost"}},
    {"Passive EQ #3 High", {"peq3HbFreq", "peq3HbBoost", "peq3HbQ", "peq3HcFreq", "peq3HcCut"}},
    {"Passive EQ #3 Mid 2", {"peq3LmFreq", "peq3LmBoost", "peq3LmCut", "peq3LmQ", "peq3HmFreq", "peq3HmBoost", "peq3HmCut", "peq3HmQ"}},
    {"Passive EQ #3 Mode", {"peq3Mode", "peq3RLink", "peq3ROut"}},
    {"Passive EQ #3 R Low", {"peq3RLfFreq", "peq3RLfBoost", "peq3RLcFreq", "peq3RLcCut", "peq3RLmFreq", "peq3RLmBoost", "peq3RLmCut", "peq3RLmQ"}},
    {"Passive EQ #3 R Mid", {"peq3RMcFreq", "peq3RMcCut", "peq3RMbFreq", "peq3RMbBoost", "peq3RHmFreq", "peq3RHmBoost", "peq3RHmCut", "peq3RHmQ"}},
    {"Passive EQ #3 R High", {"peq3RHbFreq", "peq3RHbBoost", "peq3RHbQ", "peq3RHcFreq", "peq3RHcCut"}},
    {"Color #3", {"color3On", "color3Threshold", "color3Ratio", "color3Attack", "color3Release", "color3Auto", "color3Drive", "color3Makeup"}},
    {"Color #3 (2)", {"color3Hpf", "color3Mix", "color3Ms"}},
};
constexpr size_t kRemotePageCount = sizeof(kRemotePages) / sizeof(kRemotePages[0]);

// indici dei parametri veri, calcolati una volta
const std::vector<std::array<int, PluginCore::kRemoteSlots>>& remoteTable() {
    static const std::vector<std::array<int, PluginCore::kRemoteSlots>> t = [] {
        std::vector<std::array<int, PluginCore::kRemoteSlots>> v(kRemotePageCount);
        size_t n = 0;
        const ParamInfo* tab = paramTable(n);
        for (size_t p = 0; p < kRemotePageCount; ++p)
            for (size_t k = 0; k < PluginCore::kRemoteSlots; ++k) {
                v[p][k] = -1;
                const char* id = kRemotePages[p].ids[k];
                if (!id) continue;
                for (size_t i = 0; i < n; ++i)
                    if (std::strcmp(tab[i].id, id) == 0) { v[p][k] = int(i); break; }
                if (v[p][k] < 0) std::fprintf(stderr, "FCP PRECISION: parametro sconosciuto nelle pagine: %s\n", id);
            }
        return v;
    }();
    return t;
}
bool isLogParam(const ParamInfo& pi) { return std::strcmp(pi.unit, "Hz") == 0 && pi.min > 0; }
bool isBoolParam(const ParamInfo& pi) { return pi.min == 0 && pi.max == 1 && pi.unit[0] == 0 && (pi.def == 0 || pi.def == 1); }
}  // namespace

size_t PluginCore::remotePageCount() { return kRemotePageCount; }
const char* PluginCore::remotePageName(size_t page) { return page < kRemotePageCount ? kRemotePages[page].name : ""; }
int PluginCore::remoteTarget(size_t page, size_t slot) {
    if (page >= kRemotePageCount || slot >= kRemoteSlots) return -1;
    return remoteTable()[page][slot];
}
double PluginCore::toNorm(size_t i, double v) {
    if (i >= paramCount()) return 0;
    const ParamInfo& pi = paramInfo(i);
    v = std::min(pi.max, std::max(pi.min, v));
    if (isLogParam(pi)) return std::log(v / pi.min) / std::log(pi.max / pi.min);
    return pi.max > pi.min ? (v - pi.min) / (pi.max - pi.min) : 0;
}
double PluginCore::fromNorm(size_t i, double n) {
    if (i >= paramCount()) return 0;
    const ParamInfo& pi = paramInfo(i);
    n = std::min(1.0, std::max(0.0, n));
    if (isBoolParam(pi)) return n >= 0.5 ? 1.0 : 0.0;
    if (isLogParam(pi)) return pi.min * std::pow(pi.max / pi.min, n);
    return pi.min + n * (pi.max - pi.min);
}
void PluginCore::setRemotePage(double v) {
    if (!std::isfinite(v)) return;
    int p = int(std::lround(v));
    p = std::max(0, std::min(int(kRemotePageCount) - 1, p));
    if (remotePage_.exchange(p) != p) remotePageDirty_.store(true, std::memory_order_release);
}
double PluginCore::remoteSlotNorm(size_t slot) const {
    int t = remoteSlotTarget(slot);
    return t < 0 ? 0 : toNorm(size_t(t), param(size_t(t)));
}
void PluginCore::setRemoteSlotNorm(size_t slot, double n) {
    if (slot >= kRemoteSlots || !std::isfinite(n)) return;
    remoteHost_[slot].store(n, std::memory_order_relaxed);
    int t = remoteSlotTarget(slot);
    if (t < 0) return;
    setParamFromHost(size_t(t), fromNorm(size_t(t), n));
}
std::string PluginCore::remoteSlotName(size_t slot) const {
    int t = remoteSlotTarget(slot);
    return t < 0 ? std::string() : std::string(paramInfo(size_t(t)).labelEn);
}
std::string PluginCore::remoteSlotText(size_t slot, double n) const {
    int t = remoteSlotTarget(slot);
    if (t < 0) return "";
    const ParamInfo& pi = paramInfo(size_t(t));
    double v = fromNorm(size_t(t), n);
    char b[64];
    if (isBoolParam(pi)) std::snprintf(b, sizeof b, "%s", v >= 0.5 ? "On" : "Off");
    else if (std::strcmp(pi.unit, "Hz") == 0 && v >= 1000) std::snprintf(b, sizeof b, "%.2f kHz", v / 1000.0);
    else if (pi.unit[0] == 0 && pi.max - pi.min >= 1 && pi.max <= 10 && pi.min == std::floor(pi.min)) std::snprintf(b, sizeof b, "%.0f", std::round(v));  // scelte (0, 1, 2...)
    else if (std::fabs(v) >= 100) std::snprintf(b, sizeof b, "%.0f %s", v, pi.unit);
    else std::snprintf(b, sizeof b, "%.1f %s", v, pi.unit);
    std::string r = b;
    while (!r.empty() && r.back() == ' ') r.pop_back();
    return r;
}
// dal thread dell'orologio: la DAW deve sapere se la pagina o i valori dietro le manopole sono cambiati
void PluginCore::checkRemote() {
    bool page = remotePageDirty_.exchange(false, std::memory_order_acq_rel), any = page;
    for (size_t k = 0; k < kRemoteSlots; ++k) {
        double cur = remoteSlotNorm(k);
        if (page || std::fabs(cur - remoteHost_[k].load(std::memory_order_relaxed)) > 1e-6) { remoteHost_[k].store(cur); any = true; }
    }
    if (any) {
        std::lock_guard<std::mutex> g(remoteCbMx_);  // la callback mette solo in coda un lavoro: non blocca
        if (remoteCb_) remoteCb_(page);
    }
    if (page && uiOpen_.load()) emit("{\"type\":\"remotePage\",\"page\":" + std::to_string(remotePage()) + "}");
}

PluginCore::PluginCore(const std::string& format) : PluginCore(format, currentEdition()) {}

PluginCore::PluginCore(const std::string& format, const EditionInfo& edition) : ed_(&edition), format_(format) {
    // Suite: parametri esposti, interruttore del modulo, modulo unico nella catena o audio passante
    hostIds_ = editionParamIndices(*ed_);
    for (size_t i : hostIds_) if (i < size_t(kMaxParams)) isHost_[i] = true;
    onIdx_ = editionOnIndex(*ed_);
    through_ = isPassThrough(*ed_);
    if (ed_->kind == EditionKind::Module) {
        chain_.setEditionModule(ed_->module);
        multi_.setEditionModule(ed_->module);
    }
    if (!isMother(*ed_)) {  // integrato, LRA e true peak per canale dal vivo (la madre resta com'era)
        meter_.setTap(&tap_);
        mmeter_.setTap(&tap_);
    }
    // email obbligatoria: alla prima istanza nel processo legge account.json e registra l'email in un thread a parte
    account::startupOnce(versionTag());
    size_t n = 0;
    const ParamInfo* t = paramTable(n);
    for (size_t i = 0; i < size_t(kMaxParams); ++i) vals_[i].store(i < n ? t[i].def : 0);
    for (auto& g : gr_) g.store(0);
    for (auto& h : remoteHost_) h.store(-1);  // alla prima occhiata dell'orologio la DAW riceve i valori
    lastParamChange_ = std::chrono::steady_clock::now();
    prepare(48000, 4096);
    link_ = std::make_shared<UiLink>();
    link_->core = this;
    worker_ = std::thread([this] { workerLoop(); });
    timer_ = std::thread([this] { timerLoop(); });
}

std::string PluginCore::versionTag() const {
    if (!isMother(*ed_)) return editionVersion(*ed_) + " (" + format_ + ", " + ed_->name + ")";
    return std::string(kPluginVersion) + " (" + format_ + ")";
}

PluginCore::~PluginCore() {
    {
        std::lock_guard<std::mutex> g(link_->m);
        link_->core = nullptr;
    }
    detachUi();
    {
        // sotto il lucchetto della coda: senza, il worker puo' leggere running_ = true, perdere la notifica e restare
        // fermo per sempre nel join (visto in suite_test: distruttore bloccato)
        std::lock_guard<std::mutex> l(qmx_);
        running_.store(false);
    }
    qcv_.notify_all();
    if (worker_.joinable()) worker_.join();
    if (timer_.joinable()) timer_.join();
}

Params PluginCore::currentParams() const {
    Params p;
    size_t n = 0;
    const ParamInfo* t = paramTable(n);
    for (size_t i = 0; i < n; ++i) p.*(t[i].field) = vals_[i].load(std::memory_order_relaxed);
    if (onIdx_ >= 0) p.*(t[onIdx_].field) = 1;  // Suite: il modulo e' sempre acceso, il bypass lo fa il nucleo
    clampParams(p);
    return p;
}

// Suite: per l'interfaccia l'interruttore del pannello vale "spento" quando il plugin e' in bypass
Params PluginCore::uiParams() const {
    Params p = currentParams();
    if (onIdx_ >= 0) {
        size_t n = 0;
        const ParamInfo& pi = paramTable(n)[onIdx_];
        p.*(pi.field) = hostBypass_.load() ? (pi.max >= 2 ? 2.0 : 0.0) : 1.0;
    }
    return p;
}

void PluginCore::setParamFromHost(size_t i, double v) {
    if (i >= paramCount() || !std::isfinite(v) || !isHost_[i]) return;
    const ParamInfo& info = paramInfo(i);
    v = clampd(v, info.min, info.max);
    // stesso valore (anche dopo il giro valore -> normalizzato -> valore della DAW): niente da fare
    if (std::fabs(vals_[i].load(std::memory_order_relaxed) - v) <= 1e-7 * (info.max - info.min)) return;
    vals_[i].store(v, std::memory_order_relaxed);
    gen_.fetch_add(1, std::memory_order_release);
    hostGen_.fetch_add(1, std::memory_order_release);
}

void PluginCore::setAllFromUi(const Params& p) {
    size_t n = 0;
    const ParamInfo* t = paramTable(n);
    for (size_t i = 0; i < n; ++i) {
        double v = p.*(t[i].field);
        if (vals_[i].load() == v) continue;
        vals_[i].store(v);
        if (onParamFromUi) onParamFromUi(i, v);
    }
    gen_.fetch_add(1, std::memory_order_release);
}

// ---------- audio
void PluginCore::prepare(double fs, int maxBlock) {
    fs_ = fs > 0 ? fs : 48000;
    maxBlock_ = std::max(64, maxBlock);
    // Suite: il modulo dell'edizione e' sempre acceso; senza questo, dopo prepare i suoi valori arriverebbero con la
    // corsa delle manopole (glide) partendo dai predefiniti, invece di valere subito come nel render offline
    if (!isMother(*ed_)) chain_.setParams(Params());
    chain_.prepare(fs_);
    chain_.setParams(currentParams());
    appliedGen_ = gen_.load();
    size_t need = size_t(chain_.maxLatency() + maxBlock_ + 1), sz = 1;  // 1.6: latenza con tutte le istanze
    while (sz < need) sz <<= 1;
    dryL_.assign(sz, 0.0f);
    dryR_.assign(sz, 0.0f);
    dryMask_ = sz - 1;
    dryW_ = 0;
    tmpL_.assign(size_t(maxBlock_), 0.0f);
    tmpR_.assign(size_t(maxBlock_), 0.0f);
    preL_.assign(kRing, 0.0f);
    preR_.assign(kRing, 0.0f);
    outRL_.assign(kRing, 0.0f);
    outRR_.assign(kRing, 0.0f);
    chPreRing_.assign(size_t(ChannelLayout::kMaxChannels) * kRing, 0.0f);
    chOutRing_.assign(size_t(ChannelLayout::kMaxChannels) * kRing, 0.0f);
    ringCh_.store(fmt_ == ChannelFormat::Stereo ? 2 : channelLayout(fmt_).n);
    meter_.setHistory(false);
    meter_.prepare(fs_);
    // 1.6: multicanale (mono, quad, 5.1, 7.1, 7.1.4)
    if (fmt_ != ChannelFormat::Stereo) {
        multi_.prepare(fs_, fmt_, maxBlock_);
        multi_.setParams(currentParams());
        const int nch = channelLayout(fmt_).n;
        size_t needM = size_t(multi_.maxLatency() + maxBlock_ + 1), szM = 1;
        while (szM < needM) szM <<= 1;
        mdry_.assign(size_t(nch), std::vector<float>(szM, 0.0f));
        mtmp_.assign(size_t(nch), std::vector<float>(size_t(maxBlock_), 0.0f));
        dryL_.assign(szM, 0.0f);  // la maschera vale per tutti i canali
        dryR_.assign(szM, 0.0f);
        dryMask_ = szM - 1;
        mmeter_.setHistory(false);
        mmeter_.prepare(fs_, nch, channelLayout(fmt_).weight);
    } else {
        mdry_.clear();
        mtmp_.clear();
    }
    mix_ = (abBypass_.load() || hostBypass_.load() || !account::unlocked()) ? 0 : 1;
    matchLin_ = 1;
    prepared_ = true;
}

void PluginCore::reset() {
    chain_.reset();
    if (fmt_ != ChannelFormat::Stereo) {
        multi_.reset();
        for (auto& d : mdry_) std::fill(d.begin(), d.end(), 0.0f);
        mmeter_.reset();
    }
    std::fill(dryL_.begin(), dryL_.end(), 0.0f);
    std::fill(dryR_.begin(), dryR_.end(), 0.0f);
    meter_.reset();
}

void PluginCore::process(const float* inL, const float* inR, float* outL, float* outR, int n) {
    if (through_) {
        const float* in[2] = {inL, inR};
        float* out[2] = {outL, outR};
        processThrough(in, out, 2, n);
        return;
    }
    unsigned g = gen_.load(std::memory_order_acquire);
    if (g != appliedGen_) {
        chain_.setParams(currentParams());
        appliedGen_ = g;
    }
    if (resetMeters_.exchange(false)) { meter_.reset(); tpHold_.store(0); }

    // ascolto per l'assistente: solo i blocchi con segnale (le pause della DAW non riempiono la registrazione)
    if (learning_.load(std::memory_order_acquire)) {
        capBusy_.store(true, std::memory_order_seq_cst);
        if (learning_.load(std::memory_order_seq_cst)) {
            float pk = 0;
            for (int i = 0; i < n; ++i) pk = std::max(pk, std::max(std::fabs(inL[i]), std::fabs(inR[i])));
            size_t pos = capPos_.load(std::memory_order_relaxed);
            if (pk > 1e-4f && pos < capLen_) {
                size_t len = std::min(size_t(n), capLen_ - pos);
                std::memcpy(capL_.data() + pos, inL, len * sizeof(float));
                std::memcpy(capR_.data() + pos, inR, len * sizeof(float));
                capPos_.store(pos + len, std::memory_order_release);
            }
        }
        capBusy_.store(false, std::memory_order_release);
    }

    const int lat = chain_.latency();
    // senza email valida (account.json) l'audio passa senza elaborazione, come nel bypass
    const bool locked = !account::unlocked();
    const double targetMix = (abBypass_.load() || hostBypass_.load() || locked) ? 0.0 : 1.0;
    const double targetMatch = (match_.load() && !hostBypass_.load()) ? dbToLin(matchGainDb_.load()) : 1.0;
    const double k = 1.0 - std::exp(-1.0 / (0.010 * fs_));
    unsigned long long rw = ringW_.load(std::memory_order_relaxed);
    int done = 0;
    while (done < n) {
        const int len = std::min(maxBlock_, n - done);
        const size_t w0 = dryW_;
        for (int i = 0; i < len; ++i) {
            tmpL_[size_t(i)] = inL[done + i];
            tmpR_[size_t(i)] = inR[done + i];
            dryL_[(w0 + size_t(i)) & dryMask_] = inL[done + i];
            dryR_[(w0 + size_t(i)) & dryMask_] = inR[done + i];
        }
        dryW_ = (w0 + size_t(len)) & dryMask_;
        chain_.process(tmpL_.data(), tmpR_.data(), len);
        for (int i = 0; i < len; ++i) {
            size_t d = (w0 + size_t(i) + dryMask_ + 1 - size_t(lat)) & dryMask_;
            float dl = dryL_[d], dr = dryR_[d];
            mix_ += (targetMix - mix_) * k;
            matchLin_ += (targetMatch - matchLin_) * k;
            // Suite: a fine dissolvenza il valore arriva esatto (bypass = ingresso ritardato, bit per bit)
            if (std::fabs(targetMix - mix_) < 1e-9) mix_ = targetMix;
            if (std::fabs(targetMatch - matchLin_) < 1e-9) matchLin_ = targetMatch;
            double wet = mix_ * matchLin_;
            float ol = float(tmpL_[size_t(i)] * wet + dl * (1.0 - mix_));
            float orr = float(tmpR_[size_t(i)] * wet + dr * (1.0 - mix_));
            outL[done + i] = ol;
            outR[done + i] = orr;
            size_t r = size_t((rw + (unsigned long long)i) % kRing);
            preL_[r] = dl; preR_[r] = dr; outRL_[r] = ol; outRR_[r] = orr;
        }
        rw += (unsigned long long)len;
        meter_.process(outL + done, outR + done, len);
        done += len;
    }
    ringW_.store(rw, std::memory_order_release);
    mM_.store(meter_.momentary());
    mS_.store(meter_.shortTerm());
    tpHold_.store(std::max(tpHold_.load(), dbToLin(meter_.truePeakDb())));
    if (!isMother(*ed_)) for (int c = 0; c < 2; ++c) chTp_[c].store(dbToLin(meter_.channelTruePeakDb(c)), std::memory_order_relaxed);
    Meters m = chain_.meters();
    for (int b = 0; b < 3; ++b) gr_[b].store(m.compGrDb[b]);
    lim_.store(m.limiterGrDb);
    {
        double dv[kDynCount];
        metersToDyn(m, dv);
        for (int k = 0; k < kDynCount; ++k) dyn_[k].store(dv[k], std::memory_order_relaxed);
    }
    abMode_.store(chain_.params().msMode >= 0.5 ? 1 : 0);
    audioActive_.store(true, std::memory_order_release);
}

// ---------- 1.6: multicanale
bool PluginCore::setChannelFormat(ChannelFormat f) {
    if (!formatMasterable(f)) return false;
    if (f == fmt_) return true;
    fmt_ = f;
    if (prepared_) prepare(fs_, maxBlock_);  // mai durante process: l'host cambia i bus solo a elaborazione ferma
    return true;
}

void PluginCore::processMulti(const float* const* in, float* const* out, int nch, int n) {
    if (nch == 2 && fmt_ == ChannelFormat::Stereo) { process(in[0], in[1], out[0], out[1], n); return; }
    if (through_) { processThrough(in, out, nch, n); return; }
    if (fmt_ == ChannelFormat::Stereo || nch != channelLayout(fmt_).n || !multi_.prepared() || mdry_.size() != size_t(nch)) {
        for (int c = 0; c < nch; ++c)
            if (out[c] != in[c]) std::memcpy(out[c], in[c], size_t(n) * sizeof(float));
        return;
    }
    unsigned g = gen_.load(std::memory_order_acquire);
    if (g != appliedGen_) {
        multi_.setParams(currentParams());
        appliedGen_ = g;
    }
    if (resetMeters_.exchange(false)) { mmeter_.reset(); tpHold_.store(0); }
    const ChannelLayout& lay = multi_.layout();
    // coppia frontale (mono: C due volte) per l'ascolto dell'assistente e per i grafici: non e' un downmix
    const int fl = lay.pairs > 0 ? lay.pairL[0] : 0, fr = lay.pairs > 0 ? lay.pairR[0] : 0;

    if (learning_.load(std::memory_order_acquire)) {
        capBusy_.store(true, std::memory_order_seq_cst);
        if (learning_.load(std::memory_order_seq_cst)) {
            float pk = 0;
            for (int i = 0; i < n; ++i) pk = std::max(pk, std::max(std::fabs(in[fl][i]), std::fabs(in[fr][i])));
            size_t pos = capPos_.load(std::memory_order_relaxed);
            if (pk > 1e-4f && pos < capLen_) {
                size_t len = std::min(size_t(n), capLen_ - pos);
                std::memcpy(capL_.data() + pos, in[fl], len * sizeof(float));
                std::memcpy(capR_.data() + pos, in[fr], len * sizeof(float));
                capPos_.store(pos + len, std::memory_order_release);
            }
        }
        capBusy_.store(false, std::memory_order_release);
    }

    const int lat = multi_.latency();
    const bool locked = !account::unlocked();
    const double targetMix = (abBypass_.load() || hostBypass_.load() || locked) ? 0.0 : 1.0;
    const double targetMatch = (match_.load() && !hostBypass_.load()) ? dbToLin(matchGainDb_.load()) : 1.0;
    const double k = 1.0 - std::exp(-1.0 / (0.010 * fs_));
    unsigned long long rw = ringW_.load(std::memory_order_relaxed);
    float* tp[ChannelLayout::kMaxChannels];
    const float* op[ChannelLayout::kMaxChannels];
    for (int c = 0; c < nch; ++c) tp[c] = mtmp_[size_t(c)].data();
    int done = 0;
    while (done < n) {
        const int len = std::min(maxBlock_, n - done);
        const size_t w0 = dryW_;
        for (int c = 0; c < nch; ++c) {
            float* t = mtmp_[size_t(c)].data();
            float* d = mdry_[size_t(c)].data();
            const float* x = in[c] + done;
            for (int i = 0; i < len; ++i) {
                t[i] = x[i];
                d[(w0 + size_t(i)) & dryMask_] = x[i];
            }
        }
        dryW_ = (w0 + size_t(len)) & dryMask_;
        multi_.process(tp, len);
        // dissolvenza comune a tutti i canali: stesso mix su ogni canale
        double mix0 = mix_, match0 = matchLin_;
        for (int c = 0; c < nch; ++c) {
            double mix = mix0, match = match0;
            const float* t = mtmp_[size_t(c)].data();
            const float* d = mdry_[size_t(c)].data();
            float* o = out[c] + done;
            for (int i = 0; i < len; ++i) {
                size_t di = (w0 + size_t(i) + dryMask_ + 1 - size_t(lat)) & dryMask_;
                mix += (targetMix - mix) * k;
                match += (targetMatch - match) * k;
                if (std::fabs(targetMix - mix) < 1e-9) mix = targetMix;
                if (std::fabs(targetMatch - match) < 1e-9) match = targetMatch;
                double wet = mix * match;
                o[i] = float(t[i] * wet + d[di] * (1.0 - mix));
            }
            if (c == nch - 1) { mix_ = mix; matchLin_ = match; }
        }
        for (int i = 0; i < len; ++i) {
            size_t r = size_t((rw + (unsigned long long)i) % kRing);
            size_t di = (w0 + size_t(i) + dryMask_ + 1 - size_t(lat)) & dryMask_;
            preL_[r] = mdry_[size_t(fl)][di]; preR_[r] = mdry_[size_t(fr)][di];
            outRL_[r] = out[fl][done + i]; outRR_[r] = out[fr][done + i];
            for (int c = 0; c < nch; ++c) {  // 1.6: ogni canale, per le viste dal vivo a corsie
                chPreRing_[size_t(c) * kRing + r] = mdry_[size_t(c)][di];
                chOutRing_[size_t(c) * kRing + r] = out[c][done + i];
            }
        }
        rw += (unsigned long long)len;
        for (int c = 0; c < nch; ++c) op[c] = out[c] + done;
        mmeter_.process(op, len);
        done += len;
    }
    ringW_.store(rw, std::memory_order_release);
    mM_.store(mmeter_.momentary());
    mS_.store(mmeter_.shortTerm());
    tpHold_.store(std::max(tpHold_.load(), dbToLin(mmeter_.truePeakDb())));
    if (!isMother(*ed_)) for (int c = 0; c < nch; ++c) chTp_[c].store(dbToLin(mmeter_.channelTruePeakDb(c)), std::memory_order_relaxed);
    Meters m = multi_.meters();
    for (int b = 0; b < 3; ++b) gr_[b].store(m.compGrDb[b]);
    lim_.store(m.limiterGrDb);
    {
        double dv[kDynCount];
        metersToDyn(m, dv);
        for (int kk = 0; kk < kDynCount; ++kk) dyn_[kk].store(dv[kk], std::memory_order_relaxed);
    }
    abMode_.store(multi_.params().msMode >= 0.5 ? 1 : 0);
    audioActive_.store(true, std::memory_order_release);
}

// ---------- Suite: Meter e visualizzatori. L'audio esce identico al bit (copia, latenza 0); si misura l'uscita.
// Anelli, misuratori e spettri come nella madre (pre = post: niente da confrontare).
void PluginCore::processThrough(const float* const* in, float* const* out, int nch, int n) {
    for (int c = 0; c < nch; ++c)
        if (out[c] != in[c]) std::memmove(out[c], in[c], size_t(n) * sizeof(float));
    if (resetMeters_.exchange(false)) {
        meter_.reset();
        if (fmt_ != ChannelFormat::Stereo) mmeter_.reset();
        tpHold_.store(0);
        resetInteg_.store(true);
    }
    const bool stereo = fmt_ == ChannelFormat::Stereo;
    if (!stereo && nch != channelLayout(fmt_).n) return;  // formato diverso da quello preparato: si copia soltanto
    const ChannelLayout& lay = channelLayout(fmt_);
    const int fl = stereo ? 0 : (lay.pairs > 0 ? lay.pairL[0] : 0), fr = stereo ? 1 : (lay.pairs > 0 ? lay.pairR[0] : 0);
    unsigned long long rw = ringW_.load(std::memory_order_relaxed);
    for (int i = 0; i < n; ++i) {
        const size_t r = size_t((rw + (unsigned long long)i) % kRing);
        const float a = out[fl][i], b = out[fr][i];
        preL_[r] = outRL_[r] = a;
        preR_[r] = outRR_[r] = b;
        if (!stereo)
            for (int c = 0; c < nch; ++c) chPreRing_[size_t(c) * kRing + r] = chOutRing_[size_t(c) * kRing + r] = out[c][i];
    }
    ringW_.store(rw + (unsigned long long)n, std::memory_order_release);
    if (stereo) {
        meter_.process(out[0], out[1], n);
        mM_.store(meter_.momentary());
        mS_.store(meter_.shortTerm());
        tpHold_.store(std::max(tpHold_.load(), dbToLin(meter_.truePeakDb())));
        for (int c = 0; c < 2; ++c) chTp_[c].store(dbToLin(meter_.channelTruePeakDb(c)), std::memory_order_relaxed);
    } else {
        const float* op[ChannelLayout::kMaxChannels];
        for (int c = 0; c < nch; ++c) op[c] = out[c];
        mmeter_.process(op, n);
        mM_.store(mmeter_.momentary());
        mS_.store(mmeter_.shortTerm());
        tpHold_.store(std::max(tpHold_.load(), dbToLin(mmeter_.truePeakDb())));
        for (int c = 0; c < nch; ++c) chTp_[c].store(dbToLin(mmeter_.channelTruePeakDb(c)), std::memory_order_relaxed);
    }
    audioActive_.store(true, std::memory_order_release);
}

// ---------- stato
std::string PluginCore::saveState() const {
    if (!isMother(*ed_)) {  // Suite: stesso formato, con la chiave dell'edizione e solo i suoi parametri
        std::string s = std::string("{\"version\":") + std::to_string(kStateVersion) + ",\"build\":\"" + editionVersion(*ed_) +
                        "\",\"edition\":\"" + ed_->key + "\",\"hostBypass\":" + (hostBypass_.load() ? "true" : "false") + ",\"params\":{";
        size_t n = 0;
        const ParamInfo* t = paramTable(n);
        char b[96];
        bool first = true;
        for (size_t i : hostIds_) {
            std::snprintf(b, sizeof b, "%s\"%s\":%.9g", first ? "" : ",", t[i].id, vals_[i].load());
            s += b;
            first = false;
        }
        s += "},\"ui\":";
        {
            std::lock_guard<std::recursive_mutex> g(mx_);
            s += JsonWriter::quote(uiSettings_);
        }
        return s + "}";
    }
    std::string s = std::string("{\"version\":") + std::to_string(kStateVersion) + ",\"build\":\"" + kPluginVersion + "\",\"hostBypass\":" + (hostBypass_.load() ? "true" : "false") +
                    ",\"remotePage\":" + std::to_string(remotePage()) + ",\"params\":{";
    size_t n = 0;
    const ParamInfo* t = paramTable(n);
    char b[96];
    for (size_t i = 0; i < n; ++i) {
        std::snprintf(b, sizeof b, "%s\"%s\":%.9g", i ? "," : "", t[i].id, vals_[i].load());
        s += b;
    }
    s += "},\"ui\":";
    {
        std::lock_guard<std::recursive_mutex> g(mx_);
        s += JsonWriter::quote(uiSettings_);
    }
    return s + "}";
}

bool PluginCore::loadState(const std::string& json) {
    JsonValue v;
    std::string err;
    if (!JsonValue::parse(json, v, err) || v.type != JsonValue::Object) return false;
    if (v.string("edition", "") != ed_->key) return false;  // Suite: lo stato di un'altra edizione (o della madre) non si apre
    // 1.6: versione dello stato (assente = 1, cioe' 1.0-1.5): le chiavi mancanti prendono il valore legacy (Params.h)
    int stateVersion = 1;
    if (const JsonValue* sv = v.get("version"))
        if (sv->type == JsonValue::Number && sv->num >= 1) stateVersion = int(sv->num);
    setHostBypass(v.boolean("hostBypass", false));
    if (const JsonValue* rp = v.get("remotePage"))
        if (rp->type == JsonValue::Number) setRemotePage(rp->num);
    if (const JsonValue* p = v.get("params")) {
        if (p->type == JsonValue::Object) {
            size_t n = 0;
            const ParamInfo* t = paramTable(n);
            for (size_t i = 0; i < n; ++i) {
                if (!isHost_[i]) continue;  // Suite: solo i parametri dell'edizione (gli altri restano al default)
                const JsonValue* x = p->get(t[i].id);
                double val = (x && x->type == JsonValue::Number) ? x->num : missingParamValue(t[i], stateVersion);
                vals_[i].store(clampd(val, t[i].min, t[i].max));
            }
            gen_.fetch_add(1);
            hostGen_.fetch_add(1);
        }
    }
    std::string ui = v.string("ui", "");
    {
        std::lock_guard<std::recursive_mutex> g(mx_);
        uiSettings_ = ui;
    }
    return true;
}

std::string PluginCore::uiSettings() const {
    std::lock_guard<std::recursive_mutex> g(mx_);
    return uiSettings_;
}
void PluginCore::setUiSettings(const std::string& json) {
    std::lock_guard<std::recursive_mutex> g(mx_);
    uiSettings_ = json;
}

// ---------- eventi
void PluginCore::attachUi(std::function<void(const std::string&)> emitFn) {
    {
        std::lock_guard<std::mutex> g(emitMx_);
        emit_ = std::move(emitFn);
    }
    uiOpen_.store(true);
    hostGenSent_ = hostGen_.load();
    handle("{\"cmd\":\"hello\"}");
    // l'interfaccia riapre: ritrova sorgente, riconoscimento, note dell'assistente e riferimento
    std::string loaded, recog, notes, ref;
    {
        std::lock_guard<std::recursive_mutex> g(mx_);
        loaded = lastLoaded_;
        recog = lastRecog_;
        notes = lastNotes_;
        if (hasReference_) {
            JsonWriter w;
            w.begin();
            w.text("type", "reference");
            w.text("path", referencePath_);
            w.raw("analysis", analysisToJson(reference_));
            w.end();
            ref = w.str();
        }
        previewParamsGen_ = 0;  // ridisegna anche il "dopo"
    }
    if (!loaded.empty()) emit(loaded);
    if (!recog.empty()) emit(recog);
    if (!notes.empty()) emit(notes);
    if (!ref.empty()) emit(ref);
    emitState();
}

void PluginCore::detachUi() {
    uiOpen_.store(false);
    std::lock_guard<std::mutex> g(emitMx_);
    emit_ = nullptr;
}

void PluginCore::emit(const std::string& json) {
    std::lock_guard<std::mutex> g(emitMx_);
    if (emit_) emit_(json);
}

void PluginCore::emitError(const std::string& msg, const std::string& cmd) {
    JsonWriter w;
    w.begin();
    w.text("type", "error");
    if (!cmd.empty()) w.text("cmd", cmd);
    w.text("message", msg);
    w.end();
    emit(w.str());
}

void PluginCore::busy(const char* what, bool on) {
    emit(std::string("{\"type\":\"busy\",\"what\":\"") + what + "\",\"on\":" + (on ? "true" : "false") + "}");
}

void PluginCore::emitParams() {
    emit("{\"type\":\"params\",\"params\":" + paramsToJson(uiParams()) + "}");
}

void PluginCore::emitState() {
    JsonWriter w;
    w.begin();
    w.text("type", "state");
    w.raw("playing", "false");
    w.raw("bypass", abBypass_.load() ? "true" : "false");
    w.raw("match", match_.load() ? "true" : "false");
    w.num("t", 0);
    w.end();
    emit(w.str());
}

void PluginCore::emitMeters() {
    JsonWriter w;
    w.begin();
    w.text("type", "meters");
    w.num("t", 0);
    w.raw("playing", "true");
    w.num("momentary", mM_.load());
    w.num("shortTerm", mS_.load());
    w.num("truePeak", linToDb(tpHold_.load()));
    w.beginArray("gr");
    for (auto& g : gr_) w.num(nullptr, g.load());
    w.endArray();
    w.num("limiter", lim_.load());
    w.beginArray("dyn");
    for (auto& d : dyn_) w.num(nullptr, d.load());
    w.endArray();
    if (!isMother(*ed_)) w.raw("suite", suiteMetersJson());  // Suite: integrato, LRA, massimi, true peak per canale, onda
    w.end();
    emit(w.str());
    std::string sc = scope_.build(preL_.data(), preR_.data(), outRL_.data(), outRR_.data(), kRing, ringW_.load(std::memory_order_acquire), fs_, abMode_.load());
    if (sc.size() > 2 && sc.back() == '}') { std::string ch = channelSpectraJson(); if (!ch.empty()) { sc.pop_back(); sc += ch + "}"; } }
    emit(sc);
}

// ---------- Suite: misure dal vivo per Meter, Loudness e le altre edizioni (thread dell'orologio)
std::string PluginCore::suiteMetersJson() {
    if (resetInteg_.exchange(false)) {
        integ_.reset(tap_);
        mMax_.store(-INFINITY);
        sMax_.store(-INFINITY);
    }
    integ_.drain(tap_);
    const double m = mM_.load(), st = mS_.load();
    if (std::isfinite(m) && m > mMax_.load()) mMax_.store(m);
    if (std::isfinite(st) && st > sMax_.load()) sMax_.store(st);
    const double I = integ_.integrated(), tp = linToDb(tpHold_.load());
    JsonWriter w;
    w.begin();
    w.num("integrated", std::isfinite(I) ? I : -200);
    w.num("lra", integ_.loudnessRange());
    w.num("plr", std::isfinite(I) && tp > -200 ? tp - I : -200);  // peak to loudness ratio: true peak massimo - integrato
    w.num("seconds", integ_.seconds());
    w.num("mMax", std::isfinite(mMax_.load()) ? mMax_.load() : -200);
    w.num("sMax", std::isfinite(sMax_.load()) ? sMax_.load() : -200);
    w.num("latency", latencySamples());
    w.raw("bypass", hostBypass_.load() ? "true" : "false");
    const int nch = fmt_ == ChannelFormat::Stereo ? 2 : channelLayout(fmt_).n;
    w.beginArray("chTp");
    for (int c = 0; c < nch; ++c) {
        const double v = linToDb(chTp_[c].load(std::memory_order_relaxed));
        w.num(nullptr, v > -200 ? v : -200);
    }
    w.endArray();
    if (std::strcmp(ed_->ui, "waveform") == 0) w.raw("wave", waveJson());
    w.end();
    return w.str();
}

// Waveform: minimo e massimo di ogni canale per 16 parti dei campioni arrivati dall'ultimo invio (al massimo 1 s)
std::string PluginCore::waveJson() {
    const unsigned long long w = ringW_.load(std::memory_order_acquire), R = kRing;
    unsigned long long from = waveW_;
    if (w < from || w - from > (unsigned long long)std::min<double>(fs_, kRing - 1)) from = w - std::min<unsigned long long>(w, (unsigned long long)std::min<double>(fs_ * 0.1, kRing - 1));
    waveW_ = w;
    const bool stereo = fmt_ == ChannelFormat::Stereo;
    const int nch = stereo ? 2 : std::min(ringCh_.load(), ChannelLayout::kMaxChannels);
    const int parts = 16;
    std::string out = "{\"n\":" + std::to_string((long long)(w - from)) + ",\"ch\":[";
    char b[32];
    for (int c = 0; c < nch; ++c) {
        const float* ring = stereo ? (c ? outRR_.data() : outRL_.data()) : chOutRing_.data() + size_t(c) * kRing;
        out += c ? ",[" : "[";
        const unsigned long long len = w - from;
        for (int p = 0; p < parts; ++p) {
            const unsigned long long a = from + len * (unsigned long long)p / parts, z = from + len * (unsigned long long)(p + 1) / parts;
            float lo = 0, hi = 0;
            for (unsigned long long k = a; k < z; ++k) { const float v = ring[size_t(k % R)]; lo = std::min(lo, v); hi = std::max(hi, v); }
            std::snprintf(b, sizeof b, "%s%.4f,%.4f", p ? "," : "", lo, hi);
            out += b;
        }
        out += "]";
    }
    return out + "]}";
}

// 1.6: "chPre" / "chPost" dell'evento scope: lo spettro dal vivo (96 bande, FFT 2048) di ogni canale del bus, come
// precisiond. Stereo = L e R; multicanale = tutti i canali nell'ordine del formato. Mono: niente (una corsia sola).
std::string PluginCore::channelSpectraJson() {
    const int N = std::min(ringCh_.load(), ChannelLayout::kMaxChannels);
    if (N < 2 || chPreRing_.size() < size_t(N) * kRing) return {};
    if (!chSpec_ || chSpec_->sampleRate() != fs_) { chSpec_.reset(new LogSpectrum(2048, 96, fs_)); chFrame_.assign(2048, 0.0f); chDb_.assign(96, 0.0f); }
    const unsigned long long w = ringW_.load(std::memory_order_acquire), R = kRing;
    const bool stereo = N == 2 && ringCh_.load() == 2 && fmt_ == ChannelFormat::Stereo;
    std::string add;
    add.reserve(size_t(N) * 2 * 96 * 5 + 32);
    char b[16];
    for (int pass = 0; pass < 2; ++pass) {
        add += pass ? ",\"chPost\":[" : ",\"chPre\":[";
        for (int c = 0; c < N; ++c) {
            const float* ring = stereo ? (pass ? (c ? outRR_.data() : outRL_.data()) : (c ? preR_.data() : preL_.data()))
                                       : (pass ? chOutRing_.data() : chPreRing_.data()) + size_t(c) * kRing;
            for (int i = 0; i < 2048; ++i) chFrame_[size_t(i)] = ring[size_t((w + R * 4 - (unsigned long long)(2048 - i)) % R)];
            chSpec_->compute(chFrame_.data(), chDb_.data());
            add += c ? ",[" : "[";
            for (int k = 0; k < 96; ++k) { std::snprintf(b, sizeof b, "%s%.0f", k ? "," : "", chDb_[size_t(k)]); add += b; }
            add += "]";
        }
        add += "]";
    }
    if (!stereo) add += channelLevelsJson(chOutRing_.data(), N, kRing, w, fs_);  // misuratori LEVELS per canale
    return add;
}

// ---------- 1.6: dati per la vista a corsie (forma d'onda e spettrogramma per canale)
// Il plug-in analizza la coppia ascoltata (o il file aperto): mono = un canale, stereo = L e R; con un bus multicanale
// si conoscono solo i canali della coppia frontale, gli altri sono null (l'interfaccia li mostra "non ascoltati").
static void viewChannelsJson(const AudioBuffer& o, ChannelFormat f, std::string& peaks, std::string& sgs) {
    const ChannelLayout& lay = channelLayout(f);
    const int n = std::max(1, lay.n);
    const int fl = lay.pairs > 0 ? lay.pairL[0] : 0, fr = lay.pairs > 0 ? lay.pairR[0] : (n > 1 ? 1 : 0);
    peaks = "[";
    sgs = "[";
    for (int c = 0; c < n; ++c) {
        const std::vector<float>* x = (c == fl) ? &o.l : (c == fr && n > 1) ? &o.r : nullptr;
        if (c) { peaks += ","; sgs += ","; }
        if (!x) { peaks += "null"; sgs += "null"; continue; }
        MultiBuffer one;
        one.sampleRate = o.sampleRate;
        one.ch.push_back(*x);
        std::string pj = peaksChJson(one);
        peaks += pj.substr(1, pj.size() - 2);
        AudioBuffer mono;
        mono.sampleRate = o.sampleRate;
        mono.l = *x;
        mono.r = *x;
        sgs += spectrogramJson(spectrogram(mono, 600, 128, 2048));
    }
    peaks += "]";
    sgs += "]";
    if (n < 2) sgs.clear();  // mono: lo spettrogramma principale basta
}
static void writeViewChannels(JsonWriter& w, const AudioBuffer& o, ChannelFormat f) {
    std::string pk, sg;
    viewChannelsJson(o, f, pk, sg);
    w.raw("peaksCh", pk);
    if (!sg.empty()) w.raw("spectrogramCh", sg);
}

// ---------- lavori in sottofondo
void PluginCore::post(std::function<void()> job) {
    {
        std::lock_guard<std::mutex> g(qmx_);
        q_.push_back(std::move(job));
    }
    qcv_.notify_all();
}

void PluginCore::workerLoop() {
    for (;;) {
        std::function<void()> job;
        {
            std::unique_lock<std::mutex> l(qmx_);
            qcv_.wait(l, [&] { return !running_.load() || !q_.empty(); });
            if (!running_.load()) return;
            job = std::move(q_.front());
            q_.pop_front();
        }
        job();
    }
}

void PluginCore::timerLoop() {
    unsigned seenGen = gen_.load();
    int seenLat = latencySamples();
    while (running_.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(33));
        auto now = std::chrono::steady_clock::now();
        if (remotePagesEnabled()) checkRemote();  // Suite: niente pagine dei controller
        // 1.6: un'istanza 2 o 3 sovracampionata entrata o uscita dalla catena cambia la latenza: la DAW la deve rileggere
        {
            const int lat = latencySamples();
            if (lat != seenLat) {
                seenLat = lat;
                std::lock_guard<std::mutex> g(remoteCbMx_);
                if (latencyCb_) latencyCb_();
            }
        }
        bool ui = uiOpen_.load();
        if (ui) {
            unsigned hg = hostGen_.load();
            if (hg != hostGenSent_) { hostGenSent_ = hg; emitParams(); }
            if (audioActive_.exchange(false)) emitMeters();
        }
        if (learning_.load()) {
            size_t pos = capPos_.load();
            double sec = double(pos) / capFs_;
            if (ui) {
                char b[128];
                std::snprintf(b, sizeof b, "{\"type\":\"learn\",\"on\":true,\"seconds\":%.1f,\"max\":%.0f}", sec, kMaxLearnSeconds);
                emit(b);
            }
            if (pos >= capLen_) stopLearn();
        }
        // anteprima dell'analisi dopo 350 ms senza cambi di parametri
        unsigned g = gen_.load();
        if (g != seenGen) { seenGen = g; lastParamChange_ = now; }
        bool doPreview = false;
        {
            std::lock_guard<std::recursive_mutex> lk(mx_);
            if (source_ && seenGen != previewParamsGen_ && now - lastParamChange_ > std::chrono::milliseconds(350)) {
                previewParamsGen_ = seenGen;
                doPreview = true;
            }
        }
        if (doPreview) schedulePreview();
    }
}

void PluginCore::schedulePreview() {
    std::shared_ptr<const AudioBuffer> b;
    {
        std::lock_guard<std::recursive_mutex> lk(mx_);
        b = source_;
    }
    if (!b) return;
    unsigned gen = ++previewGen_;
    post([this, gen, b] {
        if (gen != previewGen_.load()) return;
        Params p = currentParams();
        AudioBuffer o = render(*b, p);
        if (gen != previewGen_.load()) return;
        Analysis a = analyze(o);
        if (gen != previewGen_.load()) return;
        double mg = 0;
        {
            std::lock_guard<std::recursive_mutex> lk(mx_);
            if (hasBefore_ && std::isfinite(a.integrated) && std::isfinite(before_.integrated))
                mg = clampd(before_.integrated - a.integrated, -30, 6);
        }
        matchGainDb_.store(mg);
        if (!uiOpen_.load()) return;
        JsonWriter w;
        w.begin();
        w.text("type", "preview");
        w.raw("after", analysisToJson(a));
        w.num("matchGainDb", mg);
        w.raw("peaks", peaksJson(o));
        {
            ChannelFormat sf;
            { std::lock_guard<std::recursive_mutex> lk(mx_); sf = srcFormat_; }
            writeViewChannels(w, o, sf);  // 1.6: corsie per canale
        }
        w.raw("spectrogram", spectrogramJson(spectrogram(o)));
        w.raw("loudness", loudnessCurveJson(loudnessCurve(o)));
        w.end();
        emit(w.str());
    });
}

void PluginCore::setSource(std::shared_ptr<const AudioBuffer> b, const std::string& name, const WavInfo& info) {
    busy("load", true);
    Analysis a = analyze(*b);
    // 1.6: file: mono o stereo; ascolto dalla DAW: formato del bus (info.channels = canali del bus)
    const ChannelFormat sf = info.channels == 1 ? ChannelFormat::Mono
                             : info.channels > 2 && formatMasterable(formatForCount(info.channels)) ? formatForCount(info.channels)
                                                                                                     : ChannelFormat::Stereo;
    {
        std::lock_guard<std::recursive_mutex> lk(mx_);
        srcFormat_ = sf;
        source_ = b;
        sourceName_ = name;
        before_ = a;
        hasBefore_ = true;
        previewParamsGen_ = 0;  // nuova sorgente: anteprima con i parametri attuali
    }
    JsonWriter w;
    w.begin();
    w.text("type", "loaded");
    w.text("path", name);
    w.num("seconds", b->seconds());
    w.num("sampleRate", b->sampleRate);
    w.num("channels", info.channels);
    w.num("bits", info.bits);
    w.raw("float", info.isFloat ? "true" : "false");
    w.raw("analysis", analysisToJson(a));
    w.raw("peaks", peaksJson(*b));
    w.text("layout", channelLayout(sf).key);         // 1.6: "mono" "stereo" "quad" "5.1" "7.1" "7.1.4"
    w.text("channelOrder", channelLayout(sf).order);  // es. "L R C LFE Ls Rs"
    if (info.channels > 2) w.raw("frontPairOnly", "true");  // bus multicanale: si ascolta solo la coppia L/R
    writeViewChannels(w, *b, sf);
    w.raw("spectrogram", spectrogramJson(spectrogram(*b)));
    w.raw("loudness", loudnessCurveJson(loudnessCurve(*b)));
    w.end();
    {
        std::lock_guard<std::recursive_mutex> lk(mx_);
        lastLoaded_ = w.str();
        lastRecog_.clear();
        lastNotes_.clear();
    }
    emit(w.str());
    busy("load", false);
    lastParamChange_ = std::chrono::steady_clock::now() - std::chrono::seconds(1);
    if (const Yamnet* nt = net()) {
        busy("recognize", true);
        StyleGuess gs = guessStyle(*b, a, nt);
        std::string ev = "{\"type\":\"recognized\",\"path\":" + JsonWriter::quote(name) + ",\"recognition\":" + recognitionJson(gs) + "}";
        {
            std::lock_guard<std::recursive_mutex> lk(mx_);
            lastRecog_ = ev;
        }
        emit(ev);
        busy("recognize", false);
    }
}

void PluginCore::startLearn() {
    learning_.store(false, std::memory_order_seq_cst);
    while (capBusy_.load(std::memory_order_seq_cst)) std::this_thread::yield();
    capFs_ = fs_;
    capLen_ = size_t(kMaxLearnSeconds * capFs_);
    capL_.assign(capLen_, 0.0f);
    capR_.assign(capLen_, 0.0f);
    capPos_.store(0);
    learning_.store(true, std::memory_order_seq_cst);
    emit("{\"type\":\"learn\",\"on\":true,\"seconds\":0,\"max\":" + std::to_string(int(kMaxLearnSeconds)) + "}");
}

void PluginCore::stopLearn() {
    if (!learning_.exchange(false)) return;
    while (capBusy_.load(std::memory_order_seq_cst)) std::this_thread::yield();
    size_t n = capPos_.load();
    double sec = double(n) / capFs_;
    char b[96];
    std::snprintf(b, sizeof b, "{\"type\":\"learn\",\"on\":false,\"seconds\":%.1f,\"max\":%.0f}", sec, kMaxLearnSeconds);
    emit(b);
    if (sec < 3) {
        emitError("Listening too short: play the track in the DAW for at least 3 seconds, then stop listening.", "learn");
        return;
    }
    std::shared_ptr<AudioBuffer> buf(new AudioBuffer);
    buf->sampleRate = capFs_;
    buf->l.assign(capL_.begin(), capL_.begin() + long(n));
    buf->r.assign(capR_.begin(), capR_.begin() + long(n));
    std::vector<float>().swap(capL_);
    std::vector<float>().swap(capR_);
    capLen_ = 0;
    char name[64];
    std::snprintf(name, sizeof name, "Listened from the DAW, %d s", int(std::lround(sec)));
    WavInfo info;
    info.channels = channelCount();  // 1.6: canali del bus (si cattura la coppia frontale; mono: C due volte)
    info.bits = 32;
    info.isFloat = true;
    std::string nm = name;
    post([this, buf, nm, info] { setSource(buf, nm, info); });
}

// ---------- comandi dell'interfaccia
void PluginCore::handle(const std::string& line) {
    JsonValue c;
    std::string err;
    if (!JsonValue::parse(line, c, err) || c.type != JsonValue::Object) { emitError("invalid JSON: " + err); return; }
    const std::string cmd = c.string("cmd");
    // Suite: niente assistente, file, ascolto, esportazione ne' pagine dei controller
    if (!isMother(*ed_) && (cmd == "learn" || cmd == "load" || cmd == "reference" || cmd == "clearReference" || cmd == "auto" ||
                            cmd == "export" || cmd == "remotePage" || cmd == "remoteMap")) {
        emitError(std::string("Not available in ") + ed_->name + ".", cmd);
        return;
    }
    // senza email: niente ascolto, analisi o mastering (l'interfaccia mostra la richiesta dell'email)
    if (!account::unlocked() && (cmd == "learn" || cmd == "load" || cmd == "reference" || cmd == "auto")) {
        emitError("Enter your email to use PRECISION.", cmd);
        return;
    }
    if (cmd == "hello") {
        JsonWriter w;
        w.begin();
        w.text("type", "hello");
        w.text("version", kPluginVersion);
        w.raw("paramTable", paramTableJson());
        w.raw("params", paramsToJson(uiParams()));
        w.raw("legacyDefaults", legacyDefaultsJson());  // 1.6: migrazione di impostazioni e preset vecchi
        w.num("stateVersion", kStateVersion);
        if (!isMother(*ed_)) {  // Suite: edizione, pannello o vista, parametri esposti
            JsonWriter e;
            e.begin();
            e.text("key", ed_->key);
            e.text("name", ed_->name);
            e.text("kind", editionKindKey(ed_->kind));
            e.text("ui", ed_->ui);
            e.text("onParam", ed_->onParam);
            e.text("version", editionVersion(*ed_));
            size_t tn = 0;
            const ParamInfo* tt = paramTable(tn);
            e.beginArray("params");
            for (size_t i : hostIds_) e.text(nullptr, tt[i].id);
            e.endArray();
            e.num("latency", latencySamples());
            e.end();
            w.raw("edition", e.str());
        }
        char dev[64];
        std::snprintf(dev, sizeof dev, "%s · %.1f kHz", format_.c_str(), fs_ / 1000.0);
        w.text("device", dev);
        w.raw("audioOk", "true");
        w.raw("model", modelAvailable() ? "true" : "false");
        w.raw("plugin", "true");
        w.num("learnMax", kMaxLearnSeconds);
        w.text("busLayout", channelLayout(fmt_).key);    // 1.6: formato del bus della traccia
        w.text("busOrder", channelLayout(fmt_).order);
        if (remotePagesEnabled()) {
            std::string pages = "[";
            for (size_t i = 0; i < kRemotePageCount; ++i) pages += (i ? "," : "") + JsonWriter::quote(kRemotePages[i].name);
            w.raw("remotePages", pages + "]");
            w.num("remotePage", remotePage());
        }
        w.end();
        emit(w.str());
    } else if (cmd == "params") {
        const JsonValue* pv = c.get("params");
        if (!pv || pv->type != JsonValue::Object) { emitError("missing params object", cmd); return; }
        size_t n = 0;
        const ParamInfo* t = paramTable(n);
        bool any = false;
        for (const auto& kv : pv->obj) {
            if (kv.second.type != JsonValue::Number) continue;
            for (size_t i = 0; i < n; ++i) {
                if (kv.first != t[i].id) continue;
                if (int(i) == onIdx_) {  // Suite: l'interruttore del pannello e' il bypass del plugin
                    const bool off = std::lround(kv.second.num) != 1;
                    if (off != hostBypass_.load()) {
                        setHostBypass(off);
                        if (onBypassFromUi) onBypassFromUi(off);
                    }
                    break;
                }
                if (!isHost_[i]) break;  // Suite: parametro che questa edizione non ha
                double v = clampd(kv.second.num, t[i].min, t[i].max);
                if (vals_[i].load() != v) {
                    vals_[i].store(v);
                    any = true;
                    if (onParamFromUi) onParamFromUi(i, v);
                }
                break;
            }
        }
        if (any) gen_.fetch_add(1, std::memory_order_release);
    } else if (cmd == "remotePage") {
        // pagina scelta nell'interfaccia: la DAW la registra come un cambio del parametro "Controller page"
        setRemotePage(c.number("page", 0));
        if (onParamFromUi) onParamFromUi(kRemotePageTag, remotePage());
    } else if (cmd == "remoteMap") {
        // "Collega al controller": tocca il selettore e le 8 manopole, in ordine. In Ableton, con Configure attivo,
        // compaiono cosi' sul Push; nelle altre DAW servono per l'apprendimento MIDI / Smart Controls.
        if (onParamFromUi) {
            onParamFromUi(kRemotePageTag, remotePage());
            for (size_t k = 0; k < kRemoteSlots; ++k) onParamFromUi(kRemoteSlotTag0 + unsigned(k), remoteSlotNorm(k));
        }
    } else if (cmd == "bypass") {
        abBypass_.store(c.boolean("on", !abBypass_.load()));
        emitState();
    } else if (cmd == "match") {
        match_.store(c.boolean("on", !match_.load()));
        emitState();
    } else if (cmd == "resetMeters") {
        resetMeters_.store(true);
        resetInteg_.store(true);
    } else if (cmd == "learn") {
        if (c.boolean("on", !learning_.load())) startLearn();
        else stopLearn();
    } else if (cmd == "load") {
        std::string p = c.string("path");
        busy("load", true);
        post([this, p] {
            std::shared_ptr<AudioBuffer> b(new AudioBuffer);
            std::string e;
            WavInfo info;
            if (!readAudio(p, *b, e, &info)) { busy("load", false); emitError(e, "load"); return; }
            setSource(b, p, info);
        });
    } else if (cmd == "reference") {
        std::string p = c.string("path");
        busy("reference", true);
        post([this, p] {
            AudioBuffer rb;
            std::string e;
            if (!readAudio(p, rb, e)) { busy("reference", false); emitError(e, "reference"); return; }
            Analysis ra = analyze(rb);
            {
                std::lock_guard<std::recursive_mutex> lk(mx_);
                reference_ = ra;
                hasReference_ = true;
                referencePath_ = p;
            }
            JsonWriter w;
            w.begin();
            w.text("type", "reference");
            w.text("path", p);
            w.raw("analysis", analysisToJson(ra));
            w.end();
            emit(w.str());
            busy("reference", false);
        });
    } else if (cmd == "clearReference") {
        {
            std::lock_guard<std::recursive_mutex> lk(mx_);
            hasReference_ = false;
            referencePath_.clear();
        }
        emit("{\"type\":\"reference\",\"path\":null}");
    } else if (cmd == "auto") {
        std::shared_ptr<const AudioBuffer> b;
        {
            std::lock_guard<std::recursive_mutex> lk(mx_);
            b = source_;
        }
        if (!b) { emitError("First press Listen and play the track in the DAW (or open a file).", cmd); return; }
        AutoOptions opt;
        opt.style = styleFromKey(c.string("style", "neutral"));
        opt.targetLufs = c.number("target", NAN);
        opt.ceiling = c.number("ceiling", -1);
        bool useRef = c.boolean("useReference", true);
        bool refLoud = c.boolean("referenceLoudness", false);
        Params base = currentParams();
        busy("auto", true);
        post([this, b, opt, useRef, refLoud, base]() mutable {
            Analysis ref;
            bool haveRef;
            {
                std::lock_guard<std::recursive_mutex> lk(mx_);
                ref = reference_;
                haveRef = hasReference_;
            }
            if (useRef && haveRef) { opt.reference = &ref; opt.useReferenceLoudness = refLoud; }
            if (opt.style == Style::Auto) opt.classifier = net();
            opt.model = learnedModel();
            {  // voce isolata (Demucs) per la protezione della voce: modello in Contents/Resources del bundle
                const std::string exe = platform::modulePath((const void*)&modelAnchor);
                if (!exe.empty()) opt.separator = sharedDemucs(exe);
            }
            opt.progress = [this](double v) {
                char pb[96];
                std::snprintf(pb, sizeof pb, "{\"type\":\"progress\",\"task\":\"auto\",\"value\":%.3f}", v);
                emit(pb);
            };
            AutoResult r = autoMaster(*b, opt, base);
            setAllFromUi(r.params);
            ++previewGen_;
            double mg = (std::isfinite(r.after.integrated) && std::isfinite(r.before.integrated))
                            ? clampd(r.before.integrated - r.after.integrated, -30, 6) : 0;
            matchGainDb_.store(mg);
            {
                std::lock_guard<std::recursive_mutex> lk(mx_);
                previewParamsGen_ = gen_.load();  // il risultato e' gia' qui: niente anteprima doppia
            }
            JsonWriter w;
            w.begin();
            w.text("type", "auto");
            w.raw("params", paramsToJson(r.params));
            w.raw("before", analysisToJson(r.before));
            w.raw("after", analysisToJson(r.after));
            w.num("matchGainDb", mg);
            w.raw("peaks", peaksJson(r.output));
            {
                ChannelFormat sf;
                { std::lock_guard<std::recursive_mutex> lk(mx_); sf = srcFormat_; }
                writeViewChannels(w, r.output, sf);  // 1.6: corsie per canale
            }
            w.raw("spectrogram", spectrogramJson(spectrogram(r.output)));
            w.raw("loudness", loudnessCurveJson(loudnessCurve(r.output)));
            w.raw("usedReference", opt.reference ? "true" : "false");
            w.text("style", styleKey(r.style));
            if (r.styleGuessed) { w.text("detectedStyle", styleKey(r.style)); w.raw("recognition", recognitionJson(r.guess)); }
            w.num("voice", r.voice);
            w.num("target", r.targetLufs);
            w.raw("ml", r.optimized ? "true" : "false");
            w.beginArray("notes");
            for (const auto& note : r.notes) w.text(nullptr, note);
            w.endArray();
            w.end();
            {
                JsonWriter nw;
                nw.begin();
                nw.text("type", "notes");
                if (r.styleGuessed) nw.text("detectedStyle", styleKey(r.style));
                nw.beginArray("notes");
                for (const auto& note : r.notes) nw.text(nullptr, note);
                nw.endArray();
                nw.end();
                std::lock_guard<std::recursive_mutex> lk(mx_);
                lastNotes_ = nw.str();
            }
            emit(w.str());
            busy("auto", false);
        });
    } else if (cmd == "play" || cmd == "pause" || cmd == "seek") {
        // nel plugin il trasporto e' quello della DAW
    } else if (cmd == "export") {
        emitError("In the plug-in the master is printed by the DAW (render / bounce the track).", cmd);
    } else {
        emitError("unknown command: " + cmd, cmd);
    }
}

}  // namespace precision
