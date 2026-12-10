// FCP PRECISION - plugin VST3 (SDK Steinberg, licenza MIT). Un solo componente (processore + controller),
// stessa catena e stessa interfaccia del plugin AU e dell'app.
// Mac e Windows: finestra HTML (WebEditor.mm, WebEditorWin.cpp). Linux: per ora i controlli generici della DAW.
#if defined(__APPLE__)
#include <dispatch/dispatch.h>
#include <pthread.h>
#elif defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif
#include <functional>
#include <mutex>
#include <thread>

#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

#include "base/source/fstreamer.h"
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/gui/iplugview.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "pluginterfaces/vst/vsttypes.h"
#include "public.sdk/source/common/pluginview.h"
#include "public.sdk/source/main/pluginfactory.h"
#include "public.sdk/source/vst/utility/stringconvert.h"
#include "public.sdk/source/vst/vstsinglecomponenteffect.h"

#include "../core/PluginCore.h"
#include "../ui/WebEditor.h"

using namespace Steinberg;
using namespace Steinberg::Vst;
using precision::PluginCore;
using precision::ChannelFormat;

// Interfaccia che REAPER offre ai plugin VST3 (dal suo SDK pubblico, reaper_vst3_interfaces.h):
// permette di chiedere a REAPER la traccia del plugin e il file audio dei suoi item.
class IReaperHostApplication : public FUnknown {
public:
    virtual void* PLUGIN_API getReaperApi(CStringA funcname) = 0;
    virtual void* PLUGIN_API getReaperParent(uint32 w) = 0;
    virtual void* PLUGIN_API reaperExtended(uint32 call, void* parm1, void* parm2, void* parm3) = 0;
    static const FUID iid;
};
DECLARE_CLASS_IID(IReaperHostApplication, 0x79655E36, 0x77EE4267, 0xA573FEDD, 0x9FB6A0D4)
DEF_CLASS_IID(IReaperHostApplication)

