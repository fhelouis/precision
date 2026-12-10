// FCP PRECISION - analisi di un brano, rendering offline della catena e mastering automatico.
#pragma once
#include <cmath>
#include <functional>
#include <string>
#include <vector>

#include "precision/Audio.h"
#include "precision/Features.h"
#include "precision/Params.h"

namespace precision {

// 1.6: intervallo in cui il loudness di un riferimento puo' diventare l'obiettivo del master
constexpr double kRefLoudnessMin = -18.0, kRefLoudnessMax = -6.0;

constexpr int kBalanceBands = 5;
// Bande del bilanciamento tonale: 20-120, 120-500, 500-2k, 2k-6k, 6k-16k Hz
extern const double kBalanceEdges[kBalanceBands + 1];
extern const char* const kBalanceNames[kBalanceBands];

struct Analysis {
    double seconds = 0, sampleRate = 0;
    double integrated = -INFINITY;   // LUFS
    double shortTermMax = -INFINITY; // LUFS
    double lra = 0;                  // LU
    double truePeak = -INFINITY;     // dBTP
    double samplePeak = -INFINITY;   // dBFS
    double plr = 0;                  // true peak - integrato (dinamica)
    double correlation = 1;          // -1..1
    double sideToMid = -INFINITY;    // dB
    // Energia per ottava di ogni banda rispetto al rumore rosa, normalizzata a media zero (dB)
    double balance[kBalanceBands] = {0, 0, 0, 0, 0};
};

Analysis analyze(const AudioBuffer& in);
// Passa tutto il brano nella catena compensando la latenza: l'uscita ha la stessa lunghezza dell'ingresso.
AudioBuffer render(const AudioBuffer& in, const Params& p);
// Come render ma con il clipper a 4x: per le misure interne dell'assistente e dell'ottimizzatore
AudioBuffer renderFast(const AudioBuffer& in, Params p);
// Finche' esiste, renderFast in questo thread non si divide in spezzoni paralleli (per chi e' gia' in un pool di thread).
struct RenderSerialScope {
    RenderSerialScope();
    ~RenderSerialScope();
    RenderSerialScope(const RenderSerialScope&) = delete;
    RenderSerialScope& operator=(const RenderSerialScope&) = delete;
private:
    bool prev_;
};

// 1.5: non linearita' di una catena per banda (50-150, 150-500, 500-4000, 4000-12000 Hz): energia dell'uscita non
// spiegata linearmente dal riferimento (coerenza su blocchi di 1 s), dB sotto il segnale. Invariante agli EQ lineari:
// il riferimento puo' essere il mix stesso. Piu' alto = piu' saturo/sporco.
struct Distortion { double v[4] = {-99, -99, -99, -99}; };
Distortion distortion(const AudioBuffer& ref, const AudioBuffer& out);

enum class Mode { Manual, Auto };

// Profili di mastering per genere. Auto = il genere viene stimato dal brano (guessStyle).
enum class Style { Auto, Neutral, Rap, Electronic, Ambient, Classical };

struct StyleProfile {
    Style id;
    const char* key;              // "rap", "electronic", ...
    const char* name;             // nome in inglese (l'interfaccia lo traduce)
    double targetLufs;            // obiettivo proposto
    double balance[kBalanceBands];// bilanciamento tonale desiderato (dB, media zero dopo normalizzazione)
    double eqThreshold, eqMax;    // l'EQ corregge solo scarti oltre eqThreshold, al massimo di eqMax dB
    bool compress;                // compressione multibanda attiva
    double ratioScale;            // moltiplica il rapporto scelto dalla dinamica (PLR)
    double thrPercentile;         // percentile dei picchi da 50 ms per la soglia di ogni banda
    double attack[3], release[3]; // ms, bande bassi / medi / alti
    double maxWidth;              // allargamento massimo dell'immagine stereo
    double bassMono;              // Hz (0 = spento)
    double limiterRelease;        // ms
    double hpf;                   // Hz
};
const StyleProfile& styleProfile(Style s);   // Auto -> Neutral
const char* styleKey(Style s);               // "auto", "rap", ...
Style styleFromKey(const std::string& k);    // chiave sconosciuta -> Auto

class Yamnet;
struct MasterModel;

struct StyleGuess {
    Style style = Style::Neutral;
    double voice = 0;    // 0..1: con il modello, presenza della voce (parlato, canto o rap); senza, modulazione da sillabe
    double subVsMid = 0; // dB: sub-bassi rispetto ai medi nel bilanciamento tonale
    bool model = false;  // true se la stima viene dal modello YAMNet
    bool byModel = false;  // 04/12: true se il genere scelto lo ha deciso il modello (non la stima a regole)
    bool otherGenre = false;  // il modello ha sentito un altro genere (rock, folk, pop...): profilo neutro
    double genre[6] = {0, 0, 0, 0, 0, 0};  // punteggio del modello per genere (indice = Style)
    double speech = 0, singing = 0, rapping = 0;
    double rapShare = 0;  // 1.6 ML: quota delle finestre da 0,96 s rappate in modo netto (Rapping o Hip hop >= 0,1)
    std::vector<std::pair<std::string, double>> top;  // classi piu' presenti (media sulle finestre)
};
// Stima del genere. Con il modello (net caricato): generi e voce riconosciuti da YAMNet; se nessun genere
// e' chiaro si torna alla stima euristica. Senza modello: dinamica (LRA, PLR), bassi e modulazione da voce.
// mlVersion (1.6 ML): 15 = riconoscimento della 1.5, 16 = quello nuovo, 0 = mlVersionDefault().
StyleGuess guessStyle(const AudioBuffer& in, const Analysis& a, const Yamnet* net = nullptr, int mlVersion = 0);

// ---- 1.6 ML (agente 4B): versione degli algoritmi di machine learning, per confrontare vecchio e nuovo.
// 15 = come la 1.5 (riconoscimento, uso del riferimento, modello appreso); 16 = algoritmi 1.6.
// Predefinita: variabile d'ambiente PRECISION_ML_VERSION ("1.5" o "1.6"), altrimenti kMlVersionDefault.
constexpr int kMlVersionDefault = 16;
int mlVersionFromString(const std::string& s);  // "1.5"/"15" -> 15, "1.6"/"16" -> 16, altro -> 0
int mlVersionDefault();

class DemucsVocals;  // Separate.h

// 1.6 ML (agente 4B): descrizione completa di un riferimento, da calcolare una volta quando si carica (circa 1 s
// per 3 minuti): misure dell'apprendimento (spettro, cresta, ampiezza per banda, PLR/PSR) e produzione (banda utile,
// sibilanti, peso dei bassi). Con un riferimento compresso (mp3, video) gli alti non contano.
struct ReferenceProfile {
    Features feat;
    Production prod;
    bool valid = false;
};
ReferenceProfile describeReference(const AudioBuffer& ref);

struct AutoOptions {
    Style style = Style::Neutral;
    double targetLufs = NAN;  // NAN = obiettivo del profilo
    const Yamnet* classifier = nullptr;  // modello per Style::Auto (facoltativo)
    double ceiling = -1;
    const Analysis* reference = nullptr;  // brano di riferimento: bilanciamento, ampiezza e (se useReferenceLoudness) loudness
    bool useReferenceLoudness = false;
    // 1.3 machine learning: modello appreso dai master (Learn.h). Se c'e' e optimize e' vero, dopo l'assistente a stadi
    // l'ottimizzatore CMA-ES (Optimize.h) regola tutti i moduli insieme verso il bersaglio predetto per questo mix.
    const MasterModel* model = nullptr;
    bool optimize = true;
    int optimizeEvals = 256;
    double optimizeExcerptSec = 16;  // secondi di brano ascoltati a ogni prova dell'ottimizzatore
    std::function<void(double)> progress;  // avanzamento complessivo 0..1 (1.6; nella 1.5 solo l'ottimizzatore): 0,25-0,80 machine learning, 0,80-0,93 voce, poi render finale
    // 1.4 separazione della voce (Separate.h, HTDemucs): se c'e', la protezione della voce riconosce le parti a voce sola
    // e quelle con il beat dalla voce isolata e dal resto del mix, non piu' dalle bande di frequenza. Gira in parallelo agli stadi.
    const DemucsVocals* separator = nullptr;
    int separateThreads = 3;  // ogni thread usa circa 300 MB durante la separazione
    int mlVersion = 0;  // 1.6 ML: 15 | 16, 0 = mlVersionDefault()
    // 1.6 ML: descrizione completa del riferimento (facoltativa, insieme a reference). Con mlVersion 16 l'EQ ignora gli
    // alti di un riferimento compresso e l'ottimizzatore cerca anche cresta, ampiezza per banda e dinamica del riferimento.
    const ReferenceProfile* referenceProfile = nullptr;
};

struct AutoResult {
    Params params;
    Analysis before, after;
    AudioBuffer output;
    std::vector<std::string> notes;
    Style style = Style::Neutral;  // profilo usato
    bool styleGuessed = false;     // true se stimato (opt.style == Auto)
    StyleGuess guess;              // dettagli della stima
    double voice = 0;
    double targetLufs = -14;       // obiettivo effettivo
    bool optimized = false;        // true se l'ottimizzatore ha lavorato
    double limiterWork = 0;        // dB medi tolti dal limitatore nelle parti forti
    double lossStart = 0, lossEnd = 0;  // distanza dal bersaglio appreso prima e dopo l'ottimizzazione
    double voiceDucking = 0;       // dB: quanto la voce si abbassa quando entra il beat (dopo la protezione)
    bool voiceSeparated = false;   // true se la protezione della voce ha usato la voce isolata
    double distortionLow = -99;    // 1.5: sporcizia dei bassi (dB, coerenza 50-150 Hz), vedi la guardia della saturazione
};

// Mastering automatico: analizza, propone EQ, compressione, ampiezza stereo e porta il brano al loudness obiettivo.
// I parametri non decisi dall'automatico vengono presi da base.
AutoResult autoMaster(const AudioBuffer& in, const AutoOptions& opt, const Params& base = Params());

std::string analysisToJson(const Analysis& a);

}  // namespace precision
