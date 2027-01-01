import CoreGraphics
import CoreText
import Foundation

/// The sticky note on the sleeve, bent and lit by Blender: note.jpg has its pictures one above the other, and note_mask.png how much each covers.
/// First come the pictures of it landing, then two older notes that peek out from under it. `points` says where the paper is in each picture of the first, row by row from its top left.
struct NotePage: Decodable, Sendable {
    let rect: [Int], frames: Int, fps: Double, across: Int, points: [[Double]]
    var size: CGSize { CGSize(width: rect[2], height: rect[3]) }
    /// Its edge once it has settled, from the bottom left.
    var outline: CGPath {
        let p = points[frames - 1], n = across - 1, round = (0..<n).map { ($0, 0) } + (0..<n).map { (n, $0) } + (0..<n).map { (n - $0, n) } + (0..<n).map { (0, n - $0) }, path = CGMutablePath()
        path.addLines(between: round.map { i, j in CGPoint(x: p[2 * (j * across + i)], y: size.height - p[2 * (j * across + i) + 1]) }); path.closeSubpath(); return path
    }
    var width: Double { let p = points[frames - 1], e = 2 * (across - 1); return hypot(p[e] - p[0], p[e + 1] - p[1]) }
}

/// What to show on the sleeve: the words of the top note, and how many lie under it.
public struct NotePictures: @unchecked Sendable {       // CGImage is immutable
    /// The notes underneath, then the top one in every position it takes. The last is where it stays.
    public let under: CGImage?, top: [CGImage]
}

enum NoteArt {
    /// `landing` also draws the way there.
    static func draw(_ words: String, from name: String, older: Int, landing: Bool, _ assets: SceneAssets) -> NotePictures? {
        guard let p = assets.note, let strip = Strip(p, assets) else { return nil }
        let side = Int((p.width * 1.3).rounded()), ink = write(words, name, side: side)
        return NotePictures(under: older > 0 ? strip.picture((0..<min(2, older)).reversed().map { p.frames + $0 }) : nil, top: ((landing ? 0 : p.frames - 1)..<p.frames).compactMap { strip.picture([$0], ink, side) })
    }

