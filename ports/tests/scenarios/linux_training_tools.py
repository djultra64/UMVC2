"""Training Tools from the native menu, in both rulesets, using the actual fight.

Run with python3 -B ports/tests/scenarios/linux_training_tools.py GAME DATA.
The first team walks up to Cable and chains four normals. Check the readout against
life lost, then start a new combo, clear the records, and reset with Taunt + Start.
Also check command-list navigation and switching to CPU play and back.
"""
import argparse
from pathlib import Path
import struct
import tempfile

from linux_selection import game_symbols, run
from linux_training_stage import MENUS, keys
from linux_ultimate import read_region


def tools(frame, *changes):
    return [f"{frame}:start", *keys(frame + 50, "down", "b4"),
            *keys(frame + 120, "right", "down", "down", "b4"), *keys(frame + 300, *changes)]


def check(game, data, root, rules):
    symbols = game_symbols(game / "umvc2", "training_work", "training_stats")
    folder = root / rules
    events = [MENUS[rules], *(f"{t}:b1" for t in range(1060, 2300, 40)),
              *tools(2800, "right", "down", "right", "down", "right", "down", "right", "start"),
              *(f"{t}:right" for t in range(3280, 3360, 5)),
              "3360:b1", "3368:b4", "3376:b1", "3384:b4",
              *(f"{t}:right" for t in range(3610, 3650, 5)), "3650:b1",
              *tools(3800, *["down"] * 7, "b4", "right", "right", "right", "b5", "down", "down", "b4", "start"),
              "4500:taunt", "4500:start",
              *tools(5500, "left", "down", "left", "down", "left", "down", "left", "start"),
              *tools(6100, *["down"] * 8, "b4"), *tools(7900, *["down"] * 8, "b4")]
    marks = [2790, 3270, 3445, 3600, 3750, 4250, 4310, 4450, 5450, 6050, 7700, 9500]
    run(game, folder, data, None, events, marks[-1] + 5, marks, 360,
        options={"MVC2_STATE_RAM": "0c000000-0c000010", "MVC2_SHOT": "4250,4310"})

    def region(name, at):
        return read_region(folder, at, symbols[name])

    def options(at):
        work = region("training_work", at)
        return work[9], work[16], work[17], work[18]

    def attack(at):
        return struct.unpack_from("<8i", region("training_stats", at))

    def life(at):
        players = region("pl_work", at)
        return struct.unpack_from("<h", players, len(players) // 6 + 0x420)[0]

    def cpu(at):
        players = region("pl_work", at)
        return tuple(players[i * (len(players) // 6) + 0x525] for i in (0, 1))

    assert options(2790) == options(6050) == (0, 0, 0, 0), (rules, "off", options(6050))
    assert options(3270) == options(5450) == (1, 1, 1, 1), (rules, "settings", options(5450))
    hits, damage, last, best, longest, biggest, _, _ = attack(3445)
    assert hits == longest == 4 and damage == best == life(3270) - life(3445), (rules, attack(3445), life(3445))
    assert 0 < last <= biggest < damage and life(3445) == life(3600), (rules, "life or last hit")
    assert attack(3600)[:6] == attack(3445)[:6], (rules, "lost the last combo")
    assert attack(3750)[:5] == (1, life(3600) - life(3750), life(3600) - life(3750), best, longest), (
        rules, "second combo", attack(3750), life(3600), life(3750))
    assert region("training_work", 4250)[3] == 1 and region("training_work", 4310)[3] == 4
    assert (folder / "shot_4250.bmp").read_bytes() != (folder / "shot_4310.bmp").read_bytes()
    assert attack(4450)[:6] == (0,) * 6 and life(4450) == life(3750), (rules, "clear stats", attack(4450))
    assert life(5450) == life(3270) == 144, (rules, "quick reset", life(5450))
    assert cpu(7700) == (1, 1) and cpu(9500) == (0, 0), (rules, "spectate", cpu(7700), cpu(9500))
    print(f"{rules}: {hits} hits, {damage} damage, new combo, options, move list, reset and CPU control passed", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("data", type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="umvc2-training-tools-") as folder:
        for rules in MENUS:
            check(args.game.resolve(), args.data.resolve(), Path(folder), rules)


if __name__ == "__main__":
    main()
