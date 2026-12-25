# Maki in local Ultimate

In Ultimate, Maki Genryusai takes Servbot’s place on the bottom row. Servbot moves to the top left. Her stable roster ID is
63, her source number is hexadecimal 24 and her table index in the source game
is decimal 36. The shop uses bit 0x10. Unlock All bypasses the purchase for the
current session. In Original the cell stays empty. See the [player controls](../../../ports/port/dist/PLAYING.md#maki-genryusai)
for the four-button commands.

## Import and pictures

Disc Setup upgrades the second entry in the manifest to version 5. It adds the
five files listed in [fighter audio and local sources](audio.md#finding-files)
and checks all 70 entries. A version 4 player needs only the second disc again.
The profile in `ports/port/sdl/maki.c` binds the picture layout, movement,
computer decisions, sound and combat to a single ID. The release contains no
disc images, samples, converted sprites or portraits.

The entry at index 36 of `pl_spr_x1_tbl` is zero. Her artwork uses square
pixels, including the six palette variants and tonfa effects. Set `.pixel`
to `{1, 1}`. The combat renderer applies the vertical pixel size on both axes
and the selection panel corrects its rectangular mesh about the stance origin.
Do not resample the cells, scale the player work or stretch the collision boxes.
The [portrait layout](select.md) describes the separate crops for the HUD,
selection panel, versus, hyper and rankings.

## Animation and collision data

`maki_pack_build` in `ports/port/sdl/fighter_pack.c` uses the shared reader and
`maki_attacks.inc`. The source contains 640 sprites, 3,467 cells and 56 grips.
Keep the index of each move even where neighbouring entries share pictures.

| Data | Use in the engine |
|---|---|
| Group 21 | 68 source moves. The 648 frames retain the source timing, event bytes and hand positions. |
| Group 22 | 31 effect entries. Only valid light indices can follow the body. Entries 28–30 run separately. |
| Group 23 | One unused shot slot. Her running attacks do not spawn projectiles. |
| Group 25 | The 34 ground and air normals, extra poses and the alternate grab reaches for Tengu and aerial Rakuyo. |
| Groups 9, 11 and 12 | Use the converted launcher and super-jump attacks here. Replacing them with group 25 misses short rivals. |

The first 18 attack entries use the engine's normal order. `MK_AT_BODY` plus
the source attack number selects the remaining rows. Source row zero is unused
and its slot carries the snapback. Four extra rows hold the air throw, tag kick,
low assist and the hop throw's corner release. Preserve the contact number at
`MK_CONTACT_BYTE`. A new contact allows the next blow even when the attack row
repeats. The high byte of `cg_rival` carries the source row and the low byte
carries the grip.

The source game turns a held rival about their feet and shows only 0 or 180
degrees. This engine turns them about the body centre. On a 180 degree grip
`mk_place` in `s_maki.c` lowers the rival by twice `rot_ofs_y`. The Tengu wall
kick and the Rakuyo spins then keep the rival in her hands.
`maki_caught_pose` maps the source caught poses to group 16: 8 becomes 19, 9
becomes 11, 25 becomes 14 and poses above 20 use 13 to 17. As the second
player she moves after her victim, so `mk_follow` places the rival again
after her move. Neither side lags one frame.

The launcher can start a super jump. The two light actions then progress to
the medium attacks before the heavy finisher. The opening hits of Ajisai and
the snapback have extra reach toward the floor. Once a short target enters the
series hit reaction, `mk_series_target` can lift them by up to 22 source units.
Blocking, missing or losing contact must leave their position alone.

## Commands and team play

`maki_command.h` consumes the engine's logical actions and reads relative
directions. Each hyper has one input and costs one bar:

| Hyper | Input |
|---|---|
| Ajisai | 236 + PP |
| Tesshin | 236 + KK |
| Rakuyo | 214 + PP, also in the air |

There are no double quarter circles, rotations or one-button hypers. With one
button, 236236 gives the special of its last quarter circle. Both buttons must
go down in the same tick, which `maki_edges` marks with `MK_BOTH_PUNCHES` or
`MK_BOTH_KICKS`. Specials also accept a release, so letting go of one button
while pressing the other changes both and still gives only the special. Without
meter the pair gives the special too. A held heavy plus a
new light of the same type gives the medium special. A run delays the first
kick briefly for the second button and ignores the release of the starting
kick. Reppu costs six life on point and cannot take the last point.

The normal toss applies its 18 base damage once, and so does the air throw.
Both heavies give the same air throw. During the knees the attacker
can speed up the blows and the defender can shorten the hold. Wait for an
accepted throw escape before advancing to damage or release, including in the
air. Protect the captured opponent's combo with `combo_reset_flag` until the
release. Otherwise a returning enemy assist can clear the attacker's count in
the middle of the knees or Tengu. The slide and hop may grab only a live opponent on point after their own
clean hit. A prone fighter, a blocked blow and a called assist cannot start the
hold. A wall sequence has a timeout if a camera exception hides the far edge.

The hop out of Hayagake does 24 points in the open: 18 in the slam (row 41) and
6 with the release (row 83). The rival recovers before Maki can reach them.
When the rival stands within 40 source pixels of the end of the stage,
`mk_run_throw` uses `MK_AT_CORNER` instead. That release does no damage, leaves
the rival on the floor and drops Maki straight down beside them. A crouching
light kick and the launcher then continue the count, and she must jump up and
forward to follow. `mk_cornered` measures the stage and not the screen, so a
rival at the edge of the picture gets the normal release. It applies once per
combo, before any other hold and before any blow on the floor (`catch_cnt`,
`down_hit_flag`). The rival can roll away from the floor. The slide never gets
this release.

Tengu also ends an air combo. `mk_catch_juggled` lets the grab take a rival
she hit who is still in the air and in hit stun. The rival must be inside her
throw box and free of the other throw locks. Compare the grab with all four
body boxes and skip the empty ones: many fighters carry only the second while
they reel. On such a rival the two blows of Tengu keep `MK_TENGU_COMBO` (23) of 32
of their damage (`atck_pow`, cleared when the move ends). A grab on a rival
who was not reeling keeps all of it. The engine's limit of two holds
per combo still applies. Only Tengu has this exception. Its move lasts until
she lands, so it starts once per jump, and the slam ends the combo. The
standard chain leaves Servbot below the grab. Arcade levels 4 and above
follow an air medium kick hit with Tengu.

Her tag lines take turns by a counter in her local work, never by chance. A
tag in alternates the high kick with row 15 and the flying kick
(`MK_TAG_KICK`) with row 12. Both end in the shared 40-tick landing and its
fall sound. A tag out alternates the tonfa gesture with row 9 and the
crouching gesture with row 10. Both gestures are fitted to 26 ticks, as for
the native fighters. The leap off screen plays sound 50 and row 27, also after
an assist.

Genko, Reppu and the slide supply the three assists. A slide assist is a low
strike with 12 base power. The anti-air assist costs no life. Team hypers use
one level per participant, with Tesshin for the anti-air type and Ajisai for
the other two. A player's hyper uses one bar.
The two and three bar versions stay in `s_maki.c` for the computer, which asks
for them through `maki_cpu_command`. A delayed hyper reads a
fresh motion history each time a teammate starts a hyper. The snapback keeps
the reserve selected by the assist action.

Arcade uses the shared tactic chooser, PL24's command lists and her own hit
confirms. The close, reach and throw thresholds are 110, 236 and 92 world
units. At 36 life or below the computer prefers a launcher to paying for Reppu.
Test the light and two-bar Genko confirms at different difficulties.

## Effects and scenes

Sixty-nine source frames request an additive layer. `cg_flag1` identifies
the animation and bit 7 puts it behind the body. `s_maki_ef.c` updates the
actor after movement, in the owner's draw bucket. Keep its timer while the
index stays the same. Copy the owner's orientation, scale and position, and
retire the layer when the mark disappears. The impact and whirl run on
their own clocks. No effect actor should deal damage.

Dan and Vega trigger the two alternate entrances. The entrance and win
timelines cue the [speech rows](audio.md#makis-bank) directly. Check them
with a mirror match and a mixed team so a second instance cannot silence
the first one's animations or clear its light.

## Verification

Set `MVC2_TEST_CVS2_REAL` to the source file directory for the real-file
converter check. Run `maki_pack`, `maki_command`, `maki_cpu`, `maki_cmd` and
`fighter_audio` in the 32-bit tests, then use a Linux build with symbols and both discs prepared.

```sh
python3 -B ports/tests/scenarios/linux_maki.py "$GAME" "$DATA" --jobs 4
python3 -B ports/tests/scenarios/linux_maki_art.py "$GAME" "$DATA"
python3 -B ports/tests/scenarios/linux_fighter_aspect.py "$GAME" "$DATA"
python3 -B ports/tests/scenarios/linux_selection_aspect.py "$GAME" "$DATA"
python3 -B ports/tests/scenarios/linux_secret_factor.py "$GAME" "$DATA"
```

Use `--case NAME --measure` on the first command to trace one sequence. The
Tengu and Rakuyo cases, also at the screen edge, check that the held rival
overlaps her body on every frame. `series-tengu` ends the launcher series with
Tengu, also on three rivals who carry only their second body box. `hop-corner`
follows the corner release up to the last heavy punch or Tengu,
`hop-corner-roll` lets the rival escape it and `hop-open` tries the same
buttons away from the corner. `tengu-twice` asks for a second one in the same
jump and `tag-turns` checks the tag sounds and their turns.
The `double-`, `spin-` and `-swap` cases check that the old motions and a
release beside a press spend no bar.
Repeat the launch, each hyper, both snapbacks and the
throw escapes on both sides. The two and three bar hypers need an Arcade
fight against the computer. Exercise a Training reset during Rakuyo and
verify a fresh attack after the reset. Keep captured frames and sound
outside the repository.