namespace {
// Il file audio da analizzare, scelto in REAPER: item selezionato sulla traccia del plugin, poi un item
// selezionato qualsiasi (plugin sul master), poi il primo item della traccia. Stringa vuota se non c'e'.
std::string reaperAudioFile(IReaperHostApplication* r) {
    if (!r) return {};
    auto api = [r](const char* n) { return r->getReaperApi(n); };
    auto countSel = (int (*)(void*))api("CountSelectedMediaItems");
    auto getSel = (void* (*)(void*, int))api("GetSelectedMediaItem");
    auto countTr = (int (*)(void*))api("CountTrackMediaItems");
    auto getTr = (void* (*)(void*, int))api("GetTrackMediaItem");
    auto itemTrack = (void* (*)(void*))api("GetMediaItem_Track");
    auto activeTake = (void* (*)(void*))api("GetActiveTake");
    auto takeSrc = (void* (*)(void*))api("GetMediaItemTake_Source");
    auto srcParent = (void* (*)(void*))api("GetMediaSourceParent");
    auto srcName = (void (*)(void*, char*, int))api("GetMediaSourceFileName");
    if (!activeTake || !takeSrc || !srcName) return {};
    void* track = r->getReaperParent(1);
    void* proj = r->getReaperParent(3);
    auto fileOf = [&](void* item) -> std::string {
        void* take = item ? activeTake(item) : nullptr;
        void* src = take ? takeSrc(take) : nullptr;
        for (int depth = 0; src && depth < 4; ++depth) {  // sezioni / inversioni: il file sta nella sorgente madre
            char buf[4096] = {0};
            srcName(src, buf, sizeof buf);
            if (buf[0]) return buf;
            src = srcParent ? srcParent(src) : nullptr;
        }
        return {};
    };
    std::string any;
    if (countSel && getSel) {
        int n = countSel(proj);
        for (int i = 0; i < n; ++i) {
            void* it = getSel(proj, i);
            std::string f = fileOf(it);
            if (f.empty()) continue;
            if (track && itemTrack && itemTrack(it) == track) return f;
            if (any.empty()) any = f;
        }
    }
    if (!any.empty()) return any;
    if (track && countTr && getTr)
        for (int i = 0, n = countTr(track); i < n; ++i) {
            std::string f = fileOf(getTr(track, i));
            if (!f.empty()) return f;
        }
    return {};
}


// Identificativo unico del plugin (non cambiarlo: le DAW lo usano per ritrovare il plugin nei progetti).
// Madre: 5C1E7A42-9B3D4F61-A8C2E0F4-17D6B395; Suite: tabella fissa in plugin/core/Edition.cpp (docs/beta/SUITE.md).
const precision::EditionInfo& kEd = precision::currentEdition();
const FUID kPrecisionUid(kEd.fuid[0], kEd.fuid[1], kEd.fuid[2], kEd.fuid[3]);
constexpr ParamID kBypassTag = 1000;

std::u16string u16(const std::string& s) { return VST3::StringConvert::convert(s); }

// ---------- parametro con unita' reali; frequenze su scala logaritmica
class RealParam : public Parameter {
public:
    RealParam(ParamID tag, const precision::ParamInfo& pi) : pi_(pi) {
        std::u16string title = u16(pi.labelEn), unit = u16(pi.unit), shortT = u16(pi.labelEn);  // software in inglese
        info.id = tag;
        std::memset(info.title, 0, sizeof info.title);
        std::memset(info.shortTitle, 0, sizeof info.shortTitle);
        std::memset(info.units, 0, sizeof info.units);
        std::memcpy(info.title, title.data(), std::min(title.size(), size_t(127)) * sizeof(char16));
        std::memcpy(info.shortTitle, shortT.data(), std::min(shortT.size(), size_t(127)) * sizeof(char16));
        std::memcpy(info.units, unit.data(), std::min(unit.size(), size_t(127)) * sizeof(char16));
        bool boolean = pi.min == 0 && pi.max == 1 && std::string(pi.unit).empty() && (pi.def == 0 || pi.def == 1);
        info.stepCount = boolean ? 1 : 0;
        info.flags = ParameterInfo::kCanAutomate;
        info.unitId = kRootUnitId;
        log_ = std::string(pi.unit) == "Hz" && pi.min > 0;
        info.defaultNormalizedValue = toNormalized(pi.def);
        setNormalized(info.defaultNormalizedValue);
        precision = 2;
    }
    ParamValue toPlain(ParamValue n) const override {
        n = std::min(1.0, std::max(0.0, n));
        if (info.stepCount == 1) return n >= 0.5 ? 1.0 : 0.0;
        if (log_) return pi_.min * std::pow(pi_.max / pi_.min, n);
        return pi_.min + n * (pi_.max - pi_.min);
    }
    ParamValue toNormalized(ParamValue v) const override {
        v = std::min(pi_.max, std::max(pi_.min, v));
        if (log_) return std::log(v / pi_.min) / std::log(pi_.max / pi_.min);
        return (v - pi_.min) / (pi_.max - pi_.min);
    }
    void toString(ParamValue n, String128 out) const override {
        double v = toPlain(n);
        char b[64];
        if (info.stepCount == 1) std::snprintf(b, sizeof b, "%s", v >= 0.5 ? "On" : "Off");
        else if (std::string(pi_.unit) == "Hz" && v >= 1000) std::snprintf(b, sizeof b, "%.2f k", v / 1000.0);
        else if (std::fabs(v) >= 100) std::snprintf(b, sizeof b, "%.0f", v);
        else std::snprintf(b, sizeof b, "%.2f", v);
        VST3::StringConvert::convert(std::string(b), out);
    }
    bool fromString(const TChar* s, ParamValue& n) const override {
        std::string t = VST3::StringConvert::convert(std::u16string(reinterpret_cast<const char16_t*>(s)));
        double mul = 1;
        for (char& c : t) if (c == ',') c = '.';
        if (info.stepCount == 1 && (t == "On" || t == "Off")) { n = t == "On" ? 1 : 0; return true; }
        if (t.find('k') != std::string::npos) mul = 1000;
        char* end = nullptr;
        double v = std::strtod(t.c_str(), &end);
        if (end == t.c_str()) return false;
        n = toNormalized(v * mul);
        return true;
    }

private:
    precision::ParamInfo pi_;
    bool log_ = false;
};

// ---------- pagine per i controller: una manopola che segue il parametro scelto dalla pagina (nome e valore cambiano)
class RemoteSlotParam : public Parameter {
public:
    RemoteSlotParam(PluginCore* core, size_t slot) : core_(core), slot_(slot) {
        info.id = PluginCore::kRemoteSlotTag0 + ParamID(slot);
        info.stepCount = 0;
        info.flags = ParameterInfo::kCanAutomate;
        info.unitId = kRootUnitId;
        info.defaultNormalizedValue = 0;
        std::memset(info.units, 0, sizeof info.units);
        refreshTitle();
    }
    void refreshTitle() {
        std::string n = core_->remoteSlotName(slot_);
        if (n.empty()) n = "-";
        std::u16string t = u16(n);
        std::memset(info.title, 0, sizeof info.title);
        std::memset(info.shortTitle, 0, sizeof info.shortTitle);
        std::memcpy(info.title, t.data(), std::min(t.size(), size_t(127)) * sizeof(char16));
        std::memcpy(info.shortTitle, t.data(), std::min(t.size(), size_t(127)) * sizeof(char16));
    }
    void toString(ParamValue n, String128 out) const override { VST3::StringConvert::convert(core_->remoteSlotText(slot_, n), out); }
    bool fromString(const TChar*, ParamValue&) const override { return false; }

private:
    PluginCore* core_;
    size_t slot_;
};

// ---------- lavori da fare sul thread principale (cambi di parametro chiesti dall'assistente, che lavora in un altro thread)
#if defined(_WIN32)
// finestra solo messaggi creata sul thread principale (initialize) e distrutta con l'ultima istanza
const UINT kMainTask = WM_APP + 42;
std::mutex gMainMx;
HWND gMainWnd = nullptr;
int gMainUsers = 0;
DWORD gMainThread = 0;
LRESULT CALLBACK mainProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == kMainTask) {
        auto* f = reinterpret_cast<std::function<void()>*>(l);
        (*f)();
        delete f;
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
void mainInit() {
    std::lock_guard<std::mutex> g(gMainMx);
    if (gMainUsers++ > 0) return;
    gMainThread = GetCurrentThreadId();
    HMODULE mod = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)&mainProc, &mod);
    WNDCLASSEXW c = {};
    c.cbSize = sizeof c;
    c.lpfnWndProc = mainProc;
    c.hInstance = mod;
    c.lpszClassName = L"FCPPrecisionMainVST3";
    RegisterClassExW(&c);
    gMainWnd = CreateWindowExW(0, c.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, mod, nullptr);
}
void mainDone() {
    std::lock_guard<std::mutex> g(gMainMx);
    if (--gMainUsers > 0) return;
    if (gMainWnd) {
        MSG m;  // lavori rimasti in coda: si liberano senza eseguirli
        while (PeekMessageW(&m, gMainWnd, kMainTask, kMainTask, PM_REMOVE)) delete reinterpret_cast<std::function<void()>*>(m.lParam);
        DestroyWindow(gMainWnd);
    }
    gMainWnd = nullptr;
}
void runOnMain(std::function<void()> f) {
    if (GetCurrentThreadId() == gMainThread) { f(); return; }
    std::lock_guard<std::mutex> g(gMainMx);
    if (!gMainWnd) return;
    auto* job = new std::function<void()>(std::move(f));
    if (!PostMessageW(gMainWnd, kMainTask, 0, (LPARAM)job)) delete job;
}
#elif defined(__APPLE__)
void mainInit() {}
void mainDone() {}
void runOnMain(std::function<void()> f) {
    if (pthread_main_np()) { f(); return; }
    auto* job = new std::function<void()>(std::move(f));
    dispatch_async_f(dispatch_get_main_queue(), job, [](void* j) {
        auto* fn = static_cast<std::function<void()>*>(j);
        (*fn)();
        delete fn;
    });
}
#else
// Linux: senza finestra l'assistente non parte; un cambio da un altro thread si scarta
std::thread::id gMainId;
void mainInit() { gMainId = std::this_thread::get_id(); }
void mainDone() {}
void runOnMain(std::function<void()> f) { if (std::this_thread::get_id() == gMainId) f(); }
#endif

