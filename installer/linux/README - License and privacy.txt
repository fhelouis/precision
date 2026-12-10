FCP PRECISION · License and privacy
====================================

INSTALL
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

LICENSE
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
(MIT), Eigen (MPL-2.0), miniaudio (public domain / MIT-0).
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
