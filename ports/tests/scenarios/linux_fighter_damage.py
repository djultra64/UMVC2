"""Check combat damage and hyper costs through the Ultimate character select."""

import argparse
from pathlib import Path
import struct
import tempfile

from linux_kyosuke import action, number
from linux_selection import game_symbols, run
from linux_ultimate import read_region, read_works
from linux_vega import hold, motion, press
from linux_yun import team_battle


LAUNCHERS = ((18, 17), (59, 16), (61, 15), (63, 17), (65, 15))
# The same timed chain lands all seven hits on these eight original fighters
# and on all four additions. Ruby Heart is always the defender.
AIR_CHAINS = ((2, 44), (5, 38), (8, 38), (17, 44), (19, 44), (30, 44), (36, 38), (39, 44),
              (59, 43), (61, 42), (63, 44), (65, 41))
HYPERS = (
    ("236PP", 33, 6, 1, motion(52, "236", "b1", "b2")),
    ("214PP", 38, 7, 1, motion(52, "214", "b1", "b2")),
    ("236KK", 45, 12, 1, motion(52, "236", "b4", "b5")),
    ("Final Symphony", 66, 13, 3,
     [(int(t), key) for t, key in (event.split(":") for event in action("symphony"))]),
)
CLOSE = hold(1, 48, "right")


def check_case(game, data, symbols, folder, fighter, events, marks, damage, contacts, cost, launch=False, throw=False):
    teams = (((fighter, 0), (59 if fighter != 59 else 61, 1), (65 if fighter != 65 else 0, 2)),
             ((19, 0), (39, 0), (15, 0)))
    inputs, start = team_battle(teams)
    inputs += [f"{start + tick}:{key}" for tick, key in events]
    vs = symbols["vs_sys_work"]
    settings = dict(MVC2_DATA=str(data), RECOMPLAUNCHER_DATA="", MVC2_STAGE="102", MVC2_UNLOCK="1",
                    MVC2_STATE_RAM="0c000000-0c000010", MVC2_POKE=f"{vs[0] + 0x5A:x}:2:771@{start - 30}")
    frames = [start + t for t in marks]
    run(game, folder, None, None, inputs, frames[-1] + 2, frames, 180, True, settings)
    works = [read_works(folder, frame, symbols)[:2] for frame in frames]
    for hero, rival in works:
        assert (hero[1], rival[1]) == (fighter, 19), f"{folder.name}: incorrect point fighters"
    before, after = number(works[0][1], 0x420), number(works[-1][1], 0x420)
    peak_combo = max(number(rival, 0x26C) for _, rival in works)
    bars = [read_region(folder, frame, vs)[0x5A] for frame in frames]
    assert before == 144 and bars[0] == 3, f"{folder.name}: unexpected initial life or meter"
    assert (before - after, peak_combo, 3 - min(bars)) == (damage, contacts, cost), (
        f"{folder.name}: expected damage, contacts, cost {(damage, contacts, cost)}, "
        f"got {(before - after, peak_combo, 3 - min(bars))}")
    if throw:
        # A punch at the edge of throw range can do the same damage.
        assert any(hero[0x1D0] == 30 and rival[0x1D0] == 31 for hero, rival in works), (
            f"{folder.name}: no throw and hold observed")
    if launch:
        initial_height = struct.unpack_from("<f", works[0][1], 0x38)[0]
        assert any(rival[0x1D0] == 32 and rival[0x1F9] == 2 and
                   struct.unpack_from("<f", rival, 0x38)[0] > initial_height
                   for _, rival in works[1:]), f"{folder.name}: launcher did not lift the opponent"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("data", type=Path)
    args = parser.parse_args()
    game, data = args.game.resolve(), args.data.resolve()
    symbols = game_symbols(game / "umvc2", "vs_sys_work")
    with tempfile.TemporaryDirectory(prefix="fighter-damage-") as temp:
        root = Path(temp)
        # Jill and Maki grab the same opponent on the ground and in the air.
        # Use the same inputs, starting health and gauge for both fighters.
        for fighter, damage in ((17, 16), (63, 18)):
            for name, commands in (("ground", press(52, "right", "b2")),
                                   ("air", press(51, "up", "p2up") + press(65, "right", "b2"))):
                check_case(game, data, symbols, root / f"throw-{name}-{fighter}", fighter,
                           CLOSE + commands, (0, 54, 60, 66, 70, 80, 100, 230), damage, 1, 0, throw=True)
                print(f"Fighter {fighter} {name} HP throw passed", flush=True)
        for fighter, damage in LAUNCHERS:
            check_case(game, data, symbols, root / f"launcher-{fighter}", fighter,
                       CLOSE + press(52, "down", "b4") + press(62, "down", "b2"),
                       (0, 68, 75, 84, 100, 150), damage, 2, 0, launch=True)
            print(f"Fighter {fighter} low kick into launcher passed", flush=True)
        # Low kick, launcher, super jump, LP LK MP MK HP. The two medium
        # attacks come from pressing the same two light actions again.
        air = [(int(t), key) for t, key in (event.split(":") for event in action("combo-small"))]
        for fighter, damage in AIR_CHAINS:
            check_case(game, data, symbols, root / f"air-{fighter}", fighter, air,
                       (0, 75, 85, 100, *range(130, 157, 4), 270), damage, 7, 0, launch=True)
            print(f"Fighter {fighter} seven-hit chain passed", flush=True)
        # Replace the last air punch with Tengu Daoshi. The low starter
        # adds one hit and changes scaling compared with a raw launcher.
        check_case(game, data, symbols, root / "low-tengu", 63, air[:-1] + motion(112, "41236", "b2"),
                   (0, 75, 85, 100, 150, 230, 245, 300), 48, 9, 0, launch=True)
        print("Maki low starter into Tengu Daoshi passed", flush=True)
        check_case(game, data, symbols, root / "neutral-izuna", 65,
                   CLOSE + press(50, "up", "p2up") + motion(53, "236", "b1", "b2"),
                   (0, 60, 75, 100, 125, 150, 170, 245), 33, 1, 1)
        print("Vega standalone Air Izuna Drop passed", flush=True)
        genei = [(int(t), key) for t, key in (event.split(":") for event in action("combo-kick"))]
        check_case(game, data, symbols, root / "genei", 59, genei,
                   (0, 75, 85, 100, 139, 146, 155, 285), 42, 8, 0, launch=True)
        print("Kyosuke air chain into Genei Kick passed", flush=True)
        for name, damage, contacts, cost, events in HYPERS:
            if name == "Final Symphony":
                marks = (0, 200, 305, 374, 389, 480)
            else:
                events = CLOSE + events
                marks = (0, *range(64, 225, 4), 350)
            check_case(game, data, symbols, root / name, 59, events, marks, damage, contacts, cost)
            print(f"Kyosuke {name} passed", flush=True)


if __name__ == "__main__":
    main()
