#include "menu.h"
#include "pictures.h"
#include <algorithm>
#include <cmath>
#include <commctrl.h>
#include <dwmapi.h>
#include <uxtheme.h>
#include <windowsx.h>

namespace spindle {
static const wchar_t* personal = L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize";
bool taskbarIsLight() { return readNumber(HKEY_CURRENT_USER, personal, L"SystemUsesLightTheme", 0) != 0; }
Theme currentTheme() {
    bool dark = readNumber(HKEY_CURRENT_USER, personal, L"AppsUseLightTheme", 1) == 0; Colour a = dark ? Colour{0.30f, 0.76f, 1} : Colour{0, 0.40f, 0.75f};     // Windows' own blue
    BYTE p[32]; DWORD n = sizeof p;      // eight shades of the user's accent colour, light to dark
    if (!RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Accent", L"AccentPalette", RRF_RT_REG_BINARY, nullptr, p, &n) && n == 32) { const BYTE* q = p + (dark ? 4 : 16); a = {q[0] / 255.f, q[1] / 255.f, q[2] / 255.f}; }
    return Theme::make(dark, a);
}
Image paintMenu(const MenuLayout& l, const MenuState& s, const Theme& t, float scale) {
    return drawMenu(l, s, t, scale, [&](Image& on, const std::string& words, RectF b, Style style, Colour c, bool centre, bool right) {
        bool big = style == Style::body || style == Style::strong; float size = (big ? 14.f : 12.f) * scale;
        uint32_t rgb = uint32_t(c.r * 255 + .5f) << 16 | uint32_t(c.g * 255 + .5f) << 8 | uint32_t(c.b * 255 + .5f);
        drawWords(on, words, int(b.x + .5f), int(b.y + .5f), int(b.w + .5f), int(b.h + .5f), size, style == Style::strong || style == Style::smallStrong ? Weight::semibold : Weight::regular, rgb, centre, right, true);
    });
}

void Menu::open(MenuState s, const RECT& icon) {
    close(); state = std::move(s); theme = currentTheme(); int left = int(state.records.size()) - state.first; layout = std::make_unique<MenuLayout>(state.listing ? MenuLayout::page(std::min(left, MenuLayout::onPage), int(state.records.size()) > MenuLayout::onPage) : MenuLayout(int(state.rooms.size()), !state.update.empty(), state.offersAutomatic, !state.records.empty()));
    static bool ready = [] { WNDCLASSW c{}; c.style = CS_DROPSHADOW; c.lpfnWndProc = proc; c.hInstance = GetModuleHandleW(nullptr); c.hCursor = LoadCursorW(nullptr, IDC_ARROW); c.lpszClassName = L"SpindleMenu"; return RegisterClassW(&c) != 0; }();
    if (!ready) return;
    HMONITOR m = MonitorFromRect(&icon, MONITOR_DEFAULTTONEAREST); MONITORINFO i{}; i.cbSize = sizeof i; GetMonitorInfoW(m, &i);
    hwnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, L"SpindleMenu", L"Spindle", WS_POPUP | WS_CLIPCHILDREN, i.rcWork.left, i.rcWork.top, 10, 10, nullptr, nullptr, GetModuleHandleW(nullptr), this); if (!hwnd) return;
    scale = float(GetDpiForWindow(hwnd)) / 96; int w = int(std::lround(MenuLayout::width * scale)), h = int(std::lround(layout->height * scale));
    frame(); DWORD round = 2; DwmSetWindowAttribute(hwnd, 33, &round, sizeof round);     // dark frame; round corners on Windows 11
    for (int n = 0; n < int(layout->rows.size()); n++) {
        const MenuRow& r = layout->rows[n]; bool song = r.item == Item::song; DWORD kind = r.item == Item::room ? BS_RADIOBUTTON : isSwitch(r.item) ? BS_CHECKBOX : BS_PUSHBUTTON;
        int x0 = int(std::lround(r.box.x * scale)), y0 = int(std::lround(r.box.y * scale)), x1 = int(std::lround((r.box.x + r.box.w) * scale)), y1 = int(std::lround((r.box.y + r.box.h) * scale));
        HWND c = CreateWindowExW(0, song ? L"STATIC" : L"BUTTON", spoken(state, r).c_str(), WS_CHILD | WS_VISIBLE | (song ? SS_NOPREFIX : WS_TABSTOP | kind), x0, y0, x1 - x0, y1 - y0, hwnd, HMENU(INT_PTR(n + 1)), GetModuleHandleW(nullptr), nullptr);
        if (state.isOff(r)) EnableWindow(c, FALSE);
        if (state.isChecked(r)) SendMessageW(c, BM_SETCHECK, BST_CHECKED, 0);
        SetWindowSubclass(c, rowProc, UINT_PTR(n), DWORD_PTR(this)); rows.push_back(c);
        if (r.item == Item::send || r.item == Item::discard || r.item == Item::lyrics || r.item == Item::needle || r.item == Item::bars || r.item == Item::checking || r.item == Item::automatic) if (HWND tip = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr, WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX, 0, 0, 0, 0, hwnd, nullptr, GetModuleHandleW(nullptr), nullptr)) {
            static wchar_t words[] = L"Looks up each song on lrclib.net, a free library of lyrics. It is sent the song's title, artist, album and length.", version[] = L"Looks for a new version now, and opens the installer if there is one. Spindle also looks about once a day. GitHub is told nothing about you or your music.",
                sound[] = L"Bars on the display that move with the music while the record turns. Spindle listens to Spotify or Apple Music, or on older versions of Windows to whatever the PC is playing. The sound is never kept or sent.",
                crackle[] = L"A soft crackle when the needle lands. Click the needle on your desktop to play or pause.",
                sending[] = L"Opens a page where you can write a note and copy a link. Only people with the link can read it.", away[] = L"Throw this record and its note away",
                install[] = L"New versions go in by themselves, once the music stops."; if (theme.dark) SetWindowTheme(tip, L"DarkMode_Explorer", nullptr);
            TTTOOLINFOW i{}; i.cbSize = sizeof i; i.uFlags = TTF_IDISHWND | TTF_SUBCLASS; i.hwnd = hwnd; i.uId = UINT_PTR(c); i.lpszText = r.item == Item::send ? sending : r.item == Item::discard ? away : r.item == Item::lyrics ? words : r.item == Item::needle ? crackle : r.item == Item::bars ? sound : r.item == Item::automatic ? install : version; SendMessageW(tip, TTM_ADDTOOLW, 0, LPARAM(&i)); SendMessageW(tip, TTM_SETMAXTIPWIDTH, 0, int(260 * scale)); SendMessageW(tip, TTM_SETDELAYTIME, TTDT_AUTOPOP, 15000);
        }
    }
    picture = paintMenu(*layout, state, theme, scale);
    Rect at = placeMenu({int(icon.left), int(icon.top), int(icon.right), int(icon.bottom)}, {int(i.rcWork.left), int(i.rcWork.top), int(i.rcWork.right), int(i.rcWork.bottom)}, w, h, int(8 * scale));
    SetWindowPos(hwnd, HWND_TOPMOST, at.x0, at.y0, w, h, SWP_SHOWWINDOW); SetForegroundWindow(hwnd); SetFocus(hwnd);
}
std::wstring Menu::spoken(const MenuState& s, const MenuRow& r) { MenuState q; if (r.item == Item::checking) { q.check = s.check; q.update = s.update; return wide(q.label(r)); } return wide(s.label(r) + (r.item == Item::lyrics ? ". " + s.lyricsNote() : "")); }      // the percentage would be read out over and over
void Menu::refresh(const std::function<void(MenuState&)>& read) {
    if (!hwnd || state.listing) return;
    read(state);
    for (size_t k = 0; k < rows.size(); k++) if (const MenuRow& r = layout->rows[k]; staysOpen(r.item)) {
        EnableWindow(rows[k], !state.isOff(r)); if (isSwitch(r.item)) SendMessageW(rows[k], BM_SETCHECK, state.isChecked(r) ? BST_CHECKED : BST_UNCHECKED, 0);
        if (std::wstring now = spoken(state, r), was(200, 0); r.item != Item::room) { was.resize(size_t(GetWindowTextW(rows[k], was.data(), 200))); if (was != now) SetWindowTextW(rows[k], now.c_str()); }
    }
    redraw();
}
void Menu::close() {
    if (!hwnd) return;
    HWND h = std::exchange(hwnd, nullptr); closedAt = GetTickCount64(); DestroyWindow(h); rows.clear(); layout.reset(); state = {}; picture = {}; tracking = false;     // keeps nothing while closed
}
void Menu::frame() { BOOL dark = theme.dark; DwmSetWindowAttribute(hwnd, 20, &dark, sizeof dark); }
void Menu::follow() { theme = currentTheme(); frame(); redraw(); }
void Menu::redraw() { picture = paintMenu(*layout, state, theme, scale); RedrawWindow(hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW); }
void Menu::light(int i, bool keys) { if (state.hot == i && state.keys == keys) return; state.hot = i; state.keys = keys; redraw(); }
void Menu::pick(int i) {
    MenuRow r = layout->rows[i]; if (r.item == Item::song || state.isOff(r)) return;
    if (r.item == Item::room) {      // the menu stays open, so you can see the room on the desktop and try another
        if (r.index == state.room) return;
        for (size_t k = 0; k < rows.size(); k++) if (layout->rows[k].item == Item::room) SendMessageW(rows[k], BM_SETCHECK, layout->rows[k].index == r.index, 0);
        state.room = r.index; redraw(); onPick(r.item, r.index); return;
    }
    if (!staysOpen(r.item)) close();
    onPick(r.item, r.index);
}

