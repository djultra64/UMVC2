# Yun in local Ultimate

Use the [playing guide](../../../ports/port/dist/PLAYING.md#yun) for inputs. Yun is runtime
ID **61**, board cell **(0, 6)**, directly above Roll when Vega is available. Secret Factor uses bit 2 of the
extra mask (0x04). His 2,000-point purchase can coexist with Kyosuke (0x01), Maki (0x10) and
Vega (0x40) in an existing save. The four cells use the same mode and colour checks.

## Import and pictures

Version 4 of Disc Setup adds the [five PL2C files](audio.md#finding-files). An older
installation can reuse the first disc's 760 entries. Ask for the second disc again and
check all 70 entries in version 5, including Maki, stages and sound. Keep the CvS2 prefix on managed files.
The source number 0x2c selects decimal 44 in the Japanese Dreamcast tables. The original
MvC2 fighter with file number 2C still has its own data and sound key.

[Selection and pictures](select.md#yun) documents the signed crops and the lettering.
Inspect the decoded assets at game size on both sides. Check the cap, the edge of the
versus hexagon, the hyper panel and the join between both win sections. Yang shares
the point fighter's source pictures, palette and [sound bank](audio.md#yuns-bank).

## Converting PL2C

The converter in `fighter_pack.c` selects layouts by source fighter. PL2C's own moves
and shots share a boundary without the usual terminating offset. Bound the last move
with the first shot. Multiple shot entries refer to frames inside the same sequence.
Resolve each offset independently, including entries 80 and 81 in reverse order.
Check all frame, picture, hit and box references before installing the data.

| Host group | Contents |
|---|---|
| 18 | Entrance, skateboard, Yang and Chun-Li variants from N36 and N80–85 |
| 19 | Six victories from N44–49 |
| 21 | 40 own moves |
| 22 | 11 effects |
| 23 | 82 shot entries, including Yang's shared sequence from entry 15 |
| 25 | 37 normal and target sequences, a snap pose and two additional poses |

The managed Japanese data produce 4,423 cells, 868 sprite indices, 147 boxes, 152
frame-box entries, 1,859 frames and 239 chunks in 1,128,528 bytes. A writable
copy belongs to each player. `yun_moves.h` assigns all 128 attack numbers. Normal
attacks take 0–17, snapback takes 18, Yun uses 19–107 and Yang uses 108–125.
The air throw and incoming tag use 126 and 127. Keep the actor's row mapping separate
from the owner's rows. `yun_attacks.inc` supplies the host contact properties.
Preserve the two bytes of the source grip independently and carry the actual
per-frame attack row through `cg_flag2`.

## Combat and timing

The parser consumes logical directions relative to the opponent. It recognises press
and release edges and keeps a completed input for five ticks. The per-direction timer
starts at 12 and decrements before checking the next direction. The button window
also counts the last direction. Test both edges of these windows in `test_yun_command`.
Command zero is Tetsuzan Kou. Use −1 for no command.

The four-button adaptation gives a held heavy plus a fresh light the middle strength.
Only a simultaneous press counts as a pair. Swapping or releasing buttons cannot start a hyper. Yun can enter the three PL2C
target chains, jump-cancel the medium kick and use the overhead and diving kick.
The dive needs a neutral or forward jump and height above 64. Its three horizontal
speeds are 2, 4 and 6. The last grounded target punch advances 28 once and grants
a six-tick cancel on contact. Repeated effect markers must not repeat the advance.
The forward hop accepts a ground normal or a completed special motion. Try a
light punch during the hop and cancel into crouching heavy punch. The backdash
stays on the floor and keeps its original recovery.

On a clean hit, Zesshou Hohou stops advancing. The light and medium versions
use the ordinary strong recoil (reaction 0) with its usual push. That recoil
lasts 16–20 game ticks, against the 30 or more Yun needs to land and recover.
`yn_punch_recoil` plays it at half speed during the hop, then holds it back as
needed so the opponent is free one or two ticks after Yun. This is safe at every
distance and too short for another light attack. An airborne opponent flies
away and recovers near the floor. The medium punch adds one unit of
launch speed to cover the six extra ticks before Yun recovers. The heavy version uses reaction 21, a
knockdown without air or ground recovery. The opponent lies down, gets up and
is free about 22 frames after Yun. Guard, armor and whiff retain their own
reactions.

For ordinary jumping heavy kick, the boot and shin share one active window.
The super jump keeps its original attack box. Against a standing opponent,
time the kick on the way down. Roll is only in reach as Yun lands, and a
standing Servbot is shorter than the arc. Both can be hit in the air.

The palm creates a short-lived projectile blocker. Its feint omits that actor.
Zenpou Tenshin turns the opponent and leaves time for another attack, with a separate
whiff animation. Ordinary throws use distinct punch and kick paths on the ground
and in the air. Taunting transfers 21 units of gauge gain to the opposing team.

Use 236 PP for Sourai Rengeki and 236 KK for Raishin Mahhaken. Each costs one
bar, regardless of the available meter. Rengeki plays the longest rush with
eight hits. `yun_fixed` lowers rows 63–70 to the 33 damage of the old one-bar
version against Ruby Heart. The team hyper keeps the short rush for the partners'
timing. The flash and the delayed hyper price share `yun_hyper_cost`.

On the ground, 623 PP starts You Hou. End on 3. A completed 236 takes priority
over a buffered forward step, so walking into 236 PP still starts Rengeki.
214 PP remains the palm feint. In the air use 214 KK for Hiten Souryujin.
You Hou and Hiten require three bars. The first dive must hit before
Yang joins the airborne sequence. A block rebounds and a miss goes to landing.
Raishin Mahhaken can start Yang up to 24 dots farther forward against a distant
target. His dive can still be interrupted. Yun starts recovering on a clean final
blow while Yang finishes his exit. A guard, a miss or an interruption leaves the
original wait in place.

In Hiten, a second box covers the knee above the boot. The camera follows both
fighters down after a high contact. The opponent staggers on landing while Yang
gets in place. Each confirmed strike starts a fresh recoil, with a standing sway
between strikes and a knockdown on the final kick. Only a hit by Yun or his own
live partner renews the stagger. Neither brother adds random stun points during
the sequence, so a dizzy launch cannot interrupt the finishing hits.

The catch checks the opponent's combo counter. When the dive is the first hit,
the sequence keeps its full 71 damage against Ruby Heart. When it continues a
combo, `yn_dive_confirm` sets `atck_pow` to `YN_DIVE_COMBO` (18/32) for all the
hits of both brothers, and `yn_tick` clears it as soon as the move ends. No other
move uses that rate. Every hit still deals at least one point.

| Route against Ruby Heart (144) | Hits | Before the dive | Hiten, old → new | Total, old → new |
| --- | ---: | ---: | ---: | ---: |
| Hiten alone | 14 | 0 | 71 → 71 | 71 → 71 |
| Launcher, four air normals, Hiten | 19 | 33 | 43 → 20 | 76 → 53 |
| cr.LK, launcher, four air normals, Hiten | 20 | 34 | 40 → 19 | 74 → 53 |
| LP, cr.MK, launcher, four air normals, Hiten | 21 | 37 | 35 → 16 | 72 → 53 |
| Jumping HK, launcher, four air normals, Hiten | 19 | 44 | 43 → 20 | 87 → 64 |

The older light Zesshou Hohou could also link into a second launcher, for 24 hits
and 67 damage. The new recoil ends that string after four hits.

`s_yun_shot.c` checks the active object list, callback, master and fighter ID before
using a partner. Test a mirror with two actors and a Training reset while the actors
are present. `s_yun_ef.c` handles scene-only effects and the entrances and victories.
The three assists use upkicks, advancing punch and palm in that order. Counters
use their own sequences. Team hypers choose Rengeki, Mahhaken and Rengeki.

## Verify

Run the [Linux checks](../../ULTIMATE_TESTING.md) and the following scenarios with
a disposable profile, an unstripped game and private managed data.

```sh
python3 -B ports/tests/scenarios/linux_yun.py GAME DATA
python3 -B ports/tests/scenarios/linux_yun_dash.py GAME DATA
python3 -B ports/tests/scenarios/linux_yun_jump_kick.py GAME DATA --all-roster
python3 -B ports/tests/scenarios/linux_yun_yang.py GAME DATA
python3 -B ports/tests/scenarios/linux_secret_factor.py GAME DATA
python3 -B ports/tests/scenarios/linux_vega.py GAME DATA
python3 -B ports/tests/scenarios/linux_kyosuke.py GAME DATA
```

Use `--case board`, `--case hiten`, `--case mirror` or `--case reset` to isolate a
single path. The full run checks inputs on both sides, hits, guards, misses,
cancels, meter, tags, assists, partners, delayed hypers and recovery. The
[Arcade checks](arcade.md) also exercise locked and purchased cells with a real CPU draw.
For the real-file branch of `test_yun_pack` and `test_fighter_audio`, point
`MVC2_TEST_CVS2_REAL` at a private directory with the original names. Keep all local
game files, converted images, captures and recordings out of the distribution.

The dash scenario also covers Zesshou Hohou: recovery on hit for each strength, the
knockdown, the push, an airborne opponent, a guard, a whiff and the missing light link.
`long-chain` and `hiten-long` keep the damage of the ground string with and without
the dive.

The jumping kick scenario checks both sides and directions, including a normal
jump against standing opponents and an air-to-air contact for the shortest two.
The Cable check also covers the apex, a whiff beyond reach and the dive command.

The optional roster run checks seven routes against every playable ID on the
Ultimate grid. It visits each cell through the cursor, observes the last hit
window, checks that life decreased and meter was spent correctly, and requires
both fighters to recover without a leftover partner. With all four additions
present it covers 60 rivals in 420 matches. The `hiten-chain` route keeps the launcher,
four air normals and all 14 Hiten contacts on the same counter. Pass a decimal ID after the option
to narrow the run. For example, the second command tests the aerial sequence
against a second Yun.

```sh
python3 -B ports/tests/scenarios/linux_yun.py GAME DATA --sweep
python3 -B ports/tests/scenarios/linux_yun.py GAME DATA --sweep 61 --case hiten
```
