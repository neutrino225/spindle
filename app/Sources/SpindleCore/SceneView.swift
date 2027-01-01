import AppKit
import QuartzCore
import simd

/// The picture on one display. Everything is a still except the label,
/// which macOS turns by itself; this class does no work between changes.
@MainActor public final class SceneView: NSView {
    let scene = CALayer(), now = CALayer(), pile = CALayer(), display = CALayer(), arm = CALayer(), labelPlane = CALayer(), label = CALayer(), fixed = CALayer()
    /// The misted glass, if the room has any; the spot lit or wiped all over; and the words that decide how much of it shows.
    let mist = CALayer(), lit = CALayer(), words = CALayer()
    /// The end of the display with every dot lit, and the small picture that says which of them show.
    let glow = CALayer(), dots = CALayer()
    /// The note on the sleeve, and the older ones under it. Empty unless someone sent one.
    let under = CALayer(), note = CALayer()
    private let assets: SceneAssets
    private var playing = false, armPath = [0], armStart = 0.0
    private(set) var spin = Spin.still

    public init(assets: SceneAssets) throws {
        self.assets = assets
        super.init(frame: .zero)
        layer = CALayer(); wantsLayer = true
        layer!.backgroundColor = .black; layer!.masksToBounds = true; layer!.addSublayer(scene)
        scene.anchorPoint = .zero; scene.bounds = CGRect(origin: .zero, size: assets.size); scene.contents = try assets.image("base.png"); scene.isOpaque = true
        let covers = [(now, Slot.now), (pile, .pile), (display, .display)].filter { assets.has($0.1) }
        for (l, r) in covers.map({ ($0.0, $0.1.rawValue) }) + [(arm, "arm"), (fixed, "label")] { l.frame = assets.rect(r) }
        for l in [now, pile, display] { l.isOpaque = true }
        arm.contents = try armFrame(0); fixed.contents = try assets.image("label_fixed.png")
        labelPlane.anchorPoint = .zero; labelPlane.bounds = CGRect(x: 0, y: 0, width: 256, height: 256)
        labelPlane.transform = CATransform3DConcat(CATransform3DMakeScale(1 / 256, 1 / 256, 1), CATransform3D(Homography(quad: assets.quad("label"))))
        label.frame = labelPlane.bounds; labelPlane.addSublayer(label)
        for l in covers.map(\.0) + [under, note, glow, mist, lit, arm, labelPlane, fixed] { scene.addSublayer(l) }
        if assets.has(.display) {
            let all = Homography(quad: assets.quad("display")), r = assets.rect("display"), mask = CALayer(), n = Double(SongDisplay.columns), x0 = Double(SongDisplay.bars) / n, x1 = Double(SongDisplay.bars + Levels.width) / n
            let corners = [(x0, 0.0), (x1, 0), (x1, 1), (x0, 1)].map { c in let p = all.m * SIMD3(c.0, c.1, 1); return SIMD2(p.x / p.z, p.y / p.z) }
            let xs = corners.map(\.x), ys = corners.map(\.y), box = CGRect(x: xs.min()!, y: ys.min()!, width: xs.max()! - xs.min()!, height: ys.max()! - ys.min()!).insetBy(dx: -1, dy: -1).integral.intersection(r)
            glow.frame = box; glow.isHidden = true; mask.frame = glow.bounds; mask.addSublayer(dots); glow.mask = mask
            dots.anchorPoint = .zero; dots.bounds = CGRect(x: 0, y: 0, width: Levels.width, height: Levels.height); dots.magnificationFilter = .nearest
            dots.transform = CATransform3DConcat(CATransform3DMakeScale(1 / Double(Levels.width), 1 / Double(Levels.height), 1), CATransform3D(Homography(quad: corners.map { $0 - SIMD2(box.minX, box.minY) })))
        }
        if let p = assets.lyrics {
            let r = assets.rect("lyrics"), page = CGRect(x: 0, y: 0, width: p.page[0], height: p.page[1]), shape = CALayer()
            for l in [mist, lit] { l.frame = r; l.opacity = 0 }
            shape.frame = lit.bounds; shape.addSublayer(words); lit.mask = shape
            words.anchorPoint = .zero; words.bounds = page
            words.transform = CATransform3DConcat(CATransform3DMakeScale(1 / page.width, 1 / page.height, 1), CATransform3D(Homography(quad: assets.quad("lyrics").map { $0 - SIMD2(r.minX, r.minY) })))
        }
    }
    required init?(coder: NSCoder) { fatalError("not used") }

