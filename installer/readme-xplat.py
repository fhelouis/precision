#!/usr/bin/env python3
# FCP PRECISION - README (EN) e LEGGIMI (IT) per l'installer Windows e l'archivio Linux (04/12/2026).
# Ogni installer contiene README, LEGGIMI e l'installer di FCP Factory (regola dell'ecosistema FCP).
#   python3 -I installer/readme-xplat.py   ->  installer/win/*.txt (a capo di Windows) e installer/linux/*.txt
import os

HERE = os.path.dirname(os.path.abspath(__file__))

INSTALL_EN = {
    'win': """INSTALL
Run the setup and follow the steps. It installs the app FCP PRECISION and the VST3 plug-in in
C:\\Program Files\\Common Files\\VST3, the shared folder that every DAW scans. The voice model
(84 MB) goes once in C:\\ProgramData\\FCP PRECISION and is shared by the app and the plug-in.
At the end the setup offers to install FCP Factory too: the free app to download and update all
FCP software, manuals, patches and tutorials. Its installer (FCP-Factory-win-setup.exe) also stays
in the installation folder of FCP PRECISION, next to this file, so you can install it later.
The setup is not signed (Beta). If Windows says "Windows protected your PC":
click "More info" › "Run anyway".
The plug-in window uses the web component of Windows 10 and 11, already present on most
computers. If the window stays empty, update Windows: the audio works anyway.
Audio formats of the app on Windows: WAV, AIFF, MP3, FLAC (M4A/AAC and CAF only on macOS).
PRECISION SUITE (new in 1.6): the setup also installs 20 separate VST3 plug-ins in the same folder,
each module of PRECISION on its own (PRECISION Saturator, PRECISION Glue Compressor, PRECISION
Limiter...), PRECISION Meter and six visualizers. Your DAW lists them under "FCP Plugins".
""",
    'linux': """INSTALL
Extract this archive (double click, or in a terminal:  tar xzf <archive>.tar.gz ), then in the
extracted folder run:  ./install.sh
It copies the VST3 plug-in in ~/.vst3 (the folder REAPER, Bitwig, Ardour and the other DAWs scan)
and the voice model (84 MB) in ~/.config/FCP PRECISION, shared by the app and the plug-in.
Nothing is written outside your home folder. To remove everything:  ./install.sh --uninstall
The app is the .AppImage file: right click › Properties › Permissions › "Allow executing as
program", or in a terminal:  chmod +x FCP-PRECISION-*.AppImage  and start it.
On some distributions the package libfuse2 is needed (Ubuntu/Debian: sudo apt install libfuse2).
In the same folder there is FCP Factory (FCP-Factory-linux-x86_64.AppImage): the free app to
download and update all FCP software, manuals, patches and tutorials. It starts the same way.
On Linux the plug-in shows the controls of your DAW (all parameters, automatable); the full
window with the assistant comes in a next version: meanwhile use the app for the automatic master.
Audio formats of the app on Linux: WAV, AIFF, MP3, FLAC (M4A/AAC and CAF only on macOS).
PRECISION SUITE (new in 1.6): install.sh also copies the 13 separate VST3 plug-ins of the folder
suite/ in ~/.vst3: each module of PRECISION on its own (PRECISION Saturator, PRECISION Glue
Compressor, PRECISION Limiter...), under "FCP Plugins", with the controls of your DAW.
PRECISION Meter and the six visualizers need the plug-in window: on Linux they come later.
""",
}

