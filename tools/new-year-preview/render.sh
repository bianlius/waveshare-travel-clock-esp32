#!/bin/sh
set -eu
cd "$(dirname "$0")"
out=../../artifacts/new-year
mkdir -p "$out"
cc -O2 -I../../main/PAGE preview.c -lm -o "$out/preview"
"$out/preview" | ffmpeg -loglevel error -y -f rawvideo -pix_fmt rgb565be -s 240x240 -r 25 -i - \
    -vf scale=720:720:flags=neighbor -pix_fmt yuv420p -c:v libx264 -crf 12 -movflags +faststart "$out/embers.mp4"
ffmpeg -loglevel error -y -ss 9 -i "$out/embers.mp4" -t 7.4 \
    -vf 'fps=25,scale=480:480:flags=neighbor,split[a][b];[a]palettegen[p];[b][p]paletteuse=dither=none' "$out/embers.gif"
