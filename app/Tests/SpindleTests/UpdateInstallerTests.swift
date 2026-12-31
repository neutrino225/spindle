import XCTest
@testable import SpindleCore

final class UpdateInstallerTests: XCTestCase {
    var desk: URL!, app: URL!
    override func setUpWithError() throws {
        desk = FileManager.default.temporaryDirectory.appendingPathComponent("spindle-update-\(UUID().uuidString)"); try FileManager.default.createDirectory(at: desk, withIntermediateDirectories: true)
        app = desk.appendingPathComponent("here/Spindle.app"); try make(app, "1.0.0")
    }
    override func tearDown() { try? FileManager.default.removeItem(at: desk) }
    @discardableResult func run(_ t: String, _ a: String...) throws -> Int32 { let p = Process(); p.executableURL = URL(fileURLWithPath: t); p.arguments = a; p.standardOutput = FileHandle.nullDevice; p.standardError = FileHandle.nullDevice; try p.run(); p.waitUntilExit(); return p.terminationStatus }
    func make(_ at: URL, _ version: String, id: String = "test.spindle", spoil: Bool = false) throws {
        let c = at.appendingPathComponent("Contents"); try FileManager.default.createDirectory(at: c.appendingPathComponent("MacOS"), withIntermediateDirectories: true); try FileManager.default.createDirectory(at: c.appendingPathComponent("Resources"), withIntermediateDirectories: true)
        try FileManager.default.copyItem(atPath: "/usr/bin/true", toPath: c.path + "/MacOS/Spindle"); let note = c.appendingPathComponent("Resources/note.txt"); try Data(version.utf8).write(to: note)
        XCTAssertTrue(NSDictionary(dictionary: ["CFBundleIdentifier": id, "CFBundleExecutable": "Spindle", "CFBundlePackageType": "APPL", "CFBundleShortVersionString": version]).write(to: c.appendingPathComponent("Info.plist"), atomically: true))
        XCTAssertEqual(try run("/usr/bin/codesign", "--force", "--sign", "-", at.path), 0); if spoil { try Data("changed".utf8).write(to: note) }
    }
    func image(_ version: String, id: String = "test.spindle", spoil: Bool = false) throws -> URL {
        let d = desk.appendingPathComponent(UUID().uuidString), f = desk.appendingPathComponent(UUID().uuidString + ".dmg"); try make(d.appendingPathComponent("Spindle.app"), version, id: id, spoil: spoil)
        XCTAssertEqual(try run("/usr/bin/hdiutil", "create", "-srcfolder", d.path, "-volname", "Spindle test", "-format", "UDZO", f.path), 0); return f
    }
    var version: String? { NSDictionary(contentsOf: app.appendingPathComponent("Contents/Info.plist"))?["CFBundleShortVersionString"] as? String }
    func install(_ f: URL, _ version: String, sum: String? = nil) async throws { try await UpdateInstaller.install(.init(version: version, size: 0, sha256: try sum ?? UpdateInstaller.digest(of: f)), over: app, anyNetwork: true, from: f) }
    func refuses(_ f: URL, _ v: String, sum: String? = nil, _ why: String) async { do { try await install(f, v, sum: sum); XCTFail(why) } catch { XCTAssertTrue(error is UpdateInstaller.Problem, "\(error)") }; XCTAssertEqual(version, "1.0.0", why) }

    func testTheNewOneTakesThePlaceOfTheOld() async throws {
        XCTAssertTrue(UpdateInstaller.canReplace(app)); try await install(image("1.1.0"), "1.1.0"); XCTAssertEqual(version, "1.1.0"); XCTAssertEqual(try run("/usr/bin/codesign", "--verify", "--strict", app.path), 0)
        XCTAssertEqual(try FileManager.default.contentsOfDirectory(atPath: app.deletingLastPathComponent().path), ["Spindle.app"], "leaves nothing behind")
    }
    func testAnythingUnexpectedLeavesTheOldOneAlone() async throws {
        let good = try image("1.1.0"); await refuses(good, "1.1.0", sum: String(repeating: "0", count: 64), "not the file GitHub described"); await refuses(good, "1.2.0", "another version")
        await refuses(try image("1.1.0", id: "someone.else"), "1.1.0", "another app"); await refuses(try image("1.1.0", spoil: true), "1.1.0", "changed after signing")
        await refuses(desk.appendingPathComponent("missing.dmg"), "1.1.0", sum: String(repeating: "0", count: 64), "no download"); let junk = desk.appendingPathComponent("junk.dmg"); try Data("<html>".utf8).write(to: junk); await refuses(junk, "1.1.0", "not a disk image")
    }
    func testKnowsWhereItCannotBeReplaced() {
        XCTAssertFalse(UpdateInstaller.canReplace(URL(fileURLWithPath: "/private/var/folders/x/AppTranslocation/1/d/Spindle.app"))); XCTAssertFalse(UpdateInstaller.canReplace(URL(fileURLWithPath: "/System/Applications/Music.app"))); XCTAssertFalse(UpdateInstaller.canReplace(app.deletingLastPathComponent()))
    }
    func testReadsHowToCheckTheDownload() {
        func found(_ digest: String) -> Updates.Found? { Updates.found(after: "1.0.0", in: Data("{\"tag_name\":\"v1.1.0\",\"draft\":false,\"prerelease\":false,\"assets\":[{\"name\":\"Spindle.dmg\",\"state\":\"uploaded\",\"size\":5,\"digest\":\(digest)}]}".utf8)) }
        let sum = String(repeating: "aB", count: 32); XCTAssertEqual(found("\"sha256:\(sum)\"")?.sha256, sum.lowercased()); XCTAssertEqual(found("\"sha256:\(sum)\"")?.file.absoluteString, "https://github.com/neutrino225/spindle/releases/download/v1.1.0/Spindle.dmg")
        for bad in ["null", "\"md5:1\"", "\"sha256:12\"", "\"sha256:\(String(repeating: "g", count: 64))\""] { XCTAssertEqual(found(bad)?.version, "1.1.0"); XCTAssertNil(found(bad)?.sha256) }
    }
    /// The real download, only when asked: SPINDLE_REAL_UPDATE=1.
    func testTheRealDownload() async throws {
        guard ProcessInfo.processInfo.environment["SPINDLE_REAL_UPDATE"] != nil else { throw XCTSkip("only on request") }
        try FileManager.default.removeItem(at: app); try make(app, "1.0.0", id: "io.github.neutrino225.spindle"); let d = await Updates.ask(), f = try XCTUnwrap(Updates.found(after: "1.0.0", in: try XCTUnwrap(d)))
        try await UpdateInstaller.install(f, over: app, anyNetwork: true); XCTAssertEqual(version, f.version); print("REAL update to", f.version, "quarantine:", try run("/usr/bin/xattr", "-p", "com.apple.quarantine", app.path))
    }
}
