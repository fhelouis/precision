// FCP PRECISION - finestra del plugin (WKWebView). Compilato con ARC.
// I nomi delle classi Objective-C finiscono con PRECISION_UI_SUFFIX (AU / VST3): due formati dello stesso
// plugin caricati nella stessa DAW non devono avere classi con lo stesso nome.
#import <Cocoa/Cocoa.h>
#import <WebKit/WebKit.h>
#include <dlfcn.h>

#include <memory>
#include <string>

#include "WebEditor.h"
#include "../core/Account.h"
#include "../core/PluginCore.h"

#ifndef PRECISION_UI_SUFFIX
#define PRECISION_UI_SUFFIX _Dev
#endif
#define PREC_CAT2(a, b) a##b
#define PREC_CAT(a, b) PREC_CAT2(a, b)
#define PREC_CLASS(n) PREC_CAT(n, PRECISION_UI_SUFFIX)

#define SchemeHandler PREC_CLASS(FCPPrecisionScheme)
#define Bridge PREC_CLASS(FCPPrecisionBridge)
#define EditorView PREC_CLASS(FCPPrecisionEditorView)
#define WebView PREC_CLASS(FCPPrecisionWebView)

using precision::PluginCore;

// Server delle licenze dell'ecosistema FCP (Google Apps Script, sola lettura con action "status").
static NSString* const kLicenseUrl =
    @"https://script.google.com/macros/s/AKfycbzcNs9qtD67_cmCjNOPdhsZIZLbBZHByu_RTJFM9QLEScBsRMWdf1kpXIr1FefgTRA/exec";
// La finestra di sostegno compare una volta per sessione della DAW (per processo), alla prima apertura del plugin.
static bool gNagShown = false;
// Messaggi di Feliciano agli utenti (stesso file di VIXER e FCP Factory, sola lettura, nessun dato inviato).
static NSString* const kMessagesUrl = @"https://felicianochiriaco.it/factory/messages.json";
// Messaggi gia' mostrati in questo processo della DAW: escono solo nella prima istanza che li apre.
static NSMutableSet<NSString*>* gMsgClaimed = nil;

// File condivisi da app e plugin: ~/Library/Application Support/FCP PRECISION/<nome>.json
static NSString* storePath(NSString* name) {
    if (![name isEqualToString:@"prefs"] && ![name isEqualToString:@"license"] && ![name isEqualToString:@"presets"] &&
        ![name isEqualToString:@"msgseen"]) return nil;
    // stessa cartella di account.json (FCP_PRECISION_DIR nelle prove)
    NSString* dir = [NSString stringWithUTF8String:precision::account::dir().c_str()];
    if (!dir.length) return nil;
    [[NSFileManager defaultManager] createDirectoryAtPath:dir withIntermediateDirectories:YES attributes:nil error:nil];
    return [dir stringByAppendingPathComponent:[name stringByAppendingString:@".json"]];
}
using Link = std::shared_ptr<PluginCore::UiLink>;

// Ponte JavaScript: stessa forma di window.precision dell'app Electron (preload.js), piu' plugin: true.
static NSString* const kBridgeJs =
    @"(() => {\n"
     "  const h = window.webkit.messageHandlers.precision;\n"
     "  const ls = [];\n"
     "  window.__pe = ev => { for (const f of ls) { try { f(ev); } catch (e) { console.error(e); } } };\n"
     "  const call = (kind, data) => h.postMessage({ kind, data: data == null ? '' : data });\n"
     "  window.precision = {\n"
     "    plugin: true,\n"
     "    send: cmd => call('send', JSON.stringify(cmd)),\n"
     "    open: what => call('open', what),\n"
     "    save: () => Promise.resolve(null),\n"
     "    loadSettings: () => call('loadSettings').then(s => { try { return s ? JSON.parse(s) : null; } catch (e) { return null; } }),\n"
     "    saveSettings: d => call('saveSettings', JSON.stringify(d)),\n"
     "    reveal: p => call('reveal', p),\n"
     "    info: () => call('version').then(v => ({ plugin: true, version: v })),\n"
     "    messagesText: () => call('messages'),\n"
     "    hostCan: () => call('hostFile', '?').then(v => v === '1'),\n"
     "    hostFile: () => call('hostFile', 'get'),\n"
     "    pathForFile: () => '',\n"
     "    onEvent: fn => { ls.push(fn); call('ready'); },\n"
     "    store: name => call('storeGet', name),\n"
     "    storeSet: (name, text) => call('storeSet', JSON.stringify({ name, text })),\n"
     "    licensePost: body => call('licensePost', JSON.stringify(body)),\n"
     "    openUrl: u => call('openUrl', u),\n"
     "    nagState: () => call('nagState').then(v => v === '1'),\n"
     "    nagDone: () => call('nagDone'),\n"
     "    msgClaim: ids => call('msgClaim', ids.join('\\n')).then(t => String(t || '').split('\\n').filter(Boolean)),\n"
     "    account: () => call('accountGet').then(t => { try { return JSON.parse(t); } catch (e) { return { email: '', valid: false }; } }),\n"
     "    setAccount: (email, lang) => call('accountSet', JSON.stringify({ email, lang })).then(t => { try { return JSON.parse(t); } catch (e) { return { ok: false, error: 'failed' }; } })\n"
     "  };\n"
     "})();\n";