    public override func layout() {
        super.layout()
        let k = max(bounds.width / assets.size.width, bounds.height / assets.size.height)   // fill the display
        still { scene.setAffineTransform(CGAffineTransform(scaleX: k, y: k))
            scene.position = CGPoint(x: (bounds.width - assets.size.width * k) / 2, y: (bounds.height - assets.size.height * k) / 2) }
    }

    /// Leaves whatever is nil as it was.
    public func show(now n: CGImage? = nil, label l: CGImage? = nil, pile p: CGImage? = nil, display d: CGImage? = nil, animated: Bool) {
        for (layer, image) in [(now, n), (label, l), (pile, p), (display, d)] { if let image { set(layer, image, fade: animated) } }
    }

    /// Puts a note on the sleeve, in place of any other. Nil takes it off. With more than one picture it is seen landing, and macOS plays them by itself.
    public func note(_ p: NotePictures?, animated: Bool) {
        guard let p, let last = p.top.last, let page = assets.note else {
            for l in [under, note] { fade(l, to: 0, over: animated ? 0.6 : 0) { if l.opacity == 0 { l.contents = nil; l.removeAllAnimations() } } }; return
        }
        let r = CGRect(x: page.rect[0], y: page.rect[1], width: page.rect[2], height: page.rect[3]), was = note.opacity > 0
        still { for l in [under, note] { l.frame = r; l.opacity = 1; l.removeAllAnimations() }; under.contents = p.under; note.contents = last }
        guard animated else { return }
        if p.top.count > 1 {
            let a = CAKeyframeAnimation(keyPath: "contents"); a.values = p.top; a.calculationMode = .discrete; a.duration = Double(p.top.count) / page.fps; note.add(a, forKey: "landing")
        } else if !was { for l in [under, note] { let a = CABasicAnimation(keyPath: "opacity"); a.fromValue = 0; a.duration = 0.6; l.add(a, forKey: "opacity") } }
    }
    /// Where the note is, in this view, and its shape there.
    public var notePlace: (rect: CGRect, shape: CGPath)? {
        guard let p = assets.note else { return nil }
        let r = scene.convert(CGRect(x: p.rect[0], y: p.rect[1], width: p.rect[2], height: p.rect[3]), to: layer); var k = CGAffineTransform(scaleX: r.width / p.size.width, y: r.height / p.size.height)
        return p.outline.copy(using: &k).map { (r, $0) }
    }
    /// Draws a note for this room, off the main thread.
    public func drawNote(_ r: Record, older: Int, landing: Bool) async -> NotePictures? { let a = assets; return await Task.detached(priority: .userInitiated) { NoteArt.draw(r.words, from: r.from, older: older, landing: landing, a) }.value }

    public var hasDisplay: Bool { assets.has(.display) }
    public var isReadyForBars: Bool { glow.contents != nil }
    /// The display lit all over, from the compositor. Nil puts the bars away.
    public func light(_ whole: CGImage?) {
        let r = assets.has(.display) ? assets.rect("display") : .zero, b = glow.frame
        still { glow.contents = whole?.cropping(to: CGRect(x: b.minX - r.minX, y: r.maxY - b.maxY, width: b.width, height: b.height)); if whole == nil { glow.isHidden = true; dots.contents = nil } }
    }
    /// Which dots of the bars are lit, top row first. Nothing else is drawn again.
    public func bars(_ on: [Bool]) {
        guard glow.contents != nil, on.count == Levels.width * Levels.height else { return }
        let any = on.contains(true), b = Data(on.flatMap { [0, 0, 0, $0 ? 255 : 0] as [UInt8] })
        let i = !any ? nil : CGDataProvider(data: b as CFData).flatMap { CGImage(width: Levels.width, height: Levels.height, bitsPerComponent: 8, bitsPerPixel: 32, bytesPerRow: Levels.width * 4, space: CGColorSpace(name: CGColorSpace.sRGB)!,
            bitmapInfo: .init(rawValue: CGImageAlphaInfo.premultipliedLast.rawValue), provider: $0, decode: nil, shouldInterpolate: false, intent: .defaultIntent) }
        still { dots.contents = i; glow.isHidden = !any }
    }

