# Ultimate Marvel vs. Capcom 2

**Implementation specification · Linux 0.3.0 · djultra64**

**December 19, 2026** · Linux, 16:9. Local Arcade, Versus and Training offer
MVC2 Original and Ultimate. The [rebalance guide](ULTIMATE_REBALANCE.md) defines the active
three-on-three rules and all 56 fighter decisions. JWong and variable team sizes remain archived.
In 0.3.2, Windows and Linux support Color Edit and custom music for 31 stage tracks and six screen themes, including scores and credits.
See the [release notes](releases/0.3.0.md) and the [Ultimate fighter registry](mods/fighters/README.md).

[Menu and saves](#modes) · [Team rules](#teams) · [Character select](#select) ·
[Customization](#customization) · [Implementation checklist](#delivery) · [Online Mode](#later)

## Release decisions

- Keep the original Dreamcast presentation throughout. Use English for all interface text, help, errors,
  controller prompts, documentation and packaged guides. Preserve the original screen families, lettering,
  shapes, materials and motion. Load original game artwork from the player's data at runtime.
- Preserve Original combat values, move properties, health, defense, damage, meter gain and cooldowns.
  Apply the rebalance only during Ultimate play. Both sides use Original throughout Abyss.
  The JWong and variable-size Ultimate experiments below remain archived design references.
- Keep music and edited colors local. Preserve player data independently of mode and session.
- Render all screens on the fixed widescreen canvas. Scaling offers Fit and Integer.

<a id="modes"></a>

## 1. Menu, progression and saves

Keep the two curved rows of four entries, in the order below. Map menu positions to existing internal
mode IDs. Back returns to the previous selection. Remove the standalone Secret Factor and Memory Card
entries. See [menu navigation](GAME_MODES.md#menu) and [profile behavior](GAME_MODES.md#saving).

| Main menu entry | Destination | Progress and records |
|---|---|---|
| Single Player | MVC2 Original or Ultimate. Secret Factor → shop and collection | Both rules award shop points. Arcade Original uses actual purchases |
| Versus Mode | MVC2 Original or Ultimate → stage and two independent team selections | Both rules earn points after every local fight. Choose rematch or select again |
| Training Mode | MVC2 Original or Ultimate → player and dummy | Reset the original teams in place |
| Score Attack | Current scoring rules | Preserve classic scoring and award no shop points |
| Score Ranking | Existing records | Keep Ratio results out of classic records |
| Online Mode | Settings, LAN and direct connections | Save confirmed settings automatically |
| Option Mode | Game Option, Controls, Video, Music and Color Edit | Save confirmed settings and remaps automatically |

**Ultimate** reads **Rebalanced Gameplay and New Characters**. Its match badge sits below the timer.
Arcade Original uses actual ownership. Unlock All leaves real purchases and color eligibility intact.

**Persistence.** Store progress in `savegame.bin` using the existing save format. Preserve the Secret Factor export,
base prices and level rules. Cap the balance at 999,999. Credit 14 points per second of active play and
300 per team win once per completed Arcade or local Versus fight. See [Secret Factor](GAME_MODES.md#saving)
for the six-hour budget and Reset. Save a purchase and its resulting balance together. Autosave
confirmed settings, remaps, eligible results and purchases. Keep drafts and borrowed access in memory.
Write and verify a replacement before retiring the previous save. On failure, keep pending changes,
show **Save failed** and offer **Retry** without awarding or charging twice. Protect unreadable profiles.

<a id="teams"></a>

## 2. One set of rules for every team selection

For Ultimate use the [56 base fighters](../include/fighter.h) and eligible [local profiles](mods/fighters/README.md).
Store the rule once per session.
Keep ordered picks, resolved game colors, assist types and readiness for each side. Use the same
validator for previews, confirmation, CPU, Training, automatic picks and final match setup. A partial
draft can continue. Only a valid trio can start a match. Both Wolverine IDs are distinct.
Allow mirrors across sides and exclude all three Abyss forms. Original retains its own selector.

### Archived JWong Ratio List (2022)

Start each side at **7 points**. Require exactly three fighters costing at most seven in total. A team
may leave points unused. Colors, order and assist types are free. Chun-Li, Dan, Roll and Servbot cost
zero. Recompute the remaining balance after every edit. A rejected pick spends nothing. Canceling an
assist choice or undoing a pick releases its slot, color, type and full cost on that side only.
[Historical list and examples](GAME_MODES.md#jwong)

### Ultimate Mode

Follow the [Ultimate rebalance guide](ULTIMATE_REBALANCE.md) and [test guide](ULTIMATE_TESTING.md).
Each side picks three distinct fighters and can call both reserves under normal combat rules.
Use one starting bar per team and 144 life per fighter. The clock, timeout and team actions follow
Original except for changes specified in the guide. Do not apply the rebalance to Online, Score Attack,
attract mode or any part of the Abyss fight.

**Archived prototype.** The following team sizes, assist restrictions, timeout and CPU rules
belong to the December 14 experiment.

Support one, two or three real fighters per side. Exclude a fourth fighter and reserves beyond the
three existing slots. A ★ belongs only to **Psylocke α**, **Captain Commando β** and **Tron Bonne γ**.
Evaluate the whole team, including the starting fighter, in the following order.

| Composition | Legal finish | Normal assist calls |
|---|---|---|
| Sentinel, Storm, Cable or Magneto | That fighter alone | None. Skip assist selection |
| Two A fighters | Duo only | Mutual assists |
| One A fighter, with or without ★ | Duo or trio | Mutual assists in a duo. No calls in a trio |
| No S or A and at least one ★ | Duo or trio | Mutual assists in a duo. Only one designated ★ may assist in a trio |
| No S, A or ★ | Trio only | Both reserves |

Reject a third member with two A fighters in any pick order. Offer **Ready · Duo** whenever a legal
duo can also add a third fighter. Preview lost calls before confirmation. Recompute after type changes
and Undo. If multiple ★ fighters qualify, let the player designate one. Keep permission attached to the
fighter and type through reorders, tags and KOs. When the designated fighter is on point or defeated,
no other member inherits that call. Never redirect a blocked input.

**Combat.** Track active slots separately for each side. Empty slots contribute no actors, health, HUD,
KOs or statistics. A duo uses Assist 1 for its sole reserve. Keep tags, snapbacks, Variable Counters,
DHCs and THCs independent of normal assist restrictions wherever actual participants allow them. End a
side's match on its last KO. Use real starting health for PERFECT. For Ultimate timeouts, test remaining
health divided by starting team health, comparing by cross multiplication. Preserve Original, JWong
and boss behavior. Check solo super shortcuts and fighter-specific conditions such as Jin's KO count.

**CPU.** Choose a legal size before the lineup to keep solo and duo opponents in rotation. Apply the
same assist checks as for humans. Resolve automatic picks deterministically. Keep all three Abyss phases
as a special encounter. See [team logic and match behavior](GAME_MODES.md#selection-rule) and
[balance evidence and alternatives](ULTIMATE_BALANCE.md#risks).

<a id="select"></a>

## 3. Character select and controls

Original and Ultimate share the game's own [character select](GAME_MODES.md#selection), to the pixel.
Ultimate only skips the fighters a side already has. Holding Left or Right starts Random Select in every mode.

**Archived selector experiment.** The grid scaling, forecasts, tile animation and split readouts below
belong to the paused rule sets. The input requirements after them still apply to the local game.

| Frame | Starting grid size relative to native | Placement in Versus |
|---|---|---|
| 16:9 · 854 × 480 | 130% | Center at x = 427. Move each side group outward by up to 107 pixels, preserving the outer inset |

**Reveal.** Show the inspecting player's forecast immediately. After focus settles, turn the shallow
beveled tile to show a single value and return to the portrait. JWong shows cost 0–5. Ultimate shows
1, 2+, 3★ or 3. Explain the actual team outcome beside that player. Occasionally turn one distant tile
when everyone is idle. Cancel on input. Keep **View Rules** available and show the same information
without flips in reduced motion. A turn never delays confirmation, Undo or an automatic decision.
[Layout tests](VISUAL_DESIGN.md#ratio-layout) · [Motion and timing](VISUAL_DESIGN.md#portrait-motion)

**Versus.** Keep a shared globe and two independent cursors. Two different tiles may turn at once.
On a shared tile, use one reverse with a split cursor outline. Show each player's remaining budget or
assist restrictions on their own side. Dim a whole portrait only if everyone still picking is blocked.
Validate simultaneous picks independently. Resolve color conflicts after legal picks. Keep one side
active while the other selects an assist, reviews a team or undoes a choice.

**Controls.** Separate actions from physical inputs. Resolve the glyph and action name for each
player's last active controller or keyboard, including after remapping. Support automatic family
detection and a manual fallback. South, east, west and north map to A/B/X/Y on Xbox, B/A/Y/X on
Switch and Cross/Circle/Square/Triangle on PlayStation. Keep Undo independent of the six color actions.
Preserve [confirmation and cancellation](GAME_MODES.md#confirmation).

<a id="customization"></a>

## 4. Local customization

### Custom music

Scan `mods/music/` beside the executable or AppImage on startup. The character intro and animated
title share one continuous `title_screen` track. Start cuts it: Press Start has only the announcer.
Play it once per presentation. Fade only the replacement over six seconds after the announcer
says the game name. At the end, keep the disc music muted and preserve the announcer and effects.
Use `main_menu`, `character_select`, `results`, `ranking` and `credits` for the other screens.
Keep the menu playing in the Ranking browser when there is no usable ranking replacement.
Map [all 31 stage tracks](COLOR_EDIT_AND_MODS.md#files) under `stages/`, including all three Abyss phases.
Try FLAC, WAV and MP3 in that order. Exhaust the alternate before trying the base.
When candidates fail, resume the original track.

Preserve pause, volume, fades, voices and effects. Each machine uses its own music.
Decoders, files and buffers stay out of the simulation and rollback state.
Expose [Customize Music](COLOR_EDIT_AND_MODS.md#music) under Music in Option Mode.
Show the loader's exact lowercase names, accepted formats and folder paths, with one
illustrated stage index. Both packages create an empty `mods/music/stages/` directory.

### Color Edit

**Option Mode → Color Edit** uses the familiar fighter pick and opens the chosen palette directly.
Use the normal color actions. Never insert a Color Select screen, extra personal slots or a new step in
ordinary matches. Show the fighter, color number, match glyph and action in the editor header. Allow
in-place switching. The footer shows the current editing actions and their actual glyphs.

| Action | LP | HP | A1 | LK | HK | A2 |
|---|---|---|---|---|---|---|
| Palette | 01 | 03 | 05 | 02 | 04 | 06 |

Keep 05 and 06 tied to the editing profile's real unlocks. A locked extra leaves the draft untouched.
In matches, preserve native fallback and mirror resolution before applying the visual override. Compare
**Original** and **Preview** in the same pose. Support bank selection, up to 15 editable swatches per
bank, RGB 0–15, copy, paste, lighten, darken, undo and restore. Preserve alpha, transparency, reserved
entries, temporary effects and the gameplay color index.

**Apply** updates the draft. **Save** commits the edited pair to a versioned `umvc2_colors.json` by
profile, fighter ID and resolved color. Preserve the last valid file on failure.
Offer Save, Discard or Keep Editing before leaving a dirty draft. Keep factory colors in current direct
play. [Editor workflow](COLOR_EDIT_AND_MODS.md#editor) · [Bindings and safeguards](COLOR_EDIT_AND_MODS.md#palette-actions)

<a id="delivery"></a>

## 5. Implementation checklist

Work in this order after the concurrent changes have settled. Recheck the
[port integration points](GAME_MODES.md#integration) against the current checkout. Keep host-specific
changes to shared code under `HOST_PORT`. Record test results separately from the design references.

- [ ] **Menu and saves.** Verify all six routes and return paths. Buy an unlock, restart and check it.
  Force a failed save and retry. Confirm the previous save survives and the transaction settles once.
  Compare fresh and existing profiles across all modes, including early exits and temporary unlocks.
- **Archived** · **Shared selector and JWong.** Check 56 distinct IDs, the four free picks and all 27,720 unordered
  trios. Expect 13,407 valid trios, including 4,388 costing exactly seven. Accept 5+2+0 and 5+1+1.
  Reject 5+3 without spending points. Put both cursors on Cable after 1P picks Ruby Heart. With four
  points 1P needs one more. With seven 2P would keep two. Undo on 1P must leave 2P unchanged.
- **Archived** · **Ultimate in Versus and Training.** Check 4 solos, 506 possible duo sets and 20,812 trio sets.
  With order, assist types and designation, expect [3,381,418 distinct states per side](ULTIMATE_BALANCE.md#counts).
  Try all nine ordered size pairings, same-frame picks, all trio orders, support changes, KOs, snapbacks,
  timeout, PERFECT, dummy reset and rematches. A designation must never transfer after KO.
- [ ] **Arcade and regression.** Run Original through Abyss. Test continues, late joins,
  classic records and current direct play. Verify the [full gameplay checklist](GAME_MODES.md#tests).
- **Archived** · **Balance playtests.** Compare solo strength, assist value and team synergy in matched sets with
  teams and sides swapped. Record selection rates, normal calls, KOs, timeouts and results. Use the
  [playtest protocol](ULTIMATE_BALANCE.md#tests) before adjusting the trial rules. Selection counts
  establish coverage only. Leave character stat changes and blanket removal of favorite assists out.
- [x] **Customization on Linux.** Checked all 111 music target/format pairs, corrupt files, fallback and
  rollback. Verified 336 fighter/color pairs, locked extras, mirrors, transformations and Servbot/Tron
  interactions. Compared sampled combat state with and without edits. [Results](validation/linux/CUSTOMIZATION.md)
- [ ] **Presentation and input.** Check the 16:9 canvas with wide poses, long names, edge portraits,
  adjacent cursors and one open assist panel. Verify prompts and actions
  together on available Xbox, PlayStation and Switch controllers and keyboard. Test switching and remaps.
- [x] **Linux startup and title.** Load the profile silently and start the intro without a status delay.
  Both title paths and the main menu display the [standalone 3D lettering](design/ultimate.glb).
  The game window reads **Ultimate Marvel Vs. Capcom 2**. See [placement](VISUAL_DESIGN.md#brand)
  and [Linux verification](validation/linux/STARTUP_TITLE.md).
- [x] **Opening name parades in 16:9.** Both parades of character tiles start and end past the wide edges.
  Eight recycled tiles replace five, with the original camera, timings, order and tile positions.

<a id="later"></a>

## 6. Online Mode follow-up

Keep **Online Mode** on the main menu and direct connections available in the internal Linux package.
The [new online flow](GAME_MODES.md#online) follows the local Linux and Windows work. Both modes
use Original. Extend **Online Mode**, between Versus and Training, once
these choices work. Publication follows the integrated review.

- [ ] **Quick Match** handles public matchmaking. Pair the earliest compatible players in one shared
  queue without a skill filter. Show the rules before selection.
  Test an empty queue, competing searches, cancellation, connection loss and mutual rematches.
- [ ] **Player Match** handles private play. Let the host share one temporary room
  code. Show guests the rules before acceptance. Verify direct and relayed connections, invalid or
  expired codes and LAN access during an outage.
- [ ] **Compatibility.** Agree on the build, game data, rule set and table version. Restore drafts,
  active slots, order, permissions and automatic choices under rollback. Check Windows and Linux
  together. Keep profiles, display colors and music local. Require no account. Keep results in the
  session and send no results to the service.
