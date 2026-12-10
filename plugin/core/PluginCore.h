// FCP PRECISION - nucleo del plugin, comune ad AU e VST3.
// Audio: la stessa catena dell'app (Chain), con confronto all'originale e volume pareggiato senza click.
// Assistente: "Ascolta" registra il brano mentre la DAW suona (oppure si apre un file); poi l'analisi,
// il riconoscimento (YAMNet) e il mastering automatico lavorano su quella registrazione, come nell'app.
// Interfaccia: parla lo stesso protocollo JSON del servizio precisiond (comandi in ingresso, eventi in uscita),
// quindi la finestra del plugin e' la stessa interfaccia HTML dell'app.
#pragma once
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "precision/Analysis.h"
#include "precision/Audio.h"
#include "precision/Chain.h"
#include "precision/Json.h"
#include "precision/Loudness.h"
#include "precision/Multi.h"
#include "precision/Params.h"
#include "precision/Report.h"
#include "precision/Spectrum.h"
#include "Edition.h"

namespace precision {

class Yamnet;

class PluginCore {
public:
    static constexpr int kMaxParams = 512;  // 1.5: 174 parametri; 1.6: 232, con le istanze 2 e 3 dei moduli 472
    static constexpr double kMaxLearnSeconds = 120;

    explicit PluginCore(const std::string& format);  // "AU" o "VST3": compare nell'interfaccia
    // Suite (docs/beta/SUITE.md): nucleo di un'edizione (il costruttore sopra usa currentEdition())
    PluginCore(const std::string& format, const EditionInfo& edition);
    ~PluginCore();

    // ---- Suite: edizione, parametri esposti all'host (stessi id della tabella), bypass dall'interfaccia
    const EditionInfo& edition() const { return *ed_; }
    const std::vector<size_t>& hostParams() const { return hostIds_; }   // madre: tutti
    bool isHostParam(size_t i) const { return i < size_t(kMaxParams) && isHost_[i]; }
    bool remotePagesEnabled() const { return isMother(*ed_); }          // pagine dei controller: solo la madre
    // L'interruttore del pannello (satOn...) nella Suite e' il bypass: l'interfaccia lo muove, il formato lo dice alla DAW
    std::function<void(bool on)> onBypassFromUi;

    // ---- lato host (thread audio: prepare/reset non durante process)
    void prepare(double fs, int maxBlock);
    void reset();
    // Stereo, puo' essere sul posto (in == out). Mai allocazioni ne' blocchi.
    void process(const float* inL, const float* inR, float* outL, float* outR, int n);
    // 1.6 multicanale: formato del bus scelto dall'host (AU/VST3), da impostare prima di prepare e mai durante process.
    // Stereo (predefinito): process() della 1.5. Mono e 4/6/8/12 canali: processMulti con MultiChain.
    // Il numero di canali non entra mai nello stato salvato. Se arriva dopo prepare (alcuni host cambiano i bus dopo
    // setupProcessing) il nucleo si prepara di nuovo con la stessa frequenza e lo stesso blocco massimo.
    bool setChannelFormat(ChannelFormat f);  // false: formato non masterizzabile (resta quello di prima)
    ChannelFormat channelFormat() const { return fmt_; }
    int channelCount() const { return channelLayout(fmt_).n; }
    // N canali nell'ordine di VIXER (chi chiama riordina dall'ordine dell'host). nch = 2: chiama process().
    // nch diverso dal formato preparato: copia l'ingresso nell'uscita (mai audio inventato). Mai allocazioni ne' blocchi.
    void processMulti(const float* const* in, float* const* out, int nch, int n);
    int latencySamples() const { return through_ ? 0 : fmt_ == ChannelFormat::Stereo ? chain_.latency() : multi_.latency(); }
    double sampleRate() const { return fs_; }
    void setHostBypass(bool on) {
        if (hostBypass_.exchange(on) != on && onIdx_ >= 0) hostGen_.fetch_add(1, std::memory_order_release);  // Suite: l'interruttore del pannello
    }
    bool hostBypass() const { return hostBypass_.load(); }

    // Parametri in unita' reali (dB, Hz, ...), indice nella tabella di Params.h
    static size_t paramCount();
    static const ParamInfo& paramInfo(size_t i);
    double param(size_t i) const { return vals_[i].load(std::memory_order_relaxed); }
    void setParamFromHost(size_t i, double v);  // sicuro dal thread audio

    // Stato salvato nel progetto della DAW: parametri e impostazioni dell'interfaccia (JSON)
    std::string saveState() const;
    bool loadState(const std::string& json);

    // Il plugin chiede all'host di registrare un cambio fatto dall'interfaccia o dall'assistente.
    // Chiamata dal thread principale (comandi dell'interfaccia) o dal thread di lavoro (assistente).
    std::function<void(size_t index, double value)> onParamFromUi;
    // Il file audio della traccia nella DAW (oggi: REAPER, VST3). Vuoto se l'host non lo sa dire.
    // Chiamata solo dal thread principale.
    std::function<std::string()> hostAudioFile;

