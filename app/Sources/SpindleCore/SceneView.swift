import AppKit
import QuartzCore

/// The picture on one display. Everything is a still except the label,
/// which macOS turns by itself; this class does no work between changes.
@MainActor public final class SceneView: NSView {
    let scene = CALayer(), now = CALayer(), pile = CALayer(), display = CALayer(), arm = CALayer(), labelPlane = CALayer(), label = CALayer(), fixed = CALayer()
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
        for l in covers.map(\.0) + [arm, labelPlane, fixed] { scene.addSublayer(l) }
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

    private func set(_ l: CALayer, _ i: CGImage, fade: Bool) {
        if fade, let old = l.contents {
            let a = CABasicAnimation(keyPath: "contents"); a.fromValue = old; a.toValue = i; a.duration = 0.6; l.add(a, forKey: "fade")
        }
        still { l.contents = i }
    }
    private func still(_ body: () -> Void) { CATransaction.begin(); CATransaction.setDisableActions(true); body(); CATransaction.commit() }
}

extension CATransform3D {
    init(_ h: Homography) {
        let (a, b, c) = h.m.columns
        self.init(m11: a.x, m12: a.y, m13: 0, m14: a.z, m21: b.x, m22: b.y, m23: 0, m24: b.z, m31: 0, m32: 0, m33: 1, m34: 0, m41: c.x, m42: c.y, m43: 0, m44: c.z)
    }
}
