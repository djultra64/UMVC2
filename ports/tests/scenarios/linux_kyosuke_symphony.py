#!/usr/bin/env python3
"""Kyosuke's Final Symphony at the end of a ground combo.

    python3 -B ports/tests/scenarios/linux_kyosuke_symphony.py GAME DATA [--jobs N] [--rivals 19,58 | all]

The hits before it and its 13 contacts must be one combo, for both players, in the middle and in the corner.
A guarded normal, a rival swept to the floor and one sent up by the launcher are not caught. Nor is one on
his way out of a snapback or under Anakaris's curse, put there while the heavy punch still holds him. --rivals all
repeats the heavy punch route against the whole roster, with crouching light kick for Servbot, who is too short.
"""
import argparse
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from linux_kyosuke import versus as select
from linux_ultimate import CVS2_GRID
from linux_vega import (CAUGHT, EDGE, HEALTH, LIFE, METER, P1, P2, ROUTINE, game_symbols, hold, number, position,
                        press, read_region, read_works, run)

KYOSUKE, SERVBOT, COMBO = 59, 58, 0x26C
MATES = (39, 15)    # the other side's fixed partners in the selection script
# The normals, the tick its half circle starts, and the hits before the grab.
ROUTES = {
    "hp": (press(48, "b2"), 50, 1),
    "hk": (press(48, "b5"), 50, 1),
    "crouch-lp": (press(58, "b1"), 50, 1),
    "crouch-lk": (press(58, "b4"), 50, 1),
    "lp-hp": (press(48, "b1") + press(58, "b2"), 62, 2),
    "lp-lk-hp": (press(48, "b1") + press(57, "b4") + press(66, "b2"), 70, 2),
    "low-lk-hp": (press(48, "down", "b4") + press(57, "b2"), 61, 2),
}
REFUSED = {
    "guarded": (press(48, "b2") + hold(30, 120, "p2right"), 50),
    "swept": (press(58, "b5"), 50),
    "launched": (press(58, "b2"), 50),
    "snapped": (press(48, "b2"), 50),
    "cursed": (press(48, "b2"), 50),
}
# The reaction (dm_no) written over the rival's, at the height of the grab, until the grab has passed.
REACTIONS = {"snapped": 12, "cursed": 20}
TIMER, HEIGHT, REACTION = 0x1C, 0x38, 0x233
STEP, END = 2, 460


def half_circle(tick):
    path = ("right",), ("right", "down"), ("down",), ("down", "left"), ("left",)
    return [(tick + i * 3 if tick != 50 else tick + i * 5, key) for i, keys in enumerate(path) for key in keys] + \
        press(tick + (22 if tick == 50 else 14), "b4", "b5")


def exercise(game, data, symbols, case):
    name, side, place, rival = case
    events, tick = (ROUTES.get(name) or REFUSED[name])[:2]
    foe, sign = side ^ 1, -1 if side else 1
    if side == P1:
        keys, start = select(opponent=rival)
    else:
        keys, start = select(opponent=KYOSUKE, fighter=rival)
    turn = {"left": "right", "right": "left"}
    for at, key in events + half_circle(tick):
        if side == P2:
            key = turn.get(key[2:], key[2:]) if key.startswith("p2") else "p2" + turn.get(key, key)
        keys.append(f"{start + at}:{key}")
    near, far = {"middle": (-35, 35), "corner": (EDGE - 70, EDGE)}[place]
    address, size = symbols["pl_work"]
    changes = [f"{symbols['vs_sys_work'][0] + METER:x}:2:771@{start - 30}"]
    changes += [f"{address + size // 6 * who + 0x34:x}:4:f{x * sign}@{start + t}"
                for t in range(-300, 45, 10) for who, x in ((side, near), (foe, far))]
    if name in REACTIONS:
        work = address + size // 6 * foe
        for t in range(start + 100, start + 136):
            changes += [f"{work + REACTION:x}:1:{REACTIONS[name]}@{t}", f"{work + TIMER:x}:2:60@{t}",
                        f"{work + HEIGHT:x}:4:f60@{t}"]
    marks = range(46, END, STEP)
    settings = dict(MVC2_DATA=str(data), RECOMPLAUNCHER_DATA="", MVC2_STAGE="102", MVC2_UNLOCK="1",
                    MVC2_STATE_RAM="0c000000-0c000010", MVC2_POKE=",".join(changes))
    label = f"{name} p{side + 1} {place} against {rival}"
    with tempfile.TemporaryDirectory(prefix="symphony-") as temp:
        folder = Path(temp) / "game"
        run(game, folder, None, None, keys, start + END + 3, [start + t for t in marks], 240, True, settings)
        works = {t: read_works(folder, start + t, symbols) for t in marks}
        meter = read_region(folder, start + END - STEP, symbols["vs_sys_work"])[METER + side]

    def need(condition, why):
        if not condition:
            raise AssertionError(f"{label}: {why}")

    combo = max(number(works[t][foe], COMBO) for t in marks)
    life = number(works[END - STEP][foe], HEALTH)
    held = any(works[t][foe][ROUTINE] == CAUGHT for t in marks)
    need(meter < 3, "the Symphony never started")
    if name in REFUSED:
        need(not held, "caught a rival that must be out of reach")
    else:
        need(held, f"missed the rival, {combo} hits")
        need(combo >= ROUTES[name][2] + 13, f"{combo} hits, the combo was broken")
        need(life < LIFE - 50, f"only {LIFE - life} damage")
    need(number(works[END - STEP][side], HEALTH) == LIFE, "Kyosuke was hurt")
    # The snapback written over him has no partner to bring in, so that rival never comes back from it.
    free = (side,) if name == "snapped" else (side, foe)
    need(not any(works[END - STEP][who][ROUTINE] for who in free), "still trapped")
    need(all(abs(position(works[t][who])[0]) <= EDGE + 40 for t in marks for who in (side, foe)), "left the stage")
    return f"{label}: {combo} hits, {LIFE - life} damage"


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("game", type=Path)
    parser.add_argument("data", type=Path)
    parser.add_argument("--jobs", type=int, default=6)
    parser.add_argument("--rivals", default="19")
    args = parser.parse_args()
    game, data = args.game.resolve(), args.data.resolve()
    symbols = game_symbols(game / "umvc2", "Global_work", "vs_sys_work", "scr_work")
    if args.rivals == "all":
        chosen = [("crouch-lk" if r == SERVBOT else "hp", P1, "middle", r) for r in sorted({c for row in CVS2_GRID for c in row if c >= 0} - set(MATES))]
    else:
        chosen = [(name, side, place, int(rival)) for rival in args.rivals.split(",") for name in (*ROUTES, *REFUSED)
                  for side in (P1, P2) for place in ("middle", "corner")]
    failures = []
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        tasks = [pool.submit(exercise, game, data, symbols, case) for case in chosen]
        for task in tasks:
            if task.exception():
                failures.append(str(task.exception()))
                print("FAILED", failures[-1], flush=True)
            else:
                print(task.result(), "passed", flush=True)
    if failures:
        raise AssertionError(f"{len(failures)} of {len(chosen)} failed")


if __name__ == "__main__":
    main()
