// Pictures and measurements taken on Windows itself. Not part of the app.
//   probe menu FOLDER SCENES COVER       the menu, light and dark
//   probe setup FOLDER SCENES           every step of the installer, light and dark
//   probe words FOLDER SCENES COVER      lyrics in every room, in other scripts, and in other fonts
//   probe notes FOLDER SCENES COVER      a note on the sleeve in every room, in other scripts, and the page with records
//   probe library                       asks the real lrclib.net for a made-up song: nothing should be found
//   probe github                         asks the real GitHub for the latest release
//   probe icons                         where the desktop's icons and the taskbars are
//   probe screen OUT.png                 what is on the screen now
//   probe theme light|dark               switches Windows, as Settings does
//   probe motion                         turns animations on, which servers have off
//   probe send CLASS MESSAGE W L         to a window of that class; `button` sends to the button in it
//   probe tree                           the windows that make up the desktop, from front to back
#include "../src/app/icons.h"
#include "../src/app/menu.h"
#include "../src/app/pictures.h"
#include "../src/app/web.h"
#include "../src/core/needle.h"
#include "../src/core/noteart.h"
#include "../src/core/updates.h"
#include "../src/core/songdisplay.h"
#include "../src/core/whole.h"
#include "../src/setup/look.h"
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
    if (what == L"theme" && n > 2) {
        DWORD on = !lstrcmpW(v[2], L"light"); for (auto* k : {L"AppsUseLightTheme", L"SystemUsesLightTheme"}) RegSetKeyValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", k, REG_DWORD, &on, 4);
        DWORD_PTR r; SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0, LPARAM(L"ImmersiveColorSet"), SMTO_ABORTIFHUNG, 2000, &r); return 0;
    }
    if (what == L"motion") return !SystemParametersInfoW(SPI_SETCLIENTAREAANIMATION, 0, reinterpret_cast<void*>(INT_PTR(1)), SPIF_SENDCHANGE);
    if (what == L"send" && n > 5) {
        bool button = !lstrcmpW(v[2], L"button"); HWND w = !lstrcmpW(v[2], L"problem") ? FindWindowW(L"#32770", L"Spindle couldn’t update itself") : FindWindowW(button ? L"SpindleSetup" : v[2], nullptr); if (w && button) w = FindWindowExW(w, nullptr, L"BUTTON", nullptr);
        return !w || !PostMessageW(w, UINT(wcstoul(v[3], nullptr, 0)), WPARAM(wcstoul(v[4], nullptr, 0)), LPARAM(wcstoul(v[5], nullptr, 0)));
    }
    if (what == L"screen" && n > 2) {
        int x = GetSystemMetrics(SM_XVIRTUALSCREEN), y = GetSystemMetrics(SM_YVIRTUALSCREEN); Image i(GetSystemMetrics(SM_CXVIRTUALSCREEN), GetSystemMetrics(SM_CYVIRTUALSCREEN));
        BITMAPINFO b{}; b.bmiHeader = {sizeof(BITMAPINFOHEADER), i.w, -i.h, 1, 32, BI_RGB, 0, 0, 0, 0, 0}; HDC s = GetDC(nullptr), d = CreateCompatibleDC(s); HBITMAP m = CreateCompatibleBitmap(s, i.w, i.h); SelectObject(d, m);
        BitBlt(d, 0, 0, i.w, i.h, s, x, y, SRCCOPY | CAPTUREBLT); GetDIBits(d, m, 0, UINT(i.h), i.px.data(), &b, DIB_RGB_COLORS); for (size_t k = 3; k < i.px.size(); k += 4) i.px[k] = 255;
        return !savePicture(i, narrow(v[2]));
    }
    if (what == L"menu" && n > 4) {
        std::string out = narrow(v[2]); MenuState s; s.rooms = Room::available(narrow(v[3])); s.room = 1; s.login = true; s.track = Track{"Harlem", "Bill Withers", "Just As I Am"}; s.cover = readPicture(narrow(v[4]), 720);
        for (auto& r : s.rooms) s.pictures.push_back(readPicture(r.folder + "/room.jpg", 480));
        bool ok = s.cover && s.rooms.size() == 3;
        for (bool dark : {false, true}) for (bool empty : {false, true}) for (bool newer : {false, true}) {
            MenuState t = s; if (empty) { t.track.reset(); t.lyrics = t.missing = true; } else if (!newer) t.hot = 4;
            if (newer) { t.update = "1.2.0"; t.installs = true; t.updating = !empty; t.check = empty ? MenuState::Check::failed : MenuState::Check::fetching; t.percent = 45; } else if (empty) t.check = MenuState::Check::current;
            if (!empty) { t.records = {{*Record::read("t=x"), true}, {*Record::read("t=y"), true}}; t.fresh = 2; }
            MenuLayout l(int(s.rooms.size()), newer, true, !empty);
            ok &= savePicture(paintMenu(l, t, Theme::make(dark, dark ? Colour{0.30f, 0.76f, 1} : Colour{0, 0.40f, 0.75f}), 2), out + "/menu-" + (dark ? "dark" : "light") + (empty ? "-empty" : "") + (newer ? "-update" : "") + ".png");
        }
        Image icons(4 * 280, 2 * 280);      // the icon by the clock, eight times as large, on both taskbars, without and with the dot
        for (int n = 0; n < 8; n++) {
            bool light = n > 3, dot = n % 2; int size = n % 4 < 2 ? 16 : 32, big = size == 16 ? 14 : 7; Image i = trayIcon(size, !light, dot); int X = n % 4 * 280, Y = light ? 280 : 0; const int bar = light ? 238 : 28;
            for (int y = 0; y < 280; y++) for (int x = 0; x < 280; x++) { int u = (x - 28) / big, v = (y - 28) / big; const uint8_t* p = x >= 28 && y >= 28 && u < size && v < size ? i.at(u, v) : nullptr; uint8_t* q = icons.at(X + x, Y + y); for (int c = 0; c < 3; c++) q[c] = uint8_t(p ? p[c] + bar * (255 - p[3]) / 255 : bar); q[3] = 255; }
        }
        ok &= savePicture(icons, out + "/tray-icons.png");
        ok &= savePicture(SongDisplay::draw(Track{"夜に駆ける", "YOASOBI", ""}, drawSmooth), out + "/display-smooth.png"); return !ok;
    }
    if (what == L"library") { auto r = askLibrary("/api/get?track_name=Spindle%20test%20no%20such%20song&artist_name=Nobody%20at%20all&duration=1"); printf("lrclib.net: %d, %d letters\n", r.status, int(r.body.size())); return r.status != 404; }
    if (what == L"github") { auto r = askGitHub(Updates::path); printf("api.github.com: %d, %d letters, newer than 0.0.1: %s, than 99.0.0: %s\n", r.status, int(r.body.size()), Updates::newer("0.0.1", r.body).value_or("none").c_str(), Updates::newer("99.0.0", r.body).value_or("none").c_str()); return r.status != 200; }
    if (what == L"needle" && n > 3) {       // needle ROOM up|down: where the arm can be clicked, then a real click on its head
        HWND w = nullptr; EnumWindows([](HWND t, LPARAM p) -> BOOL { HWND c = FindWindowExW(t, nullptr, L"SpindleNeedle", nullptr); if (c) *reinterpret_cast<HWND*>(p) = c; return !c; }, LPARAM(&w));
        RECT r{}; if (!w || !GetWindowRect(w, &r)) { printf("no needle\n"); return 1; }
        auto s = NeedleShape::make(narrow(v[2]), !lstrcmpW(v[3], L"down"), r.right - r.left, r.bottom - r.top); if (!s) return 1;
        auto ours = [&](int x, int y) { return WindowFromPoint({r.left + x, r.top + y}) == w; }; int in = 0, caught = 0, out = 0, wrong = 0;
        for (int y = 2; y < r.bottom - r.top; y += 5) for (int x = 2; x < r.right - r.left; x += 5) { if (s->holds(x, y)) { in++; caught += ours(x, y); } else { out++; wrong += ours(x, y); } }
        int x = int(s->x1), y = int(s->y1); bool open = ours(x, y); printf("needle %ldx%ld: %d of %d points on the arm, %d of %d beside it, head %s\n", r.right - r.left, r.bottom - r.top, caught, in, wrong, out, open ? "free" : "covered"); fflush(stdout);
        if (!open) return 2;
        SetCursorPos(r.left + x, r.top + y); INPUT i[2]{}; i[0].type = i[1].type = INPUT_MOUSE; i[0].mi.dwFlags = MOUSEEVENTF_LEFTDOWN; i[1].mi.dwFlags = MOUSEEVENTF_LEFTUP; bool sent = SendInput(2, i, sizeof(INPUT)) == 2; Sleep(200); SetCursorPos(5, 5);
        return !(sent && caught * 10 >= in * 9 && wrong * 50 <= out);
    }
    if (what == L"pile") {       // a real click on the notes, if there are several
        HWND w = nullptr; EnumWindows([](HWND t, LPARAM p) -> BOOL { HWND c = FindWindowExW(t, nullptr, L"SpindleNote", nullptr); if (c) *reinterpret_cast<HWND*>(p) = c; return !c; }, LPARAM(&w));
        RECT r{}; if (!w || !GetWindowRect(w, &r)) { printf("no pile\n"); return 3; }
        POINT at{(r.left + r.right) / 2, (r.top + r.bottom) / 2}; if (WindowFromPoint(at) != w) { printf("covered\n"); return 2; }
        SetCursorPos(at.x, at.y); INPUT i[2]{}; i[0].type = i[1].type = INPUT_MOUSE; i[0].mi.dwFlags = MOUSEEVENTF_LEFTDOWN; i[1].mi.dwFlags = MOUSEEVENTF_LEFTUP; bool sent = SendInput(2, i, sizeof(INPUT)) == 2; Sleep(200); SetCursorPos(5, 5); return !sent;
    }
    if (what == L"notes" && n > 4) {
        std::string out = narrow(v[2]); bool ok = true; auto read = [](const std::string& p) { return readPicture(p); }; auto cover = readPicture(narrow(v[4]), 720); LARGE_INTEGER f, t0, t1; QueryPerformanceFrequency(&f);
        const std::vector<std::pair<std::string, std::string>> all = {{"This one always makes me think of you.", "Maya"}, {"Play it loud & twice!", "Sam"}, {"یہ گانا تمہارے لیے ہے", "فیضان"}, {"君の歌だよ ❤️🎶", "木"}, {"Für dich, weil du es damals so oft gespielt hast, dass ich es auswendig kann.", "Jürgen"}, {"Помнишь тот вечер?", "Аня"}};
        for (std::string room : {"rain", "gold", "dusk"}) {
            auto a = SceneAssets::open(narrow(v[3]) + "/" + room + "/1920x1080"); if (!a) return 3;
            Box b = a->box("now"); const int m = 40, w = b.w + 2 * m, h = b.h + 2 * m; Image sheet(3 * w, 2 * h); auto base = read(a->file("base.png")); auto sleeve = Compositor(a).patch(Slot::now, cover.get()); if (!base || !sleeve) return 3;
            for (int k = 0; k < 6; k++) {
                QueryPerformanceCounter(&t0); auto p = NoteArt::draw(*a, all[size_t(k)].first, all[size_t(k)].second, k % 3, k == 0, read, notePen()); QueryPerformanceCounter(&t1); if (!p) { ok = false; continue; }
                if (!k) printf("%s: a landing note drawn in %.0f ms\n", room.c_str(), double(t1.QuadPart - t0.QuadPart) * 1000 / double(f.QuadPart));
                Image i = *base; place(i, *sleeve, b); if (p->under) place(i, *p->under, p->box); place(i, *p->top, p->box);
                for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { int X = b.x - m + x, Y = b.y - m + y; if (X >= 0 && Y >= 0 && X < i.w && Y < i.h) std::copy_n(i.at(X, Y), 4, sheet.at(k % 3 * w + x, k / 3 * h + y)); }
            }
            for (size_t k = 3; k < sheet.px.size(); k += 4) sheet.px[k] = 255;
            ok &= savePicture(sheet, out + "/notes-" + room + ".png");
        }
        MenuState s; for (int i = 0; i < 9; i++) s.records.push_back({*Record::read(i % 3 ? "t=Harlem&a=Bill%20Withers&b=Maya" : "t=A%20Song%20With%20Quite%20a%20Long%20Title%20Indeed&a=Somebody"), i < 2}); s.listing = true; s.hot = 2;
        for (bool dark : {false, true}) ok &= savePicture(paintMenu(MenuLayout::page(MenuLayout::onPage, true), s, Theme::make(dark, dark ? Colour{0.30f, 0.76f, 1} : Colour{0, 0.40f, 0.75f}), 2), out + "/records-" + (dark ? "dark" : "light") + ".png");
        return !ok;
    }
    if (what == L"icons") { for (auto& all : {desktopIcons(), taskbars()}) { for (RECT r : all) printf("%ld,%ld %ldx%ld  ", r.left, r.top, r.right - r.left, r.bottom - r.top); printf("| "); } printf("\n"); return 0; }
    if (what == L"words" && n > 4) {
        std::string out = narrow(v[2]); bool ok = true; auto read = [](const std::string& p) { return readPicture(p); }; auto cover = readPicture(narrow(v[4]), 720); LARGE_INTEGER f, t0, t1; QueryPerformanceFrequency(&f);
        const std::vector<std::string> lines = {"Every window on the evening train is carrying somebody home", "Leave the lantern on for me", "शाम की खिड़की पर धीमी बारिश गाती है", "شام کی کھڑکی پر ہلکی بارش گاتی ہے", "夜の窓に小さな雨がうたっている", "저녁 창가에 작은 비가 노래한다", "Вечерний дождь поёт в моём окне", "窗外的小雨轻轻唱歌", "Leave 작은 lantern on 夜の雨"};
        for (std::string room : {"rain", "gold", "dusk"}) {
            auto a = SceneAssets::open(narrow(v[3]) + "/" + room + "/1920x1080"); if (!a || !a->lyrics) return 3;
            Compositor c(a); Image d = SongDisplay::draw(Track{"Paper Lanterns", "Nobody", ""}, drawSmooth); Shown s{c.patch(Slot::now, cover.get()), c.label(cover.get()), c.patch(Slot::pile, nullptr), c.patch(Slot::display, &d)};
            Image all = compose(*a, s, ArmMove::last, 0.5, read); Box b = a->box("lyrics"); auto lit = read(a->file("lyrics_on.png")), fog = a->lyrics->finger ? read(a->file("lyrics_fog.png")) : nullptr; ok &= lit != nullptr;
            auto with = [&](const std::string& words, const wchar_t* face) { Image i = all; if (fog) place(i, *fog, b); QueryPerformanceCounter(&t0); auto p = lyricsPicture(*a, *lit, words, {}, [&](const LyricsPage& p, const std::string& w) { return lyricsPen(p, w, face); }); QueryPerformanceCounter(&t1); ok &= p != nullptr; if (p) place(i, *p, b); return i; };
            ok &= savePicture(with(lines[0], nullptr), out + "/words-" + room + ".png"); printf("%s: one line drawn in %.1f ms\n", room.c_str(), double(t1.QuadPart - t0.QuadPart) * 1000 / double(f.QuadPart));
            const std::vector<const wchar_t*> faces = a->lyrics->finger ? std::vector<const wchar_t*>{L"Ink Free", L"Segoe Print", L"Segoe Script", L"Gabriola", L"Comic Sans MS"} : std::vector<const wchar_t*>{L"Segoe UI", L"Segoe UI Semibold", L"Segoe UI Variable Display Semib", L"Bahnschrift", L"Trebuchet MS"};
            const int gap = 20, m = 30, w = b.w + 2 * m, h = b.h + 2 * m; Image sheet(2 * w + gap, int(std::max(faces.size(), lines.size() - 1)) * (h + gap)); auto put = [&](const Image& i, int col, int row) { for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { int X = b.x - m + x, Y = b.y - m + y; if (X >= 0 && Y >= 0 && X < i.w && Y < i.h) std::copy_n(i.at(X, Y), 4, sheet.at(col * (w + gap) + x, row * (h + gap) + y)); } };
            for (size_t k = 0; k < faces.size(); k++) put(with(lines[0], faces[k]), 0, int(k));
            for (size_t k = 1; k < lines.size(); k++) put(with(lines[k], nullptr), 1, int(k - 1));
            for (size_t k = 3; k < sheet.px.size(); k += 4) sheet.px[k] = 255;
            ok &= savePicture(sheet, out + "/words-" + room + "-sheet.png");
        }
        HDC dc = GetDC(nullptr); LOGFONTW q{}; q.lfCharSet = DEFAULT_CHARSET; EnumFontFamiliesExW(dc, &q, [](const LOGFONTW* l, const TEXTMETRICW*, DWORD, LPARAM) { static std::wstring last; if (last != l->lfFaceName && l->lfFaceName[0] != '@') printf("%ls; ", (last = l->lfFaceName).c_str()); return 1; }, 0, 0); printf("\n"); return !ok;
    }
    if (what == L"setup" && n > 3) {
        std::string out = narrow(v[2]); bool ok = true; const Step all[] = {Step::ready, Step::working, Step::done, Step::failed, Step::remove}; const char* names[] = {"ready", "working", "done", "failed", "remove"};
        for (bool dark : {false, true}) {
            SetupScene scene; ok &= scene.open(narrow(v[3]) + (dark ? "/rain" : "/gold") + "/1920x1080", [](const std::string& p) { return readPicture(p); }, drawSmooth);
            for (int i = 0; i < 5; i++) {
                SetupState s; s.step = all[i]; s.version = "1.0.1"; s.progress = 0.42f; s.problem = "Spindle is still open. Quit it from the record icon by the clock, then try again."; s.focus = !i; s.hot = i == 4;
                scene.arm(s.step == Step::done ? 11 : 0); scene.say(wordsFor(s).display); const float k = 1.5f;
                ok &= savePicture(drawSetup(s, scene.view(1080, 608), dark, 1080, k, [](Image& on, const std::string& t, RectF b, float size, bool strong, Colour c, bool centre) {
                    drawWords(on, t, int(b.x), int(b.y), int(b.w), int(b.h), size, strong ? Weight::semibold : Weight::regular, uint32_t(c.r * 255 + .5f) << 16 | uint32_t(c.g * 255 + .5f) << 8 | uint32_t(c.b * 255 + .5f), centre, false, true); }), out + "/setup-" + (dark ? "dark-" : "light-") + names[i] + ".png");
            }
        }
        return !ok;
    }
    return 2;
}