    public var hasLyrics: Bool { assets.lyrics != nil }
    /// Shows one line of a song. Empty leaves the place ready but bare, and nil puts it away. The scene is not lit again: only the shape of the letters changes.
    public func lyrics(_ text: String?, animated: Bool) {
        guard let p = assets.lyrics else { return }
        let line = text.flatMap { $0.isEmpty ? nil : LyricsArt.draw($0, on: p, in: room(p), scale: min(1, assets.rect("lyrics").width / p.page[0])) }
        if text != nil, lit.contents == nil { lit.contents = try? assets.image("lyrics_on.png"); if p.ink == .finger { mist.contents = try? assets.image("lyrics_fog.png") } }
        if let line { set(words, line, fade: animated && lit.opacity > 0, over: 0.35) }
        fade(lit, to: line == nil ? 0 : 1, over: animated ? 0.35 : 0)
        fade(mist, to: text == nil ? 0 : 1, over: animated ? 1.2 : 0) { [weak self] in if let self, mist.opacity == 0, lit.opacity == 0 { mist.contents = nil; lit.contents = nil; words.contents = nil } }
    }

    /// Widgets and the like that lie over the desktop, in this view. The words keep clear of them.
    public var inTheWay: [CGRect] = []
    private func room(_ p: LyricsPage) -> CGRect {
        let place = assets.rect("lyrics"), flat = Homography(quad: assets.quad("lyrics")).m.inverse
        return p.room(avoiding: inTheWay.compactMap { thing in
            let r = scene.convert(thing, from: layer).intersection(place); guard !r.isEmpty else { return nil }
            let c = [(r.minX, r.minY), (r.maxX, r.minY), (r.maxX, r.maxY), (r.minX, r.maxY)].map { flat * SIMD3($0.0, $0.1, 1) }
            let x = c.map { $0.x / $0.z * p.page[0] }, y = c.map { $0.y / $0.z * p.page[1] / p.stretch }
            return CGRect(x: x.min()!, y: y.min()!, width: x.max()! - x.min()!, height: y.max()! - y.min()!)
        })
    }

    /// `moving` turns the record; `playing` puts the arm on it. They differ in Low Power Mode, for example.
    public func update(playing on: Bool, moving: Bool, animated: Bool, at time: Double? = nil) {
        var frames: [CGImage] = [], path: [Int] = []
        if on != playing {          // read the pictures before touching the layers, because it takes a moment
            let here = armIndex(at: time ?? CACurrentMediaTime()), end = on ? 11 : 0
            path = animated ? Array(stride(from: here, through: end, by: on ? 1 : -1)) : [end]
            frames = path.compactMap { try? armFrame($0) }; if animated { frames = frames.map(Self.decoded) }
        }
        let t = time ?? CACurrentMediaTime()
        still {                     // one transaction, so the end position is never shown before the move
            if on != playing {
                playing = on; armPath = path; armStart = t; arm.removeAnimation(forKey: "arm")
                if frames.count > 1 {
                    let a = CAKeyframeAnimation(keyPath: "contents"); a.values = frames; a.calculationMode = .discrete; a.duration = Double(frames.count) * Self.armStep
                    a.beginTime = arm.convertTime(t, from: nil); a.fillMode = .backwards; arm.add(a, forKey: "arm")
                }
                if let last = frames.last { arm.contents = last }
            }
            let target = moving ? Spin.full : 0
            if spin.to != target { turn(spin.changing(to: target, at: t, fullRamp: !animated ? 0 : moving ? 1.2 : 1.6), at: t) }
        }
    }

