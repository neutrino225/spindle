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
        var u = URLComponents(string: "https://lrclib.net/api/get")!
        u.queryItems = [("track_name", t.title), ("artist_name", t.artist), ("album_name", t.album), ("duration", duration.map { String(Int($0.rounded())) } ?? "")]
            .filter { !$0.1.isEmpty }.map { URLQueryItem(name: $0.0, value: $0.1) }
        u.percentEncodedQuery = u.percentEncodedQuery?.replacingOccurrences(of: "+", with: "%2B")
        var r = URLRequest(url: u.url!); r.setValue("DesktopLyrics/1.0", forHTTPHeaderField: "User-Agent"); return r
    }
    static func read(_ d: Data) throws -> Lyrics? {
        struct Answer: Decodable { let syncedLyrics: String? }
        return try JSONDecoder().decode(Answer.self, from: d).syncedLyrics.flatMap { Lyrics(lrc: $0) }
    }
    public func lyrics(for t: Track, duration: Double?) async throws -> Lyrics? {
        let c = URLSessionConfiguration.ephemeral; c.timeoutIntervalForRequest = 10; c.urlCache = nil; c.httpCookieStorage = nil
        let session = URLSession(configuration: c); defer { session.finishTasksAndInvalidate() }   // keep no connection open
        let (d, r) = try await session.data(for: Self.request(t, duration: duration)), code = (r as? HTTPURLResponse)?.statusCode ?? 0
        if code == 404 { return nil }
        guard code == 200 else { throw Failure.busy(code) }
        return try Self.read(d)
    }
}

extension Track {
    /// Adverts and podcasts have no lyrics to look for.
    var isSong: Bool { !title.isEmpty && !artist.isEmpty && !id.hasPrefix("spotify:ad:") && !id.hasPrefix("spotify:episode:") }
}
