#!/bin/bash
# FCP PRECISION · installer .pkg NON firmato con un certificato Apple (manca l'account sviluppatore):
# aprirlo con clic destro > Apri.
# Contiene (03/12: anche FCP Factory, vedi VIXER/FCP-FACTORY-app/scripts/pkg-factory.sh): plugin AU in /Library/Audio/Plug-Ins/Components, plugin VST3 in /Library/Audio/Plug-Ins/VST3
# e l'app in /Applications (se app/dist/mac-universal/FCP PRECISION.app esiste).
# uso (dalla cartella PRECISION):  make pkg   ->  build/FCP-PRECISION-<versione>-AppleSilicon.pkg e -Intel.pkg
#   installer/build-pkg.sh <versione> [arm64|x86_64|universal]
# 04/12: un pacchetto per architettura (il binario universale di Electron pesava il doppio, e c'erano due FCP Factory)
#        e YAMNet in una sola copia condivisa in Application Support (findYamnetModel la cerca li').
set -euo pipefail
cd "$(dirname "$0")/.."
VERSION="${1:-1.6.0}"
ARCH="${2:-}"
if [ -z "$ARCH" ]; then "$0" "$VERSION" arm64; "$0" "$VERSION" x86_64; exit 0; fi
case "$ARCH" in arm64) SUFFIX=-AppleSilicon; FARCH=arm64;; x86_64) SUFFIX=-Intel; FARCH=x64;; universal) SUFFIX=; FARCH=;; *) echo "architettura sconosciuta: $ARCH"; exit 1;; esac
B=build/pkg$SUFFIX
rm -rf "$B"; mkdir -p "$B/root/Library/Audio/Plug-Ins/Components" "$B/root/Library/Audio/Plug-Ins/VST3" "$B/root/Applications" "$B/scripts" "$B/res"

cp -R "build/plugins/FCP PRECISION.component" "$B/root/Library/Audio/Plug-Ins/Components/"
cp -R "build/plugins/FCP PRECISION.vst3" "$B/root/Library/Audio/Plug-Ins/VST3/"
# PRECISION Suite (make suite, docs/beta/SUITE.md): ogni modulo, il Meter e le viste come plugin AU e VST3 a parte
if [ -d build/plugins/suite ] && ls build/plugins/suite/*.component >/dev/null 2>&1; then
  cp -R build/plugins/suite/*.component "$B/root/Library/Audio/Plug-Ins/Components/"
  cp -R build/plugins/suite/*.vst3 "$B/root/Library/Audio/Plug-Ins/VST3/"
  echo "Suite inclusa: $(ls -d build/plugins/suite/*.component | wc -l | tr -d ' ') edizioni AU e VST3"
else echo "ATTENZIONE: Suite non costruita (make suite), il pacchetto contiene solo la PRECISION completa"; fi
APP=$(ls -d app/dist/mac*/"FCP PRECISION.app" 2>/dev/null | head -1 || true)
if [ -n "$APP" ]; then cp -R "$APP" "$B/root/Applications/"; echo "app inclusa: $APP"; else rmdir "$B/root/Applications"; echo "ATTENZIONE: app non costruita, il pacchetto contiene solo i plugin"; fi
# modello della voce (HTDemucs, 84 MB): una sola copia condivisa da app e plugin (findDemucsModel la cerca qui)
mkdir -p "$B/root/Library/Application Support/FCP PRECISION"
cp models/demucs-vocals.fcpm models/LICENSE-MIT-demucs.txt "$B/root/Library/Application Support/FCP PRECISION/"
# YAMNet (15 MB): anche lui una sola copia condivisa, tolta dai tre bundle
SUP="$B/root/Library/Application Support/FCP PRECISION"
cp models/yamnet.fcpm models/yamnet-classes.txt "$SUP/"
for R in "$B/root/Library/Audio/Plug-Ins/Components/FCP PRECISION.component/Contents/Resources" \
         "$B/root/Library/Audio/Plug-Ins/VST3/FCP PRECISION.vst3/Contents/Resources" \
         "$B/root/Applications/FCP PRECISION.app/Contents/Resources"; do
  [ -d "$R" ] || continue
  cp -n "$R"/LICENSE-YAMNET.txt "$R"/NOTICE-YAMNET.txt "$SUP/" 2>/dev/null || true
  rm -f "$R/yamnet.fcpm" "$R/yamnet-classes.txt"
