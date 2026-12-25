"""Exercise Yun's dash cancels and Zesshou Hohou in a local Ultimate battle.

    python3 -B ports/tests/scenarios/linux_yun_dash.py GAME DATA
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
from itertools import count
from pathlib import Path
import struct
import tempfile

from linux_kyosuke import number
from linux_selection import game_symbols, run
from linux_ultimate import read_works
from linux_vega import ACTION, ACTIVE, COMBO, DIRECTION, GROUP, HEALTH, ID, LIFE, ROUTINE, SLOT, hold, press
from linux_yun import KYOSUKE, SPECIAL, VEGA, YUN, motion, team_battle


DASH, BACK_DASH, NORMAL = 10, 11, 20
DAMAGE, HIT_RESULT, ATTACK_TYPE, POSITION = 3, 0x19E, 0x1FF, 0x34
CONTACT, GUARD = 0x80, 0x01
REACTION, SPRITE = 0x233, 0x144
AIR_RECOVER, GET_UP, DOWN = 15, 17, 23
REVERSE = str.maketrans("1346", "3164")


def route(tick, path, buttons, side):
    return motion(tick, path.translate(REVERSE) if side else path, buttons, "p2" if side else "")


def across(w):
    return struct.unpack_from("<f", w, POSITION)[0]


def height(w):
    return struct.unpack_from("<f", w, POSITION + 4)[0]


def battle(game, data, symbols, folder, side, rival, inputs, marks):
    yun_team = ((YUN, 0), (KYOSUKE, 0), (VEGA, 0))
    rival_team = ((rival, 0), (39, 0), (15, 0))
    keys, start = team_battle((rival_team, yun_team) if side else (yun_team, rival_team))
    keys.extend(f"{start + tick}:{key}" for tick, key in inputs)
    marks = sorted({0, *marks})
    settings = dict(MVC2_DATA=str(data), RECOMPLAUNCHER_DATA="", MVC2_STAGE="102", MVC2_UNLOCK="1",
                    MVC2_STATE_RAM="0c000000-0c000010")
    run(game, folder, None, None, keys, start + marks[-1] + 3,
        [start + tick for tick in marks], 240, True, settings)
    works = {tick: read_works(folder, start + tick, symbols) for tick in marks}
    hero, enemy = works[0][side], works[0][side ^ 1]
    assert (hero[ID], enemy[ID], hero[DIRECTION]) == (YUN, rival, side ^ 1), "unexpected draft or facing"
    assert hero[ACTIVE] and enemy[ACTIVE], "battle did not start"
    return ({tick: frame[side] for tick, frame in works.items()},
            {tick: frame[side ^ 1] for tick, frame in works.items()})


def check_dash(play, name, side):
    pad, foe = ("p2", "") if side else ("", "p2")
    forward, back = ("left", "right") if side else ("right", "left")
    direction = back if name == "backdash" else forward
    inputs = hold(1, 40, foe + back) + press(31, pad + direction) + press(39, pad + direction)
    if name == "special":
        a, _ = play(inputs + route(44, "214", "p", side), (46, 54, 57))
        assert a[46][ACTION] == DASH
        assert (a[57][ACTION], a[57][GROUP], a[57][SLOT]) == (SPECIAL, SPECIAL, 18), "palm lost priority"
        return

    inputs += press(47, pad + "b1") + press(57, pad + "down", pad + "b2")
    a, b = play(inputs, (46, 47, 57, 63, 90))
    if name == "backdash":
        assert all(a[t][ACTION] == BACK_DASH for t in (46, 47, 57)), "backdash lost its commitment"
        assert number(b[90], HEALTH) == LIFE, "a normal escaped the backdash"
        return

    assert a[46][ACTION] == DASH and struct.unpack_from("<f", a[46], POSITION + 4)[0] > 0, "expected dash hop"
    assert (a[47][ACTION], a[47][ATTACK_TYPE]) == (NORMAL, 3), "jab did not cancel into a grounded dash normal"
    assert struct.unpack_from("<f", a[47], POSITION + 4)[0] == 0, "normal retained the dash's vertical movement"
    assert (a[63][GROUP], a[63][SLOT], number(a[63], COMBO)) == (9, 2, 2), "jab to crouching HP did not combo"
    assert number(b[63], HEALTH) < number(b[46], HEALTH), "combo caused no damage"


def check_punch(play, name, side, rival):
    pad, foe = ("p2", "") if side else ("", "p2")
    forward, back = ("left", "right") if side else ("right", "left")
    attacks = [event for tick in range(133, 182, 6) for event in press(tick, foe + "b1")]
    approach = hold(28, 55, foe + back)
    if name == "block":
        inputs = approach + hold(103, 37, foe + forward) + route(92, "236", "P", side) + attacks
        a, b = play(inputs, (113, 139, 143))
        assert (a[113][HIT_RESULT] & (CONTACT | GUARD), number(b[113], HEALTH)) == (CONTACT | GUARD, LIFE - 1)
        assert a[139][ACTION] == SPECIAL and b[139][ACTION] == NORMAL, "opponent lost their block punish"
        assert number(a[143], HEALTH) < LIFE, "the block punish did not connect"
        return
    if name == "whiff":
        inputs = hold(92, 49, foe + forward) + route(92, "236", "p", side) + attacks
        a, b = play(inputs, (133, 141))
        assert a[133][ACTION] == SPECIAL and b[133][ACTION] == NORMAL, "whiff stopped the opponent from acting"
        assert a[133][HIT_RESULT] == 0 and number(b[141], HEALTH) == LIFE
        return

    if name == "link":
        # The recoil only makes the light punch safe. A light attack on any
        # tick around Yun's recovery must not extend the combo.
        for tick in range(146, 152):
            for low in (False, True):
                keys = hold(tick - 4, 10, pad + "down") if low else []
                a, b = play(approach + route(92, "236", "p", side) + keys + press(tick, pad + ("b4" if low else "b1")),
                            range(140, 164, 2))
                assert max(number(w, COMBO) for w in a.values()) == 1, f"a light attack linked at {tick}"
        return
    if name == "airborne":
        # A rival caught on the way down from a jump flies away. They can
        # act again next to the floor and out of reach, as Yun recovers.
        for strength, jump in (("light", 69), ("medium", 72), ("heavy", 78)):
            heavy = strength == "heavy"
            inputs = hold(1, 55, foe + back) + press(jump, foe + "up")
            if strength == "medium":
                inputs += hold(3, 113, pad + "b2")
            a, b = play(inputs + route(92, "236", "P" if heavy else "p", side) + attacks, range(104, 200))
            hit = next(t for t in b if b[t][ROUTINE] == DAMAGE)
            free = next(t for t in a if t > hit and a[t][ACTION] != SPECIAL)
            assert height(b[hit]) > 0, "the punch met a grounded rival"
            assert any(b[t][ACTION] == DOWN for t in b) == heavy, "wrong landing after the punch"
            # The flip can start before Yun lands. The rival cannot yet
            # act during it. Keep checking until Yun is actually free.
            recovery = (DOWN, GET_UP) if heavy else (AIR_RECOVER,)
            assert all(b[t][ROUTINE] == DAMAGE or b[t][ACTION] in recovery for t in range(hit, free)), (
                f"{strength} left Yun exposed before landing")
            assert number(a[199], HEALTH) == LIFE, "rival punished the punch"
        return

    level = ("light", "medium", "heavy").index(name)
    buttons = hold(3, 113, pad + "b2") if level == 1 else []
    inputs = buttons + approach + route(92, "236", "P" if level == 2 else "p", side) + attacks
    ready = (149, 156, 162)[level] + (rival == 58 and level > 0)
    a, b = play(inputs, (*range(104, ready + 2), 163, *range(170, 230, 2)))
    assert (a[104][GROUP], a[104][SLOT]) == (SPECIAL, 3 + level), "wrong strength of Zesshou Hohou"
    assert a[ready - 1][ACTION] == SPECIAL and a[ready][ACTION] != SPECIAL, "unexpected Yun recovery"
    assert a[ready][HIT_RESULT] & (CONTACT | GUARD) == CONTACT
    assert number(b[ready], HEALTH) == (133 if rival == 19 else 131) - level, "incorrect hit damage"
    assert number(a[228], HEALTH) == LIFE, "rival punished the punch"
    if level == 2:
        # The rival falls with no recovery and gets up well after Yun.
        fall = [t for t in b if b[t][ROUTINE] == DAMAGE and height(b[t]) > 0]
        assert fall and all(b[t][REACTION] == 2 for t in fall), "rival did not fly back"
        assert not any(b[t][ACTION] == AIR_RECOVER for t in b), "rival recovered in the air"
        assert b[ready][ACTION] == DOWN or b[ready][ACTION] == GET_UP, "rival is not on the floor"
        assert any(b[t][ACTION] == GET_UP for t in b), "rival did not have to get up"
        assert b[ready + 1][ACTION] != NORMAL and b[228][ACTION] == 0, "wrong wake-up"
        return
    # The recoil moves through its pictures while the rival slides away,
    # and ends just after Yun's recovery.
    assert all(b[t][ROUTINE] == DAMAGE and b[t][REACTION] == 0 for t in range(ready - 20, ready + 1)), (
        "rival recovered before Yun")
    assert len({b[t][SPRITE:SPRITE + 4] for t in range(120, ready)}) >= 3, "rival froze in one picture"
    assert abs(across(b[ready]) - across(b[118])) > 100, "rival was not pushed back"
    assert b[163][ROUTINE] != DAMAGE and any(b[t][ACTION] == NORMAL for t in b if t > ready), "recoil lasted too long"


def main():
    dash_cases = ("dash", "backdash", "special")
    punch_cases = ("light", "medium", "heavy", "block", "whiff", "link", "airborne")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("data", type=Path)
    parser.add_argument("--case", action="append", choices=dash_cases + punch_cases)
    parser.add_argument("--jobs", type=int, choices=range(1, 5), default=2)
    args = parser.parse_args()
    game, data = args.game.resolve(), args.data.resolve()
    symbols = game_symbols(game / "umvc2")
    names = args.case or dash_cases + punch_cases
    cases = [(name, side, 19) for name in names for side in (0, 1)]
    if "heavy" in names:
        cases.append(("heavy", 0, 58))

    def exercise(name, side, rival):
        label = f"{name}, P{side + 1} Yun vs {rival}"
        with tempfile.TemporaryDirectory(prefix="yun-dash-") as temp:
            matches = count()

            def play(inputs, marks):
                return battle(game, data, symbols, Path(temp) / f"match{next(matches)}", side, rival, inputs, marks)

            try:
                if name in dash_cases:
                    check_dash(play, name, side)
                else:
                    check_punch(play, name, side, rival)
            except AssertionError as error:
                raise AssertionError(f"{label}: {error}") from error
        print(f"{label} passed", flush=True)

    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        failures = [str(job.exception()) for job in [pool.submit(exercise, *case) for case in cases] if job.exception()]
    if failures:
        raise SystemExit("\n".join(failures))
    print(f"{len(cases)} Yun dash and Zesshou Hohou scenarios passed")


if __name__ == "__main__":
    main()
