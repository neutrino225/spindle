import XCTest
import AppKit
@testable import SpindleCore

private final class Box: @unchecked Sendable { var data: Data?, asked: [Bool] = [], error: Error?, hold = false; var tell: UpdateInstaller.Progress? }
@MainActor final class UpdaterTests: XCTestCase {
    private let box = Box(); private var can = true, opened: [URL] = [], updates: Updates!
    private func release(_ v: String, sum: Bool = true) -> Data { Data("{\"tag_name\":\"v\(v)\",\"draft\":false,\"prerelease\":false,\"assets\":[{\"name\":\"Spindle.dmg\",\"state\":\"uploaded\",\"size\":64000000,\"digest\":\(sum ? "\"sha256:\(String(repeating: "a", count: 64))\"" : "null")}]}".utf8) }
    private func make(on: Bool = false) -> Updater {
        _ = NSApplication.shared; let box = box; updates = Updates(version: "1.6.0", isOn: on, wait: .seconds(600)) { box.data }
        let u = Updater(updates: updates, version: "1.6.0", canReplace: { self.can }, open: { self.opened.append($0) }) { _, any, tell in
            box.asked.append(any); box.tell = tell; while box.hold { try await Task.sleep(for: .milliseconds(5)) }; if let e = box.error { throw e }
        }
        u.onScreen = false; return u
    }
    private func until(_ what: String, _ is: () -> Bool) async { for _ in 0..<400 where !`is`() { try? await Task.sleep(for: .milliseconds(5)) }; XCTAssertTrue(`is`(), what) }

    func testTheButtonAlwaysAnswers() async {
        let u = make(); u.check(); XCTAssertEqual(u.step, .checking); XCTAssertTrue(u.isShown); await until("offline") { u.step == .noAnswer }
        box.data = Data("<html>".utf8); u.check(); await until("nonsense") { u.step == .noAnswer }
        box.data = release("1.6.0"); u.check(); await until("newest") { u.step == .current }; XCTAssertNil(updates.available)
        box.data = release("1.7.0"); u.check(); await until("newer, though it does not look by itself") { if case .ready = u.step { true } else { false } }; XCTAssertEqual(updates.available, "1.7.0"); XCTAssertEqual(box.asked, [], "nothing is downloaded yet")
        u.words(for: u.step).no!.1(); XCTAssertEqual(u.step, .idle); XCTAssertFalse(u.isShown); XCTAssertEqual(updates.available, "1.7.0", "the dot stays")
    }
    func testUpdateNow() async {
        let u = make(); var done = 0; u.onInstalled = { done += 1 }; box.data = release("1.7.0"); box.hold = true; u.check(); await until("found") { self.updates.found != nil && u.step != .checking }
        u.words(for: u.step).yes!.1(); await until("started") { self.box.tell != nil }; XCTAssertEqual(box.asked, [true]); XCTAssertTrue(u.isBusy)
        box.tell!(0.5); await until("half") { u.words(for: u.step).text == "32 MB of 64 MB" }; u.check(); XCTAssertTrue(u.isBusy, "asking again only shows it"); box.tell!(nil); await until("placing") { if case .placing = u.step { true } else { false } }
        XCTAssertFalse(u.windowShouldClose(NSWindow())); XCTAssertTrue(u.isShown, "not cut off now"); box.tell!(0.9); box.hold = false; await until("done") { done == 1 }
    }
    func testWhenItFailsItSaysSoAndCanTryAgain() async {
        let u = make(); box.data = release("1.7.0"); box.error = UpdateInstaller.Problem(words: "The download was damaged."); u.check(); await until("found") { u.step != .checking }; u.update()
        await until("failed") { if case .failed(_, "The download was damaged.") = u.step { true } else { false } }; box.error = nil; var done = false; u.onInstalled = { done = true }; u.words(for: u.step).yes!.1(); await until("second try") { done }
    }
    func testCancelStopsTheDownload() async {
        let u = make(); var done = false; u.onInstalled = { done = true }; box.data = release("1.7.0"); box.hold = true; u.check(); await until("found") { u.step != .checking }; u.update(); await until("started") { self.box.tell != nil }
        u.words(for: u.step).no!.1(); XCTAssertEqual(u.step, .idle); XCTAssertFalse(u.isShown); try? await Task.sleep(for: .milliseconds(60)); XCTAssertEqual(u.step, .idle); XCTAssertFalse(done)
    }
    func testWhereItCannotReplaceItselfItOpensThePage() async {
        for c in [false, true] {
            let u = make(); can = c; opened = []; box.data = release("1.7.0", sum: !c); u.check(); await until("found") { u.step != .checking }
            XCTAssertEqual(u.words(for: u.step).yes!.0, "Open Download Page"); u.words(for: u.step).yes!.1(); XCTAssertEqual(opened, [Updates.page(for: "1.7.0")]); XCTAssertEqual(u.step, .idle); XCTAssertEqual(box.asked, [])
        }
    }
    func testQuietlyStaysQuiet() async {
        let u = make(on: true); box.data = release("1.7.0"); box.error = UpdateInstaller.Problem(words: "No."); await updates.look(); u.updateQuietly(); XCTAssertTrue(u.isBusy); await until("over") { u.step == .idle }
        XCTAssertEqual(box.asked, [false]); XCTAssertFalse(u.isShown); updates.isOn = false
    }
    /// Pictures of every step: UPDATE_WINDOW_OUT=/tmp/x
    func testPictures() throws {
        guard let out = ProcessInfo.processInfo.environment["UPDATE_WINDOW_OUT"] else { throw XCTSkip("only on request") }
        let u = make(), f = try XCTUnwrap(Updates.found(after: "1.6.0", in: release("1.7.0"))); _ = NSApp.applicationIconImage; NSApp.applicationIconImage = NSImage(contentsOfFile: URL(fileURLWithPath: #filePath).deletingLastPathComponent().appendingPathComponent("../../Icon.icns").standardized.path)
        for (n, s) in [("checking", .checking), ("current", .current), ("offline", .noAnswer), ("ready", .ready(f)), ("bringing", .bringing(f, 0.45)), ("placing", .placing(f)), ("failed", .failed(f, "The download didn’t arrive."))] as [(String, Updater.Step)] {
            for dark in [false, true] {
                let w = UpdateWindow(); w.appearance = NSAppearance(named: dark ? .darkAqua : .aqua); w.show(u.words(for: s)); let v = w.contentView!; v.wantsLayer = true
                w.appearance!.performAsCurrentDrawingAppearance { v.layer!.backgroundColor = NSColor.windowBackgroundColor.cgColor }
                let r = v.bitmapImageRepForCachingDisplay(in: v.bounds)!; v.cacheDisplay(in: v.bounds, to: r); try r.representation(using: .png, properties: [:])!.write(to: URL(fileURLWithPath: "\(out)/\(n)-\(dark ? "dark" : "light").png"))
            }
        }
    }
}
