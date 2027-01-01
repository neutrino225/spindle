import AppKit
import SpindleCore

/// Hears about changes from the players themselves; never polls.
@MainActor final class PlayerWatcher {
    var onChange: ((PlayerState?) -> Void)?
    /// Everything the current player says, even when nothing above has changed: the song may have been moved or started again.
    var onWord: ((PlayerState, PlayPoint?) -> Void)?
    /// A refused player has become readable.
    var onGranted: (() -> Void)?
    var denied: Set<Player> { access.denied }
    var now: PlayerState? { playing.current }
    private var access = Access()
    private var playing = NowPlaying(), heard: Set<Player> = [], tokens: [NSObjectProtocol] = []
    private(set) lazy var link = PlayerLink { [weak self] p, ok in
        Task { @MainActor in if let self, self.access.note(p, allowed: ok) { self.onGranted?() } }
    }

    func start() {
        let center = DistributedNotificationCenter.default()
        for (name, p) in [("com.spotify.client.PlaybackStateChanged", Player.spotify), ("com.apple.Music.playerInfo", .music)] {
            tokens.append(center.addObserver(forName: .init(name), object: nil, queue: .main) { [weak self] n in
                let s = p == .spotify ? parseSpotify(n.userInfo ?? [:]) : parseMusic(n.userInfo ?? [:])
                let at = (n.userInfo?["Playback Position"] as? NSNumber).map { PlayPoint(position: $0.doubleValue, time: CACurrentMediaTime()) }     // only Spotify says
                MainActor.assumeIsolated { self?.heard.insert(p); self?.apply(s, at: at) }
            })
        }
        tokens.append(NSWorkspace.shared.notificationCenter.addObserver(forName: NSWorkspace.didTerminateApplicationNotification, object: nil, queue: .main) { [weak self] n in
            let id = (n.userInfo?[NSWorkspace.applicationUserInfoKey] as? NSRunningApplication)?.bundleIdentifier
            guard let p = Player.allCases.first(where: { $0.bundleID == id }) else { return }
            MainActor.assumeIsolated { self?.apply(PlayerState(player: p, track: nil, isPlaying: false)) }
        })
        for p in Player.allCases where p.isRunning { ask(p) }
    }
    /// Asks a running player for its current track. Also brings up macOS's permission prompt the first time.
    func ask(_ p: Player) {
        Task { if let s = try? await link.state(p), !heard.contains(p) { apply(s) } }
    }
    /// Checks refused players again, in case permission was granted in System Settings.
    func recheck() { for p in denied where p.isRunning { ask(p) } }
    private func apply(_ s: PlayerState, at p: PlayPoint? = nil) {
        let old = playing.current; playing.apply(s)
        guard let now = playing.current else { return }
        if now != old { onChange?(now) }
        if now != old || now.player == s.player { onWord?(now, now.player == s.player ? p : nil) }
    }
}
