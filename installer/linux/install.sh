#!/bin/sh
# FCP PRECISION - installazione su Linux senza permessi di amministratore.
#   ./install.sh               plugin VST3 in ~/.vst3, modello della voce in ~/.config/FCP PRECISION
#   ./install.sh --uninstall   toglie entrambi
# L'app e' l'AppImage in questa cartella: si avvia da sola, non serve installarla.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
VST3="$HOME/.vst3"
DATA="${XDG_CONFIG_HOME:-$HOME/.config}/FCP PRECISION"
if [ "${1:-}" = "--uninstall" ]; then
  rm -rf "$VST3/FCP PRECISION.vst3"
  for b in "$HERE"/suite/*.vst3; do [ -e "$b" ] && rm -rf "$VST3/$(basename "$b")"; done
  rm -f "$DATA/demucs-vocals.fcpm" "$DATA/LICENSE-DEMUCS.txt"
  echo "FCP PRECISION: plugin and voice model removed / plugin e modello della voce tolti."
  exit 0
fi
[ -d "$HERE/FCP PRECISION.vst3" ] || { echo "FCP PRECISION.vst3 not found next to install.sh"; exit 1; }
mkdir -p "$VST3" "$DATA"
rm -rf "$VST3/FCP PRECISION.vst3"
cp -R "$HERE/FCP PRECISION.vst3" "$VST3/"
# PRECISION Suite (1.6): ogni modulo, il Meter e le viste come VST3 separati
n=0; for b in "$HERE"/suite/*.vst3; do [ -e "$b" ] || continue; rm -rf "$VST3/$(basename "$b")"; cp -R "$b" "$VST3/"; n=$((n+1)); done
cp "$HERE/demucs-vocals.fcpm" "$HERE/LICENSE-DEMUCS.txt" "$DATA/"
chmod +x "$HERE"/*.AppImage 2>/dev/null || true
echo "FCP PRECISION installed / installato:"
echo "  plugin  $VST3/FCP PRECISION.vst3"
echo "  suite   $n PRECISION Suite plug-ins in $VST3"
echo "  model   $DATA/demucs-vocals.fcpm"
echo "Rescan the plug-ins in your DAW / Fai ripetere la ricerca dei plugin alla DAW."
