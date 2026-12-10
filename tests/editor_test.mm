// FCP PRECISION - prova della finestra del plugin: carica l'interfaccia nella WKWebView, collegata a un nucleo vero,
// e controlla dalla pagina che il ponte funzioni (hello, tabella dei parametri, modalità plugin, comandi).
#import <Cocoa/Cocoa.h>
#import <WebKit/WebKit.h>
#include <cstdio>
#include "../plugin/core/PluginCore.h"
#include "../plugin/ui/WebEditor.h"

int main(int argc, char** argv) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        precision::PluginCore core("TEST");
        core.prepare(48000, 512);
        int uiParams = 0;
        core.onParamFromUi = [&](size_t, double) { ++uiParams; };
        const char* ui = argc > 1 ? argv[1] : "app/ui";
        NSView* v = (__bridge_transfer NSView*)precisionCreateEditor(&core, ui, 1180, 760);
        NSWindow* w = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 1180, 760) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
        [w setContentView:v];
        WKWebView* web = nil;
        for (NSView* s in v.subviews) if ([s isKindOfClass:[WKWebView class]]) web = (WKWebView*)s;
        __block NSString* result = nil;
        NSDate* until = [NSDate dateWithTimeIntervalSinceNow:15];
        while (!result && [until timeIntervalSinceNow] > 0) {
            [[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.3]];
            [web evaluateJavaScript:@"(window.__precision && document.querySelectorAll('.knob').length > 10) ? [document.body.className, document.querySelectorAll('.knob').length, document.getElementById('pDev').textContent, getComputedStyle(document.getElementById('btnLearn')).display].join(' | ') : null"
                  completionHandler:^(id r, NSError* e) { if ([r isKindOfClass:[NSString class]]) result = r; }];
        }
        std::printf("pagina: %s\n", result ? result.UTF8String : "(nessuna risposta)");
        bool ok = result && [result containsString:@"plugin"] && [result containsString:@"TEST"];
        // un cambio dalla pagina deve arrivare al nucleo e all'host
        [web evaluateJavaScript:@"window.__precision.setParam('gain', 4.5)" completionHandler:nil];
        [[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.6]];
        size_t gi = 0;
        for (size_t i = 0; i < precision::PluginCore::paramCount(); ++i) if (std::string(precision::PluginCore::paramInfo(i).id) == "gain") gi = i;
        std::printf("gain nel nucleo: %.2f, avvisi all'host: %d\n", core.param(gi), uiParams);
        ok = ok && std::fabs(core.param(gi) - 4.5) < 1e-6 && uiParams >= 1;
        // un cambio dall'host deve arrivare alla pagina
        core.setParamFromHost(gi, -2);
        __block NSString* g2 = nil;
        until = [NSDate dateWithTimeIntervalSinceNow:3];
        while (!g2 && [until timeIntervalSinceNow] > 0) {
            [[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.2]];
            [web evaluateJavaScript:@"String(window.__precision.summary().params.gain)" completionHandler:^(id r, NSError*) { if ([r isEqual:@"-2"]) g2 = r; }];
        }
        std::printf("gain nella pagina dopo il cambio dell'host: %s\n", g2 ? g2.UTF8String : "(non arrivato)");
        ok = ok && g2;
        precisionReleaseEditor((__bridge_retained void*)v);
        std::printf("%s\n", ok ? "PASS" : "FALLITO");
        return ok ? 0 : 1;
    }
}
