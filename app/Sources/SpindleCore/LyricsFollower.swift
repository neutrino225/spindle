import QuartzCore

/// Where a player was in the song at one moment, on the clock of `CACurrentMediaTime`.
public struct PlayPoint: Equatable, Sendable {
    public let position, time: Double, duration: Double?
    public init(position: Double, time: Double, duration: Double? = nil) { self.position = position; self.time = time; self.duration = duration }
    /// A song's length in seconds. Spotify has given it both in seconds and in thousandths, and no song lasts three hours.
    public static func seconds(_ length: Double) -> Double? { length <= 0 ? nil : length > 10_000 ? length / 1000 : length }
}

/// Keeps the words in step with the music. It sleeps until the next line is due, and does nothing at all while paused or out of sight.
@MainActor public final class LyricsFollower {
    /// Nil when there are no words for this song, and empty when nobody is singing.
    public private(set) var words: String?
    public var onChange: ((String?) -> Void)?
    /// Whether anybody can see the words. No song is looked up until then.
    public var isShowing = false { didSet { if isShowing != oldValue { restart() } } }
    private let source: LyricsSource, ask: @Sendable (PlayerState) async -> PlayPoint?, patience: Duration
    private var state: PlayerState?, point: PlayPoint?, known: [(track: Track, lyrics: Lyrics?)] = [], work: Task<Void, Never>?
    private static let early = 0.15, trust = 10.0, kept = 8     // seconds, seconds, songs

    public init(source: LyricsSource, patience: Duration = .milliseconds(700), ask: @escaping @Sendable (PlayerState) async -> PlayPoint?) {
        self.source = source; self.patience = patience; self.ask = ask
    }

    /// This song was looked up, and has no timed words.
    public var isMissing: Bool { known.contains { $0.track == state?.track && $0.lyrics == nil } }
    /// Call this for everything a player says, even when the song is the same: it may have jumped. `at` is where the player says it is.
    public func follow(_ s: PlayerState?, at p: PlayPoint? = nil) {
        if s?.track != state?.track { set(nil) }
        state = s; point = p; restart()
    }
    /// Takes the words away, for when lyrics are switched off.
    public func clear() { set(nil); known = [] }

    private func restart() {
        work?.cancel(); work = nil
        guard isShowing, let s = state, s.isPlaying, let track = s.track, track.isSong else { return }
        work = Task { [weak self] in await self?.run(s, track) }
    }
    private func run(_ s: PlayerState, _ track: Track) async {
        await locate(s); if Task.isCancelled { return }
        guard let l = await find(track), !Task.isCancelled else { if !Task.isCancelled { set(nil) }; return }
        while let p = point {
            let here = p.position + CACurrentMediaTime() - p.time + Self.early, now = l.at(here)
            set(now.text)
            guard let next = now.next, (try? await Task.sleep(for: .seconds(max(0.02, next - here)), tolerance: .milliseconds(50))) != nil else { return }
            if CACurrentMediaTime() - p.time > Self.trust { await locate(s); if Task.isCancelled { return } }   // awake anyway, so see whether it was moved
        }
        set(nil)    // no way to tell where the song is
    }
    private func locate(_ s: PlayerState) async { let p = await ask(s); if !Task.isCancelled, let p { point = p } }

    private func find(_ t: Track) async -> Lyrics? {
        if let k = known.first(where: { $0.track == t }) { return k.lyrics }
        guard (try? await Task.sleep(for: patience)) != nil else { return nil }      // skipping past songs asks for none of them
        for wait in [4, 40, 0] {
            do {
                let l = try await source.lyrics(for: t, duration: point?.duration)
                if !Task.isCancelled { known = (known + [(t, l)]).suffix(Self.kept) }
                return l
            } catch {       // a hiccup, or offline: twice more, then not until something changes
                guard wait > 0, (try? await Task.sleep(for: patience * wait, tolerance: .seconds(1))) != nil else { return nil }
            }
        }
        return nil
    }
    private func set(_ w: String?) { if w != words { words = w; onChange?(w) } }
}
