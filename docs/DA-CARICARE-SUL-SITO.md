# PRECISION 1.5 — file da caricare con FileZilla (connessione salvata)

Base locale: `FCP PLUGINS/VIXER/sito-2.0/`

| File locale | Cartella sul server |
|---|---|
| `software-precision.html` | `/www/` |
| `software.html` | `/www/` |
| `en/software-precision.html` | `/www/en/` |
| `en/software.html` | `/www/en/` |
| `img/precision/*` (pc-01.jpg, pc-02.jpg, pc-03.jpg, loghi) | `/www/img/precision/` |
| `img/icons/precision.svg` | `/www/img/icons/` |
| `doc/FCP-PRECISION_Manual.pdf`, `doc/FCP-PRECISION_Manuale.pdf` | `/www/doc/` |
| `doc/FCP-Factory_Guide.pdf`, `doc/FCP-Factory_Guida.pdf` | `/www/doc/` |
| `factory/catalog.json`, `factory/news.json`, `factory/messages.json` | `/www/factory/` |
| `factory/icons/precision.svg` | `/www/factory/icons/` |

NON caricare (per ora) `factory/factory.js`, `factory/index.html`, `factory/style.css`, `factory/lang.js`:
contengono la modifica del 03/12 (email obbligatoria, niente "Not now") non ancora pubblicata.
Vanno caricati insieme quando decidi di pubblicarla.

Aggiornato 04/12: i pulsanti di download ora sono due (Apple Silicon 290 MB, Intel 302 MB), gia' su Drive.

Nota: `catalog.json` porta con sé anche il prezzo VIXER "20 €" e i requisiti Linux "AppImage in .tar.gz" (modifiche locali del 03/12).
