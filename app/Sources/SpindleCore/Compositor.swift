import CoreGraphics
import Foundation
import simd

private let toLinear: [Float] = (0..<256).map { let c = Float($0) / 255; return c <= 0.04045 ? c / 12.92 : pow((c + 0.055) / 1.055, 2.4) }
private let sRGB = CGColorSpace(name: CGColorSpace.sRGB)!
private let rgba = CGImageAlphaInfo.premultipliedLast.rawValue
private struct Shared<T>: @unchecked Sendable { let p: T }   // each worker writes its own rows

/// Puts album art into the scene with the light Blender measured there: black + art x light.
/// Runs once per album.
public struct Compositor: Sendable {
    let assets: SceneAssets
    public init(assets: SceneAssets) { self.assets = assets }
    static let paper = SIMD4<Float>(0.62, 0.55, 0.44, 1)

    /// Art as linear light, bottom row first.
    private struct Texture {
        let nx, ny: Int; var px: [SIMD4<Float>]; var mean: SIMD4<Float>
        init(_ image: CGImage?, side: Int, aspect: Double = 1) {
            let tall = Int((Double(side) / aspect).rounded())
            guard let image, let c = CGContext(data: nil, width: side, height: tall, bitsPerComponent: 8, bytesPerRow: side * 4, space: sRGB, bitmapInfo: rgba) else {
                nx = 1; ny = 1; px = [Compositor.paper]; mean = Compositor.paper; return }
            nx = side; ny = tall; c.interpolationQuality = .high
            c.setFillColor(CGColor(srgbRed: 1, green: 1, blue: 1, alpha: 1)); c.fill(CGRect(x: 0, y: 0, width: side, height: tall))
            let w = CGFloat(image.width), h = CGFloat(image.height), k = max(CGFloat(side) / w, CGFloat(tall) / h)   // centre crop
            c.draw(image, in: CGRect(x: (CGFloat(side) - w * k) / 2, y: (CGFloat(tall) - h * k) / 2, width: w * k, height: h * k))
            let b = c.data!.assumingMemoryBound(to: UInt8.self); px = []; px.reserveCapacity(nx * ny); var sum = SIMD4<Double>.zero
            for y in (0..<tall).reversed() { for x in 0..<side { let i = (y * side + x) * 4
                let v = SIMD4<Float>(toLinear[Int(b[i])], toLinear[Int(b[i + 1])], toLinear[Int(b[i + 2])], 1); px.append(v); sum += SIMD4<Double>(Double(v.x), Double(v.y), Double(v.z), 1) } }
            sum /= Double(nx * ny); mean = SIMD4<Float>(Float(sum.x), Float(sum.y), Float(sum.z), 1)
        }
        @inline(__always) func sample(_ u: Float, _ v: Float) -> SIMD4<Float> {
            if u < -0.02 || u > 1.02 || v < -0.02 || v > 1.02 { return mean }   // light bounced off the cover
            let x = min(max(u * Float(nx) - 0.5, 0), Float(nx - 1)), y = min(max(v * Float(ny) - 0.5, 0), Float(ny - 1))
            let x0 = Int(x), y0 = Int(y), x1 = min(x0 + 1, nx - 1), y1 = min(y0 + 1, ny - 1), f = x - Float(x0), g = y - Float(y0)
            let a = px[y0 * nx + x0] * (1 - f) + px[y0 * nx + x1] * f, b = px[y1 * nx + x0] * (1 - f) + px[y1 * nx + x1] * f
            return a * (1 - g) + b * g
        }
    }

    /// Blender's colour treatment, from the exported table.
    @inline(__always) private func look(_ c: SIMD4<Float>, _ t: UnsafeBufferPointer<SIMD4<Float16>>) -> SIMD4<Float> {
        let lo = assets.meta.lookMinStop, span = assets.meta.lookMaxStop - lo
        let l = SIMD4<Float>(log2(max(c.x, 1e-9)), log2(max(c.y, 1e-9)), log2(max(c.z, 1e-9)), 0)
        let p = simd_clamp((l - lo) / span, .zero, .one) * 47
        let whole = simd_min(p, SIMD4<Float>(repeating: 46)).rounded(.down), f = p - whole
        let k = (Int(whole.z) * 48 + Int(whole.y)) * 48 + Int(whole.x)
        func row(_ o: Int) -> SIMD4<Float> { SIMD4<Float>(t[k + o]) * (1 - f.x) + SIMD4<Float>(t[k + o + 1]) * f.x }
        let a = row(0) * (1 - f.y) + row(48) * f.y, b = row(2304) * (1 - f.y) + row(2352) * f.y
        return a * (1 - f.z) + b * f.z
    }

