import XCTest
import CoreGraphics
import ImageIO
@testable import SpindleCore

func png(_ w: Int = 8, _ h: Int = 8, _ gray: CGFloat = 0.5) -> Data {
    let c = CGContext(data: nil, width: w, height: h, bitsPerComponent: 8, bytesPerRow: 0, space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
    c.setFillColor(CGColor(srgbRed: gray, green: gray, blue: gray, alpha: 1)); c.fill(CGRect(x: 0, y: 0, width: w, height: h))
    let d = NSMutableData(); let o = CGImageDestinationCreateWithData(d, "public.png" as CFString, 1, nil)!
    CGImageDestinationAddImage(o, c.makeImage()!, nil); CGImageDestinationFinalize(o); return d as Data
}
func s(_ id: String, album: String? = nil) -> PlayerState { PlayerState(player: .spotify, track: Track(id: id, title: id, artist: "A", album: album ?? id), isPlaying: true) }
actor FakeSource: ArtworkSource {
    var calls = 0
    func artwork(for s: PlayerState) async throws -> Data? {
        calls += 1
        switch s.track!.id {
        case "slow": try? await Task.sleep(for: .milliseconds(300)); return png(8, 8)
        case "none": return nil
        case "corrupt": return Data("not an image".utf8)
        case "fail": throw URLError(.timedOut)
        case "big": return png(3000, 2000)
        default: return png(16, 16)
        }
    }
}
final class ArtworkLoaderTests: XCTestCase {
    var dir: URL!
    override func setUp() { dir = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString) }
    override func tearDown() { try? FileManager.default.removeItem(at: dir) }

    func testSlowOlderCoverIsDropped() async {
        let l = ArtworkLoader(source: FakeSource(), cacheDir: dir)
        let first = s("slow"); let old = Task { await l.load(first) }; try? await Task.sleep(for: .milliseconds(80))
        let new = await l.load(s("quick")); let o = await old.value
        XCTAssertEqual(o, .superseded)
        guard case .cover(let i) = new else { return XCTFail() }; XCTAssertEqual(i.width, 16)
    }
    func testMissingCorruptOrFailedArtIsPaper() async {
        let l = ArtworkLoader(source: FakeSource(), cacheDir: dir)
        for id in ["none", "corrupt", "fail"] { let r = await l.load(s(id)); XCTAssertEqual(r, .paper, id) }
    }
    func testSameAlbumUsesCache() async {
        let f = FakeSource(); let l = ArtworkLoader(source: f, cacheDir: dir)
        _ = await l.load(s("a", album: "X")); _ = await l.load(s("b", album: "X")); let n = await f.calls; XCTAssertEqual(n, 1)
        _ = await l.load(s("c", album: "")); _ = await l.load(s("d", album: "")); let m = await f.calls; XCTAssertEqual(m, 3, "no album name: keyed by track")
    }
    func testCacheKeepsNewest() async throws {
        let l = ArtworkLoader(source: FakeSource(), cacheDir: dir, limit: 5)
        for i in 0..<9 { _ = await l.load(s("t\(i)")) }
        XCTAssertEqual(try FileManager.default.contentsOfDirectory(atPath: dir.path).count, 5)
    }
    func testLargeArtIsDownscaled() async {
        guard case .cover(let i) = await ArtworkLoader(source: FakeSource(), cacheDir: dir).load(s("big")) else { return XCTFail() }
        XCTAssertEqual(max(i.width, i.height), 720)
    }
}
