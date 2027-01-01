import XCTest
import AppKit
@testable import SpindleCore

@MainActor final class NoteTests: XCTestCase {
    static let rooms = CompositorTests.fixtures.appendingPathComponent("../../Sources/Spindle/Resources").standardizedFileURL
    let words = "This one always makes me think of you."

    func testTheWordsStayOnThePaper() {
        for (w, n) in [(words, "Maya"), ("Hi", ""), (String(repeating: "wonderful ", count: 8), "Maximilian the Younger"), (String(repeating: "m", count: 80), "M"), ("یہ گانا تمہارے لیے ہے", "فیضان"), ("❤️ 🎶 君が代", "木")] {
            let s = 300, b = NoteArt.write(w, n, side: s); func ink(_ x: Int, _ y: Int) -> Bool { b[(y * s + x) * 4 + 3] > 40 }
            XCTAssertTrue((0..<s * s).contains { ink($0 % s, $0 / s) }, w); XCTAssertEqual(b, NoteArt.write(w, n, side: s), "the same note looks the same")
            XCTAssertFalse((0..<s).contains { ink($0, 0) || ink($0, s - 1) || ink(0, $0) || ink(s - 1, $0) }, "over the edge: \(w)")
        }
    }
    func testEveryRoomHasItsPaper() throws {
        for room in try FileManager.default.contentsOfDirectory(at: Self.rooms, includingPropertiesForKeys: nil) where room.hasDirectoryPath { for size in ["1920x1080", "2560x1664"] {
            let a = try SceneAssets(directory: room.appendingPathComponent(size)); guard let page = a.note else { XCTFail("no paper in \(room.lastPathComponent) \(size)"); continue }
            let p = try XCTUnwrap(NoteArt.draw(words, from: "Maya", older: 5, landing: false, a))
            XCTAssertEqual(p.top.count, 1); XCTAssertNotNil(p.under); XCTAssertEqual(p.top[0].width, page.rect[2]); XCTAssertEqual(try XCTUnwrap(NoteArt.draw(words, from: "Maya", older: 0, landing: true, a)).top.count, page.frames)
            let now = a.rect("now"), box = page.outline.boundingBox.offsetBy(dx: Double(page.rect[0]), dy: Double(page.rect[1])); XCTAssertTrue(now.insetBy(dx: -4, dy: -4).contains(box), "on the sleeve: \(room.lastPathComponent)")
            guard let out = ProcessInfo.processInfo.environment["NOTES_OUT"] else { continue }
            try Self.save(a, p, to: "\(out)/\(room.lastPathComponent)-\(size).png")
        } }
    }
    /// The note as the app shows it, on the room as it is without a record.
    static func save(_ a: SceneAssets, _ p: NotePictures, to file: String) throws {
        let r = a.rect("now").insetBy(dx: -60, dy: -60).integral, c = CGContext(data: nil, width: Int(r.width), height: Int(r.height), bitsPerComponent: 8, bytesPerRow: 0, space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
        let cover = (ProcessInfo.processInfo.environment["NOTES_COVER"]).flatMap { NSImage(contentsOfFile: $0)?.cgImage(forProposedRect: nil, context: nil, hints: nil) }, n = a.note!.rect
        c.translateBy(x: -r.minX, y: -r.minY); c.draw(try a.image("base.png"), in: CGRect(origin: .zero, size: a.size)); c.draw(try Compositor(assets: a).patch(.now, art: cover)!, in: a.rect("now"))
        for i in [p.under, p.top.last].compactMap({ $0 }) { c.draw(i, in: CGRect(x: n[0], y: n[1], width: n[2], height: n[3])) }
        let d = CGImageDestinationCreateWithURL(URL(fileURLWithPath: file) as CFURL, "public.png" as CFString, 1, nil)!; CGImageDestinationAddImage(d, c.makeImage()!, nil); CGImageDestinationFinalize(d)
    }
    func testANoteComesAndGoes() throws {
        let v = try SceneView(assets: SceneAssets(directory: Self.rooms.appendingPathComponent("dusk/1920x1080"))); v.frame = CGRect(x: 0, y: 0, width: 960, height: 540); v.layoutSubtreeIfNeeded()
        let a = try SceneAssets(directory: Self.rooms.appendingPathComponent("dusk/1920x1080")), long = try XCTUnwrap(NoteArt.draw(words, from: "", older: 1, landing: true, a)), short = try XCTUnwrap(NoteArt.draw("b", from: "", older: 0, landing: false, a))
        v.note(long, animated: true); XCTAssertEqual(v.note.animation(forKey: "landing")?.duration ?? 0, 1.25, accuracy: 0.01); XCTAssertTrue(v.note.contents as! CGImage === long.top.last!); XCTAssertNotNil(v.under.contents)
        v.note(short, animated: true); XCTAssertNil(v.note.animationKeys(), "another note simply takes its place"); XCTAssertNil(v.under.contents)
        v.note(nil, animated: false); XCTAssertEqual(v.note.opacity, 0); let p = try XCTUnwrap(v.notePlace); XCTAssertTrue(v.bounds.contains(p.rect)); XCTAssertTrue(CGRect(origin: .zero, size: p.rect.size).insetBy(dx: -1, dy: -1).contains(p.shape.boundingBox))
    }
}
