#!/bin/sh
# Retrocompatibilita' 1.5.0 -> versione attuale (da PRECISION/): sh tests/compat/run.sh
# 1. estrae dal git i sorgenti della 1.5.0 (tag precision-1.5.0) in build/compat/src-1.5.0
# 2. compila tests/compat/stati.cpp con il codice 1.5.0 e genera stati + audio in build/compat/1.5.0
# 3. compila lo stesso test con il codice attuale e verifica: parametri, valori legacy, audio, salva/riapri
set -e
cd "$(dirname "$0")/../.."
B=build/compat
SRC=$B/src-1.5.0
OUT=$B/1.5.0
CXX="${CXX:-c++}"
FLAGS="-O2 -std=c++17 -Wall -Wno-unused-parameter"
FW="-framework AudioToolbox -framework CoreAudio -framework CoreFoundation -framework Accelerate -framework Foundation -lpthread"
mkdir -p "$B" "$OUT"
if [ ! -f "$SRC/PRECISION/engine/src/Chain.cpp" ]; then
  rm -rf "$SRC"; mkdir -p "$SRC"
  git -C .. archive precision-1.5.0 PRECISION/engine PRECISION/plugin/core > "$B/src-1.5.0.tar"
  tar -x -C "$SRC" -f "$B/src-1.5.0.tar"
fi
mkdir -p "$SRC/PRECISION/tests/compat"
cp tests/compat/stati.cpp "$SRC/PRECISION/tests/compat/"
T=$SRC/PRECISION
echo "== compilo il test con il codice 1.5.0"
$CXX $FLAGS -I"$T/engine/include" -o $B/stati-1.5.0 "$T/tests/compat/stati.cpp" "$T/plugin/core/PluginCore.cpp" "$T/plugin/core/Account.cpp" "$T"/engine/src/*.cpp $FW
echo "== genero stati e audio con la 1.5.0"
$B/stati-1.5.0 genera "$OUT"
echo "== compilo il test con il codice attuale"
$CXX $FLAGS -Iengine/include -o $B/stati-attuale tests/compat/stati.cpp plugin/core/PluginCore.cpp plugin/core/Edition.cpp plugin/core/Account.cpp engine/src/*.cpp $FW
echo "== verifico con il codice attuale"
$B/stati-attuale verifica "$OUT"
mkdir -p tests/compat/fixtures-1.5.0
cp "$OUT"/*.state.json tests/compat/fixtures-1.5.0/
