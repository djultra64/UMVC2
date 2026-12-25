# Vega (Claw) in Ultimate

Use the [playing guide](../../../ports/port/dist/PLAYING.md#vega-claw) for the inputs and the
[fighter registry](README.md) for the other shared interfaces. This profile uses the US name
VEGA and the Japanese Dreamcast PL08 files. Its runtime ID is 65 and its store bit is 6 (0x40).
The store charges 2,000 points. Both the purchase and Unlock All are local to Ultimate.
In Ultimate, Vega takes Roll's place at (2, 7) and Roll moves to the bottom-left corner. Original keeps its own grid.

## Loading and rendering

Disc Setup version 3 introduced Vega with 60 entries for disc 2. Version 4 adds Yun
for a total of 65 and version 5 adds Maki for a total of 70. Upgrading an older installation
reuses the first disc's files. The five PL08 files and sizes are listed in
[fighter audio](audio.md#finding-files). Keep all five out of source control and packages.

The character uses 1,474 source sprite indices. An animation names a body plus two
independently timed overlays. Deduplicating on the body alone can put the claw on the
wrong arm. `vega_frame_layers` resolves each overlay from the frame, including hidden
parts. `vega_layers.inc` combines the cell references and relative coordinates in draw
order. The source cells and six palettes remain shared. Every distinct combination
produces four consecutive pictures.

| Offset | Appearance | Hit data |
|---:|---|---|
| 0 | Claw and mask | Equipped |
| 1 | Mask alone | Bare hand |
| 2 | Claw alone | Equipped |
| 3 | Neither item | Bare hand |

The current files give 440 combinations, 3,234 sprite entries and 1,453 converted animation
frames. The image uses 1,020,960 bytes, within the 1,327,104-byte player buffer. Effects
retain the original sprite indices. When the host reads a player frame, `vega_frame` adds the two loss bits to
the **original** frame index. It repeats this on a drop or pickup without restarting the pose.
Effects may carry the player's ID and work number. Check the actual work address too.

Groups 0–20 cover shared moves including four throws, four entrances and five win poses.
Group 21 keeps the 62 PL08 move entries. Groups 22 and 23 contain rose, shine and equipment
animations. Group 25 holds alternative normals, the wall jump, the snapback and the near
launcher. The stage entrance reads the opponent's actual point from the team table. During
this phase the usual target pointer can refer to the player's own side. The
[portrait notes](select.md#vega) cover orientation, colours and the standing sprite.

The crouching heavy punch has two launchers. Under 58 source units from the rival's push box,
CvS2's rule for Vega's near heavy punch, `vega_launch` builds group 25's entry 37 at load
time from the last stroke of Bloody High Claw (PL08 O39 frames 12–21). It leaves out the
hold, the flip, the backflip and the hyper's voice. Its 10 pictures sit 25 units behind the
usual crouch in the source, so every layer and box moves forward by that much. The wind-up
is cut from 8 ticks to 5, then the rising stroke and two raised-claw pictures stay active for
12 ticks, as the old launcher does. Body boxes come from the standing or crouching rows. The
rising stroke uses PL08 row 98's box extended down to the waist, and the raised claw uses
row 98 itself, in both banks. The attack row stays the launcher's, so damage, launch and the
super-jump chase are unchanged. During the wind-up `vg_launch_step` closes an even share of
the gap between the push boxes each tick, at most 12 source units, so the stroke also lands after a
chained crouching light kick. Farther away the old launcher (group 9, entry 2) plays unchanged.
The crouching heavy kick slides 156 position units, slowing to rest within its 12 sliding
ticks and raising dust like Jill's (144) and M. Bison's (145) slides. PL08 then holds its five
recovery pictures for 6 ticks each, so the rival was up before Vega. `vg_normal` holds them
for 3 (`VG_SLIDE_RECOVERY`): the slide lasts 35 ticks against Jill's 36 and both are 4 ticks
behind on block. A rival who doesn't roll can be picked up with a crouching light kick, then
launched. The light kick connects from tick 44 to 49 for Vega and 43 to 46 for Jill. A roll
escapes from both, as `slide-combo` checks for the two fighters on each side. The `launcher-*`,
`gear-launcher` and `slide-distance` cases of `linux_vega.py` measure both on each side.

## Contact and equipment

PL08 supplies 147 rows **per bank**. MvC2 uses seven bits for an attack index.
`vega_attacks.inc` maps the rows into matching slots in two 128-record banks. The
first 18 retain their usual meanings. The power byte's high bit prevents an early KO
during multi-hit captures. Each independent hit uses the contact type for the current
bank. This matters even when the two variants have identical power. For a player frame,
a negative value in the optional second catch-box field encodes `-1 - alternate_row`.
The host tests positive catch indices. The converter validates both alternatives.
Use the second bank for a missing claw even when an animation uses the same picture.

Equipment, charge state and the two dropped objects belong to the roster slot in
`PLAYER_WORK.tlocal`. A tag or hit reaction preserves equipment. New fights and Training's
Reset Fight recreate the player works. A visual effect can be allocated later if the
effect pool was full on the first tick. No item depends on its effect for simulation.

* A hit or a block, including a block without chip, wears each equipped item once.
  An internal throw hit does not count as another throw release.
* After eight reactions for the claw and sixteen for the mask, each further eligible
  reaction has a one-in-four chance to dislodge that piece. A failed roll stays due.
  The roll uses the host's `Rnd()`, which the command reader also draws from, so the
  tick of each loss depends on the inputs held before it.
* Each item moves toward the centre and falls to its own landing point. Only its owner
  can recover it, standing still or walking on the ground. The absolute distance between
  the integer positions must be less than 24 source units. Waiting alone does not expire it.
* With the claw off, use the unarmed frame boxes, attack power, contact sounds and light
  punches. Bloody High Claw requires the claw. Losing the mask leaves the boxes intact.

The damage calculation applies Vega's 0.95 attack factor, a 1.05 attack modifier when he
has lost his mask and a 1.25 incoming modifier for an unmasked Vega. Apply the modifiers
before rounding and chip. The source's offensive mask check reads the opponent's local
work. In this port the bonus follows the **attacker's own mask**. This avoids interpreting
an unrelated partner's or rival's data as equipment. The four mirror fixtures measure
14, 14, 17 and 18 damage from the same launcher.

## Movement and teams

The specials use charge. It reads relative directions and logical button edges, so a press
or a release counts. Holding down-back can charge three axes at once. As for the host's own
charge specials (`com_tame_ck`), each charge needs 40 input ticks. The release direction and
the button then have 14 ticks each, the host's window at the default command time. A jump that
began with the up direction can still become Sky High Claw or Barcelona for 11 ticks after up.
This lets the wall command win over a jump. An actual dash is a short hop in either direction.
The landing pictures must play without further horizontal movement. Both evasions use
their own airborne arcs. The longer Back Slash has a second bounce.

The Marvel rules supply the four attack actions, medium chain attacks, the crouching
heavy punch launcher, super jump, advancing guard, snapback and partner commands.
Wall travel uses the host camera bounds. A person picks the wall with the stick held at
takeoff. Without a direction, Vega takes the nearer wall. Rolling Izuna's motion ends
forward, so holding it takes the wall beyond the rival, as in CvS2. Barcelona and Izuna
can be steered while descending.

A missed grab becomes a slash. The initial Bloody High Claw contact must hit before
the capture starts. On a P2 Vega the victim's hit stop ends one tick before his own,
so the victim keeps one more tick of stop and the capture starts on the same tick for
both sides. The capture then tosses the victim up and back over Vega. PL08 row 97 leaves
the screen, but the host camera stays low here, so the port uses its own arc of 44 ticks. The
victim turns over at the top (`dm_fall_char_set`) and comes down head first on the upward
claw, row 98. `vg_claw_place` puts the middle of his body box on the claw, 17 dots behind
Vega and 150 up, so every size meets it. He used to hover upright beside it.

Damage, sound, hit mark and screen shake come on the first frame of that claw. For
`VG_PIERCE_TICKS` (32) both fighters stop: `vg_bloody_pin` keeps the victim on the claw,
shaking for 12 ticks and sinking a little, then lets him drop. The closing back flip lands
28 dots behind, as in CvS2. While Vega holds a rival, here or in any Izuna Drop, `vg_pair`
renews `catch_ng_timer` as the native command throws do. Without it an enemy assist could
hit Vega after two ticks and free the victim before the last blow. The first slash passes
over Servbot and Roll.

Scarlet Mirage's kicks used to push the rival out of reach, so its last kick missed him and
he stayed standing. After a clean hit `vg_mirage_follow` keeps Vega within 8 source units of
the rival's push box, moving at most 12 each tick. The airborne series has its own attack
rows. `VG_AT_MIRAGE_LIFT` takes the rival up at Vega's speed. `VG_AT_MIRAGE_END` knocks him
away and down with reaction 21, without air recovery or roll, so he has to get up. When it
lands clean, `vg_mirage_stop` adds 10 ticks to both fighters' 8 of hit stop and shakes the
screen. A block keeps the short stop and the old spacing, and a KO keeps the host's own stop.
All nine kicks form one combo. They take 36 of Ruby Heart's 144 life, against 35 before, with
more of it on the last kick. The high kicks on source rows 85 and 88 include the shin.
All nine kicks reach Servbot for 43 damage.

Vega turns his back for the ground punch throw and sets the rival down behind him. The launch
follows `pl_dir`, which sent the rival back over Vega. `vg_release` now reverses it for this
throw alone, and `disp_dir` keeps the picture, so the rival goes on in the direction he was
carried.

The lever picks the side for all four throws, as described in [moves.md](moves.md#throws-and-team-actions).
The grip follows `disp_dir`, so the victim changes sides with Vega.

The hypers use the host's own motions with both buttons of one kind, read by `com_nml_ck`
in `COM_WORK` slots `com_w` to `com_w1`. Rolling Izuna is a half circle forward with both
kicks and Scarlet Mirage a half circle back with both kicks. Bloody High Claw is forward,
down, down-forward with both punches. These three work only on the ground and use one bar.
They come before the specials and before Back Slash. A half circle back with both kicks is
Scarlet Mirage with a bar and Short Back Slash without one. A person's motion selects the
strongest PL08 version of each hyper. Delay checks read the same motions at the same cost.
The CPU still requests each move by number and never reaches `com_nml_ck`.

The air Izuna Drop is the port's own fourth hyper: down, down-forward, forward with both
punches in the air (`com_drop`, `com_w2`), for one bar. It ends an air combo or starts from
neutral as an air command grab. Without a bar the punches stay normals or a throw. The
reader counts a release as an edge, so `vg_drop_motion` also asks for both punches down.
Without that, one punch pressed as the other comes up would start it. `com_nml_ck` reads the
motion only in the air, because each step it matches draws from `Rnd()`. For the lowest grab
`vg_quarter_step` counts a quarter circle made on the floor just before the jump, without
drawing: up to 12 ticks between directions and 18 from its end to the punches.

In a combo `vg_drop_ok` asks for a rival reeling in the air from Vega's own clean air normal.
The launcher alone, a partner's hit and the far-throwing heavy finishers don't qualify, and
nothing is spent. Against a rival who isn't reeling (`vg_drop_open`), Vega must be free in a
jump or super jump, so a blocked or missed normal can't be cancelled into it. The host lets
the second punch of a pair come one tick after the first, whose normal has begun by then.
`VEGA_LOCAL_W.ready` remembers that Vega was free on the tick before.

`vg_drop` pays on its first tick, together with the flash. Afterwards Vega closes on the
rival at most 12 source units a tick on each axis, for 10 ticks. The grab compares its box
with the rival's first body box, since a reeling body has no throw box. Six fighters use
the second body box, not the first. From there the move is the usual Izuna Drop, with the
host's own camera.

Outside a combo there is no homing. Vega turns to the rival, holds his height and glides 4
source units forward a tick for those 10 ticks (`VG_DROP_GLIDE`). Against a rival on the
floor he also drops 4 units a tick (`VG_DROP_DIVE`). `vg_drop_reach` takes a rival standing,
crouching or in the air, but not one guarding, recovering, on his back or invulnerable
(`vg_drop_free`, the rules of the host's `catch_ck`). The box is the one the Izuna Drop uses
after Barcelona, 52 to 88 units above Vega's feet, with 10 more on each side, 12 above and 44
below. A standing rival of ordinary height is held from any point of a normal jump. Servbot
is held only on the way down. From high in a super jump the grab passes over.

If the grab misses or the rival gets away after the flash, Vega falls into his landing pose.
He can't guard until about 30 ticks after the last grabbing tick, longer from a super jump.
The bar is not refunded or charged again. The landing (`VG_AT_DROP`) uses the Izuna Drop's
PL08 row as a hyper, stops Vega for 8 ticks and shakes the screen. The rival can't recover or
roll, and gets up 8 ticks after Vega is free. `VEGA_LOCAL_W.dropped` allows one hold per
combo and clears when the team's combo count does. A hold from neutral sets it too.

Vega's rising light punch and kick cover the lower part of his forearm and leg so the
same follow-up works on Servbot even at the low point of his recoil animation.
Ruby Heart has 144 life. The launcher and four air normals take 33, or 41 with a final heavy
punch. With the air Izuna Drop they take 63. From neutral the drop alone takes 33, the same as
his air punch throw. After the slide and a crouching light kick, the
longest route tested, the total is 70 in eight hits. The CPU and the delay hyper never use
this move. A partner's hyper can follow it like any other: during the hold it lets the rival
go, and after the landing it hits him on the floor.

| Type | Assist | Team hyper |
|---|---|---|
| α | Scarlet Terror | Scarlet Mirage |
| β | Rolling Crystal Flash | Powered Rolling Crystal Flash |
| γ | Sky High Claw | Rolling Izuna aerial strike |

The powered roll uses the PL08 super sequence without a separate individual command.
The team version of Rolling Izuna uses its strike so the partner attacks can resolve.
Normal throws and Izuna use the host's victim poses and height adjustment.

## Repeatable checks

Use an unstripped Linux build and an isolated Disc Setup directory. The scenarios
send inputs through the actual menus. They keep temporary VMUs and captures outside
the installation.

```sh
python3 -B ports/tests/scenarios/linux_vega.py "$GAME" "$DATA"
python3 -B ports/tests/scenarios/linux_kyosuke.py "$GAME" "$DATA"
python3 -B ports/tests/scenarios/linux_secret_factor.py "$GAME" "$DATA"
python3 -B ports/tests/scenarios/linux_setup.py "$GAME" "$DISC" "$CVS2"
```

Use `--case board`, `--case gear-range`, `--case reset` or another single Vega case for a
focused check. Test both sides with a mirror and both attack banks with a natural sequence
of blocked hits. The damage matrix and exact-distance fixtures seed only the relevant
state. The Bloody High Claw cases check the upward claw on its own tick: the victim is
above Vega and at most 41 dots behind him, the life drops once and a hit mark appears. They
also check Vega's protection, the time on the claw and the drop.
They cover P1, P2, the middle of the stage, the left edge and a KO. The `mirage*` cases
check the last kick's pause, the flight, the fall and the get-up, plus a block. The
`throw-*` cases check the side the rival flies to with the lever forward, back, turned back
just after the press and too late. Both sets cover P1, P2 and
the corners. The `air-drop*` cases check the meter, the hold inside the picture, the landing,
the get-up and each way the air Izuna Drop must not start. `air-drop-used` sets the
once-per-combo flag and `air-drop-lost` puts the rival on the floor during the flash. The
`free-drop*` cases follow the grab from neutral on every tick: one bar with each flash, the
reach, standing rivals, the motion from the floor, both corners, a super jump, misses (too
far, too high, guarding, invulnerable) with
their recovery, and the requests that must spend nothing. `free-drop-safe` seeds the throw
invulnerability. The CPU scenario
purchases all four fighters on a temporary VMU, loads it again, checks Original isolation
and follows Vega's launcher, air chain, wall attack and KO.
`test_vega_pack` and `test_fighter_audio` also accept `MVC2_TEST_CVS2_REAL` pointing to
the respective original PL08 and SND files. Run the charge and malformed-input checks
without discs as part of CTest.
