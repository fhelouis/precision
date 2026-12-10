// FCP PRECISION - miniaudio (pubblico dominio / MIT-0, third_party/miniaudio) su Windows e Linux:
// lettura di MP3 e FLAC e uscita audio di precisiond. Sul Mac si usano i servizi del sistema.
#pragma once
#ifndef __APPLE__
#define MA_NO_ENCODING
#define MA_NO_GENERATION
#define MA_NO_ENGINE
#define MA_NO_NODE_GRAPH
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_WAV  // il WAV lo legge readWav
#include "miniaudio.h"
#endif
