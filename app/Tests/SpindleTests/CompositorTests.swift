import XCTest
import CoreGraphics
import ImageIO
import simd
@testable import SpindleCore

final class CompositorTests: XCTestCase {
    static let fixtures = URL(fileURLWithPath: #filePath).deletingLastPathComponent().deletingLastPathComponent().appendingPathComponent("Fixtures")
    let c = Compositor(assets: try! SceneAssets(directory: fixtures.appendingPathComponent("640x416")))
    func load(_ n: String) -> CGImage { CGImageSourceCreateImageAtIndex(CGImageSourceCreateWithURL(Self.fixtures.appendingPathComponent(n) as CFURL, nil)!, 0, nil)! }
    func bytes(_ i: CGImage) -> [UInt8] {
        var b = [UInt8](repeating: 0, count: i.width * i.height * 4)
        b.withUnsafeMutableBytes { CGContext(data: $0.baseAddress, width: i.width, height: i.height, bitsPerComponent: 8, bytesPerRow: i.width * 4, space: i.colorSpace!, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
            .draw(i, in: CGRect(x: 0, y: 0, width: i.width, height: i.height)) }
        return b
    }
    func difference(_ a: CGImage, _ b: CGImage) -> Double {
        XCTAssertEqual(a.width, b.width); XCTAssertEqual(a.height, b.height)
        return zip(bytes(a), bytes(b)).reduce(0.0) { $0 + abs(Double($1.0) - Double($1.1)) } / Double(a.width * a.height * 3)
    }
    func testMatchesBlender() throws {
        for s in Slot.allCases { let d = difference(try XCTUnwrap(c.patch(s, art: load("cover.png"))), load("truth_\(s.rawValue).png")); print("DIFF", s, d); XCTAssertLessThanOrEqual(d, 2, "\(s)") }
    }
    func testNilArtIsPlainPaper() throws {
        let p = try XCTUnwrap(c.patch(.now, art: nil)), b = bytes(p), i = (p.height / 2 * p.width + p.width / 2) * 4
        XCTAssertGreaterThan(b[i], b[i + 2]); XCTAssertGreaterThan(b[i], 40)
    }
    func testNonSquareArtIsCentreCropped() throws {   // red | green | red: only green survives the crop
        let g = CGContext(data: nil, width: 300, height: 100, bitsPerComponent: 8, bytesPerRow: 0, space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
        g.setFillColor(CGColor(srgbRed: 1, green: 0, blue: 0, alpha: 1)); g.fill(CGRect(x: 0, y: 0, width: 300, height: 100))
        g.setFillColor(CGColor(srgbRed: 0, green: 1, blue: 0, alpha: 1)); g.fill(CGRect(x: 95, y: 0, width: 110, height: 100))
        let l = bytes(c.label(g.makeImage()!)); for x in [20, 128, 236] { let i = (128 * 256 + x) * 4; XCTAssertGreaterThan(l[i + 1], l[i], "x \(x)") }
    }
    func testLabelIsRound() { let l = bytes(c.label(nil)); XCTAssertEqual(l[3], 0); XCTAssertEqual(l[(128 * 256 + 128) * 4 + 3], 255) }
    func testHomographyHitsCorners() {
        let q: [SIMD2<Double>] = [[59, 131], [194, 138], [189, 269], [53, 265]], m = Homography(quad: q).m
        for (uv, e) in zip([SIMD3<Double>(0, 0, 1), [1, 0, 1], [1, 1, 1], [0, 1, 1]], q) { let p = m * uv; XCTAssertEqual(p.x / p.z, e.x, accuracy: 1e-6); XCTAssertEqual(p.y / p.z, e.y, accuracy: 1e-6) }
    }
}