LRESULT Menu::row(int i, HWND h, UINT m, WPARAM w, LPARAM l) {
    using K = MenuLayout::Key; bool song = layout->rows[i].item == Item::song;
    auto inside = [&] { RECT r; GetClientRect(h, &r); POINT p{GET_X_LPARAM(l), GET_Y_LPARAM(l)}; return PtInRect(&r, p) != 0; };
    switch (m) {
    case WM_PAINT: { PAINTSTRUCT p; HDC dc = BeginPaint(h, &p); RECT r; GetWindowRect(h, &r); MapWindowPoints(nullptr, hwnd, reinterpret_cast<POINT*>(&r), 2); blit(dc, picture, r.left, r.top, r.right - r.left, r.bottom - r.top); EndPaint(h, &p); return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_GETDLGCODE: return DLGC_WANTALLKEYS;
    case WM_NCHITTEST: return HTCLIENT;
    case WM_MOUSEMOVE:
        if (!tracking) { TRACKMOUSEEVENT t{sizeof t, TME_LEAVE, h, 0}; tracking = TrackMouseEvent(&t); }
        light(song ? -1 : i, false); return 0;
    case WM_MOUSELEAVE: tracking = false; if (state.hot == i && !state.keys) { state.down = -1; light(-1, false); } return 0;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: if (!song) { state.down = i; redraw(); } return 0;
    case WM_LBUTTONUP: { bool was = state.down == i; state.down = -1; if (was) redraw(); if (was && inside()) pick(i); return 0; }
    case BM_CLICK: pick(i); return 0;        // from a screen reader
    case WM_SETFOCUS: case WM_KILLFOCUS: { LRESULT r = DefSubclassProc(h, m, w, l); InvalidateRect(h, nullptr, FALSE); return r; }
    case WM_CHAR: case WM_KEYUP: return 0;
    case WM_KEYDOWN: {
        auto go = [&](K k) { int to = layout->move(state.hot, k); light(to, true); SetFocus(rows[to]); };
        if (w == VK_UP || (w == VK_TAB && GetKeyState(VK_SHIFT) < 0)) go(K::up); else if (w == VK_DOWN || w == VK_TAB) go(K::down); else if (w == VK_LEFT) go(K::left); else if (w == VK_RIGHT) go(K::right);
        else if (w == VK_ESCAPE) close(); else if ((w == VK_RETURN || w == VK_SPACE) && state.hot >= 0) pick(state.hot);
        else for (size_t k = 0; k < layout->rows.size(); k++) { Item it = layout->rows[k].item; if ((it == Item::room && w == WPARAM('1' + layout->rows[k].index)) || (it == Item::visible && w == 'H') || (it == Item::quit && w == 'Q')) { pick(int(k)); break; } }
        return 0; }
    }
    return DefSubclassProc(h, m, w, l);
}
LRESULT CALLBACK Menu::rowProc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR i, DWORD_PTR me) {
    auto* s = reinterpret_cast<Menu*>(me); if (m == WM_NCDESTROY) RemoveWindowSubclass(h, rowProc, i);
    return s->hwnd && s->layout ? s->row(int(i), h, m, w, l) : DefSubclassProc(h, m, w, l);
}
LRESULT CALLBACK Menu::proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NCCREATE) SetWindowLongPtrW(h, GWLP_USERDATA, LONG_PTR(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams));
    auto* s = reinterpret_cast<Menu*>(GetWindowLongPtrW(h, GWLP_USERDATA));
    if (s && s->hwnd == h) switch (m) {
    case WM_ACTIVATE: if (LOWORD(w) == WA_INACTIVE) post([s, h] { if (s->hwnd == h) s->close(); }); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_SETTINGCHANGE: case WM_DWMCOLORIZATIONCOLORCHANGED: s->follow(); return 0;       // light, dark or the accent colour, while it is open
    case WM_PAINT: { PAINTSTRUCT p; HDC dc = BeginPaint(h, &p); if (s->picture.w) blit(dc, s->picture, 0, 0, s->picture.w, s->picture.h); EndPaint(h, &p); return 0; }
    case WM_MOUSEMOVE: s->light(-1, false); return 0;
    case WM_KEYDOWN: if (!s->rows.empty()) return SendMessageW(s->rows[0], m, w, l); break;       // before any row has the focus
    }
    return DefWindowProcW(h, m, w, l);
}
}
