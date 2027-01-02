import AppKit
import ServiceManagement
import SpindleCore

@MainActor final class App: NSObject, NSApplicationDelegate, NSMenuDelegate {
    private var item: NSStatusItem!, desktop: Desktop!
    private let watcher = PlayerWatcher()
    private var post: Post!, arrived: [Record] = [], lastPlayer: Player?
    private var isPlaying = false, updating = false, tried: String?
    private let updates = Updates(version: Bundle.main.object(forInfoDictionaryKey: "CFBundleShortVersionString") as? String ?? "", isOn: UserDefaults.standard.object(forKey: "checkForUpdates") as? Bool ?? true)

    func applicationDidFinishLaunching(_: Notification) {
        let support = URL.applicationSupportDirectory.appendingPathComponent("Spindle")
        try? FileManager.default.createDirectory(at: support, withIntermediateDirectories: true)
        post = Post(support: support, link: watcher.link)
        desktop = Desktop(scenes: Bundle.main.resourceURL!.appendingPathComponent("Scenes"), support: support, source: PlayerArtwork(link: watcher.link), lyrics: follower(), post: post)
        post.onChange = { [weak self] in guard let self else { return }; drawIcon(); desktop.takeNotes() }
        item = NSStatusBar.system.statusItem(withLength: NSStatusItem.squareLength)
        drawIcon(); updates.onChange = { [weak self] in self?.drawIcon(); self?.updateQuietly() }
        let m = NSMenu(); m.delegate = self; item.menu = m
        desktop.show()
        watcher.onChange = { [weak self] in guard let self else { return }; isPlaying = $0?.isPlaying ?? false; lastPlayer = $0?.player; desktop.music($0); updateQuietly() }
        watcher.onWord = { [weak self] in self?.desktop.lyrics.follow($0, at: $1) }
        watcher.onGranted = { [weak self] in self?.desktop.retryCover() }
        let link = watcher.link; desktop.onNeedle = { p, on in (try? await link.play(p, on)) != nil }
        watcher.start()
        let first = arrived; arrived = []; if !first.isEmpty { Task { try? await Task.sleep(for: .seconds(2)); first.forEach(receive) } }       // opened by a link: find out first if music is playing
    }
    // MARK: records people send

    func application(_: NSApplication, open urls: [URL]) { for r in urls.compactMap(Record.init(link:)) { if desktop == nil { arrived.append(r) } else { receive(r) } } }
    /// It goes straight on if nothing is playing. Otherwise it waits in the menu, because nobody likes their music cut off.
    private func receive(_ r: Record) {
        post.add(r)
        if isPlaying, let t = desktop.song.track, r.isSame(as: t) { desktop.music(watcher.now) } else if !isPlaying { post.play(r, preferring: lastPlayer) }
    }
    private func drawIcon() { item.button?.image = Self.symbol(update: updates.available != nil, record: post.shelf.hasNew) }
    // MARK: updating

