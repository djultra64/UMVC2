# Customize Music illustrations

`library.svg` supplies the first 24 tiles, including the two score views. `credits.svg`
supplies the clapperboard. These vector drawings are original to the port. All 37 slots
follow the music catalog. Run `sh ports/tools/music_guide/build_atlas.sh` with ImageMagick 7
and librsvg to regenerate `ports/port/data/music_icons.png`. The Linux build embeds that file.
The two empty music folders in a fresh installation are for the player's own audio.

## Earlier individual stage illustrations

GPT-6.3 Astra authored these 12 original vector illustrations from scratch on 2026-12-17 using the written stage briefs. The existing music guide was consulted only for its framing, palette, and level of detail at small sizes.

No game assets, screenshots, textures, logos, or game characters were used. All shapes are original SVG geometry. The SVGs contain no embedded images, text, fonts, or external resources.

Each 160 × 104 SVG has a matching 320 × 208 transparent PNG rendered with librsvg and Cairo, then downsampled with Pillow. The contact sheet arranges the PNGs in brief order, left to right across each row.
