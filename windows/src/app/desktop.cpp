#include "desktop.h"
#include "icons.h"
#include "../core/songdisplay.h"
#include "pictures.h"
#include <algorithm>
#include <dwmapi.h>
#include <wtsapi32.h>

namespace spindle {
static Desktop* self = nullptr;
static const wchar_t* className = L"SpindleDesktop";
static const GUID batterySaver{0xE00958C0, 0xC213, 0x4ACE, {0xAC, 0x77, 0xFE, 0xCC, 0xED, 0x2E, 0xEE, 0xA5}};
static const GUID powerSource{0x5D3E9A59, 0xE9D5, 0x4B00, {0xA6, 0xBD, 0xFF, 0x34, 0xFF, 0x51, 0x65, 0x48}};
static const GUID displayState{0x6FE69556, 0x704A, 0x47A0, {0x8F, 0x24, 0xC2, 0x8D, 0x93, 0x6F, 0xDA, 0x47}};

// MARK: finding the place behind the icons

/// Where the window goes: inside `parent`, directly behind `icons` if that is set.
/// `holder` is the window the icons are in.
struct Place { HWND parent = nullptr, icons = nullptr, holder = nullptr; bool raised = false; };

/// Explorer has two layouts. Since Windows 11 24H2 the icons and the wallpaper are both layers inside Progman, and we go between them.
/// Before that, a message makes Explorer put the icons in one window and leave a second, WorkerW, behind it for us.
static Place findPlace() {
    HWND progman = FindWindowW(L"Progman", nullptr); Place p; if (!progman) return p;
    auto raised = [&] { return (GetWindowLongPtrW(progman, GWL_EXSTYLE) & WS_EX_NOREDIRECTIONBITMAP) != 0; };
    auto find = [&] {
        p = {}; HWND icons = FindWindowExW(progman, nullptr, L"SHELLDLL_DefView", nullptr);
        if (raised()) { if (icons) p = {progman, icons, progman, true}; return; }
        if (icons) return;                       // not split yet: nothing sits behind the icons
        for (HWND w = nullptr; (w = FindWindowExW(nullptr, w, L"WorkerW", nullptr));) if (FindWindowExW(w, nullptr, L"SHELLDLL_DefView", nullptr)) { p.parent = FindWindowExW(nullptr, w, L"WorkerW", nullptr); p.holder = w; return; }
    };
    find();
    if (p.raised ? !FindWindowExW(progman, nullptr, L"WorkerW", nullptr) : !p.parent) {
        DWORD_PTR r; SendMessageTimeoutW(progman, 0x052C, 0xD, 0, SMTO_NORMAL, 1000, &r); SendMessageTimeoutW(progman, 0x052C, 0xD, 1, SMTO_NORMAL, 1000, &r); find();
        if (!p.parent) { SendMessageTimeoutW(progman, 0x052C, 0, 0, SMTO_NORMAL, 1000, &r); find(); }
    }
    return p;
}

// MARK: displays

static bool isBuiltIn(const wchar_t* device) {
    UINT32 np = 0, nm = 0; if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &np, &nm)) return false;
    std::vector<DISPLAYCONFIG_PATH_INFO> paths(np); std::vector<DISPLAYCONFIG_MODE_INFO> modes(nm);
    if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &np, paths.data(), &nm, modes.data(), nullptr)) return false;
    for (UINT32 i = 0; i < np; i++) {
        DISPLAYCONFIG_SOURCE_DEVICE_NAME s{}; s.header = {DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME, sizeof s, paths[i].sourceInfo.adapterId, paths[i].sourceInfo.id};
        if (DisplayConfigGetDeviceInfo(&s.header) || lstrcmpW(s.viewGdiDeviceName, device)) continue;
        auto t = unsigned(paths[i].targetInfo.outputTechnology); if (t == 0x80000000u || t == 6 || t == 11 || t == 13) return true;     // internal, LVDS, embedded DisplayPort, embedded UDI
    }
    return false;
}
static HMONITOR chooseMonitor(RECT& area) {
    std::vector<HMONITOR> all; EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR m, HDC, LPRECT, LPARAM p) -> BOOL { reinterpret_cast<std::vector<HMONITOR>*>(p)->push_back(m); return TRUE; }, LPARAM(&all));
    std::vector<DisplayInfo> info; std::vector<RECT> rects;
    for (auto m : all) {
        MONITORINFOEXW i{}; i.cbSize = sizeof i; GetMonitorInfoW(m, &i); rects.push_back(i.rcMonitor); const RECT& r = i.rcMonitor;
        info.push_back({int(info.size()), isBuiltIn(i.szDevice), (i.dwFlags & MONITORINFOF_PRIMARY) != 0, 1ll * (r.right - r.left) * (r.bottom - r.top)});
        note("display %ls %ldx%ld at %ld,%ld%s%s", i.szDevice, r.right - r.left, r.bottom - r.top, r.left, r.top, info.back().builtIn ? " built in" : "", info.back().main ? " main" : "");
    }
    auto pick = chooseDisplay(info); if (!pick) return nullptr;
    area = rects[*pick]; return all[*pick];
}

