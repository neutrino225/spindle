import AppKit

/// What happens when you press Check for Updates: a small window that looks, says what it found, and puts a newer Spindle in place if you want it.
/// The same work can also go on quietly, without the window.
@MainActor public final class Updater: NSObject, NSWindowDelegate {
    public enum Step: Equatable { case idle, checking, current, noAnswer, ready(Updates.Found), bringing(Updates.Found, Double), placing(Updates.Found), failed(Updates.Found, String) }
    public typealias Install = @Sendable (Updates.Found, _ anyNetwork: Bool, _ progress: @escaping UpdateInstaller.Progress) async throws -> Void
    public private(set) var step = Step.idle { didSet { if step != oldValue { window?.show(words(for: step)) } } }
    public var isBusy: Bool { switch step { case .bringing, .placing: true; default: false } }
    /// The new one is in place, so this one should make way.
    public var onInstalled: (() -> Void)?
    private let updates: Updates, version: String, canReplace: () -> Bool, install: Install, open: (URL) -> Void
    private var window: UpdateWindow?, work: Task<Void, Never>?

    public init(updates: Updates, version: String, canReplace: @escaping () -> Bool, open: @escaping (URL) -> Void = { NSWorkspace.shared.open($0) }, install: @escaping Install) {
        self.updates = updates; self.version = version; self.canReplace = canReplace; self.open = open; self.install = install
    }
    /// Looks now, whatever the daily look is set to.
    public func check() {
        if isBusy { show(); return }
        work?.cancel(); step = .checking; show()
        work = Task { [weak self, updates] in
            let a = await updates.check(); guard let self, !Task.isCancelled else { return }
            switch a { case .newer(let f): step = .ready(f); case .current: step = .current; case .none: step = .noAnswer }
        }
    }
    /// Brings in the version that was found.
    public func update() {
        if isBusy { show(); return }
        guard let f = updates.found else { return }
        if canUpdate(to: f) { begin(f, asked: true); show() } else { open(Updates.page(for: f.version)); close() }
    }
    /// The same without a window. Says nothing if it does not work out.
    public func updateQuietly() { if step == .idle, let f = updates.found, canUpdate(to: f) { begin(f, asked: false) } }
    public func canUpdate(to f: Updates.Found) -> Bool { f.sha256 != nil && canReplace() }

    private func begin(_ f: Updates.Found, asked: Bool) {
        work?.cancel(); step = .bringing(f, 0)
        let tell: UpdateInstaller.Progress = { [weak self] p in Task { @MainActor [weak self] in self?.heard(p, f) } }
        work = Task { [weak self, install] in
            do {
                try await install(f, asked, tell)
                guard let self else { return }; step = .placing(f); onInstalled?()
            } catch { guard let self, !Task.isCancelled else { return }; step = window == nil ? .idle : .failed(f, error.localizedDescription) }
        }
    }
    private func heard(_ p: Double?, _ f: Updates.Found) {
        guard case .bringing(f, let before) = step else { return }      // a late word about what is over
        if let p { if p > before { step = .bringing(f, p) } } else { step = .placing(f) }
    }

    // MARK: the window

    private func show() {
        if window == nil { window = UpdateWindow(); window!.delegate = self; window!.show(words(for: step)); window!.center() }
        if onScreen { NSApp.activate(); window!.makeKeyAndOrderFront(nil) }
    }
    private func close() { if let w = window { window = nil; w.delegate = nil; w.close() }; if !isPlacing { work?.cancel(); work = nil; step = .idle } }
    private var isPlacing: Bool { if case .placing = step { true } else { false } }
    public func windowShouldClose(_: NSWindow) -> Bool { if !isPlacing { close() }; return false }      // the last step is short and should not be cut off

    struct Words { var title: String, text: String, bar: Double?? = .none, yes: (String, () -> Void)? = nil, no: (String, () -> Void)? = nil }
    func words(for s: Step) -> Words {
        let shut = { [weak self] in _ = self?.close() }, again = { [weak self] in _ = self?.check() }
        switch s {
        case .idle, .checking: return Words(title: "Checking for updates…", text: "You have Spindle \(version).", bar: .some(nil), no: ("Cancel", shut))
        case .current: return Words(title: "Spindle is up to date", text: "You have the newest version, \(version).", yes: ("OK", shut))
        case .noAnswer: return Words(title: "Couldn’t check for updates", text: "GitHub didn’t answer. Check that you’re online, then try again.", yes: ("Try Again", again), no: ("Close", shut))
        case .ready(let f):
            let can = canUpdate(to: f), go = { [weak self] in _ = self?.update() }
            return Words(title: "Spindle \(f.version) is here", text: "You have \(version). " + (can ? "Spindle closes for a moment and opens again by itself. Your Mac may ask you to allow Spotify or Apple Music once more." : "This copy can’t update itself where it is, so you can download the new one and drag it to Applications."),
                         yes: (can ? "Update Now" : "Open Download Page", go), no: ("Later", shut))
        case .bringing(let f, let p):
            let size = { Int64(Double(f.size) * $0).formatted(.byteCount(style: .file)) }
            return Words(title: "Downloading Spindle \(f.version)…", text: f.size > 0 ? "\(size(p)) of \(size(1))" : "This takes a moment.", bar: .some(p), no: ("Cancel", shut))
        case .placing(let f): return Words(title: "Installing Spindle \(f.version)…", text: "It opens again by itself.", bar: .some(nil))
        case .failed(let f, let why): return Words(title: "Spindle couldn’t update itself", text: "\(why) You can try again, or download the new version yourself.", yes: ("Try Again", { [weak self] in self?.update() }), no: ("Open Download Page", { [weak self] in self?.open(Updates.page(for: f.version)); self?.close() }))
        }
    }
    var onScreen = true       // tests keep it off the screen
    var isShown: Bool { window != nil }
    var content: NSView? { window?.contentView }
}

