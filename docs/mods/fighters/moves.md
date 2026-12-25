# Kyosuke's combat data and actions

See [Adding a fighter](README.md) for registration. The profile in `ports/port/sdl/kyosuke.c` uses runtime ID 59. `kyosuke_pack_build` in `ports/port/sdl/fighter_pack.c` takes `PL25PAK.BIN`, `PL25_TBL.BIN` and `PL25_HIT.BIN`. It builds the fourteen-entry player image in memory. The optional effect-position entry stays empty. No other player's data, executable or action table is an input.

## Engine interface

- `src/s_kyosuke.c` installs the action table for commands, normals, movement, entrance, win, throws, tags, assists and hypers. The callback before hit stop handles the first air hit and Shadow Breaker's confirmed contact. Effects and shots advance in their own routines.
- `src/s_kyosuke_shot.c` owns the projectile and partner state machines. `include/kyosuke_def.h` names the source animations. `ports/port/include/kyosuke_moves.h` holds the move and attack numbers shared by the converter, CPU and playable character.
- The profile supplies the engine's walk, brake, jump, steering, fall, shadow, size, priority, weight, defence, gauge, armour, assist and tag values. Specials use `KY_X` and `KY_Y` to convert source speeds to world units. `ky_step` applies the direction once and enters the braking animation on the source hold.
- The host keeps the original player's state layout. `routine_2` selects the step of an action. `KYO_LOCAL_W` fits in the 128-byte `tlocal` area. Shot state starts at `obj_flag` because a shot can have its `tlocal` cleared by the hit code.

### Entrance and return to idle

The regular spoken entrance is CvS2 normal 36. Group 18 plays its six sprites (303, 304, 305, 306, 230, 231)
for 100, 5, 5, 5, 5 and 8 simulation ticks. The initial hold belongs to the speech. `kyosuke_appear` waits for the
end signal and the team code switches to stand. Idle plays 183 through 197 in order, eight ticks each. At the
tested turbo speed one loop of 120 simulation ticks takes 96 displayed frames.

A negative timer in the source can mean “wait for the caller”. Landing, guard release and roll recovery in this
engine wait for the animation to finish. For those entries only, `F_RECOVERY` displays the last held pose for
one tick and returns control. Encoding 255 there can stall each landing for several seconds. Other intentional
holds, including those waiting for the next phase of a special, keep their own lifetime.

The six win entries in the source share one sequence. Group 19 uses normal 44. Damage reactions with `F_STUN` have bounded holds. The tests check return to idle after a jump, a block, throws, tags and the complete supers.

## Converting animations

The shared action groups are assembled from the source's normal, damage, own and attack tables. A rule can preserve a jump's squat, signal a throw release, adapt a hit reaction or end recovery. The following three groups also retain the fighter-specific sequences.

| group | holds | source in `PL25_TBL` | frame size there |
|-------|-------|----------------------|------------------|
| 21 | his "own" animations 0 to 50: taunt, throws, every special, hyper, the grab | group 2 of the group table | 20 bytes |
| 22 | electricity and the ground bolt shared by Shadow Breaker and Final Symphony | head word 3 | 8 bytes |
| 23 | shots (cutter, column, pillar, kick arc, burst, the nine turns of the cutter) | head word 2 | 20 bytes |

Entries are converted one frame to one frame (`conv_raw`); a loop frame points to its target (a target inside the same
animation becomes a direct offset, another one is converted too, once: `memo_find`).

### The frame, field by field

CvS2 frame -> MvC2 frame (`CHAR_DATA`, 20 bytes). `fighter_pack.h` has the same table.

