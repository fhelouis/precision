#!/bin/zsh
# FCP PRECISION - build per Windows e Linux (x86_64) da questo Mac, con Zig (compilatore C/C++ con le librerie di
# sistema di Windows/MinGW e glibc; licenza MIT). Il Mac continua a usare il Makefile.
#
#   ZIG=/percorso/zig tools/cross-build.sh [win|linux|all]      (predefinito: all)
#
# Esce in build/win-x64 e build/linux-x64:
#   precisiond(.exe)   servizio audio dell'app (uscita con miniaudio: WASAPI/DirectSound/MME e ASIO su Windows, PipeWire/PulseAudio/ALSA/JACK su Linux)
#   precision(.exe)    riga di comando
#   engine_test(.exe)  prove del motore (da lanciare sul sistema giusto)
#   FCP PRECISION.vst3 plugin VST3 (Windows con la finestra HTML in WebView2; Linux con i controlli generici della DAW)
#   suite/PRECISION <Nome>.vst3  PRECISION Suite (docs/beta/SUITE.md): un VST3 per modulo, Meter e viste (SUITE=0: no)
# Prodotto fra matrici di Demucs: Eigen (MPL-2.0). Codice per CPU x86-64-v2 (SSE4.2, tutti i PC dal 2009 circa).
set -euo pipefail
setopt NO_BG_NICE
cd "${0:A:h}/.."
ROOT=$PWD
ZIG=${ZIG:-zig}
command -v "$ZIG" >/dev/null || { echo "Zig non trovato: ZIG=/percorso/zig tools/cross-build.sh"; exit 1; }
export ZIG_GLOBAL_CACHE_DIR=${ZIG_GLOBAL_CACHE_DIR:-${TMPDIR:-/tmp}/zig-cache} ZIG_LOCAL_CACHE_DIR=${ZIG_LOCAL_CACHE_DIR:-${TMPDIR:-/tmp}/zig-cache}
JOBS=${JOBS:-$(sysctl -n hw.ncpu 2>/dev/null || echo 4)}
WHAT=${1:-all}
VERSION=$(sed -n 's/.*"version": "\([^"]*\)".*/\1/p' app/package.json | head -1)

VST3SDK=third_party/vst3sdk
SDK_COMMON=(
  base/source/baseiids.cpp base/source/fbuffer.cpp base/source/fdebug.cpp base/source/fobject.cpp
  base/source/fstreamer.cpp base/source/fstring.cpp base/source/timer.cpp base/source/updatehandler.cpp
  base/thread/source/flock.cpp pluginterfaces/base/conststringtable.cpp pluginterfaces/base/coreiids.cpp
  pluginterfaces/base/funknown.cpp pluginterfaces/base/ustring.cpp public.sdk/source/common/commoniids.cpp
  public.sdk/source/common/pluginview.cpp public.sdk/source/common/commonstringconvert.cpp
  public.sdk/source/main/pluginfactory.cpp public.sdk/source/main/moduleinit.cpp
  public.sdk/source/vst/vstsinglecomponenteffect.cpp public.sdk/source/vst/vstcomponentbase.cpp
  public.sdk/source/vst/vstbus.cpp public.sdk/source/vst/vstparameters.cpp public.sdk/source/vst/vstinitiids.cpp
  public.sdk/source/vst/utility/stringconvert.cpp
)
UI_FILES=(app/ui/index.html app/ui/lang.js app/ui/app.js app/ui/extras.js app/ui/email.js app/ui/modules.js
          app/ui/presets.js app/ui/views.js app/ui/widgets.js app/ui/style.css app/ui/logo.svg
          app/ui/hw.css app/ui/input.css app/ui/hw-components.js app/ui/input.js app/ui/instances.js
          app/ui/channels.js app/ui/channels.css app/ui/edition.js app/ui/edition.css)

