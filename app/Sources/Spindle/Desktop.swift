import AppKit
import IOKit.ps
import os
import SpindleCore

private let log = Logger(subsystem: "io.github.neutrino225.spindle", category: "desktop")

/// One window per display, kept in step with the music and the power rules.
@MainActor final class Desktop {
    private struct Screen { let window: NSWindow, view: SceneView, pixels: CGSize, redraw: Redrawer, needle: NeedleButton, pile: NeedleButton, room: String }
    private struct Pictures: @unchecked Sendable { var now, label, pile, display, lit: CGImage? }
    private var screens: [UInt32: Screen] = [:], retired: [NSWindow] = [], tokens: [(NotificationCenter, NSObjectProtocol)] = []
    let scenes: [SceneChoice]
    private(set) var scene: SceneChoice?
    private let pileFile: URL, covers: CoverKeeper, disk = DispatchQueue(label: "pile", qos: .utility)
    private var policy = PowerPolicy(), asleep = CGDisplayIsAsleep(CGMainDisplayID()) != 0
    private var locked = (CGSessionCopyCurrentDictionary() as? [String: Any])?["CGSSessionScreenIsLocked"] as? Bool ?? false
    private(set) var isShown = false
    private var looked = -Double.infinity
    private static let spinTime = Duration.seconds(10)
    private var cue = SpinCue(), rest: Task<Void, Never>?
    var spinOnBattery: Bool { didSet { UserDefaults.standard.set(spinOnBattery, forKey: "spinOnBattery"); policy.spinOnBattery = spinOnBattery; refresh(animated: true) } }

    /// Off until the user asks for it, because macOS then has to ask whether Spindle may hear the music.
    var showBars: Bool { didSet {
        UserDefaults.standard.set(showBars, forKey: "showVisualizer")
        if !showBars { for s in screens.values { s.view.light(nil) } }
        for s in screens.values { s.redraw.request(.display, animated: true) }; refresh(animated: true)
    } }
    var hasBars: Bool { Visualizer.isPossible && (screens.isEmpty || screens.values.contains { $0.view.hasDisplay }) }
    var hearsNothing: Bool { visualizer.hearsNothing }
    private let visualizer = Visualizer()
    private var player: Player?

    /// The arm can be clicked, and may be heard landing.
    private var needle = NeedleState(), drop: Task<Void, Never>?, opened = CACurrentMediaTime()
    private let crackle = Crackle()
    /// Tells the player to play or to pause.
    var onNeedle: ((Player, Bool) async -> Bool)?
    var needleSound = UserDefaults.standard.object(forKey: "needleSound") as? Bool ?? true { didSet { UserDefaults.standard.set(needleSound, forKey: "needleSound"); if needleSound { crackle.play() } else { crackle.stop() } } }

    /// The notes that came with the song on the sleeve, the one on top first.
    private(set) var notes: [Record] = []
    private let post: Post
    private var lands: Track?, noted: Track?, drawn = 0
    /// A note is to be seen landing on the sleeve that is there now, not on the one of the song before.
    private var landsHere: Bool { lands != nil && lands == noted }

    let lyrics: LyricsFollower
    /// Off until the user asks for it, because it tells a website which songs are played.
    var showLyrics: Bool { didSet { UserDefaults.standard.set(showLyrics, forKey: "showLyrics"); if !showLyrics { lyrics.clear() }; refresh(animated: true) } }
    var hasLyrics: Bool { screens.isEmpty || screens.values.contains { $0.view.hasLyrics } }

