// FCP PRECISION - finestra del plugin: la stessa interfaccia HTML dell'app in una WKWebView,
// collegata al nucleo (PluginCore) al posto del servizio precisiond.
#pragma once

namespace precision { class PluginCore; }

// Crea la vista (NSView*, +1: chi la riceve la rilascia con precisionReleaseEditor o CFRelease).
// uiDir: cartella con index.html, app.js, ... (Resources/ui del bundle del plugin).
void* precisionCreateEditor(precision::PluginCore* core, const char* uiDir, double width, double height);
// Stacca la vista dal nucleo, la toglie dal genitore e la rilascia.
void precisionReleaseEditor(void* view);
// Aggiunge la vista dentro parent (NSView*) e la ridimensiona
void precisionAttachEditor(void* view, void* parent);
void precisionResizeEditor(void* view, double width, double height);
// Cartella Resources/ui del bundle che contiene questo codice (vuota se non trovata).
const char* precisionUiDir();

// Dimensioni predefinite della finestra
constexpr double kPrecisionEditorWidth = 1180, kPrecisionEditorHeight = 760;
