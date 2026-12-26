# Game modes and progression

**UMVC2 0.3.2 · Windows and Linux**

[Main menu](#menu) · [Online](#online) · [Ultimate](#ultimate) · [Character select](#selection) ·
[Secret Factor](#saving) · [Roster](#roster) · [Checks](#tests) · [Source](#integration)

<a id="menu"></a>

## Main menu

The top row contains Single Player, Versus Mode, Online Mode and Training Mode.
The bottom row contains Score Attack, Score Ranking, Option Mode and Exit Game.
Left and Right wrap within a row. Up and Down move between rows. Back goes up one level or returns to the title from the main menu.

| Entry | What you can do |
|---|---|
| Single Player | Start Arcade with MVC2 Original or Ultimate. Open Secret Factor to buy unlocks, see your collection or reset progress. |
| Versus Mode | Connect two controllers, choose MVC2 Original or Ultimate, then pick the stage and teams. |
| Online Mode | Host a game, join over LAN or enter a code or IP address. Online fights use MVC2 Original. |
| Training Mode | Choose either ruleset and pick both teams. Use [Training Tools](../ports/port/dist/PLAYING.md#training-tools) to view hits and inputs or record a dummy response. |
| Score Attack | Play for a high score under MVC2 Original rules. |
| Score Ranking | View the saved rankings. |
| Option Mode | Change game options, controls, video, music or [fighter colors](COLOR_EDIT_AND_MODS.md#editor). |
| Exit Game | Confirm to quit. The default is No. |

<a id="online"></a>

## Online Mode

Windows and Linux players can connect using the same release. Choose **Host a game**
and send the code privately to the other player. They can use **Join with code or IP**,
or **Join on this network** on the same LAN. If the guest also receives a code, the host
enters it in **Their code**.

**Mode** selects rollback or delay-based play. **Input delay** defaults to Auto.
See the [connection guide](../ports/port/dist/PLAYING.md#netplay) for manual delay, direct
addresses and relays, and [netplay internals](../ports/NETPLAY.md) for synchronization.

<a id="ultimate"></a>

## MVC2 Original and Ultimate

Both players use the same ruleset for a match, including continues and rematches.
In Arcade, **MVC2 Original** uses the fighters you have unlocked, even with Unlock All enabled.
**Ultimate** includes all 56 returning fighters and up to four [newcomers](../ports/port/dist/PLAYING.md#extra-fighters).
The badge below the timer identifies the rebalance. During all three forms of Abyss, both sides
use Original combat rules and the badge disappears.

<a id="selection-rule"></a>

### Teams in Ultimate

Pick **three different fighters**, each with an α, β or γ assist. Your opponent can use the same
fighters as you. The two Wolverines have different IDs and can share a team. Both reserves
can assist when available. Each fighter starts with 144 life and each side starts with one
bar of super meter. See the [rebalance guide](ULTIMATE_REBALANCE.md#combat) for guard, meter,
combo and [individual fighter changes](ULTIMATE_REBALANCE.md#fighters).

<a id="selection"></a>

## Character select

Both modes use the Dreamcast globe. In Ultimate the cursor skips teammates you already picked.
On a fully unlocked Ultimate board, Servbot is in the upper-left corner and the bottom row
begins with Roll, Maki and Vega. The [board layout](mods/fighters/select.md) explains how
availability changes those positions.

Hold Left or Right for half a second to start **Random Select**. The cursor moves every five
frames until you release the direction. Press an attack button to pick the current fighter.
The six [color actions](COLOR_EDIT_AND_MODS.md#palette-actions) determine the costume,
then you choose the assist. Confirming the third assist completes the team.

<a id="confirmation"></a>

### Controls, rematches and Training

Prompts follow the last keyboard or controller used by each player. Use **Option Mode → Controls**
to remap actions or override the controller family. See the [button layouts](../ports/port/dist/PLAYING.md#keys).

- **Local Versus** gives each player a choice after the fight. Both must confirm **Rematch**
  to reuse the starting teams, order and stage. Either player can choose **Character Select** or press Back.
- **Training** lets one player choose both teams. **Reset Fight** restarts on the same stage
  with the same teams. The Training Menu lets you switch the stage, change fighters or control the dummy.
- **Arcade** cycles through the stage pool before repeating a stage, including after a continue.
  The three forms of Abyss count as one opponent for rewards.

<a id="saving"></a>

## Secret Factor and autosave

Arcade and local Versus share a balance. Each completed fight in either ruleset pays **14 points
per second of active combat** plus **300 points for a win**. The game rounds fractional points up.
A one-minute win pays 1,140 points. A loss or draw still pays for time. Local Versus credits the
shared profile once. Pauses, menus, Training, Score Attack, demos and online matches earn nothing.

- **Shop** rotates unowned newcomers through the right-hand offer with Unlock All off.
  Each costs **2,000 points**. Reopen the shop to cycle the offers. **Your Characters** shows your collection.
- **Unlock All** in **Option Mode → Game Option** gives temporary access without changing
  purchases. Turn it off to see what you own. Editing colors 05 and 06 requires the actual color unlock.
- **Reset** starts on No. Confirming Yes restores the starting roster, clears purchases,
  points and level progress, and keeps settings, play time, rankings and color designs.

The balance holds 999,999 points. Six hours of active combat earn 302,400 points before
win bonuses. The [shop test](../ports/tests/test_secret_shop.c) uses that budget to buy
32 returning fighters, 56 color sets, seven stage upgrades and the installed newcomers.
The four newcomers together cost 8,000 points. See the [shop and save format](mods/fighters/arcade.md#save-format-and-budget).

The game saves completed fights and purchases automatically. A retry writes the pending
state once. For a failed save, check free space and write permissions, then choose **Retry**.
See [save recovery](../ports/port/dist/PLAYING.md#saves) and [upgrading](../ports/port/dist/PLAYING.md#upgrading).

<a id="roster"></a>

## Fighter IDs

The [fighter index](ULTIMATE_REBALANCE.md#fighters) links each returning fighter to a section
with the hexadecimal ID from [fighter.h](../include/fighter.h). The three Abyss forms
(`0x18`–`0x1A`) are boss encounters. The [Ultimate registry](mods/fighters/README.md)
uses separate runtime IDs for the four additional fighters.

| Fighter | Decimal | Hexadecimal |
|---|---:|---|
| Kyosuke Kagami | 59 | `0x3B` |
| Yun | 61 | `0x3D` |
| Maki Genryusai | 63 | `0x3F` |
| Vega (Claw) | 65 | `0x41` |

<a id="tests"></a>

## Gameplay checks

- [Ultimate verification](ULTIMATE_TESTING.md) covers team selection, CPU opponents, combat,
  Original replays, rematches and the boss fight.
- [Customization checks](COLOR_EDIT_AND_MODS.md#tests) cover color selection, music fallback and saves.
- [Netplay tests](../ports/NETPLAY.md#testing) exercise rollback and delay-based connections.

<a id="integration"></a>

## Source references

| Area | Implementation |
|---|---|
| Menu and rules | [Navigation](../ports/port/game/port_menu.c), [menu entry](../src/dc/home_menu.c) and [session state](../ports/port/game/port_session.c) |
| Selection | [Character select](../src/select.c), [globe portraits](../src/ef05_card.c) and [Arcade opponents](../src/sel_cpu.c) |
| Combat | [Team actions](../src/pl_team.c), [damage](../src/pl_dmg.c), [HUD](../src/gauge.c) and [results](../src/vs_sys.c) |
| Progress | [Shop](../src/dc/secret.c), [point awards](../ports/port/game/port_session.c) and [save data](../ports/port/dc/dc_vmu.c) |