    /// All the pictures of a room's note, unpacked only while they are drawn on.
    private struct Strip {
        let page: NotePage, w: Int, h: Int, colour: [UInt8], mask: [UInt8]
        init?(_ p: NotePage, _ a: SceneAssets) {
            guard let c = try? a.image("note.jpg"), let m = try? a.image("note_mask.png"), c.width == p.rect[2], c.height == p.rect[3] * (p.frames + 2), m.width == c.width, m.height == c.height, p.points.count >= p.frames, p.points.allSatisfy({ $0.count == 2 * p.across * p.across }) else { return nil }
            page = p; w = p.rect[2]; h = p.rect[3]; let all = CGRect(x: 0, y: 0, width: c.width, height: c.height), (wide, high) = (c.width, c.height)
            func read(_ bytes: Int, _ space: CGColorSpace, _ info: CGImageAlphaInfo, _ i: CGImage) -> [UInt8] {
                [UInt8](unsafeUninitializedCapacity: wide * high * bytes) { b, n in
                    n = wide * high * bytes; CGContext(data: b.baseAddress, width: wide, height: high, bitsPerComponent: 8, bytesPerRow: wide * bytes, space: space, bitmapInfo: info.rawValue)?.draw(i, in: all) }
            }
            let grey = CGColorSpaceCreateDeviceGray(); colour = read(4, CGColorSpace(name: CGColorSpace.sRGB)!, .noneSkipLast, c); mask = read(1, grey, .none, m.copy(colorSpace: grey) ?? m)
        }
        /// Lays some of them over each other, and the words on the last.
        func picture(_ which: [Int], _ ink: [UInt8] = [], _ side: Int = 0) -> CGImage? {
            var out = [UInt8](repeating: 0, count: w * h * 4)
            for k in which { for i in 0..<w * h {
                let a = Int(mask[k * w * h + i]); if a == 0 { continue }
                for c in 0..<3 { out[i * 4 + c] = UInt8(min(255, Int(out[i * 4 + c]) * (255 - a) / 255 + min(a, Int(colour[(k * w * h + i) * 4 + c])))) }
                out[i * 4 + 3] = UInt8(min(255, Int(out[i * 4 + 3]) * (255 - a) / 255 + a))
            } }
            if side > 0, let k = which.last { lay(ink, side, on: &out, page.points[k]) }
            guard let d = CGDataProvider(data: Data(out) as CFData) else { return nil }
            return CGImage(width: w, height: h, bitsPerComponent: 8, bitsPerPixel: 32, bytesPerRow: w * 4, space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: .init(rawValue: CGImageAlphaInfo.premultipliedLast.rawValue), provider: d, decode: nil, shouldInterpolate: true, intent: .defaultIntent)
        }
        /// Bends the words with the paper, patch by patch from the top down, because the bottom rolls up in front.
        private func lay(_ ink: [UInt8], _ side: Int, on out: inout [UInt8], _ p: [Double]) {
            let n = page.across; var place = [SIMD2<Float>](repeating: SIMD2(-1, -1), count: w * h)
            func at(_ i: Int, _ j: Int) -> (x: Double, y: Double, u: Double, v: Double) { let k = 2 * (j * n + i); return (p[k], p[k + 1], Double(i) / Double(n - 1), Double(j) / Double(n - 1)) }
            for j in 0..<n - 1 { for i in 0..<n - 1 {
                let q = [at(i, j), at(i + 1, j), at(i + 1, j + 1), at(i, j + 1)]
                for (a, b, c) in [(q[0], q[1], q[2]), (q[0], q[2], q[3])] {
                    let area = (b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y); if abs(area) < 1e-6 { continue }
                    let x0 = max(0, Int(min(a.x, b.x, c.x) - 0.5)), x1 = min(w - 1, Int(max(a.x, b.x, c.x) + 0.5)), y0 = max(0, Int(min(a.y, b.y, c.y) - 0.5)), y1 = min(h - 1, Int(max(a.y, b.y, c.y) + 0.5)); if x0 > x1 || y0 > y1 { continue }
                    for y in y0...y1 { for x in x0...x1 {
                        let X = Double(x) + 0.5, Y = Double(y) + 0.5, f = ((X - a.x) * (c.y - a.y) - (c.x - a.x) * (Y - a.y)) / area, g = ((b.x - a.x) * (Y - a.y) - (X - a.x) * (b.y - a.y)) / area
                        if f < -1e-6 || g < -1e-6 || f + g > 1.000001 { continue }
                        place[y * w + x] = area < 0 ? SIMD2(-1, -1) : SIMD2(Float(a.u + f * (b.u - a.u) + g * (c.u - a.u)), Float(a.v + f * (b.v - a.v) + g * (c.v - a.v)))      // the back has nothing on it
                    } }
                }
            } }
            let s = Float(side)
            for i in place.indices where place[i].x >= 0 {
                let u = place[i].x + 0.003 * sin(place[i].y * 23) + 0.0015 * sin(place[i].y * 61), v = place[i].y + 0.003 * sin(place[i].x * 19 + 1) + 0.0015 * sin(place[i].x * 53)      // no line is quite straight
                let x = min(max(u * s - 0.5, 0), s - 1.001), y = min(max(v * s - 0.5, 0), s - 1.001), k = (Int(y) * side + Int(x)) * 4, f = x - x.rounded(.down), g = y - y.rounded(.down)
                func part(_ c: Int) -> Float { (Float(ink[k + c]) * (1 - f) + Float(ink[k + 4 + c]) * f) * (1 - g) + (Float(ink[k + side * 4 + c]) * (1 - f) + Float(ink[k + side * 4 + 4 + c]) * f) * g }
                let a = part(3) / 255 * (0.90 + 0.10 * sin(u * 17 + v * 29)); if a < 0.004 { continue }     // the pen does not press evenly
                let light = Float(out[i * 4]) / 255
                for c in 0..<3 { out[i * 4 + c] = UInt8(min(Float(out[i * 4 + 3]), max(0, Float(out[i * 4 + c]) * (1 - a) + part(c) * a / max(part(3) / 255, 0.01) * light))) }
            }
        }
    }

