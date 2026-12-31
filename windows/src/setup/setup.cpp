// Spindle's installer and uninstaller. The files sit behind the program itself; without them it only removes.
//   /S  no window      /remove  take Spindle off
#include "../app/pictures.h"
#include "install.h"
#include "look.h"
#include <algorithm>
#include <cmath>
#include <commctrl.h>
#include <dwmapi.h>
#include <map>
#include <objbase.h>
#include <shellapi.h>

namespace spindle {
static std::wstring exePath() { std::wstring p(32768, 0); p.resize(GetModuleFileNameW(nullptr, p.data(), DWORD(p.size()))); return p; }
static bool isDark() { return !readNumber(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme", 1); }

class Setup {
public:
    int run() {
        int n = 0; bool quiet = false, remove = false; LPWSTR* a = CommandLineToArgvW(GetCommandLineW(), &n);
        for (int i = 1; i < n; i++) { quiet |= !lstrcmpiW(a[i], L"/S"); remove |= !lstrcmpiW(a[i], L"/remove"); } LocalFree(a);
        CoInitializeEx(nullptr, COINIT_MULTITHREADED); self = Mapped(narrow(exePath().c_str())); auto* b = static_cast<const uint8_t*>(self.data()); size_t end = programSize(b);
        if (end) pack = Pack::open(b + end, self.size() - end);
        if (!pack) remove = true;
        programEnd = end; state.version = VERSION; state.step = remove ? Step::remove : isInstalled() ? Step::update : Step::ready;
        if (quiet) { bool open = !remove && FindWindowW(L"Spindle", nullptr); std::string e = remove ? uninstall([](float) {}) : install(*pack, b, programEnd, VERSION, [](float) {}); if (open && e.empty()) openSpindle(); note("setup: %s", e.empty() ? "done" : e.c_str()); return e.empty() ? 0 : 1; }
        CreateMutexW(nullptr, FALSE, L"Local\\SpindleSetup");
        if (GetLastError() == ERROR_ALREADY_EXISTS) { if (HWND h = FindWindowW(L"SpindleSetup", nullptr)) { ShowWindow(h, SW_RESTORE); SetForegroundWindow(h); } return 0; }
        me = this; return window();
    }
private:
    static Setup* me; Mapped self; std::unique_ptr<Pack> pack; size_t programEnd = 0; SetupState state; SetupScene scene; std::map<std::string, std::vector<uint8_t>> files;
    HWND hwnd = nullptr, words = nullptr, button = nullptr; Image view, picture; float scale = 1; bool dark = false, tracking = false, busy = false; int arm = 0, shownPart = -1;

    /// Where the program ends and the packed files begin.
    static size_t programSize(const uint8_t* b) {
        if (!b) return 0;
        auto* h = reinterpret_cast<const IMAGE_NT_HEADERS*>(b + reinterpret_cast<const IMAGE_DOS_HEADER*>(b)->e_lfanew); auto* s = IMAGE_FIRST_SECTION(h); size_t end = 0;
        for (int i = 0; i < h->FileHeader.NumberOfSections; i++) end = std::max(end, size_t(s[i].PointerToRawData) + s[i].SizeOfRawData);
        return end;
    }
    /// Golden Hour by day, Rainy Night by night, straight out of the pack or from the installed app.
    void openRoom() {
        files.clear(); std::string room = std::string("Scenes/") + (dark ? "rain" : "gold") + "/1920x1080";
        if (!pack) { scene.open(narrow(programFolder().c_str()) + "/" + room, [](const std::string& p) { return readPicture(p); }, drawSmooth); }
        else {
            Mapped::elsewhere = [this](const std::string& p) -> const std::vector<uint8_t>* {
                if (p.compare(0, 5, "pack/")) return nullptr;
                auto i = files.find(p); if (i != files.end()) return &i->second;
                auto* f = pack->find(p.substr(5)); std::vector<uint8_t> b; return f && pack->read(*f, b) ? &files.emplace(p, std::move(b)).first->second : nullptr;
            };
            scene.open("pack/" + room, [](const std::string& p) { auto* f = Mapped::elsewhere(p); return f ? readPicture(*f) : nullptr; }, drawSmooth);
        }
        if (arm) scene.arm(arm);
        scene.say(wordsFor(state).display);
    }
    int px(float v) const { return int(std::lround(v * scale)); }
    void redraw(bool room) {
        if (room) view = scene.view(px(SetupLayout::width), px(SetupLayout::picture));
        picture = drawSetup(state, view, dark, px(SetupLayout::width), scale, [](Image& on, const std::string& s, RectF b, float size, bool strong, Colour c, bool centre) {
            uint32_t rgb = uint32_t(c.r * 255 + .5f) << 16 | uint32_t(c.g * 255 + .5f) << 8 | uint32_t(c.b * 255 + .5f);
            drawWords(on, s, int(b.x + .5f), int(b.y + .5f), int(b.w + .5f), int(b.h + .5f), size, strong ? Weight::semibold : Weight::regular, rgb, centre, false, true);
        });
        RedrawWindow(hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
    }
    void go(Step s) {
        state.step = s; auto w = wordsFor(state); SetWindowTextW(words, wide(w.title + ". " + w.line + " " + w.small).c_str()); SetWindowTextW(button, wide(w.button).c_str()); scene.say(w.display); redraw(true);
    }
    void part(float p) {
        if (!busy) return;
        state.progress = std::max(state.progress, p); int now = int(state.progress * 25); if (now == shownPart) return;
        shownPart = now; if (state.step == Step::working) scene.say(wordsFor(state).display); redraw(true);
    }
    void press() {
        if (busy) return;
        switch (state.step) {
        case Step::done: case Step::removed: DestroyWindow(hwnd); return;
        case Step::failed: case Step::ready: case Step::update: case Step::remove: break;
        default: return;
        }
        bool in = pack && state.step != Step::remove; busy = true; state.progress = 0; shownPart = -1; go(in ? Step::working : Step::removing);
        if (!in) { scene.close(); files.clear(); }      // the pictures come from the folder that is about to go
        background([this, in] {
            CoInitializeEx(nullptr, COINIT_MULTITHREADED); auto tell = [this](float p) { post([this, p] { part(p); }); };
            std::string e = in ? install(*pack, static_cast<const uint8_t*>(self.data()), programEnd, VERSION, tell) : uninstall(tell);
            CoUninitialize(); post([this, in, e] {
                busy = false; state.problem = e; go(!e.empty() ? Step::failed : in ? Step::done : Step::removed);
                if (in && e.empty()) { openSpindle(); drop(); }
            });
        });
    }
    /// The needle goes down.
    void drop() {
        BOOL moves = TRUE; SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &moves, 0); arm = moves ? arm + 1 : ArmMove::last; scene.arm(arm); redraw(true);
        if (arm < ArmMove::last) later(int(ArmMove::step * 1000), [this] { drop(); });
    }
    void follow() {      // light or dark, as Windows is now
        dark = isDark(); BOOL d = dark; DwmSetWindowAttribute(hwnd, 20, &d, sizeof d); COLORREF c = dark ? RGB(11, 5, 5) : RGB(248, 235, 227), t = dark ? RGB(248, 235, 227) : RGB(31, 14, 11);
        DwmSetWindowAttribute(hwnd, 35, &c, sizeof c); DwmSetWindowAttribute(hwnd, 36, &t, sizeof t);      // the title bar in the same colours, on Windows 11
    }
    void arrange(const RECT* to) {
        scale = float(GetDpiForWindow(hwnd)) / 96; MONITORINFO m{}; m.cbSize = sizeof m; GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &m); RECT a = m.rcWork;
        scale = std::min({scale, float(a.right - a.left - 40) / SetupLayout::width, float(a.bottom - a.top - 80) / SetupLayout::height});
        RECT r{0, 0, px(SetupLayout::width), px(SetupLayout::height)}; AdjustWindowRectExForDpi(&r, DWORD(GetWindowLongPtrW(hwnd, GWL_STYLE)), FALSE, 0, GetDpiForWindow(hwnd)); int w = r.right - r.left, h = r.bottom - r.top;
        SetWindowPos(hwnd, nullptr, to ? to->left : (a.left + a.right - w) / 2, to ? to->top : (a.top + a.bottom - h) / 2, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
        auto put = [&](HWND c, RectF b) { SetWindowPos(c, nullptr, px(b.x), px(b.y), px(b.w), px(b.h), SWP_NOZORDER | SWP_NOACTIVATE); }; put(words, SetupLayout::words);
        RectF b = SetupLayout::button; put(button, b.inset(-5));
    }
    int window() {
        HINSTANCE i = GetModuleHandleW(nullptr); WNDCLASSEXW c{}; c.cbSize = sizeof c; c.lpfnWndProc = proc; c.hInstance = i; c.hCursor = LoadCursorW(nullptr, IDC_ARROW); c.hIcon = LoadIconW(i, MAKEINTRESOURCEW(1)); c.lpszClassName = L"SpindleSetup"; RegisterClassExW(&c);
        hwnd = CreateWindowExW(0, L"SpindleSetup", pack ? L"Spindle Setup" : L"Remove Spindle", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT, 100, 100, nullptr, nullptr, i, nullptr); if (!hwnd) return 1;
        mainWindow = hwnd; words = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_NOPREFIX, 0, 0, 1, 1, hwnd, nullptr, i, nullptr); button = CreateWindowExW(0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, 0, 0, 1, 1, hwnd, HMENU(INT_PTR(1)), i, nullptr);
        for (HWND h : {words, button}) SetWindowSubclass(h, piece, 0, 0);
        follow(); openRoom(); arrange(nullptr); go(state.step); ShowWindow(hwnd, SW_SHOWNORMAL); SetForegroundWindow(hwnd); SetFocus(button);
        MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) { if (runPosted(m)) continue; TranslateMessage(&m); DispatchMessageW(&m); }
        ExitProcess(0);
    }
    /// Both children show a piece of the one picture; they are real so that screen readers find them.
    static LRESULT CALLBACK piece(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR) {
        Setup* s = me; bool b = h == s->button; auto& t = s->state; auto light = [&](bool hot, bool down) { if (t.hot != hot || t.down != down) { t.hot = hot; t.down = down; s->redraw(false); } };
        switch (m) {
        case WM_PAINT: { PAINTSTRUCT p; HDC dc = BeginPaint(h, &p); RECT r; GetWindowRect(h, &r); MapWindowPoints(nullptr, s->hwnd, reinterpret_cast<POINT*>(&r), 2); blit(dc, s->picture, r.left, r.top, r.right - r.left, r.bottom - r.top); EndPaint(h, &p); return 0; }
        case WM_ERASEBKGND: return 1;
        case WM_GETDLGCODE: return DLGC_WANTALLKEYS;
        case WM_NCHITTEST: return b ? HTCLIENT : HTTRANSPARENT;
        case WM_SETCURSOR: if (b) { SetCursor(LoadCursorW(nullptr, s->busy ? IDC_ARROW : IDC_HAND)); return TRUE; } break;
        case WM_MOUSEMOVE: if (b) { if (!s->tracking) { TRACKMOUSEEVENT e{sizeof e, TME_LEAVE, h, 0}; s->tracking = TrackMouseEvent(&e); } light(true, t.down); return 0; } break;
        case WM_MOUSELEAVE: s->tracking = false; light(false, false); return 0;
        case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: if (b) { t.focus = false; SetFocus(h); light(true, true); return 0; } break;
        case WM_LBUTTONUP: if (b) { bool was = t.down; light(t.hot, false); if (was && t.hot) s->press(); return 0; } break;
        case BM_CLICK: s->press(); return 0;
        case WM_KEYDOWN: if (b) { if (w == VK_ESCAPE) PostMessageW(s->hwnd, WM_CLOSE, 0, 0); else if ((w == VK_RETURN || w == VK_SPACE) && !(l & 1 << 30)) s->press(); else if (w == VK_TAB && !t.focus) { t.focus = true; s->redraw(false); } return 0; } break;
        case WM_CHAR: case WM_KEYUP: return 0;
        case WM_SETTEXT: { LRESULT r = DefWindowProcW(h, m, w, l); NotifyWinEvent(EVENT_OBJECT_NAMECHANGE, h, OBJID_CLIENT, 0); InvalidateRect(h, nullptr, FALSE); return r; }
        case WM_SETFOCUS: case WM_KILLFOCUS: { LRESULT r = DefSubclassProc(h, m, w, l); InvalidateRect(h, nullptr, FALSE); return r; }
        }
        return DefSubclassProc(h, m, w, l);
    }
    static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
        if (m == WM_RUN || m == WM_TIMER) { MSG g{h, m, w, l, 0, {}}; runPosted(g); return 0; }      // while the window is being dragged
        Setup* s = me; if (!s || s->hwnd != h) return DefWindowProcW(h, m, w, l);
        switch (m) {
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: { PAINTSTRUCT p; HDC dc = BeginPaint(h, &p); if (s->picture.w) blit(dc, s->picture, 0, 0, s->picture.w, s->picture.h); EndPaint(h, &p); return 0; }
        case WM_ACTIVATE: if (LOWORD(w)) SetFocus(s->button); return 0;
        case WM_DPICHANGED: s->arrange(reinterpret_cast<RECT*>(l)); s->redraw(true); return 0;
        case WM_SETTINGCHANGE: if (l && !lstrcmpW(reinterpret_cast<LPCWSTR>(l), L"ImmersiveColorSet") && isDark() != s->dark) { s->follow(); if (s->scene.has()) s->openRoom(); s->redraw(true); } return 0;
        case WM_CLOSE: if (!s->busy) DestroyWindow(h); return 0;      // half an install is worse than a short wait
        case WM_DESTROY: PostQuitMessage(0); return 0;
        }
        return DefWindowProcW(h, m, w, l);
    }
};
Setup* Setup::me = nullptr;
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) { spindle::noteCrashes(); static spindle::Setup s; return s.run(); }
