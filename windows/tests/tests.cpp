// Runs everywhere: ./windows/build.sh test
#include "../src/core/canvas.h"
#include "../src/core/motion.h"
#include "../src/core/music.h"
#include "../src/core/pack.h"
#include "picture.h"
#include <cstdio>
#include <set>
#ifdef _WIN32
#include <objbase.h>
#endif
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
using namespace spindle;
static int failed = 0, checks = 0; static const char* current = "";
#define CHECK(x) do { checks++; if (!(x)) { failed++; std::printf("FAILED %s, line %d: %s\n", current, __LINE__, #x); } } while (0)
#define CLOSE(a, b, e) CHECK(std::fabs(double(a) - double(b)) <= (e))
struct Test { const char* name; void (*run)(); }; static std::vector<Test>& tests() { static std::vector<Test> t; return t; }
#define TEST(n) static void n(); static bool n##_ = (tests().push_back({#n, n}), true); static void n()
static std::string root;   // the repository
static std::string fixtures() { return root + "/app/Tests/Fixtures"; }
static std::string rooms() { return root + "/app/Sources/Spindle/Resources"; }
static PlayerState S(Player p, const char* id, bool on) { return {p, id ? std::optional(Track{id, "A", "B"}) : std::nullopt, on}; }
static Picture blank(int n) { return std::make_shared<Image>(n, n); }

TEST(music_lastStartedPlayerWins) {
    NowPlaying n; n.apply(S(Player::spotify, "s", true)); n.apply(S(Player::music, "m", true)); CHECK(n.current->player == Player::music);
    n.apply(S(Player::spotify, "s2", true)); CHECK(n.current->player == Player::music);     // was already playing: a new song does not take over
    n.apply(S(Player::music, "m", false)); CHECK(n.current == S(Player::spotify, "s2", true));
}
TEST(music_pauseAndQuitKeepTheTrack) {
    NowPlaying n; n.apply(S(Player::spotify, "s", true)); n.apply(S(Player::music, "m", false)); CHECK(n.current == S(Player::spotify, "s", true));
    n.apply(S(Player::spotify, "s", false)); CHECK(n.current == S(Player::spotify, "s", false));
    n.apply(S(Player::spotify, "s", true)); n.apply(S(Player::spotify, nullptr, false)); CHECK(!n.current->playing && n.current->track->title == "s");
}
TEST(music_knowsTheTwoPlayersOnly) {
    CHECK(playerFor("Spotify.exe") == Player::spotify); CHECK(playerFor("SpotifyAB.SpotifyMusic_zpdnekdrzrea0!Spotify") == Player::spotify);
    CHECK(playerFor("AppleInc.AppleMusicWin_nzyj5cx40ttqa!App") == Player::music); CHECK(!playerFor("Chrome")); CHECK(!playerFor("MSEdge")); CHECK(!playerFor(""));
}
TEST(music_readsAppleMusicsJoinedArtist) {
    auto t = readTrack(Player::music, "willow", "Taylor Swift — evermore (deluxe version)", ""); CHECK(t->artist == "Taylor Swift" && t->album == "evermore (deluxe version)");
    t = readTrack(Player::music, "N", "A", "B"); CHECK(t->artist == "A" && t->album == "B");
    t = readTrack(Player::spotify, "N", "A — B", ""); CHECK(t->artist == "A — B" && t->album.empty());
    CHECK(!readTrack(Player::spotify, "", "", "X"));
}
TEST(music_needleStaysDownBetweenSongs) {
    CHECK(isPlaying(Playback::playing, false)); CHECK(isPlaying(Playback::changing, true)); CHECK(!isPlaying(Playback::changing, false)); CHECK(!isPlaying(Playback::paused, true)); CHECK(!isPlaying(Playback::stopped, true)); CHECK(!isPlaying(Playback::closed, true));
}
TEST(power_movesOnlyWhenEverythingAllowsIt) {
    for (int i = 0; i < 32; i++) { PowerPolicy p; p.playing = i & 1; p.visible = i & 2; p.displayAwake = i & 4; p.lowPower = i & 8; p.reduceMotion = i & 16; CHECK(p.mayMove() == (i == 7)); }
    PowerPolicy p; p.playing = true; CHECK(p.mayMove()); p.resting = true; CHECK(!p.mayMove()); p.pluggedIn = true; CHECK(p.mayMove()); p.pluggedIn = false; CHECK(!p.mayMove());
    p.spinOnBattery = true; CHECK(p.mayMove()); p.pluggedIn = p.lowPower = true; CHECK(!p.mayMove());
}
TEST(power_spinStartsOnPlayAndEachNewSong) {
    SpinCue c; auto s = [](const char* i, bool on) { return S(Player::spotify, i, on); };
    CHECK(!c.starts(s("1", false))); CHECK(c.starts(s("1", true))); CHECK(!c.starts(s("1", true))); CHECK(c.starts(s("2", true))); CHECK(!c.starts(s("2", false))); CHECK(!c.starts(s("3", false))); CHECK(c.starts(s("3", true))); CHECK(!c.starts({}));
}
TEST(display_externalFirst) {
    DisplayInfo laptop{1, true, true, 5000000}, tv{2, false, false, 2000000}, big{3, false, false, 8000000};
    CHECK(chooseDisplay({laptop, tv}) == 2); CHECK(chooseDisplay({laptop}) == 1); CHECK(chooseDisplay({laptop, tv, big}) == 3); CHECK(!chooseDisplay({})); CHECK(chooseDisplay({{2, false, true, 1}, big}) == 2);
}
TEST(display_coveredOnlyWhenNothingShows) {
    Rect r{100, 100, 200, 200}; CHECK(isUncovered(r, {})); CHECK(!isUncovered(r, {{0, 0, 300, 300}})); CHECK(isUncovered(r, {{0, 0, 150, 300}})); CHECK(!isUncovered(r, {{0, 0, 150, 300}, {150, 0, 300, 300}}));
    CHECK(isUncovered(r, {{0, 0, 150, 300}, {151, 0, 300, 300}})); CHECK(isUncovered(r, {{120, 120, 180, 180}})); CHECK(!isUncovered({0, 0, 0, 0}, {})); CHECK(isUncovered(r, {{0, 0, 100, 300}}));
}

