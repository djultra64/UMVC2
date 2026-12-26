# Adding a fighter to local Ultimate

The host builds each additional fighter from the player's local files. The public build contains the importer, conversion rules, combat code and tests. Keep disc images, extracted files, converted player data, textures, recordings and captures out of the repository and distribution.

Kyosuke has runtime ID **59**. His source file number is hexadecimal `25`, or decimal 37 in CvS2's indexed tables. Yun uses runtime ID **61** and source number `2C` (decimal 44). Maki uses runtime ID **63** and source number `24` (decimal 36). Vega (Claw) uses runtime ID **65** and source number `08`. These numbers refer to different games. The only playable additions are the entries compiled into `ULTIMATE_FIGHTERS` that pass the local file and picture checks.

## Register one profile

1. Choose an unused stable ID from the table below and a unique C identifier for the key. Keep the ID in the character's header. Leave gaps when an earlier entry is missing.
2. Add the key to `ULTIMATE_FIGHTERS` in `ports/CMakeLists.txt`. For a hypothetical key `example` the line would be `set(ULTIMATE_FIGHTERS kyosuke vega yun maki example)`. CMake compiles `ports/port/sdl/example.c`, generates the catalog and exports `example_tbl_set` and `example_cpu` from the DC module. Add any separate host converter source to the build as well.
3. Define `const FighterDef example_fighter` in that profile. Supply the key, display name, file names and exact sizes, converter, installation function, art handler, optional sound handler and all movement and combat values. Use the same hyper cost function for the input, the flash and the profile’s optional delayed-hyper cost. The layout is in `ports/port/include/fighter_roster.h`. Use `ports/port/sdl/kyosuke.c` to check the units and field order.
4. Implement `example_tbl_set(PLAYER_WORK *)` in `src/s_example.c` for the host DC build. Install the full action table and set up the character's local state. Give the move code, converter and CPU one shared set of attack and command IDs. Check that the local state fits `PLAYER_WORK.tlocal`. A projectile must validate its owner, including the owner's fighter ID.
5. Add the new required source files with their sizes and categories to `cvs2_rows` in `ports/port/dc/dc_vfs.c`. Increment `vfs_cvs2_table_version` when the set grows. Keep all stage models, textures, variants and audio in the import. Update the launcher completion check, `ports/tests/test_vfs.c`, `linux_setup.py` and `linux_appimage.py` together. Check a clean install and an upgrade that reuses disc 1 and asks for disc 2. Secret Factor controls local Ultimate fighter access only. It must never hide the stages.

| Runtime ID | Reserved column, row | Audio key |
|---|---|---|
| 59, Kyosuke | 0, 1 | 0x70 |
| 60 | 7, 1 | 0x71 |
| 61, Yun | 0, 6 | 0x72 |
| 62 | 7, 6 | 0x73 |
| 63, Maki | 0, 0 | 0x74 |
| 64 | 7, 0 | 0x75 |
| 65, Vega | 0, 7 | 0x76 |
| 66 | 7, 7 | 0x77 |

These are the eight free cells of the current 8×8 home board. `FIGHTER_PLACES` provides their positions and cursor angles. The selection globe swaps Maki with Servbot and Vega with Roll when each addition is visible. Their displayed coordinates are (1, 7) and (2, 7). Only the Ultimate globe uses these swaps. See [selection](select.md) for the inverse cursor lookup. A ninth addition needs a new board or paging, a larger draw pool and a review of the audio key range. The eight positions are independent of the six players in a match.

## Set the source pixel proportions

Declare `FighterDef.pixel` as the displayed width and height of **one** pixel in the source sprite. Both numbers must be positive or registration fails. Check the source game's draw routine for each new fighter. The size of the image and the spacing of world positions do not determine this ratio.

For CvS2, look up the source ID in `pl_spr_x1_tbl`. Its value becomes `square_flag` in `pl_sub.c`. The draw path in `obj_disp.c` doubles both axes when the flag is clear, and doubles only Y when it is set. Kyosuke, Vega, Yun and Maki all have the flag clear and use `.pixel = { 1, 1 }`. An image drawn at 1× horizontally and 2× vertically would use `{ 1, 2 }`.

Check the initialization code for projectiles, helpers and detached parts separately. For example, PL03 uses 1×2 for the body and `pshl03.c` clears `square_flag` for a 2×2 effect. The current renderer expects one ratio per sprite bank. If a bank mixes ratios, add an explicit override for the affected sprites and a test that draws both densities together before enabling the fighter.

