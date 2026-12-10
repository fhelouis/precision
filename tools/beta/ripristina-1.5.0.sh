#!/bin/sh
# FCP PRECISION: torna alla versione pubblica 1.5.0 dopo aver provato la beta 1.6 (solo in locale).
# Toglie i plugin beta dalle cartelle dei plugin e rimette le copie 1.5.0 salvate in _BACKUP/PRECISION-1.5.0.
# L'app "FCP PRECISION Beta" ha nome e cartella dati propri: l'app 1.5.0 e le sue impostazioni non vengono toccate.
# Le sessioni salvate con la beta restano apribili dalla 1.5.0 (i parametri nuovi vengono ignorati).
# Uso:  sh tools/beta/ripristina-1.5.0.sh           (plugin dell'utente, ~/Library)
#       sudo sh tools/beta/ripristina-1.5.0.sh --sistema   (solo /Library, chiede la password)
set -e
# cartella principale FCP PLUGINS anche dentro un worktree (_wt/...): la parte prima di /_wt/, altrimenti la cartella sopra PRECISION (senza git: funziona anche con sudo)
root() { case "$1" in */_wt/*) echo "${1%%/_wt/*}" ;; *) (cd "$1/.." && pwd) ;; esac; }
BK="${PRECISION_BACKUP:-$(root "$(cd "$(dirname "$0")/../.." && pwd)")/_BACKUP/PRECISION-1.5.0}"
[ -d "$BK/FCP PRECISION.component" ] || { echo "Copie 1.5.0 non trovate in $BK"; exit 1; }
put() {  # $1 = cartella dei plugin
  for b in "FCP PRECISION.component:Components" "FCP PRECISION.vst3:VST3"; do
    n=${b%%:*}; d="$1/${b##*:}"
    mkdir -p "$d"
    if [ -e "$d/$n" ]; then
      v=$(defaults read "$d/$n/Contents/Info" CFBundleShortVersionString 2>/dev/null || echo "?")
      mkdir -p "$BK/rimossi"
      rm -rf "$BK/rimossi/$n-$v"; mv "$d/$n" "$BK/rimossi/$n-$v"   # la beta tolta resta archiviata, non cancellata
    fi
    cp -R "$BK/$n" "$d/$n"
    echo "ripristinato $d/$n (1.5.0)"
  done
}
# --sistema (con sudo) tocca solo /Library: la cartella dell'utente si fa senza sudo, cosi' non nascono copie di root
if [ "$1" = "--sistema" ]; then put "/Library/Audio/Plug-Ins"; else put "$HOME/Library/Audio/Plug-Ins"; fi
killall -9 AudioComponentRegistrar 2>/dev/null || true   # Logic rilegge gli AU
echo "Fatto. Riapri la DAW: PRECISION e' di nuovo la 1.5.0."
