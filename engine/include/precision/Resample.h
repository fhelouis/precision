// FCP PRECISION - conversione di frequenza di campionamento per l'esportazione.
// Polifase razionale L/M con sinc a finestra di Kaiser in doppia precisione: banda passante piatta fino a
// 0,4535 x la frequenza minore (20 kHz a 44,1 kHz), attenuazione oltre la Nyquist ~150 dB, fase lineare,
// nessun ritardo (il filtro e' centrato). Stessa famiglia di algoritmi dei migliori ricampionatori offline.
#pragma once
#include <string>

#include "precision/Audio.h"

namespace precision {

// outRate uguale all'ingresso: copia. Rapporti non razionali semplici (L > 2000): errore.
bool resample(const AudioBuffer& in, double outRate, AudioBuffer& out, std::string& err);

}  // namespace precision
