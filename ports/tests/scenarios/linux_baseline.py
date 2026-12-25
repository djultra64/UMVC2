"""Compare two fixed-input Linux runs and a save round trip with the Original reference."""

import argparse
import hashlib
import json
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import wave

from linux_setup import scenario_environment


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def check_menu_edges(shot):
    """The red water must cover both sides of the wide software frame."""
    bmp = shot.read_bytes()
    start = struct.unpack_from("<I", bmp, 10)[0]
    width, height, _, bits = struct.unpack_from("<iiHH", bmp, 18)
    if (width, height, bits) != (854, 480, 32):
        raise SystemExit("Unexpected widescreen menu capture format")
    def reds(x):
        column = [start + 4 * (y * width + x) for y in range(height)]
        for y, i in enumerate(column):
            if bmp[i + 2] <= bmp[i] + 8:  # BMP stores blue first.
                raise SystemExit(f"Unexpected menu background color at column {x}, row {y}")
        return sum(bmp[i + 2] for i in column) / height

    # The relief alone is red as well, but darker: its columns average about 50, and 85 under the water.
    for x in (0, width - 1):
        if reds(x) < 68:
            raise SystemExit(f"Uncovered menu background at column {x}")


def check_session(folder, frame, expected):
    """Read the actual host session from the ordered list of saved rollback regions."""
    offset = 0
    binary = folder / f"state_{frame}.bin"
    names = folder / f"state_{frame}.txt"
    for row in names.read_text().splitlines():
        _, size, name = row.split(maxsplit=2)
        if name == "session":
            with binary.open("rb") as state:
                state.seek(offset)
                actual = struct.unpack("<3i", state.read(12))
            if int(size) < 12 or actual != expected:
                raise SystemExit(f"{folder.name}, frame {frame}: session {actual}, expected {expected}")
            binary.unlink()
            return
        offset += int(size)
    raise SystemExit(f"{folder.name}, frame {frame}: missing session region")


def check_intro(name, frames):
    # Software renderer hashes from the original opening, starting at its first visible frame.
    # A card prompt in front of the logo and a blank pause both fail this check.
    blank = "9ECF81BD"
    logo = ["6420FFB4", "9538B832", "5DC50143"]
    start = next((i for i, value in enumerate(frames) if value != blank), len(frames))
    if frames[start:start + len(logo)] != logo:
        raise SystemExit(f"{name}: expected the intro as the first visible scene within one second")


def run(install, folder, disc, seed, presses, frames, shots, sessions=None, fast=False, intro=False):
    folder.mkdir()
    for name in ("umvc2", "libSDL3.so.0"):
        shutil.copy2(install / name, folder)
    card = folder / "savegame.bin"
    if seed:
        shutil.copyfile(seed, card)
    env = scenario_environment()
    env.update(SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy", MVC2_DISC_FILES="1",
               MVC2_CLOCK="1700000000", MVC2_UNLOCK="0", MVC2_FRAMES=str(frames),
               MVC2_PRESS=presses, MVC2_SHOT=",".join(map(str, shots)),
               MVC2_VMU=str(card), MVC2_RDTHREADS="4", MVC2_FRAMELOG="frames.log", MVC2_WAV="game.wav")
    if sessions:
        env["MVC2_STATE_DUMP"] = ",".join(map(str, sessions))
    if fast:
        env["MVC2_RDQUALITY"] = "fast+half"
    (folder / "umvc2.cfg").write_text("vsync = off\nrenderer = soft\n", encoding="ascii")
    result = subprocess.run([str(folder / "umvc2"), str(disc)], cwd=folder, env=env,
                            capture_output=True, text=True, timeout=180)
    if result.returncode or f"after {frames} frames shown" not in result.stderr:
        raise SystemExit(result.stderr or "The game stopped before the last frame")
    if card.stat().st_size != 131072:
        raise SystemExit("Expected a 128 KiB VMU")
    for frame, expected in (sessions or {}).items():
        check_session(folder, frame, expected)
    with wave.open(str(folder / "game.wav")) as audio:
        count = audio.getnframes()
        if (audio.getnchannels(), audio.getsampwidth(), audio.getframerate()) != (2, 2, 44100):
            raise SystemExit("Expected stereo 16-bit PCM at 44100 Hz")
        samples = audio.readframes(count)
        if len(samples) != count * 4 or abs(count - frames * 44100 / 59.94) > 800 or not any(samples):
            raise SystemExit("Incomplete or silent audio output")
    pictures = {}
    for n, label in shots.items():
        shot = folder / f"shot_{n}.bmp"
        if struct.unpack_from("<ii", shot.read_bytes(), 18) != (854, 480):
            raise SystemExit(f"Unexpected size for {shot.name}")
        pictures[label] = digest(shot)
    if len(set(pictures.values())) != len(shots):
        raise SystemExit("Identical images at distinct checkpoints")
    rows = (folder / "frames.log").read_text().splitlines()
    columns = rows[0].split()
    hashes = hashlib.sha256()
    if len(rows) != frames + 1:
        raise SystemExit("Incomplete frame log")
    if intro:
        check_intro(folder.name, [row.split()[columns.index("hash")] for row in rows[1:61]])
    for n, row in enumerate(rows[1:], 1):
        fields = row.split()
        if int(fields[columns.index("frame")]) != n:
            raise SystemExit(f"Wrong frame number at {n}")
        hashes.update(f"{n} {fields[columns.index('hash')]}\n".encode("ascii"))
    return {"images": pictures, "audio": digest(folder / "game.wav"), "samples": count,
            "vmu": digest(card), "frames": hashes.hexdigest()}


