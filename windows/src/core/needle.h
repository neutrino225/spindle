#pragma once
// The arm as something to click: where it lies, and how it and the player keep agreeing.
#include "scene.h"

namespace spindle {
/// The part of the arm's rectangle that can be clicked, in pixels from its top left: a line a little wider than the arm, and an oval around its head.
struct NeedleShape {
    double x0, y0, x1, y1, thick, rx, ry;
    /// Nothing for a room whose arm has not been traced.
    static std::optional<NeedleShape> make(const std::string& room, bool down, int w, int h);
    bool holds(double x, double y) const;
};

/// Keeps the arm and the player in agreement when either of them starts or stops the music.
class NeedleState {
public:
    enum class Move { drop, lift, liftAndPause };
    bool down() const { return asked.value_or(heard); }
    /// The arm was clicked.
    Move touch();
    /// The player has been told to play.
    void toldToPlay() { told = true; }
    /// What the arm was put to by hand, until the player agrees.
    std::optional<bool> waitingFor() const { return asked; }
    /// The player did not do as it was told, so the arm goes back to what is true.
    void giveUp() { asked.reset(); told = false; }
    /// True if the music began by itself, from silence: the needle should be heard landing. Players may stop for a moment between two songs.
    bool player(bool playing, double t);
private:
    bool heard = false, told = false; double stopped = -1e9; std::optional<bool> asked;
};
}
