#pragma once
#include "win.h"
#include "../core/record.h"
namespace spindle {
/// Records that people send each other. They travel in a link and are kept in one small file here, never anywhere else.
class Post {
public:
    /// A record came, was played or was thrown away.
    std::function<void()> onChange;
    void open(const std::string& support);
    const Shelf& shelf() const { return kept; }
    void add(const Record& r);
    void remove(const Record& r);
    /// True if a note should be seen landing.
    bool played(const Track& t);
    /// Opens the page where a note is written. The song is in the part of the address that is never sent.
    void send(const Track& t);
    /// In the player used last, or one that is installed, or else on its website. Only ever because the user clicked a record.
    void play(const Record& r, std::optional<Player> last);

    /// Spindle opened by a link while it was already open: the link goes to the first one.
    static bool handOver(const std::string& link);
    static std::optional<Record> handed(LPARAM l);
    /// The record in the link Windows opened Spindle with, if there is one.
    static std::string linkOpened();
private:
    Shelf kept; std::wstring file;
    void change(const std::function<void(Shelf&)>& body);
};
/// In the user's browser, or the app that opens such addresses. `shown` is what the log may say about it.
void visit(const std::string& address, const std::string& shown = "");
}
