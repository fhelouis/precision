#!/bin/zsh
# FCP PRECISION - archivio per Linux (04/12/2026): una cartella con l'app (AppImage), il plugin VST3, il modello della voce,
# install.sh, README e LEGGIMI e l'installer di FCP Factory (come VIXER/FCP-VIXER-app/scripts/linux-bundle.sh).
#   prima: tools/cross-build.sh linux, python3 -I installer/readme-xplat.py, AppImage dell'app (scripts/eb.js --linux AppImage)
#   uso:   zsh installer/linux-bundle.sh   ->  app/dist/FCP-PRECISION-<versione>-linux-x64.tar.gz
set -e
cd "${0:A:h}/.."
V=$(sed -n 's/.*"version": "\([^"]*\)".*/\1/p' app/package.json | head -1)
N=FCP-PRECISION-$V-linux-x64
FA=../VIXER/FCP-FACTORY-app/dist/FCP-Factory-linux-x86_64.AppImage
for f in "app/dist/$N.AppImage" "build/linux-x64/FCP PRECISION.vst3" models/demucs-vocals.fcpm "$FA" \
         "installer/linux/README - License and privacy.txt" "installer/linux/LEGGIMI - Licenza e privacy.txt"; do
  [[ -e $f ]] || { echo "manca $f"; exit 1; }
done
T=$(mktemp -d "${TMPDIR:-/tmp}/plb.XXXX")
mkdir "$T/$N"
cp "app/dist/$N.AppImage" "$T/$N/"
cp -R "build/linux-x64/FCP PRECISION.vst3" "$T/$N/"
# PRECISION Suite (1.6): i VST3 separati in suite/, install.sh li copia in ~/.vst3
# su Linux il plugin non ha una finestra propria: solo i 13 moduli (controlli della DAW), non Meter e visualizzatori
if [[ -d build/linux-x64/suite ]]; then
  mkdir "$T/$N/suite"
  for b in build/linux-x64/suite/*.vst3; do
    case "${b:t}" in "PRECISION Meter.vst3"|"PRECISION Spectrum.vst3"|"PRECISION Spectrogram.vst3"|"PRECISION Sonogram.vst3"|"PRECISION Waveform.vst3"|"PRECISION Loudness.vst3"|"PRECISION Stereo Scope.vst3") continue;; esac
    cp -R "$b" "$T/$N/suite/"
  done
  echo "Suite: $(ls -d "$T/$N/suite/"*.vst3 | wc -l | tr -d ' ') VST3"
fi
cp models/demucs-vocals.fcpm "$T/$N/"
cp models/LICENSE-MIT-demucs.txt "$T/$N/LICENSE-DEMUCS.txt"
cp installer/linux/install.sh installer/linux/*.txt "$T/$N/"
cp "$FA" "$T/$N/"
chmod 755 "$T/$N/"*.AppImage "$T/$N/install.sh"
rm -f "app/dist/$N.tar.gz"
COPYFILE_DISABLE=1 tar --uid 0 --gid 0 --uname root --gname root -czf "app/dist/$N.tar.gz" -C "$T" "$N"
rm -rf "$T"
echo "OK app/dist/$N.tar.gz ($(du -h "app/dist/$N.tar.gz" | cut -f1))"
tar -tzvf "app/dist/$N.tar.gz" | awk '{print "   ",$1,$NF}' | grep -v '/ui/' | head -30
