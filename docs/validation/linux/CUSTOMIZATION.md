# Linux validation · Color Edit and custom music

December 15, 2026 · Bazzite 45 · Ryzen Z1 Extreme · i686 · 854 × 480 · Original

This report covers Color Edit and custom music in the December 15 development build.
For current setup instructions, see the [player guide](../../../ports/port/dist/PLAYING.md).
[Widescreen and local modes](WIDESCREEN.md) records the menu and scope changes.
The remaining Linux acceptance work is listed below.

## Build and reproduction

Built a clean archive of `aea7d5c` from `mvc2-16x9-v1` in a private directory. Game ID
`0x9d2c2b0c4ebe769a`. The clean and incremental builds produced the same unstripped executable.
The local Podman i386 builder had image ID `7b1a3f4fe74b4f4017d6f365c4080d9ecc3406bd35182069a64969c7a6bdda2d`.

| File | SHA-256 |
|---|---|
| Unstripped mvc2dc | `ad6fe9189788b0292a76a9814a152f9662c779f5d00d9ef184e9ad64d0d1cf68` |
| MvC2-16x9-local-i686.AppImage | `5f0640e2eaa50409a859fb9dc885ffb6ff120e446cd5f6e156de5905eb36fc38` |
| mvc2-linux-16x9-local.tar.gz | `47bf03af14c7bad54c4a24cffdc3e85c1622ba89d74c5f8091526b91bf9d7a7c` |

The archive hash identifies this specific build. File timestamps can change on repackaging.
From the clean source root with the local builder available, the command was

```sh
MVC2_CONTAINER_ENGINE=podman MVC2_LINUX_IMAGE=localhost/mvc2-linux-i386:latest \
MVC2_PODMAN_NO_LABEL=1 MVC2_LINUX_TESTS=ON \
sh ports/tools/linux/build.sh 16x9-local "$PWD/artifact"
```

