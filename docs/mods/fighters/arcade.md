# Arcade and Secret Factor for a new Ultimate fighter

Start with the [registration guide](README.md). The CPU and the player share the same converted
image, move IDs, collision checks, resource costs and team rules. Kyosuke is the first example.

## CPU profile

1. In the new character's game module, define `const FighterCpu example_cpu`. The first three
   fields give close, approach and grab distance in engine world units. Measure them against
   standing, crouching and airborne opponents. Set the finisher's meter cost, or zero if absent.
   The final field is an optional callback for hit confirms.
2. Declare the symbol in the host profile and set `.cpu = &example_cpu`. Adding the key to
   `ULTIMATE_FIGHTERS` exports both the install routine and the CPU profile. Keep
   `fighter_cpu.c` linked into the DC program module. The interpreter calls it from that module.
   Check the unstripped executable and generated stubs when adding another bridge symbol.
3. Build the native command lists for the tactics in `ports/port/include/fighter_cpu.h`.
   The order matters. The neutral table, follow-up table and event responses in
   `ports/port/sdl/fighter_pack.c` illustrate the five converted CPU parts. Replace the move
   operands with the IDs in your character's own header. Use a safe neutral list for unsupported
   tactics. Every list must finish or return to its caller. Keep level 8 for walk-only behavior.
4. `fighter_arcade_cpu` enables the profile for the active CPU fighter in local Ultimate Arcade.
   A replacement automatically inherits point duties. Reserves continue to use the assist and
   entry routines. A profile without a tactical table falls back to its native script choices.
   `fighter_decision` collects distance, enemy stance, attack state, difficulty, life, meter and
   partner availability. `fighter_cpu_choose` consumes the interpreter's existing roll. It can
   approach, block, punish an air approach, start a combo, use a special, call a partner or tag.
5. In the confirm callback, verify the victim is alive, in damage reaction and hit by this fighter.
   Check the move, contact flags and guard result. Request legal inputs through the normal command
   path. Return zero when the interpreter should resume. Avoid writing the opponent's health,
   hit reaction, position or combo count. Kyosuke confirms a light hit into down + heavy punch,
   follows the launcher into a super jump, and uses a shorter chain at low difficulty. Higher
   levels can finish with Genei Kick or spend a bar on Double Genei Kick.

## Selection and ownership

The eight stable IDs 59–66 map to bits 0–7 of the additional purchase mask. Never recycle an
ID when a profile is missing. `host_fighter_available()` checks installed data and portraits for
the shop. `host_fighter_select()` combines those checks with local Ultimate eligibility and the
saved mask, or temporary access when Unlock All is active. Both player and CPU selection use
the resulting cells. Keep this separate from the roster used by Original and network matches.

The native Arcade draw uses two 32-bit masks. Tickets 59–63 select IDs 59–63. During normal
encounters, tickets 24–26 select IDs 64–66. Abyss bypasses the draw. Record defeated opponents
through `fighter_ticket` and restore IDs with `fighter_draw_id`. On a fresh boot the game's
random stream can repeat the same opening trio. When extra cells are present the first opponent
draw mixes in the selection frame, keeping the same two rolls per attempt. The input timing
remains reproducible in scripted play.

With Unlock All off, the shop rotates the right-hand card between native offers and unowned
installed profiles. It shows an addition immediately when the regular slot is empty. Supply
a short display name and a `FighterPictures.icon` renderer for the purchase and collection
views. An extra costs 2,000 points. Revalidate the ID, profile, ownership and balance at
confirmation. Save the debit and the new bit together. Removing local data hides that fighter
until the files are restored. Reset clears the purchase bits even for absent profiles.

## Save format and budget

The main VMU system payload stays at 0x728 bytes. The low four decimal digits stay in the native
points field. Byte 0x33 identifies the extension with 0xd3, byte 0x6ee stores the number of
10,000-point groups and byte 0x6ef stores the additional purchase bits. Load older, unmarked
saves with both new values zero. Preserve existing export files and base masks. Only the main
system file carries the extension. Back up the profile before running an older build.

`session_fight_tick` counts active combat once per display tick, outside the turbo loop.
`win_pts_add` waits for a team result. `session_fight_points` consumes elapsed ticks once.
A repeated result or write retry cannot add a second award. See the
[budget calculation](../../GAME_MODES.md#saving) before changing prices or the board capacity.

## Verification

Build Linux with `MVC2_LINUX_TESTS=ON`. Run `fighter_cpu`, `fighter_roster`, `fighter_loader`,
`secret_shop`, the session tests and the profile tests. The shop test buys all available
items under 100 price seeds for each of five installation and access combinations.
Use a temporary profile and the player's own managed data for the full scenarios.

```sh
python3 -B ports/tests/scenarios/linux_kyosuke.py GAME DATA
python3 -B ports/tests/scenarios/linux_vega.py GAME DATA
python3 -B ports/tests/scenarios/linux_yun.py GAME DATA
python3 -B ports/tests/scenarios/linux_maki.py GAME DATA
python3 -B ports/tests/scenarios/linux_secret_factor.py GAME DATA
python3 -B ports/tests/scenarios/linux_profile.py GAME USA_DISC
python3 -B ports/tests/scenarios/linux_ultimate_arcade.py GAME USA_DISC
```

The Secret Factor scenario buys through the real menu, restarts, checks the locked and owned
cells, and varies menu timing to draw each extra fighter on a CPU team. It observes an assist, all five contacts
from launcher through the four air normals, hyper meter payment, a 13-hit Final Symphony, a low-life tag and a reserve
taking over after a KO. Vega's close-range test covers his seven-hit air chain, short hop,
roll cancel and Scarlet Mirage KO. Backing away and blocking exercises Sky High Claw
and the one-bar Rolling Izuna strike. Yun's test repeats a draw with his cell locked
and then owned. It checks his launcher and his conversions with one and three bars,
including the shoulder cancel, Rengeki and You Hou. The Maki draw tests ticket 63,
one-bar Ajisai and Genko into a two-bar Ajisai. Buying all four leaves the extra mask at
`0x55`. An older card with Kyosuke, Yun and Vega keeps `0x45` until Maki is purchased.
The scenario also measures single-fight awards in both rulesets. For another
fighter, add corresponding traces for its own confirms, low meter, blocked attacks and missed
moves. Check an opening team, a later team, missing files and the native boss round separately.
