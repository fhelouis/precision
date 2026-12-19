# FCP PRECISION - plugin AU e VST3 (incluso dal Makefile principale)
#   make plugins          build/plugins/FCP PRECISION.component e FCP PRECISION.vst3
#   make install-plugins  copia in ~/Library/Audio/Plug-Ins (Components e VST3)
#   make vst3-validator   validatore ufficiale Steinberg (build/vst3-validator)

VST3SDK   := third_party/vst3sdk
PLUG_OUT  := $(BUILD)/plugins
PLUG_OBJ  := $(BUILD)/obj
AU_BUNDLE := $(PLUG_OUT)/FCP PRECISION.component
VST_BUNDLE:= $(PLUG_OUT)/FCP PRECISION.vst3
PLUG_CXX  := $(CXX) $(ARCHS) $(MINOS) -O2 -std=c++17 -fvisibility=hidden -Iengine/include
PLUG_FW   := -framework AudioToolbox -framework AudioUnit -framework CoreAudio -framework CoreFoundation -framework Cocoa -framework WebKit -framework Accelerate
UI_FILES  := app/ui/index.html app/ui/lang.js app/ui/app.js app/ui/extras.js app/ui/email.js app/ui/modules.js app/ui/presets.js app/ui/views.js app/ui/widgets.js app/ui/style.css app/ui/logo.svg \
             app/ui/hw.css app/ui/input.css app/ui/hw-components.js app/ui/input.js app/ui/instances.js \
             app/ui/channels.js app/ui/channels.css app/ui/edition.js app/ui/edition.css
CORE_SRC  := plugin/core/PluginCore.cpp plugin/core/Account.cpp plugin/core/Edition.cpp
CORE_HDR  := plugin/core/PluginCore.h plugin/core/Account.h plugin/core/Edition.h plugin/ui/WebEditor.h $(ENGINE_HDR)

SDK_SRC := \
  $(VST3SDK)/base/source/baseiids.cpp $(VST3SDK)/base/source/fbuffer.cpp $(VST3SDK)/base/source/fdebug.cpp \
  $(VST3SDK)/base/source/fobject.cpp $(VST3SDK)/base/source/fstreamer.cpp $(VST3SDK)/base/source/fstring.cpp \
  $(VST3SDK)/base/source/timer.cpp $(VST3SDK)/base/source/updatehandler.cpp $(VST3SDK)/base/thread/source/flock.cpp \
  $(VST3SDK)/pluginterfaces/base/conststringtable.cpp $(VST3SDK)/pluginterfaces/base/coreiids.cpp \
  $(VST3SDK)/pluginterfaces/base/funknown.cpp $(VST3SDK)/pluginterfaces/base/ustring.cpp \
  $(VST3SDK)/public.sdk/source/common/commoniids.cpp $(VST3SDK)/public.sdk/source/common/pluginview.cpp \
  $(VST3SDK)/public.sdk/source/common/commonstringconvert.cpp \
  $(VST3SDK)/public.sdk/source/main/pluginfactory.cpp $(VST3SDK)/public.sdk/source/main/macmain.cpp \
  $(VST3SDK)/public.sdk/source/main/moduleinit.cpp \
  $(VST3SDK)/public.sdk/source/vst/vstsinglecomponenteffect.cpp $(VST3SDK)/public.sdk/source/vst/vstcomponentbase.cpp \
  $(VST3SDK)/public.sdk/source/vst/vstbus.cpp $(VST3SDK)/public.sdk/source/vst/vstparameters.cpp \
  $(VST3SDK)/public.sdk/source/vst/vstinitiids.cpp $(VST3SDK)/public.sdk/source/vst/utility/stringconvert.cpp
SDK_FLAGS := -I$(VST3SDK) -DRELEASE=1 -Wno-everything
SDK_OBJ   := $(patsubst $(VST3SDK)/%.cpp,$(PLUG_OBJ)/vst3sdk/%.o,$(SDK_SRC))
ENGINE_OBJ:= $(patsubst engine/src/%.cpp,$(PLUG_OBJ)/engine/%.o,$(ENGINE_SRC))

.PHONY: plugins au vst3 install-plugins vst3-validator

