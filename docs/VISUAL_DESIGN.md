# Ultimate Marvel vs. Capcom 2

**Interface and lettering · UMVC2 0.3.2 · Windows and Linux**

The game uses an 854 × 480 canvas. The [main menu](GAME_MODES.md#menu), character
select and [customization pages](COLOR_EDIT_AND_MODS.md) use English labels and
show each player's current bindings. See the [release specification](SPEC.md) and
[rebalance guide](ULTIMATE_REBALANCE.md) for the behavior behind those screens.

## Screen families

Use the corresponding Dreamcast screen as the layout and lettering reference for every addition.
The existing host menus illustrate how to build a new page from the original elements at runtime.

| Surface | Elements to preserve | New content |
|---|---|---|
| Disc Setup | Magenta bands, raised frame, tilted heading, enlarged green selection and contextual controls | Two disc indicators, browser, copy progress and ready screen. All graphics are drawn before the first import |
| Main menu | Blue stone relief, two arcs of silver ovals, color per mode, enlarged active oval, center description | Two rows of four entries. Online Mode and Training Mode occupy the last two positions on the top row |
| [Online Mode](GAME_MODES.md#online) | Network page lettering, focus and contextual prompts | Host a game, join on the local network or enter a code or IP address. Show the current mode and input delay |
| Arcade, Versus and Training | Parent menu typography, borders, row spacing, focus and transitions | Selectable ovals for MVC2 Original, Ultimate and, in Single Player, Secret Factor |
| Character select | Rotating globe, portraits in their Dreamcast order, side cards, fighter sprite, angled name ribbon, clock and cursors | Confirm the third assist to finish. Ultimate skips teammates already on your side |
| Local Versus | The pause window, disc font, player colors, green cursor and darkened game scene | Exit consent starts on No. After a fight, each player chooses Rematch or Character Select in a column of the same window |
| Color Edit | Options wallpaper, magenta bands, tilted two-line heading, beveled window, original label shapes and meters | Current color and action, original and preview, swatches, RGB, bank and contextual glyphs |
| Customize Music | Options wallpaper, two-line heading, glass panel, menu capitals and sentence-case lettering | Setup, formats, game screens and one alphabetical stage index with illustrated file names |

### Lettering and layout

Disc Setup must work on an empty install. [setup_view.c](../ports/port/sdl/setup_view.c) draws its own
lettering, textured background, reflective discs, controls and cursor directly on the 854 × 480 canvas.
It needs no game artwork, external font or image library. Its selection and pointer targets share the
same geometry. Keep the device labels tied to the mapped actions.

- Read the disc's menu lettering using [disc_type.c](../ports/port/sdl/disc_type.c) and set it with
  [menu_type.c](../ports/port/sdl/menu_type.c), in the sheets' own 16-texel capitals. Preserve each glyph's advance, outline, shadow and tint. Use the port's
  existing extension for missing signs. Keep the source textures out of the distribution.
- Follow [dm0c_host_draw.c](../src/dc/dm0c_host_draw.c) for the Options family. On its 854 × 480 canvas
  the centered 640 × 480 area begins at x = 107. The heading sits at (201, 80), tilted 15° up to the right,
  with yellow lettering, dark outlines and a maximum line width of 104. Match the beveled corners, paired
  hairlines and glass of the original model. Preserve the native scale on the widescreen canvas.
- Use the selection screen's own lettering and effects where available. Cache any extra label glyphs from
  the user's data while the appropriate assets are resident. Scene changes can reuse texture addresses.
  Check [tex_load.c](../src/tex_load.c) before reading across a scene change.
- Map actions to the most recently used device on each side. Pair each prompt with its actual binding.
  Allow per-action remapping and a manual family override. In south, east, west, north order, Xbox uses
  A, B, X, Y. Switch uses B, A, Y, X. PlayStation uses cross, circle, square, triangle. Check a keyboard
  and each available physical controller. LP, HP, A1, LK, HK and A2 are action names.

### Widescreen character select

The [globe](../src/ef05.c) stays centered at x = 427. The canvas adds 107 logical pixels
on each side of the original 640 × 480 playfield. The fighter preview, card stack, name
ribbon and assist panel move together toward the corresponding edge. The [renderer](../ports/port/render/rd.h)
applies the canvas offset once.

Check the bottom row, long names and large sprites with both cursors active. Open an
assist panel on one side and move the other cursor along the edge. Compare Original
and Ultimate with the same unlocks, then verify the [extra positions](mods/fighters/select.md)
with all four newcomers available.

### Character select and Color Edit labels

| State | English screen copy | Behavior |
|---|---|---|
| Color Edit | `RYU`, `COLOR 03`, `PICK WITH`, `HEAVY PUNCH` | Pick a fighter, move Up or Down to preview colors and confirm to edit. Each color shows its match action and binding. |
| Extra unavailable | `LOCKED` and `UNLOCK IN SECRET FACTOR` | Keep locked colors read-only. Match inputs for locked colors fall back to 03 or 04. |
| Editing | `ORIGINAL`, `PREVIEW`, `SWATCH 03`, `BANK 1 / 1` | Show the same pose twice. A color selects a whole outfit. A swatch edits one entry in its current bank. |
| Footer | `APPLY`, `COMPARE`, `SAVE`, `BACK` | Use the correct glyph for each action on the active device. Keep the lower right logo clear. |

The editor has three rows of five swatches with up to 15 editable entries per body bank. Protect entry
zero and alpha. Show 0–15 beside each eight-segment meter with partial fill. A single sample pose cannot
show every palette entry. Check the actual bank and pose coverage before deciding which entries to disable.
The [color reference](https://steamcommunity.com/sharedfiles/filedetails/?id=3342832273) illustrates
the six action choices. Use the player's Dreamcast data as the final authority. See the
[palette mapping and footer](COLOR_EDIT_AND_MODS.md#palette-actions).

<a id="brand"></a>

## The ULTIMATE badge

The PC window is titled **Ultimate Marvel Vs. Capcom 2**. The
[standalone model](design/ultimate.glb) contains the eight new
letters only. It uses custom outlines, a slight forward lean, a dark upper face, a bright silver lower face,
a fine gold rim and blue depth. The chrome treatment takes its cue from the
[Ultimate Marvel vs. Capcom 3 title](https://www.eventhubs.com/images/2011/jul/20/ultimate-marvel-vs-capcom-3-logo/).
The file uses vertex color and an unlit material to keep the reflection fixed at menu scale.

| Location | How the lettering is drawn |
|---|---|
| Animated title | DM07 object 0 is the numeral. The red wordmark arrives later, with DM07 object 1 in [at03_ef0.c](../src/at03_ef0.c). The badge inherits that object's matrix, brightness and fade. It sits just in front of the animated light so the chrome stays legible. |
| Direct title entry | Pressing Start during the opening creates the same wordmark and badge. The trademark, numeral, subtitle and Start prompt stay in their original positions. |
| Main menu | [dm0c_mark_move](../src/dc/dm0c_menu.c) attaches the smaller badge to DM0C object 83 in the lower right. The scrolling relief, shared object data and Options artwork stay unchanged. |

The Ultimate fight HUD uses a separate, front-facing 96 × 24 view centered at (320, 81) in the
640 × 480 game coordinate system, directly under the clock, at the depth of the front health bars. Fighters and
beams pass over both alike. A two-pixel shadow preserves contrast.
Leave the super meter area clear. Hide the match badge in Original and during all three Abyss forms.

At build time [ultimate.py](../ports/port/tools/ultimate.py) renders the 3D lettering for these views. Each view uses a depth buffer and 16 samples per texel. Filtering in linear
light preserves the silver highlights and gold lip. A small amount of cool fill softens the darkest
bevels. The small menu view has its own sampling scale so its narrow strokes survive at 480p.

The [draw call](../ports/port/sdl/ultimate.c) places the filtered view in the foreground object's
local space. The game still controls brightness, blending and timing. If the camera or the mark's
pose changes, update the corresponding view in the build script. The original logos and textures
come from the player's disc. Omitting the GLB at build time leaves the original marks intact.

The title's water and its additive highlights use the same horizontal scale and depth sampling.
The light above the water spans the full width using its actual fractional bounds. This keeps the
junctions outside the visible canvas without changing the scale of the foreground.

## Review before release

1. Compare a matching frame of each screen against the target Dreamcast build. Align the original camera,
   text baselines, trim, shadows, color and active state. Check 16:9, with one and two players.
2. Check that every displayed action triggers exactly the indicated result after remapping or switching
   devices. Test both extra colors locked and unlocked, conflicting colors, undo, restore and a failed save.
3. Open [Music → Customize Music](COLOR_EDIT_AND_MODS.md#music). Read the paths at normal scale.
   Check the underscores and lowercase letters in `mods/music/stages/clock_tower_alt.flac`. Turn all
   seven pages with each extension. All 37 illustrations should stay aligned with their file names.
4. Check the [title and menu](validation/linux/STARTUP_TITLE.md) through the opening and
   the Start shortcut. Verify the [fight badge](validation/linux/WIDESCREEN.md) in both modes.
