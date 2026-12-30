#!/bin/zsh
# Makes app/Icon.icns from the logo. Needs Google Chrome to draw the SVGs.
set -e; cd "$(dirname "$0")"; T=$(mktemp -d); I=$T/Icon.iconset; mkdir $I
draw() { local p=$2 f=$1; print "<style>*{margin:0}svg{display:block;width:${p}px;height:${p}px}</style>$(cat $f)" > $T/i.html
  "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome" --headless=new --user-data-dir=$T/c --hide-scrollbars --default-background-color=00000000 --window-size=$p,$p --screenshot=$3 "file://$T/i.html" 2>/dev/null; }
draw icon-small.svg 1024 $T/s.png; draw icon.svg 1024 $T/l.png
for n in 16 32 128 256 512; do for k in 1 2; do p=$((n*k)); src=$T/l.png; (( p <= 32 )) && src=$T/s.png; x=""; (( k == 2 )) && x="@2x"; sips -z $p $p $src --out $I/icon_${n}x${n}$x.png >/dev/null; done; done
iconutil -c icns $I -o ../app/Icon.icns; cp $T/l.png icon.png; rm -r $T; echo "Made app/Icon.icns"
