# Ultimate Marvel Vs. Capcom 2

Build the 32-bit x86 port for [Windows](#pc-windows-msys2-mingw32) or
[Linux](#linux-32-bit-x86). To play a release, follow the [player guide](port/dist/PLAYING.md).

UMVC2 builds on [gibletto's decompilation and PC port](https://github.com/gibletto/mvc2-naomi-dc).
The PC runs the Dreamcast game's C code with host implementations of the console services.
The [architecture overview](#how-it-fits-together) explains how these pieces interact.

- **[Local Ultimate](#local-ultimate-rules)** supports the 56 returning fighters and four
  newcomers in Arcade, Versus and Training. [Secret Factor](../docs/GAME_MODES.md#saving)
  tracks purchases and points across local matches.
- **[Online Mode](NETPLAY.md)** connects Windows and Linux builds of the same release
  using MVC2 Original. The [game ID](port/tools/game_id.py) depends on the game sources.
- **[Widescreen](../docs/validation/linux/WIDESCREEN.md)** extends the picture to 854 × 480
  while keeping the original camera, movement and collision rules. Versus and Training
  share the [stage list](port/dist/PLAYING.md#stages).
- **[Customization](../docs/COLOR_EDIT_AND_MODS.md)** includes remappable controls, Color Edit
  and music replacement for six screen themes and 31 stage and boss tracks.

## Playing

- **Windows.** Unpack the Windows ZIP into a writable folder and run `umvc2.exe`.
  Keep `SDL3.dll` and `libwinpthread-1.dll` beside it. The game runs on 64-bit Windows 10
  (version 1903 or later) and Windows 11.
- **Linux.** Unpack `umvc2-linux-VERSION.tar.gz` into a writable folder and run `umvc2-VERSION-i686.AppImage`.
- **Scoreboards and lights:** [OSC.md](OSC.md) sends the fight's state over the network.

Disc Setup imports the USA Marvel vs. Capcom 2 disc (about 210 MB) and the Japanese Capcom vs. SNK 2
disc (about 57 MB) into `data` next to the executable or AppImage. Both are required. Keep `data` and you
can play without the source images. [PLAYING.md](port/dist/PLAYING.md#first-start-your-discs) covers
`--disc`, `--cvs2-disc`, `--prepare`, `--setup` and `--setup-cvs2` on both systems. On Windows,
`umvc2.exe` is a windowed program, so pipe or redirect its output to see progress from `--prepare`.
For each game choose one of the following formats.

| What                                   | Example                                                 |
|----------------------------------------|---------------------------------------------------------|
| a CHD                                  | `Marvel vs. Capcom 2 (USA).chd`                         |
| a GDI with its tracks                  | `disc.gdi`, `track01.bin`, `track02.raw`, `track03.bin` |
| a CUE with its BINs (Redump's set)     | `Marvel vs. Capcom 2 (USA).cue` and its three `.bin`s   |
| track 3 alone, raw or as an ISO        | `Marvel vs. Capcom 2 (USA) (Track 3).bin`, `mvc2.iso`   |
| the files already extracted            | `1ST_READ.BIN` and the rest                             |

Disc Setup copies the required files once. For extracted files, keep each game in its own directory.

RecompLauncher handles updates for managed installations. The standalone Linux AppImage can install signed updates.
**Online Mode → Check for Updates** opens the releases page in your browser on Windows.
Download the new zip, quit the game and back up the folder. Extract the zip elsewhere and copy
the contents of the versioned folder beside your current executable, skipping the sample `umvc2.cfg`.
Keep `data/`, `mods/`, `savegame.bin`, `umvc2.cfg` and `umvc2_colors.json`.
See [Upgrading](port/dist/PLAYING.md#upgrading) for older installations.

Sound: the game's own sound driver runs on an emulated ARM7 and DSP, and the port decodes the Dreamcast's ADX music.
`MVC2_SOUND=0` turns sound off and `MVC2_WAV=file` records it.

Library routines the port doesn't have yet are stubs that say so in the log (`port/tools/gen_host.py`).

## How it fits together

- `CMakeLists.txt` compiles the decomp's C as it is (`MVC2_DECOMP`), for the Dreamcast (`TARGET_DC`, with `src/dc`).
  `port/include/port_prefix.h` stands in for SHC's built-ins. The program becomes one object (`dc.o`) with a single
  global name (`dc_program`).
- `port/tools/gen_host.py` finds what a program uses that nothing defines: data loaded from your ROM or disc at
  start-up, fixed buffers, and stubs for library routines the port doesn't have yet.
- `port/naomi/` is the board: main RAM at its address (0x0C000000), interrupts, and the port's versions of Sega's
  library routines.
- `port/dc/` is the Dreamcast's extra parts: loading `1ST_READ.BIN`, the disc (gdFs) over a folder, Shinobi, the
  memory card and the ADX decoder.
- `port/snd/` is sound: the AICA's ARM7 and DSP running the game's sound driver, and Sega's sound libraries on top.
- `port/sdl/` is the front end (`start.c` finds the disc and reads `umvc2.cfg`).
  `port/sys/` runs the game as a coroutine and makes division by zero give 0, like SHC's code did.

## PC (Windows, MSYS2 mingw32)

It's 32-bit, because the game stores addresses in 32 bits. You need `mingw-w64-i686-gcc`, `-cmake`, `-ninja`,
Python 3, mingw-w64's winpthreads and SDL3. For SDL3, use MSYS2's `mingw-w64-i686-sdl3` if it still has one,
or the `i686-w64-mingw32` folder from libsdl's `SDL3-devel-VERSION-mingw.tar.gz`, passed as
`-DCMAKE_PREFIX_PATH=FOLDER`. From this folder:

    cmake -G Ninja -B build -DCMAKE_C_COMPILER=gcc
    ninja -C build
    build/umvc2.exe [FOLDER]

The game's C, symbols and pointer tables come from the folder above. To use a separate checkout of the decomp, pass
`-DMVC2_DECOMP=FOLDER` and make its tables with `tools/pointers.py` (and `PROGRAM=dc`).

`cmake --install build --prefix FOLDER` makes a folder to play from, with `PLAYING.md` and a sample
`umvc2.cfg` from `port/dist` (an existing one is kept). The Windows release includes `umvc2.exe`,
`umvc2-relay.exe`, `SDL3.dll` and the winpthreads runtime (`libwinpthread-1.dll`).
You can also cross-compile the 32-bit Windows build on Linux with mingw-w64.

### Speed

The game runs at 59.94 fps, the Dreamcast's rate, whatever your monitor's refresh rate. A timer paces the game;
vsync only lines each frame up with a refresh. `rate` in `umvc2.cfg` changes the speed and the sound together:

- `dc` (the default): 59.94 fps.
- `arcade`: 59.79 fps, the arcade board on a 31 kHz monitor.
- `arcade15`: 59.01 fps, the board at 15 kHz.
- or any number from 57 to 61.

If vsync would slow the game down (the display is slower than the rate), it gets turned off and the log says so.
`vsync = on` or `off` decides it yourself. For tests, `MVC2_FPS=n` sets any rate and `MVC2_FPS=0` runs flat out.

### Drawing

The GPU draws the game through SDL_GPU (Direct3D 12 or Vulkan), following the PowerVR2's rules, at your window's
resolution. In `umvc2.cfg`:

- `resolution = 1` to `12` draws at that multiple of the canvas, 854 by 480, instead (`4.2`, say).
- `aa = 2` to `4` draws that many times bigger again and filters it down.
- `sprites` sets how sprites, the HUD and text look when drawn bigger: `sharp`, `smooth`, `pixel` and `arcade` take
  their colours from the game's 640 by 480 pixels, like the console shows them. `texel` reads the art's own pixels
  at the window's resolution. At normal zoom and `resolution = 4.2` (3587 by 2016), the original fighters use
  7 by 9 output pixels per source pixel. Maki, Vega and Yun use 9 by 9 and Kyosuke uses 8.4 by 8.4.
- With `texel` and `scale = integer`, the frame is shown pixel for pixel in the middle of the window: 3587 by 2016 if
  the screen is that big (a 4K screen has bars above and below), else the largest whole multiple of 854 by 480 that fits.
- `texel_grid = shared` (the default) puts sprites with the same pixel spacing on one grid, so a character's parts meet
  with no slivers or gaps. `object` gives each sprite its own grid. [SPRITES.md](SPRITES.md) shows it in pictures.
- `hud` sets how the timer, gauges, words and menus look: `arcade` (the default) uses the game's own 640 by 480
  pixels as blocks, `smooth` filters them like the game does, and `sharp` draws them like sprites.

If SDL_GPU can't start (no Vulkan or Direct3D 12), OpenGL draws the game instead
(`port/render/rd_gl1.c`, `port/sdl/gl_sdl.c`). It draws at the same sizes, but without `aa`, `sprites` or `hud`.
`renderer = gl` picks it.

`renderer = soft`, or neither of the above starting, draws in software at 854 by 480 on all the CPU's threads
(`MVC2_RDTHREADS=n` sets the count; the picture is the same either way). `render =` in `umvc2.cfg` sets its quality,
and `MVC2_RDQUALITY` overrides that for one run:

- `exact` (the default) follows the PowerVR2 pixel rules.
- `fast` uses the nearest texel and one mip level per triangle.
- `lite` uses integer arithmetic and keeps texture smoothing. Combine it with `fast` for nearest sampling.
- `half` renders at 427 × 240 and doubles each dimension to fill 854 × 480. Small text and sprites lose
  detail. It can also be combined with `fast`.
- `nofog` disables fog.
- `nosort` skips per-pixel sorting for translucent triangles.

### Build options

- The front end uses SDL3 (`SDL3.dll` next to the executable). `-DMVC2_SDL3=OFF` builds with SDL2
  (`mingw-w64-i686-SDL2`) instead, software drawing only.
- If the GPU can't start, the game says why and falls back to OpenGL or software. Test runs draw in software unless
  `umvc2.cfg` names a renderer.
- `-DMVC2_FMAC=OFF` rounds the SH-4's fused multiply-adds twice (multiply, then add), like Flycast Dojo. It's for
  checking against Fightcade replays. The default rounds once, like the real board.
- `-DMVC2_RAM_BASE=0x0A000000` puts the game's RAM there instead of at 0x0C000000, for a machine that can't use that
  address. It must be a multiple of 64 KB and clear of 0x0C000000-0x0E000000.
- `-DMVC2_RAM_SIZE=0x01000000` maps only the Dreamcast's 16 MB (the default is 32 MB).
- `-DMVC2_STAGE_DEBUG=ON` adds environment test aids for the 16:9 stages (`MVC2_SKIPTO=n` plays `MVC2_PRESS` up to frame n and then hands over to the player; `MVC2_TESTX` puts the fighters at given x from a
  given frame, so it changes the game's state; `MVC2_CAMLOG`, `MVC2_SKIP`, `MVC2_STAGEDUMP`, `MVC2_SIDEFILL=0`, `MVC2_BGMAGENTA`, ...;
  see `port/game/stage_wide.c` and `port/nl/nl_obj.c`; with a Capcom vs. SNK 2 (Japan) image in `mods/stages/` or named by
  `MVC2_STAGE_DISC=FILE`, the stage review includes the eleven imported stages, starting at `MVC2_STAGE=17` for Aomori). Off by default: a normal build reads none of them and must not
  be used for netplay when they are set.

### Test runs

Test runs show no message boxes and run flat out unless `MVC2_FPS` is
set.

- `MVC2_FRAMES=n` stops after n frames.
- `MVC2_SHOT=n,m,...` saves those frames as `shot_n.bmp` (854 by 480; on the GPU, the picture
  as the window shows it).
- `MVC2_PRESS=n:key,...` has player 1 press `start`, `up`, `down`, `left`, `right` or `b1` to `b6` at frame n.
  `n:coin` adds a coin; `n:taunt` holds the taunt's button.
- `MVC2_FRAMES_LOG=FILE` writes `umvc2-frames.log`'s lines there (a test run has none otherwise).
- Use `MVC2_VMU=FILE` to persist test progress. A missing file starts a fresh profile.
- Only `MVC2_UNLOCK` counts, not `unlock =`.
- `MVC2_CLOCK=seconds` (UTC) fixes the clocks.
- For a headless run, prepare data from both discs. To test the setup screen, supply
  `MVC2_SETUP_SCRIPT=step,...` (`wait:N`, `page:NAME`, `find:TEXT`, `pad:BUTTON` on a
  virtual controller, `key:NAME`, `shot:FILE.bmp`). `MVC2_DATA=FOLDER` puts the data folder elsewhere, and
  `MVC2_NO_SETUP=1` reads `dc =` or `disc` directly. The second import is still required.

### Controls

Keyboard:

|                | Player 1 | Player 2 |
|----------------|----------|----------|
| move           | arrows   | I J K L  |
| punch (L, H)   | A S      | R T      |
| assist 1       | D        | Y        |
| kick (L, H)    | Z X      | F G      |
| assist 2       | C        | H        |
| start          | 1        | 2        |

The first two controllers fill the player slots. Button positions below use Xbox labels. See the [family mapping and remapping guide](port/dist/PLAYING.md#keys) for PlayStation and Switch.

| Button                 |                    |
|------------------------|--------------------|
| d-pad, left stick      | move               |
| West (X), North (Y)    | light, heavy punch |
| South (A), East (B)    | light, heavy kick  |
| left or right shoulder | assist 1           |
| left or right trigger  | assist 2           |
| Start                  | start              |

So on an arcade stick the top row punches and the bottom row kicks. The six
buttons (light punch to assist 2) are its X Y L A B R. A `gamecontrollerdb.txt` next to the executable adds
controllers SDL doesn't know.

| Key                                   |                                                                   |
|---------------------------------------|-------------------------------------------------------------------|
| Main menu, Option Mode               | Game Option, Controls, Video, Music and Color Edit                |
| F3                                    | frame times and frame rate                                        |
| F10                                   | scaling: `aspect` (fit) or `integer` (whole multiples) |
| F11, Alt+Enter                        | full screen, `desktop` or `exclusive` (set in VIDEO's FULL SCREEN) |
| P, Pause                              | pause (not in netplay)                                            |
| Escape | Back in menus, cancel capture or leave local play outside the menus |
| Enter | Confirm for player 1 |

**Option Mode → Controls** includes the original Button Config screen and a page for each player. The player pages cover combat, menu, team selection and editor actions. Family detection follows the active pad and can be overridden separately for each player. The values of `p1 controller family` and `p2 controller family` are `auto`, `xbox`, `playstation` or `switch`.

The [player guide](port/dist/PLAYING.md#keys) covers the defaults. The original binding names remain valid, including `p1 b1 = key:A, pad:x`. Button names in the file are positional SDL names. On screen, the labels reflect the selected controller layout. The port keeps bindings, settings and window size in `umvc2.cfg`.

`unlock = all` in `umvc2.cfg` (or `MVC2_UNLOCK=1`) temporarily opens eligible fighters,
colors and stages. **Single Player → MVC2 Original** always uses your own collection.
Arcade and local Versus earn [shop points](../docs/GAME_MODES.md#saving) in both rulesets.

The port saves your progress in `savegame.bin` and custom colors in `umvc2_colors.json`. Both files sit next to the
executable or AppImage, or in `RECOMPLAUNCHER_DATA` when set. The save keeps the earlier 128 KiB format used by Flycast.
For first-launch migration and custom settings, see the [upgrade instructions](port/dist/PLAYING.md#upgrading).

## Linux (32-bit ARM)

For hard-float ARMv7 devices, and 64-bit ARM ones that can run 32-bit programs with an armhf set of libraries. There is
no release of it. To cross-compile from this folder, with an armhf SDL3 in `SDL_PREFIX` and this toolchain file:

    set(CMAKE_SYSTEM_NAME Linux)
    set(CMAKE_SYSTEM_PROCESSOR arm)
    set(CMAKE_C_COMPILER arm-linux-gnueabihf-gcc)
    set(CMAKE_CXX_COMPILER arm-linux-gnueabihf-g++)

    cmake -G Ninja -B build-arm -DCMAKE_TOOLCHAIN_FILE=armhf.cmake -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=SDL_PREFIX
    ninja -C build-arm umvc2

The SDL_GPU renderer is slow or fails on some of these devices' Vulkan drivers: use `renderer = gl` in `umvc2.cfg`.

## Linux (32-bit x86)

It's the same 32-bit (`i686`) build as on Windows, for a Steam Machine or any x86-64 system with 32-bit
libraries. Releases are built with `sh tools/linux/build.sh VERSION OUTDIR`, inside `tools/linux/Dockerfile`'s image
(Debian bullseye, so it needs glibc 2.31 or newer, with SDL 3.4.2). Development installs contain the `umvc2`
executable. The release archive `umvc2-linux-VERSION.tar.gz` contains `umvc2-VERSION-i686.AppImage`, with
`umvc2` packaged inside. Data, `umvc2.cfg` and saves live beside the AppImage or in `RECOMPLAUNCHER_DATA` when set.

The script uses Docker when available and falls back to Podman. Set `MVC2_CONTAINER_ENGINE` to select one.
For an existing, trusted i386 image, set `MVC2_LINUX_IMAGE` to its local name. The script will skip both the
image build and the pull. On an SELinux host with an SSHFS checkout that cannot be relabeled, the optional
`MVC2_PODMAN_NO_LABEL=1` disables label separation for this build container only.

Run the disc-free regression tests before packaging from the `ports` directory:

    MVC2_LINUX_TESTS=ON sh tools/linux/build.sh VERSION OUTDIR

For a native development build, use 32-bit C and C++ libraries and an i686 SDL3:

    cmake -G Ninja -B build-dev-linux -DCMAKE_C_FLAGS=-m32 -DCMAKE_CXX_FLAGS=-m32 -DCMAKE_PREFIX_PATH=SDL_PREFIX -DBUILD_TESTING=ON
    cmake --build build-dev-linux
    ctest --test-dir build-dev-linux --no-tests=error --output-on-failure

CTest checks repeat CMake installs in a temporary folder, GekkoNet delay with a synthetic clock,
session lifetime, local menu navigation, two-player profiles and SDL virtual controllers.
With tests enabled the packaging script also checks the archive, AppImage contents and the manual
upgrade procedure in PLAYING.md. These checks do not require a disc, display or remote server.

For a Linux regression run, prepare a private installation with the extracted USA disc and the
Japanese CvS2 image. From `ports/` set `UMVC2_TEST_DATA` to the resulting data folder for scenarios
that still use a direct USA mount. The setup and package tests use their own clean installations.

    INSTALL_FOLDER/umvc2 --prepare --disc DISC_FOLDER --cvs2-disc CVS2_DISC_IMAGE
    export UMVC2_TEST_DATA="$PWD/INSTALL_FOLDER/data"
    python3 tests/scenarios/linux_setup.py INSTALL_FOLDER DISC_FOLDER CVS2_DISC_IMAGE
    python3 tests/scenarios/linux_training_stage.py INSTALL_FOLDER "$UMVC2_TEST_DATA"
    python3 tests/scenarios/linux_selection.py INSTALL_FOLDER "$UMVC2_TEST_DATA"

    python3 tests/scenarios/linux_baseline.py INSTALL_FOLDER DISC_FOLDER --local-menu
    python3 tests/scenarios/linux_profile.py INSTALL_FOLDER DISC_FOLDER
    python3 tests/scenarios/linux_customize_music.py INSTALL_FOLDER "$UMVC2_TEST_DATA"
    python3 tests/scenarios/linux_music_decoder.py
    python3 tests/scenarios/linux_music.py INSTALL_FOLDER DISC_FOLDER --stages --ladder
    python3 tests/scenarios/linux_colors.py INSTALL_FOLDER DISC_FOLDER --extended
    python3 tests/scenarios/linux_color_matrix.py INSTALL_FOLDER DISC_FOLDER --renderer all
    python3 tests/scenarios/linux_colors_match.py INSTALL_FOLDER DISC_FOLDER
    python3 tests/scenarios/linux_colors_fighters.py INSTALL_FOLDER DISC_FOLDER --all --jobs 3
    python3 tests/scenarios/linux_intro.py INSTALL_FOLDER DISC_FOLDER
    python3 tests/scenarios/linux_media_net.py INSTALL_FOLDER DISC_FOLDER
    python3 tests/scenarios/linux_appimage.py LINUX_TAR_GZ DISC_FOLDER --cvs2 CVS2_DISC_IMAGE
    python3 tests/scenarios/linux_appimage.py LINUX_TAR_GZ DISC_FOLDER --cvs2 CVS2_DISC_IMAGE --extract

For stage work, install a separate build configured with `-DMVC2_STAGE_DEBUG=ON`. The following
scenario runs the software renderer in temporary folders. It checks both ends of the arena during
super jumps in Swamp, Garden, Clock Tower and Desert, then compares River Ice with and without
the moving floe at 36 points in its animation.

    python3 tests/scenarios/linux_stage_edges.py DEBUG_INSTALL_FOLDER DISC_FOLDER

With a 32-bit debug build, add a CvS2 disc image to check all eleven imported stages for exposed
background during camera movement and super jumps. In Aomori the test also compares the area below
the drums with and without the widescreen extensions at six points in the animation.

    python3 tests/scenarios/linux_stage_edges.py DEBUG_INSTALL_FOLDER DISC_FOLDER --cvs2 CVS2_DISC_IMAGE

For an optional recording of a stage, the video scenario drives both
players to the left wall, makes them super jump together, crosses to the right wall, repeats
the jump and returns to centre. It checks camera position, jump height and every frame for gaps before encoding
the 24-second MP4 with game audio. London and Osaka Arena each have two lighting variants.
Barentsburg runs again with the icebreaker docked. The script uses FFmpeg with libx264 and about 2.4 GB of temporary space per run. Omit
`--stage` for the full set or repeat it for selected stages.

    python3 tests/scenarios/linux_stage_videos.py DEBUG_INSTALL_FOLDER DISC_FOLDER CVS2_DISC_IMAGE OUTPUT_DIR --stage AOMORI

Compare the centre and both walls at the same times in successive recordings. Check that
props remain attached while turning, that signs are readable and that the original crowd
stays visible. For widescreen layouts, apply `stage_layout_x` to each assembly's anchor once
and keep child transforms local. Use a common coordinate mapping across shared terrain edges.

The baseline checks the first visible intro frames with new and existing profiles. It runs the fixed
widescreen picture twice and checks the title, menu edges, shared checkpoints and a saved setting.
The intro scenario plays the opening untouched for 1830 frames and compares the frames of both name
parades with their references.
Use an unstripped development install for state checks. The profile scenario checks
creation, damaged data, Arcade, VS.COM export, a purchase, reloading and retry. Run as a regular user
on a filesystem with Unix permissions. Each scenario uses disposable files.

The music decoder suite builds a temporary native library with the host C compiler and uses FFmpeg to
create short signals. The music scenario measures the mixed audio from the game. The color matrix uses
SDL dummy for software and SDL offscreen for Vulkan and OpenGL. Use `--renderer soft` on machines without
those graphics backends. The match scenario checks custom sprites in selection, during combat and on
an assist. It also checks both starting order changes and P2 controlling the Training dummy's color choice.
The fighter comparison covers the whole roster, with extra checks for locked designs, a team hyper combo,
transformations and the Servbot/Tron interaction. The two direct clients in the network scenario use
loopback with STUN disabled. They use different local files and compare checksums in rollback and delay modes.
The package scenario expects the matching .sha256 file alongside the archive. It tests the AppImage in
a different working directory. Use `--extract` to exercise the runtime on a system without FUSE.
Pass `--chd /path/to/game.chd` to verify first-run extraction in the temporary folder, compare files
with the supplied disc folder, then restart with the extracted files alone.

## Local Ultimate rules

The [rebalance guide](../docs/ULTIMATE_REBALANCE.md) covers the 56 returning fighters.
Disc Setup also installs [Maki, Kyosuke, Vega and Yun](port/dist/PLAYING.md#extra-fighters)
for local Ultimate. Imports from versions 2, 3 and 4 need the second disc once to reach version 5.

Arcade, Versus and Training use one ruleset for both sides. In Ultimate, choose three
different fighters and one assist type for each. Both reserves can assist. The combat
hooks use `ultimate_active()`, which excludes all three forms of Abyss.
See the [test guide](../docs/ULTIMATE_TESTING.md) for 32-bit native tests,
full-roster replays, Original comparisons and additional playtest cases.

## Where the game's files are

At start-up `umvc2` checks `data` beside the executable or AppImage, or `RECOMPLAUNCHER_DATA` when
a launcher sets it. It checks file sizes against `manifest.txt`. It also verifies the checksums of all
required `cvs2_` files and rejects an obsolete table. The categories include `system/`, `menus/`,
`fighters/`, `sounds/`, `music/`, `stages/`, `effects/`, `scenes/`, `online/` and `other/`.

For a missing disc the interactive setup checks the command line, then searches local folders, then asks
the player. Place images in `disc/` or use separate folders such as `disc/mvc2/` and `disc/cvs2/` for
extracted files. Setup recognizes the configured `dc` location and existing imports from `mods/stages/`
and `mods/fighters/`. The two-disc check also applies to launcher, headless and direct starts.

A file is written as `NAME.part` and renamed when done, so a stopped copy carries on the next time.

A folder on the command line or in `MVC2_DC_DISC` reads only the USA disc in place. The second disc is
still required. For direct access the folder can contain its files
(`1ST_READ.BIN` and the rest) or an image of it (a `.chd`, a `.gdi` with its tracks, a `.cue` with its `.bin`s, an
`.iso` of track 3, or track 3's `.bin` alone).

- It reads images in place, except a CHD, which it unpacks once (`MVC2_DISC_CHD=1` reads a CHD in place).
  `MVC2_DISC_FILES=1` takes the folder's files instead of an image.
- If it finds nothing there, the window says what it needs; press Enter to look again.

Either way, once the game has started a background thread reads its files into memory (177 MB), so loads never wait on
the disk. The system can take that memory back if it needs it. It doesn't change the game's timing or netplay.
`MVC2_DC_HOLD=0` turns it off, and the CMake option `MVC2_DC_HOLD=OFF` builds without it.

`umvc2.cfg` is in the executable's folder (in `RECOMPLAUNCHER_DATA` when set), and folders named in it are relative to
that folder. Folders on the command line or in environment variables are relative to the current folder. For example:

    # where setup looks first
    dc = D:/games/mvc2-disc
    render = exact