INSTALL_IT = {
    'win': """INSTALLAZIONE
Avvia il setup e segui i passaggi. Installa l'app FCP PRECISION e il plugin VST3 in
C:\\Programmi\\File comuni\\VST3, la cartella comune che tutte le DAW controllano. Il modello
della voce (84 MB) va una volta sola in C:\\ProgramData\\FCP PRECISION, condiviso da app e plugin.
Alla fine il setup propone di installare anche FCP Factory: l'app gratuita da cui scaricare e
aggiornare tutti i software FCP, i manuali, le patch e i video tutorial. Il suo installer
(FCP-Factory-win-setup.exe) resta anche nella cartella di installazione di FCP PRECISION,
accanto a questo file, per installarla più tardi.
Il setup non ha firma (è una Beta). Se Windows dice «PC protetto da Windows»:
fai clic su «Ulteriori informazioni» › «Esegui comunque».
La finestra del plugin usa il componente web di Windows 10 e 11, già presente in quasi tutti i
computer. Se la finestra resta vuota, aggiorna Windows: l'audio funziona lo stesso.
Formati audio dell'app su Windows: WAV, AIFF, MP3, FLAC (M4A/AAC e CAF solo su macOS).
PRECISION SUITE (novità della 1.6): il setup installa nella stessa cartella anche 20 plugin VST3
separati, ogni modulo di PRECISION da solo (PRECISION Saturator, PRECISION Glue Compressor,
PRECISION Limiter...), PRECISION Meter e sei visualizzatori. Nella DAW sono sotto «FCP Plugins».
""",
    'linux': """INSTALLAZIONE
Estrai questo archivio (doppio clic, oppure nel terminale:  tar xzf <archivio>.tar.gz ), poi
nella cartella estratta lancia:  ./install.sh
Copia il plugin VST3 in ~/.vst3 (la cartella che REAPER, Bitwig, Ardour e le altre DAW
controllano) e il modello della voce (84 MB) in ~/.config/FCP PRECISION, condiviso da app e
plugin. Non scrive niente fuori dalla tua cartella home. Per togliere tutto:  ./install.sh --uninstall
L'app è il file .AppImage: clic destro › Proprietà › Permessi › «Consenti l'esecuzione come
programma», oppure nel terminale:  chmod +x FCP-PRECISION-*.AppImage  e avviala.
In alcune distribuzioni serve il pacchetto libfuse2 (Ubuntu/Debian: sudo apt install libfuse2).
Nella stessa cartella c'è FCP Factory (FCP-Factory-linux-x86_64.AppImage): l'app gratuita da cui
scaricare e aggiornare tutti i software FCP, i manuali, le patch e i video tutorial. Si avvia allo
stesso modo.
Su Linux il plugin mostra i controlli della DAW (tutti i parametri, automatizzabili); la finestra
completa con l'assistente arriva in una prossima versione: intanto per il master automatico usa l'app.
Formati audio dell'app su Linux: WAV, AIFF, MP3, FLAC (M4A/AAC e CAF solo su macOS).
PRECISION SUITE (novità della 1.6): install.sh copia in ~/.vst3 anche i 13 plugin VST3 separati
della cartella suite/: ogni modulo di PRECISION da solo (PRECISION Saturator, PRECISION Glue
Compressor, PRECISION Limiter...), sotto «FCP Plugins», con i controlli della DAW.
PRECISION Meter e i sei visualizzatori hanno bisogno della finestra del plugin: su Linux arrivano più avanti.
""",
}

LIC_EN = """LICENSE
FCP PRECISION is free and open source software, released under the GNU Affero General Public
License version 3 (AGPL-3.0-only). Full text: inside the app (About › License) and at
https://www.gnu.org/licenses/agpl-3.0.html. Source code: https://github.com/fhelouis
You may use it for any purpose, also for commercial releases, without time limits and without
blocked features. If you modify it and distribute it (or offer it over a network), you must
release your changes under the same license and keep the credits to Feliciano Chiriaco Plugins.
Donations are voluntary (10 €, to the association MID SIDE APS) and unlock nothing:
they support the development and hide the support window.
Third-party components keep their own licenses (texts inside the plug-in, Contents/Resources):
Electron (MIT), YAMNet by Google (Apache-2.0), HTDemucs by Meta (MIT), VST3 SDK by Steinberg
(MIT), Eigen (MPL-2.0), miniaudio (public domain / MIT-0){wv}.
The software is provided "as is", without warranty of any kind.

YOUR EMAIL AND YOUR DATA
Who: Feliciano Chiriaco (Feliciano Chiriaco Plugins, felicianochiriaco.it) is responsible
for these data. Contact: felicianochiriaco[at]gmail.com
What: at the first start the app and the plug-in ask for your email. With it they send: the
email, a random code of this computer (not linked to the hardware), the version and the
operating system. Nothing else: your audio never leaves your computer, analysis and models
run locally.
Why: to know who uses the software, to recognise supporters (donations) and to send you
news about new versions (mailing list).
Where: in a private Google spreadsheet of Feliciano Chiriaco (Google acts as provider).
Your email is never sold or given to third parties.
Mailing list: you can unsubscribe at any time with the link at the bottom of every email.
Your rights: you can ask to see, correct or delete your data by writing to the contact
above. Without internet the software works anyway and sends the email later.

© 2026 Feliciano Chiriaco Plugins · https://felicianochiriaco.it/software-precision.html
"""

