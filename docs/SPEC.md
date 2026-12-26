# Ultimate Marvel vs. Capcom 2

**Release specification · 0.3.2 · Windows and Linux**

[Release notes](releases/0.3.2.md) · [Player guide](../ports/port/dist/PLAYING.md) ·
[Modes and progression](GAME_MODES.md) · [Rebalance](ULTIMATE_REBALANCE.md) · [Build instructions](../ports/README.md)

## Installation

Both packages include Disc Setup. Import **Marvel vs. Capcom 2 (USA)** and
**Capcom vs. SNK 2 (Japan)** from your own Dreamcast copies. The game can then run offline.
The distribution contains the importer and excludes the discs, extracted files and music.

| Platform | Package entry point | Requirements |
|---|---|---|
| Windows | `umvc2.exe` with the two included DLLs | 64-bit Windows 10 version 1903 or later, or Windows 11 |
| Linux | `umvc2-0.3.2-i686.AppImage` | x86 with 32-bit support, glibc 2.31 or later and 32-bit graphics drivers |

The renderer uses a fixed 16:9 canvas with aspect or integer scaling. The
[visual guide](VISUAL_DESIGN.md) describes the interface and the title lettering.

<a id="modes"></a>

## Modes and progression

[Single Player, Versus and Training](GAME_MODES.md#menu) offer MVC2 Original and Ultimate.
The ruleset applies to both sides and stays in effect through rematches and continues.
Local Versus requires two controllers. Score Attack and Online Mode use MVC2 Original.

Arcade and local Versus award [Secret Factor points](GAME_MODES.md#saving) after each
completed fight. The shop, collection and Reset are under **Single Player → Secret Factor**.
The profile stores the balance, purchases and eligible results in `savegame.bin`.
A failed write leaves the latest changes available for [retry](../ports/port/dist/PLAYING.md#saves).

<a id="teams"></a>

## Ultimate teams and combat

Each team has three distinct fighters. Choose one assist type per fighter.
Either reserve can assist under the usual combat rules. Ultimate gives access to all
56 returning fighters and up to four [additional fighters](../ports/port/dist/PLAYING.md#extra-fighters).
Each newcomer costs 2,000 points in the shop. Unlock All gives temporary access.

The [combat rules](ULTIMATE_REBALANCE.md#combat) cover guard after a KO, meter gain,
repeated combos and individual moves. The Ultimate badge appears below the clock
while the rebalance is active. The Arcade fight against Abyss uses Original combat
rules on both sides for all three forms.

<a id="select"></a>

## Character select and controls

Both modes use the Dreamcast globe. For each of the three slots, pick a fighter,
color and assist type. In Ultimate the cursor skips teammates already picked.
The [board layout](mods/fighters/select.md) accounts for each unlocked newcomer.
Hold Left or Right to use Random Select.

Prompts show each player's current device and bindings. **Option Mode → Controls** supports
per-player remapping and automatic or manual controller family selection.
See [keyboard and gamepad layouts](../ports/port/dist/PLAYING.md#keys).

<a id="customization"></a>

## Local customization

- **[Color Edit](COLOR_EDIT_AND_MODS.md#editor)** opens the base roster. Pick a fighter,
  preview a color, then confirm to edit it. Each design belongs to a profile, fighter and color.
  Colors 05 and 06 require real purchases. Save writes `umvc2_colors.json`.
- **[Customize Music](COLOR_EDIT_AND_MODS.md#music)** lists six screen themes and 31 stage
  and boss tracks. The game looks for FLAC, WAV and MP3 files in that order. If a replacement
  cannot play, the loader tries the next candidate and falls back to the disc.
- **[Training Tools](../ports/port/dist/PLAYING.md#training-tools)** show hitboxes, input history,
  damage and stun. The dummy can record and replay up to 3,600 frames of inputs.

## Online Mode

Players on Windows and Linux can connect by LAN, code or IP address using the same build.
The game supports rollback and delay-based netplay. See [hosting and joining](GAME_MODES.md#online)
and [synchronization](../ports/NETPLAY.md). Online matches award no shop points.

<a id="delivery"></a>

## Verification

[Gameplay scenarios](ULTIMATE_TESTING.md) · [Customization](validation/linux/CUSTOMIZATION.md) ·
[Startup and title](validation/linux/STARTUP_TITLE.md) · [Widescreen](validation/linux/WIDESCREEN.md) ·
[Release packaging](../ports/tools/release/README.md)
