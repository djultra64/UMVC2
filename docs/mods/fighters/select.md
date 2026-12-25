# Selection, pictures and colours

Use the [Ultimate registry](README.md) for every addition. Kyosuke (59) is immediately left of Dan. Yun (61) is in the same column, one row above the bottom. In a fully unlocked local Ultimate game the last row begins with Roll, Maki (63) and Vega (65). Servbot occupies the upper-left corner. Portraits are rendered from locally supplied files. The build contains crop coordinates, colour treatment, lettering instructions and conversion code.

## Board and borders

`FIGHTER_PLACES` reserves the eight open cells. `sel_globe_slot` swaps Servbot and Maki when Maki is visible, and Roll and Vega when Vega is visible. The same lookup maps a fighter to a position and a position back to a fighter. The visible mask is empty outside local Ultimate. A locked or missing fighter never displaces a native portrait. The collection and colour editor keep their own layouts.

`sel_grid_character` uses this mapping for both cursor movement and Random Select. Each side keeps its own availability bits. The portrait, turn angles, cursor card, border and glow all use the destination cell. `ef05_row_model` chooses its exact mesh or the adjacent one for a corner. Top and bottom rows tilt in opposite directions. `host_fighter_corner_tile` copies the destination geometry while retaining the native texture and UVs in a private model. This leaves the disc models intact for a return to Original.

The base tile has the standard purple frame. `sel_cell.c` adds the gold overlay only when all 56 playable base characters have their extra colours. The test checks the two base masks independently of the extra IDs, with the three boss bits excluded. A single colour unlock never changes an added border. The extra portraits use their own palettes. The original colour editor and save data keep their existing ID range.

## Standing figures

The two standing figures use models 177 and 178 in `DM01POL.BIN`. Each maps 184×184 texels onto a
168×215.04 rectangle. For an added character, `sel_stance_disp` multiplies the horizontal basis by
`pixel.width / pixel.height × 215.04 / 168`. A square pixel therefore needs a factor of 1.28 here.
The U edges are 40.5 and 224.5. Pivot about the stance origin at texel 128, offset from their midpoint
by 4.5 texels. Reverse the horizontal pivot for P2 because the UVs are mirrored.
Apply the optional visual size on both model axes about the feet. Row 211 maps to V = 45
in the reversed texture. Its offset from the V midpoint is `(45 - 124.5) × 215.04 / 184`
for both players. Kyosuke uses 14/15. Other fighters keep their original height.

Use the proportions of the picture that will actually be drawn. `face2_tex_set` prepares the buffer.
The texture upload runs after the model is queued and before rasterization. A simultaneous request
uploads P1 now and P2 on the next frame. Test a simultaneous switch to a base character and back on
both sides. The portraits, names and assistance panels use separate geometry.

## Pictures

Use the player's upright illustration for every portrait. In `fighter_art.c`, `load_body` reads part **1** of
`PL25_FAC.BIN`, `PL08_FAC.BIN`, `PL2C_FAC.BIN` or `PL24_FAC.BIN` once per profile. The file starts with four little-endian byte offsets, each pointing to an LZ16 stream.
Check that they are even, increasing and within the file, then require exactly 65,536 words of ARGB1555.
Part 0 is a smaller bust. Part 2 is a tilted face and is unused, including on the globe and life bars.
For an upright source pixel use `(spread(x) << 1) | spread(255 - y)`. Ignore RGB under zero alpha.

### Maki

Maki uses Servbot's cell at `(-77, -114, 143)`. Servbot moves to `(-103, 113, 126)`.
Use part 1 of PL24 for the portraits. Its two pupils are near (106, 102) and (138, 100).
Keep the eyes in the middle of the small cell and keep the two raised fingers below the
chin in the vertical panel. The versus and hyper cards face inward. The hyper crops meet
at source row 185. The ranking uses the other orientation and joins at row 175.
The source cuts through the hair and tonfa at the edges, so only the ranking uses
`win_edge` to follow their outlines. Check all three team positions against the score board.

