import CoreGraphics

/// Where the arm lies in the pictures of each room, so that it can be clicked. In parts of the arm's rectangle, from the top left.
public enum Needle {
    struct Arm { let pivot, resting, playing: CGPoint }
    static let arms = ["dusk": Arm(pivot: .init(x: 0.63, y: 0.34), resting: .init(x: 0.72, y: 0.78), playing: .init(x: 0.16, y: 0.73)),
                       "gold": Arm(pivot: .init(x: 0.635, y: 0.33), resting: .init(x: 0.76, y: 0.73), playing: .init(x: 0.26, y: 0.68)),
                       "rain": Arm(pivot: .init(x: 0.47, y: 0.31), resting: .init(x: 0.62, y: 0.73), playing: .init(x: 0.18, y: 0.70))]
    /// A little wider than the arm itself, and wider still around its head. The origin is the bottom left of `size`.
    public static func shape(room: String, down: Bool, in size: CGSize) -> CGPath? {
        guard let a = arms[room] else { return nil }
        func at(_ p: CGPoint) -> CGPoint { CGPoint(x: p.x * size.width, y: (1 - p.y) * size.height) }
        let line = CGMutablePath(), head = at(down ? a.playing : a.resting), r = size.width * 0.095; line.move(to: at(a.pivot)); line.addLine(to: head)
        return line.copy(strokingWithWidth: size.width * 0.085, lineCap: .round, lineJoin: .round, miterLimit: 1).union(CGPath(ellipseIn: CGRect(x: head.x - r, y: head.y - r * 0.75, width: 2 * r, height: 1.5 * r), transform: nil))
    }
}

/// Keeps the arm and the player in agreement when either of them starts or stops the music.
public struct NeedleState: Equatable, Sendable {
    public enum Move: Equatable, Sendable { case none, drop, lift(pause: Bool) }
    private var heard = false, stopped = -Double.infinity
    /// What the arm was put to by hand, until the player agrees.
    public private(set) var asked: Bool?
    private var told = false
    public init() {}
    public var isDown: Bool { asked ?? heard }

    /// The arm was clicked.
    public mutating func touch() -> Move {
        if !isDown { asked = true; told = false; return .drop }
        let pause = heard || told; asked = pause ? false : nil; told = false; return .lift(pause: pause)
    }
    /// The player has been told to play.
    public mutating func toldToPlay() { told = true }
    /// The player did not do as it was told, so the arm goes back to what is true.
    public mutating func giveUp() { asked = nil; told = false }
    /// True if the music began by itself, from silence: the needle should be heard landing. Players may stop for a moment between two songs.
    public mutating func player(isPlaying on: Bool, at t: Double) -> Bool {
        let began = on && !heard && asked == nil && t - stopped > 1.5
        if heard, !on { stopped = t }
        heard = on; if asked == on { asked = nil; told = false }
        return began
    }
}
