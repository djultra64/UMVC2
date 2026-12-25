# Ultimate Marvel vs. Capcom 2

Local modes, customization and archived rule experiments

**[Release specification](SPEC.md) · Gameplay details · December 19, 2026**

This document supplies navigation, rule tables and engine references. See the
[local implementation checklist](SPEC.md#delivery) and [Online Mode follow-up](SPEC.md#later)
for delivery order and acceptance criteria.

[Art direction and title](VISUAL_DESIGN.md) · [Menu](#menu) · [Online Mode](#online) ·
[JWong](#jwong) · [Ultimate](#ultimate) · [Ultimate rebalance guide](ULTIMATE_REBALANCE.md) ·
[Archived balance study](ULTIMATE_BALANCE.md) · [Assist, damage and health options](ULTIMATE_BALANCE.md#adjustments) ·
[Character select](#selection) · [Saving](#saving) · [Tests](#tests) · [All 56 fighters](#roster) ·
[Color Edit and mods](COLOR_EDIT_AND_MODS.md) · [Customize Music](COLOR_EDIT_AND_MODS.md#music)

## Scope

- **Language.** Use English only for all game UI, prompts, help, errors, mockups and player documentation.
- **Single Player** is one page with three entries: **MVC2 Original**, **Ultimate** and **Secret Factor**. It houses the
  shop, collection and point balance. Versus and Training have the same page without Secret Factor.
- **MVC2 Original** and **Ultimate** are playable in Arcade, Versus and Training.
  Original is the default. Ultimate shows a smaller wordmark below the clock during rebalanced fights.
  JWong and the variable-size prototype remain archived.
- **Arcade and local Versus** award [shop points](#saving) in either ruleset after each fight.
- **Memory Card** is off the main menu. The game saves persistent changes automatically.
- **Color Edit** in **Option Mode** lets players edit the six match colors as they unlock them.
  [Music → Customize Music](COLOR_EDIT_AND_MODS.md#music) shows how to replace the title, menu,
  character select, results, high scores, credits and 31 stage tracks on Windows and Linux. Linux displays the full 16:9 canvas.
- **Visual identity.** The [3D ULTIMATE lettering](VISUAL_DESIGN.md#brand) appears above MARVEL on
  the title screen and the small menu logo. The embossed wallpaper stays unchanged.
- **Online Mode** is a near-term priority. Build **Quick Match** first so a small community can find
  opponents in one shared queue. **Player Match** lets friends connect privately with one room code.
  Both modes are unranked. Keep the existing direct connection available throughout development.

<a id="menu"></a>

## 1. Menu layout and navigation

Keep the curved layout and motion of the original menu. The local menu has two centered rows of four.
Online Mode sits between Versus and Training. Until Quick Match exists it opens the network page: host, join, LAN, mode and delay.

```text
    SINGLE PLAYER     VERSUS MODE       ONLINE MODE         TRAINING MODE
    SCORE ATTACK      SCORE RANKING     OPTION MODE         EXIT GAME
```

| Entry | Navigation |
|---|---|
| Single Player | MVC2 Original or Ultimate → team selection · Secret Factor → shop and collection |
| Versus Mode | MVC2 Original or Ultimate → stage and team selection |
| Training Mode | MVC2 Original or Ultimate → player and training dummy selection |
| Online Mode | Quick Match (default) or Player Match |
| Score Attack | Start immediately under the current scoring rules |
| Score Ranking | Open the existing records directly |
| Option Mode | Game Option, Controls, Video, Music and Color Edit |
| Exit Game | Ask before closing, with No selected |

```text
SINGLE PLAYER     MVC2 ORIGINAL     ULTIMATE     SECRET FACTOR      and the point balance in the corner
VERSUS MODE       MVC2 ORIGINAL     ULTIMATE
TRAINING MODE     MVC2 ORIGINAL     ULTIMATE
```

The three pages share the main menu's ovals, cursor and texts. MVC2 Original is first. The center oval describes the
highlighted entry. Left and right (or up and down) go around the entries. In Single Player, display the balance again after a game or a purchase.

- Left and right wrap within the current row. Up and down move to the nearest entry in the other row.
  Break ties to the left. Reversing direction immediately returns to the previous entry.
  Local Versus requires two controllers. Online Mode needs only one local player.
- Back moves up one level and restores the previous selection. Leaving Secret Factor returns to Single Player.
  After the usual results sequence, return to the mode that started the game.
- The **mode** controls progression, CPU opponents, practice and results. The **rule set** controls team
  composition and combat balance. Choose it once for both sides and keep it for rematches and continues. Clear the session rule
  on exit so the next mode, attract demos and records remain unaffected.

<a id="online"></a>

### Online Mode

Show exactly two choices. Highlight **Quick Match** on entry. One confirmation starts a search with the
default rules. Players can join without creating an account.

```text
ONLINE MODE
├─ QUICK MATCH     Find an available opponent
└─ PLAYER MATCH    Create a room or join with a code
```

#### Quick Match · Matchmaking by availability

1. **Search.** Search using Original. Show elapsed time and **Cancel** while waiting. A player alone
   in the queue stays available until they cancel or disconnect.
2. **Pair.** Keep one queue across regions and supported platforms. Consider only players actively
   searching. Scan in order of arrival and pair the first two compatible players immediately. Skip
   incompatible entries without losing their place. Require matching builds, game data and at least one
   shared rule set. Use ping only to break ties when available. Never wait for a closer rival or filter by skill.
3. **Agree on rules.** Show Original on both screens before character select and keep the same rules
   for rematches. The alternative rule sets and preferences remain archived.
4. **Connect.** Reserve both players together so neither can be paired twice. If one leaves during
   connection, resume the other's search with their original wait time. Cancel removes the search
   immediately. Expire disconnected clients when their periodic check-ins stop.
5. **Play again.** A rematch requires both players. Offer **Search Again** and **Back** even if the
   other player leaves. A disconnect carries no penalty.

#### Player Match

- **Create Room** uses Original and displays a short, temporary code such as
  `K7X92F` with a **Copy Code** action. Keep private rooms out of Quick Match.
- **Join Room** accepts the code by controller, keyboard or paste. Show the host's rules before the
  guest accepts. Close the code once the guest joins or the host leaves. Explain expired or invalid
  codes and let the guest retry without leaving the page.

#### Connection and data

Use a small service to coordinate active searches, room codes and connection setup. Try direct play
first and automatically use the [relay](../ports/NETPLAY.md#finding-each-other) if needed. Friends
only exchange one code. If the service is offline, offer **Retry** and **Back**. Keep LAN, legacy codes,
IP connections and network settings in [Online Mode](../ports/port/dist/PLAYING.md#netplay).

Route `HOME_NETWORK` to the new menu. It currently opens Arcade. Reuse GekkoNet with rollback and
automatic input delay by default. Once both peers agree on the build, game data, rules and rule table,
go straight to character select. Include drafts, team order, active roster, assist permissions and automatic
picks in the [rollback state](../ports/NETPLAY.md#rollback-and-delay-based). Keep desync detection active.

The service never receives, validates or stores match results. Keep wins and losses within the session.
Online play has no persistent rating, leaderboard or match history and leaves local saves, shop points
and Score Ranking unchanged. Apply the [controller and prompt rules](#confirmation) to all online actions.

## 2. Archived rule experiments

[SuperCombo's Ratios page](https://wiki.supercombo.gg/w/Marvel_vs_Capcom_2/Ratios) describes several systems.
A point limit breaks up some dominant teams but still lets a strong character buy protection from an inexpensive
assist. It also rules out some Low Tier trios whose strength depends on how the members work together.

| Example team | JWong 2022 | Proposed Ultimate rules | What the example shows |
|---|---|---|---|
| Sentinel + Captain America + Roll | 5 + 2 + 0 = 7, legal | Sentinel alone | A dominant character can afford a cheap anti-air assist in JWong |
| Rogue + Colossus + Ken | 3 + 3 + 3 = 9, over budget | C + C + D, legal | Ultimate brings back VDO's classic team |
| Spider-Man + Hulk + Hayato | 3 + 3 + 1 = 7, legal | C + D + D, legal | A competitive lineup remains available in both modes |
| Iron Man + Ryu + Venom | 5 + 1 + 1 = 7, legal | Duo with assists or trio without calls | A fighter who costs 5 in JWong can have teammates in Ultimate |

See [Teams](https://wiki.supercombo.gg/w/Marvel_vs_Capcom_2/Teams#Top_Low_Tier_Teams) and
[Notable Assist Types](https://wiki.supercombo.gg/w/Marvel_vs_Capcom_2/Tiers#Notable_Assist_Types) for team
and assist references. These examples compare team legality. Match performance still needs playtesting.

### Lessons from Low Tier rules

[SuperCombo's Low Tier tournament rules](https://wiki.supercombo.gg/w/Marvel_vs_Capcom_2/Tiers#Low_Tier_Tournament_Rule_sets)
show several ways to restrict both point characters and assists.

| Reference | Relevant restrictions | Application to Ultimate |
|---|---|---|
| SRK Low Tier League | Bans the four dominant fighters, eight high-tier fighters and Tron Bonne's projectile assist | Keep the four solo fighters and limit assists on teams with an A-tier fighter |
| Romneto | Also restricts Omega Red, Captain Commando's anti-air assist and several glitches | Monitor Omega Red in trios and record the assist type selected |
| [Fight Kingdom 2025](https://matcherino.com/tournaments/147661) | Bans the same twelve fighters as SRK, the Commando and Psylocke anti-air assists and Tron's projectile assist. Also restricts glitches such as Juggernaut's | Mark these three assist types with ★ and let players weigh an extra teammate against assist access |

Keep all three assist types available for every teammate. Track the selected type separately from permission
to call that fighter. Tournament glitch rules provide context only. The first trial changes team formation and
assist permissions. Preserve moves, damage, individual health, speed, defense, recovery and meter gain.
The [alternatives study](ULTIMATE_BALANCE.md#adjustments) separately examines removing one assist type
per character and changing health or damage.

<a id="jwong"></a>

## 3. JWong Ratio List (2022)

Use [SuperCombo's 2022 list](https://wiki.supercombo.gg/w/Marvel_vs_Capcom_2/Ratios#JWong%27s_2022_Ratio_List)
and [Justin Wong and Chris Matrix's explanation](https://www.youtube.com/watch?v=CmYbCnYFN4Q).
[Bankbank's 2022 mod](https://www.youtube.com/watch?v=XlFKqJcItAE) illustrates how to enforce the cap
during character select. This document defines the proposed interface and team editing workflow.
The mod has not been tested for this study.

- Each side starts with **7 points** and must pick **three fighters**. Spending fewer than seven points is legal.
  Each fighter costs 0 to 5 points. Assist type, order and color are free.
- Store the 2022 list locally and keep it fixed across launches. In 2021 only Roll cost zero.
  In 2022 **Chun-Li, Dan, Roll and Servbot** all cost zero. Exclude the negative costs introduced in 2024.
  All four free fighters are locked on a [new profile](../src/sys_task.c). Lending them from the first
  Ratio game lets players finish a trio after spending all seven points on two fighters. Doctor Doom costs
  4 and Iron Man costs 5. See the [full roster](#roster).
- Always calculate and display each side's remaining points from its current picks. Picking Sentinel leaves 2.
  Highlighting Ken shows that the player needs 1 more point. Picking Captain America leaves 0, with all four
  free fighters still available. Picking any of them completes the team.
- Reset points each time a player builds a team. Unused points and borrowed fighters never transfer to Secret Factor.

<a id="ultimate"></a>

## 4. Ultimate Mode

The menu describes Ultimate as **Rebalanced Gameplay and New Characters**.
The [rebalance guide](ULTIMATE_REBALANCE.md) covers the 56 base fighters. Imported, unlocked
[additional fighters](mods/fighters/README.md) join the roster in local Ultimate. Both sides pick three
distinct fighters with free assist choices. Each team starts with one bar and 144 life per fighter.
Both living reserves may assist. The badge below the clock identifies Ultimate and follows the health bars:
it shows, dims and hides with them, and whatever passes over them covers it too. An Arcade run does not repeat a stage until all have been played. All three
Abyss forms use Original for the entire match. See [test coverage](ULTIMATE_TESTING.md).

**Archived trial.** The rest of this section records the earlier experiment.
Decide team size and assist permissions separately. Show players what they would give up
by adding a third fighter **before** they confirm. The trial preserves 20,812 of the 22,100 possible trios
among the 52 fighters who can have teammates. This measures freedom of choice. The [balance study](ULTIMATE_BALANCE.md)
covers alternatives, historical data, exhaustive counts, risks and outstanding match tests.

<a id="selection-rule"></a>

### Team selection rules

- **S** includes Sentinel, Storm, Cable and Magneto. Each fights alone.
- **A** includes Blackheart, Cyclops, Dhalsim, Doctor Doom, Iron Man, Spiral, Strider and War Machine.
- **★** marks only **Psylocke α** and **Captain Commando β** for their anti-air assists and **Tron Bonne γ**
  for her projectile assist. Treat their other types like those of C, D, F and Roll.
  B in the [reference table](#roster) identifies these three specialists.
- [Joo's tier list](https://wiki.supercombo.gg/w/Marvel_vs_Capcom_2/Tiers#Joo%27s_Tier_List)
  and [Fight Kingdom](https://matcherino.com/tournaments/147661) inform the groups.
  Ultimate introduces its own team size and assist rules below.

Apply the first matching row. A **call** is a normal assist where a teammate enters briefly, then leaves.
Eligible teammates may assist as often as the normal combat rules allow.

| Composition | Allowed team size | Normal assist calls |
|---|---|---|
| One S | Solo only | None |
| Two A fighters | Duo only | The reserve fighter |
| One A, with or without ★ | Duo or trio | Both fighters can assist in a duo. No calls in a trio |
| No A and at least one ★ | Duo or trio | Both fighters can assist in a duo. Only one designated ★ fighter can assist in a trio |
| No S, A or ★ | Trio only | Both reserve fighters |

In a trio with multiple ★ fighters and no A, the player chooses **which** ★ fighter may assist.
If only one qualifies, assign that fighter automatically. Permission belongs to the designated fighter.
While that fighter is on point or after a KO, nobody else takes over the assist role. A trio with an A
always has zero calls. The chosen assist types still determine the applicable counter and simultaneous
super. Keep the normal meter and availability requirements.

### What the player sees

| Current picks | Highlight or pick | Preview |
|---|---|---|
| Empty | Storm | “Solo · No assists.” Skip assist selection and go to review |
| Ryu | Storm | “Storm fights solo.” Keep Ryu selected |
| Iron Man + Ryu | Venom | “Ready · Duo with assists” or “Add without assists.” The trio retains tags and supers |
| Ryu + Venom | Iron Man | Allow the same trio under the same conditions when the A fighter joins last |
| Strider + Doctor Doom | Any third fighter | “Two A fighters · Team limit 2” |
| Ryu + Ken | Psylocke | With α, only Psylocke may assist. With β or γ, both reserves can assist |
| Psylocke α + Commando β | Tron γ | Designate one of the three ★ fighters. Allow Undo or a change of assist type |
| Rogue + Colossus β | Ken α | “Trio · Two assists.” VDO's classic team remains available |

**Validation.** Evaluate the complete set of character and assist type pairs, including the point fighter.
All pick orders must allow the same final teams. A legal duo may still accept a third fighter. Show
**Ready · Duo** beside the optional third slot. Only lock a duo automatically after the second pick if both
fighters are A. Highlighting a different fighter must leave the current picks intact.

Before confirming a change that removes assist access, name each fighter who will lose it. After Undo,
recompute the rules for the remaining draft and clear any invalid designation. If the only ★ on a duo
without an A changes to a regular assist type, require a third fighter. Resolve outstanding designations
before the match starts. Changing the starting order preserves every permission.

### During the match

- Track each side's participants separately. Allow every matchup, including 1 vs. 3.
  Empty slots have no health, collisions, meters, portraits, assists, turns, statistics or appearances.
- **Solo.** Disable assist calls, tags, defensive switches and chained supers with teammates. Preserve
  individual moves and the ability to snap back an opponent. Against a lone opponent use the existing
  last-survivor reaction without looking for a replacement.
- **Duo.** Show only Assist 1 for the living teammate. The second call stays inactive. Tags, counters,
  team supers and DHCs can involve only available fighters. After a KO the remaining fighter follows
  last-survivor rules. A snapback against a duo has only one possible living replacement.
- **Trio.** Show assist eligibility next to each portrait. Identify a sole eligible assist by fighter.
  Keep each command mapped to its own reserve. A blocked input must never call the other reserve.
  Team composition restrictions last the whole match, even after the A or ★ fighter is knocked out.
- **Independent actions.** Restrictions apply only to normal assist calls. Tags, snapbacks, Variable Counters,
  DHCs (chained supers) and THCs (simultaneous supers) remain available when the engine and actual participants
  permit them. Preserve recovery, existing order and availability rules. Never represent empty slots with KO'd fighters.
- **KO.** A side loses when its last actual fighter falls. Use the usual draw rule if both sides run out
  simultaneously. Award PERFECT only when the winning team's final health equals its total starting health.
- **Proposed Ultimate timeout rule.** Compare each team's remaining health as a fraction of its starting total,
  counting defeated fighters as zero. A solo fighter with 72 of 144 ties a trio with 216 of 432.
  Cross-multiply to avoid rounding. Absolute health totals give the larger team an advantage from the start.
  During testing, check whether percentages reward evasive play by Storm or Sentinel too heavily.
  Keep Abyss's special behavior and the Original and JWong timeout rules.

<a id="selection"></a>

## 5. Character select

Ultimate uses the game's own character select, the same code as Original: globe, cursors, color buttons,
assist boards, doors, timer and the order of every step. Only one rule differs: a side cannot repeat a fighter, so
its cursor skips the ones it already has. There are no points, stars or designated assists in Ultimate.

In every mode, holding only Left or Right for 30 frames starts Random Select: the cursor jumps to another available
fighter every 5 frames until the lever is released. An attack button picks as usual and the player chooses the assist.

The historical forecasts, tile animations and team limits below belong to the archived trials.
Controller prompts and action bindings apply across the local game.

### Faces first

Both Ratio modes open on the Dreamcast globe, in its home order of 6, 6, 8, 8, 8, 8, 6 and 6.
All 56 fronts are portraits. Remove permanent cost and category badges. Keep the stock name ribbons,
side cards, fighter previews and two cursor identities. Original remains unchanged.

**Archived layout trial on the 16:9 canvas.** Move the fighter previews, team cards, angled
name ribbons and player readouts toward their respective screen edges. Use the space between them for
a substantially larger portrait grid. Start testing at **130% of native size**. In Versus, keep one
shared globe centered between the players, even when only one side is still picking.

The widescreen layout preserves the roster, navigation and cursor positions by fighter ID.
See the [sizing and clearance checks](VISUAL_DESIGN.md#ratio-layout).

### One portrait, two faces

- **Focus.** On the first frame, update the inspecting player's readout. After a short pause on the same
  fighter, turn that tile around its local vertical axis. Show the number across its back, then return to
  the portrait. The large side portrait and name remain visible. Moving between fighters cancels that
  player's pending turn. Confirm, color choice, Undo and timeout always work during the effect.
- **JWong 2022.** Each back carries the fixed cost from 0 to 5. Each player has a seven-point counter.
  Before a pick, show a forecast such as **Leaves 4 pts** or **Need 1 pt** beside that player's counter.
  Commit the deduction only on a legal pick. Leave the current balance visible during the preview.
- **Ultimate Mode.** The reverse shows **1** for solo fighters, **2+** for A, **3★** for the three
  potential specialists and **3** for everyone else. These are starting rules. The player's own readout
  shows the actual outcome for their draft. A star on the back calls attention to a possible restricted
  assist. Only the qualifying type gets the star in the assist picker. Apply the [complete team rules](#selection-rule).
- **Discovery.** While both players are idle, occasionally turn one unoccupied tile. Avoid the two
  cursors and their neighbors. Stop immediately on input. Disable idle hints during assist selection,
  review, time pressure and reduced motion. Holding **View Rules** reads the current fighter again on
  that player's side without flipping the entire shared board. A still version must offer the same facts.

### Versus with two active cursors

The globe is shared. Budgets, selected teammates, assist permissions, preview messages and Undo belong
to the individual player. Reserve the upper left for 1P and upper right for 2P. Keep the center free for
the existing title and timer. Put costs and consequences in different places so one player can never see
the other's balance as the price.

| Situation | Shared globe | 1P side | 2P side |
|---|---|---|---|
| Both browsing in JWong | Ruby Heart shows 3 and Cable shows 5 | 7/7 · Leaves 4 pts | 7/7 · Leaves 2 pts |
| Both on Cable in JWong | One 5, both cursor frames | Ruby Heart picked · 4/7 · Need 1 pt | Empty · 7/7 · Leaves 2 pts |
| Both on Cable in Ultimate | One 1, both cursor frames | Ruby Heart picked · Solo only · Keep draft | Empty · Solo · No assists |
| Both on Psylocke in Ultimate | One 3★ | Ryu and Ken, α · Psylocke only | Iron Man and Ryu, α · No calls |
| 1P enters assist selection | Leave the globe available to 2P | Show 1P's type choices | Keep 2P's current focus and messages |

1. Resolve both cursor requests by fighter ID before drawing. Two different portraits can reveal at once.
   When both point to one fighter, turn the tile once and split the cursor outline. Keep both player labels.
   Leaving or undoing on one side must never cancel the other player's inspection.
2. A fighter unavailable to only one side stays readable. Mark the affected cursor and explain the reason
   on that player's side. A shared portrait may dim only when every player still picking is blocked.
   A blocked portrait remains inspectable. Use shape and text as well as color. Keep the grid clear of
   persistent per-player restriction icons.
3. If both confirm on the same frame, validate each draft independently. Allow mirror picks across sides.
   Apply the existing color conflict rule after the choices are legal. A rejected pick changes no points,
   slots, assist choices or preloads. Undo refunds only the side that made the pick.
4. In Ultimate, preview the team size and normal calls before confirmation. Show **Ready · Duo** when
   applicable. A trio can show **Psylocke only**, **Two assists** or **No calls**. Mark an unavailable
   type with a cross. Keep the recovery indicator distinct from a rule restriction.

See [portrait motion and layout checks](VISUAL_DESIGN.md#portrait-motion) for proposed timing, geometry
and overlapping-cursor tests.

<a id="confirmation"></a>

### Confirming and correcting picks

In Ultimate, confirming and correcting picks works as in Original. In Training, the same controller
chooses the dummy's team after its own.

Local Versus uses the pause window over the finished fight for both rule sets. Each side can
confirm **Rematch** or move to **Character Select** and confirm. Both players must agree to
replay. Either player can also use Back to choose new teams.

**Archived Ratio flow.** The budget, review screen and separate Ready step below apply to the
earlier selector.

1. **Browse.** Preview price and balance or final team size before confirming. Keep all six color actions.
   Load the [edited version of the resolved color](COLOR_EDIT_AND_MODS.md#palette-actions) without adding
   steps or changing points, assists or the logical color. The proposed Ratio rules prevent duplicate IDs
   within one side. Opponents can pick the same fighters, and both Wolverine variants can play together.
2. **Pick.** Reserve the fighter, color and cost in that side's draft. Choose an assist if applicable.
   Canceling on that screen releases the slot, refunds the full cost and leaves the cursor on that fighter.
3. **Undo.** From the grid, remove the latest pick along with its assist, color and cost. Restore the cursor
   and recompute that side's options. With an empty draft, Back returns to the rules screen. In Versus,
   require agreement to leave if the opponent has started picking.
4. **Review.** When the team is complete, display order, assists and balance. Undo remains available.
   **Ready** confirms that side. Allow a player to withdraw Ready until both sides confirm. With one controller
   in Training, move to the dummy's team and allow Back from its empty draft to return to the player's team.
5. **Finish.** Validate again and record only final choices. Associate each preload with the current draft.
   Canceling must never change the color, reload an earlier choice or double-count a pick. Preserve the normal
   speed and order selection flow.

**Controllers.** Keep Confirm, Back, Undo, View Rules and Ready independent of physical buttons.
Keep Undo separate from all six color actions. Test a secondary menu action on the controller and a dedicated
keyboard key, both remappable. For each player show the glyph and name of the last active device. Detect the
controller family automatically and offer manual selection when ambiguous. Respect remaps and switch between
keyboard and controller without reconfiguration. In south, east, west, north order, show A/B/X/Y on Xbox,
B/A/Y/X on Switch and cross/circle/square/triangle on PlayStation. Verify each action alongside its prompt
on real controllers when available.

## 6. Arcade, Versus and Training

| Situation | Proposed behavior |
|---|---|
| Arcade Original | Keep the route, purchased roster, continues and challenger entry. Award points per fight |
| Arcade Ultimate | Regular CPU opponents use the same three-fighter rules and can draw eligible additions. Keep difficulty, route and continues. A human challenger inherits the rule set |
| Arcade boss | Preserve all three forms of Abyss, their transitions and exceptions. Treat the boss as a special encounter outside the tables |
| Versus | Keep stage selection and pre-match options. Use one rule set and two independent drafts. Offer a rematch with the same teams or a fresh selection |
| Training | Apply the same rule to the player and dummy. Reset positions and health for both full teams |
| Original outside Arcade | Keep existing roster options. Award points only in local Versus |
| Score Attack and Score Ranking | Retain competitive scoring, rules and record viewing. Exclude Ultimate results from classic leaderboards |

**Archived trial · CPU and automatic picks.** Validate fighters, assist types and permissions together.
In Ultimate, choose the CPU team size first, then select a legal lineup. Rotate team sizes throughout Arcade.
With the proposed duo rules and no duplicate fighters, there are 4 solo fighters, 506 duos and 20,812 trios
before accounting for order or assists. Picking uniformly from all lineups would make solo opponents
extremely rare. Prefer opponents the player has yet to defeat. Once exhausted, allow opponents from earlier
matches to return under the current team rules. The CPU must distinguish a teammate available to tag in
from one eligible for an assist call.

When a duo can add a third fighter, automatic confirmation respects the selected size. If several ★ fighters
still need a designation, choose the eligible fighter with the lowest ID and display the choice before confirming.
Keep local selection free of any new time limit. Wherever a timer or automatic selection exists, complete
the draft deterministically with a legal pick even when the cursor is on a blocked fighter. Apply the same
validation on retries and side changes.

<a id="saving"></a>

### Secret Factor and autosave

**Arcade and local Versus share one balance.** Each completed fight in Original or Ultimate earns
14 points per 60 active ticks, rounding the final fraction up, plus 300 when a human wins against the
other team. A draw or Arcade loss still pays for active time. Versus pays once for the two players.
The three Abyss forms count as a single opponent. A continue starts the next fight with zero elapsed
ticks. Paused frames, menus, Training, Score Attack, online matches, demo play and team selection
earn nothing. Classic rankings and the archived Ratio team budget are separate.

- Save the award as soon as the team result is known. A retry writes the same state. End-of-run
  processing leaves the balance unchanged. Each ten earned points per fight give one experience
  point. One hundred experience points raise the level by one, up to level 99.
- The balance holds 999,999 points. Six hours at 60 ticks per second give 302,400 points before
  victory bonuses. At the highest prices, 32 base fighters cost at most 96,000, all 56 colour sets
  cost 159,600 and the seven stage upgrades cost 17,500. Eight optional fighters at 2,000 each
  bring this upper bound to 289,100. Checking all character and stage offers requires level 50,
  reached well before the full budget.
- The menu offers **Shop**, **Your Characters**, **Reset** and **Exit**. With Unlock All off,
  complete unowned [Ultimate profiles](mods/fighters/arcade.md) rotate through the right-hand offer.
  Missing data hides the character while preserving ownership. Unlock All temporarily opens eligible
  additions for local Ultimate. Arcade Original continues to use the actual base collection.
- **Reset** highlights **No** first. Back cancels. Confirming **Yes** restores the starting roster,
  clears purchased colours, extra stages, additional fighters and the Arcade clear flag, and returns
  the balance and experience to zero at level 1. Preserve settings, play time, rankings and colour edits.
- Preserve prior progress and any existing Secret Factor export. The system file in `savegame.bin`
  keeps its original size. Three reserved bytes hold the extension tag, high balance digits and
  ownership bits for IDs 59–66.

**Proposed profile safeguards**

- **Unlock All.** Use real unlocks in Arcade Original even when
  [Unlock All](../ports/port/dist/PLAYING.md#unlock) is active. Explain this exception when the setting
  changes. In other local games keep the temporary access to characters, colors and stages where applicable.
  Validate Ratio teams even when everything is open. After disabling the setting and restarting, verify that
  only real purchases persist and all 56 fighters remain available in Ratio.
- **Local statistics.** In Ratio show session wins, losses and draws. Leave the classic profile's historical match
  and character usage counters, scores and streaks intact. Keep the existing save format for this first release.
  In Original, retain the usual records.

| When | What to save |
|---|---|
| Startup | Silently load or create the profile and start the intro. Keep the existing save format and report save errors |
| Applying a setting or remapping a control | Save port settings in `umvc2.cfg` and original game settings in `savegame.bin`. Group rapid inputs and finish writing before exit or restart |
| Confirming a purchase | Save the new balance and unlock together. Canceling or having insufficient funds leaves both unchanged |
| Saving a Color Edit design | Save only changes for that profile, fighter and color. Preserve the other palettes and shop progress |
| Ending a local game | Save applicable statistics once. Each completed Arcade or local Versus fight has already paid |
| Ending an online session | Discard session statistics. Leave the local profile unchanged |
| Write failure | Preserve the last valid file, display “Save failed” and offer Retry. Never repeat purchases or rewards when retrying |

Keep [`savegame.bin`](../ports/port/dist/PLAYING.md#saves) compatible. Write a temporary file, verify
the write and safely replace the previous file. A successful save shows nothing: no points, “Now saving” or
“Save complete” screen, when leaving Option Mode or Secret Factor or after a game. Autosave covers persistent
data in all local modes. Exclude active matches, team drafts, borrowed fighters and rollback states from saved progress.

**Proposed recovery.** If the profile loaded successfully and a later write fails, keep the balance and purchases
in memory, display “Unsaved changes” and let the player continue. Retry writes the latest complete state
once. Before exiting or restarting, offer Retry, Back or Exit Without Saving.
If the save is unreadable at startup or there is too little space to create a profile, show a warning and allow
a temporary session. Never overwrite an unreadable profile with data from that session.

<a id="tests"></a>

## 7. Roadmap and checks

**Checks by feature.** Use the [release checklist](SPEC.md#delivery) for the local build and the
[separate online milestone](SPEC.md#later) for Quick Match and Player Match. Review concurrent repository
changes first. Keep port adaptations inside `HOST_PORT` when editing shared code.

1. **Menu, profile and saving.** Separate each visible menu position from its internal ID. Verify navigation
   in both directions through all menus, new and existing profiles, settings changes, purchases, restarts,
   disk failures and retries. Compare balance and experience before and after every mode, including early exits.
2. **[Online Mode](#online).** Start with Quick Match using Original. Test an empty queue, two distant
   players pairing immediately, three players competing for one match, cancellation and connection loss.
   Verify one-code Player Match over direct and relayed connections and LAN access during a service outage.
   Check that neither mode submits a result or changes the local profile.
3. **Archived · Character select and JWong.** Use one validator for portraits, confirmation, CPU and automatic selection.
   With 56 distinct characters and no repeats, **13,407 of 27,720 trios** should be legal, ignoring order
   and assist types. Only 4,388 cost exactly seven. Test 5+2+0, 5+1+1, 0+0+0, rejection of 5+3,
   cancellation refunds and two cursors with different balances.
4. **Archived · Ultimate in Versus and Training.** Test 1×1, 1×2, 1×3, 2×2, 2×3 and 3×3, switching sides.
   Check order, point and assist KOs, double KOs, timeout, PERFECT, snapbacks, tags, supers and dummy reset.
   Verify all three levels of assist access, ★ designation, loss of the sole assist, automatic picks,
   reordering and restored permissions after Undo. Try all six orders of each test trio. Check that
   permission stays with the fighter and never transfers on KO.
5. **Arcade and regression tests.** Complete Original through all three boss forms. Test continues,
   a new challenger, returning to the menu, records and the existing direct connection. Check 16:9,
   Xbox, PlayStation and Switch controllers, keyboard, device switching and remaps. Compare direct
   matches under rollback and delay. After Windows acceptance, verify the upcoming online modes.
6. **Archived · Balance tests for variable team sizes.** Play sets in both directions, swapping teams between similarly skilled players.
   Measure wins by size and composition, assists, timeouts, match duration, health remaining and use
   of D, F and Roll. Include VDO's team, teams with and without anti-air assists, all four solo fighters
   and strong duos. Separate player advantage from team advantage. If an imbalance recurs, adjust groups
   or combinations first. Keep the historical JWong list fixed. Follow the [Ultimate test plan](ULTIMATE_BALANCE.md#tests).
7. **Customization.** Verify custom tracks and fallback to the original. Compare a match with and without
   edited colors. See the [music and palette tests](COLOR_EDIT_AND_MODS.md#tests).
8. **Visual checks.** Check typography, labels and shapes against the
   [Dreamcast references](VISUAL_DESIGN.md). Check both title paths, the blue background at both edges
   of the main menu, the Color Edit previews and the controls used to resolve identical designs.

<a id="integration"></a>

### Technical references for the current port

These observations reflect the source on December 14, 2026. The working files may change before implementation.

| Area | Findings and implications |
|---|---|
| Menu | [system.h](../include/system.h) numbers nine modes. [home_menu.c](../src/dc/home_menu.c) defines navigation, launch and return behavior. [dm0c_menu.c](../src/dc/dm0c_menu.c) places labels and selects models. Keep the IDs and draw new labels with the port's resources as in [Options](../src/dc/dm0c_host_draw.c) |
| Availability | [sys_task.c](../src/sys_task.c) defines the starting roster. [select.c](../src/select.c) distinguishes unlocked, free and repeatable fighters. Unlocking everything can enable repeats. Separate navigation from confirmation so a fully blocked row cannot trap the cursor |
| Portraits and confirmation | [ef05_card.c](../src/ef05_card.c) changes the order on Dreamcast. Key prices by fighter ID. [select.h](../include/select.h) uses `0x77` for three fighters with assists. [ef05_cur.c](../src/ef05_cur.c) animates three pieces. Also update selection completion, preloads and counters in [select.c](../src/select.c) |
| Participants | [work.h](../include/work.h) reserves six fighters and [vs_sys.h](../include/vs_sys.h) three per side. Keep that capacity. Track which slots participate on each side. The global `one_char` flag in [pl_sub.c](../src/pl_sub.c) and [vs_sys.c](../src/vs_sys.c) cannot represent asymmetric teams |
| Combat | Review order in [start_demo.c](../src/start_demo.c), tags in [pl_team.c](../src/pl_team.c), CPU decisions in [pl_com.c](../src/pl_com.c), the final opponent in [pl_dmg.c](../src/pl_dmg.c), the HUD in [gauge.c](../src/gauge.c) and KO, timeout and PERFECT totals in [vs_sys.c](../src/vs_sys.c) |
| Arcade and records | [sel_cpu.c](../src/sel_cpu.c) picks three opponents and handles the boss separately. [s_play.c](../src/s_play.c) marks three defeated fighters and records results. [vms.c](../src/vms.c) stores three entries per record. Keep unused slots empty |
| Economy | [s_play.c](../src/s_play.c) records combat time. [vs_sys.c](../src/vs_sys.c) and [system.c](../src/dc/system.c) credit completed teams using [port_session.c](../ports/port/game/port_session.c). [secret.c](../src/dc/secret.c) spends points and unlocks content. Preserve the export in [secret_3.c](../src/dc/secret_3.c) |
| Persistence | [start.c](../ports/port/sdl/start.c) saves settings. [system.c](../src/dc/system.c) handles startup and game end. [dc_vmu.c](../ports/port/dc/dc_vmu.c) deletes the previous file before renaming the temporary file. Verify replacement and propagate errors to the menu |

<a id="roster"></a>

## 8. Reference roster

**Pts** gives the [JWong 2022](https://wiki.supercombo.gg/w/Marvel_vs_Capcom_2/Ratios#JWong%27s_2022_Ratio_List)
cost from SuperCombo revision 363418. **Tier** gives the archived Ultimate group based on
[Joo's September 2021 table](https://wiki.supercombo.gg/w/Marvel_vs_Capcom_2/Tiers#Joo%27s_Tier_List)
in SuperCombo revision 318811.
**B** identifies the specialists. Only the archived trial uses assist stars. **ID** is the hexadecimal
identifier in [fighter.h](../include/fighter.h). Each Wolverine variant has a distinct identity.
Exclude the three forms of Abyss (`18` through `1A`).

| Fighter | ID | Pts | Tier | Fighter | ID | Pts | Tier |
|---|---|---:|:---:|---|---|---:|:---:|
| Akuma | 1E | 1 | D | Magneto | 2C | 5 | S |
| Amingo | 15 | 1 | F | Marrow | 16 | 1 | C |
| Anakaris | 04 | 2 | C | Mega Man | 1C | 3 | C |
| B.B. Hood | 1F | 2 | D | Morrigan | 03 | 2 | D |
| Blackheart | 35 | 4 | A | Omega Red | 30 | 3 | C |
| Cable | 17 | 5 | S | Psylocke | 08 | 4 | B |
| Cammy | 24 | 4 | C | Rogue | 0A | 3 | C |
| Captain America | 0B | 2 | D | Roll | 1D | 0 | Roll |
| Captain Commando | 38 | 4 | B | Ruby Heart | 13 | 3 | C |
| Charlie | 21 | 2 | D | Ryu | 00 | 1 | D |
| Chun-Li | 1B | 0 | F | Sabretooth | 2B | 2 | D |
| Colossus | 32 | 3 | C | Sakura | 22 | 3 | D |
| Cyclops | 06 | 4 | A | Sentinel | 34 | 5 | S |
| Dan | 23 | 0 | F | Servbot | 3A | 0 | F |
| Dhalsim | 25 | 3 | A | Shuma-Gorath | 2D | 1 | F |
| Doctor Doom | 0F | 4 | A | Silver Samurai | 2F | 3 | C |
| Felicia | 20 | 1 | D | SonSon | 14 | 2 | D |
| Gambit | 28 | 2 | C | Spider-Man | 0C | 3 | C |
| Guile | 02 | 3 | C | Spiral | 31 | 4 | A |
| Hayato | 12 | 1 | D | Storm | 2A | 5 | S |
| Hulk | 0D | 3 | D | Strider | 05 | 4 | A |
| Iceman | 09 | 2 | C | Thanos | 36 | 2 | D |
| Iron Man | 33 | 5 | A | Tron Bonne | 10 | 4 | B |
| Jill | 11 | 2 | D | Venom | 0E | 1 | C |
| Jin | 37 | 2 | D | War Machine | 2E | 4 | A |
| Juggernaut | 29 | 3 | C | Wolverine (Adamantium) | 07 | 1 | C |
| Ken | 27 | 3 | D | Wolverine (Bone) | 39 | 1 | C |
| M. Bison | 26 | 2 | D | Zangief | 01 | 2 | D |

**Data checks.** Costs 0, 1, 2, 3, 4 and 5 contain 4, 10, 14, 13, 10 and 5 fighters respectively.
Groups S, A, B, C, D, F and Roll contain 4, 8, 3, 17, 18, 5 and 1. Each table covers all 56 playable IDs exactly once.
