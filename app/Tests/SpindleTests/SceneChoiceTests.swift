import XCTest
@testable import SpindleCore

@MainActor final class SceneChoiceTests: XCTestCase {
    let root = FileManager.default.temporaryDirectory.appendingPathComponent("scenes-\(UUID().uuidString)")
    override func setUpWithError() throws { for d in ["gold/640x416", "rain/640x416", "dusk/640x416", "extra/640x416", "empty"] { try FileManager.default.createDirectory(at: root.appendingPathComponent(d), withIntermediateDirectories: true) } }
    override func tearDown() { try? FileManager.default.removeItem(at: root) }

    func testListsScenesInAFixedOrderWithNames() {
        let all = SceneChoice.available(in: root)
        XCTAssertEqual(all.map(\.id), ["gold", "rain", "dusk", "extra"], "known scenes first, folders without pictures left out")
        XCTAssertEqual(all.prefix(3).map(\.title), ["Golden Hour", "Rainy Night", "Lamplight"])
    }
    func testKeepsTheSavedSceneAndFallsBackWhenItIsGone() {
        let all = SceneChoice.available(in: root)
        XCTAssertEqual(SceneChoice.pick("dusk", from: all)?.id, "dusk"); XCTAssertEqual(SceneChoice.pick("city", from: all)?.id, "rain", "Night City became Rainy Night"); XCTAssertEqual(SceneChoice.pick("removed", from: all)?.id, "gold")
        XCTAssertEqual(SceneChoice.pick(nil, from: all)?.id, "gold"); XCTAssertNil(SceneChoice.pick("city", from: []))
    }
    /// A room may have neither a leaning cover nor a pile.
    func testSceneWithoutCoversShowsOnlyTheLabel() throws {
        let from = CompositorTests.fixtures.appendingPathComponent("640x416"), to = root.appendingPathComponent("bare")
        try FileManager.default.copyItem(at: from, to: to); let j = to.appendingPathComponent("scene.json")
        var m = try JSONSerialization.jsonObject(with: Data(contentsOf: j)) as! [String: Any]
        for k in ["quads", "rects"] { var d = m[k] as! [String: Any]; d["now"] = nil; d["pile"] = nil; m[k] = d }
        try JSONSerialization.data(withJSONObject: m).write(to: j)
        for n in ["now_base", "now_light", "pile_base", "pile_light"] { try FileManager.default.removeItem(at: to.appendingPathComponent(n + ".f16")) }
        let a = try SceneAssets(directory: to), c = Compositor(assets: a), v = try SceneView(assets: a)
        XCTAssertNil(try c.patch(.now, art: nil)); XCTAssertNil(try c.patch(.pile, art: nil))
        v.show(now: nil, label: c.label(nil), pile: nil, animated: false)
        XCTAssertNil(v.now.superlayer); XCTAssertNil(v.pile.superlayer); XCTAssertNotNil(v.label.contents)
    }
}