    init(scenes: URL, support: URL, source: ArtworkSource, lyrics: LyricsFollower, post: Post) {
        self.post = post
        showBars = Visualizer.isPossible && UserDefaults.standard.bool(forKey: "showVisualizer"); self.lyrics = lyrics; showLyrics = UserDefaults.standard.bool(forKey: "showLyrics")
        spinOnBattery = UserDefaults.standard.bool(forKey: "spinOnBattery"); policy.spinOnBattery = spinOnBattery
        self.scenes = SceneChoice.available(in: scenes); scene = SceneChoice.pick(UserDefaults.standard.string(forKey: "scene"), from: self.scenes)
        pileFile = support.appendingPathComponent("pile.png")
        let saved = CGImageSourceCreateWithURL(pileFile as CFURL, nil).flatMap { CGImageSourceCreateImageAtIndex($0, 0, nil) }
        covers = CoverKeeper(loader: ArtworkLoader(source: source, cacheDir: support.appendingPathComponent("Covers")), pile: saved)
        covers.onChange = { [weak self] parts in
            guard let self else { return }
            if parts.contains(.pile) { savePile() }
            for s in screens.values { s.redraw.request(parts, animated: true) }
            if covers.track != noted { noted = covers.track; takeNotes() }
        }
        lyrics.onChange = { [weak self] words in
            guard let self else { return }
            log.notice("lyrics \(words == nil ? "none" : words!.isEmpty ? "waiting" : "showing a line", privacy: .public)")     // never which song or words
            if words != nil { lookForWidgets() }
            for s in screens.values { s.view.lyrics(words, animated: policy.mayFade && s.window.occlusionState.contains(.visible)) }
        }
        visualizer.onDots = { [weak self] d in for s in self?.screens.values ?? [:].values { s.view.bars(d) } }
        readSettings()
        // Fires only when the Mac switches between mains and battery, not as the battery level changes.
        let me = Unmanaged.passUnretained(self).toOpaque()   // lives as long as the app
        if let s = IOPSCreateLimitedPowerNotification({ p in
            nonisolated(unsafe) let p = p
            MainActor.assumeIsolated { let d = Unmanaged<Desktop>.fromOpaque(p!).takeUnretainedValue(); d.readSettings(); d.refresh(animated: true) }
        }, me)?.takeRetainedValue() { CFRunLoopAddSource(CFRunLoopGetMain(), s, .commonModes) }
        let ws = NSWorkspace.shared.notificationCenter
        on(.default, NSApplication.didChangeScreenParametersNotification) { $0.rebuild() }
        on(.default, NSWindow.didChangeOcclusionStateNotification) { $0.refresh(animated: false) }
        on(.default, .NSProcessInfoPowerStateDidChange) { $0.readSettings(); $0.refresh(animated: true) }
        on(ws, NSWorkspace.accessibilityDisplayOptionsDidChangeNotification) { $0.readSettings(); $0.refresh(animated: false) }
        on(ws, NSWorkspace.screensDidSleepNotification) { $0.asleep = true; $0.refresh(animated: false) }
        on(ws, NSWorkspace.screensDidWakeNotification) { $0.asleep = false; $0.refresh(animated: false) }
        on(DistributedNotificationCenter.default(), .init("com.apple.screenIsLocked")) { $0.locked = true; $0.refresh(animated: false) }
        on(DistributedNotificationCenter.default(), .init("com.apple.screenIsUnlocked")) { $0.locked = false; $0.refresh(animated: false) }
    }
    private func on(_ c: NotificationCenter, _ n: Notification.Name, _ body: @escaping @MainActor (Desktop) -> Void) {
        tokens.append((c, c.addObserver(forName: n, object: nil, queue: .main) { [weak self] _ in MainActor.assumeIsolated { if let self { body(self) } } }))
    }
    private func readSettings() {
        policy.pluggedIn = IOPSGetProvidingPowerSourceType(IOPSCopyPowerSourcesInfo()?.takeRetainedValue())?.takeUnretainedValue() as String? == kIOPMACPowerKey
        policy.lowPower = ProcessInfo.processInfo.isLowPowerModeEnabled; policy.reduceMotion = NSWorkspace.shared.accessibilityDisplayShouldReduceMotion }

    func show() { isShown = true; rebuild() }
    func hide() { isShown = false; drop?.cancel(); crackle.stop(); if needle.asked != nil { needle.giveUp(); policy.isPlaying = needle.isDown }      // hidden before the music began
        for s in screens.values { close(s) }; screens = [:]; retire(); refresh(animated: false) }