plugins: au vst3
au: $(PLUG_OUT)/au.stamp
vst3: $(PLUG_OUT)/vst3.stamp

$(PLUG_OBJ)/vst3sdk/%.o: $(VST3SDK)/%.cpp
	@mkdir -p "$(dir $@)"
	$(PLUG_CXX) $(SDK_FLAGS) -c "$<" -o "$@"

$(PLUG_OBJ)/engine/%.o: engine/src/%.cpp $(ENGINE_HDR)
	@mkdir -p "$(dir $@)"
	$(PLUG_CXX) -Wall -Wextra -c "$<" -o "$@"

$(PLUG_OBJ)/core.o: plugin/core/PluginCore.cpp $(CORE_HDR) $(ENGINE_HDR)
	@mkdir -p "$(dir $@)"
	$(PLUG_CXX) -Wall -Wextra -c plugin/core/PluginCore.cpp -o "$@"
# email obbligatoria: file condiviso account.json e registrazione (AccountNet.mm: trasporto NSURLSession)
# edizione: la madre (senza PRECISION_EDITION); la Suite ne compila una per edizione (sotto)
$(PLUG_OBJ)/edition.o: plugin/core/Edition.cpp plugin/core/Edition.h $(ENGINE_HDR)
	@mkdir -p "$(dir $@)"
	$(PLUG_CXX) -Wall -Wextra -c plugin/core/Edition.cpp -o "$@"
$(PLUG_OBJ)/account.o: plugin/core/Account.cpp plugin/core/Account.h $(ENGINE_HDR)
	@mkdir -p "$(dir $@)"
	$(PLUG_CXX) -Wall -Wextra -c plugin/core/Account.cpp -o "$@"
$(PLUG_OBJ)/account-net.o: plugin/core/AccountNet.mm plugin/core/Account.h
	@mkdir -p "$(dir $@)"
	$(PLUG_CXX) -fobjc-arc -Wall -c plugin/core/AccountNet.mm -o "$@"

$(PLUG_OBJ)/au/%.o: plugin/au/%.cpp plugin/au/PrecisionAU.h $(CORE_HDR)
	@mkdir -p "$(dir $@)"
	$(PLUG_CXX) -Wall -Wextra -Wno-unused-parameter -c "$<" -o "$@"
$(PLUG_OBJ)/au/PrecisionAUView.o: plugin/au/PrecisionAUView.mm plugin/au/PrecisionAU.h $(CORE_HDR)
	@mkdir -p "$(dir $@)"
	$(PLUG_CXX) -fobjc-arc -Wall -c "$<" -o "$@"
$(PLUG_OBJ)/ui-au.o: plugin/ui/WebEditor.mm $(CORE_HDR)
	@mkdir -p "$(dir $@)"
	$(PLUG_CXX) -fobjc-arc -Wall -DPRECISION_UI_SUFFIX=_AU -c "$<" -o "$@"
$(PLUG_OBJ)/ui-vst3.o: plugin/ui/WebEditor.mm $(CORE_HDR)
	@mkdir -p "$(dir $@)"
	$(PLUG_CXX) -fobjc-arc -Wall -DPRECISION_UI_SUFFIX=_VST3 -c "$<" -o "$@"
$(PLUG_OBJ)/vst3/PrecisionVST3.o: plugin/vst3/PrecisionVST3.cpp $(CORE_HDR)
	@mkdir -p "$(dir $@)"
	$(PLUG_CXX) $(SDK_FLAGS) -Wno-everything -c "$<" -o "$@"

# risorse comuni: interfaccia, modello YAMNet, licenze (il modello della voce Demucs, 84 MB, sta una volta sola in
# Application Support/FCP PRECISION: lo mettono make install-plugins e l'installer .pkg)
define plug_resources
	@mkdir -p "$(1)/Contents/Resources/ui"
	cp $(UI_FILES) "$(1)/Contents/Resources/ui/"
	cp models/yamnet.fcpm models/yamnet-classes.txt "$(1)/Contents/Resources/"
	if [ -f models/master-model.json ]; then cp models/master-model.json "$(1)/Contents/Resources/"; fi
	cp models/LICENSE-MIT-demucs.txt "$(1)/Contents/Resources/LICENSE-DEMUCS.txt"
	cp models/NOTICE.txt "$(1)/Contents/Resources/NOTICE-YAMNET.txt"
	cp models/LICENSE-APACHE-2.0.txt "$(1)/Contents/Resources/LICENSE-YAMNET.txt"
	cp LICENSE.txt "$(1)/Contents/Resources/LICENSE.txt"
