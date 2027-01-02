import CryptoKit
import Foundation
import Security

/// Puts a newer Spindle where this one is. The download must be exactly the file GitHub described, and the app inside must be whole.
/// Until the last step nothing of the old one is touched, and that step happens all at once.
public enum UpdateInstaller {
    public struct Problem: LocalizedError { let words: String; public var errorDescription: String? { words } }

    /// False where an app cannot be replaced: opened straight from the disk image, or in a folder that is not the user's to change.
    public static func canReplace(_ app: URL) -> Bool {
        let p = app.path, f = FileManager.default
        return app.pathExtension == "app" && !p.contains("/AppTranslocation/") && f.isWritableFile(atPath: p) && f.isWritableFile(atPath: app.deletingLastPathComponent().path)
    }
    /// How much of the download is here, from 0 to 1. Nothing once all of it is, and the new one is being put in place.
    public typealias Progress = @Sendable (Double?) -> Void
    public static func install(_ new: Updates.Found, over app: URL, anyNetwork: Bool, from file: URL? = nil, progress: @escaping Progress = { _ in }) async throws {
        guard let sum = new.sha256 else { throw Problem(words: "GitHub didn’t say how to check the download.") }
        let f = FileManager.default, desk = try f.url(for: .itemReplacementDirectory, in: .userDomainMask, appropriateFor: app, create: true); defer { try? f.removeItem(at: desk) }
        let image = desk.appendingPathComponent("Spindle.dmg"); try await download(file ?? new.file, to: image, anyNetwork: anyNetwork, progress: progress); try Task.checkCancellation(); progress(nil)
        guard try digest(of: image) == sum else { throw Problem(words: "The download was damaged.") }
        let mine = Bundle(url: app)?.bundleIdentifier
        try await Task.detached {
            let disk = desk.appendingPathComponent("disk"), fresh = desk.appendingPathComponent("Spindle.app"); try FileManager.default.createDirectory(at: disk, withIntermediateDirectories: true)
            guard run("/usr/bin/hdiutil", ["attach", image.path, "-readonly", "-nobrowse", "-noautoopen", "-mountpoint", disk.path]) else { throw Problem(words: "The download couldn’t be opened.") }
            let copied = run("/usr/bin/ditto", [disk.appendingPathComponent("Spindle.app").path, fresh.path])
            if !run("/usr/bin/hdiutil", ["detach", disk.path]) { _ = run("/usr/bin/hdiutil", ["detach", disk.path, "-force"]) }
            guard copied else { throw Problem(words: "There may not be enough room on this disk.") }
            let info = NSDictionary(contentsOf: fresh.appendingPathComponent("Contents/Info.plist"))
            guard let mine, info?["CFBundleIdentifier"] as? String == mine, info?["CFBundleShortVersionString"] as? String == new.version, isWhole(fresh) else { throw Problem(words: "The download wasn’t the Spindle it should be.") }
            guard renamex_np(fresh.path, app.path, UInt32(RENAME_SWAP)) == 0 else { throw Problem(words: "Your Mac wouldn’t let Spindle replace itself.") }      // the two change places at once
        }.value
    }
    /// Opens the app again as soon as this one has quit.
    public static func reopen(_ app: URL) {
        let p = Process(); p.executableURL = URL(fileURLWithPath: "/bin/sh")
        p.arguments = ["-c", "while /bin/kill -0 \"$0\" 2>/dev/null; do /bin/sleep 0.2; done; exec /usr/bin/open \"$1\"", String(ProcessInfo.processInfo.processIdentifier), app.path]; try? p.run()
    }

    /// Passes on how far a download is, in steps of a hundredth.
    private final class Watch: NSObject, URLSessionTaskDelegate, @unchecked Sendable {
        let tell: Progress; private var eye: NSKeyValueObservation?, last = 0; init(_ t: @escaping Progress) { tell = t }
        func urlSession(_: URLSession, didCreateTask t: URLSessionTask) { eye = t.progress.observe(\.fractionCompleted) { [weak self] p, _ in guard let self else { return }; let n = Int(p.fractionCompleted * 100); if n > last { last = n; tell(Double(n) / 100) } } }
    }
    private static func download(_ from: URL, to: URL, anyNetwork: Bool, progress: @escaping Progress) async throws {
        let c = URLSessionConfiguration.ephemeral; c.urlCache = nil; c.httpCookieStorage = nil; c.timeoutIntervalForRequest = 30; c.allowsExpensiveNetworkAccess = anyNetwork; c.allowsConstrainedNetworkAccess = anyNetwork
        let s = URLSession(configuration: c); defer { s.finishTasksAndInvalidate() }
        guard let (part, a) = try? await s.download(from: from, delegate: Watch(progress)), (a as? HTTPURLResponse)?.statusCode ?? 200 == 200 else { throw Problem(words: "The download didn’t arrive.") }
        try FileManager.default.moveItem(at: part, to: to)
    }
    static func digest(of file: URL) throws -> String {
        let h = try FileHandle(forReadingFrom: file); defer { try? h.close() }; var s = SHA256()
        while let d = try h.read(upToCount: 1 << 20), !d.isEmpty { s.update(data: d) }
        return s.finalize().map { String(format: "%02x", $0) }.joined()
    }
    /// Its signature matches everything inside it.
    private static func isWhole(_ app: URL) -> Bool {
        var c: SecStaticCode?; guard SecStaticCodeCreateWithPath(app as CFURL, [], &c) == errSecSuccess, let c else { return false }
        return SecStaticCodeCheckValidity(c, SecCSFlags(rawValue: kSecCSCheckAllArchitectures | kSecCSStrictValidate | kSecCSCheckNestedCode), nil) == errSecSuccess
    }
    private static func run(_ tool: String, _ a: [String]) -> Bool {
        let p = Process(); p.executableURL = URL(fileURLWithPath: tool); p.arguments = a; p.standardOutput = FileHandle.nullDevice; p.standardError = FileHandle.nullDevice; p.standardInput = FileHandle.nullDevice
        guard (try? p.run()) != nil else { return false }; p.waitUntilExit(); return p.terminationStatus == 0
    }
}
