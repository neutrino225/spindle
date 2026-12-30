#!/bin/zsh
# Redraws window.png, the picture behind the installer's icons, from the Golden Hour room.
set -e; cd "$(dirname "$0")"; export DEVELOPER_DIR=${DEVELOPER_DIR:-/Applications/Xcode.app/Contents/Developer}; T=$(mktemp -d)
xcrun swift picture.swift sleeve $T/sleeve.png
(cd ..; SNAPSHOT_COVER=$T/sleeve.png SNAPSHOT_PILE=$T/sleeve.png SNAPSHOT_SONG="Spindle|" SNAPSHOT_SCENE=gold/2560x1664 SNAPSHOT_OUT=$T/room swift test --filter SnapshotTests)
xcrun swift picture.swift window $T/room-spin1.png window.png light; rm -r $T; echo "Made window.png"
