// FCP PRECISION - prova dei messaggi delle novita': escono solo nella prima istanza aperta nella DAW.
// Tre finestre del plugin nello stesso processo: le prime due insieme (come un progetto riaperto),
// la terza dopo. I messaggi escono solo nella prima; la seconda e la terza non mostrano niente.
// Serve una sessione grafica: da lanciare dal Terminale (make msg-once-test).
#import <Cocoa/Cocoa.h>
#import <WebKit/WebKit.h>
#include <cstdio>
#include <cstdlib>
#include <string>
#include "../plugin/core/PluginCore.h"
#include "../plugin/ui/WebEditor.h"

// messaggi finti al posto del file sul sito, e niente finestre (email, sostegno, guida) davanti ai messaggi
static NSString* const kMock =
    @"(() => { if (!window.precision) return false;"
     " window.precision.messagesText = () => Promise.resolve(JSON.stringify({ messages: ["
     "  { id: 'prova-1', products: ['precision'], title: 'Uno', text: 'primo' },"
     "  { id: 'prova-2', products: ['precision'], title: 'Due', text: 'secondo' } ] }));"
     " if (!window.__pulizia) window.__pulizia = setInterval(() =>"
     "  document.querySelectorAll('.ovl.nag:not(.fcpmsg),.ovl.email,.ovl.guide,.ovl.about').forEach(o => o.remove()), 200);"
     " return true; })()";

struct Inst { precision::PluginCore* core; NSView* view; NSWindow* win; WKWebView* web; };

static void pump(double s) { [[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:s]]; }

static Inst open(const char* ui) {
    Inst i;
    i.core = new precision::PluginCore("TEST");
    i.core->prepare(48000, 512);
    i.view = (__bridge_transfer NSView*)precisionCreateEditor(i.core, ui, 1180, 760);
    i.win = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 1180, 760) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
    [i.win setContentView:i.view];
    i.web = nil;
    for (NSView* s in i.view.subviews) if ([s isKindOfClass:[WKWebView class]]) i.web = (WKWebView*)s;
    return i;
}

// il finto va messo prima che parta la lettura dei messaggi (6 secondi dopo l'apertura)
static bool mock(Inst& i) {
    __block bool done = false;
    NSDate* until = [NSDate dateWithTimeIntervalSinceNow:5];
    while (!done && [until timeIntervalSinceNow] > 0) {
        pump(0.1);
        [i.web evaluateJavaScript:kMock completionHandler:^(id r, NSError*) { if ([r isEqual:@YES]) done = true; }];
    }
    return done;
}

static std::string eval(Inst& i, NSString* js) {
    __block NSString* out = nil;
    __block bool back = false;
    [i.web evaluateJavaScript:js completionHandler:^(id r, NSError*) { out = [r description]; back = true; }];
    NSDate* until = [NSDate dateWithTimeIntervalSinceNow:3];
    while (!back && [until timeIntervalSinceNow] > 0) pump(0.05);
    return out ? out.UTF8String : "";
}

static NSString* const kShown = @"[...document.querySelectorAll('.fcpmsg h2')].map(h => h.textContent).join(',') || '-'";

int main(int argc, char** argv) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        const char* ui = argc > 1 ? argv[1] : "app/ui";
        // cartella vuota per msgseen.json, cosi' la prova non tocca i file veri
        std::string dir = std::string(std::getenv("TMPDIR") ? std::getenv("TMPDIR") : "/tmp") + "/precision-msg-test-" + std::to_string(getpid());
        setenv("FCP_PRECISION_DIR", dir.c_str(), 1);
        unsetenv("FCP_NOMSG");

        Inst a = open(ui), b = open(ui);
        bool ok = mock(a) && mock(b);
        if (!ok) std::printf("finto non messo\n");
        pump(9);
        std::string sa = eval(a, kShown), sb = eval(b, kShown);
        std::printf("prima istanza: %s | seconda istanza (aperta insieme): %s\n", sa.c_str(), sb.c_str());
        ok = ok && sa == "Uno" && sb == "-";

        // OK sul primo messaggio: nella prima istanza arriva il secondo
        eval(a, @"document.querySelector('.fcpmsg [data-k=ok]').click(), 1");
        pump(1.2);
        std::string sa2 = eval(a, kShown);
        std::printf("prima istanza dopo OK: %s\n", sa2.c_str());
        ok = ok && sa2 == "Due";

        // il file dei visti c'e' gia' con tutti e due, anche se il secondo non e' ancora stato chiuso
        NSString* seen = [NSString stringWithContentsOfFile:[NSString stringWithFormat:@"%s/msgseen.json", dir.c_str()] encoding:NSUTF8StringEncoding error:nil];
        std::printf("msgseen.json: %s\n", seen ? seen.UTF8String : "(manca)");
        ok = ok && seen && [seen containsString:@"prova-1"] && [seen containsString:@"prova-2"];

        // terza istanza aperta dopo: niente
        Inst c = open(ui);
        ok = mock(c) && ok;
        pump(9);
        std::string sc = eval(c, kShown);
        std::printf("terza istanza (aperta dopo): %s\n", sc.c_str());
        ok = ok && sc == "-";

        for (Inst* i : { &a, &b, &c }) precisionReleaseEditor((__bridge_retained void*)i->view);
        [[NSFileManager defaultManager] removeItemAtPath:[NSString stringWithUTF8String:dir.c_str()] error:nil];
        std::printf("%s\n", ok ? "PASS" : "FALLITO");
        return ok ? 0 : 1;
    }
}