endef

AU_SHARED := $(PLUG_OBJ)/au/PrecisionAU.o $(PLUG_OBJ)/core.o $(PLUG_OBJ)/account.o $(PLUG_OBJ)/account-net.o $(ENGINE_OBJ)
# Logic tiene in memoria il nome dell'AU finche' l'intero "version" di AudioComponents non cambia (12/12/2026): la build si
# ferma se quell'intero (maggiore*65536 + minore*256 + correzione), gli Info.plist o il VST3 non seguono la versione del plugin
.PHONY: au-version
au-version:
	@v=$$(sed -n 's/.*kPluginVersion = "\([0-9.]*\)".*/\1/p' plugin/core/PluginCore.cpp | head -1); \
	want=$$(echo "$$v" | awk -F. 'NF==3 {print $$1*65536 + $$2*256 + $$3}'); P=/usr/libexec/PlistBuddy; err=0; \
	[ -n "$$want" ] || { echo "ERRORE: versione non trovata in plugin/core/PluginCore.cpp"; exit 1; }; \
	dice() { [ "$$2" = "$$3" ] || { echo "ERRORE: $$1 e' $$2, deve essere $$3 (versione $$v)"; err=1; }; }; \
	for f in plugin/au/Info.plist plugin/vst3/Info.plist; do for k in CFBundleShortVersionString CFBundleVersion; do \
	  dice "$$f $$k" "$$($$P -c "Print $$k" $$f)" "$$v"; done; done; \
	dice "plugin/au/Info.plist AudioComponents version" "$$($$P -c 'Print AudioComponents:0:version' plugin/au/Info.plist)" "$$want"; \
	grep "kVstVersionString" plugin/vst3/PrecisionVST3.cpp | grep -q "\"$$v\", kVstVersionString" || { echo "ERRORE: plugin/vst3/PrecisionVST3.cpp non dichiara la versione $$v"; err=1; }; \
	grep -q "<key>version</key><integer>$$want<" tools/suite-info.cpp && grep -q "<key>CFBundleShortVersionString</key><string>$$v<" tools/suite-info.cpp \
	  || { echo "ERRORE: tools/suite-info.cpp (plist della Suite) non dichiara $$v / $$want"; err=1; }; \
	exit $$err

AU_OBJ := $(AU_SHARED) $(PLUG_OBJ)/au/PrecisionAUView.o $(PLUG_OBJ)/ui-au.o $(PLUG_OBJ)/edition.o
$(PLUG_OUT)/au.stamp: $(AU_OBJ) plugin/au/Info.plist plugin/au/exports.txt $(UI_FILES) | au-version
	@mkdir -p "$(AU_BUNDLE)/Contents/MacOS"
	cp plugin/au/Info.plist "$(AU_BUNDLE)/Contents/Info.plist"
	printf 'BNDL????' > "$(AU_BUNDLE)/Contents/PkgInfo"
	$(call plug_resources,$(AU_BUNDLE))
	$(PLUG_CXX) -bundle -o "$(AU_BUNDLE)/Contents/MacOS/FCP PRECISION" $(AU_OBJ) $(PLUG_FW) -exported_symbols_list plugin/au/exports.txt
	codesign --force --sign - "$(AU_BUNDLE)"
	touch $@

