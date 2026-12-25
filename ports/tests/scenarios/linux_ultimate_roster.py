"""Start each of the 56 fighters on point in Ultimate Versus and call both reserves.

Each fighter also occupies each reserve slot once. This uses the normal menus and
virtual controllers, without forcing health, characters, animation or resources.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import tempfile

from linux_commands import check
from linux_selection import VERSUS, game_symbols, run
from linux_ultimate import GRID, controls, read_works, verify


FIGHTERS = sorted(f for row in GRID for f in row if f >= 0)


def team(i):
    return tuple((FIGHTERS[(i + j) % len(FIGHTERS)], j) for j in range(3))


def match(game, disc, root, symbols, first):
    teams = (team(first), team(first + 1))
    script, last = controls(VERSUS, teams)
    go = last + 1460
    # Separate the fighters first so a long jab cannot interrupt the other input.
    inputs = [script, *(f"{go+t}:{side}" for t in range(-100, -35, 5) for side in ("left", "p2right"))]
    for t, button in ((0, "b1"), (90, "b3"), (500, "b6")):
        inputs.extend(f"{go + t}:{pad}{button}" for pad in ("", "p2"))
    marks = (-5, 3, 6, 9, 100, 510)
    folder = root / f"match-{first // 2:02d}"
    run(game, folder, disc, root / "boot/savegame.bin", inputs, go + 520,
        [go + t for t in marks], 350, versus=True,
        options={"MVC2_RDTHREADS": "2", "MVC2_STATE_RAM": "0c000000-0c000010"})
    verify(folder, VERSUS, teams, go - 5, symbols, check_gauge=True)
    states = {t: read_works(folder, go + t, symbols) for t in marks[1:]}
    for side in range(2):
        moves = [states[t][side][0x1d0] for t in (3, 6, 9)]
        if 20 not in moves:
            raise AssertionError(f"{folder.name} P{side+1} fighter {teams[side][0]} missed LP: {moves}")
        for frame, reserve in ((100, 1), (510, 2)):
            check(states, frame, side, {0, reserve}, 0, {reserve: 8})
    print(f"{folder.name} passed with {teams[0][0][0]:02X} and {teams[1][0][0]:02X} on point", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("disc", type=Path)
    parser.add_argument("--jobs", type=int, default=1, choices=range(1, 9))
    parser.add_argument("--match", type=int, action="append", choices=range(28))
    args = parser.parse_args()
    if FIGHTERS != [i for i in range(59) if i not in (24, 25, 26)]:
        raise AssertionError("The selection grid must contain all 56 playable fighters exactly once")
    game, disc = args.game.resolve(), args.disc.resolve()
    symbols = game_symbols(game / "umvc2", "vs_sys_work")
    with tempfile.TemporaryDirectory(prefix="mvc2-roster-") as tmp:
        root = Path(tmp)
        run(game, root / "boot", disc, None, (), 500, (), 180)
        failures = []
        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            jobs = [pool.submit(match, game, disc, root, symbols, 2*i) for i in args.match or range(28)]
            for job in jobs:
                try:
                    job.result()
                except AssertionError as error:
                    failures.append(str(error))
        if failures:
            raise SystemExit("\n".join(failures))


if __name__ == "__main__":
    main()
