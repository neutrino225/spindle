import Accelerate
import CoreText
import Foundation

/// Where a room keeps its lyrics, and what they are made of. Measured in points of a flat page that the scene lays on the wall, desk or window.
public struct LyricsPage: Decodable, Equatable, Sendable {
    enum Ink: String, Decodable { case finger, light }
    let page: [Double], stretch: Double, ink: Ink
    /// x, y, width and height for the words, origin bottom left; and the size of the largest letters.
    let area: [Double], letters: Double
    /// Another place, for when something on the desktop covers part of the first.
    let spare: [Double]?

    /// The clearest place for the words, given what is in the way (in points of the page).
    func room(avoiding things: [CGRect]) -> CGRect {
        func rect(_ a: [Double]) -> CGRect { CGRect(x: a[0], y: a[1], width: a[2], height: a[3]) }
        func size(_ r: CGRect) -> Double { r.width * r.height }
        let first = rect(area), gap = 40.0
        guard things.contains(where: { $0.intersects(first) }) else { return first }
        let left = ([area] + (spare.map { [$0] } ?? [])).map { a in
            things.reduce(rect(a)) { r, thing in
                let t = thing.insetBy(dx: -gap, dy: -gap); guard t.intersects(r) else { return r }
                return [CGRect(x: r.minX, y: r.minY, width: t.minX - r.minX, height: r.height), CGRect(x: t.maxX, y: r.minY, width: r.maxX - t.maxX, height: r.height),
                        CGRect(x: r.minX, y: r.minY, width: r.width, height: t.minY - r.minY), CGRect(x: r.minX, y: t.maxY, width: r.width, height: r.maxY - t.maxY)]
                    .filter { $0.size.width > 0 && $0.size.height > 0 }.max { size($0) < size($1) } ?? .zero       // `size` keeps its sign; `width` does not
            }
        }
        let best = left.max { size($0) < size($1) }!
        return best.width >= letters * 3 && best.height * stretch >= letters ? best : first     // covered all over: stay put
    }
}

/// Draws one line of a song as a mask: solid where the light falls, or where a finger wiped the glass.
enum LyricsArt {
    /// `scale` is pixels for each point of the page. There is no use in more than the display will show.
    static func draw(_ words: String, on p: LyricsPage, in area: CGRect, scale: Double = 1) -> CGImage? {
        let w = Int((p.page[0] * scale).rounded()), h = Int((p.page[1] * scale).rounded()), finger = p.ink == .finger
        let (rows, size) = fit(words, p, area.size), lead = size * leading(p.ink)
        guard !rows.isEmpty, let c = CGContext(data: nil, width: w, height: h, bitsPerComponent: 8, bytesPerRow: w, space: CGColorSpaceCreateDeviceGray(), bitmapInfo: CGImageAlphaInfo.alphaOnly.rawValue) else { return nil }
        c.scaleBy(x: scale, y: scale)
        c.saveGState(); c.scaleBy(x: 1, y: p.stretch)       // letters lying on a desk are drawn tall, or they would look squashed
        let k = size / p.letters; var y = area.midY + lead * Double(rows.count) / 2 - size * 0.98
        for (n, row) in rows.enumerated() {
            let wide = (CTLineGetTypographicBounds(row, nil, nil, nil) - CTLineGetTrailingWhitespaceWidth(row)) * k
            var x = area.midX - wide / 2
            if finger { x += min([0, 38, 12][n % 3], max(0, area.maxX - x - wide)) }    // nobody writes quite straight on a window
            c.saveGState(); c.textMatrix = .identity; c.translateBy(x: x, y: y); if finger { c.rotate(by: [0.022, 0.012, 0.02][n % 3]) }
            c.scaleBy(x: k, y: k); c.textPosition = .zero; CTLineDraw(row, c); c.restoreGState(); y -= lead
        }
        c.restoreGState()
        if finger { thicken(c, w, h, by: p.letters * 0.04 * scale); drip(c, p, scale, words) }
        soften(c, w, h, by: (finger ? 7 : 11) * scale, glow: finger ? 0 : 79 * scale)
        return c.makeImage()
    }
    private static func leading(_ i: LyricsPage.Ink) -> Double { i == .finger ? 1.08 : 1.15 }

