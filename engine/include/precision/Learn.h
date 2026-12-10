// FCP PRECISION - modello appreso dai master: cosa ci si aspetta da un master di quel genere e, per un mix dato,
// quanto il mastering ne conserva il carattere. Si addestra in locale con `precision learn` (riferimenti e coppie mix -> master).
//
// Per ogni misura j del descrittore:
//   bersaglio_j = a_j * mix_j + (1 - a_j) * media_j(genere)
// a_j = quanto il master conserva del mix (0 = sempre la "forma" del genere, 1 = il mix resta com'e'),
// stimato dalle coppie mix -> master; media e dispersione per genere dai master (riferimenti e master delle coppie).
// Con pochi esempi le stime si avvicinano a valori prudenti (a = 0,5; genere -> media di tutti i master).
#pragma once
#include <cmath>
#include <string>
#include <vector>

#include "precision/Analysis.h"
#include "precision/Features.h"

namespace precision {

constexpr int kModelStyles = 6;  // indice = Style (0 = tutti i generi insieme)

struct LearnTarget {
    double mu[kFeatCount] = {}, sigma[kFeatCount] = {};
    bool valid = false;
};

struct TrainingItem {
    std::string name;
    Style style = Style::Neutral;
    Features master;
    bool hasMix = false;
    Features mix;
};

struct MasterModel {
    int masters[kModelStyles] = {};
    int pairs = 0;
    double mean[kModelStyles][kFeatCount] = {}, sd[kModelStyles][kFeatCount] = {};
    double a[kFeatCount] = {}, resid[kFeatCount] = {};
    // dipendenza dal loudness (dB per LU) di ogni misura nei master: a un obiettivo diverso cambiano PLR, cresta, ...
    double slope[kFeatCount] = {};
    bool loaded = false;

    // targetLufs: loudness del master che si vuole ottenere (NAN = quello medio dei master del genere)
    LearnTarget predict(const Features& mix, Style s, double targetLufs = NAN) const;
    std::string toJson() const;
    bool fromJson(const std::string& text, std::string& err);
    bool load(const std::string& path, std::string& err);
};

// Addestramento; report: righe leggibili su cosa e' stato imparato (in inglese)
MasterModel trainModel(const std::vector<TrainingItem>& items, std::vector<std::string>* report = nullptr);
// Incertezza minima di ogni misura (dB, LU o correlazione): sotto non ha senso inseguire il bersaglio
double featFloor(int i);
// Cerca master-model.json: variabile PRECISION_MASTER_MODEL, accanto al programma, in ../models o ../Resources.
// 1.6 ML: con mlVersion 16 (0 = mlVersionDefault()) si preferisce master-model-1.6.json nella stessa cartella.
std::string findMasterModel(const char* argv0, int mlVersion = 0);

}  // namespace precision
