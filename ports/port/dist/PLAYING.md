# Playing Ultimate Marvel Vs. Capcom 2

The port runs the Dreamcast version of the game in a 16:9 window using your own disc data.
This is a fork of [gibletto/mvc2-naomi-dc](https://github.com/gibletto/mvc2-naomi-dc).

## First start: your discs

Choose a writable folder. If you already have the game, see [Upgrading](#upgrading).

- **Windows.** Unpack all of `umvc2-windows-VERSION.zip` and run `umvc2.exe`. Keep `SDL3.dll` and
  `libwinpthread-1.dll` beside it. The 32-bit game runs on 64-bit Windows 10 or Windows 11.
  On Windows 10, the game needs version 1903 or later for UTF-8 file paths.
  Keep the install path well under 260 characters. You can change music files while the game runs,
  but quit before renaming or deleting the `mods\music` or `mods\music\stages` folder.
- **Linux.** Unpack `umvc2-linux-VERSION.tar.gz` and run `umvc2-VERSION-i686.AppImage`.
  See [Linux and a Steam Machine](#linux-and-a-steam-machine) for requirements.

Disc Setup needs **both Dreamcast discs** on first start. It copies the files into the `data/` folder beside
`umvc2.exe` or the AppImage. Keep that folder. Once setup finishes you can play without either disc image.
Check the platform as well as the region. A PlayStation 2 CHD with the same game title will not work.

| Step | Your disc | Space in `data` |
|---|---|---|
| 1 | Marvel vs. Capcom 2, USA Dreamcast | about 210 MB |
| 2 | Capcom vs. SNK 2, Japan Dreamcast | about 57 MB |

Choose **Browse Files** to use the in-game browser or **System File Picker** to open the system dialog.
Choose a CHD, a GDI with its tracks, a CUE with its BIN tracks, a track 3 ISO or raw BIN, or a folder of
extracted files. The browser recognizes raw tracks named `track03.bin` or ending in `(Track 3).bin`.
For an extracted disc, open its folder and select the option to use it.

- **Automatic detection.** Put both images in `disc/` next to the game. Keep extracted files in separate
  folders such as `disc/mvc2/` and `disc/cvs2/` because some filenames are identical. Setup also looks in
  the folder named by `dc =` in `umvc2.cfg` and in `mods/stages/` and `mods/fighters/`.
- **Existing installations.** If the first disc is already installed, continue with the second. A complete
  two-disc install goes straight to the game. If a stage, fighter or audio file from disc 2 is missing or
  damaged, setup asks for that disc again. Use `--setup` to review both discs or `--setup-cvs2` for disc 2.
- **Command line.** Start with `--disc PATH --cvs2-disc PATH` to import both discs and play. Add `--prepare`
  to import without a window and exit. Exit code 0 means both are ready. A missing input returns 3 and a
  wrong disc returns 2. A completed first import is kept. On Windows, `umvc2.exe` is a windowed program.
  To see progress from `--prepare`, pipe or redirect its output. A plain terminal shows no progress.
- **Direct access.** A folder argument or `MVC2_DC_DISC=FOLDER` reads the USA disc in place. The second
  disc still needs to be imported.
- **Launchers.** With `RECOMPLAUNCHER_DATA` set, the game uses that folder for data, settings, saves, logs
  and `mods/`.

## Keys

|                 | Player 1        | Player 2        |
|-----------------|-----------------|-----------------|
| move            | arrows          | I J K L         |
| punch (L, H)    | A S             | R T             |
| assist 1        | D               | Y               |
| kick (L, H)     | Z X             | F G             |
| assist 2        | C               | H               |
| start           | 1               | 2               |
| taunt           | 5               | 6               |
| disc dialog     | Tab             | keypad minus    |

- In the home menu, use **Confirm** to choose and **Back** to go up one level. Player 1 starts with Enter and Escape, player 2 with keypad Enter and keypad 0. With the default key assignments, Z/X and F/G also work.
- Open **Option Mode → Controls → Player 1** or **Player 2** to change bindings. Choosing a family changes the displayed labels. The bindings stay in place.
- F3 shows frame times. F10 changes scaling. F11 or Alt+Enter toggles full screen. P and Pause suspend local play. Assigning a single-key shortcut to an action gives that binding priority.
- Escape cancels a capture or question. Outside menus it quits local play.

The first two controllers fill the two player slots. When a controller disconnects, the other player keeps their slot. The on-screen controls follow each player's last input. If detection is ambiguous, choose **Family** on that player's page and select Xbox, PlayStation or Switch. Choose Auto to resume detection.

| Physical position | Xbox | PlayStation | Switch | Default action in a fight | Default menu action |
|---|---|---|---|---|---|
| South | A | Cross | B | Light Kick | Confirm |
| East | B | Circle | A | Heavy Kick | Back |
| West | X | Square | Y | Light Punch | |
| North | Y | Triangle | X | Heavy Punch | System file picker during Disc Setup |
| Shoulder | LB / RB | L1 / R1 | L / R | Assist 1 | |
| Trigger | LT / RT | L2 / R2 | ZL / ZR | Assist 2 | |
| Center, left | View (Back) | Create (Share) | Minus | Taunt | |

Use the d-pad or left stick to move. L3 and R3 mean pressing the left and right sticks.

The taunt button does what Start with Light Kick does in the original, without the pause or the kick. That combination
still works.

## The 16:9 picture

The game always displays the full 854 by 480 canvas. Stages, backgrounds, menus and fades extend
to both sides. Life bars sit toward the edges and the timer stays in the center. Camera movement,
walls and attack distances use the original playfield. Some older pages stay centered.

## Local modes

| Top row | Bottom row |
|---|---|
| Single Player | Score Attack |
| Versus Mode | Score Ranking |
| Online Mode | Option Mode |
| Training Mode | Exit Game |

Left and Right wrap within a row. Up and Down switch rows. Back goes up one level, and from the main menu to the title.
**Online Mode** opens the network page (host, join, mode and delay) straight from the main menu; Back returns to it.
**Exit Game** asks EXIT THE GAME? with YES or NO, NO first. YES closes the game, NO or Back returns to the menu.
Open **Single Player → MVC2 Original** to play the original arcade ladder. **Single Player → Secret Factor**
opens the shop and collection. The card file is still used when you save and load.

**Versus Mode** requires two connected controllers. In **Single Player**, **Versus Mode** and
**Training Mode**, choose **MVC2 Original** for the usual rules or **Ultimate** for rebalanced local play.
Direct matches under **Online Mode** and **Score Attack** use Original.

In **Ultimate**, pick three different fighters and an assist type for each. The two Wolverines count
as different fighters. You can match your opponent's picks. Both modes use the Dreamcast globe.
Ultimate skips fighters already on your team and adds [the newcomers](#extra-fighters) as you unlock them.
Both reserves can assist under the usual conditions. Each side starts with one bar of super meter
and 144 life per fighter. The **Ultimate** badge below the timer identifies the active rules: it is there
whenever the health bars are, hyper combos included, and goes when they go.
Both sides use Original rules during all three forms of Abyss, so the badge disappears for that fight.
Arcade and local Versus both earn [Secret Factor points](#unlock) under either set of rules.

In **Single Player**, the fights of a run never repeat a stage, continues included, until every stage in the roll has been played.

Try Rogue's new solo super with quarter-circle back and both punches, or Thanos's air throw with
forward or back and heavy punch. Sakura can enter Dark Form for two bars. After three forced
repetitions of a listed loop, the next starter sends the defender into a recoverable fall.
A defensive opening resets the count. Normal finishers and Delayed Hyper Combos remain available.

After a local Versus fight, both players can confirm **Rematch** to replay the same stage with the
starting teams and order. Either player can choose **Character Select** with Up or Down and Confirm,
or use Back. In Training, pause and choose **Reset Fight** to
restart with the same teams and stage. Use the Training Menu to change players or the stage, or to control the dummy.

**Random Select.** On the character select, hold **Left** or **Right** for half a second. The cursor jumps
between fighters until you let go, and any attack button picks the one it is on. You then choose the assist type as
usual. It works in every mode that uses this screen.

**Move List.** Pause any fight and choose **Move List** to see the special moves and Hyper Combos of the
three fighters on your team. Left and Right switch fighters and Up and Down change pages. The icons show
which punch or kick to press, and Hyper Combos are in gold. Back returns to the pause menu. In a local Versus
fight, the player who paused sees their own team.

**Training Menu.** Its pages are laid out for a wide screen. Move with all four directions between the two
columns, and press Down from the last row to reach **Exit**.

**Training Tools.** In Original or Ultimate, pause and open **Training Menu → Training Tools**.
Choose a row with Up or Down and change its value with Left or Right. Use Start to return directly to
the fight. The three displays start off. Enable any combination and keep it for the current session.

- **Combo Damage** puts the attacker's results under the opposing life bar. Damage, Total Damage and
  Combo show the last hit, the combo's combined damage and its hit count. The second number in each
  row is the best so far. Stun shows resistance left and stun dealt during the combo. Blocked hits
  do not add damage here. The last combo stays visible until another one starts.
- **Hitboxes** shows strikes and throw attempts in red, vulnerable areas in blue and push boxes in
  green. A white cross marks the fighter's origin. A thin red outline indicates an attack that
  already connected.
- **Input History** shows P1, P2 or both. Read from the top for the newest input. The number is how
  many frames the player held that combination. A number by itself is neutral. The icons reflect
  in-game actions after button configuration. Left and Right are screen directions. Blue means light,
  red means heavy, A1 and A2 are assists and T is the Taunt action. Durations stop at 999 frames.
- **Life Recovery** and **Auto Gauge** control automatic refills for both sides. Turning off recovery
  still prevents a knockout. **Input Delay** adds 0 to 8 frames to player actions during the fight.
- **Dummy Recording** requires a dummy opponent. Select Record and resume to control the dummy.
  The first input starts a recording of up to 3,600 frames. Pause to finish. Select Play to run it
  once or Loop to repeat it. Select Off to stop and keep it. Recording again replaces it.
  During recording or playback, the recorded inputs take priority over automatic partner changes.
  A loop can insert a few neutral frames to match the original turbo timing.
- **Move List** opens the same list as the pause menu. **Spectate** restarts with the CPU controlling
  both teams. Select it again to return to dummy practice.
- **Clear Stats** clears the records and input history while keeping the recording. Hold **Taunt**
  and press **Start** in the fight for a quick reset with the same teams and stage.

**Training stage.** Training starts on the practice stage. Pause and open **Training Menu → Stage Change**.
Move left or right to browse the stages available in local Versus.

<a id="extra-stages"></a>

## Stages

Ultimate Marvel Vs. Capcom 2 has one local stage list for both Original and Ultimate.
Choose a stage in Versus or change it during Training. The list includes the following locations.

- Abyss Temple, Airship, Aomori, Barentsburg and Burning City
- Carnival, Cave, Clock Tower, Desert, Factory and Garden
- Kinderdijk, London, Nairobi, New York, Osaka and Osaka Storm
- River, Shanghai, Swamp, Training and Training Grid

Some locations have alternate skies, lighting or terrain. Training Grid is available by manual selection.
Random and Arcade choose from the stages available to that mode. Online matches use a smaller
synchronized list. See [Custom music](#custom-music) to replace the music for each location.

To install a community stage, put its `STGXXPOL.BIN` and `STGXXTEX.BIN` in a separate folder under
`mods/stages/` and restart. You can include a 128 by 128 `thumb.png`. The game skips damaged community
stages and logs the reason.

## Extra fighters

Extra fighters appear **only in local Ultimate Arcade, Versus and Training**. Original, Score Attack and online play keep
the base roster.

Disc 2 installs **Maki**, **Kyosuke Kagami**, **Yun** and **Vega (Claw)**. In **Single Player → Secret Factor → Shop**
each fighter costs **2,000 points**. Check the right card and reopen the shop to cycle offers.
**Unlock All** gives immediate access without spending points. Each purchased cell stays purple until
all 56 base fighters have their extra colours, then turns gold.

With everyone unlocked in Ultimate, the bottom row starts with **Roll, Maki, Vega, Chun-Li**.
**Servbot** is in the upper-left corner. Each swap happens when that extra fighter becomes
available. In Original, Servbot and Roll keep their usual places.

The Arcade CPU can use all four fighters on point or in reserve. It can call teammates, tag out at low life
and follow a launcher with an air combo. Difficulty and available meter affect the follow-up.
The game builds their sprites, animations, hit boxes, portraits and sound banks from your local files.
If setup asks for disc 2 again, use the complete Japanese disc. Local matches can load the full
voice banks even when all four additions share a fight.

The normal throws of all four (forward or back + heavy punch or heavy kick) send the rival to the
side you hold. Pressing back right after the throw starts still switches sides. The one exception is
Kyosuke's heavy punch throw on the ground, which always goes behind him.

### Maki Genryusai

Choose the **second cell from the left on the bottom row**, where Servbot appears in Original. The arrows assume Maki faces right.
Reverse left and right when she turns. P and K mean any punch or kick. PP and KK mean both
punches or both kicks together. All commands use the actions assigned in Controls.

| Move | Command |
|---|---|
| Launcher and air combo | ↓ + heavy punch. Hold up as it hits. In the air, press light punch, light kick, light punch, light kick, then heavy punch or heavy kick. |
| Target chain | With the stick neutral, press light punch, light punch, heavy punch. Finish with heavy kick or use ↓ + heavy punch on hit to throw. |
| Elbow drop | In the air, ↓ + PP. |
| Throw | At close range, → or ← + heavy punch for a toss or heavy kick for knees. Also works in the air. Tap directions or attacks to speed up the knees or to struggle free as the defender. |
| Genko | ↓ ↘ → + P. On contact, cancel into a hyper. |
| Hayagake | ↓ ↘ → + K to run forward. Press light kick to stop, KK to slide low or heavy kick to hop over a low guard. The slide and hop lead to throws on a clean hit. Use ↓ ↙ ← + K to reverse. |
| Saka Hayagake | ↓ ↙ ← + K to run back. Light kick stops, KK jumps forward and heavy kick jumps back. Use ↓ ↘ → + K to reverse. |
| Tengu Daoshi | In the air near an airborne rival, ← ↙ ↓ ↘ → + P. It also ends an air combo: cancel a light or medium air attack into it while the rival is still in the air. Once per jump. |
| Hassou | In the air at a wall, ↓ ↙ ← + P or K. Light punch jumps off, light kick drops straight down. Stronger punches go for a grab and stronger kicks dive. |
| Reppu Kyaku | KK. Costs 6 of 144 life, even on a miss. Requires at least 7 life. |
| Ajisai | ↓ ↘ → + PP |
| Tesshin | ↓ ↘ → + KK. Press a kick again during the run to strike. Without the second press she stops. |
| Rakuyo | At close range, ↓ ↙ ← + PP. Also works in the air. |

Each hyper costs one bar. Press the two buttons together. For a **medium special**,
hold heavy before the motion and tap light of the same kind on the last direction.

For a corner combo, run with ↓ ↘ → + heavy kick, then press heavy kick again.
When the throw leaves the opponent against the wall, follow with crouching light
kick and crouching heavy punch. Hold up-forward to follow the launcher. To finish with
Tengu Daoshi, use ← ↙ ↓ ↘ → + punch as the fourth air normal connects.
Tengu Daoshi deals less damage at the end of an air combo.

Choose **α Ground** for Genko, **β Anti-Air** for Reppu Kyaku or **γ Dash** for a low slide.
As an assist, the spin costs no life and the slide knocks the rival away. In a team hyper,
β uses Tesshin and the other two types use Ajisai.

### Yun

Choose the **second cell from the bottom in the leftmost column**. With everyone unlocked, Yun is directly above Roll.
Here the arrows assume Yun faces right. Reverse left and right when he turns. P and K mean
any punch and kick. PP and KK mean pressing both punches or both kicks together.

| Move | Command |
|---|---|
| Launcher | ↓ + heavy punch. Hold up on hit, then light punch, light kick, light punch, light kick, heavy punch. |
| Senpuu Kyaku | Light kick, then → + light kick. The second kick hits overhead. |
| Raigeki Shuu | While high enough in a neutral or forward jump, ↘ + K. Light, both or heavy kicks give short, medium or long reach. |
| Throw | Close to the opponent, → or ← + heavy punch or heavy kick. Also works in the air. |
| Zesshou Hohou | ↓ ↘ → + P |
| Senkyuutai | ↓ ↘ → + K |
| Tetsuzan Kou | → ↓ ↘ + P |
| Kobokushi | ↓ ↙ ← + P. Time the palm to stop a projectile. Use PP for a feint. |
| Zenpou Tenshin | → ↘ ↓ ↙ ← + K at close range. Switch sides, then attack. The grab itself deals no damage. |
| Sourai Rengeki | ↓ ↘ → + PP. Eight hits for one bar. Also ends a ground combo. |
| Raishin Mahhaken | ↓ ↘ → + KK, one bar |
| You Hou | → ↓ ↘ + PP on the ground, three bars. Finish on the diagonal. |
| Hiten Souryujin | In the air, ↓ ↙ ← + KK, three bars. Land the dive to start the sequence with Yang. |

Press the two buttons together for a hyper. For a **medium special**, hold heavy before the
motion and tap light of the same kind on the last direction.

Double-tap forward and press an attack during the hop to cancel the dash. Try light
punch into crouching heavy punch. A clean light Zesshou Hohou causes a short
standing hit reaction and gives Yun time to recover. The heavy punch sends
the opponent to the floor for a forced get-up. A blocked punch can still be punished.

Try light punch, light kick, light punch at close range. For the longer chain, press light punch
twice, heavy punch, then back + heavy punch. Cancel the last hit quickly into the palm.
In the air, follow light punch with forward + heavy punch. With three bars, you can
also launch, follow up with light punch, light kick, light punch, light kick and
cancel into ↓ ↙ ← + KK. On contact Yun brings the opponent down for Yang's follow-up.
Hiten Souryujin deals less damage when it continues a combo. Starting with the dive
keeps its full damage.

His assists are Senkyuutai (α), Zesshou Hohou (β) and Kobokushi (γ). His team hyper uses
Raishin Mahhaken for β and Sourai Rengeki for α and γ. Yun also supports snapback, guard
counters, tags and delayed hypers. Taunting gives the opponent a little meter.

### Vega (Claw)

Choose the **third cell from the left on the bottom row**, where Roll appears in Original. Vega is immediately to the right of Maki.
All commands use your assigned actions. Forward and back are relative to the rival, and the arrows assume
Vega faces right. Hold the first direction of a charge for 40 game ticks, as for Guile and Charlie.
P means either punch and K means either kick. PP and KK mean both punches or both kicks together.

| Move | Command |
|---|---|
| Launcher | Down + heavy punch. Up close, Vega rises with the last stroke of Bloody High Claw; farther away he uses his usual launcher. Hold up on contact, then light punch, light kick, light punch, light kick, heavy punch. |
| Slide | Down + heavy kick. Follow up on the ground if the opponent skips the recovery roll, as with Jill. |
| Forward kicks | Forward + heavy kick, or light kick followed by forward + light kick for the medium kick |
| Normal throw | Near the rival, forward or back + heavy punch or heavy kick. Also works in the air. |
| Wall jump | Jump toward a wall, then hold up and away from the wall as you reach it. |
| Back Slash / Short Back Slash | Both punches / both kicks together while neutral or holding back |
| Rolling Crystal Flash | Charge back, then forward + P |
| Scarlet Terror | Charge down-back, then forward + K |
| Sky High Claw | Charge down, then up + P. Press P again after the rebound to extend the attack. |
| Flying Barcelona Attack | Charge down, then up + K. Steer after leaving the wall and press P on the descent. |
| Izuna Drop | During the Barcelona descent, press down, forward or back + P within throw range. |
| Air Izuna Drop (1 bar) | In the air, ↓ ↘ → + PP to grab a nearby rival, in the air or standing. Works on its own or during an air combo. For the lowest grab, make the motion on the ground, then jump and press PP at once. |
| Rolling Izuna Drop (1 bar) | ← ↙ ↓ ↘ → + KK. Use the same airborne follow-up as Barcelona. |
| Scarlet Mirage (1 bar) | → ↘ ↓ ↙ ← + KK. The last kick pauses on impact and knocks the opponent away for a forced get-up. |
| Bloody High Claw (1 bar) | With the claw equipped, → ↓ ↘ + PP. The first slash must hit. The rival lands on the claw and stays there for a moment. |

To finish an air combo, launch with down + heavy punch, hold up, then press light
punch, light kick, light punch, light kick. As the fourth air hit connects,
cancel into ↓ ↘ → + both punches. You can also jump toward an airborne opponent
and use Air Izuna Drop directly. The flash spends one bar, even if you miss.

For the wall specials, lean left or right on takeoff to choose a wall. Rolling Izuna Drop's motion ends forward, so still holding forward takes the wall beyond the rival. A missed Izuna attempt becomes a slash.
Vega's assists are Scarlet Terror (α), Rolling Crystal Flash (β) and Sky High Claw (γ). For a team hyper,
these become Scarlet Mirage, a powered Rolling Crystal Flash and an aerial strike from Rolling Izuna.
Vega can also counter out of guard, snap back a rival or follow a teammate's hyper with his own.

Hits and blocks wear out the claw and mask independently. Without the claw, some attacks change range
and damage. Without the mask, Vega deals slightly more damage and takes 25% more. Walk over each item
on the floor to recover it. Calling a teammate does not replace missing equipment.

### Kyosuke Kagami

Kyosuke's cell is **immediately left of Dan**.

As a reserve, Kyosuke performs Lightning Upper (α), Cross Cutter (β) or Genei Kick (γ), then
adjusts his glasses before leaving. He can still be hit during this gesture.

Lightning Upper deals 8 base damage with either punch or as an α assist. You can block it
standing or crouching. When playing as Kyosuke, you can follow a clean hit with Genei Kick.

Commands (facing right; P is either punch, K either kick; a hyper uses two buttons of the kind):

| Move | Command |
|------|---------|
| Kyosuke's launcher | down + heavy punch, including after a crouching light kick |
| Cross Cutter (a shot; also in the air) | quarter circle forward + P |
| Lightning Upper | forward, down, down-forward + P |
| Genei Kick (also in the air) | quarter circle forward + K |
| Shadow Breaker | quarter circle back + P |
| Super Cross Cutter (1 bar) | quarter circle forward + two P |
| Super Lightning Upper (1 bar) | quarter circle back + two P |
| Double Genei Kick (1 bar, also in the air) | quarter circle forward + two K |
| Final Symphony (3 bars, a grab) | half circle from forward to back (6 3 2 1 4) + two K. Also ends a ground combo |

For an air combo, hold down and press light kick, then heavy punch. Hold up as the launcher connects.
In the air, press light punch, light kick, light punch, light kick. The second pair gives medium attacks.
Finish with heavy punch, heavy kick or quarter circle forward + kick. Both kicks together on that last
motion spend one bar for Double Genei Kick. You can also start directly with down + heavy punch.

On the ground, Final Symphony connects after a normal that leaves the rival on his feet, such as heavy punch,
heavy kick or crouching light kick. It misses after the launcher and the crouching heavy kick.

The three hypers can also be entered during another move and are done when it ends (Delayed Hyper Combo), and he can be
part of a Team Hyper Combo. He has the normal throws, launcher, air combos, tag, snapback and assist calls of every fighter.

## OPTION MODE

Option Mode has six entries in two rows. The top row has **Game Option**, **Controls** and **Video**.
The bottom row has **Music**, **Color Edit** and **Exit**. Left and Right move
along a row and wrap. Up and Down change rows. **Game Option** includes **Unlock All**.
Back leaves any page, and **Exit** returns to the
main menu. Each settings page explains grayed-out rows. The port saves settings in `umvc2.cfg`.
The PC pages are unavailable during a direct match.

| Page     | Rows |
|----------|------|
| CONTROLS | **BUTTON CONFIG.** (the game's own page, for what each button does); **PLAYER 1** and **PLAYER 2**, each a page of keys (below) |
| VIDEO    | **RENDERER** (GPU, OPENGL, SOFTWARE); **RESOLUTION** (see Settings); **SPRITES** and **HUD FILTER** (GPU renderer only); **FULL SCREEN** (OFF, DESKTOP, EXCLUSIVE); **SCALING** (Fit or Integer, as F10) |
| MUSIC    | **CUSTOMIZE MUSIC** opens the illustrated list of file names and formats. **OUTPUT**, **VOLUME** and **STAGE EFFECTS** control the device, master level and ambient sounds. On Windows, **MODE** offers SHARED (the default) or EXCLUSIVE. |
| ONLINE MODE (main menu) | **HOST A GAME**; **JOIN ON THIS NETWORK**; **JOIN WITH CODE OR IP**; **MODE** (ROLLBACK or DELAY); **INPUT DELAY** (AUTO, AUTO (PREFER DELAY), AUTO (PREFER ROLLBACK), 0 to 6 FRAMES). See Netplay below |
| COLOR EDIT | Confirm a fighter, then choose a color from the list. See [Color Edit](#color-edit). |
| GAME OPTION | The original rows (difficulty, time, damage, speed, sound, default settings), plus **UNLOCK ALL** (ON or OFF, at once) |

**Bindings.** Move up or down to see the next group of actions. Choose a keyboard or controller slot with Left and Right, press Confirm, then press the new key or button or move a stick. Release the control before using it on the next screen. Escape cancels capture. Waiting five seconds also cancels it. Delete, Backspace or Undo clears the selected slot.

Actions used on different screens can share a button. Within one set of controls, assigning an input to another action moves it. The six color buttons and Undo stay separate. Default Settings resets that player's mappings and returns Family to Auto. The port keeps these choices in `umvc2.cfg`. The stored SDL names describe physical positions, so `pad:a` means the south button even on a Switch controller.

**Code field.** Type or paste a code or address with Ctrl+V. Enter joins and Escape leaves. On a controller, press Confirm to open the editor. Up and Down change the character, Left and Right move between characters, Confirm joins and Back cancels.

## Color Edit

Open **Option Mode → Color Edit**. Confirm a fighter, move Up or Down to preview the six colors,
then confirm a color to edit it. Back returns one step at a time through the color list and grid
to Option Mode. Reopening Color Edit returns to the last fighter you used this session.

The list shows which button picks each color **in a match**. Labels follow your current device and bindings.

| Color | Match action | P1 key | P2 key | Xbox | PlayStation | Switch |
|---|---|---|---|---|---|---|
| 01 | Light Punch | A | R | X | Square | Y |
| 02 | Light Kick | Z | F | A | Cross | B |
| 03 | Heavy Punch | S | T | Y | Triangle | X |
| 04 | Heavy Kick | X | G | B | Circle | A |
| 05 | Assist 1 | D | Y | RB or LB | R1 or L1 | R or L |
| 06 | Assist 2 | C | H | RT or LT | R2 or L2 | ZR or ZL |

Buy the fighter's extra colors in **Single Player → Secret Factor** to edit 05 and 06.
Unlock All leaves that requirement in place.

1. Confirm a swatch to open RGB. Up and Down select Red, Green, Blue or All. Left and Right change
   the value. All lightens or darkens the shade. Confirm applies the change to your draft. Back cancels it.
2. Move to the bottom row for **Copy**, **Paste**, **Undo**, **Restore**, **Compare** and **Save**.
   Choose Copy, then confirm a source swatch. Choose Paste, then confirm the destination swatch.
   Compare shows the original on both sides until you confirm or go back. You can also hold the Compare shortcut.
3. Move up to **Bank** on fighters with two sets of swatches. Switch banks with Left or Right.
   Some details only appear in motion. Select the color in the header to change match colors.
4. **Save** writes the design to `umvc2_colors.json` next to the game. To remove a design, choose
   Restore, then Save. Leaving with changes offers Keep Editing, Save or Discard. A failed save keeps your draft.

| Editor action | P1 key | P2 key | Xbox | PlayStation | Switch |
|---|---|---|---|---|---|
| Confirm / Apply | Z, Enter or 1 | F, Num Enter or 2 | A or Menu | Cross or Options | B or + |
| Back / Cancel | X or Esc | G or Num 0 | B | Circle | A |
| Hold Compare | Tab | Num . | X | Square | Y |
| Jump to tools | W | O | Right stick press | R3 | Right stick press |
| Undo | Q | U | Left stick press | L3 | Left stick press |
| Change Color | E | M | RB | R1 | R |
| Save | F2 | F4 | Y | Triangle | X |

Both local players share the A1 collection. In a mirror match the game chooses distinct color numbers.
If the two designs look identical, the player picking second can use the original or pick again. **Both
Original** restores both appearances for this match when the first design copies the second original.
These choices leave saved designs intact. Direct matches use factory colors.

## Settings

OPTION MODE's VIDEO page changes the picture. `umvc2.cfg` next to the executable keeps every setting, with notes on each.

### Renderer (`renderer`)

- **GPU** (`gpu`, the default): your graphics card draws the game bigger than the console's 640 by 480, so 3D stages,
  polygons and effects look sharp at your screen's resolution. Needs Vulkan or Direct3D 12.
- **GL** (`gl`): for older cards without those. OpenGL 2.1 is enough. It also draws bigger, but has no aa, sprites
  or HUD settings. The game switches to it by itself if the GPU renderer can't start.
- **Soft** (`soft`): the CPU draws the 854 by 480 picture (its middle 640 by 480 is the console's own). For a PC whose
  graphics card can't run the game. The game switches to it by itself if neither of the others starts.

OPTION MODE's VIDEO page, in the RENDERER row, shows which one is drawing, and cycles through GPU, OPENGL and SOFTWARE.

### Picture, on GPU or GL (`resolution`, `aa`)

The game is drawn at a whole multiple of the 854 by 480 picture, then scaled down to fit the window. VIDEO's RESOLUTION row shows the size it's drawing
at. Each step up draws more pixels, so on a slower card stay at **auto**.

| VIDEO            | umvc2.cfg            | drawn at, full screen at 1080p | at 4K (2160p)  |
|------------------|---------------------|--------------------------------|----------------|
| auto             | `resolution = auto` | 2562 by 1440                   | 4270 by 2400   |
| auto, aa 2x      | `aa = 2`            | 4270 by 2400                   | 7686 by 4320   |
| auto, aa 3x      | `aa = 3`            | 5978 by 3360                   | 10248 by 5760  |
| auto, aa 4x      | `aa = 4`            | 7686 by 4320                   | 10248 by 5760  |
| 4.2x             | `resolution = 4.2`  | 3587 by 2016                   | 3587 by 2016   |
| 1x               | `resolution = 1`    | 854 by 480                     | 854 by 480     |

aa smooths edges by drawing even bigger, up to 10248 by 5760 (12 times). `resolution` takes any multiple from 1 to 12.
GL draws at the same sizes, without aa. On a slow card, `resolution = 1` is the lightest.

### Picture, in software (`render`)

| RESOLUTION   | umvc2.cfg             | what it does                                                  | time per frame |
|--------------|----------------------|---------------------------------------------------------------|----------------|
| exact        | `render = exact`     | every pixel as the console's PowerVR2 draws it                | all of it      |
| fast         | `render = fast`      | nearest texel, no texture smoothing                           | about 3/4      |
| lite+fast    | `render = lite+fast` | fast, drawn with integers: very close to exact, a bit quicker | about 2/3      |
| fast+half    | `render = fast+half` | drawn at half size, each pixel shown as four; small text blurs | about 1/4     |

`umvc2.cfg` also takes `lite` on its own (keeps texture smoothing), `half`, `nofog` (no fog) and `nosort` (see-through
effects aren't sorted per pixel). It draws on all your CPU's cores.

### Sprites (`sprites`, GPU only)

How the characters and other flat pictures look when drawn bigger:

- **sharp** (default): characters keep crisp pixels at any size.
- **smooth**: pixels smoothed.
- **pixel**: no smoothing at all.
- **arcade**: the arcade's own filtering.
- **texel** keeps the spacing of each character's source pixels. With `scale = integer` (the full-screen default on a
  4K display), the game draws at 3587 by 2016 in 16:9. The default `texel_grid = shared` aligns parts with the
  same pixel proportions so they meet cleanly. `object` gives each sprite its own grid.

### HUD filter (`hud`, GPU only)

How the timer, gauges, words and menus are drawn (VIDEO's HUD FILTER row):

- **arcade** (default): in the arcade's own pixels.
- **smooth**: smoothed.
- **sharp**: drawn like the sprites.

### The window

- **Scaling:** F10, or `scale`:
  - **aspect**: fills the available space while keeping the widescreen shape.
  - **integer**: whole multiples only, pixel exact.
- **Full screen:** VIDEO's FULL SCREEN, or `fullscreen`:
  - **off** (default): a window.
  - **desktop**: the whole screen, at your desktop's resolution and refresh rate.
  - **exclusive**: the whole screen in the game's own display mode, for the least delay. It keeps your desktop's
    resolution and picks the highest refresh rate that's a whole multiple of 60 (240 or 120 Hz, else 60).
    `refresh = 60` asks for 60 Hz. Alt+Tab gives the desktop its own mode back. On Wayland you get desktop instead.
  - With variable refresh (G-Sync, FreeSync) on, the display follows the game's frame rate (`rate`). Without it,
    each frame is shown for the same number of refreshes, with the game running a hair faster (60.02 at 240 Hz) so
    none is shown longer. `vrr = auto` asks NVIDIA's driver. On other cards, set `vrr = off` for a display without
    variable refresh (or with it turned off), and `on` for one with it.
- **F11** or **Alt+Enter** toggles full screen, using the kind you picked last (saved as `fullscreen_kind`).
- **Speed:** `rate` in `umvc2.cfg`: `arcade`, `arcade15`, `dc` (the default) or a number from 57 to 61. See
  [As the arcade](#as-the-arcade) below.
- **Sound output** uses OUTPUT on the MUSIC page, or `audio_device`, by name. On Windows, SHARED
  (`audio_exclusive = off`, the default) lets other programs play sound at the same time. For the least delay,
  choose EXCLUSIVE in **Option Mode → Music → MODE** or set `audio_exclusive = on` in `umvc2.cfg`.
  See [As the arcade](#as-the-arcade).
- **Volume** uses VOLUME, or `volume`, from 0 (off) to 100 (the default). If you choose EXCLUSIVE,
  some sound cards ignore Windows' volume, so turn the game down here.
- **Stage effects** use STAGE EFFECTS, or `stage effects = on` (the default) or `off`: the stage's own sounds.
  A local choice; it does not touch the game's state, so it is not part of netplay.

### Unlock

**Arcade and local Versus** award points after each completed fight in MVC2 Original and Ultimate.
Earn **14 points per second** of active combat, even on a loss or draw. Beating the opposing team
adds **300 points**. Local Versus pays the shared profile once. A one-minute win earns 1,140 points.
The game saves the result immediately, even if you stop after one fight. Pauses, menus, Training,
Score Attack and online play earn nothing.

Six hours of active fighting earn at least **302,400 points**, enough to buy every character, extra
colour and stage. Wins get you there sooner. You can hold 999,999 points. Open **Single Player →
Secret Factor** to spend them in **Shop** or see your purchases in **Your Characters**.

**Reset** asks for confirmation with **No** selected. Choosing **Yes** relocks purchased fighters,
extra colours and stages, clears points and returns Secret Factor to level 1. Your settings, play time,
records and custom colour designs stay intact. The starting fighters remain available.

**Single Player → MVC2 Original** always uses your own collection. Ultimate gives access to the
56 base fighters. In the other local modes, **Option Mode → Game Option → Unlock All** (`unlock = all`)
temporarily opens every eligible fighter, colour and stage from the next selection screen. It leaves
purchases unchanged and stays on after Reset. Turn it off to see which extras you own. Added fighters
are exclusive to local Ultimate.

### OSC output (`osc`)

`osc = HOST:PORT` (or `osc = HOST` for port 9000) sends the fight's state over the network as OSC, for a scoreboard,
stage lights or visuals on another program or machine. It sends each team's characters, their vital and red vital,
who's on point, the hyper combo gauge and hypers, the combo count, the clock and the winner. It's off by default and
costs nothing while off. OSC.md in the source lists the messages.

### The log

Each run writes `umvc2.log` next to the game: the data it found, the renderer, the sound output, the controllers, and
why it stopped if it does. The run before is kept as `umvc2.old.log`. Nothing needs turning on. Each line starts
with the time of day, the seconds since the log's first line and the game's frame, then a tab:
`08:39:17.123    12.345 f1234`. After RESTART the log has a new first line, and the seconds and frames count from it.

- **Slowdown:** a minute with any late frames gets a line saying how many and the worst one, and the exit adds a
  summary of the whole run.
- **Stutter:** `umvc2-frames.log` has a line for every frame that came late, or nearly: the time of day, the stage,
  the fight's clock, how long the frame took and on what (the game, the sound, the picture, the wait, the display,
  saving, reading files). Each fight ends with a line of its own: frames, late ones, the worst and the average work.
  It is kept from run to run; at 1 MB it becomes `umvc2-frames.old.log`. Note the time when you see a stutter and
  send this file. It is written by another thread, so it costs the fight nothing.
- **Freezes:** if the game stops for 5 seconds or more, the log says where it was stuck.
- **Crashes:** the log says where. On Windows, a crash can also write `umvc2-crash.dmp` next to it.

Attach `umvc2.log` (and `umvc2-crash.dmp`, if there is one) to a bug report. If you've started the game again since,
send `umvc2.old.log` instead.

`console = yes` (Windows) also opens a console window showing the log as it's written. Off by default.

`log = off` writes no log, no `umvc2-frames.log` and no crash dump, and leaves the old ones as they are. Saves and settings are still saved.
For one run, set `MVC2_LOG=off` instead. Turn it back on before you report a bug.

## As the arcade

The closest the PC gets to a cabinet, in `umvc2.cfg`:

```
rate = arcade
fullscreen = exclusive
vrr = on
renderer = gpu
sprites = texel
scale = integer
resolution = 4.2
# your sound card's own output, as MUSIC's OUTPUT or the log names it
audio_device = Speakers
# Windows only, for the least delay. Leave this off to share the output.
audio_exclusive = on
```

- **Speed.** The NAOMI board runs a little slower than the Dreamcast. `arcade` (59.79 fps) is the board on a
  cabinet's 31 kHz VGA monitor. `arcade15` (59.01 fps) is the board at 15 kHz. `dc` (59.94 fps) is the Dreamcast's,
  and the default. The sound is made at the same rate, never stretched.
- **Every frame shown once.** Exclusive full screen with `vrr = on` on a G-Sync or FreeSync display shows each frame
  as it comes. A fixed 60 Hz display keeps the speed but shows a frame twice now and then (`vsync = off` tears
  instead).
- **The board's pixels.** `sprites = texel` with `scale = integer` draws the characters' own pixels evenly. At
  `resolution = 4.2` the picture is 3587 by 2016 on a 4K display. At normal zoom, one source pixel covers
  7 by 9 screen pixels for the original roster, 9 by 9 for Maki, Vega and Yun, and 8.4 by 8.4 for Kyosuke.
  Kyosuke keeps square pixels at a slightly smaller size. At 1440 lines, his pixels are exactly 6 by 6.
- **Sound on time.** On one test card, WASAPI exclusive mode cut the delay from about 90 ms in shared mode
  to about 30 ms. It mutes other programs on that output while the game holds it. To try it on Windows,
  pick your sound card's own output in MUSIC's OUTPUT and set MODE to EXCLUSIVE. A virtual device
  (like an ASIO host's virtual input) adds its own buffer, enough to hear the sound lag behind the picture.
  If you turn on exclusive mode and Windows refuses it, the game uses shared mode and logs why.
  If the log says the output is "in use", close the program using it. If an ASIO host is running it at
  another sample rate, set the output's format to match, such as 44100 Hz (Windows Sound settings,
  the output's Properties, Advanced).

## Netplay

Two players over a LAN or the internet ([GekkoNet](https://github.com/HeatXD/GekkoNet)), each using their own
player 1 controls. Both players need the same release of this project and both discs installed.
The upstream project uses a different game ID. Windows and Linux builds of the same release share
a game ID and can play each other. Online matches use the Original roster. Both players start from
the game's defaults, with no saves read or written, and use the host's unlock setting. The options and
pause are off while playing. Escape leaves.

Choosing HOST or JOIN restarts the game, and its pages (the code, the wait, why it ended) are drawn in the look of OPTION MODE.
The port makes that look at run time from your own disc and keeps it for those few seconds in `umvc2_lobby.tmp` next to
the saves; the game that starts reads it and deletes it. `--host` and `--join` on the command line have no such file, so
their pages are plain ones. Both are the same netplay.

**From the game:** the main menu's **ONLINE MODE**:

- **Host a game:** the game restarts and waits for the other player, showing your code. Ctrl+C (or the north face button) copies it.
  Send it to them. On the same network they don't need it.
- **Join on this network:** joins the first game hosted on your network.
- **Join with code or IP:** type or paste (Ctrl+V) the host's code, or an `IP:PORT`, then press Enter. On a pad,
  press Confirm and build the code one character at a time with up and down.
- **Mode** and **Input delay:** leave them on Rollback and Auto, which suit a LAN, a good connection and a far one. See
  "The feel" below. They're kept in `umvc2.cfg` as `net_mode` and `net_delay`.

If a router blocks the joining side, their screen shows a code of their own. The host pastes it into **Their code**
on their screen, and then both routers let the other side in.

**From the command line.** The examples use `umvc2.exe` on Windows. On Linux, run the AppImage with the same
arguments.

- `umvc2.exe --host` (or `--host PORT`) hosts.
- `umvc2.exe --join CODE`, `umvc2.exe --join IP:PORT` or `umvc2.exe --join lan` joins.
- `umvc2.exe mvc2://join/CODE` asks whether to join that game, and Enter joins. A
  `mvc2://` link handler can pass this to the game.

**In `umvc2.cfg`**, for a machine that should always host or join, and for the mode and delay:

- **On a LAN:** one side sets `net_host = 7000` (or starts `umvc2.exe --host 7000`), the other sets `net_join = lan`. The
  joining side finds the host by itself.
- **Over the internet, with a code:** the host asks a STUN server for its public address (`stun.l.google.com`,
  unless `net_stun` names another), then shows a code like `600010-302N4H-MASW94`. The other player sets
  `net_join = 600010-302N4H-MASW94`. If the host's router won't let them in, the joining side shows its own code.
  The host enters it on their screen (or sets `net_peer =` that code and restarts, when its own code is new), and
  then both routers let the other side in.
  A code holds your public address and a key that's new each time you host. Only someone with the code can join you
  from the internet, so give it only to the player you mean to play, and keep it off your stream. `net_stun = off`
  asks no server.
- **Over the internet, by address:** the host forwards its UDP port on the router and sets `net_open = on`. That lets
  anyone who finds the port join. The other player sets `net_join = 203.0.113.10:7000`. On a LAN or a VPN (Radmin,
  Hamachi), an address needs neither.
- **Through a relay, so neither player sees the other's address:** the host sets `net_relay =` a relay's address
  (`relay.example.org:7100`, someone's server running `umvc2-relay`). The host's code then points at the relay, and
  the other player joins with it like any code. A relay also gets through routers that block a direct game.
  Both game archives include the relay. From the extracted game folder run `umvc2-relay.exe` on
  Windows or `./umvc2-relay` on Linux with 32-bit x86 support. Open UDP
  port 7100 and ports 40000–40999. Run the relay with `--help` for other ports and limits.

Everything after the handshake is encrypted, with keys made for that session. The code's key goes into them, so
only someone with the code can join or listen in. If the two games ever go out of step (a different build, or a
cheat changing one side's memory), the match stops and says so. At the end, the screen shows how often the other
side's input stopped for a tenth of a second or more, which points to a bad connection or a lag switch.

The feel:

- **Rollback** (the default): `net_delay` frames of input delay, and up to `net_prediction`
  frames (8) played ahead of the other side's input, then fixed when it arrives. Each side keeps its own delay: more
  delay means fewer corrections on your own screen, and the other player's game is the same either way.
  `net_delay = auto` (the default) picks it from the ping as the session starts and again as each match starts,
  and keeps it for the match: enough for the trip, its jitter and 4 ms to spare, up to `net_delay_most` (2, or 3 on
  a screen of 120 Hz or more, which shows each frame sooner). What the ping needs past that is rolled back.
  `auto_delay` (Auto, prefer delay) goes up to 6 frames, enough to cover a long trip: the game feels heavier, but
  there are far fewer corrections. `auto_rollback` (Auto, prefer rollback) stays at 1: snappier, but on a long trip
  the characters jump more when they're corrected. A number from 0 to 10 keeps it fixed.
  **If the other player seems to teleport** (Magneto's dashes show it most), raise your own delay: Auto (prefer
  delay). More delay, less teleporting, and it only changes your side. A frame of delay for each 33 ms of ping
  takes it away completely.
- **Delay-based** (`net_mode = delay`): each frame waits for the other side's
  input, and nothing is ever replayed. The delay is at least what the ping needs.

The two sides play the lower of their settings: if one plays delay-based, both do, with the longer delay. The
smaller prediction wins, and both run at the slower side's frame rate. A button pressed while the game holds a frame
or waits on a late packet counts in the next frame instead of being lost.

**A LAN tournament:** go wired, with both sides on delay-based and one frame of delay (`net_mode = delay`,
`net_delay = 1`). On a wired LAN the inputs arrive within a few milliseconds, so nothing is ever replayed, and a late
packet holds both screens for a frame rather than redrawing something both players already saw. `net_delay = 0` adds
no latency on top of the board's own, but makes each frame wait for the other side's input.

## Sound

The game's own sound driver runs on an emulated ARM7 and DSP, and the port decodes the Dreamcast's ADX music.
`MVC2_SOUND=0` turns sound off and `MVC2_WAV=file` records it.

### Custom music

Open **Option Mode → Music → Customize Music**. Move left or right to turn the page.
Confirm cycles the example file names through `.flac`, `.wav` and `.mp3`. Back returns to Music.
This changes only the examples. It leaves your files and settings alone.

1. Choose mono or stereo audio. The game accepts native FLAC, WAV (8/16/24/32-bit integer PCM
   or 32/64-bit float) and MP3 (MPEG Layer III, constant or variable bitrate). Convert other formats
   before you copy the file. Changing the extension alone will not convert it.
2. Use the matching name on pages 3–7. Keep underscores and use just one extension.
   Use lowercase folder names as shown. Linux requires them. File names and extensions accept
   either case. Use lowercase to avoid duplicates.
3. Copy the track to `mods/music/` beside `umvc2.exe` or the AppImage. Stage tracks go in `mods/music/stages/`.
   With RecompLauncher, use its game data folder. Restart to load new tracks.
   Removing a track and restarting restores the original music.

| Where it plays | Example file |
|---|---|
| Opening and animated title | `mods/music/title_screen.mp3` |
| Main menu and options | `mods/music/main_menu.wav` |
| Character select | `mods/music/character_select.flac` |
| Your score after a game | `mods/music/results.wav` |
| High scores and the Ranking menu | `mods/music/ranking.mp3` |
| End credits | `mods/music/credits.flac` |
| Airship by day and at night | `mods/music/stages/airship.wav` and `mods/music/stages/airship_alt.wav` |
| London | `mods/music/stages/london.mp3` |
| Training and Training Grid | `mods/music/stages/training.flac` and `mods/music/stages/training_grid.flac` |

The four **Stages** pages cover 31 stage and boss tracks. Burning City alternates between
`burning_city` and `burning_city_alt`. A missing alternate uses the main track. For any one name,
the game tries FLAC first, WAV second and MP3 last. Earlier stage file names still work.
When no replacement plays, the game keeps the original music. Your choices stay local in a direct match.

The title track plays once after the logo. Start cuts it. It fades out over six seconds after the
announcer says the game name. Use a track without the voice because the game plays that separately.
Other replacements loop until the scene changes. Skipping the credits also stops their track.
Demo fights use the same stage replacements when demo sound is on.
The logo, voices and sound effects keep their original audio.

All custom music plays 4 dB below the file's level, including menus, stages and demo fights.
The game keeps its volume control and fades. If the music and effects together would clip,
the mixer briefly limits those peaks. Your files stay unchanged.

## Saves

The game loads your progress automatically and goes straight to the intro. It creates `savegame.bin` next to the
game when you start a fresh profile. Purchases, balances and eligible results save automatically, and the game
keeps any VS.COM export created in an earlier version up to date. Rapid changes to settings or bindings are
grouped. You see a message only if saving fails.

If a save fails, your latest changes stay in memory. Check free space and write access, then choose
**Retry**. You can choose **Back** to keep playing. If you try to quit or restart while the game
still cannot save, **Exit Without Saving** closes the game and drops the unsaved changes.
If the profile cannot be read at startup, you can continue temporarily. Back up `savegame.bin` before restoring it.

## Upgrading

On Linux, the AppImage checks for a newer signed UMVC2 release in the background when it starts. The title screen,
main menu or online lobby can offer **DOWNLOAD AND INSTALL**, **NOT NOW** or **SKIP THIS VERSION**. **NOT NOW** asks
again next launch. **SKIP THIS VERSION** remembers that release. After installation, choose **RESTART NOW** to load
it immediately or **LATER** to load it at your next launch.

The update keeps the AppImage's filename and any shortcuts or links to it. The previous image stays beside it with
`.old` appended. To roll back, quit the game, set the updated image aside and rename the rollback copy to the
original filename. Your saves, settings, imported data, mods and captures stay in place.

On Linux, set `update_check = off` in `umvc2.cfg` to turn off the automatic check.
**Online Mode → Check for Updates** checks on demand using the system's `curl`.

On Windows, **Online Mode → Check for Updates** opens the releases page in your browser.
Download `umvc2-windows-VERSION.zip`, quit the game and back up your game folder.
Extract the zip to a temporary location. Open its versioned folder and copy the **contents** into
your existing folder, beside the old `umvc2.exe`. Replace the program and both DLLs together.
Skip the sample `umvc2.cfg`. Keep `data/`, `mods/`, `savegame.bin`, `umvc2_colors.json` and your captures.

For a manual Linux update or a separate Windows installation, quit the game and unpack
`umvc2-linux-VERSION.tar.gz` or the Windows zip into a new writable folder. Copy `data/` and `mods/`
from the old folder. If that version stored the disc files directly, copy
`disc/` so the first launch can build `data/`. If your import predates Maki, use the Japanese disc
again to add her. Setup keeps the first disc's import. A complete current import is reused.

Copy your save and custom colors into the new folder. This build reads older saves. Back up the profile
before using an earlier build, which can lose the extra fighters and balance above 9,999 points. When an older filename
is present, the game copies it on launch if the corresponding new file is missing. It keeps the original file
and gives an existing file with the new name precedence.

| Older name | Current name |
|---|---|
| `mvc2.cfg` | `umvc2.cfg` |
| `vmu_save_A1.bin` | `savegame.bin` |
| `mvc2_colors.json` | `umvc2_colors.json` |

The archive already includes a sample `umvc2.cfg` at its root. To keep custom settings, copy your old configuration
into the new folder as `umvc2.cfg`, replacing the sample before the first launch. Start the new build, check your
settings and progress, and update any shortcuts. If a launcher sets `RECOMPLAUNCHER_DATA`, use that folder for your
settings, saves and other local files.

## Linux and a Steam Machine

The Linux archive contains `umvc2-VERSION-i686.AppImage`, a 32-bit x86 program. It needs the system's 32-bit C
library and FUSE. The GPU renderer needs a 32-bit Vulkan driver, and the GL renderer needs a 32-bit OpenGL driver.
SteamOS and Steam install these. Unpack the archive into a writable folder. The game keeps its `data/` folder,
`umvc2.cfg` and saves next to the AppImage.

To check a build from a terminal, run `./umvc2-VERSION-i686.AppImage --version` with the actual filename.
This prints the embedded version without launching the game or writing to your profile.

On a Steam Machine or Steam Deck, in Desktop Mode:

1. Unpack it (say into `~/Games/umvc2`).
2. Have your disc images somewhere on the machine (an SD card works).
3. Start the AppImage and choose them on the setup screen, or put the Marvel vs. Capcom 2 image in `disc` first.
4. In Steam, choose Games, "Add a Non-Steam Game to My Library", Browse, and pick the AppImage.

Back in Game Mode it's in your library, and the controller works like on a PC.