VST_SHARED := $(PLUG_OBJ)/vst3/PrecisionVST3.o $(PLUG_OBJ)/core.o $(PLUG_OBJ)/account.o $(PLUG_OBJ)/account-net.o $(ENGINE_OBJ) $(SDK_OBJ)
VST_OBJ := $(VST_SHARED) $(PLUG_OBJ)/ui-vst3.o $(PLUG_OBJ)/edition.o
$(PLUG_OUT)/vst3.stamp: $(VST_OBJ) plugin/vst3/Info.plist $(UI_FILES)
	@mkdir -p "$(VST_BUNDLE)/Contents/MacOS"
	cp plugin/vst3/Info.plist "$(VST_BUNDLE)/Contents/Info.plist"
	printf 'BNDL????' > "$(VST_BUNDLE)/Contents/PkgInfo"
	$(call plug_resources,$(VST_BUNDLE))
	cp $(VST3SDK)/LICENSE.txt "$(VST_BUNDLE)/Contents/Resources/LICENSE-VST3SDK.txt"
	$(PLUG_CXX) -bundle -o "$(VST_BUNDLE)/Contents/MacOS/FCP PRECISION" $(VST_OBJ) $(PLUG_FW) -exported_symbols_list $(VST3SDK)/public.sdk/source/main/macexport.exp
	codesign --force --sign - "$(VST_BUNDLE)"
	touch $@

install-plugins: plugins
	mkdir -p "$(HOME)/Library/Audio/Plug-Ins/Components" "$(HOME)/Library/Audio/Plug-Ins/VST3"
	rm -rf "$(HOME)/Library/Audio/Plug-Ins/Components/FCP PRECISION.component" "$(HOME)/Library/Audio/Plug-Ins/VST3/FCP PRECISION.vst3"
	cp -R "$(AU_BUNDLE)" "$(HOME)/Library/Audio/Plug-Ins/Components/"
	cp -R "$(VST_BUNDLE)" "$(HOME)/Library/Audio/Plug-Ins/VST3/"
	mkdir -p "$(HOME)/Library/Application Support/FCP PRECISION"
	cp models/demucs-vocals.fcpm models/LICENSE-MIT-demucs.txt "$(HOME)/Library/Application Support/FCP PRECISION/"
	killall -9 AudioComponentRegistrar 2>/dev/null || true
	@echo "Installati. Prova AU: auval -v aufx Prcs Fcpl"

# prove del plugin (nucleo + AU dal bundle) e validatore VST3
.PHONY: plugin-test
$(BUILD)/plugin_test: tests/plugin_test.cpp $(CORE_SRC) $(CORE_HDR) $(ENGINE_SRC) $(ENGINE_HDR) | $(BUILD)
	$(CXX) $(CXXFLAGS) -o $@ tests/plugin_test.cpp $(CORE_SRC) $(ENGINE_SRC) $(AUDIOFW) -lpthread
# 1.6 render: VST3 dal bundle come una DAW (bus, ordine dei canali, render = motore); solo le interfacce dell'SDK
VST3_TEST_SRC := $(VST3SDK)/pluginterfaces/base/funknown.cpp $(VST3SDK)/pluginterfaces/base/coreiids.cpp \
  $(VST3SDK)/public.sdk/source/vst/vstinitiids.cpp
$(BUILD)/vst3_test: tests/vst3_test.cpp $(ENGINE_SRC) $(ENGINE_HDR) | $(BUILD)
	$(CXX) $(CXXFLAGS) -I$(VST3SDK) -DRELEASE=1 -Wno-unknown-pragmas -o $@ tests/vst3_test.cpp $(VST3_TEST_SRC) $(ENGINE_SRC) $(AUDIOFW)
plugin-test: $(BUILD)/plugin_test $(BUILD)/vst3_test plugins
	./$(BUILD)/plugin_test "$(AU_BUNDLE)"
	./$(BUILD)/vst3_test "$(VST_BUNDLE)"
	@if [ -x $(BUILD)/vst3-validator ]; then FCP_PRECISION_DIR="$(abspath $(BUILD))/validator-account" FCP_REGISTER_URL=http://127.0.0.1:9/exec ./$(BUILD)/vst3-validator "$(VST_BUNDLE)" | tail -3; fi

# email obbligatoria: validazione, account.json condiviso, corpo della richiesta, bypass senza email (niente server vero)
.PHONY: account-test
$(BUILD)/account_test: tests/account_test.cpp plugin/core/AccountNet.mm $(CORE_SRC) $(CORE_HDR) $(ENGINE_SRC) $(ENGINE_HDR) | $(BUILD)
	$(CXX) $(CXXFLAGS) -fobjc-arc -o $@ tests/account_test.cpp plugin/core/AccountNet.mm $(CORE_SRC) $(ENGINE_SRC) $(AUDIOFW) -framework Foundation -lpthread