struct Desk {      // a keeper whose covers arrive when the test says so
    std::vector<std::pair<std::string, CoverKeeper::Done>> waiting; std::vector<unsigned> changes; CoverKeeper k;
    Desk() : k([this](const PlayerState& s, CoverKeeper::Done d) { waiting.push_back({s.track->title, d}); }, nullptr) { k.onChange = [this](unsigned p) { changes.push_back(p); }; }
    void go(const char* t, const char* album = nullptr) { k.follow({Player::spotify, Track{t, "A", album ? album : t}, true}); }
    void answer(const char* t, Picture p) { for (size_t i = 0; i < waiting.size(); i++) if (waiting[i].first == t) { auto d = waiting[i].second; waiting.erase(waiting.begin() + i); d(p); return; } CHECK(!"nobody asked"); }
};
TEST(cover_skippingWithinAnAlbumStillGetsItsCover) { Desk d; d.go("t1", "B"); d.go("t2", "B"); d.answer("t1", nullptr); d.answer("t2", blank(20)); CHECK(d.k.art && d.k.art->w == 20); }
TEST(cover_missingArtMovesTheOldOneToThePile) {
    Desk d; d.go("a"); d.answer("a", blank(20)); d.go("podcast"); d.answer("podcast", nullptr); CHECK(!d.k.art && d.k.pile->w == 20); CHECK((d.changes == std::vector<unsigned>{cover | display, cover | pile | display}));
    d.go("podcast"); d.answer("podcast", nullptr); CHECK(d.changes.size() == 2);
}
TEST(cover_goingBackIgnoresTheOneInBetween) { Desk d; d.go("a"); d.answer("a", blank(20)); d.go("b"); d.go("a"); d.answer("b", blank(30)); CHECK(d.k.art->w == 20 && d.changes.size() == 1); }
TEST(cover_songIsNamedOnlyWithItsCover) { Desk d; d.go("a"); CHECK(!d.k.track); d.answer("a", blank(20)); d.go("b"); CHECK(d.k.track->title == "a"); d.answer("b", blank(30)); CHECK(d.k.track->title == "b"); }
TEST(cover_nextSongOnTheAlbumRedrawsOnlyTheDisplay) { Desk d; d.go("a", "A"); d.answer("a", blank(20)); d.changes.clear(); d.go("a2", "A"); CHECK(d.changes == std::vector<unsigned>{display}); d.go("a2", "A"); CHECK(d.changes.size() == 1); }
TEST(cover_retryLoadsALateCover) { Desk d; d.go("a"); d.answer("a", nullptr); CHECK(!d.k.art); d.k.retry(); d.answer("a", blank(20)); CHECK(d.k.art); d.k.retry(); CHECK(d.waiting.empty()); }
TEST(cover_asksAgainForAStaleOrMissingPicture) {
    StaleCheck s; std::vector<uint8_t> one{1, 2, 3}, two{4, 5}; CHECK(!s.askAgain("a", one, false)); CHECK(s.askAgain("b", one, false)); CHECK(!s.askAgain("b", two, false));
    CHECK(s.askAgain("c", {}, false)); CHECK(!s.askAgain("c", {}, true)); CHECK(!s.askAgain("d", two, true)); CHECK(!s.askAgain("d", two, false));
}
TEST(cover_spotifyLogoIsCutOff) {
    auto p = std::make_shared<Image>(300, 300); for (int y = 0; y < 300; y++) for (int x = 0; x < 300; x++) { uint8_t* q = p->at(x, y); bool in = x >= 34 && x < 267 && y >= 1 && y < 234; q[0] = in ? uint8_t(x) : 0; q[1] = in ? uint8_t(y) : 0; q[2] = in ? 200 : 0; q[3] = in ? 255 : 0; }
    auto t = trimSpotify(p); CHECK(t->w == 233 && t->h == 233); CHECK(t->at(0, 0)[2] == 200 && t->at(232, 232)[2] == 200);
    auto full = std::make_shared<Image>(300, 300); for (size_t i = 0; i < full->px.size(); i++) full->px[i] = uint8_t(i * 7 / 300); CHECK(trimSpotify(full) == full);
    auto flat = blank(300); CHECK(trimSpotify(flat) == flat); auto big = blank(640); CHECK(trimSpotify(big) == big);
}