// MARK: life

Desktop::Desktop(const std::string& scenes, const std::string& support, CoverKeeper::Load load, LyricsFollower::World world, Post& post)
    : rooms(Room::available(scenes)), lyrics(std::move(world)), covers(std::move(load), readPicture(support + "/pile.png", 720)), pileFile(support + "/pile.png"), letters(post) {
    self = this; const Room* r = Room::pick(narrow(setting(L"Room").c_str()), rooms); if (r) room = r->id;
    policy.spinOnBattery = setting(L"SpinOnBattery") == L"1"; wantLyrics = setting(L"ShowLyrics") == L"1"; wantBars = setting(L"ShowVisualizer") == L"1"; wantNeedleSound = setting(L"NeedleSound") != L"0"; opened = seconds(); button.onClick = [this] { touchNeedle(); }; pile.onClick = [this] { turnNotes(); }; ear.onDots = [this](const std::vector<bool>& on) { if (stage) stage->bars(on); }; lyrics.onChange = [this] { drawLine(true); };
    WNDCLASSW c{}; c.lpfnWndProc = proc; c.hInstance = GetModuleHandleW(nullptr); c.lpszClassName = className; RegisterClassW(&c);
    covers.onChange = [this](unsigned parts) {
        if (parts & Parts::pile) disk.run([p = covers.pile, f = pileFile] { if (p) savePicture(*p, f); });
        redraw(parts, true);
        if (covers.track != noted) { noted = covers.track; takeNotes(); }
    };
    SYSTEM_POWER_STATUS s; policy.pluggedIn = GetSystemPowerStatus(&s) && s.ACLineStatus != 0; readSettings();
    for (auto* g : {&powerSource, &batterySaver, &displayState}) if (auto h = RegisterPowerSettingNotification(mainWindow, g, DEVICE_NOTIFY_WINDOW_HANDLE)) power.push_back(h);
    WTSRegisterSessionNotification(mainWindow, NOTIFY_FOR_THIS_SESSION);
}
Desktop::~Desktop() {
    hide(); for (auto h : power) UnregisterPowerSettingNotification(h);
    WTSUnRegisterSessionNotification(mainWindow); cancel(restTimer); cancel(patience); self = nullptr;
}
void Desktop::readSettings() { BOOL on = TRUE; SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &on, 0); policy.reduceMotion = !on; }
void Desktop::setSpinOnBattery(bool on) { policy.spinOnBattery = on; setSetting(L"SpinOnBattery", on ? L"1" : L"0"); refresh(true); }

void Desktop::setShowLyrics(bool on) { wantLyrics = on; setSetting(L"ShowLyrics", on ? L"1" : L"0"); if (!on) lyrics.clear(); refresh(true); }

void Desktop::setShowBars(bool on) {
    wantBars = on; setSetting(L"ShowVisualizer", on ? L"1" : L"0"); if (!on && stage) stage->noBars();
    redraw(Parts::display, true); refresh(true);
}
/// The display's words, and the lit dots the bars are cut from if they are still needed.
static void drawDisplay(const Compositor& c, const SceneAssets& a, const std::optional<Track>& track, bool bars, bool lit, Patches& to) {
    if (!a.has(Slot::display)) return;
    Image d = SongDisplay::draw(track, drawSmooth, bars); to.display = c.patch(Slot::display, &d); if (lit) { Image all = SongDisplay::allLit(); to.bars = BarsArt::make(a, c.patch(Slot::display, &all)); }
}