// ---------- file dell'interfaccia serviti come precision://ui/...
@interface SchemeHandler : NSObject <WKURLSchemeHandler>
@property(nonatomic, copy) NSString* root;
@end

@implementation SchemeHandler
- (void)webView:(WKWebView*)webView startURLSchemeTask:(id<WKURLSchemeTask>)task {
    NSString* rel = task.request.URL.path;
    if (rel.length == 0 || [rel isEqualToString:@"/"]) rel = @"/index.html";
    NSData* data = nil;
    if (![rel containsString:@".."]) data = [NSData dataWithContentsOfFile:[self.root stringByAppendingString:rel]];
    if (!data) {
        [task didFailWithError:[NSError errorWithDomain:NSURLErrorDomain code:NSURLErrorFileDoesNotExist userInfo:nil]];
        return;
    }
    NSString* ext = rel.pathExtension.lowercaseString;
    NSString* mime = @"application/octet-stream";
    if ([ext isEqualToString:@"html"]) mime = @"text/html";
    else if ([ext isEqualToString:@"js"]) mime = @"text/javascript";
    else if ([ext isEqualToString:@"css"]) mime = @"text/css";
    else if ([ext isEqualToString:@"svg"]) mime = @"image/svg+xml";
    else if ([ext isEqualToString:@"png"]) mime = @"image/png";
    NSURLResponse* r = [[NSURLResponse alloc] initWithURL:task.request.URL MIMEType:mime
                                    expectedContentLength:(NSInteger)data.length textEncodingName:@"utf-8"];
    [task didReceiveResponse:r];
    [task didReceiveData:data];
    [task didFinish];
}
- (void)webView:(WKWebView*)webView stopURLSchemeTask:(id<WKURLSchemeTask>)task {}
@end

// ---------- messaggi dalla pagina
@interface Bridge : NSObject <WKScriptMessageHandlerWithReply> {
  @public
    Link link;
}
@property(nonatomic, weak) WKWebView* web;
@end

