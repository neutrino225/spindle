#pragma once
// What is playing, when the record may turn, and which cover goes where.
#include "basics.h"
#include <map>

namespace spindle {
enum class Player { spotify, music };

struct Track {
    std::string title, artist, album;
    bool operator==(const Track&) const = default;
};
struct PlayerState {
    Player player = Player::spotify;
    std::optional<Track> track;
    bool playing = false;
    bool operator==(const PlayerState&) const = default;
    /// Identifies the cover: the album, or the song itself when it has no album name. Empty without a track.
    std::string coverKey() const;
};

/// Which player a Windows media session belongs to, from its app id. Browsers and other apps are left alone.
std::optional<Player> playerFor(const std::string& appId);

/// Windows' playback states, in its own numbering.
enum class Playback { closed, opened, changing, stopped, playing, paused };
/// Between two songs a player is briefly "changing"; the needle stays where it is.
bool isPlaying(Playback now, bool before);

/// Tidies what a player tells Windows. Apple Music puts "Artist — Album" in the artist and leaves the album empty.
/// Nothing if there is no title or artist yet.
std::optional<Track> readTrack(Player p, const std::string& title, const std::string& artist, const std::string& album);

/// Merges both players. The one that started playing last wins.
class NowPlaying {
public:
    std::optional<PlayerState> current;
    void apply(const PlayerState& s);
private:
    std::map<Player, PlayerState> latest;
    std::vector<Player> order;   // playing players, most recently started last
};

/// Whether the record may turn.
struct PowerPolicy {
    bool playing = false, visible = true, displayAwake = true, lowPower = false, reduceMotion = false;
    bool resting = false, pluggedIn = false, spinOnBattery = false;   // resting: it has had its turn for this song
    bool mayMove() const { return playing && visible && displayAwake && !lowPower && !reduceMotion && (pluggedIn || spinOnBattery || !resting); }
    /// Whether the words of a song may fade rather than change at once.
    bool mayFade() const { return pluggedIn && !lowPower && !reduceMotion; }
};

/// Says when the record should start turning: on play, and on each new song.
class SpinCue {
public:
    bool starts(const std::optional<PlayerState>& s);
private:
    std::optional<Track> playing;
};

/// What has to be drawn again.
enum Parts : unsigned { none = 0, cover = 1, pile = 2, display = 4, all = 7 };

/// Decides which cover is on the stand and which is on the pile, and names the song only once its cover is up.
class CoverKeeper {
public:
    using Done = std::function<void(Picture)>;                       // nullptr: no cover, show a plain sleeve
    using Load = std::function<void(const PlayerState&, Done)>;      // answers on the same thread, now or later
    CoverKeeper(Load load, Picture pile) : pile(std::move(pile)), load(std::move(load)) {}
    Picture art, pile;
    std::optional<Track> track;
    std::function<void(unsigned)> onChange;
    void follow(const PlayerState& s);
    /// Tries again if there is no cover: a player can name a song before its picture is ready.
    void retry();
private:
    Load load;
    std::optional<PlayerState> latest;
    std::string shownKey, loadingKey;
    int generation = 0;
    void fetch(const PlayerState& s);
    void set(Picture p, const std::optional<Track>& t);
};

/// Right after a change of album a player may still hand over the previous picture.
/// Says whether to wait and ask once more.
class StaleCheck {
public:
    bool askAgain(const std::string& coverKey, const std::vector<uint8_t>& file, bool lastTry);
private:
    std::string key;
    uint64_t print = 0;
};

/// Spotify gives Windows a 300 by 300 picture: a smaller cover with its logo underneath. Keeps just the cover.
Picture trimSpotify(Picture p);

struct DisplayInfo { int id; bool builtIn, main; long long pixels; };
/// The one display to use: an external monitor if there is one, otherwise the laptop's own screen. With several monitors, not the main one.
std::optional<int> chooseDisplay(const std::vector<DisplayInfo>& all);

struct Rect {
    int x0, y0, x1, y1;
    bool empty() const { return x1 <= x0 || y1 <= y0; }
    bool operator==(const Rect&) const = default;
};
/// Whether any of `target` can be seen past the windows in front of it.
bool isUncovered(const Rect& target, const std::vector<Rect>& windows);
}