TEST(motion_pauseAndResumeKeepTheAngle) {
    Spin a = Spin{}.changing(Spin::full, 0, 1.2), b = a.changing(0, 5, 1.6); CLOSE(std::cos(b.at(5)), std::cos(a.at(5)), 1e-9); CLOSE(b.velocity(5), Spin::full, 1e-9);
    Spin c = b.changing(Spin::full, 9, 1.2); CLOSE(std::cos(c.at(9)), std::cos(b.at(6.6)), 1e-9); CLOSE(b.velocity(7), 0, 0);
}
TEST(motion_armTurnsBackFromWhereItIs) {
    Motion m; auto down = m.armPath(true, true, 0); CHECK(down.size() == 12 && down.front() == 0 && down.back() == 11); m.moveArm(true, down, 0); CHECK(m.armPath(true, true, 0.3).empty());
    auto back = m.armPath(false, true, 0.3); CHECK((back == std::vector<int>{4, 3, 2, 1, 0})); m.moveArm(false, back, 0.3); CLOSE(m.arm.length(), 0.375, 1e-9);
    CHECK((m.armPath(true, true, 0.3 + 0.16).front() == 2)); CHECK((m.armPath(true, false, 0.4) == std::vector<int>{11}));
}
TEST(motion_nothingJumpsHoweverOftenItIsInterrupted) {
    Motion m; double t = 0; int shown = 0; double angle = 0; bool on = false; unsigned r = 7;
    for (int i = 0; i < 2000; i++) {
        r = r * 1103515245 + 12345; double wait = (r >> 16 & 255) / 120.0;
        for (double s = 0; s < wait; s += 0.01) { int a = m.arm.at(t + s); CHECK(abs(a - shown) <= 1); shown = a; double g = m.spin.at(t + s), d = std::remainder(g - angle, 2 * M_PI); CHECK(std::fabs(d) < 0.04); angle = g; }
        t += wait; on = !on; m.moveArm(on, m.armPath(on, true, t), t); m.turnRecord(on, true, t);
    }
}
TEST(motion_repeatedRequestsChangeNothing) { Motion m; CHECK(m.turnRecord(true, true, 0)); CHECK(!m.turnRecord(true, true, 3)); CHECK(m.turnRecord(false, false, 4)); CLOSE(m.spin.ramp, 0, 0); }

