import XCTest
import AppKit
import Metal
import QuartzCore
@testable import SpindleCore

/// Draws a real scene to PNG files. SNAPSHOT_COVER and SNAPSHOT_PILE choose the art, SNAPSHOT_LYRICS the words. SNAPSHOT_BARS=1 adds the bars.
/// SNAPSHOT_SCENE=gold/2560x1664 SNAPSHOT_OUT=/tmp/x swift test --filter SnapshotTests
@MainActor final class SnapshotTests: XCTestCase {
    func testSnapshot() throws {
        let env = ProcessInfo.processInfo.environment
        guard let out = env["SNAPSHOT_OUT"] else { throw XCTSkip("only on request") }
        let root = CompositorTests.fixtures.deletingLastPathComponent().deletingLastPathComponent().appendingPathComponent("Sources/Spindle/Resources")
        let a = try SceneAssets(directory: root.appendingPathComponent(env["SNAPSHOT_SCENE"] ?? "dusk/2560x1664")), c = Compositor(assets: a), v = try SceneView(assets: a)
        let cover = CompositorTests.fixtures.appendingPathComponent("cover.png")
        func read(_ k: String) -> CGImage { CGImageSourceCreateImageAtIndex(CGImageSourceCreateWithURL((env[k].map { URL(fileURLWithPath: $0) } ?? cover) as CFURL, nil)!, 0, nil)! }
        let art = read("SNAPSHOT_COVER"), old = read("SNAPSHOT_PILE")
        let t0 = Date(); let now = try c.patch(.now, art: art), label = c.label(art), pile = try c.patch(.pile, art: old)
        let song = (env["SNAPSHOT_SONG"] ?? "Harlem|Bill Withers").components(separatedBy: "|")
        let display = c.hasDisplay ? try c.patch(.display, art: SongDisplay.draw(Track(id: "1", title: song[0], artist: song[1], album: ""), bars: env["SNAPSHOT_BARS"] != nil)) : nil
        print("COMPOSITE ms", Int(Date().timeIntervalSince(t0) * 1000)); XCTAssertLessThan(Date().timeIntervalSince(t0), 0.3)
        let w = Int(a.size.width), h = Int(a.size.height); v.frame = CGRect(origin: .zero, size: a.size); v.layoutSubtreeIfNeeded(); v.layout()
        v.show(now: now, label: label, pile: pile, display: display, animated: false)
        if env["SNAPSHOT_BARS"] != nil {
            var l = Levels(); for p in 0..<12 { (0..<3000).map { i in let s = Double(p * 3000 + i) / 48000; return [70.0, 210, 700, 1900, 5200].reduce(Float(0)) { $0 + Float(sin(2 * .pi * $1 * s) * (0.2 + 0.2 * sin(s * $1 / 9))) } }.withUnsafeBufferPointer { l.hear($0, rate: 48000) } }
            v.light(try c.patch(.display, art: SongDisplay.allLit())); v.bars(l.dots)
        }
        if let l = env["SNAPSHOT_LYRICS"] { let t1 = Date(); if env["SNAPSHOT_WIDGETS"] != nil { v.inTheWay = [CGRect(x: 14 / 2560.0 * a.size.width, y: a.size.height - 1012 / 2560.0 * a.size.width, width: 627 / 2560.0 * a.size.width, height: 940 / 2560.0 * a.size.width)] }; v.lyrics(l, animated: false); print("LYRICS ms", Int(Date().timeIntervalSince(t1) * 1000)) }
        let dev = MTLCreateSystemDefaultDevice()!, d = MTLTextureDescriptor.texture2DDescriptor(pixelFormat: .bgra8Unorm, width: w, height: h, mipmapped: false); d.usage = [.renderTarget, .shaderRead]; d.storageMode = .shared
        let tex = dev.makeTexture(descriptor: d)!, r = CARenderer(mtlTexture: tex, options: [kCARendererColorSpace: CGColorSpace(name: CGColorSpace.sRGB)!])
        let layer = v.layer!; v.layer = nil; r.layer = layer; r.bounds = layer.bounds; let t = CACurrentMediaTime()
        v.update(playing: true, moving: true, animated: true, at: t); CATransaction.flush()
        for (n, dt) in [("arm", 0.4), ("spin1", 3.0), ("spin2", 3.45)] {
            for _ in 0..<2 { r.beginFrame(atTime: t + dt, timeStamp: nil); r.addUpdate(r.bounds); r.render(); r.endFrame() }
            let q = dev.makeCommandQueue()!.makeCommandBuffer()!; q.commit(); q.waitUntilCompleted(); Thread.sleep(forTimeInterval: 0.2)
            var b = [UInt8](repeating: 0, count: w * h * 4); tex.getBytes(&b, bytesPerRow: w * 4, from: MTLRegionMake2D(0, 0, w, h), mipmapLevel: 0)
            for y in 0..<h / 2 { for x in 0..<w * 4 { b.swapAt(y * w * 4 + x, (h - 1 - y) * w * 4 + x) } }   // rows arrive bottom first
            let img = CGImage(width: w, height: h, bitsPerComponent: 8, bitsPerPixel: 32, bytesPerRow: w * 4, space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: [.byteOrder32Little, .init(rawValue: CGImageAlphaInfo.noneSkipFirst.rawValue)],
                              provider: CGDataProvider(data: Data(b) as CFData)!, decode: nil, shouldInterpolate: false, intent: .defaultIntent)!
            let o = CGImageDestinationCreateWithURL(URL(fileURLWithPath: "\(out)-\(n).png") as CFURL, "public.png" as CFString, 1, nil)!; CGImageDestinationAddImage(o, img, nil); CGImageDestinationFinalize(o)
        }
    }
}
