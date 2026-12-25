#!/bin/sh
# Rebuild the optional source art with ImageMagick 7 + librsvg. The port build uses the checked-in PNG.
set -eu
cd "$(dirname "$0")/icons"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
# Each source is rendered at its own viewBox size. The slot order matches stage_music.c.
magick -background none RSVG:library.svg "$tmp/library.png"
magick montage -background none -tile 6x3 -geometry 160x104+0+0 \
    RSVG:credits.svg RSVG:cvs2_aomori.svg RSVG:cvs2_shanghai.svg RSVG:cvs2_nairobi.svg RSVG:cvs2_kinderdijk.svg \
    RSVG:cvs2_london.svg RSVG:cvs2_barentsburg.svg RSVG:cvs2_new_york.svg RSVG:cvs2_osaka.svg \
    RSVG:cvs2_osaka_storm.svg RSVG:cvs2_fire.svg RSVG:cvs2_training.svg RSVG:cvs2_fire_alt.svg "$tmp/end.png"
magick "$tmp/library.png" "$tmp/end.png" -background none -append -gravity NorthWest -extent 1024x1024 \
    -strip -depth 8 PNG32:../../../port/data/music_icons.png
