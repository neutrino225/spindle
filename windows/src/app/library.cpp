#include "library.h"
#include <cstdlib>
#include <winhttp.h>

namespace spindle {
library::Reply askLibrary(const std::string& path) {
    struct Handle { HINTERNET h = nullptr; ~Handle() { if (h) WinHttpCloseHandle(h); } } session, server, request; library::Reply r;
    // The tests keep a small library of their own on this computer, and only its door number can be changed.
    static const int stand = [] { wchar_t b[8]; DWORD n = GetEnvironmentVariableW(L"SPINDLE_LYRICS_PORT", b, 8); return n && n < 8 ? int(wcstol(b, nullptr, 10)) : 0; }();
    session.h = WinHttpOpen(L"DesktopLyrics/1.0", stand ? WINHTTP_ACCESS_TYPE_NO_PROXY : 4 /* as Windows is set up */, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0); if (!session.h) return r;
    WinHttpSetTimeouts(session.h, 10000, 10000, 10000, 10000);
    server.h = stand ? WinHttpConnect(session.h, L"127.0.0.1", INTERNET_PORT(stand), 0) : WinHttpConnect(session.h, L"lrclib.net", INTERNET_DEFAULT_HTTPS_PORT, 0); if (!server.h) return r;
    request.h = WinHttpOpenRequest(server.h, L"GET", wide(path).c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_ESCAPE_DISABLE | (stand ? 0 : WINHTTP_FLAG_SECURE)); if (!request.h) return r;
    DWORD off = WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION | WINHTTP_DISABLE_KEEP_ALIVE; WinHttpSetOption(request.h, WINHTTP_OPTION_DISABLE_FEATURE, &off, sizeof off);
    if (!WinHttpSendRequest(request.h, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) || !WinHttpReceiveResponse(request.h, nullptr)) return r;
    DWORD status = 0, size = sizeof status; WinHttpQueryHeaders(request.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX);
    char b[8192]; DWORD n = 0;
    do { if (!WinHttpReadData(request.h, b, sizeof b, &n)) return r; r.body.append(b, n); } while (n && r.body.size() < (8u << 20));
    r.status = int(status); return r;
}
}
