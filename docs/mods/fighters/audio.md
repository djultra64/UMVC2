# Fighter audio and local sources

Follow the [profile guide](README.md) for the registry and the mode boundary. `FighterSound` supplies the source file, the bank's original key, a row lookup, a voice selector, a game event translator and a frame decoder. A profile can omit sound. For a profile with a required bank, setup detects missing files before launch. If the decoder later rejects the bank, the engine can still play common effects. No samples are distributed.

## Finding files

The host prefers managed files under `data`. Version 5 of the CvS2 table includes the five files for each fighter below. Setup checks the whole set, including stage music and sounds, before play. An incomplete installation needs disc 2 again.

| Source file | Bytes | Managed path under data |
|---|---:|---|
| `PL25PAK.BIN` | 1164032 | `fighters/cvs2_PL25PAK.BIN` |
| `PL25_TBL.BIN` | 34468 | `fighters/cvs2_PL25_TBL.BIN` |
| `PL25_HIT.BIN` | 12718 | `fighters/cvs2_PL25_HIT.BIN` |
| `PL25_FAC.BIN` | 67792 | `fighters/cvs2_PL25_FAC.BIN` |
| `SND_PL25.BIN` | 387800 | `sounds/cvs2_SND_PL25.BIN` |
| `PL08PAK.BIN` | 834560 | `fighters/cvs2_PL08PAK.BIN` |
| `PL08_TBL.BIN` | 40784 | `fighters/cvs2_PL08_TBL.BIN` |
| `PL08_HIT.BIN` | 27558 | `fighters/cvs2_PL08_HIT.BIN` |
| `PL08_FAC.BIN` | 87152 | `fighters/cvs2_PL08_FAC.BIN` |
| `SND_PL08.BIN` | 356164 | `sounds/cvs2_SND_PL08.BIN` |
| `PL2CPAK.BIN` | 1064096 | `fighters/cvs2_PL2CPAK.BIN` |
| `PL2C_TBL.BIN` | 33672 | `fighters/cvs2_PL2C_TBL.BIN` |
| `PL2C_HIT.BIN` | 11722 | `fighters/cvs2_PL2C_HIT.BIN` |
| `PL2C_FAC.BIN` | 85136 | `fighters/cvs2_PL2C_FAC.BIN` |
| `SND_PL2C.BIN` | 350520 | `sounds/cvs2_SND_PL2C.BIN` |
| `PL24PAK.BIN` | 817280 | `fighters/cvs2_PL24PAK.BIN` |
| `PL24_TBL.BIN` | 28168 | `fighters/cvs2_PL24_TBL.BIN` |
| `PL24_HIT.BIN` | 26886 | `fighters/cvs2_PL24_HIT.BIN` |
| `PL24_FAC.BIN` | 105456 | `fighters/cvs2_PL24_FAC.BIN` |
| `SND_PL24.BIN` | 423404 | `sounds/cvs2_SND_PL24.BIN` |

The loader checks PAK, TBL and HIT sizes before conversion and verifies the picture streams separately. A disc in `mods/fighters` or `mods/stages` can supply missing inputs. The test variable `MVC2_CVS2_FILES` overrides the usual paths. Each profile remembers its own image path.

## Decoding a bank

