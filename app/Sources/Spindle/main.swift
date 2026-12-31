import AppKit
import ServiceManagement
import SpindleCore

@MainActor final class App: NSObject, NSApplicationDelegate, NSMenuDelegate {
    private var item: NSStatusItem!, desktop: Desktop!
    private let watcher = PlayerWatcher()
    private let updates = Updates(version: Bundle.main.object(forInfoDictionaryKey: "CFBundleShortVersionString") as? String ?? "", isOn: UserDefaults.standard.object(forKey: "checkForUpdates") as? Bool ?? true)

    func applicationDidFinishLaunching(_: Notification) {
        let support = URL.applicationSupportDirectory.appendingPathComponent("Spindle")
        try? FileManager.default.createDirectory(at: support, withIntermediateDirectories: true)
        desktop = Desktop(scenes: Bundle.main.resourceURL!.appendingPathComponent("Scenes"), support: support, source: PlayerArtwork(link: watcher.link), lyrics: follower())
        item = NSStatusBar.system.statusItem(withLength: NSStatusItem.squareLength)
        item.button?.image = Self.symbol(dot: false)
        updates.onChange = { [weak self] in guard let self else { return }; item.button?.image = Self.symbol(dot: updates.available != nil) }
        let m = NSMenu(); m.delegate = self; item.menu = m
        desktop.show()
        watcher.onChange = { [weak self] in self?.desktop.music($0) }
        watcher.onWord = { [weak self] in self?.desktop.lyrics.follow($0, at: $1) }
        watcher.onGranted = { [weak self] in self?.desktop.retryCover() }
        watcher.start()
    }
    private func follower() -> LyricsFollower { let link = watcher.link; return LyricsFollower(source: LyricsLibrary()) { await link.point($0) } }
    /// The logo in one colour: a record and its arm, and a dot in the corner when there is a newer version.
    private static func symbol(dot new: Bool) -> NSImage {
        let i = NSImage(size: NSSize(width: 18, height: 18), flipped: true) { _ in
            func dot(_ x: Double, _ y: Double, _ r: Double) -> NSBezierPath { NSBezierPath(ovalIn: NSRect(x: x - r, y: y - r, width: 2 * r, height: 2 * r)) }
            NSColor.black.set(); let record = dot(7.4, 10.2, 5.9), arm = NSBezierPath()
            record.lineWidth = 1.5; record.stroke(); dot(7.4, 10.2, 1.7).fill(); dot(15.4, 2.9, 1.5).fill()
            arm.move(to: NSPoint(x: 15.4, y: 3)); arm.line(to: NSPoint(x: 15.4, y: 9.6)); arm.line(to: NSPoint(x: 12.7, y: 12.6))
            arm.lineWidth = 1.6; arm.lineCapStyle = .round; arm.lineJoinStyle = .round; arm.stroke()
            if new { NSGraphicsContext.current?.compositingOperation = .clear; dot(14.6, 14.6, 4.4).fill(); NSGraphicsContext.current?.compositingOperation = .sourceOver; dot(14.6, 14.6, 3).fill() }
            return true
        }
        i.isTemplate = true; i.accessibilityDescription = new ? "Spindle, update available" : "Spindle"; return i
    }
    func menuNeedsUpdate(_ m: NSMenu) {
        watcher.recheck(); m.removeAllItems()
        func add(_ t: String, _ a: Selector, on: Bool = false, key: String = "") { let i = m.addItem(withTitle: t, action: a, keyEquivalent: key); i.target = self; i.state = on ? .on : .off }
        func add(_ v: NSView) { let i = NSMenuItem(); i.view = v; m.addItem(i) }
        if let v = updates.available { add("Update to Spindle \(v)…", #selector(update)); m.addItem(.separator()) }
        let width = 280.0, song = desktop.song
        add(SongView(track: song.track, cover: song.cover, width: width))
        if desktop.scenes.count > 1 {
            add(RoomsView(scenes: desktop.scenes, current: desktop.scene, width: width) { [weak self] in self?.desktop.choose($0) })
            for n in desktop.scenes.indices.prefix(9) {     // the number keys choose a room too
                let i = m.addItem(withTitle: desktop.scenes[n].title, action: #selector(scene), keyEquivalent: "\(n + 1)"); i.keyEquivalentModifierMask = []
                i.target = self; i.tag = n; i.isHidden = true; i.allowsKeyEquivalentWhenHidden = true
            }
        }
        m.addItem(.separator())
        add("Keep Spinning on Battery", #selector(spinning), on: desktop.spinOnBattery)
        if desktop.hasLyrics {
            add("Show Lyrics", #selector(lyrics), on: desktop.showLyrics); let i = m.items.last!
            i.toolTip = "Looks up each song on lrclib.net, a free library of lyrics. It is sent the song's title, artist, album and length."
            if #available(macOS 14.4, *) { i.subtitle = desktop.showLyrics && desktop.lyrics.isMissing ? "No timed lyrics found for this song" : "Looks up each song on lrclib.net" }
        }
        add("Open at Login", #selector(login), on: SMAppService.mainApp.status == .enabled)
        add("Check for Updates", #selector(checking), on: updates.isOn); m.items.last!.toolTip = "Asks GitHub about once a day if there is a new version. It is told nothing about you or your music."
        for p in watcher.denied.sorted(by: { $0.rawValue < $1.rawValue }) { add("Allow Access to \(p.name)…", #selector(privacy)) }
        m.addItem(.separator()); add(desktop.isShown ? "Hide Spindle" : "Show Spindle", #selector(toggle), key: "h"); add("Quit Spindle", #selector(quit), key: "q")
    }
    @objc private func toggle() { desktop.isShown ? desktop.hide() : desktop.show() }
    @objc private func scene(_ i: NSMenuItem) { desktop.choose(desktop.scenes[i.tag]) }
    @objc private func spinning() { desktop.spinOnBattery.toggle() }
    @objc private func lyrics() { desktop.showLyrics.toggle() }
    @objc private func update() { if let v = updates.available { NSWorkspace.shared.open(Updates.page(for: v)) } }
    @objc private func checking() { updates.isOn.toggle(); UserDefaults.standard.set(updates.isOn, forKey: "checkForUpdates") }
    @objc private func login() {
        do { SMAppService.mainApp.status == .enabled ? try SMAppService.mainApp.unregister() : try SMAppService.mainApp.register() }
        catch { NSApp.activate(); NSAlert(error: error).runModal() }
    }
    @objc private func privacy() { NSWorkspace.shared.open(URL(string: "x-apple.systempreferences:com.apple.preference.security?Privacy_Automation")!) }
    @objc private func quit() { NSApp.terminate(nil) }
}
let app = NSApplication.shared, delegate = App()
app.setActivationPolicy(.accessory); app.delegate = delegate; app.run()