void Desktop::show() { isShown = true; attempts = 0; rebuild(); }
void Desktop::hide() { isShown = false; cancel(rebuildTimer); close(); }
void Desktop::close() {
    watch(false); cancel(lookTimer); stopCrackle(); if (dropTimer && needle.waitingFor()) { needle.giveUp(); policy.playing = needle.down(); } cancel(dropTimer);      // hidden before the music began
    button.close(); pile.close(); drawn++; holder = nullptr; opening++; line++; lit.reset(); ear.follow({}); stage.reset(); target.reset(); lyrics.show(false);
    if (graphics) graphics->dcomp->Commit();
    if (hwnd) { closing = true; DestroyWindow(hwnd); closing = false; hwnd = nullptr; }
    graphics.reset(); parent = nullptr; monitor = nullptr;
}
void Desktop::rebuildSoon(int ms) { cancel(rebuildTimer); if (isShown) rebuildTimer = later(ms, [this] { rebuildTimer = 0; rebuild(); }); }

/// Puts the window where it belongs, making it if needed.
void Desktop::rebuild() {
    if (!isShown) return;
    RECT r{}; HMONITOR m = chooseMonitor(r); Place p = m ? findPlace() : Place{};
    if (!p.parent) { note("no desktop to sit on yet"); close(); if (++attempts < 8) rebuildSoon(attempts * 1000); return; }    // Explorer may still be starting
    if (graphics && !graphics->healthy()) { note("graphics were reset"); close(); }
    if (hwnd && parent != p.parent) close();
    int w = r.right - r.left, h = r.bottom - r.top; bool resized = w != area.right - area.left || h != area.bottom - area.top; POINT at{r.left, r.top}; ScreenToClient(p.parent, &at);
    if (!hwnd) {
        graphics = Graphics::make(); if (!graphics) { if (++attempts < 8) rebuildSoon(attempts * 2000); return; }
        hwnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_NOREDIRECTIONBITMAP, className, L"", WS_CHILD | WS_DISABLED, at.x, at.y, w, h, p.parent, nullptr, GetModuleHandleW(nullptr), nullptr);
        if (!hwnd) { note("no window: %lu", GetLastError()); close(); if (++attempts < 8) rebuildSoon(attempts * 2000); return; }
        SetLayeredWindowAttributes(hwnd, 0, 255, LWA_ALPHA); parent = p.parent; resized = true;
        HRESULT hr = graphics->dcomp->CreateTargetForHwnd(hwnd, FALSE, target.put()); if (FAILED(hr)) { note("no target: %08lx", (unsigned long)hr); close(); return; }
    }
    SetWindowPos(hwnd, p.raised ? p.icons : HWND_TOP, at.x, at.y, w, h, SWP_NOACTIVATE);       // behind the icons; before 24H2 they are in a window of their own
    holder = p.holder; monitor = m; area = r; attempts = 0; note("window %dx%d, %s desktop", w, h, p.raised ? "layered" : "classic");
    if (resized || !stage) open(); else refresh(false);
}

/// Prepares the chosen room out of sight and swaps it in once it is ready, so the wallpaper never flashes through.
void Desktop::open() {
    const Room* r = Room::pick(room, rooms); if (!r || !hwnd) return;
    int mine = ++opening, w = area.right - area.left, h = area.bottom - area.top;
    auto art = covers.art, old = covers.pile; auto track = covers.track; bool bars = wantBars;
    background([this, mine, w, h, id = r->id, folder = r->folder, art, old, track, bars] {
        auto p = RoomPictures::read(folder, w, h); auto s = std::make_shared<Patches>();
        if (p) { Compositor c(p->assets); s->now = c.patch(Slot::now, art.get()); s->label = c.label(art.get()); s->pile = c.patch(Slot::pile, old.get()); drawDisplay(c, *p->assets, track, bars, bars, *s); }
        post([this, mine, w, h, id, p, s, art, old, track, bars] {
            if (mine != opening || !hwnd) return;
            if (!p) { note("cannot read the room"); return; }
            auto next = std::make_shared<Stage>(graphics, p->assets);
            if (!next->build(*p, w, h)) { note("cannot build the room"); rebuildSoon(2000); return; }
            next->show(*s, false); stage = next; shownRoom = id; line++; lit.reset(); look(); target->SetRoot(stage->root()); refresh(false); HRESULT hr = graphics->dcomp->Commit();
            if (!IsWindowVisible(hwnd)) ShowWindow(hwnd, SW_SHOWNA);
            note("room %s shown at %dx%d (%08lx)", p->assets->folder.c_str(), w, h, (unsigned long)hr);
            unsigned changed = (art != covers.art ? unsigned(Parts::cover) : 0) | (old != covers.pile ? unsigned(Parts::pile) : 0) | (track != covers.track || bars != wantBars ? unsigned(Parts::display) : 0);
            if (!wantBars) stage->noBars();
            if (changed) redraw(changed, true);
            drawLine(false); if (!notes.empty()) drawNotes(false);
            later(1000, [this] { if (graphics) graphics->rest(); });
        });
    });
}
void Desktop::choose(const Room& r) { if (r.id == room) return; room = r.id; setSetting(L"Room", wide(room)); if (isShown) open(); }

