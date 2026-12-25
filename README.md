# Ultimate Marvel vs. Capcom 2

**[Download for Windows](https://github.com/djultra64/UMVC2/releases/download/0.3.2/umvc2-windows-0.3.2.zip) · [Download for Linux](https://github.com/djultra64/UMVC2/releases/download/0.3.2/umvc2-linux-0.3.2.tar.gz) · [Release notes](https://github.com/djultra64/UMVC2/releases/tag/0.3.2) · [Player guide](ports/port/dist/PLAYING.md)**

**Who’s your third?** Build a team from 60 fighters in local Ultimate, or play the classic 56-fighter game in MVC2 Original. This unofficial native PC port by [djultra64](https://github.com/djultra64) brings the Dreamcast game to Windows and Linux in 16:9.

> **Both Dreamcast discs are required for setup.** Bring your own copies of **Marvel vs. Capcom 2 (USA)** and **Capcom vs. SNK 2 (Japan)**. The downloads include the importer. No disc images, extracted game files or music are included.

[![Maki and Yun on the widescreen Ultimate character select screen](docs/images/character-select.png)](https://github.com/djultra64/UMVC2/releases/download/0.3.2/umvc2-features-0.3.2.png)

[Download the full poster](https://github.com/djultra64/UMVC2/releases/download/0.3.2/umvc2-features-0.3.2.png) · [Meet the four new fighters](ports/port/dist/PLAYING.md#extra-fighters) · [Explore the Ultimate changes](docs/ULTIMATE_REBALANCE.md#fighters)

<details>
<summary><strong>View the 0.3.2 feature poster</strong></summary>

[![UMVC2 features, from the four new fighters and Ultimate balance changes to Training, customization and cross-platform Original matches](docs/images/feature-poster.png)](https://github.com/djultra64/UMVC2/releases/download/0.3.2/umvc2-features-0.3.2.png)

</details>

## Start playing

1. **Download 0.3.2** using one of the links above. Extract the entire archive into a folder you can write to.
2. **Start the game** using the file for your system.

   | System | What to run |
   |---|---|
   | 64-bit Windows 10 (1903 or later) or Windows 11 | Open `umvc2.exe`. Leave `SDL3.dll` and `libwinpthread-1.dll` beside it. |
   | x86 Linux with 32-bit support and glibc 2.31 or newer | Run `./umvc2-0.3.2-i686.AppImage`. Enable execution with `chmod +x umvc2-0.3.2-i686.AppImage` if needed. |

3. In **Disc Setup**, choose the US Dreamcast release of Marvel vs. Capcom 2 first, then the Japanese Dreamcast release of Capcom vs. SNK 2. You can also put both images in `disc/` before you start.
4. Keep the resulting `data/` folder beside the game. After import you can play offline with the source images disconnected.

Setup accepts Dreamcast CHD, GDI or CUE with accompanying tracks, track 3 ISO or BIN, and extracted disc folders. Keep each disc’s loose files in a separate directory. A PlayStation 2 image with the same title will fail the platform check. [Disc formats and troubleshooting](ports/port/dist/PLAYING.md#first-start-your-discs)

Both builds are 32-bit x86. On Linux, install the 32-bit driver for your chosen Vulkan or OpenGL renderer. If FUSE is unavailable, run `./umvc2-0.3.2-i686.AppImage --appimage-extract-and-run`. See the [Linux and Steam Deck guide](ports/port/dist/PLAYING.md#linux-and-a-steam-machine).

## Choose your rules

| | MVC2 Original | Ultimate |
|---|---|---|
| Roster | 56 classic fighters | 56 returning fighters plus four unlockable newcomers |
| Local play | Arcade, Versus, Training and Score Attack | Arcade, Versus and Training |
| Team rules | Classic rules | Three different fighters per side, with an assist type for each |
| Online play | Windows and Linux together | Local play only |

In **Ultimate**, look for the badge under the timer. The changes cover all 56 returning fighters. Magneto’s fourth uninterrupted ROM starter gives the defender a way out. Storm earns less meter from repeated misses during a super jump. Sentinel takes more damage and his low laser stays blockable through its last active frames. Cable’s third consecutive airborne Hyper Viper Beam in the same combo deals less damage. [Read the full rebalance guide](docs/ULTIMATE_REBALANCE.md)

### Try the newcomers

Open **Option Mode → Game Option → Unlock All** to try everyone immediately. To unlock them permanently, earn points in Arcade or local Versus and visit **Single Player → Secret Factor → Shop**. Each newcomer costs **2,000 points**. Reopen the shop to cycle offers.

| Fighter | Try this |
|---|---|
| [Maki Genryusai](ports/port/dist/PLAYING.md#maki-genryusai) | Hop over a guard with Hayagake, or cancel Genko into Ajisai. |
| [Vega (Claw)](ports/port/dist/PLAYING.md#vega-claw) | Follow a launch into Air Izuna Drop. Keep the claw for Bloody High Claw. |
| [Yun](ports/port/dist/PLAYING.md#yun) | Spend one bar on Sourai Rengeki or three to bring Yang into Hiten Souryujin. |
| [Kyosuke Kagami](ports/port/dist/PLAYING.md#kyosuke-kagami) | Finish an air chain with Double Genei Kick, or call Hinata and Batsu for Final Symphony. |

## Play another set

- **Local Versus** needs two connected controllers. Pick a stage and confirm a rematch to keep the teams and starting order. The [stage list](ports/port/dist/PLAYING.md#stages) includes 11 additions, from Aomori to Osaka Storm.
- **Training** lets you see hitboxes, input history, damage and stun. Record up to 3,600 frames of dummy inputs and loop a response. Pause to check the Move List for all three teammates.
- **Online Mode** connects two players over LAN or the internet with rollback or delay-based netplay. Use the same version of this project on both machines. Choose **Host a game** and share the code with your opponent, or join on the local network. [Connection guide](ports/port/dist/PLAYING.md#netplay)
- **Controls** follow the last keyboard or controller used. Remap each player’s actions or select a controller family under **Option Mode → Controls**. The default south button is Xbox A, PlayStation Cross or Switch B. [Keyboard and controller layout](ports/port/dist/PLAYING.md#keys)
- **Customization** includes [Color Edit](ports/port/dist/PLAYING.md#color-edit), sprite and HUD filters, integer scaling and [custom music](ports/port/dist/PLAYING.md#custom-music). Replace 31 stage and boss tracks and six screen themes with your own FLAC, WAV or MP3 files.
- **Event setups** can send life, meter, combos and match results to scoreboards or lighting software over [OSC](ports/OSC.md).

## Keep your progress

Quit the game and back up the folder before a manual update. Keep `data/`, `mods/`, `savegame.bin`, `umvc2.cfg`, `umvc2_colors.json` and your captures. On Windows, extract the new archive separately, then copy the **contents** of its versioned folder into the existing game folder. Skip the sample configuration. On Linux, the AppImage verifies signed updates and keeps a rollback copy. [Upgrade guide](ports/port/dist/PLAYING.md#upgrading)

## Source and credits

[Build the PC port](ports/README.md) · [Run gameplay checks](docs/ULTIMATE_TESTING.md) · [How the game works](docs/HOW_THE_GAME_WORKS.md) · [Original decompilation notes](docs/DECOMPILATION.md) · [Release packaging](ports/tools/release/README.md)

UMVC2 is a community project by **[djultra64](https://github.com/djultra64)**. It builds on the Dreamcast and NAOMI decompilation and PC port by **[gibletto and contributors](https://github.com/gibletto/mvc2-naomi-dc)**, including Paul Connolly, Giblet, catallo, HASJ and matijaerceg. The [upstream history](https://github.com/gibletto/mvc2-naomi-dc/commits/6458ae11cc470a376ca8e95e2a8621e40af1631b) records their work.

See the [GNU AGPL v3 license](LICENSE), [project notice](NOTICE.md) and [third-party notices](ports/NOTICE.md). All game properties belong to their respective owners. This unofficial project is unaffiliated with Capcom, Marvel, SNK and Sega.
