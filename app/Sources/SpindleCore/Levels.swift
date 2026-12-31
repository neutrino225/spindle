import Accelerate
import Foundation

/// Turns sound into ten bars, low notes on the left, each with a dot that marks its last peak and drifts down.
/// Heights run from 0 to 1. The sound itself is forgotten as soon as it is measured.
public struct Levels: Sendable {
    public static let bands = 10, width = bands * 3, height = 13
    private static let size = 1024, floor: Float = 0.5
    private(set) var bars = [Float](repeating: 0, count: bands), peaks = [Float](repeating: 0, count: bands)
    private var loudest = [Float](repeating: floor, count: bands), recent = [Float](repeating: 0, count: size)
    /// Where each bar's pitches start: 45 Hz to 8 kHz, each bar the same number of octaves wide.
    private static let edges = (0...bands).map { 45 * pow(180, Double($0) / Double(bands)) }
    private static let window = (0..<size).map { Float(0.5 - 0.5 * cos(2 * Double.pi * Double($0) / Double(size))) }
    nonisolated(unsafe) private static let fourier = vDSP_create_fftsetup(10, FFTRadix(kFFTRadix2))!      // only ever read
    public init() {}

    /// The next piece of sound. Called about 16 times a second.
    public mutating func hear(_ sound: UnsafeBufferPointer<Float>, rate: Double) {
        guard rate > 0, !sound.isEmpty else { return }
        let step = max(1, Int((rate / 24000).rounded())), n = Self.size, new = min(n, sound.count / step), r = rate / Double(step)
        recent.replaceSubrange(0..<n - new, with: Array(recent[new...]))
        for i in 0..<new {
            var v: Float = 0; for k in 0..<step { v += sound[sound.count - (new - i) * step + k] }
            recent[n - new + i] = v.isFinite ? v / Float(step) : 0
        }
        let dt = Float(Double(sound.count) / rate), power = spectrum()
        for b in 0..<Self.bands {
            let lo = max(1, Int(Self.edges[b] * Double(n) / r)), hi = min(n / 2, max(lo + 1, Int((Self.edges[b + 1] * Double(n) / r).rounded(.up))))
            var e: Float = 0; for k in lo..<max(lo + 1, hi) where k < n / 2 { e = max(e, power[k]) }
            e = e.squareRoot()
            loudest[b] = max(e, loudest[b] * pow(0.94, dt), Self.floor)        // follows how loud the song is, slowly
            let v = pow(e / loudest[b], 0.7)
            bars[b] = v > bars[b] ? bars[b] + (v - bars[b]) * 0.8 : max(v, bars[b] - 1.95 * dt); peaks[b] = max(bars[b], peaks[b] - 0.675 * dt)
        }
    }
    /// The music stopped: everything sinks.
    public mutating func sink(_ dt: Float) { for b in 0..<Self.bands { bars[b] = max(0, bars[b] - 1.95 * dt); peaks[b] = max(bars[b], peaks[b] - 1.35 * dt) } }

    /// Lit dots, top row first.
    public var dots: [Bool] {
        var d = [Bool](repeating: false, count: Self.width * Self.height)
        for b in 0..<Self.bands {
            let h = Int((bars[b] * 9).rounded()), top = Int((peaks[b] * 10).rounded())
            for y in 0..<h { d[(11 - y) * Self.width + b * 3] = true; d[(11 - y) * Self.width + b * 3 + 1] = true }
            if top > 0 { d[(11 - top) * Self.width + b * 3] = true; d[(11 - top) * Self.width + b * 3 + 1] = true }
        }
        return d
    }

    /// How strong each pitch is, squared.
    private func spectrum() -> [Float] {
        let half = Self.size / 2; var x = vDSP.multiply(recent, Self.window), re = [Float](repeating: 0, count: half), im = re, out = re
        re.withUnsafeMutableBufferPointer { r in im.withUnsafeMutableBufferPointer { i in
            var z = DSPSplitComplex(realp: r.baseAddress!, imagp: i.baseAddress!)
            x.withUnsafeMutableBytes { vDSP_ctoz($0.bindMemory(to: DSPComplex.self).baseAddress!, 2, &z, 1, vDSP_Length(half)) }
            vDSP_fft_zrip(Self.fourier, &z, 1, 10, FFTDirection(FFT_FORWARD)); vDSP_zvmags(&z, 1, &out, 1, vDSP_Length(half))
        } }
        return vDSP.multiply(0.25, out)       // Apple's version comes out twice as large
    }
}
