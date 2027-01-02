#include "desktop.h"
#include "menu.h"
#include "post.h"
#include "pictures.h"
#include "updater.h"
#include "web.h"
#include "../core/updates.h"
#include <objbase.h>
#include <algorithm>
#include <shellapi.h>
#include <shlobj.h>
#include <wtsapi32.h>

namespace spindle {
static const wchar_t* runKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const wchar_t* approvedKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";

static std::wstring exePath() { std::wstring p(32768, 0); p.resize(GetModuleFileNameW(nullptr, p.data(), DWORD(p.size()))); return p; }
static bool opensAtLogin() {
    if (RegGetValueW(HKEY_CURRENT_USER, runKey, L"Spindle", RRF_RT_REG_SZ, nullptr, nullptr, nullptr)) return false;
    BYTE b[12] = {}; DWORD n = sizeof b; return RegGetValueW(HKEY_CURRENT_USER, approvedKey, L"Spindle", RRF_RT_REG_BINARY, nullptr, b, &n) || !(b[0] & 1);     // turned off in Task Manager
}
static void setOpensAtLogin(bool on) {
    std::wstring v = L"\"" + exePath() + L"\"";
    if (on) { RegDeleteKeyValueW(HKEY_CURRENT_USER, approvedKey, L"Spindle"); RegSetKeyValueW(HKEY_CURRENT_USER, runKey, L"Spindle", REG_SZ, v.c_str(), DWORD((v.size() + 1) * 2)); }
    else RegDeleteKeyValueW(HKEY_CURRENT_USER, runKey, L"Spindle");
}

class App {
public:
    static App* self;
    int run() {
        UINT showAgain = RegisterWindowMessageW(L"SpindleShow"); std::string link = Post::linkOpened(); SetLastError(0); CreateMutexW(nullptr, FALSE, L"Local\\SpindleIsOpen");
        if (GetLastError() == ERROR_ALREADY_EXISTS) { if (!link.empty() && Post::handOver(link)) return 0; PostMessageW(HWND_BROADCAST, showAgain, 0, 0); return 0; }       // opened twice: the first one comes back if it was hidden
        self = this; CoInitializeEx(nullptr, COINIT_MULTITHREADED); again = showAgain; taskbar = RegisterWindowMessageW(L"TaskbarCreated");
        WNDCLASSW c{}; c.lpfnWndProc = proc; c.hInstance = GetModuleHandleW(nullptr); c.lpszClassName = L"Spindle"; RegisterClassW(&c);
        mainWindow = CreateWindowExW(WS_EX_TOOLWINDOW, L"Spindle", L"Spindle", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, c.hInstance, nullptr); if (!mainWindow) return 1;     // never shown

        std::string here = narrow(exePath().c_str()); here = here.substr(0, here.find_last_of("\\/"));
        PWSTR local = nullptr; std::string support = here; if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local))) support = narrow(local) + "\\Spindle";
        CoTaskMemFree(local); CreateDirectoryW(wide(support).c_str(), nullptr);
        post_.open(support); post_.onChange = [this] { icon(NIM_MODIFY); desktop->takeNotes(); };
        desktop = std::make_unique<Desktop>(here + "/Scenes", support, [this](const PlayerState& s, CoverKeeper::Done d) { media.artwork(s, std::move(d)); }, world(), post_);
        desktop->onNeedle = [this](Player p, bool on) { media.play(p, on); };
        media.onPoint = [this](Player who, const std::optional<PlayPoint>& p) { if (!playing.current || playing.current->player != who) return; if (p) desktop->lyrics.moved(*p); else desktop->lyrics.follow(playing.current); };
        menu.onPick = [this](Item i, int n) { picked(i, n); }; media.onState = [this](const PlayerState& s) { playing.apply(s); desktop->music(*playing.current); desktop->retryCover(); updateQuietly(); };
        updates.onChange = [this] { note("newer version: %s", updates.available().value_or("none").c_str()); icon(NIM_MODIFY); updateQuietly(); };
        home = support; later(20000, [this] { tidy(); });
        icon(NIM_ADD); desktop->show(); media.start(); updates.turn(setting(L"CheckForUpdates", L"1") != L"0");
        if (auto r = Record::link(link)) later(3000, [this, r = *r] { receive(r); });       // find out first if music is playing

        MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) { if (runPosted(m)) continue; TranslateMessage(&m); DispatchMessageW(&m); }
        icon(NIM_DELETE); menu.close(); desktop->hide(); ExitProcess(0);
    }
