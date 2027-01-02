import Foundation

/// Asks GitHub now and then whether there is a newer Spindle. It only says so; `UpdateInstaller` puts it in place when the user wants that.
@MainActor public final class Updates {
    /// The newer version, such as "1.2.0".
    public var available: String? { found?.version }
    public private(set) var found: Found? { didSet { if found != oldValue { onChange?() } } }
    /// A finished release: its version, and what its download for the Mac must look like.
    public struct Found: Equatable, Sendable {
        public let version: String, size: Int, sha256: String?
        public var file: URL { URL(string: "https://github.com/neutrino225/spindle/releases/download/v\(version)/Spindle.dmg")! }
    }
    public var onChange: (() -> Void)?
    /// Whether it looks by itself. Switched off, it only asks when told to.
    public var isOn: Bool { didSet { if isOn != oldValue { isOn ? start() : stop() } } }
    private let version: String, fetch: @Sendable () async -> Data?, wait: Duration
    private var first: Task<Void, Never>?, daily: NSBackgroundActivityScheduler?

    public init(version: String, isOn: Bool, wait: Duration = .seconds(10), fetch: @escaping @Sendable () async -> Data? = Updates.ask) {
        self.version = version; self.isOn = isOn; self.wait = wait; self.fetch = fetch
        if isOn { start() }
    }
    private func start() {
        first = Task { [weak self, wait] in if (try? await Task.sleep(for: wait, tolerance: .seconds(5))) != nil { await self?.look() } }
        let s = NSBackgroundActivityScheduler(identifier: "io.github.neutrino225.spindle.updates"); daily = s      // a stopped one cannot start again
        s.repeats = true; s.interval = 24 * 3600; s.tolerance = 6 * 3600; s.qualityOfService = .background       // macOS picks a cheap moment
        s.schedule { [weak self] done in let done = UncheckedDone(done); Task { @MainActor in await self?.look(); done.call(.finished) } }
    }
    private func stop() { first?.cancel(); daily?.invalidate(); daily = nil; found = nil }
    func look() async {
        guard isOn, let d = await fetch(), isOn else { return }      // offline: try again tomorrow
        found = Self.found(after: version, in: d)
    }
    public enum Answer: Equatable, Sendable { case newer(Found), current, none }
    /// Asks right now, because someone wants to know.
    public func check() async -> Answer {
        guard let d = await fetch(), let r = try? JSONDecoder().decode(Release.self, from: d), r.tag_name.hasPrefix("v"), Self.numbers(String(r.tag_name.dropFirst())) != nil else { return .none }
        found = Self.found(after: version, in: d); return found.map { .newer($0) } ?? .current
    }
    private struct UncheckedDone: @unchecked Sendable { let call: NSBackgroundActivityScheduler.CompletionHandler; init(_ c: @escaping NSBackgroundActivityScheduler.CompletionHandler) { call = c } }

    // MARK: GitHub

    private static let home = "neutrino225/spindle"
    public static func page(for version: String) -> URL { URL(string: "https://github.com/\(home)/releases/tag/v\(version)")! }
    public nonisolated static let ask: @Sendable () async -> Data? = {
        let c = URLSessionConfiguration.ephemeral; c.timeoutIntervalForRequest = 15; c.urlCache = nil; c.httpCookieStorage = nil
        let session = URLSession(configuration: c); defer { session.finishTasksAndInvalidate() }
        var r = URLRequest(url: URL(string: "https://api.github.com/repos/neutrino225/spindle/releases/latest")!); r.setValue("Spindle", forHTTPHeaderField: "User-Agent")
        guard let (d, a) = try? await session.data(for: r), (a as? HTTPURLResponse)?.statusCode == 200 else { return nil }
        return d
    }
    private struct Release: Decodable { struct Asset: Decodable { let name, state: String, size: Int?, digest: String? }; let tag_name: String, draft, prerelease: Bool, assets: [Asset] }
    /// The version of this release, if it is finished, newer and has a download for the Mac.
    nonisolated static func newer(than mine: String, in d: Data) -> String? { found(after: mine, in: d)?.version }
    nonisolated static func found(after mine: String, in d: Data) -> Found? {
        guard let r = try? JSONDecoder().decode(Release.self, from: d), !r.draft, !r.prerelease, let file = r.assets.first(where: { $0.name == "Spindle.dmg" && $0.state == "uploaded" }),
              r.tag_name.hasPrefix("v"), let new = numbers(String(r.tag_name.dropFirst())), let old = numbers(mine), old.lexicographicallyPrecedes(new) else { return nil }
        let sum = file.digest.flatMap { $0.hasPrefix("sha256:") ? String($0.dropFirst(7)).lowercased() : nil }.flatMap { $0.count == 64 && $0.allSatisfy(\.isHexDigit) ? $0 : nil }
        return Found(version: new.map(String.init).joined(separator: "."), size: file.size ?? 0, sha256: sum)
    }
    private nonisolated static func numbers(_ v: String) -> [Int]? {
        let p = v.split(separator: ".", omittingEmptySubsequences: false), n = p.compactMap { $0.count < 7 && $0.utf8.allSatisfy { (48...57).contains($0) } ? Int($0) : nil }
        return p.count == 3 && n.count == 3 ? n : nil
    }
}
