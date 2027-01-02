import XCTest
import CoreGraphics
@testable import SpindleCore

/// Answers when told to, so tests control the order of events.
actor SlowSource: ArtworkSource {
    var waiting: [(String, CheckedContinuation<Data?, Never>)] = []; private(set) var asked: [String] = []
    func artwork(for s: PlayerState) async throws -> Data? { asked.append(s.track!.id); return await withCheckedContinuation { waiting.append((s.track!.id, $0)) } }
    func answer(_ id: String, _ d: Data?) async {
        while !waiting.contains(where: { $0.0 == id }) { try? await Task.sleep(for: .milliseconds(5)) }
        waiting.remove(at: waiting.firstIndex { $0.0 == id }!).1.resume(returning: d)
    }
}
@MainActor final class CoverTests: XCTestCase {
    var dir: URL!; var source: SlowSource!; var keeper: CoverKeeper!; var changes: [Parts] = []
    override func setUp() async throws {
        dir = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString); source = SlowSource(); changes = []
        keeper = CoverKeeper(loader: ArtworkLoader(source: source, cacheDir: dir), pile: nil); keeper.onChange = { [weak self] in self?.changes.append($0) }
    }
    override func tearDown() async throws { try? FileManager.default.removeItem(at: dir) }
    func settle(_ n: Int = 60) async { try? await Task.sleep(for: .milliseconds(n)) }

    func testSkippingWithinAnAlbumStillGetsItsCover() async {
        keeper.follow(s("t1", album: "B")); keeper.follow(s("t2", album: "B"))
        await source.answer("t1", nil)                 // the player had already moved on
        await source.answer("t2", png(20, 20)); await settle()
        XCTAssertEqual(keeper.art?.width, 20)
    }
    func testNoArtReplacesOldCoverAndMovesItToPile() async {
        keeper.follow(s("a")); await source.answer("a", png(20, 20)); await settle()
        keeper.follow(s("podcast")); await source.answer("podcast", nil); await settle()
        XCTAssertNil(keeper.art); XCTAssertEqual(keeper.pile?.width, 20); XCTAssertEqual(changes, [[.cover, .display], [.cover, .pile, .display]])
        keeper.follow(s("podcast")); await source.answer("podcast", nil); await settle()
        XCTAssertEqual(changes.count, 2, "still paper: nothing to redraw")
    }
    func testGoingBackIgnoresTheCoverInBetween() async {
        keeper.follow(s("a")); await source.answer("a", png(20, 20)); await settle()
        keeper.follow(s("b")); keeper.follow(s("a")); await source.answer("b", png(30, 30)); await settle()
        XCTAssertEqual(keeper.art?.width, 20); XCTAssertEqual(changes.count, 1)
    }
    /// The display must never name a song while another album's cover is still up.
    func testDisplayChangesTogetherWithTheCover() async {
        keeper.follow(s("a", album: "A")); XCTAssertNil(keeper.track); await source.answer("a", png(20, 20)); await settle(); XCTAssertEqual(keeper.track?.id, "a")
        keeper.follow(s("b", album: "B")); await settle(); XCTAssertEqual(keeper.track?.id, "a", "waits for the cover")
        await source.answer("b", png(30, 30)); await settle(); XCTAssertEqual(keeper.track?.id, "b")
    }
    func testNextSongOnTheSameAlbumRedrawsOnlyTheDisplay() async {
        keeper.follow(s("a", album: "A")); await source.answer("a", png(20, 20)); await settle(); changes = []
        keeper.follow(s("a2", album: "A")); XCTAssertEqual(keeper.track?.id, "a2"); XCTAssertEqual(changes, [.display])
        keeper.follow(s("a2", album: "A")); XCTAssertEqual(changes.count, 1, "same song: nothing to redraw")
    }
    func testRetryAfterPermissionLoadsTheCover() async {
        keeper.follow(s("a")); await source.answer("a", nil); await settle(); XCTAssertNil(keeper.art)
        keeper.retry(); await source.answer("a", png(20, 20)); await settle(); XCTAssertEqual(keeper.art?.width, 20)
    }
    /// Each drawing lasts until the test ends it, so the speed of the computer does not matter.
    func testRequestsDuringARedrawBecomeOneMore() async throws {
        var latest = 0, drawn: [Int] = [], asked: [Parts] = [], finish: CheckedContinuation<Void, Never>?
        let r = Redrawer { parts, _ in drawn.append(latest); asked.append(parts); await withCheckedContinuation { finish = $0 } }
        func drawing() async throws -> CheckedContinuation<Void, Never> { for _ in 0..<2000 where finish == nil { await settle(5) }; defer { finish = nil }; return try XCTUnwrap(finish, "nothing is being drawn") }
        latest = 1; r.request(.display, animated: true); let first = try await drawing()
        for i in 2...10 { latest = i; r.request(i == 4 ? .pile : .display, animated: true); await Task.yield() }
        XCTAssertEqual(drawn, [1], "one at a time"); first.resume(); let second = try await drawing()
        latest = 11; r.request(.cover, animated: true); second.resume(); try await drawing().resume()
        XCTAssertEqual(drawn, [1, 10, 11]); XCTAssertEqual(asked, [.display, [.display, .pile], .cover], "the pile request is not lost")
    }
    func testAccessTracksRefusalAndLaterGrant() {
        var a = Access(); XCTAssertFalse(a.note(.spotify, allowed: true)); XCTAssertFalse(a.note(.spotify, allowed: false)); XCTAssertEqual(a.denied, [.spotify])
        XCTAssertTrue(a.note(.spotify, allowed: true), "newly granted"); XCTAssertEqual(a.denied, [])
    }
}
