#pragma once
#include "win.h"
#include "../core/music.h"
namespace spindle {
/// Hears from Windows what Spotify and Apple Music are playing; never polls. Everything is reported on the main thread.
class Media {
public:
    std::function<void(const PlayerState&)> onState;
    void start();
    /// Finds the cover of a song that is playing now.
    void artwork(const PlayerState& s, std::function<void(Picture)> done);
    struct Inside;
private:
    std::shared_ptr<Inside> in;
};
}
