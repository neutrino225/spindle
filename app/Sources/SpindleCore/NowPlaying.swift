import Foundation

public enum Player: String, Sendable, CaseIterable { case spotify, music }

public struct Track: Equatable, Sendable {
    public let id, title, artist, album: String
    public init(id: String, title: String, artist: String, album: String) { self.id = id; self.title = title; self.artist = artist; self.album = album }
}

public struct PlayerState: Equatable, Sendable {
    public let player: Player
    public let track: Track?
    public let isPlaying: Bool
    public init(player: Player, track: Track?, isPlaying: Bool) { self.player = player; self.track = track; self.isPlaying = isPlaying }

    /// Identifies the cover: the album, or the track itself when it has no album name.
    public var coverKey: String? {
        guard let t = track else { return nil }
        return t.album.isEmpty ? "\(player.rawValue)|\(t.id)" : "\(player.rawValue)|\(t.artist)|\(t.album)"
    }
}

/// Merges both players. The one that started playing last wins.
public struct NowPlaying {
    public private(set) var current: PlayerState?
    private var latest: [Player: PlayerState] = [:]
    private var order: [Player] = []   // playing players, most recently started last
    public init() {}

    public mutating func apply(_ new: PlayerState) {
        // A player that quits reports no track: keep its last cover on the stand.
        let s = new.track == nil && !new.isPlaying ? PlayerState(player: new.player, track: latest[new.player]?.track, isPlaying: false) : new
        latest[s.player] = s
        if !s.isPlaying { order.removeAll { $0 == s.player } } else if !order.contains(s.player) { order.append(s.player) }
        if let winner = order.last { current = latest[winner] }
        else if current == nil || current?.player == s.player { current = s }
    }
}

private func parse(_ player: Player, _ info: [AnyHashable: Any], idKey: String) -> PlayerState {
    func text(_ k: String) -> String { info[k].map { "\($0)" } ?? "" }
    let id = text(idKey), title = text("Name")
    let track = id.isEmpty && title.isEmpty ? nil : Track(id: id.isEmpty ? title : id, title: title, artist: text("Artist"), album: text("Album"))
    return PlayerState(player: player, track: track, isPlaying: text("Player State") == "Playing")
}
public func parseSpotify(_ info: [AnyHashable: Any]) -> PlayerState { parse(.spotify, info, idKey: "Track ID") }
public func parseMusic(_ info: [AnyHashable: Any]) -> PlayerState { parse(.music, info, idKey: "PersistentID") }