    // ---- pagine per i controller (Ableton Push, Logic, ...), 04/12/2026: oltre ai 174 parametri veri il plugin espone
    // un selettore di modulo (kRemotePageTag) e 8 manopole (kRemoteSlotTag0..+7) che seguono il modulo scelto.
    // Le DAW mostrano sui controller al massimo 128 parametri (Ableton: solo quelli configurati): cosi' bastano 9
    // parametri per raggiungere tutti i moduli. Stessi numeri come ParamID (VST3) e AudioUnitParameterID (AU).
    static constexpr size_t kRemoteSlots = 8;
    static constexpr unsigned kRemotePageTag = 2000, kRemoteSlotTag0 = 2001;
    static bool isRemoteTag(unsigned tag) { return tag >= kRemotePageTag && tag < kRemoteSlotTag0 + kRemoteSlots; }
    static size_t remotePageCount();
    static const char* remotePageName(size_t page);
    static int remoteTarget(size_t page, size_t slot);  // indice del parametro vero, -1: manopola vuota
    // valore normalizzato 0..1 di un parametro vero (frequenze su scala logaritmica, come in VST3)
    static double toNorm(size_t i, double v);
    static double fromNorm(size_t i, double n);
    int remotePage() const { return remotePage_.load(std::memory_order_relaxed); }
    int remoteSlotTarget(size_t slot) const { return slot < kRemoteSlots ? remoteTarget(size_t(remotePage()), slot) : -1; }
    void setRemotePage(double v);                        // dal thread audio o principale
    double remoteSlotNorm(size_t slot) const;            // valore attuale (0 se vuota)
    void setRemoteSlotNorm(size_t slot, double n);       // dalla DAW: muove il parametro vero (thread audio ok)
    std::string remoteSlotName(size_t slot) const;       // nome del parametro collegato ("" se vuota)
    std::string remoteSlotText(size_t slot, double n) const;  // valore da mostrare, con unita'
    // Chiamata dal thread dell'orologio quando la pagina o i valori delle manopole sono cambiati da altre parti
    // (interfaccia, assistente, automazione dei parametri veri): il formato aggiorna i valori e i nomi nella DAW.
    // pageChanged: vanno riletti anche i nomi delle 8 manopole.
    // Si imposta con setRemoteCallback (l'orologio gira gia' in un altro thread); nullptr per staccarla.
    void setRemoteCallback(std::function<void(bool pageChanged)> fn) {
        std::lock_guard<std::mutex> g(remoteCbMx_);
        remoteCb_ = std::move(fn);
    }
    // 1.6: chiamata dal thread dell'orologio quando latencySamples() cambia (un'istanza 2 o 3 di clipper, saturazione,
    // transienti o Color entra o esce dalla catena). Il formato avvisa la DAW sul thread principale. nullptr per staccarla.
    void setLatencyCallback(std::function<void()> fn) {
        std::lock_guard<std::mutex> g(remoteCbMx_);
        latencyCb_ = std::move(fn);
    }

    // ---- lato interfaccia
    // emit riceve ogni evento JSON (da qualsiasi thread). attach invia subito "hello".
    void attachUi(std::function<void(const std::string&)> emit);
    void detachUi();
    void handle(const std::string& json);  // un comando JSON dell'interfaccia
    std::string uiSettings() const;
    void setUiSettings(const std::string& json);
    bool modelAvailable() const;
    std::string versionTag() const;  // es. "1.1.0 (AU)": versione inviata con la registrazione dell'email

    // Collegamento per la finestra: resta valido anche se il plugin viene distrutto prima della finestra
    // (core diventa nullptr). Chi lo usa blocca m.
    struct UiLink {
        std::mutex m;
        PluginCore* core = nullptr;
    };
    std::shared_ptr<UiLink> uiLink() const { return link_; }

private:
    void emit(const std::string& json);
    void emitError(const std::string& msg, const std::string& cmd = "");
    void busy(const char* what, bool on);
    void post(std::function<void()> job);
    void workerLoop();
    void timerLoop();
    Params currentParams() const;
    void setAllFromUi(const Params& p);
    void setSource(std::shared_ptr<const AudioBuffer> b, const std::string& name, const WavInfo& info);
    void schedulePreview();
    void emitParams();
    void emitState();
    void emitMeters();
    void startLearn();
    void stopLearn();
    const Yamnet* net();

    // Suite
    const EditionInfo* ed_;
    std::vector<size_t> hostIds_;
    bool isHost_[kMaxParams] = {};
    int onIdx_ = -1;          // interruttore del modulo (-1: nessuno)
    bool through_ = false;    // Meter e visualizzatori: audio passante, latenza 0
    Params uiParams() const;  // parametri per l'interfaccia (Suite: l'interruttore mostra il bypass)
    void processThrough(const float* const* in, float* const* out, int nch, int n);
    LoudnessTap tap_;         // blocchi del misuratore per integrato e LRA (thread dell'orologio)
    LoudnessIntegrator integ_;
    std::atomic<bool> resetInteg_{false};
    std::atomic<double> chTp_[ChannelLayout::kMaxChannels] = {};  // true peak massimo per canale (lineare)
    std::atomic<double> mMax_{-INFINITY}, sMax_{-INFINITY};
    unsigned long long waveW_ = 0;  // Waveform: ultimo campione mandato
    std::string suiteMetersJson();
    std::string waveJson();

