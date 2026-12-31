import XCTest
import QuartzCore
@testable import SpindleCore

/// All the words here are made up for the tests.
actor WordBook: LyricsSource {
    var answers: [String: Lyrics], failures: Int; private(set) var asked: [String] = []
    init(_ a: [String: Lyrics], failures: Int = 0) { answers = a; self.failures = failures }
    func lyrics(for t: Track, duration: Double?) async throws -> Lyrics? { asked.append(t.id); if failures > 0 { failures -= 1; throw URLError(.notConnectedToInternet) }; return answers[t.id] }
}
/// A player that can be moved about.
final class Deck: @unchecked Sendable {
    private let lock = NSLock(); private var base: Double?, set = CACurrentMediaTime(), n = 0
    var asks: Int { lock.withLock { n } }
    func move(to p: Double?) { lock.withLock { base = p; set = CACurrentMediaTime() } }
    func point() -> PlayPoint? { lock.withLock { n += 1; let t = CACurrentMediaTime(); return base.map { PlayPoint(position: $0 + t - set, time: t, duration: 60) } } }
}
@MainActor final class LyricsTests: XCTestCase {
    let words = Lyrics(lrc: "[00:01.00]one\n[00:01.40]two\n[00:01.80]\n[00:30.00]late")!
    let slow = Lyrics(lrc: "[00:01.00]one\n[00:30.00]late")!     // for tests that must not depend on how fast the computer is
    let deck = Deck(); var seen: [String?] = []
    func state(_ id: String, _ on: Bool = true) -> PlayerState { PlayerState(player: .spotify, track: Track(id: id, title: id, artist: "A", album: "B"), isPlaying: on) }
    func make(_ b: WordBook, patience: Duration = .milliseconds(10)) -> LyricsFollower {
        let d = deck, f = LyricsFollower(source: b, patience: patience) { _ in d.point() }
        seen = []; f.onChange = { [weak self] in self?.seen.append($0) }; f.isShowing = true; return f
    }
    func settle(_ ms: Int) async { try? await Task.sleep(for: .milliseconds(ms)) }