    /// Opens the new scene behind the scenes and takes the old one away once it is ready, so the wallpaper never flashes through.
    func choose(_ s: SceneChoice) {
        guard s != scene else { return }
        UserDefaults.standard.set(s.id, forKey: "scene"); scene = s
        guard isShown else { return }
        for s in screens.values { s.needle.close(); s.pile.close() }; retired += screens.values.map(\.window); screens = [:]; rebuild()
        if screens.isEmpty { retire() }
    }
    private func retire() { for w in retired { w.close() }; retired = [] }

    func music(_ s: PlayerState?) {
        let t = CACurrentMediaTime(), began = needle.player(isPlaying: s?.isPlaying ?? false, at: t)
        policy.isPlaying = needle.isDown; player = s?.player
        if began, t - opened > 4 { land(then: nil) } else if !needle.isDown { drop?.cancel(); crackle.stop() }
        if cue.starts(s) {
            policy.resting = false; rest?.cancel()
            rest = Task { [weak self] in   // one wake-up, then nothing until the next song
                guard (try? await Task.sleep(for: Self.spinTime, tolerance: .seconds(1))) != nil, let self else { return }
                policy.resting = true; refresh(animated: true)
            }
        }
        refresh(animated: true)
        if let s { covers.follow(s) }
        if let s, s.isPlaying, let t = s.track, post.played(t) { lands = t; if t == noted { takeNotes() } }
    }
    // MARK: notes

    /// Finds the notes for the song on the sleeve again, after another song came on or a record was sent or thrown away.
    func takeNotes() {
        let all = noted.map { post.shelf.notes(for: $0) } ?? []; if all == notes && !landsHere { return }
        notes = Set(all.map(\.fragment)) == Set(notes.map(\.fragment)) && !landsHere ? notes : all; drawNotes(animated: true)
    }
    /// Brings the next one to the front.
    private func turnNotes() { guard notes.count > 1 else { return }; notes.append(notes.removeFirst()); drawNotes(animated: true) }
    private func drawNotes(animated: Bool) {
        drawn += 1; let mine = drawn
        guard let top = notes.first else { if landsHere { lands = nil }; for s in screens.values { s.view.note(nil, animated: animated) }; placeNeedles(); return }
        let seen = policy.displayAwake && screens.values.contains { $0.window.occlusionState.contains(.visible) }
        if landsHere, !seen { for s in screens.values { s.view.note(nil, animated: false) }; placeNeedles(); return }        // it waits until someone can see it land
        let landing = landsHere; if landing { lands = nil }
        Task { [weak self] in
            if landing { try? await Task.sleep(for: .seconds(1)) }        // the sleeve comes first
            guard let self else { return }
            for s in screens.values {
                let p = await s.view.drawNote(top, older: notes.count - 1, landing: landing && !policy.reduceMotion); guard mine == drawn else { return }
                s.view.note(p, animated: animated && s.window.occlusionState.contains(.visible))
            }
            placeNeedles(); CATransaction.flush(); guard landing else { malloc_zone_pressure_relief(nil, 0); return }
            try? await Task.sleep(for: .seconds(2)); malloc_zone_pressure_relief(nil, 0)
        }
    }
    /// The arm was clicked: up it goes and the music stops, or it lands, crackles, and the music starts.
    func touchNeedle() {
        guard let p = player, p.isRunning else { return log.notice("needle: no player") }
        let move = needle.touch(); log.notice("needle: \(String(describing: move), privacy: .public)"); policy.isPlaying = needle.isDown; drop?.cancel()
        switch move {
        case .none: return
        case .drop: policy.resting = false; land(then: p)
        case .lift(let pause): crackle.stop(); if pause { tell(p, false) }
        }
        refresh(animated: true)
    }
    private func land(then p: Player?) {
        drop?.cancel(); let wait = policy.reduceMotion || !screens.values.contains { $0.window.occlusionState.contains(.visible) } ? 0 : SceneView.landing
        drop = Task { [weak self] in
            guard (try? await Task.sleep(for: .seconds(wait))) != nil, let self else { return }
            if needleSound, policy.displayAwake { crackle.play(); if p != nil { guard (try? await Task.sleep(for: .seconds(1.25))) != nil else { return } } }
            if let p { needle.toldToPlay(); tell(p, true) }
        }
    }
    private func tell(_ p: Player, _ on: Bool) {
        Task { [weak self] in
            let ok = await self?.onNeedle?(p, on) ?? false; if ok { try? await Task.sleep(for: .seconds(4)) }      // it says so itself once it has
            guard let self, needle.asked == on else { return }
            log.notice("needle: the player did not listen"); needle.giveUp(); policy.isPlaying = needle.isDown; if !needle.isDown { crackle.stop() }; refresh(animated: true)
        }
    }
    private func close(_ s: Screen) { s.needle.close(); s.pile.close(); s.window.close() }
    var song: (track: Track?, cover: CGImage?) { (covers.track, covers.art) }
    func retryCover() { covers.retry() }

