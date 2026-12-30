#!/bin/zsh
# CPU of the app and of WindowServer in each state. ./measure.sh [seconds per state]
cd "$(dirname "$0")"; N=${1:-20}; T=$(mktemp -d); cat > $T/say.swift <<'S'
import Foundation
DistributedNotificationCenter.default().postNotificationName(.init("com.spotify.client.PlaybackStateChanged"), object: nil, userInfo: ["Player State": CommandLine.arguments[1], "Track ID": "measure:1", "Name": "Measure", "Artist": "Measure", "Album": "Measure"], deliverImmediately: true)
S
swiftc $T/say.swift -o $T/say
echo 'import CoreGraphics
print(CGDisplayIsAsleep(CGMainDisplayID()))' > $T/a.swift; [ "$(swift $T/a.swift)" = 0 ] || { echo "The display is asleep, so drawing cannot be measured. Wake it and run this again."; exit 1; }
gpu() { ioreg -r -d 1 -c IOAccelerator | grep -o '"Device Utilization %"=[0-9]*' | head -1 | cut -d= -f2 }
secs() { ps -o time= -p $1 | awk -F: '{s=0; for(i=1;i<=NF;i++) s=s*60+$i; printf "%.2f", s}' }
WS=$(pgrep -x WindowServer)
sample() { local p=$(pgrep -x Spindle) a=0 b=0; [ -n "$p" ] && a=$(secs $p); local w=$(secs $WS); local g=0 i; for i in $(seq $N); do g=$((g+$(gpu))); sleep 1; done; [ -n "$p" ] && b=$(secs $p); local v=$(secs $WS)
  printf "%-8s app %.2f%%  WindowServer %.1f%%  graphics %d%%\n" $1 $(( (b-a)*100/N )) $(( (v-w)*100/N )) $((g/N)); }
pkill -x Spindle; sleep 2; sample closed
open build/Spindle.app; sleep 5; $T/say Paused; sleep 4; sample paused
$T/say Playing; sleep 4; sample playing
footprint $(pgrep -x Spindle) | awk '/phys_footprint:/{print "memory   " $2, $3}'
/usr/bin/log show --last 2m --style compact --predicate 'subsystem == "io.github.neutrino225.spindle"' | grep "playing true" | tail -2 | sed 's/.*display/display/'
$T/say Paused; rm -r $T
