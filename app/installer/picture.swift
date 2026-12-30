// Draws the pictures for the installer window.  picture.swift sleeve OUT.png  |  picture.swift window ROOM.png OUT.png light|dark
import AppKit
let args = CommandLine.arguments, rgb = CGColorSpace(name: CGColorSpace.sRGB)!
func hex(_ v: Int, _ a: Double = 1) -> CGColor { CGColor(srgbRed: Double(v >> 16 & 255) / 255, green: Double(v >> 8 & 255) / 255, blue: Double(v & 255) / 255, alpha: a) }
func canvas(_ w: Int, _ h: Int) -> CGContext { CGContext(data: nil, width: w, height: h, bitsPerComponent: 8, bytesPerRow: 0, space: rgb, bitmapInfo: CGImageAlphaInfo.noneSkipLast.rawValue)! }
func save(_ c: CGContext, _ path: String, dpi: Double = 72) {
    let o = CGImageDestinationCreateWithURL(URL(fileURLWithPath: path) as CFURL, "public.png" as CFString, 1, nil)!
    CGImageDestinationAddImage(o, c.makeImage()!, [kCGImagePropertyDPIWidth: dpi, kCGImagePropertyDPIHeight: dpi] as CFDictionary); precondition(CGImageDestinationFinalize(o))
}
/// Spindle's own record sleeve: the glow from the website, with a record rising out of it.
func sleeve(_ out: String) {
    let n = 1024.0, c = canvas(1024, 1024), glow = [0xed7a64, 0xd8604c, 0xb04f3d, 0x7f372b, 0x4f2018, 0x1f0e0b, 0x0b0505].map { hex($0) }
    c.drawLinearGradient(CGGradient(colorsSpace: rgb, colors: glow as CFArray, locations: [0, 0.09, 0.19, 0.30, 0.43, 0.57, 0.76])!, start: .zero, end: CGPoint(x: 0, y: n), options: .drawsAfterEndLocation)
    func box(_ r: Double) -> CGRect { CGRect(x: n / 2 - r, y: n / 2 - r, width: 2 * r, height: 2 * r) }
    func disc(_ r: Double, _ k: CGColor) { c.setFillColor(k); c.fillEllipse(in: box(r)) }
    disc(336, hex(0x0b0505)); c.setStrokeColor(hex(0xf8ebe3, 0.16)); c.setLineWidth(3); for r in [300.0, 262, 224, 186] { c.strokeEllipse(in: box(r)) }
    disc(124, hex(0xed7a64)); disc(18, hex(0xf8ebe3)); save(c, out)
}
/// 720 by 560 points at double size. image.py puts the two icons at (190, 432) and (530, 432).
func window(_ room: String, _ out: String, dark: Bool) {
    let w = 720.0, h = 560.0, high = 380.0, c = canvas(1440, 1120), back = dark ? 0x0b0505 : 0xf8ebe3, ink = dark ? 0xf8ebe3 : 0x1f0e0b, soft = dark ? 0xcdaea2 : 0x7f372b
    c.scaleBy(x: 2, y: 2); c.interpolationQuality = .high; c.setFillColor(hex(back)); c.fill(CGRect(x: 0, y: 0, width: w, height: h))
    let img = CGImageSourceCreateImageAtIndex(CGImageSourceCreateWithURL(URL(fileURLWithPath: room) as CFURL, nil)!, 0, nil)!
    let k = 0.80, iw = Double(img.width), cw = iw * k, ch = cw * high / w, x = dark ? iw * 0.06 : iw * 0.10, y = Double(img.height) * 0.93 - ch   // the player low in the picture
    c.draw(img.cropping(to: CGRect(x: x, y: y, width: cw, height: ch))!, in: CGRect(x: 0, y: h - high, width: w, height: high))
    let steps = (0...16).map { Double($0) / 16 }, fade = steps.map { hex(back, 1 - $0 * $0 * (3 - 2 * $0)) }
    c.drawLinearGradient(CGGradient(colorsSpace: rgb, colors: fade as CFArray, locations: steps.map { CGFloat($0) })!, start: CGPoint(x: 0, y: h - high), end: CGPoint(x: 0, y: h - high + 110), options: [])
    // the arrow between the icons
    let ay = h - 432.0; c.setStrokeColor(hex(dark ? 0xed7a64 : 0x7f372b)); c.setLineWidth(3); c.setLineCap(.round); c.setLineJoin(.round)
    c.move(to: CGPoint(x: 296, y: ay)); c.addLine(to: CGPoint(x: 424, y: ay)); c.move(to: CGPoint(x: 411, y: ay + 13)); c.addLine(to: CGPoint(x: 424, y: ay)); c.addLine(to: CGPoint(x: 411, y: ay - 13)); c.strokePath()
    NSGraphicsContext.current = NSGraphicsContext(cgContext: c, flipped: false)
    func text(_ s: String, _ font: NSFont, _ color: Int, top: Double) {
        let t = NSAttributedString(string: s, attributes: [.font: font, .foregroundColor: NSColor(cgColor: hex(color))!]), z = t.size(); t.draw(at: NSPoint(x: (w - z.width) / 2, y: h - top - z.height))
    }
    text("Drag to install", NSFont(name: "Futura-Medium", size: 17)!, ink, top: 384)
    text("First time? Open Spindle, then allow it in System Settings > Privacy & Security.", .systemFont(ofSize: 12.5), soft, top: 524)
    save(c, out, dpi: 144)
}
switch args.dropFirst().first {
case "sleeve": sleeve(args[2])
case "window": window(args[2], args[3], dark: args[4] == "dark")
default: fatalError("sleeve or window")
}