    static let hand = "BradleyHandITCTT-Bold"
    /// Writing on a flat square, top row first. Every letter is a little different, but the same note always looks the same.
    static func write(_ words: String, _ name: String, side: Int) -> [UInt8] {
        var out = [UInt8](repeating: 0, count: side * side * 4), seed = (words + name).utf8.reduce(UInt64(5381)) { $0 &* 33 &+ UInt64($1) } | 1
        func roll() -> Double { seed ^= seed << 13; seed ^= seed >> 7; seed ^= seed << 17; return Double(seed % 10007) / 10007 - 0.5 }
        let s = Double(side), colour = CGColor(srgbRed: 0.067, green: 0.102, blue: 0.227, alpha: 1)
        let em = 100.0, font = CTFontCreateWithName(hand as CFString, em, nil)
        func line(_ t: String) -> CTLine { CTLineCreateWithAttributedString(NSAttributedString(string: t, attributes: [.init(kCTFontAttributeName as String): font, .init(kCTForegroundColorAttributeName as String): colour])) }
        func wide(_ t: String, _ z: Double) -> Double { let l = line(t); return (CTLineGetTypographicBounds(l, nil, nil, nil) - CTLineGetTrailingWhitespaceWidth(l)) * z / em }
        out.withUnsafeMutableBytes { raw in
            guard let c = CGContext(data: raw.baseAddress, width: side, height: side, bitsPerComponent: 8, bytesPerRow: side * 4, space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue) else { return }
            c.setFillColor(colour)
            /// `x` and `y` are where the writing starts, in parts of the note from its top left.
            func put(_ t: String, _ z: Double, _ x: Double, _ y: Double, _ tilt: Double) {
                let joined = t.unicodeScalars.contains { 0x590...0x109f ~= $0.value || 0x1780...0x17ff ~= $0.value || 0xfb1d...0xfeff ~= $0.value && $0.value != 0xfe0f }, drift = roll() * 0.008; var at = x        // such letters change shape beside each other
                for (n, piece) in (joined ? [t] : t.map(String.init)).enumerated() {
                    let l = line(piece), size = z * (joined ? 1 : 1 + roll() * 0.10), w = CTLineGetTypographicBounds(l, nil, nil, nil) * size / em
                    c.saveGState(); c.translateBy(x: at * s, y: (1 - y + tilt * (at - x) + (joined ? 0 : roll() * z * 0.07 + drift * sin(Double(n) / 5))) * s); c.rotate(by: joined ? tilt : (roll() * -7 + 1.5) * .pi / 180)
                    c.concatenate(CGAffineTransform(a: 1, b: 0, c: joined ? 0 : tan((4 - roll() * 5) * .pi / 180), d: 1, tx: 0, ty: 0)); c.scaleBy(x: size * s / em, y: size * s / em); fill(l, in: c); c.restoreGState()
                    at += w * (joined ? 1 : (1 + roll() * 0.07) * (piece == " " ? 0.9 : 0.985))
                }
            }
            var z = 0.155, rows: [String] = []
            while true { rows = Self.rows(words, 0.82) { wide($0, z) }; if z < 0.06 || Double(rows.count) * z * 1.02 <= (name.isEmpty ? 0.78 : 0.64) && rows.allSatisfy({ wide($0, z) <= 0.84 }) { break }; z *= 0.95 }
            for (n, r) in rows.enumerated() { put(r, z, 0.09 + max(0, roll() + 0.3) * 0.02, 0.10 + z * (1.02 * Double(n) + 0.95), 0.026 + roll() * 0.016) }
            if !name.isEmpty { var k = min(z, 0.145); while wide(name, k) > 0.7, k > 0.04 { k *= 0.95 }; put(name, k, 0.90 - wide(name, k), 0.875, 0.05) }
        }
        return out
    }
    /// Fills the outlines of the letters. Drawn as text, macOS would keep a picture of each for every size and tilt it has ever had, and here each letter has its own.
    private static func fill(_ l: CTLine, in c: CGContext) {
        let shapes = CGMutablePath()
        for run in CTLineGetGlyphRuns(l) as! [CTRun] {
            let n = CTRunGetGlyphCount(run), font = (CTRunGetAttributes(run) as NSDictionary)[kCTFontAttributeName] as! CTFont; var glyphs = [CGGlyph](repeating: 0, count: n), at = [CGPoint](repeating: .zero, count: n)
            CTRunGetGlyphs(run, CFRange(), &glyphs); CTRunGetPositions(run, CFRange(), &at)
            if CTFontGetSymbolicTraits(font).contains(.traitColorGlyphs) { c.textMatrix = .identity; c.textPosition = .zero; CTLineDraw(l, c); return }      // emoji are pictures, not outlines
            for (g, p) in zip(glyphs, at) { if let o = CTFontCreatePathForGlyph(font, g, nil) { shapes.addPath(o, transform: CGAffineTransform(translationX: p.x, y: p.y)) } }
        }
        c.addPath(shapes); c.fillPath()
    }
    /// Breaks between words, and inside one only if it is too long for a whole row.
    static func rows(_ words: String, _ most: Double, _ wide: (String) -> Double) -> [String] {
        var out: [String] = [], row = ""
        for w in words.split(separator: " ").map(String.init) {
            if !row.isEmpty, wide(row + " " + w) <= most { row += " " + w; continue }
            if !row.isEmpty { out.append(row) }; row = ""
            for c in w { if !row.isEmpty, w.count > 12, wide(row + String(c)) > most { out.append(row); row = "" }; row.append(c) }
        }
        return row.isEmpty ? out : out + [row]
    }
}
