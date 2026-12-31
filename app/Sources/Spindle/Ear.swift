import CoreAudio
import Foundation

/// Hears what one app is playing, and nothing else on the Mac. The sound is measured as it passes and never kept.
@available(macOS 14.4, *) final class Ear: @unchecked Sendable {
    typealias Hear = @Sendable (_ mono: UnsafeBufferPointer<Float>, _ rate: Double) -> Void
    private let queue = DispatchQueue(label: "ear", qos: .userInitiated)
    private var tap = AudioObjectID(kAudioObjectUnknown), device = AudioObjectID(kAudioObjectUnknown), proc: AudioDeviceIOProcID?
    private var mono: [Float] = []

    /// `app` is a bundle identifier. Its helpers count too, because Spotify plays through one. False if it isn't making sound yet, or macOS refuses.
    func start(_ app: String, perSecond: Double, hear: @escaping Hear) -> Bool {
        stop()
        let voices = Self.processes().filter { let id = Self.name(of: $0); return id == app || id.hasPrefix(app + ".") }
        guard !voices.isEmpty else { return false }
        let d = CATapDescription(monoMixdownOfProcesses: voices); d.isPrivate = true; d.muteBehavior = .unmuted; d.name = "Spindle"
        guard AudioHardwareCreateProcessTap(d, &tap) == noErr else { stop(); return false }
        let about: [String: Any] = [kAudioAggregateDeviceNameKey: "Spindle", kAudioAggregateDeviceUIDKey: UUID().uuidString, kAudioAggregateDeviceIsPrivateKey: true,
                                    kAudioAggregateDeviceTapAutoStartKey: false, kAudioAggregateDeviceTapListKey: [[kAudioSubTapUIDKey: d.uuid.uuidString]]]
        guard AudioHardwareCreateAggregateDevice(about as CFDictionary, &device) == noErr else { stop(); return false }
        var format = AudioStreamBasicDescription()
        guard Self.read(tap, kAudioTapPropertyFormat, &format), format.mSampleRate > 0 else { stop(); return false }
        var n = UInt32(format.mSampleRate / perSecond) / 256 * 256, a = Self.at(kAudioDevicePropertyBufferFrameSize)       // fewer, larger pieces: fewer times awake
        AudioObjectSetPropertyData(device, &a, 0, nil, UInt32(MemoryLayout<UInt32>.size), &n)
        let rate = format.mSampleRate
        let made = AudioDeviceCreateIOProcIDWithBlock(&proc, device, queue) { [weak self] _, input, _, _, _ in
            guard let self else { return }
            let list = UnsafeMutableAudioBufferListPointer(UnsafeMutablePointer(mutating: input))
            guard let b = list.first, let p = b.mData?.assumingMemoryBound(to: Float.self), b.mNumberChannels > 0 else { return }
            let c = Int(b.mNumberChannels), n = Int(b.mDataByteSize) / 4 / c
            if c == 1 { return hear(UnsafeBufferPointer(start: p, count: n), rate) }
            if mono.count != n { mono = [Float](repeating: 0, count: n) }
            for i in 0..<n { mono[i] = p[i * c] }
            mono.withUnsafeBufferPointer { hear($0, rate) }
        }
        guard made == noErr, AudioDeviceStart(device, proc) == noErr else { stop(); return false }
        return true
    }
    func stop() {
        if let proc { AudioDeviceStop(device, proc); AudioDeviceDestroyIOProcID(device, proc) }
        if device != kAudioObjectUnknown { AudioHardwareDestroyAggregateDevice(device) }
        if tap != kAudioObjectUnknown { AudioHardwareDestroyProcessTap(tap) }
        proc = nil; device = AudioObjectID(kAudioObjectUnknown); tap = AudioObjectID(kAudioObjectUnknown)
    }
    deinit { stop() }
    /// Other headphones or speakers: start again, because the sound may come at another speed.
    static func onNewOutput(_ body: @escaping @Sendable () -> Void) {
        var a = at(kAudioHardwarePropertyDefaultOutputDevice); AudioObjectAddPropertyListenerBlock(AudioObjectID(kAudioObjectSystemObject), &a, .main) { _, _ in body() }
    }

    private static func at(_ s: AudioObjectPropertySelector) -> AudioObjectPropertyAddress { .init(mSelector: s, mScope: kAudioObjectPropertyScopeGlobal, mElement: kAudioObjectPropertyElementMain) }
    private static func read<T>(_ o: AudioObjectID, _ s: AudioObjectPropertySelector, _ v: inout T) -> Bool {
        var a = at(s), n = UInt32(MemoryLayout<T>.size); return withUnsafeMutablePointer(to: &v) { AudioObjectGetPropertyData(o, &a, 0, nil, &n, $0) } == noErr
    }
    static func processes() -> [AudioObjectID] {
        var a = at(kAudioHardwarePropertyProcessObjectList), n: UInt32 = 0; let system = AudioObjectID(kAudioObjectSystemObject)
        guard AudioObjectGetPropertyDataSize(system, &a, 0, nil, &n) == noErr, n > 0 else { return [] }
        var all = [AudioObjectID](repeating: 0, count: Int(n) / MemoryLayout<AudioObjectID>.size)
        return AudioObjectGetPropertyData(system, &a, 0, nil, &n, &all) == noErr ? all : []
    }
    static func name(of p: AudioObjectID) -> String { var s: CFString = "" as CFString; return read(p, kAudioProcessPropertyBundleID, &s) ? s as String : "" }
}