void Desktop::music(const PlayerState& s) {
    bool began = needle.player(s.playing, seconds()); policy.playing = needle.down(); player = s.player; hasPlayer = s.track.has_value(); if (!needle.waitingFor()) cancel(patience);
    if (began && seconds() - opened > 4) land(false); else if (!needle.down()) { cancel(dropTimer); stopCrackle(); }
    if (cue.starts(s)) {
        policy.resting = false; cancel(restTimer);       // one wake-up, then nothing until the next song
        restTimer = later(10000, [this] { restTimer = 0; policy.resting = true; refresh(true); });
    }
    note("music: %s, %s", s.track ? s.track->title.c_str() : "-", s.playing ? "playing" : "paused");
    look(); lyrics.follow(s); refresh(true); covers.follow(s);
    if (s.playing && s.track && letters.played(*s.track)) { lands = s.track; if (s.track == noted) takeNotes(); }
}

// MARK: notes

void Desktop::takeNotes() {
    auto all = noted ? letters.shelf().notes(*noted) : std::vector<Record>(); auto sorted = [](std::vector<Record> v) { std::vector<std::string> o; for (auto& r : v) o.push_back(r.fragment()); std::sort(o.begin(), o.end()); return o; };
    if (!landsHere() && sorted(all) == sorted(notes)) return;       // the same ones, perhaps in the order they were leafed through
    notes = all; drawNotes(true);
}
void Desktop::turnNotes() { if (notes.size() < 2) return; std::rotate(notes.begin(), notes.begin() + 1, notes.end()); note("the next note"); drawNotes(true); }
void Desktop::drawNotes(bool animated) {
    int mine = ++drawn; if (notes.empty() && landsHere()) lands.reset();
    if (!stage) return;
    bool seen = sceneSeen && !asleep && !locked; if (notes.empty() || (landsHere() && !seen)) { stage->stick(nullptr, animated && seen); placeNeedle(); return; }      // it waits until someone can see it land
    bool landing = landsHere(); if (landing) lands.reset();
    later(landing ? 1000 : 1, [this, mine, landing, animated] {        // the sleeve comes first
        if (mine != drawn || !stage || notes.empty()) return;
        background([this, mine, landing, animated, s = stage, r = notes[0], older = int(notes.size()) - 1, moves = !policy.reduceMotion] () mutable {
            auto p = NoteArt::draw(*s->assets, r.words, r.from, older, landing && moves, [](const std::string& f) { return readPicture(f); }, notePen());
            post([this, mine, animated, s = std::move(s), p] { if (mine != drawn || s != stage) return; note("a note is on the sleeve, %d under it", int(notes.size()) - 1); stage->stick(p, animated && sceneSeen && !asleep && !locked); placeNeedle(); });
        });
    });
}

// MARK: the needle

