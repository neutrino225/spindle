/// Whether the record may turn on one display.
public struct PowerPolicy: Equatable, Sendable {
    public var isPlaying, isVisible, displayAwake, lowPower, reduceMotion: Bool
    /// The record has had its turn for this song. Any running animation costs macOS about a tenth of a core.
    public var resting = false, pluggedIn = false, spinOnBattery = false
    public init(isPlaying: Bool = false, isVisible: Bool = true, displayAwake: Bool = true, lowPower: Bool = false, reduceMotion: Bool = false) {
        self.isPlaying = isPlaying; self.isVisible = isVisible; self.displayAwake = displayAwake; self.lowPower = lowPower; self.reduceMotion = reduceMotion
    }
    /// A soft change from one line of a song to the next, rather than a plain swap.
    public var mayFade: Bool { pluggedIn && !lowPower && !reduceMotion }
    /// The bars on the display move only while the record does.
    public var mayMove: Bool { isPlaying && isVisible && displayAwake && !lowPower && !reduceMotion && (pluggedIn || spinOnBattery || !resting) }
}

/// Says when the record should start turning: on play, and on each new song.
public struct SpinCue: Sendable {
    private var playing: Track?
    public init() {}
    public mutating func starts(_ s: PlayerState?) -> Bool {
        let new = s?.isPlaying == true ? s?.track : nil
        defer { playing = new }
        return new != nil && new != playing
    }
}

public struct Display: Sendable {
    let id: UInt32, isBuiltIn, isMain: Bool, pixels: Int
    public init(id: UInt32, isBuiltIn: Bool, isMain: Bool, pixels: Int) { self.id = id; self.isBuiltIn = isBuiltIn; self.isMain = isMain; self.pixels = pixels }
}
/// The one display to use: an external monitor if there is one, otherwise the laptop's own screen. With several monitors, not the main one.
public func chooseDisplay(_ all: [Display]) -> UInt32? {
    let external = all.filter { !$0.isBuiltIn }, pool = external.isEmpty ? all : external
    return pool.max { ($0.isMain ? 0 : 1, $0.pixels, $1.id) < ($1.isMain ? 0 : 1, $1.pixels, $0.id) }?.id
}

public func windowPlan(existing: Set<UInt32>, connected: Set<UInt32>) -> (add: Set<UInt32>, remove: Set<UInt32>) {
    (connected.subtracting(existing), existing.subtracting(connected))
}
