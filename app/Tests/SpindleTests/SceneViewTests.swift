import XCTest
import AppKit
@testable import SpindleCore

@MainActor final class SceneViewTests: XCTestCase {
    func make() throws -> SceneView { let v = try SceneView(assets: SceneAssets(directory: CompositorTests.fixtures.appendingPathComponent("640x416"))); v.frame = CGRect(x: 0, y: 0, width: 640, height: 416); return v }
    func keys(_ v: SceneView) -> [String] { [v.scene, v.now, v.pile, v.arm, v.labelPlane, v.label, v.fixed].flatMap { $0.animationKeys() ?? [] }.sorted() }
    let img = Compositor(assets: try! SceneAssets(directory: CompositorTests.fixtures.appendingPathComponent("640x416"))).label(nil)

    func testNoAnimationsUntilPlayingOrWhenStoppedAtOnce() throws {
        let v = try make(); XCTAssertEqual(keys(v), [])
        v.update(playing: true, moving: true, animated: false, at: 10); XCTAssertEqual(keys(v), ["spin"], "only the label moves")
        v.update(playing: true, moving: false, animated: false, at: 20); XCTAssertEqual(keys(v), [], "covered: nothing runs")
    }
    func testNothingRepeatsWhenPaused() throws {
        let v = try make(); v.update(playing: true, moving: true, animated: true, at: 0); v.update(playing: false, moving: false, animated: true, at: 10)
        XCTAssertNil(v.label.animation(forKey: "spin")); XCTAssertEqual(v.label.animation(forKey: "ramp")!.duration, 1.6, accuracy: 1e-9)
    }
    func testRestingLeavesNothingRunningAndTheArmOnTheRecord() throws {
        let v = try make(); v.update(playing: true, moving: true, animated: true, at: 0); let arm = v.arm.contents as! CGImage
        v.update(playing: true, moving: false, animated: true, at: 10)
        XCTAssertNil(v.label.animation(forKey: "spin")); XCTAssertTrue(v.arm.contents as! CGImage === arm)
    }
    /// The arm must never be shown at its end position before the move has begun.
    func testArmAndRecordNeverJumpAheadOfTheirAnimation() throws {
        let v = try make(); var early: [String] = []
        let a = v.arm.observe(\.contents) { l, _ in if l.animation(forKey: "arm") == nil { early.append("arm") } }
        let b = v.label.observe(\.transform) { l, _ in if l.animation(forKey: "ramp") == nil { early.append("record") } }
        v.update(playing: true, moving: true, animated: true, at: 0); v.update(playing: false, moving: false, animated: true, at: 10)
        XCTAssertEqual(early, []); a.invalidate(); b.invalidate()
    }
    func testArmTurnsBackFromWhereItIs() throws {
        let v = try make(); v.update(playing: true, moving: true, animated: true, at: 0)
        v.update(playing: false, moving: false, animated: true, at: 0.3)     // a third of the way down
        let back = try XCTUnwrap(v.arm.animation(forKey: "arm") as? CAKeyframeAnimation)
        XCTAssertEqual(back.values?.count, 5); XCTAssertEqual(back.duration, 0.375, accuracy: 1e-9)
    }
    func testLabelFrameRateCappedAt30() throws {
        let v = try make(); v.update(playing: true, moving: true, animated: true, at: 0)
        for k in ["ramp", "spin"] { XCTAssertEqual(v.label.animation(forKey: k)!.preferredFrameRateRange.maximum, 30) }
    }
    func testPauseAndResumeKeepsAngle() {
        let a = Spin.still.changing(to: Spin.full, at: 0, fullRamp: 1.2), b = a.changing(to: 0, at: 5, fullRamp: 1.6)
        XCTAssertEqual(cos(b.angle(at: 5)), cos(a.angle(at: 5)), accuracy: 1e-9); XCTAssertEqual(b.velocity(at: 5), Spin.full, accuracy: 1e-9)
        let c = b.changing(to: Spin.full, at: 9, fullRamp: 1.2)
        XCTAssertEqual(cos(c.angle(at: 9)), cos(b.angle(at: 6.6)), accuracy: 1e-9); XCTAssertEqual(b.velocity(at: 7), 0)
    }
    func testRepeatedUpdatesDoNotRestartAnimation() throws {
        let v = try make(); v.update(playing: true, moving: true, animated: true, at: 0); let s = v.spin
        v.update(playing: true, moving: true, animated: true, at: 3); XCTAssertEqual(v.spin, s)
    }
    func testLabelPlaneLandsOnItsQuad() throws {
        let v = try make(), a = try SceneAssets(directory: CompositorTests.fixtures.appendingPathComponent("640x416"))
        for (p, q) in zip([CGPoint(x: 0, y: 0), CGPoint(x: 256, y: 0), CGPoint(x: 256, y: 256), CGPoint(x: 0, y: 256)], a.quad("label")) {
            let r = v.scene.convert(p, from: v.labelPlane); XCTAssertEqual(r.x, q.x, accuracy: 0.01); XCTAssertEqual(r.y, q.y, accuracy: 0.01)
        }
    }
    func testFadeOnlyWhenAnimated() throws {
        let v = try make(); v.show(now: img, label: img, pile: nil, animated: false); XCTAssertEqual(keys(v), [])
        v.show(now: img, label: img, pile: nil, animated: true); XCTAssertEqual(keys(v), ["fade", "fade"])
    }
}
