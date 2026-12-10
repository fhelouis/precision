// FCP PRECISION - richieste HTTPS dei plugin su Windows (WinHTTP, NetWin.cpp) e Linux (libcurl caricata
// a runtime, NetCurl.cpp). Sul Mac la registrazione usa AccountNet.mm (NSURLSession).
// Da chiamare fuori dal thread audio e dal thread principale: aspetta la risposta al massimo timeoutSec secondi.
#pragma once
#include <string>

namespace precision {
namespace net {

// method "GET" o "POST" (corpo text/plain;charset=utf-8). status: codice HTTP finale (dopo i reindirizzamenti).
bool request(const char* method, const std::string& url, const std::string& body, double timeoutSec, std::string& reply,
             int* status = nullptr);

}  // namespace net
}  // namespace precision
