// FCP PRECISION - finestra del plugin su Windows: la stessa interfaccia HTML dell'app in un WebView2 (componente web
// di Windows 10/11; SDK con licenza BSD-3, third_party/webview2), collegata al nucleo (PluginCore) come WebEditor.mm sul Mac.
// WebView2Loader.dll sta in Contents/Resources del bundle e si carica dal suo percorso completo.
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>

#include "WebView2.h"

#include <atomic>
#include <cstring>
#include <deque>
#include <fstream>
#include <functional>
#include <memory>
#include <mutex>
#include <sstream>
#include <set>
#include <string>
#include <thread>

#include "WebEditor.h"
#include "../core/Account.h"
#include "../core/Http.h"
#include "../core/PluginCore.h"
#include "precision/Json.h"
#include "precision/Platform.h"

using precision::PluginCore;
using precision::JsonValue;
using precision::JsonWriter;
namespace platform = precision::platform;

namespace {

const char* const kLicenseUrl =
    "https://script.google.com/macros/s/AKfycbzcNs9qtD67_cmCjNOPdhsZIZLbBZHByu_RTJFM9QLEScBsRMWdf1kpXIr1FefgTRA/exec";
const char* const kMessagesUrl = "https://felicianochiriaco.it/factory/messages.json";
bool gNagShown = false;  // finestra di sostegno: una volta per processo della DAW
std::set<std::string> gMsgClaimed;  // messaggi gia' mostrati in questo processo: solo nella prima istanza

const UINT kMsgTask = WM_APP + 41;
const wchar_t* const kClass = L"FCPPrecisionEditorVST3";

std::wstring widen(const std::string& s) { return platform::fsPath(s).wstring(); }
std::string narrow(const wchar_t* w) {
    if (!w || !*w) return std::string();
    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
    std::string s(size_t(n > 1 ? n - 1 : 0), '\0');
    if (n > 1) WideCharToMultiByte(CP_UTF8, 0, w, -1, &s[0], n, nullptr, nullptr);
    return s;
}

// Ponte JavaScript: stessa forma di window.precision dell'app Electron (preload.js) e di WebEditor.mm, piu' plugin: true.
const char* const kBridgeJs = R"JS((() => {
  const wv = window.chrome.webview;
  const ls = [], pend = new Map();
  let seq = 0;
  window.__pe = ev => { for (const f of ls) { try { f(ev); } catch (e) { console.error(e); } } };
  wv.addEventListener('message', e => {
    const m = e.data;
    if (m && m.__r !== undefined) { const p = pend.get(m.__r); if (p) { pend.delete(m.__r); p(m.v === undefined ? null : m.v); } }
    else if (m && m.__ev !== undefined) window.__pe(m.__ev);
  });
  const call = (kind, data) => new Promise(res => { const id = ++seq; pend.set(id, res); wv.postMessage({ id, kind, data: data == null ? '' : String(data) }); });
  window.precision = {
    plugin: true,
    send: cmd => call('send', JSON.stringify(cmd)),
    open: what => call('open', what),
    save: () => Promise.resolve(null),
    loadSettings: () => call('loadSettings').then(s => { try { return s ? JSON.parse(s) : null; } catch (e) { return null; } }),
    saveSettings: d => call('saveSettings', JSON.stringify(d)),
    reveal: p => call('reveal', p),
    info: () => call('version').then(v => ({ plugin: true, version: v })),
    messagesText: () => call('messages'),
    hostCan: () => call('hostFile', '?').then(v => v === '1'),
    hostFile: () => call('hostFile', 'get'),
    pathForFile: () => '',
    onEvent: fn => { ls.push(fn); call('ready'); },
    store: name => call('storeGet', name),
    storeSet: (name, text) => call('storeSet', JSON.stringify({ name, text })),
    licensePost: body => call('licensePost', JSON.stringify(body)),
    openUrl: u => call('openUrl', u),
    nagState: () => call('nagState').then(v => v === '1'),
    nagDone: () => call('nagDone'),
    msgClaim: ids => call('msgClaim', ids.join('\n')).then(t => String(t || '').split('\n').filter(Boolean)),
    account: () => call('accountGet').then(t => { try { return JSON.parse(t); } catch (e) { return { email: '', valid: false }; } }),
    setAccount: (email, lang) => call('accountSet', JSON.stringify({ email, lang })).then(t => { try { return JSON.parse(t); } catch (e) { return { ok: false, error: 'failed' }; } })
  };
  // trascina e rilascia: il percorso del file lo legge la parte nativa (la pagina non lo vede)
  window.addEventListener('drop', e => {
    const f = e.dataTransfer && e.dataTransfer.files;
    if (!f || !f.length) return;
    e.preventDefault(); e.stopImmediatePropagation();
    if (window.__dragOver) window.__dragOver(false);
    wv.postMessageWithAdditionalObjects({ kind: 'drop' }, f);
  }, true);
})();)JS";

