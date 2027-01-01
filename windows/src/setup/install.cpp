#include "install.h"
#include <algorithm>
#include <atomic>
#include <objbase.h>
#include <shlobj.h>
#include <shobjidl.h>

namespace spindle {
static const wchar_t* entry = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Spindle";
static const wchar_t* links = L"Software\\Classes\\spindle";       // opens spindle://record links, which hold a record someone sent
static const wchar_t* ours[] = {L"Spindle.exe", L"Scenes", L"Licence.txt", L"Uninstall.exe"};      // everything Spindle puts in its folder

static std::wstring known(REFKNOWNFOLDERID id, DWORD flags = KF_FLAG_CREATE) { PWSTR p = nullptr; std::wstring s; if (SUCCEEDED(SHGetKnownFolderPath(id, flags, nullptr, &p))) s = p; CoTaskMemFree(p); return s; }
std::wstring programFolder() { std::wstring p = known(FOLDERID_LocalAppData); return p.empty() ? p : p + L"\\Programs\\Spindle"; }
static std::wstring shortcut() { std::wstring p = known(FOLDERID_Programs); return p.empty() ? p : p + L"\\Spindle.lnk"; }
static bool there(const std::wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
bool isInstalled() { return there(programFolder() + L"\\Spindle.exe"); }

/// Deletes a file, or a folder and what is in it. Never follows a link out of it.
static bool erase(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str()); if (a == INVALID_FILE_ATTRIBUTES) return true;
    if (a & FILE_ATTRIBUTE_READONLY) SetFileAttributesW(p.c_str(), a & ~FILE_ATTRIBUTE_READONLY);
    if (!(a & FILE_ATTRIBUTE_DIRECTORY)) return DeleteFileW(p.c_str());
    if (!(a & FILE_ATTRIBUTE_REPARSE_POINT)) {
        WIN32_FIND_DATAW d; HANDLE h = FindFirstFileW((p + L"\\*").c_str(), &d);
        if (h != INVALID_HANDLE_VALUE) { do if (lstrcmpW(d.cFileName, L".") && lstrcmpW(d.cFileName, L"..")) erase(p + L"\\" + d.cFileName); while (FindNextFileW(h, &d)); FindClose(h); }
    }
    return RemoveDirectoryW(p.c_str());
}
/// A virus scanner or Explorer can hold a new file for a moment.
static bool move(const std::wstring& a, const std::wstring& b) { for (int i = 0; i < 20; i++) { if (MoveFileExW(a.c_str(), b.c_str(), 0)) return true; Sleep(100); } return false; }
static bool save(const std::wstring& p, const void* d, size_t n) {
    HANDLE f = CreateFileW(p.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr); if (f == INVALID_HANDLE_VALUE) return false;
    DWORD w = 0; bool ok = WriteFile(f, d, DWORD(n), &w, nullptr) && w == n; return CloseHandle(f) && ok;
}
/// Asks an open Spindle to quit, and waits until it has.
static bool closeSpindle() {
    HWND h = FindWindowW(L"Spindle", nullptr); if (!h) return true;
    DWORD id = 0; GetWindowThreadProcessId(h, &id); HANDLE p = OpenProcess(SYNCHRONIZE, FALSE, id); PostMessageW(h, WM_CLOSE, 0, 0);
    if (!p) { for (int i = 0; i < 100 && FindWindowW(L"Spindle", nullptr); i++) Sleep(100); return !FindWindowW(L"Spindle", nullptr); }
    bool gone = WaitForSingleObject(p, 10000) == WAIT_OBJECT_0; CloseHandle(p); return gone;
}
static bool link(const std::wstring& at, const std::wstring& to, const std::wstring& folder) {
    Com<IShellLinkW> l; Com<IPersistFile> f;
    return SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, l.any())) && SUCCEEDED(l->SetPath(to.c_str())) && SUCCEEDED(l->SetWorkingDirectory(folder.c_str())) &&
           SUCCEEDED(l->SetDescription(L"A record player for your desktop")) && SUCCEEDED(l->QueryInterface(IID_IPersistFile, f.any())) && SUCCEEDED(f->Save(at.c_str(), TRUE));
}

