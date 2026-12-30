#pragma once
// Where the arm and the record are at any moment. Windows plays the movement by itself;
// these know the same curve, so a change can start from exactly where things are.
#include <cmath>
#include <vector>

namespace spindle {
/// The record's angle over time: a steady change of speed, then constant speed. Radians, negative is clockwise from above.
struct Spin {
    static constexpr double turn = 1.8, full = -2 * 3.14159265358979323846 / turn;   // 33 1/3 rpm
    double start = 0, angle = 0, from = 0, to = 0, ramp = 0;
    double velocity(double t) const { return ramp > 0 && t < start + ramp ? from + (to - from) * std::fmax(0, t - start) / ramp : to; }
    double at(double t) const {
        double e = std::fmax(0, t - start), r = std::fmin(e, ramp);
        return angle + (ramp > 0 ? from * r + (to - from) * r * r / (2 * ramp) : 0) + to * std::fmax(0, e - ramp);
    }
    Spin changing(double v, double t, double fullRamp) const {
        double now = velocity(t);
        return {t, std::fmod(at(t), 2 * 3.14159265358979323846), now, v, fullRamp * std::fabs(v - now) / std::fabs(full)};
    }
};

/// The arm: a run of pictures shown one after another.
struct ArmMove {
    static constexpr double step = 0.075;
    static constexpr int last = 11;
    std::vector<int> path{0};
    double start = 0;
    size_t index(double t) const { double i = std::floor((t - start) / step + 1e-6); return i <= 0 ? 0 : std::fmin(i, double(path.size() - 1)); }
    int at(double t) const { return path[index(t)]; }
    double length() const { return path.size() > 1 ? double(path.size()) * step : 0; }
};

struct Motion {
    bool playing = false;
    ArmMove arm;
    Spin spin;
    /// The pictures the arm will need for this change, so they can be read before the move starts. Empty if it stays put.
    std::vector<int> armPath(bool on, bool animated, double t) const {
        if (on == playing) return {};
        int end = on ? ArmMove::last : 0;
        if (!animated) return {end};
        std::vector<int> p; int d = on ? 1 : -1;
        for (int i = arm.at(t); i != end + d; i += d) p.push_back(i);
        return p;
    }
    void moveArm(bool on, std::vector<int> path, double t) { playing = on; arm = {std::move(path), t}; }
    /// `moving` turns the record. Returns false if it already does what is asked.
    bool turnRecord(bool moving, bool animated, double t) {
        double target = moving ? Spin::full : 0;
        if (spin.to == target) return false;
        spin = spin.changing(target, t, !animated ? 0 : moving ? 1.2 : 1.6); return true;
    }
};
}
