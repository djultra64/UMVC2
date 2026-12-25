"""Exercise the real Linux mixer with distinguishable tones. Requires ffmpeg and the USA disc."""

import argparse
from array import array
import math
import os
import re
from pathlib import Path
import shutil
import tempfile
import wave

from linux_media import frame_hashes, new_card, play, prepare
from linux_music_decoder import TRACKS, SCREENS, pcm_wav, encoded, tone
from linux_selection import game_symbols
from linux_setup import STAGES


ARCADE = ("250:start,400:start,520:b4,800:b4," +
          ",".join(f"{i}:b1" for i in range(1160, 2170, 40)))

# A 5000-unit tone at -4 dB, with the existing allowance for encoding,
# resampling and concurrent effects scaled to the new level.
MUSIC_MIN, MUSIC_MAX = 2740, 3340


def library(root):
    music = root / "mods/music"
    stages = music / "stages"
    stages.mkdir(parents=True)
    for n, name in enumerate(TRACKS):
        ext = ("wav", "flac", "mp3")[n % 3]
        dest = (music if name in SCREENS else stages) / f"{name}.{ext}"
        source = dest if ext == "wav" else root / "input.wav"
        duration = 2 if name == "title_screen" else 1
        pcm_wav(source, 48000, 1, tone(240 + n * 71, 48000, duration * 48000, 1))
        if source != dest:
            encoded(source, dest)
    return root / "mods"


def amplitude(folder, frame, target):
    # Magnitude at just this track's frequency in 200 ms of mixed output, including AICA.
    with wave.open(str(folder / "game.wav"), "rb") as wav:
        assert (wav.getnchannels(), wav.getframerate(), wav.getsampwidth()) == (2, 44100, 2)
        wav.setpos(int(frame * 44100 / 59.94))
        samples = array("h", wav.readframes(8820))[::2]
    assert len(samples) == 8820, (frame, len(samples))
    step = 2 * math.pi * (240 + 71 * target) / 44100
    a = sum(v * math.sin(step * i) for i, v in enumerate(samples))
    b = sum(v * math.cos(step * i) for i, v in enumerate(samples))
    return int(2 * math.hypot(a, b) / len(samples))


def excerpt(folder, frame):
    with wave.open(str(folder / "game.wav"), "rb") as wav:
        wav.setpos(int(frame * 44100 / 59.94))
        return wav.readframes(8820)


def check(folder, frame, track=None):
    levels = [amplitude(folder, frame, i) for i in range(len(TRACKS))]
    active = [i for i, level in enumerate(levels) if level > 1100]
    expected = [] if track is None else [track]
    assert active == expected, (folder.name, frame, expected, active, levels)
    if track is not None:
        assert MUSIC_MIN < levels[track] < MUSIC_MAX, (folder.name, frame, TRACKS[track], levels[track])


def check_peaks(disc, folder):
    # This full-scale sine overlaps the select voice and cursor sounds.
    # A hard-clipped sum would leave peaks at the 16-bit rails.
    path = folder / "mods/music/character_select.wav"
    pcm_wav(path, 44100, 1, [round(32767 * math.sin(2 * math.pi * 660 * i / 44100)) for i in range(44100)])
    play(folder, disc, ARCADE, 1550, MVC2_WAV="game.wav")
    with wave.open(str(folder / "game.wav"), "rb") as wav:
        wav.setpos(int(980 * 44100 / 59.94))
        samples = array("h", wav.readframes(8 * 44100))
    assert len(samples) == 16 * 44100
    clipped = samples.count(32767) + samples.count(-32768)
    # Music alone peaks around 20674 after the trim. Require a louder mixed
    # peak while retaining the check for clipping at either rail.
    peak = max(max(samples), -min(samples))
    assert peak > 30000 and clipped < 20, (peak, clipped)