std::string install(const Pack& pack, const uint8_t* self, size_t selfSize, const std::string& version, const Progress& tell) {
    const std::wstring dir = programFolder(), fresh = dir + L"\\new", old = dir + L"\\old"; if (dir.empty()) return "Windows did not say where programs go.";
    SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr); if (!there(dir)) return "Windows would not make a folder for Spindle.";
    // `old` is only left behind if an update was cut off. What it holds is needed if the real one is missing.
    for (auto* n : ours) if (there(old + L"\\" + n) && !there(dir + L"\\" + n)) move(old + L"\\" + n, dir + L"\\" + n);
    erase(fresh); erase(old);
    ULARGE_INTEGER space{}; if (GetDiskFreeSpaceExW(dir.c_str(), &space, nullptr, nullptr) && space.QuadPart < pack.total + (16u << 20)) return "There is not enough room on this disk. Spindle needs " + std::to_string((pack.total >> 20) + 16) + " MB.";
    CreateDirectoryW(fresh.c_str(), nullptr);

    std::atomic<uint64_t> done{0}; std::atomic<bool> damaged{false}, full{false};
    for (auto& f : pack.files) { std::wstring p = fresh + L"\\" + wide(f.path); std::replace(p.begin(), p.end(), L'/', L'\\'); SHCreateDirectoryExW(nullptr, p.substr(0, p.rfind(L'\\')).c_str(), nullptr); }
    parallel(int(pack.files.size()), [&](int i) {
        if (damaged || full) return;
        auto& f = pack.files[size_t(i)]; std::vector<uint8_t> b; std::wstring p = fresh + L"\\" + wide(f.path); std::replace(p.begin(), p.end(), L'/', L'\\');
        if (!pack.read(f, b)) damaged = true; else if (!save(p, b.data(), b.size())) full = true;
        done += f.size; tell(float(double(done) / double(std::max<uint64_t>(1, pack.total)) * 0.96));
    });
    if (!full && !damaged && !save(fresh + L"\\Uninstall.exe", self, selfSize)) full = true;
    if (damaged || full) { erase(fresh); return damaged ? "This download is damaged. Please download it again." : "Windows would not save Spindle's files."; }

    if (!closeSpindle()) { erase(fresh); return "Spindle is still open. Quit it from the record icon by the clock, then try again."; }
    // The old files step aside and the new ones step in, so there is always a whole Spindle to go back to.
    CreateDirectoryW(old.c_str(), nullptr); std::vector<const wchar_t*> aside, in; bool ok = true;
    for (auto* n : ours) if (ok && there(dir + L"\\" + n)) { ok = move(dir + L"\\" + n, old + L"\\" + n); if (ok) aside.push_back(n); }
    for (auto* n : ours) if (ok && there(fresh + L"\\" + n)) { ok = move(fresh + L"\\" + n, dir + L"\\" + n); if (ok) in.push_back(n); }
    if (!ok) {
        for (auto* n : in) erase(dir + L"\\" + n);
        for (auto* n : aside) move(old + L"\\" + n, dir + L"\\" + n);
        erase(fresh); RemoveDirectoryW(old.c_str()); if (!in.empty() || !aside.empty()) openSpindle();
        return "Windows would not let the new files in. Nothing was changed.";
    }
    erase(old); erase(fresh);

    if (!link(shortcut(), dir + L"\\Spindle.exe", dir)) note("no shortcut");
    HKEY k; if (!RegCreateKeyExW(HKEY_CURRENT_USER, entry, 0, nullptr, 0, KEY_WRITE, nullptr, &k, nullptr)) {      // Settings > Apps
        auto text = [&](const wchar_t* n, const std::wstring& v) { RegSetValueExW(k, n, 0, REG_SZ, reinterpret_cast<const BYTE*>(v.c_str()), DWORD((v.size() + 1) * 2)); };
        auto number = [&](const wchar_t* n, DWORD v) { RegSetValueExW(k, n, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&v), 4); };
        text(L"DisplayName", L"Spindle"); text(L"DisplayVersion", wide(version)); text(L"Publisher", L"neutrino225"); text(L"DisplayIcon", dir + L"\\Spindle.exe"); text(L"InstallLocation", dir);
        text(L"URLInfoAbout", L"https://spindleapp.vercel.app"); text(L"UninstallString", L"\"" + dir + L"\\Uninstall.exe\" /remove"); text(L"QuietUninstallString", L"\"" + dir + L"\\Uninstall.exe\" /remove /S");
        number(L"EstimatedSize", DWORD((pack.total + selfSize) >> 10)); number(L"NoModify", 1); number(L"NoRepair", 1); RegCloseKey(k);
    }
    auto keep = [](const std::wstring& at, const wchar_t* n, const std::wstring& v) { RegSetKeyValueW(HKEY_CURRENT_USER, at.c_str(), n, REG_SZ, v.c_str(), DWORD((v.size() + 1) * 2)); };
    keep(links, nullptr, L"URL:Spindle record"); keep(links, L"URL Protocol", L""); keep(links + std::wstring(L"\\DefaultIcon"), nullptr, dir + L"\\Spindle.exe"); keep(links + std::wstring(L"\\shell\\open\\command"), nullptr, L"\"" + dir + L"\\Spindle.exe\" \"%1\"");
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr); tell(1); return "";
}

