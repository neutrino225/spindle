#pragma once
// What the installer looks like: the turntable, with its own display showing how far it is, over the website's colours.
#include "../core/canvas.h"
#include "../core/motion.h"
#include "../core/songdisplay.h"
#include "../core/whole.h"
namespace spindle {
enum class Step { ready, update, working, done, failed, remove, removing, removed };
struct SetupState { Step step = Step::ready; float progress = 0; std::string problem, version; bool hot = false, down = false, focus = false; };
struct SetupWords { std::string title, line, small, button, display; };
SetupWords wordsFor(const SetupState& s);

struct SetupLayout { static constexpr float width = 720, picture = 405, height = 548; static constexpr RectF words{36, 420, 480, 100}, button{540, 448, 144, 46}; };

/// The room above the words. Holds nothing but pictures once `open` returns.
class SetupScene {
public:
    /// `room` is a folder with one export in it.
    bool open(const std::string& room, const Reader& read, const SongDisplay::Smooth& smooth);
    void arm(int i);
    void say(const std::string& words);
    /// Lets go of the room's files, keeping the last picture.
    void close() { assets.reset(); kept.clear(); }
    bool ready() const { return whole.w; }
    /// The part around the turntable, resized.
    Image view(int w, int h) const;
    bool has() const { return bool(assets); }
private:
    std::shared_ptr<const SceneAssets> assets; Reader read; std::map<std::string, Picture> kept; SongDisplay::Smooth smooth; Shown shown; Image whole; Box cut{}; int at = 0;
    void draw();
};
Image drawSetup(const SetupState& s, const Image& room, bool dark, int w, float scale, const std::function<void(Image&, const std::string&, RectF box, float size, bool strong, Colour, bool centre)>& text);
}