@implementation Bridge
- (void)userContentController:(WKUserContentController*)ucc
      didReceiveScriptMessage:(WKScriptMessage*)message
                 replyHandler:(void (^)(id _Nullable, NSString* _Nullable))reply {
    NSDictionary* body = [message.body isKindOfClass:[NSDictionary class]] ? message.body : @{};
    NSString* kind = [body[@"kind"] isKindOfClass:[NSString class]] ? body[@"kind"] : @"";
    NSString* data = [body[@"data"] isKindOfClass:[NSString class]] ? body[@"data"] : @"";
    std::string d = data.UTF8String ? data.UTF8String : "";

    if ([kind isEqualToString:@"open"]) {
        NSOpenPanel* panel = [NSOpenPanel openPanel];
        panel.canChooseDirectories = NO;
        panel.allowsMultipleSelection = NO;
        panel.allowedFileTypes = @[ @"wav", @"wave", @"aif", @"aiff", @"aifc", @"mp3", @"m4a", @"aac", @"mp4", @"flac", @"caf" ];
        panel.message = [data isEqualToString:@"reference"] ? @"Scegli un brano di riferimento" : @"Scegli il brano da analizzare";
        void (^done)(NSModalResponse) = ^(NSModalResponse res) {
            reply(res == NSModalResponseOK && panel.URL ? panel.URL.path : nil, nil);
        };
        NSWindow* w = self.web.window;
        if (w) [panel beginSheetModalForWindow:w completionHandler:done];
        else done([panel runModal]);
        return;
    }
    if ([kind isEqualToString:@"storeGet"]) {
        NSString* f = storePath(data);
        reply(f ? [NSString stringWithContentsOfFile:f encoding:NSUTF8StringEncoding error:nil] : nil, nil);
        return;
    }
    if ([kind isEqualToString:@"storeSet"]) {
        NSDictionary* o = [NSJSONSerialization JSONObjectWithData:[data dataUsingEncoding:NSUTF8StringEncoding] options:0 error:nil];
        NSString* f = [o isKindOfClass:[NSDictionary class]] && [o[@"name"] isKindOfClass:[NSString class]] ? storePath(o[@"name"]) : nil;
        if (f && [o[@"text"] isKindOfClass:[NSString class]])
            [(NSString*)o[@"text"] writeToFile:f atomically:YES encoding:NSUTF8StringEncoding error:nil];
        reply(nil, nil);
        return;
    }
    if ([kind isEqualToString:@"licensePost"]) {  // solo verso il server delle licenze, risposta come testo
        NSMutableURLRequest* rq = [NSMutableURLRequest requestWithURL:[NSURL URLWithString:kLicenseUrl]
                                                          cachePolicy:NSURLRequestReloadIgnoringLocalCacheData timeoutInterval:10];
        rq.HTTPMethod = @"POST";
        [rq setValue:@"text/plain;charset=utf-8" forHTTPHeaderField:@"Content-Type"];
        rq.HTTPBody = [data dataUsingEncoding:NSUTF8StringEncoding];
        [[[NSURLSession sharedSession] dataTaskWithRequest:rq completionHandler:^(NSData* body, NSURLResponse* r, NSError* e) {
            NSString* t = (!e && body) ? [[NSString alloc] initWithData:body encoding:NSUTF8StringEncoding] : nil;
            dispatch_async(dispatch_get_main_queue(), ^{ reply(t, nil); });
        }] resume];
        return;
    }
    if ([kind isEqualToString:@"openUrl"]) {  // solo indirizzi web (sito, PayPal per la donazione)
        NSURL* u = [NSURL URLWithString:data];
        if (u && [u.scheme isEqualToString:@"https"]) [[NSWorkspace sharedWorkspace] openURL:u];
        reply(nil, nil);
        return;
    }
    if ([kind isEqualToString:@"accountGet"]) {  // email obbligatoria: rilegge account.json (anche se inserita nell'app)
        precision::account::refresh();
        precision::account::Data a = precision::account::load();
        bool ok = precision::account::validEmail(a.email);
        std::string j = std::string("{\"email\":") + precision::JsonWriter::quote(ok ? a.email : std::string()) +
                        ",\"valid\":" + (ok ? "true" : "false") + "}";
        reply([NSString stringWithUTF8String:j.c_str()], nil);
        return;
    }
    if ([kind isEqualToString:@"accountSet"]) {  // controllo, invio al server (fuori dal thread principale), salvataggio
        NSDictionary* o = [NSJSONSerialization JSONObjectWithData:[data dataUsingEncoding:NSUTF8StringEncoding] options:0 error:nil];
        NSString* em = [o isKindOfClass:[NSDictionary class]] && [o[@"email"] isKindOfClass:[NSString class]] ? o[@"email"] : @"";
        NSString* lg = [o isKindOfClass:[NSDictionary class]] && [o[@"lang"] isKindOfClass:[NSString class]] ? o[@"lang"] : @"en";
        std::string email = em.UTF8String ? em.UTF8String : "", lang = [lg isEqualToString:@"it"] ? "it" : "en";
        std::string tag;
        {
            std::lock_guard<std::mutex> g(link->m);
            tag = link->core ? link->core->versionTag() : std::string("plugin");
        }
        dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
            precision::account::Reply r = precision::account::submit(email, tag, lang);
            NSString* t = r == precision::account::Reply::Ok ? @"{\"ok\":true}"
                        : r == precision::account::Reply::InvalidEmail ? @"{\"ok\":false,\"error\":\"invalid_email\"}"
                        : @"{\"ok\":true,\"offline\":true}";
            dispatch_async(dispatch_get_main_queue(), ^{ reply(t, nil); });
        });
        return;
    }
    if ([kind isEqualToString:@"messages"]) {  // solo il file dei messaggi sul sito, risposta come testo
        if (getenv("FCP_NOMSG")) { reply(nil, nil); return; }
        NSURLRequest* rq = [NSURLRequest requestWithURL:[NSURL URLWithString:kMessagesUrl]
                                            cachePolicy:NSURLRequestReloadIgnoringLocalCacheData timeoutInterval:6];
        [[[NSURLSession sharedSession] dataTaskWithRequest:rq completionHandler:^(NSData* body, NSURLResponse* r, NSError* e) {
            NSInteger code = [r isKindOfClass:[NSHTTPURLResponse class]] ? ((NSHTTPURLResponse*)r).statusCode : 0;
            NSString* t = (!e && body && code == 200) ? [[NSString alloc] initWithData:body encoding:NSUTF8StringEncoding] : nil;
            dispatch_async(dispatch_get_main_queue(), ^{ reply(t, nil); });
        }] resume];
        return;
    }
    if ([kind isEqualToString:@"hostFile"]) {  // "?" = l'host sa dare il file; altrimenti il percorso (vuoto se nessuno)
        std::string f;
        bool can = false;
        {
            std::lock_guard<std::mutex> g(link->m);
            can = link->core && link->core->hostAudioFile;
            if (can && ![data isEqualToString:@"?"]) f = link->core->hostAudioFile();
        }
        reply([data isEqualToString:@"?"] ? (can ? @"1" : @"0") : [NSString stringWithUTF8String:f.c_str()], nil);
        return;
    }
    if ([kind isEqualToString:@"version"]) {
        std::string v;
        {
            std::lock_guard<std::mutex> g(link->m);
            v = link->core ? link->core->versionTag() : std::string();
        }
        reply([NSString stringWithUTF8String:v.c_str()], nil);
        return;
    }
    if ([kind isEqualToString:@"nagState"]) { reply(gNagShown ? @"1" : @"0", nil); return; }
    if ([kind isEqualToString:@"nagDone"]) { gNagShown = true; reply(nil, nil); return; }
    if ([kind isEqualToString:@"msgClaim"]) {  // restituisce solo gli id non ancora presi da un'altra istanza
        if (!gMsgClaimed) gMsgClaimed = [NSMutableSet set];
        NSMutableArray* fresh = [NSMutableArray array];
        for (NSString* mid in [data componentsSeparatedByString:@"\n"])
            if (mid.length && ![gMsgClaimed containsObject:mid]) { [gMsgClaimed addObject:mid]; [fresh addObject:mid]; }
        reply([fresh componentsJoinedByString:@"\n"], nil);
        return;
    }
    if ([kind isEqualToString:@"reveal"]) {
        if (data.length) [[NSWorkspace sharedWorkspace] activateFileViewerSelectingURLs:@[ [NSURL fileURLWithPath:data] ]];
        reply(nil, nil);
        return;
    }

    std::lock_guard<std::mutex> g(link->m);
    PluginCore* core = link->core;
    if (!core) { reply(nil, nil); return; }
    if ([kind isEqualToString:@"ready"]) {
        __weak WKWebView* weakWeb = self.web;
        core->attachUi([weakWeb](const std::string& json) {
            // UTF-8 esplicito: stringWithFormat con %s userebbe la codifica di sistema (MacRoman) e rovinerebbe "·" e accenti
            NSString* body = [[NSString alloc] initWithBytes:json.data() length:json.size() encoding:NSUTF8StringEncoding];
            if (!body) return;
            NSString* js = [NSString stringWithFormat:@"window.__pe(%@)", body];
            dispatch_async(dispatch_get_main_queue(), ^{
                WKWebView* w = weakWeb;
                if (w) [w evaluateJavaScript:js completionHandler:nil];
            });
        });
        reply(nil, nil);
    } else if ([kind isEqualToString:@"send"]) {
        core->handle(d);
        reply(nil, nil);
    } else if ([kind isEqualToString:@"loadSettings"]) {
        std::string s = core->uiSettings();
        reply(s.empty() ? nil : [NSString stringWithUTF8String:s.c_str()], nil);
    } else if ([kind isEqualToString:@"saveSettings"]) {
        core->setUiSettings(d);
        reply(nil, nil);
    } else {
        reply(nil, nil);
    }
}
@end