std::string uninstall(const Progress& tell) {
    const std::wstring dir = programFolder(); if (dir.empty()) return "Windows did not say where Spindle is.";
    if (!closeSpindle()) return "Spindle is still open. Quit it from the record icon by the clock, then try again.";
    tell(0.2f);
    // A program cannot delete itself while it runs, but it can step out of the folder. Windows clears the temporary folder in its own time.
    wchar_t temp[MAX_PATH + 1]; if (GetTempPathW(MAX_PATH, temp)) MoveFileExW((dir + L"\\Uninstall.exe").c_str(), (std::wstring(temp) + L"spindle-removed-" + std::to_wstring(GetTickCount64()) + L".exe").c_str(), MOVEFILE_COPY_ALLOWED);
    bool ok = true; for (auto* n : ours) ok &= erase(dir + L"\\" + n);
    erase(dir + L"\\new"); erase(dir + L"\\old"); RemoveDirectoryW(dir.c_str());      // stays if someone keeps their own files there
    if (!ok && isInstalled()) return "Windows would not delete Spindle's files. Try again after a restart.";
    tell(0.8f);
    DeleteFileW(shortcut().c_str()); RegDeleteTreeW(HKEY_CURRENT_USER, entry); RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\Spindle"); RegDeleteTreeW(HKEY_CURRENT_USER, links);
    RegDeleteKeyValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", L"Spindle"); RegDeleteKeyValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run", L"Spindle");
    std::wstring data = known(FOLDERID_LocalAppData) + L"\\Spindle"; DeleteFileW((data + L"\\pile.png").c_str()); DeleteFileW((data + L"\\pile.png.new").c_str()); DeleteFileW((data + L"\\Spindle-Update.exe").c_str()); DeleteFileW((data + L"\\records.txt").c_str()); DeleteFileW((data + L"\\records.txt.new").c_str()); RemoveDirectoryW(data.c_str());
    tell(1); return "";
}

bool openSpindle() {
    std::wstring dir = programFolder(), exe = dir + L"\\Spindle.exe", line = L"\"" + exe + L"\""; STARTUPINFOW s{}; s.cb = sizeof s; PROCESS_INFORMATION p{};
    if (!CreateProcessW(exe.c_str(), line.data(), nullptr, nullptr, FALSE, 0, nullptr, dir.c_str(), &s, &p)) return false;
    CloseHandle(p.hThread); CloseHandle(p.hProcess); return true;
}
}
