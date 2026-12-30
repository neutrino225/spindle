import XCTest
import CoreGraphics
@testable import SpindleCore

final class SongDisplayTests: XCTestCase {
    func track(_ t: String, _ a: String = "") -> Track { Track(id: "1", title: t, artist: a, album: "After Hours") }
    /// Columns of the picture that are lit.
    func lit(_ i: CGImage) -> [Int] {
        let w = i.width, h = i.height; var b = [UInt8](repeating: 0, count: w * h * 4), xs = Set<Int>()
        b.withUnsafeMutableBytes { CGContext(data: $0.baseAddress, width: w, height: h, bitsPerComponent: 8, bytesPerRow: w * 4, space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!.draw(i, in: CGRect(x: 0, y: 0, width: w, height: h)) }
        for y in 0..<h { for x in 0..<w where b[(y * w + x) * 4] > 150 { xs.insert(x) } }
        return xs.sorted()
    }
    func testWords() {
        XCTAssertEqual(SongDisplay.words(track("Blinding Lights", "The Weeknd")), "BLINDING LIGHTS - THE WEEKND")
        XCTAssertEqual(SongDisplay.words(track("Blinding Lights")), "BLINDING LIGHTS")
        XCTAssertEqual(SongDisplay.words(track("Scared to Live", "Florence and the Machine")), "SCARED TO LIVE - FLORENCE AN…", "the artist is cut first")
        XCTAssertEqual(SongDisplay.words(track("A Title of Twenty Six Chars", "Someone")), "A TITLE OF TWENTY SIX CHARS", "no room for a useful piece of the artist")
        XCTAssertEqual(SongDisplay.words(track("This Is a Very Long Song Title Indeed", "X")), "THIS IS A VERY LONG SONG TIT…")
        XCTAssertEqual(SongDisplay.words(track("Two\nLines")), "TWO LINES"); XCTAssertEqual(SongDisplay.words(nil), "")
    }
    func testDarkWithoutASong() { XCTAssertEqual(lit(SongDisplay.draw(nil)), []) }
    func testAnyNameLightsUpAndStaysInside() {
        for t in ["Hi", "WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW", "Déjà Vu", "夜に駆ける", "أغنية طويلة", "Танцуй", "🔥", String(repeating: "夜に駆ける", count: 12)] {
            let i = SongDisplay.draw(track(t, t)), x = lit(i); XCTAssertFalse(x.isEmpty, t)
            XCTAssertGreaterThan(x.first ?? 0, i.width / 100, t); XCTAssertLessThan(x.last ?? .max, i.width * 99 / 100, t)
        }
    }
}
