#pragma once
// The bars at the end of the display: how high they are, and how they look in a room.
#include "scene.h"

namespace spindle {
/// Turns sound into ten bars, low notes on the left, each with a dot that marks its last peak and drifts down.
/// Heights run from 0 to 1. The sound itself is forgotten as soon as it is measured. The Mac app does the same sums.
class Levels {
public:
    static constexpr int bands = 10, width = bands * 3, height = 13;
    /// The next piece of sound. Called about 16 times a second.
    void hear(const float* sound, int count, double rate);
    /// The music stopped: everything sinks.
    void sink(float dt);
    /// Lit dots, top row first.
    std::vector<bool> dots() const;
    std::array<float, bands> bars{}, peaks{};
private:
    static constexpr int size = 1024;
    std::array<float, bands> loudest{}; std::array<float, size> recent{};
};

/// The end of the display with every dot lit, and which dot each of its pixels belongs to.
struct BarsArt {
    Box box; Image lit; std::vector<int16_t> dot;       // the box is in scene pixels from the top left; -1 is no dot
    /// From the whole display lit by the compositor.
    static std::shared_ptr<const BarsArt> make(const SceneAssets& a, const Picture& whole);
    /// See-through except where a dot is lit.
    Image draw(const std::vector<bool>& on) const;
};
}