ELECTRON_BIN ?= ../VIXER/FCP-VIXER-app/node_modules/electron/dist/Electron.app/Contents/MacOS/Electron
account-test: $(BUILD)/account_test
	./$(BUILD)/account_test
	@if [ -x "$(ELECTRON_BIN)" ]; then ELECTRON_RUN_AS_NODE=1 "$(ELECTRON_BIN)" tests/account_app_test.js; else echo "Electron non trovato: prova dell'app saltata"; fi

# finestra del plugin in una WKWebView vera (serve una sessione grafica: da lanciare dal Terminale)
.PHONY: editor-test pkg
$(BUILD)/editor_test: tests/editor_test.mm plugin/ui/WebEditor.mm plugin/core/AccountNet.mm $(CORE_SRC) $(CORE_HDR) $(ENGINE_SRC) $(ENGINE_HDR) | $(BUILD)
	$(CXX) -std=c++17 -fobjc-arc -O1 -Iengine/include -o $@ tests/editor_test.mm plugin/ui/WebEditor.mm plugin/core/AccountNet.mm $(CORE_SRC) $(ENGINE_SRC) $(PLUG_FW)
editor-test: $(BUILD)/editor_test
	./$(BUILD)/editor_test app/ui

# messaggi delle novita': solo nella prima istanza aperta (serve una sessione grafica: da lanciare dal Terminale)
.PHONY: msg-once-test
$(BUILD)/msg_once_test: tests/messaggi_una_volta_test.mm plugin/ui/WebEditor.mm plugin/core/AccountNet.mm $(CORE_SRC) $(CORE_HDR) $(ENGINE_SRC) $(ENGINE_HDR) | $(BUILD)
	$(CXX) -std=c++17 -fobjc-arc -O1 -Iengine/include -o $@ tests/messaggi_una_volta_test.mm plugin/ui/WebEditor.mm plugin/core/AccountNet.mm $(CORE_SRC) $(ENGINE_SRC) $(PLUG_FW)
msg-once-test: $(BUILD)/msg_once_test
	./$(BUILD)/msg_once_test app/ui

# installer .pkg: plugin AU + VST3 (+ app se costruita)
pkg: plugins
	installer/build-pkg.sh

# ---------- PRECISION Suite (docs/beta/SUITE.md): ogni modulo, il Meter e i visualizzatori come plugin separati.
# Stesso codice della madre: cambiano solo Edition.cpp (-DPRECISION_EDITION=<chiave>), i nomi delle classi
# Objective-C (finestra, vista AU) e l'Info.plist generato dalla tabella delle edizioni (build/suite-info).
#   make suite          build/plugins/suite/PRECISION <Nome>.component e .vst3 (tutte le edizioni)
#   make suite-test     prove della Suite (render = motore, latenza, parametri, stato) sui bundle compilati
SUITE_OUT  := $(PLUG_OUT)/suite
SUITE_OBJ  := $(PLUG_OBJ)/suite
SUITE_KEYS := input mseq eq passiveeq deesser dynamics colourcomp transient saturator stereo clipper gluecomp limiter \
              meter spectrum spectrogram sonogram waveform loudness stereoscope
SUITE_RES  := LICENSE.txt
.PHONY: suite suite-test
.SECONDARY:

$(BUILD)/suite-info: tools/suite-info.cpp plugin/core/Edition.cpp plugin/core/Edition.h engine/src/Params.cpp $(ENGINE_HDR) | $(BUILD)
	$(CXX) $(CXXFLAGS) -o $@ tools/suite-info.cpp plugin/core/Edition.cpp engine/src/Params.cpp

$(SUITE_OBJ)/%/edition.o: plugin/core/Edition.cpp plugin/core/Edition.h $(ENGINE_HDR)
	@mkdir -p "$(dir $@)"
	$(PLUG_CXX) -Wall -Wextra -DPRECISION_EDITION=$* -c plugin/core/Edition.cpp -o "$@"
