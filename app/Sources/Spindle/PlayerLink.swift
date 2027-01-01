import AppKit
import os
import SpindleCore

private let log = Logger(subsystem: "io.github.neutrino225.spindle", category: "player")

extension Player {
    var bundleID: String { self == .spotify ? "com.spotify.client" : "com.apple.Music" }
    var name: String { self == .spotify ? "Spotify" : "Apple Music" }
    var pid: pid_t? { NSRunningApplication.runningApplications(withBundleIdentifier: bundleID).first?.processIdentifier }
    var isRunning: Bool { pid != nil }
}

private func code(_ s: String) -> FourCharCode { s.utf8.reduce(0) { $0 << 8 | FourCharCode($1) } }

/// Asks a player for single values with native Apple events, off the main thread, one at a time.
/// Addressed to a running process, so it can never launch a player.
final class PlayerLink: Sendable {
    enum Failure: Error { case notRunning, denied, failed(Int) }
    private let queue = DispatchQueue(label: "players", qos: .utility)
    /// Told after every question whether macOS allowed it.
    private let access: @Sendable (Player, Bool) -> Void
    init(access: @escaping @Sendable (Player, Bool) -> Void) { self.access = access }

    /// One conversation with a player: `get` walks from the outside in, e.g. ["pTrk", "pnam"] is the current track's name.
    struct Session {
        let target: NSAppleEventDescriptor
        func get(_ path: String..., firstArtwork: Bool = false, of start: NSAppleEventDescriptor = .null()) throws -> NSAppleEventDescriptor? {
            var object = start
            for (i, p) in path.enumerated() {
                if firstArtwork && i == path.count - 1 { object = specifier("cArt", form: "indx", NSAppleEventDescriptor(int32: 1), in: object) }
                object = specifier("prop", form: "prop", NSAppleEventDescriptor(typeCode: code(p)), in: object)
            }
            let e = NSAppleEventDescriptor(eventClass: code("core"), eventID: code("getd"), targetDescriptor: target, returnID: AEReturnID(kAutoGenerateReturnID), transactionID: AETransactionID(kAnyTransactionID))
            e.setParam(object, forKeyword: code("----"))
            let reply: NSAppleEventDescriptor
            do { reply = try e.sendEvent(options: [.waitForReply, .neverInteract], timeout: 60) }
            catch { let n = (error as NSError).code; throw n == -1743 ? Failure.denied : .failed(n) }
            if let n = reply.paramDescriptor(forKeyword: code("errn"))?.int32Value, n != 0 { if n == -1743 { throw Failure.denied }; return nil }   // no such value
            return reply.paramDescriptor(forKeyword: code("----"))
        }
        /// Play or pause, as each player calls it.
        @discardableResult func tell(_ suite: String, _ word: String, _ things: [String: NSAppleEventDescriptor] = [:]) throws -> NSAppleEventDescriptor? {
            let e = NSAppleEventDescriptor(eventClass: code(suite), eventID: code(word), targetDescriptor: target, returnID: AEReturnID(kAutoGenerateReturnID), transactionID: AETransactionID(kAnyTransactionID))
            for (k, v) in things { e.setParam(v, forKeyword: code(k)) }
            do { return try e.sendEvent(options: [.waitForReply, .neverInteract], timeout: 10).paramDescriptor(forKeyword: code("----")) } catch { let n = (error as NSError).code; throw n == -1743 ? Failure.denied : .failed(n) }
        }
        func text(_ path: String...) throws -> String { path.count == 1 ? try get(path[0])?.stringValue ?? "" : try get(path[0], path[1])?.stringValue ?? "" }
        func specifier(_ want: String, form: String, _ data: NSAppleEventDescriptor, in container: NSAppleEventDescriptor) -> NSAppleEventDescriptor {
            let r = NSAppleEventDescriptor.record()
            r.setDescriptor(NSAppleEventDescriptor(typeCode: code(want)), forKeyword: code("want")); r.setDescriptor(NSAppleEventDescriptor(enumCode: code(form)), forKeyword: code("form"))
            r.setDescriptor(data, forKeyword: code("seld")); r.setDescriptor(container, forKeyword: code("from"))
            return r.coerce(toDescriptorType: code("obj "))!
        }
    }

    func ask<T: Sendable>(_ p: Player, _ body: @escaping @Sendable (Session) throws -> T) async throws -> T {
        try await withCheckedThrowingContinuation { c in
            queue.async { [access] in
                autoreleasepool {
                    guard let pid = p.pid else { return c.resume(throwing: Failure.notRunning) }
                    do { let r = try body(Session(target: NSAppleEventDescriptor(processIdentifier: pid))); access(p, true); c.resume(returning: r) }
                    catch { if case Failure.denied = error { access(p, false) }; c.resume(throwing: error) }
                }
            }
        }
    }