/// The icon, a line in bold, a line below it, a bar when something is going on, and up to two buttons.
@MainActor final class UpdateWindow: NSWindow {
    private let heading = NSTextField(labelWithString: ""), line = NSTextField(wrappingLabelWithString: ""), bar = NSProgressIndicator(), yes = NSButton(), no = NSButton()
    private var onYes: (() -> Void)?, onNo: (() -> Void)?

    init() {
        super.init(contentRect: NSRect(x: 0, y: 0, width: 440, height: 150), styleMask: [.titled, .closable], backing: .buffered, defer: false)
        title = "Spindle Update"; isReleasedWhenClosed = false; titlebarAppearsTransparent = true; titleVisibility = .hidden; isMovableByWindowBackground = true
        let icon = NSImageView(image: NSApp?.applicationIconImage ?? NSImage()); icon.imageScaling = .scaleProportionallyUpOrDown; icon.setAccessibilityElement(false)
        heading.font = .boldSystemFont(ofSize: 15); line.textColor = .secondaryLabelColor; line.isSelectable = false; bar.minValue = 0; bar.maxValue = 1; bar.style = .bar
        for (b, a) in [(yes, #selector(pressYes)), (no, #selector(pressNo))] { b.bezelStyle = .rounded; b.target = self; b.action = a; b.controlSize = .large }
        yes.keyEquivalent = "\r"; no.keyEquivalent = "\u{1b}"
        let gap = NSView(), buttons = NSStackView(views: [gap, no, yes]); buttons.spacing = 10
        let words = NSStackView(views: [heading, line, bar, buttons]); words.orientation = .vertical; words.alignment = .leading; words.spacing = 6; words.setCustomSpacing(14, after: line); words.setCustomSpacing(14, after: bar)
        let all = contentView!; for v in [icon, words] as [NSView] { v.translatesAutoresizingMaskIntoConstraints = false; all.addSubview(v) }
        NSLayoutConstraint.activate([
            all.widthAnchor.constraint(equalToConstant: 440), icon.widthAnchor.constraint(equalToConstant: 72), icon.heightAnchor.constraint(equalToConstant: 72), icon.leadingAnchor.constraint(equalTo: all.leadingAnchor, constant: 22), icon.topAnchor.constraint(equalTo: all.topAnchor, constant: 34),
            words.leadingAnchor.constraint(equalTo: icon.trailingAnchor, constant: 18), words.trailingAnchor.constraint(equalTo: all.trailingAnchor, constant: -22), words.topAnchor.constraint(equalTo: all.topAnchor, constant: 38), words.bottomAnchor.constraint(equalTo: all.bottomAnchor, constant: -20),
            buttons.widthAnchor.constraint(equalTo: words.widthAnchor), bar.widthAnchor.constraint(equalTo: words.widthAnchor), line.widthAnchor.constraint(equalTo: words.widthAnchor), all.heightAnchor.constraint(greaterThanOrEqualToConstant: 150),
        ])
    }
    func show(_ w: Updater.Words) {
        let said = heading.stringValue; heading.stringValue = w.title; line.stringValue = w.text; onYes = w.yes?.1; onNo = w.no?.1
        bar.isHidden = w.bar == nil; if let b = w.bar { bar.isIndeterminate = b == nil; if let b { bar.stopAnimation(nil); bar.doubleValue = b } else { bar.startAnimation(nil) } } else { bar.stopAnimation(nil) }
        yes.isHidden = w.yes == nil; yes.title = w.yes?.0 ?? ""; no.isHidden = w.no == nil; no.title = w.no?.0 ?? ""
        standardWindowButton(.closeButton)?.isEnabled = w.yes != nil || w.no != nil
        if said != w.title { NSAccessibility.post(element: self, notification: .announcementRequested, userInfo: [.announcement: "\(w.title) \(w.text)", .priority: NSAccessibilityPriorityLevel.high.rawValue]) }
        let top = frame.maxY; contentView!.layoutSubtreeIfNeeded(); setContentSize(contentView!.fittingSize); setFrameTopLeftPoint(NSPoint(x: frame.minX, y: top))
    }
    @objc private func pressYes() { onYes?() }
    @objc private func pressNo() { onNo?() }
}
