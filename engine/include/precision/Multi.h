// FCP PRECISION 1.6 - multicanale: descrizione dei formati, catena multicanale e limiter collegato.
// Formati e ordini dei canali presi da VIXER (FCP-VIXER-app/app/src-spatial.js, tabelle SPF / SPK / SPCH):
//   mono C | stereo L R | quad FL FR RR RL (anello, 1 = davanti a sinistra, senso orario)
//   5.1 L R C LFE Ls Rs | 7.1 L R C LFE Ls Rs Lrs Rrs | 7.1.4 7.1 + Ltf Rtf Ltr Rtr
// Riconosciuti ma non masterizzati: anelli hexa/octo (nessuna specifica per le coppie), Ambisonics FOA/FuMa/HOA
// (una catena di mastering rovinerebbe il B-format). Nessun downmix ne' upmix: non esiste una specifica.
//
// Catena (contratto C3 del piano 1.6):
//   stereo  = Chain della 1.5, identica campione per campione (MultiChain non viene usata: render / PluginCore::process);
//   mono    = una Chain stereo con l = r, uscita l (limiter della Chain: i due canali sono uguali);
//   altri   = una Chain stereo per coppia simmetrica (L/R, Ls/Rs, Lrs/Rrs, Ltf/Rtf, Ltr/Rtr; quad FL/FR e RL/RR),
//             una Chain per C alimentata in mono (l = r = C, si tiene l: i moduli solo stereo lavorano sul Side, che e'
//             zero, quindi sono neutri), LFE solo trim e limiter (mcLfe = 1: anche una Chain mono completa).
//             Le Chain si fermano prima del limiter (Chain::setExternalLimiter) e un solo MultiLimiter true peak
//             applica lo stesso guadagno a tutti i canali: l'immagine spaziale resta ferma. Latenza uguale su ogni canale
//             e uguale a quella stereo (Chain::latency()).
//   mcTrim1..12: livello di ogni canale all'ingresso, nell'ordine del formato (stereo: ignorati, percorso 1.5).
//   1.6: le istanze 2 e 3 dei moduli facoltativi (Params.h) stanno dentro ogni Chain: valgono per ogni coppia, per il
//             centro in mono e per l'LFE con mcLfe = 1, come le istanze 1 (anche il Dual mono del Passive EQ, che e' per
//             coppia L/R). La latenza cresce con le istanze sovracampionate nella catena (Chain::latency), uguale ovunque.
//   mcLink = 1 (dinamiche collegate su tutti i canali): RISERVATO, non ancora implementato (servono i rilevatori
//             condivisi dentro Processors.*). Oggi ogni coppia ha le sue dinamiche; il limiter e' sempre collegato.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "precision/Audio.h"
#include "precision/Chain.h"
#include "precision/Params.h"

