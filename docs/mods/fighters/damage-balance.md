# Damage balance for the four CvS2 fighters

The benchmark gives each of the 51 comparison fighters equal weight. Abyss's three forms are outside the 56-fighter roster. The comparison sample excludes Zangief, Hulk, Juggernaut and Colossus for averaging at least 10 base damage on normals, and Sentinel for averaging at least 18 on specials. The normal column uses positive damage values from the 18 standing, crouching and jumping attack IDs. Empty rows keep their ID and contribute no sample. The other columns average the positive rows with the corresponding special or hyper flag, including fillers and alternate hit strengths where the engine defines them. An attack row can be used repeatedly, so use the fight totals below to judge multi-hit moves.

| Fighter | Normals | Specials | Hypers | Base cr.LK + cr.HP |
| --- | ---: | ---: | ---: | ---: |
| Native sample | 7.51 | 10.18 | 7.73 | |
| Hayato | 7.83 | 10.47 | 12.86 | 4 + 13 |
| Cammy | 7.56 | 13.45 | 6.15 | 3 + 12 |
| Chun-Li | 6.71 | 9.00 | 10.80 | 3 + 12 |
| Spider-Man | 7.00 | 12.52 | 10.27 | 3 + 12 |
| Kyosuke | 7.28 → 7.89 | 9.45 → 9.22 | 7.17 → 6.96 | 3 + 24 → 3 + 13 |
| Vega | 8.17 → 7.61 | 11.65 → 10.15 | 16.48 → 12.73 | 3 + 24 → 3 + 14 |
| Vega without claw | 7.28 → 6.83 | 11.10 → 9.65 | 15.43 → 12.18 | 3 + 19 → 3 + 11 |
| Yun | 7.33 → 6.72 | 15.40 → 12.00 | 9.66 → 10.20 | 2 + 24 → 3 + 12 |
| Maki | 8.67 → 7.78 | 12.08 → 10.46 | 15.51 → 13.10 | 3 + 24 → 3 + 14 |

### Choosing comparable fighters

Body height uses the first size entry in dots. Walk uses the forward speed from the movement table, before the engine converts it to world units. Weight 3 is common to all four additions and the references below. These figures come from `src/chrdef.c`, `src/chrmove.c` and the four fighter profiles.

| Addition | Height / walk | Reference | Height / walk | Reason |
| --- | ---: | --- | ---: | --- |
| Kyosuke | 98 / 1152 | Hayato, Ken | 104 / 640, 96 / 1024 | Hayato sets the damage target for a strong launcher. Ken is closer in speed and stature. |
| Vega | 98 / 1056 | Jill, Strider Hiryu | 96 / 1024, 96 / 896 | Jill has similar ground movement. Strider gives a comparison for fast weapon attacks. |
| Yun | 94 / 992 | Spider-Man | 96 / 1024 | A mobile fighter with quick strings, a light opener and a multi-hit payoff. |
| Maki | 100 / 896 | Psylocke, Strider Hiryu | 104 / 896, 96 / 896 | Both match her walking speed and bracket her height, with similar close attacks. |

Kyosuke's launcher matches Hayato's and the low starter costs one point less. His light, medium and heavy air normals deal 4, 7 and 12 base damage. Splitting the air Genei finisher from the ground version gives it its own attack row. This changes the special average while keeping both kicks' damage intact. Vega's longer reach, claw and mask still affect his effective damage. When Yun catches a rival already in a combo, Hiten uses 18/32 of the attack rate for the paired sequence. The dive adds 20 damage after the launcher and four air normals, down from 43. A standalone dive still deals 71. Maki's lighter air normals rein in the seven-hit string while her heavier grapples reward spending meter.

### Life lost in combat

The original values come from internal.6 (`73b8bc7`). The fight totals start against full-health Ruby Heart (144 HP), with default damage and no handicap or prior hit scaling. The practice sequences leave meter payment, contact, defenses and scaling to the game.

* Of the 51 comparison fighters, 22 connected both cr.LK and cr.HP in sequence and lifted the defender by at least 300 game units. The mean was 16.68 damage, the median 17 and the range 15–19. Each fighter walked forward first and attacked on frames 52 and 62.
* In the same matchup, close-range 236PP, 236KK and 214PP produced 88 damaging one-bar sequences for 48 original fighters. Averaging the successful attempts within each fighter, then averaging those results, gave 43.38 damage. These inputs include partial hits and miss other commands. This sample measures common routes in one setup, so a fast, easy-to-chain hyper can sit below the mean.

