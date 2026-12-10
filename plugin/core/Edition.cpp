// FCP PRECISION Suite - tabella delle edizioni (docs/beta/SUITE.md). Compilato una volta per edizione con
// -DPRECISION_EDITION=<chiave> (vedi plugin/plugin.mk, regola "suite"); senza definizione = PRECISION madre.
#include "Edition.h"

#include <cstring>

#include "precision/Chain.h"
#include "precision/Params.h"

#define PREC_STR2(x) #x
#define PREC_STR(x) PREC_STR2(x)

namespace precision {

namespace {
// Identita' fisse: subtype AU e FUID VST3 generati una volta (08/12/2026) e mai piu' cambiati.
// La madre (prima riga) ha le identita' della 1.5: AU aufx/Prcs/Fcpl, FUID 5C1E7A42-9B3D4F61-A8C2E0F4-17D6B395.
const EditionInfo kEditions[] = {
    {"", "FCP PRECISION", "FCP PRECISION", EditionKind::Mother, kEditionNone, "", "", "",
     "Prcs", {0x5C1E7A42, 0x9B3D4F61, 0xA8C2E0F4, 0x17D6B395}, "Fx|Mastering", "Effects", "Mastering with assistant and genre recognition"},
    // ---- moduli operativi
    {"input", "PRECISION Input", "PRECISION Input", EditionKind::Module, kEditionInput, "input", "",
     "inputGain inModel inDrive inMix inPhaseL inPhaseR inHpf inHpfSlope inLpf mcTrim1 mcTrim2 mcTrim3 mcTrim4 mcTrim5 mcTrim6 "
     "mcTrim7 mcTrim8 mcTrim9 mcTrim10 mcTrim11 mcTrim12 mcLfe",
     "PrIn", {0x28A4F730, 0x6D4141ED, 0xB01DC2FE, 0x17241DCA}, "Fx|Tools", "Effects", "Input trim and console input stage"},
    {"mseq", "PRECISION M/S EQ", "PRECISION MS EQ", EditionKind::Module, ModMs, "ms", "msOn",
     "msMidLowFreq msMidLowGain msMidFreq msMidGain msMidQ msMidHighFreq msMidHighGain msSideFreq msSideGain msSideQ "
     "msSideHighFreq msSideHighGain msMode msSolo dynAttack dynRelease msMidLowDyn msMidLowThr msMidDyn msMidThr msMidHighDyn "
     "msMidHighThr msSideDyn msSideThr msSideHighDyn msSideHighThr bassMono mcLfe",
     "PrMS", {0x1450B671, 0x0B6E4220, 0x887CACF2, 0x31B5CA41}, "Fx|EQ", "EQ", "Mid/Side and L/R dynamic equalizer"},
    {"eq", "PRECISION Equalizer", "PRECISION Equalizer", EditionKind::Module, ModEq, "eq", "eqOn",
     "hpfFreq lowShelfFreq lowShelfGain lowMidFreq lowMidGain lowMidQ highMidFreq highMidGain highMidQ highShelfFreq "
     "highShelfGain dynAttack dynRelease lowShelfDyn lowShelfThr lowMidDyn lowMidThr highMidDyn highMidThr highShelfDyn "
     "highShelfThr mcLfe",
     "PrEQ", {0xEB854974, 0x316E45EA, 0x83AE569F, 0xC5526BB4}, "Fx|EQ", "EQ", "Dynamic equalizer"},
    {"passiveeq", "PRECISION Passive EQ", "PRECISION Passive EQ", EditionKind::Module, ModPeq, "peq", "peqOn",
     "@peq -peqOn -peqPos mcLfe",
     "PrPQ", {0x12527E20, 0xC5D74699, 0xA0EF2587, 0x31BA416E}, "Fx|EQ", "EQ", "Passive program equalizer"},
    {"deesser", "PRECISION De-esser", "PRECISION De-esser", EditionKind::Module, ModDeess, "deess", "deessOn",
     "@deess -deessOn mcLfe",
     "PrDS", {0x34616CF1, 0x33724766, 0x8DAC66B2, 0xE8A2FED6}, "Fx|Dynamics", "Dynamics", "De-esser"},
    {"dynamics", "PRECISION Dynamics", "PRECISION Dynamics", EditionKind::Module, ModComp, "comp", "compOn",
     "compMode compLink compKnee xoverLow xoverHigh lowThreshold lowRatio lowAttack lowRelease lowMakeup lowRange lowExpand "
     "midThreshold midRatio midAttack midRelease midMakeup midRange midExpand highThreshold highRatio highAttack highRelease "
     "highMakeup highRange highExpand mcLfe",
     "PrDy", {0xABD9763F, 0x4CE3426C, 0xA778E627, 0xFFF30F14}, "Fx|Dynamics", "Dynamics", "Multiband compressor"},
    {"colourcomp", "PRECISION Colour Compressor", "PRECISION Colour Compressor", EditionKind::Module, ModColor, "color", "colorOn",
     "@color -colorOn -colorPos mcLfe",
     "PrCC", {0x5CC78C56, 0x2ECF47D0, 0xA287EF91, 0x2F10CC7B}, "Fx|Dynamics", "Dynamics", "Colour mastering compressor"},
    {"transient", "PRECISION Transient", "PRECISION Transient", EditionKind::Module, ModTrans, "trans", "transOn",
     "@trans -transOn mcLfe",
     "PrTr", {0x493D80A8, 0x934B43F7, 0x88B525ED, 0x32C75665}, "Fx|Dynamics", "Dynamics", "Transient shaper"},
    {"saturator", "PRECISION Saturator", "PRECISION Saturator", EditionKind::Module, ModSat, "sat", "satOn",
     "@sat -satOn mcLfe",
     "PrSt", {0x727ABEDA, 0xFAE34340, 0xAEEF4F77, 0x70E76C78}, "Fx|Distortion", "Distortion", "Saturation"},
    {"stereo", "PRECISION Stereo", "PRECISION Stereo", EditionKind::Module, ModWidth, "width", "widthOn",
     "width widthLow widthMid widthHigh widthXLow widthXHigh stShuffleFreq stSpace stInTrim stOutTrim mcLfe",
     "PrSW", {0xD49A8632, 0xB7E84190, 0x908C8AC9, 0xF77751CF}, "Fx|Spatial", "Effects", "Stereo image"},
    {"clipper", "PRECISION Clipper", "PRECISION Clipper", EditionKind::Module, ModClip, "clip", "clipOn",
     "@clip -clipOn mcLfe",
     "PrCl", {0x7B78B8E1, 0xAAC543A2, 0x95060220, 0xDACEB3F2}, "Fx|Dynamics", "Dynamics", "Soft clipper"},
    {"gluecomp", "PRECISION Glue Compressor", "PRECISION Glue Compressor", EditionKind::Module, ModGlue, "glue", "glueOn",
     "@glue -glueOn mcLfe",
     "PrGl", {0x55C39CCA, 0xA16D4288, 0xA5DDC733, 0xD18168D8}, "Fx|Dynamics", "Dynamics", "Bus glue compressor"},
    {"limiter", "PRECISION Limiter", "PRECISION Limiter", EditionKind::Module, kEditionLimiter, "lim", "limiterOn",
     "gain ceiling limiterRelease limiterAuto limiterTp limiterType",
     "PrLm", {0xCBFAF533, 0x1FEE4FB3, 0x847D8161, 0xC6265DA9}, "Fx|Dynamics", "Dynamics", "True peak limiter"},
    // ---- misuratore e visualizzatori: audio passante identico al bit, latenza 0, nessun parametro
    {"meter", "PRECISION Meter", "PRECISION Meter", EditionKind::Meter, kEditionNone, "meter", "", "",
     "PrMt", {0xD89323BC, 0xF94A4843, 0xA50D5BFA, 0xB9213060}, "Fx|Analyzer", "Analyzer", "Loudness and level meter"},
    {"spectrum", "PRECISION Spectrum", "PRECISION Spectrum", EditionKind::Viewer, kEditionNone, "spectrum", "", "",
     "PrSp", {0x70C74F1B, 0x30714B3A, 0x9030F62C, 0x12B79B62}, "Fx|Analyzer", "Analyzer", "Spectrum analyzer"},
    {"spectrogram", "PRECISION Spectrogram", "PRECISION Spectrogram", EditionKind::Viewer, kEditionNone, "spectrogram", "", "",
     "PrSg", {0x54463B3A, 0x780445EC, 0x8C624448, 0x7AF9B1CF}, "Fx|Analyzer", "Analyzer", "Live spectrogram"},
    {"sonogram", "PRECISION Sonogram", "PRECISION Sonogram", EditionKind::Viewer, kEditionNone, "sonogram", "", "",
     "PrSo", {0x565B25B7, 0x5172464B, 0x8AEF9268, 0x589CCB42}, "Fx|Analyzer", "Analyzer", "Live sonogram"},
    {"waveform", "PRECISION Waveform", "PRECISION Waveform", EditionKind::Viewer, kEditionNone, "waveform", "", "",
     "PrWv", {0xB77CBE8C, 0x1AF641FD, 0xB73348F3, 0xB4C73A9A}, "Fx|Analyzer", "Analyzer", "Live scrolling waveform"},
    {"loudness", "PRECISION Loudness", "PRECISION Loudness", EditionKind::Viewer, kEditionNone, "loudness", "", "",
     "PrLd", {0xD1F5BBB8, 0xD9634F4B, 0xB4A998B4, 0xFB566300}, "Fx|Analyzer", "Analyzer", "Loudness history"},
    {"stereoscope", "PRECISION Stereo Scope", "PRECISION Stereo Scope", EditionKind::Viewer, kEditionNone, "stereo", "", "",
     "PrSc", {0x46E123B1, 0x4B9149D6, 0x87CD59D4, 0x98990D4F}, "Fx|Analyzer", "Analyzer", "Vectorscope and correlation"},
};
constexpr size_t kEditionCount = sizeof(kEditions) / sizeof(kEditions[0]);
}  // namespace

const EditionInfo* editionTable(size_t& count) {
    count = kEditionCount;
    return kEditions;
}

const EditionInfo* findEdition(const std::string& key) {
    for (const auto& e : kEditions)
        if (key == e.key) return &e;
    return nullptr;
}

const EditionInfo& currentEdition() {
#ifdef PRECISION_EDITION
    static const EditionInfo* e = findEdition(PREC_STR(PRECISION_EDITION));
    return e ? *e : kEditions[0];
#else
    return kEditions[0];
#endif
}

std::vector<size_t> editionParamIndices(const EditionInfo& e) {
    size_t n = 0;
    const ParamInfo* t = paramTable(n);
    std::vector<size_t> out;
    if (isMother(e)) {
        for (size_t i = 0; i < n; ++i) out.push_back(i);
        return out;
    }
    std::vector<bool> in(n, false);
    std::string spec = e.params, tok;
    auto apply = [&](const std::string& w) {
        if (w.empty()) return;
        if (w[0] == '@') {
            const std::string pre = w.substr(1);
            for (size_t i = 0; i < n; ++i) {
                const char* id = t[i].id;
                if (std::strncmp(id, pre.c_str(), pre.size()) == 0 && id[pre.size()] >= 'A' && id[pre.size()] <= 'Z') in[i] = true;
            }
        } else if (w[0] == '-') {
            for (size_t i = 0; i < n; ++i) if (w.compare(1, std::string::npos, t[i].id) == 0) in[i] = false;
        } else {
            for (size_t i = 0; i < n; ++i) if (w == t[i].id) in[i] = true;
        }
    };
    for (char c : spec) {
        if (c == ' ') { apply(tok); tok.clear(); } else tok += c;
    }
    apply(tok);
    for (size_t i = 0; i < n; ++i) if (in[i]) out.push_back(i);
    return out;
}

int editionOnIndex(const EditionInfo& e) {
    if (!e.onParam || !e.onParam[0]) return -1;
    size_t n = 0;
    const ParamInfo* t = paramTable(n);
    for (size_t i = 0; i < n; ++i) if (std::strcmp(t[i].id, e.onParam) == 0) return int(i);
    return -1;
}

const char* editionKindKey(EditionKind k) {
    switch (k) {
        case EditionKind::Mother: return "mother";
        case EditionKind::Module: return "module";
        case EditionKind::Meter: return "meter";
        default: return "viewer";
    }
}

std::string editionBundleId(const EditionInfo& e, const char* format) {
    std::string b = "it.felicianochiriaco.precision.";
    if (!isMother(e)) b += std::string(e.key) + ".";
    return b + format;
}

std::string editionVersion(const EditionInfo& e) { return isMother(e) ? "1.6.0-beta.1" : "1.6.0"; }

}  // namespace precision
