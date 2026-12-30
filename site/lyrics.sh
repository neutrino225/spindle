#!/bin/zsh
# Makes the misted window for the lyrics part of the page. The app itself writes each line, then the glass is cut out of its picture. ./site/lyrics.sh
set -e; H=${0:A:h}; R=$H/../app/Sources/Spindle/Resources/city/2560x1664; W=$(mktemp -d); n=0
crop=$(python3 -c "import json;j=json.load(open('$R/scene.json'));x,y,w,h=j['rects']['lyrics'];print(f'{w}:{h}:{x}:{j[\"height\"]-y-h}')")
cd $H/../app
for line in "The words show up here" "one line at a time" "right as they are sung"; do
  SNAPSHOT_SCENE=city/2560x1664 SNAPSHOT_LYRICS=$line SNAPSHOT_OUT=$W/$n swift test ${SCRATCH:+--scratch-path} ${SCRATCH:+"$SCRATCH"} --filter SnapshotTests > $W/log 2>&1 || { tail -20 $W/log; exit 1; }
  ffmpeg -loglevel error -y -i $W/$n-spin1.png -i $R/lyrics_fog.png -filter_complex "[1]alphaextract[a];[0]crop=$crop,format=rgb24[c];[c][a]alphamerge" $W/$n.png
  cwebp -quiet -m 6 -q 78 -alpha_q 90 $W/$n.png -o $H/img/city/lyric$n.webp; n=$((n + 1))
done
