"""Replay Kyosuke's standing kick chain and Genei Kick recovery on Linux."""

import argparse
from pathlib import Path
import struct
import tempfile

from linux_kyosuke import action, number, versus
from linux_selection import game_symbols, run
from linux_ultimate import CVS2_GRID, read_works
from linux_yun import team_battle


def replay(game, data, symbols, folder, match, events, marks):
    inputs, start = match
    keys = [*inputs, *(f"{start + tick}:{key}" for tick, key in events)]
    run(game, folder, None, None, keys, start + max(marks) + 2, [start + t for t in marks],
        180, True, dict(MVC2_DATA=str(data), RECOMPLAUNCHER_DATA="", MVC2_STAGE="102",
                        MVC2_UNLOCK="1", MVC2_STATE_RAM="0c000000-0c000010"))
    return {t: read_works(folder, start + t, symbols)[:2] for t in marks}


def matchup(opponent, side):
    left, right = (opponent, 59) if side else (59, opponent)
    teams = (((left, 0), (19 if left != 19 else 7, 0), (0 if left != 0 else 2, 1)),
             ((right, 0), (23 if right != 23 else 7, 0), (15 if right != 15 else 2, 1)))
    return team_battle(teams)


def normal_chain(game, data, symbols, folder, opponent, side):
    pad, forward = ("p2", "left") if side else ("", "right")
    keys = [(t, pad + forward) for t in range(0, 46, 5)]
    keys += [(48, pad + "b4"), (59, pad + "b4")]
    frames = replay(game, data, symbols, folder, matchup(opponent, side), keys, range(52, 72))
    contacts = []
    life = 144
    for frame in frames.values():
        hero, rival = frame[side], frame[1 - side]
        assert (hero[1], rival[1]) == (59, opponent)
        remaining = number(rival, 0x420)
        if remaining < life:
            contacts.append((hero[0x1A1], number(rival, 0x26C)))
            life = remaining
    # Hulk, Juggernaut and Sentinel absorb the first kick with armor.
    # Both attacks still cost life, but the counter resets before MK.
    expected = [(3, 1), (4, 1 if opponent in (13, 41, 52) else 2)]
    assert contacts == expected, (
        f"LK to MK failed against fighter {opponent} on player {side + 1}: {contacts}")


def genei(game, data, symbols, folder, name, opponent=19, side=0):
    combo = name.startswith("combo")
    ground = name.startswith("ground")
    source = "combo-kick" if combo else "kick" if ground else "air-kick"
    events = [(int(tick), key) for tick, key in (event.split(":") for event in action(source))]
    if name == "combo-light":
        events = [(t, "b4" if t == 130 else key) for t, key in events]
    if combo:
        # Try to retaliate while still airborne and then on the ground.
        events += [(t, "b1") for t in range(166, 242, 7)]
        events += [(t, "p2b1") for t in range(163, 242, 7)]
        if side:
            flip = {"right": "left", "left": "right"}
            events = [(t, key[2:] if key.startswith("p2") else "p2" + flip.get(key, key))
                      for t, key in events]
    if name == "ground-heavy":
        events = [(t, "b5" if t == 75 else key) for t, key in events]
    if name == "air-whiff":
        events = [(t, key) for t, key in events if t >= 51]
    if name == "air-guard":
        events += [(t, "p2right") for t in range(79, 121, 5)]

    first, last = (135, 246) if combo else (81, 154)
    match = matchup(opponent, side) if combo else versus(opponent=opponent)
    raw = replay(game, data, symbols, folder, match, events, range(first, last))
    frames = {t: (pair[side], pair[1 - side]) for t, pair in raw.items()}
    assert all((hero[1], rival[1]) == (59, opponent) for hero, rival in frames.values())
    hurts = [t for t, (_, rival) in frames.items() if rival[0x1D0] == 32]
    guarded = [t for t, (_, rival) in frames.items() if rival[0x1D0] == 18]
    if name in ("air-whiff", "air-guard"):
        assert not hurts and bool(guarded) == (name == "air-guard"), name
        chip = 2 if name == "air-guard" else 0
        assert number(frames[last - 1][1], 0x420) == 144 - chip, name
        active_until = max(t for t, (hero, _) in frames.items() if hero[0x1D0] == 21)
        assert active_until + 1 == {"air-whiff": 121, "air-guard": 133}[name], name
        return

    count = max(number(rival, 0x26C) for _, rival in frames.values())
    assert count == (8 if combo else 2), (name, count)
    if combo:
        finish = next(rival for _, rival in frames.values() if number(rival, 0x26C) == 8)
        assert finish[0x233:0x236] == bytes((2, 1, 0)), (name, opponent, side)
        assert all(not rival[0x235] for _, rival in frames.values()), "unexpected flyscreen cut"
        # Both players should still be airborne well after the last contact.
        hero = frames[172][0]
        y, = struct.unpack_from("<f", hero, 0x38)
        assert hero[0x1D0] == 21 and y > 300, "Kyosuke's recovery cut short the jump"
        hero_jab = next(t for t, (hero, _) in frames.items() if hero[0x1D0] == 20)
        rival_jab = next(t for t, (_, rival) in frames.items() if rival[0x1D0] == 20)
        assert hero_jab < rival_jab, f"{name}: Kyosuke's jab at {hero_jab}, rival's at {rival_jab}"
        return

    finisher = next(rival for _, rival in frames.values() if number(rival, 0x26C) == 2)
    assert finisher[0x233:0x236] == bytes((1, 0, 0)), name
    hero_ready = next(t for t in range(100, last) if frames[t][0][0x1D0] == 0)
    assert hero_ready == {"ground-light": 131, "ground-heavy": 140, "air-kick": 133}[name], name


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("data", type=Path)
    parser.add_argument("--all-roster", action="store_true")
    args = parser.parse_args()
    game, data = args.game.resolve(), args.data.resolve()
    symbols = game_symbols(game / "umvc2")
    opponents = (0, 19, 28, 29)
    if args.all_roster:
        opponents = tuple(sorted({i for row in CVS2_GRID for i in row if i >= 0 and i != 58}))
    with tempfile.TemporaryDirectory(prefix="kyosuke-kicks-") as temp:
        root = Path(temp)
        for opponent in opponents:
            for side in (0, 1):
                with tempfile.TemporaryDirectory(dir=root, prefix=f"normal-{opponent}-{side}-") as case:
                    normal_chain(game, data, symbols, Path(case) / "game", opponent, side)
            print(f"Standing LK to MK against fighter {opponent} passed on both sides", flush=True)
        cases = [(name, opponent, side) for name in ("combo-heavy", "combo-light")
                 for opponent in (0, 28) for side in (0, 1)]
        cases += [(name, 19, 0) for name in ("ground-light", "ground-heavy", "air-kick", "air-whiff", "air-guard")]
        for name, opponent, side in cases:
            with tempfile.TemporaryDirectory(dir=root, prefix=f"{name}-{opponent}-{side}-") as case:
                genei(game, data, symbols, Path(case) / "game", name, opponent, side)
            print(f"{name} against fighter {opponent} on player {side + 1} passed", flush=True)


if __name__ == "__main__":
    main()
