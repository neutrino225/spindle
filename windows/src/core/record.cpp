#include "record.h"
#include <algorithm>

namespace spindle {
namespace {
struct Part { char key; size_t most; std::string Record::* at; };
const Part parts[] = {{'t', 200, &Record::title}, {'a', 200, &Record::artist}, {'l', 200, &Record::album}, {'s', 0, &Record::spotify}, {'m', 0, &Record::apple}, {'c', 0, &Record::cover}, {'n', 80, &Record::words}, {'b', 24, &Record::from}};

bool letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
bool digit(char c) { return c >= '0' && c <= '9'; }
std::string escaped(const std::string& s) {
    static const char hex[] = "0123456789ABCDEF"; std::string o;
    for (char c : s) if (letter(c) || digit(c) || c == '-' || c == '_' || c == '.' || c == '~') o += c; else { o += '%'; o += hex[uint8_t(c) >> 4]; o += hex[uint8_t(c) & 15]; }
    return o;
}
std::optional<std::string> unescaped(const std::string& s) {
    auto hex = [](char c) { return digit(c) ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }; std::string o;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] != '%') { o += s[i]; continue; }
        if (i + 2 >= s.size()) return {};
        int a = hex(s[i + 1]), b = hex(s[i + 2]); if (a < 0 || b < 0) return {};
        o += char(a * 16 + b); i += 2;
    }
    return o;
}
/// Nothing if it is not proper UTF-8.
std::optional<std::u32string> strict(const std::string& s) {
    std::u32string o;
    for (size_t i = 0; i < s.size();) {
        uint8_t c = uint8_t(s[i++]); int more = c < 0x80 ? 0 : c >= 0xC2 && c < 0xE0 ? 1 : c >= 0xE0 && c < 0xF0 ? 2 : c >= 0xF0 && c < 0xF5 ? 3 : -1; if (more < 0) return {};
        char32_t v = more == 0 ? c : c & (0x3F >> more);
        for (int k = 0; k < more; k++) { if (i >= s.size() || (uint8_t(s[i]) & 0xC0) != 0x80) return {}; v = v << 6 | (uint8_t(s[i++]) & 0x3F); }
        if ((more == 2 && v < 0x800) || (more == 3 && v < 0x10000) || v > 0x10FFFF || (v >= 0xD800 && v < 0xE000)) return {};
        o += v;
    }
    return o;
}
/// Gaps of every kind, and marks that turn writing round.
bool gap(char32_t c) { return c <= 0x20 || (c >= 0x7F && c <= 0xA0) || (c >= 0x2028 && c <= 0x202F) || (c >= 0x2066 && c <= 0x2069) || c == 0x200B || c == 0x200E || c == 0x200F || c == 0xFEFF; }
std::string tidy(const std::u32string& s, size_t most) {
    std::u32string o; bool between = false;
    for (char32_t c : s) {
        if (gap(c)) { between = !o.empty(); continue; }
        if (between) { if (o.size() + 1 >= most) break; o += U' '; between = false; }
        if (o.size() >= most) break;
        o += c;
    }
    return encodeUtf8(o);
}
bool plainPart(const std::string& s, char k) {
    auto every = [&](size_t from, size_t least, size_t most, auto ok) { size_t n = s.size() - from; return n >= least && n <= most && std::all_of(s.begin() + long(from), s.end(), ok); };
    if (k == 's') return every(0, 22, 22, [](char c) { return letter(c) || digit(c); });
    if (k == 'm') return every(0, 1, 20, digit);
    static const std::string spotify = "https://i.scdn.co/image/", apple = "https://is0-ssl.mzstatic.com/image/";
    if (s.rfind(spotify, 0) == 0) return every(spotify.size(), 1, 80, [](char c) { return digit(c) || (c >= 'a' && c <= 'z'); });
    if (s.size() <= apple.size() || !digit(s[10])) return false;
    std::string head = s.substr(0, apple.size()); head[10] = '0'; return head == apple && every(apple.size(), 1, 300, [](char c) { return letter(c) || digit(c) || c == '/' || c == '_' || c == '.' || c == '-'; });
}

