#!/bin/sh
# FCP PRECISION: installa in locale la beta 1.6 (plugin AU e VST3 compilati in build/), solo su questo Mac.
# Non pubblica e non carica niente. Le versioni 1.5.0 vengono prima salvate in _BACKUP/PRECISION-1.5.0
# (se non ci sono gia') e si rimettono con tools/beta/ripristina-1.5.0.sh.
# Uso:  sh tools/beta/installa-beta.sh  [--sistema]   (--sistema con sudo: solo /Library)
set -e
P="$(cd "$(dirname "$0")/../.." && pwd)"
# cartella principale FCP PLUGINS anche dentro un worktree (_wt/...): la parte prima di /_wt/, altrimenti la cartella sopra PRECISION (senza git: funziona anche con sudo)
root() { case "$1" in */_wt/*) echo "${1%%/_wt/*}" ;; *) (cd "$1/.." && pwd) ;; esac; }
BK="${PRECISION_BACKUP:-$(root "$P")/_BACKUP/PRECISION-1.5.0}"
AU="$P/build/plugins/FCP PRECISION.component"; VST="$P/build/plugins/FCP PRECISION.vst3"
for f in "$AU" "$VST"; do [ -d "$f" ] || { echo "Manca $f: compila prima i plugin (make plugins)"; exit 1; }; done
[ -d "$BK/FCP PRECISION.component" ] || { echo "Backup 1.5.0 assente in $BK: fermo"; exit 1; }
put() {
  for b in "$AU:Components" "$VST:VST3"; do
    s=${b%%:*}; d="$1/${b##*:}"; n=$(basename "$s")
    mkdir -p "$d"; rm -rf "$d/$n.beta-tmp"; cp -R "$s" "$d/$n.beta-tmp"
    if [ -e "$d/$n" ]; then mkdir -p "$BK/rimossi"; v=$(defaults read "$d/$n/Contents/Info" CFBundleShortVersionString 2>/dev/null || echo "?"); rm -rf "$BK/rimossi/$n-$v"; mv "$d/$n" "$BK/rimossi/$n-$v"; fi
    mv "$d/$n.beta-tmp" "$d/$n"; echo "beta installata: $d/$n"
  done
}
# --sistema (con sudo) tocca solo /Library: la cartella dell'utente si fa senza sudo, cosi' non nascono copie di root
if [ "$1" = "--sistema" ]; then put "/Library/Audio/Plug-Ins"; else put "$HOME/Library/Audio/Plug-Ins"; fi
killall -9 AudioComponentRegistrar 2>/dev/null || true
echo "Fatto (beta 1.6, solo locale). Per tornare alla 1.5.0: sh tools/beta/ripristina-1.5.0.sh"
