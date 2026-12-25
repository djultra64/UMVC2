"""Capture the native Ultimate Versus screen with two fixed trios.

    python3 -B ports/tests/scenarios/linux_versus_portraits.py GAME DATA OUTPUT.bmp

GAME is an unstripped Linux installation. DATA is the managed directory
with both discs imported and all four CvS2 fighters prepared in Disc Setup.
Use --baseline to capture a build from before the gold streaks were added.
Compare the two BMPs and visually check all three portraits on each side.
"""

import argparse
from pathlib import Path
import shutil
import struct
import tempfile

from linux_colors_match import bitmap
from linux_selection import game_symbols, run
from linux_ultimate import read_region, read_works
from linux_vega import KYOSUKE, MAKI, VEGA, LOAD_ID
from linux_yun import YUN, team_battle


CABLE, IRON_MAN = 0x17, 0x33
TEAMS = (((MAKI, 0), (VEGA, 0), (CABLE, 0)),
         ((YUN, 0), (KYOSUKE, 0), (IRON_MAN, 0)))


def check_bands(pixels, width, height):
    # The uncovered strip beside each head has a darker orange band between
    # two yellow ones. Average 5x5 patches so single scanlines cannot pass.
    for name, x, top in (("Yun", 439, 15), ("Kyosuke", 585, 96)):
        def green(offset):
            total = 0
            for y in range(top + offset - 2, top + offset + 3):
                row = height - 1 - y if height > 0 else y
                total += sum((pixels[row * width + xx] >> 8) & 255 for xx in range(x - 2, x + 3))
            return total / 25

        upper, valley, lower = green(29), green(38), green(46)
        if min(upper, lower) - valley < 15:
            raise AssertionError(f"Flat Versus backdrop beside {name}: {upper}, {valley}, {lower}")


def capture(game, data, folder, output, timeout, clean, baseline):
    symbols = game_symbols(game / "umvc2")
    inputs, start = team_battle(TEAMS)
    # Both teams have arrived. Avoid the flare that travels across the letters.
    frame = start - (1132 if clean else 1030)
    run(game, folder, data, None, inputs, frame + 2, [frame], timeout, versus=True,
        options=dict(MVC2_UNLOCK="1", MVC2_RDQUALITY="", MVC2_SHOT=str(frame),
                     MVC2_STATE_RAM="0c000000-0c000010"))
    system = read_region(folder, frame, symbols["SystemWork"])
    remaining = struct.unpack_from("<h", system, 8)[0]
    if system[2:5] != bytes((2, 2, 1)) or system[0x84] != 3 or remaining != (248 if clean else 146):
        raise AssertionError("Expected a settled two-player Versus screen outside the lettering flash")
    works = read_works(folder, frame, symbols)
    # pl_work.h: load_type is the selected ID before the battle actors load.
    actual = tuple(tuple(work[LOAD_ID] for work in works[side::2]) for side in range(2))
    expected = tuple(tuple(fighter for fighter, _ in team) for team in TEAMS)
    if actual != expected:
        raise AssertionError(f"Unexpected Versus lineups at frame {frame}: {actual}, expected {expected}")
    shot = bitmap(folder, frame)
    if not baseline:
        check_bands(*shot)
    with (folder / f"shot_{frame}.bmp").open("rb") as source, output.open("xb") as target:
        shutil.copyfileobj(source, target)
    print(f"{output} (frame {frame}, Versus timer {remaining})")
    print("P1: Maki / Vega / Cable. P2: Yun / Kyosuke / Iron Man.")


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("game", type=Path)
    parser.add_argument("data", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--clean", action="store_true", help="Capture before the lettering appears")
    parser.add_argument("--baseline", action="store_true", help="Skip the band contrast check for an older build")
    parser.add_argument("--timeout", type=int, default=240, help="Game timeout in seconds")
    args = parser.parse_args()
    data = args.data.resolve()
    if not (data / "manifest.txt").is_file():
        parser.error("DATA must be the managed directory containing manifest.txt")
    if not all((data / "fighters" / f"cvs2_PL{slot}_TBL.BIN").is_file()
               for slot in ("08", "24", "25", "2C")):
        parser.error("prepare all four fighters with Disc Setup first")
    if args.output.exists():
        parser.error("OUTPUT already exists")
    if not args.output.parent.is_dir():
        parser.error("the parent directory for OUTPUT must exist")
    with tempfile.TemporaryDirectory(prefix="mvc2-versus-portraits-") as directory:
        capture(args.game.resolve(), data, Path(directory) / "run", args.output.resolve(),
                args.timeout, args.clean, args.baseline)


if __name__ == "__main__":
    main()