The versus crop `(189, 5, -171, 171)` shows the red hair tie and collar above
the raised arm. The hyper retains its own crop and light. Run `linux_maki_art.py`
to verify the six costume colours on the rendered fighters, the HUD selections and
the order and lifetime of the lights.

### Yun

Cell 61 is at `(-114, -83.5, 140.5)`, above Roll when Vega is available. On the globe and HUD,
centre the crop on Yun's cap and keep the brim visible. The wide picture can include
Yang. For the versus panel use `(171, 14, -131, 131)`. This mirrored crop enlarges
the head and keeps the detached edge of the hand outside the hexagon. The hyper
and sleeve sections use the same horizontal span starting at x = 180 with width
−140. Check the seam at y = 172. Use the Y and U from RYU and the N from VENOM.
Their white runs span 12, 13 and 13 texels on the select ribbon.

Preserve the blue crown and yellow brim after the amber light is applied. The globe cell has 703 foreground colours and the red HUD cell has 371.
The Yun pack test checks the hand boundary on the full texture and the seam at
the sleeves. The mirror scenario checks the rendered cap and the clear gold band
on both sides before the versus flash.

### Vega

Vega uses Roll's cell at `(-47, -114, 156)`. Roll moves to `(-103, -113, 126)`. Use the original globe and ribbon, including the atlas column 0x24 for VEGA.
The source illustration faces left. The signed crops in `vega.c` mirror the face on the
globe and the two win segments while preserving the orientation of the cut-ins. Part 1
shows his uncovered face. For the standing sprite, resolve the actual claw and mask layers
on the idle frame before indexing the palette. Reversing the cell order partly hides the
blade. Check both players on the final, decoded textures.

The versus crop `(17, -1, 211, 211)` keeps the purple tattoo visible across the shoulder. The globe tile has 693 foreground colours and the red HUD cell has 372.
Keep colour treatment in the profile so another fighter's calibration stays intact.

### Framing another fighter

Measure the crown, pupils, chin and start of both shoulders on the upright source. For Kyosuke these are
approximately y = 6, 72, 126 and 141. The head spans x = 79–171. Set the per-profile `FighterPortrait` rectangles and letter runs.
Each rectangle below gives the starting x, top edge, signed width and height in source pixels.
Negative width mirrors the illustration before the game applies the side's own transform.

| Destination | Source rectangle | How to fit it |
|---|---|---|
| Globe | `77, 15, 99, 116` | Fill 58×58 over white inside the atlas's three-pixel frame. The model shades white to beige-grey. |
| Life bars | same head crop | Fill the whole 32×32 cell. Only the exposed background takes the cell's original colour. |
| Select card | `167, 0, -79, 256` | Put the eyes near row 72 and the chin near 128. Copy four twiddled 64×64 squares into strip q of the side's RGB565 texture. |
| VERSUS | `213, -8, -172, 182` | Allow for both sloping corners and the tighter right-hand hexagon. Keep the crown, neck and collar in view. |
| Hyper | `218, -27, -164, 200` then `218, 173, -164, 83` | Split at output row 160. The panel stretches the picture twice as much vertically as horizontally. Check the settled panel, which shows roughly rows 21–201. |
| Ranking | `-34, -20, 320, 168` then `-34, 148, 320, 108` | Each half is 128 rows. Fit the face first, then carry the shorter bust to the lower edge of the 256×256 ARGB4444 quad. |

Use the VERSUS hexagon before the lettering flashes. In the upright 128×128 textures of Ryu, Ken, Cyclops,
Cable, Strider, Guile, Dan and Captain America, typical rows are about 5 at the crown, 56 at eye level and
103 at the chin. Some have clipped hair or a hidden jaw. The chosen crop gives about 10, 56 and 94 so the
hair clears the top on both sides. In a settled 854×480 capture, the left centre slot shows almost all
128 rows and the right one shows about 116. Check both. A flare passing over a cheek moves between frames.

### Colour and storage