// ---------- WKWebView che accetta il primo clic: nella finestra FX della DAW (non attiva) il primo clic
// altrimenti serve solo ad attivare la finestra e i pulsanti sembrano non rispondere.
@interface WebView : WKWebView
@end
@implementation WebView
- (BOOL)acceptsFirstMouse:(NSEvent*)event { return YES; }
// Trascina e rilascia dalla DAW o dal Finder: WKWebView non da' alla pagina il percorso del file, quindi il rilascio
// si gestisce qui e il percorso passa alla pagina (window.__dropPath).
static BOOL audioFile(NSString* p) {
    static NSSet* ext = [NSSet setWithArray:@[ @"wav", @"wave", @"aif", @"aiff", @"aifc", @"mp3", @"m4a", @"aac", @"mp4", @"flac", @"caf" ]];
    BOOL dir = NO;
    return p.length && [ext containsObject:p.pathExtension.lowercaseString] &&
           [[NSFileManager defaultManager] fileExistsAtPath:p isDirectory:&dir] && !dir;
}
static NSString* pathFromText(NSString* t) {  // percorso o file:// in un testo (alcune DAW trascinano solo testo)
    for (NSString* line in [t componentsSeparatedByCharactersInSet:[NSCharacterSet newlineCharacterSet]]) {
        NSString* l = [line stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceCharacterSet]];
        if ([l hasPrefix:@"file://"]) l = [NSURL URLWithString:l].path ?: @"";
        if (audioFile(l)) return l;
    }
    return nil;
}
static NSString* dropPath(id<NSDraggingInfo> info) {
    NSPasteboard* pb = [info draggingPasteboard];
    NSArray* urls = [pb readObjectsForClasses:@[ [NSURL class] ] options:@{NSPasteboardURLReadingFileURLsOnlyKey : @YES}];
    for (NSURL* u in urls) if (u.isFileURL && u.path.length) return u.path;
    id names = [pb propertyListForType:@"NSFilenamesPboardType"];  // DAW che usano ancora il tipo vecchio
    if ([names isKindOfClass:[NSArray class]]) for (id n in (NSArray*)names) if ([n isKindOfClass:[NSString class]] && [n length]) return n;
    for (NSPasteboardItem* it in pb.pasteboardItems)
        for (NSString* type in it.types) {
            NSString* t = [it stringForType:type];
            NSString* p = t.length && t.length < 4096 ? pathFromText(t) : nil;
            if (p) return p;
        }
    return nil;
}
// Registro dei trascinamenti (tipi offerti dalla DAW), per capire cosa manda chi non funziona:
// ~/Library/Application Support/FCP PRECISION/drag-log.txt, ultime righe.
static void dragLog(id<NSDraggingInfo> info, NSString* found) {
    NSString* dir = [NSString stringWithUTF8String:precision::account::dir().c_str()];
    if (!dir.length) return;
    NSString* f = [dir stringByAppendingPathComponent:@"drag-log.txt"];
    NSMutableString* line = [NSMutableString stringWithFormat:@"%@ source=%@ types=", [NSDate date],
                                                              [info draggingSource] ? NSStringFromClass([[info draggingSource] class]) : @"(other app)"];
    for (NSPasteboardItem* it in [info draggingPasteboard].pasteboardItems) [line appendFormat:@"[%@] ", [it.types componentsJoinedByString:@","]];
    [line appendFormat:@" -> %@\n", found ?: @"(no audio file)"];
    NSString* old = [NSString stringWithContentsOfFile:f encoding:NSUTF8StringEncoding error:nil] ?: @"";
    if (old.length > 20000) old = [old substringFromIndex:old.length - 10000];
    [[old stringByAppendingString:line] writeToFile:f atomically:YES encoding:NSUTF8StringEncoding error:nil];
}
- (void)jsDrag:(NSString*)js { [self evaluateJavaScript:js completionHandler:nil]; }
- (NSDragOperation)draggingEntered:(id<NSDraggingInfo>)info {
    NSString* found = dropPath(info);
    dragLog(info, found);
    if (!found) return [super draggingEntered:info];
    [self jsDrag:@"window.__dragOver && window.__dragOver(true)"];
    return NSDragOperationCopy;
}
- (NSDragOperation)draggingUpdated:(id<NSDraggingInfo>)info {
    return dropPath(info) ? NSDragOperationCopy : [super draggingUpdated:info];
}
- (void)draggingExited:(id<NSDraggingInfo>)info {
    [self jsDrag:@"window.__dragOver && window.__dragOver(false)"];
    [super draggingExited:info];
}
- (BOOL)prepareForDragOperation:(id<NSDraggingInfo>)info { return dropPath(info) ? YES : [super prepareForDragOperation:info]; }
- (BOOL)performDragOperation:(id<NSDraggingInfo>)info {
    NSString* p = dropPath(info);
    if (!p) return [super performDragOperation:info];
    NSData* j = [NSJSONSerialization dataWithJSONObject:@[ p ] options:0 error:nil];
    NSString* arr = j ? [[NSString alloc] initWithData:j encoding:NSUTF8StringEncoding] : nil;
    if (arr) [self jsDrag:[NSString stringWithFormat:@"window.__dropPath && window.__dropPath(%@[0])", arr]];
    return YES;
}
- (void)concludeDragOperation:(id<NSDraggingInfo>)info { if (!dropPath(info)) [super concludeDragOperation:info]; }
@end