TEST(room_listedInOrderWithNames) {
    auto all = Room::available(rooms()); CHECK(all.size() == 3 && all[0].title() == "Golden Hour" && all[1].title() == "Night City" && all[2].title() == "Lamplight");
    CHECK(Room::pick("city", all)->id == "city"); CHECK(Room::pick("gone", all)->id == "gold"); CHECK(!Room::pick("city", {}));
    for (auto& r : all) CHECK(readFile(r.folder + "/room.jpg").size() > 1000);
}
TEST(room_bestExportForTheDisplay) {
    auto pick = [](int w, int h) { return SceneAssets::best(rooms() + "/city", w, h)->width; };
    CHECK(pick(1920, 1080) == 1920); CHECK(pick(3840, 2160) == 1920); CHECK(pick(2560, 1600) == 2560); CHECK(pick(1920, 1200) == 2560); CHECK(pick(2256, 1504) == 2560); CHECK(pick(3440, 1440) == 1920); CHECK(!SceneAssets::best(rooms() + "/none", 1, 1));
}
TEST(room_labelLandsOnTheRecord) {
    for (auto& r : Room::available(rooms())) for (int w : {1920, 2560}) {
        auto a = SceneAssets::best(r.folder, w, w == 1920 ? 1080 : 1664); CHECK(a && a->width == w); auto m = a->labelPlane(); auto& q = a->quad("label");
        Point at[] = {{0, 256}, {256, 256}, {256, 0}, {0, 0}};
        for (int i = 0; i < 4; i++) { double x = at[i].x, y = at[i].y, k = x * m[3] + y * m[7] + m[15]; CLOSE((x * m[0] + y * m[4] + m[12]) / k, q[i].x, 0.01); CLOSE((x * m[1] + y * m[5] + m[13]) / k, a->height - q[i].y, 0.01); }
    }
}
TEST(room_unreadableExportIsRefused) { CHECK(!SceneAssets::open(fixtures())); CHECK(!SceneAssets::open("/nowhere")); }

static double difference(const Image& a, const Image& b) { if (a.w != b.w || a.h != b.h) return 999; double s = 0; for (size_t i = 0; i < a.px.size(); i++) if (i % 4 != 3) s += std::abs(int(a.px[i]) - b.px[i]); return s / (double(a.w) * a.h * 3); }
static Compositor small() { return Compositor(SceneAssets::open(fixtures() + "/640x416")); }
TEST(light_matchesBlender) {
    auto art = png::read(fixtures() + "/cover.png"); auto c = small();
    for (Slot s : {Slot::now, Slot::pile, Slot::display}) { double d = difference(*c.patch(s, art.get()), *png::read(fixtures() + "/truth_" + name(s) + ".png")); std::printf("  %s differs from Blender by %.2f of 255\n", name(s), d); CHECK(d <= 2); }
}
TEST(light_noArtIsPlainPaper) { auto p = small().patch(Slot::now, nullptr); const uint8_t* b = p->at(p->w / 2, p->h / 2); CHECK(b[2] > b[0] && b[2] > 40); }
TEST(light_wideArtIsCroppedToItsMiddle) {
    Image i(300, 100); for (int y = 0; y < 100; y++) for (int x = 0; x < 300; x++) { uint8_t* p = i.at(x, y); p[x >= 95 && x < 205 ? 1 : 2] = 255; p[3] = 255; }
    auto l = small().label(&i); for (int x : {20, 128, 236}) CHECK(l->at(x, 128)[1] > l->at(x, 128)[2]);
}
TEST(light_labelIsRound) { auto l = small().label(nullptr); CHECK(l->at(0, 0)[3] == 0 && l->at(128, 128)[3] == 255); }
TEST(light_resizeKeepsFlatColour) { Image i(50, 40); for (size_t k = 0; k < i.px.size(); k++) i.px[k] = k % 4 == 3 ? 255 : 90; for (int n : {7, 50, 333}) for (uint8_t b : fitted(i, n, n).px) CHECK(b == 90 || b == 255); }