$(SUITE_OBJ)/%/ui-au.o: plugin/ui/WebEditor.mm $(CORE_HDR)
	@mkdir -p "$(dir $@)"
	$(PLUG_CXX) -fobjc-arc -Wall -DPRECISION_UI_SUFFIX=_AU_$* -c plugin/ui/WebEditor.mm -o "$@"
$(SUITE_OBJ)/%/ui-vst3.o: plugin/ui/WebEditor.mm $(CORE_HDR)
	@mkdir -p "$(dir $@)"
	$(PLUG_CXX) -fobjc-arc -Wall -DPRECISION_UI_SUFFIX=_VST3_$* -c plugin/ui/WebEditor.mm -o "$@"
$(SUITE_OBJ)/%/auview.o: plugin/au/PrecisionAUView.mm plugin/au/PrecisionAU.h $(CORE_HDR)
	@mkdir -p "$(dir $@)"
	$(PLUG_CXX) -fobjc-arc -Wall -DPRECISION_AU_VIEW_SUFFIX=_$* -c plugin/au/PrecisionAUView.mm -o "$@"

# risorse di un'edizione: interfaccia e licenza (niente modelli: la Suite non ha l'assistente)
define suite_bundle
	name="$$($(BUILD)/suite-info bundle $(1))" && B="$(SUITE_OUT)/$$name.$(2)" && rm -rf "$$B" && \
	mkdir -p "$$B/Contents/MacOS" "$$B/Contents/Resources/ui" && \
	$(BUILD)/suite-info plist-$(3) $(1) > "$$B/Contents/Info.plist" && printf 'BNDL????' > "$$B/Contents/PkgInfo" && \
	cp $(UI_FILES) "$$B/Contents/Resources/ui/" && cp LICENSE.txt "$$B/Contents/Resources/LICENSE.txt" && \
	if [ "$(3)" = vst3 ]; then cp $(VST3SDK)/LICENSE.txt "$$B/Contents/Resources/LICENSE-VST3SDK.txt"; fi && \
	$(PLUG_CXX) -bundle -o "$$B/Contents/MacOS/$$name" $(4) $(PLUG_FW) -exported_symbols_list $(5) && \
	codesign --force --sign - "$$B"
endef

$(SUITE_OUT)/.%-au.stamp: $(SUITE_OBJ)/%/edition.o $(SUITE_OBJ)/%/ui-au.o $(SUITE_OBJ)/%/auview.o $(AU_SHARED) $(BUILD)/suite-info $(UI_FILES) LICENSE.txt
	@mkdir -p "$(SUITE_OUT)"
	$(call suite_bundle,$*,component,au,$(AU_SHARED) $(SUITE_OBJ)/$*/edition.o $(SUITE_OBJ)/$*/ui-au.o $(SUITE_OBJ)/$*/auview.o,plugin/au/exports.txt)
	touch "$@"
$(SUITE_OUT)/.%-vst3.stamp: $(SUITE_OBJ)/%/edition.o $(SUITE_OBJ)/%/ui-vst3.o $(VST_SHARED) $(BUILD)/suite-info $(UI_FILES) LICENSE.txt
	@mkdir -p "$(SUITE_OUT)"
	$(call suite_bundle,$*,vst3,vst3,$(VST_SHARED) $(SUITE_OBJ)/$*/edition.o $(SUITE_OBJ)/$*/ui-vst3.o,$(VST3SDK)/public.sdk/source/main/macexport.exp)
	touch "$@"

suite: $(foreach k,$(SUITE_KEYS),$(SUITE_OUT)/.$(k)-au.stamp $(SUITE_OUT)/.$(k)-vst3.stamp)

$(BUILD)/suite_test: tests/suite_test.cpp $(CORE_SRC) $(CORE_HDR) $(ENGINE_SRC) $(ENGINE_HDR) | $(BUILD)
	$(CXX) $(CXXFLAGS) -I$(VST3SDK) -DRELEASE=1 -Wno-unknown-pragmas -o $@ tests/suite_test.cpp $(VST3_TEST_SRC) $(CORE_SRC) $(ENGINE_SRC) $(AUDIOFW) -lpthread
suite-test: $(BUILD)/suite_test suite
	./$(BUILD)/suite_test "$(SUITE_OUT)"
