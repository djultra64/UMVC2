# Ultimate Marvel vs. Capcom 2

**Dreamcast visual direction · December 15, 2026**

All game text and project deliverables must be in English. This includes menus, hints, controller
prompts, errors, save messages, diagrams, mockups, filenames and player guides. Use the original
English labels where they exist. Keep character names, third-party credits and required notices intact.

See the [release specification](SPEC.md), [mode plan](GAME_MODES.md),
[Color Edit and music](COLOR_EDIT_AND_MODS.md) and [balance study](ULTIMATE_BALANCE.md).

The current Linux build uses a fixed 16:9 canvas. Ultimate uses the Dreamcast selection artwork
and cursors. The value displays, rules panels, button strip, animated portrait flips and team-size
previews below are archived with the prototype.

## Screen families

Use the corresponding Dreamcast screen as the layout and lettering reference for every addition.
The existing host menus illustrate how to build a new page from the original elements at runtime.

| Surface | Elements to preserve | New content |
|---|---|---|
| Disc Setup | Magenta bands, raised frame, tilted heading, enlarged green selection and contextual controls | Two disc indicators, browser, copy progress and ready screen. All graphics are drawn before the first import |
| Main menu | Blue stone relief, two arcs of silver ovals, color per mode, enlarged active oval, center description | Six local entries and the foreground title treatment. Add Online Mode as the fourth entry on the top arc when available |
| [Online Mode](GAME_MODES.md#online) | Network page lettering, lobby window, focus and contextual prompts | Quick Match selected first, Player Match second. Show rules and elapsed time during search or a large, readable code in a private room |
| Arcade, Versus and Training | Parent menu typography, borders, row spacing, focus and transitions | Selectable ovals for MVC2 Original, Ultimate and, in Single Player, Secret Factor |
| Character select | Rotating globe, portraits in their Dreamcast order, side cards, fighter sprite, angled name ribbon, clock and cursors | Confirm the third assist to finish. Only show an exit dialog if the other player would lose picks |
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

<a id="ratio-layout"></a>

### Archived widescreen selection study

Keep the 56 portraits in [home order](../src/ef05_card.c) and use the
[Dreamcast positions](../src/ef05.c) as the reference. The 854 × 480 canvas adds 107 logical
pixels on each side of the original playfield. The prototype proposed a 130% portrait grid
centered at x = 427, with each player's group shifted outward by up to 107 pixels.

Move each fighter sprite, card stack, name ribbon, assist panel and readout together at their original
scale. Keep the sprite fully visible in its widest pose. Original
does this since v0.2.2: each group moves 107 pixels on the finished picture, so its perspective stays the
same and the ribbon reaches the screen edge. The globe stays centered, even with one player.
[The renderer](../ports/port/render/rd.h#L10) already adds the canvas offset once.

Scale portrait sizes and spacing uniformly around the grid center. Keep the globe round. Fit all eight
rows below the title and timer with room for the bottom row to turn. Check the largest fighter previews,
long names, two adjacent edge cursors and an open assist panel opposite an active cursor. Limit the extra
focus enlargement first. If necessary, reduce the grid to the largest size that clears all of these
elements. Both percentages are starting points for live testing.

### Character select and Color Edit labels

| State | English screen copy | Behavior |
|---|---|---|
| Color Edit | `RYU`, `COLOR 03`, `PICK WITH`, `HEAVY PUNCH` | Show the match glyph alongside the action. Use arrows on the current color inside the editor. A normal pick goes straight to the appropriate color. |
| Extra unavailable | `LOCKED` and `UNLOCK IN SECRET FACTOR` | Keep the previous draft. Never write an extra color over 03 or 04. |
| Editing | `ORIGINAL`, `PREVIEW`, `SWATCH 03`, `BANK 1 / 1` | Show the same pose twice. A color selects a whole outfit. A swatch edits one entry in its current bank. |
| Footer | `APPLY`, `COMPARE`, `SAVE`, `BACK` | Use the correct glyph for each action on the active device. Keep the lower right logo clear. |
| JWong 2022 | `7 / 7 PTS`, `LEAVES 2 PTS` | The counter shows the current balance. The forecast stays on the inspecting player's side. The reverse carries only the cost. |
| Ultimate Mode | `TEAM OF 3`, `SOLO ONLY`, `NO ASSISTS` | The reverse carries the general team rule. The side readout accounts for teammates and actual assist types. |

The editor has three rows of five swatches with up to 15 editable entries per body bank. Protect entry
zero and alpha. Show 0–15 beside each eight-segment meter with partial fill. A single sample pose cannot
show every palette entry. Check the actual bank and pose coverage before deciding which entries to disable.
The [color reference](https://steamcommunity.com/sharedfiles/filedetails/?id=3342832273) illustrates
the six action choices. Use the player's Dreamcast data as the final authority. See the
[palette mapping and footer](COLOR_EDIT_AND_MODS.md#palette-actions).

<a id="portrait-motion"></a>

### Portrait motion in Versus

The front is always the ordinary portrait on entry. The back has one large centered value inside the
existing gold border. Use a dark blue face for JWong and a violet face for Ultimate. Use distinct numbers and side text in both modes. Give the piece a short beveled side so the turn reads clearly without hiding its neighbors.

| Trigger | Proposed timing at 60 Hz | Result |
|---|---|---|
| Focus moves | Immediately | Update the side readout. Leave the face visible while the cursor travels. |
| Focus settles | After 18 frames | Turn over 10 frames, hold the back for 42 and return over 10. Do this once per visit. |
| Pick during the turn | Same input frame | Process the intended color and legal pick immediately. End the visual effect without delaying the next step. |
| Both sides idle | After 6 seconds, then at most once every 8 seconds | Briefly reveal one unoccupied tile away from both cursors and adjacent tiles. Cancel on input. Skip if no safe tile is available. |
| Reduced motion | Always | Keep the portraits still and put the value in the local readout with the forecast. View Rules recalls the details on demand. |

These timings are starting values for playtesting. Never depend on seeing a turn to read a restriction.
The occupied tile, assist picker, review and imminent time limit take priority over idle cues.

**Geometry.** A rotating square of width 1 and depth 1 can span 1.414 widths at 45°. Start with depth
0.15. Its maximum orthographic width is about 1.011, before perspective and focus scaling. Test the
actual projection on the globe. Keep the front, reverse and beveled edges in one local transform. Correct
the reverse orientation so the number reads left to right. Keep both cursor frames facing the camera.

**Shared focus.** Two players may request different turns in the same frame. Two requests on one fighter
share one turn and one scale, with a split outline and both player labels. Never put a changing budget,
personal eligibility or assist permission on the shared reverse. Mark a one-sided rejection at that
cursor. Keep the portrait available to the opponent. See the [Versus examples](GAME_MODES.md#selection).

**Code review for later implementation**

- [sel_join.c](../src/sel_join.c) keeps the globe centered from the start. Anchor each player's
  readout to the safe frame and the tile to the globe, including during a late join.
- [select.c](../src/select.c#L606) processes both sides before display work. Combine focus requests
  by fighter ID after both updates. Keep presentation independent of the [decision path](../src/select.c#L908).
- [ef05.c](../src/ef05.c#L501) applies different focus scales to 1P and 2P. A shared focus must have a
  single deterministic scale. Avoid stacking the full native enlargement on the wider trial grid.
  [sel_cell.c](../src/sel_cell.c#L120) has a separate overlay. Make it follow the tile or hide it
  during the turn so a face cannot remain floating over the number.
- Verify simultaneous picks, both players rejecting the same ID, one player leaving a shared portrait,
  assist selection on one side, an independent Undo, a timeout mid-turn and a device swap. Compare the
  same inputs with motion on and off. The accepted teams, color indices, assist types and budgets must match.

**Mockup sources.** The Versus layout study combines the two active sides from
[Game8's selection reference](https://game8.co/articles/reviews/marvel-vs-capcom-fighting-collection-arcade-classics-review)
with the [home-order globe reference](https://raketcontent.com/mvc2_character_select_screen_full_a03669f0a1.png).
The editor study uses a static view of the local sprite study. These compositions illustrate placement and
require a comparison with live Dreamcast frames. Keep reference images out of release assets.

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
640 × 480 game coordinate system, directly under the clock, at the depth of the front health bars: fighters and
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
4. Review the final package for English copy and original assets. The local studies use screen references
   and locally composed text for comparison. Keep these review composites out of the game package.

The mockups are layout studies. The [Dreamcast title and menu reference](https://lunchbox360.livedoor.biz/archives/8284771.html),
[selection screen](https://i.imgur.com/AfajLp9.png) and
[second selection example](https://www.vizzed.com/vizzedboard/retro/user_screenshots/saves43/436855/DREAMCAST--Marvel%20vs%20Capcom%202%20New%20Age%20of%20Heroes_Jun3%2016_09_14.png)
provide context for the review. The new labels, placement and reconstructed panels still need comparison
against live game frames.
