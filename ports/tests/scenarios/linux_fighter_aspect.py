"""Compare fighter pixels in a real local match, using the two prepared discs.

    python3 -B ports/tests/scenarios/linux_fighter_aspect.py GAME DATA
"""

import argparse
from math import isclose
from pathlib import Path
import struct
import tempfile

from linux_kyosuke import objects
from linux_selection import game_symbols, run
from linux_ultimate import read_works
from linux_yun import KYOSUKE, VEGA, YUN, team_battle

RYU, KEN, MAKI = 0, 39, 63
KYOSUKE_SIZE = 14 / 15


def check_preview(folder, frame, symbols, points=None):
    works = read_works(folder, frame, symbols)
    models = {w[0x20]: w for w in objects(folder, frame, symbols, "sel_name_main")}
    if set(models) != {0, 1}:
        raise AssertionError(f"Missing standing figure at frame {frame}")
    origins = {}
    for side, model in models.items():
        fighter = works[model[0x21] * 2 + side][0x52C]
        if (points and fighter != points[side]) or (not points and fighter >= 59):
            raise AssertionError(f"Unexpected figure {fighter} on P{side + 1} at frame {frame}")
        # DM01 models 177 and 178 each map a square of the stance texture
        # onto 168 by 215.04 units. Their matrix must undo this only for
        # square pixels. Both sides switch back to native art on pick two.
        matrix = struct.unpack_from("<16f", model, 0x88)
        width = abs(matrix[0]) * 168
        size = KYOSUKE_SIZE if fighter == KYOSUKE else 1.0
        want = (215.04 if fighter in (KYOSUKE, VEGA, YUN, MAKI) else 168) * size
        if not isclose(width, want, abs_tol=0.001) or not isclose(matrix[5], size, abs_tol=0.0001):
            raise AssertionError(f"Select P{side + 1}, fighter {fighter} spans {width:.3f}, expected {want}")
        # The mesh centre samples U=132.5. Changing the aspect must keep
        # the stance origin at U=128 and V=256-211 in place on each side.
        pivot = (1 if side == 0 else -1) * 4.5 * 168 / 184
        foot = (45 - 124.5) * 215.04 / 184
        origins[side] = tuple(matrix[12+i] + pivot * matrix[i] + foot * matrix[4+i] for i in range(3))
    return origins


def check_combat(folder, frame, symbols, points):
    for side, (work, fighter) in enumerate(zip(read_works(folder, frame, symbols), points), 1):
        if work[1] != fighter or not work[0x12C] or work[0x14D]:
            raise AssertionError(f"Expected visible fighter {fighter} in a normal pose on P{side}")
        # The player's scale participates in collisions. Only the projection of
        # the picture should change. The opening camera keeps the same height.
        if struct.unpack_from("<ff", work, 0x50) != (1.0, 1.0):
            raise AssertionError(f"Changed gameplay scale on P{side}, fighter {fighter}")
        x, y = struct.unpack_from("<ff", work, 0xEC)
        want = 7 / 9 if fighter in (RYU, KEN) else 1.0
        height = 480 / 224 * (KYOSUKE_SIZE if fighter == KYOSUKE else 1.0)
        if not isclose(y, height, abs_tol=0.0001) or not isclose(x, want * y, abs_tol=0.0001):
            raise AssertionError(f"Fighter {fighter} on P{side} draws at {x:.5f} × {y:.5f}, "
                                 f"expected {want * height:.5f} × {height:.5f}")


def check_pair(game, folder, data, symbols, points):
    reserve = 23 if points[1] == KEN else KEN
    teams = (((points[0], 0), (19, 1), (10, 2)), ((points[1], 0), (reserve, 1), (15, 2)))
    keys, start = team_battle(teams)
    # Both cursors reach their first choices by 1140. P1 Ryu already closes
    # the first panel at 1182. Sample each pair while both panels are open.
    first, second = 1160, 1380
    run(game, folder, None, None, keys, start + 9, [first, second, start + 6], 180, True,
        dict(MVC2_DATA=str(data), RECOMPLAUNCHER_DATA="", MVC2_STAGE="102", MVC2_UNLOCK="1",
             MVC2_STATE_RAM="0c000000-0c000010"))
    check_combat(folder, start + 6, symbols, points)
    before = check_preview(folder, first, symbols, points)
    after = check_preview(folder, second, symbols)
    for side in (0, 1):
        if not all(isclose(x, y, abs_tol=0.001) for x, y in zip(before[side], after[side])):
            raise AssertionError(f"Select P{side + 1} origin moved from {before[side]} to {after[side]}")
    print(f"Verified P1 {points[0]} and P2 {points[1]} in selection and combat", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("data", type=Path)
    args = parser.parse_args()
    game, data = args.game.resolve(), args.data.resolve()
    symbols = game_symbols(game / "umvc2", "Global_work", "sel_name_main")
    with tempfile.TemporaryDirectory(prefix="fighter-aspect-") as temp:
        for pair in ((KYOSUKE, KEN), (KEN, KYOSUKE), (YUN, VEGA), (KYOSUKE, RYU),
                     (VEGA, KYOSUKE), (RYU, YUN), (MAKI, KYOSUKE), (RYU, MAKI)):
            check_pair(game, Path(temp) / f"{pair[0]}-{pair[1]}", data, symbols, pair)
    print("Fighter proportions verified on both sides")


if __name__ == "__main__":
    main()