#if defined(__APPLE__)
const char* const kViewType = kPlatformTypeNSView;
#elif defined(_WIN32)
const char* const kViewType = kPlatformTypeHWND;
#else
const char* const kViewType = nullptr;
#endif

// ---------- finestra
class PrecisionView : public CPluginView {
public:
    explicit PrecisionView(PluginCore* core) : core_(core) {
        ViewRect r(0, 0, int32(kPrecisionEditorWidth), int32(kPrecisionEditorHeight));
        setRect(r);
    }
    tresult PLUGIN_API isPlatformTypeSupported(FIDString type) override {
        return kViewType && type && std::strcmp(type, kViewType) == 0 ? kResultTrue : kResultFalse;
    }
    tresult PLUGIN_API attached(void* parent, FIDString type) override {
        if (isPlatformTypeSupported(type) != kResultTrue) return kResultFalse;
        view_ = precisionCreateEditor(core_, precisionUiDir(), rect.getWidth(), rect.getHeight());
        precisionAttachEditor(view_, parent);
        return CPluginView::attached(parent, type);
    }
    tresult PLUGIN_API removed() override {
        precisionReleaseEditor(view_);
        view_ = nullptr;
        return CPluginView::removed();
    }
    tresult PLUGIN_API onSize(ViewRect* r) override {
        if (r && view_) precisionResizeEditor(view_, r->getWidth(), r->getHeight());
        return CPluginView::onSize(r);
    }
    tresult PLUGIN_API canResize() override { return kResultTrue; }
    tresult PLUGIN_API checkSizeConstraint(ViewRect* r) override {
        if (!r) return kInvalidArgument;
        if (r->getWidth() < 860) r->right = r->left + 860;
        if (r->getHeight() < 560) r->bottom = r->top + 560;
        return kResultTrue;
    }

private:
    PluginCore* core_;
    void* view_ = nullptr;
};

