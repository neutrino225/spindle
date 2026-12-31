#include "music.h"
#include <algorithm>
#include <tuple>

namespace spindle {
std::string PlayerState::coverKey() const {
    if (!track) return "";
    std::string p = player == Player::spotify ? "spotify|" : "music|";
    return track->album.empty() ? p + track->title + "|" + track->artist : p + track->artist + "|" + track->album;
}

std::optional<Player> playerFor(const std::string& id) {
    std::string s = id; for (char& c : s) if (c >= 'A' && c <= 'Z') c += 32;
    if (s.find("spotify") != std::string::npos) return Player::spotify;    // Spotify.exe, or SpotifyAB.SpotifyMusic_...!Spotify from the Store
    if (s.find("applemusic") != std::string::npos) return Player::music;   // AppleInc.AppleMusicWin_...!App
    return {};
}
bool isPlaying(Playback now, bool before) {
    return now == Playback::playing || ((now == Playback::changing || now == Playback::opened) && before);
}
std::optional<Track> readTrack(Player p, const std::string& title, const std::string& artist, const std::string& album) {
    if (title.empty() && artist.empty()) return {};
    Track t{title, artist, album};
    static const std::string dash = " \xE2\x80\x94 ";
    if (p == Player::music)
        if (size_t i = artist.find(dash); i != std::string::npos) {
            std::string rest = artist.substr(i + dash.size());
            if (album.empty() || album == rest || album == artist) { t.artist = artist.substr(0, i); t.album = rest; }
        }
    return t;
}

void NowPlaying::apply(const PlayerState& in) {
    PlayerState s = in;
    // A player that quits reports no track: keep its last cover on the stand.
    if (!s.track && !s.playing) if (auto i = latest.find(s.player); i != latest.end()) s.track = i->second.track;
    latest[s.player] = s;
    auto at = std::find(order.begin(), order.end(), s.player);
    if (!s.playing) { if (at != order.end()) order.erase(at); }
    else if (at == order.end()) order.push_back(s.player);
    if (!order.empty()) current = latest[order.back()];
    else if (!current || current->player == s.player) current = s;
}

bool SpinCue::starts(const std::optional<PlayerState>& s) {
    std::optional<Track> now = s && s->playing ? s->track : std::nullopt;
    bool go = now && now != playing;
    playing = now; return go;
}

void CoverKeeper::follow(const PlayerState& s) {
    std::string key = s.coverKey();
    if (key.empty()) return;
    latest = s;
    if (key == loadingKey) return;
    if (key == shownKey) { generation++; loadingKey.clear(); set(art, s.track); return; }   // back to what is showing: drop the load in between
    fetch(s);
}
void CoverKeeper::retry() { if (shownKey.empty() && loadingKey.empty() && latest) follow(PlayerState(*latest)); }
void CoverKeeper::fetch(const PlayerState& s) {
    int mine = ++generation; loadingKey = s.coverKey();
    load(s, [this, mine, s](Picture p) {
        if (mine != generation) return;
        std::string key = s.coverKey(); loadingKey.clear();
        if (p) { shownKey = key; set(p, latest->track); return; }
        // The player may have moved to another song of this album before we could ask it.
        if (latest->coverKey() == key && latest->track != s.track) fetch(PlayerState(*latest));
        else { shownKey.clear(); set(nullptr, latest->track); }
    });
}
void CoverKeeper::set(Picture p, const std::optional<Track>& t) {
    unsigned changed = none;
    if (p != art) { changed |= cover; if (art) { pile = art; changed |= Parts::pile; } art = p; }
    if (t != track) { track = t; changed |= display; }
    if (changed && onChange) onChange(changed);
}

bool StaleCheck::askAgain(const std::string& k, const std::vector<uint8_t>& file, bool lastTry) {
    if (file.empty()) return !lastTry;
    uint64_t h = 1469598103934665603ull; for (uint8_t b : file) h = (h ^ b) * 1099511628211ull;
    if (h == print && k != key && !lastTry) return true;
    key = k; print = h; return false;
}

Picture trimSpotify(Picture p) {
    if (!p || p->w != 300 || p->h != 300) return p;
    // The margins beside the cover are one flat colour, or see-through; a real 300 by 300 cover is not like that.
    const uint8_t* c = p->at(2, 2);
    for (int y = 2; y < 298; y += 3) for (int x : {2, 10, 18, 26, 273, 281, 289, 297}) {
        const uint8_t* q = p->at(x, y);
        for (int k = 0; k < 4; k++) if (abs(q[k] - c[k]) > 6) return p;
    }
    auto o = std::make_shared<Image>(233, 233);
    for (int y = 0; y < o->h; y++) std::copy_n(p->at(34, y + 1), size_t(o->w) * 4, o->at(0, y));
    auto same = [&](int x, int y) { const uint8_t* q = o->at(x, y); for (int k = 0; k < 4; k++) if (abs(q[k] - c[k]) > 6) return false; return true; };
    for (int y = 0; y < o->h; y += 2) for (int x = 0; x < o->w; x += 2) if (!same(x, y)) return o;
    return p;
}

std::optional<int> chooseDisplay(const std::vector<DisplayInfo>& all) {
    bool external = std::any_of(all.begin(), all.end(), [](auto& d) { return !d.builtIn; });
    const DisplayInfo* best = nullptr;
    auto rank = [](const DisplayInfo& d) { return std::tuple(!d.main, d.pixels, -d.id); };
    for (auto& d : all) if (!(external && d.builtIn) && (!best || rank(d) > rank(*best))) best = &d;
    return best ? std::optional(best->id) : std::nullopt;
}

bool isUncovered(const Rect& target, const std::vector<Rect>& windows) {
    std::vector<Rect> left; if (!target.empty()) left.push_back(target);
    for (const Rect& w : windows) {
        std::vector<Rect> next;
        for (const Rect& r : left) {
            Rect i{std::max(r.x0, w.x0), std::max(r.y0, w.y0), std::min(r.x1, w.x1), std::min(r.y1, w.y1)};
            if (i.empty()) { next.push_back(r); continue; }
            for (Rect p : {Rect{r.x0, r.y0, r.x1, i.y0}, Rect{r.x0, i.y1, r.x1, r.y1}, Rect{r.x0, i.y0, i.x0, i.y1}, Rect{i.x1, i.y0, r.x1, i.y1}}) if (!p.empty()) next.push_back(p);
        }
        left = std::move(next);
        if (left.empty()) return false;
    }
    return !left.empty();
}
}
