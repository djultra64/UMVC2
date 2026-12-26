# Ultimate Mode verification

This guide covers the Linux i686 port. Use the [rebalance guide](ULTIMATE_REBALANCE.md)
for the expected behavior, including the nine fighters whose individual properties stay
unchanged. The general Ultimate rules apply to every playable fighter.

## Build and native tests

Run from the repository root. Set `DISC` to a private, flat extraction of the USA
Dreamcast disc containing `1ST_READ.BIN`, `PL00_DAT.BIN` and the other game files.
The build mounts this directory read-only for the tests. The archive excludes its contents.

```sh
export MVC2_LINUX_TESTS=ON
export MVC2_TIMING_DISC="$DISC"
sh ports/tools/linux/build.sh 0.3.2 "$OUT"
```

Without `MVC2_TIMING_DISC`, CTest reports `ultimate_timing` as skipped. Inspect the
CTest results before counting the retail data checks as passed.

| Checks | Evidence |
|---|---|
| [Team selection](../ports/tests/test_ultimate.c) | Check 4,490,640 ordered lineups of the 56 returning fighters, including every assist choice. Check partial picks, duplicate rejection, both Wolverines and eligibility to assist from either reserve slot. |
| [Additional fighters](mods/fighters/arcade.md#verification) | Verify all four newcomers in the shop, on the globe, in CPU teams and on rematch. Compare purchased access with Unlock All. |
| Combat and guard | Compare damage and CPU parity at all 32 indices. Exercise KO entry, manual re-block, beam phases, meter awards, charges and victim tracking. The guard fixture takes a fourth Chun-Li stomp through native collision, damage and the defender's first actionable step. |
| Routes, powers, motion, landing and projectiles | Drive controlled states through the eight repetition detectors, meter checks, input boundaries, hit-stop, target changes, interruption and cleanup. These fixtures also exercise negative cases such as block and an assist hit. |
| Retail timing | Read animation and collision data for all 56 fighters. Sweep body boxes against changed attacks from both sides. Measure first active and recovery steps, projectile placement, bounce variation and random draw counts. |

## Headless game checks

Use a separate unstripped install of the same build for the scenarios that inspect game
state. Set `GAME` to the directory containing `umvc2` and its SDL library and `ARCHIVE`
to `umvc2-linux-0.3.2.tar.gz` with its adjacent checksum. Keep several GiB free under
`TMPDIR` for the per-step dumps. Set `DISC` to the extracted USA disc, `CVS2` to the
Japanese Dreamcast image or folder and `DATA` to a separate, writable data directory.
Use absolute paths.

```sh
cd ports/tests/scenarios
MVC2_DATA="$DATA" "$GAME/umvc2" --prepare --disc "$DISC" --cvs2-disc "$CVS2"
export UMVC2_TEST_DATA="$DATA"
python3 -B linux_setup.py "$GAME" "$DISC" "$CVS2"
python3 -B linux_balance.py "$GAME" "$DISC"
python3 -B linux_rules_transition.py "$GAME" "$DISC"
python3 -B linux_ultimate.py "$GAME" "$DISC"
python3 -B linux_ultimate_roster.py "$GAME" "$DISC" --jobs 4
python3 -B linux_ultimate_damage.py "$GAME" "$DISC"
python3 -B linux_ultimate_moves.py "$GAME" "$DISC" --jobs 3
python3 -B linux_ultimate_arcade.py "$GAME" "$DISC"
python3 -B linux_profile.py "$GAME" "$DISC"
python3 -B linux_kyosuke.py "$GAME" "$DATA"
python3 -B linux_kyosuke_kicks.py "$GAME" "$DATA" --all-roster
python3 -B linux_kyosuke_reactions.py "$GAME" "$DATA"
python3 -B linux_kyosuke_reactions.py "$GAME" "$DATA" --rivals all
python3 -B linux_kyosuke_symphony.py "$GAME" "$DATA"
python3 -B linux_kyosuke_symphony.py "$GAME" "$DATA" --rivals all
python3 -B linux_fighter_throws.py "$GAME" "$DATA"
python3 -B linux_fighter_damage.py "$GAME" "$DATA"
python3 -B linux_fighter_names.py "$GAME" "$DATA"
python3 -B linux_versus_portraits.py "$GAME" "$DATA" /tmp/versus.bmp --clean
python3 -B linux_vega.py "$GAME" "$DATA"
python3 -B linux_yun.py "$GAME" "$DATA"
python3 -B linux_yun_dash.py "$GAME" "$DATA"
python3 -B linux_yun_jump_kick.py "$GAME" "$DATA" --all-roster
python3 -B linux_yun_yang.py "$GAME" "$DATA"
python3 -B linux_maki.py "$GAME" "$DATA"
python3 -B linux_maki_art.py "$GAME" "$DATA"
python3 -B linux_fighter_aspect.py "$GAME" "$DATA"
python3 -B linux_fighter_height.py "$GAME" "$DATA"
python3 -B linux_selection_aspect.py "$GAME" "$DATA"
python3 -B linux_secret_factor.py "$GAME" "$DATA"
python3 -B linux_selection.py "$GAME" "$DATA"
python3 -B linux_training_stage.py "$GAME" "$DATA"
python3 -B linux_training_tools.py "$GAME" "$DATA"
python3 -B linux_training_boxes.py "$GAME" "$DATA"
python3 -B linux_training_inputs.py "$GAME" "$DATA"
python3 -B linux_training_replay.py "$GAME" "$DATA"
python3 -B linux_commands.py "$GAME" "$DISC"
python3 -B linux_results.py "$GAME" "$DISC"
python3 -B linux_replay.py "$GAME" "$DISC"
python3 -B linux_appimage.py "$ARCHIVE" "$DISC" --cvs2 "$CVS2" --extract
```

- **Disc Setup.** Check a clean launch, missing and incorrect discs, upgrades and repair. Keep the
  first import intact. Exercise all eleven additional stages with Unlock All off and on. Stage Change
  must load the chosen stage in both local modes without silently falling back to Training.
- **Additional fighters.** The [Arcade and shop checks](mods/fighters/arcade.md) use temporary
  profiles. They exercise real shop purchases and the CPU draw with and without ownership.
  The [damage checks](mods/fighters/damage-balance.md) compare the four low kick to launcher
  routes with Hayato's against the same defender. They also compare Maki's ground and
  air punch throws with Jill's and require the opponent to enter the held state.
  The Kyosuke kick scenario replays the two
  standing kicks from each side and checks both fighters' recovery after air Genei Kick.
  With `--all-roster` it covers every standing opponent except Servbot, who ducks under
  the opening light kick even at point blank. The reaction scenario checks both sides
  and corners for the HP throw and Final Symphony, then `--rivals all` checks the two
  moves at center stage for each defender.
  The [Vega scenario](mods/fighters/vega.md) also verifies the two attack banks, charge commands,
  hyper motions on both sides, the one-bar aerial grab from neutral and after a hit,
  wall attacks, item recovery, guard, throw damage,
  team hypers and delayed hyper conversion.
  The [Yun scenario](mods/fighters/yun.md) checks the board, motion priority, hit counts, meter,
  both players' partners, blocks, whiffs, tags and a Training reset while Yang is on screen.
  The dedicated checks cover dash cancels, retaliation after Zesshou Hohou, jumping
  heavy kick from both sides against the entire roster and both sequences with Yang.
  [Maki's checks](mods/fighters/maki.md) cover both directions, the low kick and launcher
  after Hayagake's corner throw, Tengu Daoshi, wall moves, throw escapes,
  edge holds, the one-bar hypers and rejected single-button inputs, short opponents and assist attacks. Test both
  snapback buttons, then start a second teammate hyper after leaving the first command unfinished.
  No reserve should enter or spend meter until the player completes a fresh command.
  Run `linux_maki.py "$GAME" "$DATA" --case board` to verify the Ultimate swaps, cursor wrap,
  gold frames and each missing fighter separately. Check that Original keeps Servbot and Roll
  on the bottom row and that the unlocked Ultimate globe starts that row with Roll, Maki and Vega.
  Use `linux_maki_art.py` for the six costume colours, HUD, assist cards and lights.
  Check the four extra portraits against Cable and Iron Man with `linux_versus_portraits.py`.
  It checks the contrast between the orange and yellow bands beside Yun and Kyosuke.
  Omit `--clean` to see the full VERSUS lettering. Each capture needs a new output path.
  Pass the managed data directory to `test_snd_room` in the test build to exercise the live
  sound driver across team changes, mirrors and a restart.
  `linux_fighter_aspect.py` checks both sides of a real fight and the return to a native figure on
  the next pick. It compares Kyosuke with Ken on both sides, checks a 2×2 combat pixel for
  Kyosuke and keeps the gameplay scale at 1. The move tests check Lightning Upper, Vega's entrance and
  dropped gear, Yun's skateboard and Yang, and Maki's body and tonfa effects.
  `linux_fighter_height.py` compares the silhouettes with an identical scene that hides only the two
  fighters. It samples 32 idle frames per side. At 480p, the average heights should stay within two
  pixels of 217 for Kyosuke and 204 for Ken. Their idle height ranges should stay separate.
  `linux_selection_aspect.py` measures the rendered silhouettes against the source cells with both
  cursors moving together. Pass `--keep` with a fresh directory outside the repository to inspect the frames.
  For the pixel comparison, unlock the base roster and its colours without buying extra fighters.
  The two modes should then show identical selection screens.
- **Original isolation.** The baseline replay compares scalar game state and random
  counters at each sampled step of a fixed Ruby Heart mirror. Before confirming the teams,
  `linux_balance.py` presses Down three times to select stock stage 2. This keeps the
  background's use of the shared random generator consistent with the reference even
  when disc 2 expands the random stage pool. The default run checks the
  [recorded reference](../ports/tests/scenarios/linux_balance.json) every ten frames.
  The transition scenario starts Ultimate,
  quits and starts Original in the same process. It checks that two super-jump whiffs
  award 2 + 1 units in Ultimate and 2 + 2 in both Original runs. The menu, Original
  match and all three Abyss forms must have clear Ultimate combat state.
- **Roster and encounters.** Twenty-eight Versus matches put each of the 56 returning
  fighters on point and in each reserve slot. The damage scenario controls spacing to compare the same hit on
  all nine changed defenders. The Arcade test shortens the route and all three boss
  forms so the game performs the replacements. It checks the exception on both sides and one team award.
- **Move commands.** Send gamepad directions and attacks through the native command
  reader. Check Thanos's release direction and throw break, Rogue's single payment,
  Sakura's two-bar transformation and teleport boundary, Juggernaut's stored power
  through a tag, whiff or block, and Captain Corridor β on each side. Land Hyper
  Mystic Smash and Beacon Bomb through the real air-to-ground transition. Only
  spacing and initial meter are adjusted in these matches.
- **Presentation.** With the base roster unlocked and no newcomers purchased, `linux_selection.py`
  compares the two selection screens pixel by pixel in Versus and Training. Check two independent rematch cursors and the small
  lettering below the clock. The package test checks for the lettering in Ultimate Versus and
  Training and its absence in Original Arcade.

## Hands-on checks

Use the [practice teams](ULTIMATE_REBALANCE.md#practice) to check timing and feel.
The collision sweeps and controlled move tests isolate individual properties. They do
not establish that every full combo connects in every stance at both corners. Continue
the [acceptance matrix](ULTIMATE_REBALANCE.md#tests) with live opponents, including the
[six matchup studies](ULTIMATE_REBALANCE.md#matchups). Verify actual button labels and
remaps on Xbox, PlayStation and Nintendo controllers. Record the mode, team order,
assist choices, side, spacing, inputs and first unexpected frame for a reproduction.
