import CoreGraphics
import Foundation
import ImageIO
import simd

public enum Slot: String, Sendable, CaseIterable { case now, pile, display }

/// Maps the unit square (origin bottom left) onto a four-cornered shape on screen.
public struct Homography: Sendable {
    public let m: simd_double3x3
    public init(quad q: [SIMD2<Double>]) {
        let (a, b, c, d) = (q[0], q[1], q[2], q[3])
        let s = a - b + c - d, e = b - c, f = d - c, det = e.x * f.y - f.x * e.y
        let g = (s.x * f.y - f.x * s.y) / det, h = (e.x * s.y - s.x * e.y) / det
        m = simd_double3x3(columns: (.init(b.x - a.x + g * b.x, b.y - a.y + g * b.y, g), .init(d.x - a.x + h * d.x, d.y - a.y + h * d.y, h), .init(a.x, a.y, 1)))
    }
}

/// One exported scene. Pixel rows in the raw files run bottom to top.
public struct SceneAssets: @unchecked Sendable {
    struct Meta: Decodable {
        let width, height: Int
        let quads: [String: [[Double]]], rects: [String: [Int]]
        let labelMeanBlack, labelMeanLight: [Float]
        let lookMinStop, lookMaxStop: Float
        let lyrics: LyricsPage?
    }
    public enum Failure: Error { case unreadable(String) }
    let meta: Meta
    let directory: URL
    let look: Data   // mapped from disk, so it takes no memory of its own
    public var size: CGSize { CGSize(width: meta.width, height: meta.height) }

    public init(directory: URL) throws {
        self.directory = directory
        meta = try JSONDecoder().decode(Meta.self, from: Data(contentsOf: directory.appendingPathComponent("scene.json")))
        look = try Data(contentsOf: directory.appendingPathComponent("look.f16"), options: .alwaysMapped)
        guard look.count == 48 * 48 * 48 * 8 else { throw Failure.unreadable("look.f16") }
    }
    static func read<T>(_ url: URL, count: Int, _ body: (UnsafeBufferPointer<SIMD4<Float16>>) throws -> T) throws -> T {
        let d = try Data(contentsOf: url, options: .alwaysMapped)
        guard d.count == count * 8 else { throw Failure.unreadable(url.lastPathComponent) }
        return try d.withUnsafeBytes { try body($0.bindMemory(to: SIMD4<Float16>.self)) }
    }
    public func quad(_ name: String) -> [SIMD2<Double>] { meta.quads[name]!.map { SIMD2($0[0], $0[1]) } }
    /// Some scenes have no leaning cover or no pile of old sleeves.
    public func has(_ s: Slot) -> Bool { meta.rects[s.rawValue] != nil && meta.quads[s.rawValue] != nil }
    /// Where the words of a song go, if this scene has a place for them.
    public var lyrics: LyricsPage? { meta.rects["lyrics"] != nil && meta.quads["lyrics"] != nil ? meta.lyrics : nil }
    /// The sticky note, read only when there is something to put on it.
    var note: NotePage? { (try? Data(contentsOf: directory.appendingPathComponent("note.json"))).flatMap { try? JSONDecoder().decode(NotePage.self, from: $0) }.flatMap { $0.rect.count == 4 && $0.across > 1 && $0.frames > 0 && $0.points.count >= $0.frames ? $0 : nil } }
    /// In pixels, origin bottom left.
    public func rect(_ name: String) -> CGRect { let r = meta.rects[name]!; return CGRect(x: r[0], y: r[1], width: r[2], height: r[3]) }
    public func image(_ name: String) throws -> CGImage {
        let u = directory.appendingPathComponent(name)
        guard let s = CGImageSourceCreateWithURL(u as CFURL, nil), let i = CGImageSourceCreateImageAtIndex(s, 0, [kCGImageSourceShouldCache: false] as CFDictionary) else { throw Failure.unreadable(name) }
        return i.copy(colorSpace: CGColorSpace(name: CGColorSpace.sRGB)!) ?? i
    }
    /// The export whose shape is closest to the display, then the closest in size.
    public static func best(in root: URL, for pixels: CGSize) throws -> SceneAssets {
        let all = try FileManager.default.contentsOfDirectory(at: root, includingPropertiesForKeys: nil).compactMap { u -> (URL, Double, Double)? in
            let p = u.lastPathComponent.split(separator: "x").compactMap { Double($0) }; return p.count == 2 ? (u, p[0], p[1]) : nil }
        let want = pixels.width / pixels.height
        func score(_ c: (URL, Double, Double)) -> Double { abs(log(c.1 / c.2 / want)) * 10 + abs(log(c.1 / pixels.width)) }
        guard let pick = all.min(by: { score($0) < score($1) }) else { throw Failure.unreadable(root.path) }
        return try SceneAssets(directory: pick.0)
    }
}