    private var installsItself: Bool { get { UserDefaults.standard.bool(forKey: "installUpdates") } set { UserDefaults.standard.set(newValue, forKey: "installUpdates") } }
    private var canUpdate: Bool { updates.found?.sha256 != nil && UpdateInstaller.canReplace(Bundle.main.bundleURL) }
    /// Once for each version, and never in the middle of a song.
    private func updateQuietly() {
        guard installsItself, !isPlaying, !updating, canUpdate, let f = updates.found, f.version != tried else { return }
        tried = f.version; install(f, asked: false)
    }
    private func install(_ f: Updates.Found, asked: Bool) {
        guard !updating else { return }; updating = true; let app = Bundle.main.bundleURL
        Task {
            do { try await UpdateInstaller.install(f, over: app, anyNetwork: asked); UpdateInstaller.reopen(app); NSApp.terminate(nil) }
            catch {
                updating = false; guard asked else { return }
                NSApp.activate(); let a = NSAlert(); a.messageText = "Spindle couldn’t update itself"; a.informativeText = "\(error.localizedDescription) You can download the new version yourself instead."
                a.addButton(withTitle: "Open Download Page"); a.addButton(withTitle: "Cancel"); if a.runModal() == .alertFirstButtonReturn { NSWorkspace.shared.open(Updates.page(for: f.version)) }
            }
        }
    }
    private func follower() -> LyricsFollower { let link = watcher.link; return LyricsFollower(source: LyricsLibrary()) { await link.point($0) } }
    /// The logo in one colour: a record and its arm, and a dot in the corner when there is a newer version or a record for you.
    private static func symbol(update: Bool, record: Bool) -> NSImage {
        let new = update || record
        let i = NSImage(size: NSSize(width: 18, height: 18), flipped: true) { _ in
            func dot(_ x: Double, _ y: Double, _ r: Double) -> NSBezierPath { NSBezierPath(ovalIn: NSRect(x: x - r, y: y - r, width: 2 * r, height: 2 * r)) }
            NSColor.black.set(); let record = dot(7.4, 10.2, 5.9), arm = NSBezierPath()
            record.lineWidth = 1.5; record.stroke(); dot(7.4, 10.2, 1.7).fill(); dot(15.4, 2.9, 1.5).fill()
            arm.move(to: NSPoint(x: 15.4, y: 3)); arm.line(to: NSPoint(x: 15.4, y: 9.6)); arm.line(to: NSPoint(x: 12.7, y: 12.6))
            arm.lineWidth = 1.6; arm.lineCapStyle = .round; arm.lineJoinStyle = .round; arm.stroke()
            if new { NSGraphicsContext.current?.compositingOperation = .clear; dot(14.6, 14.6, 4.4).fill(); NSGraphicsContext.current?.compositingOperation = .sourceOver; dot(14.6, 14.6, 3).fill() }
            return true
        }
        i.isTemplate = true; i.accessibilityDescription = record ? "Spindle, a record for you" : update ? "Spindle, update available" : "Spindle"; return i
    }
    func menuNeedsUpdate(_ m: NSMenu) {
        watcher.recheck(); m.removeAllItems()
        func add(_ t: String, _ a: Selector, on: Bool = false, key: String = "") { let i = m.addItem(withTitle: t, action: a, keyEquivalent: key); i.target = self; i.state = on ? .on : .off }
        func add(_ v: NSView) { let i = NSMenuItem(); i.view = v; m.addItem(i) }
        if let v = updates.available {
            if updating { m.addItem(withTitle: "Updating to Spindle \(v)…", action: nil, keyEquivalent: "") }
            else { add(canUpdate ? "Update to Spindle \(v)" : "Update to Spindle \(v)…", #selector(update)); m.items.last!.toolTip = canUpdate ? "Downloads it from GitHub, checks it and opens it again. Your Mac may ask you to allow Spotify or Apple Music once more." : "Opens the download page." }
            m.addItem(.separator())
        }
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
        add("Send This Record…", #selector(send)); m.items.last!.toolTip = "Opens a page where you can write a note and copy a link. Only people with the link can read it."
        if song.track == nil { m.items.last!.action = nil }
        if !post.shelf.all.isEmpty {
            let i = m.addItem(withTitle: "Records for You", action: nil, keyEquivalent: ""), all = NSMenu(), n = post.shelf.all.filter(\.isNew).count; i.submenu = all; if n > 0 { i.badge = .init(count: n) }
            for k in post.shelf.all {
                let r = k.record, one = all.addItem(withTitle: r.title, action: nil, keyEquivalent: ""), two = NSMenu(); one.submenu = two; if k.isNew { one.badge = .init(string: "New") }
                if #available(macOS 14.4, *) { one.subtitle = [r.artist, r.from.isEmpty ? "" : "from \(r.from)"].filter { !$0.isEmpty }.joined(separator: ", ") }
                for (t, a) in [("Play", #selector(playRecord)), ("Throw Away", #selector(throwAway))] { let x = two.addItem(withTitle: t, action: a, keyEquivalent: ""); x.target = self; x.representedObject = r.fragment }
            }
        }
        m.addItem(.separator())
        add("Keep Spinning on Battery", #selector(spinning), on: desktop.spinOnBattery)
        if desktop.hasLyrics {
            add("Show Lyrics", #selector(lyrics), on: desktop.showLyrics); let i = m.items.last!
            i.toolTip = "Looks up each song on lrclib.net, a free library of lyrics. It is sent the song's title, artist, album and length."
            if #available(macOS 14.4, *) { i.subtitle = desktop.showLyrics && desktop.lyrics.isMissing ? "No timed lyrics found for this song" : "Looks up each song on lrclib.net" }
        }
        add("Needle Drop Sound", #selector(needleSound), on: desktop.needleSound); m.items.last!.toolTip = "A soft crackle when the needle lands. Click the needle on your desktop to play or pause."
        if desktop.hasBars {
            add("Show Visualizer", #selector(bars), on: desktop.showBars); let i = m.items.last!
            i.toolTip = "Bars on the display that move with the music, while the record turns. Spindle listens only to Spotify or Apple Music, and never keeps the sound."
            if desktop.hearsNothing { add("Allow Spindle to Hear the Music…", #selector(hearing)) }
        }
        add("Open at Login", #selector(login), on: SMAppService.mainApp.status == .enabled)
        add("Check for Updates", #selector(checking), on: updates.isOn); m.items.last!.toolTip = "Asks GitHub about once a day if there is a new version. It is told nothing about you or your music."
        if updates.isOn, UpdateInstaller.canReplace(Bundle.main.bundleURL) { add("Install Updates Automatically", #selector(automatic), on: installsItself); m.items.last!.toolTip = "New versions go in by themselves, once the music stops. Your Mac may ask you to allow Spotify or Apple Music again." }
        for p in watcher.denied.sorted(by: { $0.rawValue < $1.rawValue }) { add("Allow Access to \(p.name)…", #selector(privacy)) }
        m.addItem(.separator()); add(desktop.isShown ? "Hide Spindle" : "Show Spindle", #selector(toggle), key: "h"); add("Quit Spindle", #selector(quit), key: "q")
    }
    @objc private func toggle() { desktop.isShown ? desktop.hide() : desktop.show() }
    @objc private func scene(_ i: NSMenuItem) { desktop.choose(desktop.scenes[i.tag]) }
    @objc private func send() { if let t = desktop.song.track { post.send(t) } }
    @objc private func playRecord(_ i: NSMenuItem) { if let r = (i.representedObject as? String).flatMap({ Record($0) }) { post.play(r, preferring: lastPlayer) } }
    @objc private func throwAway(_ i: NSMenuItem) { if let r = (i.representedObject as? String).flatMap({ Record($0) }) { post.remove(r) } }
    @objc private func spinning() { desktop.spinOnBattery.toggle() }
    @objc private func lyrics() { desktop.showLyrics.toggle() }
    @objc private func bars() { desktop.showBars.toggle() }
    @objc private func needleSound() { desktop.needleSound.toggle() }
    @objc private func hearing() { NSWorkspace.shared.open(URL(string: "x-apple.systempreferences:com.apple.preference.security?Privacy_AudioCapture")!) }
    @objc private func update() {
        guard let f = updates.found else { return }
        if canUpdate { install(f, asked: true) } else { NSWorkspace.shared.open(Updates.page(for: f.version)) }
    }
    @objc private func automatic() { installsItself.toggle(); updateQuietly() }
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