# compila in parallelo (JOBS alla volta): righe "sorgente<TAB>oggetto<TAB>opzioni"; si ferma al primo errore
compile_one() {
  local src=$1 obj=$2 opts=$3
  mkdir -p "${obj:h}"
  [[ -f $obj && ! $src -nt $obj && -z ${FORCE:-} ]] && return 0
  echo "  cc ${src#$ROOT/}"
  "$ZIG" c++ ${=opts} -c "$src" -o "$obj"
}
compile_all() {
  local list=$1 src obj opts n=0 fail=0 pid
  local -a pids
  while IFS=$'\t' read -r src obj opts; do
    compile_one "$src" "$obj" "$opts" &
    pids+=($!)
    if (( ${#pids} >= JOBS )); then
      wait ${pids[1]} || fail=1
      shift pids
    fi
  done < "$list"
  for pid in $pids; do wait $pid || fail=1; done
  (( fail == 0 )) || { echo "ERRORE di compilazione"; exit 1; }
}

build_one() {
  local plat=$1 target os ext so cxx ldx ldp vstdir sdkmain
  case $plat in
    win)   target=x86_64-windows-gnu;     os=win;   ext=.exe; vstdir=x86_64-win;   sdkmain=public.sdk/source/main/dllmain.cpp ;;
    linux) target=x86_64-linux-gnu.2.28;  os=linux; ext=;     vstdir=x86_64-linux; sdkmain=public.sdk/source/main/linuxmain.cpp ;;
  esac
  local OUT=build/$os-x64 OBJ=build/$os-x64/obj
  mkdir -p "$OBJ"
  echo "== $os-x64 ($target)"
  local base="-target $target -mcpu=x86_64_v2 -std=c++17 -O2 -DPRECISION_EIGEN -DNDEBUG -Iengine/include -Ithird_party/miniaudio -Ithird_party/eigen"
  [[ $os == win ]] && base+=" -D_USE_MATH_DEFINES -D_WIN32_WINNT=0x0A00 -DUNICODE -D_UNICODE" || base+=" -fPIC -pthread"
  local warn="-Wall -Wextra -Wno-unused-parameter -Wno-deprecated-declarations"
  local list=$OBJ/list.txt; : > "$list"
  local f
  for f in engine/src/*.cpp; do printf '%s\t%s\t%s\n' "$ROOT/$f" "$ROOT/$OBJ/engine/${f:t:r}.o" "$base $warn" >> "$list"; done
  # plugin: nucleo, rete, finestra (Windows), VST3 e SDK di Steinberg (licenza MIT)
  local pl="$base -fvisibility=hidden -I$VST3SDK -Ithird_party/webview2/include -DRELEASE=1"
  for f in plugin/core/PluginCore.cpp plugin/core/Account.cpp plugin/core/NetWin.cpp plugin/core/NetCurl.cpp; do
    printf '%s\t%s\t%s\n' "$ROOT/$f" "$ROOT/$OBJ/plugin/${f:t:r}.o" "$pl $warn" >> "$list"; done
  [[ $os == win ]] && printf '%s\t%s\t%s\n' "$ROOT/plugin/ui/WebEditorWin.cpp" "$ROOT/$OBJ/plugin/WebEditorWin.o" "$pl $warn" >> "$list"
  # edizione: la madre senza PRECISION_EDITION; la Suite una variante di Edition.cpp per chiave (stesso codice)
  printf '%s\t%s\t%s\n' "$ROOT/plugin/core/Edition.cpp" "$ROOT/$OBJ/edition/mother/Edition.o" "$pl $warn" >> "$list"
  local k
  for k in ${=SUITE_KEYS}; do
    printf '%s\t%s\t%s\n' "$ROOT/plugin/core/Edition.cpp" "$ROOT/$OBJ/edition/$k/Edition.o" "$pl $warn -DPRECISION_EDITION=$k" >> "$list"; done
  printf '%s\t%s\t%s\n' "$ROOT/plugin/vst3/PrecisionVST3.cpp" "$ROOT/$OBJ/plugin/PrecisionVST3.o" "$pl -w" >> "$list"
  for f in "${SDK_COMMON[@]}" $sdkmain; do
    printf '%s\t%s\t%s\n' "$ROOT/$VST3SDK/$f" "$ROOT/$OBJ/sdk/${f//\//_}.o" "$pl -w" >> "$list"; done
  for f in tools/precision.cpp tests/engine_test.cpp; do
    printf '%s\t%s\t%s\n' "$ROOT/$f" "$ROOT/$OBJ/tools/${f:t:r}.o" "$base $warn" >> "$list"; done
  # precisiond: su Windows anche l'host ASIO (Steinberg ASIO SDK, GPLv3, third_party/asiosdk; asiolist.cpp usa le API ANSI)
  local asio=""
  [[ $os == win ]] && asio="-Ithird_party/asiosdk"
  printf '%s\t%s\t%s\n' "$ROOT/tools/precisiond.cpp" "$ROOT/$OBJ/tools/precisiond.o" "$base $asio $warn" >> "$list"
  [[ $os == win ]] && printf '%s\t%s\t%s\n' "$ROOT/third_party/asiosdk/asiolist.cpp" "$ROOT/$OBJ/asio/asiolist.o" "$base -Ithird_party/asiosdk -UUNICODE -U_UNICODE -w" >> "$list"
  compile_all "$list"

  local eng=($OBJ/engine/*.o)
  local syslibs
  if [[ $os == win ]]; then syslibs=(-lole32 -luuid -lwinmm -lavrt); else syslibs=(-ldl -lpthread -lm); fi
  local ld=(-target $target -O2 -s)
  [[ $os == linux ]] && ld+=(-pthread)
  echo "  ld precisiond$ext precision$ext engine_test$ext"
  local asioobj=()
  [[ $os == win ]] && asioobj=($OBJ/asio/asiolist.o -luser32 -ladvapi32)
  "$ZIG" c++ $ld -o "$OUT/precisiond$ext" $OBJ/tools/precisiond.o $asioobj $eng $syslibs
  "$ZIG" c++ $ld -o "$OUT/precision$ext" $OBJ/tools/precision.o $eng $syslibs
  "$ZIG" c++ $ld -o "$OUT/engine_test$ext" $OBJ/tools/engine_test.o $eng $syslibs

  # bundle VST3: Contents/<architettura>/FCP PRECISION.(vst3|so) e Contents/Resources con interfaccia, modelli e licenze
  local B="$OUT/FCP PRECISION.vst3" bin
  rm -rf "$B"; mkdir -p "$B/Contents/$vstdir" "$B/Contents/Resources/ui"
  local plo=($OBJ/plugin/*.o $OBJ/sdk/*.o)
  local winlibs=(-lole32 -luuid -lwinmm -lavrt -lwinhttp -lshell32 -lcomdlg32 -luser32 -lgdi32 -lversion)
  if [[ $os == win ]]; then
    bin="$B/Contents/$vstdir/FCP PRECISION.vst3"
    "$ZIG" c++ $ld -shared -o "$bin" $plo $OBJ/edition/mother/Edition.o $eng $winlibs
    # librerie di importazione che il linker lascia accanto ai binari: non servono
    rm -f "build/win-x64/FCP PRECISION.vst3/Contents/x86_64-win/"*.lib build/win-x64/*.lib 2>/dev/null || true
    cp third_party/webview2/x64/WebView2Loader.dll "$B/Contents/Resources/"
    cp third_party/webview2/LICENSE.txt "$B/Contents/Resources/LICENSE-WEBVIEW2.txt"
  else
    bin="$B/Contents/$vstdir/FCP PRECISION.so"
    "$ZIG" c++ $ld -shared -o "$bin" $plo $OBJ/edition/mother/Edition.o $eng -ldl -lpthread -lm -Wl,--version-script=plugin/vst3/linux-exports.map
  fi
  cp $UI_FILES "$B/Contents/Resources/ui/"
  cp models/yamnet.fcpm models/yamnet-classes.txt "$B/Contents/Resources/"
  [[ -f models/master-model.json ]] && cp models/master-model.json "$B/Contents/Resources/"
  cp models/LICENSE-MIT-demucs.txt "$B/Contents/Resources/LICENSE-DEMUCS.txt"
  cp models/NOTICE.txt "$B/Contents/Resources/NOTICE-YAMNET.txt"
  cp models/LICENSE-APACHE-2.0.txt "$B/Contents/Resources/LICENSE-YAMNET.txt"
  cp $VST3SDK/LICENSE.txt "$B/Contents/Resources/LICENSE-VST3SDK.txt"
  cp third_party/eigen/COPYING.MPL2 "$B/Contents/Resources/LICENSE-EIGEN-MPL2.txt"
  cp LICENSE.txt "$B/Contents/Resources/LICENSE.txt"

  # PRECISION Suite: stessi oggetti, Edition.cpp dell'edizione; niente modelli (nessun assistente nelle edizioni)
  rm -rf "$OUT/suite"; mkdir -p "$OUT/suite"
  local name SB
  for k in ${=SUITE_KEYS}; do
    name=$("$SUITE_INFO" bundle "$k"); SB="$OUT/suite/$name.vst3"
    mkdir -p "$SB/Contents/$vstdir" "$SB/Contents/Resources/ui"
    if [[ $os == win ]]; then
      "$ZIG" c++ $ld -shared -o "$SB/Contents/$vstdir/$name.vst3" $plo $OBJ/edition/$k/Edition.o $eng $winlibs
      rm -f "$SB/Contents/$vstdir/"*.lib "$OUT/suite/"*.lib 2>/dev/null || true
      cp third_party/webview2/x64/WebView2Loader.dll "$SB/Contents/Resources/"
      cp third_party/webview2/LICENSE.txt "$SB/Contents/Resources/LICENSE-WEBVIEW2.txt"
    else
      "$ZIG" c++ $ld -shared -o "$SB/Contents/$vstdir/$name.so" $plo $OBJ/edition/$k/Edition.o $eng -ldl -lpthread -lm -Wl,--version-script=plugin/vst3/linux-exports.map
    fi
    cp $UI_FILES "$SB/Contents/Resources/ui/"
    cp $VST3SDK/LICENSE.txt "$SB/Contents/Resources/LICENSE-VST3SDK.txt"
    cp third_party/eigen/COPYING.MPL2 "$SB/Contents/Resources/LICENSE-EIGEN-MPL2.txt"
    cp LICENSE.txt "$SB/Contents/Resources/LICENSE.txt"
  done
  [[ -n $SUITE_KEYS ]] && echo "  Suite: $(ls -d $OUT/suite/*.vst3 | wc -l | tr -d ' ') VST3 in $OUT/suite"
  echo "  OK $OUT ($VERSION)"
  ls -la "$OUT" | grep -v obj
}

# PRECISION Suite: chiavi e nomi dei bundle dalla tabella delle edizioni (build/suite-info, compilato qui per il Mac)
SUITE_INFO=$ROOT/build/suite-info
SUITE_KEYS=""
if [[ ${SUITE:-1} != 0 ]]; then
  make -s build/suite-info >/dev/null
  SUITE_KEYS=$("$SUITE_INFO" keys | tr '\n' ' ')
fi

case $WHAT in
  win) build_one win ;;
  linux) build_one linux ;;
  all) build_one win; build_one linux ;;
  *) echo "uso: tools/cross-build.sh [win|linux|all]"; exit 1 ;;
esac
