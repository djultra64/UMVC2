"""Check Ultimate commands against actual battle frames in a private Linux installation."""

import argparse
from pathlib import Path
import tempfile

from linux_selection import VERSUS, game_symbols, run
from linux_ultimate import TRIO, WOLVERINES, controls, read_works


CABLE = ((23, 0), (19, 1), (20, 2))
SHOTOS = ((0, 0), (39, 0), (15, 0))


def press(at, keys):
    return [f"{at}:{key}" for key in keys.split()]


def hold(start, end, keys):
    return [event for at in range(start, end, 5) for event in press(at, keys)]


def quarter_circle(at, buttons):
    return press(at, "down") + press(at + 3, "right") + press(at + 6, buttons)


def check(states, frame, side, active, point=None, actions=None):
    works = states[frame][side::2]
    live = {i for i, w in enumerate(works) if w[0]}
    order = {i for i, w in enumerate(works) if not w[0x411]}
    moves = {i: works[i][0x255] for i in actions or {}}
    if live != active or (point is not None and order != {point}) or moves != (actions or {}):
        raise AssertionError(f"P{side + 1} at +{frame} got works {live}, point {order}, moves {moves}, "
                             f"expected {active}, {point}, {actions}")


def assists(first, second):
    def verify(states):
        for side in range(2):
            slot = (first, second)[side]
            check(states, 10, side, {0, slot}, 0, {slot: 8})
    return verify


def tags(states):
    for side in range(2):
        check(states, 175, side, {1}, 1)


def team_hyper(states):
    for side in range(2):
        check(states, 100, side, {0, 1, 2}, 0, {0: 4, 1: 5, 2: 5})


def delayed_hyper(states):
    check(states, 125, 0, {0, 1}, 1, {1: 6})
    check(states, 270, 0, {1}, 1)


def counter(states):
    check(states, 25, 0, {0, 1}, 1, {1: 3})
    check(states, 170, 0, {1}, 1)


def snapback(replacement):
    def verify(states):
        # Verify impact before inspecting the replacement.
        if states[60][1][0x1D0] != 32:
            raise AssertionError("Snapback missed")
        check(states, 260, 1, {replacement}, replacement)
        incoming = states[260][1 + 2 * replacement]
        if not incoming[0x12C] or incoming[0x1D0] == 32:
            raise AssertionError("Snapback left the target offscreen")
    return verify


def cases():
    yield "assists-a", (TRIO, TRIO), press(0, "b3 p2b6"), (10,), assists(1, 2)
    yield "assists-b", (TRIO, TRIO), press(0, "b6 p2b3"), (10,), assists(2, 1)
    yield "tags", (TRIO, WOLVERINES), press(0, "b1 b4 p2b1 p2b4"), (175,), tags
    yield "thc", (TRIO, SHOTOS), press(0, "b3 b6 p2b3 p2b6"), (100,), team_hyper
    yield "dhc", (SHOTOS, CABLE), quarter_circle(0, "b1 b2") + quarter_circle(70, "b1 b2"), (125, 270), delayed_hyper
    guard = hold(-110, -12, "right") + hold(-4, 14, "left")
    yield "counter", (SHOTOS, SHOTOS), guard + press(0, "p2b2") + press(12, "down") + press(16, "b3"), (25, 170), counter
    approach = hold(-95, -10, "right") + quarter_circle(0, "b6")
    yield "snap", (CABLE, SHOTOS), approach, (60, 260), snapback(2)
    yield "snapko", (CABLE, SHOTOS), approach, (60, 260), snapback(1)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("disc", type=Path)
    parser.add_argument("--case", action="append", choices=[name for name, *_ in cases()])
    args = parser.parse_args()
    game, disc = args.game.resolve(), args.disc.resolve()
    symbols = game_symbols(game / "umvc2", "vs_sys_work")
    vs = symbols["vs_sys_work"][0]
    with tempfile.TemporaryDirectory(prefix="mvc2-commands-") as tmp:
        root = Path(tmp)
        run(game, root / "boot", disc, None, (), 500, (), 180)
        for name, teams, events, marks, verify in cases():
            if args.case and name not in args.case:
                continue
            script, last = controls(VERSUS, teams)
            offset = last + (1450 if name.startswith("snap") or name == "counter" else 1360)
            keys = [f"{offset + int(n)}:{key}" for n, key in (entry.split(":") for entry in events)]
            folder = root / name
            options = {}
            if name == "snapko":
                # Isolate a reserve KO after impact and before the forced switch.
                work, size = symbols["pl_work"]
                reserve = work + 5 * (size // 6)
                options["MVC2_POKE"] = ",".join(f"{reserve + field:x}:{width}:{value}@{offset + 61}"
                    for field, width, value in ((0x420, 2, 0), (0x424, 2, 0), (0x1DC, 1, 255)))
            if name in ("dhc", "thc"):
                # Three bars per side. The motions, recipients and meter spending run normally.
                options["MVC2_POKE"] = f"{vs + 0x5A:x}:2:771@{offset - 30}"
            run(game, folder, disc, root / "boot/savegame.bin", (script, *keys), offset + max(marks) + 15,
                [offset + n for n in marks], 230, versus=True, options=options)
            verify({n: read_works(folder, offset + n, symbols) for n in marks})
            print(f"{name} passed", flush=True)


if __name__ == "__main__":
    main()
