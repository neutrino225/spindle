#pragma once
// Asks GitHub now and then whether there is a newer Spindle. It only says so; the app's updater puts it in place when the user wants that.
#include "basics.h"
#include <functional>
#include <optional>
#include <string>

namespace spindle {
class Updates {
public:
    /// A finished release: its version, and what its setup must look like. Without a checksum it is not installed, only pointed at.
    struct Found {
        std::string version, sha256; int64_t size = 0;
        std::string file() const { return "/neutrino225/spindle/releases/download/v" + version + "/Spindle-Setup.exe"; }
        bool operator==(const Found&) const = default;
    };
    static std::optional<Found> read(const std::string& mine, const std::string& answer);
    /// `mine` is the version that is running. In GitHub's answer about the latest release, the version it is of:
    /// only if it is finished, newer and has a download for Windows.
    static std::optional<std::string> newer(const std::string& mine, const std::string& answer);
    static std::string page(const std::string& version);
    static constexpr const char* path = "/repos/neutrino225/spindle/releases/latest";
    static constexpr double soon = 10, day = 24 * 3600;      // seconds

    struct World {
        std::function<double()> now;                                          // seconds, also counting while the computer sleeps
        std::function<void(double, std::function<void()>)> wake;              // once, in place of any earlier one; never wakes the computer
        std::function<void()> sleep;
        std::function<void(std::function<void(std::optional<std::string>)>)> ask;      // GitHub's answer, or nothing
    };
    Updates(World w, std::string mine) : world(std::move(w)), mine(std::move(mine)) {}
    /// Whether it looks by itself. Switched off, it forgets what it knew and only asks when told to.
    void turn(bool on);
    bool isOn() const { return on; }
    enum class Answer { newer, current, none };
    /// Asks right now, because someone wants to know.
    void check(std::function<void(Answer)> done);
    /// The computer was asleep, so a day may have gone by.
    void resumed();
    /// The newer version, such as "1.2.0".
    std::optional<std::string> available() const { return found ? std::optional(found->version) : std::nullopt; }
    const std::optional<Found>& release() const { return found; }
    std::function<void()> onChange;
private:
    World world; std::string mine; bool on = false; int turns = 0; std::optional<double> last; std::optional<Found> found;
    void look();
    void set(std::optional<Found> v) { if (v == found) return; found = std::move(v); if (onChange) onChange(); }
};
}
