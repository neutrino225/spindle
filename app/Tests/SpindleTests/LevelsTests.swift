import XCTest
import AppKit
import simd
@testable import SpindleCore

final class LevelsTests: XCTestCase {
    /// Pieces of a steady note, the size the app asks for.
    func play(_ l: inout Levels, _ hz: Double, _ pieces: Int = 8, loud: Float = 0.3, rate: Double = 48000) {
        for p in 0..<pieces { let n = Int(rate / 16); let s = (0..<n).map { loud * Float(sin(2 * Double.pi * hz * Double(p * n + $0) / rate)) }; s.withUnsafeBufferPointer { l.hear($0, rate: rate) } }
    }
    func loudest(_ l: Levels) -> Int { l.bars.firstIndex(of: l.bars.max()!)! }
    func testLowNotesOnTheLeftHighOnesOnTheRight() {
        for rate in [44100.0, 48000, 96000] {
            var low = Levels(), middle = Levels(), high = Levels(); play(&low, 60, rate: rate); play(&middle, 600, rate: rate); play(&high, 6500, rate: rate)
            XCTAssertEqual(loudest(low), 0); XCTAssertEqual(loudest(middle), 4); XCTAssertEqual(loudest(high), 9); XCTAssertGreaterThan(low.bars[0], 0.9); XCTAssertLessThan(low.bars[6], 0.2)
        }
    }
    func testSilenceShowsNothing() { var l = Levels(); play(&l, 100, loud: 0); XCTAssertFalse(l.dots.contains(true)) }
    func testQuietSongsStillMove() { var l = Levels(); play(&l, 600, 16, loud: 0.02); XCTAssertGreaterThan(l.bars[4], 0.9) }
    func testTheDotFallsMoreSlowlyThanItsBar() {
        var l = Levels(); play(&l, 600); play(&l, 600, 4, loud: 0)
        XCTAssertGreaterThan(l.peaks[4], l.bars[4] + 0.2); XCTAssertLessThan(l.peaks[4], 1)
        for _ in 0..<40 { l.sink(0.062) }; XCTAssertFalse(l.dots.contains(true), "nothing is left lit")
    }
    func testDotsStayInsideAndLeaveGapsBetweenBars() {
        var l = Levels(); for hz in [60.0, 120, 250, 500, 900, 1500, 2500, 4000, 6500] { play(&l, hz, 2, loud: 1) }
        let d = l.dots; XCTAssertEqual(d.count, 390); XCTAssertTrue(d.contains(true)); for y in 0..<13 { for b in 0..<10 { XCTAssertFalse(d[y * 30 + b * 3 + 2]) } }
    }
    func testOddSoundIsHarmless() { var l = Levels(); for s in [[], [Float.nan], [.infinity, 1], [Float](repeating: 0.5, count: 9)] { s.withUnsafeBufferPointer { l.hear($0, rate: 48000) } }; XCTAssertTrue(l.bars.allSatisfy { $0.isFinite }); [Float](repeating: 1, count: 9).withUnsafeBufferPointer { l.hear($0, rate: 0) } }
    func testSpeed() { var l = Levels(); play(&l, 440, 100); let t = Date(); play(&l, 440, 160); print("LEVELS ms", Date().timeIntervalSince(t) * 1000 / 160) }
}
@MainActor final class BarsTests: XCTestCase {
    let assets = try! SceneAssets(directory: CompositorTests.fixtures.appendingPathComponent("640x416"))
    func testWordsMakeRoomForTheBars() {
        let t = Track(id: "1", title: "Blinding Lights", artist: "The Weeknd", album: "")
        XCTAssertEqual(SongDisplay.words(t, letters: SongDisplay.lettersBesideBars), "BLINDING LIGHTS - THE…")
        for s in ["WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW", String(repeating: "夜に駆ける", count: 12)] {
            let i = SongDisplay.draw(Track(id: "1", title: s, artist: s, album: ""), bars: true); XCTAssertLessThan(SongDisplayTests().lit(i).last!, SongDisplay.bars * i.width / SongDisplay.columns)
        }
        XCTAssertGreaterThanOrEqual(SongDisplayTests().lit(SongDisplay.allLit()).first!, SongDisplay.bars * 14)
    }
    func testBarsShowOnlyWhenLitAndSomethingPlays() throws {
        let v = try SceneView(assets: assets), some = (0..<390).map { $0 == 200 }, none = [Bool](repeating: false, count: 390)
        v.bars(some); XCTAssertTrue(v.glow.isHidden, "not switched on"); v.light(try Compositor(assets: assets).patch(.display, art: SongDisplay.allLit()))
        XCTAssertTrue(v.isReadyForBars); XCTAssertTrue(v.glow.isHidden); v.bars(some); XCTAssertFalse(v.glow.isHidden); v.bars(none); XCTAssertTrue(v.glow.isHidden)
        v.bars(some); v.light(nil); XCTAssertTrue(v.glow.isHidden); XCTAssertNil(v.glow.contents); XCTAssertNil(v.dots.contents)
    }
    func testBarsLieOnTheRightEndOfTheDisplay() throws {
        let v = try SceneView(assets: assets), q = assets.quad("display"), h = Homography(quad: q)
        for (p, u) in [(CGPoint(x: 0, y: 0), (145.0 / 178, 0.0)), (CGPoint(x: 30, y: 13), (175.0 / 178, 1))] {
            let r = v.scene.convert(p, from: v.dots), e = h.m * SIMD3(u.0, u.1, 1); XCTAssertEqual(r.x, e.x / e.z, accuracy: 0.01); XCTAssertEqual(r.y, e.y / e.z, accuracy: 0.01)
        }
    }
}
