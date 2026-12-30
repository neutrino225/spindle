import Foundation

/// Words with the moment each line begins, in order.
public struct Lyrics: Equatable, Sendable {
    public struct Line: Equatable, Sendable { public let time: Double, text: String }
    public let lines: [Line]
    public init(lines: [Line]) { self.lines = lines }

    /// Reads the usual timed format, "[01:02.50] words". Nil if nothing in it has a time.
    public init?(lrc: String) {
        var found: [Line] = [], shift = 0.0
        for row in lrc.split(whereSeparator: \.isNewline) {
            var rest = row.drop(while: \.isWhitespace), times: [Double] = []
            while rest.first == "[", let end = rest.firstIndex(of: "]") {
                let tag = rest[rest.index(after: rest.startIndex)..<end]
                if let t = Self.seconds(tag) { times.append(t) }
                else if tag.lowercased().hasPrefix("offset:"), let ms = Double(tag.dropFirst(7).trimmingCharacters(in: .whitespaces)) { shift = ms / 1000 }
                else if times.isEmpty { rest = ""; break } else { break }      // a note about the song, or brackets that are part of the words
                rest = rest[rest.index(after: end)...].drop(while: \.isWhitespace)
            }
            let words = rest.replacing(/<\d+:\d+(\.\d+)?>/, with: "").split(whereSeparator: \.isWhitespace).joined(separator: " ")
            let text = words.contains { $0.isLetter || $0.isNumber } ? words : ""      // a lone note sign means nobody is singing
            found += times.map { Line(time: $0, text: text) }
        }
        guard found.contains(where: { !$0.text.isEmpty }) else { return nil }
        lines = found.enumerated().sorted { ($0.element.time, $0.offset) < ($1.element.time, $1.offset) }.map { Line(time: max(0, $0.element.time - shift), text: $0.element.text) }
    }
    /// Whether the words are in an Indian script or Urdu's, rather than in English letters.
    var isInSouthAsianScript: Bool {
        let sung = lines.filter { !$0.text.isEmpty }
        return sung.count { $0.text.unicodeScalars.contains { (0x900...0xDFF).contains($0.value) || (0x600...0x6FF).contains($0.value) } } * 5 > sung.count
    }
    private static func seconds(_ s: Substring) -> Double? {
        let p = s.split(separator: ":"); guard p.count == 2, let m = Int(p[0]), let s = Double(p[1]), m >= 0, s >= 0 else { return nil }
        return Double(m) * 60 + s
    }

    /// The words at this moment (empty when nobody is singing), and when they next change.
    public func at(_ t: Double) -> (text: String, next: Double?) {
        var lo = 0, hi = lines.count
        while lo < hi { let mid = (lo + hi) / 2; if lines[mid].time <= t { lo = mid + 1 } else { hi = mid } }
        return (lo == 0 ? "" : lines[lo - 1].text, lo < lines.count ? lines[lo].time : nil)
    }
}

public protocol LyricsSource: Sendable {
    /// Nil if the song has no timed words. Throws if it could not find out.
    func lyrics(for t: Track, duration: Double?) async throws -> Lyrics?
}

