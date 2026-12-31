#pragma once
#include "win.h"
#include "../core/levels.h"
#include "../core/music.h"
#include <atomic>
namespace spindle {
/// Listens while the record turns, and says which dots of the display to light. Off, it does nothing at all.
/// Hears only the music app where Windows can do that (Windows 11, and late versions of 10), and otherwise what the PC plays. The sound is measured and forgotten.
class Ear {
public:
    std::function<void(const std::vector<bool>&)> onDots;       // on the main thread
    /// Nothing stops listening, and the bars sink.
    void follow(std::optional<Player> p);
    ~Ear() { drop(); }
private:
    struct Run { std::atomic<bool> on{true}, over{false}; HANDLE wake = CreateEventW(nullptr, FALSE, FALSE, nullptr); ~Run() { if (wake) CloseHandle(wake); } };
    std::shared_ptr<Run> run; std::optional<Player> player;
    void drop();
    static void listen(std::shared_ptr<Run> r, Player p, std::function<void(std::vector<bool>)> tell);
};
}
