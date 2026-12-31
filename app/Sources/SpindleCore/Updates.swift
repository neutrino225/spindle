import Foundation

/// Asks GitHub now and then whether there is a newer Spindle. It only ever says so: nothing is downloaded or installed.
@MainActor public final class Updates {
    /// The newer version, such as "1.2.0".
    public private(set) var available: String? { didSet { if available != oldValue { onChange?() } } }
    public var onChange: (() -> Void)?
    /// Switched off, it asks nothing at all.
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
    private func stop() { first?.cancel(); daily?.invalidate(); daily = nil; available = nil }
    func look() async {
        guard isOn, let d = await fetch(), isOn else { return }      // offline: try again tomorrow
        available = Self.newer(than: version, in: d)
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
    private struct Release: Decodable { struct Asset: Decodable { let name, state: String }; let tag_name: String, draft, prerelease: Bool, assets: [Asset] }
    /// The version of this release, if it is finished, newer and has a download for the Mac.
    nonisolated static func newer(than mine: String, in d: Data) -> String? {
        guard let r = try? JSONDecoder().decode(Release.self, from: d), !r.draft, !r.prerelease, r.assets.contains(where: { $0.name == "Spindle.dmg" && $0.state == "uploaded" }),
              r.tag_name.hasPrefix("v"), let new = numbers(String(r.tag_name.dropFirst())), let old = numbers(mine), old.lexicographicallyPrecedes(new) else { return nil }
        return new.map(String.init).joined(separator: ".")
    }
    private nonisolated static func numbers(_ v: String) -> [Int]? {
        let p = v.split(separator: ".", omittingEmptySubsequences: false), n = p.compactMap { $0.count < 7 && $0.utf8.allSatisfy { (48...57).contains($0) } ? Int($0) : nil }
        return p.count == 3 && n.count == 3 ? n : nil
    }
}
