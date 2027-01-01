#include "post.h"
#include <objbase.h>
#include <shellapi.h>
#include <shlwapi.h>

namespace spindle {
static constexpr ULONG_PTR mark = 0x5350524C;       // says that a message between two Spindles holds a link
static constexpr size_t longest = 8000;

void visit(const std::string& address, const std::string& shown) {
    background([address, shown] {
        bool ready = SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE)); std::wstring a = wide(address);
        SHELLEXECUTEINFOW e{}; e.cbSize = sizeof e; e.fMask = SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI; e.lpVerb = L"open"; e.lpFile = a.c_str(); e.nShow = SW_SHOWNORMAL; bool ok = ShellExecuteExW(&e); note("opened %s: %d", shown.empty() ? address.c_str() : shown.c_str(), ok);
        if (ready) CoUninitialize();
    });
}
void Post::open(const std::string& support) { file = wide(support + "\\records.txt"); kept = Shelf(readFile(support + "/records.txt")); }
void Post::change(const std::function<void(Shelf&)>& body) {
    auto old = kept.all; body(kept); if (kept.all == old) return;
    std::string t = kept.text(); std::wstring part = file + L".new"; HANDLE f = CreateFileW(part.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr); bool ok = false;
    if (f != INVALID_HANDLE_VALUE) { DWORD n = 0; ok = WriteFile(f, t.data(), DWORD(t.size()), &n, nullptr) && n == t.size(); CloseHandle(f); }
    if (!ok || !MoveFileExW(part.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING)) note("the records could not be saved");
    note("records: %d kept, %d new", int(kept.all.size()), kept.fresh()); if (onChange) onChange();
}
void Post::add(const Record& r) { change([&](Shelf& s) { s.add(r); }); }
void Post::remove(const Record& r) { change([&](Shelf& s) { s.remove(r); }); }
bool Post::played(const Track& t) { bool any = false; change([&](Shelf& s) { any = s.played(t); }); return any; }
void Post::send(const Track& t) {
    auto r = Record::of(t); if (!r) return;
    if (r->fragment().size() > 1800) r->album.clear();      // Windows opens no address that is much longer than this
    visit(narrow(setting(L"RecordPage", L"https://spindleapp.vercel.app/r").c_str()) + "#send&" + r->fragment(), "the page to send a record");
}
void Post::play(const Record& r, std::optional<Player> last) {
    auto opens = [](const wchar_t* scheme) { DWORD n = 0; return AssocQueryStringW(ASSOCF_IS_PROTOCOL, ASSOCSTR_COMMAND, scheme, nullptr, nullptr, &n) == S_FALSE || AssocQueryStringW(ASSOCF_IS_PROTOCOL, ASSOCSTR_APPID, scheme, nullptr, nullptr, &n) == S_FALSE; };
    bool spotify = opens(L"spotify"), music = opens(L"music"); Player p = last ? *last : spotify || !music ? Player::spotify : Player::music;
    visit(r.place(p, p == Player::spotify ? !spotify : !music), p == Player::spotify ? "a record in Spotify" : "a record in Apple Music");
}

bool Post::handOver(const std::string& link) {
    for (int i = 0; i < 50; i++, Sleep(100)) if (HWND h = FindWindowW(L"Spindle", nullptr)) {      // it may still be starting
        COPYDATASTRUCT c{mark, DWORD(link.size()), const_cast<char*>(link.data())}; DWORD_PTR r = 0;
        if (SendMessageTimeoutW(h, WM_COPYDATA, 0, LPARAM(&c), SMTO_ABORTIFHUNG, 5000, &r) && r) return true;
    }
    return false;
}
std::optional<Record> Post::handed(LPARAM l) {
    auto* c = reinterpret_cast<const COPYDATASTRUCT*>(l); if (!c || c->dwData != mark || !c->lpData || c->cbData > longest) return {};
    return Record::link(std::string(static_cast<const char*>(c->lpData), c->cbData));
}
std::string Post::linkOpened() {
    int n = 0; std::string found; LPWSTR* a = CommandLineToArgvW(GetCommandLineW(), &n); if (!a) return found;
    for (int i = 1; i < n && found.empty(); i++) { std::string s = narrow(a[i]); if (s.size() <= longest && Record::link(s)) found = s; }
    LocalFree(a); return found;
}
}
