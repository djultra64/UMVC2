# Ultimate Mode rebalance guide

**UMVC2 0.3.2 · Windows and Linux · djultra64**

Pick **Ultimate** in Single Player, local Versus or Training. The badge under the timer
shows when the rebalance is active. This guide covers the 56 returning fighters. For
Maki, Vega (Claw), Yun and Kyosuke, see the [newcomers’ moves](../ports/port/dist/PLAYING.md#extra-fighters)
and [damage checks](mods/fighters/damage-balance.md).

[Team selection](#teams) · [Combat rules](#combat) · [Damage](#damage) · [Fighter index](#fighters) ·
[Matchups](#matchups) · [Practice teams](#practice) · [Verification](#tests) · [References](#evidence)

<a id="teams"></a>

## Team selection and match scope

- Each side picks **three different fighters** and chooses **α, β or γ** for each.
  Both reserves can assist whenever they are available. Opponents can mirror your team,
  and the two Wolverines count as different fighters.
- All 56 returning fighters are available in Ultimate. Unlock the four newcomers in
  [Secret Factor](GAME_MODES.md#saving) or enable **Unlock All** to try all 60.
  The cursor skips fighters already on your side. [Random Select](GAME_MODES.md#selection)
  follows the same rule.
- Each team starts with one bar of super meter and each fighter has 144 life. The clock,
  timeout, recoverable health, tags, snapbacks, Variable Counters and team supers follow
  MVC2 Original except for the move changes below. A Delayed Hyper Combo (DHC) spends
  meter to chain into a teammate's super.
- Ordinary Arcade opponents field three fighters. Both sides use Original combat rules
  for all three forms of Abyss. Online Mode and Score Attack also use Original.

<a id="combat"></a>

## Combat rules

### Timing, hits and ownership

- A **step** is one active simulation update of the relevant action. Exclude pauses and freezes.
  Mirror box changes when facing reverses. An extension on one edge preserves the opposite edge
  and the fighter's vulnerable area. Box coordinates are in game units, independent of screen scaling.
- A **confirmed hit** requires the specified move to cause a hit reaction on the same opposing point
  fighter in one uninterrupted chain. A block, armored absorption, projectile clash or partner's hit
  cannot trigger that bonus. Track hits on assists separately. Two lights describe two light inputs,
  including chains where the second becomes a medium.
- A **landing buffer** stores a single command for three active steps before landing. Discard it on
  interruption or expiry. Check state and meter on landing, respect mandatory recovery and execute
  at the first legal grounded step. Never pay in the air for a grounded move.
- Track state by side, fighter and activation. Distinguish new projectiles or reserves even if a
  work slot gets reused. Clear temporary state on reset, KO or exit to the menu. Keep powers and
  timers with their owner. Juggernaut's stored charge survives a tag.
- Rogue and Thanos use the same conditions, costs and recovery for human and CPU commands.
  [Command handling](../src/pl_com.c) preserves Bison and Strider's scripted attacks.
  See [controls](GAME_MODES.md#confirmation) for remapping and controller prompts.

<a id="guard"></a>

### G · Manual air guard after a KO

Mark a fighter arriving through `change_next` after a KO in [pl_team.c](../src/pl_team.c).
Only during that arrival, allow another air block after the first block or pushblock. Require a
blockable threat and the correct direction, including after a side switch. Ignore only the previous
`air_guard_cnt` restriction in the guard request. Preserve the contact check in `pl_damage`, the
attack checks in `jump_atck_ck`, the 22-step special restriction and the 30-step normal throw protection.
Grant no automatic block, new attacks, invulnerability or extra throw protection.

End the exception on landing, attack, dash, flight, taking a clean hit, being thrown, leaving play,
KO or reset. Keep voluntary tags, `change_snap` and DHCs outside this exception.

**Sentinel's late laser** must remain manually blockable in any otherwise legal guard situation.
Check the crouching heavy punch beam, effect `0x3403` type 1, through the final segment that can hit.
Trace even and odd steps on both sides. Preserve an already valid guard. If the threat signal lapses,
repair only that signal. Preserve beam duration, collisions and damage. The native guard test traces both parities through the last damaging segment. See [pl_act.c](../src/pl_act.c), [pl_dmg.c](../src/pl_dmg.c) and [shl34_03.c](../src/shl34_03.c).

<a id="meter"></a>

### M · Repeated whiffs during a super jump

For **Storm and Ruby Heart only**, count body normals in each super jump. Pay the first normal's
full startup meter. From the second, pay half rounded down and hold the remainder for that action.
Pay the remainder once on contact with point or assist, including block or armor. Discard it on a whiff.
Hitting both opponents pays one remainder. Three eight-unit whiffs give 8 + 4 + 4 = 16 units.
If the last two connect, startup meter totals 24 before any separate contact awards.

Keep `gauge_no` intact, preserve both sides' contact meter and the five-bar ceiling, and never take
back meter already awarded. Flight toggles retain the count. Reset on landing, taking damage,
being grabbed, leaving play or restarting. Exclude ordinary jumps, grounded attacks, specials,
standalone projectiles and assists. See `pl_atck_gauge_add` in [pl_act.c](../src/pl_act.c) and
`dm_gauge_add` in [pl_dmg.c](../src/pl_dmg.c).

<a id="repetition"></a>

### R · Three forced cycles and a finisher

Allow three complete cycles of a listed route before intervening. Count separately by victim and
route, outside the HUD and `dm_hit_cnt`. Start on a connected opener and close on the listed end event.
Count each activation once. Extra hits can occur in between. Pool light and heavy variants of the
same route. Iron Man and War Machine have separate counts. A corner means the horizontal stage limit.

| Fighter | One complete cycle | After three, intercept this next hit |
|---|---|---|
| Magneto | Super jump light kick, diagonal downward dash, another connected kick and landing | First kick of the next super jump |
| Iron Man | Regular jump normal, connected up + heavy punch and landing | First normal of the next regular jump |
| War Machine | Regular jump normal, connected up + heavy punch and landing | First normal of the next regular jump |
| Blackheart | One demon volley captures and releases the same victim | Capture by another volley |
| Sabretooth | Crouching light and medium kicks into corner Wild Fang, then release | Low kick starting another chain in that corner |
| Chun-Li | A stomp hits and allows the bounce | Another stomp |
| Zangief | A lariat activation connects and ends while the victim still lacks control | Another lariat |
| Amingo | Air Kaze no Sakebi connects in the corner, then Amingo lands | Another air Kaze in the corner |

If the next listed starter would connect, replace its effect with a recoverable knockaway. Grant
no damage, meter, capture or additional hit. Protect the victim against strikes, throws and off-the-ground
pickups through the first step accepting a defensive action, even in the corner. A different finisher,
a super or a paid DHC remains available. A variant sharing the same opener can also trigger the exit.

Reset when a legal input could prevent the continuation for at least one step, even if the defender
does nothing. A pause, an unavailable recovery or the end of the displayed combo is insufficient.
Clear the count when the victim dies, leaves play or the match resets. An assist, side switch or
attacker's DHC alone never clears it. Keep [combo_dm_clr](../src/combo.c), normal damage scaling and
`NO_SCALE` exceptions intact. Which routes connect depends on the opponent and the spacing.

<a id="damage"></a>

## Damage checks and implementation boundaries

The figures below use [combo_hit2](../src/combo.c), [dm_calc](../src/pl_dmg.c)
and the [rate tables](../src/chrdef.c). They measure isolated hits. For examples of
how attacks connect in a match, see the [practice teams](#practice).

### Defense and controller parity

The factor is incoming damage over 32. Higher means more damage taken. Nine returning fighters have a different factor in Ultimate.

| Fighters | Original → Ultimate |
|---|---|
| Akuma, Roll, Servbot, Wolverine (bone) | 44 → 38 |
| Anakaris, Spider-Man, Strider Hiryu, Wolverine (adamantium) | 40 → 38 |
| Sentinel | 24 → 26 |
| Other 47 returning fighters | Unchanged |

Ultimate uses the Versus damage formula for human and CPU players. Difficulty still
affects [CPU decisions](../src/cpu_level.c). At damage level 1 and handicap 2, a base-16
hit on full-health Ryu deals 16 damage with either a CPU attacker or defender. In Original,
the same test at internal damage indices 0, 12 and 31 gives 12, 16 and 20 respectively.

**Hits to KO.** The 896 series cover 56 fighters, two sets of defense values and eight attack bases.
Start at 144 health on point, with neutral settings, no healing, armor, guard, partner hits or powers.
Reset the combo index for each hit, retaining remaining health. Apply the factor and the low-health
rate (24/32 at 20–36 HP and 20/32 at 1–19 HP), truncate and keep at least one damage. Fighters
sharing a factor produced identical results. Read each column as the base damage of one hit.

| Factor / 32 | 4 | 8 | 12 | 16 | 18 | 22 | 24 | 32 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 24 | 63 | 29 | 19 | 14 | 13 | 10 | 9 | 7 |
| 26 | 54 | 27 | 18 | 13 | 12 | 10 | 9 | 6 |
| 28 | 54 | 24 | 17 | 12 | 11 | 9 | 8 | 6 |
| 30 | 54 | 24 | 15 | 11 | 10 | 8 | 8 | 6 |
| 32 | 42 | 20 | 14 | 10 | 9 | 8 | 7 | 5 |
| 34 | 42 | 20 | 14 | 10 | 9 | 7 | 7 | 5 |
| 36 | 42 | 19 | 13 | 9 | 8 | 7 | 6 | 5 |
| 38 | 42 | 18 | 12 | 9 | 8 | 6 | 6 | 5 |
| 40 | 34 | 17 | 11 | 8 | 8 | 6 | 6 | 4 |
| 44 | 32 | 15 | 10 | 8 | 7 | 6 | 5 | 4 |

### Shared moves and simultaneous hits

- **Captain Corridor β.** In `dm_data_set`, locally substitute 18 for 22 before `dm_calc` only
  for owner `PL_CAPTAIN_COMMANDO`, `pl_personal == 1`, `team_no != 0`, `team_type == 8` and
  `(dm_atck_no & ATCK_NO_MASK) == 0x4E`. Apply against point and reserves. Keep chip, the point
  version and type 3 counter unchanged. Against Ryu this moves the isolated KO from 8 calls to 9.
  Against Sentinel the combined change goes from 10 to 12 calls, even as he takes fewer normals
  to defeat. The assist still covers the original space.
- **Captain Sword.** In `shl38_02_push`, compute the usual push. Only if it would separate the
  victim from the next segment, reduce the vertical push by up to four units per confirmed hit.
  Respect direction and floor. Allow the route to drop if the correction is insufficient.
- **Cable.** Count damaging air Hyper Viper Beam (AHVB) activations per victim until the same
  defensive opportunity as in R. All 16 segments share one activation ID. Blocks never increment
  the count. The reduction starts on the first hit of activation three. Ten synthetic hits on Ryu
  (four `0x39` then one `0x3A`, twice) dealt 31 → 21, 14 → 11 and 10 → 10 damage at initial hit
  indices 1, 11 and 21. The one-point floor can absorb the entire reduction late in a combo.
- **Juggernaut.** Store the visible charge outside the move's temporary state. Apply 48/32 once
  in place of the existing multiplier. For simultaneous contacts prioritize point, then reserves
  in team order. A throw consumes on capture and applies the bonus to its first damage event.
  A projectile clash leaves the charge intact.
- **Sakura.** Count both teleport directions in the last 150 active steps including the current
  start. Add a new vulnerable standing phase after pose 44. Extending that pose preserves its
  empty hurtbox and defeats the punish.
- **Jill and War Machine.** Bind any correction to the activation and target that earned it. Stop
  when the target leaves or regains control. Preserve projectiles already in flight.
- **Hayato.** Charge the partner's DHC cost and end Plasma Field in one operation when the
  transition succeeds. A rejected request changes neither the field nor the balance.

<a id="fighters"></a>

## The 56 returning fighters

The alphabetical index links to each fighter's hexadecimal ID. The two numbers show Original and Ultimate
incoming damage factors. The 44 individual changes comprise 22 buffs, 15 input or consistency fixes,
four reductions and three mixed changes. Three more fighters receive only the [repetition rule](#repetition)
as their specific adjustment. Nine retain their kits. Shared rules still apply to everyone.

| Fighter | Change | Factor | Fighter | Change | Factor |
|---|---|---|---|---|---|
| [Akuma](#fighter-1e) | Buff | 44 → 38 | [Magneto](#fighter-2c) | Rule R only | 34 → 34 |
| [Amingo](#fighter-15) | Buff | 32 → 32 | [Marrow](#fighter-16) | Buff | 38 → 38 |
| [Anakaris](#fighter-04) | Buff | 40 → 38 | [Mega Man](#fighter-1c) | Buff | 34 → 34 |
| [B.B. Hood](#fighter-1f) | Buff | 34 → 34 | [Morrigan](#fighter-03) | Input or consistency | 38 → 38 |
| [Blackheart](#fighter-35) | Input or consistency | 28 → 28 | [Omega Red](#fighter-30) | Input or consistency | 30 → 30 |
| [Cable](#fighter-17) | Reduction | 32 → 32 | [Psylocke](#fighter-08) | Preserve | 36 → 36 |
| [Cammy](#fighter-24) | Input or consistency | 36 → 36 | [Rogue](#fighter-0a) | Buff | 30 → 30 |
| [Captain America](#fighter-0b) | Input or consistency | 30 → 30 | [Roll](#fighter-1d) | Buff | 44 → 38 |
| [Captain Commando](#fighter-38) | Mixed | 32 → 32 | [Ruby Heart](#fighter-13) | Reduction | 32 → 32 |
| [Charlie](#fighter-21) | Buff | 32 → 32 | [Ryu](#fighter-00) | Buff | 32 → 32 |
| [Chun-Li](#fighter-1b) | Input or consistency | 34 → 34 | [Sabretooth](#fighter-2b) | Rule R only | 34 → 34 |
| [Colossus](#fighter-32) | Buff | 26 → 26 | [Sakura](#fighter-22) | Mixed | 32 → 32 |
| [Cyclops](#fighter-06) | Preserve | 32 → 32 | [Sentinel](#fighter-34) | Reduction | 24 → 26 |
| [Dan](#fighter-23) | Buff | 36 → 36 | [Servbot](#fighter-3a) | Buff | 44 → 38 |
| [Dhalsim](#fighter-25) | Input or consistency | 36 → 36 | [Shuma-Gorath](#fighter-2d) | Input or consistency | 36 → 36 |
| [Doctor Doom](#fighter-0f) | Preserve | 30 → 30 | [Silver Samurai](#fighter-2f) | Preserve | 30 → 30 |
| [Felicia](#fighter-20) | Preserve | 36 → 36 | [SonSon](#fighter-14) | Input or consistency | 38 → 38 |
| [Gambit](#fighter-28) | Input or consistency | 32 → 32 | [Spider-Man](#fighter-0c) | Buff | 40 → 38 |
| [Guile](#fighter-02) | Preserve | 32 → 32 | [Spiral](#fighter-31) | Preserve | 34 → 34 |
| [Hayato](#fighter-12) | Buff | 34 → 34 | [Storm](#fighter-2a) | Reduction | 34 → 34 |
| [Hulk](#fighter-0d) | Preserve | 28 → 28 | [Strider Hiryu](#fighter-05) | Buff | 40 → 38 |
| [Iceman](#fighter-09) | Preserve | 36 → 36 | [Thanos](#fighter-36) | Buff | 30 → 30 |
| [Iron Man](#fighter-33) | Rule R only | 32 → 32 | [Tron Bonne](#fighter-10) | Input or consistency | 30 → 30 |
| [Jill](#fighter-11) | Input or consistency | 34 → 34 | [Venom](#fighter-0e) | Buff | 32 → 32 |
| [Jin](#fighter-37) | Buff | 32 → 32 | [War Machine](#fighter-2e) | Input or consistency | 32 → 32 |
| [Juggernaut](#fighter-29) | Mixed | 28 → 28 | [Wolverine (adamantium)](#fighter-07) | Buff | 40 → 38 |
| [Ken](#fighter-27) | Input or consistency | 34 → 34 | [Wolverine (bone)](#fighter-39) | Buff | 44 → 38 |
| [M. Bison](#fighter-26) | Input or consistency | 32 → 32 | [Zangief](#fighter-01) | Buff | 28 → 28 |

<a id="fighter-2a"></a>

### 0x2A · Storm

Reduction · [pl_act.c](../src/pl_act.c) · [pl_dmg.c](../src/pl_dmg.c)

- **Meter and DHC exits.** Apply [M](#meter) from the second body normal of each super jump. Hold back
  half the startup meter until the attack makes contact. A whiff forfeits the reserve.
- **Why.** Storm can still run away to protect a lead, but funding Hail Storm that way takes longer.
  Keep flight, the ability to block after an air dash and the super's extra hits.
- **Counterplay.** Close the gap on the ground during her second whiff and force her to land before she
  builds a full bar.
- **Practice.** Super jump, whiff two normals and land. Repeat with the second normal connecting. That
  contact should earn the full startup amount.

<a id="fighter-34"></a>

### 0x34 · Sentinel

Reduction · [shl34_03.c](../src/shl34_03.c) · [pl_act.c](../src/pl_act.c)

- **Air control and drones.** Raise the incoming damage factor from 24/32 to 26/32. Treat the late part
  of the crouching heavy punch laser as a threat for as long as it can still hit.
- **Why.** The opponent gets a chance to block and a slightly better return for getting in. Keep armor,
  flight, drones, chip damage and the ability to punish a defensive mistake.
- **Counterplay.** Block through the last laser segment, pushblock and challenge the retreat. Respect
  Sentinel's armor.
- **Practice.** As Sentinel, fire the laser just before the CPU lands. Against Sentinel, hold back on
  the way down. G still requires the correct direction.

<a id="fighter-2c"></a>

### 0x2C · Magneto

Rule R only · [pl_team.c](../src/pl_team.c) · [combo.c](../src/combo.c)

- **Fast openings.** Keep crouching light kick and the air dash unchanged. Apply [R](#repetition) to the
  fourth uninterrupted ROM loop. Preserve the first hit's startup.
- **Why.** Speed defines Magneto's approach. Limit what he can repeat after an opening while retaining
  side switches and resets the defender can block.
- **Counterplay.** Pushblock before the cross-up and watch which side he lands on. A gap that allows
  defense gives Magneto a legitimate new mix-up.
- **Practice.** Open with a low kick and end a short air combo with a super. Keep the same timing.
  Test the fourth loop with scripted inputs.

<a id="fighter-17"></a>

### 0x17 · Cable

Reduction · [shl17_03.c](../src/shl17_03.c) · [pl_dmg.c](../src/pl_dmg.c)

- **Assist punishes.** Starting with the third Air Hyper Viper Beam (AHVB) activation that hits the same
  target in a forced sequence, reduce base damage before scaling on every subsequent hit, including that
  activation's first hit. Attack `0x39` goes from 4 to 3 and `0x3A` from 3 to 2.
- **Why.** Two bars still buy a strong punish against flight or an exposed assist. Keep the meter cost,
  one-point damage floor, ground version and Psimitar's protection.
- **Counterplay.** Feint an assist call to bait the beam and punish its recovery. Cable's first two bars
  remain dangerous.
- **Practice.** Land one or two consecutive air beams, then another after a real defensive gap. The
  first two retain their damage and the gap resets the count. Test the third consecutive activation with
  scripted inputs.

<a id="fighter-33"></a>

### 0x33 · Iron Man

Rule R only · [combo.c](../src/combo.c) · [pl_team.c](../src/pl_team.c)

- **Conversion and finisher.** Apply [R](#repetition) to repeated jumps ending in up plus heavy punch.
  Allow standing heavy punch into Proton Cannon after the third loop.
- **Why.** The loop limit still leaves Iron Man a way to finish a clean confirm with Proton Cannon.
- **Counterplay.** Vary assist timing to avoid giving away a launcher. After a KO, block again against
  the incoming projectile.
- **Practice.** Do a short air combo and finish with a grounded Proton Cannon when the route allows
  it. The beam's hit count alone must never trigger a knockaway.

<a id="fighter-31"></a>

### 0x31 · Spiral

Preserve · [s_pl31.c](../src/s_pl31.c)

- **Sword zoning.** Spiral keeps her original teleport recovery and the timing between swords.
- **Why.** Long-range punishes force teams with strong air control to move. Opponents can still chase
  the reload or anticipate where Spiral will reappear.
- **Counterplay.** Approach behind cover during the reload and save the dash for her reappearance.
- **Practice.** Load swords, switch sides and attack as Spiral reappears. The first legal action
  should come out at the same time as in Original.

<a id="fighter-35"></a>

### 0x35 · Blackheart

Input or consistency · [s_pl35.c](../src/s_pl35.c) · [pl_com.c](../src/pl_com.c)

- **Vertical control.** On exit from Heart of Darkness, discard only a dash request completed before the
  super freeze. Keep new commands entered during the legal exit window. Apply [R](#repetition) to
  repeated demon captures.
- **Why.** A stale dash could give away a punish. This defines a testable exit even if the fault never
  occurs. Keep the meter awarded to the opponent and the commitment of Blackheart's forward dash.
- **Counterplay.** Take the space under his jump and force him to choose between landing exposed and
  spending meter for cover.
- **Practice.** Dash forward, use the super and release the direction. Repeat with a fresh dash
  command on exit. Only the second sequence should produce a dash after the super.

<a id="fighter-0f"></a>

### 0x0F · Doctor Doom

Preserve · [s_pl0f.c](../src/s_pl0f.c)

- **Sustained cover.** Keep the rocks' duration, chip damage and assist availability. Preserve Doom's
  air dash and normals.
- **Why.** Strider still needs good positioning and must expose Doom to get cover. Strider's improved
  durability already helps the team.
- **Counterplay.** Pushblock to disrupt the spacing of the rocks and punish Doom if his partner leaves
  him exposed.
- **Practice.** As Strider, call the rocks up close and then from far away. A poorly spaced call
  should still leave a gap or expose Doom.

<a id="fighter-05"></a>

### 0x05 · Strider Hiryu

Buff · [s_pl05.c](../src/s_pl05.c) · `warp_ck` and `kabe_ck`

- **Orb pressure.** Lower the incoming damage factor from 40/32 to 38/32. Kabe Hari Tsuki requires a
  quarter-circle back ending in straight back held as punch is pressed. Warp keeps priority and its
  final diagonal.
- **Why.** Distinct wall and teleport commands prevent accidental loss of position. Strider remains
  fragile. Keeping Ouroboros duration and cost limits the combined benefit with Doom's rocks.
- **Counterplay.** Pushblock Strider away from the rocks and wait out Ouroboros. Meter expenditure still
  matters.
- **Practice.** Finish Warp on the diagonal, then use the wall command ending in straight back plus
  punch. Repeat on the other side. Both moves should remain accessible.

<a id="fighter-06"></a>

### 0x06 · Cyclops

Preserve · [s_pl06.c](../src/s_pl06.c)

- **Anti-air conversion.** Keep the anti-air assist, recovery, damage, health and the outcome of the
  heavy throw. Add no guaranteed knockdown.
- **Why.** Cyclops gives teams another way to cover the air and convert a hit. The Captain Corridor
  adjustment already changes his appeal relative to Commando.
- **Counterplay.** Keep the jump short of his anti-air angle and look for a punish as the assist leaves.
- **Practice.** Call Cyclops to intercept a jump, then call again as soon as he has left and the rules
  allow it. The interval should match Original.

<a id="fighter-08"></a>

### 0x08 · Psylocke

Preserve · [s_pl08.c](../src/s_pl08.c)

- **Close-range extensions.** Keep the α assist, recovery after the soft knockdown, durability and exit
  timing.
- **Why.** The follow-up off the ground supports several pressure teams. R limits Magneto's repetitions
  while preserving the initial opening for her other partners.
- **Counterplay.** Bait the call from outside its line of attack and punish the exit. If it knocks you
  down, roll away from a late pickup.
- **Practice.** With a short-range point character, call α and pick up the opponent before the roll. A
  late pickup should still be able to miss.

<a id="fighter-38"></a>

### 0x38 · Captain Commando

Mixed · [pl_dmg.c](../src/pl_dmg.c) · [shl38_02.c](../src/shl38_02.c)

- **Vertical interception.** Reduce Captain Corridor β from 22 to 18 only on a regular assist call.
  After a confirmed Captain Sword hit, correct vertical push by up to 4 units per hit if it would
  separate the target from the next segment.
- **Why.** Keep startup, protection and height. Heavy Corridor retains 22 on point and as a counter. The
  sword gains consistency while a missed first hit still fails to track.
- **Counterplay.** Threaten from the side and punish the retreat. A successful assist still buys space.
- **Practice.** Call β against a jump, then use heavy Corridor on point. Confirm Captain Sword up
  close and in the corner. Missing the opener should still leave a punish.

<a id="fighter-25"></a>

### 0x25 · Dhalsim

Input or consistency · [s_pl25.c](../src/s_pl25.c)

- **Reach and controlled descent.** During Yoga Float only, require a fresh down input on the attack
  step or either of the two preceding steps to trigger a drill. Holding down longer gives the button's
  normal flight attack.
- **Why.** Dhalsim can attack while descending without diving accidentally. Preserve drills outside
  flight, reach, teleport and pressure.
- **Counterplay.** Anticipate an extended normal and punish the limb. A drill still commits Dhalsim to
  its trajectory.
- **Practice.** Hold down in flight for more than two steps before attacking. Release and press down
  again with the attack. Only the second input should start a drill.

<a id="fighter-13"></a>

### 0x13 · Ruby Heart

Reduction · [pl_act.c](../src/pl_act.c) · [pl_dmg.c](../src/pl_dmg.c)

- **Mobility and cover.** Apply [M](#meter) from the second body normal of each super jump. Keep
  close-range Schwarzaile recovery and the specific damage scaling of Ruby's attacks.
- **Why.** Ruby keeps her movement paths and the option to spend meter to close distance. An opponent
  who anticipates a head-on approach can still punish it.
- **Counterplay.** Chase her landing. Block a close Schwarzaile and strike during recovery.
- **Practice.** Try two airborne normals from far away, then up close. Landing starts a fresh count. A
  blocked Schwarzaile at close range should still leave Ruby exposed.

<a id="fighter-04"></a>

### 0x04 · Anakaris

Buff · [pl_dm.c](../src/pl_dm.c) · [s_pl04.c](../src/s_pl04.c)

- **Curse setups.** Lower the incoming damage factor from 40/32 to 38/32. A second curse before the
  victim regains a legal defensive option can still score its ordinary hit where applicable, but cannot
  restart or extend the transformation.
- **Why.** Anakaris gets more room to set up with teammates. Transformation can reset the visible
  counter, so relying on the combo display alone could allow a permanent lock.
- **Counterplay.** Interrupt the partner's setup and defend as soon as control returns. Reapplying the
  curse cannot refresh its timer during the forced sequence.
- **Practice.** Curse, chase and try again with the usual commands. A new full transformation becomes
  available only after a genuine defensive opportunity.

<a id="fighter-24"></a>

### 0x24 · Cammy

Input or consistency · [s_pl24.c](../src/s_pl24.c)

- **Fast meter punish.** After the first clean hit of Killer Bee Assault, replace the bounce variation
  of −1, 0, +1 or +2 with 0 for that sequence against that victim. Consume the same random draw.
- **Why.** The trajectory becomes more repeatable. Keep the risks of the initial approach, blocked
  attempts, invulnerability timing and the assist. Poor height still matters.
- **Counterplay.** Change height or feint a jump to make the super's opener miss. The correction
  requires a hit.
- **Practice.** Confirm the super twice from similar heights at midscreen and compare the bounce. A
  super started out of range should still miss.

<a id="fighter-2e"></a>

### 0x2E · War Machine

Input or consistency · [shl2e_06.c](../src/shl2e_06.c)

- **Ranged finisher.** After the first clean hit of a Proton Cannon volley, use
  `y′ = −12 + 3 × (y + 12) / 4` for newly spawned shots. The spread narrows from `[−48, +24]` to
  `[−39, +15]`. [R](#repetition) also applies to War Machine's jump loop.
- **Why.** Missiles keep their paths once launched. Preserve the initial spread, random draws, damage
  and Repulsor. Later shots still vary.
- **Counterplay.** Move before the first missile. The initial spread and the time War Machine commits to
  firing still leave room to evade.
- **Practice.** Confirm the cannon from a midscreen hit, then fire from a distance. Only shots spawned
  after a clean hit should group more tightly.

<a id="fighter-2f"></a>

### 0x2F · Silver Samurai

Preserve · [s_pl2f.c](../src/s_pl2f.c)

- **Screen coverage.** Keep Raimeiken's reach, meter cost and recovery. Preserve the jump and the
  conditions for retaining an element.
- **Why.** Raimeiken covers a large area. Its recovery leaves Silver Samurai exposed if he misses.
- **Counterplay.** Bait Raimeiken from far away or from a poor position, then punish the recovery.
- **Practice.** Use Raimeiken at point-blank range and again from too far away. The first should keep
  its damage and the second should never pull the opponent into range.

<a id="fighter-32"></a>

### 0x32 · Colossus

Buff · [s_pl32.c](../src/s_pl32.c) · line 1461

- **Armored approach.** For a grounded Super Dive, lower the minimum dive height from 192 to 144 units
  only after a clean hit on the way up. Require down and a fresh attack press.
- **Why.** Colossus gets a shorter finisher from a grounded approach and still has to time the dive.
  Keep the risk of an aerial start, a blocked ascent, the shoulder tackle and armor unchanged.
- **Counterplay.** Block the ascent to deny the early dive and punish a predictable descent from the
  ground.
- **Practice.** Hit on the way up and command the dive early. Repeat from the air and after a whiff.
  Both cases should retain the original minimum height.

<a id="fighter-1c"></a>

### 0x1C · Mega Man

Buff · [s_pl1c.c](../src/s_pl1c.c) · `item_sel_end`

- **Item control.** Remove four steps from the end of item selection recovery after the effect spawns.
  Leave at least one recovery step and spawn exactly one item.
- **Why.** Reward switching tools when there is room. Keep the uncharged basic shot at zero chip damage
  and preserve the firing rate.
- **Counterplay.** Approach as Mega Man starts switching items. Only the end of the animation gets
  shorter.
- **Practice.** Select an item and move forward as the animation ends. The item should appear once,
  movement should resume earlier and blocked basic shots should still deal no chip damage.

<a id="fighter-07"></a>

### 0x07 · Wolverine (adamantium)

Buff · [s_pl07.c](../src/s_pl07.c) · [chrdef.c](../src/chrdef.c)

- **High-speed pressure.** Reduce the incoming damage multiplier from 40/32 to 38/32. Keep the dive
  kick, its cancel options and the duration of Berserker Charge.
- **Why.** His speed already lets him threaten several openings once he gets in. Extra durability helps
  him reach the opponent without granting another free chain during the speed boost.
- **Counterplay.** Pushblock before the dive kick and make Wolverine spend his remaining Charge time
  chasing you.
- **Practice.** Play your usual dive kick sequence, then activate Charge. The timing should feel the
  same. Look for better survival, especially against medium attacks.

<a id="fighter-0d"></a>

### 0x0D · Hulk

Preserve · [s_pl0d.c](../src/s_pl0d.c) · [pl_dmg.c](../src/pl_dmg.c)

- **High-damage punishes.** Keep armor, Gamma Crush hit reactions, attacks with their own damage scaling
  and existing escape options after a poorly spaced start.
- **Why.** Gamma Crush rewards a well-spaced opening hit. The opponent's position determines
  how much of the descent connects.
- **Counterplay.** Bait Gamma Crush off axis. Avoid trading single hits into his armor.
- **Practice.** Use Gamma Crush after a clean hit and then from a distance. The opponent's position on
  the way up should still matter.

<a id="fighter-22"></a>

### 0x22 · Sakura

Mixed · [s_pl22.c](../src/s_pl22.c) · `dark_ck` and `sp_dark`

- **Meter-funded mobility.** Require and spend two bars to transform into Dark Sakura. From the third
  Dark Sakura teleport in a rolling window of 150 steps measured by start times, add 12 uncancelable
  steps on reappearance with a vulnerable standing hurtbox. Shun Goku Satsu still costs three bars.
- **Why.** Starting with one bar, Sakura must fight to transform. She retains mobility for an attack or
  a single escape. Repeated escapes leave an opening. Keep her α assist unchanged.
- **Counterplay.** Count two quick teleports and cover the third exit. Spacing out the teleports costs
  Sakura ground.
- **Practice.** Transformation should fail with one bar and work with two. Teleport three times in a
  row. Only the third should have extra recovery.

<a id="fighter-11"></a>

### 0x11 · Jill

Input or consistency · [shl11_02.c](../src/shl11_02.c)

- **Rocket Launcher confirms.** After the first clean hit from a rocket or its explosion, shift each
  subsequent rocket's spawn height in that activation up to six units toward the center of the victim's
  body. Apply only at creation to type 1 effects.
- **Why.** Keep the first rocket's aim meaningful. The initial body hit cannot trigger the correction,
  and an interruption clears it. Preserve flight paths, damage and zombie vulnerability.
- **Counterplay.** Block or dodge the first rocket. Change height before the next rockets spawn.
- **Practice.** Combo into Rocket Launcher against a low jump, then fire from out of range. Rockets
  already on screen should never bend toward the target.

<a id="fighter-30"></a>

### 0x30 · Omega Red

Input or consistency · [s_pl30.c](../src/s_pl30.c) · `jdestroyer_dash`

- **Reach and air capture.** When canceling a confirmed air normal into aerial Omega Destroyer, replace
  the final step of pose 113 with pose 114, box 169, as the dash starts. Preserve the 16-step dash and
  the capture check.
- **Why.** This gives Omega Red a solo air combo finisher. Tentacle reach, resource drain and
  unconfirmed capture timing stay the same.
- **Counterplay.** Vary the approach angle and punish a whiffed tentacle. A raw super cannot grab
  earlier.
- **Practice.** Launch, land an air normal and cancel into the super. Then use the super from a
  distance without a confirm. The latter should retain its original startup.

<a id="fighter-0c"></a>

### 0x0C · Spider-Man

Buff · [s_pl0c.c](../src/s_pl0c.c) · [chrdef.c](../src/chrdef.c)

- **Multi-angle approach.** Reduce the incoming damage multiplier from 40/32 to 38/32. Keep the
  knockdown on the Spider Sting follow-up, including attacks `0x33` and `0x34`. Leave the pickup
  escapable.
- **Why.** Spider-Man already has several ways in. Better survival against some attacks gives him
  another chance without increasing how often he can chain openings together.
- **Counterplay.** Intercept his approach before Spider Sting and recover as soon as the follow-up
  allows.
- **Practice.** Use Spider Sting with and without the follow-up. The follow-up should retain the same
  knockdown and leave another launch unguaranteed.

<a id="fighter-28"></a>

### 0x28 · Gambit

Input or consistency · [pl_main.c](../src/pl_main.c) · [pl_sub.c](../src/pl_sub.c)

- **Wall cross-ups.** On exit or interruption of Cajun Strike, Escape or Explosion, clear Gambit's
  camera exception if still active. If his body is outside legal bounds upon returning to normal play,
  apply the standard position correction on that step.
- **Why.** This guards against an invalid state. A permanent disappearance has yet to be reproduced.
  Preserve the special trajectories, cross-ups and Royal Flush spread.
- **Counterplay.** Wait to see which side Gambit exits on and punish his recovery. The boundary
  correction still allows the cross-up.
- **Practice.** Jump to the wall in both corners and try to leave as the CPU attacks. Once the move
  ends, Gambit should be able to move and take hits again.

<a id="fighter-02"></a>

### 0x02 · Guile

Preserve · [s_pl02.c](../src/s_pl02.c)

- **Charge defense.** Keep the 40-step charge, jump and assist damage. Advancing still costs Guile his
  defensive position.
- **Why.** Guile controls space with Sonic Boom and his anti-air. Moving forward costs him charge.
- **Counterplay.** Make Guile walk toward you and switch sides to force him to rebuild his defense.
- **Practice.** Charge Sonic Boom while blocking, advance and charge again. The next shot should still
  require preparation.

<a id="fighter-21"></a>

### 0x21 · Charlie

Buff · [char_21.c](../data/char_21.c) · [hit_21.c](../data/hit_21.c)

- **Close anti-air.** On a normal Somersault Shell β assist call, change (y, half-height) on attack
  `0x35`, row 70, box 92, from (−102, 25) to (−96, 31). This extends the lower edge by 12 units. Exclude
  counter `0x51` and the point version.
- **Why.** Charlie can cover nearby ground approaches. Keep invulnerability, damage and retreat
  unchanged. An earlier attack can still interrupt him.
- **Counterplay.** Stay outside the initial arc or use a short fighter. Charlie remains vulnerable on
  his way out.
- **Practice.** Call β near crouching Ryu. Roll may slip underneath. Repeat against a jump and check
  that the extra low coverage leaves the top edge intact.

<a id="fighter-09"></a>

### 0x09 · Iceman

Preserve · [s_pl09.c](../src/s_pl09.c)

- **Chip defense.** Chip rules, beam, Arctic Attack and freeze duration match MVC2 Original.
- **Why.** Iceman's resistance to chip damage helps him hold his ground against projectiles.
- **Counterplay.** Force Iceman to block a physical approach and push him out of his preferred beam
  range.
- **Practice.** Block an energy projectile, then play your usual beam-to-super route. Verify the same
  chip behavior, combo and opponent escape window.

<a id="fighter-37"></a>

### 0x37 · Jin

Buff · [s_pl37.c](../src/s_pl37.c) · line 1178

- **Ground approach.** Increase the initial horizontal speed of the 14-step forward dash phase from 10
  to 10.5 units per step. Keep subsequent acceleration, braking and recovery unchanged.
- **Why.** Jin covers slightly more ground while a blocked Cyclone remains punishable. Keep his jump and
  assist strength.
- **Counterplay.** Attack at the braking point or block Cyclone up close.
- **Practice.** Start at a fixed mark on the floor, dash and use the same normal. Jin should reach a
  little farther and remain exposed while braking.

<a id="fighter-0a"></a>

### 0x0A · Rogue

Buff · [s_pl0a.c](../src/s_pl0a.c) · `team_wait`

- **Solo finisher.** On the ground, quarter-circle back plus both punches activates Rogue's own team
  super attack, action 24, without partners. Deduct one bar exactly once when the super starts.
- **Why.** Rogue can spend meter even as the last fighter. Keep stolen power durations and the strength
  of stolen defense. Exclude team super substitutions.
- **Counterplay.** Stay out of Power Drain range and bait a meter spend when no partner can cover
  recovery.
- **Practice.** With one bar, enter the command first without a stolen power and then with one. Rogue
  should attack alone, spend one bar and retain the power timer.

<a id="fighter-2b"></a>

### 0x2B · Sabretooth

Rule R only · [s_pl2b.c](../src/s_pl2b.c) · [combo.c](../src/combo.c)

- **Corner pressure.** Apply [R](#repetition) to the low chain into Wild Fang when it repeats in the
  corner. Keep rush recovery and Birdie's entry timing, vulnerability and chip damage.
- **Why.** The first opening and Birdie's coverage still justify his place on a team. Prevent a fourth
  forced cycle from keeping the opponent trapped indefinitely.
- **Counterplay.** Anticipate Birdie and force Sabretooth to approach without cover. After three cycles
  he must finish or change the sequence.
- **Practice.** Play the low chain and finish with Wild Fang. Then try a blocked rush. Verify the same
  timing for the first finisher and the same risk on block.

<a id="fighter-1f"></a>

### 0x1F · B.B. Hood

Buff · [char_1f.c](../data/char_1f.c) · [hit_1f.c](../data/hit_1f.c)

- **Close-range confirms.** On crouching light punch, pose 31, box 26, change (x, half-width) from (−40,
  31) to (−42, 33). Gain four units in front while keeping the rear edge fixed.
- **Why.** This helps confirm at the tip of the punch. Keep the hurtbox, the risk of Shyness & Strike
  and the ground-only restriction on Cool Hunting.
- **Counterplay.** Step back just enough to make the low punch miss and challenge its recovery before
  the next projectile.
- **Practice.** Walk in until the crouching punch barely touches and confirm. Check that standing
  punch and attacks behind her gain no reach.

<a id="fighter-27"></a>

### 0x27 · Ken

Input or consistency · [char_27.c](../data/char_27.c) · [hit_27.c](../data/hit_27.c)

- **Ground conversion.** Confirm crouching light kick directly out of a forward dash or its cancel,
  alone or chained into crouching medium kick. Extend the first active box of crouching heavy punch six
  units forward. On pose 47, box 20, change (x, half-width) from (−38, 16) to (−41, 19).
- **Why.** The second light kick press can resolve to medium kick. Accept both routes while keeping the
  raw launcher's anti-air reach unchanged.
- **Counterplay.** Block the first kick and pushblock. Without a confirm the launcher loses its
  extension.
- **Practice.** Dash, press crouching light kick twice and launch with crouching heavy punch. Repeat
  with one kick. Only the confirmed chain should gain reach.

<a id="fighter-1e"></a>

### 0x1E · Akuma

Buff · [s_pl1e.c](../src/s_pl1e.c) · [chrdef.c](../src/chrdef.c)

- **Mobile offense.** Reduce the incoming damage multiplier from 44/32 to 38/32. Keep dash speed, air
  projectiles, super costs and super damage.
- **Why.** Akuma gets another chance after a bad read. He still takes more damage than Ryu and keeps his
  aggressive routes.
- **Counterplay.** Contest space just outside his normal range. A clean punish still costs him more than
  it costs Ryu.
- **Practice.** Use your usual ground combo into super against an opponent whose defense is unchanged.
  Outgoing damage should stay the same. Check the difference when Akuma takes a punish.

<a id="fighter-16"></a>

### 0x16 · Marrow

Buff · [s_pl16.c](../src/s_pl16.c)

- **Frontal interception.** Extend the first body hit of Towering Spine β four units forward on a normal
  assist call. Keep its height, rear edge and hurtboxes unchanged.
- **Why.** Better close-range coverage gives the existing assist a clearer role. Keep Bone-merang damage
  and assist retreat unchanged.
- **Counterplay.** Switch sides before Towering Spine or punish Marrow on her way out. Rear coverage
  stays the same.
- **Practice.** Call β against a frontal approach, then against one from behind. The first hit should
  reach a little farther forward and leave her back exposed.

<a id="fighter-29"></a>

### 0x29 · Juggernaut

Mixed · [s_pl29.c](../src/s_pl29.c) · [pl_sub.c](../src/pl_sub.c)

- **Threat from reserve.** Power Up grants one visible charge that multiplies damage by 1.5 on the first
  valid hit. It survives tags and whiffs. A block, armor contact, throw or hit on an assist also
  consumes it.
- **Why.** The opponent can see the threat and force Juggernaut to spend it. Charges cannot stack or
  duplicate on tag. Only the first hit of a multihit attack gets the bonus. Chip damage stays unchanged.
- **Counterplay.** Block the charged attack or let it touch an assist to spend the charge before the
  next attack.
- **Practice.** Charge, tag out and call Juggernaut as an assist. A whiff should leave the indicator
  on. A block should clear it. The next hit should deal normal damage.

<a id="fighter-36"></a>

### 0x36 · Thanos

Buff · [s_pl36.c](../src/s_pl36.c)

- **Close air defense.** Add a techable normal air throw with forward or back plus heavy punch. Use box
  97 on poses 58 and 59, with 12 base damage. Send the opponent sideways into a recoverable fall and
  protect them from follow-ups until they regain control.
- **Why.** Thanos can challenge a jump at close range if he wins the position and times the throw. Keep
  his gems, their costs and his current launcher.
- **Counterplay.** Tech the throw or approach from outside its reach. Even a successful throw forces
  Thanos to reposition.
- **Practice.** Jump next to the opponent and press either horizontal direction with heavy punch. The
  throw should separate the fighters. Outside its range the normal should come out. The existing ground
  throw should still work.

<a id="fighter-10"></a>

### 0x10 · Tron Bonne

Input or consistency · [s_pl10.c](../src/s_pl10.c) · `pl10_at_strike_air_last`

- **Drill follow-up.** If the final hit of the air drill lands cleanly, buffer the grounded Beacon Bomb
  command during the last three steps before landing. Execute on the first legal grounded step.
- **Why.** Reward finishing the drill while preserving the risk on block. Keep the rings, γ assist and
  meter costs. The buffer cannot cancel recovery.
- **Counterplay.** Pushblock before the last hit. If you block that hit, Tron still has to recover on
  the ground.
- **Practice.** Drill low and input Beacon Bomb as Tron descends. An early input must never fire the
  bomb automatically after a blocked final hit.

<a id="fighter-01"></a>

### 0x01 · Zangief

Buff · [s_pl01.c](../src/s_pl01.c) · `dash_move`

- **Throw threat.** Starting on step seven of the normal forward dash, a fresh back input enters the
  full `dash_stop` recovery before the throw check. A throw already in progress must finish.
- **Why.** Zangief can bait an anti-air or a jump. The first six steps still commit him to the dash.
  Braking grants neither instant guard nor an immediate command throw. Leave Mech Zangief unchanged.
- **Counterplay.** Attack during the first six steps or wait for the brake and punish before he can
  throw.
- **Practice.** Dash from far away, brake with back and wait for the animation to finish. Repeat at
  close range. If Zangief already caught the opponent, he must complete the throw.

<a id="fighter-2d"></a>

### 0x2D · Shuma-Gorath

Input or consistency · [s_pl2d.c](../src/s_pl2d.c)

- **Landing finisher.** After an air normal hits, buffer Hyper Mystic Smash during the last three steps
  of descent. Start the super and spend the meter on the first legal grounded step. Discard the input if
  the descent is interrupted.
- **Why.** This enables a landing confirm while keeping the super grounded. A whiffed normal gives no
  buffer. Chaos Dimension still costs three bars.
- **Counterplay.** Block the last air normal and contest the landing. The super cannot start in the air.
- **Practice.** Hit on the way down and finish the command just before landing. Check that the
  buffered command never spends meter in midair or after Shuma-Gorath gets hit.

<a id="fighter-26"></a>

### 0x26 · M. Bison

Input or consistency · [s_pl26.c](../src/s_pl26.c) · [pl_com.c](../src/pl_com.c)

- **Jumping after a charge.** After 32 steps of charge, Head Press and Somersault Skull Diver require up
  or an upward diagonal on the attack step. Releasing up before pressing the attack button clears only
  the pending command for that move.
- **Why.** Bison can jump and attack without accidentally spending a charge. Keep the timing of
  deliberate commands. Limit the input change to those two specials.
- **Counterplay.** Force Bison to lose charge. If he holds up, watch the special's trajectory and punish
  the usual recovery.
- **Practice.** Charge down, jump, release up and press attack. Expect a normal. Repeat while holding
  up through the attack input and expect the corresponding special.

<a id="fighter-14"></a>

### 0x14 · SonSon

Input or consistency · [shl14_01.c](../src/shl14_01.c)

- **Low air conversion.** When canceling a confirmed air normal into aerial Tenchi Tsuukan, lower the
  staff's spawn offset from +160 to +144 units. Keep its speed, 20-step timer and active duration.
- **Why.** Close a small gap after a successful hit. Raw and grounded activations keep their risk. The
  staff cannot automatically track a target that escaped.
- **Counterplay.** Change height before the first normal. At high altitude the lower spawn can favor the
  defender.
- **Practice.** Cancel a short air combo into the staff, then use the super without hitting first.
  Only the confirmed route should start the staff lower.

<a id="fighter-0e"></a>

### 0x0E · Venom

Buff · [s_pl0e.c](../src/s_pl0e.c) · line 2330

- **Throw follow-up.** After a completed normal ground kick throw, trim two steps from the end of
  Venom's `nml_k_end` recovery, leaving at least one step. A throw break keeps the original recovery.
- **Why.** Venom can attempt a short follow-up. The opponent keeps the same escape options, ability to
  influence the throw by mashing and fall trajectory. A second throw is never guaranteed.
- **Counterplay.** Try to break the throw and take the earliest legal recovery. The follow-up still
  depends on positioning.
- **Practice.** Land the kick throw and try a quick strike as soon as Venom lets go. He should gain no
  advantage if the CPU escapes before the throw finishes.

<a id="fighter-20"></a>

### 0x20 · Felicia

Preserve · [s_pl20.c](../src/s_pl20.c)

- **Meter pressure.** Keep the cost of each Help Me! activation, existing off-the-ground options and
  current durability. Do not cut the move short based on the number of helpers or hits.
- **Why.** Chaining supers spends a finite resource. A demonstration with unlimited meter gives little
  reason to interrupt a paid finisher in a regular match.
- **Counterplay.** Force Felicia to spend meter before the knockdown. Once she runs out she cannot pay
  for another repetition.
- **Practice.** With normal meter settings, use Help Me! and try again after running out. Each
  activation should require enough meter to pay for it.

<a id="fighter-03"></a>

### 0x03 · Morrigan

Input or consistency · [s_pl03.c](../src/s_pl03.c)

- **Midscreen air confirm.** When canceling a confirmed medium air normal into aerial Darkness Illusion,
  increase the half-height of its first hitbox by four units. Keep its center and width.
- **Why.** Allow a small height difference after a confirm. Starting the super from far away remains
  risky and Soul Eraser stays grounded.
- **Counterplay.** Block the medium air normal and vary horizontal spacing. The extra vertical reach
  applies only after a hit.
- **Practice.** At midscreen, hit with a medium air normal and cancel into the super. A raw super
  should keep its original reach.

<a id="fighter-12"></a>

### 0x12 · Hayato

Buff · [s_pl12.c](../src/s_pl12.c) · [pl_team.c](../src/pl_team.c)

- **Team escape.** During Plasma Field, give Engetsu and Rasetsu Zan their usual DHC window into a
  teammate's super. Require an eligible partner and the full cost of the incoming super. End the field
  only when the DHC is accepted.
- **Why.** Hayato can convert a confirm into a way out. Keep reduced damage on the free level-three
  super. An invalid attempt leaves both the field and meter intact.
- **Counterplay.** Pressure the potential incoming partner and watch the meter. If Hayato spends it on
  the DHC, the field ends.
- **Practice.** Activate the field and chain into a teammate's super. Repeat with insufficient meter.
  The failed attempt should leave the field active and spend nothing.

<a id="fighter-15"></a>

### 0x15 · Amingo

Buff · [shl15_00.c](../src/shl15_00.c)

- **Healing and defense assists.** Increase the α and β pickup timer from 120 to 135 steps. Keep the
  single use, vulnerability and disappearance conditions of each object. Apply [R](#repetition) to
  aerial Kaze no Sakebi.
- **Why.** Assist α restores up to 20 points of recoverable health and β halves incoming damage for 360
  steps. A longer pickup window makes both easier to use while preserving the defensive effect's
  duration.
- **Counterplay.** Destroy the object or deny access to it. Its effect keeps the original limit.
- **Practice.** With red health remaining, call α and collect the item late. Try β separately. A
  destroyed or consumed item must never reappear or grant a second effect.

<a id="fighter-0b"></a>

### 0x0B · Captain America

Input or consistency · [s_pl0b.c](../src/s_pl0b.c) · [char_0b.c](../data/char_0b.c)

- **Ground finisher with or without the shield.** After two grounded light inputs both hit, activate the
  first Hyper Charging Star hitbox one step earlier with or without the shield. In Super 9, shorten the
  interval before row 100 from three steps to two. Add the step back in Super 11.
- **Why.** Captain America gets a more reliable short confirm once he closes in. Keep the initial dash
  on a raw activation. The returning shield gains no automatic attack.
- **Counterplay.** Pushblock the first light. Without two clean hits the super retains its normal
  startup.
- **Practice.** Chain two light inputs into the super. Repeat after throwing the shield. A raw
  activation should keep its timing.

<a id="fighter-00"></a>

### 0x00 · Ryu

Buff · [s_pl00.c](../src/s_pl00.c) · line 1865

- **Close-range finisher.** After a grounded normal hits, extend only the first Shin Shoryuken hitbox
  six units forward. In row 69, box 58, change the horizontal center and half-width from (−43, 18) to
  (−46, 21). Preserve height and damage.
- **Why.** Spending three bars becomes more reliable at the tip of the chain. Keep the original reach on
  reversal and leave aerial Shinku Hadoken unchanged.
- **Counterplay.** Stay at the edge of range or block the normal. A raw reversal gains no reach.
- **Practice.** Finish a ground chain with Shin Shoryuken near the tip of the normal, then try the raw
  super from the same distance. Only the chain gains reach.

<a id="fighter-39"></a>

### 0x39 · Wolverine (bone)

Buff · [s_pl39.c](../src/s_pl39.c) · [chrdef.c](../src/chrdef.c)

- **Close pressure.** Change the incoming damage factor from 44/32 to 38/32. Keep the dive kick and
  existing command routes. Leave Fatal Claw disabled and preserve outgoing damage.
- **Why.** Bone Wolverine gets the larger durability increase of the two variants. Equal incoming damage
  factors give more weight to their different tools when choosing between them.
- **Counterplay.** Block the dive kick and force him to approach again. He gains no extra cancel or
  super.
- **Practice.** Put both Wolverines on the same team. At full health with no active power-ups, the
  same clean hit should cost each the same amount of life.

<a id="fighter-1b"></a>

### 0x1B · Chun-Li

Input or consistency · [s_pl1b.c](../src/s_pl1b.c) · [char_1b.c](../data/char_1b.c)

- **Ground confirm and stomp.** After two confirmed grounded light inputs, activate the first Senretsu
  Kyaku hitbox one step earlier. Shorten row 92 from two steps to one before row 42. Preserve total
  duration and the 60-step cycle. Apply [R](#repetition) to repeated stomps.
- **Why.** Improve a short finisher that costs meter. Preserve normal reach, raw startup, single stomps
  and grounded Kikosho. Add no new air super.
- **Counterplay.** Block the second light and force her to commit meter without the startup advantage.
  Repeated stomps have an escape under R.
- **Practice.** Confirm on the ground and finish with the kicks. Repeat without hitting first and
  check that raw startup stays the same. One stomp must never cut the combo short.

<a id="fighter-23"></a>

### 0x23 · Dan

Buff · [shl23_00.c](../src/shl23_00.c)

- **Close-range space control.** Raise heavy Gadouken's horizontal speed from 0.5 to 1.5 units per step
  over its existing 16 steps. Keep the spawn point, disappearance on contact and light version
  unchanged.
- **Why.** Dan gains up to 16 units of travel while keeping the projectile short of full screen. His
  taunt already generates meter and keeps its current values.
- **Counterplay.** Stay just beyond the new tip of Gadouken and punish the recovery or a poorly
  protected taunt.
- **Practice.** Back up slightly and compare light and heavy Gadouken. The heavy version should reach
  farther and still disappear well before crossing the screen.

<a id="fighter-3a"></a>

### 0x3A · Servbot

Buff · [s_pl3a.c](../src/s_pl3a.c) · [chrdef.c](../src/chrdef.c)

- **Low-profile approach.** Change the incoming damage factor from 44/32 to 38/32. Preserve size, normal
  damage, minimum damage per hit and the Lunch Rush super associated with γ.
- **Why.** Servbot can slip under high attacks. The extra durability helps him survive a punish.
- **Counterplay.** Favor attacks that reach close to the floor. Servbot's range and damage on entry stay
  the same.
- **Practice.** Move under a high attack and perform a combo. Against a neutral target, outgoing
  damage stays the same. Some punishes should take less of Servbot's life.

<a id="fighter-1d"></a>

### 0x1D · Roll

Buff · [s_pl1d.c](../src/s_pl1d.c) · [hit_1d.c](../data/hit_1d.c)

- **Response after blocking.** Change the incoming damage factor from 44/32 to 38/32. On crouching light
  punch, box 26, move the horizontal center and half-width from (−35, 14) to (−38, 17). Gain six units
  in front and preserve the rear edge.
- **Why.** Surviving longer matters more if Roll can reach the opponent when they get close. Give her a
  short-range response while keeping the flower and damage unchanged.
- **Counterplay.** Space the end of a string beyond the low punch. Roll's standing reach and damage stay
  the same.
- **Practice.** Block an approach that ends close, answer with crouching light punch and finish the
  chain. Try standing light punch too. Only the crouching version gains reach.

<a id="matchups"></a>

## Competitive matchups

Try these matchups from both sides. Watch who creates the opening, who converts it
and when the defender can act again.

| Teams | What to check |
|---|---|
| Magneto / Storm / Psylocke vs. Sentinel / Storm / Captain Commando | Corridor must still interrupt the same approach despite its lower damage. Repeat with Zangief replacing Sentinel to check a slower point fighter. |
| Sentinel / Strider / Doctor Doom vs. Cable / Sentinel / Captain Commando | Strider can apply rocks and orb pressure. Cable can punish a late assist with two beams. Swap Doom for Cyclops to isolate the escape window created by the change in coverage. |
| Rogue / Colossus / Ken vs. Magneto / Storm / Sentinel | Test Ken's launcher, Colossus's early dive and Rogue's solo super. Then give Rogue Storm and Sentinel. Her finisher must function with either team and when both partners are gone. |
| Roll / Dan / Charlie vs. Cable / Sentinel / Cyclops | Charlie can contest close range. Roll and Dan still have to cross the projectiles. Check whether Roll can take a turn after blocking. Winning entirely through Charlie tells us little about either teammate. |
| Iron Man / Storm / Psylocke vs. Sakura / Juggernaut / Amingo | Preserve the threat of Proton Cannon into Hail Storm and a manual re-block on KO entry. A blocked charged attack must spend Juggernaut's charge. The third quick teleport must expose Sakura to a punish. |
| War Machine / Cammy / Jill vs. Spiral / Sentinel / Cable | Check midscreen follow-ups after a confirmed hit. The first missile's dispersion and the risk of missing an opener must still allow evasion. |

<a id="tests"></a>

## Verifying the rebalance

The [verification guide](ULTIMATE_TESTING.md) lists the native tests and game scenarios.
For a timing check, replay the same opening with both sides under scripted control.
Record the first step on which the defender can respond.

| Check | Setup and required result |
|---|---|
| Team selection | The [base roster test](../ports/tests/test_ultimate.c) checks 27,720 trios of the 56 returning fighters × 6 orders × 27 assist choices = **4,490,640** lineups. Check the four [additional portraits](mods/fighters/select.md) separately with purchases and Unlock All. |
| Isolation and symmetry | Compare Original with its recorded replay, then switch from Ultimate back to Original. In Ultimate, mirror side and facing. Expect equal costs, damage, options and timing for equivalent states. |
| Confirms | Exercise changed routes at center and both corners against all 56 in applicable stances. Include hit, block, whiff, armor and assist-only contact. Demonstrate each new confirm in at least one previously failing case, preserve prior reference routes and reject every ineligible trigger. |
| Attack and defense | Try correct and wrong directions, pushblock, recovery, throw break and earliest punish. Repeat after KO, raw tag and snapback. Check actual legal actions as well as animation. A block grants no extra attack. |
| Repetitions | Run all eight R routes through three and four cycles, with an assist, a light inserted and a defendable gap. Add a paid finisher, a super exceeding 25 hits and two simultaneous victims. Only the forced fourth starter triggers an exit. No recapture during protection. |
| Resources | Test exact and insufficient meter, tag, KO, power theft, block, two targets and a new round. Track M reserves and Cable damage by activation. Reject double charges, stale state and free meter. A double hit pays one reserve. |
| Randomness and position | Run seeds 0 through 255 for bounces and volleys on both sides. Compare dispersion and random draw counts on equivalent paths. Interrupt all three Gambit exits in each phase. Never leave him permanently out of bounds. |
| Damage and CPU | Vary the controlling side and all 32 damage indices for identical hits. Check powers, assists, boss behavior and difficulty separately. Expect equal damage for equivalent roster states. Preserve other modes and the boss encounter. |

<a id="practice"></a>

## Practice teams

Start with the first three teams for a short session. The full list covers all 56 returning fighters and
uses Captain Commando twice to check his assist with different partners. Reorder freely and use
the usual assist choices except where a type is specified.

- In **Training**, use a CPU opponent, normal damage and meter, and consistent speed. Separately
  try guard after the first hit to isolate a route. That setting has a timer. Failure to block
  does not prove the route is forced. See [s_play.c](../src/s_play.c) and [pl_dmg.c](../src/pl_dmg.c).
- Use **Arcade** for a real KO and the next fighter's entry. [Training prevents KOs](../src/pl_sw.c).
  The scripted tests cover exact traps and one-step windows.
- Record the build, characters, screen position, action, outcome and expected response when
  something stands out. A report as simple as “Ken's launcher misses Ryu midscreen after a dash
  and two low kicks” gives a case to reconstruct.

| # | Team | Check |
|---|---|---|
| 1 | Rogue / Colossus / Ken | Confirm after Ken's dash, dive early on a hit with Colossus and use Rogue's one-bar finisher without calling a teammate. |
| 2 | Roll / Dan / Charlie | Answer with Roll's low jab, try heavy Gadouken and call Charlie β during an approach. Look for a chance to turn defense into offense. |
| 3 | Strider / Doctor Doom / Captain Commando | Alternate wall and teleport inputs behind rocks. Compare Corridor β with the heavy point version. |
| 4 | Magneto / Storm / Psylocke | Open with Psylocke α, finish a short combo and build meter during Storm's super jump. |
| 5 | Cable / Sentinel / Cyclops | Use Cable's beam, cover a jump with Cyclops and try Sentinel's crouching laser. |
| 6 | Cammy / War Machine / Jill | Confirm each super midscreen. Compare bounces, spread and first-shot aim. |
| 7 | Sakura / Juggernaut / Amingo | Transform, tag with a stored charge and collect Amingo's healing pickup with red health. |
| 8 | Thanos / Zangief / M. Bison | Contest a close jump, brake before a throw and distinguish a normal jump attack from a charged command. |
| 9 | Iron Man / Blackheart / Spiral | Finish with Proton Cannon, release direction after Heart of Darkness and reposition with swords. |
| 10 | Wolverine (adamantium) / Wolverine (bone) / Akuma | Compare damage taken by both Wolverines. Check Akuma's outgoing damage against an unchanged target. |
| 11 | Anakaris / Dhalsim / Ruby Heart | Try curse, a controlled descent and Ruby's super jump. Track when the defender can act. |
| 12 | Spider-Man / Omega Red / SonSon | Check three air finishers against short and tall opponents as available. |
| 13 | Mega Man / B.B. Hood / Marrow | Change items, confirm a low jab and cover the approach with Marrow β. |
| 14 | Hulk / Silver Samurai / Iceman | Compare super commitment up close and from poor positions. |
| 15 | Gambit / Morrigan / Hayato | Exit the corner, confirm midscreen and pay for Hayato's DHC. |
| 16 | Guile / Jin / Sabretooth | Charge, measure dash reach and finish a low chain with Sabretooth. |
| 17 | Tron Bonne / Shuma-Gorath / Felicia | Buffer both landing commands and use Help Me! with the remaining meter. |
| 18 | Captain America / Chun-Li / Ryu | Link two lights into each of the first two supers. Save three bars for Shin Shoryuken. |
| 19 | Venom / Servbot / Captain Commando | Complete Venom's kick throw, approach low with Servbot and repeat the β assist check on another team. |

<a id="evidence"></a>

## Matchup references

These player observations explain the matchups behind individual changes. The values
in the [fighter index](#fighters) describe UMVC2.

- [Justin Wong, 2024 at 02:29](https://www.youtube.com/watch?v=oCpgc62-OlA&t=149s) and
  [2019 at 09:39](https://www.youtube.com/watch?v=slCwIxtuonc&t=579s) informed the separate
  treatment of Commando's coverage, assist damage and Captain Sword consistency.
- Wong's comments on [Cammy](https://www.youtube.com/watch?v=oCpgc62-OlA&t=251s) and
  [War Machine](https://www.youtube.com/watch?v=oCpgc62-OlA&t=360s) motivate reliability checks.
  Treat personal estimates of failure rates as observations.
- [Sakura](https://www.youtube.com/watch?v=oCpgc62-OlA&t=785s) and
  [Ken](https://www.youtube.com/watch?v=oCpgc62-OlA&t=825s) inform the transformation cost
  and the ground conversion after a dash.
- [Thanos](https://www.youtube.com/watch?v=oCpgc62-OlA&t=1224s) and
  [Rogue](https://www.youtube.com/watch?v=oCpgc62-OlA&t=1574s) motivate a close air defense
  and a solo meter option.
- [Wong and Chris Matrix, 2022 at 29:33](https://www.youtube.com/watch?v=nktg_sUkq-Q&t=1773s) and
  [Wong, 2024 at 28:22](https://www.youtube.com/watch?v=oCpgc62-OlA&t=1702s) inform Bison's
  movement and charge input changes.
- [Clockw0rk's interview](https://combovid.com/?p=3502) explains how Strider uses Doom's rocks.
- The [SRK Magneto discussion](https://archive.supercombo.gg/t/magneto-infinite/1927) and
  [Iron Man guide](https://gamefaqs.gamespot.com/arcade/562932-marvel-vs-capcom-2/faqs/8272)
  provide examples of the routes covered by the [repetition rule](#repetition).
