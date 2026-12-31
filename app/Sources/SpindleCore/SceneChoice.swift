import Foundation

/// One scene the user can put on the desktop: a folder holding an export for each display shape.
public struct SceneChoice: Equatable, Sendable {
    public let id: String, directory: URL
    private static let known = [("gold", "Golden Hour"), ("rain", "Rainy Night"), ("dusk", "Lamplight")]
    public var title: String { Self.known.first { $0.0 == id }?.1 ?? id.capitalized }

    public static func available(in root: URL) -> [SceneChoice] {
        let fm = FileManager.default, order = known.map(\.0)
        let all = ((try? fm.contentsOfDirectory(at: root, includingPropertiesForKeys: nil)) ?? []).filter { d in
            ((try? fm.contentsOfDirectory(atPath: d.path)) ?? []).contains { $0.split(separator: "x").compactMap { Int($0) }.count == 2 }
        }
        return all.map { SceneChoice(id: $0.lastPathComponent, directory: $0) }
            .sorted { (order.firstIndex(of: $0.id) ?? 99, $0.id) < (order.firstIndex(of: $1.id) ?? 99, $1.id) }
    }
    /// Rainy Night took the place of Night City ("city") in 1.3.
    public static func pick(_ saved: String?, from all: [SceneChoice]) -> SceneChoice? { all.first { $0.id == (saved == "city" ? "rain" : saved) } ?? all.first }
}