    private func rebuild() {
        guard isShown else { return }
        var found: [UInt32: NSScreen] = [:]
        for s in NSScreen.screens { if let n = s.deviceDescription[.init("NSScreenNumber")] as? NSNumber { found[n.uint32Value] = s } }
        for (id, s) in found { if let old = screens[id], old.pixels != s.pixels { close(old); screens[id] = nil } }
        let use = chooseDisplay(found.map { Display(id: $0, isBuiltIn: CGDisplayIsBuiltin($0) != 0, isMain: CGDisplayIsMain($0) != 0, pixels: Int($1.pixels.width * $1.pixels.height)) })
        found = found.filter { $0.key == use }
        looked = -.infinity
        let plan = windowPlan(existing: Set(screens.keys), connected: Set(found.keys))
        for id in plan.remove { if let s = screens[id] { close(s) }; screens[id] = nil }
        for id in plan.add {
            do { screens[id] = try open(found[id]!) } catch { NSLog("Spindle: cannot open scene: \(error)") }
        }
        for (id, s) in found { screens[id]?.window.setFrame(s.frame, display: false) }
        for id in plan.add { screens[id]?.redraw.request(.all, animated: false) }
        if !plan.add.isEmpty, !notes.isEmpty { drawNotes(animated: false) }
        refresh(animated: false)
    }
    private func open(_ s: NSScreen) throws -> Screen {
        guard let scene else { throw SceneAssets.Failure.unreadable("scenes") }
        let assets = try SceneAssets.best(in: scene.directory, for: s.pixels), view = try SceneView(assets: assets)
        let w = NSWindow(contentRect: s.frame, styleMask: .borderless, backing: .buffered, defer: false)
        w.level = .init(Int(CGWindowLevelForKey(.desktopIconWindow)) - 1)
        w.collectionBehavior = [.canJoinAllSpaces, .stationary, .ignoresCycle, .fullScreenNone]
        w.ignoresMouseEvents = true; w.isReleasedWhenClosed = false; w.isOpaque = true; w.backgroundColor = .black
        w.hasShadow = false; w.canHide = false; w.animationBehavior = .none; w.isExcludedFromWindowsMenu = true
        w.contentView = view; w.setFrame(s.frame, display: false)
        view.lyrics(lyrics.words, animated: false)
        let c = Compositor(assets: assets)
        return Screen(window: w, view: view, pixels: s.pixels, redraw: Redrawer { [weak self, weak view, weak w] parts, animated in
            guard let self, let p = await compose(c, parts, lit: showBars && view?.isReadyForBars == false), let view, let w, screens.values.contains(where: { $0.view === view }) else { return }
            if let l = p.lit, showBars { view.light(l) }
            view.show(now: p.now, label: p.label, pile: p.pile, display: p.display, animated: animated && w.occlusionState.contains(.visible))
            if !w.isVisible { w.orderFrontRegardless(); placeNeedles() }
            retire()
            CATransaction.flush(); malloc_zone_pressure_relief(nil, 0)   // hand working memory back
        }, needle: NeedleButton { [weak self] in self?.touchNeedle() }, pile: NeedleButton { [weak self] in self?.turnNotes() }, room: scene.id)
    }