// ---------- plugin
class PrecisionVst : public SingleComponentEffect {
public:
    static FUnknown* create(void*) { return static_cast<IAudioProcessor*>(new PrecisionVst); }

    PrecisionVst() : alive_(std::make_shared<std::atomic<bool>>(true)) {}
    ~PrecisionVst() override { alive_->store(false); }

    tresult PLUGIN_API initialize(FUnknown* context) override {
        tresult r = SingleComponentEffect::initialize(context);
        if (r != kResultOk) return r;
        mainInit();
        mainReady_ = true;
        if (context) {
            IReaperHostApplication* rh = nullptr;
            if (context->queryInterface(IReaperHostApplication::iid, (void**)&rh) == kResultOk && rh) {
                reaper_ = owned(rh);
                IReaperHostApplication* raw = rh;
                core_.hostAudioFile = [raw] { return reaperAudioFile(raw); };
            }
        }
        addAudioInput(STR16("Ingresso"), SpeakerArr::kStereo);  // 1.6: mono, stereo, quad, 5.1, 7.1, 7.1.4
        addAudioOutput(STR16("Uscita"), SpeakerArr::kStereo);
        // Suite: solo i parametri dell'edizione (stessi id della tabella); madre: tutti
        for (size_t i : core_.hostParams()) parameters.addParameter(new RealParam(ParamID(i), PluginCore::paramInfo(i)));
        parameters.addParameter(STR16("Bypass"), nullptr, 1, 0, ParameterInfo::kCanAutomate | ParameterInfo::kIsBypass, kBypassTag);
        if (core_.remotePagesEnabled()) {
            auto* page = new StringListParameter(STR16("Controller page"), PluginCore::kRemotePageTag, nullptr,
                                                 ParameterInfo::kCanAutomate | ParameterInfo::kIsList);
            for (size_t i = 0; i < PluginCore::remotePageCount(); ++i) page->appendString(u16(PluginCore::remotePageName(i)).c_str());
            parameters.addParameter(page);
            for (size_t k = 0; k < PluginCore::kRemoteSlots; ++k) parameters.addParameter(new RemoteSlotParam(&core_, k));
        }

        auto alive = alive_;
        core_.onParamFromUi = [this, alive](size_t i, double v) {
            auto apply = [this, alive, i, v] {
                if (!alive->load()) return;
                Parameter* p = parameters.getParameter(ParamID(i));
                if (!p) return;
                ParamValue n = p->toNormalized(v);
                setParamNormalized(ParamID(i), n);
                beginEdit(ParamID(i));
                performEdit(ParamID(i), n);
                endEdit(ParamID(i));
            };
            runOnMain(apply);
        };
        // Suite: l'interruttore del pannello e' il bypass del plugin (la DAW lo registra come il suo bypass)
        core_.onBypassFromUi = [this, alive](bool on) {
            runOnMain([this, alive, on] {
                if (!alive->load()) return;
                setParamNormalized(kBypassTag, on ? 1 : 0);
                beginEdit(kBypassTag);
                performEdit(kBypassTag, on ? 1 : 0);
                endEdit(kBypassTag);
            });
        };
        // pagina o valori dietro le manopole cambiati altrove: la DAW rilegge valori (e nomi, se e' cambiata la pagina)
        core_.setRemoteCallback([this, alive](bool pageChanged) {
            runOnMain([this, alive, pageChanged] {
                if (!alive->load()) return;
                syncRemote(pageChanged);
            });
        });
        // 1.6: un'istanza 2 o 3 sovracampionata entrata o uscita dalla catena: la DAW rilegge getLatencySamples
        core_.setLatencyCallback([this, alive] {
            runOnMain([this, alive] {
                if (!alive->load()) return;
                if (componentHandler) componentHandler->restartComponent(kLatencyChanged);
            });
        });
        return kResultOk;
    }