    /// The largest letters that fit, broken into rows of even length. The rows are set at the page's own letter size, to be drawn at `size`.
    static func fit(_ words: String, _ p: LyricsPage, _ room: CGSize) -> (rows: [CTLine], size: Double) {
        let name = p.ink == .finger ? "Bradley Hand" : p.stretch > 1 ? "Avenir Next Demi Bold" : "Avenir Next Medium", text = Array(words.utf16)
        guard !text.isEmpty else { return ([], 0) }
        let setter = CTTypesetterCreateWithAttributedString(NSAttributedString(string: words, attributes: [.init(kCTFontAttributeName as String): CTFontCreateWithName(name as CFString, p.letters, nil)]))
        func breaks(_ width: Double) -> (rows: [CFRange], whole: Bool) {
            var out: [CFRange] = [], i = 0, whole = true
            while i < text.count {
                let n = max(1, CTTypesetterSuggestLineBreak(setter, i, width)); out.append(CFRange(location: i, length: n)); i += n
                if i < text.count, let a = UnicodeScalar(text[i - 1]), let b = UnicodeScalar(text[i]), a.isASCII, b.isASCII, a.properties.isAlphabetic, b.properties.isAlphabetic { whole = false }    // a word was cut in two
            }
            return (out, whole)
        }
        var size = p.letters
        while true {
            var width = room.width * p.letters / size, best = breaks(width); let most = max(1, Int(room.height / (size * leading(p.ink))))
            guard best.whole && best.rows.count <= most || size <= p.letters * 0.5 else { size *= 0.92; continue }
            while best.whole, best.rows.count > 1, best.rows.count <= most {       // no single word left over at the end
                width *= 0.94; let e = breaks(width); guard e.whole, e.rows.count == best.rows.count else { break }; best = e
            }
            return (best.rows.prefix(most).map { CTTypesetterCreateLine(setter, $0) }, size)
        }
    }

    /// A few drops run down from the letters. The same line always drips the same way.
    private static func drip(_ c: CGContext, _ p: LyricsPage, _ scale: Double, _ words: String) {
        let b = c.data!.assumingMemoryBound(to: UInt8.self), row = c.bytesPerRow
        var seed = words.utf8.reduce(UInt64(5381)) { $0 &* 33 &+ UInt64($1) } | 1, drops: [(x: Double, y: Double, long: Double, r: Double)] = []
        func roll(_ a: Double, _ z: Double) -> Double { seed ^= seed << 13; seed ^= seed >> 7; seed ^= seed << 17; return a + (z - a) * Double(seed % 10007) / 10007 }
        for _ in 0..<3000 where drops.count < 6 {
            let x = roll(20, p.page[0] - 20), y = roll(4, p.page[1] - 4)
            if b[Int((p.page[1] - y) * scale) * row + Int(x * scale)] > 200 { drops.append((x, y, roll(50, 190), roll(2.2, 3.6))) }
        }
        c.setStrokeColor(CGColor(gray: 1, alpha: 0.9)); c.setFillColor(CGColor(gray: 1, alpha: 0.9)); c.setLineCap(.round)
        for d in drops {
            func at(_ s: Double) -> CGPoint { CGPoint(x: d.x + 1.5 * sin((d.y - s) / 23), y: d.y - s) }
            c.addLines(between: stride(from: 0, through: d.long, by: 10).map(at)); c.setLineWidth(d.r * 2); c.strokePath()
            let e = at(d.long), r = d.r * 1.7; c.fillEllipse(in: CGRect(x: e.x - r, y: e.y - r, width: 2 * r, height: 2 * r))
        }
    }

    /// As wide as a fingertip. Much quicker than drawing an outline round every letter.
    private static func thicken(_ c: CGContext, _ w: Int, _ h: Int, by wide: Double) {
        let k = vImagePixelCount(wide.rounded()) | 1, row = c.bytesPerRow, sharp = [UInt8](UnsafeRawBufferPointer(start: c.data!, count: row * h))
        sharp.withUnsafeBytes { s in
            var from = vImage_Buffer(data: UnsafeMutableRawPointer(mutating: s.baseAddress!), height: vImagePixelCount(h), width: vImagePixelCount(w), rowBytes: row)
            var to = vImage_Buffer(data: c.data!, height: from.height, width: from.width, rowBytes: row)
            vImageMax_Planar8(&from, &to, nil, 0, 0, k, k, vImage_Flags(kvImageNoFlags))
        }
    }

    /// Takes the hard edge off, and adds a faint wide glow. Both are widths in pixels.
    private static func soften(_ c: CGContext, _ w: Int, _ h: Int, by near: Double, glow far: Double) {
        let row = c.bytesPerRow, n = row * h, p = c.data!.assumingMemoryBound(to: UInt8.self)
        func blurred(_ wide: Double) -> [UInt8] {
            let k = UInt32(max(3, wide.rounded())) | 1
            return [UInt8](unsafeUninitializedCapacity: n) { o, count in
                var from = vImage_Buffer(data: p, height: vImagePixelCount(h), width: vImagePixelCount(w), rowBytes: row), to = vImage_Buffer(data: o.baseAddress, height: from.height, width: from.width, rowBytes: row)
                vImageTentConvolve_Planar8(&from, &to, nil, 0, 0, k, k, 0, vImage_Flags(kvImageEdgeExtend)); count = n
            }
        }
        let a = blurred(near), g = far > 0 ? blurred(far) : []
        a.withUnsafeBufferPointer { a in g.withUnsafeBufferPointer { g in
            if g.isEmpty { p.update(from: a.baseAddress!, count: n) } else { for i in 0..<n { p[i] = UInt8(min(255, UInt16(a[i]) + (UInt16(g[i]) &* 56) >> 8)) } }
        } }
    }
}