| CvS2 | MvC2 | meaning |
|------|------|---------|
| `prm` | byte 0, `cg_prm` | a step's flag: the hyper's flash, a position event |
| `type` | byte 1, `cg_type` | the move's event (throw the shot, jump, hit) |
| `timer` | byte 2, `cg_ctr` | -1 (hold) is 255; 0 on the last frame becomes 1 (an end frame with no time loops forever) |
| `flag` 0x40 / 0x80 | byte 3 bit 7 | the end, or a loop (then a 4-byte offset follows) |
| `no` | bytes 4 to 7 | the sprite |
| `atck` | byte 10 | 0x80 up to the last frame that has an attack row, 0x40 after it |
| `se` | bytes 12 and 14 | the sound number plus one, low then high byte (CvS2's go up to 12333); 0 is none |
| attack row | byte 15, `cg_flag2` | the number of the attack row the converter made for this frame |
| contact | bytes 16–17, `cg_rival` | source contact, wave launch row or the private final strike box |
| Body and attack boxes | bytes 18–19 | offset in rows into the frame-box table |

The low and high bytes of an encoded sound belong to the same frame. `frame_se_req` decodes them only for frames in a host player image. See [Audio](audio.md). The source uses −1 for silence and 0 for a real event.

## Contact data

Each of the 128 attack rows is 28 bytes. Rows 0–17 hold the six kinds of normals at three strengths. Kyosuke launches from crouching HP in row 8. His former command row 18 stays free to keep the IDs of the three throws, incoming tag and snapback stable at 19–23. Dynamic attacks start at `KY_AT_DYNAMIC`. Build their damage, hit stop, guard, push and reaction fields from source data and the action policy. A failed or full conversion rejects the image.

`cg_flag2` selects a damage record. `cg_rival` identifies the source contact or a private box. `ky_row` re-arms a hit when the contact changes, or when a non-attacking gap separates two uses of a row. A shot has its own box set. `shot_set_of` selects the set, including separate rows for the nine turning frames of Super Cross Cutter at each level.

The converter reserves the engine's push positions starting at box 252. It bounds the box pool at 1024, the frame rows at 3000 and the entire image at `0x144000` bytes. `fighter_pack_check` follows the animation references, checks their ends and rejects invalid sprite and box indices. The CPU uses five separate parts containing its own command lists, choices by difficulty, event responses and return instructions for the engine's script interpreter.

### Normal attack reference

These are the source poses, timing, rectangles, powers and hit stops. The rectangle entries are centre x, half width, centre y and half height. An air heavy can use two successive boxes. Chains supply the medium strengths.

| normal | CvS2 anim | start / active / recovery (ticks) | attack box: centre x, half width, centre y, half height | damage (CvS2 power) | hit stop |
| --- | --- | --- | --- | --- | --- |
| stand LP | A(1) | 5 / 2 / 13 | (-64, 38, -62, 6) | 4 (4) | 10 |
| stand MP | A(3) | 6 / 2 / 20 | (-70, 40, -74, 6) | 10 (10) | 12 |
| stand HP | A(5) | 7 / 3 / 30 | (-68, 44, -56, 6) | 14 (14) | 14 |
| stand LK | A(7) | 6 / 2 / 16 | (-68, 38, -62, 6) | 4 (4) | 10 |
| stand MK | A(9) | 7 / 5 / 30 | (-88, 24, -110, 12) | 8 (8) | 12 |
| stand HK | A(11) | 12 / 4 / 22 | (-94, 40, -56, 10) | 12 (12) | 14 |
| crouch LP | A(12) | 3 / 2 / 9 | (-52, 30, -46, 6) | 2 (2) | 10 |
| crouch MP | A(13) | 5 / 2 / 22 | (-74, 32, -36, 10) | 7 (7) | 12 |
| crouch HP | A(4) | 5 / 4 / 30 | (-58, 28, -66, 10) + (-32, 10, -110, 26) | 13 (12, 11) | 10 |
| crouch LK | A(15) | 3 / 4 / 9 | (-52, 30, -6, 6) | 3 (3) | 10 |
| crouch MK | A(16) | 7 / 4 / 19 | (-86, 38, -6, 6) | 8 (8) | 12 |
| crouch HK | A(17) | 12 / 2 / 32 | (-95, 53, -6, 6) | 11 (11) | 14 |
| air LP | A(18) | 4 / 22 / 4 | (-44, 22, -80, 6) | 4 (2) | 10 |
| air MP | A(19) | 4 / 2 / 24 | (-56, 34, -80, 8) | 7 (4) | 12 |
| air HP | A(20) | 8 / 4 / 22 | (-28, 6, -74, 20) + (-44, 22, -40, 12) | 12 (6) | 14 |
| air LK | A(21) | 4 / 18 / 4 | (-34, 12, -58, 10) | 4 (2) | 10 |
| air MK | A(22) | 5 / 12 / 15 | (-28, 14, -24, 16) | 7 (4) | 12 |
| air HK | A(23) | 9 / 6 / 16 | (-38, 16, -78, 16) + (-58, 18, -48, 18) | 12 (6) | 14 |

For standing MK only, the converter extends the source box down the rising leg to
`(-88, 24, -91, 31)`. This keeps the upper edge and horizontal reach while covering
the recoil from standing LK on Ryu, Mega Man and Roll. Servbot is short enough to
avoid the opening LK. The normal timing stays at 7 / 5 / 30. Hulk, Juggernaut
and Sentinel can absorb the first kick with armor. Check for two separate life
losses in those matchups since the combo counter can reset before MK.

### Launcher and super-jump chain

Use a normal row for a launcher that must also work in a ground chain. Group 9 entry 2 uses A(4)
and the profile leaves the down-forward command mask clear. Down, down-forward and down-back with HP
all select the same uppercut. The first active box covers the lower part of the swing to catch short
opponents. A clean hit uses reaction 1, fixed vertical direction 0, force 11, `BLACK_COMBO` and
`NO_WEIGHT`. The engine accepts up on contact and handles the super jump.

Groups 11 and 12 reserve entries 0–2 for ordinary jumps and 3–5 for super jumps. Keep all poses and
give the rising variants their own startup and limb coverage. The converter includes the variant in
its cache key so these changes leave the ordinary jump and incoming tag poses alone. The super-jump
chain maps LP, LK, LP, LK to attacks 12, 15, 13 and 16. Punches can link to a kick of the same
strength. Kicks advance the strength. Of the air normals, only HP and HK carry `AERIAL_FINISH`.

Apply `pl_jump_hit_ck` before a buffered button can reset the first hit. The engine reduces the
upward speed once per super jump. The light and medium hits use 10 and 11 ticks of hit stop, and
decreasing lift as the fighters approach the apex. Test continuous damage and both combo counters
through HP, HK, air Genei Kick and Double Genei Kick. Include a low LK starter and a short opponent.

### Throws and team actions

`build_grips` reads the two ground paths from the source throw table. For the HP
shoulder throw, `shoulder_hold` uses the grip number to choose the target pose and
interpolate its position over each picture. The height accounts for the defender's
size. At the wall Kyosuke yields space. The victim goes over his shoulder and lands
in front of his new facing, close to his feet. The leg throw uses the common hold
path and the air throw has its own release event. Each normal throw counts once
and applies damage on release.

The lever picks the side the rival is sent to, for the normal throws of all four additions
(`include/fighter_throw.h`). The host reads it once, at the press. The additions also read it
through the freeze and six more ticks, so forward and then back at once turns the throw.
Yun's kick throw carries the rival across, so forward starts it with his back to the rival.
Kyosuke's shoulder throw is the exception: it reads no lever and always lands behind him,
because turned forward the target has to slide round to his back. The CPU keeps each throw's
usual side.
`linux_fighter_throws.py` checks every throw on both sides and at the edges.

When a disc fighter throws an addition, `fighter_grip` resolves positions from that thrower's size-indexed data and retains a matching pose and orientation. The legacy pair of disc fighters continues to use its existing row.

Snapback uses the Upper pose and its own force-out reaction. The team's delayed-hyper system pays for the incoming move once.

### Assist exit

Kyosuke performs Lightning Upper (α), Cross Cutter (β) or Genei Kick (γ) at medium strength.
After the move, `team_end_ck` routes either reserve to `act_change_assist_end`. Supply a gesture
in **group 24, entry 4** for this step. The engine runs the exit timer and switches to the leap
in entry 2. Entry 3 belongs to the teammate calling the assist.

Kyosuke adjusts his glasses using all 14 poses of O(0). The converter scales the cumulative pose
times from 120 to 40 simulation ticks, preserving the longer hold on sprite 291. A separate
conversion key keeps the full-length taunt in groups 20 and 21. The assist plays the move's
audio and skips the long manual taunt line. Keep the gesture vulnerable and free of attack boxes.
Test a second call and a hit during the gesture. The engine handles the interruption and retreat.

### Incoming tag

Group 20 entry 8 plays Kyosuke's downward kick A(22). Hold its last active pose through tick 26
so the foot reaches short standing opponents such as Servbot. Keep the original attack box and
leave the ordinary jumping medium kick's timing alone. The `KY_AT_TAG` row follows the common tag rules.
A clean hit deals 10 base damage with 10 ticks of hit stop. Reaction 10 (`dm_away`) keeps the rival
in the air through the turn and drop. `NO_VEC` prevents the incoming fighter's descent from flattening
the launch. Use direction 31, power 10, and the aerial finish, no weight and no chip flags.
The engine handles the landing and wake-up. A grounded block must leave the rival on the ground and unharmed.

Entry 9 uses the same four source poses as a regular jump landing, with a separate 40-tick recovery
for a tag. Hold the first, low pose for 16 ticks and the next three for 8 each. Check a tag out and
back against an opponent trying to attack, then repeat with a block. The defender should be able to
punish a blocked tag. Ordinary jump recovery must remain short.

## Moves

The inputs below use direction numbers facing right. P and K are logical punch and kick actions. PP and KK mean both strengths together.

| move | input | number | animations (group 21) |
|------|-------|--------|-----------------------|
| Cross Cutter | 236 P | 0 | 3-5; air 6-8 (number 4); landing 9-11 |
| Lightning Upper | 623 P | 1 | 24-26; the Genei Kick may follow a hit (43) |
| Genei Kick | 236 K | 2 | 18-20; landing 21-23; air 45-47 (number 3) |
| Shadow Breaker | 214 P | 7 | 12-14; landing 15-17 |
| Super Cross Cutter | 236 PP | 5 | 27-29 |
| Super Lightning Upper | 214 PP | 9 | 30-32 |
| Double Genei Kick | 236 KK | 6 | 33-35; landing 36-38; air 48-50 |
| Final Symphony | 63214 KK, level 3 | 10 | 39 (reach), 40 (the sequence) |
| taunt | taunt button | 8 | 0 |
| Snapback | 236 + assist | 11 | 24 with a snapback flash |

Use the light or heavy variant directly and the middle strength for an assist. The one-bar hypers use the long versions of the original animations. `ky_flash_wait` replaces the source freeze with `pl_hyper_start` at the marked frame. `kyosuke_hyper_cost` gives the command check, flash and delayed team payment the same cost. Final Symphony uses three bars. The other hypers use one. Set the meter once in tests so an incorrect charge remains visible.

### Lightning Upper

Both punches and the α assist use the rising column in group 23, entries 6–8. The first two
frames have no attack box. Guard checks in `em_atck_out_ck` read the previous tick's attack
list, so `k1_mov` sets `CG_ATCK_ON` during startup without adding a box. On the first active
frame, `shot_row` takes the attack row from `cg_flag2`. Reading it only at creation leaves
row 0, the standing light punch. Keep the column single-hit through recovery.

Test a clean hit and a block at close range. Against Ruby Heart the column deals 8 damage
on hit and 1 on block. With Kyosuke on point, a clean hit allows the two kicks of the
Genei Kick follow-up. A block or miss must leave the follow-up unavailable.

### Genei Kick and Double Genei Kick

The last contact of air Genei Kick carries `AERIAL_FINISH`. On a super-jump combo
the engine prevents air recovery. This move keeps its own knockback and camera so
both fighters finish their original arcs. Kyosuke recovers before the opponent can
counter after LP, LK, MP, MK into 236 K. The defender can still roll on landing.
Regular jumps, grounded kicks, misses, blocks and Double Genei keep their own behavior.

The regular kick has two contacts. Its effect is entry 20 on the ground and in the air. For Double Genei,
entry 31 plays the full seven-pose arc. Entry 27 holds a single picture. Entry 36 follows the rising leg.
The effect must also end if its owner stops the move. A consecutive change of contact covers the previous
foot position as well, so a foot passing from waist to overhead can still strike a crouching opponent.

A clean hit puts the opponent into timed stagger (reaction 19). `kick_target` checks both damage owners, the
reaction, state and life before moving anyone. The regular kick follows the rising foot. For Double Genei,
`kick_juggle` maintains the stagger through the two rises with bounded movement, then the wave takes over.
The full route has seven body contacts and five wave contacts. Only the last wave launches. Keep the guard,
whiff, interruption and KO paths separate. A high air attack can pass over a short opponent before it connects.

### Shadow Breaker

Discard the previous normal's hit result on entry. During the active hop, `ky_tick` verifies the
unguarded body contact, the attack row, and both damage owners. The first valid hit creates effect
22/25 at the struck fighter's ground position and requests sound row 42. A whiff, guard or cancelled
normal must never start the bolt. Verify both strengths and a hit cancelled into the heavy version.

### Final Symphony

The half circle and both kicks must start move 10. Verify the move number when testing at point blank, where
pressing both kicks without a recognised motion can produce an ordinary throw.

1. Entry 39 uses a negative second attack box for `pl_catch_ck2`, which refuses a target reeling from a hit.
   `symphony_struck` accepts one that Kyosuke's side has just struck, against its body boxes, so the grab
   ends a combo from any normal that leaves the target in reach. A target lying down, or sent above him by
   the launcher, stays out. `linux_kyosuke_symphony.py` checks the routes. A guard or miss never enters the paired
   animation. `pl_sp_catch_set` counts the opening contact. Entry 40's first type event supplies the lift
   damage from source row 31.
2. Centre the throw on the camera's target, adapting the arcs to the opponent's height. `kyosuke_hold` uses
   the captured fighter's own caught and damage poses. Hold the recoil on contact, alternate head
   and body hits during the flurry, and transition from rising to tumbling at the apex. The target
   faces each attacker and leaves the final impact back first.
3. Hinata and Batsu enter from opposite sides. Play their own shot entries 13–15. For each active contact
   intersect the attack box with the captured player's current hurt boxes. Draw the spark in the overlap,
   apply damage and count the strike exactly once. A missed sample may connect on the next active pose.
4. The opening, seven hits from the far side, two from the near side and the three-way finish give 13
   contacts. Each partner can hit on the same tick. `finish_wait` synchronises their last poses with the
   private strike box on Kyosuke's final kick. The throw handler applies the last damage using his own row.
5. Start the same ground bolt and sound once at the three-way finish. The effect adds no damage or hits.
   Pause on impact for eight ticks, launch away and let both partners retreat. Restore the camera on landing
   or a broken capture. Keep the camera height and entry distances tuned to this game's playfield.

The source `pshl25.c` uses ordinary alpha blending on both figures and additive blending on their effects.
The shot system schedules the partners. Their hits belong to the captured pair, so a bystander cannot take
damage from a partner's animation.

## Mapping a new action

Trace `timer`, `type`, `prm`, sound and contact at each source tick. Select the target group, then match every pose and event. Test a clean hit, a guard, a miss, a trade and a KO. Check the object list after a tag or interruption. Snapshots and logs should stay outside the repository.

| CvS2 call or field | MvC2 here |
|--------------------|-----------|
| `pl_char_set(w, 2, n)` | `pl_char_set(pl_w, Char_Special, n)` (group 21) |
| `pl_char_move(w)`, `cg_end_flag < 0` | `pl_char_move(pl_w) < 0` |
| `pl_to_normal(w)`, `pl_suki_move` | `ky_end` (`pl_stand_ret` or `pl_jump_ret`), `ky_suki` |
| `pl_jump_sub`, `pl_rate_add_y`, `rate_x/y/gy` | `ky_arc`; speeds are `KY_X`, `KY_Y` of the CvS2 number, `acc.y` is the gravity |
| `land_pos_ck`, `land_pos_set`, `ef_gr_set` | `ky_landed`, `ky_touch_down` (sets `ground_y`, `pl_land_ef_set`) |
| `pl_special_req = 1`, `pl_spcom_ef`, `super_time_set` | `ky_flash_wait`: calls `pl_hyper_start` once on `cg_prm` |
| `super_add(w, n)` | `pl_gauge_add` in `ky_start` |
| `pshlxx_set(w, kind, no)` | `kyosuke_shot_set` (one `work_get(CHAIN_SHL)`, master in `master_w`) |
| `pshl_tbl_set(ew, n)` | the box set is chosen by the shot's animation (`shot_set_of`); hit rows come with the frame (`cg_flag2`) |
| `pshl_hit_stop_ck` | `shot_hit_stop`: the shot's own `hit_stop`, set by `hit_data_set`, counts down |
| `Pull_hitck(NULL, W_SHOT, 0)`, `Push_hitck` | `work_get`, `Push_work` (a get clears the first 0x1d0 bytes, so `unk_114[0]` starts 0) |
| `w->pl_shl_cnt` | `lw->shl_cnt`, recounted from the works by `kyosuke_shot_count` before a command uses it |
| `shl_hit_flag` | `lw->hit_seen`, set by `shot_hit` for a shot of his that landed (`kyosuke_landed` also reads his own `hit_flag`) |
| `ew->hit_flag`, `ew->reflect_flag` | `hit_flag`, `hit_box_no` (a clash); a shot that CvS2 does not let others meet has `dm_flag = 0` |
| `screen_lr_ck(ew)` | `scr_in_x_ck(ew)` |
| `catch_out`, `ok_catch`, `w->vs_player->...` | `pl_catch_ck2` + `pl_sp_catch_set`, the holder's `TBL_HOLD` routine, `catch_damage` with `em->atck_no`, `symphony_finish`. The opponent is `target_w` |
