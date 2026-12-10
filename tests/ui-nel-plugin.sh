#!/bin/sh
# FCP PRECISION · prova: ogni file che app/ui/index.html richiama (script, fogli di stile, immagini) e' dentro i pacchetti
# AU e VST3 compilati. Nella beta mancavano channels.js e channels.css: nel plugin l'evento "hello" si fermava
# (chOnEvent non definita) e la catena restava vuota, mentre l'app Electron (che usa tutta la cartella) funzionava.
# Uso (dalla cartella PRECISION, dopo make plugins e make suite): sh tests/ui-nel-plugin.sh
cd "$(dirname "$0")/.." || exit 1
fail=0; n=0
files=$(grep -o 'src="[^"]*"\|href="[^"]*"' app/ui/index.html | sed -E 's/^(src|href)="//; s/"$//' | grep -v '^https\?:\|^#\|^data:' | sort -u)
# PRECISION Suite (make suite): anche ogni edizione AU e VST3 in build/plugins/suite; SUITE=0 per saltarla
dirs="build/plugins/FCP PRECISION.component/Contents/Resources/ui
build/plugins/FCP PRECISION.vst3/Contents/Resources/ui"
if [ "${SUITE:-1}" != 0 ] && [ -x build/suite-info ]; then
  for k in $(build/suite-info keys); do
    nm=$(build/suite-info bundle "$k")
    dirs="$dirs
build/plugins/suite/$nm.component/Contents/Resources/ui
build/plugins/suite/$nm.vst3/Contents/Resources/ui"
  done
fi
IFS='
'
for b in $dirs; do
  [ -d "$b" ] || { echo "NO   manca $b (compila prima: make plugins)"; fail=$((fail+1)); continue; }
  for f in $files; do
    n=$((n+1))
    if [ ! -f "$b/$f" ]; then echo "NO   $f assente in $b"; fail=$((fail+1));
    elif ! cmp -s "app/ui/$f" "$b/$f"; then echo "NO   $f in $b diverso da app/ui (pacchetto vecchio?)"; fail=$((fail+1)); fi
  done
done
if [ $fail -eq 0 ]; then echo "PASS: $n prove, 0 fallite"; else echo "FAIL: $n prove, $fail fallite"; exit 1; fi
