"""Check the opening's two name parades in the wide frame against reference hashes."""

import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import tempfile

from linux_setup import scenario_environment

FRAMES = 1830
PARADES = {"parade_1": (1052, 1333), "parade_2": (1541, 1822)}
# The frame log samples only the central 640 columns. Check the whole
# picture at the right and left edges for small figures and silhouettes.
EDGE_FRAMES = (1550, 1560, 1572, 1605, 1610, 1663, 1693, 1764, 1799, 1813)


def run(install, disc, root):
    folder = root / "intro"
    folder.mkdir()
    for name in ("umvc2", "libSDL3.so.0"):
        shutil.copy2(install / name, folder)
    env = scenario_environment()
    env.update(SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy", MVC2_DISC_FILES="1",
               MVC2_CLOCK="1700000000", MVC2_UNLOCK="0", MVC2_FRAMES=str(FRAMES),
               MVC2_SHOT=",".join(map(str, EDGE_FRAMES)),
               MVC2_VMU=str(folder / "savegame.bin"), MVC2_RDTHREADS="4", MVC2_FRAMELOG="frames.log")
    (folder / "umvc2.cfg").write_text("vsync = off\nrenderer = soft\n", encoding="ascii")
    result = subprocess.run([str(folder / "umvc2"), str(disc)], cwd=folder, env=env,
                            capture_output=True, text=True, timeout=300)
    if result.returncode or f"after {FRAMES} frames shown" not in result.stderr:
        raise SystemExit(result.stderr or "The game stopped before the last frame")
    rows = (folder / "frames.log").read_text().splitlines()
    if len(rows) != FRAMES + 1:
        raise SystemExit("Incomplete frame log")
    columns = rows[0].split()
    hashes = {}
    for n, row in enumerate(rows[1:], 1):
        fields = row.split()
        if int(fields[columns.index("frame")]) != n:
            raise SystemExit(f"Wrong frame number at {n}")
        hashes[n] = fields[columns.index("hash")]
    report = {}
    for name, (first, last) in PARADES.items():
        digest = hashlib.sha256()
        for n in range(first, last + 1):
            digest.update(f"{n} {hashes[n]}\n".encode("ascii"))
        report[name] = digest.hexdigest()
    for n in EDGE_FRAMES:
        report[f"wide_{n}"] = hashlib.sha256((folder / f"shot_{n}.bmp").read_bytes()).hexdigest()
    return report


def capture(install, source, root):
    # Never let automatic extraction write into the player's source directory.
    disc = root / "disc"
    disc.mkdir()
    for path in source.iterdir():
        if path.is_file() and path.suffix.upper() in (".BIN", ".PVR", ".INI"):
            shutil.copyfile(path, disc / path.name)
    return run(install, disc, root)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("install", type=Path, help="CMake install containing umvc2 and libSDL3.so.0")
    parser.add_argument("disc", type=Path, help="Extracted USA disc directory")
    parser.add_argument("--report", action="store_true", help="Print observed checksums for manual review")
    args = parser.parse_args()
    if not (args.disc / "1ST_READ.BIN").is_file():
        parser.error("Expected extracted disc files")
    with tempfile.TemporaryDirectory(prefix="mvc2 intro ") as tmp:
        report = capture(args.install, args.disc, Path(tmp))
    if args.report:
        print(json.dumps(report, indent=2))
        return
    expected = json.loads(Path(__file__).with_suffix(".json").read_text())
    if report != expected:
        changed = [name for name in sorted(report) if report[name] != expected.get(name)]
        raise SystemExit("Changed intro checkpoints " + ", ".join(changed))
    print("Both name parades match the reference frames.")


if __name__ == "__main__":
    main()
