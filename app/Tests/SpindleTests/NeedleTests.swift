import XCTest
@testable import SpindleCore

final class NeedleTests: XCTestCase {
    func testTheArmCanBeClickedWhereItLies() throws {
        for room in Needle.arms.keys {
            let size = CGSize(width: 400, height: 260), a = Needle.arms[room]!, up = try XCTUnwrap(Needle.shape(room: room, down: false, in: size)), down = try XCTUnwrap(Needle.shape(room: room, down: true, in: size))
            func at(_ p: CGPoint) -> CGPoint { CGPoint(x: p.x * size.width, y: (1 - p.y) * size.height) }
            XCTAssertTrue(up.contains(at(a.resting)) && down.contains(at(a.playing)), room); XCTAssertFalse(up.contains(at(a.playing)) || down.contains(at(a.resting)), room)
            XCTAssertFalse(up.contains(.init(x: 5, y: 5)) || down.contains(.init(x: 5, y: 5)), "the rest of the desktop stays free"); XCTAssertTrue(CGRect(origin: .zero, size: size).contains(up.boundingBox.union(down.boundingBox)), room)
        }
        XCTAssertNil(Needle.shape(room: "attic", down: true, in: .init(width: 1, height: 1)))
    }
    func testPlayingByHand() {
        var n = NeedleState(); XCTAssertEqual(n.touch(), .drop); XCTAssertTrue(n.isDown); XCTAssertFalse(n.player(isPlaying: false, at: 1)); XCTAssertTrue(n.isDown, "still landing")
        n.toldToPlay(); XCTAssertFalse(n.player(isPlaying: true, at: 5), "it has been heard already"); XCTAssertTrue(n.isDown); XCTAssertNil(n.asked)
        XCTAssertEqual(n.touch(), .lift(pause: true)); XCTAssertFalse(n.isDown); XCTAssertFalse(n.player(isPlaying: true, at: 6)); XCTAssertFalse(n.isDown, "an older message does not drop it again")
        XCTAssertFalse(n.player(isPlaying: false, at: 7)); XCTAssertNil(n.asked)
    }
    func testChangingOnesMind() {
        var n = NeedleState(); _ = n.touch(); XCTAssertEqual(n.touch(), .lift(pause: false), "nothing was started yet"); XCTAssertFalse(n.isDown); XCTAssertNil(n.asked)
        _ = n.touch(); n.toldToPlay(); XCTAssertEqual(n.touch(), .lift(pause: true), "it may be about to start")
    }
    func testAPlayerThatDoesNotListen() { var n = NeedleState(); _ = n.touch(); n.toldToPlay(); n.giveUp(); XCTAssertFalse(n.isDown); _ = n.player(isPlaying: true, at: 9); _ = n.touch(); n.giveUp(); XCTAssertTrue(n.isDown) }
    func testHeardOnlyWhenTheMusicBegins() {
        var n = NeedleState(); XCTAssertTrue(n.player(isPlaying: true, at: 10)); XCTAssertFalse(n.player(isPlaying: true, at: 20), "the next song")
        _ = n.player(isPlaying: false, at: 30); XCTAssertFalse(n.player(isPlaying: true, at: 30.4), "a gap between songs"); _ = n.player(isPlaying: false, at: 40); XCTAssertTrue(n.player(isPlaying: true, at: 45))
    }
}