TEST(words_fitTheDisplay) {
    auto w = [](const char* t, const char* a = "") { return SongDisplay::words(Track{t, a, ""}); };
    CHECK(w("Blinding Lights", "The Weeknd") == "BLINDING LIGHTS - THE WEEKND"); CHECK(w("Blinding Lights") == "BLINDING LIGHTS"); CHECK(w("Scared to Live", "Florence and the Machine") == "SCARED TO LIVE - FLORENCE AN…");
    CHECK(w("A Title of Twenty Six Chars", "Someone") == "A TITLE OF TWENTY SIX CHARS"); CHECK(w("This Is a Very Long Song Title Indeed", "X") == "THIS IS A VERY LONG SONG TIT…"); CHECK(w("Two\nLines") == "TWO LINES"); CHECK(SongDisplay::words({}) == "");
    CHECK(w("Déjà Vu", "Beyoncé") == "DÉJÀ VU - BEYONCÉ"); CHECK(w("Straße") == "STRASSE"); CHECK(w("Танцуй") == "ТАНЦУЙ"); CHECK(w("Ώρες ς") == "ΏΡΕΣ Σ");
}
TEST(words_lightUpInsideTheWindow) {
    auto lit = [](const Image& i) { std::set<int> x; for (int y = 0; y < i.h; y++) for (int c = 0; c < i.w; c++) if (i.at(c, y)[0] > 150) x.insert(c); return x; };
    int smooth = 0; auto f = [&](Image&, const std::string&) { smooth++; }; CHECK(lit(SongDisplay::draw({}, f)).empty());
    for (const char* t : {"Hi", "WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW", "Déjà Vu", "Танцуй", "Ça Ira – Žižek’s “Łódź” (Ünplugged) №", "ΩΜΕΓΑ", "e\u0301"}) { int was = smooth; auto x = lit(SongDisplay::draw(Track{t, t, ""}, f)); if (smooth > was) { CHECK(std::string(t).find("№") != std::string::npos); continue; } CHECK(!x.empty() && *x.begin() > 24 && *x.rbegin() < 2467); }
    int was = smooth; for (const char* t : {"夜に駆ける", "أغنية طويلة", "🔥"}) { SongDisplay::draw(Track{t, "", ""}, f); CHECK(++was == smooth); }
}

