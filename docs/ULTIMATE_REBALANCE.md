# Ultimate Mode rebalance guide

**UMVC2 0.3.2 · Windows and Linux · djultra64**

Pick **Ultimate** in Single Player, local Versus or Training. The badge under the timer
shows when the rebalance is active. This guide covers the 56 returning fighters. For
Maki, Vega (Claw), Yun and Kyosuke, see the [newcomers’ moves](../ports/port/dist/PLAYING.md#extra-fighters)
and [damage checks](mods/fighters/damage-balance.md).

[Fighter index](#fighters) · [Team selection](#teams) · [Combat rules](#combat) · [Damage](#damage) ·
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

<a id="fighters"></a>

## The 56 returning fighters

Choose a name for the exact move changes, counterplay and a practice drill.
**Damage taken** shows the [incoming damage factor out of 32](#damage). Higher numbers
mean more damage. An arrow shows MVC2 Original → Ultimate. A single number applies to both.
Fighters with their original moveset still use the [shared rules](#combat).

| Fighter | What to look for in Ultimate | Damage taken |
|---|---|---:|
| [Akuma](#fighter-1e) | Takes less damage. Air projectiles and super damage stay the same. | 44 → 38 |
| [Amingo](#fighter-15) | Both assist pickups last longer. Repeated aerial Kaze no Sakebi has an escape in the corner. | 32 |
| [Anakaris](#fighter-04) | Takes less damage. A second curse cannot extend the first before the opponent can defend. | 40 → 38 |
| [B.B. Hood](#fighter-1f) | Crouching light punch reaches four units farther. | 34 |
| [Blackheart](#fighter-35) | Heart of Darkness clears a queued dash. Repeated demon captures have an escape. | 28 |
| [Cable](#fighter-17) | Air Hyper Viper Beam deals less base damage from the third beam in a forced sequence. | 32 |
| [Cammy](#fighter-24) | Killer Bee Assault has a consistent bounce after a clean hit. | 36 |
| [Captain America](#fighter-0b) | Hyper Charging Star hits one step earlier after two grounded light inputs connect. | 30 |
| [Captain Commando](#fighter-38) | Captain Corridor β deals less damage. Captain Sword keeps consecutive hits closer together. | 32 |
| [Charlie](#fighter-21) | Somersault Shell β reaches lower on an assist call. | 32 |
| [Chun-Li](#fighter-1b) | Senretsu Kyaku hits earlier after two grounded lights. Repeated stomps have an escape. | 34 |
| [Colossus](#fighter-32) | Super Dive can start its descent lower after hitting on the way up. | 26 |
| [Cyclops](#fighter-06) | Original moveset, including the anti-air assist. | 32 |
| [Dan](#fighter-23) | Heavy Gadouken travels faster and farther. | 36 |
| [Dhalsim](#fighter-25) | Drills during Yoga Float require a fresh down input. | 36 |
| [Doctor Doom](#fighter-0f) | Original moveset, including the duration and chip damage of the rock assist. | 30 |
| [Felicia](#fighter-20) | Original moveset, including the meter cost of Help Me! | 36 |
| [Gambit](#fighter-28) | Normal camera and position limits resume when a wall move ends or is interrupted. | 32 |
| [Guile](#fighter-02) | Original moveset, including the 40-step charge. | 32 |
| [Hayato](#fighter-12) | Engetsu and Rasetsu Zan can lead into a teammate’s super during Plasma Field. | 34 |
| [Hulk](#fighter-0d) | Original moveset, including armor and Gamma Crush. | 28 |
| [Iceman](#fighter-09) | Original moveset, including resistance to chip damage. | 36 |
| [Iron Man](#fighter-33) | The repeated jump loop has an escape. Proton Cannon remains a finisher. | 32 |
| [Jill](#fighter-11) | Later rockets adjust their launch height after a rocket or explosion hits. | 34 |
| [Jin](#fighter-37) | The forward dash starts faster. | 32 |
| [Juggernaut](#fighter-29) | Power Up stores one visible charge. Tags keep it and a block spends it. | 28 |
| [Ken](#fighter-27) | The launcher reaches farther after a dash into a confirmed low kick. | 34 |
| [M. Bison](#fighter-26) | Head Press and Somersault Skull Diver require an upward direction when pressing attack. | 32 |
| [Magneto](#fighter-2c) | The fourth uninterrupted ROM starter gives the defender an escape. | 34 |
| [Marrow](#fighter-16) | The first hit of Towering Spine β reaches farther forward. | 38 |
| [Mega Man](#fighter-1c) | Item selection recovers up to four steps sooner. | 34 |
| [Morrigan](#fighter-03) | Aerial Darkness Illusion covers more height after a medium air normal connects. | 38 |
| [Omega Red](#fighter-30) | Aerial Omega Destroyer can catch earlier after an air normal connects. | 30 |
| [Psylocke](#fighter-08) | Original moveset, including the α assist and its soft knockdown. | 36 |
| [Rogue](#fighter-0a) | Quarter-circle back and both punches start a one-bar finisher without calling a teammate. | 30 |
| [Roll](#fighter-1d) | Takes less damage. Crouching light punch reaches six units farther. | 44 → 38 |
| [Ruby Heart](#fighter-13) | Repeated missed normals during a super jump build less meter. | 32 |
| [Ryu](#fighter-00) | Shin Shoryuken reaches farther after a grounded normal connects. | 32 |
| [Sabretooth](#fighter-2b) | The repeated corner chain into Wild Fang has an escape. | 34 |
| [Sakura](#fighter-22) | Dark Sakura costs two bars. Rapid teleports leave her vulnerable. | 32 |
| [Sentinel](#fighter-34) | Takes more damage. The crouching laser stays blockable through its final active segment. | 24 → 26 |
| [Servbot](#fighter-3a) | Takes less damage. Size and outgoing damage stay the same. | 44 → 38 |
| [Shuma-Gorath](#fighter-2d) | Hyper Mystic Smash can be buffered just before landing after an air normal hits. | 36 |
| [Silver Samurai](#fighter-2f) | Original moveset, including Raimeiken’s range and recovery. | 30 |
| [SonSon](#fighter-14) | Aerial Tenchi Tsuukan starts lower after an air normal connects. | 38 |
| [Spider-Man](#fighter-0c) | Takes less damage. The Spider Sting follow-up keeps its usual knockdown. | 40 → 38 |
| [Spiral](#fighter-31) | Original moveset, including teleport recovery and sword timing. | 34 |
| [Storm](#fighter-2a) | Repeated missed normals during a super jump build less meter. | 34 |
| [Strider Hiryu](#fighter-05) | Takes less damage. The wall command ends in straight back to distinguish it from Warp. | 40 → 38 |
| [Thanos](#fighter-36) | Gains a breakable air throw with forward or back and heavy punch. | 30 |
| [Tron Bonne](#fighter-10) | Beacon Bomb can be buffered before landing when the air drill’s last hit connects. | 30 |
| [Venom](#fighter-0e) | Recovers sooner after a successful ground kick throw. | 32 |
| [War Machine](#fighter-2e) | Proton Cannon shots group more tightly after a hit. The repeated jump loop has an escape. | 32 |
| [Wolverine (adamantium)](#fighter-07) | Takes less damage. Dive kick and Berserker Charge keep their timing. | 40 → 38 |
| [Wolverine (bone)](#fighter-39) | Takes less damage, matching the adamantium version’s defense. | 44 → 38 |
| [Zangief](#fighter-01) | Can brake a forward dash from step seven. Repeated lariats have an escape. | 28 |

<a id="combat"></a>

## Combat rules

[Air guard after a KO](#guard) · [Super-jump meter](#meter) · [Repeated combos](#repetition)

A **step** is one active update of the move. Pauses and freezes do not count. A **confirmed
hit** puts the opposing active fighter into a hit reaction. A block, armor, projectile clash
or a teammate's hit cannot trigger a bonus that requires a confirmed hit. Two light inputs
can chain into a light attack followed by a medium.

A **landing buffer** holds one command for the last three active steps before landing.
The move starts on the first legal grounded step if the fighter has recovered and has
enough meter. An interruption or an expired buffer cancels the request.

<a id="guard"></a>

### Air guard after a KO

When a teammate is knocked out, the incoming fighter can block again in the air after
a block or pushblock. Hold the correct direction for each attack. If the opponent
switches sides, change direction. This applies only to the fighter entering after a KO.

Landing, attacking, dashing, flying, taking a clean hit, getting thrown or leaving play
ends the extra chance to block. Tags, snapbacks and Delayed Hyper Combos use the usual
guard rules. The 22-step restriction on specials and 30-step protection from normal throws
stay in effect.

**Sentinel's crouching heavy punch** stays blockable through the laser's last damaging
segment whenever the defender can normally guard. Its duration, collisions and damage
stay the same.

<a id="meter"></a>

### Super-jump meter for Storm and Ruby Heart

The first normal attack of a super jump earns its full startup meter. Each later normal
earns half, rounded down. Contact with the active fighter or an assist pays the rest
once, even on block or armor. A miss forfeits the remainder.

For example, three misses worth eight units each build **8 + 4 + 4 = 16**. If the
last two connect, startup meter totals **24** before any separate contact awards.

Switching flight on or off keeps the count. Landing, taking damage, being grabbed,
leaving play or restarting resets it. Ordinary jumps, grounded attacks, specials,
independent projectiles and assists keep their usual meter gain. The five-bar cap
still applies.

<a id="repetition"></a>

### Repeated combos

You can complete three uninterrupted cycles of the same route against the same fighter.
If the next starter connects before the defender can act, it knocks them away into a
recoverable fall. Finish the third cycle with a different move, a super or a DHC to
avoid the escape.

| Fighter | One complete cycle | Hit that triggers the escape after three cycles |
|---|---|---|
| Magneto | Super jump light kick, diagonal downward dash, another connected kick and landing | First kick of the next super jump |
| Iron Man | Regular jump normal, connected up + heavy punch and landing | First normal of the next regular jump |
| War Machine | Regular jump normal, connected up + heavy punch and landing | First normal of the next regular jump |
| Blackheart | One demon volley captures and releases the same victim | Capture by another volley |
| Sabretooth | Crouching light and medium kicks into corner Wild Fang, then release | Low kick starting another chain in that corner |
| Chun-Li | A stomp hits and allows the bounce | Another stomp |
| Zangief | A lariat activation connects and ends while the victim still lacks control | Another lariat |
| Amingo | Air Kaze no Sakebi connects in the corner, then Amingo lands | Another air Kaze in the corner |

The escape costs the defender no life and grants the attacker no meter, capture or
extra hit. The defender is protected from strikes, throws and off-the-ground pickups
through the first step when they can defend, including at the corner.

The count follows the victim and the route. Light and heavy variants share a count.
Iron Man and War Machine have separate counts. Extra hits can occur between cycles.
A side switch, assist, pause, DHC or change to the visible combo counter does not reset
the count by itself.

A single step with a legal defensive option resets the count, even if the player
does nothing. A KO, leaving play or a match reset also clears it.

<a id="damage"></a>

## Damage and defense

Divide the incoming damage factor by 32. A factor of 32 means normal damage,
while a factor of 24 means 75% damage before other modifiers. Nine returning fighters have a different
factor in Ultimate.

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

<details>
<summary>How many individual hits does it take to score a KO?</summary>

These calculations use [combo_hit2](../src/combo.c), [dm_calc](../src/pl_dmg.c)
and the [rate tables](../src/chrdef.c). The 896 cases cover 56 fighters, the two
rulesets and eight base damage values.

Each test starts with 144 life on point and neutral settings. Each hit starts a fresh
combo, with no healing, armor, guard, assists or powers. At 20–36 HP the low-health
multiplier is 24/32. At 1–19 HP it is 20/32. Damage rounds down to a minimum of one
point. Each column gives the number of hits to KO at the listed base damage.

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

</details>

<details>
<summary>How the game handles guard, meter and simultaneous hits</summary>

- **Guard.** [pl_team.c](../src/pl_team.c) marks the fighter entering through `change_next`
  after a KO. The extra guard request bypasses `air_guard_cnt` while keeping the contact
  check in `pl_damage` and the attack checks in `jump_atck_ck`. The [laser](../src/shl34_03.c)
  uses effect `0x3403` type 1. Both even and odd steps keep the threat active until the
  last possible hit. See [pl_act.c](../src/pl_act.c) and [pl_dmg.c](../src/pl_dmg.c).
- **Meter.** `pl_atck_gauge_add` awards startup meter and `dm_gauge_add` handles contact.
  A move hitting two opponents receives one remainder. The [combo counter](../src/combo.c)
  and damage scaling work independently of the repeated-combo checks.
- **Captain Corridor β.** [The combat code](../ports/port/game/ultimate_combat.c) uses 18
  in place of 22 for a normal β call against a point fighter or a reserve. The test uses
  `PL_CAPTAIN_COMMANDO`, `pl_personal == 1`, `team_no != 0`, `team_type == 8` and attack
  `0x4E` after masking. This changes the isolated KO from eight calls to nine against Ryu
  and from ten to twelve against Sentinel, including his defense change.
- **Cable.** All 16 segments of one air Hyper Viper Beam share an activation ID.
  The count is per victim. Blocked beams do not count. The reduction begins on the first
  hit of the third damaging activation. Ten simulated hits on Ryu (four `0x39` then
  one `0x3A`, twice) dealt 31 → 21, 14 → 11 and 10 → 10 damage at initial hit indices
  1, 11 and 21. The one-point minimum can absorb the reduction late in a combo.
- **Juggernaut.** Simultaneous hits consume one 48/32 charge, with priority going to
  the opposing point fighter, then reserves in team order. A throw consumes the charge
  on capture and applies the bonus to its first damage event. A projectile clash
  leaves the charge intact.
- **Sakura.** Both teleport directions count within 150 active steps, including the
  current start. The vulnerable standing phase follows pose 44.
- **Jill and War Machine.** Each projectile adjustment belongs to the activation and
  victim that earned it. It ends when the target leaves or regains control. Projectiles
  already in flight keep their paths.
- **Commands.** Rogue and Thanos use the same conditions, costs and recovery for human
  and CPU actions. [Command handling](../src/pl_com.c) keeps Bison and Strider's scripted
  attacks distinct from their player inputs.

</details>

## Fighter details

Each heading includes the fighter’s hexadecimal ID from [fighter.h](../include/fighter.h).
Use [Training Tools](../ports/port/dist/PLAYING.md#training-tools) to check spacing,
damage and inputs. The source links below each drill show how the move works.

<a id="fighter-1e"></a>

### 0x1E · Akuma

**Durability.** Akuma’s incoming damage factor drops from 44/32 to 38/32. He still takes more
damage than Ryu. His dash speed, air projectiles, super costs and outgoing damage are
unchanged.

- **Counterplay.** Contest space just outside his normal range. A clean punish still costs him more than
  it costs Ryu.
- **Practice.** Use your usual ground combo into super against an opponent whose defense is unchanged.
  Outgoing damage should stay the same. Check the difference when Akuma takes a punish.

[Index](#fighters) · [s_pl1e.c](../src/s_pl1e.c) · [chrdef.c](../src/chrdef.c)

<a id="fighter-15"></a>

### 0x15 · Amingo

**Assist pickups.** The α and β pickups last 135 steps, up from 120. Each item works once and
can still be destroyed. The α pickup restores up to 20 points of recoverable health. The β
pickup halves incoming damage for 360 steps. Repeated aerial Kaze no Sakebi in the corner
follows the [combo limit](#repetition).

- **Counterplay.** Destroy the object or deny access to it. Its effect keeps the original limit.
- **Practice.** With red health remaining, call α and collect the item late. Try β separately. A
  destroyed or consumed item must never reappear or grant a second effect.

[Index](#fighters) · [shl15_00.c](../src/shl15_00.c)

<a id="fighter-04"></a>

### 0x04 · Anakaris

**Curse setups.** Anakaris’s incoming damage factor drops from 40/32 to 38/32. A second curse
can deal its usual hit damage, but it cannot restart or extend the transformation until the
defender has a chance to act. This holds even when the visible combo counter resets.

- **Counterplay.** Interrupt the partner's setup and defend as soon as control returns. Reapplying the
  curse cannot refresh its timer during the forced sequence.
- **Practice.** Curse, chase and try again with the usual commands. A new full transformation becomes
  available only after a genuine defensive opportunity.

[Index](#fighters) · [pl_dm.c](../src/pl_dm.c) · [s_pl04.c](../src/s_pl04.c)

<a id="fighter-1f"></a>

### 0x1F · B.B. Hood

**Close-range confirms.** Crouching light punch reaches four units farther forward, with the
same rear edge and hurtbox. On pose 31, box 26, the horizontal center and half-width change
from (−40, 31) to (−42, 33). The extra reach helps at the tip of a low confirm.

- **Counterplay.** Step back just enough to make the low punch miss and challenge its recovery before
  the next projectile.
- **Practice.** Walk in until the crouching punch barely touches and confirm. Check that standing
  punch and attacks behind her gain no reach.

[Index](#fighters) · [char_1f.c](../data/char_1f.c) · [hit_1f.c](../data/hit_1f.c)

<a id="fighter-35"></a>

### 0x35 · Blackheart

**Vertical control.** Heart of Darkness clears a dash request completed before the super
freeze. A fresh command during the legal exit window still works. The forward dash keeps its
recovery. Repeated demon captures follow the [combo limit](#repetition).

- **Counterplay.** Take the space under his jump and force him to choose between landing exposed and
  spending meter for cover.
- **Practice.** Dash forward, use the super and release the direction. Repeat with a fresh dash
  command on exit. Only the second sequence should produce a dash after the super.

[Index](#fighters) · [s_pl35.c](../src/s_pl35.c) · [pl_com.c](../src/pl_com.c)

<a id="fighter-17"></a>

### 0x17 · Cable

**Air Hyper Viper Beam.** From the third airborne Hyper Viper Beam (AHVB) that hits the same
target in one uninterrupted sequence, each hit deals less base damage before scaling. Attack
`0x39` drops from 4 to 3 and `0x3A` from 3 to 2. The first two beams, the grounded version,
meter costs and the one-point minimum stay the same.

- **Counterplay.** Feint an assist call to bait the beam and punish its recovery. Cable's first two bars
  remain dangerous.
- **Practice.** Land one or two consecutive air beams, then another after a real defensive gap. The
  first two retain their damage and the gap resets the count. Test the third consecutive activation with
  scripted inputs.

[Index](#fighters) · [shl17_03.c](../src/shl17_03.c) · [pl_dmg.c](../src/pl_dmg.c)

<a id="fighter-24"></a>

### 0x24 · Cammy

**Killer Bee Assault.** After the first clean hit, bounce variation
against that opponent is fixed at zero for the sequence. The game still makes the same random
draw. The opening hit, invulnerability timing, blocked attempts and assist keep their usual
behavior.

- **Counterplay.** Change height or feint a jump to make the super's opener miss. The correction
  requires a hit.
- **Practice.** Confirm the super twice from similar heights at midscreen and compare the bounce. A
  super started out of range should still miss.

[Index](#fighters) · [s_pl24.c](../src/s_pl24.c)

<a id="fighter-0b"></a>

### 0x0B · Captain America

**Hyper Charging Star.** When two grounded light inputs connect, Hyper Charging Star becomes
active one step earlier, with or without the shield. Super 9 takes two steps instead of three
before row 100. Super 11 adds that step back. The timing of a raw activation stays the same.

- **Counterplay.** Pushblock the first light. Without two clean hits the super retains its normal
  startup.
- **Practice.** Chain two light inputs into the super. Repeat after throwing the shield. A raw
  activation should keep its timing.

[Index](#fighters) · [s_pl0b.c](../src/s_pl0b.c) · [char_0b.c](../data/char_0b.c)

<a id="fighter-38"></a>

### 0x38 · Captain Commando

**Vertical interception.** Regular Captain Corridor β calls deal 18 base damage, down from 22.
Startup, protection, vertical coverage and chip damage stay the same. Heavy Corridor still
deals 22 on point and as a counter. After a confirmed Captain Sword hit, vertical push
decreases by up to four units if the next segment would otherwise miss. A missed opener gets
no correction.

- **Counterplay.** Threaten from the side and punish the retreat. A successful assist still buys space.
- **Practice.** Call β against a jump, then use heavy Corridor on point. Confirm Captain Sword up
  close and in the corner. Missing the opener should still leave a punish.

[Index](#fighters) · [pl_dmg.c](../src/pl_dmg.c) · [shl38_02.c](../src/shl38_02.c)

<a id="fighter-21"></a>

### 0x21 · Charlie

**Close anti-air.** During a normal Somersault Shell β assist call the lower edge reaches 12
units farther down. For attack `0x35`, row 70, box 92, the vertical center and half-height
change from (−102, 25) to (−96, 31). The point version, counter `0x51`, invulnerability, damage
and retreat are unchanged.

- **Counterplay.** Stay outside the initial arc or use a short fighter. Charlie remains vulnerable on
  his way out.
- **Practice.** Call β near crouching Ryu. Roll may slip underneath. Repeat against a jump and check
  that the extra low coverage leaves the top edge intact.

[Index](#fighters) · [char_21.c](../data/char_21.c) · [hit_21.c](../data/hit_21.c)

<a id="fighter-1b"></a>

### 0x1B · Chun-Li

**Ground confirm and stomp.** After two grounded light inputs connect, Senretsu Kyaku hits one
step earlier. Row 92 lasts one step before row 42, down from two. Total duration and the
60-step cycle stay the same. Single stomps work as usual. Repeated stomps follow the [combo limit](#repetition).

- **Counterplay.** Block the second light and force her to commit meter without the startup advantage.
  Repeated stomps have an escape after three forced cycles.
- **Practice.** Confirm on the ground and finish with the kicks. Repeat without hitting first and
  check that raw startup stays the same. One stomp must never cut the combo short.

[Index](#fighters) · [s_pl1b.c](../src/s_pl1b.c) · [char_1b.c](../data/char_1b.c)

<a id="fighter-32"></a>

### 0x32 · Colossus

**Armored approach.** A grounded Super Dive can descend from 144 units instead of 192 when the
ascent scores a clean hit. Hold down and press attack again to dive. Starting in the air or
rising into a block keeps the usual height requirement. Armor and the shoulder tackle are
unchanged.

- **Counterplay.** Block the ascent to deny the early dive and punish a predictable descent from the
  ground.
- **Practice.** Hit on the way up and command the dive early. Repeat from the air and after a whiff.
  Both cases should retain the original minimum height.

[Index](#fighters) · [s_pl32.c](../src/s_pl32.c)

<a id="fighter-06"></a>

### 0x06 · Cyclops

**Anti-air conversion.** Cyclops can cover an airborne approach and turn a hit into a combo.
His anti-air assist, recovery, damage, health and heavy throw work as in MVC2 Original.

- **Counterplay.** Keep the jump short of his anti-air angle and look for a punish as the assist leaves.
- **Practice.** Call Cyclops to intercept a jump, then call again as soon as he has left and the rules
  allow it. The interval should match Original.

[Index](#fighters) · [s_pl06.c](../src/s_pl06.c)

<a id="fighter-23"></a>

### 0x23 · Dan

**Close-range space control.** Heavy Gadouken moves 1.5 units per step, up from 0.5. Over its
16 steps it can travel 16 units farther. Its starting position and disappearance on contact
are unchanged. Light Gadouken and meter from taunting keep their usual values.

- **Counterplay.** Stay just beyond the new tip of Gadouken and punish the recovery or a poorly
  protected taunt.
- **Practice.** Back up slightly and compare light and heavy Gadouken. The heavy version should reach
  farther and still disappear well before crossing the screen.

[Index](#fighters) · [shl23_00.c](../src/shl23_00.c)

<a id="fighter-25"></a>

### 0x25 · Dhalsim

**Reach and controlled descent.** During Yoga Float, press down on the attack step or one of
the two preceding steps to drill. Holding down longer gives the normal flight attack, so
Dhalsim can attack while descending. Drills outside flight, reach and teleport are unchanged.

- **Counterplay.** Anticipate an extended normal and punish the limb. A drill still commits Dhalsim to
  its trajectory.
- **Practice.** Hold down in flight for more than two steps before attacking. Release and press down
  again with the attack. Only the second input should start a drill.

[Index](#fighters) · [s_pl25.c](../src/s_pl25.c)

<a id="fighter-0f"></a>

### 0x0F · Doctor Doom

**Sustained cover.** The rock assist keeps its duration, chip damage and availability. Strider
still needs to position himself and expose Doom to get cover. Doom’s air dash and normals work
as in MVC2 Original.

- **Counterplay.** Pushblock to disrupt the spacing of the rocks and punish Doom if his partner leaves
  him exposed.
- **Practice.** As Strider, call the rocks up close and then from far away. A poorly spaced call
  should still leave a gap or expose Doom.

[Index](#fighters) · [s_pl0f.c](../src/s_pl0f.c)

<a id="fighter-20"></a>

### 0x20 · Felicia

**Meter pressure.** Help Me! keeps its meter cost and full sequence. Felicia can follow up off
the ground under the same conditions as in MVC2 Original. Her durability is unchanged.

- **Counterplay.** Force Felicia to spend meter before the knockdown. Once she runs out she cannot pay
  for another repetition.
- **Practice.** With normal meter settings, use Help Me! and try again after running out. Each
  activation should require enough meter to pay for it.

[Index](#fighters) · [s_pl20.c](../src/s_pl20.c)

<a id="fighter-28"></a>

### 0x28 · Gambit

**Wall moves.** Ending or interrupting Cajun Strike, Cajun Escape or Cajun Explosion restores
normal camera limits. If Gambit returns outside the playfield, the game corrects his position
on that step. The wall trajectories, cross-ups and Royal Flush spread stay the same.

- **Counterplay.** Wait to see which side Gambit exits on and punish his recovery. The boundary
  correction still allows the cross-up.
- **Practice.** Jump to the wall in both corners and try to leave as the CPU attacks. Once the move
  ends, Gambit should be able to move and take hits again.

[Index](#fighters) · [pl_main.c](../src/pl_main.c) · [pl_sub.c](../src/pl_sub.c)

<a id="fighter-02"></a>

### 0x02 · Guile

**Charge defense.** Guile keeps the 40-step charge, jump and assist damage from MVC2 Original.
Moving forward costs him charge, so forcing him to advance still opens a gap in his defense.

- **Counterplay.** Make Guile walk toward you and switch sides to force him to rebuild his defense.
- **Practice.** Charge Sonic Boom while blocking, advance and charge again. The next shot should still
  require preparation.

[Index](#fighters) · [s_pl02.c](../src/s_pl02.c)

<a id="fighter-12"></a>

### 0x12 · Hayato

**Team escape.** During Plasma Field, Engetsu and Rasetsu Zan can chain into a teammate’s
super in their usual DHC window. A successful switch spends the incoming super’s full cost and
ends the field. An invalid request leaves both intact. The free level-three super keeps its
reduced damage.

- **Counterplay.** Pressure the potential incoming partner and watch the meter. If Hayato spends it on
  the DHC, the field ends.
- **Practice.** Activate the field and chain into a teammate's super. Repeat with insufficient meter.
  The failed attempt should leave the field active and spend nothing.

[Index](#fighters) · [s_pl12.c](../src/s_pl12.c) · [pl_team.c](../src/pl_team.c)

<a id="fighter-0d"></a>

### 0x0D · Hulk

**High-damage punishes.** Armor, Gamma Crush hit reactions and attack-specific damage scaling
work as in MVC2 Original. The opponent’s position on the way up determines how much of the
descent connects.

- **Counterplay.** Bait Gamma Crush off axis. Avoid trading single hits into his armor.
- **Practice.** Use Gamma Crush after a clean hit and then from a distance. The opponent's position on
  the way up should still matter.

[Index](#fighters) · [s_pl0d.c](../src/s_pl0d.c) · [pl_dmg.c](../src/pl_dmg.c)

<a id="fighter-09"></a>

### 0x09 · Iceman

**Chip damage.** Iceman’s resistance to chip damage helps him hold his ground against
projectiles. His beam, Arctic Attack and freeze duration work as in MVC2 Original.

- **Counterplay.** Force Iceman to block a physical approach and push him out of his preferred beam
  range.
- **Practice.** Block an energy projectile, then play your usual beam-to-super route. Verify the same
  chip behavior, combo and opponent escape window.

[Index](#fighters) · [s_pl09.c](../src/s_pl09.c)

<a id="fighter-33"></a>

### 0x33 · Iron Man

**Conversion and finisher.** Repeated jumps ending in up plus heavy punch follow the [combo limit](#repetition).
After three complete cycles, standing heavy punch into Proton Cannon remains a valid finisher.

- **Counterplay.** Vary assist timing to avoid giving away a launcher. After a KO, block again against
  the incoming projectile.
- **Practice.** Do a short air combo and finish with a grounded Proton Cannon when the route allows
  it. The beam's hit count alone must never trigger a knockaway.

[Index](#fighters) · [combo.c](../src/combo.c) · [pl_team.c](../src/pl_team.c)

<a id="fighter-11"></a>

### 0x11 · Jill

**Rocket Launcher confirms.** After a rocket or its explosion lands a clean hit, each later
rocket in that activation starts up to six units closer to the middle of the target’s body
vertically. Only newly created type 1 effects adjust. The initial body hit cannot trigger it.
Interruption clears the adjustment. Flight paths, damage and zombie vulnerability stay the
same.

- **Counterplay.** Block or dodge the first rocket. Change height before the next rockets spawn.
- **Practice.** Combo into Rocket Launcher against a low jump, then fire from out of range. Rockets
  already on screen should never bend toward the target.

[Index](#fighters) · [shl11_02.c](../src/shl11_02.c)

<a id="fighter-37"></a>

### 0x37 · Jin

**Ground approach.** Jin starts the 14-step forward dash at 10.5 units per step, up from 10.
Acceleration, braking and recovery stay the same. A blocked Cyclone still leaves him open to a
punish.

- **Counterplay.** Attack at the braking point or block Cyclone up close.
- **Practice.** Start at a fixed mark on the floor, dash and use the same normal. Jin should reach a
  little farther and remain exposed while braking.

[Index](#fighters) · [s_pl37.c](../src/s_pl37.c)

<a id="fighter-29"></a>

### 0x29 · Juggernaut

**Threat from reserve.** Power Up stores one visible charge. The first valid hit deals 1.5
times its usual damage. Tags and misses keep the charge. A block, armor contact, throw or hit
on an assist spends it. Charges cannot stack. Only the first hit of a multihit attack gets the
bonus, and chip damage is unchanged.

- **Counterplay.** Block the charged attack or let it touch an assist to spend the charge before the
  next attack.
- **Practice.** Charge, tag out and call Juggernaut as an assist. A whiff should leave the indicator
  on. A block should clear it. The next hit should deal normal damage.

[Index](#fighters) · [s_pl29.c](../src/s_pl29.c) · [pl_sub.c](../src/pl_sub.c)

<a id="fighter-27"></a>

### 0x27 · Ken

**Dash into launcher.** After a forward dash or dash cancel, land crouching light kick alone
or chain it into crouching medium kick. The first active box of crouching heavy punch then
reaches six units farther forward. On pose 47, box 20, the horizontal center and half-width
change from (−38, 16) to (−41, 19). The raw launcher keeps its usual range.

- **Counterplay.** Block the first kick and pushblock. Without a confirm the launcher loses its
  extension.
- **Practice.** Dash, press crouching light kick twice and launch with crouching heavy punch. Repeat
  with one kick. Only the confirmed chain should gain reach.

[Index](#fighters) · [char_27.c](../data/char_27.c) · [hit_27.c](../data/hit_27.c)

<a id="fighter-26"></a>

### 0x26 · M. Bison

**Jumping after a charge.** After 32 charge steps, Head Press and Somersault Skull Diver
require up or an upward diagonal when you press attack. Release up first to jump and attack
without triggering the special. This clears only the pending command for that move.

- **Counterplay.** Force Bison to lose charge. If he holds up, watch the special's trajectory and punish
  the usual recovery.
- **Practice.** Charge down, jump, release up and press attack. Expect a normal. Repeat while holding
  up through the attack input and expect the corresponding special.

[Index](#fighters) · [s_pl26.c](../src/s_pl26.c) · [pl_com.c](../src/pl_com.c)

<a id="fighter-2c"></a>

### 0x2C · Magneto

**Fast openings.** Magneto keeps the speed of his crouching light kick and air dash. After
three uninterrupted ROM cycles, the next super-jump light kick triggers the [combo escape](#repetition). A side
switch alone keeps the count. A reset that lets the opponent defend clears it.

- **Counterplay.** Pushblock before the cross-up and watch which side he lands on. A gap that allows
  defense gives Magneto a legitimate new mix-up.
- **Practice.** Open with a low kick and end a short air combo with a super. Keep the same timing.
  Test the fourth loop with scripted inputs.

[Index](#fighters) · [pl_team.c](../src/pl_team.c) · [combo.c](../src/combo.c)

<a id="fighter-16"></a>

### 0x16 · Marrow

**Frontal interception.** The first body hit of Towering Spine β reaches four units farther
forward on a regular assist call. Its height, rear edge and hurtboxes stay the same, as do
Bone-merang damage and the assist’s retreat.

- **Counterplay.** Switch sides before Towering Spine or punish Marrow on her way out. Rear coverage
  stays the same.
- **Practice.** Call β against a frontal approach, then against one from behind. The first hit should
  reach a little farther forward and leave her back exposed.

[Index](#fighters) · [s_pl16.c](../src/s_pl16.c)

<a id="fighter-1c"></a>

### 0x1C · Mega Man

**Item control.** Once the item appears, Mega Man recovers up to four steps sooner, with at
least one step of recovery. Each selection produces one item. The uncharged basic shot keeps
its firing rate and deals no chip damage.

- **Counterplay.** Approach as Mega Man starts switching items. Only the end of the animation gets
  shorter.
- **Practice.** Select an item and move forward as the animation ends. The item should appear once,
  movement should resume earlier and blocked basic shots should still deal no chip damage.

[Index](#fighters) · [s_pl1c.c](../src/s_pl1c.c) · `item_sel_end`

<a id="fighter-03"></a>

### 0x03 · Morrigan

**Midscreen air confirm.** Cancel a confirmed medium air normal into aerial Darkness Illusion.
The first hitbox gains four units of half-height with its center and width unchanged. This
gives the combo more room for a height difference. Soul Eraser stays grounded.

- **Counterplay.** Block the medium air normal and vary horizontal spacing. The extra vertical reach
  applies only after a hit.
- **Practice.** At midscreen, hit with a medium air normal and cancel into the super. A raw super
  should keep its original reach.

[Index](#fighters) · [s_pl03.c](../src/s_pl03.c)

<a id="fighter-30"></a>

### 0x30 · Omega Red

**Reach and air capture.** When an air normal connects and is canceled into aerial Omega
Destroyer, pose 114 with box 169 replaces the final step of pose 113 as the dash starts. The
dash still lasts 16 steps. Tentacle reach, resource drain and raw capture timing stay the
same.

- **Counterplay.** Vary the approach angle and punish a whiffed tentacle. A raw super cannot grab
  earlier.
- **Practice.** Launch, land an air normal and cancel into the super. Then use the super from a
  distance without a confirm. The latter should retain its original startup.

[Index](#fighters) · [s_pl30.c](../src/s_pl30.c) · `jdestroyer_dash`

<a id="fighter-08"></a>

### 0x08 · Psylocke

**Close-range extensions.** The α assist, soft-knockdown recovery, durability and exit timing
work as in MVC2 Original. The assist still sets up an off-the-ground follow-up. Magneto’s
[combo limit](#repetition) applies to his own repeated route.

- **Counterplay.** Bait the call from outside its line of attack and punish the exit. If it knocks you
  down, roll away from a late pickup.
- **Practice.** With a short-range point character, call α and pick up the opponent before the roll. A
  late pickup should still be able to miss.

[Index](#fighters) · [s_pl08.c](../src/s_pl08.c)

<a id="fighter-0a"></a>

### 0x0A · Rogue

**One-bar finisher.** On the ground, perform quarter-circle back plus both punches to use
Rogue’s part of the team super (action 24) without calling either teammate. It costs one bar
when it starts and works even if Rogue is the last fighter standing. Stolen power timers and
defensive bonuses stay intact.

- **Counterplay.** Stay out of Power Drain range and bait a meter spend when no partner can cover
  recovery.
- **Practice.** With one bar, enter the command first without a stolen power and then with one. Rogue
  should attack alone, spend one bar and retain the power timer.

[Index](#fighters) · [s_pl0a.c](../src/s_pl0a.c) · `team_wait`

<a id="fighter-1d"></a>

### 0x1D · Roll

**Response after blocking.** Roll’s incoming damage factor drops from 44/32 to 38/32.
Crouching light punch reaches six units farther forward. Box 26 changes its horizontal center
and half-width from (−35, 14) to (−38, 17), keeping the rear edge fixed. Her flower and
outgoing damage stay the same.

- **Counterplay.** Space the end of a string beyond the low punch. Roll's standing reach and damage stay
  the same.
- **Practice.** Block an approach that ends close, answer with crouching light punch and finish the
  chain. Try standing light punch too. Only the crouching version gains reach.

[Index](#fighters) · [s_pl1d.c](../src/s_pl1d.c) · [hit_1d.c](../data/hit_1d.c)

<a id="fighter-13"></a>

### 0x13 · Ruby Heart

**Mobility and cover.** From the second body normal in a super jump, Ruby Heart earns the
[remaining startup meter](#meter) only on contact. Close-range Schwarzaile recovery, movement and attack-specific damage
scaling are unchanged.

- **Counterplay.** Chase her landing. Block a close Schwarzaile and strike during recovery.
- **Practice.** Try two airborne normals from far away, then up close. Landing starts a fresh count. A
  blocked Schwarzaile at close range should still leave Ruby exposed.

[Index](#fighters) · [pl_act.c](../src/pl_act.c) · [pl_dmg.c](../src/pl_dmg.c)

<a id="fighter-00"></a>

### 0x00 · Ryu

**Close-range finisher.** After a grounded normal hits, Shin Shoryuken reaches six units
farther forward on its first hit. In row 69, box 58, the horizontal center and half-width
change from (−43, 18) to (−46, 21). Height, damage, reversal reach and aerial Shinku Hadoken
stay the same.

- **Counterplay.** Stay at the edge of range or block the normal. A raw reversal gains no reach.
- **Practice.** Finish a ground chain with Shin Shoryuken near the tip of the normal, then try the raw
  super from the same distance. Only the chain gains reach.

[Index](#fighters) · [s_pl00.c](../src/s_pl00.c)

<a id="fighter-2b"></a>

### 0x2B · Sabretooth

**Corner pressure.** The low kick chain into corner Wild Fang follows the [combo limit](#repetition). Sabretooth’s
rush recovery and Birdie’s entry timing, vulnerability and chip damage stay the same.

- **Counterplay.** Anticipate Birdie and force Sabretooth to approach without cover. After three cycles
  he must finish or change the sequence.
- **Practice.** Play the low chain and finish with Wild Fang. Then try a blocked rush. Verify the same
  timing for the first finisher and the same risk on block.

[Index](#fighters) · [s_pl2b.c](../src/s_pl2b.c) · [combo.c](../src/combo.c)

<a id="fighter-22"></a>

### 0x22 · Sakura

**Meter-funded mobility.** The Dark Sakura transformation costs two bars. Starting with the
third teleport within 150 active steps, Sakura is vulnerable for 12 uncancelable steps as she
reappears. Both directions count from the start of each teleport. Shun Goku Satsu still costs
three bars. Her α assist is unchanged.

- **Counterplay.** Count two quick teleports and cover the third exit. Spacing out the teleports costs
  Sakura ground.
- **Practice.** Transformation should fail with one bar and work with two. Teleport three times in a
  row. Only the third should have extra recovery.

[Index](#fighters) · [s_pl22.c](../src/s_pl22.c) · `dark_ck` and `sp_dark`

<a id="fighter-34"></a>

### 0x34 · Sentinel

**Defense and laser guard.** Sentinel’s incoming damage factor rises from 24/32 to 26/32. The
crouching heavy punch laser stays [blockable](#guard) through its last damaging segment. Armor, flight,
drones and chip damage keep their original behavior.

- **Counterplay.** Block through the last laser segment, pushblock and challenge the retreat. Respect
  Sentinel's armor.
- **Practice.** As Sentinel, fire the laser just before the CPU lands. Against Sentinel, hold back on
  the way down. You still need to block in the correct direction.

[Index](#fighters) · [shl34_03.c](../src/shl34_03.c) · [pl_act.c](../src/pl_act.c)

<a id="fighter-3a"></a>

### 0x3A · Servbot

**Low-profile approach.** Servbot’s incoming damage factor drops from 44/32 to 38/32. His
small size still lets him slip under high attacks. His normal damage, one-point minimum and
the Lunch Rush super associated with γ stay the same.

- **Counterplay.** Favor attacks that reach close to the floor. Servbot's range and damage on entry stay
  the same.
- **Practice.** Move under a high attack and perform a combo. Against a neutral target, outgoing
  damage stays the same. Some punishes should take less of Servbot's life.

[Index](#fighters) · [s_pl3a.c](../src/s_pl3a.c) · [chrdef.c](../src/chrdef.c)

<a id="fighter-2d"></a>

### 0x2D · Shuma-Gorath

**Landing finisher.** After an air normal hits, enter Hyper Mystic Smash during the last three
active steps before landing. The super starts and spends meter on the first legal grounded
step. A miss gives no buffer, and an interruption cancels the command. Chaos Dimension still
costs three bars.

- **Counterplay.** Block the last air normal and contest the landing. The super cannot start in the air.
- **Practice.** Hit on the way down and finish the command just before landing. Check that the
  buffered command never spends meter in midair or after Shuma-Gorath gets hit.

[Index](#fighters) · [s_pl2d.c](../src/s_pl2d.c)

<a id="fighter-2f"></a>

### 0x2F · Silver Samurai

**Screen coverage.** Raimeiken keeps its range, meter cost and recovery. It covers a large
area and leaves Silver Samurai exposed on a miss. Jump timing and the conditions for retaining
an element are unchanged.

- **Counterplay.** Bait Raimeiken from far away or from a poor position, then punish the recovery.
- **Practice.** Use Raimeiken at point-blank range and again from too far away. The first should keep
  its damage and the second should never pull the opponent into range.

[Index](#fighters) · [s_pl2f.c](../src/s_pl2f.c)

<a id="fighter-14"></a>

### 0x14 · SonSon

**Low air conversion.** Cancel a confirmed air normal into aerial Tenchi Tsuukan to start the
staff at +144 units, down from +160. Its speed, 20-step timer and active duration stay the
same. Starting the move without a hit or on the ground keeps the usual height.

- **Counterplay.** Change height before the first normal. At high altitude the lower spawn can favor the
  defender.
- **Practice.** Cancel a short air combo into the staff, then use the super without hitting first.
  Only the confirmed route should start the staff lower.

[Index](#fighters) · [shl14_01.c](../src/shl14_01.c)

<a id="fighter-0c"></a>

### 0x0C · Spider-Man

**Multi-angle approach.** Spider-Man’s incoming damage factor drops from 40/32 to 38/32. The
Spider Sting follow-up, including attacks `0x33` and `0x34`, keeps its knockdown. The defender
can still escape the pickup.

- **Counterplay.** Intercept his approach before Spider Sting and recover as soon as the follow-up
  allows.
- **Practice.** Use Spider Sting with and without the follow-up. The follow-up should retain the same
  knockdown and leave another launch unguaranteed.

[Index](#fighters) · [s_pl0c.c](../src/s_pl0c.c) · [chrdef.c](../src/chrdef.c)

<a id="fighter-31"></a>

### 0x31 · Spiral

**Sword zoning.** Teleport recovery and the interval between swords match MVC2 Original.
Spiral can punish from a distance, and opponents can still chase her reload or anticipate
where she will reappear.

- **Counterplay.** Approach behind cover during the reload and save the dash for her reappearance.
- **Practice.** Load swords, switch sides and attack as Spiral reappears. The first legal action
  should come out at the same time as in Original.

[Index](#fighters) · [s_pl31.c](../src/s_pl31.c)

<a id="fighter-2a"></a>

### 0x2A · Storm

**Super-jump meter.** Storm earns full startup meter on the first body normal of a super jump.
On subsequent normals she gets half up front and the [remainder on contact](#meter). Flight, blocking after an air dash
and the extra hits of Hail Storm remain available.

- **Counterplay.** Close the gap on the ground during her second whiff and force her to land before she
  builds a full bar.
- **Practice.** Super jump, whiff two normals and land. Repeat with the second normal connecting. That
  contact should earn the full startup amount.

[Index](#fighters) · [pl_act.c](../src/pl_act.c) · [pl_dmg.c](../src/pl_dmg.c)

<a id="fighter-05"></a>

### 0x05 · Strider Hiryu

**Orb pressure.** Strider’s incoming damage factor drops from 40/32 to 38/32. For Kabe Hari
Tsuki, finish quarter-circle back and hold straight back as you press punch. Warp keeps
priority and ends on a diagonal. Ouroboros keeps its usual duration and cost.

- **Counterplay.** Pushblock Strider away from the rocks and wait out Ouroboros. Meter expenditure still
  matters.
- **Practice.** Finish Warp on the diagonal, then use the wall command ending in straight back plus
  punch. Repeat on the other side. Both moves should remain accessible.

[Index](#fighters) · [s_pl05.c](../src/s_pl05.c) · `warp_ck` and `kabe_ck`

<a id="fighter-36"></a>

### 0x36 · Thanos

**Close air defense.** In the air, press forward or back plus heavy punch for a breakable
throw. It uses box 97 on poses 58 and 59 and deals 12 base damage. The defender falls sideways
and is protected from follow-ups until control returns. Thanos keeps his launcher and gem
costs.

- **Counterplay.** Tech the throw or approach from outside its reach. Even a successful throw forces
  Thanos to reposition.
- **Practice.** Jump next to the opponent and press either horizontal direction with heavy punch. The
  throw should separate the fighters. Outside its range the normal should come out. The existing ground
  throw should still work.

[Index](#fighters) · [s_pl36.c](../src/s_pl36.c)

<a id="fighter-10"></a>

### 0x10 · Tron Bonne

**Drill follow-up.** When the last hit of the air drill connects cleanly, enter Beacon Bomb in
the last three active steps before landing. The command waits for the first legal grounded
step and respects recovery. Rings, the γ assist and meter costs are unchanged.

- **Counterplay.** Pushblock before the last hit. If you block that hit, Tron still has to recover on
  the ground.
- **Practice.** Drill low and input Beacon Bomb as Tron descends. An early input must never fire the
  bomb automatically after a blocked final hit.

[Index](#fighters) · [s_pl10.c](../src/s_pl10.c) · `pl10_at_strike_air_last`

<a id="fighter-0e"></a>

### 0x0E · Venom

**Throw follow-up.** Venom recovers up to two steps sooner after a successful ground kick
throw. At least one step of `nml_k_end` remains. A throw break keeps the usual recovery. The
opponent can still mash during the throw and has the same fall trajectory and escape options.

- **Counterplay.** Try to break the throw and take the earliest legal recovery. The follow-up still
  depends on positioning.
- **Practice.** Land the kick throw and try a quick strike as soon as Venom lets go. He should gain no
  advantage if the CPU escapes before the throw finishes.

[Index](#fighters) · [s_pl0e.c](../src/s_pl0e.c)

<a id="fighter-2e"></a>

### 0x2E · War Machine

**Ranged finisher.** After the first clean hit in a Proton Cannon volley, newly created shots
use `y′ = −12 + 3 × (y + 12) / 4`. The spread narrows from `[−48, +24]` to `[−39, +15]`. Missiles already in flight keep
their paths. Initial spread, random draws, damage and Repulsor stay the same. The jump loop
follows the [combo limit](#repetition).

- **Counterplay.** Move before the first missile. The initial spread and the time War Machine commits to
  firing still leave room to evade.
- **Practice.** Confirm the cannon from a midscreen hit, then fire from a distance. Only shots spawned
  after a clean hit should group more tightly.

[Index](#fighters) · [shl2e_06.c](../src/shl2e_06.c)

<a id="fighter-07"></a>

### 0x07 · Wolverine (adamantium)

**High-speed pressure.** The adamantium version’s incoming damage factor drops from 40/32 to
38/32. The dive kick, its cancel options and the duration of Berserker Charge stay the same.
Both Wolverines now take the same damage from an equivalent hit.

- **Counterplay.** Pushblock before the dive kick and make Wolverine spend his remaining Charge time
  chasing you.
- **Practice.** Play your usual dive kick sequence, then activate Charge. The timing should feel the
  same. Look for better survival, especially against medium attacks.

[Index](#fighters) · [s_pl07.c](../src/s_pl07.c) · [chrdef.c](../src/chrdef.c)

<a id="fighter-39"></a>

### 0x39 · Wolverine (bone)

**Close pressure.** Bone Wolverine’s incoming damage factor drops from 44/32 to 38/32,
matching the adamantium version. His dive kick, command routes and outgoing damage stay the
same. Fatal Claw remains unavailable to this version.

- **Counterplay.** Block the dive kick and force him to approach again. He gains no extra cancel or
  super.
- **Practice.** Put both Wolverines on the same team. At full health with no active power-ups, the
  same clean hit should cost each the same amount of life.

[Index](#fighters) · [s_pl39.c](../src/s_pl39.c) · [chrdef.c](../src/chrdef.c)

<a id="fighter-01"></a>

### 0x01 · Zangief

**Dash brake and lariat.** From step seven of a normal forward dash, press back to brake.
Zangief goes through the full `dash_stop` recovery before he can block or throw. A throw already in
progress runs to completion. Repeated lariats follow the [combo limit](#repetition). Mech Zangief’s dash stays
unchanged.

- **Counterplay.** Attack during the first six steps or wait for the brake and punish before he can
  throw.
- **Practice.** Dash from far away, brake with back and wait for the animation to finish. Repeat at
  close range. If Zangief already caught the opponent, he must complete the throw.

[Index](#fighters) · [s_pl01.c](../src/s_pl01.c) · `dash_move`

<a id="matchups"></a>

## Competitive matchups

Try these matchups from both sides. Watch who creates the opening, who converts it
and when the defender can act again.

| Teams | What to check |
|---|---|
| Magneto / Storm / Psylocke vs. Sentinel / Storm / Captain Commando | Corridor must still interrupt the same approach despite its lower damage. Repeat with Zangief replacing Sentinel to check a slower point fighter. |
| Sentinel / Strider Hiryu / Doctor Doom vs. Cable / Sentinel / Captain Commando | Strider can apply rocks and orb pressure. Cable can punish a late assist with two beams. Swap Doom for Cyclops to isolate the escape window created by the change in coverage. |
| Rogue / Colossus / Ken vs. Magneto / Storm / Sentinel | Test Ken's launcher, Colossus's early dive and Rogue's one-bar finisher. Then give Rogue Storm and Sentinel. Her finisher must function with either team and when both partners are gone. |
| Roll / Dan / Charlie vs. Cable / Sentinel / Cyclops | Charlie can contest close range. Roll and Dan still have to cross the projectiles. Check whether Roll can take a turn after blocking. Winning entirely through Charlie tells us little about either teammate. |
| Iron Man / Storm / Psylocke vs. Sakura / Juggernaut / Amingo | Preserve the threat of Proton Cannon into Hail Storm and a manual re-block on KO entry. A blocked charged attack must spend Juggernaut's charge. The third quick teleport must expose Sakura to a punish. |
| War Machine / Cammy / Jill vs. Spiral / Sentinel / Cable | Check midscreen follow-ups after a confirmed hit. The first missile's dispersion and the risk of missing an opener must still allow evasion. |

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
| 3 | Strider Hiryu / Doctor Doom / Captain Commando | Alternate wall and teleport inputs behind rocks. Compare Corridor β with the heavy point version. |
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
| Repetitions | Run all eight [combo routes](#repetition) through three and four cycles, with an assist, a light inserted and a defendable gap. Add a paid finisher, a super exceeding 25 hits and two simultaneous victims. Only the forced fourth starter triggers an exit. No recapture during protection. |
| Resources | Test exact and insufficient meter, tag, KO, power theft, block, two targets and a new round. Track [meter on contact](#meter) and Cable’s beam damage by activation. Reject double charges, stale state and free meter. A double hit pays one reserve. |
| Randomness and position | Run seeds 0 through 255 for bounces and volleys on both sides. Compare dispersion and random draw counts on equivalent paths. Interrupt all three Gambit exits in each phase. Never leave him permanently out of bounds. |
| Damage and CPU | Vary the controlling side and all 32 damage indices for identical hits. Check powers, assists, boss behavior and difficulty separately. Expect equal damage for equivalent roster states. Preserve other modes and the boss encounter. |

<a id="evidence"></a>

## Matchup references

These references cover specific tactics in the original game. The [fighter index](#fighters)
and [combat rules](#combat) describe how those tactics work in Ultimate.

- [Clockw0rk's interview](https://combovid.com/?p=3502) explains how Strider uses Doom's rocks.
- The [SRK Magneto discussion](https://archive.supercombo.gg/t/magneto-infinite/1927) and
  [Iron Man guide](https://gamefaqs.gamespot.com/arcade/562932-marvel-vs-capcom-2/faqs/8272)
  provide examples of the routes covered by the [repetition rule](#repetition).
