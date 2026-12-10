// FCP PRECISION - prove dell'email obbligatoria (plugin): validazione, file condiviso account.json,
// corpo della richiesta, risposte del server, offline, audio in bypass senza email.
// Non chiama mai il server vero: cartella in $TMPDIR (FCP_PRECISION_DIR), FCP_REGISTER_URL verso una porta locale
// chiusa (trasporto vero di AccountNet.mm: deve fallire subito) e poi un trasporto finto che registra le richieste.
//   make account-test
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "../plugin/core/Account.h"
#include "../plugin/core/PluginCore.h"
#include "precision/Json.h"

using namespace precision;
namespace acc = precision::account;

static int failures = 0, checks = 0;
#define CHECK(cond, ...)                                          \
    do {                                                          \
        ++checks;                                                 \
        if (!(cond)) {                                            \
            ++failures;                                           \
            std::printf("  FALLITO %s:%d  ", __FILE__, __LINE__); \
            std::printf(__VA_ARGS__);                             \
            std::printf("\n");                                    \
        }                                                         \
    } while (0)

static std::string readAll(const std::string& p) {
    std::ifstream f(p);
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}
static void writeAll(const std::string& p, const std::string& t) { std::ofstream(p) << t; }

struct Fake {
    std::vector<std::string> urls, bodies;
    std::string reply = "{\"ok\":true}";
    bool online = true;
};
static Fake fake;