    /// Only ever because the user clicked the needle.
    func play(_ p: Player, _ on: Bool) async throws { try await ask(p) { _ = try $0.tell(p == .spotify ? "spfy" : "hook", on ? "Play" : "Paus") } }

    /// Puts on a record someone sent. False if this player has to be shown where it is instead.
    func play(_ r: Record, on p: Player) async throws -> Bool {
        try await ask(p) { s in
            if p == .spotify {
                if r.spotify.isEmpty { return false }
                try s.tell("spfy", "PCtx", ["----": NSAppleEventDescriptor(string: "spotify:track:" + r.spotify)]); return true
            }
            // Apple Music plays only what is in the library when it is asked from outside.
            let library = s.specifier("cLiP", form: "indx", NSAppleEventDescriptor(int32: 1), in: .null())
            guard let found = try s.tell("hook", "Srch", ["----": library, "pTrm": NSAppleEventDescriptor(string: r.title)]) else { return false }
            let all = found.descriptorType == code("list") ? (0..<min(20, found.numberOfItems)).compactMap { found.atIndex($0 + 1) } : [found]
            for t in all where r.isSame(as: Track(id: "", title: try s.get("pnam", of: t)?.stringValue ?? "", artist: try s.get("pArt", of: t)?.stringValue ?? "", album: "")) { try s.tell("hook", "Play", ["----": t]); return true }
            return false
        }
    }
    /// Where the cover of this song is, for the website. Only Spotify says.
    func coverAddress(_ t: Track) async -> String { (try? await ask(.spotify) { p in let u = try p.text("pTrk", "aUrl"); return try p.text("pTrk", "ID  ") == t.id ? u.replacing(/^http:/, with: "https:") : "" }) ?? "" }

    /// Where the player is in this song. Nil if it has moved on to another.
    func point(_ s: PlayerState) async -> PlayPoint? {
        guard let t = s.track, let p = try? await ask(s.player, { p -> PlayPoint? in
            guard try p.text("pTrk", "pnam") == t.title, let at = try p.get("pPos")?.doubleValue else { return nil }
            let time = CACurrentMediaTime(), long = try p.get("pTrk", "pDur")?.doubleValue
            log.notice("position \(at) length \(long ?? -1)")
            return PlayPoint(position: at, time: time, duration: long.flatMap(PlayPoint.seconds))
        }) else { return nil }
        return p
    }

    /// What the player is doing now, used once at launch.
    func state(_ p: Player) async throws -> PlayerState {
        try await ask(p) { s in
            let playing = try s.get("pPlS")?.enumCodeValue == code("kPSP"), id = try s.text("pTrk", p == .spotify ? "ID  " : "pPIS")
            guard !id.isEmpty else { return PlayerState(player: p, track: nil, isPlaying: false) }
            let key = p == .music ? UInt64(id, radix: 16).map { String(Int64(bitPattern: $0)) } ?? id : id   // same form as the notification
            return PlayerState(player: p, track: Track(id: key, title: try s.text("pTrk", "pnam"), artist: try s.text("pTrk", "pArt"), album: try s.text("pTrk", "pAlb")), isPlaying: playing)
        }
    }
}

struct PlayerArtwork: ArtworkSource {
    let link: PlayerLink

    func artwork(for s: PlayerState) async throws -> Data? {
        if let d = try await once(s) { return d }
        try await Task.sleep(for: .seconds(1.5))   // Apple Music can announce a track before its art is ready
        return try await once(s)
    }
    private func once(_ s: PlayerState) async throws -> Data? {
        guard let t = s.track else { return nil }
        switch s.player {
        case .spotify:
            let link = try await link.ask(.spotify) { p -> String in
                let u = try p.text("pTrk", "aUrl"); return try p.text("pTrk", "ID  ") == t.id ? u : ""   // still the same song?
            }
            guard var u = URLComponents(string: link), u.host != nil else { return nil }
            u.scheme = "https"
            let c = URLSessionConfiguration.ephemeral; c.timeoutIntervalForRequest = 10; c.urlCache = nil; c.httpCookieStorage = nil
            let session = URLSession(configuration: c); defer { session.finishTasksAndInvalidate() }   // keep no connection open
            let (d, resp) = try await session.data(from: u.url!)
            return (resp as? HTTPURLResponse)?.statusCode == 200 ? d : nil
        case .music:
            return try await link.ask(.music) { p in
                let d = try p.get("pTrk", "pRaw", firstArtwork: true)?.data
                return try p.text("pTrk", "pnam") == t.title && p.text("pTrk", "pAlb") == t.album ? d : nil
            }
        }
    }
}