// ---------- oggetti COM per le risposte asincrone di WebView2
template <class I, const IID* Iid, class... A>
class Cb : public I {
public:
    explicit Cb(std::function<HRESULT(A...)> f) : f_(std::move(f)) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** o) override {
        if (!o) return E_POINTER;
        if (IsEqualIID(id, IID_IUnknown) || IsEqualIID(id, *Iid)) { *o = static_cast<I*>(this); AddRef(); return S_OK; }
        *o = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++ref_; }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG r = --ref_;
        if (!r) delete this;
        return r;
    }
    HRESULT STDMETHODCALLTYPE Invoke(A... a) override { return f_(a...); }

private:
    virtual ~Cb() = default;
    std::function<HRESULT(A...)> f_;
    std::atomic<ULONG> ref_{1};
};
using EnvDone = Cb<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler,
                   &IID_ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler, HRESULT, ICoreWebView2Environment*>;
using CtlDone = Cb<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler,
                   &IID_ICoreWebView2CreateCoreWebView2ControllerCompletedHandler, HRESULT, ICoreWebView2Controller*>;
using MsgIn = Cb<ICoreWebView2WebMessageReceivedEventHandler, &IID_ICoreWebView2WebMessageReceivedEventHandler,
                 ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs*>;

using Link = std::shared_ptr<PluginCore::UiLink>;

// Stato condiviso con i thread di lavoro e con il nucleo: resta valido finche' qualcuno lo usa,
// hwnd diventa nullptr quando la finestra si chiude.
struct Shared {
    std::mutex m;
    HWND hwnd = nullptr;
    std::deque<std::function<void()>> tasks;
};

struct Editor {
    Link link;
    std::shared_ptr<Shared> sh = std::make_shared<Shared>();
    std::string uiDir;
    HWND hwnd = nullptr;
    int w = 0, h = 0;
    ICoreWebView2Environment* env = nullptr;
    ICoreWebView2Controller* ctl = nullptr;
    ICoreWebView2* web = nullptr;
    EventRegistrationToken msgToken{};
    bool failed = false;
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>>(true);
};

// Esegue f sul thread della finestra (da qualsiasi thread). Se la finestra e' chiusa f non viene eseguita.
void postTask(const std::shared_ptr<Shared>& sh, std::function<void()> f) {
    std::lock_guard<std::mutex> g(sh->m);
    if (!sh->hwnd) return;
    const bool wake = sh->tasks.empty();
    sh->tasks.push_back(std::move(f));
    if (wake) PostMessageW(sh->hwnd, kMsgTask, 0, 0);
}

void sendJson(Editor* e, const std::string& json) {
    if (!e->web) return;
    std::wstring w = widen(json);
    e->web->PostWebMessageAsJson(w.c_str());
}
void reply(Editor* e, double id, const std::string& valueJson) {
    char b[48];
    std::snprintf(b, sizeof b, "{\"__r\":%.0f,\"v\":", id);
    sendJson(e, std::string(b) + valueJson + "}");
}
std::string q(const std::string& s) { return JsonWriter::quote(s); }