namespace precision {

enum class ChannelRole : uint8_t { C, L, R, LFE, Ls, Rs, Lrs, Rrs, Ltf, Rtf, Ltr, Rtr, FL, FR, RR, RL, Other };

struct ChannelLayout {
    static constexpr int kMaxChannels = 12;  // canali masterizzabili al massimo (7.1.4)
    static constexpr int kMaxDescribed = 16; // canali descritti (HOA 3° ordine, solo riconosciuto)
    ChannelFormat format = ChannelFormat::Unknown;
    int n = 0;
    ChannelRole role[kMaxDescribed] = {};
    double weight[kMaxDescribed] = {};  // pesi BS.1770-4 (LFE 0 = escluso)
    int pairs = 0;
    int pairL[6] = {}, pairR[6] = {};   // indici delle coppie simmetriche (nell'ordine del formato)
    int centre = -1, lfe = -1;          // -1: assente
    bool masterable = false;
    const char* key = "";               // chiave di VIXER: "mono", "stereo", "quad", "5.1", "7.1", "7.1.4", ...
    const char* order = "";             // ordine leggibile, es. "L R C LFE Ls Rs"
};

const ChannelLayout& channelLayout(ChannelFormat f);
ChannelFormat formatFromKey(const std::string& key);     // "5.1" -> S51; sconosciuto -> Unknown
ChannelFormat formatForCount(int channels);              // 1 2 4 6 8 12 -> mono stereo quad 5.1 7.1 7.1.4
const char* roleName(ChannelRole r);
inline bool formatMasterable(ChannelFormat f) { return channelLayout(f).masterable; }
// Messaggio per l'utente quando il formato non si puo' masterizzare (vuoto se si puo')
std::string notMasterableReason(ChannelFormat f, int channels);

// Maschere WAV (dwChannelMask) e permutazioni: perm[i] = canale nel file per la posizione i dell'ordine di VIXER.
// false: maschera non riconosciuta per quel numero di canali.
bool formatFromWavMask(int channels, uint32_t mask, ChannelFormat& f, int* perm);
// Maschera standard che writeWavMulti scrive per il formato e ordine dei canali nel file (fileToVixer[k] = posizione
// VIXER del canale k del file). Quad 0x33 (FL FR BL BR), 5.1 0x3F, 7.1 0x63F, 7.1.4 0x2D63F; mono e stereo 0 (non
// extensible); anelli e Ambisonics 0.
uint32_t wavMaskFor(ChannelFormat f, int* fileToVixer);

// Coppia frontale L/R (mono: l = r = C; quad: FL FR) per le misure e per l'assistente. Non e' un downmix: gli altri
// canali non entrano.
AudioBuffer frontPair(const MultiBuffer& m);

// Limiter true peak a N canali: stesso algoritmo di Limiter (Processors.h), con il rilevamento sul massimo di tutti i
// canali e lo stesso guadagno su tutti. Con 2 canali da' esattamente l'uscita di Limiter (provato in multi_test).
class MultiLimiter {
public:
    void prepare(double fs, int channels);
    void update(const Params& p);
    void reset();
    void process(double* x);  // un fotogramma di channels() campioni, sul posto
    int latency() const { return delay_; }
    int channels() const { return nch_; }
    double gainReductionDb() const { return -linToDb(lastGain_); }
    double lastGain() const { return lastGain_; }

private:
    static constexpr int kDet = TruePeakDetector::kDelay;
    static constexpr int kMaxCh = ChannelLayout::kMaxChannels;
    int nch_ = 2;
    double fs_ = 48000;
    int L_ = 1, delay_ = 0, dlSize_ = 1, dlPos_ = 0;
    TruePeakDetector tpd_[kMaxCh];
    double prevDet_[kMaxCh] = {};
    std::vector<double> dl_[kMaxCh];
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
    int Lmax_ = 1, D_ = 0, pkPos_ = 0, tpMode_ = 1, type_ = 0;
    std::vector<double> pkDl_;
    void setWindow(int L);
};

// Catena multicanale (mono e da 4 a 12 canali; lo stereo usa Chain direttamente). Canali nell'ordine di VIXER.
// prepare alloca; setParams/process non allocano (thread audio).
class MultiChain {
public:
    MultiChain();
    ~MultiChain();
    // false (con err) se il formato non e' masterizzabile o e' stereo
    bool prepare(double fs, ChannelFormat f, int maxBlock, std::string* err = nullptr);
    // PRECISION Suite: solo un modulo in ogni Chain (Chain::setEditionModule); il limiter collegato lavora solo
    // nell'edizione Limiter (e nella catena completa). Da chiamare prima di prepare.
    void setEditionModule(int m) { edMod_ = m; }
    void setParams(const Params& p);  // fuori dal ciclo campione per campione
    void setMonitorSolo(bool on);
    void reset();
    void process(float* const* ch, int n);  // sul posto, ch[0..channels()-1], qualsiasi n
    int latency() const;                    // uguale su tutti i canali e uguale a Chain::latency()
    int maxLatency() const;                 // 1.6: con tutte le istanze 2 e 3 nella catena (misura dei buffer)
    int channels() const { return lay_.n; }
    const ChannelLayout& layout() const { return lay_; }
    const Params& params() const { return p_; }
    Meters meters() const;                  // coppia frontale (o mono) + riduzione del limiter collegato
    double limiterGainDb() const;           // riduzione attuale del limiter collegato (dB >= 0)
    bool prepared() const { return ready_; }

private:
    void processBlock(float* const* ch, int n);
    ChannelLayout lay_;
    Params p_;
    double fs_ = 48000;
    int maxBlock_ = 4096;
    bool ready_ = false, mono_ = false, lfeFull_ = false, monitor_ = true;
    int solo_ = 0;
    bool soloLr_ = false;
    double trim_[ChannelLayout::kMaxChannels] = {};
    std::vector<std::unique_ptr<Chain>> pairs_;
    std::unique_ptr<Chain> centre_, lfe_;
    MultiLimiter lim_;
    std::vector<float> scratch_;       // canale destro finto per C e LFE
    std::vector<float> lfeDl_;         // ritardo dell'LFE senza catena (= latenza prima del limiter)
    int lfeDlPos_ = 0, preLat_ = 0, preLatMax_ = 0;
    int edMod_ = kEditionNone;
    bool linkedLimiter() const { return edMod_ == kEditionNone || edMod_ == kEditionLimiter; }
};

// Rendering offline: stereo con render() (percorso 1.5), gli altri con MultiChain (allineato alla latenza).
// false (con err) se il formato non si puo' masterizzare.
bool renderMulti(const MultiBuffer& in, const Params& p, MultiBuffer& out, std::string& err);

// ---- 1.6 render su file: un solo percorso per la riga di comando (precision master) e per l'export dell'app
// (precisiond). Il plugin non scrive file: il render lo fa la DAW con i canali che il plugin le restituisce.
struct MasterFileOptions {
    int bits = 24;              // 16 o 24 (dither TPDF indipendente per canale se dither) oppure 32 float
    bool dither = true;
    bool noiseShaping = false;  // solo con dither a 16/24 bit
    double sampleRate = 0;      // 0 = frequenza del render; altrimenti conversione sinc di tutti i canali
};
// Conversione di frequenza di tutti i canali, ognuno per conto suo, con lo stesso convertitore dello stereo
// (resample, Resample.h: lineare e senza ritardo, quindi i canali restano allineati al campione).
bool resampleMulti(const MultiBuffer& in, double outRate, MultiBuffer& out, std::string& err);
// PRECISION scrive solo WAV: true se il nome finisce in .wav o .wave (maiuscole comprese)
bool isWavOutputPath(const std::string& path);
// Scrive un master gia' reso: controlla il nome (.wav), il formato (masterizzabile, canali = layout), la profondita',
// converte la frequenza se chiesto e scrive con writeWavMulti (stereo: gli stessi byte di writeWav, mono: 1 canale,
// multicanale: WAVE_FORMAT_EXTENSIBLE con la maschera del formato). written (facoltativo): il buffer scritto, prima
// della quantizzazione, per le misure finali.
bool writeMasterFile(const std::string& path, const MultiBuffer& rendered, const MasterFileOptions& o, std::string& err,
                     MultiBuffer* written = nullptr);

// Misure multicanale (BS.1770-4 con i pesi del formato, LFE escluso) e per canale.
struct ChannelStats {
    double samplePeakDb = -INFINITY, truePeakDb = -INFINITY, integrated = -INFINITY;
};
struct MultiMeasure {
    ChannelFormat format = ChannelFormat::Unknown;
    int channels = 0;
    double integrated = -INFINITY, shortTermMax = -INFINITY, lra = 0;
    double truePeakDb = -INFINITY, samplePeakDb = -INFINITY;
    std::vector<ChannelStats> perChannel;
};
MultiMeasure measureMulti(const MultiBuffer& m);
std::string multiMeasureToJson(const MultiMeasure& m);

}  // namespace precision