static void testValidation() {
    std::printf("Validazione\n");
    CHECK(acc::validEmail("mario.rossi@example.com"), "email normale");
    CHECK(acc::validEmail("a@b.co"), "email corta");
    CHECK(acc::validEmail("nome+tag@sub.dominio.it"), "sottodominio e +");
    const char* bad[] = {"", "mario", "mario@", "@example.com", "mario@example", "mario@.com", "mario@example.",
                         "ma rio@example.com", "mario@@example.com", "mario@exa@mple.com", "mario@example.com\n"};
    for (const char* b : bad) CHECK(!acc::validEmail(b), "accettata: '%s'", b);
    CHECK(acc::normalize("  Mario.Rossi@Example.COM \n") == "mario.rossi@example.com", "normalizzazione: %s",
          acc::normalize("  Mario.Rossi@Example.COM \n").c_str());
    std::string id = acc::newDeviceId();
    bool okId = id.size() == 8 && std::all_of(id.begin(), id.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'); });
    CHECK(okId, "id dell'installazione: %s", id.c_str());
    CHECK(acc::newDeviceId() != id, "id ripetuto");
    std::string os = acc::osTag();
    CHECK(os == "mac_arm64" || os == "mac_x64" || os == "win" || os == "linux", "os: %s", os.c_str());
}

static void testBodyAndReply() {
    std::printf("Corpo della richiesta e risposte\n");
    std::string b = acc::registerBody("a@b.co", "ab12cd34", "1.1.0 (AU)", "mac_arm64", "it");
    JsonValue v;
    std::string err;
    CHECK(JsonValue::parse(b, v, err), "corpo non JSON: %s", err.c_str());
    CHECK(v.string("action") == "register" && v.string("product") == "precision", "action/product: %s", b.c_str());
    CHECK(v.string("email") == "a@b.co" && v.string("device") == "ab12cd34", "email/device: %s", b.c_str());
    CHECK(v.string("version") == "1.1.0 (AU)" && v.string("os") == "mac_arm64" && v.string("lang") == "it", "version/os/lang: %s", b.c_str());
    CHECK(v.obj.size() == 7, "campi in piu' o in meno (%zu): nessun altro dato personale", v.obj.size());
    JsonValue q;  // JsonValue nuovo: parse aggiunge ai campi gia' presenti
    CHECK(JsonValue::parse(acc::registerBody("x\"y@b.co", "d", "v", "o", "fr"), q, err) && q.string("lang") == "en" && q.string("email") == "x\"y@b.co",
          "virgolette nell'email o lingua sconosciuta");
    CHECK(acc::parseReply("{\"ok\":true}") == acc::Reply::Ok, "ok:true");
    CHECK(acc::parseReply("{\"ok\":false,\"error\":\"invalid_email\"}") == acc::Reply::InvalidEmail, "invalid_email");
    CHECK(acc::parseReply("{\"ok\":false,\"error\":\"other\"}") == acc::Reply::Failed, "altro errore");
    CHECK(acc::parseReply("<html>quota</html>") == acc::Reply::Failed, "risposta non JSON");
    CHECK(acc::parseReply("") == acc::Reply::Failed, "risposta vuota");
    CHECK(acc::registerUrl() == std::string(std::getenv("FCP_REGISTER_URL")), "FCP_REGISTER_URL ignorata: %s", acc::registerUrl().c_str());
}

static void testRealTransportOffline() {
    std::printf("Trasporto vero (NSURLSession) verso una porta locale chiusa: offline\n");
    auto t0 = std::chrono::steady_clock::now();
    acc::Reply r = acc::submit("Offline@Example.com", "1.1.0 (TEST)", "en", 3);
    double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    CHECK(r == acc::Reply::Failed, "offline: risposta %d", int(r));
    CHECK(s < 5, "offline: attesa troppo lunga (%.1f s)", s);
    acc::Data d = acc::load();
    CHECK(d.email == "offline@example.com" && !d.registered, "offline: email non accettata (%s, %d)", d.email.c_str(), d.registered);
    CHECK(acc::unlocked(), "offline: software ancora bloccato");
    std::remove(acc::filePath().c_str());
    acc::refresh();
}

static void testSharedFileAndServer() {
    std::printf("File condiviso e server (trasporto finto)\n");
    acc::setTransport([](const std::string& url, const std::string& body, double, std::string& reply) {
        fake.urls.push_back(url);
        fake.bodies.push_back(body);
        if (!fake.online) return false;
        reply = fake.reply;
        return true;
    });
    std::remove(acc::filePath().c_str());
    acc::refresh();
    CHECK(!acc::unlocked(), "senza file: sbloccato");

    // email non valida: niente rete, niente file
    CHECK(acc::submit("non-una-email", "1.1.0 (AU)", "en") == acc::Reply::InvalidEmail, "email non valida accettata");
    CHECK(fake.bodies.empty(), "richiesta inviata per un'email non valida");
    CHECK(readAll(acc::filePath()).empty(), "file scritto per un'email non valida");

    // server: invalid_email -> rifiutata e non salvata
    fake.reply = "{\"ok\":false,\"error\":\"invalid_email\"}";
    CHECK(acc::submit("finta@example.com", "1.1.0 (AU)", "en") == acc::Reply::InvalidEmail, "invalid_email del server ignorato");
    CHECK(acc::load().email.empty() && !acc::unlocked(), "email rifiutata dal server salvata");

    // server ok -> salvata, registrata, sbloccato
    fake.reply = "{\"ok\":true}";
    size_t n0 = fake.bodies.size();
    CHECK(acc::submit(" Utente@Example.com ", "1.1.0 (VST3)", "it") == acc::Reply::Ok, "registrazione non riuscita");
    CHECK(fake.bodies.size() == n0 + 1, "nessuna richiesta");
    CHECK(fake.urls.back() == std::getenv("FCP_REGISTER_URL"), "URL: %s", fake.urls.back().c_str());
    JsonValue v;
    std::string err;
    CHECK(JsonValue::parse(fake.bodies.back(), v, err), "corpo inviato non JSON");
    acc::Data d = acc::load();
    CHECK(d.email == "utente@example.com" && d.registered, "file: %s", readAll(acc::filePath()).c_str());
    CHECK(v.string("email") == "utente@example.com" && v.string("device") == d.device && v.string("lang") == "it" &&
              v.string("version") == "1.1.0 (VST3)" && v.string("os") == acc::osTag(),
          "corpo inviato: %s", fake.bodies.back().c_str());
    CHECK(acc::unlocked(), "non sbloccato dopo la registrazione");

    // il file e' quello che scrive anche l'app (stessi campi): letto da una nuova "sessione"
    writeAll(acc::filePath(), "{\n \"email\": \"App@Example.com\",\n \"device\": \"zz99yy88\",\n \"registered\": false\n}");
    acc::refresh();
    d = acc::load();
    CHECK(acc::unlocked() && d.email == "app@example.com" && d.device == "zz99yy88", "file dell'app non letto");

    // all'avvio (prossima sessione): registrazione dell'email salvata, lingua da prefs.json
    writeAll(acc::dir() + "/prefs.json", "{\"lang\":\"it\",\"guideDone\":true}");
    CHECK(acc::registerSaved("1.1.0 (AU)", 2) == acc::Reply::Ok, "registrazione all'avvio");
    JsonValue v2;
    CHECK(JsonValue::parse(fake.bodies.back(), v2, err) && v2.string("email") == "app@example.com" && v2.string("device") == "zz99yy88" &&
              v2.string("lang") == "it",
          "corpo all'avvio: %s", fake.bodies.back().c_str());
    CHECK(acc::load().registered, "registered non aggiornato");

    // offline all'avvio: resta sbloccato, si ritenta la volta dopo
    fake.online = false;
    acc::Data off = acc::load();
    off.registered = false;
    acc::save(off);
    CHECK(acc::registerSaved("1.1.0 (AU)", 2) == acc::Reply::Failed, "offline all'avvio");
    CHECK(acc::unlocked() && acc::load().email == "app@example.com" && !acc::load().registered, "offline all'avvio: email persa");
    fake.online = true;

    // il server non accetta piu' l'email salvata: tolta, bloccato
    fake.reply = "{\"ok\":false,\"error\":\"invalid_email\"}";
    CHECK(acc::registerSaved("1.1.0 (AU)", 2) == acc::Reply::InvalidEmail, "invalid_email all'avvio");
    CHECK(!acc::unlocked() && acc::load().email.empty() && acc::load().device == "zz99yy88", "invalid_email all'avvio: stato %s",
          readAll(acc::filePath()).c_str());
    fake.reply = "{\"ok\":true}";

    // file rovinato: nessuna email, nessun crash
    writeAll(acc::filePath(), "{non json");
    acc::refresh();
    CHECK(!acc::unlocked() && acc::load().email.empty(), "file rovinato");
}

// Senza email l'audio esce uguale all'ingresso (ritardato della latenza); con l'email viene elaborato.
static void testAudioLocked() {
    std::printf("Audio senza email (bypass) e con email\n");
    std::remove(acc::filePath().c_str());
    const double fs = 48000;
    const size_t n = size_t(fs * 2);
    std::vector<float> l(n), r(n), ol(n), orr(n);
    for (size_t i = 0; i < n; ++i) {
        l[i] = float(0.5 * std::sin(2 * 3.14159265 * 100 * double(i) / fs));
        r[i] = float(0.5 * std::sin(2 * 3.14159265 * 150 * double(i) / fs));
    }
    auto run = [&](PluginCore& c) {
        c.prepare(fs, 512);
        for (size_t p = 0; p < n; p += 512) {
            int k = int(std::min(n - p, size_t(512)));
            c.process(l.data() + p, r.data() + p, ol.data() + p, orr.data() + p, k);
        }
    };
    auto diff = [&](int lat) {
        double m = 0;
        for (size_t i = size_t(fs / 2); i < n; ++i) m = std::max(m, double(std::fabs(ol[i] - l[i - size_t(lat)])));
        return m;
    };
    {
        PluginCore c("TEST");
        CHECK(!acc::unlocked(), "nucleo sbloccato senza email");
        size_t gi = 0;
        for (; gi < PluginCore::paramCount(); ++gi)
            if (std::string(PluginCore::paramInfo(gi).id) == "gain") break;
        c.setParamFromHost(gi, 12);  // con l'elaborazione l'uscita cambierebbe di molto
        run(c);
        CHECK(diff(c.latencySamples()) < 1e-6, "senza email l'audio e' stato elaborato (differenza %.3g)", diff(c.latencySamples()));
        std::vector<std::string> errs;
        c.attachUi([&](const std::string& s) {
            if (s.find("\"error\"") != std::string::npos) errs.push_back(s);
        });
        c.handle("{\"cmd\":\"learn\",\"on\":true}");
        c.handle("{\"cmd\":\"auto\"}");
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        c.detachUi();
        CHECK(errs.size() >= 2, "comandi accettati senza email (%zu errori)", errs.size());
    }
    // email inserita (es. nell'app) mentre la DAW e' aperta: la nuova istanza la vede
    CHECK(acc::submit("utente@example.com", "1.1.0 (TEST)", "en") == acc::Reply::Ok, "submit");
    {
        PluginCore c("TEST");
        size_t gi = 0;
        for (; gi < PluginCore::paramCount(); ++gi)
            if (std::string(PluginCore::paramInfo(gi).id) == "gain") break;
        c.setParamFromHost(gi, 12);
        run(c);
        CHECK(diff(c.latencySamples()) > 0.05, "con l'email l'audio non e' elaborato (differenza %.3g)", diff(c.latencySamples()));
    }
}

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    const char* tmp = std::getenv("TMPDIR");
    std::string base = std::string(tmp && *tmp ? tmp : "/tmp") + "/precision-account-XXXXXX";
    std::vector<char> b(base.begin(), base.end());
    b.push_back(0);
    if (!mkdtemp(b.data())) { std::printf("mkdtemp fallito\n"); return 1; }
    std::string dir = std::string(b.data()) + "/FCP PRECISION";  // la cartella la crea il codice
    setenv("FCP_PRECISION_DIR", dir.c_str(), 1);
    setenv("FCP_REGISTER_URL", "http://127.0.0.1:9/exec", 1);  // porta "discard": nessun server
    std::printf("cartella di prova: %s\n", dir.c_str());

    testValidation();
    testBodyAndReply();
    testRealTransportOffline();
    testSharedFileAndServer();
    testAudioLocked();
    std::printf("\n%s: %d prove, %d fallite\n", failures ? "FALLITO" : "PASS", checks, failures);
    return failures ? 1 : 0;
}
