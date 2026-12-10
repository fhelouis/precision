// FCP PRECISION Suite - edizioni del plugin (docs/beta/SUITE.md).
// Un solo codice (PluginCore, AU, VST3, interfaccia HTML): ogni edizione e' una variante di compilazione dello stesso
// sorgente, scelta con -DPRECISION_EDITION=<chiave> quando si compila Edition.cpp (senza: PRECISION madre).
// La tabella delle identita' (subtype AU, FUID VST3, bundle id) e' fissa: una volta pubblicata non si cambia mai.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace precision {

enum class EditionKind { Mother, Module, Meter, Viewer };

struct EditionInfo {
    const char* key;       // "" = PRECISION madre; altrimenti "saturator", "meter", ...
    const char* name;      // nome mostrato: "PRECISION Saturator" (madre: "FCP PRECISION")
    const char* bundle;    // nome del bundle e dell'eseguibile (niente "/": "PRECISION MS EQ")
    EditionKind kind;
    int module;            // Chain::setEditionModule (Module): ModSat, kEditionInput, kEditionLimiter...
    const char* ui;        // interfaccia: pannello del modulo ("sat", "lim"...) o vista ("spectrum", "meter"...)
    const char* onParam;   // interruttore del modulo nella tabella (satOn, eqOn...): nella Suite diventa il bypass
    const char* params;    // parametri esposti all'host: id, "@prefisso" (id = prefisso + Maiuscola...), "-id" tolto
    char auSubtype[5];     // subtype AU (manufacturer Fcpl, type aufx)
    uint32_t fuid[4];      // FUID VST3
    const char* vst3Category;
    const char* auTag;     // etichetta AU (Effects, Dynamics, EQ, Distortion, Analyzer...)
    const char* description;
};

const EditionInfo* editionTable(size_t& count);   // [0] = madre
const EditionInfo* findEdition(const std::string& key);  // nullptr se non c'e' ("" = madre)
const EditionInfo& currentEdition();                     // quella scelta da -DPRECISION_EDITION
inline bool isMother(const EditionInfo& e) { return e.kind == EditionKind::Mother; }
inline bool isPassThrough(const EditionInfo& e) { return e.kind == EditionKind::Meter || e.kind == EditionKind::Viewer; }
// Indici (nella tabella dei parametri, Params.h) esposti all'host, in ordine; madre: tutti
std::vector<size_t> editionParamIndices(const EditionInfo& e);
int editionOnIndex(const EditionInfo& e);  // indice di onParam, -1 se non c'e'
const char* editionKindKey(EditionKind k);  // "mother" "module" "meter" "viewer"
std::string editionBundleId(const EditionInfo& e, const char* format);  // format "au" / "vst3"
std::string editionVersion(const EditionInfo& e);                       // "1.6.0" (madre: "1.6.0-beta.1")

}  // namespace precision
