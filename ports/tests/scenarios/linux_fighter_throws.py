#!/usr/bin/env python3
"""The normal throws of Kyosuke, Yun, Maki and Vega go to the side of the lever: forward, back,
and forward turned back at once. A lever that comes back later changes nothing. Kyosuke's
shoulder throw always goes behind him."""
import argparse
import os
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from linux_vega import (CAUGHT, EDGE, HEALTH, LIFE, P1, P2, ROUTINE, game_symbols, hold, number, position,
                        press, read_works, run, versus)

RUBY = 19
FIGHTERS = {"kyosuke": 59, "yun": 61, "maki": 63, "vega": 65}
KINDS = ("ground-p", "ground-k", "air-p", "air-k")
LEVERS = ("forward", "back", "turn", "late")
# Kyosuke has one throw in the air, with heavy kick, and not close to the floor.
ONLY_KICK = "kyosuke", "air-p"
BEHIND = "kyosuke", "ground-p"
STEP, END = 2, 300


def cases():
    for fighter in FIGHTERS:
        for kind in KINDS:
            if (fighter, kind) == ONLY_KICK:
                continue
            for side in (P1, P2):
                for lever in LEVERS:
                    yield fighter, kind, lever, side, "middle"
            # The rival has his back to the edge, or the thrower has.
            for place in ("corner", "own-corner"):
                for lever in ("forward", "turn"):
                    yield fighter, kind, lever, P1, place


def inputs(fighter, kind, lever):
    """For a thrower on the left, facing right."""
    air = kind.startswith("air")
    at = (66 if fighter == "kyosuke" else 65) if air else 56
    stick = {"forward": hold(at, 20, "right"), "back": hold(at, 20, "left"),
             "turn": press(at, "right") + hold(at + 6, 14, "left"),
             "late": press(at, "right") + hold(at + 30, 14, "left")}[lever]
    return (press(50, "up", "p2up") if air else []) + press(at, "b5" if kind.endswith("k") else "b2") + stick


def exercise(game, data, symbols, case):
    fighter, kind, lever, side, place = case
    name = "-".join((fighter, kind, lever, f"p{side + 1}", place))
    foe, sign = side ^ 1, -1 if side else 1
    left, right = (FIGHTERS[fighter], RUBY) if side == P1 else (RUBY, FIGHTERS[fighter])
    keys, start = versus(opponent=right, assist_type=0, fighter=left)
    turn = {"left": "right", "right": "left"}
    for tick, key in inputs(fighter, kind, lever):
        if side == P2:
            key = turn.get(key[2:], key[2:]) if key.startswith("p2") else "p2" + turn.get(key, key)
        keys.append(f"{start + tick}:{key}")
    near, far = {"middle": (-30, 30), "corner": (EDGE - 60, EDGE), "own-corner": (-EDGE, 60 - EDGE)}[place]
    address, size = symbols["pl_work"]
    changes = [f"{address + size // 6 * who + 0x34:x}:4:f{x * sign}@{start + t}"
               for t in range(-300, 45, 10) for who, x in ((side, near), (foe, far))]
    marks = range(50, END, STEP)
    settings = dict(MVC2_DATA=str(data), RECOMPLAUNCHER_DATA="", MVC2_STAGE="102", MVC2_UNLOCK="1",
                    MVC2_STATE_RAM="0c000000-0c000010", MVC2_POKE=",".join(changes))
    with tempfile.TemporaryDirectory(prefix="throw-") as temp:
        folder = Path(temp) / "game"
        run(game, folder, None, None, keys, start + END + 3, [start + t for t in marks], 240, True, settings)
        works = {t: read_works(folder, start + t, symbols) for t in marks}

    def fail(why):
        raise AssertionError(f"{name} {why}")

    held = [t for t in marks if works[t][foe][ROUTINE] == CAUGHT]
    if not held:
        fail("never held the rival")
    grab = held[0]
    if len(held) != (held[-1] - grab) // STEP + 1:
        fail("held the rival twice")
    apart = (position(works[END - STEP][foe])[0] - position(works[END - STEP][side])[0]) * sign
    wanted = -1 if lever in ("back", "turn") or (fighter, kind) == BEHIND else 1
    life = number(works[END - STEP][foe], HEALTH)
    print(f"{name}: held at {grab}, {apart:.0f} apart at the end, life {life}", flush=True)
    if apart * wanted < 60:
        fail(f"sent the rival the wrong way: {apart:.0f}")
    if life >= LIFE or number(works[END - STEP][side], HEALTH) != LIFE:
        fail("damage")
    if any(abs(position(works[t][who])[0]) > EDGE + 40 for t in marks for who in (side, foe)):
        fail("left the stage")
    for who in (side, foe):
        if works[END - STEP][who][ROUTINE]:
            fail(f"never let fighter {who + 1} go")
    return life


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("data", type=Path)
    parser.add_argument("--fighter", choices=FIGHTERS)
    parser.add_argument("--jobs", type=int, default=min(6, os.cpu_count() or 1))
    args = parser.parse_args()
    game, data = args.game.resolve(), args.data.resolve()
    symbols = game_symbols(game / "umvc2", "Global_work", "vs_sys_work", "scr_work")
    chosen = [case for case in cases() if args.fighter in (None, case[0])]
    failures, lives = [], {}
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        tasks = {case: pool.submit(exercise, game, data, symbols, case) for case in chosen}
        for case, task in tasks.items():
            if task.exception():
                failures.append(str(task.exception()))
            else:
                lives.setdefault(case[:2], set()).add(task.result())
                print("-".join(map(str, case)), "passed", flush=True)
    failures += [f"{'-'.join(throw)} takes different damage by side: {sorted(left)}"
                 for throw, left in lives.items() if len(left) > 1]
    if failures:
        raise AssertionError("\n".join(failures))


if __name__ == "__main__":
    main()
