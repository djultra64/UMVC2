# Startup, opening and title on Linux

**UMVC2 0.3.2 · Linux i686**

Use a private installation and both Dreamcast discs. Set the [scenario paths](../../ULTIMATE_TESTING.md#headless-game-checks)
and run from the repository root.

```sh
export UMVC2_TEST_DATA="$DATA"
python3 -B ports/tests/scenarios/linux_setup.py "$GAME" "$DISC" "$CVS2"
python3 -B ports/tests/scenarios/linux_baseline.py "$GAME" "$DISC" --local-menu
python3 -B ports/tests/scenarios/linux_profile.py "$GAME" "$DISC"
python3 -B ports/tests/scenarios/linux_intro.py "$GAME" "$DISC"
python3 -B ports/tests/scenarios/linux_music.py "$GAME" "$DISC"
```

## Setup and profile

1. Start with an empty installation. Check Disc Setup with a missing disc, a wrong
   disc and both valid imports. Restart without the source images. A complete import
   should reach the opening without another prompt.
2. Compare a new profile with an existing one. The game creates or loads the save
   automatically. Verify the opening, title, main menu, two 940-frame replays and
   a saved option after relaunch.
3. Use a disposable profile for a write failure. Restore write access and retry.
   Confirm the balance and purchases survive a restart and that the retry credits
   the result only once. See [save recovery](../../../ports/port/dist/PLAYING.md#saves).

## Opening and title

- The [intro replay](../../../ports/tests/scenarios/linux_intro.py) checks both name
  sequences and ten full-width frames. Watch the outer edges as small figures enter
  and leave. The frame log alone samples only the middle 640 columns.
- Let the full opening reach the title, then use Start to skip directly there.
  Both paths should show the same [ULTIMATE lettering](../../VISUAL_DESIGN.md#brand)
  above the main logo. The smaller badge follows the lower-right mark on the menu.
- The [background test](../../../ports/tests/test_title_background.c) checks the water
  layers, light and foreground geometry. Check for seams at both margins in software,
  Vulkan and OpenGL at native and doubled resolution.

## Audio

The `title_screen` replacement starts after the Capcom logo. It plays once during
the opening and animated title. Pressing Start cuts the track. The
[music replay](../../../ports/tests/scenarios/linux_music.py) checks that the track
stays silent after the skip, the announcement plays once on either path and the
uninterrupted track fades over six seconds. See [custom music checks](CUSTOMIZATION.md#music).