void Desktop::setNeedleSound(bool on) { wantNeedleSound = on; setSetting(L"NeedleSound", on ? L"1" : L"0"); on ? playCrackle() : stopCrackle(); }
void Desktop::placeNeedle() {
    if (!stage || !holder) return;
    Rect r = stage->armPlace(); button.place(holder, shownRoom, needle.down(), {area.left + r.x0, area.top + r.y0, area.left + r.x1, area.top + r.y1});
    Rect n{}; auto edge = notes.size() > 1 ? stage->notePlace(n) : std::vector<POINT>(); if (edge.empty()) { pile.close(); return; }
    pile.place(holder, L"Show the next note", edge, {area.left + n.x0, area.top + n.y0, area.left + n.x1, area.top + n.y1});
}
/// The arm was clicked: up it goes and the music stops, or it lands, crackles, and the music starts.
void Desktop::touchNeedle() {
    if (!hasPlayer) { note("needle: no player"); return; }
    auto m = needle.touch(); note("needle: %s", m == NeedleState::Move::drop ? "drop" : m == NeedleState::Move::lift ? "lift" : "lift and pause"); policy.playing = needle.down(); cancel(dropTimer); cancel(patience);
    if (m == NeedleState::Move::drop) { policy.resting = false; look(); land(true); } else { stopCrackle(); if (m == NeedleState::Move::liftAndPause) tell(false); }
    refresh(true);
}
void Desktop::land(bool byHand) {
    cancel(dropTimer); bool moves = stage && policy.visible && !policy.reduceMotion;
    dropTimer = later(moves ? int(ArmMove::step * 1000) * (ArmMove::last + 1) : 1, [this, byHand] {
        dropTimer = 0; bool sound = wantNeedleSound && !asleep && !locked; if (sound) playCrackle();
        if (byHand) dropTimer = later(sound ? 1250 : 1, [this] { dropTimer = 0; needle.toldToPlay(); tell(true); });
    });
}
void Desktop::tell(bool on) {
    if (onNeedle) onNeedle(player, on);
    cancel(patience); patience = later(5000, [this, on] {        // it says so itself once it has
        patience = 0; if (needle.waitingFor() != on) return;
        note("needle: the player did not listen"); needle.giveUp(); policy.playing = needle.down(); if (!needle.down()) stopCrackle(); refresh(true);
    });
}

// MARK: drawing

/// Draws one change at a time and folds any that arrive meanwhile into one more, always from the latest covers.
void Desktop::redraw(unsigned parts, bool animated) { waiting |= parts; waitingAnimated = animated; if (!drawing) drawNext(); }
void Desktop::drawNext() {
    if (!waiting || !stage) { waiting = 0; return; }      // a room that opens later starts from the latest covers
    unsigned parts = std::exchange(waiting, 0u); bool animated = waitingAnimated; drawing = true;
    background([this, parts, animated, to = std::weak_ptr(stage), a = stage->assets, art = covers.art, old = covers.pile, track = covers.track, bars = wantBars, lit = wantBars && !stage->hasBars()] {
        Compositor c(a); auto p = std::make_shared<Patches>();
        if (parts & Parts::cover) { p->now = c.patch(Slot::now, art.get()); p->label = c.label(art.get()); }
        if (parts & Parts::pile) p->pile = c.patch(Slot::pile, old.get());
        if (parts & Parts::display) drawDisplay(c, *a, track, bars, lit, *p);
        post([this, p, animated, to] {
            drawing = false; if (!wantBars) p->bars = nullptr;
            if (auto s = to.lock(); s && s == stage) { s->show(*p, animated && sceneSeen && !asleep && !locked && !policy.reduceMotion); if (graphics) graphics->rest(); }
            drawNext();
        });
    });
}
/// Shows the words of this moment. The room is not lit again: only the shape of the letters changes.
void Desktop::drawLine(bool animated) {
    int mine = ++line; auto text = lyrics.words; if (!stage || !stage->assets->lyrics) return;
    note("lyrics %s", !text ? "none" : text->empty() ? "waiting" : "showing a line");       // never which words
    auto fades = [this, animated] { return animated && wordsSeen && !asleep && !locked && policy.mayFade(); };
    if (!text) { lit.reset(); icons.reset(); stage->lyrics(nullptr, nullptr, false, fades()); return; }
    if (text->empty() && lit) { stage->lyrics(nullptr, nullptr, true, fades()); return; }
    background([this, mine, fades, words = *text, to = std::weak_ptr(stage), a = stage->assets, on = lit, there = icons, s = stage, at = area] () mutable {
        Picture fog; bool first = !on; if (first) { on = readPicture(a->file("lyrics_on.png")); if (a->lyrics->finger) fog = readPicture(a->file("lyrics_fog.png")); }
        if (!there) there = std::make_shared<const std::vector<RECT>>(desktopIcons());       // once for each song
        std::vector<Box> covered; for (auto& all : {*there, taskbars()}) for (RECT r : all) covered.push_back(s->toScene({int(r.left - at.left), int(r.top - at.top), int(r.right - at.left), int(r.bottom - at.top)}));
        Picture p = on ? lyricsPicture(*a, *on, words, covered, [](const LyricsPage& p, const std::string& w) { return lyricsPen(p, w); }) : nullptr;
        post([this, mine, fades, to, on, fog, there, p, s = std::move(s)] {
            if (mine != line || s != stage) return;
            if (icons != there) note("words keep clear of %d icons", int(there->size()));
            lit = on; icons = there; stage->lyrics(p, fog, true, fades());
        });
    });
}
void Desktop::refresh(bool animated) {
    policy.displayAwake = !asleep && !locked; lyrics.show(wantLyrics && policy.displayAwake && wordsSeen && stage && stage->assets->lyrics); if (!stage) return;
    watch(policy.playing && policy.displayAwake);
    note("playing %d visible %d awake %d saver %d still %d resting %d plugged in %d: moving %d", policy.playing, policy.visible, policy.displayAwake, policy.lowPower, policy.reduceMotion, policy.resting, policy.pluggedIn, policy.mayMove());
    ear.follow(wantBars && policy.mayMove() ? std::optional(player) : std::nullopt);
    placeNeedle(); stage->update(policy.playing, policy.mayMove(), animated && policy.visible && policy.displayAwake && !policy.reduceMotion);
    if (landsHere() && !notes.empty() && sceneSeen && policy.displayAwake) drawNotes(true);
}