std::string storePath(const std::string& name) {
    if (name != "prefs" && name != "license" && name != "presets" && name != "msgseen") return std::string();
    const std::string d = precision::account::dir();
    if (d.empty()) return std::string();
    platform::makeDirs(d);
    return d + "/" + name + ".json";
}
std::string readText(const std::string& p) {
    std::ifstream f(platform::fsPath(p), std::ios::binary);
    if (!f) return std::string();
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

std::string openDialog(HWND owner, bool reference) {
    wchar_t file[32768] = {0};
    OPENFILENAMEW o = {};
    o.lStructSize = sizeof o;
    o.hwndOwner = owner ? GetAncestor(owner, GA_ROOT) : nullptr;
    o.lpstrFilter = L"Audio (WAV, AIFF, MP3, FLAC)\0*.wav;*.wave;*.aif;*.aiff;*.aifc;*.mp3;*.flac\0\0";
    o.lpstrFile = file;
    o.nMaxFile = DWORD(sizeof file / sizeof file[0]);
    o.lpstrTitle = reference ? L"Reference track" : L"Track to analyse";
    o.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_EXPLORER | OFN_NOCHANGEDIR;
    if (!GetOpenFileNameW(&o)) return std::string();
    std::string p = narrow(file);
    for (char& c : p) if (c == '\\') c = '/';
    return p;
}

// ---------- messaggi dalla pagina (thread della finestra)
void onMessage(Editor* e, const std::string& json, ICoreWebView2WebMessageReceivedEventArgs* args) {
    JsonValue v;
    std::string err;
    if (!JsonValue::parse(json, v, err) || v.type != JsonValue::Object) return;
    const std::string kind = v.string("kind"), data = v.string("data");
    const JsonValue* idv = v.get("id");
    const double id = idv ? idv->num : 0;
    auto sh = e->sh;
    Link link = e->link;

    if (kind == "drop") {  // file rilasciato: il percorso arriva con gli oggetti aggiunti al messaggio
        ICoreWebView2WebMessageReceivedEventArgs2* a2 = nullptr;
        if (!args || FAILED(args->QueryInterface(IID_ICoreWebView2WebMessageReceivedEventArgs2, (void**)&a2)) || !a2) return;
        ICoreWebView2ObjectCollectionView* objs = nullptr;
        std::string path;
        if (SUCCEEDED(a2->get_AdditionalObjects(&objs)) && objs) {
            UINT32 n = 0;
            objs->get_Count(&n);
            IUnknown* o = nullptr;
            if (n > 0 && SUCCEEDED(objs->GetValueAtIndex(0, &o)) && o) {
                ICoreWebView2File* f = nullptr;
                if (SUCCEEDED(o->QueryInterface(IID_ICoreWebView2File, (void**)&f)) && f) {
                    LPWSTR p = nullptr;
                    if (SUCCEEDED(f->get_Path(&p)) && p) { path = narrow(p); CoTaskMemFree(p); }
                    f->Release();
                }
                o->Release();
            }
            objs->Release();
        }
        a2->Release();
        for (char& c : path) if (c == '\\') c = '/';
        if (!path.empty() && precision::isSupportedAudio(path)) {
            std::wstring js = widen("window.__dropPath && window.__dropPath(" + q(path) + ")");
            e->web->ExecuteScript(js.c_str(), nullptr);
        }
        return;
    }
    if (kind == "open") {  // la finestra di scelta si apre dopo, fuori dal gestore dell'evento di WebView2
        postTask(sh, [e, id, data] {
            std::string p = openDialog(e->hwnd, data == "reference");
            reply(e, id, p.empty() ? "null" : q(p));
        });
        return;
    }
    if (kind == "storeGet") {
        std::string f = storePath(data), t = f.empty() ? std::string() : readText(f);
        reply(e, id, t.empty() ? "null" : q(t));
        return;
    }
    if (kind == "storeSet") {
        JsonValue o;
        if (JsonValue::parse(data, o, err) && o.type == JsonValue::Object) {
            std::string f = storePath(o.string("name"));
            if (!f.empty()) {
                std::ofstream out(platform::fsPath(f), std::ios::binary | std::ios::trunc);
                out << o.string("text");
            }
        }
        reply(e, id, "null");
        return;
    }
    if (kind == "licensePost" || kind == "messages") {  // solo questi due indirizzi, risposta come testo
        if (kind == "messages" && std::getenv("FCP_NOMSG")) { reply(e, id, "null"); return; }
        const bool post = kind == "licensePost";
        std::thread([sh, e, id, post, data] {
            std::string body;
            int code = 0;
            bool ok = precision::net::request(post ? "POST" : "GET", post ? kLicenseUrl : kMessagesUrl, data, post ? 10 : 6,
                                              body, &code);
            if (!post) ok = ok && code == 200;
            std::string v = ok ? q(body) : std::string("null");
            postTask(sh, [e, id, v] { reply(e, id, v); });
        }).detach();
        return;
    }
    if (kind == "openUrl") {  // solo indirizzi web (sito, PayPal per la donazione)
        if (data.compare(0, 8, "https://") == 0) ShellExecuteW(nullptr, L"open", widen(data).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        reply(e, id, "null");
        return;
    }
    if (kind == "reveal") {
        if (!data.empty() && platform::isFile(data)) {
            std::wstring p = widen(data);
            for (wchar_t& c : p) if (c == L'/') c = L'\\';
            std::wstring arg = L"/select,\"" + p + L"\"";
            ShellExecuteW(nullptr, L"open", L"explorer.exe", arg.c_str(), nullptr, SW_SHOWNORMAL);
        }
        reply(e, id, "null");
        return;
    }
    if (kind == "accountGet") {  // email obbligatoria: rilegge account.json (anche se inserita nell'app)
        precision::account::refresh();
        precision::account::Data a = precision::account::load();
        bool ok = precision::account::validEmail(a.email);
        std::string j = std::string("{\"email\":") + q(ok ? a.email : std::string()) + ",\"valid\":" + (ok ? "true" : "false") + "}";
        reply(e, id, q(j));
        return;
    }
    if (kind == "accountSet") {  // controllo, invio al server (fuori dal thread della finestra), salvataggio
        JsonValue o;
        std::string email, lang = "en";
        if (JsonValue::parse(data, o, err) && o.type == JsonValue::Object) {
            email = o.string("email");
            if (o.string("lang") == "it") lang = "it";
        }
        std::string tag;
        {
            std::lock_guard<std::mutex> g(link->m);
            tag = link->core ? link->core->versionTag() : std::string("plugin");
        }
        std::thread([sh, e, id, email, tag, lang] {
            precision::account::Reply r = precision::account::submit(email, tag, lang);
            std::string t = r == precision::account::Reply::Ok ? "{\"ok\":true}"
                          : r == precision::account::Reply::InvalidEmail ? "{\"ok\":false,\"error\":\"invalid_email\"}"
                          : "{\"ok\":true,\"offline\":true}";
            postTask(sh, [e, id, t] { reply(e, id, q(t)); });
        }).detach();
        return;
    }
    if (kind == "hostFile") {  // "?" = l'host sa dare il file; altrimenti il percorso (vuoto se nessuno)
        std::string f;
        bool can = false;
        {
            std::lock_guard<std::mutex> g(link->m);
            can = link->core && link->core->hostAudioFile;
            if (can && data != "?") f = link->core->hostAudioFile();
        }
        reply(e, id, data == "?" ? q(can ? "1" : "0") : q(f));
        return;
    }
    if (kind == "version") {
        std::string ver;
        {
            std::lock_guard<std::mutex> g(link->m);
            ver = link->core ? link->core->versionTag() : std::string();
        }
        reply(e, id, q(ver));
        return;
    }
    if (kind == "nagState") { reply(e, id, q(gNagShown ? "1" : "0")); return; }
    if (kind == "nagDone") { gNagShown = true; reply(e, id, "null"); return; }
    if (kind == "msgClaim") {  // restituisce solo gli id non ancora presi da un'altra istanza
        std::string fresh, cur;
        auto take = [&] { if (!cur.empty() && gMsgClaimed.insert(cur).second) fresh += (fresh.empty() ? "" : "\n") + cur; cur.clear(); };
        for (char c : data) { if (c == '\n') take(); else cur += c; }
        take();
        reply(e, id, q(fresh));
        return;
    }

    std::lock_guard<std::mutex> g(link->m);
    PluginCore* core = link->core;
    if (!core) { reply(e, id, "null"); return; }
    if (kind == "ready") {
        std::weak_ptr<Shared> ws = sh;
        core->attachUi([ws, e](const std::string& ev) {  // da qualsiasi thread
            auto s = ws.lock();
            if (!s) return;
            std::string m = "{\"__ev\":" + ev + "}";
            postTask(s, [e, m] { sendJson(e, m); });
        });
        reply(e, id, "null");
    } else if (kind == "send") {
        core->handle(data);
        reply(e, id, "null");
    } else if (kind == "loadSettings") {
        std::string s = core->uiSettings();
        reply(e, id, s.empty() ? "null" : q(s));
    } else if (kind == "saveSettings") {
        core->setUiSettings(data);
        reply(e, id, "null");
    } else {
        reply(e, id, "null");
    }
}

void layout(Editor* e) {
    if (!e->ctl || !e->hwnd) return;
    RECT r;
    GetClientRect(e->hwnd, &r);
    e->ctl->put_Bounds(r);
}

LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto* e = reinterpret_cast<Editor*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
    case kMsgTask:
        if (e) {
            std::deque<std::function<void()>> todo;
            {
                std::lock_guard<std::mutex> g(e->sh->m);
                todo.swap(e->sh->tasks);
            }
            for (auto& f : todo) f();
        }
        return 0;
    case WM_SIZE:
        if (e) layout(e);
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        RECT r;
        GetClientRect(hwnd, &r);
        HBRUSH bg = CreateSolidBrush(RGB(20, 17, 18));
        FillRect(dc, &r, bg);
        DeleteObject(bg);
        if (e && e->failed) {  // nessun componente web: l'audio e i controlli della DAW funzionano lo stesso
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, RGB(230, 225, 220));
            InflateRect(&r, -40, -40);
            DrawTextW(dc,
                      L"FCP PRECISION\n\nThis window needs the web component of Windows, which is missing or too old.\n"
                      L"Update Windows, then close and reopen the plug-in window.\n\n"
                      L"The audio and the controls of your DAW keep working.",
                      -1, &r, DT_CENTER | DT_WORDBREAK);
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

HMODULE thisModule() {
    HMODULE m = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       (LPCWSTR)&wndProc, &m);
    return m;
}

void registerClass() {
    static bool done = false;
    if (done) return;
    WNDCLASSEXW c = {};
    c.cbSize = sizeof c;
    c.lpfnWndProc = wndProc;
    c.hInstance = thisModule();
    c.hCursor = LoadCursor(nullptr, IDC_ARROW);
    c.lpszClassName = kClass;
    RegisterClassExW(&c);
    done = true;
}

using CreateEnvFn = HRESULT(STDAPICALLTYPE*)(PCWSTR, PCWSTR, ICoreWebView2EnvironmentOptions*,
                                              ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler*);
CreateEnvFn loaderEntry() {
    static CreateEnvFn fn = [] {
        std::string dll = platform::dirOf(platform::modulePath((const void*)&wndProc)) + "/../Resources/WebView2Loader.dll";
        HMODULE h = LoadLibraryExW(widen(dll).c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
        return h ? (CreateEnvFn)GetProcAddress(h, "CreateCoreWebView2EnvironmentWithOptions") : (CreateEnvFn) nullptr;
    }();
    return fn;
}

void fail(Editor* e) {
    e->failed = true;
    if (e->hwnd) InvalidateRect(e->hwnd, nullptr, TRUE);
}

void startWebView(Editor* e) {
    CreateEnvFn create = loaderEntry();
    if (!create) { fail(e); return; }
    // cartella dei dati del componente web: la cartella della DAW (Program Files) non e' scrivibile
    std::string data = precision::account::dir() + "/WebView2";
    platform::makeDirs(data);
    auto alive = e->alive;
    HRESULT hr = create(nullptr, widen(data).c_str(), nullptr, new EnvDone([e, alive](HRESULT r, ICoreWebView2Environment* env) -> HRESULT {
        if (!alive->load()) return S_OK;
        if (FAILED(r) || !env) { fail(e); return S_OK; }
        env->AddRef();
        e->env = env;
        return env->CreateCoreWebView2Controller(e->hwnd, new CtlDone([e, alive](HRESULT r2, ICoreWebView2Controller* ctl) -> HRESULT {
            if (!ctl) { if (alive->load()) fail(e); return S_OK; }
            if (!alive->load()) { ctl->Close(); return S_OK; }
            if (FAILED(r2)) { fail(e); return S_OK; }
            ctl->AddRef();
            e->ctl = ctl;
            ctl->get_CoreWebView2(&e->web);
            if (!e->web) { fail(e); return S_OK; }
            ICoreWebView2Controller2* c2 = nullptr;
            if (SUCCEEDED(ctl->QueryInterface(IID_ICoreWebView2Controller2, (void**)&c2)) && c2) {
                COREWEBVIEW2_COLOR bg = {255, 20, 17, 18};
                c2->put_DefaultBackgroundColor(bg);
                c2->Release();
            }
            ctl->put_ZoomFactor(0.85);  // l'interfaccia dell'app e' pensata per finestre grandi
            ICoreWebView2Settings* s = nullptr;
            if (SUCCEEDED(e->web->get_Settings(&s)) && s) {
                s->put_AreDevToolsEnabled(FALSE);
                s->put_AreDefaultContextMenusEnabled(FALSE);
                s->put_IsStatusBarEnabled(FALSE);
                s->put_IsZoomControlEnabled(FALSE);
                s->Release();
            }
            layout(e);
            e->web->add_WebMessageReceived(new MsgIn([e, alive](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* a) -> HRESULT {
                if (!alive->load() || !a) return S_OK;
                LPWSTR j = nullptr;
                if (SUCCEEDED(a->get_WebMessageAsJson(&j)) && j) {
                    std::string json = narrow(j);
                    CoTaskMemFree(j);
                    onMessage(e, json, a);
                }
                return S_OK;
            }), &e->msgToken);
            e->web->AddScriptToExecuteOnDocumentCreated(widen(kBridgeJs).c_str(), nullptr);
            ICoreWebView2_3* w3 = nullptr;
            if (FAILED(e->web->QueryInterface(IID_ICoreWebView2_3, (void**)&w3)) || !w3) { fail(e); return S_OK; }
            w3->SetVirtualHostNameToFolderMapping(L"precision.ui", widen(e->uiDir).c_str(),
                                                  COREWEBVIEW2_HOST_RESOURCE_ACCESS_KIND_DENY_CORS);
            w3->Release();
            e->web->Navigate(L"https://precision.ui/index.html");
            return S_OK;
        }));
    }));
    if (FAILED(hr)) fail(e);
}

}  // namespace

void* precisionCreateEditor(PluginCore* core, const char* uiDir, double width, double height) {
    auto* e = new Editor;
    e->link = core->uiLink();
    e->uiDir = uiDir ? uiDir : "";
    e->w = int(width);
    e->h = int(height);
    return e;
}

void precisionAttachEditor(void* v, void* parent) {
    auto* e = static_cast<Editor*>(v);
    if (!e || !parent || e->hwnd) return;
    registerClass();
    e->hwnd = CreateWindowExW(0, kClass, L"FCP PRECISION", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, 0, 0, e->w, e->h,
                              (HWND)parent, nullptr, thisModule(), nullptr);
    if (!e->hwnd) return;
    SetWindowLongPtrW(e->hwnd, GWLP_USERDATA, (LONG_PTR)e);
    {
        std::lock_guard<std::mutex> g(e->sh->m);
        e->sh->hwnd = e->hwnd;
    }
    startWebView(e);
}

void precisionResizeEditor(void* v, double width, double height) {
    auto* e = static_cast<Editor*>(v);
    if (!e) return;
    e->w = int(width);
    e->h = int(height);
    if (e->hwnd) SetWindowPos(e->hwnd, nullptr, 0, 0, e->w, e->h, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOMOVE);
}

void precisionReleaseEditor(void* v) {
    auto* e = static_cast<Editor*>(v);
    if (!e) return;
    e->alive->store(false);
    {
        std::lock_guard<std::mutex> g(e->link->m);
        if (e->link->core) e->link->core->detachUi();
    }
    {
        std::lock_guard<std::mutex> g(e->sh->m);
        e->sh->hwnd = nullptr;
        e->sh->tasks.clear();
    }
    if (e->web) {
        e->web->remove_WebMessageReceived(e->msgToken);
        e->web->Release();
    }
    if (e->ctl) { e->ctl->Close(); e->ctl->Release(); }
    if (e->env) e->env->Release();
    if (e->hwnd) {
        SetWindowLongPtrW(e->hwnd, GWLP_USERDATA, 0);
        DestroyWindow(e->hwnd);
    }
    delete e;
}

const char* precisionUiDir() {
    static std::string dir = [] {
        std::string m = platform::modulePath((const void*)&wndProc);  // .../Contents/x86_64-win/FCP PRECISION.vst3
        return m.empty() ? std::string() : platform::dirOf(m) + "/../Resources/ui";
    }();
    return dir.c_str();
}
#endif
