import XCTest
@testable import SpindleCore

final class PolicyTests: XCTestCase {
    func testMayMoveOnlyWhenEverythingAllowsIt() {
        for i in 0..<32 {
            let p = PowerPolicy(isPlaying: i & 1 != 0, isVisible: i & 2 != 0, displayAwake: i & 4 != 0, lowPower: i & 8 != 0, reduceMotion: i & 16 != 0)
            XCTAssertEqual(p.mayMove, i == 7, "\(p)")
        }
    }
    func testRestingStopsTheRecordUnlessKeptSpinning() {
        var p = PowerPolicy(isPlaying: true); XCTAssertTrue(p.mayMove)
        p.resting = true; XCTAssertFalse(p.mayMove)
        p.pluggedIn = true; XCTAssertTrue(p.mayMove, "plugged in: keeps spinning")
        p.pluggedIn = false; XCTAssertFalse(p.mayMove, "unplugged: rests again")
        p.spinOnBattery = true; XCTAssertTrue(p.mayMove)
        p.pluggedIn = true; p.lowPower = true; XCTAssertFalse(p.mayMove, "Low Power Mode still wins")
    }
    func testSpinStartsOnPlayAndOnEachNewSongOnly() {
        func st(_ id: String, _ on: Bool) -> PlayerState { PlayerState(player: .spotify, track: Track(id: id, title: id, artist: "A", album: "B"), isPlaying: on) }
        var c = SpinCue()
        XCTAssertFalse(c.starts(st("1", false)), "opened while paused"); XCTAssertTrue(c.starts(st("1", true)), "play")
        XCTAssertFalse(c.starts(st("1", true)), "same song"); XCTAssertTrue(c.starts(st("2", true)), "next song")
        XCTAssertFalse(c.starts(st("2", false)), "pause"); XCTAssertFalse(c.starts(st("3", false)), "skip while paused")
        XCTAssertTrue(c.starts(st("3", true)), "resume"); XCTAssertFalse(c.starts(nil))
    }
    func testOneDisplayExternalFirst() {
        let laptop = Display(id: 1, isBuiltIn: true, isMain: true, pixels: 5_000_000), tv = Display(id: 2, isBuiltIn: false, isMain: false, pixels: 2_000_000), big = Display(id: 3, isBuiltIn: false, isMain: false, pixels: 8_000_000)
        XCTAssertEqual(chooseDisplay([laptop, tv]), 2); XCTAssertEqual(chooseDisplay([laptop]), 1, "no monitor: the laptop's own screen")
        XCTAssertEqual(chooseDisplay([laptop, tv, big]), 3, "the largest monitor"); XCTAssertNil(chooseDisplay([]))
        let first = Display(id: 4, isBuiltIn: false, isMain: true, pixels: 8_000_000)
        XCTAssertEqual(chooseDisplay([first, tv]), 2, "a desktop computer: the monitor that isn't the main screen"); XCTAssertEqual(chooseDisplay([first]), 4)
        XCTAssertEqual(chooseDisplay([first, tv, big]), 3, "the largest of the others")
        XCTAssertEqual(chooseDisplay([Display(id: 1, isBuiltIn: true, isMain: false, pixels: 5_000_000), first]), 4, "a laptop whose monitor is the main screen")
    }
    func testWindowPlan() {
        XCTAssertTrue(windowPlan(existing: [1, 2], connected: [1]) == (add: [], remove: [2]))
        XCTAssertTrue(windowPlan(existing: [1], connected: [1, 2]) == (add: [2], remove: []))
        XCTAssertTrue(windowPlan(existing: [1], connected: [1]) == (add: [], remove: []))
    }
}
