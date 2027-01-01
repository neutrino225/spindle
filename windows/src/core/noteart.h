#pragma once
// The sticky note on the sleeve, bent and lit by Blender: note.jpg has its pictures one above the other, and note_mask.png how much each covers.
// First come the pictures of it landing, then two older notes that peek out from under it. The app only adds the words.
#include "lyricsart.h"

namespace spindle {
/// What to show on the sleeve, and where: the words of the top note, and how many lie under it.
struct NotePictures {
    Box box; double fps = 0;
    Picture under, top;                             // `top` is the note once it has settled
    Picture landing; int frames = 0, across = 0;    // every position it takes on the way, row by row
    std::vector<Point> edge;                        // of the settled paper, from the top left of `box`
};
struct NoteArt {
    using Read = std::function<Picture(const std::string& path)>;
    /// The pen measures and writes letters whose em is this tall.
    static constexpr double em = 100;
    static std::shared_ptr<const NotePictures> draw(const SceneAssets& a, const std::string& words, const std::string& from, int older, bool landing, const Read& read, const Pen& pen);
    /// Writing on a flat square. Every letter is a little different, but the same note always looks the same.
    static Mask write(const std::string& words, const std::string& from, int side, const Pen& pen);
    /// What is written in one go: a letter with its marks, or a whole line where letters change shape beside each other.
    static std::vector<std::string> pieces(const std::string& line);
};
}
