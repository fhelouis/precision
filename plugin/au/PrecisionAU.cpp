// FCP PRECISION - Audio Unit v2 (effetto 'aufx'), scritta direttamente sull'API C di AudioToolbox,
// senza SDK esterni. Float 32 bit non interleaved a qualsiasi frequenza.
// 1.6: canali {1,1} {2,2} {4,4} {6,6} {8,8} {12,12}. Stereo = percorso 1.5 (PluginCore::process). Per gli altri il
// layout dell'host (kAudioUnitProperty_AudioChannelLayout, tag o descrizioni) viene letto etichetta per etichetta e
// riordinato nell'ordine di VIXER (Multi.h) solo spostando i puntatori, senza copie.
#include <AudioToolbox/AudioToolbox.h>
#include <CoreFoundation/CoreFoundation.h>
#include <dispatch/dispatch.h>

#include <algorithm>
#include <atomic>
#include <functional>
#include <cmath>
#include <cstring>
#include <memory>
#include <mutex>
#include <new>
#include <string>
#include <vector>

#include "../core/PluginCore.h"
#include "PrecisionAU.h"

using precision::PluginCore;
using precision::ChannelFormat;

namespace {

struct PropListener {
    AudioUnitPropertyID id;
    AudioUnitPropertyListenerProc proc;
    void* user;
};
struct RenderNotify {
    AURenderCallback proc;
    void* user;
};

AudioStreamBasicDescription makeFormat(double fs, UInt32 nch = 2) {
    AudioStreamBasicDescription f = {};
    f.mSampleRate = fs;
    f.mFormatID = kAudioFormatLinearPCM;
    f.mFormatFlags = kAudioFormatFlagsNativeFloatPacked | kAudioFormatFlagIsNonInterleaved;
    f.mBytesPerPacket = 4;
    f.mFramesPerPacket = 1;
    f.mBytesPerFrame = 4;
    f.mChannelsPerFrame = nch;
    f.mBitsPerChannel = 32;
    return f;
}

// ---------- 1.6: canali
constexpr int kMaxCh = precision::ChannelLayout::kMaxChannels;
const AUChannelInfo kChannelInfos[] = {{1, 1}, {2, 2}, {4, 4}, {6, 6}, {8, 8}, {12, 12}};
// tag pubblicati (ordine dei canali nei commenti di CoreAudioBaseTypes.h)
const AudioChannelLayoutTag kLayoutTags[] = {
    kAudioChannelLayoutTag_Mono, kAudioChannelLayoutTag_Stereo,
    kAudioChannelLayoutTag_Quadraphonic,  // L R Ls Rs -> anello di VIXER FL FR RR RL
    kAudioChannelLayoutTag_MPEG_5_1_A,    // L R C LFE Ls Rs (= ordine di VIXER)
    kAudioChannelLayoutTag_MPEG_7_1_C,    // L R C LFE Ls Rs Rls Rrs (= ordine di VIXER)
    kAudioChannelLayoutTag_Atmos_7_1_4,   // L R C LFE Ls Rs Rls Rrs Vhl Vhr Ltr Rtr (= ordine di VIXER)
};
AudioChannelLayoutTag defaultTag(UInt32 nch) {
    switch (nch) {
        case 1: return kAudioChannelLayoutTag_Mono;
        case 4: return kAudioChannelLayoutTag_Quadraphonic;
        case 6: return kAudioChannelLayoutTag_MPEG_5_1_A;
        case 8: return kAudioChannelLayoutTag_MPEG_7_1_C;
        case 12: return kAudioChannelLayoutTag_Atmos_7_1_4;
        default: return kAudioChannelLayoutTag_Stereo;
    }
}
bool supportedCount(UInt32 n) { return n == 1 || n == 2 || n == 4 || n == 6 || n == 8 || n == 12; }

// etichette Core Audio accettate per ogni ruolo di VIXER (la prima che c'e' vince)
bool labelsFor(precision::ChannelRole r, AudioChannelLabel* out, int& k) {
    using R = precision::ChannelRole;
    k = 0;
    auto add = [&](AudioChannelLabel l) { out[k++] = l; };
    switch (r) {
        case R::L: case R::FL: add(kAudioChannelLabel_Left); break;
        case R::R: case R::FR: add(kAudioChannelLabel_Right); break;
        case R::C: add(kAudioChannelLabel_Center); add(kAudioChannelLabel_Mono); break;
        case R::LFE: add(kAudioChannelLabel_LFEScreen); add(kAudioChannelLabel_LFE2); break;
        // 1.6 render: i laterali di VIXER (Ls/Rs a 90-110°) prendono prima le etichette "side" (LeftSideSurround, e
        // LeftSurroundDirect = "Side Left" del WAV, come nelle bitmap 0x60F/0x63F), poi LeftSurround; i posteriori
        // (Lrs/Rrs a 150°) prendono RearSurround e, se manca, LeftSurround (= "Back Left" del WAV nelle bitmap 0x63F).
        // Nel 5.1 con i surround etichettati Rls/Rrs (WAVE_5_1_B) Ls/Rs prendono quelli.
        case R::Ls: add(kAudioChannelLabel_LeftSideSurround); add(kAudioChannelLabel_LeftSurroundDirect); add(kAudioChannelLabel_LeftSurround); add(kAudioChannelLabel_RearSurroundLeft); break;
        case R::Rs: add(kAudioChannelLabel_RightSideSurround); add(kAudioChannelLabel_RightSurroundDirect); add(kAudioChannelLabel_RightSurround); add(kAudioChannelLabel_RearSurroundRight); break;
        case R::RL: add(kAudioChannelLabel_LeftSurround); add(kAudioChannelLabel_RearSurroundLeft); add(kAudioChannelLabel_LeftSurroundDirect); add(kAudioChannelLabel_LeftSideSurround); break;
        case R::RR: add(kAudioChannelLabel_RightSurround); add(kAudioChannelLabel_RearSurroundRight); add(kAudioChannelLabel_RightSurroundDirect); add(kAudioChannelLabel_RightSideSurround); break;
        case R::Lrs: add(kAudioChannelLabel_RearSurroundLeft); add(kAudioChannelLabel_LeftSurround); break;
        case R::Rrs: add(kAudioChannelLabel_RearSurroundRight); add(kAudioChannelLabel_RightSurround); break;
        case R::Ltf: add(kAudioChannelLabel_VerticalHeightLeft); break;
        case R::Rtf: add(kAudioChannelLabel_VerticalHeightRight); break;
        case R::Ltr: add(kAudioChannelLabel_TopBackLeft); add(kAudioChannelLabel_LeftTopRear); break;
        case R::Rtr: add(kAudioChannelLabel_TopBackRight); add(kAudioChannelLabel_RightTopRear); break;
        default: break;
    }
    return k > 0;
}

// Layout dell'host -> map[posizione VIXER] = canale dell'host. false: layout che non corrisponde a un formato nostro.
bool mapLayout(const AudioChannelLayout* in, UInt32 inSize, UInt32 nch, ChannelFormat& fmt, int* map) {
    fmt = precision::formatForCount(int(nch));
    if (fmt == ChannelFormat::Unknown || !in) return false;
    // descrizioni dei canali: dal tag o dalla bitmap con AudioFormat, oppure gia' presenti
    std::vector<unsigned char> buf;
    const AudioChannelLayout* lay = in;
    if (in->mChannelLayoutTag != kAudioChannelLayoutTag_UseChannelDescriptions) {
        UInt32 sz = 0;
        AudioFormatPropertyID pid = in->mChannelLayoutTag == kAudioChannelLayoutTag_UseChannelBitmap ? kAudioFormatProperty_ChannelLayoutForBitmap
                                                                                                    : kAudioFormatProperty_ChannelLayoutForTag;
        const void* spec = in->mChannelLayoutTag == kAudioChannelLayoutTag_UseChannelBitmap ? (const void*)&in->mChannelBitmap : (const void*)&in->mChannelLayoutTag;
        UInt32 specSize = in->mChannelLayoutTag == kAudioChannelLayoutTag_UseChannelBitmap ? sizeof(in->mChannelBitmap) : sizeof(in->mChannelLayoutTag);
        if (AudioFormatGetPropertyInfo(pid, specSize, spec, &sz) || sz < offsetof(AudioChannelLayout, mChannelDescriptions)) return false;
        buf.resize(sz);
        if (AudioFormatGetProperty(pid, specSize, spec, &sz, buf.data())) return false;
        lay = reinterpret_cast<const AudioChannelLayout*>(buf.data());
    } else if (inSize < offsetof(AudioChannelLayout, mChannelDescriptions) + in->mNumberChannelDescriptions * sizeof(AudioChannelDescription)) {
        return false;
    }
    if (lay->mNumberChannelDescriptions != nch) return false;
    const precision::ChannelLayout& L = precision::channelLayout(fmt);
    bool used[kMaxCh] = {};
    for (int pos = 0; pos < L.n; ++pos) {
        AudioChannelLabel want[8];
        int k = 0;
        if (!labelsFor(L.role[pos], want, k)) return false;
        int found = -1;
        for (int w = 0; w < k && found < 0; ++w)
            for (UInt32 c = 0; c < nch; ++c)
                if (!used[c] && lay->mChannelDescriptions[c].mChannelLabel == want[w]) { found = int(c); break; }
        if (found < 0) return false;
        used[found] = true;
        map[pos] = found;
    }
    return true;
}

struct Instance {
    AudioComponentPlugInInterface iface;  // deve restare il primo campo
    AudioComponentInstance ci = nullptr;
    PluginCore core{"AU"};
    double fs = 44100;
    UInt32 maxFrames = 4096;
    bool initialized = false;
    UInt32 bypass = 0, quality = 127, inPlace = 1;
    AURenderCallbackStruct input = {nullptr, nullptr};
    AudioUnitConnection conn = {nullptr, 0, 0};
    std::vector<PropListener> listeners;
    std::vector<RenderNotify> notifies;
    std::mutex lmx;
    std::vector<float> inL, inR, outL, outR;
    // 1.6: canali del bus (ingresso = uscita) e layout dell'host
    UInt32 nch = 2;
    AudioChannelLayoutTag hostTag = kAudioChannelLayoutTag_Stereo;
    int chMap[kMaxCh] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};  // posizione VIXER -> canale dell'host
    ChannelFormat fmt = ChannelFormat::Stereo;
    std::vector<float> inBuf[kMaxCh], outBuf[kMaxCh];
    OSStatus lastError = noErr;
    AUPreset preset = {-1, nullptr};
    Float64 lastSampleTime = -1;

    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>>(true);

