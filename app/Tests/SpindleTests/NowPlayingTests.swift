import XCTest
@testable import SpindleCore

final class NowPlayingTests: XCTestCase {
    func state(_ p: Player, _ id: String?, _ on: Bool) -> PlayerState {
        PlayerState(player: p, track: id.map { Track(id: $0, title: $0, artist: "A", album: "B") }, isPlaying: on)
    }
    func testLastStartedPlayerWins() {
        var n = NowPlaying(); n.apply(state(.spotify, "s", true)); n.apply(state(.music, "m", true))
        XCTAssertEqual(n.current?.player, .music)
        n.apply(state(.spotify, "s2", true))   // Spotify was already playing: a track change does not take over
        XCTAssertEqual(n.current?.player, .music)
    }
    func testPausingTheOtherPlayerChangesNothing() {
        var n = NowPlaying(); n.apply(state(.spotify, "s", true)); n.apply(state(.music, "m", false))
        XCTAssertEqual(n.current, state(.spotify, "s", true))
    }
    func testPauseKeepsTrack() {
        var n = NowPlaying(); n.apply(state(.spotify, "s", true)); n.apply(state(.spotify, "s", false))
        XCTAssertEqual(n.current, state(.spotify, "s", false))
    }
    func testPausingWinnerFallsBackToOtherPlayingPlayer() {
        var n = NowPlaying(); n.apply(state(.spotify, "s", true)); n.apply(state(.music, "m", true)); n.apply(state(.music, "m", false))
        XCTAssertEqual(n.current, state(.spotify, "s", true))
    }
    func testQuitClearsPlaying() {
        var n = NowPlaying(); n.apply(state(.spotify, "s", true)); n.apply(state(.spotify, nil, false))
        XCTAssertEqual(n.current?.isPlaying, false)
        XCTAssertEqual(n.current?.track?.id, "s", "cover stays after the player quits")
    }
    func testParsesSpotify() {
        let s = parseSpotify(["Player State": "Playing", "Track ID": "spotify:track:1", "Name": "N", "Artist": "A", "Album": "B"])
        XCTAssertEqual(s, PlayerState(player: .spotify, track: Track(id: "spotify:track:1", title: "N", artist: "A", album: "B"), isPlaying: true))
    }
    func testParsesMusicNumericID() {
        let s = parseMusic(["Player State": "Paused", "PersistentID": NSNumber(value: 42), "Name": "N"])
        XCTAssertEqual(s, PlayerState(player: .music, track: Track(id: "42", title: "N", artist: "", album: ""), isPlaying: false))
    }
    func testMissingFieldsGiveNilTrack() {
        XCTAssertNil(parseSpotify(["Player State": "Stopped"]).track)
        XCTAssertNil(parseMusic([:]).track)
        XCTAssertFalse(parseMusic([:]).isPlaying)
    }
}
