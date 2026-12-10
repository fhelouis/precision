// FCP PRECISION - eventi JSON comuni al servizio dell'app e al plugin (forma d'onda, riconoscimento, visualizzazioni dal vivo).
#pragma once
#include <memory>
#include <string>

#include "precision/Analysis.h"
#include "precision/Audio.h"

namespace precision {

// Picchi per la forma d'onda: n valori 0..1
std::string peaksJson(const AudioBuffer& b, int n = 1200);
// 1.6: forma d'onda per canale (campo "peaksCh", accanto a "peaks"): un array per canale, nell'ordine di VIXER,
// di n coppie [min, max] (-1..1)
std::string peaksChJson(const MultiBuffer& b, int n = 1200);
// Riconoscimento (genere, voce, classi principali)
std::string recognitionJson(const StyleGuess& g);

// 1.6: livelli dal vivo di ogni canale per i misuratori LEVELS in multicanale: ",\"chPeak\":[...],\"chRms\":[...]"
// (dBFS, ultimi 50 ms come "peak"/"rms" dell'evento scope). rings = n anelli consecutivi di lunghezza ring,
// w = campioni totali scritti.
std::string channelLevelsJson(const float* rings, int n, int ring, unsigned long long w, double fs);

// Visualizzazioni dal vivo a partire da due anelli stereo (prima / dopo la catena) di lunghezza ring,
// con w = posizione di scrittura (campioni totali scritti). Evento "scope" dell'interfaccia.
class ScopeBuilder {
public:
    static constexpr int kFft = 4096, kBands = 240;
    // abMode: spettri dei canali A/B dell'ingresso per l'RTA dell'EQ stereo (0 = Mid/Side, 1 = L/R)
    std::string build(const float* preL, const float* preR, const float* outL, const float* outR, int ring,
                      unsigned long long w, double fs, int abMode = 0);

private:
    struct Impl;
    std::shared_ptr<Impl> impl_;
};

}  // namespace precision