    tresult PLUGIN_API terminate() override {
        alive_->store(false);
        core_.setRemoteCallback(nullptr);
        core_.setLatencyCallback(nullptr);
        core_.onParamFromUi = nullptr;
        core_.onBypassFromUi = nullptr;
        core_.hostAudioFile = nullptr;
        reaper_ = nullptr;
        if (mainReady_) { mainDone(); mainReady_ = false; }
        return SingleComponentEffect::terminate();
    }

    // 1.6: mono, stereo, quad (k40Music), 5.1 (k51), 7.1 (k71Music = k71CineSideFill), 7.1.4 (k71_4); ingresso = uscita.
    // I canali VST3 seguono l'ordine dei bit: nel 7.1 L R C Lfe Ls Rs Sl Sr, dove Ls/Rs sono i surround posteriori
    // (= Lrs/Rrs di VIXER) e Sl/Sr i laterali (= Ls/Rs di VIXER); nel quad L R Ls Rs (-> anello FL FR RR RL).
    // chMap_[posizione VIXER] = canale VST3. Lo stereo resta il percorso 1.5.
    static bool mapArrangement(SpeakerArrangement a, ChannelFormat& f, int* map) {
        using namespace SpeakerArr;
        Speaker sp[12] = {};
        int n = 0;
        if (a == kMono) { f = ChannelFormat::Mono; sp[n++] = kSpeakerM; }
        else if (a == kStereo) { f = ChannelFormat::Stereo; sp[n++] = kSpeakerL; sp[n++] = kSpeakerR; }
        else if (a == k40Music) { f = ChannelFormat::Quad; sp[n++] = kSpeakerL; sp[n++] = kSpeakerR; sp[n++] = kSpeakerRs; sp[n++] = kSpeakerLs; }
        else if (a == k51) {
            f = ChannelFormat::S51;
            for (Speaker x : {kSpeakerL, kSpeakerR, kSpeakerC, kSpeakerLfe, kSpeakerLs, kSpeakerRs}) sp[n++] = x;
        } else if (a == k71Music || a == k71_4) {
            f = a == k71_4 ? ChannelFormat::S714 : ChannelFormat::S71;
            for (Speaker x : {kSpeakerL, kSpeakerR, kSpeakerC, kSpeakerLfe, kSpeakerSl, kSpeakerSr, kSpeakerLs, kSpeakerRs}) sp[n++] = x;
            if (a == k71_4) for (Speaker x : {kSpeakerTfl, kSpeakerTfr, kSpeakerTrl, kSpeakerTrr}) sp[n++] = x;
        } else {
            return false;
        }
        for (int k = 0; k < n; ++k) {
            int32 idx = getSpeakerIndex(sp[k], a);
            if (idx < 0) return false;
            map[k] = int(idx);
        }
        return n == getChannelCount(a);
    }
    // Formato del bus applicato al nucleo e alla mappa dei canali (stereo: percorso 1.5)
    bool applyArrangement(SpeakerArrangement a) {
        ChannelFormat f;
        int map[12];
        if (a == SpeakerArr::kStereo) {
            core_.setChannelFormat(ChannelFormat::Stereo);
            for (int k = 0; k < 12; ++k) chMap_[k] = k;
            nch_ = 2;
        } else if (mapArrangement(a, f, map) && core_.setChannelFormat(f)) {
            std::memcpy(chMap_, map, sizeof map);
            nch_ = SpeakerArr::getChannelCount(a);
        } else {
            return false;
        }
        SpeakerArrangement io[1] = {a};
        SingleComponentEffect::setBusArrangements(io, 1, io, 1);
        return true;
    }
    // 1.6 render: formato nostro con lo stesso numero di canali (per la trattativa dei bus)
    static SpeakerArrangement closestArrangement(int32 nch) {
        switch (nch) {
            case 1: return SpeakerArr::kMono;
            case 4: return SpeakerArr::k40Music;
            case 6: return SpeakerArr::k51;
            case 8: return SpeakerArr::k71Music;
            case 12: return SpeakerArr::k71_4;
            default: return SpeakerArr::kStereo;
        }
    }
    tresult PLUGIN_API setBusArrangements(SpeakerArrangement* in, int32 nIn, SpeakerArrangement* out, int32 nOut) override {
        if (nIn == 1 && nOut == 1 && in[0] == out[0] && applyArrangement(in[0])) return kResultTrue;
        // Trattativa VST3: un formato che non e' nostro (es. 7.1 Cine con Lc/Rc, 6.0, ingresso diverso dall'uscita) non
        // viene accettato, ma i bus passano al formato nostro piu' vicino con i canali dell'uscita, cosi' l'host lo
        // rilegge con getBusArrangement e puo' riproporlo (8 canali -> 7.1 Music, 12 -> 7.1.4, 6 -> 5.1, 4 -> quad,
        // 1 -> mono, altri -> stereo). Mai canali scambiati: l'ordine resta quello del formato proposto.
        // Ambisonics (B-format): nessuna proposta, la catena rovinerebbe la codifica (come nel resto di PRECISION).
        const SpeakerArrangement ambi = kSpeakerACN0 | kSpeakerACN1 | kSpeakerACN2 | kSpeakerACN3;
        const bool isAmbi = nIn >= 1 && nOut >= 1 && ((in[0] | out[0]) & ambi) != 0;
        if (nIn == 1 && nOut == 1 && !isAmbi) applyArrangement(closestArrangement(SpeakerArr::getChannelCount(out[0])));
        return kResultFalse;
    }
    tresult PLUGIN_API canProcessSampleSize(int32 s) override { return s == kSample32 ? kResultTrue : kResultFalse; }
    tresult PLUGIN_API setupProcessing(ProcessSetup& setup) override {
        core_.prepare(setup.sampleRate, setup.maxSamplesPerBlock);
        return SingleComponentEffect::setupProcessing(setup);
    }
    tresult PLUGIN_API setActive(TBool state) override {
        if (state) core_.reset();
        return SingleComponentEffect::setActive(state);
    }
    uint32 PLUGIN_API getLatencySamples() override { return uint32(core_.latencySamples()); }
    uint32 PLUGIN_API getTailSamples() override { return uint32(core_.sampleRate() * 0.5); }

