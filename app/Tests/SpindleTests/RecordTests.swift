import XCTest
@testable import SpindleCore

final class RecordTests: XCTestCase {
    /// The website and the Windows app are held to the same lines.
    func testLinksAreReadAsTheWebsiteReadsThem() throws {
        let text = try String(contentsOf: CompositorTests.fixtures.appendingPathComponent("records.txt"), encoding: .utf8); var n = 0
        for l in text.split(separator: "\n") where !l.hasPrefix("#") {
            let p = l.split(separator: "\t", omittingEmptySubsequences: false).map(String.init); n += 1
            if p[0] == "read" { XCTAssertEqual(Record(p[1])?.fragment ?? "nothing", p[2], p[1]) } else { XCTAssertEqual(Record.same(p[1], p[2], p[3], p[4]), p[5] == "yes", "\(p[1]) / \(p[3])") }
        }
        XCTAssertGreaterThan(n, 20)
    }
    func testOnlyOurOwnLinksOpen() {
        XCTAssertEqual(Record(link: URL(string: "spindle://record?t=Harlem&b=Maya")!)?.from, "Maya")
        for u in ["spindle://other?t=Harlem", "https://record?t=Harlem", "spindle://record", "spindle://record?a=x"] { XCTAssertNil(Record(link: URL(string: u)!), u) }
    }
    func testSendingWhatIsPlaying() {
        let r = Record(track: Track(id: "spotify:track:3n3Ppam7vgaVa1iaRUc9Lp", title: "A & B", artist: "C", album: ""), cover: "https://i.scdn.co/image/ab1")
        XCTAssertEqual(r?.fragment, "t=A%20%26%20B&a=C&s=3n3Ppam7vgaVa1iaRUc9Lp&c=https%3A%2F%2Fi.scdn.co%2Fimage%2Fab1")
        XCTAssertEqual(Record(track: Track(id: "-12", title: "x", artist: "", album: ""))?.fragment, "t=x")
    }
    func testTheShelf() {
        let a = Record("t=Harlem&a=Bill%20Withers&n=one&b=Maya")!, b = Record("t=Harlem&n=two")!, bare = Record("t=Harlem")!, other = Record("t=Lean%20On%20Me&n=x")!, song = Track(id: "1", title: "Harlem (Live)", artist: "Bill Withers", album: "")
        var s = Shelf(); for r in [a, other, b, bare, a] { s.add(r) }
        XCTAssertEqual(s.all.map(\.record), [a, bare, b, other], "the same link twice is one record"); XCTAssertEqual(s.notes(for: song), [a, b]); XCTAssertEqual(Shelf(text: s.text).all, s.all)
        XCTAssertTrue(s.played(song)); XCTAssertFalse(s.played(song), "it lands once"); XCTAssertEqual(s.all.map(\.record), [a, b, other]); XCTAssertTrue(s.hasNew)
        s.remove(a); XCTAssertEqual(s.notes(for: song), [b]); XCTAssertEqual(Shelf(text: "rubbish\n*t=x\n").all.count, 1)
        for n in 0..<150 { s.add(Record("t=\(n)")!) }; XCTAssertEqual(s.all.count, 100)
    }
}