    /// Builds the pictures off the main thread, always from the latest covers.
    private func compose(_ c: Compositor, _ parts: Parts, lit: Bool) async -> Pictures? {
        let art = Art(image: covers.art), old = Art(image: covers.pile), track = covers.track, bars = showBars
        return await Task.detached(priority: .utility) {
            do {
                var p = Pictures()
                if parts.contains(.cover) { p.now = try c.patch(.now, art: art.image); p.label = c.label(art.image) }
                if parts.contains(.pile) { p.pile = try c.patch(.pile, art: old.image) }
                if parts.contains(.display), c.hasDisplay { p.display = try c.patch(.display, art: SongDisplay.draw(track, bars: bars)); if lit { p.lit = try c.patch(.display, art: SongDisplay.allLit()) } }
                return p
            } catch { return nil }
        }.value
    }
    private struct Art: @unchecked Sendable { let image: CGImage? }

    private func refresh(animated: Bool) {
        policy.displayAwake = !asleep && !locked
        lyrics.isShowing = showLyrics && policy.displayAwake && screens.values.contains { $0.view.hasLyrics && $0.window.occlusionState.contains(.visible) }
        var moves = false
        for (id, s) in screens {
            var p = policy; p.isVisible = s.window.occlusionState.contains(.visible); moves = moves || p.mayMove && s.view.hasDisplay
            log.notice("display \(id) visible \(p.isVisible) playing \(p.isPlaying) moving \(p.mayMove) plugged in \(p.pluggedIn)")
            s.view.update(playing: p.isPlaying, moving: p.mayMove, animated: animated && p.isVisible && p.displayAwake && !p.reduceMotion)
        }
        placeNeedles(); visualizer.follow(showBars && moves ? player : nil)
        if landsHere, !notes.isEmpty, policy.displayAwake, screens.values.contains(where: { $0.window.occlusionState.contains(.visible) }) { drawNotes(animated: true) }
    }
    private func placeNeedles() {
        for s in screens.values where s.window.isVisible {
            s.view.layoutSubtreeIfNeeded(); let r = s.view.armPlace, f = s.window.frame; s.needle.place(room: s.room, down: needle.isDown, over: NSRect(x: f.minX + r.minX, y: f.minY + r.minY, width: r.width, height: r.height))
            if notes.count > 1, let p = s.view.notePlace { s.pile.place(p.shape, over: p.rect.offsetBy(dx: f.minX, dy: f.minY), says: "Show the next note") } else { s.pile.hide() }
        }
    }
    /// macOS tells any app where windows are, though not what is in them. Widgets lie just above the desktop icons.
    private func lookForWidgets() {
        guard CACurrentMediaTime() - looked > 30 else { return }
        looked = CACurrentMediaTime()
        let icons = Int(CGWindowLevelForKey(.desktopIconWindow)), all = CGWindowListCopyWindowInfo([.optionOnScreenOnly], kCGNullWindowID) as? [[CFString: Any]] ?? []
        let found = all.compactMap { w -> CGRect? in
            guard w[kCGWindowOwnerPID] as? Int32 != getpid(), let level = w[kCGWindowLayer] as? Int, level > icons, level < 0, let b = w[kCGWindowBounds] as? NSDictionary else { return nil }
            return CGRect(dictionaryRepresentation: b)
        }
        let top = NSScreen.screens.first?.frame.maxY ?? 0       // window positions count down from the top of the first display
        for s in screens.values {
            let f = s.window.frame
            s.view.inTheWay = found.filter { $0.width < f.width * 0.9 }.map { CGRect(x: $0.minX - f.minX, y: top - $0.maxY - f.minY, width: $0.width, height: $0.height) }.filter { $0.intersects(CGRect(origin: .zero, size: f.size)) }
        }
    }
    private func savePile() {
        let a = Art(image: covers.pile), u = pileFile
        disk.async {
            let d = NSMutableData()
            guard let i = a.image, let o = CGImageDestinationCreateWithData(d, "public.png" as CFString, 1, nil) else { return }
            CGImageDestinationAddImage(o, i, nil); if CGImageDestinationFinalize(o) { try? (d as Data).write(to: u, options: .atomic) }
        }
    }
}
private extension NSScreen { var pixels: CGSize { CGSize(width: frame.width * backingScaleFactor, height: frame.height * backingScaleFactor) } }
