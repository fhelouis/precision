// FCP PRECISION - buffer audio stereo e multicanale in memoria e lettura/scrittura WAV.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace precision {

struct AudioBuffer {
    double sampleRate = 48000;
    std::vector<float> l, r;
    size_t frames() const { return l.size(); }
    double seconds() const { return sampleRate > 0 ? double(frames()) / sampleRate : 0; }
};

struct WavInfo {
    int channels = 0, bits = 0;
    bool isFloat = false;
    uint32_t channelMask = 0;  // 1.6: dwChannelMask del WAVE_FORMAT_EXTENSIBLE (0 = assente)
};

// 1.6: formati dei canali, con le chiavi e gli ordini di VIXER (src-spatial.js). Descrizione completa in Multi.h.
enum class ChannelFormat : int { Unknown = 0, Mono, Stereo, Quad, S51, S71, S714, Hexa, Octo, Foa, Fuma, Hoa2, Hoa3 };

// 1.6: buffer multicanale, canali sempre nell'ordine di VIXER del formato (quad FL FR RR RL; 5.1 L R C LFE Ls Rs;
// 7.1 L R C LFE Ls Rs Lrs Rrs; 7.1.4 + Ltf Rtf Ltr Rtr). La lettura e la scrittura WAV riordinano secondo la maschera.
struct MultiBuffer {
    double sampleRate = 48000;
    ChannelFormat format = ChannelFormat::Unknown;
    std::vector<std::vector<float>> ch;
    int channels() const { return int(ch.size()); }
    size_t frames() const { return ch.empty() ? 0 : ch[0].size(); }
    double seconds() const { return sampleRate > 0 ? double(frames()) / sampleRate : 0; }
};

// Legge WAV PCM 16/24/32 bit o float 32/64 (anche WAVE_FORMAT_EXTENSIBLE). Mono diventa stereo.
// 1.6: un file con piu' di 2 canali da' errore (mai canali persi in silenzio): per quelli c'e' readWavMulti.
bool readWav(const std::string& path, AudioBuffer& out, std::string& err, WavInfo* info = nullptr);
// Legge qualsiasi formato: WAV con readWav; su macOS anche AIFF, MP3, AAC/M4A, FLAC, ALAC, CAF (ExtAudioFile);
// su Windows e Linux anche AIFF/AIFC, MP3 e FLAC.
bool readAudio(const std::string& path, AudioBuffer& out, std::string& err, WavInfo* info = nullptr);
// Estensioni lette da readAudio (minuscole, senza punto)
bool isSupportedAudio(const std::string& path);
// Scrive WAV stereo a 16 o 24 bit (con dither TPDF se dither = true) oppure 32 bit float.
// noiseShaping: rumore del dither spostato verso le frequenze dove l'orecchio e' meno sensibile
// (filtro F-weighted a 9 coefficienti a 44,1/48 kHz, primo ordine alle frequenze piu' alte).
bool writeWav(const std::string& path, const AudioBuffer& in, int bits, bool dither, std::string& err, bool noiseShaping = false);

// ---- 1.6 multicanale
// Legge tutti i canali. Formato: da force se dato (deve avere lo stesso numero di canali), altrimenti dalla maschera
// dei canali (WAVE_FORMAT_EXTENSIBLE), altrimenti dal numero di canali (1 mono, 2 stereo, 4 quad, 6 5.1, 8 7.1,
// 12 7.1.4) o dal suffisso dei file di VIXER (_hexa, _octo, _foa, _fuma, _hoa2, _hoa3). Numeri di canali o maschere
// non riconosciuti: errore. I formati riconosciuti ma non masterizzabili (anelli, Ambisonics) si leggono (analisi):
// a rifiutarli e' chi masterizza (vedi formatMasterable in Multi.h).
bool readWavMulti(const std::string& path, MultiBuffer& out, std::string& err, WavInfo* info = nullptr,
                  ChannelFormat force = ChannelFormat::Unknown);
// Come readAudio ma con tutti i canali. Su macOS i formati non WAV multicanale vengono riordinati da ExtAudioFile
// nell'ordine di VIXER (serve che il file dichiari il suo layout). Su Windows/Linux i non WAV restano mono/stereo.
bool readAudioMulti(const std::string& path, MultiBuffer& out, std::string& err, WavInfo* info = nullptr,
                    ChannelFormat force = ChannelFormat::Unknown);
// Scrive tutti i canali: stereo con writeWav (stessi byte della 1.5), mono in PCM a 1 canale, gli altri in
// WAVE_FORMAT_EXTENSIBLE con la maschera standard (quad 0x33, 5.1 0x3F, 7.1 0x63F, 7.1.4 0x2D63F: i canali vengono
// scritti nell'ordine della maschera, cioe' nel quad FL FR BL BR = FL FR RL RR e nel 7.1 BL BR = Lrs Rrs prima di
// SL SR = Ls Rs). readWavMulti rilegge tutto nell'ordine di VIXER.
bool writeWavMulti(const std::string& path, const MultiBuffer& in, int bits, bool dither, std::string& err, bool noiseShaping = false);
// Conversioni: stereo <-> MultiBuffer (mono: l = r). toStereo rifiuta piu' di 2 canali.
MultiBuffer fromStereo(const AudioBuffer& a);
bool toStereo(const MultiBuffer& m, AudioBuffer& out, std::string& err);

}  // namespace precision
