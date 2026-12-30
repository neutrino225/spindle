import AppKit

/// The song at the top of the menu.
@MainActor public final class SongView: NSView {
    private let cover: CGImage?
    public init(track: Track?, cover: CGImage?, width: CGFloat) {
        self.cover = track == nil ? nil : cover
        super.init(frame: NSRect(x: 0, y: 0, width: width, height: 60))
        let title = track.map { $0.title.isEmpty ? $0.album : $0.title } ?? "Nothing playing", artist = track?.artist ?? "Try Spotify or Apple Music"
        for (text, font, color, y) in [(title, NSFont.systemFont(ofSize: 13, weight: .semibold), NSColor.labelColor, 31.0), (artist, .systemFont(ofSize: 11), .secondaryLabelColor, 14)] where !text.isEmpty {
            let l = NSTextField(labelWithString: text); l.font = font; l.textColor = color; l.lineBreakMode = .byTruncatingTail
            l.frame = NSRect(x: 70, y: artist.isEmpty ? 22 : y, width: width - 84, height: 17); addSubview(l)
        }
    }
    required init?(coder: NSCoder) { fatalError("not used") }
    public override func draw(_: NSRect) {
        let box = NSRect(x: 14, y: 8, width: 44, height: 44), shape = NSBezierPath(roundedRect: box, xRadius: 6, yRadius: 6)
        NSColor.quaternaryLabelColor.setFill(); shape.fill()
        if let cover { fill(cover, in: box, shape) }
        else {      // a plain record
            func ring(_ r: CGFloat) -> NSBezierPath { NSBezierPath(ovalIn: NSRect(x: box.midX - r, y: box.midY - r, width: 2 * r, height: 2 * r)) }
            NSColor.tertiaryLabelColor.set(); let o = ring(13); o.lineWidth = 1.5; o.stroke(); ring(4).fill()
        }
    }
}

/// The rooms, side by side. Choosing one leaves the menu open, so you can see it on the desktop and try another.
@MainActor public final class RoomsView: NSView {
    private let rooms: [RoomButton]
    public init(scenes: [SceneChoice], current: SceneChoice?, width: CGFloat, choose: @escaping (SceneChoice) -> Void) {
        let gap = 5.0, side = 11.0, across = CGFloat(min(3, max(1, scenes.count))), w = ((width - 2 * side - gap * (across - 1)) / across).rounded(.down)
        let high = (w * 9 / 14).rounded() + 24, rows = CGFloat((scenes.count + 2) / 3)
        rooms = scenes.map { RoomButton(scene: $0) }
        super.init(frame: NSRect(x: 0, y: 0, width: width, height: rows * high + (rows - 1) * gap + 14))
        for (n, r) in rooms.enumerated() {
            r.frame = NSRect(x: side + CGFloat(n % 3) * (w + gap), y: bounds.height - 8 - high - CGFloat(n / 3) * (high + gap), width: w, height: high)
            r.isOn = r.scene == current; addSubview(r)
            r.pressed = { [weak self, weak r] in guard let self, let r else { return }; for o in self.rooms { o.isOn = o === r }; choose(r.scene) }
        }
        setAccessibilityElement(true); setAccessibilityRole(.radioGroup); setAccessibilityLabel("Room"); setAccessibilityChildren(rooms)
    }
    required init?(coder: NSCoder) { fatalError("not used") }
}

@MainActor final class RoomButton: NSView {
    let scene: SceneChoice
    var pressed: (() -> Void)?
    var isOn = false { didSet { setAccessibilityValue(isOn); needsDisplay = true } }
    private var isOver = false { didSet { needsDisplay = true } }
    private let picture: CGImage?
    init(scene: SceneChoice) {
        self.scene = scene
        picture = CGImageSourceCreateWithURL(scene.directory.appendingPathComponent("room.jpg") as CFURL, nil).flatMap { CGImageSourceCreateImageAtIndex($0, 0, nil) }
        super.init(frame: .zero)
        setAccessibilityElement(true); setAccessibilityRole(.radioButton); setAccessibilityLabel(scene.title); setAccessibilityValue(false)
        addTrackingArea(NSTrackingArea(rect: .zero, options: [.mouseEnteredAndExited, .activeAlways, .inVisibleRect], owner: self))
    }
    required init?(coder: NSCoder) { fatalError("not used") }
    override func draw(_: NSRect) {
        let box = NSRect(x: 3, y: 23, width: bounds.width - 6, height: bounds.height - 26), shape = NSBezierPath(roundedRect: box, xRadius: 6, yRadius: 6)
        NSColor.quaternaryLabelColor.setFill(); shape.fill()
        if let picture { fill(picture, in: box, shape) }
        if isOn || isOver {
            let r = NSBezierPath(roundedRect: box.insetBy(dx: -2, dy: -2), xRadius: 8, yRadius: 8); r.lineWidth = 2
            (isOn ? NSColor.controlAccentColor : .tertiaryLabelColor).setStroke(); r.stroke()
        }
        let p = NSMutableParagraphStyle(); p.alignment = .center; p.lineBreakMode = .byTruncatingTail
        NSAttributedString(string: scene.title, attributes: [.font: NSFont.systemFont(ofSize: 11, weight: isOn ? .semibold : .regular), .foregroundColor: isOn || isOver ? NSColor.labelColor : .secondaryLabelColor, .paragraphStyle: p])
            .draw(in: NSRect(x: 0, y: 2, width: bounds.width, height: 15))
    }
    override func mouseEntered(with _: NSEvent) { isOver = true }
    override func mouseExited(with _: NSEvent) { isOver = false }
    override func mouseUp(with e: NSEvent) { if bounds.contains(convert(e.locationInWindow, from: nil)) { press() } }
    override func accessibilityPerformPress() -> Bool { press(); return true }
    private func press() { if !isOn { pressed?() } }
}

/// Fills the box with the middle of the picture.
@MainActor private func fill(_ i: CGImage, in box: NSRect, _ shape: NSBezierPath) {
    guard let c = NSGraphicsContext.current else { return }
    c.saveGraphicsState(); shape.addClip(); c.cgContext.interpolationQuality = .high
    let k = max(box.width / CGFloat(i.width), box.height / CGFloat(i.height)), w = CGFloat(i.width) * k, h = CGFloat(i.height) * k
    c.cgContext.draw(i, in: CGRect(x: box.midX - w / 2, y: box.midY - h / 2, width: w, height: h)); c.restoreGraphicsState()
}
