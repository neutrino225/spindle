#pragma once
// A record that someone sends: the song, a note and a name, all of it in the link itself. site/record-link.js and app/Sources/SpindleCore/Record.swift follow the same rules,
// and app/Tests/Fixtures/records.txt keeps the three in step. Whoever made the link could have put anything in it, so nothing is taken as it comes.
#include "music.h"

namespace spindle {
struct Record {
    std::string title, artist, album, words, from;
    std::string spotify, apple, cover;       // where the song is on Spotify and Apple Music, and the address of its cover
    /// Nothing if there is no song in it.
    static std::optional<Record> read(const std::string& fragment);
    /// The link a click on the website opens.
    static std::optional<Record> link(const std::string& address);
    static std::optional<Record> of(const Track& t);
    std::string fragment() const;
    /// Players write the same song in slightly different ways: "Harlem", "Harlem (Remastered)", "Harlem - Live".
    bool isSame(const Track& t) const;
    bool operator==(const Record&) const = default;
    /// What opens it in Spotify or Apple Music: the song itself if the link says where it is, otherwise a search.
    std::string place(Player p, bool web) const;
};

/// The records people sent, newest first, on this computer only. Each keeps its note until it is thrown away.
class Shelf {
public:
    struct Kept { Record record; bool isNew; bool operator==(const Kept&) const = default; };
    std::vector<Kept> all;
    Shelf() = default;
    /// One record a line, as in its link. New ones have a star.
    explicit Shelf(const std::string& text);
    std::string text() const;
    int fresh() const;
    void add(const Record& r);
    void remove(const Record& r);
    /// The notes for this song, newest first.
    std::vector<Record> notes(const Track& t) const;
    /// This song is on now. True if one of its records had not been played before. Without a note there is nothing more to keep.
    bool played(const Track& t);
};
}
