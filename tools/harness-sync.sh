#!/bin/bash
# FCP PRECISION · copia la UI (app/ui) nella prova da browser (build/harness) con i dati finti al posto del servizio.
# uso: tools/harness-sync.sh   poi http://127.0.0.1:8765/index.html (app) o plugin.html (plugin)
set -e
cd "$(dirname "$0")/.."
H=build/harness
mkdir -p $H
for f in app/ui/*.js app/ui/*.css app/ui/*.svg; do cp "$f" $H/; done
for pair in "index.html:mock.js" "plugin.html:plugin-mock.js"; do
  out=${pair%%:*}; mock=${pair##*:}
  sed -e '/Content-Security-Policy/d' \
      -e "s|<script src=\"lang.js\"></script>|<script src=\"mock-data.js\"></script><script src=\"$mock\"></script><script src=\"mock-extra.js\"></script><script src=\"lang.js\"></script>|" \
      app/ui/index.html > $H/$out
done
echo "harness aggiornato"
