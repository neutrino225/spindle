import AppKit
import os
import SpindleCore

private let log = Logger(subsystem: "io.github.neutrino225.spindle", category: "records")

/// Records that people send each other. They travel in a link and are kept in one small file here, never anywhere else.
@MainActor final class Post {
    private let file: URL, link: PlayerLink
    private(set) var shelf: Shelf
    /// A record came, was played or was thrown away.
    var onChange: (() -> Void)?
    static let page = UserDefaults.standard.string(forKey: "recordPage") ?? "https://spindleapp.vercel.app/r"

    init(support: URL, link: PlayerLink) { file = support.appendingPathComponent("records.txt"); self.link = link; shelf = Shelf(text: (try? String(contentsOf: file, encoding: .utf8)) ?? "") }
    private func change(_ body: (inout Shelf) -> Void) { let old = shelf.all; body(&shelf); guard shelf.all != old else { return }; try? shelf.text.write(to: file, atomically: true, encoding: .utf8); onChange?() }
    func add(_ r: Record) { change { $0.add(r) } }
    func remove(_ r: Record) { change { $0.remove(r) } }
    /// True if a note should be seen landing.
    func played(_ t: Track) -> Bool { var any = false; change { any = $0.played(t) }; return any }

    /// Opens the page where a note is written. The song is in the part of the address that is never sent.
    func send(_ t: Track) {
        Task {
            let cover = t.id.hasPrefix("spotify:track:") ? await link.coverAddress(t) : ""
            guard let r = Record(track: t, cover: cover), let u = URL(string: Self.page + "#send&" + r.fragment) else { return }
            NSWorkspace.shared.open(u)
        }
    }
    /// In the player that is open, or the one that is installed. Only ever because the user clicked a record.
    func play(_ r: Record, preferring last: Player?) {
        let here = Player.allCases.filter { NSWorkspace.shared.urlForApplication(withBundleIdentifier: $0.bundleID) != nil }
        guard let p = [last].compactMap({ $0 }).first(where: \.isRunning) ?? here.first(where: \.isRunning) ?? here.first else { return }
        Task {
            if !p.isRunning, let app = NSWorkspace.shared.urlForApplication(withBundleIdentifier: p.bundleID) {
                let c = NSWorkspace.OpenConfiguration(); c.activates = false; _ = try? await NSWorkspace.shared.openApplication(at: app, configuration: c)
                for _ in 0..<15 { try? await Task.sleep(for: .seconds(1)); if (try? await link.state(p)) != nil { break } }
            }
            let ok = (try? await link.play(r, on: p)) ?? false; log.notice("a record is put on in \(p.rawValue, privacy: .public): \(ok)")
            if !ok, let u = Self.place(r, in: p) { NSWorkspace.shared.open(u) }
        }
    }
    /// The song inside the player's own app, or a search for it.
    static func place(_ r: Record, in p: Player) -> URL? {
        var words = CharacterSet.alphanumerics; words.insert(charactersIn: "-._~"); let q = (r.title + " " + r.artist).addingPercentEncoding(withAllowedCharacters: words) ?? ""
        switch p {
        case .spotify: return URL(string: r.spotify.isEmpty ? "spotify:search:" + q : "spotify:track:" + r.spotify)
        case .music: return URL(string: r.apple.isEmpty ? "music://music.apple.com/us/search?term=" + q : "music://music.apple.com/us/song/" + r.apple)
        }
    }
}
