"""The two moves Yun shares with Yang, from input to recovery.

    python3 -B ports/tests/scenarios/linux_yun_yang.py GAME DATA [--case NAME] [--jobs N]

GAME is an unstripped i386 installation. DATA contains the two prepared
discs. Every case runs a local match and reads both fighters on chosen frames.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import struct
import tempfile

from linux_kyosuke import number, objects
from linux_selection import game_symbols, run
from linux_ultimate import read_region, read_works
from linux_vega import ACTION, COMBO, GROUP, HEALTH, ID, METER, SLOT, hold, press
from linux_yun import YUN, motion, team_battle

RYU, SERVBOT, JUGGERNAUT, RUBY = 0, 58, 52, 19
SPECIAL, DAMAGE, DIZZY = 21, 13, 14
ROUTINE, STATE = 5, 6
AIR_RECOVER, GET_UP, DOWN = 15, 17, 23
FLOOR_STEP = 61      # the fall in one frame, 30 a step and at most two steps


def raishin(walk=48):
    return hold(1, walk, "right") + motion(52, "236", "kK")


def hiten(jump=30, at=39):
    return hold(1, 26, "right") + press(jump, "up") + motion(at + 15, "214", "kK")


def chain(at):
    """The launcher, four blows in the air, then the dive."""
    return (hold(1, 48, "right") + press(52, "down", "b2") + hold(60, 17, "up") +
            [(78 + i * 12, "b" + key) for i, key in enumerate("1414")] + motion(at, "214", "kK"))


def corner(inputs):
    """Walk the pair to the right wall first."""
    return hold(1, 190, "right") + hold(1, 195, "p2right") + [(t + 200, key) for t, key in inputs]


# name: inputs, opponent, hits, bars left, the tick after which to look closely again
CASES = {
    "raishin": (raishin(), RYU, 7, 2, 200),
    "raishin-small": (raishin(), SERVBOT, 7, 2, 200),
    "raishin-big": (raishin(), JUGGERNAUT, 7, 2, 200),
    "raishin-reach": (raishin(22), RYU, 7, 2, 205),
    "raishin-far": (raishin(6), RYU, 0, 2, 0),
    "raishin-guard": (raishin() + hold(60, 200, "p2right"), RYU, 0, 2, 0),
    "raishin-corner": (corner(raishin()), RYU, 7, 2, 400),
    "raishin-corner-small": (corner(raishin()), SERVBOT, 7, 2, 400),
    "hiten": (hiten(), RYU, 14, 0, 310),
    "hiten-small": (hiten(), SERVBOT, 14, 0, 312),
    "hiten-big": (hiten(), JUGGERNAUT, 14, 0, 310),
    "hiten-jump": (hiten() + hold(33, 3, "p2up"), RYU, 14, 0, 312),
    "hiten-landing": (hiten(at=44) + hold(33, 3, "p2up"), RUBY, 14, 0, 320),
    "hiten-chain": (chain(121), RYU, 19, 0, 376),
    "hiten-corner": (corner(hiten()), RYU, 14, 0, 510),
}


def other_side(inputs):
    turn = {"left": "right", "right": "left"}
    result = []
    for t, key in inputs:
        mine = not key.startswith("p2")
        key = key.removeprefix("p2")
        result.append((t, ("p2" if mine else "") + turn.get(key, key)))
    return result


def height(w):
    return struct.unpack_from("<f", w, 0x38)[0]


def check_case(game, folder, symbols, settings, name, side):
    inputs, opponent, hits, bars, tick = CASES[name]

    def check(actual, wanted, label):
        if actual != wanted:
            raise AssertionError(f"{label}: {actual!r}, expected {wanted!r}")

    yun = ((YUN, 0), (23, 1), (39, 1))
    rival = ((opponent, 0), (15, 1), (5, 1))
    keys, start = team_battle((rival, yun) if side else (yun, rival))
    if side:
        inputs = other_side(inputs)
    offset = 200 if "corner" in name else 0
    # Each frame of the capture and the fall, then the whole series sparsely.
    if name.startswith("hiten"):
        # The chain meets the opponent high up, so look at the fall for longer.
        first = 170 if name == "hiten-chain" else 106 + offset
        marks = {*range(first, first + 54), *range(first + 54, tick, 4), *range(tick, tick + 100, 3)}
    else:
        marks = {*range(104 + offset, 216 + offset, 2), *range(216 + offset, 316 + offset, 3)}
    marks = sorted(marks)
    meter = f"{symbols['vs_sys_work'][0] + METER:x}:2:771@{start - 30}"
    run(game, folder, None, None, [*keys, *(f"{start + t}:{key}" for t, key in inputs)], start + marks[-1] + 3,
        [start + t for t in marks], 240, True, dict(settings, MVC2_UNLOCK="1", MVC2_POKE=meter))
    frames = []
    for t in marks:
        works = read_works(folder, start + t, symbols)
        frames.append((t, works[side], works[side ^ 1]))
    check((frames[0][1][ID], frames[0][2][ID]), (YUN, opponent), "point fighters")
    check(max(number(p, COMBO) for _, p, _ in frames), hits, "hits")
    check(read_region(folder, start + marks[-1], symbols["vs_sys_work"])[METER + side], bars, "meter")

    if not hits:
        # After a guard or a miss Yun still waits for his partner to leave.
        waits = [t for t, p, _ in frames if t <= 180 and p[GROUP] != SPECIAL]
        check(waits, [], "Yun recovered early")
        return
    lives = [number(q, HEALTH) for _, _, q in frames]
    last = next(i for i, life in enumerate(lives) if life == lives[-1])
    check(lives[-1] < lives[0], True, "damage")

    # Yun is free before the opponent can so much as recover in the air.
    free = next((t for t, p, _ in frames[last:] if p[ROUTINE] == 0 and p[GROUP] != SPECIAL), None)
    back = next((t for t, _, q in frames[last:] if q[ROUTINE] == 0 and q[ACTION] not in (AIR_RECOVER, GET_UP, DOWN)), None)
    if free is None or back is None or back - free < 6:
        raise AssertionError(f"Yun is free at {free} and the opponent at {back}")

    # Between blows the opponent recoils more than once and sways standing.
    poses = {(q[GROUP], q[SLOT]) for _, _, q in frames[:last] if q[ROUTINE] in (2, 3)}
    check(any(group == DIZZY for group, _ in poses), True, "standing sway")
    check(len({slot for group, slot in poses if group == DAMAGE}) >= 2, True, "distinct recoils")

    if name.startswith("hiten"):
        held = [(t, p, q) for t, p, q in frames if q[ROUTINE] == 2 and p[STATE] == 4]
        for (t, p, q), (u, r, s) in zip(held, held[1:]):
            if u == t + 1 and max(height(p) - height(r), height(q) - height(s)) > FLOOR_STEP:
                raise AssertionError(f"the fall skips at {u}")
        check((held[-1][2][GROUP], height(held[-1][2]) < 1), (DIZZY, True), "standing before the series")
        down = any(q[ACTION] in (GET_UP, DOWN) for _, _, q in frames[last:])
        check(down, True, "knockdown after the joint kick")
    ends = start + marks[-1]
    check(len(list(objects(folder, ends, symbols, "yn_actor_move"))), 0, "unreleased Yang")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("data", type=Path)
    parser.add_argument("--case", action="append", choices=[*CASES])
    parser.add_argument("--jobs", type=int, choices=range(1, 6), default=2)
    args = parser.parse_args()
    game, data = args.game.resolve(), args.data.resolve()
    if not (data / "fighters" / "cvs2_PL2C_TBL.BIN").is_file():
        parser.error("prepare the fighters with Disc Setup first")
    symbols = game_symbols(game / "umvc2", "Global_work", "vs_sys_work", "yn_actor_move")
    settings = dict(MVC2_DATA=str(data), RECOMPLAUNCHER_DATA="", MVC2_STAGE="102", MVC2_STATE_RAM="0c000000-0c000010")

    def exercise(name, side):
        with tempfile.TemporaryDirectory(prefix=f"yang-{name}-") as temp:
            check_case(game, Path(temp) / "match", symbols, settings, name, side)
        print(f"{name} P{side + 1} passed", flush=True)

    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        tasks = {(name, side): pool.submit(exercise, name, side)
                 for name in dict.fromkeys(args.case or CASES) for side in (0, 1)}
        failures = [f"{name} P{side + 1}: {task.exception()}" for (name, side), task in tasks.items() if task.exception()]
    if failures:
        raise SystemExit("\n".join(failures))
    print(f"{len(tasks)} Yun and Yang scenarios passed")


if __name__ == "__main__":
    main()