    tresult PLUGIN_API process(ProcessData& d) override {
        if (IParameterChanges* pc = d.inputParameterChanges) {
            int32 n = pc->getParameterCount();
            for (int32 i = 0; i < n; ++i) {
                IParamValueQueue* q = pc->getParameterData(i);
                if (!q) continue;
                int32 pts = q->getPointCount();
                ParamValue v;
                int32 off;
                if (pts <= 0 || q->getPoint(pts - 1, off, v) != kResultTrue) continue;
                ParamID id = q->getParameterId();
                if (id == kBypassTag) core_.setHostBypass(v >= 0.5);
                else if (id == PluginCore::kRemotePageTag) {
                    if (Parameter* p = parameters.getParameter(id)) core_.setRemotePage(p->toPlain(v));
                } else if (PluginCore::isRemoteTag(id)) core_.setRemoteSlotNorm(id - PluginCore::kRemoteSlotTag0, v);
                else if (id < PluginCore::paramCount() && core_.isHostParam(id)) {
                    Parameter* p = parameters.getParameter(id);
                    if (p) core_.setParamFromHost(id, p->toPlain(v));
                }
            }
        }
        if (d.numSamples <= 0 || d.numInputs < 1 || d.numOutputs < 1) return kResultOk;
        if (d.symbolicSampleSize != kSample32) return kResultFalse;
        AudioBusBuffers& in = d.inputs[0];
        AudioBusBuffers& out = d.outputs[0];
        if (nch_ != 2) {  // 1.6: mono e multicanale, puntatori riordinati nell'ordine di VIXER
            if (in.numChannels != nch_ || out.numChannels != nch_) return kResultOk;
            const float* vin[12];
            float* vout[12];
            for (int32 k = 0; k < nch_; ++k) { vin[k] = in.channelBuffers32[chMap_[k]]; vout[k] = out.channelBuffers32[chMap_[k]]; }
            core_.processMulti(vin, vout, int(nch_), d.numSamples);
            out.silenceFlags = 0;
            return kResultOk;
        }
        if (in.numChannels < 2 || out.numChannels < 2) return kResultOk;
        core_.process(in.channelBuffers32[0], in.channelBuffers32[1], out.channelBuffers32[0], out.channelBuffers32[1], d.numSamples);
        out.silenceFlags = 0;
        return kResultOk;
    }