Keep the source cells, offsets and stance texture at their original resolution. Combat looks up the bank that owns the sprite, including separate actors, dropped items and trails. It applies the ratio to the horizontal projection before pose and camera zoom. Keep positions, contact boxes and gameplay scale in engine units. Selection [uses its own model transform](select.md#standing-figures). The original roster keeps the native 7:9 pixel in combat.

### Tune a fighter’s visual height

Use the optional `FighterDef.sprite_scale(group, animation)` for a uniform visual adjustment.
The default is 1. A callback receives the displayed sprite’s animation, so a body and its
trails can share one size while separate actors and projectiles retain theirs. The stance uses
group 0, animation 0. Apply the same multiplier on both axes and keep `PLAYER_WORK.scale`
unchanged. Gameplay uses that field for collisions.

Kyosuke uses 14/15 for his body and the three Genei Kick arcs. His nominal combat pixel
is exactly 2×2. Ground lightning, projectiles, Hinata and Batsu keep their own size.
Use both player sides to compare the complete idle cycle with Ken. Kyosuke should remain
visibly taller. Verify the feet, grabs, projectile origins and selection stance.

## Build and load

The 32-bit host scans once at startup. It looks for extracted CvS2 data and for a CHD, GDI or CUE set in `mods/fighters` or `mods/stages`. The current `FighterSrc` contract carries the picture, animation and contact files. A converter takes only its declared sources and an output buffer. It must validate every offset, keep the result within `FIGHTER_IMAGE_MAX` and return its actual length in `FighterStats.size`. Provide a diagnostic on failure. A different source format needs its own reader.

Each profile owns an immutable converted image. As the match loads, `host_fighter_data` makes a separate writable copy per player because the engine relocates pointers and modifies some data. A mirror match can share pictures and sound, never these writable buffers. The disc program address for an addition stays zero. A regular fighter still loads its own program, even on the same team.

The shared engine still implements movement integration, contact detection, damage, camera, teams, audio playback and rendering. Put a character's values directly in its profile. For an existing fixed-size table, use `FIGHTER_FIELD` for a profile field or `FIGHTER_ROW` for a computed value. Validate the ID before any indexing, shift or file request. Never read a base character's entry to supply a missing move or parameter.

If the fighter keeps a private motion history, register a function at `TBL_DELAY_INIT`
(slot 27 of the host table). At the start of a teammate's hyper, clear only the
pending command history for a delayed hyper. This mirrors the engine's reset of
`com_w`. An unfinished motion must never carry into a later hyper. Preserve the
requested reserve in `atck_level` when accepting a snapback. Check both assists on
both sides, with both teammates alive.

- [Maki](maki.md) covers PL24, her running attacks, wall moves, command throws and layered effects.
- [Yun](yun.md) covers PL2C conversion, target chains, cancellable moves, throws and Yang's lifetime.
- [Vega](vega.md) covers per-frame layers, two hit banks, charge input, wall movement, team actions and presentation.
- [Kyosuke combat and animation](moves.md) covers player data, throws, reactions, CPU commands, effects and contact tests.
- [Selection and pictures](select.md) describes the per-ID cache, local portrait treatment and locked and unlocked borders.
- [Audio](audio.md) describes bank remapping, events, memory and the missing-bank path.
- [Arcade and Secret Factor](arcade.md) covers tactical decisions, hit confirms, shop access and purchases.

## Preserve the mode boundary

`host_fighter_select` enables complete, owned entries in local Ultimate Arcade, Versus and Training. Unlock All temporarily grants access to every complete entry. Use the session rule for this decision. The Arcade boss can temporarily suspend Ultimate combat adjustments while a selected fighter stays on the team. MVC2 Original, demos and network play keep the standard roster.

Keep `load_type` and `pl_type` equal to the stable fighter ID through character select, team order, assists, tags, rematches and CPU assignment. The ordinary unlock and colour masks remain in the original save format. The added cells use a separate mask. Random Select visits the available board cells. The Arcade CPU uses temporary draw tickets and maps them back to IDs before creating a team. Slots 24–26 are reserved for the three boss forms in the boss round.

## Verify a change

Run the 32-bit Linux build with `MVC2_LINUX_TESTS=ON`. The synthetic `fighter_roster` and `fighter_loader` tests check simultaneous profiles, independent buffers, invalid definitions, missing files and mode changes. `fighter_pack` and `fighter_audio` exercise the converter and sound format. Add specific tests for the next profile.

For a local integration check, use an unstripped build with `umvc2` and `libSDL3.so.0` beside each other. Pass the directory containing the managed `fighters` and `sounds` directories as `DATA`.

```sh
python3 -B ports/tests/scenarios/linux_kyosuke.py GAME DATA
python3 -B ports/tests/scenarios/linux_vega.py GAME DATA
python3 -B ports/tests/scenarios/linux_yun.py GAME DATA
python3 -B ports/tests/scenarios/linux_maki.py GAME DATA
python3 -B ports/tests/scenarios/linux_maki_art.py GAME DATA
python3 -B ports/tests/scenarios/linux_fighter_aspect.py GAME DATA
python3 -B ports/tests/scenarios/linux_fighter_height.py GAME DATA
python3 -B ports/tests/scenarios/linux_selection_aspect.py GAME DATA
python3 -B ports/tests/scenarios/linux_secret_factor.py GAME DATA
```

For a new profile, record the measured X and Y factors for the body and the effects in `ports/tests/test_fighter_catalog.c`. Use the body values twice if there are no separate effects. This disc-free test checks every compiled entry and fails if either reference is missing or disagrees with the profile. Add both orientations to the fight test and a source reference to the selection test. Check at least one detached part or partner where applicable. The `sprite_grid` test covers mirrored cells, zoom, skew and the 2016-line GPU output.

The scenario selects through the cursor and uses temporary saves. It checks the frame, ID and program address, a team with Ryu, entry and idle timing, dash phases, throws, launcher, kicks, partner hits and cleanup. The Vega scenario checks equipment, the wall moves and team transitions. The Yun scenario checks input strengths, supers, concurrent partners, resets and the cell above Roll on a fully unlocked board. Exercise both sides, short and tall opponents, a mirror, a team with another extra, a missing input, the Arcade CPU, a return to Original, and every ID above 63. Inspect hit timing as well as the final combo count.

Check independence with a disposable copy of managed data and teams without Ryu. Startup validates the full base game. After that check, watch the `PL00` files for opens from the first menu through a full match. Kyosuke should load his own images and voice, complete Final Symphony and return to idle without reading a `PL00` file.

The optional test override `MVC2_FIGHTER=key:0,3` assigns the named profile to two interleaved works in a local Ultimate match. A bare key targets work 0. The override obeys the same eligibility checks. Leave it unset when testing cursor selection and the shipped configuration.
