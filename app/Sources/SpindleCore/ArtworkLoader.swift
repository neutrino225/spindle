import CoreGraphics
import CryptoKit
import Foundation
import ImageIO
import UniformTypeIdentifiers

public protocol ArtworkSource: Sendable { func artwork(for s: PlayerState) async throws -> Data? }

public enum Artwork: Equatable, @unchecked Sendable {   // CGImage is immutable
    case cover(CGImage)
    case paper          // nothing usable: show a plain sleeve
    case superseded     // a newer request started; ignore this one
}

public actor ArtworkLoader {
    private let source: ArtworkSource, dir: URL, limit: Int
    private var newest = 0
    public init(source: ArtworkSource, cacheDir: URL, limit: Int = 50) {
        self.source = source; dir = cacheDir; self.limit = limit
        try? FileManager.default.createDirectory(at: cacheDir, withIntermediateDirectories: true)
    }

    public func load(_ s: PlayerState) async -> Artwork {
        newest += 1; let mine = newest
        guard let key = s.coverKey else { return .paper }
        let file = dir.appendingPathComponent(SHA256.hash(data: Data(key.utf8)).map { String(format: "%02x", $0) }.joined() + ".jpg")
        if let d = try? Data(contentsOf: file), let i = Self.decode(d) {
            try? FileManager.default.setAttributes([.modificationDate: Date()], ofItemAtPath: file.path)
            return .cover(i)
        }
        let data = try? await source.artwork(for: s)
        guard mine == newest else { return .superseded }
        guard let data, let image = Self.decode(data) else { return .paper }
        save(image, to: file)
        return .cover(image)
    }

    static func decode(_ d: Data) -> CGImage? {
        guard let src = CGImageSourceCreateWithData(d as CFData, nil) else { return nil }
        return CGImageSourceCreateThumbnailAtIndex(src, 0, [kCGImageSourceCreateThumbnailFromImageAlways: true, kCGImageSourceThumbnailMaxPixelSize: 720,
                                                            kCGImageSourceCreateThumbnailWithTransform: true, kCGImageSourceShouldCacheImmediately: true] as CFDictionary)
    }

    private func save(_ i: CGImage, to file: URL) {
        let d = NSMutableData()
        guard let o = CGImageDestinationCreateWithData(d, UTType.jpeg.identifier as CFString, 1, nil) else { return }
        CGImageDestinationAddImage(o, i, [kCGImageDestinationLossyCompressionQuality: 0.92] as CFDictionary)
        guard CGImageDestinationFinalize(o), (try? (d as Data).write(to: file, options: .atomic)) != nil else { return }
        let fm = FileManager.default
        let all = (try? fm.contentsOfDirectory(at: dir, includingPropertiesForKeys: [.contentModificationDateKey])) ?? []
        guard all.count > limit else { return }
        let dated = all.map { ($0, (try? $0.resourceValues(forKeys: [.contentModificationDateKey]).contentModificationDate) ?? .distantPast) }
        for (u, _) in dated.sorted(by: { $0.1 > $1.1 }).dropFirst(limit) { try? fm.removeItem(at: u) }
    }
}
