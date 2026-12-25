# 0.2 local build · Startup and title

December 15, 2026 · Linux i686 · Game ID `0xea2236882aa13ef8`

## Startup

With an extracted USA disc, both a new profile and an existing profile reached the first visible
intro frame at 16, previously 113. The first three visible frames match the original opening.
The 97 frames saved correspond to 1.62 seconds at 59.94 Hz. These measurements start at the game
loop and exclude initial disc extraction. The new path still checks the profile before use.
The opening reads both DM09 files on frame 14. Only save errors request DM11.

The [baseline replay](../../../ports/tests/scenarios/linux_baseline.py) checks the first visible
frames, the title fade, the final title, two identical 940-frame runs and a settings round trip.
All nine [profile cases](../../../ports/tests/scenarios/linux_profile.py) passed, including damaged
data, retries, purchases and reload. A separate first-save failure test covered restoring write
access before retry and continuing with a temporary profile when the retry also failed.

## Title and menu

Checked the animated opening and the Start shortcut with SDL dummy software rendering at
854 × 480 and offscreen Vulkan at 1708 × 960. Checked direct entry with offscreen OpenGL as well.
The water fills both sides without dotted joins and the upper-left light spans the old screen edge.
The [geometry test](../../../ports/tests/test_title_background.c) covers both layers, the light's
fractional bounds and the positions of the foreground vertices.

Compared the same software frames with and without [the GLB](../../design/ultimate.glb).
The lettering changes 10,262 pixels above MARVEL at frame 400, confined to x 147–423 and y 20–69.
All 10,262 pixels matched the animated path at frames 2680, 2720, 2760, 2890 and 2900.
At menu frame 520 the 524 changed pixels were confined to x 703–763 and y 383–392.
Both screens remained usable when the build omitted the model.

## Package and regression

All 31 CTests and the [package check](../../../ports/tests/test_package.py) passed. The AppImage
ran through FUSE with a private CHD copy and through extraction with an existing disc folder.
The music replay matched 3,500 frame hashes and the save. Two loopback clients agreed on 213
checksums each in rollback and delay modes. Preprocessing the six changed game sources for
Dreamcast without `HOST_PORT` produced identical output to `7144461`.

The runs used scripted input and disposable profiles. Desktop window decorations, physical
controllers and Windows remain untested in this pass.

## Opening character parades

Later the same day · Game ID `0x656fcf2e4da1caa0`

Both parades used five recycled figures, placed and removed at the edges of the original 4:3 picture.
Up to seven are in view in 16:9. The port now recycles eight and places each one before its near edge
enters the picture. The camera, timing, order and positions are unchanged.

A control build kept all 28 figures of each parade alive without recycling. Across 599 software frames
covering both parades, no color channel differed by more than 2 of 255. Frames outside the parades
matched the previous build, checked through frame 2300. Vulkan was checked at 1708 × 960.
The [intro replay](../../../ports/tests/scenarios/linux_intro.py) records the result and fails on the
previous build. The 31 CTests and the baseline, music, loopback and AppImage (FUSE) checks passed again.

Known and unchanged: the OpenGL fallback can tint part of a figure with the sky, for example Cyclops
at frame 1100. The previous build does the same. Vulkan and software draw it correctly.

## ULTIMATE edge filtering

December 15, 2026 · Linux i686 · Game ID `0x13c4bd42e9816e86`

The two fixed views of the 3D letters now use depth-tested supersampling at build time.
Compared direct entry against the previous build at frames 280, 399, 400 and 520.
At 1708 × 960 in Vulkan all changed pixels were inside x 292–849 and y 37–141 on the
title, or x 1405–1530 and y 765–788 in the menu. The rest of each frame matched exactly.
Checked the animated path at 1708 × 960 and direct entry at 1280 × 720 and 1920 × 1080.
Also reviewed the 854 × 480 software and OpenGL captures.

A separate build without the GLB still reached the title and menu. At 854 × 480 the filtered
letters changed 11,723 pixels at frame 400 and 723 pixels at frame 520 relative to that build.
The local menu replay now checks the boot menu image as well as the title and fade.
Both 940-frame replays, the save round trip, both parades, music and loopback passed.
All 31 CTests and the FUSE-free AppImage replay passed.

## Right-to-left character entrances and exits

December 15, 2026 · Linux i686 · Game ID `0x3abf8b31ac05976f`

The camera and tile positions advanced continuously. The host demo's integer scale conversion
gave tiles smaller than 1 a zero bounding radius. They vanished while still in view, for example
across frames 1604 and 1605. The tile draw now uses the actual uniform scale. The scene visibility
test also counts both widescreen margins when measuring from the expanded left edge. The front
end keeps its original right limit so that hidden Options pieces stay offscreen.

For a control run, skipped bounding sphere rejection for the name tiles only. Compared complete
1708 × 960 Vulkan captures, including the margins, with that control. All 284 frames from 1052
through 1335 and all 288 from 1539 through 1826 matched pixel for pixel. The second sequence
also matched with all characters unlocked. Compared to the previous local build, 16 frames of
the first sequence and 116 of the second changed.

The earlier frame-log checks sampled the middle 640 columns. The [intro replay](../../../ports/tests/scenarios/linux_intro.py)
now checks ten full-width software captures as well. The previous build failed all ten.
All 31 CTests, the baseline, music, loopback and the FUSE-free AppImage replay passed.

## Shared opening and title music

December 15, 2026 · Linux i686 · Game ID `0xab8c18c364934927`

The character presentation now uses the same local `title_screen` track as Press Start. It
starts with the ADX opening request on frame 586, after the Capcom logo. The disc continues
to advance for fallback. With no replacement the recorded 3,100-frame mix matched the previous
local build byte for byte.

The packaged AppImage played a stereo 44.1 kHz MP3 through both parades and the animated
title. Skipping at frame 1140 preserved the playback position. The menu took over after Start
at frame 1900. The [music replay](../../../ports/tests/scenarios/linux_music.py) uses a pitch
change six seconds into the title track to detect a restart on either route. The decoder,
music, baseline, network, package checks and 32 CTests passed.

## Title announcement and fade

On the USA disc, `ADX_OPEN.BIN` includes the announcement about 28.53 seconds into the track.
Press Start uses sequence 1 from `SE_SYUK.BIN`. Sequence 2 at frame 2660 is a separate logo
effect. With a local title track, the mixer plays sequence 1 at frame 2296 on the uninterrupted
route. Skipping to Press Start uses the game's existing sequence 1 request.

The [music replay](../../../ports/tests/scenarios/linux_music.py) checks one announcement per
route and measures full, half and zero music gain through the six-second fade. The fade begins
2.9 seconds into the announcement, between the game name and the subtitle. The
[decoder tests](../../../ports/tests/scenarios/linux_music_decoder.py) cover one-shot playback,
short files, packet boundaries and replay on a fresh request. The original mix without a
replacement matched the previous AppImage byte for byte through 3100 frames without input
and 2150 frames with Start at frames 1140 and 1900.