std::u32string plain(const std::u32string& s) {
    std::u32string o; for (char32_t c : s) if (c >= 'A' && c <= 'Z') o += c + 32; else if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || c > 0x7F) o += c;
    return o;
}
std::u32string key(const std::string& title) {
    std::u32string s = decodeUtf8(title);
    for (size_t i = 0; i + 1 < s.size(); i++) if (s[i] == ' ' && (s[i + 1] == '(' || s[i + 1] == '[' || s[i + 1] == '-')) { if (auto k = plain(s.substr(0, i)); !k.empty()) return k; break; }
    return plain(s);
}
}

std::optional<Record> Record::read(const std::string& s) {
    Record r; std::string seen;
    for (size_t at = 0; at <= s.size();) {
        size_t end = std::min(s.find('&', at), s.size()); std::string p = s.substr(at, end - at); at = end + 1;
        if (p.size() < 2 || p[1] != '=' || seen.find(p[0]) != std::string::npos) continue;
        auto part = std::find_if(std::begin(parts), std::end(parts), [&](const Part& q) { return q.key == p[0]; }); if (part == std::end(parts)) continue;
        auto bytes = unescaped(p.substr(2)); auto v = bytes ? strict(*bytes) : std::nullopt; if (!v) continue;
        std::string clean = part->most ? tidy(*v, part->most) : plainPart(*bytes, p[0]) ? *bytes : "";
        if (!clean.empty()) { r.*part->at = clean; seen += p[0]; }
    }
    return r.title.empty() ? std::nullopt : std::optional(r);
}
std::optional<Record> Record::link(const std::string& a) {
    std::string head = a.substr(0, a.find('?')); for (char& c : head) if (c >= 'A' && c <= 'Z') c = char(c + 32);
    if (head.size() == a.size() || (head != "spindle://record" && head != "spindle://record/")) return {};
    std::string q = a.substr(head.size() + 1); return read(q.substr(0, q.find('#')));
}
std::optional<Record> Record::of(const Track& t) { return read("t=" + escaped(t.title) + "&a=" + escaped(t.artist) + "&l=" + escaped(t.album)); }
std::string Record::fragment() const {
    std::string o; for (auto& p : parts) if (!(this->*p.at).empty()) o += (o.empty() ? "" : "&") + std::string(1, p.key) + "=" + escaped(this->*p.at);
    return o;
}
bool Record::isSame(const Track& t) const {
    auto k = key(title), x = plain(decodeUtf8(artist)), y = plain(decodeUtf8(t.artist));
    return !k.empty() && k == key(t.title) && (x.empty() || y.empty() || x.find(y) != std::u32string::npos || y.find(x) != std::u32string::npos);
}
std::string Record::place(Player p, bool web) const {
    std::string q = escaped(title + (artist.empty() ? "" : " " + artist));
    if (p == Player::spotify) return web ? "https://open.spotify.com/" + (spotify.empty() ? "search/" + q : "track/" + spotify) : spotify.empty() ? "spotify:search:" + q : "spotify:track:" + spotify;
    return (web ? "https" : "music") + std::string("://music.apple.com/us/") + (apple.empty() ? "search?term=" + q : "song/" + apple);
}

static constexpr size_t most = 100;
Shelf::Shelf(const std::string& s) {
    for (size_t at = 0; at < s.size() && all.size() < most;) {
        size_t end = std::min(s.find('\n', at), s.size()); std::string l = s.substr(at, end - at); at = end + 1; bool isNew = !l.empty() && l[0] == '*';
        if (auto r = Record::read(isNew ? l.substr(1) : l)) all.push_back({*r, isNew});
    }
}
std::string Shelf::text() const { std::string o; for (auto& k : all) o += (k.isNew ? "*" : "") + k.record.fragment() + "\n"; return o; }
int Shelf::fresh() const { return int(std::count_if(all.begin(), all.end(), [](const Kept& k) { return k.isNew; })); }
void Shelf::add(const Record& r) { remove(r); all.insert(all.begin(), {r, true}); if (all.size() > most) all.resize(most); }
void Shelf::remove(const Record& r) { std::erase_if(all, [&](const Kept& k) { return k.record == r; }); }
std::vector<Record> Shelf::notes(const Track& t) const { std::vector<Record> o; for (auto& k : all) if (!k.record.words.empty() && k.record.isSame(t)) o.push_back(k.record); return o; }
bool Shelf::played(const Track& t) {
    bool any = false; for (auto& k : all) if (k.isNew && k.record.isSame(t)) { k.isNew = false; any |= !k.record.words.empty(); }
    std::erase_if(all, [](const Kept& k) { return !k.isNew && k.record.words.empty(); }); return any;
}
}
