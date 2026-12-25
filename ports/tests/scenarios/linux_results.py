"""Exercise Ultimate timers, KO transitions and character-specific states on Linux."""

import argparse
from pathlib import Path
import struct
import tempfile

from linux_commands import SHOTOS, hold, press, quarter_circle
from linux_selection import VERSUS, game_symbols, run
from linux_profile import balance, system
from linux_ultimate import TRIO, WOLVERINES, controls, read_region, read_works


def value(buf, offset, fmt="h"):
    return struct.unpack_from("<" + fmt, buf, offset)[0]


def expect(ok, message):
    if not ok:
        raise AssertionError(message)


def check(name, battle, works):
    if name.startswith("time"):
        winner = {"time-tie": -1, "time-first": 0, "time-second": 1}[name]
        expect(battle[198][3] == 1 and value(battle[198], 0x3e, "b") == winner, name)
    elif name.startswith("ko"):
        expect(battle[15][0x37] == (1 if name == "ko-tag" else 3) and works[15][1][0x1dc],
               "P2 was not knocked out")
        if name == "ko-tag":
            expect(battle[220][0] == 4 and works[220][3][0] and not works[220][3][0x411],
                   "The surviving reserve did not become point")
        else:
            expect(battle[220][0] == 6 and battle[220][0x3e] == 0, "The last KO did not end the fight")
    elif name == "jin":
        expect(not works[26][0][0x2ac] and works[32][0][0x2ac] == 1,
               "Saotome Shine must wait for the last survivor")
    elif name == "samurai":
        expect(value(works[45][0], 0x2c0, "i") == 2 and value(works[45][0], 0x2bc, "i") == 1152
               and 0 < value(works[160][0], 0x2bc, "i") < 1152, "Ice activation or duration")
    elif name == "rogue":
        expect(works[20][0][0x1e9] == 11 and value(works[20][0], 0x2d0, "i") == 900
               and 0 < value(works[160][0], 0x2d0, "i") < 900 and value(works[160][1], 0x420) < 144,
               "Power Drain failed to hit and grant a timed boost")
    elif name == "servbot":
        expect(works[14][0][0x1e9] == 5 and works[14][0][0x202] & 128 and battle[82][0x5a] == 2,
               "King Kobun failed to apply armor or spend a bar")


def case(name, symbols):
    work, length = symbols["pl_work"]
    vs = symbols["vs_sys_work"][0]
    stride = length // 6
    pokes, keys = [], []

    def health(i, life, at):
        for field in (0x420, 0x424):
            pokes.append((work + stride * i + field, 2, life, at))

    if name.startswith("time"):
        teams = (TRIO, WOLVERINES) if name != "time-second" else (WOLVERINES, TRIO)
        marks = (198,)
        pokes.append((vs + 0x40, 2, 257, 0))
        for side, team in enumerate(teams):
            for slot in range(len(team)):
                winner = 0 if name == "time-first" else 1
                life = 71 if name != "time-tie" and side != winner and slot == 2 else 72
                health(2 * slot + side, life, 0)
    elif name.startswith("ko"):
        teams = (SHOTOS, TRIO)
        marks = (15, 220)
        health(1, 1, -5)
        if name == "ko-last":
            for slot in (3, 5):
                health(slot, 0, -5)
                pokes.append((work + stride * slot + 0x1dc, 1, 255, -5))
            pokes.append((vs + 0x37, 1, 2, -5))
        keys = hold(-110, -12, "right") + press(0, "b2")
    else:
        fighter = {"jin": 55, "samurai": 47, "servbot": 58, "rogue": 10}[name]
        teams = (((fighter, 0), (15, 1), (19, 2)), SHOTOS[1:] + SHOTOS[:1])
        pokes.append((vs + 0x5a, 2, 771, -300))
        if name == "jin":
            marks = (26, 32)
            health(0, 50, 0)
            for slot in (2, 4):
                health(slot, 0, 30)
                pokes.append((work + slot * stride + 0x1dc, 1, 255, 30))
            pokes.append((vs + 0x36, 1, 2, 30))
        elif name == "servbot":
            marks = (14, 82)
            keys = quarter_circle(0, "b4 b5")
        else:
            marks = (20, 45, 160)
            if name == "rogue":
                keys = hold(-95, -10, "right")
            keys += press(0, "down") + press(3, "left") + press(6, "b4")
    script, last = controls(VERSUS, teams)
    start = last + (1360 if name.startswith("time") else 1450)
    inputs = [script] + [f"{start + int(n)}:{k}" for n, k in (e.split(":") for e in keys)]
    changes = ",".join(f"{a:x}:{size}:{v}@{start + n}" for a, size, v, n in pokes)
    return start, inputs, changes, marks


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    choices = ("time-tie", "time-first", "time-second", "ko-last", "ko-tag", "jin", "samurai", "rogue", "servbot")
    parser.add_argument("game", type=Path)
    parser.add_argument("disc", type=Path)
    parser.add_argument("--case", action="append", choices=choices)
    args = parser.parse_args()
    game, disc = args.game.resolve(), args.disc.resolve()
    symbols = game_symbols(game / "umvc2", "vs_sys_work")
    with tempfile.TemporaryDirectory(prefix="mvc2-results-") as tmp:
        root = Path(tmp)
        run(game, root / "boot", disc, None, (), 500, (), 180)
        for name in args.case or choices:
            start, inputs, changes, marks = case(name, symbols)
            folder = root / name
            run(game, folder, disc, root / "boot/savegame.bin", inputs, start + max(marks) + 15,
                [start + n for n in marks], 230, versus=True,
                options={"MVC2_POKE": changes})
            battle = {n: read_region(folder, start + n, symbols["vs_sys_work"]) for n in marks}
            works = {n: read_works(folder, start + n, symbols) for n in marks}
            check(name, battle, works)
            # The reversed trios have a slightly different start time. The card
            # gets the play award on a draw and one bonus for either human win.
            expected = {"time-tie": 150, "time-first": 450, "time-second": 456, "ko-last": 436, "ko-tag": 0}
            if name in expected:
                points = balance(system(folder / "savegame.bin"))
                expect(points == expected[name], f"{name} saved {points} points, expected {expected[name]}")
            print(f"{name} passed", flush=True)


if __name__ == "__main__":
    main()
