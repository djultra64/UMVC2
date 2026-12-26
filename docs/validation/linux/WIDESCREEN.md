# Widescreen and local modes on Linux

**UMVC2 0.3.2 · Linux i686**

Follow the [Linux test setup](../../../ports/README.md#linux-32-bit-x86). Use a separate
installation and data prepared from both Dreamcast discs. Set `GAME`, `DISC` and `DATA`
as described in the [gameplay test guide](../../ULTIMATE_TESTING.md#headless-game-checks).
Run these checks from the repository root.

```sh
export UMVC2_TEST_DATA="$DATA"
python3 -B ports/tests/scenarios/linux_baseline.py "$GAME" "$DISC" --local-menu
python3 -B ports/tests/scenarios/linux_selection.py "$GAME" "$DATA"
python3 -B ports/tests/scenarios/linux_selection_aspect.py "$GAME" "$DATA"
python3 -B ports/tests/scenarios/linux_fighter_aspect.py "$GAME" "$DATA"
python3 -B ports/tests/scenarios/linux_training_stage.py "$GAME" "$DATA"
```

## What to check

| Screen | Expected result |
|---|---|
| Title and main menu | The picture fills the 854 × 480 canvas. Both edges of the menu background are covered. The [eight entries](../../GAME_MODES.md#menu) remain legible with either scaling mode. |
| Character select | The globe stays centered. Both cursors, name ribbons, fighter previews and assist panels fit on screen. Verify the [board positions](../../mods/fighters/select.md) as the four newcomers become available. |
| Local Versus | In Ultimate, pick three distinct fighters on each side and confirm one assist type per fighter. Check the starting order and stage again after both players choose Rematch. |
| Fight | The timer stays centered and the gauges line up near the edges. The Ultimate badge sits below the timer in Ultimate fights and disappears in MVC2 Original and during all three forms of Abyss. |
| Training | Try Stage Change with the original stages and all eleven additions. Check the stage at both camera limits. |

Compare aspect and integer scaling in a window and fullscreen. The camera, movement,
collision boxes and attack ranges use the same game coordinates at both scales.
For stage geometry, use the [stage edge checks](../../../ports/tests/scenarios/linux_stage_edges.py)
with a separate build configured with `MVC2_STAGE_DEBUG=ON`.