/// lrclib.net, a free library that anyone can add to. It is told the song's title, artist, album and length, and nothing else.
public struct LyricsLibrary: LyricsSource {
    enum Failure: Error { case busy(Int) }
    public init() {}
    static func request(_ t: Track, duration: Double?) -> URLRequest {
        request("get", [("track_name", t.title), ("artist_name", t.artist), ("album_name", t.album), ("duration", duration.map { String(Int($0.rounded())) } ?? "")])
    }
    /// Wider and wider. A film song may be listed under its composer, its singer or both.
    static func searches(_ t: Track) -> [URLRequest] {
        let title = plain(t.title); return [request("search", [("track_name", title), ("artist_name", t.artist)]), request("search", [("track_name", title)]), request("search", [("q", title + " " + t.artist)])]
    }
    private static func request(_ what: String, _ about: [(String, String)]) -> URLRequest {
        var u = URLComponents(string: "https://lrclib.net/api/" + what)!
        u.queryItems = about.filter { !$0.1.isEmpty }.map { URLQueryItem(name: $0.0, value: $0.1) }
        u.percentEncodedQuery = u.percentEncodedQuery?.replacingOccurrences(of: "+", with: "%2B")
        var r = URLRequest(url: u.url!); r.setValue("DesktopLyrics/1.0", forHTTPHeaderField: "User-Agent"); return r
    }
    private struct Answer: Decodable { let trackName, artistName, syncedLyrics: String?, duration: Double? }
    static func read(_ d: Data) throws -> Lyrics? { try JSONDecoder().decode(Answer.self, from: d).syncedLyrics.flatMap { Lyrics(lrc: $0) } }
    /// The best of what a search found: the same title and nearly the same length, or its lines would come at the wrong time.
    /// Hindi, Urdu and the like are often listed twice, and the version in English letters comes first.
    static func pick(_ d: Data, for t: Track, duration: Double) throws -> Lyrics? {
        let title = letters(plain(t.title)), artist = letters(t.artist)
        let fits = try JSONDecoder().decode([Answer].self, from: d).filter { a in a.syncedLyrics != nil && a.duration.map { abs($0 - duration) <= 2.5 } == true && a.trackName.map { letters(plain($0)) == title } == true }
        func known(_ a: Answer) -> Bool { letters(a.artistName ?? "").contains(artist) }
        let best = fits.sorted { (known($0) ? 0 : 1, abs($0.duration! - duration)) < (known($1) ? 0 : 1, abs($1.duration! - duration)) }.compactMap { Lyrics(lrc: $0.syncedLyrics!) }
        return best.first { !$0.isInSouthAsianScript } ?? best.first
    }
    /// The title without extras such as (From "A Film"), [Live] or - Remastered 2011.
    static func plain(_ title: String) -> String {
        let s = title.replacing(/\s*[(\[][^)\]]*[)\]]/, with: "").replacing(/\s+-\s+.*$/, with: "").trimmingCharacters(in: .whitespaces); return s.isEmpty ? title : s
    }
    private static func letters(_ s: String) -> String { String(String.UnicodeScalarView(s.folding(options: [.caseInsensitive, .diacriticInsensitive, .widthInsensitive], locale: nil).unicodeScalars.filter { $0.properties.isAlphabetic || $0.properties.numericType != nil })) }
    public func lyrics(for t: Track, duration: Double?) async throws -> Lyrics? {
        let c = URLSessionConfiguration.ephemeral; c.timeoutIntervalForRequest = 10; c.urlCache = nil; c.httpCookieStorage = nil
        let session = URLSession(configuration: c); defer { session.finishTasksAndInvalidate() }   // keep no connection open
        func get(_ q: URLRequest) async throws -> Data? {
            let (d, r) = try await session.data(for: q), code = (r as? HTTPURLResponse)?.statusCode ?? 0
            guard code == 200 || code == 404 else { throw Failure.busy(code) }; return code == 200 ? d : nil
        }
        var found = try await get(Self.request(t, duration: duration)).flatMap { try Self.read($0) }
        guard let duration, found?.isInSouthAsianScript != false else { return found }      // without a length, nothing tells a likely match from a wrong one
        for q in Self.searches(t) {
            do {
                guard let d = try await get(q), let l = try Self.pick(d, for: t, duration: duration) else { continue }
                if !l.isInSouthAsianScript { return l }; found = found ?? l
            } catch { if found == nil { throw error } }
        }
        return found
    }
}

extension Track {
    /// Adverts and podcasts have no lyrics to look for.
    var isSong: Bool { !title.isEmpty && !artist.isEmpty && !id.hasPrefix("spotify:ad:") && !id.hasPrefix("spotify:episode:") }
}
