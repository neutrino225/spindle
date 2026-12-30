// Pictures and measurements taken on Windows itself. Not part of the app.
//   probe menu FOLDER SCENES COVER       the menu, light and dark
//   probe screen OUT.png                 what is on the screen now
//   probe tree                           the windows that make up the desktop, from front to back
#include "../src/app/menu.h"
#include "../src/app/pictures.h"
#include "../src/core/songdisplay.h"
#include <cstdio>
#include <objbase.h>
using namespace spindle;
static void tree(HWND parent, int depth) {
    for (HWND w = nullptr; (w = FindWindowExW(parent, w, nullptr, nullptr));) {
        wchar_t c[64]; GetClassNameW(w, c, 64); std::wstring s = c; RECT r; GetWindowRect(w, &r);
        if (!depth && s != L"Progman" && s != L"WorkerW") continue;
        if (depth && s != L"SHELLDLL_DefView" && s != L"WorkerW" && s != L"SpindleDesktop" && s != L"SysListView32") continue;
        printf("%*s%ls %ld,%ld %ldx%ld %s style %08lx\n", depth * 2, "", c, r.left, r.top, r.right - r.left, r.bottom - r.top, IsWindowVisible(w) ? "visible" : "hidden", (unsigned long)GetWindowLongPtrW(w, GWL_EXSTYLE));
        tree(w, depth + 1);
    }
}
int wmain(int n, wchar_t** v) {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED); SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); std::wstring what = n > 1 ? v[1] : L"";
    if (what == L"tree") { tree(nullptr, 0); return 0; }
    if (what == L"screen" && n > 2) {
        int x = GetSystemMetrics(SM_XVIRTUALSCREEN), y = GetSystemMetrics(SM_YVIRTUALSCREEN); Image i(GetSystemMetrics(SM_CXVIRTUALSCREEN), GetSystemMetrics(SM_CYVIRTUALSCREEN));
        BITMAPINFO b{}; b.bmiHeader = {sizeof(BITMAPINFOHEADER), i.w, -i.h, 1, 32, BI_RGB, 0, 0, 0, 0, 0}; HDC s = GetDC(nullptr), d = CreateCompatibleDC(s); HBITMAP m = CreateCompatibleBitmap(s, i.w, i.h); SelectObject(d, m);
        BitBlt(d, 0, 0, i.w, i.h, s, x, y, SRCCOPY | CAPTUREBLT); GetDIBits(d, m, 0, UINT(i.h), i.px.data(), &b, DIB_RGB_COLORS); for (size_t k = 3; k < i.px.size(); k += 4) i.px[k] = 255;
        return !savePicture(i, narrow(v[2]));
    }
    if (what == L"menu" && n > 4) {
        std::string out = narrow(v[2]); MenuState s; s.rooms = Room::available(narrow(v[3])); s.room = 1; s.login = true; s.track = Track{"Harlem", "Bill Withers", "Just As I Am"}; s.cover = readPicture(narrow(v[4]), 720);
        for (auto& r : s.rooms) s.pictures.push_back(readPicture(r.folder + "/room.jpg", 480));
        MenuLayout l(int(s.rooms.size())); bool ok = s.cover && s.rooms.size() == 3;
        for (bool dark : {false, true}) for (bool empty : {false, true}) {
            MenuState t = s; if (empty) t.track.reset(); else t.hot = 4;
            ok &= savePicture(paintMenu(l, t, Theme::make(dark, dark ? Colour{0.30f, 0.76f, 1} : Colour{0, 0.40f, 0.75f}), 2), out + "/menu-" + (dark ? "dark" : "light") + (empty ? "-empty" : "") + ".png");
        }
        ok &= savePicture(SongDisplay::draw(Track{"夜に駆ける", "YOASOBI", ""}, drawSmooth), out + "/display-smooth.png"); return !ok;
    }
    return 2;
}