def ladder_script(install, encounters=10, tail=1060):
    # Shorten all seven encounters and the three boss forms in the real Arcade path.
    symbols = game_symbols(install / "umvc2", "vs_sys_work", "hunt_init")
    seq = [f"sym {k} {v[0]:#x}" for k, v in symbols.items()]
    keys = [(250, "start"), (400, "start"), (520, "lk"), (560, "lk"), (600, "lk")]
    t = 0
    for frame, key in keys + [(n, "lp") for n in range(1060, 2050, 40)]:
        seq += [f"frames {frame-1-t}", f"hold 5 {key}"]
        t = frame + 4
    for index in range(encounters):
        seq += [f"wait SystemWork+0x81 1 {min(index, 7)}", "wait vs_sys_work 1 4", "frames 160"]
        for slot in (range(3) if index < 7 else [index - 7]):
            for field in (0x420, 0x424):
                seq.append(f"poke pl_work+{(slot*2+1)*1444+field} 2 8")
        seq += ["poke vs_sys_work+0x40 2 257", "waitne vs_sys_work 1 4", "frames 80"]
    return "\n".join(seq + [f"frames {tail}", "quit", ""])


def check_stage_music(install, disc, copy, ladder):
    targets = list(range(17))
    # A prepared installation also has the stages using the Training stream.
    # Check the actual mix so a swapped name or an unexpected fallback fails.
    if os.environ.get("UMVC2_TEST_DATA"):
        targets.extend(range(100, 100 + len(STAGES)))
    for target in targets:
        stage = copy(f"stage-{target}")
        name = STAGES[target - 100] if target >= 100 else None
        track = TRACKS.index("aomori") + target - 100 if name else target
        if name == "BURNING CITY" and ladder:
            # Consecutive fights use the main track and the alternate one.
            (stage / "script").write_text(ladder_script(install, encounters=2, tail=40))
            log = play(stage, disc, "", 8600, MVC2_HUNT="script", MVC2_STAGE=str(target), MVC2_WAV="game.wav")
            frames = re.findall(r"adx: ADX_S0B0\.BIN,.*?\(frame (\d+)\)", log)
            assert len(frames) == 2, frames
            check(stage, int(frames[0]) + 85, track)
            check(stage, int(frames[1]) + 85, TRACKS.index("burning_city_alt"))
            print("burning_city_alt OK")
        else:
            log = play(stage, disc, ARCADE, 2260, MVC2_STAGE=str(target), MVC2_WAV="game.wav")
            check(stage, 2190, track)
        if name:
            assert f"stages: loaded {name} (" in log, name
        shutil.rmtree(stage)
        print(f"{track:02d} {TRACKS[track]} OK")


def check_silent(folder, frame, track):
    # Only this track's tone: the disc's song or a voice may cross another one's.
    level = amplitude(folder, frame, track)
    assert level < 1100, (folder.name, frame, TRACKS[track], level)


def demo_start(log):
    # The first demo fight is on stage 0 (airship). Its disc stream starts with the fight and lasts 1080 frames.
    frames = re.findall(r"adx: ADX_S000\.BIN,.*?\(frame (\d+)\)", log)
    assert len(frames) == 1, ("Expected one demo fight", frames)
    return int(frames[0])


def check_demo_music(install, disc, copy):
    """Demo fights in attract mode: local track, transitions, native fallback and the demo sound switch."""
    symbols = game_symbols(install / "umvc2")    # before the long runs: a stripped build stops here
    airship = TRACKS.index("airship")
    stock, custom = copy("demo-stock", False), copy("demo-custom")
    starts = []
    for folder in (stock, custom):
        log = play(folder, disc, "", 4800, MVC2_WAV="game.wav", MVC2_FRAMELOG="frames.log")
        starts.append(demo_start(log))
        assert "adx: ADX_RANK.BIN" in log
    assert starts[0] == starts[1], starts
    start = starts[0]
    for offset in (85, 300, 600, 900):    # the file lasts a second, so these also cover its loop
        assert any(excerpt(stock, start + offset)), ("No disc music", offset)
        check(custom, start + offset, airship)
    check_silent(custom, start - 30, airship)    # asked for while loading, heard only once the fight starts
    check_silent(custom, start + 1095, airship)    # the fight has ended
    check(custom, 4420, TRACKS.index("ranking"))
    assert frame_hashes(stock) == frame_hashes(custom)
    print("Demo fight plays and loops its stage track, then the high scores. Same 4800 hashes.")

    skipped = copy("demo-skip")
    log = play(skipped, disc, f"{start + 300}:start", start + 700, MVC2_WAV="game.wav")
    assert demo_start(log) == start
    check(skipped, start + 250, airship)
    for offset in (330, 450, 650):
        check_silent(skipped, start + offset, airship)
    print("Start cuts the demo fight's track.")

    for invalid in (True, False):
        folder = copy("demo-invalid" if invalid else "demo-missing")
        track = folder / "mods/music/stages/airship.wav"
        if invalid:
            track.write_bytes(b"Invalid WAV")
        else:
            track.unlink()
        # The title's own track adds a voice cue: without it the run matches the stock one up to the ranking.
        for title in (folder / "mods/music").glob("title_screen.*"):
            title.unlink()
        log = play(folder, disc, "", start + 700, MVC2_WAV="game.wav")
        assert demo_start(log) == start
        # The disc's song itself, not silence: the same mix as without any local music.
        for offset in (300, 600):
            assert excerpt(folder, start + offset) == excerpt(stock, start + offset), (folder.name, offset)
    print("Demo fight keeps the disc music with an invalid or missing track.")

    muted = copy("demo-muted")
    log = play(muted, disc, "", start + 700, MVC2_WAV="game.wav",
               MVC2_KEEP=f"{symbols['SystemWork'][0] + 0x43:x}:1:0")    # Sys->demo_sound
    assert "adx: ADX_S000.BIN" not in log, "Demo music started with the demo sound off"
    for offset in (85, 300, 600):
        check_silent(muted, start + offset, airship)
    print("No demo music with the demo sound off.")