    func testReadsTimes() {
        let l = Lyrics(lrc: "[ar:Somebody]\r\n[offset:+500]\n[00:02.5][01:10.25] <00:02.50>kettle <00:03.10>hums\nno time here\n[00:01]first [softly]\n[00:04.00] ♪ \n")!
        XCTAssertEqual(l.lines, [.init(time: 0.5, text: "first [softly]"), .init(time: 2, text: "kettle hums"), .init(time: 3.5, text: ""), .init(time: 69.75, text: "kettle hums")])
        XCTAssertNil(Lyrics(lrc: "just words\nwithout times")); XCTAssertNil(Lyrics(lrc: "")); XCTAssertNil(Lyrics(lrc: "[00:01.00]"))
    }
    func testLengthInSecondsOrThousandths() { XCTAssertEqual(PlayPoint.seconds(272), 272); XCTAssertEqual(PlayPoint.seconds(272_786), 272.786); XCTAssertNil(PlayPoint.seconds(0)) }
    func testWordsAtAMoment() {
        XCTAssertEqual(words.at(0).text, ""); XCTAssertEqual(words.at(0).next, 1); XCTAssertEqual(words.at(1).text, "one"); XCTAssertEqual(words.at(1.5).text, "two")
        XCTAssertEqual(words.at(5).text, ""); XCTAssertEqual(words.at(5).next, 30); XCTAssertEqual(words.at(99).text, "late"); XCTAssertNil(words.at(99).next)
    }
    func testAsksTheLibraryOnlyAboutTheSong() throws {
        let r = LyricsLibrary.request(Track(id: "secret", title: "Salt + Tide & Co", artist: "Nobody", album: ""), duration: 201.6), u = r.url!.absoluteString
        XCTAssertEqual(u, "https://lrclib.net/api/get?track_name=Salt%20%2B%20Tide%20%26%20Co&artist_name=Nobody&duration=202"); XCTAssertNil(r.value(forHTTPHeaderField: "Cookie"))
        XCTAssertEqual(try LyricsLibrary.read(Data(#"{"syncedLyrics":"[00:01.00]one"}"#.utf8))?.lines.count, 1)
        XCTAssertNil(try LyricsLibrary.read(Data(#"{"syncedLyrics":null,"plainLyrics":"one"}"#.utf8)), "words without times are never shown at the wrong moment")
        XCTAssertThrowsError(try LyricsLibrary.read(Data("<html>".utf8)))
    }
    func testSearchTakesOnlyTheSameSong() throws {
        XCTAssertEqual(LyricsLibrary.plain("Paper Moon (From \"A Film\") [Live]"), "Paper Moon"); XCTAssertEqual(LyricsLibrary.plain("Low Tide - Remastered 2011"), "Low Tide"); XCTAssertEqual(LyricsLibrary.plain("(Untitled)"), "(Untitled)"); XCTAssertEqual(LyricsLibrary.plain("Lo-Fi"), "Lo-Fi")
        let t = Track(id: "1", title: "Paper Moon (From \"A Film\")", artist: "Composer", album: "A Film")
        XCTAssertEqual(LyricsLibrary.searches(t).map { $0.url!.absoluteString }, ["https://lrclib.net/api/search?track_name=Paper%20Moon&artist_name=Composer", "https://lrclib.net/api/search?track_name=Paper%20Moon", "https://lrclib.net/api/search?q=Paper%20Moon%20Composer"])
        func pick(_ rows: [(String, String, Double?, String?)]) throws -> String? {
            let d = try JSONSerialization.data(withJSONObject: rows.map { ["trackName": $0.0, "artistName": $0.1, "duration": $0.2 as Any? ?? NSNull(), "syncedLyrics": $0.3 as Any? ?? NSNull()] as [String: Any] })
            return LyricsLibrary.pick(try JSONDecoder().decode([LyricsLibrary.Answer].self, from: d), for: t, duration: 200)?.lyrics.lines.first?.text
        }
        XCTAssertNil(try pick([("Paper Moon", "Someone", 230, "[00:01]long"), ("Paper Moon Two", "Composer", 200, "[00:01]other"), ("Paper Moon", "Composer", 200, nil), ("Paper Moon", "Composer", nil, "[00:01]unknown")]), "wrong length, wrong title, no times, no length")
        XCTAssertEqual(try pick([("PAPER MOON", "Singer", 200, "[00:01]singer"), ("Paper Moon - Film Version", "Singer, Composer", 201, "[00:01]both")]), "both"); XCTAssertEqual(try pick([("Paper Moon", "Singer", 201, "[00:01]singer")]), "singer")
        XCTAssertEqual(try pick([("Paper Moon", "Composer", 200, "[00:01]बारिश गाती है"), ("Paper Moon", "Singer", 201, "[00:01]baarish gaati hai")]), "baarish gaati hai"); XCTAssertEqual(try pick([("Paper Moon", "Composer", 200, "[00:01]बारिश गाती है")]), "बारिश गाती है", "better than nothing")
        XCTAssertEqual(try pick([("Paper Moon", "Composer", 208.5, "[00:01]longer ending")]), "longer ending"); XCTAssertNil(try pick([("Paper Moon", "Stranger", 208.5, "[00:01]no")]), "too loose without the artist or album")
        XCTAssertEqual(try pick([("Paper Moon", "Composer", 235, "[00:01]far"), ("Paper Moon", "Composer", 182, "[00:01]nearer")]), "nearer"); XCTAssertNil(try pick([("Paper Moon", "Composer", 250, "[00:01]no")]))
        XCTAssertEqual(try pick([("Paper Moon", "Composer", 207.5, "[00:01]cut in its last line\n[03:21]end")]), "cut in its last line")
        XCTAssertNil(try pick([("Paper Moon", "Composer", 208.5, "[00:01]no\n[03:25]sung after the end")])); XCTAssertNil(try pick([("Paper Moon (Reprise)", "Composer", 200, "[00:01]no"), ("Paper Moon - Lo-Fi Mix", "Composer", 200, "[00:01]no")]), "another version")
        XCTAssertEqual(try pick([("Paper Moon", "Composer", 208, "[00:01]english"), ("Paper Moon", "Composer", 200, "[00:01]बारिश गाती है")]), "बारिश गाती है", "the right timing matters more")
        XCTAssertFalse(Lyrics(lrc: "[00:01]夜の窓")!.isInSouthAsianScript); XCTAssertTrue(Lyrics(lrc: "[00:01]کھڑکی پر بارش")!.isInSouthAsianScript)
    }
    func testLinesArriveInTurn() async {
        deck.move(to: 0.6); let f = make(WordBook(["a": words])); f.follow(state("a")); await settle(1300)
        XCTAssertEqual(seen, ["", "one", "two", ""])
    }
    func testPauseStopsEverythingAndKeepsTheLine() async {
        deck.move(to: 0.9); let f = make(WordBook(["a": words])); f.follow(state("a")); await settle(100); XCTAssertEqual(f.words, "one")
        f.follow(state("a", false)); let n = deck.asks; await settle(600)
        XCTAssertEqual(f.words, "one"); XCTAssertEqual(deck.asks, n, "nothing runs while paused")
        deck.move(to: 1.0); f.follow(state("a")); for _ in 0..<100 where f.words != "two" { await settle(20) }; XCTAssertEqual(f.words, "two")
    }
    func testJumpingWithinTheSong() async {
        deck.move(to: 1.0); let b = WordBook(["a": slow]), f = make(b); f.follow(state("a")); await settle(100)
        deck.move(to: 40); f.follow(state("a")); await settle(60); XCTAssertEqual(f.words, "late")
        deck.move(to: 1.0); f.follow(state("a")); await settle(60); XCTAssertEqual(f.words, "one"); let n = await b.asked.count; XCTAssertEqual(n, 1, "looked up once")
    }
    func testSkippingAsksOnlyForTheLastSong() async {
        deck.move(to: 1.0); let b = WordBook(["c": slow]), f = make(b, patience: .milliseconds(80))
        for id in ["a", "b", "c"] { f.follow(state(id)); await settle(10) }
        deck.move(to: 1.0); await settle(150); let asked = await b.asked; XCTAssertEqual(asked, ["c"]); XCTAssertEqual(f.words, "one")
        f.follow(state("d")); XCTAssertNil(f.words, "the old song's words go at once")
    }
    func testNoLyricsAdvertsAndUnknownPosition() async {
        deck.move(to: 1.0); let b = WordBook(["x": slow]), f = make(b); f.follow(state("a")); await settle(60); XCTAssertNil(f.words); XCTAssertTrue(f.isMissing)
        f.follow(state("a")); f.follow(state("spotify:ad:1")); await settle(60); let asked = await b.asked; XCTAssertEqual(asked, ["a"], "a miss is remembered and an advert is never sent")
        deck.move(to: nil); f.follow(state("x")); await settle(60); XCTAssertNil(f.words, "better none than the wrong line")
        f.follow(state("x"), at: PlayPoint(position: 1.0, time: CACurrentMediaTime())); await settle(60); XCTAssertEqual(f.words, "one", "the player's own notice will do")
    }
    func testOfflineTriesTwiceMore() async {
        deck.move(to: 1.0); let b = WordBook(["a": slow], failures: 3), f = make(b, patience: .milliseconds(5)); f.follow(state("a"))
        var n = 0; for _ in 0..<250 where n < 3 { await settle(20); n = await b.asked.count }; XCTAssertEqual(n, 3)   // the system may hold each retry back by a second; XCTAssertNil(f.words)
        await settle(200); n = await b.asked.count; XCTAssertEqual(n, 3, "then waits for something to change"); deck.move(to: 1.0)
        f.isShowing = false; f.isShowing = true; await settle(60); XCTAssertEqual(f.words, "one")
    }
    func testOutOfSightNothingIsAskedOrChanged() async {
        deck.move(to: 0.9); let b = WordBook(["a": words]), f = make(b); f.isShowing = false; f.follow(state("a")); await settle(60)
        let n = await b.asked.count; XCTAssertEqual(n, 0); XCTAssertEqual(deck.asks, 0); XCTAssertEqual(seen, [])
        f.isShowing = true; await settle(60); XCTAssertEqual(f.words, "one"); f.isShowing = false; let m = seen.count; await settle(600); XCTAssertEqual(seen.count, m)
    }
}
@MainActor final class LyricsViewTests: XCTestCase {
    static let resources = CompositorTests.fixtures.deletingLastPathComponent().deletingLastPathComponent().appendingPathComponent("Sources/Spindle/Resources")
    func rooms() throws -> [SceneAssets] {
        try ["rain", "gold", "dusk"].flatMap { r in try ["2560x1664", "1920x1080"].map { try SceneAssets(directory: Self.resources.appendingPathComponent("\(r)/\($0)")) } }
    }
    func rows(_ i: CGImage) -> (top: Int, bottom: Int, left: Int, right: Int)? {
        let d = i.dataProvider!.data! as Data; var t = Int.max, b = -1, l = Int.max, r = -1
        for y in 0..<i.height { for x in 0..<i.width where d[y * i.bytesPerRow + x] > 128 { t = min(t, y); b = max(b, y); l = min(l, x); r = max(r, x) } }
        return b < 0 ? nil : (t, b, l, r)
    }
    func testEveryRoomHasAPlaceAndItsPictures() throws {
        for a in try rooms() {
            let p = try XCTUnwrap(a.lyrics), on = try a.image("lyrics_on.png"), r = a.rect("lyrics"); XCTAssertEqual(CGSize(width: on.width, height: on.height), r.size)
            XCTAssertTrue(CGRect(origin: .zero, size: a.size).contains(r)); if p.ink == .finger { XCTAssertEqual(try a.image("lyrics_fog.png").width, on.width) }
        }
    }
    func testAnyLineFitsItsPage() throws {
        for a in try rooms().filter({ $0.size.width == 2560 }) { let p = a.lyrics!
            for t in ["Hi", "And every window on the evening train is carrying somebody home again", "夜の電車の窓がみんな誰かを家へ運んでいく", "نافذة القطار", "Supercalifragilisticmarmaladesandwiches forever", String(repeating: "round and round we go ", count: 12)] {
                let i = try XCTUnwrap(LyricsArt.draw(t, on: p, in: p.room(avoiding: []), scale: 0.6), t), b = try XCTUnwrap(rows(i), t)
                XCTAssertGreaterThan(b.left, 5, t); XCTAssertLessThan(b.right, i.width - 5, t); XCTAssertGreaterThan(b.top, 5, t); XCTAssertLessThan(b.bottom, i.height - 5, t)
            }
        }
    }
    func testWordsOnlyChangeTheMaskAndLeaveWhenDone() throws {
        let a = try rooms()[0], v = try SceneView(assets: a); XCTAssertNil(v.lit.contents, "nothing is read until it is needed")
        v.lyrics("", animated: false); XCTAssertEqual(v.mist.opacity, 1); XCTAssertEqual(v.lit.opacity, 0)
        v.lyrics("one", animated: false); let lit = v.lit.contents as! CGImage, first = v.words.contents as! CGImage; XCTAssertEqual(v.lit.opacity, 1)
        v.lyrics("two", animated: false); XCTAssertTrue(v.lit.contents as! CGImage === lit); XCTAssertFalse(v.words.contents as! CGImage === first)
        for l in [v.lit, v.mist, v.words] { XCTAssertNil(l.animationKeys(), "a plain swap on battery") }
        v.lyrics("three", animated: true); XCTAssertNotNil(v.words.animation(forKey: "fade")); XCTAssertEqual(v.words.animation(forKey: "fade")!.repeatCount, 0)
        v.lyrics(nil, animated: false); RunLoop.main.run(until: Date() + 0.1); XCTAssertNil(v.lit.contents); XCTAssertNil(v.mist.contents)
    }
    func testWordsKeepClearOfWidgets() throws {
        for a in try rooms() {
            let v = try SceneView(assets: a), p = a.lyrics!, first = p.room(avoiding: []); XCTAssertEqual(first, CGRect(x: p.area[0], y: p.area[1], width: p.area[2], height: p.area[3]))
            for thing in [CGRect(x: 0, y: 0, width: 600, height: 2000), CGRect(x: 1200, y: -100, width: 900, height: 2000), CGRect(x: 0, y: 700, width: 500, height: 300)] {
                let r = p.room(avoiding: [thing]); XCTAssertFalse(r.intersects(thing), "\(p.ink) \(thing)"); XCTAssertGreaterThan(r.width, p.letters * 3)
            }
            XCTAssertEqual(p.room(avoiding: [CGRect(x: -100, y: -100, width: 4000, height: 4000)]), first, "covered all over: stay put")
            v.frame = CGRect(x: 0, y: 0, width: 1470, height: 956); v.layout(); v.lyrics("one two three four", animated: false); let before = rows(v.words.contents as! CGImage)!
            v.inTheWay = [CGRect(x: 8, y: 375, width: p.ink == .finger ? 460 : 360, height: 540)]; v.lyrics("one two three four", animated: false); let after = rows(v.words.contents as! CGImage)!      // widgets on the left, wide enough to reach the words on the window
            if p.ink == .finger { XCTAssertGreaterThan(after.left, before.left) } else { XCTAssertEqual(after.left, before.left, "\(a.directory.path)") }
        }
    }
    func testARoomWithoutAPlaceShowsNothing() throws {
        let v = try SceneView(assets: SceneAssets(directory: CompositorTests.fixtures.appendingPathComponent("640x416"))); v.lyrics("one", animated: true); XCTAssertNil(v.lit.contents); XCTAssertFalse(v.hasLyrics)
    }
    func testFadesOnlyOnMainsPower() {
        var p = PowerPolicy(); XCTAssertFalse(p.mayFade); p.pluggedIn = true; XCTAssertTrue(p.mayFade); p.reduceMotion = true; XCTAssertFalse(p.mayFade); p.reduceMotion = false; p.lowPower = true; XCTAssertFalse(p.mayFade)
    }
}