    Instance() {
        preset.presetName = CFSTR("Predefinito");
        // pagine per i controller: valori delle 8 manopole (e, se cambia la pagina, i loro nomi) da rileggere
        core.setRemoteCallback([this, a = alive](bool pageChanged) {
            auto* job = new std::function<void()>([this, a, pageChanged] {
                if (!a->load() || !ci) return;
                for (unsigned t = PluginCore::kRemotePageTag; t < PluginCore::kRemoteSlotTag0 + PluginCore::kRemoteSlots; ++t) {
                    AudioUnitEvent e = {};
                    e.mEventType = kAudioUnitEvent_ParameterValueChange;
                    e.mArgument.mParameter = {ci, t, kAudioUnitScope_Global, 0};
                    AUEventListenerNotify(nullptr, nullptr, &e);
                }
                if (pageChanged) {
                    notify(kAudioUnitProperty_ParameterList, kAudioUnitScope_Global, 0);
                    AudioUnitEvent e = {};
                    e.mEventType = kAudioUnitEvent_PropertyChange;
                    e.mArgument.mProperty = {ci, kAudioUnitProperty_ParameterList, kAudioUnitScope_Global, 0};
                    AUEventListenerNotify(nullptr, nullptr, &e);
                }
            });
            dispatch_async_f(dispatch_get_main_queue(), job, [](void* j) {
                auto* fn = static_cast<std::function<void()>*>(j);
                (*fn)();
                delete fn;
            });
        });
        // 1.6: un'istanza 2 o 3 sovracampionata entrata o uscita dalla catena: la DAW rilegge kAudioUnitProperty_Latency
        core.setLatencyCallback([this, a = alive] {
            auto* job = new std::function<void()>([this, a] {
                if (!a->load() || !ci) return;
                notify(kAudioUnitProperty_Latency, kAudioUnitScope_Global, 0);
            });
            dispatch_async_f(dispatch_get_main_queue(), job, [](void* j) {
                auto* fn = static_cast<std::function<void()>*>(j);
                (*fn)();
                delete fn;
            });
        });
        // Suite: l'interruttore del pannello e' il bypass dell'Audio Unit (proprieta' BypassEffect, come lo vede la DAW)
        core.onBypassFromUi = [this, a = alive](bool on) {
            auto* job = new std::function<void()>([this, a, on] {
                if (!a->load() || !ci) return;
                bypass = on ? 1 : 0;
                notify(kAudioUnitProperty_BypassEffect, kAudioUnitScope_Global, 0);
                AudioUnitEvent e = {};
                e.mEventType = kAudioUnitEvent_PropertyChange;
                e.mArgument.mProperty = {ci, kAudioUnitProperty_BypassEffect, kAudioUnitScope_Global, 0};
                AUEventListenerNotify(nullptr, nullptr, &e);
            });
            dispatch_async_f(dispatch_get_main_queue(), job, [](void* j) {
                auto* fn = static_cast<std::function<void()>*>(j);
                (*fn)();
                delete fn;
            });
        };
        core.onParamFromUi = [this](size_t i, double v) {
            if (!ci) return;
            // selettore e manopole per i controller: con il gesto, cosi' la DAW li "vede toccare" (Configure di Ableton)
            const bool gesture = PluginCore::isRemoteTag(unsigned(i));
            AudioUnitEvent e = {};
            e.mArgument.mParameter.mAudioUnit = ci;
            e.mArgument.mParameter.mParameterID = AudioUnitParameterID(i);
            e.mArgument.mParameter.mScope = kAudioUnitScope_Global;
            e.mArgument.mParameter.mElement = 0;
            if (gesture) { e.mEventType = kAudioUnitEvent_BeginParameterChangeGesture; AUEventListenerNotify(nullptr, nullptr, &e); }
            e.mEventType = kAudioUnitEvent_ParameterValueChange;
            AUEventListenerNotify(nullptr, nullptr, &e);
            if (gesture) { e.mEventType = kAudioUnitEvent_EndParameterChangeGesture; AUEventListenerNotify(nullptr, nullptr, &e); }
        };
        allocate();
    }
    void allocate() {
        inL.assign(maxFrames, 0.0f); inR.assign(maxFrames, 0.0f);
        outL.assign(maxFrames, 0.0f); outR.assign(maxFrames, 0.0f);
        for (int c = 0; c < kMaxCh; ++c) {
            inBuf[c].assign(c < int(nch) && nch != 2 ? maxFrames : 0, 0.0f);
            outBuf[c].assign(c < int(nch) && nch != 2 ? maxFrames : 0, 0.0f);
        }
    }
    // numero di canali con il layout predefinito per quel numero
    void setChannels(UInt32 n) {
        nch = n;
        hostTag = defaultTag(n);
        AudioChannelLayout l = {};
        l.mChannelLayoutTag = hostTag;
        ChannelFormat f;
        int m[kMaxCh];
        if (n != 2 && mapLayout(&l, sizeof l, n, f, m)) std::copy(m, m + kMaxCh, chMap);
        else for (int c = 0; c < kMaxCh; ++c) chMap[c] = c;
        fmt = precision::formatForCount(int(n));
        allocate();
    }
    void notify(AudioUnitPropertyID id, AudioUnitScope scope, AudioUnitElement el) {
        std::vector<PropListener> ls;
        {
            std::lock_guard<std::mutex> g(lmx);
            ls = listeners;
        }
        for (auto& l : ls) if (l.id == id) l.proc(l.user, ci, id, scope, el);
    }
};

