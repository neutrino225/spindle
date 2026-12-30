import Foundation

/// The record's angle over time: a steady change of speed, then constant speed.
/// Lets the app know the angle at any moment without watching the animation.
public struct Spin: Equatable, Sendable {
    public static let full = -2 * Double.pi / 1.8   // 33 1/3 rpm, clockwise seen from above
    public static let still = Spin(start: 0, angle: 0, from: 0, to: 0, ramp: 0)
    public let start, angle, from, to, ramp: Double

    public func velocity(at t: Double) -> Double {
        guard ramp > 0, t < start + ramp else { return to }
        return from + (to - from) * max(0, t - start) / ramp
    }
    public func angle(at t: Double) -> Double {
        let e = max(0, t - start), r = min(e, ramp)
        return angle + (ramp > 0 ? from * r + (to - from) * r * r / (2 * ramp) : 0) + to * max(0, e - ramp)
    }
    public func changing(to v: Double, at t: Double, fullRamp: Double) -> Spin {
        let now = velocity(at: t)
        return Spin(start: t, angle: angle(at: t).truncatingRemainder(dividingBy: 2 * .pi), from: now, to: v, ramp: fullRamp * abs(v - now) / abs(Self.full))
    }
}
