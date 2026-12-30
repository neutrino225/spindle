#!/bin/zsh
# Builds build/Spindle.app. Add "dmg" to also make build/Spindle.dmg. VERSION=1.2.3 sets the version.
set -e; V=${VERSION:-1.0.1}; cd "$(dirname "$0")"; export DEVELOPER_DIR=${DEVELOPER_DIR:-/Applications/Xcode.app/Contents/Developer}
swift build -c release --product Spindle; B=build/Spindle.app; rm -rf $B; mkdir -p $B/Contents/MacOS $B/Contents/Resources
cp "$(swift build -c release --show-bin-path)/Spindle" $B/Contents/MacOS/; cp -R Sources/Spindle/Resources $B/Contents/Resources/Scenes; cp Icon.icns $B/Contents/Resources/
cat > $B/Contents/Info.plist <<'P'
<?xml version="1.0" encoding="UTF-8"?><!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict><key>CFBundleIdentifier</key><string>io.github.neutrino225.spindle</string><key>CFBundleName</key><string>Spindle</string><key>CFBundleExecutable</key><string>Spindle</string>
<key>CFBundleIconFile</key><string>Icon</string><key>CFBundlePackageType</key><string>APPL</string><key>CFBundleShortVersionString</key><string>VERSION</string><key>CFBundleVersion</key><string>VERSION</string><key>LSMinimumSystemVersion</key><string>14.0</string>
<key>LSUIElement</key><true/><key>NSAppleEventsUsageDescription</key><string>Spindle reads the current track and its cover to show them on your desktop.</string></dict></plist>
P
sed -i '' "s/VERSION/$V/g" $B/Contents/Info.plist
strip -Sx $B/Contents/MacOS/Spindle     # leaves out the paths of the Mac it was built on
codesign --force --sign - $B; codesign --verify --strict $B; echo "Built $PWD/$B"
if [[ $1 == dmg ]]; then
  D=$(mktemp -d); cp -R $B $D/; ln -s /Applications $D/Applications; rm -f build/Spindle.dmg
  for i in 1 2 3; do hdiutil create -quiet -volname Spindle -srcfolder $D -format ULMO -ov build/Spindle.dmg && break; sleep 5; done
  rm -r $D; hdiutil verify -quiet build/Spindle.dmg; echo "Built $PWD/build/Spindle.dmg"
fi