// ---------- vista contenitore
@interface EditorView : NSView {
  @public
    Link link;
}
@property(nonatomic, strong) WKWebView* web;
@property(nonatomic, strong) Bridge* bridge;
- (void)detach;
@end

@implementation EditorView
- (BOOL)isFlipped { return YES; }
- (BOOL)acceptsFirstMouse:(NSEvent*)event { return YES; }
- (void)detach {
    if (link) {
        std::lock_guard<std::mutex> g(link->m);
        if (link->core) link->core->detachUi();
    }
    if (self.web) {
        [self.web.configuration.userContentController removeScriptMessageHandlerForName:@"precision"];
        [self.web stopLoading];
    }
}
- (void)dealloc { [self detach]; }
@end

void* precisionCreateEditor(PluginCore* core, const char* uiDir, double width, double height) {
    @autoreleasepool {
        NSRect frame = NSMakeRect(0, 0, width, height);
        EditorView* view = [[EditorView alloc] initWithFrame:frame];
        view->link = core->uiLink();
        view.autoresizesSubviews = YES;

        WKWebViewConfiguration* cfg = [[WKWebViewConfiguration alloc] init];
        SchemeHandler* sh = [[SchemeHandler alloc] init];
        sh.root = [NSString stringWithUTF8String:uiDir ? uiDir : ""];
        [cfg setURLSchemeHandler:sh forURLScheme:@"precision"];
        Bridge* bridge = [[Bridge alloc] init];
        bridge->link = core->uiLink();
        WKUserContentController* ucc = cfg.userContentController;
        [ucc addUserScript:[[WKUserScript alloc] initWithSource:kBridgeJs
                                                  injectionTime:WKUserScriptInjectionTimeAtDocumentStart
                                               forMainFrameOnly:YES]];
        [ucc addScriptMessageHandlerWithReply:bridge contentWorld:WKContentWorld.pageWorld name:@"precision"];

        WKWebView* web = [[WebView alloc] initWithFrame:view.bounds configuration:cfg];
        // anche file trascinati come URL o testo (oltre ai tipi che WKWebView registra da solo)
        [web registerForDraggedTypes:@[ NSPasteboardTypeFileURL, NSPasteboardTypeURL, NSPasteboardTypeString, @"NSFilenamesPboardType" ]];
        web.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
        web.pageZoom = 0.85;  // l'interfaccia dell'app e' pensata per finestre grandi
        [web setValue:@NO forKey:@"drawsBackground"];
        bridge.web = web;
        view.web = web;
        view.bridge = bridge;
        [view addSubview:web];
        [web loadRequest:[NSURLRequest requestWithURL:[NSURL URLWithString:@"precision://ui/index.html"]]];
        return (__bridge_retained void*)view;
    }
}

void precisionReleaseEditor(void* v) {
    if (!v) return;
    EditorView* view = (__bridge_transfer EditorView*)v;
    [view detach];
    [view removeFromSuperview];
    view = nil;
}

void precisionAttachEditor(void* v, void* parent) {
    if (!v || !parent) return;
    NSView* view = (__bridge NSView*)v;
    NSView* p = (__bridge NSView*)parent;
    [p addSubview:view];
}

void precisionResizeEditor(void* v, double width, double height) {
    if (!v) return;
    NSView* view = (__bridge NSView*)v;
    [view setFrame:NSMakeRect(0, 0, width, height)];
}

static void uiAnchor() {}
const char* precisionUiDir() {
    static std::string dir = [] {
        Dl_info info;
        if (!dladdr((const void*)&uiAnchor, &info) || !info.dli_fname) return std::string();
        std::string exe = info.dli_fname;            // .../Contents/MacOS/binario
        size_t s = exe.rfind('/');
        if (s == std::string::npos) return std::string();
        return exe.substr(0, s) + "/../Resources/ui";
    }();
    return dir.c_str();
}