    /// Where the arm's pictures are, in this view.
    public var armPlace: CGRect { scene.convert(assets.rect("arm"), to: layer) }
    /// How long the arm takes to reach the record.
    public static let landing = 12 * armStep

    /// Which picture of the arm is showing, so a quick pause turns it back from there.
    private func armIndex(at t: Double) -> Int { armPath[min(armPath.count - 1, max(0, Int((t - armStart) / Self.armStep + 1e-6)))] }
    private static let armStep = 0.075
    /// Read from disk when the arm moves, and let go again afterwards.
    private func armFrame(_ i: Int) throws -> CGImage { try assets.image(String(format: "arm_%02d.png", i)) }
    /// Unpacked now rather than while the move is already running.
    private static func decoded(_ i: CGImage) -> CGImage {
        guard let c = CGContext(data: nil, width: i.width, height: i.height, bitsPerComponent: 8, bytesPerRow: 0, space: i.colorSpace ?? CGColorSpace(name: CGColorSpace.sRGB)!,
                                bitmapInfo: CGImageAlphaInfo.premultipliedFirst.rawValue | CGBitmapInfo.byteOrder32Little.rawValue) else { return i }
        c.draw(i, in: CGRect(x: 0, y: 0, width: i.width, height: i.height)); return c.makeImage() ?? i
    }

    private func turn(_ s: Spin, at t: Double) {
        spin = s
        label.removeAnimation(forKey: "ramp"); label.removeAnimation(forKey: "spin")
        let end = s.angle(at: t + s.ramp), start = label.convertTime(t, from: nil)
        if s.ramp > 0 {
            let a = CABasicAnimation(keyPath: "transform.rotation.z"), d = end - s.angle
            a.fromValue = s.angle; a.toValue = end; a.duration = s.ramp; a.beginTime = start; a.fillMode = .backwards
            if d != 0 { a.timingFunction = CAMediaTimingFunction(controlPoints: 1 / 3, Float(s.from * s.ramp / (3 * d)), 2 / 3, Float(1 - s.to * s.ramp / (3 * d))) }
            cap(a); label.add(a, forKey: "ramp")
        }
        if s.to != 0 {
            let a = CABasicAnimation(keyPath: "transform.rotation.z")
            a.fromValue = end; a.byValue = -2 * Double.pi; a.duration = 1.8; a.repeatCount = .infinity; a.beginTime = start + s.ramp
            cap(a); label.add(a, forKey: "spin")
        }
        still { label.setValue(end, forKeyPath: "transform.rotation.z") }
    }
    private func cap(_ a: CAAnimation) { a.preferredFrameRateRange = CAFrameRateRange(minimum: 24, maximum: 30, preferred: 30) }

    private func set(_ l: CALayer, _ i: CGImage, fade: Bool, over: Double = 0.6) {
        if fade, let old = l.contents {
            let a = CABasicAnimation(keyPath: "contents"); a.fromValue = old; a.toValue = i; a.duration = over; l.add(a, forKey: "fade")
        }
        still { l.contents = i }
    }
    private func fade(_ l: CALayer, to v: Float, over: Double, then: (@MainActor () -> Void)? = nil) {
        CATransaction.begin(); CATransaction.setDisableActions(true); if let then { CATransaction.setCompletionBlock { MainActor.assumeIsolated(then) } }
        if v != l.opacity, over > 0 { let a = CABasicAnimation(keyPath: "opacity"); a.fromValue = l.opacity; a.toValue = v; a.duration = over; l.add(a, forKey: "opacity") }
        l.opacity = v; CATransaction.commit()
    }
    private func still(_ body: () -> Void) { CATransaction.begin(); CATransaction.setDisableActions(true); body(); CATransaction.commit() }
}

extension CATransform3D {
    init(_ h: Homography) {
        let (a, b, c) = h.m.columns
        self.init(m11: a.x, m12: a.y, m13: 0, m14: a.z, m21: b.x, m22: b.y, m23: 0, m24: b.z, m31: 0, m32: 0, m33: 1, m34: 0, m41: c.x, m42: c.y, m43: 0, m44: c.z)
    }
}
