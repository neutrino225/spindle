#include "web.h"
#include <cstdlib>
#include <winhttp.h>

namespace spindle {
/// The tests keep small stand-ins on this computer, and only their door number can be changed.
static int fetch(const wchar_t* host, const wchar_t* name, const wchar_t* standIn, const std::string& path, const std::function<bool(const char*, size_t)>& take) {
    struct Handle { HINTERNET h = nullptr; ~Handle() { if (h) WinHttpCloseHandle(h); } } session, server, request; const int r = 0;
    wchar_t door[8]; DWORD size = GetEnvironmentVariableW(standIn, door, 8); int stand = size && size < 8 ? int(wcstol(door, nullptr, 10)) : 0;
    session.h = WinHttpOpen(name, stand ? WINHTTP_ACCESS_TYPE_NO_PROXY : 4 /* as Windows is set up */, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0); if (!session.h) return r;
    WinHttpSetTimeouts(session.h, 10000, 10000, 10000, 10000);
    server.h = stand ? WinHttpConnect(session.h, L"127.0.0.1", INTERNET_PORT(stand), 0) : WinHttpConnect(session.h, host, INTERNET_DEFAULT_HTTPS_PORT, 0); if (!server.h) return r;
    request.h = WinHttpOpenRequest(server.h, L"GET", wide(path).c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_ESCAPE_DISABLE | (stand ? 0 : WINHTTP_FLAG_SECURE)); if (!request.h) return r;
    DWORD off = WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION | WINHTTP_DISABLE_KEEP_ALIVE; WinHttpSetOption(request.h, WINHTTP_OPTION_DISABLE_FEATURE, &off, sizeof off);
    if (!WinHttpSendRequest(request.h, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) || !WinHttpReceiveResponse(request.h, nullptr)) return r;
    DWORD status = 0; size = sizeof status; WinHttpQueryHeaders(request.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX);
    std::vector<char> b(65536); DWORD n = 0;
    do { if (!WinHttpReadData(request.h, b.data(), DWORD(b.size()), &n) || (n && !take(b.data(), n))) return r; } while (n);
    return int(status);
}
static Reply ask(const wchar_t* host, const wchar_t* name, const wchar_t* standIn, const std::string& path) {
    Reply r; r.status = fetch(host, name, standIn, path, [&](const char* b, size_t n) { r.body.append(b, n); return r.body.size() < (8u << 20); }); return r;
}
Reply askLibrary(const std::string& path) { return ask(L"lrclib.net", L"DesktopLyrics/1.0", L"SPINDLE_LYRICS_PORT", path); }
Reply askGitHub(const std::string& path) { return ask(L"api.github.com", L"Spindle", L"SPINDLE_UPDATES_PORT", path); }
int downloadGitHub(const std::string& path, const std::function<bool(const char*, size_t)>& take) { return fetch(L"github.com", L"Spindle", L"SPINDLE_UPDATES_PORT", path, take); }
}