The fighters use the DTPK format and driver shared with MvC2's `PLxx_VOI` and CvS2's stage packs.
The counts in this example apply to Kyosuke. See [Vega's bank](#vegas-bank), [Yun's bank](#yuns-bank)
and [Maki's bank](#makis-bank) below.

* Header: `"DTPK"`, id at +4 (his is 0x24, MvC2 never uses it), size at +8 (= file size, multiple of 4).
* +0x28 velocity curves (count-1, then 128 bytes per curve); +0x2c sound table; +0x30 program table; +0x3c wave table.
* Sound table at `t = u32@0x2c`: byte `t` = entries-1, then 4-byte entries `[u16 offset][key][cmd]`. `cmd` is 0xa9 or
  0xaa (one per side, so two works can share a port). Sequences: base `= t + offset`; sequence n at `base - 0x10 +
  offs[n]`, six bytes `c0 df PROG VEL 80 ff`. `c0 a0 ..` is a silent stop. Sequence n uses program n (side a9); the aa
  side uses programs from 0x2f.
* Programs: 64 bytes each from `prog + 0x50` up to the wave table; byte 2 is the wave index (94 programs).
* The first word of the wave table gives the **last index**. Each of the 40 entries takes 16 bytes.
  The first word of each entry packs a **23-bit absolute offset** under format bits. The remaining
  words store loop start and end packed together, a zero and the length. Preserve all format bits
  when relocating samples. Kyosuke's 4-bit ADPCM data is contiguous without padding. Wave 27
  (144 bytes) is silent. Programs 25 through 29 and 46 use it.
* Size: 387,800 bytes (MvC2 character packs: 61K-155K).

### Keys and gain

The source key 0x25 overlaps a base character. `prepare` validates the profile's source key for every entry and assigns `0x70 + (id - FIGHTER_FIRST)`. This gives the eight additional profiles distinct keys through 0x77. The two sides still use commands 0xa9 and 0xaa. Repeated selections of one fighter can share the bank.

CvS2 packs are about 10 dB hotter than MvC2's. `FIGHTER_AUDIO_DOWN = 53` lowers the velocity curves by 53 steps of
3/16 dB (the same as `SE_DOWN` for stages). Measured on rendered audio (0.25 s windows, fight with SonSon on the
other side): with 0 the loudest window was RMS 16535 (peak 34696, clipping range); with 53 it is 5353, peak 16983;
the MvC2 cast in the same fight: 5152, peak 16862. Median of the loud windows 2662 against 2636.

### Memory and loading

Both `pl_snd_req` and `pl_sound_load` group identical `load_type` values. A player from the original roster keeps its own disc sound file. Each new ID has a full and a reduced bank in separate storage so one queued load cannot overwrite another. The loader attaches each player to its assigned port. During combat a request looks up the current ID, profile and port.

`host_fighter_audio_room` reserves the common pack, distinct base fighters, the chosen extra stage when needed and a 4096-byte margin. It divides the remaining budget between distinct additions with sound. `fighter_audio_pack_fit` follows the profile's optional wave priority, keeps shorter waves first within each priority and redirects dropped samples to the shortest wave, which must be silence in a compatible source. If even the minimum cannot fit, the bank stays silent. Check the silent wave and the stage budget when adding a profile.

For a local installation with an added fighter's bank, the AICA and its driver start
in their 8 MiB mode. A match with an added bank can use that capacity. The original
limit still applies to stock teams. Network sessions skip the local fighter scan.
`host_snd_room` reports physical space and `nlsndRemainMem` retains the game's original
accounting for the load history. The latter can go below zero when an expanded
team uses more than 2 MiB.

In the synthetic `snd_room` test, six 1 MiB banks fit alongside a 931,284-byte
common bank and a 129,452-byte stage bank. `host_fighter_audio_ready` checks the port,
pack ID and size before playback. A pending request, a rejected load or a different
bank of the same size must fail this check. For comparison, `MVC2_SNDRAM=2`
selects the smaller mode and exercises the reduction rules.

## Requests

A request word is `(seq << 16) | (key << 8) | (0xa9 + side)` with `nlsndSeqRequest`, after the pan
(`nlsndControlChange(port, 16, 0x2ab0, -64..63)`). CvS2's rows are `{port, cmd, key, seq, ch=0x10, vol=0xff, pan=0xfe,
next=0xff}`. The 72 rows of `pl37_se_tbl` are in `fighter_audio.c` (`se_seq[]`): row n -> sequence. Row 55 has no port.

**Naming trap.** CvS2 data tables are numbered in decimal (`pl37_*` is fighter 0x25 = 37), the files in hex (`pl25.c`). In
`chrmove.c`, `pl25_*` is index 25: another fighter. Kyosuke's speeds, sound rows and vitality are `pl37_*`.

### A frame's `se` code

MvC2's frame data carries `se + 1` in `cg_se` (low byte) and `unk_14e` (high byte); `src/pl_char.c frame_se_req` (only when
`host_fighter_owns(cg_adrs)`, so an effect of another fighter is never read as his) gives `code = se` to
`host_fighter_frame_se_req` (`sound.c`) -> `host_fighter_frame_se` (`fighter_audio_decode`). CvS2's `pl_chr_tbl_sd` decode:

| code | meaning | here |
|---|---|---|
| `0x3000 + n` | his row n | `play_row(n)`: voice or sound from his pack |
| `0xf000 + n` | `pl_speech(n)`: rows 56 / 18 / 19 | intro / win quote rows |
| `0x1000 + n` | common sound n of CvS2's SND_COMN | mapped to MvC2's common sound or omitted |
| `0x1100`, `0x1200`, `0x1300` + n | the common sound, and a shout by chance (1/4 of row 8 or 9, 1/4 of 9 or 10, 1/2 of 9 or 10) | same, the shout from his rows, random from his own generator (never the game's: sound must not touch rolled-back state) |

### Common sounds

The shared MvC2 bank supplies effects already present in the engine. `fighter_audio_common` maps the low byte of the frame request.

| CvS2 number | Sound | MvC2 number |
|---|---|---|
| 0x20, 0x23 | Light swing | 20 |
| 0x21, 0x24 | Medium swing | 21 |
| 0x22, 0x25 | Heavy swing | 22 |
| 0x32 | Body impact | 48 |
| 0x3c | Leap | 50 |
| 0x50, 0x54 | Projectile | 23, 25 |

All other frame requests for common sounds return −1. The engine supplies its own throw catches and landings. When checking a move, look for duplicate sound requests on the same tick.

### Character voices

Kyosuke's `voice` callback maps KO to row 0, grounded damage to rows 1 and 2, air damage to row 3, and the stop command 42 to row 54. A thrown victim uses row 3. The shared animation events cover the round entrance (56), win (18 or 19) and assist call (6 or 7). `sp_taunt` requests the taunt event directly for the character-specific sequence. The driver plays a single voice on channel 16 of each port.

On a tag, `Char_Change` entry 0 belongs to the outgoing fighter. It plays one of the short shouts
(rows 9 and 10). The incoming `ky_tag` plays row 15 with the kick at `Char_Extra` entry 8.
Keep that kick's swing but strip its optional shout so it cannot interrupt the incoming line.
The ordinary and super-jump versions of A(22) retain their original frame sound.

### Kyosuke's row reference

| row | what | row | what |
|---|---|---|---|
| 0 | knock-out cry | 1, 2 | damage cries |
| 3 | heavier hit / air damage / thrown | 5 | blown away / crash |
| 6, 7 | assist call here (escape / roll in CvS2) | 8, 9 | attack shout (random pair) |
| 14 | missed attack (suka) | 15 | kiai (hypers, partner in) |
| 16, 17 | taunt (96 / 78 frames) | 18 | win line |
| 19 | win quote | 23 | KO for damage type 34 |
| 39, 41, 45 | special-move voices | 50, 51 | guard voices |
| 52, 53, 54 | stops: voice / sound / all | 56 | intro quote (102 frames) |
| 64-68 | oricom, block, advancing, 67, down | 69 | sake (drink) |
| 71 | damage stop (dm_stop) | | |

Rows used by frames: 9, 0x0a, 0x0c, 0x0d, 0x0f, 0x16, 0x18, 0x19, 0x1a-0x1f, 0x20, 0x21, 0x23-0x2d. `pl_speech` 0/1/2 -> rows
56/18/19. Many rows point to sequence 0x19, which is silent. Weak guesses: 14, 18, 39, 41, 45, 64-68.

### Vega's bank

`SND_PL08.BIN` has pack ID 0x09 and source key 0x08. Runtime ID 65 assigns key 0x76.
Each side has 33 sequences. Programs 0–34 and 35–69 share 27 waves. Wave 21 is silent.
Waves 22–25 use 8-bit PCM. Treating bit 23 as part of the address causes the full bank
to fail validation. The other waves use 4-bit ADPCM.

`vega_row` maps all 72 rows of `pl08_se_tbl`. The frames request his entrance, win lines,
taunt and tag-out. The incoming kick requests row 15, the assist call 6 or 7 and a thrown
victim 3. Rolling Izuna uses 18 for the wall flash and 19 for the catch. Use `vega_sound_row`
to retain the fighter's pan. Keep the tag kick's swing separate from its shout. Wall jumps,
swings and the slide use common MvC2 effects. The contact rows select blade impacts with
the claw on and fist impacts with it off.

At a budget of 320,000 bytes the reduced bank takes 314,816. Wave 22 has no requested
sequence and wave 25 belongs only to the unused row 46. Discarding those first preserves
the requested lines on both sides. At lower budgets the rank callback protects the two
parts of the KO cry and the effects used in combat as long as possible.
### Yun's bank

The DTPK header of `SND_PL2C.BIN` carries ID 0x25 and key 0x2c. Yun's runtime
key is 0x72. Preserve the distinction between the CvS2 bank and the base game's
PL2C. Each of the two side commands (0xa9 and 0xaa) has 42 sequences. Programs
0–44 and 45–89 share 38 waves. Wave 25 is silent. Preserve the PCM8 format bits
for the programs used by rows 40 and 41. Yang plays through the owning Yun's port.

The profile maps the 72 sound rows of `pl44_se_tbl`. Under memory pressure the
compactor drops less frequent alternatives first, keeping combat sounds and KO
lines as long as possible. At 320,000 bytes the reduced bank takes 310,056 bytes.
At 260,000 it takes 255,332.

### Maki's bank

`SND_PL24.BIN` carries pack ID 0x2e and key 0x24. The latter is already in use by
a base fighter. Runtime ID 63 uses key 0x74. The two sets of 49 sequences share
42 ADPCM waves. Wave 39 is silent. Row 54 plays two notes.

The source uses decimal 36 for the rows of `pl36_se_tbl` and hexadecimal 24 in
the filename. `maki_row` maps all 72 slots. Most moves read their voice from
the current frame. Tengu, the wall catch and Rakuyo also request individual
lines. The entrance and victory animations cue their own speeches, so the
generic events stay quiet. The taunt uses row 17. `s_maki.c` also picks her
tag lines in turns by a counter in her local work: row 15 or 12 on a tag in,
row 9 or 10 on a tag out. The leap off screen plays row 27 with MvC2 sound 50.
The tag events of `maki_event` stay quiet as well.

Seven of her sounds live in CvS2's `SND_COMN.BIN`: the tonfa (0x26 to 0x28),
the running steps (0x36 and 0x37), the steps of her scenes (0x40) and the brake
of a run (0x4b). The profile lists them in `own_common`. When her bank loads,
`fighter_audio_pack_add` copies them after her own sequences as 49 to 55, which
takes the bank from 423,404 to 439,248 bytes. Her 49 original sequences keep
their number, program, wave and level. Only single notes of one-shot ADPCM
programs are copied, and their exclusive groups move to free numbers so that a
voice stop does not cut the brake. `maki_own` lowers the tonfa and the scenes'
step by about 7 dB to sit level with the MvC2 sounds around them.

It is all or nothing. Without the common pack, with a damaged one, or when the
larger bank does not fit in sound RAM, the answers of `maki_common` are heard:
MvC2's 20, 21 and 22 for the tonfa, 52 for the steps and 41 for the brake,
which is the same recording an octave lower.

The slide uses 41. The start of a run and the wall jump use 51. A grab that
calls `nage_se_req` already plays sound 35. Requesting the original 0x2b as well
would play it twice.

## Adding and verifying audio

Exercise all four banks by setting `MVC2_TEST_CVS2_REAL` to a directory with
the original `SND_PLxx.BIN` files and running `test_fighter_audio`. The regular
`snd_room` test uses synthetic packs. Run `test_snd_room "$DATA"` with both discs
prepared to exercise the actual driver. It plays Maki on both sides, switches
between mixed and native teams, checks a shared bank and repeats after restart.

1. Add the required bank to the managed import and validate the DTPK header, key, sequence table, program references and wave layout. Verify the stereo side commands and gain.
2. Supply all four callbacks in the profile if it has a sound bank. Map the fighter's own sequences and move events. The previous fighter's speech and attack rows are character-specific. Shared swings and impacts should play once.
3. Run `fighter_audio`, `fighter_roster` and `fighter_loader`. In a temporary game directory, enable `MVC2_SNDLOG=1` and `MVC2_WAV=local.wav`. Headless frame-limited tests otherwise disable playback. A request such as `000E70A9` means sequence 0x0e, key 0x70 and the first side. Exercise mirrors, mixed teams, a tag, an extra stage, a missing bank and restricted sound RAM.
4. Use `MVC2_FIGHTER_SE=frame:work:row` to test a voice, `MVC2_COMMON_SE=frame:number` for a common sound, `MVC2_FIGHTER_ROOM=bytes` for a constrained budget and `MVC2_FIGHTER_DOWN=steps` for gain comparisons. Leave these variables unset for normal play. Keep logs and recordings outside the package.