All 30 CTests passed, including virtual SDL input, menu, session, VMU, install, editing and mixer tests.
GCC reported the existing possible path truncation in `dc_gd.c` and the bare return in `pl_com.c`.
The [scenario commands](../../../ports/README.md#linux-32-bit-x86) use disposable installation
folders, VMUs, designs and generated test signals. The unstripped tests use the player's extracted
USA disc. The CHD scenario works from a private copy. All input was scripted or virtual.
Revision `4b10a62` adds the CHD, team order and Training checks exercised against this build.

## Music · L23–L25

- [Decoder tests](../../../ports/tests/scenarios/linux_music_decoder.py) passed all 66 target and format
  combinations. Tests included case collisions, file priority, absent and invalid candidates, truncated
  data, fallback from an alternate to its base, mono and stereo, rates from 22.05 to 96 kHz, integer and
  floating-point WAV, very short and long loops and 300 rapid changes.
- The [mixer test](../../../ports/tests/test_music_commands.c) covers gain, pause, stop, scene changes
  and replay of corrected requests. A synthetic ADX stream exposed brief original music while a local
  track buffered. The mixer now withholds that music until the replacement arrives or all candidates
  fail. A short original stream ending also used to silence a looping replacement. The local loop now
  lasts until the scene changes. The original playback timeline remains available for fallback.
- [Game audio captures](../../../ports/tests/scenarios/linux_music.py) measured distinct tones in the
  stereo mix for the animated title, Press Start, main menu, character select and all 19 battle cues.
  The run forced IDs 0–16 individually, including Training and seven alternate stages. An accelerated
  Arcade run shortened the seven regular fights and all three boss phases by setting health and the
  clock. Abyss switched tracks at requests 8, 17 and 18. No test tone appeared in the sampled opening,
  demonstration, rankings or staff credits.
- With and without replacements, 3,500 consecutive central frame hashes, the entire widescreen capture
  at frame 3,420 and the final VMU matched. The test compared audio separately.

## Color Edit · L26–L29

- The real disc tests read all 56 portraits and 336 base palettes. [Editor runs](../../../ports/tests/scenarios/linux_colors.py)
  saved Ryu 03, compared the original for 50 frames and recovered the draft on release. Cancel, Keep
  Editing, Discard, Restore, a rejected save and retry all preserved unrelated data. A Wolverine edit
  changed only the second bank. The VMU stayed byte-identical.
- The [color matrix](../../../ports/tests/scenarios/linux_color_matrix.py) used a fresh card and a
  disposable card with valid purchase flags and checksums. Unlock All was on for both. Every accessible
  swatch grid showed the expected signature. Locked choices kept the player on the fighter grid.
  Browsing preserved the design file and VMU. The matrix checked 2,016 choices plus the second banks
  of seven fighters. The GPU and GL runs required the requested renderer to be active.

| Renderer | All colors owned | Extras locked | Additional bank checks, owned / locked |
|---|---:|---:|---:|
| Software, SDL dummy | 336 | 336 | 42 / 28 |
| Vulkan, SDL offscreen | 336 | 336 | 42 / 28 |
| OpenGL, SDL offscreen | 336 | 336 | 42 / 28 |

- [Selection and matches](../../../ports/tests/scenarios/linux_colors_match.py) compared Ruby Heart's
  original and edited side sprites, leaving the globe and the opponent intact. The design changed
  16,228 pixels on point and 15,540 as an assist. Mirror confirmation kept the resolved color number.
  Back allowed another pick, including against an unowned 05 borrowed through Unlock All. Both initial
  team order swaps and the subsequent reserve assist kept their own designs. In Training as P2, P1's
  input left the dummy's mirror question open. P2 restored the dummy's original without changing the
  human's design. The [unit test](../../../ports/tests/test_color_pick.c) checks that a new opponent
  clears the winner's temporary mirror exception.
- [Paired combat runs](../../../ports/tests/scenarios/linux_colors_fighters.py) covered all 56 fighters
  in 36 stock-versus-custom comparisons. Sampled health, actions, positions, team order, logical color
  indices and the source palette agreed. The runs included Ryu's Team Hyper Combo against Sentinel,
  both Wolverines, Hayato, Jin and SonSon. Dark Sakura and Mecha Zangief showed their native transformed
  palettes. Servbot retained the same-color interaction with Tron Bonne after Beacon Bomb.
  Silver Samurai's moving highlights previously hid an edit on alternating frames. All six colors
  retained the edit through consecutive frames after the fix.
- With extras locked, the two assist buttons selected 03 and 04 in battle. With temporary access only,
  05 and 06 showed the factory colors. With purchases on the card, the designs appeared. Changing
  appearance leaves ownership and the underlying fighter color number alone.
- An additional x86-64 GCC check ran the six color unit programs, the decoder suite and mixer commands
  with undefined-behavior traps enabled. The disc-backed portrait and preview checks also passed.
  The selection view recolors matched sprite details. The globe and unmatched decorative pixels retain
  their original artwork.

## Regression, direct play and packaging

- Two 940-frame menu replays, the settings round trip and blue background checks at both outermost
  pixels on all 480 rows passed. [Profile tests](../../../ports/tests/scenarios/linux_profile.py)
  covered damaged containers, game data, awards, purchases, export, failure, retry and reload.
- [Two Linux clients](../../../ports/tests/scenarios/linux_media_net.py) used loopback with STUN off.
  Only the host had custom music and colors. Both rollback and delay gave 213 matching common checksums
  and zero reported desyncs. Six late fight frames matched in rollback and nine in delay. The cave
  test tone at frame 3,000 measured 5,089 on the host and 123 on the other client. Direct play kept
  factory fighter colors.
- [Package checks](../../../ports/tests/test_package.py) verified the archive hash, exact archive and
  AppImage contents, dependency notices and the documented manual upgrade using a disposable prior
  installation. Existing configuration, music, disc data, designs and saves survived. The archive
  contains the four-page music PDF (superseded by [Customize Music](../../COLOR_EDIT_AND_MODS.md#music)) with the 22 filenames.
  It contains no game disc, personal designs, VMU, music files or test programs.
- The [AppImage test](../../../ports/tests/scenarios/linux_appimage.py) ran through FUSE and
  `--appimage-extract-and-run` in a folder with spaces and an accent, using a different working directory.
  With no disc it exited with status 1 before creating a VMU. With a CHD copy it unpacked the disc,
  matched four reference files and restarted using just the extracted files. Color Edit saved Ryu 03
  and reloaded the swatch on restart. The package played the title, menu, selection and battle tones.
  The test waits for the FUSE helper to unmount before removing its temporary directory.
- A separate extracted installation used the existing disc directory through `dc` in its private
  configuration. It reached the full-width menu. The earlier installation's file sizes and modification
  times stayed unchanged. All 24 files matched the archive apart from that local `dc` setting.

## Remaining Linux checks

L21 still needs separate machines, LAN, code and relay paths and disconnection tests. L32 needs
physical controller and prompt checks. Automated coverage includes simulated Xbox, PlayStation and
Switch layouts. L35 still needs desktop window and fullscreen behavior, live pacing and audio device
changes, other available disc formats and a full unassisted Original playthrough. The scripted tests
used SDL dummy or offscreen output. The local archive is for testing. Windows and publication remain
later milestones.
