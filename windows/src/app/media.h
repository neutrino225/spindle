#pragma once
#include "win.h"
#include "../core/lyrics.h"
namespace spindle {
/// Hears from Windows what Spotify and Apple Music are playing; never polls. Everything is reported on the main thread.
class Media {
public:
    std::function<void(const PlayerState&)> onState;
    void start();
    /// Finds the cover of a song that is playing now.
    void artwork(const PlayerState& s, std::function<void(Picture)> done);
    /// Finds out where this player is in its song, and from then on says so through `onPoint` whenever the player does. Nothing if there is no telling.
    void point(Player p, std::function<void(std::optional<PlayPoint>)> done);
    void quiet();
    /// Plays or pauses, only ever because the user clicked the needle.
    void play(Player p, bool on);
    std::function<void(Player, const std::optional<PlayPoint>&)> onPoint;
    struct Inside;
private:
    std::shared_ptr<Inside> in;
};
}
