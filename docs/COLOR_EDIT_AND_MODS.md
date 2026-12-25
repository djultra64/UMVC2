# Color Edit and custom music

**Windows and Linux · 16:9 · djultra64 · December 20, 2026**

The player guide covers [color controls](../ports/port/dist/PLAYING.md#color-edit) and
[music files](../ports/port/dist/PLAYING.md#custom-music). Open **Option Mode → Music → Customize Music** for illustrated instructions.

[Release specification](SPEC.md#customization) · [Menus and game rules](GAME_MODES.md#menu) ·
[Color Edit](#editor) · [Palette actions](#palette-actions) ·
[Music folder](#music) · [Filenames](#files) · [Tests](#tests)

<a id="editor"></a>

## 1. Color Edit

**Option Mode → Color Edit** opens the 56-fighter grid. Confirm a fighter, move Up or Down to
preview colors 01–06 and confirm again to edit. The game reads portraits, standing poses and lettering
from the player's mounted disc. The cursor returns to the last fighter used during this session.
Both players use the local A1 profile. The editor stores custom palettes in `umvc2_colors.json`.

### Design references

The [Japanese Dreamcast manual, printed page 16](https://www.video-games-museum.com/en/manual/Dreamcast/54487_jp-Capcom-vs-SNK-Millennium-Fight-2000.pdf#page=19)
shows the editor, the two slots per fighter and the palette and RGB controls. The
[US manual](https://www.scribd.com/document/883943198/Capcom-vs-SNK-Millennium-Fight-2000-2000-Capcom-Co-Ltd)
also describes the controls. [SBAllen’s Dreamcast guide](https://gamefaqs.gamespot.com/dreamcast/198680-capcom-vs-snk/faqs/8770)
lists both button combinations for choosing custom colors at character select.

**Decision for Ultimate Marvel vs. Capcom 2.** Keep the editing tools and link each saved design to one of
the six familiar color actions. This replaces the earlier proposal for two extra personal slots. Players can
customize their favorite color and leave the other five untouched.

| Dreamcast feature | Behavior in MVC2 |
|---|---|
| Choose a fighter and preview the result | Open **Option Mode → Color Edit**. Show the original and edited sprites side by side at the same scale and in the same pose. Back returns to the color list, then the roster |
| Pick a base color | The list shows each match action, binding and availability. Select the header inside the editor to switch colors |
| Choose one of 15 swatches | Arrange 15 swatches in three rows of five per body palette bank. Mark the current swatch with a frame and number. Preserve the reserved transparency index |
| Adjust R, G and B | Select a channel and increase or decrease it one step at a time. Update the preview immediately. **Confirm** applies the shade to the draft. **Back** cancels the adjustment |
| Lighten or darken | Raise or lower all three channels together, clamping each to its limits. Display the numeric values |
| Copy and paste | Copy RGB values from one swatch to another while preserving the destination’s transparency. Disable **Paste** until the player copies a color |
| Save and load | Store one design for each profile, fighter ID and available base palette. Load it automatically when the player selects that palette. Keep the original available for comparison and restoration |
| Use a design in character select | Use the usual color action. Show the final color number and the corresponding sprite. Keep assist selection in its usual place |
| Exit | Offer **Save**, **Discard** or **Keep Editing** when changes are pending. Return to Option Mode with Color Edit highlighted |

The original editor saved colors to a VMU so players could use them on compatible arcade machines. To transfer
designs to another PC installation, copy `umvc2_colors.json`. Binary compatibility with a
Capcom vs. SNK VMU save or an original arcade machine is outside the scope of this design. The editor uses
MVC2’s visual language throughout.

<a id="palette-actions"></a>

### Which palette does each action edit?

The grid uses the Dreamcast home order. [Selection](../src/select.c) resolves button assignments,
availability and mirror conflicts. The visible number starts at 01 and the internal index starts at zero.

| Action | Label | Color shown | Index | Match color with extras locked |
|---|---|---|---|---|
| Light Punch | LP | 01 | 0 | 01 |
| Heavy Punch | HP | 03 | 2 | 03 |
| Assist 1 | A1 | 05 | 4 | 03 |
| Light Kick | LK | 02 | 1 | 02 |
| Heavy Kick | HK | 04 | 3 | 04 |
| Assist 2 | A2 | 06 | 5 | 04 |

Choose Ryu, confirm color 03, edit his colors and save. Picking him with Heavy Punch (HP) in a match
loads the edited color 03. Assist 1 (A1) picks color 05 when available. A1 and A2 select colors at this step.
The player chooses an α, β or γ assist later if the rules allow it.

- **Locked colors.** Assist 1 and Assist 2 request colors 05 and 06. A locked match input falls back to
  03 or 04 before the game resolves duplicate colors. The editor requires actual Secret Factor purchases,
  even with Unlock All enabled. Designs remain in the file when their original colors become locked.
- **Mirror matches.** The second player sees **Same Colors** if different numbers give identical body
  palettes. Confirm restores the original appearance for that number. If the first design is itself a
  copy of the second factory palette, **Both Original** offers the two original looks. Back reopens
  selection before that pick is committed. Temporary colors still take part in comparisons with their
  factory appearance. Repeat keeps the agreed looks. A new opponent restores the winner's design and
  triggers a fresh comparison. A Training dummy uses the human player's controls.
- **Local play.** Designs follow a fighter through order changes, tags and assists. Arcade CPU opponents,
  demos and direct matches use the factory palettes. Ordinary picks require no extra confirmation.

### Screen layout and flow

1. Confirm a fighter and then a color. The list marks each entry Original, Custom or Locked.
   Back on the grid returns to Option Mode with Color Edit selected.
2. Choose any of 15 swatches. Confirm to open RGB. Up and Down select R, G, B or All. Left and Right
   adjust the channel or lighten and darken the whole swatch. Confirm applies the change. Back cancels it.
3. Move to the bottom row for Copy, Paste, Undo, Restore, Compare or Save. Copy and Paste each ask for
   a swatch, so a cursor can reach any shade in either bank. Compare temporarily shows the original on
   both sides. Confirm or Back returns to the draft. The Compare shortcut works while held.
4. Move up to switch banks or select the color in the header. Changing colors or leaving a modified
   draft offers Keep Editing, Save or Discard. Restore resets all banks in the draft. Save commits it.
5. A failed write retains the draft and the last loaded design. Correct the file or folder permissions
   and retry. Back up `umvc2_colors.json` with the other local files before an upgrade.

### Contextual footer

[Default bindings](../ports/port/dist/PLAYING.md#color-edit) include both keyboards and three controller
families. The footer uses the most recent device for each player. A player can remap each action or
override the detected family in Option Mode → Controls. In particular, the south button is Xbox A,
PlayStation Cross or Switch B. The east button is Xbox B,
PlayStation Circle or Switch A. Start confirms throughout Color Edit. The Save shortcut uses the
north button (Xbox Y, PlayStation Triangle or Switch X).

### How the editor fits the engine

The 1708 × 960 overlay uses the same scale on the grid, color list and both editing stages.
Each native sprite row occupies three output pixels. Columns use the game's 7:9 pixel aspect.
The pose origin fixes the floor line. The ground shadow follows the stance around that axis.
In the USA disc's opening idle frames, Blackheart is tallest at 176 rows and Juggernaut widest at
162 columns. The software renderer averages each 2 × 2 block for the 854 × 480 canvas.

1. **Format.** [tex_load.c](../src/tex_load.c) separates graphics, cells and colors. Each base color loads
   eight banks of 16 two-byte entries, totaling 256 bytes. [system.c](../src/dc/system.c) selects mode 2.
   [nl_tex.c](../ports/port/nl/nl_tex.c) reads this as ARGB4444. Offer values from 0 to 15 per RGB channel,
   giving 4,096 shades. Preserve all four destination alpha bits and entry 0. Lock transparent entries and
   any others reserved for the engine. Keep opacity controls and global filters out of the editor.
2. **Coverage.** [pl_data_tbl.c](../src/pl_data_tbl.c) declares one main palette row for 49 fighters and two
   for both Wolverines, Captain America, Tron Bonne, Hayato, Shuma-Gorath and Sentinel. For those seven,
   offer a second bank with up to 15 swatches after verifying which elements it colors. The eight loaded
   banks also serve effects. Check each pose on the actual sprite before signing off on a fighter ID.
3. **Game rules.** [select.c](../src/select.c) maps the six actions to indices 0, 2, 4, 1, 3 and 5,
   subject to availability of the two extra colors. [pl_sub.c](../src/pl_sub.c) copies the resolved
   color to `pl_color`. For [Servbot](../src/s_pl3a.c), matching Tron Bonne’s color can open a 120-step
   window after a specific attack. Another timer uses the color index multiplied by five. Never assign
   new indices 6 or 7. Resolve the color exactly as the original action would and keep the visual override
   separate. Keep RGB values, swatch numbers and rendered appearance out of combat logic.
4. **Rendering.** Keep the original colors and a separate display copy per team slot. Apply overrides by
   bank and index in the normal view and whenever the game restores it. [pl_char.c](../src/pl_char.c)
   changes the palette source for Zangief, Sakura, Jin and SonSon. [Hayato](../src/s_pl12.c) temporarily
   replaces rows and [sprite.c](../src/sprite.c) darkens colors during supers. Preserve transformations
   and visual cues, then verify that custom colors return. Silver Samurai cycles armor colors even
   while idle. Apply the original per-channel brightness changes to the edited shades on each frame.
   Keep projectiles, the HUD, the stage and the opponent unaffected. [Character portraits](../src/ef05.c) use separate assets.
5. **Storage.** [color_store.c](../ports/port/sdl/color_store.c) stores version 1 in
   `umvc2_colors.json`, beside `umvc2.cfg`. A change is a six-item array with profile, fighter, resolved
   palette, bank, entry and a 12-bit RGB integer. Example for Ryu 03, first bank, first editable swatch
   with RGB (1, 1, 2) is `["A1", 0, 2, 0, 1, 274]`. Linux serializes writers, rereads the latest
   file, merges only the selected pair and atomically replaces the file after checking the bytes.
6. **Selection.** [color_pick.c](../ports/port/sdl/color_pick.c) tracks confirmed appearances per side
   and fighter. [color_preview.c](../ports/port/sdl/color_preview.c) matches the native side texture to
   an idle pose. Unmatched details, transparency and the portraits on the globe keep their source pixels.
   [color_display.c](../ports/port/sdl/color_display.c) applies the selected body banks to a copy of the
   display palette, including its normal darkened version. Battle logic continues to read the game data.

<a id="music"></a>

## 2. Music

Open **Option Mode → Music → Customize Music**. Turn pages with Left and Right. Confirm
changes the example extension for all pages. Back returns to the same menu row. On-screen
prompts follow the most recently used control and the player's bindings.

Place `mods/` beside the game or AppImage, or in `RECOMPLAUNCHER_DATA` when set.
**Use lowercase folder names.** File names and extensions are case-insensitive. Keep
underscores and one extension. Restart to refresh the list. The two music directories
are empty in a fresh package. Remove a replacement and restart to restore the original.

### Game screens

| File in `mods/music/` | Where it plays |
|---|---|
| `title_screen.flac` | Opening and animated title, until Start |
| `main_menu.wav` | Main menu and options |
| `character_select.mp3` | Character select and the stage picker |
| `results.flac` | Your score after a fight, including Score Attack |
| `ranking.wav` | The high scores table and the Ranking menu |
| `credits.mp3` | End credits, until they finish or the player skips them |

The title starts after the Capcom logo. It plays once and fades over six seconds after the
announcer says the game name. The game plays the announcement separately. Start cuts
the track. Press Start has only the original voice cue. All other replacements loop.
Demo fights use the same stage tracks as regular fights when demo sound is on.
The logo, Continue, Game Over, voices and effects retain their own audio.

Results follow disc request 27, the top team display follows 26 and the credits follow 20.
The high scores browser shares the menu's disc stream. Entering it only changes the local
track when a ranking file is available. A failed decode restores the menu theme.

<a id="files"></a>

### Stage filenames

Use `mods/music/stages/` for all 31 stage tracks. Each example accepts `.flac`, `.wav`
or `.mp3`. The order matches the four illustrated Stages pages.

| Stage or phase | Example file |
|---|---|
| Abyss · Phase 1 | `abyss_1.flac` |
| Abyss · Phase 2 | `abyss_2.flac` |
| Abyss · Phase 3 | `abyss_3.flac` |
| Airship · Day | `airship.flac` |
| Airship · Full moon | `airship_alt.flac` |
| Aomori | `aomori.flac` |
| Barentsburg | `barentsburg.flac` |
| Burning City | `burning_city.flac` |
| Burning City · Alternate | `burning_city_alt.flac` |
| Carnival · Day | `carnival.flac` |
| Carnival · Night | `carnival_alt.flac` |
| Cave · Water | `cave.flac` |
| Cave · Lava | `cave_alt.flac` |
| Clock Tower · Clear sky | `clock_tower.flac` |
| Clock Tower · Snow | `clock_tower_alt.flac` |
| Desert · Sunset | `desert.flac` |
| Desert · Day | `desert_alt.flac` |
| Factory · Submarine | `factory.flac` |
| Kinderdijk | `kinderdijk.flac` |
| London | `london.flac` |
| Nairobi | `nairobi.flac` |
| New York | `new_york.flac` |
| Osaka | `osaka.flac` |
| Osaka · Storm | `osaka_storm.flac` |
| River · Ice | `river.flac` |
| River · Wooden raft | `river_alt.flac` |
| Shanghai | `shanghai.flac` |
| Swamp · Broken bridge | `swamp.flac` |
| Garden · Pink bridge | `swamp_alt.flac` |
| Training | `training.flac` |
| Training Grid | `training_grid.flac` |

Versus uses the first Abyss track. Random uses the chosen location. Burning City alternates
between its two tracks each match. The toggle stays outside the game state and random numbers.
Earlier prefixed names still work, including the old fire and training names.
For a given format the current name wins, then exact lowercase, then byte order.
The loader keeps legacy names in [stage_audio.c](../ports/port/sdl/stage_audio.c).
[The illustrated index](../ports/port/sdl/music_menu.c) reads current names and extensions
directly from [the loader](../ports/port/snd/stage_music.c).

### File lookup and playback

- All custom music uses a fixed −4 dB adjustment, including game screens, stages and demo fights.
  The master volume, fades and demo sound settings still apply. The mixer limits peaks
  if voices or effects would overload the output with a replacement playing.
- The worker scans both folders once on startup. Subdirectories are ignored.
  Only native FLAC, PCM or float WAV and MPEG Layer III are supported. Ogg, M4A, MP2 and ADPCM files are skipped.
- Try FLAC, WAV and MP3 in order. For alternate stages try all formats of the alternate, then all
  formats of the base. Unreadable, empty, unsupported or damaged candidates are skipped. When the list
  is exhausted the game plays the disc theme. Errors go to the log.
- Mono and stereo input are supported. WAV accepts 8/16/24/32-bit integer PCM and 32/64-bit floating
  point. Audio is resampled to 44.1 kHz stereo. All tracks except `title_screen` loop as a whole file.
  Use FLAC or WAV for precise loop boundaries. Renaming a file does not convert the format.
- [The game](../src/sound.c) passes the logical request before resolving shared ADX files.
  [The mixer](../ports/port/dc/dc_adx.c) keeps the native timeline for fallback, honors volume and pause,
  and holds back native music while the worker buffers an available local track. Voice and effect
  channels mix separately. Files, decoder state and audio queues stay outside simulation snapshots.
- The worker uses private copies of the dr_libs decoders. The [third-party notices](../ports/NOTICE.md)
  and the decoder license ship with both packages. Tracks belong to the player and stay local.
  Keep `mods/music/` when updating. If you install in a new folder, copy the tracks to the same paths there.

<a id="tests"></a>

## 3. Verification

See [the Linux commands](../ports/README.md#linux-32-bit-x86) and [the validation notes](validation/linux/CUSTOMIZATION.md).
The disc-free tests cover decoder choice, buffer transitions, local store isolation, editor commands and
palette protection. The integration scenarios use disposable A1 cards, generated audio and the player's
extracted USA disc. The packaging test checks that no songs, disc content, personal designs or saves ship.
