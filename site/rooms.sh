#!/bin/zsh
# Makes the pictures for "Pick a room" from one full-size still, 2560 by 1664. ./site/rooms.sh city still.png
# room: the whole scene. room-small: the part a phone shows. room-tiny: a blur to show until the real one arrives.
set -e; O=${0:A:h}/img/$1; S=$2; C=1396; X=$(( (2560 - C) * 46 / 100 / 2 * 2 )); T="scale=out_color_matrix=bt709:out_range=pc:flags=lanczos,format=yuv420p10le"
avif() { ffmpeg -loglevel error -y -i $S -vf "$1$T" -frames:v 1 -c:v libsvtav1 -preset 3 -crf $3 -svtav1-params tune=0 -color_primaries bt709 -color_trc iec61966-2-1 -colorspace bt709 -color_range pc $O/$2.avif }
avif "" room 30 & avif "crop=$C:1664:$X:0," room-small 37 &
cwebp -quiet -m 6 -q 76 -resize 2200 0 $S -o $O/room.webp & cwebp -quiet -m 6 -q 74 -crop $X 0 $C 1664 -resize 1200 0 $S -o $O/room-small.webp &
cwebp -quiet -m 6 -q 45 -resize 40 0 $S -o $O/room-tiny.webp & wait
