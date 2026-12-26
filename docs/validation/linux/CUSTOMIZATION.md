# Color Edit and custom music on Linux

**UMVC2 0.3.2 · Linux i686**

Follow the [Linux build instructions](../../../ports/README.md#linux-32-bit-x86) with
`MVC2_LINUX_TESTS=ON`. Use a disposable profile and an unstripped installation with
[both discs prepared](../../ULTIMATE_TESTING.md#headless-game-checks). Set `GAME`,
`DISC` and `DATA` to absolute paths. Run the scenarios from the repository root.

## Music

```sh
export UMVC2_TEST_DATA="$DATA"
python3 -B ports/tests/scenarios/linux_music_decoder.py
python3 -B ports/tests/scenarios/linux_customize_music.py "$GAME" "$DATA"
python3 -B ports/tests/scenarios/linux_music.py "$GAME" "$DISC" --stages --ladder
```

- The [decoder test](../../../ports/tests/scenarios/linux_music_decoder.py) uses the
  host C compiler and FFmpeg to generate short test signals. It checks six screen
  themes and 31 stage and boss tracks in FLAC, WAV and MP3, for 111 combinations.
  Check priority, missing and damaged files, resampling, looping and fallback to disc audio.
- In **Option Mode → Music → Customize Music**, browse all seven pages in each
  format with both players. Check the [file names](../../COLOR_EDIT_AND_MODS.md#files)
  and confirm that leaving the guide keeps the audio settings intact.
- The [mixer test](../../../ports/tests/test_music_commands.c) covers volume, pause,
  stop and changes of scene. The game scenario checks actual playback during the
  [opening](STARTUP_TITLE.md#audio), menus, fights and Arcade progression.

## Color Edit

```sh
export UMVC2_TEST_DATA="$DATA"
python3 -B ports/tests/scenarios/linux_colors.py "$GAME" "$DISC" --extended
python3 -B ports/tests/scenarios/linux_color_matrix.py "$GAME" "$DISC" --renderer all
python3 -B ports/tests/scenarios/linux_colors_match.py "$GAME" "$DISC"
python3 -B ports/tests/scenarios/linux_colors_fighters.py "$GAME" "$DISC" --all --jobs 3
```

1. Check the grid of 56 returning fighters and six base colors per fighter. Select a
   fighter, preview colors with Up and Down, then confirm to edit. Check the original
   and preview poses, swatches, RGB, copy, paste, undo, restore, compare and save.
2. Check [the six color actions](../../COLOR_EDIT_AND_MODS.md#palette-actions).
   With colors 05 and 06 locked, A1 and A2 select 03 and 04 in a match. Editing the
   extra colors requires the actual purchase, even with Unlock All enabled.
3. Verify both players' mirror choices, changes of team order, tags, assists, rematches
   and the Training dummy. Check that the design follows its fighter and color.
4. Relaunch after saving. Simulate a write failure using a disposable profile and confirm
   that retry keeps the pending edit and the last valid file.

## Online play and packaging

Run `python3 -B ports/tests/scenarios/linux_media_net.py "$GAME" "$DISC"` with
`UMVC2_TEST_DATA` set. The two local clients use different media and compare gameplay
checksums in rollback and delay modes. Test physical devices separately for prompts,
audio output and switching between keyboard and controller.

The [package test](../../../ports/tests/test_package.py) checks the archive and AppImage
contents. Disc files, personal music, designs and saves stay out of the distribution.
