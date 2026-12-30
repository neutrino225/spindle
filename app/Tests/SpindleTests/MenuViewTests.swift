import XCTest
import AppKit
@testable import SpindleCore

@MainActor final class MenuViewTests: XCTestCase {
    let resources = CompositorTests.fixtures.deletingLastPathComponent().deletingLastPathComponent().appendingPathComponent("Sources/Spindle/Resources")
    let song = Track(id: "1", title: "Harlem", artist: "Bill Withers", album: "Just As I Am")
    func words(_ v: NSView) -> [String] { v.subviews.compactMap { ($0 as? NSTextField)?.stringValue } }

    func testShowsTheSongOrSaysNothingIsPlaying() {
        XCTAssertEqual(words(SongView(track: song, cover: nil, width: 280)), ["Harlem", "Bill Withers"])
        XCTAssertEqual(words(SongView(track: nil, cover: nil, width: 280)).first, "Nothing playing")
    }
    func testEveryRoomHasAPicture() {
        for s in SceneChoice.available(in: resources) { XCTAssertTrue(FileManager.default.fileExists(atPath: s.directory.appendingPathComponent("room.jpg").path), s.id) }
    }
    func testChoosingARoomMarksItAndReportsItOnce() {
        let all = SceneChoice.available(in: resources); var chosen: [String] = []
        let v = RoomsView(scenes: all, current: all[0], width: 280) { chosen.append($0.id) }, b = v.subviews.compactMap { $0 as? RoomButton }
        XCTAssertEqual(b.map(\.isOn), [true, false, false])
        _ = b[2].accessibilityPerformPress(); _ = b[2].accessibilityPerformPress()
        XCTAssertEqual(b.map(\.isOn), [false, false, true]); XCTAssertEqual(chosen, [all[2].id])
    }
    /// Draws the two views for a look by eye: MENU_OUT=folder swift test --filter testDraw
    func testDraw() throws {
        guard let out = ProcessInfo.processInfo.environment["MENU_OUT"] else { throw XCTSkip("only on request") }
        let all = SceneChoice.available(in: resources), art = CGImageSourceCreateImageAtIndex(CGImageSourceCreateWithURL(CompositorTests.fixtures.deletingLastPathComponent().deletingLastPathComponent().deletingLastPathComponent().appendingPathComponent("site/art/0.jpg") as CFURL, nil)!, 0, nil)
        for (name, look, back) in [("light", NSAppearance.Name.aqua, NSColor(white: 0.93, alpha: 1)), ("dark", .darkAqua, NSColor(white: 0.17, alpha: 1))] {
            for (kind, t) in [("song", Optional(song)), ("empty", nil)] {
                let a = SongView(track: t, cover: art, width: 280), b = RoomsView(scenes: all, current: all[1], width: 280) { _ in }, box = NSView(frame: NSRect(x: 0, y: 0, width: 280, height: a.frame.height + b.frame.height))
                a.setFrameOrigin(NSPoint(x: 0, y: b.frame.height)); box.addSubview(a); box.addSubview(b); box.appearance = NSAppearance(named: look)
                let r = NSBitmapImageRep(bitmapDataPlanes: nil, pixelsWide: 840, pixelsHigh: Int(box.frame.height) * 3, bitsPerSample: 8, samplesPerPixel: 4, hasAlpha: true, isPlanar: false, colorSpaceName: .deviceRGB, bytesPerRow: 0, bitsPerPixel: 0)!; r.size = box.frame.size
                NSGraphicsContext.saveGraphicsState(); NSGraphicsContext.current = NSGraphicsContext(bitmapImageRep: r); back.setFill(); box.bounds.fill(); NSGraphicsContext.restoreGraphicsState()
                box.cacheDisplay(in: box.bounds, to: r); try r.representation(using: .png, properties: [:])!.write(to: URL(fileURLWithPath: out).appendingPathComponent("menu-\(name)-\(kind).png"))
            }
        }
    }
}
