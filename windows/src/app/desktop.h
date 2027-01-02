#pragma once
#include "ear.h"
#include "media.h"
#include "crackle.h"
#include "post.h"
#include "stage.h"

namespace spindle {
/// The window behind the icons, kept in step with the music and the power rules.
class Desktop {
public:
    Desktop(const std::string& scenes, const std::string& support, CoverKeeper::Load load, LyricsFollower::World world, Post& post);
    ~Desktop();
    const std::vector<Room> rooms;
    std::string room;
    bool shown() const { return isShown; }
    void show();
    void hide();
    void choose(const Room& r);
    void music(const PlayerState& s);
    void retryCover() { covers.retry(); }
    bool spinOnBattery() const { return policy.spinOnBattery; }
    void setSpinOnBattery(bool on);
    bool showLyrics() const { return wantLyrics; }
    void setShowLyrics(bool on);
    bool showBars() const { return wantBars; }
    void setShowBars(bool on);
    bool needleSound() const { return wantNeedleSound; }
    void setNeedleSound(bool on);
    /// Tells the player to play or to pause, after a click on the needle.
    std::function<void(Player, bool)> onNeedle;
    LyricsFollower lyrics;
    /// Finds the notes for the song on the sleeve again, after another song came on or a record was sent or thrown away.
    void takeNotes();
    std::optional<Track> track() const { return covers.track; }
    Picture cover() const { return covers.art; }
    /// Passes on what the main window hears: displays, power, lock, settings.
    void heard(UINT message, WPARAM w, LPARAM l);
    void explorerRestarted();
    HWND window() const { return hwnd; }
private:
    HWND hwnd = nullptr, parent = nullptr; HMONITOR monitor = nullptr; RECT area{};
    std::shared_ptr<Graphics> graphics; Com<IDCompositionTarget> target; std::shared_ptr<Stage> stage;
    CoverKeeper covers; PowerPolicy policy; SpinCue cue; std::string pileFile; Strand disk;
    bool isShown = false, asleep = false, locked = false, drawing = false, sceneSeen = true, wordsSeen = true, wantLyrics = false, wantBars = false, closing = false;
    Picture lit; int line = 0; std::shared_ptr<const std::vector<RECT>> icons;       // kept only while a song has words
    unsigned waiting = 0; bool waitingAnimated = false; int opening = 0, attempts = 0;
    Ear ear; Player player = Player::spotify; bool hasPlayer = false;
    NeedleState needle; NeedleButton button; HWND holder = nullptr; std::string shownRoom; bool wantNeedleSound = true; double opened = 0; UINT_PTR dropTimer = 0, patience = 0;
    Post& letters; std::vector<Record> notes; std::optional<Track> lands, noted; int drawn = 0; NeedleButton pile;      // the note on top comes first
    void turnNotes();
    void drawNotes(bool animated);
    void touchNeedle();
    /// A note is to be seen landing on the sleeve that is there now, not on the one of the song before.
    bool landsHere() const { return lands && lands == noted; }
    void land(bool byHand);
    void tell(bool on);
    void placeNeedle();
    UINT_PTR restTimer = 0, rebuildTimer = 0, lookTimer = 0; std::vector<HPOWERNOTIFY> power; HWINEVENTHOOK hooks[4] = {}, hookedWindow = nullptr; DWORD hookedThread = 0;
    void rebuild();
    void rebuildSoon(int ms);
    void open();
    void close();
    void redraw(unsigned parts, bool animated);
    void drawNext();
    void refresh(bool animated);
    void drawLine(bool animated);
    void look();
    void watch(bool on);
    void lookSoon();
    void readSettings();
    static LRESULT CALLBACK proc(HWND, UINT, WPARAM, LPARAM);
    static void CALLBACK moved(HWINEVENTHOOK, DWORD, HWND, LONG, LONG, DWORD, DWORD);
};
}
