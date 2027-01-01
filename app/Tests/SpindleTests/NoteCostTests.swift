import QuartzCore
import XCTest
@testable import SpindleCore

@MainActor final class NoteCostTests: XCTestCase {
    /// What is really in use. The system takes its time to take back the rest.
    private func inUse() -> Double { var s = malloc_statistics_t(); malloc_zone_statistics(nil, &s); return Double(s.size_in_use) / 1048576 }
    /// A note is drawn once and then costs nothing but its picture, however many came before it.
    func testManyNotesCostNoMoreThanOne() async throws {
        let v = try SceneView(assets: SceneAssets(directory: NoteTests.rooms.appendingPathComponent("dusk/1920x1080"))); v.frame = CGRect(x: 0, y: 0, width: 1920, height: 1080); v.layoutSubtreeIfNeeded()
        let empty = inUse(); var held: [Double] = [], most = 0.0, ms = 0.0
        for round in 1...30 {
            let t = Date(); var p = await v.drawNote(Record("t=x&n=Note%20number%20\(round)%20for%20you.&b=Maya")!, older: 2, landing: true); ms += Date().timeIntervalSince(t) * 1000
            most = max(most, inUse() - empty); v.note(p, animated: false); p = nil; CATransaction.flush(); try await Task.sleep(for: .milliseconds(20)); held.append(inUse() - empty)
        }
        print(String(format: "NOTE %.0f ms to draw, %.1f MB while it lands, %.1f MB once it lies there, %.1f MB after thirty", ms / 30, most, held[0], held[29]))
        XCTAssertLessThan(held[29], held[2] + 2); XCTAssertLessThan(held[29], 8)
    }
}