LIC_IT = """LICENZA
FCP PRECISION è software libero e open source, distribuito con la licenza GNU Affero General
Public License versione 3 (AGPL-3.0-only). Testo completo: nell'app (About › License) e su
https://www.gnu.org/licenses/agpl-3.0.html. Codice sorgente: https://github.com/fhelouis
Puoi usarlo per qualsiasi scopo, anche per uscite commerciali, senza scadenze e senza funzioni
bloccate. Se lo modifichi e lo distribuisci (o lo offri in rete), devi pubblicare le modifiche
con la stessa licenza e mantenere i crediti a Feliciano Chiriaco Plugins.
Le donazioni sono volontarie (10 €, all'associazione MID SIDE APS) e non sbloccano niente:
sostengono lo sviluppo e tolgono la finestra di sostegno.
I componenti di terzi mantengono le loro licenze (testi dentro il plugin, Contents/Resources):
Electron (MIT), YAMNet di Google (Apache-2.0), HTDemucs di Meta (MIT), SDK VST3 di Steinberg
(MIT), Eigen (MPL-2.0), miniaudio (pubblico dominio / MIT-0){wv}.
Il software è fornito «così com'è», senza garanzie di alcun tipo.

LA TUA EMAIL E I TUOI DATI
Chi: Feliciano Chiriaco (Feliciano Chiriaco Plugins, felicianochiriaco.it) è il titolare di
questi dati. Contatto: felicianochiriaco[at]gmail.com
Cosa: al primo avvio l'app e il plugin chiedono la tua email. Con questa inviano: l'email, un
codice casuale di questo computer (non legato all'hardware), la versione e il sistema operativo.
Nient'altro: l'audio non lascia mai il tuo computer, analisi e modelli girano in locale.
Perché: per sapere chi usa il software, riconoscere chi lo sostiene (donazioni) e mandarti
le novità sulle nuove versioni (mailing list).
Dove: in un foglio Google privato di Feliciano Chiriaco (Google fa da fornitore del servizio).
La tua email non viene mai venduta né ceduta a terzi.
Mailing list: puoi disiscriverti quando vuoi con il link in fondo a ogni email.
I tuoi diritti: puoi chiedere di vedere, correggere o cancellare i tuoi dati scrivendo al
contatto qui sopra. Senza internet il software funziona lo stesso e invia l'email più tardi.

© 2026 Feliciano Chiriaco Plugins · https://felicianochiriaco.it/software-precision.html
"""


def write(path, text, crlf):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    if crlf:
        text = text.replace('\n', '\r\n')
    with open(path, 'w', encoding='utf-8', newline='') as f:
        f.write(('\ufeff' if crlf else '') + text)  # Blocco note di Windows: UTF-8 con BOM


for plat in ('win', 'linux'):
    wv = ', WebView2 SDK (BSD-3)' if plat == 'win' else ''
    asio_en = ', Steinberg ASIO SDK (GPLv3; ASIO is a trademark and software of Steinberg Media Technologies GmbH)' if plat == 'win' else ''
    asio_it = ', Steinberg ASIO SDK (GPLv3; ASIO è un marchio e un software di Steinberg Media Technologies GmbH)' if plat == 'win' else ''
    en = 'FCP PRECISION · License and privacy\n====================================\n\n' + INSTALL_EN[plat] + '\n' + LIC_EN.replace('{wv}', wv + asio_en)
    it = 'FCP PRECISION · Licenza e privacy\n==================================\n\n' + INSTALL_IT[plat] + '\n' + LIC_IT.replace('{wv}', wv + asio_it)
    write(os.path.join(HERE, plat, 'README - License and privacy.txt'), en, plat == 'win')
    write(os.path.join(HERE, plat, 'LEGGIMI - Licenza e privacy.txt'), it, plat == 'win')
    print('OK', plat)