- Strengthen the dark contours against the four opaque neighbours before reducing. Adjust the two soft
  lighting masks in `ink_at` to the new face. Average only covered samples, then composite once against the
  destination. Store the globe bottom-up and the P1 gauge rotated 180°. Their models read U in opposite
  directions. Use the red, green and blue backgrounds for HUD cells 1, 0 and 3 respectively.
  In `tex_load_gauge`, `pl_pic_tbl` maps the three assist types to these cells. Test each type from the
  assist menu, independently of team order. Cell 2 contains the name. Costumes share one portrait.
  Use 5 red, 5 green and 4 blue bits for covered pixels on the card, tile and HUD before packing RGB565.
  This gives roughly 800 colours on the tile and 440 in a red HUD cell (the reference medians are 742 and 404).
- Measure foreground brightness on the decoded RGB565 hexagons. For each row, take the median RGB of the
  first eight pixels across the eight originals. Inside the hexagon keep pixels whose absolute channel
  differences from this background sum to more than 80.
  Using 0.299 R + 0.587 G + 0.114 B, the eight references give median 5th, 50th and 95th percentiles near
  76, 161 and 218. The new hexagons preserve the source chroma through the hatching and
  soften the amber light on cool colours. Keep the existing amber ramp for the individual hyper.
  In the 128×128 panel, `versus_streak` layers broad gold and orange streaks with different
  widths and slopes. The light is strongest at the left edge of the source texture. The game
  mirrors the left team's portraits. Compare the breaks between bands above the shoulders,
  especially next to Yun's cap and Kyosuke's hair, after VQ compression and mirroring.
  The 256×256 individual hyper keeps its own background.
  Before compression, `soften_versus` filters the composited RGB565 channels
  horizontally and vertically with weights 1, 4, 1. It reuses the compression scratch buffer.
  The team hyper uses the same small portrait. The HUD, globe and select strip use separate images.
- `host_fighter_prepare_art` starts the registered picture handler for each valid ID. `begin` creates a low-priority worker with its own buffers and state. A failed thread start uses synchronous conversion. `picture` waits for completion and requires the face strip, standing sprite and complete picture file before showing the cell.
- `pic_make` creates three LZ16 parts containing the HUD cells, 256×256 VQ565 hyper and 128×128 VQ565 VERSUS picture. `streak` computes the backdrop. `prepare_gauge` reads the player's CABLE, RYU, SAKURA, AMINGO and VENOM plates on the game thread before portrait conversion. `name_cell` centres their white masks on Cable's striped background. The centre has two 32×8 sections, one blank column between letters, eight columns per letter and three for I. The compact font still covers incomplete data or a name that does not fit. The standing sprite comes from the character's own PAK and stance entry. Each added ID uses exactly these three streams, even above ID 63.
- `select_name` assembles the 32×256 name ribbon from the common select atlas with the profile's column and run pairs. Choose by stroke weight across the word. Both K letters in KYOSUKE and the one in MAKI use SAKURA. MAKI uses AMINGO for the other three letters. Centre the word between RYU's gold ticks and use the cyan band for spacing. VEGA keeps its complete original column. The name can contain up to twelve letters. `face_tex_set` uploads the ribbon and face strip. `face2_tex_set` uses the standing sprite. The win texture has its own output routine.

## Checks

Run `python3 -B ports/tests/scenarios/linux_fighter_names.py GAME DATA` to check the live textures on both sides. The scenario loads original characters to compare letter masks and the striped bands, then checks both teams with the four additions and two unchanged original names.

Use `ports/tests/scenarios/linux_kyosuke.py` and `ports/tests/scenarios/linux_vega.py` with managed data. The selection cases inspect the visible tile and the gold overlay in Original and in three Ultimate unlock states. Check both sides, both partners, the cut-in, the ranking screen and a team with another added fighter. Remove an input in a temporary copy and verify that the remaining cells stay in place. Compare an Original scene against a run with no extra source. Keep both captures outside the distribution.
