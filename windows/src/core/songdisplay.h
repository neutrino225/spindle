#pragma once
#include "music.h"

namespace spindle {
/// The words on the turntable's front display, drawn as brightness only; the scene gives them their amber glow.
struct SongDisplay {
    static constexpr int columns = 178, rows = 13, letters = 29, dot = 14;
    /// Where the bars go when they are on: the far right end. The words then have less room.
    static constexpr int bars = columns - 33, lettersBesideBars = 23;
    static constexpr double aspect = double(columns) / rows;
    /// Draws words as smooth white letters into a black picture, for scripts too fine for thirteen rows of dots.
    using Smooth = std::function<void(Image&, const std::string&)>;
    /// Title first. The artist is cut short, or left out, before the title is.
    static std::string words(const std::optional<Track>& t, bool bars = false);
    static Image draw(const std::optional<Track>& t, const Smooth& smooth, bool bars = false);
    /// The bars' end with every dot lit. The scene lights it once, and the bars then only choose which dots show.
    static Image allLit();
};
std::u32string upper(const std::u32string& s);
}
