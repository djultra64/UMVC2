# Ultimate Marvel vs. Capcom 2 · Team selection and assist limits in Ultimate Mode

> **Archived playtest proposal · December 14, 2026.** For future implementation, use the
> [Ultimate rebalance guide](ULTIMATE_REBALANCE.md). It supersedes this variable-size team
> experiment with unrestricted 3v3 and individual decisions for all 56 fighters.

[Release specification](SPEC.md#teams) · [Rules and character select](GAME_MODES.md#ultimate)
[Roster and reference values](GAME_MODES.md#roster) · [Team counts](#counts) · [Potential balance issues](#risks) · [Assists, health and damage](#adjustments) · [Tests](#tests)

## What to test first

**Let players trade regular assists for an extra teammate.** The four S-tier characters still fight solo.
Two A-tier characters form a duo. A single A-tier character can join a duo with mutual assists or a trio
with no assist calls. Three assist types carry a ★ marker, Psylocke α, Captain Commando β and Tron Bonne γ.
Teams with at least one ★ and no A-tier character can stop at a duo with mutual assists or pick a third
fighter and designate a single ★ as the team's only assist. All other teams are trios with two assists.
The zero-assist rule takes priority in any trio with an A-tier character. This proposal keeps the original
character stats and cooldowns and adds no tokens to spend.

The key question is **what a team actually loses when it can no longer call a partner**. A strategy that
only needs one assist can keep exactly that assist. A team that alternates between cover and anti-air
loses an entire tool. The first comparison should therefore keep the same three fighters and disable
the specific assist under review. Reserving those three calls for duos would still let players choose
every trio of characters in the proposal.

### Four alternatives using the same roster

| Rule | Distinct trios | Share of 22,100 trios without S-tier characters | Main risk |
|---|---:|---:|---|
| Any A- or B-tier pick forces a duo | 10,660 | 48.2% | Penalizes Psylocke even if the player never uses her anti-air |
| Any A-tier pick or ★ assist forces a duo | 13,244 | 59.9% | Restores trios featuring B-tier characters with other assist types. Players still cannot pair an A-tier character with two favorites |
| **Duo with assists or trio with restrictions** | **20,812** | **94.2%** | A third health bar could benefit an A-tier character too much. One ★ assist could be enough to execute the entire game plan |
| Allow all trios without S-tier characters and restrict only assists | 22,100 | 100% | Adds 1,288 trios with two or three A-tier characters. Even with zero assists, three strong point characters can take turns |

There are **27,720** possible trios across the full roster of 56. Making all four S-tier characters fight
solo removes 5,620 trios. The proposed rules retain **75.1%** of all trios. The remaining 1,288 exclusions
comprise 1,232 trios with two A-tier characters and 56 with three. Any two of the other 52 characters can
play together on a legal team, although only some pairs can finish selection as a duo. Players can pick
any character first.

Keep the fourth alternative as a control. Even a teammate who never assists adds a health bar, red health
recovery on the bench, tags, chained supers and a chance to save a weakened fighter. Magneto, Storm and
Sentinel together, even without assist calls, illustrate the risk of extending this option to S-tier
characters. Avoid a fixed number of calls per match. That rule charges the same for a whiffed assist and
one that decides the match, adds another counter to the screen and changes incentives as the match runs long.

## Evidence from the community

- The [2007 SRK discussion](https://archive.supercombo.gg/t/low-tier-rules/27876) distinguishes the problems
  with certain Tron pairings from the individual strength of her partners. Players' experiences help identify
  test cases. The [NEC rules discussion](https://archive.supercombo.gg/t/nec-low-tier-rules/51969) also shows
  disagreement about where to draw the boundaries between groups.
- [Fight Kingdom 2025](https://matcherino.com/tournaments/147661) lists twelve excluded characters and
  three banned assists separately. It also restricts glitches such as Juggernaut's. Those results cannot
  estimate the effect of restoring the banned calls. [SuperCombo](https://wiki.supercombo.gg/w/Marvel_vs_Capcom_2/Tiers#Low_Tier_Tournament_Rule_sets)
  collects other rulesets. [JWong 2022](https://wiki.supercombo.gg/w/Marvel_vs_Capcom_2/Ratios#JWong%27s_2022_Ratio_List)
  remains a separate seven-point mode with a fixed list.
- In [Clockw0rk's interview](https://combovid.com/?p=3502), Strider's coordination with Doom's rocks depends
  on blockstun and positioning. That advantage is specific to the pairing. A fixed rating for Doom cannot
  distinguish a perfectly timed call from one that arrives late or leaves Doom exposed.

### Historical concentration

Count each character once per player per event if the character appears on at least one of that player's
listed teams. The 2002 sample uses the first four Final 8 recordings. The 2004 and 2025 samples use the
teams listed in the results. Switching teams within an event never counts the same player twice for one
character. The last column requires at least one actual lineup with two or more S-tier characters.

| Top 8 | Sentinel | Storm | Magneto | Cable | Commando | Psylocke | Two or more S-tier characters |
|---|---:|---:|---:|---:|---:|---:|---:|
| [Evo 2002](https://zachd.com/mvc2/evo.html#evo2k2) | 8 | 2 | 3 | 5 | 2 | 0 | 7 |
| [Evo 2004](https://en.wikipedia.org/wiki/Evo_2004#Results) | 7 | 6 | 3 | 2 | 5 | 0 | 8 |
| [Evo 2025](https://en.wikipedia.org/wiki/Evo_2025#Results) | 5 | 6 | 5 | 0 | 2 | 3 | 7 |

In **22 of 24** top-eight slots, the player fielded at least one team with two or more S-tier characters.
Both exceptions were Clockw0rk with Strider, Doom and Sentinel. The sample reflects which records were
available. This concentration warrants testing what happens when S-tier characters have to fight alone.
Whether any of them can beat three opponents often enough to compete remains an open question.

### How the opposing team changes the results

These counts come from link titles in the [Evo archive](https://zachd.com/mvc2/evo.html) and
[other tournament archives](https://zachd.com/mvc2/majors.html). SSCC stands for Sentinel, Storm and
Captain Commando. MSP stands for Magneto, Storm and Psylocke. MSS stands for Magneto, Storm and Sentinel.
The groupings use character names only, without inferring assist types or starting order. Each cell gives
the recorded wins in the order the teams appear in the row.

| Matchup | 61 links · 137 wins | 45 links · 91 wins | 41 links · 86 wins |
|---|---:|---:|---:|
| SSCC vs. MSP | 34–28 | 24–22 | 23–22 |
| SSCC vs. MSS | 26–38 | 13–21 | 13–17 |
| MSS vs. MSP | 5–6 | 5–6 | 5–6 |

To reproduce the count, select links with exactly one team in parentheses on each side of “vs” or “vs.”
and at least one win marker. Accept SSCC, SentStormCapCom, StormSentCapCom, MSP, MagStormPsy,
MagStormPsylocke, MSS and MagStormSent. Exclude mirrors. Count W as one win and nW as n wins. A team
without a marker contributes zero documented wins. The middle column excludes the standalone words cas,
casual, partial, partials, MM, TT and hotel in the title or path, regardless of case. The last column also
excludes paths containing money or teamtourney and two potentially overlapping semifinal recordings of
Genghis vs. SooMighty.

In the first sample, SSCC vs. MSP goes from 28–17 in the Evo archive to 6–11 in the other archives.
This suggests separating opponents, players and events in the analysis. The count did not include a video
review of each match. Missing games, repeat players and duplicate recordings under different links are
possible. All three teams would be illegal in Ultimate. Attributing MSP's record to Psylocke would mix her
contribution with those of Magneto and Storm and the skill of the player.

<a id="counts"></a>

## Exhaustive team selection counts

**Unit of analysis.** Each side can pick each character ID once. The two versions of Wolverine have separate
IDs. Every member of a duo or trio gets α, β or γ, including the starting point character. A solo fighter
has a fixed internal type. Different starting orders count separately. Color, stage and input sequences
that lead to the same state have no effect on the count. Both sides follow the same rules and can pick
identical teams.

The enumeration covered **3,604,072** candidates for one side after separating the four S-tier characters.
These comprise four solo fighters, 52 × 51 × 9 duos and 52 × 51 × 50 × 27 trios. For each order and type
assignment, count the A-tier picks, identify the exact character ID and type combinations marked ★, then
apply the [selection rules](GAME_MODES.md#selection-rule). Repeating the procedure with unordered IDs
gives the same totals after multiplying the duos by two and the trios by six.

| Legal lineup | Unordered character sets | Type assignments, unordered | Type assignments, ordered |
|---|---:|---:|---:|
| Solo S-tier character | 4 | 4 | 4 |
| Duo with an A-tier character or ★ | 506 | 3,804 | 7,608 |
| Trio without an A-tier character or ★ | 13,244 | 333,584 | 2,001,504 |
| Trio with no A-tier character and at least one ★ | 2,584 | 24,004 | 144,024 |
| Trio with one A-tier character, any types | 7,568 | 204,336 | 1,226,016 |
| **All trios** | **20,812** | **561,924** | **3,371,544** |
| **All teams** | **21,322** | **565,732** | **3,379,156** |

The 2,584 character trios that allow a ★ also allow other assist types. The first numeric column counts
the union of character sets to avoid duplicates. Both columns with type assignments add up directly.

### Arithmetic checks

- The roster contains four S-tier characters, eight A-tier characters, three specialists and 41 others.
  Of the 44 outside tiers S and A, 41 have three regular types and three have two regular types and one ★.
  C(n,k) denotes unordered combinations.
- Legal duo type assignments = C(52,2) × 9 − [C(41,2) × 9 + 41 × 3 × 6 + 3 × 4] = 3,804.
  Compared with the rule that forces every B-tier pick into a duo, 750 assignments now require a third fighter.
- Trios with two assists = C(41,3) × 27 + 3 × 2 × C(41,2) × 9 + 3 × 4 × 41 × 3 + 8 = 333,584.
  This restores 45,764 assignments beyond the 287,820 trios under the first rule.
- Trios with a single authorized assist = C(44,3) × 27 − 333,584 = 24,004. Trios with no assist calls
  = 8 × C(44,2) × 27 = 204,336. Excluding trios with two or more A-tier characters removes
  C(8,2) × 44 + C(8,3) = 1,288 trios.
- Among trios without an A-tier character, 23,628 assignments have one ★, 375 have two and one has three.
  Recording which teammate can assist adds (375 + 2) × 6 = 2,262 choices. This gives **3,381,418 final
  states** for one side. At the start of a match, 1,274,782 allow zero assists, 105,132 allow one and
  2,001,504 allow two. These counts ignore temporary restrictions such as cooldowns or action lockouts.
- Multiplying the states for both sides yields **11,433,987,690,724** ordered matchups including mirrors.
  The enumeration covers team selection only. No matches were simulated. Many variants in such a large
  count may play alike.

### What teams keep when they lose assist calls

Under normal conditions, the port gives each fighter 144 health and the team one bar of super meter.
A rough durability index sums **144 × 32 / incoming damage coefficient** for each team. Every legal
character set carries equal weight. See [pl_sub.c](../src/pl_sub.c) (lines 196 and 295–300),
[chrdef.c](../src/chrdef.c) and [pl_dmg.c](../src/pl_dmg.c) (lines 384–425 and red health recovery).

| Character sets | Minimum | Median | Maximum |
|---|---:|---:|---:|
| 4 solo fighters | 135.53 | 139.76 | 192.00 |
| 506 duos | 219.93 | 279.53 | 341.80 |
| 13,244 trios with no A-tier character | 314.18 | 410.39 | 506.37 |
| 7,568 trios with one A-tier character | 324.65 | 415.30 | 506.37 |
| All 20,812 trios | 314.18 | 412.80 | 506.37 |

Blackheart and Colossus reach 341.80 as a duo. Akuma, Roll and Servbot total 314.18 as a trio.
Blackheart, Colossus and Juggernaut reach 506.37 even without assists, tying Hulk, Colossus and Juggernaut.
That matchup lets testers compare teams with identical scores and very different assist options.
The index omits rounding, combo scaling, low-health defense, armor, regeneration, assist vulnerability,
evasion and execution difficulty. It measures neither actual health nor win probability.

**Test each S-tier fighter separately.** Sentinel scores 192, Cable 144, and Storm and Magneto 135.53 each.
Cable starts with one bar and has no teammates to build more meter. Measure how often he survives long
enough to spend multiple bars. For Magneto, track openings converted without help. For Storm, track the
lead on the clock and time without contact. For Sentinel, measure the cost of his size and the value of
his armor. All four lose red health recovery on the bench. Under the proposed percentage-based timeout
rule, a solo fighter who loses 12 health must take 36 health from a trio to even the percentages, assuming
no recovery. Separate KO and timeout results.

<a id="risks"></a>

## Combinations that could slip through the rules

### One assist may be enough

If Tron γ is the sole authorized assist, she can cover either of the other two fighters on point.
Among trios without an A-tier character, **8,127** unordered type assignments allow the player to
designate Tron γ. That is C(43,2) × 9. Each assignment permits six orders, four with Tron in reserve.
That gives **32,508** starting lineups with access to this call. The same count applies separately
to each of the other two ★ assists.

For a more specific test, the [SRK discussion](https://archive.supercombo.gg/t/low-tier-rules/27876)
suggests Morrigan, Ruby Heart, Marrow and Juggernaut. With Tron γ designated, 1,404 assignments include
one of the four and 54 include two. There are **3,024 starting lineups** where one of these characters
can open the match with this assist available. That is 4 possible point characters × 3 types for the
point character × 42 third characters × 3 types for the third character × 2 reserve orders. Allowing
a single ★ keeps all 3,024 openings. Reserving this call for duos reduces them to zero while keeping
every trio of characters available.

**Controlled test.** Keep Morrigan, Tron and Ruby Heart, their three types, the starting order and the
opponent fixed. Test the following four conditions separately. The last case helps isolate the value
of each assist and the extra value of combining them.

| While Morrigan is on point | What the test measures |
|---|---|
| Neither Tron nor Ruby Heart can assist | Value of the three fighters, tags and supers |
| Only Tron γ | Value of the suspected assist alongside Morrigan |
| Only Ruby Heart | Value of the alternative with the same three fighters |
| Both | Whether the second assist amplifies the effect of the first |

Repeat with a different point character and substitute Psylocke α or Commando β for Tron. Using adjusted
win probabilities, estimate the interaction as P(both) − P(Tron only) − P(Ruby only) + P(neither).
If the advantage is specific to the pair, first test disabling that assist for that point character.
If the result holds across several point characters, test restricting the assist type in all trios.
If the excess advantage appears only when both assists are available, the one-assist limit is sufficient.

### Eight team patterns and their substitutes

These cases start from [SuperCombo's recommended pairings](https://wiki.supercombo.gg/w/Marvel_vs_Capcom_2/Teams#Recommended/High_Synergy_Ratio/Low_tier_Shells).
The symbol ∗ allows any of the three types. The search also covers additional types for Mega Man on
point and for B.B. Hood's pairing when the goal is a Team Hyper Combo (THC). These recommendations
and extensions identify candidates for testing. They provide no estimates of win rates.

| Condition for flagging a lineup | Game plan to verify in a match |
|---|---|
| Gambit α + Morrigan α or β | Convert a hit into a Delayed Hyper Combo (DHC) in either direction and exit safely |
| Thanos α + SonSon γ | Punish an assist call with the bubble, cover or meter |
| B.B. Hood ∗ + Juggernaut ∗ | Measure THC damage on hit and on block even without regular assists |
| Venom α + Sabretooth β | Sustain pressure, land throws and deal chip damage |
| Silver Samurai β + Jin α | Pick up the opponent and convert with meter |
| Mega Man ∗ + Ken α | Control horizontal space with anti-air protection |
| Mega Man ∗ + Silver Samurai β | Keep the opponent out and deny ground approaches |
| Felicia β + Thanos α | Confirm a hit using the bubble |

Of the 333,584 trios with two assists, **2,576** meet at least one condition. Another 63 with a ★ and
504 with an A-tier character have the required fighters and types but lack some or all of the calls.
Classify these separately. Only seven assignments meet two conditions, giving 42 orders to test.

- Three have Mega Man ∗, Silver Samurai β and Ken α. Mega Man can start with both tools available.
- Three have Mega Man ∗, Silver Samurai β and Jin α. Silver Samurai must move from reserve to point
  to cover Mega Man first and then use Jin's assist.
- One has Felicia β, Thanos α and SonSon γ. Thanos plays a different role in each pairing.

**Look for substitutes.** Flag five examples of anti-air coverage, Ken α, Cammy α, SonSon γ, Colossus β
and Ruby Heart α. This sample covers only some of the available anti-airs. Among trios with two assists,
1,210 assignments include at least two flagged types. Of the 7,260 possible orders, only 2,460 start with
two flagged characters in reserve. Mega Man ∗ with Silver Samurai β and one of these five yields 15
assignments and 30 openings with Mega Man on point. Check whether players converge on Ken or Cammy
once the rules restrict ★ assists.

**Historical and engine checks**

- Rogue ∗, Colossus β and Ken α, inspired by [VDO](https://zachd.com/mvc2/majors.html), yield 18 ordered
  type assignments, six with Rogue on point. Test getting in, converting hits, recovering and closing out
  matches with Ken.
- Strider ∗ and Doom β allow three assignments and six orders. Try Doom without rocks, then replace him.
  Also compare two strong point characters such as Iron Man and War Machine with a control pair featuring
  one A-tier fighter.
- B.B. Hood and Juggernaut retain their super IDs across all nine type pairings. Both appear in 8,100
  ordered trios. In 2,700, they occupy the first two slots, a useful condition with two bars of meter
  if both remain available. **1,296** of the 8,100 include an A-tier fighter and allow zero calls.
  The THC remains available. Hulk β adds Gamma Crush, while α and γ change that super. Test order,
  meter cost and chip damage. See [B.B. Hood](../src/s_pl1f.c), [Juggernaut](../src/s_pl29.c),
  [Hulk](../src/s_pl0d.c) and [THC participant selection](../src/pl_com.c).
- Test vertical control, mobility and ranged attacks from Dhalsim, Blackheart, Spiral, Omega Red and
  Anakaris against slow opponents. Repeat with Roll, Dan and Servbot both on point and in reserve.
  Measure how often players actually fight with less popular characters and how often they use them
  only to give a teammate time to recover.

<a id="adjustments"></a>

## Should every character lose their best assist?

**Target specific effects first.** The sources on teams and tournament rules lack a representative
sample of α, β and γ usage by character, skill level, partner and opponent. In particular, the type
suggested by the port in [sel_tail.c](../src/sel_tail.c) is a default. The most popular type, the one
most useful to a given point character and the one with the greatest effect on wins may all differ.

| Experiment on character trios | Type assignments before ordering | Consequence |
|---|---:|---|
| Keep all three types and restrict calls | 561,924 | Isolates the assist while preserving the other properties of the type |
| Remove one type per fighter in all 20,812 trios | 166,496 | Reduces assignments from 27 to 8 per trio, a loss of 70.4% |
| Allow all 22,100 trios without S-tier characters and remove one type per fighter | 176,800 | Restores trios with two or three A-tier fighters while still limiting their types |
| In the 13,244 trios without A-tier characters, remove only the three ★ types | 333,584 of 357,588 | Removes 6.7% of assignments in this subset. Keeps every trio of characters |

In a duo, going from three to two types per fighter reduces assignments from nine to four. These
calculations assume the entire type disappears. **Disabling only the assist call** preserves all
three types and their associated Variable Counters and THCs. A player can deliberately choose a type
without a callable assist. For a simpler selection screen, show types with available assists first and
explain the restricted type during team review.

The code review covered assist, counter and THC entry points for all 56 IDs. Fourteen characters reuse
the same attack ID for two assists. Ten of those also share the startup parameters visible in that
routine. For THCs, 23 characters use one base ID, 21 use two and 12 use three. These are source-level
comparisons. Level, internal state and subsequent behavior also matter.

| Assist types with matching startup | Characters |
|---|---|
| β and γ | [Guile](../src/s_pl02.c), [Morrigan](../src/s_pl03.c), [Psylocke](../src/s_pl08.c), [Roll](../src/s_pl1d.c) |
| α and γ | [Iceman](../src/s_pl09.c), [Hayato](../src/s_pl12.c), [Mega Man](../src/s_pl1c.c), [Charlie](../src/s_pl21.c), [Shuma-Gorath](../src/s_pl2d.c) |
| α and β | [Amingo](../src/s_pl15.c) |

These ten characters appear in **7,260 of 13,244** trios without A-tier characters, the difference
between C(44,3) and C(34,3). Repetition alone says nothing about which assist is strongest. In the
other four cases, Hulk, Spiral, Colossus and Servbot, the parameters differ even when the internal
name matches.

- **Mega Man** starts the same level 2 Buster with α and γ. Removing either type would leave the other
  available for that strategy. On defense, one type brings in Buster and the other a rising attack.
- **Psylocke** would have two types with the same Psy-Blast assist if she lost α. Her β and γ types
  retain different Variable Counters and THCs. Switching from α to β in a test changes multiple factors.
- **Hulk** uses the same charge ID with different settings for β and γ. The super also changes.
  For **B.B. Hood and Juggernaut**, removing one type each leaves their THC combination intact.

To identify a dominant assist, compare **the same pairing and the same type** with the call enabled
and disabled. Then let players choose a different type and check whether the advantage transfers.
Record usage per opportunity, hit conversions, damage, defense and punishment taken. Separate the
benefit the point character gets from the assist from the strength of the partner when that partner
takes point.

## Should health, defense or damage change?

**Keep the original values for the first playtest.** Explain the distinction to the community.
Players see team restrictions before the match starts. A change in damage can alter which sequences
kill or how much chip damage a player takes even when they execute a familiar sequence correctly.

- **Damage dealt per character.** This changes attacks, punishes, chip damage and KO routes against many
  opponents, even if the problem involves only one teammate. Increasing damage still leaves a solo fighter
  without cover for approaching or a way to recover red health. Avoid adding a new table of 56 values.
- **Individual maximum health.** The port starts at 144 and uses that value for recovery, training and
  the HUD. Damage reduction changes at 36 and 19 health. At 144, the first threshold represents 25%.
  At 149, it represents 24.2%. Keeping the thresholds fixed and rescaling them produce different outcomes.
  Fixed healing from [Jill](../src/s_pl11.c) and [SonSon](../src/s_pl14.c) and the activation condition
  for [Jin](../src/s_pl37.c) also change in relative importance. Check the [HUD](../src/gauge.c),
  [PERFECT and timeout logic](../src/vs_sys.c) and recovery.
- **Damage taken by starting team size.** This is the first numerical alternative to investigate if
  different fighters on teams of the same size share a persistent disadvantage. Test an explicit, fixed
  multiplier in an environment isolated from Original and JWong. Keep it constant after a teammate falls.
  Change one of health or damage at a time. If only Cable struggles and the other S-tier fighters do well,
  a shared multiplier for all four would address the wrong problem.

### Sensitivity to rounding

A desk calculation used all 56 actual coefficients from [chrdef.c](../src/chrdef.c) and the neutral
path through [dm_calc and guard_ef_set](../src/pl_dmg.c). Each hit is independent, with no combos,
CPU effects, armor, recovery, THCs, individual modifiers or bonuses. Recalculate protection using
health immediately before each hit. Test an incoming damage multiplier of 31/32 and five extra health
points separately. The examples measure sensitivity. **Neither change is proposed for release.**

To reproduce the calculation, start at 144 or 149 health. Multiply base damage × coefficient / 32 ×
protection × multiplier. Protection is 1 above 36 health, 24/32 from 20 through 36, and 20/32 at 19 or
less. Apply a multiplier of 1 or 31/32 before truncation. Round down to a minimum of 1. Subtract the
result and repeat until health runs out. Keep the absolute thresholds in the 149 health test. For
ordinary chip damage where applicable, divide integer damage by eight, truncate and enforce a minimum of 1.

| Repeated base hit | Cable at 144 | Cable at 144 with 31/32 | Cable at 149 | Fighters out of 56 whose hit count changes with 31/32 | Fighters out of 56 whose hit count changes at 149 |
|---|---:|---:|---:|---:|---:|
| 4 | 42 | 54 | 43 | 25 | 56 |
| 8 | 20 | 24 | 21 | 39 | 30 |
| 12 | 14 | 15 | 14 | 34 | 0 |
| 16 | 10 | 11 | 10 | 39 | 4 |
| 24 | 7 | 7 | 7 | 1 | 0 |
| 32 | 5 | 5 | 5 | 5 | 1 |

Reducing the multiplier by 3.125% turns 8 damage into 7 at full health with neutral defense. Against
Cable, the number of isolated 8-damage hits needed for a KO rises by 20%. Against Storm, it stays at
20. For a hit that deals chip damage, reducing 16 damage to 15 can drop the chip from 2 to 1.
A small adjustment to the table can have a large effect or none at all depending on the hit and
the target's defense. These examples cover isolated hits only. They provide no observed win rates
or results for real combos.

<a id="tests"></a>

## How to tell whether the proposal works

### Test matrix

| Question | Change one thing at a time | Decision if the issue holds up |
|---|---|---|
| Do players always prefer a trio without assists over a duo? | Try Iron Man and Ryu with assists, then without, then add Venom without assists. Repeat with a durable third fighter, a mobile one and one with a strong THC | If the third fighter more than compensates for nearly every A-tier character, require duos for A-tier picks again. If only one combination causes the issue, address it separately |
| Is a single ★ assist still too strong? | Run the Morrigan test matrix and repeat with Rogue, Marrow and other archetypes. Compare both alternative types as well | If that call alone is enough, reserve it for duos. The trio keeps its fighters and can pick another type or retain the counter and THC with the call disabled |
| Do two A-tier characters dominate even as a duo? | Compare Strider and Doom β with their other types, Iron Man and War Machine, and Cyclops and Blackheart. Test against an A-tier character paired with a ★ or with a regular partner | First try disabling the decisive call. Test a limit of one A-tier fighter only if the effect is widespread. Removing all A+A pairings would eliminate 28 pairs and 252 assignments |
| Can a team dominate with supers despite the assist restrictions? | Test B.B. Hood and Juggernaut with Hulk, Blackheart or Iron Man. Repeat with one and two bars and vary the order | If the THC causes the problem, restricting assists will have no effect. Identify the responsible lineup |
| Can players replace ★ assists without losing anything? | Repeat with Ken, Cammy, Colossus, SonSon or Ruby Heart. Compare cover, conversions and punishment | Expand the ★ list only when a demonstrable advantage recurs. Avoid restrictions based on popularity |
| Can S-tier fighters compete? | Test each solo fighter against every team size and playstyle with the same timer. Separate KOs from health-percentage decisions | If one fighter consistently loses, revisit the solo requirement first. If that requirement stays and the problem affects the entire team size, evaluate the isolated numerical experiment |
| Can players build the teams they want? | Ask for their preferred teams and types before showing the restrictions | Measure how many players keep their characters, assists and order. Record selection time, mistakes, blocked calls and preferences after playing |

**Proposed sample.** Include 1×1, 1×2, 1×3, 2×2, 2×3 and 3×3. Cover pressure, zoning, anti-air,
chip damage, recovery, meter use and evasion. Include a range of skill levels, character specialists
and pairs of players who know how to play both teams. Allow practice time with each lineup and randomize
the order of the rulesets. For each matchup, use a four-game block that varies both who plays each team
and which side of the screen they start on. For priority cases, test both duo orders and all six trio
orders separately. Measure free selection as well, since strong teams can be hard to play.

**Pilot and confirmation.** Start with ten blocks per comparison and skill level to uncover large
imbalances and selection errors. Forty games cannot establish balance. For reference, around 385
independent games near a 50% win rate give a margin of roughly five percentage points at 95% confidence.
Reusing players and sessions reduces the effective sample size. Estimate variation by player pair and
session, then recalculate the sample size. Reserve new players and sessions for validating any issues
found during the pilot.

**Minimum data to record.** Track ruleset and version, pseudonymous player IDs and familiarity, side,
team, assist types, designated assist, entry order, each fighter's time on point, opponent and duration.
Record assist attempts and hits, hits and damage following a call, punishment taken by reserves, assist
KOs, recovery, DHCs, THCs, snapbacks, timeouts, remaining health and results. Count draws separately.
Keep CPU and human matches separate and split results by ruleset. Collect these data during agreed
playtests without changing the player's profile.

**Analysis.** Compare differences within each block. Use a logistic model with effects for player,
side and session, strength on point, value in reserve, team size, order and opponent. For each call,
record the direction of the pairing as “point character receiving help ← teammate and assist type.”
Test three-way interactions when the evidence recurs. Regularize estimates for rare cases, cluster
uncertainty by player pair and validate with new players. Actual assist use depends on who is ahead.
The main causal comparison uses permissions assigned before play. Publish unfavorable matchups and
pick rates as well. A 50% average can hide nearly unwinnable matchups.

**Working criterion, pending validation.** Aim for adjusted results by team size near 45–55% against
the same mix of opponents. Review specific matchups that repeatedly exceed a 60–40 split with a
95% interval excluding 50%. Correct for multiple comparisons and require independent replication
before adding a restriction. Leave cases open when the sample is too small. Among rulesets with
comparable balance, prefer the one that preserves more of the teams players want and takes less
explanation. Avoid hidden adjustments based on the opponent. In Versus, a rematch with teams swapped
could help assess the combined result.

### Systems to keep separate during implementation

- Assist requests pass through `pl_assist_ck` and `partner_ck` in [pl_com.c](../src/pl_com.c).
  After a KO, a request can target the other partner. Check the actual recipient before scheduling
  the assist. A restriction on a living teammate must never redirect the call to a different teammate.
  Apply the same check to CPU and human players. Avoid a global switch that would affect the opponent.
- Preserve the meaning of shared commands. Tags, Variable Counters and THCs have independent paths.
  DHCs depend on the sequence of supers. See [pl_act.c](../src/pl_act.c), [pl_team.c](../src/pl_team.c)
  and [Team Systems](https://wiki.supercombo.gg/w/Marvel_vs_Capcom_2/System#Team_Systems).
  [start_demo.c](../src/start_demo.c) allows teams to reorder before a fight. Assist permission must
  follow the character ID and type through reordering, snapbacks, training, rematches and future
  rollback state restoration.
- With no assist menu for solo S-tier characters, use the defaults suggested in [sel_tail.c](../src/sel_tail.c).
  Sentinel, Storm and Cable use α, and Magneto uses β. Review the THC shortcut with a single participant,
  especially for Storm and Magneto, whose super changes with the selected type. Keep manual inputs for
  individual moves available.
- [Jin's](../src/s_pl37.c) automatic activation at 50 health or less requires two KOs on his own team
  and other conditions. To preserve its purpose in a duo, interpret that requirement as “last fighter
  standing.” Also check the states that change moves for [Rogue](../src/s_pl0a.c),
  [Silver Samurai](../src/s_pl2f.c) and [Servbot](../src/s_pl3a.c). Verify each effect and the input
  that actually triggers it.

These research notes and criteria describe a future playtest. The engine remains unchanged, and no
Ultimate matches have been played.
