#!/bin/sh
# FCP PRECISION Suite: installa in locale i plugin della Suite (AU e VST3 compilati con "make suite" in
# build/plugins/suite), solo su questo Mac. Non pubblica e non carica niente; la PRECISION madre non viene toccata.
# Un bundle gia' installato con lo stesso nome non si cancella: va in _BACKUP/PRECISION-Suite/rimossi/<nome>-<versione>.
# Uso:  sh tools/installa-suite.sh               installa tutte le edizioni in ~/Library/Audio/Plug-Ins
#       sh tools/installa-suite.sh --sistema     (con sudo) in /Library/Audio/Plug-Ins
#       sh tools/installa-suite.sh --togli       sposta le edizioni installate (~/Library) nell'archivio
set -e
P="$(cd "$(dirname "$0")/.." && pwd)"
root() { case "$1" in */_wt/*) echo "${1%%/_wt/*}" ;; *) (cd "$1/.." && pwd) ;; esac; }
BK="${PRECISION_BACKUP:-$(root "$P")/_BACKUP/PRECISION-Suite}"
S="$P/build/plugins/suite"
INFO="$P/build/suite-info"
[ -x "$INFO" ] || { echo "Manca $INFO: compila prima la Suite (make suite)"; exit 1; }
DEST="$HOME/Library/Audio/Plug-Ins"
[ "$1" = "--sistema" ] && DEST="/Library/Audio/Plug-Ins"
archive() {  # $1 = bundle installato
  v=$(defaults read "$1/Contents/Info" CFBundleShortVersionString 2>/dev/null || echo "?")
  mkdir -p "$BK/rimossi"; n=$(basename "$1"); a="$BK/rimossi/$n-$v"
  [ -e "$a" ] && a="$a-$(date +%Y%m%d-%H%M%S)"  # una copia gia' archiviata resta: la nuova prende data e ora
  mv "$1" "$a"
}
for k in $("$INFO" keys); do
  b=$("$INFO" bundle "$k")
  for x in "component:Components" "vst3:VST3"; do
    ext=${x%%:*}; d="$DEST/${x##*:}"; n="$b.$ext"
    if [ "$1" = "--togli" ]; then
      [ -e "$d/$n" ] && { archive "$d/$n"; echo "tolto (in archivio): $d/$n"; }
      continue
    fi
    [ -d "$S/$n" ] || { echo "Manca $S/$n: compila prima la Suite (make suite)"; exit 1; }
    mkdir -p "$d"; rm -rf "$d/$n.suite-tmp"; cp -R "$S/$n" "$d/$n.suite-tmp"
    [ -e "$d/$n" ] && archive "$d/$n"
    mv "$d/$n.suite-tmp" "$d/$n"; echo "installato: $d/$n"
  done
done
killall -9 AudioComponentRegistrar 2>/dev/null || true
echo "Fatto (PRECISION Suite, solo locale). Archivio delle copie sostituite: $BK/rimossi"
