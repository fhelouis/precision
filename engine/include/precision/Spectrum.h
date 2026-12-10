// FCP PRECISION - FFT e analisi spettrale per le visualizzazioni (spettrogramma, spettro dal vivo, loudness nel tempo).
#pragma once
#include <complex>
#include <cstdint>
#include <string>
#include <vector>

#include "precision/Audio.h"

namespace precision {

// FFT complessa radix-2 (n potenza di 2), tabelle precalcolate: nessuna allocazione in transform().
class Fft {
public:
    explicit Fft(int n = 4096);
    int size() const { return n_; }
    void transform(std::complex<double>* data) const;  // sul posto, in avanti

private:
    int n_;
    std::vector<int> rev_;
    std::vector<std::complex<double>> tw_;
};

// Spettro di potenza in bande logaritmiche fra minHz e maxHz. In dB: un seno a fondo scala vale 0 dB.
class LogSpectrum {
public:
    LogSpectrum(int fftSize, int bands, double fs, double minHz = 20, double maxHz = 20000);
    // samples: fftSize valori mono (il più vecchio per primo). out: bands valori in dB (minimo -140).
    void compute(const float* samples, float* outDb);
    int bands() const { return bands_; }
    int fftSize() const { return fft_.size(); }
    double sampleRate() const { return fs_; }

private:
    Fft fft_;
    int bands_;
    double fs_;
    std::vector<double> win_;
    std::vector<std::complex<double>> buf_;
    std::vector<double> pow_;
    std::vector<double> lo_, hi_;  // limiti di ogni banda in bin FFT (frazionari)
    double norm_;
};

struct Spectrogram {
    int cols = 0, bands = 0;
    double minHz = 20, maxHz = 20000, floorDb = -120;
    std::vector<uint8_t> data;  // cols * bands, colonna per colonna, banda 0 = frequenza più bassa; 0..255 = floorDb..0 dB
};
Spectrogram spectrogram(const AudioBuffer& in, int cols = 1200, int bands = 256, int fftSize = 4096);

// Loudness breve (3 s) e momentaneo (400 ms) ogni stepSec secondi, in LUFS (-inf -> -99).
struct LoudnessCurve {
    double step = 0.25;
    std::vector<float> momentary, shortTerm;
};
LoudnessCurve loudnessCurve(const AudioBuffer& in, double stepSec = 0.25);

std::string base64(const uint8_t* data, size_t n);
std::string spectrogramJson(const Spectrogram& s);
std::string loudnessCurveJson(const LoudnessCurve& c);

}  // namespace precision
