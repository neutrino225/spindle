#pragma once
// Draws one line of a song into a room: the shape of the letters, laid on the wall, desk or window, decides where the light falls.
#include "scene.h"

namespace spindle {
/// One value for each pixel, top row first.
struct Mask {
    int w = 0, h = 0; std::vector<uint8_t> px;
    Mask() = default;
    Mask(int w, int h) : w(w), h(h), px(size_t(w) * h) {}
};
/// Writes letters. The only part of a line that Windows itself draws.
struct Pen {
    /// How wide words are at the page's own letter size.
    std::function<double(const std::string&)> measure;
    /// Writes a row, solid, onto the mask. The six numbers take a point of the text (right and down from the start of its baseline) to pixels:
    /// x = m[0] a + m[2] b + m[4], y = m[1] a + m[3] b + m[5].
    std::function<void(Mask&, const std::string&, const std::array<double, 6>&)> write;
};
using MakePen = std::function<Pen(const LyricsPage&, const std::string& words)>;

/// The largest letters that fit, broken into rows of even length.
struct Fitted { std::vector<std::string> rows; double size = 0; };
Fitted fitWords(const std::string& words, const LyricsPage& p, double w, double h, const std::function<double(const std::string&)>& measure);
/// A soft blur whose weight falls off evenly over `wide` pixels.
void blur(Mask& m, double wide);
/// `scale` is pixels for each point of the page.
Mask drawMask(const std::string& words, const LyricsPage& p, const LyricsPage::Area& room, double scale, const Pen& pen);
/// The room's lit or wiped picture, showing only through the words. For `box("lyrics")`.
Image lightThrough(const SceneAssets& a, const Image& lit, const Mask& words);
/// Everything together. `covered` is what lies over the desktop, in pixels of the scene from its top left. Null if there is nothing to show.
Picture lyricsPicture(const SceneAssets& a, const Image& lit, const std::string& words, const std::vector<Box>& covered, const MakePen& pen);
}
