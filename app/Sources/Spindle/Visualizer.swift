import QuartzCore
import Foundation
import SpindleCore
import os

/// Listens while the record turns and says which dots of the display to light. Off, it does nothing at all.
@MainActor final class Visualizer {
    var onDots: (([Bool]) -> Void)?
    static var isPossible: Bool { if #available(macOS 14.4, *) { true } else { false } }
    private var player: Player?, ear: AnyObject?, tries: Task<Void, Never>?, started = 0.0, watching = false
    private let meter = Meter()

    /// True once it has listened for a while and heard only silence, which is how macOS says no.
    var hearsNothing: Bool { ear != nil && !meter.heard && CACurrentMediaTime() - started > 5 }

    func follow(_ p: Player?) {
        guard p != player else { return }
        player = p; stop()
        if p != nil { begin() } else { sink() }
    }
    private func stop() { tries?.cancel(); tries = nil; if #available(macOS 14.4, *) { (ear as? Ear)?.stop() }; ear = nil }

    private func begin() {
        guard #available(macOS 14.4, *), let player else { return }
        if !watching { watching = true; Ear.onNewOutput { [weak self] in MainActor.assumeIsolated { guard let self, self.player != nil else { return }; self.stop(); self.begin() } } }
        let app = player == .spotify ? "com.spotify.client" : "com.apple.Music", meter = meter, turn = meter.next()
        tries = Task { [weak self] in
            for wait in [0.0, 1, 2, 4, 8, 16] {       // the player may not have made a sound yet
                if wait > 0 { try? await Task.sleep(for: .seconds(wait), tolerance: .seconds(wait / 4)) }
                if Task.isCancelled { return }
                // Off the main thread: the first time, macOS holds this until the user has answered.
                let e = await Task.detached { () -> Ear? in
                    let e = Ear(); return e.start(app, perSecond: 16, hear: { sound, rate in
                        if let d = meter.hear(sound, rate, turn) { DispatchQueue.main.async { MainActor.assumeIsolated { if meter.isCurrent(turn) { self?.onDots?(d) } } } }
                    }) ? e : nil
                }.value
                if Task.isCancelled { e?.stop(); return }
                if let e, let self { ear = e; started = CACurrentMediaTime(); Logger(subsystem: "io.github.neutrino225.spindle", category: "visualizer").notice("listening"); return }
            }
        }
    }
    /// The bars fall as the needle lifts.
    private func sink() {
        let turn = meter.next()
        tries = Task { [weak self] in
            while !Task.isCancelled, let self, let d = meter.sink(turn) { onDots?(d); try? await Task.sleep(for: .milliseconds(62)) }
        }
    }

    /// The bars themselves, shared with the thread the sound arrives on.
    private final class Meter: Sendable {
        private struct State { var levels = Levels(), last: [Bool] = [], turn = 0, heard = false }
        private let state = OSAllocatedUnfairLock(initialState: State())
        var heard: Bool { state.withLock { $0.heard } }
        func next() -> Int { state.withLock { $0.turn += 1; $0.last = []; return $0.turn } }
        func isCurrent(_ t: Int) -> Bool { state.withLock { $0.turn == t } }
        /// The dots, if they are not the same as before.
        func hear(_ s: UnsafeBufferPointer<Float>, _ rate: Double, _ turn: Int) -> [Bool]? {
            state.withLockUnchecked { m in
                guard m.turn == turn else { return nil }
                if !m.heard { m.heard = s.contains { $0 != 0 } }
                m.levels.hear(s, rate: rate); let d = m.levels.dots; if d == m.last { return nil }; m.last = d; return d
            }
        }
        /// Nil once nothing is left to sink.
        func sink(_ turn: Int) -> [Bool]? {
            state.withLock { m in
                guard m.turn == turn, m.last.isEmpty || m.last.contains(true) else { return nil }
                m.levels.sink(0.062); m.last = m.levels.dots; return m.last
            }
        }
    }
}
