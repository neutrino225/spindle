import AppKit
import AVFoundation
import os
import SpindleCore

private let log = Logger(subsystem: "io.github.neutrino225.spindle", category: "needle")

/// Lets the arm be clicked, or a pile of notes. The picture lies under Finder's icons, where no click arrives, so this is a clear window in the shape of the arm just above them.
/// It is under every app's windows, draws nothing one could see, and never takes the keyboard.
@MainActor final class NeedleButton {
    private let panel = NSPanel(contentRect: .zero, styleMask: [.borderless, .nonactivatingPanel], backing: .buffered, defer: true), face = Face(frame: .zero)
    static let level = NSWindow.Level(Int(CGWindowLevelForKey(.desktopIconWindow)) + 1)
    init(click: @escaping () -> Void) {
        panel.level = Self.level; panel.collectionBehavior = [.canJoinAllSpaces, .stationary, .ignoresCycle, .fullScreenNone]
        panel.isOpaque = false; panel.backgroundColor = .clear; panel.hasShadow = false; panel.canHide = false; panel.hidesOnDeactivate = false
        panel.isReleasedWhenClosed = false; panel.animationBehavior = .none; panel.isExcludedFromWindowsMenu = true; panel.contentView = face; face.click = click
    }
    func place(room: String, down: Bool, over r: NSRect) { place(Needle.shape(room: room, down: down, in: r.size), over: r, says: down ? "Lift the needle" : "Drop the needle") }
    func place(_ shape: CGPath?, over r: NSRect, says label: String) { panel.setFrame(r, display: false); face.shape = shape; face.setAccessibilityLabel(label); panel.orderFrontRegardless() }
    func hide() { panel.orderOut(nil) }
    func close() { panel.close() }

    private final class Face: NSView {
        var click: (() -> Void)?
        var shape: CGPath? { didSet { (layer as? CAShapeLayer)?.path = shape } }
        override init(frame: NSRect) {
            super.init(frame: frame); let l = CAShapeLayer(); l.fillColor = CGColor(gray: 0, alpha: Face.trace); layer = l; wantsLayer = true
            setAccessibilityElement(true); setAccessibilityRole(.button)
        }
        required init?(coder: NSCoder) { fatalError("not used") }
        static let trace = 0.005      // macOS lets clicks fall through where a window is entirely clear
        override func acceptsFirstMouse(for _: NSEvent?) -> Bool { true }
        override func hitTest(_ p: NSPoint) -> NSView? { shape?.contains(convert(p, from: superview)) == true ? self : nil }
        override func mouseDown(with _: NSEvent) {}
        override func mouseUp(with e: NSEvent) { if shape?.contains(convert(e.locationInWindow, from: nil)) == true { click?() } }
        override func accessibilityPerformPress() -> Bool { click?(); return true }
    }
}

/// The needle landing. Loaded when it is needed and let go afterwards, so that silence costs nothing.
@MainActor final class Crackle: NSObject, AVAudioPlayerDelegate {
    private var player: AVAudioPlayer?
    static let file = Bundle.main.url(forResource: "needle", withExtension: "m4a")
    func play() {
        guard let f = Self.file, let p = try? AVAudioPlayer(contentsOf: f) else { return }
        p.delegate = self; p.volume = 0.8; player = p; log.notice("landing, heard \(p.play())")
    }
    func stop() { guard let p = player else { return }; p.setVolume(0, fadeDuration: 0.15); Task { try? await Task.sleep(for: .seconds(0.2)); p.stop(); if player === p { player = nil } } }
    nonisolated func audioPlayerDidFinishPlaying(_: AVAudioPlayer, successfully _: Bool) { Task { @MainActor in if player?.isPlaying != true { player = nil } } }
}
