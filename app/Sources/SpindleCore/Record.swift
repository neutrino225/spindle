import Foundation

/// A record that someone sends: the song, a note and a name, all of it in the link itself. site/record-link.js and windows/src/core/record.cpp follow the same rules,
/// and Tests/Fixtures/records.txt keeps the three in step. Whoever made the link could have put anything in it, so nothing is taken as it comes.
public struct Record: Equatable, Sendable {
    public private(set) var title = "", artist = "", album = "", words = "", from = ""
    /// Where the song is on Spotify, and its cover on Spotify's or Apple's servers.
    public private(set) var spotify = "", apple = "", cover = ""
    private static let parts: [(key: Character, most: Int, at: WritableKeyPath<Record, String> & Sendable)] = [("t", 200, \.title), ("a", 200, \.artist), ("l", 200, \.album), ("s", 0, \.spotify), ("m", 0, \.apple), ("c", 0, \.cover), ("n", 80, \.words), ("b", 24, \.from)]

    /// Nil if there is no song in it.
    public init?(_ fragment: String) {
        var seen: Set<Character> = []
        for p in fragment.split(separator: "&") {
            guard let k = p.first, p.dropFirst().first == "=", !seen.contains(k), let part = Self.parts.first(where: { $0.key == k }), var v = String(p.dropFirst(2)).removingPercentEncoding else { continue }
            if part.most > 0 { v = Self.tidy(v, part.most) } else if !Self.isPlain(v, k) { continue }
            if !v.isEmpty { self[keyPath: part.at] = v; seen.insert(k) }
        }
        if title.isEmpty { return nil }
    }
    /// The link a click on the website opens.
    public init?(link: URL) { guard link.scheme?.lowercased() == "spindle", link.host()?.lowercased() == "record", let q = link.query(percentEncoded: true) else { return nil }; self.init(q) }
    public init?(track t: Track, cover: String = "") {
        func part(_ k: String, _ v: String) -> String { k + "=" + Self.escaped(v) }
        let id = t.id.hasPrefix("spotify:track:") ? String(t.id.dropFirst(14)) : ""
        self.init([part("t", t.title), part("a", t.artist), part("l", t.album), part("s", id), part("c", cover)].joined(separator: "&"))
    }
    public var fragment: String { Self.parts.compactMap { self[keyPath: $0.at].isEmpty ? nil : "\($0.key)=" + Self.escaped(self[keyPath: $0.at]) }.joined(separator: "&") }

    private static func escaped(_ s: String) -> String { s.addingPercentEncoding(withAllowedCharacters: CharacterSet(charactersIn: "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_.~"))! }
    private static func tidy(_ s: String, _ most: Int) -> String {
        func gap(_ c: UInt32) -> Bool { c <= 0x20 || 0x7f...0xa0 ~= c || 0x2028...0x202f ~= c || 0x2066...0x2069 ~= c || [0x200b, 0x200e, 0x200f, 0xfeff].contains(c) }      // gaps of every kind, and marks that turn writing round
        var out = String.UnicodeScalarView(), n = 0
        for w in s.unicodeScalars.split(whereSeparator: { gap($0.value) }) {
            if n > 0 { if n + 1 >= most { break }; out.append(" "); n += 1 }
            for c in w where n < most { out.append(c); n += 1 }
        }
        return String(out)
    }
    private static func isPlain(_ s: String, _ k: Character) -> Bool {
        switch k {
        case "s": s.wholeMatch(of: /[A-Za-z0-9]{22}/) != nil
        case "m": s.wholeMatch(of: /[0-9]{1,20}/) != nil
        default: s.wholeMatch(of: /https:\/\/(i\.scdn\.co\/image\/[a-z0-9]{1,80}|is[0-9]-ssl\.mzstatic\.com\/image\/[A-Za-z0-9\/_.\-]{1,300})/) != nil
        }
    }

    /// Players write the same song in slightly different ways: "Harlem", "Harlem (Remastered)", "Harlem - Live".
    public func isSame(as t: Track) -> Bool { !spotify.isEmpty && t.id == "spotify:track:" + spotify || Self.same(title, artist, t.title, t.artist) }
    static func same(_ t: String, _ a: String, _ u: String, _ b: String) -> Bool {
        let x = plain(a), y = plain(b), k = key(t); return !k.isEmpty && k == key(u) && (x.isEmpty || y.isEmpty || holds(x, y) || holds(y, x))
    }
    private static func holds(_ a: [UInt32], _ b: [UInt32]) -> Bool { a.count >= b.count && (0...(a.count - b.count)).contains { a[$0..<($0 + b.count)].elementsEqual(b) } }
    private static func key(_ s: String) -> [UInt32] {
        let c = s.unicodeScalars.map(\.value), cut = c.indices.dropLast().first { c[$0] == 0x20 && [0x28, 0x5b, 0x2d].contains(c[$0 + 1]) }, k = cut.map { plain(c[..<$0]) } ?? []; return k.isEmpty ? plain(c[...]) : k
    }
    private static func plain(_ s: String) -> [UInt32] { plain(s.unicodeScalars.map(\.value)[...]) }
    private static func plain(_ s: ArraySlice<UInt32>) -> [UInt32] { s.compactMap { 0x41...0x5a ~= $0 ? $0 + 32 : 0x30...0x39 ~= $0 || 0x61...0x7a ~= $0 || $0 > 0x7f ? $0 : nil } }
}

/// The records people sent, newest first, on this computer only. Each keeps its note until it is thrown away.
public struct Shelf: Sendable {
    public struct Kept: Equatable, Sendable { public let record: Record; public var isNew: Bool }
    public private(set) var all: [Kept] = []
    private let most = 100
    public init() {}
    /// One record a line, as in its link. New ones have a star.
    public init(text: String) { all = text.split(separator: "\n").prefix(most).compactMap { l in Record(String(l.hasPrefix("*") ? l.dropFirst() : l)).map { Kept(record: $0, isNew: l.hasPrefix("*")) } } }
    public var text: String { all.map { ($0.isNew ? "*" : "") + $0.record.fragment + "\n" }.joined() }
    public var hasNew: Bool { all.contains(where: \.isNew) }

    public mutating func add(_ r: Record) { all.removeAll { $0.record == r }; all.insert(Kept(record: r, isNew: true), at: 0); all = Array(all.prefix(most)) }
    public mutating func remove(_ r: Record) { all.removeAll { $0.record == r } }
    /// The notes for this song, newest first.
    public func notes(for t: Track) -> [Record] { all.map(\.record).filter { !$0.words.isEmpty && $0.isSame(as: t) } }
    /// This song is on now. True if one of its records had not been played before. Without a note there is nothing more to keep.
    public mutating func played(_ t: Track) -> Bool {
        var any = false
        for i in all.indices where all[i].isNew && all[i].record.isSame(as: t) { all[i].isNew = false; any = any || !all[i].record.words.isEmpty }
        all.removeAll { !$0.isNew && $0.record.words.isEmpty }; return any
    }
}