private:
    Post post_; std::unique_ptr<Desktop> desktop; Media media; NowPlaying playing; Menu menu; UINT taskbar = 0, again = 0; UINT_PTR alarm = 0, daily = 0; HICON image = nullptr; Updates updates{github(), VERSION};

    std::vector<Shelf::Kept> listed; int page = 0;       // what the open menu shows
    std::string home, tried; bool updating = false;
    using Check = MenuState::Check; Check look = Check::idle; int percent = -1; ULONGLONG answeredAt = 0;      // what the Check for Updates row says
    bool installsItself() const { return updates.isOn() && setting(L"InstallUpdates") == L"1"; }
    /// With a checksum the setup can be fetched and opened from here. Without a window it may only replace the Spindle it once installed.
    bool canUpdate(bool asked) const { auto& f = updates.release(); return f && !f->sha256.empty() && f->size && (asked || canReplaceItself()); }
    void say(Check c, int p = -1) { look = c; percent = p; answeredAt = GetTickCount64(); menu.refresh([this](MenuState& s) { switches(s); }); }
    /// The button: looks now, says what it found, and opens the installer if there is something newer.
    void check() {
        if (updating) { if (look == Check::open) showSetup(); return; }
        if (look == Check::asking) return;
        say(Check::asking); updates.check([this](Updates::Answer a) {
            note("asked for updates: %s", a == Updates::Answer::newer ? "a newer one" : a == Updates::Answer::current ? "up to date" : "no answer");
            if (a == Updates::Answer::newer) update(true); else say(a == Updates::Answer::current ? Check::current : Check::failed);
        });
    }
    /// Once for each version, and never in the middle of a song.
    void updateQuietly() {
        if (!installsItself() || updating || look == Check::asking || (playing.current && playing.current->playing) || !canUpdate(false) || updates.release()->version == tried || setting(L"LastUpdate") == wide(updates.release()->version)) return;      // the setup has had its turn, so it would only go round in circles
        tried = updates.release()->version; update(false);
    }
    void update(bool asked) {
        if (updating) { if (look == Check::open) showSetup(); return; }
        if (!updates.release()) { say(Check::idle); return; }
        std::string page = Updates::page(updates.release()->version); if (!canUpdate(asked)) { if (asked) { say(Check::idle); menu.close(); visit(page); } return; }
        updating = true; say(Check::fetching, 0); UpdateNews n;
        n.percent = [this](int p) { if (look == Check::fetching) say(Check::fetching, p); }; n.opened = [this, asked] { say(asked ? Check::open : Check::placing); };
        n.over = [this, asked, page](const std::string& e) {
            updating = false; say(Check::idle); if (!asked || e.empty()) return;
            if (MessageBoxW(nullptr, wide(e + "\n\nOpen the download page instead?").c_str(), L"Spindle couldn’t update itself", MB_YESNO | MB_ICONINFORMATION | MB_SETFOREGROUND) == IDYES) visit(page);
        };
        installUpdate(*updates.release(), home, !asked, std::move(n));
    }
    /// The setup that brought this version may still be open, with its last button not pressed yet.
    void tidy() { if (updating || !tidyUpdate(home)) later(60000, [this] { tidy(); }, 10000); }
    LyricsFollower::World world() {
        LyricsFollower::World w; w.now = seconds; w.sleep = [this] { cancel(alarm); }; w.quiet = [this] { media.quiet(); };
        w.wake = [this](double s, std::function<void()> f) { cancel(alarm); alarm = later(std::max(1, int(s * 1000)), [this, f = std::move(f)] { alarm = 0; f(); }, 40); };
        w.ask = [this](const PlayerState& s, auto done) { media.point(s.player, std::move(done)); };
        w.look = [](const Track& t, std::optional<double> length, std::function<void(library::Found)> done) { background([t, length, done] { auto f = library::look(t, length, askLibrary); note("lyrics looked up: %s", f.failed ? "no answer" : f.lyrics ? "found" : "not there"); post([done, f] { done(f); }); }); };
        return w;
    }
    Updates::World github() {
        Updates::World w; w.now = [] { return double(GetTickCount64()) / 1000; }; w.sleep = [this] { cancel(daily); };
        w.wake = [this](double s, std::function<void()> f) { cancel(daily); daily = later(int(s * 1000), [this, f = std::move(f)] { daily = 0; f(); }, s > 3600 ? 3600000 : 5000); };      // Windows picks a moment when it is awake anyway
        w.ask = [](auto done) { background([done] { Reply r = askGitHub(Updates::path); note("looked for a newer version: %d", r.status); post([done, r] { done(r.status == 200 ? std::optional(r.body) : std::nullopt); }); }); };
        return w;
    }
    void icon(DWORD what) {
        NOTIFYICONDATAW n{}; n.cbSize = sizeof n; n.hWnd = mainWindow; n.uID = 1;
        if (what != NIM_DELETE) {
            HWND bar = FindWindowW(L"Shell_TrayWnd", nullptr); int size = GetSystemMetricsForDpi(SM_CXSMICON, bar ? GetDpiForWindow(bar) : GetDpiForSystem()); bool newer = updates.available().has_value(), record = post_.shelf().fresh() > 0; Image i = trayIcon(size, !taskbarIsLight(), newer || record);
            for (size_t k = 0; k < i.px.size(); k += 4) if (i.px[k + 3]) for (int q = 0; q < 3; q++) i.px[k + q] = uint8_t(i.px[k + q] * 255 / i.px[k + 3]);       // icons are not multiplied by alpha
            HBITMAP c = CreateBitmap(size, size, 1, 32, i.px.data()), mask = CreateBitmap(size, size, 1, 1, nullptr); ICONINFO f{TRUE, 0, 0, mask, c}; HICON old = std::exchange(image, CreateIconIndirect(&f)); DeleteObject(c); DeleteObject(mask);
            n.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP | NIF_SHOWTIP; n.hIcon = image; n.uCallbackMessage = WM_TRAY; lstrcpynW(n.szTip, record ? L"Spindle, a record for you" : newer ? L"Spindle, update available" : L"Spindle", 128);
            if (!Shell_NotifyIconW(what, &n) && what == NIM_MODIFY) { what = NIM_ADD; Shell_NotifyIconW(NIM_ADD, &n); }
            if (what == NIM_ADD) { n.uVersion = NOTIFYICON_VERSION_4; Shell_NotifyIconW(NIM_SETVERSION, &n); }
            if (old) DestroyIcon(old);
        } else Shell_NotifyIconW(what, &n);
    }
    /// It goes straight on if nothing is playing. Otherwise it waits in the menu, because nobody likes their music cut off.
    void receive(const Record& r) {
        note("a record came"); post_.add(r); bool on = playing.current && playing.current->playing;
        if (on && playing.current->track && r.isSame(*playing.current->track)) desktop->music(*playing.current); else if (!on) play(r);
    }
    void play(const Record& r) { post_.play(r, playing.current ? std::optional(playing.current->player) : std::nullopt); }
    void openMenu() {
        if (menu.isOpen()) { menu.close(); return; }
        if (menu.justClosed()) return;
        showMenu(-1);
    }
    void switches(MenuState& s) { s.battery = desktop->spinOnBattery(); s.login = opensAtLogin(); s.lyrics = desktop->showLyrics(); s.bars = desktop->showBars(); s.needle = desktop->needleSound(); s.automatic = installsItself(); s.missing = s.lyrics && desktop->lyrics.isMissing(); s.check = look; s.percent = percent; s.updating = updating; s.update = updates.available().value_or(""); }
    /// The menu, or from `first` on the records people sent.
    void showMenu(int first) {
        if ((look == Check::current || look == Check::failed) && GetTickCount64() - answeredAt > 60000) look = Check::idle;      // old news
        MenuState s; s.records = post_.shelf().all; s.fresh = post_.shelf().fresh(); s.listing = first >= 0 && !s.records.empty(); s.first = s.listing && first < int(s.records.size()) ? first : 0; listed = s.records; page = s.first; s.track = desktop->track(); s.cover = desktop->cover(); if (!s.listing) s.rooms = desktop->rooms; switches(s); s.shown = desktop->shown(); s.installs = canUpdate(true); s.offersAutomatic = canReplaceItself();
        for (size_t i = 0; i < s.rooms.size(); i++) { s.pictures.push_back(readPicture(s.rooms[i].folder + "/room.jpg", 480)); if (s.rooms[i].id == desktop->room) s.room = int(i); }
        NOTIFYICONIDENTIFIER id{}; id.cbSize = sizeof id; id.hWnd = mainWindow; id.uID = 1; RECT r;
        if (FAILED(Shell_NotifyIconGetRect(&id, &r))) { POINT p; GetCursorPos(&p); r = {p.x, p.y, p.x + 1, p.y + 1}; }
        menu.open(std::move(s), r);
    }
    void picked(Item i, int n) {
        switch (i) {
        case Item::room: desktop->choose(desktop->rooms[size_t(n)]); break;
        case Item::send: if (auto t = desktop->track()) post_.send(*t); break;
        case Item::records: showMenu(0); break;
        case Item::back: showMenu(-1); break;
        case Item::older: showMenu(page + MenuLayout::onPage); break;
        case Item::record: play(listed[size_t(page + n)].record); break;
        case Item::discard: { Record gone = listed[size_t(page + n)].record; post_.remove(gone); showMenu(post_.shelf().all.empty() ? -1 : std::min(page, (int(post_.shelf().all.size()) - 1) / MenuLayout::onPage * MenuLayout::onPage)); break; }
        case Item::battery: desktop->setSpinOnBattery(!desktop->spinOnBattery()); break;
        case Item::lyrics: desktop->setShowLyrics(!desktop->showLyrics()); break;
        case Item::bars: desktop->setShowBars(!desktop->showBars()); break;
        case Item::needle: desktop->setNeedleSound(!desktop->needleSound()); break;
        case Item::login: setOpensAtLogin(!opensAtLogin()); break;
        case Item::update: update(true); break;
        case Item::automatic: {      // needs the daily look, so it switches that on for anyone who once turned it off
            bool on = !installsItself(); setSetting(L"InstallUpdates", on ? L"1" : L"0"); if (on && !updates.isOn()) { setSetting(L"CheckForUpdates", L"1"); updates.turn(true); }
            updateQuietly(); break; }
        case Item::checking: check(); break;
        case Item::visible: desktop->shown() ? desktop->hide() : desktop->show(); break;
        case Item::quit: PostQuitMessage(0); break;
        default: break;
        }
        if (isSwitch(i)) menu.refresh([this](MenuState& s) { switches(s); });
    }
    static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
        if (m == WM_RUN || m == WM_TIMER) { MSG g{h, m, w, l, 0, {}}; runPosted(g); return 0; }      // from someone else's message loop
        App* a = self; if (!a || !a->desktop) return DefWindowProcW(h, m, w, l);
        if (m == a->taskbar) { a->icon(NIM_ADD); a->desktop->explorerRestarted(); return 0; }
        if (m == a->again) { if (!a->desktop->shown()) a->desktop->show(); return 0; }
        switch (m) {
        case WM_COPYDATA: if (auto r = Post::handed(l)) { post([a, r = *r] { a->receive(r); }); return TRUE; } return FALSE;
        case WM_TRAY: if (LOWORD(l) == NIN_SELECT || LOWORD(l) == NIN_KEYSELECT || LOWORD(l) == WM_CONTEXTMENU) a->openMenu(); return 0;
        case WM_SETTINGCHANGE: if (l && !lstrcmpW(reinterpret_cast<LPCWSTR>(l), L"ImmersiveColorSet")) a->icon(NIM_MODIFY); a->desktop->heard(m, w, l); return 0;
        case WM_DISPLAYCHANGE: a->icon(NIM_MODIFY); a->desktop->heard(m, w, l); return 0;
        case WM_POWERBROADCAST: if (w == PBT_APMRESUMEAUTOMATIC) a->updates.resumed(); [[fallthrough]];
        case WM_WTSSESSION_CHANGE: a->desktop->heard(m, w, l); return TRUE;
        case WM_QUERYENDSESSION: return TRUE;
        case WM_ENDSESSION: if (w) a->icon(NIM_DELETE); return 0;
        case WM_CLOSE: PostQuitMessage(0); return 0;
        }
        return DefWindowProcW(h, m, w, l);
    }
};
App* App::self = nullptr;
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) { spindle::noteCrashes(); static spindle::App a; return a.run(); }