    tresult PLUGIN_API setState(IBStream* state) override {
        if (!state) return kInvalidArgument;
        std::string json;
        char buf[4096];
        int32 got = 0;
        while (state->read(buf, sizeof buf, &got) == kResultOk && got > 0) json.append(buf, size_t(got));
        if (!core_.loadState(json)) return kResultFalse;
        for (size_t i : core_.hostParams())
            if (Parameter* p = parameters.getParameter(ParamID(i))) setParamNormalized(ParamID(i), p->toNormalized(core_.param(i)));
        setParamNormalized(kBypassTag, core_.hostBypass() ? 1 : 0);
        if (core_.remotePagesEnabled()) syncRemote(true);
        return kResultOk;
    }

    // valori del selettore e delle 8 manopole (e dei parametri veri dietro) come li vede la DAW; nomi se pageChanged
    void syncRemote(bool pageChanged) {
        if (Parameter* p = parameters.getParameter(PluginCore::kRemotePageTag))
            setParamNormalized(PluginCore::kRemotePageTag, p->toNormalized(core_.remotePage()));
        for (size_t k = 0; k < PluginCore::kRemoteSlots; ++k) {
            ParamID tag = PluginCore::kRemoteSlotTag0 + ParamID(k);
            if (pageChanged)
                if (auto* rp = dynamic_cast<RemoteSlotParam*>(parameters.getParameter(tag))) rp->refreshTitle();
            setParamNormalized(tag, core_.remoteSlotNorm(k));
            int t = core_.remoteSlotTarget(k);
            if (t >= 0)
                if (Parameter* p = parameters.getParameter(ParamID(t))) setParamNormalized(ParamID(t), p->toNormalized(core_.param(size_t(t))));
        }
        if (componentHandler) componentHandler->restartComponent(kParamValuesChanged | (pageChanged ? kParamTitlesChanged : 0));
    }
    tresult PLUGIN_API getState(IBStream* state) override {
        if (!state) return kInvalidArgument;
        std::string json = core_.saveState();
        int32 wrote = 0;
        return state->write((void*)json.data(), int32(json.size()), &wrote) == kResultOk && wrote == int32(json.size()) ? kResultOk : kResultFalse;
    }

    IPlugView* PLUGIN_API createView(FIDString name) override {
        if (kViewType && name && std::strcmp(name, ViewType::kEditor) == 0) return new PrecisionView(&core_);
        return nullptr;
    }

private:
    PluginCore core_{"VST3"};
    int32 nch_ = 2;                                         // 1.6: canali del bus
    int chMap_[12] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};  // posizione VIXER -> canale VST3
    IPtr<IReaperHostApplication> reaper_;
    std::shared_ptr<std::atomic<bool>> alive_;
    bool mainReady_ = false;
};

}  // namespace

BEGIN_FACTORY_DEF("FCP Plugins", "", "")
DEF_CLASS2(INLINE_UID_FROM_FUID(kPrecisionUid), PClassInfo::kManyInstances, kVstAudioEffectClass, kEd.name,
           0, kEd.vst3Category, precision::isMother(kEd) ? "1.6.0b1" : "1.6.0", kVstVersionString, PrecisionVst::create)
END_FACTORY
