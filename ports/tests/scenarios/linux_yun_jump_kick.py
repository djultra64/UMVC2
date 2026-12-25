"""Exercise Yun's jump HK through Ultimate's Linux local versus mode."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import tempfile

from linux_kyosuke import number
from linux_selection import game_symbols, run
from linux_ultimate import CVS2_GRID, read_works
from linux_vega import GROUP, HEALTH, ID, SLOT, hold, press
from linux_yun import NATIVE, YUN, team_battle

CABLE = 23
SHORT = (29, 58)  # Roll and Servbot
ATTACK = 0x1A1
JUMP_HK = 17
JUMP_K = 12


def match(opponent, side):
    left, right = (opponent, YUN) if side else (YUN, opponent)
    a = ((left, 0), (59 if left != 59 else 61, 1), (65 if left != 65 else 0, 2))
    b = ((right, 0), (39 if right != 39 else 23, 0), (15 if right != 15 else 19, 0))
    return team_battle((a, b))


def replay(game, data, symbols, root, name, opponent, side, actions, marks):
    keys, start = match(opponent, side)
    if side:
        flip = {"left": "right", "right": "left"}
        actions = [(tick, key[2:] if key.startswith("p2") else "p2" + flip.get(key, key))
                   for tick, key in actions]
    keys.extend(f"{start + tick}:{key}" for tick, key in actions)
    folder = root / name
    run(game, folder, None, None, keys, start + max(marks) + 2, [start + t for t in marks],
        180, True, dict(MVC2_DATA=str(data), RECOMPLAUNCHER_DATA="", MVC2_STAGE="102",
                        MVC2_UNLOCK="1", MVC2_STATE_RAM="0c000000-0c000010"))
    result = []
    for tick in marks:
        works = read_works(folder, start + tick, symbols)
        hero, rival = works[side], works[1 - side]
        assert (hero[ID], rival[ID]) == (YUN, opponent), (name, tick, hero[ID], rival[ID])
        result.append((tick, hero, rival))
    return result


def kick_case(game, data, symbols, root, opponent, side, super_jump, forward):
    label = f"{'super' if super_jump else 'normal'}-{'forward' if forward else 'neutral'}-{opponent}-p{side + 1}"
    if super_jump:
        walk, delay = (37 if forward else 47), 3
        extra = press(50, "down")
        group, slot = JUMP_K, 5
        marks = (60, 62, 65, 78)
    else:
        walk, delay = (15, 30) if forward else (47, 32)
        # Cable reproduces the descending whiff with these earlier inputs.
        if opponent == CABLE:
            delay = 26 if forward else 27
        extra = []
        group, slot = NATIVE, 29 if forward else 23
        marks = (88, 89, 90, 93, 95, 98, 106)
    if super_jump and opponent != CABLE:
        extra += press(55, "p2up")
    elif opponent in SHORT:
        # Their standing head lies below this upward kick. Meet them in the air.
        extra += press(80, "p2up")
    inputs = hold(1, walk, "right") + extra
    inputs += press(57, "up", "right") if forward else press(57, "up")
    inputs += press(57 + delay, "b5")
    frames = replay(game, data, symbols, root, label, opponent, side, inputs, marks)
    assert any((hero[GROUP], hero[SLOT], hero[ATTACK]) == (group, slot, JUMP_HK)
               for _, hero, _ in frames), f"{label}: expected jump HK"
    _, _, rival = frames[-1]
    damage = 144 - number(rival, HEALTH)
    assert 8 <= damage <= 13, (label, damage)
    if opponent == CABLE:
        assert damage == 11, (label, damage)
        contact = next(t for t, _, w in frames if number(w, HEALTH) < 144)
        expected = 62 if super_jump else (89 if forward and side else 90)
        assert contact == expected, (label, contact)


def input_checks(game, data, symbols, root, side):
    for label, walk, kick_at, keys in (("apex", 47, 69, ("b5",)),
                                      ("out-of-range", 0, 84, ("b5",)),
                                      ("dive", 47, 69, ("down", "right", "b5"))):
        name = f"{label}-p{side + 1}"
        inputs = hold(1, walk, "right") + press(57, "up") + press(kick_at, *keys)
        marks = (kick_at, kick_at + 6, kick_at + 12, kick_at + 30)
        frames = replay(game, data, symbols, root, name, CABLE, side, inputs, marks)
        if label == "dive":
            assert any((hero[GROUP], hero[SLOT]) == (NATIVE, 31) for _, hero, _ in frames), name
        else:
            assert any((hero[GROUP], hero[SLOT]) == (NATIVE, 23) for _, hero, _ in frames), name
            assert all(number(rival, HEALTH) == 144 for _, _, rival in frames), name


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("data", type=Path)
    parser.add_argument("--all-roster", action="store_true")
    parser.add_argument("--jobs", type=int, choices=range(1, 5), default=2)
    args = parser.parse_args()
    game, data = args.game.resolve(), args.data.resolve()
    symbols = game_symbols(game / "umvc2")
    opponents = sorted({i for row in CVS2_GRID for i in row if i >= 0}) if args.all_roster else (CABLE, *SHORT)
    cases = [(opponent, side, super_jump, forward) for opponent in opponents
             for side in (0, 1) for super_jump in (False, True) for forward in (False, True)]
    with tempfile.TemporaryDirectory(prefix="yun-jump-hk-") as temp:
        root = Path(temp)
        for side in (0, 1):
            input_checks(game, data, symbols, root, side)
        with ThreadPoolExecutor(args.jobs) as pool:
            for case, _ in zip(cases, pool.map(lambda case: kick_case(game, data, symbols, root, *case), cases)):
                opponent, side, super_jump, forward = case
                if side and super_jump and forward:
                    print(f"Yun jump HK passed all four jump types on both sides against fighter {opponent}", flush=True)


if __name__ == "__main__":
    main()