    /// The part of the scene around one cover, ready to show at `assets.rect(slot)`. Nil if the scene has no such cover.
    public func patch(_ slot: Slot, art: CGImage?) throws -> CGImage? {
        guard assets.has(slot) else { return nil }
        let r = assets.rect(slot.rawValue), w = Int(r.width), h = Int(r.height), q = assets.quad(slot.rawValue)
        let side = max(simd_distance(q[0], q[1]), simd_distance(q[1], q[2]))
        let tex = Texture(art, side: min(1024, Int(side * 1.25)), aspect: slot == .display ? SongDisplay.aspect : 1)
        let d = Homography(quad: q).m.inverse.columns, inv = simd_float3x3(SIMD3<Float>(d.0), SIMD3<Float>(d.1), SIMD3<Float>(d.2))
        guard let ctx = CGContext(data: nil, width: w, height: h, bitsPerComponent: 8, bytesPerRow: w * 4, space: sRGB, bitmapInfo: rgba) else { throw SceneAssets.Failure.unreadable("context") }
        let out = Shared(p: ctx.data!.assumingMemoryBound(to: UInt8.self)), x0 = Float(r.minX), y0 = Float(r.minY)
        let dir = assets.directory
        try SceneAssets.read(dir.appendingPathComponent("\(slot.rawValue)_base.f16"), count: w * h) { base in
            try SceneAssets.read(dir.appendingPathComponent("\(slot.rawValue)_light.f16"), count: w * h) { light in
                let b = Shared(p: base), l = Shared(p: light)
                assets.look.withUnsafeBytes { raw in
                    let t = raw.bindMemory(to: SIMD4<Float16>.self)
                    let table = Shared(p: t)
                    DispatchQueue.concurrentPerform(iterations: h) { y in
                        for x in 0..<w {
                            var art = SIMD4<Float>.zero
                            for (ox, oy) in [(Float(0.25), Float(0.25)), (0.75, 0.25), (0.25, 0.75), (0.75, 0.75)] {
                                let p = inv * SIMD3(x0 + Float(x) + ox, y0 + Float(y) + oy, 1); art += tex.sample(p.x / p.z, p.y / p.z)
                            }
                            let i = y * w + x
                            let c = look(SIMD4<Float>(b.p[i]) + SIMD4<Float>(l.p[i]) * art * 0.25, table.p)
                            write(c, x, y, out.p + ((h - 1 - y) * w + x) * 4)
                        }
                    }
                }
            }
        }
        return ctx.makeImage()!
    }

    public var hasDisplay: Bool { assets.has(.display) }

    /// The record's paper label, already lit. It turns under a fixed highlight layer.
    public func label(_ art: CGImage?) -> CGImage {
        let n = 256, tex = Texture(art, side: n), m = assets.meta
        let mb = SIMD4<Float>(m.labelMeanBlack[0], m.labelMeanBlack[1], m.labelMeanBlack[2], 0), ml = SIMD4<Float>(m.labelMeanLight[0], m.labelMeanLight[1], m.labelMeanLight[2], 0)
        let ctx = CGContext(data: nil, width: n, height: n, bitsPerComponent: 8, bytesPerRow: n * 4, space: sRGB, bitmapInfo: rgba)!
        let out = ctx.data!.assumingMemoryBound(to: UInt8.self)
        assets.look.withUnsafeBytes { raw in
            let t = raw.bindMemory(to: SIMD4<Float16>.self)
            for y in 0..<n { for x in 0..<n {
                let u = (Float(x) + 0.5) / Float(n), v = (Float(y) + 0.5) / Float(n)
                let edge = min(max((0.494 - hypot(u - 0.5, v - 0.5)) * Float(n) + 0.5, 0), 1)
                let p = out + ((n - 1 - y) * n + x) * 4
                write(look(mb + ml * tex.sample(u, v), t) * edge, x, y, p); p[3] = UInt8(edge * 255)
                for k in 0..<3 { p[k] = min(p[k], p[3]) }
            } }
        }
        return ctx.makeImage()!
    }

    @inline(__always) private func write(_ c: SIMD4<Float>, _ x: Int, _ y: Int, _ p: UnsafeMutablePointer<UInt8>) {
        var h = UInt32(truncatingIfNeeded: x &* 374761393 &+ y &* 668265263); h = (h ^ (h >> 13)) &* 1274126177   // fine noise hides banding
        let v = simd_clamp(c * 255 + Float((h ^ (h >> 16)) & 1023) / 1024, .zero, SIMD4(repeating: 255))
        p[0] = UInt8(v.x); p[1] = UInt8(v.y); p[2] = UInt8(v.z); p[3] = 255
    }
}
