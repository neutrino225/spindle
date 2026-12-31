#include "updater.h"
#include "web.h"
#include <bcrypt.h>
#include <shlobj.h>

namespace spindle {
static std::wstring fileIn(const std::string& folder) { return wide(folder) + L"\\Spindle-Update.exe"; }
bool canReplaceItself() {
    std::wstring me(32768, 0), home; me.resize(GetModuleFileNameW(nullptr, me.data(), DWORD(me.size()))); PWSTR p = nullptr; if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &p))) home = p;
    CoTaskMemFree(p); return !home.empty() && !lstrcmpiW(me.c_str(), (home + L"\\Programs\\Spindle\\Spindle.exe").c_str());
}
static std::string digest(HANDLE f) {
    BCRYPT_ALG_HANDLE a = nullptr; BCRYPT_HASH_HANDLE h = nullptr; UCHAR out[32]; std::string s; std::vector<UCHAR> b(1 << 20); DWORD n = 0; bool ok = !BCryptOpenAlgorithmProvider(&a, BCRYPT_SHA256_ALGORITHM, nullptr, 0) && !BCryptCreateHash(a, &h, nullptr, 0, nullptr, 0, 0);
    while (ok) { if (!ReadFile(f, b.data(), DWORD(b.size()), &n, nullptr)) ok = false; else if (!n) break; else ok = !BCryptHashData(h, b.data(), n, 0); }
    ok = ok && !BCryptFinishHash(h, out, 32, 0); if (h) BCryptDestroyHash(h);
    if (a) BCryptCloseAlgorithmProvider(a, 0);
    if (ok) for (UCHAR c : out) { s += "0123456789abcdef"[c >> 4]; s += "0123456789abcdef"[c & 15]; }
    return s;
}
static std::string bring(const Updates::Found& f, const std::wstring& to) {
    HANDLE w = CreateFileW(to.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr); if (w == INVALID_HANDLE_VALUE) return "Windows would not save the download.";
    int64_t got = 0; bool room = true; int status = downloadGitHub(f.file(), [&](const char* b, size_t n) { DWORD k = 0; got += int64_t(n); room = WriteFile(w, b, DWORD(n), &k, nullptr) && k == n; return room && got <= f.size; }); CloseHandle(w); note("update: %d, %lld bytes", status, (long long)got);
    if (!room) return "There may not be enough room on this disk.";
    if (status != 200) return "The download did not arrive.";
    // Kept open from the check until the setup runs, so that nothing can change it in between.
    HANDLE r = CreateFileW(to.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); if (r == INVALID_HANDLE_VALUE) return "Windows would not open the download.";
    if (got != f.size || digest(r) != f.sha256) { CloseHandle(r); return "The download was damaged."; }
    setSetting(L"LastUpdate", wide(f.version));
    std::wstring line = L"\"" + to + L"\" /S"; STARTUPINFOW s{}; s.cb = sizeof s; PROCESS_INFORMATION p{}; bool ok = CreateProcessW(to.c_str(), line.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &s, &p); CloseHandle(r); if (!ok) return "Windows would not open the download.";
    CloseHandle(p.hThread); WaitForSingleObject(p.hProcess, INFINITE); CloseHandle(p.hProcess);      // if all goes well, this Spindle is closed before then
    return "Windows would not let the new version in.";
}
void installUpdate(const Updates::Found& f, const std::string& folder, std::function<void(std::string)> problem) {
    background([f, to = fileIn(folder), problem = std::move(problem)] { std::string e = bring(f, to); note("update: %s", e.c_str()); DeleteFileW(to.c_str()); post([problem, e] { problem(e); }); });
}
void tidyUpdate(const std::string& folder) { DeleteFileW(fileIn(folder).c_str()); }
}