| Fighter | Move | Bars | Damage before → after |
| --- | --- | ---: | ---: |
| Hayato | cr.LK → launcher | 0 | 17 → 17 |
| Kyosuke | cr.LK → launcher | 0 | 27 → 16 |
| Kyosuke | Lightning Upper / Genei Kick | 0 | 8 / 19 → 8 / 19 |
| Kyosuke | Super Cross Cutter / Super Lightning Upper / Double Genei | 1 | 27 / 45 / 56 → 33 / 38 / 45 |
| Kyosuke | Final Symphony, 13 contacts | 3 | 66 → 66 |
| Kyosuke | HP → Final Symphony, 14 hits | 3 | 75 |
| Vega | cr.LK → launcher, with claw and mask | 0 | 24 → 15 |
| Vega | Rolling Crystal Flash LP / Scarlet Terror HK / Sky High Claw | 0 | 18 / 11 / 15 → 16 / 9 / 13 |
| Vega | Bloody High Claw / Scarlet Mirage / Rolling Izuna Drop | 1 | 95 / 45 / 63 → 44 / 36 / 47 |
| Vega | Launcher → LP LK MP MK → HP | 0 | 41 |
| Vega | Air Izuna Drop from a jump, both fighters airborne | 1 | 33 |
| Vega | Launcher → LP LK MP MK → Air Izuna Drop | 1 | 63 |
| Yun | Launcher → LP LK MP MK → Hiten | 3 | 76 → 53 |
| Yun | cr.LK → launcher | 0 | 26 → 15 |
| Yun | Dash punch HP / palm / shoulder HP / upkicks HK | 0 | 17 / 23 / 14 / 18 → 13 / 17 / 11 / 14 |
| Yun | Rengeki, eight hits, its only version since internal.15 | 1 | 33 |
| Yun | Mahhaken | 1 | 28 → 36 |
| Yun | Mahhaken | 2 | 42 → 53 |
| Yun | Mahhaken / You Hou / Hiten | 3 | 49 / 69 / 71 → 62 / 69 / 71 |
| Maki | cr.LK → launcher | 0 | 27 → 17 |
| Maki | HP throw on the ground or in the air | 0 | 32 → 18 |
| Maki | Tengu Daoshi HP from a jump | 0 | 37 |
| Maki | Launcher → LP LK MP MK → Tengu Daoshi HP | 0 | 54 → 49 |
| Maki | cr.LK → launcher → LP LK MP MK → Tengu Daoshi HP | 0 | 52 → 48 |
| Maki | Hayagake HK → HK at the wall → cr.LK → launcher | 0 | 35 |
| Maki | Same corner setup → jump forward → LP LK MP MK → Tengu Daoshi HP | 0 | 55 |
| Maki | Genko HP / Reppu | 0 | 18 / 17 → 15 / 14 |
| Maki | Ajisai / Tesshin / Rakuyo | 1 | 38 / 38 / 51 → 34 / 35 / 39 |
| Maki | Ajisai / Tesshin / Rakuyo | 2 | 52 / 63 / 73 → 46 / 55 / 56 |
| Maki | Ajisai / Tesshin / Rakuyo | 3 | 87 / 107 / 100 → 67 / 82 / 76 |

The full `cr.LK → cr.HP → jump LP, LK, MP, MK, HP` sequence deals 38–44 damage
among the eight native fighters that completed all seven hits in the fixture.
Guile, Strider, Psylocke, Jill, Ruby Heart, Akuma, Cammy and Ken averaged 41.75.
Kyosuke moves from 40 to 43, Vega from 50 to 41, Yun from 53 to 42 and Maki from
59 to 44. Kyosuke's route through four air normals into Genei Kick goes from
44 to 42.

The ground punch throw moved from 40 to 34 damage for Kyosuke, 33 to 29 for Vega
and 35 to 29 for Yun in the same matchup. Maki's throw went from 38 to 32 in
internal.7 and to 18 in internal.11.

### Maki's throws against Ruby Heart

A separate check used the same 51 original fighters as the table above. Both
points started 88 world units apart. The attacker walked in for 35 ticks and
pressed forward + HP at tick 38. For the air version both jumped on tick 40
and the attacker pressed forward + HP at tick 54. Each run started with full
life. A throw counted only if the attacker entered the throw action and the
opponent entered the held action. For example, Anakaris and Cable attacked
without throwing in the ground trial.

| Normal throw | Successful throws | Mean | Median | Exactly 16 damage |
| --- | ---: | ---: | ---: | ---: |
| Ground HP | 49 | 15.31 | 16 | 39 |
| Air HP | 40 | 15.88 | 16 | 33 |

Maki deals 18 in each case, down from twice the median. Rogue also takes 18
with her ground HP throw. In this trial 13 of the 16 original women deal 16
on the ground. In the air, Cammy takes 18 and Sakura takes 23.

Maki's low starter and launcher deal 17, matching Jill, Ruby Heart, Sakura
and Storm. Rogue and Tron Bonne deal 19. Among the original women who landed
the same seven-hit string, Jill and Ruby Heart took 44 and Psylocke and Cammy
took 38. Maki also takes 44. Replacing the last punch with Tengu rewards the
harder input with four extra points. The damage regression
test plays both throws with Jill and Maki. The normal air throw uses the same
release with heavy punch and heavy kick. The grounded knee hold and Tengu
Daoshi use separate attacks.

To reproduce the table averages, build the fighter converter and pass the prepared fighter directory. Use `--all-native` for each original fighter and `--check` for the tuned budget. Run the effective damage scenario with an unstripped Linux build and the prepared data directory to check the fight totals.

```sh
cc -O2 -shared -fPIC -Iports/port/include ports/port/sdl/fighter_pack.c -o /tmp/fighter-pack.so
python3 ports/tests/scenarios/fighter_damage_tables.py /tmp/fighter-pack.so DATA/fighters --all-native --check
python3 ports/tests/scenarios/linux_fighter_damage.py GAME DATA
```