Instance* self(void* p) { return static_cast<Instance*>(p); }

// ---------- Suite (docs/beta/SUITE.md): identita' dell'edizione (madre: aufx/Prcs/Fcpl)
const precision::EditionInfo& edition() { return precision::currentEdition(); }
UInt32 auSubtype() {
    const char* t = edition().auSubtype;
    return (UInt32(UInt8(t[0])) << 24) | (UInt32(UInt8(t[1])) << 16) | (UInt32(UInt8(t[2])) << 8) | UInt32(UInt8(t[3]));
}
std::string auViewClass() {
    return precision::isMother(edition()) ? std::string(PRECISION_AU_VIEW_CLASS) : std::string("FCPPrecisionAUViewFactory_") + edition().key;
}
// parametri dell'host: quelli dell'edizione (madre: tutti) piu' le pagine dei controller (solo madre)
UInt32 hostParamCount(const PluginCore& c) {
    return UInt32(c.hostParams().size()) + (c.remotePagesEnabled() ? 1 + UInt32(PluginCore::kRemoteSlots) : 0);
}
bool validParam(const PluginCore& c, UInt32 id) {
    return (id < PluginCore::paramCount() && c.isHostParam(id)) || (c.remotePagesEnabled() && PluginCore::isRemoteTag(id));
}

// ---------- parametri
AudioUnitParameterUnit unitOf(const precision::ParamInfo& p) {
    std::string u = p.unit;
    if (u == "dB" || u == "dBTP") return kAudioUnitParameterUnit_Decibels;
    if (u == "Hz") return kAudioUnitParameterUnit_Hertz;
    if (u == "ms") return kAudioUnitParameterUnit_Milliseconds;
    if (u == ":1") return kAudioUnitParameterUnit_Ratio;
    if (p.min == 0 && p.max == 1 && (p.def == 0 || p.def == 1) && u.empty()) return kAudioUnitParameterUnit_Boolean;
    return kAudioUnitParameterUnit_Generic;
}

