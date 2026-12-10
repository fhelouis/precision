// FCP PRECISION - codici dell'Audio Unit (devono coincidere con Info.plist del bundle .component).
#pragma once

// Suite (docs/beta/SUITE.md): il subtype e il bundle id vengono dall'edizione (plugin/core/Edition.cpp); la madre resta
// aufx/Prcs/Fcpl, it.felicianochiriaco.precision.au. La classe della vista ha il suffisso dell'edizione
// (PRECISION_AU_VIEW_SUFFIX, es. _saturator): due edizioni nella stessa DAW non devono avere classi con lo stesso nome.
#define kPrecisionAUType 'aufx'
#define kPrecisionAUSubtype 'Prcs'
#define kPrecisionAUManufacturer 'Fcpl'
#define PRECISION_AU_BUNDLE_ID "it.felicianochiriaco.precision.au"
#ifndef PRECISION_AU_VIEW_SUFFIX
#define PRECISION_AU_VIEW_SUFFIX
#endif
#define PREC_AUV_CAT2(a, b) a##b
#define PREC_AUV_CAT(a, b) PREC_AUV_CAT2(a, b)
#define PREC_AUV_STR2(x) #x
#define PREC_AUV_STR(x) PREC_AUV_STR2(x)
#define PRECISION_AU_VIEW_CLASS_ID PREC_AUV_CAT(FCPPrecisionAUViewFactory, PRECISION_AU_VIEW_SUFFIX)
#define PRECISION_AU_VIEW_CLASS PREC_AUV_STR(PRECISION_AU_VIEW_CLASS_ID)
// Proprietà privata: puntatore al nucleo, per la finestra (stesso processo)
#define kPrecisionAUPropertyCore 64000
