import XCTest
@testable import SpindleCore

private actor Post { var data: Data?, asks = 0; init(_ d: Data?) { data = d }; func send(_ d: Data?) { data = d }; func ask() -> Data? { asks += 1; return data } }
@MainActor final class UpdatesTests: XCTestCase {
    func reply(_ tag: String, asset: String = "Spindle.dmg", state: String = "uploaded", draft: Bool = false, early: Bool = false) -> Data {
        try! JSONSerialization.data(withJSONObject: ["tag_name": tag, "draft": draft, "prerelease": early, "html_url": "https://example.com", "assets": [["name": asset, "state": state]]] as [String: Any])
    }
    func testOnlyAFinishedNewerVersionCounts() {
        func newer(_ d: Data) -> String? { Updates.newer(than: "1.9.0", in: d) }
        XCTAssertEqual(newer(reply("v1.10.0")), "1.10.0"); XCTAssertEqual(newer(reply("v1.9.1")), "1.9.1"); XCTAssertEqual(newer(reply("v2.0.0")), "2.0.0")
        for t in ["v1.9.0", "v1.8.9", "v0.99.99", "1.10.0", "v1.10", "v1.10.0.1", "v1.10.0-beta", "v1..0", "v1.-1.0", "v1.10.0/../../evil", "v9999999999999999999.0.0", "v२.0.0", ""] { XCTAssertNil(newer(reply(t)), t) }
        XCTAssertNil(newer(reply("v2.0.0", asset: "Spindle-Setup.exe")), "only for Windows so far"); XCTAssertNil(newer(reply("v2.0.0", state: "starter"))); XCTAssertNil(newer(reply("v2.0.0", draft: true))); XCTAssertNil(newer(reply("v2.0.0", early: true)))
        XCTAssertNil(newer(Data("<html>".utf8))); XCTAssertNil(newer(Data("{}".utf8)))
        XCTAssertEqual(Updates.page(for: "1.10.0").absoluteString, "https://github.com/neutrino225/spindle/releases/tag/v1.10.0")
    }
    func testSaysSoOnceAndForgetsWhenSwitchedOff() async {
        let p = Post(reply("v1.2.0")), u = Updates(version: "1.1.0", isOn: true, wait: .seconds(600)) { await p.ask() }; var changes = 0; u.onChange = { changes += 1 }
        await u.look(); await u.look(); XCTAssertEqual(u.available, "1.2.0"); XCTAssertEqual(changes, 1)
        await p.send(nil); await u.look(); XCTAssertEqual(u.available, "1.2.0", "still true while offline")
        u.isOn = false; XCTAssertNil(u.available); XCTAssertEqual(changes, 2); let n = await p.asks; await u.look(); let m = await p.asks; XCTAssertEqual(m, n, "switched off, it asks nothing")
    }
    func testLooksSoonAfterOpeningUnlessOff() async {
        let p = Post(reply("v1.2.0")), off = Updates(version: "1.1.0", isOn: false, wait: .zero) { await p.ask() }; try? await Task.sleep(for: .milliseconds(100))
        var n = await p.asks; XCTAssertEqual(n, 0); XCTAssertNil(off.available)
        off.isOn = true; for _ in 0..<150 where off.available == nil { try? await Task.sleep(for: .milliseconds(50)) }
        XCTAssertEqual(off.available, "1.2.0"); n = await p.asks; XCTAssertEqual(n, 1); off.isOn = false
    }
}