def capture(install, source, root, local_menu=False):
    # Never let automatic extraction write into the player's source directory.
    disc = root / "disc"
    disc.mkdir()
    for path in source.iterdir():
        if path.is_file() and path.suffix.upper() in (".BIN", ".PVR", ".INI"):
            shutil.copyfile(path, disc / path.name)
    boot = "250:start,400:start"
    report = {"boot": run(install, root / "boot", disc, None, boot, 600,
                          {120: "startup", 280: "title_fade" if local_menu else "card", 520: "menu"},
                          intro=local_menu)}
    seed = root / "boot" / "savegame.bin"
    # Arrive at the same game and options frames through the six-entry menu.
    arcade = ",520:b4,600:start" if local_menu else ",600:start"
    checkpoints = {580: (0, 0, 0), 900: (1, 0, 0)} if local_menu else None
    for attempt in range(2):
        case = root / f"wide-{attempt}"
        result = run(install, case, disc, seed, boot + arcade, 940,
                     {400: "title", 520: "menu", 710: "opening", 900: "arcade"},
                     sessions=checkpoints, intro=local_menu)
        if local_menu:
            check_menu_edges(case / "shot_520.bmp")
        if attempt and report["16:9"] != result:
            raise SystemExit("Replay mismatch in 16:9")
        report["16:9"] = result
    path = ",520:down,545:right,570:right" if local_menu else ",520:right,550:right,580:right"
    options = boot + path + ",645:b4,820:b4"
    report["edit"] = run(install, root / "edit", disc, seed, options + ",990:right,1110:b5,1230:up,1330:b4",
                         1650, {920: "initial", 1050: "edited"})
    if report["edit"]["vmu"] == report["boot"]["vmu"]:
        raise SystemExit("Changing difficulty did not update the card")
    report["reload"] = run(install, root / "reload", disc, root / "edit" / "savegame.bin",
                           options, 1060, {1050: "reloaded"})
    if report["reload"]["images"]["reloaded"] != report["edit"]["images"]["edited"]:
        raise SystemExit("Difficulty did not survive a restart")
    if local_menu:
        # These routes run through the game, independently of the pure navigation test.
        # Test mode has no controllers. Confirm on Versus must leave the root intact.
        inactive = (0, 0, 0)
        for name, keys, expected in (
            ("training", "520:right,570:b4,600:right,640:right,690:b4,755:b4",
             {611: inactive, 730: inactive, 975: (1, 2, 0)}),
            ("score", "520:down,600:b4", {900: (1, 7, 0)}),
            ("ranking", "520:down,570:right,640:b4,875:b5", {810: inactive, 990: inactive}),
            ("shop", "520:b4,565:left,615:b4,820:b5", {765: inactive, 990: inactive}),
        ):
            run(install, root / name, disc, seed, boot + "," + keys, 1000,
                {500: "root", 790: "destination"}, sessions=expected, fast=True)
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("install", type=Path, help="CMake install containing umvc2 and libSDL3.so.0")
    parser.add_argument("disc", type=Path, help="Extracted USA disc directory")
    parser.add_argument("--report", action="store_true", help="Print observed checksums for manual review")
    parser.add_argument("--local-menu", action="store_true", help="Use the six-entry Linux menu introduced in L06")
    args = parser.parse_args()
    if not (args.disc / "1ST_READ.BIN").is_file():
        parser.error("Expected extracted disc files")
    with tempfile.TemporaryDirectory(prefix="mvc2 baseline ") as tmp:
        report = capture(args.install, args.disc, Path(tmp), args.local_menu)
    if args.report:
        print(json.dumps(report, indent=2))
        return
    expected = json.loads(Path(__file__).with_suffix(".json").read_text())
    if args.local_menu:
        # The port creates the profile automatically and starts the intro immediately.
        # Use 0.3.0 (e01d152) with both imports as the Arcade reference. A raw USA
        # mount on that release left out the second disc. Its VMU hashes include the
        # Secret Factor tag at system offset 0x33. Keep the older single-disc fixtures.
        autosave = json.loads(Path(__file__).with_name("linux_autosave.json").read_text())
        expected["boot"]["images"] = autosave["boot_images"]
        expected["16:9"]["images"].update(title=autosave["title"], menu=autosave["boot_images"]["menu"],
                                        arcade=autosave["arcade"])
        for name in ("boot", "16:9"):
            expected[name]["vmu"] = autosave["created"]
        for name in ("edit", "reload"):
            expected[name]["vmu"] = autosave["edited"]
        # The navigation before the checkpoints differs from the old single-disc script.
        for data in (expected, report):
            for case in data.values():
                del case["frames"], case["audio"]
    if report != expected:
        changed = [name for name in sorted(report.keys() | expected.keys()) if report.get(name) != expected.get(name)]
        raise SystemExit("Changed reference cases " + ", ".join(changed))
    print("Both widescreen 940-frame replays and the save round trip passed the reference checks.")


if __name__ == "__main__":
    main()