// ---------- ClassInfo (stato salvato nel progetto)
CFDictionaryRef copyClassInfo(Instance* s) {
    CFMutableDictionaryRef d = CFDictionaryCreateMutable(nullptr, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    auto putInt = [&](CFStringRef k, SInt32 v) {
        CFNumberRef n = CFNumberCreate(nullptr, kCFNumberSInt32Type, &v);
        CFDictionarySetValue(d, k, n);
        CFRelease(n);
    };
    putInt(CFSTR(kAUPresetVersionKey), 0);
    putInt(CFSTR(kAUPresetTypeKey), SInt32(kPrecisionAUType));
    putInt(CFSTR(kAUPresetSubtypeKey), SInt32(auSubtype()));
    putInt(CFSTR(kAUPresetManufacturerKey), SInt32(kPrecisionAUManufacturer));
    std::string st = s->core.saveState();
    CFDataRef data = CFDataCreate(nullptr, (const UInt8*)st.data(), CFIndex(st.size()));
    CFDictionarySetValue(d, CFSTR(kAUPresetDataKey), data);
    CFRelease(data);
    CFDictionarySetValue(d, CFSTR(kAUPresetNameKey), s->preset.presetName ? s->preset.presetName : CFSTR("Predefinito"));
    return d;
}

OSStatus setClassInfo(Instance* s, CFPropertyListRef pl) {
    if (!pl || CFGetTypeID(pl) != CFDictionaryGetTypeID()) return kAudioUnitErr_InvalidPropertyValue;
    CFDictionaryRef d = (CFDictionaryRef)pl;
    auto getInt = [&](CFStringRef k, SInt32& out) {
        CFNumberRef n = (CFNumberRef)CFDictionaryGetValue(d, k);
        return n && CFGetTypeID(n) == CFNumberGetTypeID() && CFNumberGetValue(n, kCFNumberSInt32Type, &out);
    };
    SInt32 t = 0, st = 0, m = 0;
    if (getInt(CFSTR(kAUPresetTypeKey), t) && getInt(CFSTR(kAUPresetSubtypeKey), st) && getInt(CFSTR(kAUPresetManufacturerKey), m)) {
        if (UInt32(t) != kPrecisionAUType || UInt32(st) != auSubtype() || UInt32(m) != kPrecisionAUManufacturer)
            return kAudioUnitErr_InvalidPropertyValue;
    }
    CFDataRef data = (CFDataRef)CFDictionaryGetValue(d, CFSTR(kAUPresetDataKey));
    if (data && CFGetTypeID(data) == CFDataGetTypeID()) {
        std::string json((const char*)CFDataGetBytePtr(data), size_t(CFDataGetLength(data)));
        if (!s->core.loadState(json)) return kAudioUnitErr_InvalidPropertyValue;
        s->core.setHostBypass(s->bypass != 0);  // in AU il bypass e' una proprieta' dell'host, non dello stato
    }
    CFStringRef name = (CFStringRef)CFDictionaryGetValue(d, CFSTR(kAUPresetNameKey));
    if (name && CFGetTypeID(name) == CFStringGetTypeID()) {
        if (s->preset.presetName) CFRelease(s->preset.presetName);
        s->preset.presetName = (CFStringRef)CFRetain(name);
    }
    // l'host deve rileggere tutti i parametri
    AudioUnitParameter p = {s->ci, kAUParameterListener_AnyParameter, kAudioUnitScope_Global, 0};
    if (s->ci) AUParameterListenerNotify(nullptr, nullptr, &p);
    return noErr;
}

// ---------- proprietà
OSStatus GetPropertyInfo(void* p, AudioUnitPropertyID id, AudioUnitScope scope, AudioUnitElement el, UInt32* outSize, Boolean* outWritable) {
    UInt32 size = 0;
    Boolean w = false;
    const PluginCore& core = self(p)->core;
    switch (id) {
        case kAudioUnitProperty_ClassInfo: size = sizeof(CFPropertyListRef); w = true; break;
        case kAudioUnitProperty_MakeConnection:
            if (scope != kAudioUnitScope_Input) return kAudioUnitErr_InvalidScope;
            size = sizeof(AudioUnitConnection); w = true; break;
        case kAudioUnitProperty_SampleRate:
            if (scope != kAudioUnitScope_Input && scope != kAudioUnitScope_Output) return kAudioUnitErr_InvalidScope;
            size = sizeof(Float64); w = true; break;
        case kAudioUnitProperty_ParameterList:
            if (scope != kAudioUnitScope_Global) { size = 0; break; }
            size = hostParamCount(core) * sizeof(AudioUnitParameterID); break;
        case kAudioUnitProperty_ParameterInfo:
            if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
            if (!validParam(core, el)) return kAudioUnitErr_InvalidElement;
            size = sizeof(AudioUnitParameterInfo); break;
        case kAudioUnitProperty_ParameterValueStrings:
            if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
            if (el != PluginCore::kRemotePageTag || !core.remotePagesEnabled()) return kAudioUnitErr_InvalidProperty;
            size = sizeof(CFArrayRef); break;
        case kAudioUnitProperty_ParameterStringFromValue:
            if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
            size = sizeof(AudioUnitParameterStringFromValue); break;
        case kAudioUnitProperty_StreamFormat:
            if (scope != kAudioUnitScope_Input && scope != kAudioUnitScope_Output) return kAudioUnitErr_InvalidScope;
            if (el != 0) return kAudioUnitErr_InvalidElement;
            size = sizeof(AudioStreamBasicDescription); w = true; break;
        case kAudioUnitProperty_ElementCount: size = sizeof(UInt32); w = false; break;
        case kAudioUnitProperty_Latency:
        case kAudioUnitProperty_TailTime:
            if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
            size = sizeof(Float64); break;
        case kAudioUnitProperty_SupportedNumChannels:
            if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
            size = sizeof(kChannelInfos); break;
        case kAudioUnitProperty_SupportedChannelLayoutTags:
            if (scope != kAudioUnitScope_Input && scope != kAudioUnitScope_Output) return kAudioUnitErr_InvalidScope;
            if (el != 0) return kAudioUnitErr_InvalidElement;
            size = sizeof(kLayoutTags); break;
        case kAudioUnitProperty_AudioChannelLayout:
            if (scope != kAudioUnitScope_Input && scope != kAudioUnitScope_Output) return kAudioUnitErr_InvalidScope;
            if (el != 0) return kAudioUnitErr_InvalidElement;
            size = sizeof(AudioChannelLayout); w = true; break;
        case kAudioUnitProperty_MaximumFramesPerSlice:
            if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
            size = sizeof(UInt32); w = true; break;
        case kAudioUnitProperty_BypassEffect:
            if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
            size = sizeof(UInt32); w = true; break;
        case kAudioUnitProperty_LastRenderError:
            if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
            size = sizeof(OSStatus); break;
        case kAudioUnitProperty_SetRenderCallback:
            if (scope != kAudioUnitScope_Input) return kAudioUnitErr_InvalidScope;
            size = sizeof(AURenderCallbackStruct); w = true; break;
        case kAudioUnitProperty_CocoaUI:
            if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
            size = sizeof(AudioUnitCocoaViewInfo); break;
        case kAudioUnitProperty_PresentPreset:
            if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
            size = sizeof(AUPreset); w = true; break;
        case kAudioUnitProperty_InPlaceProcessing:
        case kAudioUnitProperty_RenderQuality:
            if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
            size = sizeof(UInt32); w = true; break;
        case kAudioUnitProperty_ShouldAllocateBuffer:
            if (scope != kAudioUnitScope_Input && scope != kAudioUnitScope_Output) return kAudioUnitErr_InvalidScope;
            size = sizeof(UInt32); w = true; break;
        case kAudioUnitProperty_HostCallbacks:
            if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
            size = sizeof(HostCallbackInfo); w = true; break;
        case kAudioUnitProperty_ContextName:
            if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
            size = sizeof(CFStringRef); w = true; break;
        case kAudioUnitProperty_CPULoad:
            if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
            size = sizeof(Float64); w = false; break;
        case kPrecisionAUPropertyCore:
            if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
            size = sizeof(void*); break;
        default: return kAudioUnitErr_InvalidProperty;
    }
    if (outSize) *outSize = size;
    if (outWritable) *outWritable = w;
    return noErr;
}

OSStatus GetProperty(void* p, AudioUnitPropertyID id, AudioUnitScope scope, AudioUnitElement el, void* out, UInt32* ioSize) {
    Instance* s = self(p);
    UInt32 size = 0;
    Boolean w = false;
    OSStatus st = GetPropertyInfo(p, id, scope, el, &size, &w);
    if (st) return st;
    if (!ioSize) return kAudio_ParamError;
    if (!out) { *ioSize = size; return noErr; }
    if (*ioSize < size && id != kAudioUnitProperty_ParameterList) return kAudioUnitErr_InvalidPropertyValue;
    switch (id) {
        case kAudioUnitProperty_ClassInfo: *(CFPropertyListRef*)out = copyClassInfo(s); break;
        case kAudioUnitProperty_MakeConnection: *(AudioUnitConnection*)out = s->conn; break;
        case kAudioUnitProperty_SampleRate: *(Float64*)out = s->fs; break;
        case kAudioUnitProperty_ParameterList: {
            UInt32 n = std::min<UInt32>(*ioSize / sizeof(AudioUnitParameterID), size / sizeof(AudioUnitParameterID));
            const auto& ids = s->core.hostParams();
            const UInt32 np = UInt32(ids.size());
            for (UInt32 i = 0; i < n; ++i) ((AudioUnitParameterID*)out)[i] = i < np ? AudioUnitParameterID(ids[i]) : PluginCore::kRemotePageTag + (i - np);
            size = n * sizeof(AudioUnitParameterID);
            break;
        }
        case kAudioUnitProperty_ParameterInfo: {
            if (PluginCore::isRemoteTag(el)) {  // selettore di pagina e manopole per i controller
                AudioUnitParameterInfo* info = (AudioUnitParameterInfo*)out;
                std::memset(info, 0, sizeof *info);
                std::string name;
                if (el == PluginCore::kRemotePageTag) {
                    name = "Controller page";
                    info->unit = kAudioUnitParameterUnit_Indexed;
                    info->maxValue = AudioUnitParameterValue(PluginCore::remotePageCount() - 1);
                } else {
                    size_t k = el - PluginCore::kRemoteSlotTag0;
                    name = s->core.remoteSlotName(k);
                    if (name.empty()) name = "-";
                    info->unit = kAudioUnitParameterUnit_Generic;
                    info->maxValue = 1;
                    info->flags = kAudioUnitParameterFlag_ValuesHaveStrings;
                }
                std::strncpy(info->name, name.c_str(), sizeof(info->name) - 1);
                info->cfNameString = CFStringCreateWithCString(nullptr, name.c_str(), kCFStringEncodingUTF8);
                // meta: la pagina cambia i valori delle manopole, le manopole cambiano i parametri veri
                info->flags |= kAudioUnitParameterFlag_IsReadable | kAudioUnitParameterFlag_IsWritable | kAudioUnitParameterFlag_IsGlobalMeta |
                               kAudioUnitParameterFlag_HasCFNameString | kAudioUnitParameterFlag_CFNameRelease;
                break;
            }
            const precision::ParamInfo& pi = PluginCore::paramInfo(el);
            AudioUnitParameterInfo* info = (AudioUnitParameterInfo*)out;
            std::memset(info, 0, sizeof *info);
            std::strncpy(info->name, pi.labelEn, sizeof(info->name) - 1);
            info->cfNameString = CFStringCreateWithCString(nullptr, pi.labelEn, kCFStringEncodingUTF8);  // software in inglese
            info->unit = unitOf(pi);
            info->minValue = AudioUnitParameterValue(pi.min);
            info->maxValue = AudioUnitParameterValue(pi.max);
            info->defaultValue = AudioUnitParameterValue(pi.def);
            info->flags = kAudioUnitParameterFlag_IsReadable | kAudioUnitParameterFlag_IsWritable |
                          kAudioUnitParameterFlag_HasCFNameString | kAudioUnitParameterFlag_CFNameRelease;
            if (std::string(pi.unit) == "Hz" && pi.min > 0) info->flags |= kAudioUnitParameterFlag_DisplayLogarithmic;
            break;
        }
        case kAudioUnitProperty_ParameterValueStrings: {
            CFMutableArrayRef a = CFArrayCreateMutable(nullptr, 0, &kCFTypeArrayCallBacks);
            for (size_t i = 0; i < PluginCore::remotePageCount(); ++i) {
                CFStringRef n = CFStringCreateWithCString(nullptr, PluginCore::remotePageName(i), kCFStringEncodingUTF8);
                CFArrayAppendValue(a, n);
                CFRelease(n);
            }
            *(CFArrayRef*)out = a;
            break;
        }
        case kAudioUnitProperty_ParameterStringFromValue: {
            auto* sv = (AudioUnitParameterStringFromValue*)out;
            sv->outString = nullptr;
            if (!PluginCore::isRemoteTag(sv->inParamID) || sv->inParamID == PluginCore::kRemotePageTag) return kAudioUnitErr_InvalidParameter;
            size_t k = sv->inParamID - PluginCore::kRemoteSlotTag0;
            double n = sv->inValue ? *sv->inValue : s->core.remoteSlotNorm(k);
            sv->outString = CFStringCreateWithCString(nullptr, s->core.remoteSlotText(k, n).c_str(), kCFStringEncodingUTF8);
            break;
        }
        case kAudioUnitProperty_StreamFormat: *(AudioStreamBasicDescription*)out = makeFormat(s->fs, s->nch); break;
        case kAudioUnitProperty_SupportedChannelLayoutTags: std::memcpy(out, kLayoutTags, sizeof(kLayoutTags)); break;
        case kAudioUnitProperty_AudioChannelLayout: {
            AudioChannelLayout l = {};
            l.mChannelLayoutTag = s->hostTag;
            *(AudioChannelLayout*)out = l;
            break;
        }
        case kAudioUnitProperty_ElementCount: *(UInt32*)out = 1; break;
        case kAudioUnitProperty_Latency: *(Float64*)out = Float64(s->core.latencySamples()) / s->fs; break;
        case kAudioUnitProperty_TailTime: *(Float64*)out = 0.5; break;
        case kAudioUnitProperty_SupportedNumChannels: {
            std::memcpy(out, kChannelInfos, sizeof(kChannelInfos));
            break;
        }
        case kAudioUnitProperty_MaximumFramesPerSlice: *(UInt32*)out = s->maxFrames; break;
        case kAudioUnitProperty_BypassEffect: *(UInt32*)out = s->bypass; break;
        case kAudioUnitProperty_LastRenderError: *(OSStatus*)out = s->lastError; s->lastError = noErr; break;
        case kAudioUnitProperty_SetRenderCallback: *(AURenderCallbackStruct*)out = s->input; break;
        case kAudioUnitProperty_CocoaUI: {
            CFStringRef bid = CFStringCreateWithCString(nullptr, precision::editionBundleId(edition(), "au").c_str(), kCFStringEncodingUTF8);
            CFBundleRef b = CFBundleGetBundleWithIdentifier(bid);
            CFRelease(bid);
            if (!b) return kAudioUnitErr_InvalidProperty;
            AudioUnitCocoaViewInfo* v = (AudioUnitCocoaViewInfo*)out;
            v->mCocoaAUViewBundleLocation = CFBundleCopyBundleURL(b);
            v->mCocoaAUViewClass[0] = CFStringCreateWithCString(nullptr, auViewClass().c_str(), kCFStringEncodingUTF8);
            break;
        }
        case kAudioUnitProperty_PresentPreset: {
            AUPreset* pr = (AUPreset*)out;
            pr->presetNumber = s->preset.presetNumber;
            pr->presetName = s->preset.presetName ? (CFStringRef)CFRetain(s->preset.presetName) : nullptr;
            break;
        }
        case kAudioUnitProperty_InPlaceProcessing: *(UInt32*)out = s->inPlace; break;
        case kAudioUnitProperty_RenderQuality: *(UInt32*)out = s->quality; break;
        case kAudioUnitProperty_ShouldAllocateBuffer: *(UInt32*)out = 1; break;
        case kAudioUnitProperty_CPULoad: *(Float64*)out = 0; break;
        case kPrecisionAUPropertyCore: *(void**)out = &s->core; break;
        default: return kAudioUnitErr_InvalidProperty;
    }
    *ioSize = size;
    return noErr;
}

OSStatus SetProperty(void* p, AudioUnitPropertyID id, AudioUnitScope scope, AudioUnitElement el, const void* in, UInt32 inSize) {
    Instance* s = self(p);
    UInt32 size = 0;
    Boolean w = false;
    OSStatus st = GetPropertyInfo(p, id, scope, el, &size, &w);
    if (st) return st;
    if (!w) return kAudioUnitErr_PropertyNotWritable;
    if (!in) {
        if (id == kAudioUnitProperty_SetRenderCallback) { s->input = {nullptr, nullptr}; return noErr; }
        if (id == kAudioUnitProperty_MakeConnection) { s->conn = {nullptr, 0, 0}; return noErr; }
        return kAudio_ParamError;
    }
    if (id == kAudioUnitProperty_AudioChannelLayout) {
        // 1.6: layout dell'host (tag, bitmap o descrizioni); la dimensione dipende dal numero di descrizioni
        if (inSize < offsetof(AudioChannelLayout, mChannelDescriptions)) return kAudioUnitErr_InvalidPropertyValue;
        const AudioChannelLayout* l = (const AudioChannelLayout*)in;
        UInt32 n = l->mChannelLayoutTag == kAudioChannelLayoutTag_UseChannelDescriptions ? l->mNumberChannelDescriptions
                 : l->mChannelLayoutTag == kAudioChannelLayoutTag_UseChannelBitmap ? UInt32(__builtin_popcount(l->mChannelBitmap))
                 : AudioChannelLayoutTag_GetNumberOfChannels(l->mChannelLayoutTag);
        if (!supportedCount(n)) return kAudioUnitErr_FormatNotSupported;
        if (s->initialized && n != s->nch) return kAudioUnitErr_Initialized;
        ChannelFormat f;
        int m[kMaxCh];
        if (n == 2) {  // stereo: ordine L R di sempre
            if (n != s->nch) s->setChannels(n);
            s->hostTag = kAudioChannelLayoutTag_Stereo;
            return noErr;
        }
        if (!mapLayout(l, inSize, n, f, m)) return kAudioUnitErr_FormatNotSupported;
        if (n != s->nch) s->setChannels(n);
        std::copy(m, m + kMaxCh, s->chMap);
        s->fmt = f;
        s->hostTag = l->mChannelLayoutTag;
        s->notify(kAudioUnitProperty_AudioChannelLayout, scope, 0);
        return noErr;
    }
    if (inSize < size) return kAudioUnitErr_InvalidPropertyValue;
    switch (id) {
        case kAudioUnitProperty_ClassInfo: return setClassInfo(s, *(const CFPropertyListRef*)in);
        case kAudioUnitProperty_MakeConnection: {
            const AudioUnitConnection* c = (const AudioUnitConnection*)in;
            if (c->destInputNumber != 0) return kAudioUnitErr_InvalidElement;
            s->conn = *c;
            if (c->sourceAudioUnit) s->input = {nullptr, nullptr};
            break;
        }
        case kAudioUnitProperty_SampleRate: {
            Float64 fs = *(const Float64*)in;
            if (!(fs > 0)) return kAudioUnitErr_InvalidPropertyValue;
            if (s->initialized && fs != s->fs) return kAudioUnitErr_Initialized;
            if (fs != s->fs) {
                s->fs = fs;
                s->notify(kAudioUnitProperty_SampleRate, kAudioUnitScope_Input, 0);
                s->notify(kAudioUnitProperty_SampleRate, kAudioUnitScope_Output, 0);
                s->notify(kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0);
                s->notify(kAudioUnitProperty_StreamFormat, kAudioUnitScope_Output, 0);
            }
            break;
        }
        case kAudioUnitProperty_StreamFormat: {
            const AudioStreamBasicDescription* f = (const AudioStreamBasicDescription*)in;
            if (f->mFormatID != kAudioFormatLinearPCM || !supportedCount(f->mChannelsPerFrame) || f->mBitsPerChannel != 32 ||
                !(f->mFormatFlags & kAudioFormatFlagIsFloat) || !(f->mFormatFlags & kAudioFormatFlagIsNonInterleaved) || !(f->mSampleRate > 0))
                return kAudioUnitErr_FormatNotSupported;
            if (s->initialized && f->mSampleRate != s->fs) return kAudioUnitErr_Initialized;
            // 1.6: stesso numero di canali in ingresso e in uscita ({N,N}); un numero nuovo prende il layout predefinito
            if (f->mChannelsPerFrame != s->nch) {
                if (s->initialized) return kAudioUnitErr_Initialized;
                s->setChannels(f->mChannelsPerFrame);
                s->notify(kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0);
                s->notify(kAudioUnitProperty_StreamFormat, kAudioUnitScope_Output, 0);
                s->notify(kAudioUnitProperty_AudioChannelLayout, kAudioUnitScope_Input, 0);
                s->notify(kAudioUnitProperty_AudioChannelLayout, kAudioUnitScope_Output, 0);
            }
            if (f->mSampleRate != s->fs) {
                s->fs = f->mSampleRate;
                s->notify(kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0);
                s->notify(kAudioUnitProperty_StreamFormat, kAudioUnitScope_Output, 0);
                s->notify(kAudioUnitProperty_SampleRate, kAudioUnitScope_Input, 0);
                s->notify(kAudioUnitProperty_SampleRate, kAudioUnitScope_Output, 0);
            }
            break;
        }
        case kAudioUnitProperty_MaximumFramesPerSlice: {
            UInt32 m = *(const UInt32*)in;
            if (m == 0) return kAudioUnitErr_InvalidPropertyValue;
            if (s->initialized && m != s->maxFrames) return kAudioUnitErr_Initialized;
            s->maxFrames = m;
            s->allocate();
            s->notify(kAudioUnitProperty_MaximumFramesPerSlice, kAudioUnitScope_Global, 0);
            break;
        }
        case kAudioUnitProperty_BypassEffect: {
            UInt32 b = *(const UInt32*)in ? 1 : 0;
            if (b != s->bypass) {
                s->bypass = b;
                s->core.setHostBypass(b != 0);
                s->notify(kAudioUnitProperty_BypassEffect, kAudioUnitScope_Global, 0);
            }
            break;
        }
        case kAudioUnitProperty_SetRenderCallback:
            s->input = *(const AURenderCallbackStruct*)in;
            if (s->input.inputProc) s->conn = {nullptr, 0, 0};
            break;
        case kAudioUnitProperty_PresentPreset: {
            const AUPreset* pr = (const AUPreset*)in;
            if (s->preset.presetName) CFRelease(s->preset.presetName);
            s->preset.presetNumber = pr->presetNumber;
            s->preset.presetName = pr->presetName ? (CFStringRef)CFRetain(pr->presetName) : CFSTR("Predefinito");
            s->notify(kAudioUnitProperty_PresentPreset, kAudioUnitScope_Global, 0);
            break;
        }
        case kAudioUnitProperty_RenderQuality: s->quality = *(const UInt32*)in; break;
        case kAudioUnitProperty_InPlaceProcessing: s->inPlace = *(const UInt32*)in ? 1 : 0; break;
        case kAudioUnitProperty_ShouldAllocateBuffer:
        case kAudioUnitProperty_HostCallbacks:
        case kAudioUnitProperty_ContextName:
            break;
        default: return kAudioUnitErr_InvalidProperty;
    }
    return noErr;
}

OSStatus AddPropertyListener(void* p, AudioUnitPropertyID id, AudioUnitPropertyListenerProc proc, void* user) {
    Instance* s = self(p);
    std::lock_guard<std::mutex> g(s->lmx);
    s->listeners.push_back({id, proc, user});
    return noErr;
}
OSStatus RemovePropertyListener(void* p, AudioUnitPropertyID id, AudioUnitPropertyListenerProc proc) {
    Instance* s = self(p);
    std::lock_guard<std::mutex> g(s->lmx);
    s->listeners.erase(std::remove_if(s->listeners.begin(), s->listeners.end(),
                                      [&](const PropListener& l) { return l.id == id && l.proc == proc; }), s->listeners.end());
    return noErr;
}
OSStatus RemovePropertyListenerWithUserData(void* p, AudioUnitPropertyID id, AudioUnitPropertyListenerProc proc, void* user) {
    Instance* s = self(p);
    std::lock_guard<std::mutex> g(s->lmx);
    s->listeners.erase(std::remove_if(s->listeners.begin(), s->listeners.end(),
                                      [&](const PropListener& l) { return l.id == id && l.proc == proc && l.user == user; }), s->listeners.end());
    return noErr;
}

OSStatus GetParameter(void* p, AudioUnitParameterID id, AudioUnitScope scope, AudioUnitElement, AudioUnitParameterValue* out) {
    if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
    if (!out) return kAudio_ParamError;
    PluginCore& c = self(p)->core;
    if (!validParam(c, id)) return kAudioUnitErr_InvalidParameter;
    if (id == PluginCore::kRemotePageTag) { *out = AudioUnitParameterValue(c.remotePage()); return noErr; }
    if (PluginCore::isRemoteTag(id)) { *out = AudioUnitParameterValue(c.remoteSlotNorm(id - PluginCore::kRemoteSlotTag0)); return noErr; }
    *out = AudioUnitParameterValue(c.param(id));
    return noErr;
}
OSStatus SetParameter(void* p, AudioUnitParameterID id, AudioUnitScope scope, AudioUnitElement, AudioUnitParameterValue v, UInt32) {
    if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
    PluginCore& c = self(p)->core;
    if (!validParam(c, id)) return kAudioUnitErr_InvalidParameter;
    if (id == PluginCore::kRemotePageTag) { c.setRemotePage(v); return noErr; }
    if (PluginCore::isRemoteTag(id)) { c.setRemoteSlotNorm(id - PluginCore::kRemoteSlotTag0, v); return noErr; }
    c.setParamFromHost(id, v);
    return noErr;
}
OSStatus ScheduleParameters(void* p, const AudioUnitParameterEvent* ev, UInt32 n) {
    for (UInt32 i = 0; i < n; ++i) {
        const AudioUnitParameterEvent& e = ev[i];
        AudioUnitParameterValue v = e.eventType == kParameterEvent_Immediate ? e.eventValues.immediate.value : e.eventValues.ramp.endValue;
        OSStatus st = SetParameter(p, e.parameter, e.scope, e.element, v, 0);
        if (st) return st;
    }
    return noErr;
}

OSStatus Initialize(void* p) {
    Instance* s = self(p);
    if (s->initialized) return noErr;
    s->allocate();
    if (!s->core.setChannelFormat(s->nch == 2 ? ChannelFormat::Stereo : s->fmt)) return kAudioUnitErr_FormatNotSupported;
    s->core.prepare(s->fs, int(s->maxFrames));
    s->initialized = true;
    s->notify(kAudioUnitProperty_Latency, kAudioUnitScope_Global, 0);
    return noErr;
}
OSStatus Uninitialize(void* p) {
    self(p)->initialized = false;
    return noErr;
}
OSStatus Reset(void* p, AudioUnitScope, AudioUnitElement) {
    self(p)->core.reset();
    return noErr;
}

OSStatus AddRenderNotify(void* p, AURenderCallback proc, void* user) {
    Instance* s = self(p);
    std::lock_guard<std::mutex> g(s->lmx);
    s->notifies.push_back({proc, user});
    return noErr;
}
OSStatus RemoveRenderNotify(void* p, AURenderCallback proc, void* user) {
    Instance* s = self(p);
    std::lock_guard<std::mutex> g(s->lmx);
    s->notifies.erase(std::remove_if(s->notifies.begin(), s->notifies.end(),
                                     [&](const RenderNotify& r) { return r.proc == proc && r.user == user; }), s->notifies.end());
    return noErr;
}

// 1.6: mono e multicanale. Stessa sequenza del render stereo, con N buffer; i puntatori vengono riordinati
// dall'ordine dell'host a quello di VIXER (chMap) prima di PluginCore::processMulti.
OSStatus renderMulti(Instance* s, AudioUnitRenderActionFlags* flags, const AudioTimeStamp* ts, UInt32 n, AudioBufferList* io) {
    const UInt32 nch = s->nch;
    AudioUnitRenderActionFlags tmpFlags = 0;
    if (!flags) flags = &tmpFlags;
    const bool notifyOk = s->lmx.try_lock();
    if (notifyOk) {
        for (auto& r : s->notifies) {
            AudioUnitRenderActionFlags f = *flags | kAudioUnitRenderAction_PreRender;
            r.proc(r.user, &f, ts, 0, n, io);
        }
    }
    struct { AudioBufferList l; AudioBuffer extra[kMaxCh - 1]; } in;
    in.l.mNumberBuffers = nch;
    bool useOut = s->inPlace != 0;
    for (UInt32 c = 0; c < nch; ++c) useOut = useOut && io->mBuffers[c].mData;
    for (UInt32 c = 0; c < nch; ++c) in.l.mBuffers[c] = {1, n * 4, useOut ? io->mBuffers[c].mData : s->inBuf[c].data()};
    AudioUnitRenderActionFlags inFlags = 0;
    OSStatus st;
    if (s->conn.sourceAudioUnit) st = AudioUnitRender(s->conn.sourceAudioUnit, &inFlags, ts, s->conn.sourceOutputNumber, n, &in.l);
    else if (s->input.inputProc) st = s->input.inputProc(s->input.inputProcRefCon, &inFlags, ts, 0, n, &in.l);
    else st = kAudioUnitErr_NoConnection;
    if (st) { s->lastError = st; if (notifyOk) s->lmx.unlock(); return st; }
    const float* hin[kMaxCh];
    float* hout[kMaxCh];
    for (UInt32 c = 0; c < nch; ++c) {
        hin[c] = (const float*)in.l.mBuffers[c].mData;
        if (!hin[c]) { if (notifyOk) s->lmx.unlock(); return kAudioUnitErr_NoConnection; }
        hout[c] = (float*)io->mBuffers[c].mData;
        if (!hout[c]) { hout[c] = s->outBuf[c].data(); io->mBuffers[c].mData = hout[c]; }
        io->mBuffers[c].mDataByteSize = n * 4;
        io->mBuffers[c].mNumberChannels = 1;
    }
    const float* vin[kMaxCh];
    float* vout[kMaxCh];
    for (UInt32 k = 0; k < nch; ++k) { vin[k] = hin[s->chMap[k]]; vout[k] = hout[s->chMap[k]]; }
    s->core.processMulti(vin, vout, int(nch), int(n));
    *flags &= ~kAudioUnitRenderAction_OutputIsSilence;
    if (notifyOk) {
        for (auto& r : s->notifies) {
            AudioUnitRenderActionFlags f = *flags | kAudioUnitRenderAction_PostRender;
            r.proc(r.user, &f, ts, 0, n, io);
        }
        s->lmx.unlock();
    }
    return noErr;
}

OSStatus Render(void* p, AudioUnitRenderActionFlags* flags, const AudioTimeStamp* ts, UInt32 bus, UInt32 n, AudioBufferList* io) {
    Instance* s = self(p);
    if (!s->initialized) return kAudioUnitErr_Uninitialized;
    if (bus != 0) return kAudioUnitErr_InvalidElement;
    if (n > s->maxFrames) { s->lastError = kAudioUnitErr_TooManyFramesToProcess; return kAudioUnitErr_TooManyFramesToProcess; }
    if (!io || io->mNumberBuffers != s->nch) return kAudio_ParamError;
    if (s->nch != 2) return renderMulti(s, flags, ts, n, io);

    AudioUnitRenderActionFlags tmpFlags = 0;
    if (!flags) flags = &tmpFlags;
    // notifiche di render: se la lista sta cambiando proprio ora si salta questo blocco (niente attese nel thread audio)
    const bool notifyOk = s->lmx.try_lock();
    if (notifyOk) {
        for (auto& r : s->notifies) {
            AudioUnitRenderActionFlags f = *flags | kAudioUnitRenderAction_PreRender;
            r.proc(r.user, &f, ts, bus, n, io);
        }
    }

    // ingresso: stesso tempo, buffer nostri (chi fornisce l'audio può sostituire i puntatori)
    struct { AudioBufferList l; AudioBuffer extra; } in;
    in.l.mNumberBuffers = 2;
    // sul posto: l'ingresso arriva direttamente nei buffer d'uscita (il nucleo lavora anche con in == out)
    const bool useOut = s->inPlace && io->mBuffers[0].mData && io->mBuffers[1].mData;
    in.l.mBuffers[0] = {1, n * 4, useOut ? io->mBuffers[0].mData : s->inL.data()};
    in.l.mBuffers[1] = {1, n * 4, useOut ? io->mBuffers[1].mData : s->inR.data()};
    AudioUnitRenderActionFlags inFlags = 0;
    OSStatus st;
    if (s->conn.sourceAudioUnit) st = AudioUnitRender(s->conn.sourceAudioUnit, &inFlags, ts, s->conn.sourceOutputNumber, n, &in.l);
    else if (s->input.inputProc) st = s->input.inputProc(s->input.inputProcRefCon, &inFlags, ts, 0, n, &in.l);
    else st = kAudioUnitErr_NoConnection;
    if (st) { s->lastError = st; if (notifyOk) s->lmx.unlock(); return st; }
    const float* inL = (const float*)in.l.mBuffers[0].mData;
    const float* inR = (const float*)in.l.mBuffers[1].mData;
    if (!inL || !inR) { if (notifyOk) s->lmx.unlock(); return kAudioUnitErr_NoConnection; }

    float* outL = (float*)io->mBuffers[0].mData;
    float* outR = (float*)io->mBuffers[1].mData;
    if (!outL) { outL = s->outL.data(); io->mBuffers[0].mData = outL; }
    if (!outR) { outR = s->outR.data(); io->mBuffers[1].mData = outR; }
    io->mBuffers[0].mDataByteSize = io->mBuffers[1].mDataByteSize = n * 4;
    io->mBuffers[0].mNumberChannels = io->mBuffers[1].mNumberChannels = 1;

    s->core.process(inL, inR, outL, outR, int(n));
    *flags &= ~kAudioUnitRenderAction_OutputIsSilence;

    if (notifyOk) {
        for (auto& r : s->notifies) {
            AudioUnitRenderActionFlags f = *flags | kAudioUnitRenderAction_PostRender;
            r.proc(r.user, &f, ts, bus, n, io);
        }
        s->lmx.unlock();
    }
    return noErr;
}

// ---------- tabella dei selettori
OSStatus Open(void* p, AudioComponentInstance ci) {
    self(p)->ci = ci;
    return noErr;
}
OSStatus Close(void* p) {
    Instance* s = self(p);
    s->alive->store(false);  // i lavori gia' in coda sul thread principale non toccano piu' l'istanza
    s->core.setRemoteCallback(nullptr);
    s->core.setLatencyCallback(nullptr);
    if (s->preset.presetName) CFRelease(s->preset.presetName);
    delete s;
    return noErr;
}

AudioComponentMethod Lookup(SInt16 sel) {
    switch (sel) {
        case kAudioUnitInitializeSelect: return (AudioComponentMethod)Initialize;
        case kAudioUnitUninitializeSelect: return (AudioComponentMethod)Uninitialize;
        case kAudioUnitGetPropertyInfoSelect: return (AudioComponentMethod)GetPropertyInfo;
        case kAudioUnitGetPropertySelect: return (AudioComponentMethod)GetProperty;
        case kAudioUnitSetPropertySelect: return (AudioComponentMethod)SetProperty;
        case kAudioUnitAddPropertyListenerSelect: return (AudioComponentMethod)AddPropertyListener;
        case kAudioUnitRemovePropertyListenerSelect: return (AudioComponentMethod)RemovePropertyListener;
        case kAudioUnitRemovePropertyListenerWithUserDataSelect: return (AudioComponentMethod)RemovePropertyListenerWithUserData;
        case kAudioUnitGetParameterSelect: return (AudioComponentMethod)GetParameter;
        case kAudioUnitSetParameterSelect: return (AudioComponentMethod)SetParameter;
        case kAudioUnitScheduleParametersSelect: return (AudioComponentMethod)ScheduleParameters;
        case kAudioUnitRenderSelect: return (AudioComponentMethod)Render;
        case kAudioUnitResetSelect: return (AudioComponentMethod)Reset;
        case kAudioUnitAddRenderNotifySelect: return (AudioComponentMethod)AddRenderNotify;
        case kAudioUnitRemoveRenderNotifySelect: return (AudioComponentMethod)RemoveRenderNotify;
        default: return nullptr;
    }
}

}  // namespace

extern "C" __attribute__((visibility("default"))) void* PrecisionAUFactory(const AudioComponentDescription*) {
    Instance* s = new (std::nothrow) Instance;
    if (!s) return nullptr;
    s->iface.Open = Open;
    s->iface.Close = Close;
    s->iface.Lookup = Lookup;
    s->iface.reserved = nullptr;
    return &s->iface;
}
