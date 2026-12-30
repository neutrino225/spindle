import AppKit
import CoreText

/// The words on the turntable's front display, drawn as brightness only; the scene gives them their amber glow.
public enum SongDisplay {
    static let columns = 178, rows = 13, letters = 29
    private static let dot = 14
    /// Width over height, the same as the window in the Blender scenes.
    public static let aspect = Double(columns) / Double(rows)

    /// Title first. The artist is cut short, or left out, before the title is.
    static func words(_ track: Track?) -> String {
        func tidy(_ s: String) -> String { s.uppercased().split(whereSeparator: \.isWhitespace).joined(separator: " ") }
        func cut(_ s: String, _ n: Int) -> String { s.count <= n ? s : String(s.prefix(n - 1)).trimmingCharacters(in: .whitespaces) + "…" }
        guard let track else { return "" }
        let title = cut(tidy(track.title), letters), artist = tidy(track.artist), room = letters - title.count - 3
        return artist.isEmpty || title.isEmpty || room < min(5, artist.count) ? title : "\(title) - \(cut(artist, room))"
    }

    public static func draw(_ track: Track?) -> CGImage {
        let font = CTFontCreateWithName("Monaco" as CFString, 9, nil)
        let s = words(track), chars = Array(s.utf16); var glyphs = [CGGlyph](repeating: 0, count: chars.count)
        let inDots = chars.isEmpty || CTFontGetGlyphsForCharacters(font, chars, &glyphs, chars.count)
        let grid = context(columns, rows), out = context(columns * dot, rows * dot)
        if inDots {
            grid.setShouldAntialias(false)
            CTLineDraw(line(s, font), at(grid, CGFloat(max(1, min(5, (columns - chars.count * 6) / 2))), 3))
        }
        let b = grid.data!.assumingMemoryBound(to: UInt8.self)
        for y in 0..<rows { for x in 0..<columns {   // unlit dots still show faintly, as on a real one
            let v: CGFloat = b[(rows - 1 - y) * grid.bytesPerRow + x * 4] > 100 ? 1 : 0.235
            out.setFillColor(CGColor(srgbRed: v, green: v, blue: v, alpha: 1)); out.fill(CGRect(x: x * dot + 1, y: y * dot + 1, width: dot - 2, height: dot - 2))
        } }
        if !inDots {   // scripts too fine for thirteen rows of dots are shown as smooth letters
            let f = CTFontCreateUIFontForLanguage(.emphasizedSystem, 118, nil)!, room = Double((columns - 10) * dot)
            var l = line(s, f)
            if CTLineGetTypographicBounds(l, nil, nil, nil) > room { l = CTLineCreateTruncatedLine(l, room, .end, line("…", f)) ?? l }
            CTLineDraw(l, at(out, CGFloat(5 * dot), 48))
        }
        return out.makeImage()!
    }
    private static func at(_ c: CGContext, _ x: CGFloat, _ y: CGFloat) -> CGContext { c.textPosition = CGPoint(x: x, y: y); return c }
    private static func line(_ s: String, _ f: CTFont) -> CTLine {
        CTLineCreateWithAttributedString(NSAttributedString(string: s, attributes: [.init(kCTFontAttributeName as String): f, .init(kCTForegroundColorAttributeName as String): CGColor(srgbRed: 1, green: 1, blue: 1, alpha: 1)]))
    }
    private static func context(_ w: Int, _ h: Int) -> CGContext {
        let c = CGContext(data: nil, width: w, height: h, bitsPerComponent: 8, bytesPerRow: w * 4, space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
        c.setFillColor(CGColor(srgbRed: 0, green: 0, blue: 0, alpha: 1)); c.fill(CGRect(x: 0, y: 0, width: w, height: h)); return c
    }
}
