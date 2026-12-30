import CoreGraphics

/// What has to be drawn again.
public struct Parts: OptionSet, Sendable {
    public let rawValue: Int
    public init(rawValue: Int) { self.rawValue = rawValue }
    public static let cover = Parts(rawValue: 1), pile = Parts(rawValue: 2), display = Parts(rawValue: 4), all: Parts = [.cover, .pile, .display]
}

/// Decides which cover is on the stand and which is on the pile.
@MainActor public final class CoverKeeper {
    public private(set) var art: CGImage?, pile: CGImage?
    /// The song named on the display. It changes together with the cover.
    public private(set) var track: Track?
    public var onChange: ((Parts) -> Void)?
    private let loader: ArtworkLoader
    private var latest: PlayerState?, shownKey: String?, loadingKey: String?, generation = 0
    public init(loader: ArtworkLoader, pile: CGImage?) { self.loader = loader; self.pile = pile }

    public func follow(_ s: PlayerState) {
        guard let key = s.coverKey else { return }
        latest = s
        if key == loadingKey { return }
        if key == shownKey { generation += 1; loadingKey = nil; set(art, s.track); return }   // back to what is showing: drop the load in between
        load(s, key)
    }
    /// Tries again if there is no cover, for example after permission was granted.
    public func retry() { if shownKey == nil, loadingKey == nil, let latest { follow(latest) } }

    private func load(_ s: PlayerState, _ key: String) {
        generation += 1; loadingKey = key; let mine = generation
        Task {
            let r = await loader.load(s)
            guard mine == generation else { return }
            loadingKey = nil
            switch r {
            case .cover(let c): shownKey = key; set(c, latest?.track)
            case .superseded: if let latest { follow(latest) }
            case .paper:
                // The player may have moved to another track of this album before we could ask it.
                if let latest, latest.coverKey == key, latest.track != s.track { load(latest, key) } else { shownKey = nil; set(nil, latest?.track) }
            }
        }
    }
    private func set(_ new: CGImage?, _ song: Track?) {
        var changed: Parts = []
        if new !== art {
            changed.insert(.cover)
            if let art { pile = art; changed.insert(.pile) }
            art = new
        }
        if song != track { track = song; changed.insert(.display) }
        if !changed.isEmpty { onChange?(changed) }
    }
}

/// Runs one redraw at a time and folds any requests made meanwhile into one more.
@MainActor public final class Redrawer {
    private let work: @MainActor (_ parts: Parts, _ animated: Bool) async -> Void
    private var parts: Parts = [], animated = false, running = false
    public init(_ work: @escaping @MainActor (_ parts: Parts, _ animated: Bool) async -> Void) { self.work = work }
    public func request(_ p: Parts, animated a: Bool) {
        parts.formUnion(p); animated = a
        guard !running else { return }
        running = true
        Task {
            while !parts.isEmpty { let (p, a) = (parts, animated); parts = []; await work(p, a) }
            running = false
        }
    }
}

/// Which players macOS will not let the app read.
public struct Access: Sendable {
    public private(set) var denied: Set<Player> = []
    public init() {}
    /// Returns true when a refused player has just become readable.
    public mutating func note(_ p: Player, allowed: Bool) -> Bool {
        if allowed { return denied.remove(p) != nil }
        denied.insert(p); return false
    }
}
