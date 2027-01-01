#pragma once
#include "win.h"
#include "../core/levels.h"
#include "../core/motion.h"
#include "../core/noteart.h"
#include "../core/music.h"
#include "../core/scene.h"
#include <d3d11_1.h>
#include <dcomp.h>

namespace spindle {
/// The connection to Windows' compositor, which keeps the pictures and plays the movement in its own process.
struct Graphics {
    Com<ID3D11Device> device; Com<ID3D11DeviceContext> context; Com<IDCompositionDevice> dcomp;
    static std::shared_ptr<Graphics> make();
    bool healthy() const;
    /// Copies a picture into the compositor.
    Com<IDCompositionSurface> surface(const Image& i, bool opaque);
    bool draw(IDCompositionSurface* to, const Image& i);
    /// Hands working memory back once the pictures are in place.
    void rest();
};

/// The pictures a room starts with, read off the main thread.
struct RoomPictures {
    std::shared_ptr<const SceneAssets> assets; Picture base, arm, fixed;
    static std::shared_ptr<RoomPictures> read(const std::string& room, int w, int h);
};
struct Patches { Picture now, label, pile, display; std::shared_ptr<const BarsArt> bars; };

/// One room on the desktop. Everything is a still except the label; this does no work between changes.
class Stage : public std::enable_shared_from_this<Stage> {
public:
    Stage(std::shared_ptr<Graphics> g, std::shared_ptr<const SceneAssets> a) : assets(std::move(a)), g(std::move(g)) {}
    ~Stage();
    bool build(const RoomPictures& p, int w, int h);
    void fit(int w, int h);
    /// Leaves whatever is missing as it was.
    void show(const Patches& p, bool animated);
    /// `moving` turns the record; `playing` puts the arm on it. They differ on battery, for example.
    void update(bool playing, bool moving, bool animated);
    /// Where the moving parts are, in the window.
    Rect moving() const;
    Rect wordsPlace() const;
    Rect armPlace() const;
    /// Takes a place on the display to the scene's own pixels, from its top left.
    Box toScene(const Rect& r) const;
    /// Shows one line of a song. Without one the place stays ready but bare, and once `ready` is false it is put away. `fog` is needed only the first time.
    void lyrics(const Picture& line, const Picture& fog, bool ready, bool animated);
    bool hasBars() const { return art != nullptr; }
    /// Which dots at the end of the display are lit, top row first. Nothing else is drawn again.
    void bars(const std::vector<bool>& on);
    void noBars();
    /// Puts a note on the sleeve, or takes it away. If it is meant to land, it does so now.
    void stick(const std::shared_ptr<const NotePictures>& p, bool animated);
    /// Where the settled note is, in the window, and its edge from that corner. Nothing without one.
    std::vector<POINT> notePlace(Rect& r) const;
    IDCompositionVisual* root() const { return top.get(); }
    const std::shared_ptr<const SceneAssets> assets;
private:
    using Visual = Com<IDCompositionVisual>;
    struct Slot { Visual box, picture, coming; Com<IDCompositionSurface> next; };
    std::shared_ptr<Graphics> g;
    Visual top, plane, turner, armBox, armPicture;
    Slot now, pile, display, label, words;
    Visual under, paper, sheet; Box noteBox{}; std::vector<Point> noteEdge; UINT_PTR noteTimer = 0;
    Visual glow; std::shared_ptr<const BarsArt> art; Com<IDCompositionSurface> dots; bool glows = false;
    Visual mist; double mistFrom = 0, mistTo = 0, mistStart = 0, mistOver = 0; bool misted = false;
    Com<IDCompositionRotateTransform> turn;
    Com<IDCompositionSurface> strip;       // all twelve pictures of the arm, only while it moves
    Motion motion; bool wantPlaying = false, wantMoving = false, wantAnimated = false, reading = false;
    int width = 0, height = 0; UINT_PTR fadeTimer = 0, armTimer = 0, wordsTimer = 0, mistTimer = 0;
    Visual add(IDCompositionVisual* to, IDCompositionVisual* above, float x, float y);
    void put(Slot& s, const Picture& p, bool opaque, bool fade);
    void finishFades();
    void finishWords();
    bool fade(IDCompositionVisual* v, double from, double to, double over, double t);
    Rect onDisplay(int x0, int y0, int x1, int y1) const;
    void step();
    void settle();
    void playTurn(double t);
};
}
