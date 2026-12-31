#include "needle.h"
#include <cmath>

namespace spindle {
std::optional<NeedleShape> NeedleShape::make(const std::string& room, bool down, int w, int h) {
    struct Arm { const char* room; Point pivot, resting, playing; };       // in parts of the rectangle, the same as in Needle.swift
    static const Arm arms[] = {{"dusk", {0.63, 0.34}, {0.72, 0.78}, {0.16, 0.73}}, {"gold", {0.635, 0.33}, {0.76, 0.73}, {0.26, 0.68}}, {"rain", {0.47, 0.31}, {0.62, 0.73}, {0.18, 0.70}}};
    for (auto& a : arms) if (room == a.room) { Point e = down ? a.playing : a.resting; return NeedleShape{a.pivot.x * w, a.pivot.y * h, e.x * w, e.y * h, w * 0.085, w * 0.095, w * 0.071}; }
    return {};
}
bool NeedleShape::holds(double x, double y) const {
    double ex = (x - x1) / rx, ey = (y - y1) / ry; if (ex * ex + ey * ey <= 1) return true;
    double dx = x1 - x0, dy = y1 - y0, t = std::fmax(0, std::fmin(1, ((x - x0) * dx + (y - y0) * dy) / (dx * dx + dy * dy)));
    return std::hypot(x - x0 - t * dx, y - y0 - t * dy) <= thick / 2;
}
NeedleState::Move NeedleState::touch() {
    if (!down()) { asked = true; told = false; return Move::drop; }
    bool pause = heard || told; asked = pause ? std::optional(false) : std::nullopt; told = false; return pause ? Move::liftAndPause : Move::lift;
}
bool NeedleState::player(bool playing, double t) {
    bool began = playing && !heard && !asked && t - stopped > 1.5;
    if (heard && !playing) stopped = t;
    heard = playing; if (asked == playing) giveUp();
    return began;
}
}
