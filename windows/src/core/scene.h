#pragma once
// One exported room: where things are, and how light falls on a cover put into it.
#include "basics.h"
#include <array>
#include <map>

namespace spindle {
struct Point { double x, y; };
using Quad = std::array<Point, 4>;
struct Box { int x, y, w, h; };

/// Maps the unit square (origin bottom left) onto a four-cornered shape. Rows first.
struct Homography {
    double m[3][3];
    explicit Homography(const Quad& q);
    Homography inverse() const;
    Point map(double u, double v) const;
private:
    Homography() = default;
};

enum class Slot { now, pile, display };
const char* name(Slot s);

/// Where a room keeps its lyrics, and what they are made of. Measured in points of a flat page that the scene lays on the wall, desk or window.
struct LyricsPage {
    struct Area { double x, y, w, h; };        // origin bottom left
    double w = 0, h = 0, stretch = 1; bool finger = false;       // written on misted glass, or made of light
    Area area{}; double letters = 0;           // for the words, and the size of the largest letters
    std::optional<Area> spare;                 // another place, for when something on the desktop covers part of the first
    /// The clearest place for the words, given what is in the way.
    Area room(const std::vector<Area>& things) const;
};

/// One exported scene. Positions and raw rows run bottom to top, as Blender writes them.
class SceneAssets {
public:
    /// Null if the folder is not a complete export.
    static std::shared_ptr<const SceneAssets> open(const std::string& folder);
    /// The export whose shape is closest to the display, then the closest in size.
    static std::shared_ptr<const SceneAssets> best(const std::string& room, int w, int h);

    std::string folder;
    int width = 0, height = 0;
    float lookMin = 0, lookMax = 0;
    std::array<float, 3> labelBlack{}, labelLight{};
    Mapped look;
    std::optional<LyricsPage> lyrics;       // nothing if the room has no place for them
    bool has(Slot s) const { return rects.count(name(s)) && quads.count(name(s)); }
    const Quad& quad(const std::string& n) const { return quads.at(n); }
    /// In pixels, origin top left, the way Windows counts.
    Box box(const std::string& n) const { Box b = rects.at(n); b.y = height - b.y - b.h; return b; }
    const Box& raw(const std::string& n) const { return rects.at(n); }
    std::string file(const std::string& n) const { return folder + "/" + n; }
    static std::string armFile(int i);
    /// The 4 by 4 matrix that lays the 256 pixel label picture on the record. Row vectors, origin top left.
    std::array<float, 16> labelPlane() const;
private:
    std::map<std::string, Quad> quads;
    std::map<std::string, Box> rects;
};
constexpr int labelSize = 256;

/// One room the user can choose.
struct Room {
    std::string id, folder;
    std::string title() const;
    bool operator==(const Room& o) const { return id == o.id; }
    static std::vector<Room> available(const std::string& root);
    static const Room* pick(const std::string& saved, const std::vector<Room>& all);
};

/// The middle of the picture, resized to fill the given size.
Image fitted(const Image& in, int w, int h);

/// Puts album art into the scene with the light Blender measured there: black + art x light. Runs once per album.
class Compositor {
public:
    explicit Compositor(std::shared_ptr<const SceneAssets> a) : assets(std::move(a)) {}
    /// The part of the scene around one cover, for `box(slot)`. Null if the scene has no such cover.
    Picture patch(Slot s, const Image* art) const;
    /// The record's paper label, already lit. It turns under a fixed highlight layer.
    Picture label(const Image* art) const;
private:
    std::shared_ptr<const SceneAssets> assets;
};
}