// MARK: being covered

/// Works out what can be seen past the other windows. Only the player moves, so only the player matters for the record.
void Desktop::look() {
    if (!stage || !hwnd) return;
    std::vector<Rect> over;
    EnumWindows([](HWND w, LPARAM p) -> BOOL {
        if (!IsWindowVisible(w) || IsIconic(w)) return TRUE;
        LONG_PTR x = GetWindowLongPtrW(w, GWL_EXSTYLE); DWORD pid = 0; GetWindowThreadProcessId(w, &pid); if (x & WS_EX_TRANSPARENT || pid == GetCurrentProcessId()) return TRUE;
        if (x & WS_EX_LAYERED) { BYTE a = 255; DWORD f = 0; if (!GetLayeredWindowAttributes(w, nullptr, &a, &f) || f & LWA_COLORKEY || (f & LWA_ALPHA && a < 255)) return TRUE; }      // see-through
        DWORD cloaked = 0; DwmGetWindowAttribute(w, DWMWA_CLOAKED, &cloaked, sizeof cloaked); if (cloaked) return TRUE;
        wchar_t c[32] = L""; GetClassNameW(w, c, 32); if (!lstrcmpW(c, L"Progman") || !lstrcmpW(c, L"WorkerW")) return TRUE;
        RECT r; if (FAILED(DwmGetWindowAttribute(w, DWMWA_EXTENDED_FRAME_BOUNDS, &r, sizeof r)) && !GetWindowRect(w, &r)) return TRUE;
        if (HRGN g = CreateRectRgn(0, 0, 0, 0)) { int k = GetWindowRgn(w, g); DeleteObject(g); if (k == COMPLEXREGION || k == NULLREGION) return TRUE; }      // cut to a shape
        reinterpret_cast<std::vector<Rect>*>(p)->push_back({int(r.left), int(r.top), int(r.right), int(r.bottom)}); return TRUE;
    }, LPARAM(&over));
    auto shows = [&](Rect m) { return isUncovered({m.x0 + int(area.left), m.y0 + int(area.top), m.x1 + int(area.left), m.y1 + int(area.top)}, over); };
    if (stage->assets->lyrics) wordsSeen = shows(stage->wordsPlace());
    bool player = shows(stage->moving()), any = isUncovered({int(area.left), int(area.top), int(area.right), int(area.bottom)}, over);
    if (player != policy.visible || any != sceneSeen) note("player %s", player ? "in view" : "covered");
    policy.visible = player; sceneSeen = any;
}
void Desktop::lookSoon() { if (!lookTimer) lookTimer = later(200, [this] { lookTimer = 0; bool was = policy.visible, words = wordsSeen, scene = sceneSeen; look(); if (policy.visible != was || wordsSeen != words || sceneSeen != scene) refresh(false); }); }
/// Listens for windows being moved only while music plays, so nothing wakes Spindle otherwise.
void Desktop::watch(bool on) {
    const DWORD range[][2] = {{EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND}, {EVENT_SYSTEM_MOVESIZEEND, EVENT_SYSTEM_MOVESIZEEND}, {EVENT_SYSTEM_MINIMIZESTART, EVENT_SYSTEM_MINIMIZEEND}, {0x8017, 0x8018}};   // the last is cloaking, for virtual desktops
    if (on == (hooks[0] != nullptr)) return;
    for (int i = 0; i < 4; i++) { if (hooks[i]) { UnhookWinEvent(hooks[i]); hooks[i] = nullptr; } if (on) hooks[i] = SetWinEventHook(range[i][0], range[i][1], nullptr, moved, 0, 0, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS); }
    if (on) { moved(nullptr, EVENT_SYSTEM_FOREGROUND, nullptr, 0, 0, 0, 0); return; }
    if (hookedWindow) UnhookWinEvent(hookedWindow);
    hookedWindow = nullptr; hookedThread = 0;
}
void CALLBACK Desktop::moved(HWINEVENTHOOK, DWORD event, HWND w, LONG object, LONG child, DWORD, DWORD) {
    Desktop* d = self; if (!d) return;
    if (event == EVENT_OBJECT_LOCATIONCHANGE && (object != OBJID_WINDOW || child || GetAncestor(w, GA_ROOT) != w)) return;     // carets and scrolling
    if (event == EVENT_SYSTEM_FOREGROUND) {     // maximising has no event of its own, so follow the window in front
        DWORD pid = 0, t = GetWindowThreadProcessId(GetForegroundWindow(), &pid);
        if (t != d->hookedThread) { if (d->hookedWindow) UnhookWinEvent(d->hookedWindow); d->hookedWindow = t && pid != GetCurrentProcessId() ? SetWinEventHook(EVENT_OBJECT_LOCATIONCHANGE, EVENT_OBJECT_LOCATIONCHANGE, nullptr, moved, pid, t, WINEVENT_OUTOFCONTEXT) : nullptr; d->hookedThread = d->hookedWindow ? t : 0; }
    }
    d->lookSoon();
}

