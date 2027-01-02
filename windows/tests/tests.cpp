// Runs everywhere: ./windows/build.sh test
#include "../src/core/needle.h"
#include "../src/core/noteart.h"
#include "../src/core/record.h"
#include "../src/core/canvas.h"
#include "../src/core/levels.h"
#include "../src/core/lyrics.h"
#include "../src/core/lyricsart.h"
#include "../src/core/motion.h"
#include "../src/core/music.h"
#include "../src/core/pack.h"
#include "../src/core/updates.h"
#include "picture.h"
#include <cstdio>
#include <set>
#include <utility>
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
    CHECK(chooseDisplay({laptop, tv}) == 2); CHECK(chooseDisplay({laptop}) == 1); CHECK(chooseDisplay({laptop, tv, big}) == 3); CHECK(!chooseDisplay({}));
    DisplayInfo first{0, false, true, 8000000}, second{1, false, false, 2000000};       // a PC: every screen is a monitor
    CHECK(chooseDisplay({first, second}) == 1); CHECK(chooseDisplay({second, first}) == 1); CHECK(chooseDisplay({first}) == 0); CHECK(chooseDisplay({first, second, big}) == 3);
    CHECK(chooseDisplay({{1, true, false, 5000000}, {2, false, true, 1}}) == 2);          // a laptop whose monitor is the main screen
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
    auto all = Room::available(rooms()); CHECK(all.size() == 3 && all[0].title() == "Golden Hour" && all[1].title() == "Rainy Night" && all[2].title() == "Lamplight");
    CHECK(Room::pick("dusk", all)->id == "dusk"); CHECK(Room::pick("city", all)->id == "rain"); CHECK(Room::pick("gone", all)->id == "gold"); CHECK(!Room::pick("city", {}));
    for (auto& r : all) CHECK(readFile(r.folder + "/room.jpg").size() > 1000);
}
TEST(room_bestExportForTheDisplay) {
    auto pick = [](int w, int h) { return SceneAssets::best(rooms() + "/rain", w, h)->width; };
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

static void play(Levels& l, double hz, int pieces = 8, float loud = 0.3f, double rate = 44100) {
    int n = int(rate / 16); std::vector<float> s(size_t(n), 0); for (int p = 0; p < pieces; p++) { for (int i = 0; i < n; i++) s[size_t(i)] = loud * float(std::sin(2 * 3.14159265358979 * hz * (p * n + i) / rate)); l.hear(s.data(), n, rate); }
}
TEST(bars_lowNotesOnTheLeftHighOnesOnTheRight) {
    for (double rate : {44100., 48000., 96000.}) for (auto [hz, bar] : {std::pair{60., 0}, {600., 4}, {6500., 9}}) { Levels l; play(l, hz, 8, 0.3f, rate); CHECK(std::max_element(l.bars.begin(), l.bars.end()) - l.bars.begin() == bar); CHECK(l.bars[size_t(bar)] > 0.9f); CHECK(l.bars[size_t(bar ? 0 : 6)] < 0.2f); }
}
TEST(bars_fallAndDisappear) {
    auto any = [](const std::vector<bool>& d) { return std::find(d.begin(), d.end(), true) != d.end(); }; Levels none, quiet, l; play(none, 100, 8, 0); CHECK(!any(none.dots())); play(quiet, 600, 16, 0.02f); CHECK(quiet.bars[4] > 0.9f);
    play(l, 600); play(l, 600, 4, 0); CHECK(l.peaks[4] > l.bars[4] + 0.2f && l.peaks[4] < 1); CHECK(any(l.dots())); for (int i = 0; i < 40; i++) l.sink(0.062f); CHECK(!any(l.dots()));
    float odd[] = {NAN, INFINITY, 1}; l.hear(odd, 3, 44100); l.hear(odd, 0, 44100); l.hear(odd, 3, 0); for (float b : l.bars) CHECK(std::isfinite(b));
}
TEST(bars_wordsMakeRoom) {
    CHECK(SongDisplay::words(Track{"Blinding Lights", "The Weeknd", ""}, true) == "BLINDING LIGHTS - THE…"); int most = 0;
    Image d = SongDisplay::draw(Track{"WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW", "", ""}, nullptr, true); for (int y = 0; y < d.h; y++) for (int x = 0; x < d.w; x++) if (d.at(x, y)[0] > 150) most = std::max(most, x); CHECK(most > 1000 && most < SongDisplay::bars * SongDisplay::dot);
    int wide = 0; Image s = SongDisplay::draw(Track{"夜に駆ける", "", ""}, [&](Image& i, const std::string&) { wide = i.w; std::fill(i.px.begin(), i.px.end(), uint8_t(200)); }, true); CHECK(wide == SongDisplay::bars * SongDisplay::dot); CHECK(s.w == 178 * 14 && s.at(wide - 1, 5)[0] == 200 && s.at(wide + 7, 7)[0] == 60);
}
TEST(bars_lieOnTheEndOfTheDisplay) {
    auto a = SceneAssets::open(fixtures() + "/640x416"); Image all = SongDisplay::allLit(); auto whole = Compositor(a).patch(Slot::display, &all); auto b = BarsArt::make(*a, whole); CHECK(b); if (!b) return;
    Box d = a->box("display"); CHECK(b->box.x > d.x + d.w * 0.7 && b->box.x + b->box.w <= d.x + d.w && b->box.y >= d.y && b->box.y + b->box.h <= d.y + d.h); CHECK(!BarsArt::make(*a, nullptr));
    std::vector<bool> on(390); size_t shown = 0; for (uint8_t v : b->draw(on).px) shown += v; CHECK(!shown); on.assign(390, true); Image i = b->draw(on); for (size_t k = 0; k < b->dot.size(); k++) CHECK((i.px[k * 4 + 3] == 255) == (b->dot[k] >= 0));
    std::set<int> seen(b->dot.begin(), b->dot.end()); CHECK(seen.size() > 300);
}

TEST(menu_saysWhatIsPlaying) {
    MenuState s; CHECK(s.title() == "Nothing playing"); s.track = Track{"Harlem", "Bill Withers", "Just As I Am"}; CHECK(s.title() == "Harlem" && s.artist() == "Bill Withers"); s.track->title = ""; CHECK(s.title() == "Just As I Am");
    MenuRow v{Item::visible, 0, {}}; CHECK(s.label(v) == "Hide Spindle"); s.shown = false; CHECK(s.label(v) == "Show Spindle");
    CHECK(!s.lyrics); CHECK(s.label({Item::lyrics, 0, {}}) == "Show Lyrics"); CHECK(s.lyricsNote() == "Looks up each song on lrclib.net"); s.missing = true; CHECK(s.lyricsNote() == "No timed lyrics found for this song");
}
TEST(menu_keysReachEverythingAndComeBack) {
    MenuLayout l(3); using K = MenuLayout::Key; CHECK(l.rows.size() == 13); std::set<int> seen; int at = -1; for (int i = 0; i < 11; i++) { at = l.move(at, K::down); seen.insert(at); } CHECK(seen.size() == 10 && at == 1);
    CHECK(l.move(1, K::right) == 2 && l.move(3, K::right) == 1 && l.move(1, K::left) == 3); CHECK(l.move(1, K::up) == 12 && l.move(12, K::down) == 1 && l.move(4, K::up) == 3 && l.move(5, K::left) == 5 && l.move(-1, K::up) == 12);
    for (auto& a : l.rows) for (auto& b : l.rows) if (&a != &b) CHECK(a.box.x >= b.box.x + b.box.w || b.box.x >= a.box.x + a.box.w || a.box.y >= b.box.y + b.box.h || b.box.y >= a.box.y + a.box.h);
}
TEST(menu_newerVersionComesFirst) {
    using K = MenuLayout::Key; MenuLayout l(3, true), old(3); CHECK(l.rows[0].item == Item::update && l.rows[1].item == Item::song && l.rows.size() == old.rows.size() + 1 && l.lines.size() == old.lines.size() + 1 && l.height > old.height);
    CHECK(l.lines[0] > l.rows[0].box.y + l.rows[0].box.h && l.lines[0] < l.rows[1].box.y);
    CHECK(l.move(-1, K::down) == 0 && l.move(0, K::down) == 2 && l.move(2, K::up) == 0 && l.move(0, K::up) == 13 && l.move(13, K::down) == 0); CHECK(l.move(2, K::left) == 4 && l.move(4, K::right) == 2 && l.move(3, K::down) == 5 && l.move(5, K::up) == 4 && l.move(0, K::left) == 0);
    MenuLayout five(5, true); CHECK(five.move(2, K::down) == 5 && five.move(5, K::up) == 2 && five.move(4, K::down) == 7 && five.move(6, K::right) == 2); MenuLayout none(0, true); CHECK(none.move(0, K::down) == 2 && none.move(2, K::up) == 0);
    MenuState s; s.update = "1.2.0"; CHECK(s.label(l.rows[0]) == "Update to Spindle 1.2.0…"); CHECK(s.label({Item::checking, 0, {}}) == "Check for Updates"); CHECK(!s.isChecked({Item::checking, 0, {}}) && !s.isChecked(l.rows[0]) && !s.isChecked({Item::quit, 0, {}}));
}
TEST(needle_canBeClickedWhereItLies) {
    for (auto room : {"dusk", "gold", "rain"}) {
        auto up = NeedleShape::make(room, false, 400, 260), down = NeedleShape::make(room, true, 400, 260); CHECK(up && down); if (!up || !down) continue;
        CHECK(up->holds(up->x1, up->y1) && down->holds(down->x1, down->y1) && up->holds(up->x0, up->y0)); CHECK(!up->holds(down->x1, down->y1) && !down->holds(up->x1, up->y1) && !up->holds(5, 5) && !down->holds(395, 255));
    }
    CHECK(!NeedleShape::make("attic", true, 10, 10));
}
TEST(needle_agreesWithThePlayer) {
    using M = NeedleState::Move; NeedleState n; CHECK(n.touch() == M::drop && n.down()); CHECK(!n.player(false, 1) && n.down()); n.toldToPlay(); CHECK(!n.player(true, 5) && n.down() && !n.waitingFor());
    CHECK(n.touch() == M::liftAndPause && !n.down()); CHECK(!n.player(true, 6) && !n.down()); CHECK(!n.player(false, 7) && !n.waitingFor());
    NeedleState b; b.touch(); CHECK(b.touch() == M::lift && !b.down() && !b.waitingFor()); b.touch(); b.toldToPlay(); CHECK(b.touch() == M::liftAndPause);
    NeedleState c; c.touch(); c.toldToPlay(); c.giveUp(); CHECK(!c.down()); c.player(true, 9); c.touch(); c.giveUp(); CHECK(c.down());
    NeedleState d; CHECK(d.player(true, 10)); CHECK(!d.player(true, 20)); d.player(false, 30); CHECK(!d.player(true, 30.4)); d.player(false, 40); CHECK(d.player(true, 45));
}
TEST(menu_offersToInstallUpdates) {
    using K = MenuLayout::Key; MenuLayout l(3, true, true), old(3, true); CHECK(l.rows.size() == old.rows.size() + 1 && l.height > old.height); std::set<int> seen; int at = -1; for (int i = 0; i < 20; i++) seen.insert(at = l.move(at, K::down)); CHECK(seen.size() == l.rows.size() - 3);      // all but the song and two of the three rooms
    MenuState s; s.update = "1.2.0"; s.installs = true; MenuRow u{Item::update, 0, {}}, a{Item::automatic, 0, {}}; CHECK(s.label(u) == "Update to Spindle 1.2.0"); s.updating = true; CHECK(s.label(u) == "Updating to Spindle 1.2.0…"); CHECK(s.label(a) == "Install Updates Automatically" && !s.isChecked(a)); s.automatic = true; CHECK(s.isChecked(a));
    CHECK(!s.isOff(a) && !s.isOff(u)); auto top = [&](Item i) { return std::find_if(l.rows.begin(), l.rows.end(), [&](auto& r) { return r.item == i; })->box.y; }; CHECK(top(Item::login) < top(Item::automatic) && top(Item::automatic) < top(Item::checking) && top(Item::checking) < top(Item::visible));
    for (Item i : {Item::battery, Item::lyrics, Item::needle, Item::bars, Item::login, Item::automatic}) CHECK(isSwitch(i) && staysOpen(i));
    for (Item i : {Item::room, Item::send, Item::records, Item::update, Item::checking, Item::visible, Item::quit}) CHECK(!isSwitch(i));
    CHECK(staysOpen(Item::checking) && staysOpen(Item::update) && !staysOpen(Item::quit) && !staysOpen(Item::visible));
}
TEST(menu_saysWhatCameOfTheCheck) {
    using C = MenuState::Check; MenuState s; s.update = "1.7.0"; auto says = [&](C c, int p = -1) { s.check = c; s.percent = p; return s.label({Item::checking, 0, {}}); };
    CHECK(says(C::asking) == "Checking for Updates…" && says(C::current) == "Spindle Is Up to Date" && says(C::failed) == "Couldn’t Check, Try Again" && says(C::fetching, 45) == "Downloading Spindle 1.7.0… 45%" && says(C::fetching) == "Downloading Spindle 1.7.0…" && says(C::placing) == "Installing Spindle 1.7.0…" && says(C::open) == "Show the Installer");
}
TEST(updates_sayHowToCheckTheDownload) {
    auto read = [](const std::string& digest, const char* size = "65275235") { return Updates::read("1.0.0", std::string("{\"tag_name\":\"v1.1.0\",\"draft\":false,\"prerelease\":false,\"assets\":[{\"name\":\"Spindle-Setup.exe\",\"state\":\"uploaded\",\"size\":") + size + ",\"digest\":" + digest + "}]}"); };
    auto f = read("\"sha256:" + std::string(64, 'B') + "\""); CHECK(f && f->version == "1.1.0" && f->sha256 == std::string(64, 'b') && f->size == 65275235 && f->file() == "/neutrino225/spindle/releases/download/v1.1.0/Spindle-Setup.exe");
    for (std::string bad : {std::string("null"), std::string("\"md5:12\""), "\"sha256:" + std::string(63, 'a') + "\"", "\"sha256:" + std::string(64, 'g') + "\""}) { auto g = read(bad); CHECK(g && g->sha256.empty()); } CHECK(read("null", "-5")->size == 0);
}
TEST(tray_dotStandsApart) {
    for (int size : {16, 20, 24, 32}) for (bool white : {false, true}) {
        Image a = trayIcon(size, white), b = trayIcon(size, white, true); float k = size / 18.f;
        auto alpha = [&](const Image& i, float x, float y) { return int(i.at(std::min(size - 1, int(x * k)), std::min(size - 1, int(y * k)))[3]); };
        CHECK(alpha(b, 14.6f, 14.6f) == 255 && alpha(a, 14.6f, 14.6f) == 0); CHECK(alpha(b, 11.2f, 13.2f) < 100); CHECK(alpha(a, 15.4f, 6) == alpha(b, 15.4f, 6));
        for (size_t p = 0; p < b.px.size(); p += 4) CHECK(b.px[p] == (white ? b.px[p + 3] : 0));
    }
}

static std::string release(const std::string& tag, const std::string& file = "Spindle-Setup.exe", const std::string& state = "uploaded", const char* draft = "false", const char* early = "false") {
    return "{\"url\":\"https://example.com\",\"tag_name\":\"" + tag + "\",\"draft\":" + draft + ",\"prerelease\":" + early + ",\"author\":{\"id\":1},\"assets\":[{\"name\":\"Spindle.dmg\",\"state\":\"uploaded\",\"uploader\":{\"login\":\"x\"}},{\"name\":\"" + file + "\",\"state\":\"" + state + "\"}],\"body\":\"\"}";
}
TEST(updates_onlyAFinishedNewerVersionCounts) {
    auto n = [](const std::string& a) { return Updates::newer("1.9.0", a).value_or(""); };
    CHECK(n(release("v1.10.0")) == "1.10.0"); CHECK(n(release("v1.9.1")) == "1.9.1"); CHECK(n(release("v2.0.0")) == "2.0.0"); CHECK(n(release("v01.10.0")) == "1.10.0");
    for (const char* t : {"v1.9.0", "v1.8.9", "v0.99.99", "1.10.0", "V1.10.0", "v1.10", "v1.10.0.1", "v1.10.0-beta", "v1..0", "v.1.2", "v1.10.", "v1.-1.0", "v+2.0.0", "v 2.0.0", "v2.0.0 ", "v1.10.0/../../evil", "v9999999999999999999.0.0", "v२.0.0", "v", ""}) CHECK(n(release(t)).empty());
    CHECK(n(release("v2.0.0", "Other.exe")).empty()); CHECK(n(release("v2.0.0", "Spindle-Setup.exe", "starter")).empty()); CHECK(n(release("v2.0.0", "Spindle-Setup.exe", "uploaded", "true")).empty()); CHECK(n(release("v2.0.0", "Spindle-Setup.exe", "uploaded", "false", "true")).empty());
    CHECK(n(release("v2.0.0", "Spindle-Setup.exe", "uploaded", "null")).empty()); CHECK(n(release("v2.0.0", "Spindle-Setup.exe", "uploaded", "\"false\"")).empty());
    for (const char* a : {"", "<html>", "{}", "[]", "null", "{\"tag_name\":\"v2.0.0\"}", "{\"tag_name\":2}"}) CHECK(n(a).empty());
    std::string cut = release("v2.0.0"); CHECK(n(cut.substr(0, cut.size() - 1)).empty()); CHECK(!Updates::newer("", release("v2.0.0")));
    CHECK(Updates::page("1.10.0") == "https://github.com/neutrino225/spindle/releases/tag/v1.10.0");
}
namespace { struct Post {
    double t = 0, at = -1; std::function<void()> alarm; std::optional<std::string> answer = release("v1.2.0"); int asks = 0, changes = 0; bool slow = false; std::function<void(std::optional<std::string>)> waiting;
    Updates u{{[this] { return t; }, [this](double s, std::function<void()> f) { at = t + s; alarm = std::move(f); }, [this] { alarm = nullptr; }, [this](auto done) { asks++; if (slow) waiting = done; else done(answer); }}, "1.1.0"};
    Post() { u.onChange = [this] { changes++; }; }
    void run(double s) { double end = t + s; while (alarm && at <= end) { t = at; auto f = std::exchange(alarm, nullptr); f(); } t = end; }
}; }
TEST(updates_looksSoonThenOnceADay) {
    Post p; p.run(100); CHECK(!p.asks && !p.u.isOn()); p.u.turn(true); p.run(9); CHECK(!p.asks); p.run(2); CHECK(p.asks == 1 && p.u.available() == "1.2.0" && p.changes == 1);
    p.run(Updates::day - 5); CHECK(p.asks == 1); p.run(5); CHECK(p.asks == 2 && p.changes == 1); p.answer.reset(); p.run(Updates::day); CHECK(p.asks == 3 && p.u.available() == "1.2.0");      // still true while offline
    p.answer = release("v1.1.0"); p.run(Updates::day); CHECK(!p.u.available() && p.changes == 2);
}
TEST(updates_offAsksNothingAndOnStartsAgain) {
    Post p; p.u.turn(true); p.run(20); p.u.turn(false); CHECK(!p.u.available() && p.changes == 2); p.run(3 * Updates::day); CHECK(p.asks == 1); p.u.resumed(); p.run(3 * Updates::day); CHECK(p.asks == 1);
    p.u.turn(true); p.u.turn(true); p.run(11); CHECK(p.asks == 2 && p.u.available() == "1.2.0"); p.run(Updates::day); CHECK(p.asks == 3);
    p.slow = true; p.run(Updates::day); p.u.turn(false); p.waiting(p.answer); CHECK(!p.u.available());      // an answer that comes after switching off
    p.u.turn(true); p.waiting(p.answer); CHECK(!p.u.available());
}
TEST(updates_theButtonAlwaysAnswers) {
    using A = Updates::Answer; Post p; std::vector<A> got; auto check = [&] { p.u.check([&](A a) { got.push_back(a); }); return got.empty() ? A::none : got.back(); };
    CHECK(check() == A::newer && p.asks == 1 && p.u.available() == "1.2.0" && !p.u.isOn()); CHECK(!p.alarm);      // without the daily look, and without starting it
    p.answer.reset(); CHECK(check() == A::none && p.u.available() == "1.2.0"); for (const char* a : {"", "<html>", "{}", "{\"tag_name\":\"latest\"}"}) { p.answer = a; CHECK(check() == A::none); }
    p.answer = release("v1.1.0"); CHECK(check() == A::current && !p.u.available()); p.answer = release("v1.0.0"); CHECK(check() == A::current); CHECK(got.size() == 8);
    p.u.turn(true); p.run(20); int n = p.asks; p.answer = release("v1.3.0"); CHECK(check() == A::newer && p.asks == n + 1); p.run(Updates::day - 30); CHECK(p.asks == n + 1); p.run(30); CHECK(p.asks == n + 2);      // the daily look keeps its time
}
TEST(updates_afterSleep) {
    Post p; p.u.turn(true); p.u.resumed(); p.run(11); CHECK(p.asks == 1); p.t += 3600; p.u.resumed(); p.run(60); CHECK(p.asks == 1);
    p.t += 2 * Updates::day; p.u.resumed(); p.run(5); CHECK(p.asks == 1); p.run(6); CHECK(p.asks == 2); p.run(Updates::day); CHECK(p.asks == 3);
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

// MARK: lyrics. All the words here are made up for the tests.

static Lyrics L(const char* s) { auto l = Lyrics::read(s); CHECK(l); return l ? *l : Lyrics{}; }
TEST(lyrics_readTimes) {
    auto l = L("[ar:Somebody]\r\n[offset:+500]\n[00:02.5][01:10.25] <00:02.50>kettle <00:03.10>hums\nno time here\n[00:01]first [softly]\n[00:04.00] ♪ \n");
    CHECK((l.lines == std::vector<Lyrics::Line>{{0.5, "first [softly]"}, {2, "kettle hums"}, {3.5, ""}, {69.75, "kettle hums"}}));
    for (auto* s : {"just words\nwithout times", "", "[00:01.00]", "[", "[]", "[00:xx]a", "[-1:00]a", "[00:01", "\xff[00:01]\xff"}) CHECK(!Lyrics::read(s));
    CHECK(L("[00:01] a < b > c").lines[0].text == "a < b > c"); CHECK(L("[00:01]夜の窓").lines[0].text == "夜の窓");
}
TEST(lyrics_wordsAtAMoment) {
    auto w = L("[00:01.00]one\n[00:01.40]two\n[00:01.80]\n[00:30.00]late");
    CHECK(w.at(0).text == "" && *w.at(0).next == 1); CHECK(w.at(1).text == "one"); CHECK(w.at(1.5).text == "two"); CHECK(w.at(5).text == "" && *w.at(5).next == 30); CHECK(w.at(99).text == "late" && !w.at(99).next);
}
TEST(lyrics_scriptsAreToldApart) { CHECK(!L("[00:01]夜の窓").isInSouthAsianScript()); CHECK(L("[00:01]کھڑکی پر بارش").isInSouthAsianScript()); CHECK(L("[00:01]बारिश गाती है").isInSouthAsianScript()); }
TEST(lyrics_namesMatchWithoutAccentsOrCase) {
    CHECK(letters("Café  ＮＯＩＲ, No. 7!") == "cafenoirno7"); CHECK(letters("Cafe\u0301") == "cafe"); CHECK(letters("ŁÓDŹ") == "lodz"); CHECK(letters("Зима") == letters("ЗИМА")); CHECK(letters("♪ … 🎵 ~").empty()); CHECK(letters("夜・窓") == "夜窓"); CHECK(letters("Phượng") == "phuong");
}
TEST(json_readsAnswersAndRefusesTheRest) {
    auto j = Json::read(R"({"a":"x\"\u00e9\ud83c\udfb5\n","b":[1,-2.5e1,null,true],"c":{}})"); CHECK(j); if (!j) return;
    CHECK(j->word("a") == "x\"é🎵\n"); CHECK(j->get("b")->list.size() == 4 && j->get("b")->list[1].number == -25); CHECK(j->word("none").empty());
    for (auto* s : {"", "<html>", "{", "[", "\"", "{\"a\"", "{\"a\":", "\"\\", "\"\\u12", "\"\\q\"", "[1] x", "[[[[[[[[[[[1]]]]]]]]]]]", "nul"}) CHECK(!Json::read(s));
    CHECK(Json::read("\"\\ud800\"")->text == "\xEF\xBF\xBD"); std::string good = R"({"a":[{"b":"\u00e9"},2]})"; for (size_t i = 0; i < good.size(); i++) CHECK(!Json::read(good.substr(0, i)));
}
TEST(library_isAskedOnlyAboutTheSong) {
    CHECK(library::exact({"Salt + Tide & Co", "Nobody", ""}, 201.6) == "/api/get?track_name=Salt%20%2B%20Tide%20%26%20Co&artist_name=Nobody&duration=202"); CHECK(library::exact({"é", "A", "B"}, {}) == "/api/get?track_name=%C3%A9&artist_name=A&album_name=B");
    CHECK((library::searches({"Paper Moon (From \"A Film\")", "Composer", "A Film"}) == std::vector<std::string>{"/api/search?track_name=Paper%20Moon&artist_name=Composer", "/api/search?track_name=Paper%20Moon", "/api/search?q=Paper%20Moon%20Composer"}));
    for (auto [a, b] : {std::pair{"Paper Moon (From \"A Film\") [Live]", "Paper Moon"}, {"Low Tide - Remastered 2011", "Low Tide"}, {"(Untitled)", "(Untitled)"}, {"Lo-Fi", "Lo-Fi"}, {"(Not) Today", "Today"}, {"A (b", "A (b"}, {"- x", "- x"}}) CHECK(library::plain(a) == b);
    CHECK(!library::read("<html>")); CHECK(library::read("[]")->empty());
}
struct Row { const char *title, *artist; double length; const char* lrc; };       // length 0: not given
static std::string json(const std::vector<Row>& rows) {
    auto q = [](std::string s) { std::string o = "\""; for (char c : s) { if (c == '"' || c == '\\') o += '\\'; if (c == '\n') o += "\\n"; else o += c; } return o + "\""; };
    std::string s = "["; for (auto& r : rows) s += std::string(s.size() > 1 ? "," : "") + "{\"trackName\":" + q(r.title) + ",\"artistName\":" + q(r.artist) + ",\"albumName\":null,\"duration\":" + (r.length ? std::to_string(r.length) : "null") + ",\"syncedLyrics\":" + (r.lrc ? q(r.lrc) : "null") + "}";
    return s + "]";
}
TEST(library_takesOnlyTheSameSong) {
    Track t{"Paper Moon (From \"A Film\")", "Composer", "A Film"};
    auto pick = [&](const std::vector<Row>& rows) { auto a = library::read(json(rows)); CHECK(a); auto p = library::pick(*a, t, 200); return p ? p->lyrics.lines[0].text : std::string("-"); };
    CHECK(pick({{"Paper Moon", "Someone", 230, "[00:01]long"}, {"Paper Moon Two", "Composer", 200, "[00:01]other"}, {"Paper Moon", "Composer", 200, nullptr}, {"Paper Moon", "Composer", 0, "[00:01]unknown"}}) == "-");      // wrong length, wrong title, no times, no length
    CHECK(pick({{"PAPER MOON", "Singer", 200, "[00:01]singer"}, {"Paper Moon - Film Version", "Singer, Composer", 201, "[00:01]both"}}) == "both"); CHECK(pick({{"Paper Moon", "Singer", 201, "[00:01]singer"}}) == "singer");
    CHECK(pick({{"Paper Moon", "Composer", 200, "[00:01]बारिश गाती है"}, {"Paper Moon", "Singer", 201, "[00:01]baarish gaati hai"}}) == "baarish gaati hai"); CHECK(pick({{"Paper Moon", "Composer", 200, "[00:01]बारिश गाती है"}}) == "बारिश गाती है");       // better than nothing
    CHECK(pick({{"Paper Moon", "Composer", 208.5, "[00:01]longer ending"}}) == "longer ending"); CHECK(pick({{"Paper Moon", "Stranger", 208.5, "[00:01]no"}}) == "-");       // too loose without the artist or album
    CHECK(pick({{"Paper Moon", "Composer", 235, "[00:01]far"}, {"Paper Moon", "Composer", 182, "[00:01]nearer"}}) == "nearer"); CHECK(pick({{"Paper Moon", "Composer", 250, "[00:01]no"}}) == "-");
    CHECK(pick({{"Paper Moon", "Composer", 207.5, "[00:01]cut in its last line\n[03:21]end"}}) == "cut in its last line"); CHECK(pick({{"Paper Moon", "Composer", 208.5, "[00:01]no\n[03:25]sung after the end"}}) == "-");
    CHECK(pick({{"Paper Moon (Reprise)", "Composer", 200, "[00:01]no"}, {"Paper Moon - Lo-Fi Mix", "Composer", 200, "[00:01]no"}}) == "-");        // another version
    CHECK(pick({{"Paper Moon", "Composer", 208, "[00:01]english"}, {"Paper Moon", "Composer", 200, "[00:01]बारिश गाती है"}}) == "बारिश गाती है");       // the right timing matters more
}
TEST(library_searchesNoFurtherThanItMust) {
    Track t{"Paper Moon", "Composer", ""}; std::vector<std::string> asked; std::vector<library::Reply> replies; auto get = [&](const std::string& p) { asked.push_back(p); return asked.size() <= replies.size() ? replies[asked.size() - 1] : library::Reply{}; };
    auto look = [&](std::vector<library::Reply> r, std::optional<double> length = 200) { asked.clear(); replies = std::move(r); return library::look(t, length, get); };
    auto one = [](const char* lrc) { std::string s = json({{"Paper Moon", "Composer", 200, lrc}}); return library::Reply{200, s.substr(1, s.size() - 2)}; }; auto many = [](std::vector<Row> r) { return library::Reply{200, json(r)}; };
    auto f = look({one("[00:01]one")}); CHECK(!f.failed && f.lyrics && asked.size() == 1);
    f = look({one(nullptr), many({{"Paper Moon", "Composer", 201, "[00:01]two"}})}); CHECK(f.lyrics && f.lyrics->lines[0].text == "two" && asked.size() == 2);
    f = look({{404, ""}, many({}), many({}), many({{"Paper Moon", "Composer", 206, "[00:01]three"}})}); CHECK(f.lyrics && f.lyrics->lines[0].text == "three" && asked.size() == 4);
    f = look({{404, ""}, many({}), many({}), many({})}); CHECK(!f.failed && !f.lyrics); f = look({{404, ""}}, std::nullopt); CHECK(!f.failed && !f.lyrics && asked.size() == 1);
    f = look({{503, ""}}); CHECK(f.failed && asked.size() == 1); f = look({{0, ""}}); CHECK(f.failed); f = look({{200, "<html>"}}); CHECK(f.failed); f = look({{404, ""}, {500, ""}}); CHECK(f.failed);
    f = look({one("[00:01]बारिश"), {500, ""}, many({{"Paper Moon", "X", 230, "[00:01]no"}}), many({})}); CHECK(!f.failed && f.lyrics && f.lyrics->lines[0].text == "बारिश");
    f = look({one("[00:01]बारिश"), many({{"Paper Moon", "Composer", 200, "[00:01]baarish"}})}); CHECK(f.lyrics && f.lyrics->lines[0].text == "baarish" && asked.size() == 2);
}

using Report = SongClock::Report;
TEST(clock_countsOnFromTheLastReport) {
    SongClock c; CHECK(!c.at(0)); c.playing(true, 100); c.heard({0, 200, 30, 1, 5}, 100); CLOSE(c.at(100)->position, 35, 1e-9); CLOSE(c.at(110)->position, 45, 1e-9); CHECK(c.at(100)->duration == 200);
    c.heard({0, 200, 30, 1, 25}, 120); CLOSE(c.at(120)->position, 55, 1e-9);        // the same report read again
    c.heard({0, 200, 90, 2, 0}, 121); CLOSE(c.at(122)->position, 91, 1e-9);         // moved by hand
}
TEST(clock_pauseHoldsThePlace) {
    SongClock c; c.playing(true, 0); c.heard({0, 200, 10, 1, 0}, 0); c.playing(false, 5); CLOSE(c.at(60)->position, 15, 1e-9); c.playing(true, 60); CLOSE(c.at(62)->position, 17, 1e-9);      // a player that says nothing about it
    c.playing(false, 62); c.heard({0, 200, 17.2, 2, 0}, 62.1); c.playing(true, 100); CLOSE(c.at(101)->position, 18.2, 1e-9);      // and one that does
    SongClock p; p.heard({0, 200, 40, 9, 3600}, 0); CLOSE(p.at(5)->position, 40, 1e-9);          // opened while paused
}
TEST(clock_saysNothingRatherThanGuess) {
    for (Report r : {Report{0, 0, 0, 0, 0}, {0, 0, 5, 1, 0}, {0, 200, 5, 0, 0}, {0, 200, 5, 1, -60}}) { SongClock c; c.playing(true, 0); c.heard(r, 0); CHECK(!c.at(0)); }
    SongClock c; c.playing(true, 0); c.heard({0, 200, 190, 1, 0}, 0); CHECK(c.at(10)); CHECK(!c.at(12));      // past the end
    c.heard({10, 210, 20, 2, 0}, 20); CLOSE(c.at(20)->position, 10, 1e-9); CHECK(c.at(20)->duration == 200);
}
TEST(clock_neverUsesTheSongBefore) {
    SongClock c; c.playing(true, 0); c.heard({0, 200, 90, 1, 0}, 0); c.song(10); CHECK(!c.at(10)); c.heard({0, 200, 90, 1, 10}, 10); CHECK(!c.at(10)); c.heard({0, 180, 0, 2, 0}, 10.3); CLOSE(c.at(11)->position, 0.7, 1e-9);
    c.heard({0, 150, 0, 3, 0}, 50); c.song(50.2); CLOSE(c.at(51)->position, 1, 1e-9);      // the report came just before the name
    c.heard({0, 170, 3, 4, 0}, 60); c.song(60.1); CLOSE(c.at(61)->position, 4, 1e-9);        // another length, so another song
    c.heard({0, 170, 90, 5, 0}, 70); c.song(70.5); CHECK(!c.at(71));       // moved along the old song, then skipped
    c.heard({0, 160, 0, 6, 0}, 71); c.heard({0, 160, 5, 7, 0}, 76); c.song(76.1); CHECK(!c.at(77));
}

/// A player, a library and a clock that go only as fast as the test says.
struct Studio {
    double now = 1000; std::function<void()> alarm; double due = 0; int asks = 0, quiet = 0, failures = 0, wakes = 0; std::optional<double> base; double since = 0; double takes = 0;
    std::vector<std::pair<double, std::function<void()>>> soon; std::map<std::string, Lyrics> book; std::vector<std::string> asked, seen; LyricsFollower f;
    explicit Studio(double patience = 0.01) : f([this, patience] {
        LyricsFollower::World w; w.now = [this] { return now; }; w.wake = [this](double s, std::function<void()> g) { CHECK(s > 0); alarm = std::move(g); due = now + s; }; w.sleep = [this] { alarm = nullptr; }; w.quiet = [this] { quiet++; };
        w.ask = [this](const PlayerState&, auto done) { asks++; soon.push_back({now, [this, done] { done(point()); }}); };
        w.look = [this](const Track& t, std::optional<double>, auto done) { asked.push_back(t.title); library::Found r; if (failures > 0) { failures--; r.failed = true; } else if (book.count(t.title)) r.lyrics = book[t.title]; soon.push_back({now + takes, [done, r] { done(r); }}); };
        w.patience = patience; return w; }()) { f.onChange = [this] { seen.push_back(f.words ? *f.words : "-"); }; f.show(true); quiet = 0; }
    std::optional<PlayPoint> point() const { return base ? std::optional(PlayPoint{*base + now - since, now, 60}) : std::nullopt; }
    void move(std::optional<double> to) { base = to; since = now; }
    void run(double s) {
        for (double end = now + s;;) {
            size_t k = soon.size(); for (size_t i = 0; i < soon.size(); i++) if (soon[i].first <= end && (k == soon.size() || soon[i].first < soon[k].first)) k = i;
            bool ring = alarm && due <= end && (k == soon.size() || due < soon[k].first);
            if (ring) { now = std::max(now, due); auto g = std::move(alarm); alarm = nullptr; wakes++; g(); }
            else if (k < soon.size()) { now = std::max(now, soon[k].first); auto g = std::move(soon[k].second); soon.erase(soon.begin() + long(k)); g(); }
            else { now = end; return; }
        }
    }
    void play(const char* t, bool on = true) { f.follow(S(Player::spotify, t, on)); }
};
static const char* quick = "[00:01.00]one\n[00:01.40]two\n[00:01.80]\n[00:30.00]late";
TEST(follower_linesArriveInTurn) {
    Studio s; s.book["a"] = L(quick); s.move(0.6); s.play("a"); s.run(1.3); CHECK((s.seen == std::vector<std::string>{"", "one", "two", ""})); CHECK(s.wakes == 4);       // one before asking, one for each line
    s.run(20); CHECK(s.wakes == 4); s.run(10); CHECK(s.f.words == "late"); CHECK(!s.alarm);        // it sleeps all the way in between
}
TEST(follower_pauseStopsEverythingAndKeepsTheLine) {
    Studio s; s.book["a"] = L(quick); s.move(0.9); s.play("a"); s.run(0.1); CHECK(s.f.words == "one"); s.play("a", false); int n = s.asks; s.run(60); CHECK(s.f.words == "one"); CHECK(s.asks == n && !s.alarm && s.quiet == 1);
    s.move(1.0); s.play("a"); s.run(0.4); CHECK(s.f.words == "two");
}
TEST(follower_jumpsWithinTheSong) {
    Studio s; s.book["a"] = L(quick); s.move(1.0); s.play("a"); s.run(0.1); s.move(40); s.f.moved(*s.point()); CHECK(s.f.words == "late"); s.move(1.0); s.f.moved(*s.point()); CHECK(s.f.words == "one"); CHECK(s.asked.size() == 1);
    int w = s.wakes; for (int i = 0; i < 3; i++) { s.run(0.05); s.f.moved(*s.point()); } CHECK(s.wakes == w); s.run(0.3); CHECK(s.f.words == "two");        // reports that agree change nothing
}
TEST(follower_skippingAsksOnlyForTheLastSong) {
    Studio s(0.08); s.book["c"] = L(quick); s.move(1.0); for (auto* t : {"a", "b", "c"}) { s.play(t); s.run(0.01); } s.move(1.0); s.run(0.15); CHECK(s.asked == std::vector<std::string>{"c"}); CHECK(s.f.words == "one"); s.play("d"); CHECK(!s.f.words);       // the old song's words go at once
}
TEST(follower_oneLookupHoweverOftenThePlayerSpeaks) {
    Studio s; s.takes = 5; s.book["a"] = L(quick); s.move(1.0); s.play("a"); for (int i = 0; i < 5; i++) { s.run(0.5); s.play("a"); } CHECK(s.asked.size() == 1); s.move(29); s.run(6); CHECK(s.f.words == "late");
    s.play("b"); s.run(1); s.play("a"); CHECK(!s.f.words); s.move(1.0); s.run(0.1); CHECK(s.f.words == "one"); s.run(10); CHECK(s.f.words == "" && s.asked.size() == 2 && !s.f.isMissing()); s.play("b"); CHECK(s.f.isMissing());       // an answer for a song that has gone is kept for its return
}
TEST(follower_noLyricsAdvertsAndUnknownPosition) {
    Studio s; s.book["x"] = L(quick); s.move(1.0); s.play("a"); s.run(1); CHECK(!s.f.words && s.f.isMissing()); s.play("a"); s.run(1); s.play("Advertisement"); s.run(1); CHECK(s.asked == std::vector<std::string>{"a"});       // a miss is remembered and an advert is never sent
    s.move({}); s.play("x"); s.run(1); CHECK(!s.f.words && s.asked.size() == 1); s.move(1.0); s.f.moved(*s.point()); s.run(0.1); CHECK(s.f.words == "one");       // better none than the wrong line, until the player says
    CHECK(!isSong({"An episode", "A show", ""}, 3600)); CHECK(!isSong({"", "A", ""})); CHECK(isSong({"a", "b", ""}, 200));
}
TEST(follower_offlineTriesTwiceMore) {
    Studio s; s.book["a"] = L("[00:01.00]one\n[00:59.00]late"); s.failures = 3; s.move(1.0); s.play("a"); s.run(5); CHECK(s.asked.size() == 3 && !s.f.words && !s.f.isMissing()); s.run(20); CHECK(s.asked.size() == 3 && !s.alarm);
    s.f.show(false); s.f.show(true); s.run(0.1); CHECK(s.f.words == "one");
}
TEST(follower_outOfSightNothingIsAskedOrChanged) {
    Studio s; s.f.show(false); s.book["a"] = L(quick); s.move(0.9); s.play("a"); s.run(5); CHECK(s.asks == 0 && s.asked.empty() && s.seen.empty()); s.move(0.9); s.f.show(true); s.run(0.1); CHECK(s.f.words == "one"); s.f.show(false); size_t n = s.seen.size(); s.run(60); CHECK(s.seen.size() == n && !s.alarm);
}
TEST(follower_switchingOffTakesTheWordsAway) { Studio s; s.book["a"] = L(quick); s.move(1.0); s.play("a"); s.run(0.1); s.f.clear(); CHECK(!s.f.words); s.f.show(false); CHECK(!s.alarm); }
TEST(follower_goesBeyondTheEndWithoutWords) { Studio s; s.book["a"] = L("[00:01]one\n[00:30]late\n[01:05]never"); s.move(31); s.play("a"); s.run(0.1); CHECK(s.f.words == "late"); s.run(40); CHECK(!s.f.words); }

/// Letters as plain blocks, so that the layout can be tested without fonts.
static Pen blocks(const LyricsPage& p, const std::string&) {
    double em = p.letters; auto wide = [em](char32_t c) { return c == ' ' ? em * 0.3 : em * 0.55; };
    return {[wide](const std::string& s) { double w = 0; for (char32_t c : decodeUtf8(s)) w += wide(c); return w; },
            [wide, em](Mask& m, const std::string& s, const std::array<double, 6>& t) {
                double x = 0, det = t[0] * t[3] - t[1] * t[2]; std::vector<std::pair<double, double>> on; for (char32_t c : decodeUtf8(s)) { if (c != ' ') on.push_back({x + em * 0.05, x + wide(c) - em * 0.05}); x += wide(c); }
                for (int y = 0; y < m.h; y++) for (int i = 0; i < m.w; i++) { double X = i + 0.5 - t[4], Y = y + 0.5 - t[5], a = (X * t[3] - Y * t[2]) / det, b = (Y * t[0] - X * t[1]) / det; if (b > -em * 0.7 && b < em * 0.2) for (auto& q : on) if (a > q.first && a < q.second) { m.px[size_t(y) * m.w + i] = 255; break; } } }};
}
static std::vector<std::shared_ptr<const SceneAssets>> everyRoom() { std::vector<std::shared_ptr<const SceneAssets>> o; for (auto* r : {"rain", "gold", "dusk"}) for (auto* s : {"2560x1664", "1920x1080"}) { auto a = SceneAssets::open(rooms() + "/" + r + "/" + s); CHECK(a); if (a) o.push_back(a); } return o; }
static Rect inkOf(const Mask& m) { Rect r{m.w, m.h, 0, 0}; for (int y = 0; y < m.h; y++) for (int x = 0; x < m.w; x++) if (m.px[size_t(y) * m.w + x] > 128) r = {std::min(r.x0, x), std::min(r.y0, y), std::max(r.x1, x + 1), std::max(r.y1, y + 1)}; return r; }
// The examples must keep their line ends on Windows: see .gitattributes.
TEST(record_linksSayTheSameEverywhere) {
    auto split = [](const std::string& s, char by) { std::vector<std::string> o(1); for (char c : s) if (c == by) o.emplace_back(); else o.back() += c; return o; }; int n = 0;
    for (auto& l : split(readFile(fixtures() + "/records.txt"), '\n')) {
        if (l.empty() || l[0] == '#') continue;
        auto f = split(l, '\t'); n++;
        if (f[0] == "read" && f.size() == 3) { auto r = Record::read(f[1]); bool ok = (r ? r->fragment() : "nothing") == f[2]; if (!ok) std::printf("  %s\n", l.c_str()); CHECK(ok); if (r) CHECK(Record::read(r->fragment()) == r && Record::link("spindle://record?" + f[1]) == r); }
        else if (f[0] == "same" && f.size() == 6) { auto r = *Record::read("t=x"); r.title = f[1]; r.artist = f[2]; bool ok = r.isSame({f[3], f[4], ""}) == (f[5] == "yes"); if (!ok) std::printf("  %s\n", l.c_str()); CHECK(ok); }
        else CHECK(false);
    }
    CHECK(n > 20);
    CHECK(Record::link("SPINDLE://Record/?t=Harlem")); for (auto* bad : {"spindle://record", "spindle://else?t=x", "https://record?t=x", "t=x", "", "spindle://record?a=x"}) CHECK(!Record::link(bad));
}
TEST(record_opensInEitherPlayer) {
    auto r = *Record::read("t=100%25%20%26&a=Bill%20Withers"); CHECK(r.place(Player::spotify, false) == "spotify:search:100%25%20%26%20Bill%20Withers" && r.place(Player::music, true) == "https://music.apple.com/us/search?term=100%25%20%26%20Bill%20Withers");
    r = *Record::read("t=x&s=3n3Ppam7vgaVa1iaRUc9Lp&m=1440"); CHECK(r.place(Player::spotify, false) == "spotify:track:3n3Ppam7vgaVa1iaRUc9Lp" && r.place(Player::spotify, true) == "https://open.spotify.com/track/3n3Ppam7vgaVa1iaRUc9Lp" && r.place(Player::music, false) == "music://music.apple.com/us/song/1440");
}
TEST(shelf_keepsNotesAndForgetsTheRest) {
    Shelf s; auto a = *Record::read("t=Harlem&a=Bill%20Withers&n=one"), b = *Record::read("t=Harlem&a=Bill%20Withers&n=two"), c = *Record::read("t=Other"); Track t{"Harlem (Live)", "Bill Withers", ""};
    s.add(a); s.add(b); s.add(c); CHECK(s.fresh() == 3 && s.notes(t) == std::vector({b, a})); CHECK(Shelf(s.text()).all == s.all); s.add(a); CHECK(s.all.size() == 3 && s.notes(t)[0] == a);
    CHECK(s.played(t) && !s.played(t) && s.fresh() == 1); CHECK(!s.played({"Other", "", ""}) && s.all.size() == 2); s.remove(a); CHECK(s.notes(t) == std::vector({b})); CHECK(Shelf("rubbish\n*\n\n*t=x\n").all.size() == 1);
    for (int i = 0; i < 120; i++) { s.add(*Record::read("t=" + std::to_string(i))); }
    CHECK(s.all.size() == 100);
}
TEST(menu_listsRecords) {
    using K = MenuLayout::Key; MenuLayout with(3, false, false, true), old(3); CHECK(with.rows.size() == old.rows.size() + 1); MenuState s; CHECK(s.isOff({Item::send, 0, {}})); s.track = Track{"a", "b", "c"}; CHECK(!s.isOff({Item::send, 0, {}}));
    for (int i = 0; i < 9; i++) s.records.push_back({*Record::read("t=S" + std::to_string(i) + (i ? "&a=A&b=Maya" : "")), i == 0});
    auto l = MenuLayout::page(MenuLayout::onPage, true); CHECK(l.rows.size() == 16 && l.rows[0].item == Item::back && l.rows.back().item == Item::older); CHECK(l.move(-1, K::down) == 0 && l.move(0, K::down) == 1 && l.move(1, K::right) == 2 && l.move(2, K::left) == 1 && l.move(15, K::down) == 0 && l.move(0, K::left) == 0);
    CHECK(s.label(l.rows[1]) == "S0" && s.label(l.rows[3]) == "S1, A, from Maya" && s.label(l.rows[4]) == "Throw Away S1" && s.label(l.rows.back()) == "Older Records"); s.first = 7; CHECK(s.label(l.rows[3]) == "S8, A, from Maya" && s.label(l.rows.back()) == "Newest Records");
}
TEST(note_wordsStayOnThePaper) {
    LyricsPage p; p.letters = NoteArt::em; Pen pen = blocks(p, "");
    for (auto [w, n] : {std::pair<std::string, std::string>{"This one always makes me think of you.", "Maya"}, {"Hi", ""}, {std::string(80, 'm'), "Maximilian the Younger"}, {"یہ گانا تمہارے لیے ہے", "فیضان"}}) {
        Mask m = NoteArt::write(w, n, 240, pen); Rect r = inkOf(m); CHECK(r.x0 > 2 && r.y0 > 2 && r.x1 < 238 && r.y1 < 238 && r.x1 > r.x0); CHECK(m.px == NoteArt::write(w, n, 240, pen).px);
    }
    CHECK(NoteArt::pieces("a❤️👍🏽🇵🇰🇫🇷é").size() == 6 || NoteArt::pieces("a❤️👍🏽🇵🇰🇫🇷é").size() == 5); CHECK(NoteArt::pieces("سلام دنیا").size() == 1);
}
TEST(note_everyRoomHasItsPaper) {
    LyricsPage p; p.letters = NoteArt::em; Pen pen = blocks(p, ""); auto read = [](const std::string& f) -> Picture { return f.size() > 4 && f.substr(f.size() - 4) == ".jpg" ? [&] { auto m = png::read(f.substr(0, f.size() - 4) + "_mask.png"); if (!m) return Picture(); auto i = std::make_shared<Image>(m->w, m->h); for (size_t k = 0; k < i->px.size(); k++) i->px[k] = 200; return Picture(i); }() : png::read(f); };
    for (auto& a : everyRoom()) {
        auto n = NoteArt::draw(*a, "This one always makes me think of you.", "Maya", 3, true, read, pen); if (!n) { std::printf("  no paper in %s\n", a->folder.c_str()); CHECK(false); continue; }
        Box s = a->box("now"); CHECK(n->top->w == n->box.w && n->under && n->edge.size() == 48 && n->landing->w == 6 * n->box.w && n->landing->h == 5 * n->box.h && n->landing->h < 8192); for (auto& q : n->edge) CHECK(n->box.x + q.x > s.x - 4 && n->box.x + q.x < s.x + s.w + 4 && n->box.y + q.y > s.y - 4 && n->box.y + q.y < s.y + s.h + 4);
        CHECK(std::equal(n->top->at(0, 9), n->top->at(0, 9) + n->box.w * 4, n->landing->at(5 * n->box.w, 4 * n->box.h + 9))); auto one = NoteArt::draw(*a, "b", "", 0, false, read, pen); CHECK(one && !one->under && !one->landing);
    }
}
TEST(place_everyRoomHasOneAndItsPictures) {
    for (auto& a : everyRoom()) { CHECK(a->lyrics); if (!a->lyrics) continue; Box b = a->box("lyrics"); auto on = png::read(a->file("lyrics_on.png")); CHECK(on && on->w == b.w && on->h == b.h); if (a->lyrics->finger) { auto f = png::read(a->file("lyrics_fog.png")); CHECK(f && f->w == b.w && f->h == b.h); } }
    auto old = SceneAssets::open(fixtures() + "/640x416"); CHECK(old && !old->lyrics); if (old) CHECK(!lyricsPicture(*old, Image(10, 10), "one", {}, blocks));
}
TEST(place_anyLineFits) {
    for (auto& a : everyRoom()) for (std::string t : {std::string("Hi"), std::string("And every window on the evening train is carrying somebody home again"), std::string("夜の電車の窓がみんな誰かを家へ運んでいく"), std::string("نافذة القطار"), std::string("Supercalifragilisticmarmaladesandwiches forever"), [] { std::string s; for (int i = 0; i < 12; i++) s += "round and round we go "; return s; }()}) {
        auto& p = *a->lyrics; double k = std::min(1.0, a->box("lyrics").w / p.w); Mask m = drawMask(t, p, p.area, k, blocks(p, t)); Rect r = inkOf(m); CHECK(!r.empty()); CHECK(r.x0 > 2 && r.y0 > 2 && r.x1 < m.w - 2 && r.y1 < m.h - 2);
    }
}
TEST(place_rowsAreEvenAndWordsStayWhole) {
    LyricsPage p; p.w = 1000; p.h = 400; p.letters = 100; p.area = {0, 0, 1000, 400}; auto pen = blocks(p, ""); auto rows = [&](const char* s, double w = 1000, double h = 400) { return fitWords(s, p, w, h, pen.measure); };
    CHECK((rows("one two three four five").rows == std::vector<std::string>{"one two three", "four five"}) || rows("one two three four five").rows.size() == 2); auto f = rows("aaaaa bbbbb ccccc dd"); CHECK(f.rows.size() == 2 && f.rows[1] != "dd"); CHECK(rows("hi").size == 100); CHECK(rows("").rows.empty());
    f = rows("marmaladesandwiches"); CHECK(f.rows.size() == 1 && f.size < 100); f = rows("marmaladesandwichesmarmaladesandwichesmarmalade"); CHECK(f.rows.size() > 1 && f.size <= 50);       // no room at any size: only then is a word cut
    f = rows("窓、窓、窓、窓、窓、窓、窓、窓、窓、窓、窓、窓、窓、窓、"); for (auto& r : f.rows) CHECK(decodeUtf8(r)[0] != U'、'); std::string all; for (auto& r : f.rows) all += r; CHECK(all == "窓、窓、窓、窓、窓、窓、窓、窓、窓、窓、窓、窓、窓、窓、");
}
TEST(place_wordsKeepClearOfWhatLiesOnTheDesktop) {
    using A = LyricsPage::Area; auto meets = [](A a, A b) { return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h; };
    for (auto& a : everyRoom()) {
        auto& p = *a->lyrics; A first = p.room({}); CHECK(first.x == p.area.x && first.w == p.area.w);
        for (A thing : {A{0, 0, 600, 2000}, A{1200, -100, 900, 2000}, A{0, 700, 500, 300}}) { A r = p.room({thing}); CHECK(!meets(r, thing)); CHECK(r.w > p.letters * 3); }
        A all = p.room({A{-100, -100, 4000, 4000}}); CHECK(all.x == first.x && all.y == first.y && all.w == first.w && all.h == first.h);      // covered all over: stay put
        Box b = a->box("lyrics"); Image white(b.w, b.h); std::fill(white.px.begin(), white.px.end(), 255); auto left = [&](std::vector<Box> c) { auto i = lyricsPicture(*a, white, "one two three four", c, blocks); CHECK(i);
            for (int x = 0; i && x < i->w; x++) for (int y = 0; y < i->h; y++) if (i->at(x, y)[3] > 128) return x;
            return -1; };
        int free = left({}), icons = left({{0, 0, b.x + b.w / 3, a->height}}); CHECK(free >= 0); CHECK(icons >= b.w / 3); CHECK(left({{0, 0, b.x / 2, 10}}) == free);
    }
}
TEST(place_blurIsATentAndKeepsTheLight) {
    for (double wide : {3., 5., 7., 35.}) {
        Mask m(61, 43); unsigned seed = 5; for (auto& v : m.px) { seed = seed * 1103515245 + 12345; v = uint8_t(seed >> 16); } Mask was = m; blur(m, wide); int r = int(wide) / 2 + 1;
        auto line = [&](auto get, int n, int i) { double s = 0; for (int d = 1 - r; d < r; d++) s += get(std::clamp(i + d, 0, n - 1)) * (r - std::abs(d)); return s / (r * r); };
        for (int y : {0, 1, 20, 42}) for (int x : {0, 3, 30, 60}) CLOSE(m.px[size_t(y) * 61 + x], line([&](int j) { return line([&](int i) { return double(was.px[size_t(j) * 61 + i]); }, 61, x); }, 43, y), 1.01);
    }
}
TEST(place_theSameLineIsAlwaysDrawnTheSame) {
    auto a = everyRoom()[0]; auto& p = *a->lyrics; auto draw = [&](const char* t) { return drawMask(t, p, p.area, 0.4, blocks(p, t)).px; }; CHECK(draw("one two") == draw("one two")); CHECK(draw("one two") != draw("one too"));
    Image lit(a->box("lyrics").w, a->box("lyrics").h); for (size_t i = 0; i < lit.px.size(); i++) lit.px[i] = i % 4 == 3 ? 255 : uint8_t(40 * (i % 4)); auto i = lyricsPicture(*a, lit, "one", {}, blocks); size_t shown = 0; CHECK(i);
    if (i) for (size_t k = 0; k < i->px.size(); k += 4) { shown += i->px[k + 3] > 0; for (int c = 0; c < 3; c++) CHECK(i->px[k + c] <= i->px[k + 3]); }
    CHECK(shown > 1000 && shown < lit.px.size() / 8);
}

int main(int argc, char** argv) {
#ifdef _WIN32
    CoInitializeEx(nullptr, COINIT_MULTITHREADED); SetConsoleOutputCP(CP_UTF8);
#endif
    root = argc > 1 ? argv[1] : "."; std::string only = argc > 2 ? argv[2] : ""; int ran = 0;
    for (auto& t : tests()) if (std::string(t.name).find(only) != std::string::npos) { current = t.name; t.run(); ran++; }
    std::printf("%d tests, %d checks, %d failed\n", ran, checks, failed); return failed || !ran;
}
