#pragma once
// The words of a song: reading them, finding them, and keeping them in step with the music.
#include "json.h"
#include "music.h"

namespace spindle {
/// Words with the moment each line begins, in order.
struct Lyrics {
    struct Line { double time; std::string text; bool operator==(const Line&) const = default; };
    std::vector<Line> lines;
    bool operator==(const Lyrics&) const = default;
    /// Reads the usual timed format, "[01:02.50] words". Nothing if nothing in it has a time.
    static std::optional<Lyrics> read(const std::string& lrc);
    /// The words at this moment (empty when nobody is singing), and when they next change.
    struct Now { std::string text; std::optional<double> next; };
    Now at(double t) const;
    /// Whether the words are in an Indian script or Urdu's, rather than in English letters.
    bool isInSouthAsianScript() const;
};

/// Letters and digits only, without case, accents or wide forms, for comparing names.
std::string letters(const std::string& s);

/// lrclib.net, a free library that anyone can add to. It is told the song's title, artist, album and length, and nothing else.
namespace library {
struct Answer { std::string title, artist, album, lrc; std::optional<double> duration; };
/// What to ask for, as the part of the address after the server's name.
std::string exact(const Track& t, std::optional<double> duration);
/// Wider and wider. A film song may be listed under its composer, its singer or both.
std::vector<std::string> searches(const Track& t);
/// Nothing if this is not an answer.
std::optional<std::vector<Answer>> read(const std::string& body);
struct Pick { Lyrics lyrics; bool sure; };
/// The best of what the searches found, and whether nothing better could turn up. It must have the same title, and a length that
/// matches closely; or fairly closely with the same artist or album, as some releases fade out sooner;
/// or roughly with the same artist, as the lengths people type in are often wrong. The closest group wins.
/// Hindi, Urdu and the like are often listed twice, and the version in English letters comes first.
std::optional<Pick> pick(const std::vector<Answer>& all, const Track& t, double duration);
/// The title without extras such as (From "A Film"), [Live] or - Remastered 2011.
std::string plain(const std::string& title);

struct Reply { int status = 0; std::string body; };      // 0: no connection
using Get = std::function<Reply(const std::string& path)>;
struct Found { bool failed = false; std::optional<Lyrics> lyrics; };
/// Looks a song up, asking as little as possible. Failed means it could not find out.
Found look(const Track& t, std::optional<double> duration, const Get& get);
}

/// Where a player was in the song at one moment, on the clock of `seconds()`.
struct PlayPoint { double position, time; std::optional<double> duration; bool operator==(const PlayPoint&) const = default; };

/// Works out where a song is from what a player tells Windows. Players say so rarely, and often late or not at all,
/// so this counts on from the last report, and says nothing rather than guess.
class SongClock {
public:
    /// As Windows has it: all in seconds, except the stamp, which only says whether two reports are the same one.
    struct Report { double start, end, position; long long stamp; double age; };      // age: how long ago the player said it
    void song(double t);
    void playing(bool on, double t);
    void heard(const Report& r, double t);
    std::optional<PlayPoint> at(double t) const;
private:
    bool on = false, known = false, any = false, fresh = false; double position = 0, time = 0, end = 0; long long stamp = 0; double raw = 0;      // fresh: the last report looked like another song's
};

/// Keeps the words in step with the music. It sleeps until the next line is due, and does nothing at all while paused or out of sight.
class LyricsFollower {
public:
    /// What it needs from outside. Every answer comes on the same thread, never inside the call itself.
    struct World {
        std::function<double()> now;
        std::function<void(double seconds, std::function<void()>)> wake;      // one alarm only: a new one replaces the last
        std::function<void()> sleep;                                          // no alarm
        std::function<void()> quiet;                                          // nobody needs to hear where the player is
        std::function<void(const PlayerState&, std::function<void(std::optional<PlayPoint>)>)> ask;
        std::function<void(const Track&, std::optional<double>, std::function<void(library::Found)>)> look;
        double patience = 0.7;
    };
    explicit LyricsFollower(World w) : world(std::move(w)) {}
    /// Nothing when there are no words for this song, and empty when nobody is singing.
    std::optional<std::string> words;
    std::function<void()> onChange;
    /// Call this for everything a player says, even when the song is the same.
    void follow(const std::optional<PlayerState>& s);
    /// The player says where it is. Ignored unless it has jumped.
    void moved(const PlayPoint& p);
    /// Whether anybody can see the words. No song is looked up until then.
    void show(bool on);
    /// This song was looked up, and has no timed words.
    bool isMissing() const;
    /// Takes the words away, for when lyrics are switched off.
    void clear();
private:
    static constexpr double early = 0.15, trust = 10; static constexpr size_t kept = 8;     // seconds, seconds, songs
    World world; std::optional<PlayerState> state; std::optional<PlayPoint> point; bool showing = false; int turn = 0;
    struct Known { Track track; std::optional<Lyrics> lyrics; }; std::vector<Known> known; std::optional<Track> asking;
    bool isActive() const;
    const Known* find() const;
    void restart();
    void locate(void (LyricsFollower::*then)());
    void begin();
    void look(int tries);
    void step();
    void set(std::optional<std::string> w);
};
/// Adverts and podcasts have no lyrics to look for.
bool isSong(const Track& t, std::optional<double> duration = {});
}
