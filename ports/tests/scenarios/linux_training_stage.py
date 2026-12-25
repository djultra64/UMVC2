"""STAGE CHANGE in the Training Menu, on every stage imported from both discs.

One run goes through all 28 stages in the menu's order. On each the menu is opened again: its pictures are in the
training stage's file, so a menu that took them from the stage of the fight ended the game. The fight must be on the stage
chosen, the menu must be open when asked for, and RESET FIGHT must keep the stage.

  python3 -B ports/tests/scenarios/linux_training_stage.py GAME DATA
"""

import argparse
from pathlib import Path
import tempfile

from linux_selection import game_symbols, run
from linux_ultimate import read_region
from linux_setup import STAGES as CVS2_STAGES

MENUS = {"original": "520:left,570:b4,610:b4", "ultimate": "520:left,570:b4,600:down,640:b4"}
# Each imported stage uses the base training stage and its own one-based mod ID.
STOCK = (11, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 12, 13, 14, 15, 16)
STAGES = tuple((stage, 0) for stage in STOCK) + tuple((11, i) for i in range(1, len(CVS2_STAGES) + 1))
FIRST, TURN = 2800, 1100


def keys(start, *names):
    return [f"{start + 20 * i}:{name}" for i, name in enumerate(names)]


def check(args, rules):
    symbols = game_symbols(args.game / "umvc2", "training_work", "stage_no", "stage_mod_id")
    events = [MENUS[rules], *(f"{frame}:b1" for frame in range(1060, 2300, 40))]
    marks, expected = [], {}
    for i, stage in enumerate((*STAGES[1:], STAGES[0])):
        start = FIRST + TURN * i
        events += [f"{start}:start", *keys(start + 50, "down", "b4"), *keys(start + 120, "right", "down", "b4"),
                   f"{start + 260}:right", f"{start + 290}:b4"]
        expected[start + 110] = (STAGES[i], 1)
        expected[start + 1080] = (stage, 0)
    end = FIRST + TURN * len(STAGES)
    events += [f"{end}:start", *keys(end + 50, "down", "down", "down", "b4")]
    expected[end + 1000] = (STAGES[0], 0)
    marks = sorted(expected)
    folder = args.root / rules
    log = run(args.game, folder, args.data, None, events, end + 1010, marks, 1200)
    for name in CVS2_STAGES:
        if f"stages: loaded {name} (" not in log or f"stages: using Training instead of {name} (" in log:
            raise AssertionError(f"{rules} failed to load {name}")
    for mark in marks:
        stage = int.from_bytes(read_region(folder, mark, symbols["stage_no"]), "little")
        mod = int.from_bytes(read_region(folder, mark, symbols["stage_mod_id"]), "little")
        work = read_region(folder, mark, symbols["training_work"])
        if (stage, mod, work[0x0E]) != (*expected[mark][0], expected[mark][1]):
            raise AssertionError(f"{rules} frame {mark}: stage {stage}, mod {mod}, menu {work[0x0E]}, expected {expected[mark]}")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("game", type=Path)
    parser.add_argument("data", type=Path, help="Managed data with both Dreamcast games imported")
    args = parser.parse_args()
    args.game, args.data = args.game.resolve(), args.data.resolve()
    with tempfile.TemporaryDirectory(prefix="umvc2-training-stage-") as folder:
        args.root = Path(folder)
        for rules in MENUS:
            check(args, rules)
            print(f"{rules}: {len(STAGES)} stages, the Training Menu open on each", flush=True)


if __name__ == "__main__":
    main()
