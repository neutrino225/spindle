// swift-tools-version:6.0
import PackageDescription
let package = Package(name: "Spindle", platforms: [.macOS(.v14)], targets: [
    .target(name: "SpindleCore", swiftSettings: [.unsafeFlags(["-O"])]),
    .executableTarget(name: "Spindle", dependencies: ["SpindleCore"], path: "Sources/Spindle", exclude: ["Resources"]),
    .testTarget(name: "SpindleTests", dependencies: ["SpindleCore"]),
])
