#include "lyrics.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <set>
#include <tuple>

namespace spindle {
// MARK: letters

// U+00C0 to U+024F without case or accents. A dot means the letter stays as it is.
static const char latin1[] =
    "aaaaaa.ceeeeiiii.nooooo.ouuuuy..aaaaaa.ceeeeiiii.nooooo.ouuuuy.yaaaaaaccccccccddddeeeeeeeeeegggggggg"
    "hhhhiiiiiiiiii..jjkk.llllll..llnnnnnn...oooooo..rrrrrrssssssssttttttuuuuuuuuuuuuwwyyyzzzzzzs........"
    "........................oo.............uu............................aaiioouuuuuuuuuu.aaaa....ggkkoo"
    "oo..j...gg..nnaa..ooaaaaeeeeiiiioooorrrruuuusstt..hh......aaeeooooooooyy............................";
// U+1E00 to U+1EFF without case or accents. A dot means the letter stays as it is.
static const char latin2[] =
    "aabbbbbbccddddddddddeeeeeeeeeeffgghhhhhhhhhhiiiikkkkkkllllllllmmmmmmnnnnnnnnoooooooopppprrrrrrrrssss"
    "ssssssttttttttuuuuuuuuuuvvvvwwwwwwwwwwxxxxyyzzzzzzhtwy.s....aaaaaaaaaaaaaaaaaaaaaaaaeeeeeeeeeeeeeeee"
    "iiiioooooooooooooooooooooooouuuuuuuuuuuuuuyyyyyyyy......";
static char32_t folded(char32_t c) {
    if (c >= 0xFF01 && c <= 0xFF5E) c -= 0xFEE0;       // wide letters, as in Japanese typing
    if (c >= 'A' && c <= 'Z') return c + 32;
    if (c >= 0xC0 && c < 0x250 && latin1[c - 0xC0] != '.') return char32_t(latin1[c - 0xC0]);
    if (c >= 0x1E00 && c < 0x1F00 && latin2[c - 0x1E00] != '.') return char32_t(latin2[c - 0x1E00]);
    if ((c >= 0xC0 && c <= 0xDE && c != 0xD7) || (c >= 0x391 && c <= 0x3A9) || (c >= 0x410 && c <= 0x42F)) return c + 32;
    return c >= 0x400 && c <= 0x40F ? c + 80 : c;
}
/// Letters and digits of any script. Everything else that songs have in their names is a sign, a mark or a space.
static bool isLetter(char32_t c) {
    if (c < 0x80) return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
    if (c < 0xC0) return c == 0xAA || c == 0xB5 || c == 0xBA;
    static const char32_t not_[][2] = {{0xD7, 0xD7}, {0xF7, 0xF7}, {0x2B0, 0x36F}, {0x37E, 0x37E}, {0x387, 0x387}, {0x55A, 0x55F}, {0x589, 0x5CF}, {0x600, 0x61F}, {0x640, 0x640}, {0x64B, 0x65F}, {0x66A, 0x66D}, {0x670, 0x670}, {0x6D4, 0x6D4}, {0x6D6, 0x6ED},
        {0x93C, 0x93C}, {0x94D, 0x94D}, {0x964, 0x965}, {0x970, 0x970}, {0x2000, 0x2BFF}, {0x2E00, 0x2E7F}, {0x3000, 0x3004}, {0x3008, 0x3020}, {0x302A, 0x3030}, {0x303D, 0x303F}, {0x3099, 0x309C}, {0x30FB, 0x30FB}, {0xD800, 0xF8FF}, {0xFE00, 0xFE6F}, {0xFF00, 0xFF0F}, {0xFF1A, 0xFF20}, {0xFF3B, 0xFF40}, {0xFF5B, 0xFF65}, {0xFFE0, 0xFFFF}, {0x1F000, 0x1FAFF}, {0xE0000, 0x10FFFF}};
    for (auto& r : not_) if (c >= r[0] && c <= r[1]) return false;
    return true;
}
static bool isSpace(char c) { return c == ' ' || (c >= 9 && c <= 13); }
std::string letters(const std::string& s) { std::u32string o; for (char32_t c : decodeUtf8(s)) if (c = folded(c); isLetter(c)) o += c; return encodeUtf8(o); }

// MARK: reading

/// All of it must be a number, as "4.50".
static std::optional<double> number(const std::string& s) {
    if (s.empty() || s.find_first_not_of("0123456789.+-") != std::string::npos) return {};
    char* end; double v = std::strtod(s.c_str(), &end); return *end ? std::nullopt : std::optional(v);
}
static std::optional<double> moment(const std::string& tag) {
    size_t c = tag.find(':'); if (c == std::string::npos || !c || tag.find_first_not_of("0123456789") != c || c > 6) return {};
    auto s = number(tag.substr(c + 1)); if (!s || *s < 0) return {};
    return std::atoi(tag.c_str()) * 60 + *s;
}
std::optional<Lyrics> Lyrics::read(const std::string& lrc) {
    Lyrics l; double shift = 0; bool any = false;
    for (size_t at = 0; at < lrc.size();) {
        size_t end = std::min(lrc.find_first_of("\r\n", at), lrc.size()), i = at; std::string row = lrc.substr(at, end - at); at = end + 1; i = 0;
        std::vector<double> times; auto skip = [&] { while (i < row.size() && isSpace(row[i])) i++; };
        for (skip(); i < row.size() && row[i] == '['; skip()) {
            size_t e = row.find(']', i); if (e == std::string::npos) break;
            std::string tag = row.substr(i + 1, e - i - 1), low = tag.substr(0, 7); for (char& c : low) if (c >= 'A' && c <= 'Z') c += 32;
            if (auto t = moment(tag)) times.push_back(*t);
            else if (low == "offset:") { std::string v = tag.substr(7); while (!v.empty() && isSpace(v.front())) v.erase(0, 1); while (!v.empty() && isSpace(v.back())) v.pop_back(); if (auto ms = number(v)) shift = *ms / 1000; }
            else { if (times.empty()) i = row.size(); break; }      // a note about the song, or brackets that are part of the words
            i = e + 1;
        }
        std::string words; bool gap = false;
        while (i < row.size()) {
            if (size_t e; row[i] == '<' && (e = row.find('>', i)) != std::string::npos && moment(row.substr(i + 1, e - i - 1))) { i = e + 1; continue; }     // the time of one word
            if (isSpace(row[i])) gap = true; else { if (gap && !words.empty()) words += ' '; gap = false; words += row[i]; }
            i++;
        }
        if (letters(words).empty()) words.clear();      // a lone note sign means nobody is singing
        any |= !words.empty() && !times.empty(); for (double t : times) l.lines.push_back({t, words});
    }
    if (!any) return {};
    std::stable_sort(l.lines.begin(), l.lines.end(), [](auto& a, auto& b) { return a.time < b.time; });
    for (auto& x : l.lines) x.time = std::max(0.0, x.time - shift);
    return l;
}
bool Lyrics::isInSouthAsianScript() const {
    size_t sung = 0, those = 0;
    for (auto& l : lines) if (!l.text.empty()) { sung++; for (char32_t c : decodeUtf8(l.text)) if ((c >= 0x900 && c <= 0xDFF) || (c >= 0x600 && c <= 0x6FF)) { those++; break; } }
    return those * 5 > sung;
}
Lyrics::Now Lyrics::at(double t) const {
    auto i = std::upper_bound(lines.begin(), lines.end(), t, [](double t, auto& l) { return t < l.time; });
    return {i == lines.begin() ? "" : (i - 1)->text, i == lines.end() ? std::nullopt : std::optional(i->time)};
}

// MARK: finding

bool isSong(const Track& t, std::optional<double> d) { return !t.title.empty() && !t.artist.empty() && t.title != "Advertisement" && t.artist != "Spotify" && !(d && *d > 1800); }

namespace library {
static std::string address(const char* what, std::initializer_list<std::pair<const char*, std::string>> about) {
    std::string u = std::string("/api/") + what; char join = '?';
    for (auto& [k, v] : about) if (!v.empty()) {
        u += join; join = '&'; u += k; u += '=';
        for (char c : v) if ((unsigned char)c < 0x80 && (std::isalnum((unsigned char)c) || c == '-' || c == '.' || c == '_' || c == '~')) u += c; else { char b[4]; std::snprintf(b, 4, "%%%02X", (unsigned char)c); u += b; }
    }
    return u;
}
std::string exact(const Track& t, std::optional<double> d) { return address("get", {{"track_name", t.title}, {"artist_name", t.artist}, {"album_name", t.album}, {"duration", d ? std::to_string(std::lround(*d)) : ""}}); }
std::vector<std::string> searches(const Track& t) {
    std::string n = plain(t.title); return {address("search", {{"track_name", n}, {"artist_name", t.artist}}), address("search", {{"track_name", n}}), address("search", {{"q", n + " " + t.artist}})};
}
std::optional<std::vector<Answer>> read(const std::string& body) {
    auto j = Json::read(body); if (!j || j->isText || j->isNumber) return {};
    std::vector<Answer> all; auto one = [&](const Json& a) { Answer o{a.word("trackName"), a.word("artistName"), a.word("albumName"), a.word("syncedLyrics"), {}}; if (auto* d = a.get("duration"); d && d->isNumber) o.duration = d->number; all.push_back(std::move(o)); };
    if (!j->object.empty()) one(*j); else for (auto& a : j->list) one(a);
    return all;
}
std::string plain(const std::string& title) {
    std::string s; size_t i = 0;
    while (i < title.size()) {
        if (size_t e; (title[i] == '(' || title[i] == '[') && (e = title.find_first_of(")]", i)) != std::string::npos) { while (!s.empty() && isSpace(s.back())) s.pop_back(); i = e + 1; } else s += title[i++];
    }
    for (size_t d = s.find('-'); d != std::string::npos; d = s.find('-', d + 1)) if (d && isSpace(s[d - 1]) && d + 1 < s.size() && isSpace(s[d + 1])) { s.resize(d); break; }
    while (!s.empty() && isSpace(s.back())) s.pop_back();
    size_t from = 0; while (from < s.size() && isSpace(s[from])) from++;
    s.erase(0, from); return s.empty() ? title : s;
}
/// A remix or a live recording is another song as far as timing goes.
static std::set<std::string> version(const std::string& title) {
    static const std::set<std::string> kinds{"reprise", "remix", "mix", "lofi", "live", "acoustic", "unplugged", "slowed", "sped", "instrumental", "karaoke", "mashup"};
    std::string low = title; for (char& c : low) if (c >= 'A' && c <= 'Z') c += 32;
    for (size_t i; (i = low.find("lo-fi")) != std::string::npos;) low.replace(i, 5, "lofi");
    std::set<std::string> o; std::string w; low += ' ';
    for (char c : low) if ((c >= 'a' && c <= 'z') || (c & 0x80)) w += c; else { if (kinds.count(w)) o.insert(w); w.clear(); }
    return o;
}
std::optional<Pick> pick(const std::vector<Answer>& all, const Track& t, double duration) {
    std::string title = letters(plain(t.title)), artist = letters(t.artist), album = letters(plain(t.album)); auto kind = version(t.title);
    using Order = std::tuple<int, int, int, double>; std::optional<Pick> best; Order low;
    for (auto& a : all) {
        if (!a.duration || letters(plain(a.title)) != title || version(a.title) != kind) continue;
        double off = std::fabs(*a.duration - duration); if (off > 45) continue;
        auto l = Lyrics::read(a.lrc); if (!l) continue;
        bool singer = !artist.empty() && letters(a.artist).find(artist) != std::string::npos, familiar = singer || (!album.empty() && letters(plain(a.album)) == album);
        int group = off <= 2.5 ? 0 : off <= 12 && familiar ? 1 : singer ? 2 : 3;
        if (group && (group == 3 || l->lines.back().time >= duration + 3)) continue;     // a release may be cut during its last line
        Order o{group, l->isInSouthAsianScript(), !familiar, off}; if (best && !(o < low)) continue;
        low = o; best = Pick{std::move(*l), group == 0 && !std::get<1>(o)};
    }
    return best;
}
Found look(const Track& t, std::optional<double> duration, const Get& get) {
    auto ask = [&](const std::string& path, std::vector<Answer>& into) {       // false if it could not find out
        Reply r = get(path); if (r.status == 404) return true;
        auto a = r.status == 200 ? read(r.body) : std::nullopt; if (!a) return false;
        into.insert(into.end(), a->begin(), a->end()); return true;
    };
    std::vector<Answer> one, all; if (!ask(exact(t, duration), one)) return {true, {}};
    std::optional<Lyrics> found = one.empty() ? std::nullopt : Lyrics::read(one[0].lrc); const bool precise = found.has_value();
    if (!duration || (found && !found->isInSouthAsianScript())) return {false, found};      // without a length, nothing tells a likely match from a wrong one
    for (auto& s : searches(t)) {
        if (!ask(s, all) && !found) return {true, {}};
        auto p = pick(all, t, *duration); if (!p) continue;
        if (p->sure) return {false, std::move(p->lyrics)};
        if (!precise) found = std::move(p->lyrics);
    }
    return {false, found};
}
}

// MARK: where the song is

std::optional<PlayPoint> SongClock::at(double t) const {
    double p = position + (on ? std::max(0.0, t - time) : 0); if (!known || p > end + 1) return {};      // past the end: the player has moved on and has not said so
    return PlayPoint{p, t, end};
}
void SongClock::playing(bool now, double t) {
    if (now == on) return;
    if (!now) position += std::max(0.0, t - time);
    time = t; on = now;       // players often say nothing about the position on pause and resume, so carry on from here
}
void SongClock::song(double t) {
    if (!(known && fresh && t - time < 3)) known = false;       // unless the report for this song came just before its name
    fresh = false;
}
void SongClock::heard(const Report& r, double t) {
    if (any && r.stamp == stamp && r.position == raw) return;      // the same report again, perhaps from the song before
    double here = position + (on ? std::max(0.0, t - time) : 0), was = end; bool had = any && known;
    any = true; stamp = r.stamp; raw = r.position; known = r.end > r.start && r.stamp > 0 && r.position >= r.start && r.age > -5;
    position = r.position - r.start; time = t - std::max(0.0, r.age); end = r.end - r.start;
    fresh = had && (std::fabs(end - was) > 0.5 || (position < 3 && here - position > 1));
}

// MARK: keeping time

bool LyricsFollower::isActive() const { return showing && state && state->playing && state->track && isSong(*state->track); }
const LyricsFollower::Known* LyricsFollower::find() const { if (state && state->track) for (auto& k : known) if (k.track == *state->track) return &k; return nullptr; }
bool LyricsFollower::isMissing() const { auto* k = find(); return k && !k->lyrics; }
void LyricsFollower::set(std::optional<std::string> w) { if (w == words) return; words = std::move(w); if (onChange) onChange(); }
void LyricsFollower::show(bool on) { if (on == showing) return; showing = on; restart(); }
void LyricsFollower::clear() { set({}); known.clear(); }
void LyricsFollower::follow(const std::optional<PlayerState>& s) {
    if ((s ? s->track : std::nullopt) != (state ? state->track : std::nullopt)) { set({}); point.reset(); }
    state = s; restart();
}
void LyricsFollower::restart() { turn++; world.sleep(); if (isActive()) locate(&LyricsFollower::begin); else world.quiet(); }
void LyricsFollower::locate(void (LyricsFollower::*then)()) { world.ask(*state, [this, then, mine = turn](std::optional<PlayPoint> p) { if (mine != turn) return; point = p; (this->*then)(); }); }
void LyricsFollower::moved(const PlayPoint& p) {
    if (!isActive()) return;
    bool jumped = !point || std::fabs(point->position + p.time - point->time - p.position) > 0.3; point = p;
    if (jumped) { turn++; world.sleep(); begin(); }
}
void LyricsFollower::begin() {
    if (!point || !isSong(*state->track, point->duration)) { set({}); return; }      // no way to tell where the song is: better none than the wrong line
    if (find()) { step(); return; }
    if (asking != state->track) world.wake(world.patience, [this] { look(0); });      // skipping past songs asks for none of them
}
void LyricsFollower::look(int tries) {
    Track t = *state->track; asking = t;
    world.look(t, point ? point->duration : std::nullopt, [this, t, tries](library::Found f) {
        if (asking == t) asking.reset();
        if (!f.failed) { std::erase_if(known, [&](auto& k) { return k.track == t; }); known.push_back({t, std::move(f.lyrics)}); if (known.size() > kept) known.erase(known.begin()); }
        if (!isActive() || state->track != t) return;
        if (!f.failed) step(); else if (tries < 2) world.wake(world.patience * (tries ? 40 : 4), [this, tries] { look(tries + 1); });      // a hiccup, or offline: twice more, then not until something changes
    });
}
void LyricsFollower::step() {
    auto* k = find(); double here = point ? point->position + world.now() - point->time + early : 0;
    if (!k || !k->lyrics || !point || (point->duration && here > *point->duration + 1)) { set({}); return; }
    auto now = k->lyrics->at(here); int mine = turn; set(now.text); if (!now.next || mine != turn) return;
    world.wake(std::max(0.02, *now.next - here + 0.001), [this] { if (point && world.now() - point->time > trust) locate(&LyricsFollower::step); else step(); });      // awake anyway, so see whether it was moved
}
}