TEST(menu_saysWhatIsPlaying) {
    MenuState s; CHECK(s.title() == "Nothing playing"); s.track = Track{"Harlem", "Bill Withers", "Just As I Am"}; CHECK(s.title() == "Harlem" && s.artist() == "Bill Withers"); s.track->title = ""; CHECK(s.title() == "Just As I Am");
    MenuRow v{Item::visible, 0, {}}; CHECK(s.label(v) == "Hide Spindle"); s.shown = false; CHECK(s.label(v) == "Show Spindle");
}
TEST(menu_keysReachEverythingAndComeBack) {
    MenuLayout l(3); using K = MenuLayout::Key; CHECK(l.rows.size() == 8); std::set<int> seen; int at = -1; for (int i = 0; i < 6; i++) { at = l.move(at, K::down); seen.insert(at); } CHECK(seen.size() == 5 && at == 1);
    CHECK(l.move(1, K::right) == 2 && l.move(3, K::right) == 1 && l.move(1, K::left) == 3); CHECK(l.move(1, K::up) == 7 && l.move(7, K::down) == 1 && l.move(4, K::up) == 3 && l.move(5, K::left) == 5 && l.move(-1, K::up) == 7);
    for (auto& a : l.rows) for (auto& b : l.rows) if (&a != &b) CHECK(a.box.x >= b.box.x + b.box.w || b.box.x >= a.box.x + a.box.w || a.box.y >= b.box.y + b.box.h || b.box.y >= a.box.y + a.box.h);
}
TEST(menu_staysOnTheScreen) {
    Rect work{0, 0, 1920, 1032}; Rect r = placeMenu({1700, 1040, 1724, 1070}, work, 296, 340, 8); CHECK(r.y1 == 1024 && r.x0 > 1500); r = placeMenu({1900, 1040, 1919, 1070}, work, 296, 340, 8); CHECK(r.x1 == 1912);
    r = placeMenu({900, 0, 920, 40}, {0, 48, 1920, 1080}, 296, 340, 8); CHECK(r.y0 == 56); r = placeMenu({5, 900, 30, 920}, {48, 0, 1920, 1080}, 296, 340, 8); CHECK(r.x0 == 56); r = placeMenu({1000, 900, 1020, 920}, work, 296, 340, 8); CHECK(r.y1 == 892);
    r = placeMenu({-100, 1040, -80, 1070}, {-1920, 0, 0, 1032}, 296, 340, 8); CHECK(r.x1 == -8);
}
TEST(menu_trayIconHasClearCorners) { for (int n : {16, 20, 24, 32}) { Image i = trayIcon(n, true); CHECK(i.w == n && i.at(0, 0)[3] == 0 && i.at(int(7.4 * n / 18), int(10.2 * n / 18))[3] == 255); } }

// MARK: the installer's files

#ifndef _WIN32
TEST(packedFilesComeBackExactly) {
    Mapped m(root + "/windows/build/host/fixtures.pack"); auto* p = static_cast<const uint8_t*>(m.data()); auto k = Pack::open(p, m.size()); CHECK(k); if (!k) return;
    int kinds[3] = {}; uint64_t total = 0;
    for (auto& f : k->files) { std::vector<uint8_t> b; std::string want = readFile(root + "/app/Tests/Fixtures/" + f.path); CHECK(k->read(f, b)); CHECK(std::string(b.begin(), b.end()) == want); kinds[f.kind]++; total += b.size(); }
    CHECK(kinds[0] && kinds[2]); CHECK(total == k->total); CHECK(k->files.size() > 20); CHECK(k->find("cover.png")); CHECK(!k->find("nothing"));
}
TEST(aDamagedInstallerIsRefused) {
    std::string s = readFile(root + "/windows/build/host/fixtures.pack"); std::vector<uint8_t> v(s.begin(), s.end());
    CHECK(!Pack::open(v.data(), v.size() - 1)); CHECK(!Pack::open(v.data(), 10)); CHECK(!Pack::open(nullptr, 0)); v[25] ^= 1; CHECK(!Pack::open(v.data(), v.size())); v[25] ^= 1;
    auto k = Pack::open(v.data(), v.size()); CHECK(k); if (!k) return;
    unsigned seed = 7; for (auto& f : k->files) for (int i = 0; i < 6; i++) { seed = seed * 1103515245 + 12345; size_t at = f.at + (seed >> 8) % f.stored; uint8_t was = v[at]; v[at] ^= uint8_t(1 + (seed & 127)); std::vector<uint8_t> b; CHECK(!k->read(f, b)); v[at] = was; }
}
#endif
TEST(crcMatchesTheStandard) { CHECK(crc32of(reinterpret_cast<const uint8_t*>("123456789"), 9) == 0xcbf43926u); }

int main(int argc, char** argv) {
#ifdef _WIN32
    CoInitializeEx(nullptr, COINIT_MULTITHREADED); SetConsoleOutputCP(CP_UTF8);
#endif
    root = argc > 1 ? argv[1] : "."; std::string only = argc > 2 ? argv[2] : ""; int ran = 0;
    for (auto& t : tests()) if (std::string(t.name).find(only) != std::string::npos) { current = t.name; t.run(); ran++; }
    std::printf("%d tests, %d checks, %d failed\n", ran, checks, failed); return failed || !ran;
}