def test(args, root):
    install, disc = args.install.resolve(), args.disc.resolve()
    seed = new_card(install, disc, root)
    tracks = library(root)

    def copy(name, mods=True):
        folder = root / name
        prepare(install, folder, seed)
        if mods:
            shutil.copytree(tracks, folder / "mods")
        return folder

    if args.demo:
        check_demo_music(install, disc, copy)
        return
    reference, custom = copy("stock", False), copy("custom")
    for folder in (reference, custom):
        play(folder, disc, ARCADE, 3500, [3420], MVC2_WAV="game.wav", MVC2_FRAMELOG="frames.log")
        for frame, track in ((140, None), (308, None), (382, None), (623, 20), (1230, 21), (1700, None),
                             (2190, 1), (3350, 1)):
            check(folder, frame, track if folder == custom else None)
    assert len(frame_hashes(custom)) == 3500
    assert frame_hashes(reference) == frame_hashes(custom)
    for file in ("savegame.bin", "shot_3420.bmp"):
        assert (reference / file).read_bytes() == (custom / file).read_bytes(), file
    check_peaks(disc, copy("peaks"))
    print("Title, menu, select, match, looping and native transitions OK. Same 3500 hashes, image and save.")

    ranking = copy("ranking")
    rank_keys = "250:start,400:start,520:down,570:right,640:b4,820:b4,1010:b5,1130:b5"
    play(ranking, disc, rank_keys, 1310, MVC2_WAV="game.wav")
    for frame, track in ((600, 20), (771, 23), (930, 23), (1080, 23), (1260, 20)):
        check(ranking, frame, track)
    rank_file = ranking / "mods/music/ranking.mp3"
    rank_file.write_bytes(b"Invalid MP3")
    for invalid in (True, False):
        if not invalid:
            rank_file.unlink()
        play(ranking, disc, rank_keys, 1310, MVC2_WAV="game.wav")
        for frame in (600, 771, 930, 1080, 1260):
            check(ranking, frame, 20)
    print("High scores and return to the menu OK with a valid, invalid or missing track.")

    # The first six seconds have a different pitch so restarting the file at
    # either title transition is distinguishable from continuous playback.
    (tracks / "music/title_screen.flac").unlink()
    with wave.open(str(tracks / "music/title_screen.wav"), "wb") as wav:
        wav.setparams((1, 2, 44100, 0, "NONE", "not compressed"))
        for marker, seconds in ((19, 6), (18, 38)):
            second = array("h", tone(240 + 71 * marker, 44100, 44100, 1)).tobytes()
            wav.writeframes(second * seconds)
    attract = copy("attract")
    log = play(attract, disc, "", 4800, MVC2_WAV="game.wav")
    assert log.count("sound: request 00013EA9") == 1, "Expected one standalone announcement"
    for frame, track in ((140, None), (750, 19), (1150, 18), (1650, 18), (2100, 18),
                         (2400, 18), (4420, 23)):
        check(attract, frame, track)
    demo = demo_start(log)
    for offset in (85, 600):
        check(attract, demo + offset, 0)
    check_silent(attract, demo + 1095, 0)
    assert "adx: ADX_RANK.BIN" in log
    # Start cuts the track wherever it is, and doesn't start it over the title: only the announcement is left.
    skipped = copy("skip-opening")
    log = play(skipped, disc, "1140:start,1800:start", 2080, MVC2_WAV="game.wav")
    assert log.count("sound: request 00013EA9") == 1, "Expected one announcement on skip"
    for frame, track in ((750, 19), (1100, 18), (1160, None), (1290, None), (1720, None), (2020, 20)):
        check(skipped, frame, track)
    logo = copy("skip-logo")
    play(logo, disc, "250:start", 900, MVC2_WAV="game.wav")
    for frame in (200, 300, 400, 600, 850):
        check(logo, frame, None)
    # The opening and title share the -4 dB level. The title holds that level
    # through the name, then fades over six seconds.
    cue = 2296
    opening = amplitude(attract, 750, 19)
    full = amplitude(attract, cue - 50, 18)
    assert MUSIC_MIN < opening < MUSIC_MAX and MUSIC_MIN < full < MUSIC_MAX, (opening, full)
    for offset, fraction in ((120, 1), (348, 0.5), (558, 0)):
        ratio = amplitude(attract, cue + offset, 18) / full
        assert abs(ratio - fraction) < 0.06, (offset, ratio)
    print("One announcement and six-second title fade. Start cuts the track from the logo and the opening.")

    if args.stages:
        check_stage_music(install, disc, copy, args.ladder)
    if args.ladder:
        check_demo_music(install, disc, copy)
        # Lose Score Attack on time. The player's score, game over, top team and
        # main menu are four different transitions. Only the second stays native.
        score = copy("score")
        symbols = game_symbols(install / "umvc2", "vs_sys_work")
        works, total = symbols["pl_work"]
        poke = [f"{symbols['vs_sys_work'][0]+0x40:x}:2:257@2730"]
        poke += [f"{works+slot*(total//6)+field:x}:2:8@2724" for slot in (0, 2, 4) for field in (0x420, 0x424)]
        keys = "250:start,400:start,520:down,600:b4," + ",".join(f"{i}:b1" for i in range(950, 2170, 40))
        log = play(score, disc, keys, 4860, MVC2_POKE=",".join(poke), MVC2_WAV="game.wav")
        assert "adx: ADX_WINS.BIN" in log and "adx: ADX_RANK.BIN" in log
        for frame, track in ((3260, 22), (3520, 22), (3830, None), (4235, 23), (4495, 23), (4755, 20)):
            check(score, frame, track)
        print("Score Attack results, game over, high scores and return to the menu OK.")
        boss = copy("ladder")
        (boss / "script").write_text(ladder_script(install))
        log = play(boss, disc, "", 25800, MVC2_HUNT="script", MVC2_WAV="game.wav")
        # Match durations vary. Anchor the PCM checks to actual disc requests, then
        # sample well inside each scene, away from the fades on both ends.
        cues = re.findall(r"adx: ADX_(WINS|S080|S090|S0A0|STAF)\.BIN,.*?\(frame (\d+)\)", log)
        assert [name for name, _ in cues] == ["WINS"] * 7 + ["S080", "S090", "S0A0", "STAF"], cues
        for (_, frame), track in zip(cues, [22] * 7 + [8, 17, 18, 24]):
            check(boss, int(frame) + 90, track)
        check(boss, int(cues[-1][1]) + 210, 24)
        print("Seven score screens, three boss forms and looping credits OK.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("install", type=Path, help="Linux install folder")
    parser.add_argument("disc", type=Path, help="Extracted USA disc folder")
    parser.add_argument("--demo", action="store_true",
                        help="only the attract's demo fight, requires unstripped build (--ladder includes it)")
    parser.add_argument("--stages", action="store_true", help="test every stage available with UMVC2_TEST_DATA")
    parser.add_argument("--ladder", action="store_true", help="play through the boss, requires unstripped build")
    with tempfile.TemporaryDirectory(prefix="mvc2-music-") as tmp:
        test(parser.parse_args(), Path(tmp).resolve())
