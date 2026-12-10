// FCP PRECISION - descrittore di un brano per l'apprendimento: un vettore di misure che riassume come "suona" un master.
// Lo stesso descrittore serve per imparare dai master (riferimenti e coppie mix -> master) e per guidare l'ottimizzatore.
#pragma once
#include <cmath>
#include <string>
#include <vector>

#include "precision/Audio.h"

namespace precision {

constexpr int kFeatSpec = 19;   // spettro medio a mezze ottave da 31,5 Hz a 16 kHz (dB rispetto al loudness integrato)
constexpr int kFeatBands = 4;   // bande per dinamica e stereo: < 120, 120-1k, 1k-6k, > 6k Hz
// Ordine del vettore: spettro[19], cresta[4], macrodinamica[4], ampiezza stereo[4], integrato, LRA, PLR, PSR, correlazione
constexpr int kFeatCount = kFeatSpec + 3 * kFeatBands + 5;
enum FeatIndex {
    kFiSpec = 0,
    kFiCrest = kFeatSpec,                 // picco (10 ms) meno RMS (400 ms) nelle parti forti, per banda
    kFiMacro = kFiCrest + kFeatBands,     // escursione 10-90 % dei livelli da 400 ms, per banda
    kFiWidth = kFiMacro + kFeatBands,     // laterale rispetto al centrale (dB), per banda
    kFiIntegrated = kFiWidth + kFeatBands,
    kFiLra, kFiPlr, kFiPsr, kFiCorrelation
};
// Gruppi del vettore: pesi e incertezze minime dell'ottimizzatore
enum FeatGroup { kFgSpec, kFgCrest, kFgMacro, kFgWidth, kFgGlobal };
FeatGroup featGroup(int i);
const char* featName(int i);  // nome breve in inglese ("spec 1k", "crest low", ...)

struct Features {
    double v[kFeatCount] = {};
    bool valid = false;  // false: brano muto o troppo corto
};

// ======== 1.6 ML (agente 4B): descrittore della produzione ========
// Misure che spiegano "come e' fatto" un master, non solo il suo spettro: servono a leggere un riferimento
// (voce rispetto al beat, peso dei bassi, brillantezza, sibilanti, banda utile dei file compressi).
// Cresta e ampiezza per banda, PLR, PSR e LRA restano in Features.
struct Production {
    double vocalToBeat = NAN;  // dB: voce isolata rispetto al resto del mix (mediana delle finestre da 1 s con la voce); serve la separazione
    double sibilance = NAN;    // dB: 95° percentile meno mediana del rapporto 5-11 kHz / 1-4 kHz sul Mid (finestre da 20 ms)
    double lowEnd = NAN;       // dB: energia 20-120 Hz rispetto a tutta la banda (peso dei bassi)
    double brightness = NAN;   // dB per ottava: 2-8 kHz rispetto a 125-500 Hz
    double bandwidth = NAN;    // Hz: oltre questa frequenza lo spettro crolla (mp3/AAC: 15-17 kHz)
    bool lossy = false;        // banda tagliata sotto 17 kHz: gli alti del file non sono affidabili
};
// vocals: voce isolata (Separate.h) dello stesso brano, facoltativa (senza: vocalToBeat resta NAN)
Production describeProduction(const AudioBuffer& in, const AudioBuffer* vocals = nullptr);
std::string productionToJson(const Production& p);
// ======== fine 1.6 ML ========

// Calcola il descrittore. skipSec: secondi iniziali da ignorare (assestamento della catena negli spezzoni).
Features extractFeatures(const AudioBuffer& in, double skipSec = 0);
std::string featuresToJson(const Features& f);

}  // namespace precision
