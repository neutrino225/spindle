#pragma once
#include "music.h"

namespace spindle {
/// The words on the turntable's front display, drawn as brightness only; the scene gives them their amber glow.
struct SongDisplay {
    static constexpr int columns = 178, rows = 13, letters = 29, dot = 14;
    static constexpr double aspect = double(columns) / rows;
    /// Draws words as smooth white letters into a black picture, for scripts too fine for thirteen rows of dots.
    using Smooth = std::function<void(Image&, const std::string&)>;
    /// Title first. The artist is cut short, or left out, before the title is.
    static std::string words(const std::optional<Track>& t);
    static Image draw(const std::optional<Track>& t, const Smooth& smooth);
};
std::u32string upper(const std::u32string& s);
}