done
# l'app porta il precisiond appena compilato (cerca YAMNet anche in Application Support)
[ -d "$B/root/Applications/FCP PRECISION.app" ] && cp build/precisiond "$B/root/Applications/FCP PRECISION.app/Contents/Resources/precisiond"
# solo l'architettura scelta: lipo -thin di ogni Mach-O universale, poi di nuovo la firma ad-hoc
if [ "$ARCH" != universal ]; then
  while IFS= read -r -d '' f; do
    a=$(lipo -archs "$f" 2>/dev/null || true)
    case "$a" in *" "*) lipo -thin "$ARCH" "$f" -output "$f.thin" && mv "$f.thin" "$f";; esac
  done < <(find "$B/root" -type f -print0)
fi
for X in "$B/root/Applications/FCP PRECISION.app" "$B/root/Library/Audio/Plug-Ins/Components/"*.component "$B/root/Library/Audio/Plug-Ins/VST3/"*.vst3; do
  [ -d "$X" ] || continue
  codesign --force --deep --sign - --timestamp=none "$X" >/dev/null 2>&1
  codesign --verify --deep --strict "$X"
done

cat > "$B/scripts/postinstall" <<'EOS'
#!/bin/bash
# le DAW rileggono l'elenco delle Audio Unit
/usr/bin/killall -9 AudioComponentRegistrar 2>/dev/null || true
exit 0
EOS
chmod +x "$B/scripts/postinstall"

pkgbuild --analyze --root "$B/root" "$B/components.plist" >/dev/null
python3 -I -c 'import plistlib,sys
p=sys.argv[1]; d=plistlib.load(open(p,"rb"))
for c in d: c["BundleIsRelocatable"]=False; c["BundleOverwriteAction"]="upgrade"
plistlib.dump(d,open(p,"wb"))' "$B/components.plist"

pkgbuild --root "$B/root" --component-plist "$B/components.plist" --scripts "$B/scripts" \
  --identifier it.felicianochiriaco.precision.pkg --version "$VERSION" --install-location / "$B/core.pkg"

# 03/12: anche FCP Factory (solo quella del Mac giusto, Apple Silicon o Intel), come in tutti gli installer FCP
source "../VIXER/FCP-FACTORY-app/scripts/pkg-factory.sh" "$B" "$FARCH"

case "$ARCH" in arm64) HOSTS=arm64;; x86_64) HOSTS=x86_64;; *) HOSTS=arm64,x86_64;; esac
cp installer/benvenuto.html installer/leggimi.html "$B/res/"
cat > "$B/distribution.xml" <<EOX
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
  <title>FCP PRECISION $VERSION</title>
  <organization>it.felicianochiriaco</organization>
  <welcome file="benvenuto.html" mime-type="text/html"/>
  <readme file="leggimi.html" mime-type="text/html"/>
  <options customize="never" require-scripts="true" hostArchitectures="$HOSTS"/>
  <volume-check><allowed-os-versions><os-version min="11.0"/></allowed-os-versions></volume-check>
  $FACTORY_DIST_SCRIPT
  <choices-outline><line choice="core"/>$FACTORY_DIST_OUTLINE</choices-outline>
  <choice id="core" title="FCP PRECISION"><pkg-ref id="it.felicianochiriaco.precision.pkg"/></choice>
  <pkg-ref id="it.felicianochiriaco.precision.pkg" version="$VERSION" onConclusion="none">core.pkg</pkg-ref>
  $FACTORY_DIST_CHOICES
</installer-gui-script>
EOX
OUT="build/FCP-PRECISION-$VERSION$SUFFIX.pkg"
productbuild --distribution "$B/distribution.xml" --resources "$B/res" --package-path "$B" "$OUT"
echo "creato: $OUT ($(du -h "$OUT" | cut -f1)) — NON firmato/notarizzato: aprire con clic destro > Apri"
