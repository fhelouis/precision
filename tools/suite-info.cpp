// FCP PRECISION Suite - legge la tabella delle edizioni (plugin/core/Edition.cpp) per la compilazione e gli script:
// una sola fonte per nomi, subtype AU, FUID VST3 e bundle id (docs/beta/SUITE.md).
//   suite-info keys                 chiavi delle edizioni della Suite, una per riga
//   suite-info bundle <chiave>      nome del bundle (senza estensione)
//   suite-info plist-au <chiave>    Info.plist del .component
//   suite-info plist-vst3 <chiave>  Info.plist del .vst3
//   suite-info table                tabella delle identita' (markdown, per SUITE.md)
#include <cstdio>
#include <cstring>
#include <string>

#include "../plugin/core/Edition.h"
#include "precision/Params.h"

using namespace precision;

static std::string xml(const char* s) {
    std::string o;
    for (; *s; ++s) {
        if (*s == '&') o += "&amp;";
        else if (*s == '<') o += "&lt;";
        else if (*s == '>') o += "&gt;";
        else o += *s;
    }
    return o;
}

static void plist(const EditionInfo& e, bool au) {
    std::printf(
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
        "<plist version=\"1.0\">\n<dict>\n"
        "\t<key>CFBundleDevelopmentRegion</key><string>it</string>\n"
        "\t<key>CFBundleExecutable</key><string>%s</string>\n"
        "\t<key>CFBundleIdentifier</key><string>%s</string>\n"
        "\t<key>CFBundleName</key><string>%s</string>\n"
        "\t<key>CFBundleInfoDictionaryVersion</key><string>6.0</string>\n"
        "\t<key>CFBundlePackageType</key><string>BNDL</string>\n"
        "\t<key>CFBundleSignature</key><string>\?\?\?\?</string>\n"
        "\t<key>CFBundleShortVersionString</key><string>1.6.2</string>\n"
        "\t<key>CFBundleVersion</key><string>1.6.2</string>\n"
        "\t<key>LSMinimumSystemVersion</key><string>11.0</string>\n"
        "\t<key>NSHumanReadableCopyright</key><string>FCP Plugins · Feliciano Chiriaco</string>\n",
        xml(e.bundle).c_str(), editionBundleId(e, au ? "au" : "vst3").c_str(), xml(e.bundle).c_str());
    if (au) {
        std::printf(
            "\t<key>AudioComponents</key>\n\t<array>\n\t\t<dict>\n"
            "\t\t\t<key>type</key><string>aufx</string>\n"
            "\t\t\t<key>subtype</key><string>%s</string>\n"
            "\t\t\t<key>manufacturer</key><string>Fcpl</string>\n"
            "\t\t\t<key>name</key><string>FCP Plugins: %s</string>\n"
            "\t\t\t<key>description</key><string>%s</string>\n"
            "\t\t\t<key>version</key><integer>67074</integer>\n"
            "\t\t\t<key>factoryFunction</key><string>PrecisionAUFactory</string>\n"
            "\t\t\t<key>sandboxSafe</key><true/>\n"
            "\t\t\t<key>tags</key><array><string>Effects</string>%s</array>\n"
            "\t\t</dict>\n\t</array>\n",
            e.auSubtype, xml(e.name).c_str(), xml(e.description).c_str(),
            std::strcmp(e.auTag, "Effects") ? (std::string("<string>") + e.auTag + "</string>").c_str() : "");
    }
    std::printf("</dict>\n</plist>\n");
}

int main(int argc, char** argv) {
    size_t n = 0;
    const EditionInfo* t = editionTable(n);
    const std::string cmd = argc > 1 ? argv[1] : "";
    if (cmd == "keys") {
        for (size_t i = 0; i < n; ++i) if (!isMother(t[i])) std::printf("%s\n", t[i].key);
        return 0;
    }
    if (cmd == "table") {
        std::printf("| Chiave | Nome | Bundle | AU subtype | FUID VST3 | Bundle id AU / VST3 |\n|---|---|---|---|---|---|\n");
        for (size_t i = 0; i < n; ++i) {
            const EditionInfo& e = t[i];
            std::printf("| %s | %s | %s | `%s` | `%08X-%08X-%08X-%08X` | `%s` / `%s` |\n", isMother(e) ? "(madre)" : e.key, e.name, e.bundle,
                        e.auSubtype, e.fuid[0], e.fuid[1], e.fuid[2], e.fuid[3], editionBundleId(e, "au").c_str(), editionBundleId(e, "vst3").c_str());
        }
        return 0;
    }
    if (cmd == "json") {  // per le prove dell'interfaccia (tests/suite-ui.js): edizioni e parametri esposti
        size_t np = 0;
        const ParamInfo* pt = paramTable(np);
        std::printf("[");
        for (size_t i = 1; i < n; ++i) {
            const EditionInfo& e = t[i];
            std::printf("%s\n{\"key\":\"%s\",\"name\":\"%s\",\"kind\":\"%s\",\"ui\":\"%s\",\"onParam\":\"%s\",\"params\":[", i > 1 ? "," : "", e.key, e.name,
                        editionKindKey(e.kind), e.ui, e.onParam ? e.onParam : "");
            bool first = true;
            for (size_t k : editionParamIndices(e)) { std::printf("%s\"%s\"", first ? "" : ",", pt[k].id); first = false; }
            std::printf("]}");
        }
        std::printf("\n]\n");
        return 0;
    }
    if (argc < 3) { std::fprintf(stderr, "uso: suite-info keys|table|json|bundle|plist-au|plist-vst3 <chiave>\n"); return 2; }
    const EditionInfo* e = findEdition(argv[2]);
    if (!e || isMother(*e)) { std::fprintf(stderr, "edizione sconosciuta: %s\n", argv[2]); return 1; }
    if (cmd == "bundle") std::printf("%s\n", e->bundle);
    else if (cmd == "plist-au") plist(*e, true);
    else if (cmd == "plist-vst3") plist(*e, false);
    else { std::fprintf(stderr, "comando sconosciuto: %s\n", cmd.c_str()); return 2; }
    return 0;
}