    std::string format_;
    double fs_ = 48000;
    int maxBlock_ = 4096;
    bool prepared_ = false;  // 1.6 render: prepare gia' chiamato (un cambio di formato dopo prepara di nuovo)

    // parametri: valori atomici scritti da host/interfaccia, applicati dal thread audio
    std::atomic<double> vals_[kMaxParams];
    std::atomic<unsigned> gen_{1}, hostGen_{0};
    unsigned appliedGen_ = 0;
    Chain chain_;
    // 1.6 multicanale
    ChannelFormat fmt_ = ChannelFormat::Stereo;
    MultiChain multi_;
    std::vector<std::vector<float>> mdry_, mtmp_;  // ritardo dell'originale e buffer di lavoro per canale
    MultiLoudnessMeter mmeter_;                    // BS.1770-4 multicanale dal vivo (senza storia)

    // confronto (A/B dell'interfaccia) e bypass dell'host, entrambi con dissolvenza di 10 ms
    std::atomic<bool> abBypass_{false}, match_{false}, hostBypass_{false};
    std::atomic<double> matchGainDb_{0};
    double mix_ = 1, matchLin_ = 1;
    std::vector<float> dryL_, dryR_;  // ritardo dell'originale pari alla latenza
    size_t dryMask_ = 0, dryW_ = 0;
    std::vector<float> tmpL_, tmpR_;

    // visualizzazioni e misure dal vivo
    static constexpr int kRing = 16384;
    std::vector<float> preL_, preR_, outRL_, outRR_;
    std::atomic<unsigned long long> ringW_{0};
    // 1.6: anelli di ogni canale del bus (prima / dopo) e spettro per canale per sonogramma e analizzatore a corsie
    std::vector<float> chPreRing_, chOutRing_;      // [canale * kRing + i], fino a ChannelLayout::kMaxChannels canali
    std::atomic<int> ringCh_{2};                    // canali negli anelli: 2 = stereo (preL_/preR_), altrimenti chPreRing_
    std::unique_ptr<LogSpectrum> chSpec_;           // solo dal filo dei misuratori (emitMeters)
    std::vector<float> chFrame_, chDb_;
    std::string channelSpectraJson();
    LoudnessMeter meter_;
    std::atomic<double> mM_{-INFINITY}, mS_{-INFINITY}, tpHold_{0}, gr_[3], lim_{0};
    std::atomic<double> dyn_[kDynCount] = {};  // vedi metersToDyn (Chain.h)
    std::atomic<int> abMode_{0};
    std::atomic<bool> resetMeters_{false};
    std::atomic<bool> audioActive_{false};
    ScopeBuilder scope_;

    // ascolto (registrazione per l'assistente): solo blocchi non silenziosi
    std::atomic<bool> learning_{false}, capBusy_{false};
    std::vector<float> capL_, capR_;
    std::atomic<size_t> capPos_{0};
    size_t capLen_ = 0;
    double capFs_ = 48000;

    // sorgente dell'analisi (ascolto o file) e risultati
    mutable std::recursive_mutex mx_;
    std::shared_ptr<const AudioBuffer> source_;
    std::string sourceName_;
    Analysis before_, reference_;
    bool hasBefore_ = false, hasReference_ = false;
    std::string referencePath_, uiSettings_;
    std::string lastLoaded_, lastRecog_, lastNotes_;  // per ridisegnare l'interfaccia quando si riapre
    ChannelFormat srcFormat_ = ChannelFormat::Stereo;  // 1.6: formato della sorgente (file mono/stereo o bus ascoltato)
    std::atomic<unsigned> previewGen_{0};
    unsigned previewParamsGen_ = 0;
    std::chrono::steady_clock::time_point lastParamChange_;

    // interfaccia
    std::mutex emitMx_;
    std::function<void(const std::string&)> emit_;
    std::atomic<bool> uiOpen_{false};
    unsigned hostGenSent_ = 0;

    // thread di lavoro e orologio delle misure
    std::mutex qmx_;
    std::condition_variable qcv_;
    std::deque<std::function<void()>> q_;
    std::atomic<bool> running_{true};
    std::thread worker_, timer_;
    std::shared_ptr<UiLink> link_;

    // pagine per i controller
    std::atomic<int> remotePage_{0};
    std::atomic<bool> remotePageDirty_{false};
    std::atomic<double> remoteHost_[kRemoteSlots];  // ultimo valore noto alla DAW per ogni manopola
    std::mutex remoteCbMx_;
    std::function<void(bool)> remoteCb_;
    std::function<void()> latencyCb_;
    void checkRemote();
};

}  // namespace precision
