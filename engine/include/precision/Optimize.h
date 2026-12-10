// FCP PRECISION - ottimizzazione di tutta la catena con CMA-ES (Covariance Matrix Adaptation, Hansen).
// Parte dalle impostazioni dell'assistente a stadi e cerca, tutti insieme, EQ, M/S, Glue, multibanda, colore, clipper,
// stereo, limitatore e guadagno che portano il master piu' vicino al bersaglio predetto dal modello appreso (Learn.h),
// rispettando loudness obiettivo e tetto true peak. Le prove girano su spezzoni del brano, in parallelo su tutti i core.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "precision/Analysis.h"
#include "precision/Learn.h"

namespace precision {

struct OptimizeOptions {
    const MasterModel* model = nullptr;
    double targetLufs = -14, ceiling = -1;
    int threads = 0;        // 0 = tutti i core
    int maxEvals = 256;     // prove totali (generazioni * popolazione)
    double excerptSec = 16; // durata complessiva degli spezzoni ascoltati dall'ottimizzatore
    double minLra = 0;      // LRA minima del master (LU): sotto, la macrodinamica e' schiacciata
    std::function<void(double)> progress;  // 0..1 (puo' essere chiamata da un altro thread)
    // 1.6 ML: misure di un riferimento (facoltative). Il bersaglio si avvicina al riferimento dove dice qualcosa della
    // produzione (cresta, ampiezza per banda, PLR/PSR, forma dello spettro); con un file compresso gli alti non contano.
    const Features* reference = nullptr;
    bool referenceLossy = false;
};

struct OptimizeResult {
    Params params;
    bool ran = false;
    double lossStart = 0, lossEnd = 0;
    int evals = 0, dims = 0;
    LearnTarget target;
    Features mix, predicted;  // descrittore del mix e del master ottenuto (stima sul brano intero)
    std::vector<std::string> notes;
};

OptimizeResult optimizeMaster(const AudioBuffer& in, const Params& start, Style style, const OptimizeOptions& opt);

}  // namespace precision