// MARK: what Windows says

void Desktop::explorerRestarted() { attempts = 0; rebuildSoon(500); }
void Desktop::heard(UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_DISPLAYCHANGE: attempts = 0; rebuildSoon(400); break;
    case WM_SETTINGCHANGE:
        if (w == SPI_SETCLIENTAREAANIMATION) { readSettings(); refresh(false); }
        if (w == SPI_SETDESKWALLPAPER) rebuildSoon(1000);        // Explorer may have rearranged its layers
        break;
    case WM_WTSSESSION_CHANGE:
        if (w == WTS_SESSION_LOCK || w == WTS_CONSOLE_DISCONNECT) locked = true; else if (w == WTS_SESSION_UNLOCK || w == WTS_CONSOLE_CONNECT) locked = false; else break;
        look(); refresh(false); if (!locked) rebuildSoon(500);
        break;
    case WM_POWERBROADCAST:
        if (w == PBT_APMRESUMEAUTOMATIC) rebuildSoon(1500);
        if (w == PBT_POWERSETTINGCHANGE) {
            auto* s = reinterpret_cast<POWERBROADCAST_SETTING*>(l); DWORD v = s->DataLength >= 4 ? *reinterpret_cast<DWORD*>(s->Data) : 0; bool quiet = false;
            if (IsEqualGUID(s->PowerSetting, powerSource)) policy.pluggedIn = v == 0;
            else if (IsEqualGUID(s->PowerSetting, batterySaver)) policy.lowPower = v != 0;
            else if (IsEqualGUID(s->PowerSetting, displayState)) { asleep = v == 0; quiet = true; look(); }
            refresh(!quiet);
        }
        break;
    }
}
LRESULT CALLBACK Desktop::proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NCHITTEST) return HTTRANSPARENT;
    if (m == WM_ERASEBKGND) return 1;
    if (m == WM_PAINT) { ValidateRect(h, nullptr); return 0; }
    if (m == WM_NCDESTROY && self && self->hwnd == h && !self->closing) {      // Explorer closed and took our window with it
        self->hwnd = nullptr; note("the desktop went away"); post([] { if (self) { self->close(); self->explorerRestarted(); } });
    }
    return DefWindowProcW(h, m, w, l);
}
}
