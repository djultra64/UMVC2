"""Verify that quitting Ultimate restores Original in the same Linux game process.

Run with an unstripped Linux installation and the extracted USA disc:

    python3 -B ports/tests/scenarios/linux_rules_transition.py GAME DISC

The scenario uses two dummy SDL controllers and the normal Versus menus.
Ruby Heart whiffs two normals during one super jump. Ultimate pays 2 + 1
meter units, and Original pays 2 + 2. A fresh Original game supplies the
control trace.
"""

import argparse
from pathlib import Path
import struct
import tempfile
from typing import NamedTuple

from linux_selection import VERSUS, game_symbols, read_state, run
from linux_ultimate import COMBAT_STATE, check_combat_state, DEFAULTS, controls, read_lineups, read_region, read_works, verify


TEAMS = tuple(tuple((fighter, 0) for fighter in side) for side in DEFAULTS)
PROBE_STEPS = (-5, 24, 53)
RULE_ORIGINAL, RULE_ULTIMATE = 0, 2
SCENE_MENU, VS_FIGHT = 3, 4


class Sample(NamedTuple):
    attacks: int
    hits: int
    meter: int
    bars: int
    jumping: bool
    health: tuple


def inputs(start, events):
    return tuple(f"{start + step}:{button}" for step, button in events)


def probe(start):
    return inputs(start, ((0, "down"), (7, "up"), (16, "b1"), (44, "b4")))


def marks(start):
    return tuple(start + step for step in PROBE_STEPS)


def quit_versus(start):
    # Pause > Quit Game. Up wraps Resume to Quit, then moves the default
    # answer from No to Yes. The game returns to the Versus entry on its own.
    return inputs(start, ((0, "start"), (35, "up"), (61, "b4"), (89, "up"), (117, "b4")))


def original(stage):
    # Confirm the stage, then accept the native default fighters and assist
    # types on both sides. Repeat the pick button through the animations.
    buttons = ((step, key) for step in range(175, 1175, 45) for key in ("b1", "p2b1"))
    return (f"{stage}:b4", *inputs(stage, buttons))


def check(condition, folder, frame, detail):
    if not condition:
        raise AssertionError(f"{folder.name} frame {frame}: {detail}")


def check_menu(folder, frame, symbols):
    check_combat_state(folder, frame, symbols, False)
    system = read_region(folder, frame, symbols["SystemWork"])
    session = read_region(folder, frame, symbols["session"])
    check(tuple(system[:3]) == (SCENE_MENU, 1, 1), folder, frame,
          f"Quit Game did not return to the mode menu: system steps {tuple(system[:5])}")
    check(not any(session), folder, frame, "Ultimate session data survived Quit Game")


def check_original(folder, frame, symbols):
    lineups = read_lineups(folder, frame)
    state = read_state(folder, frame, symbols)
    check(state.session == (1, VERSUS, RULE_ORIGINAL), folder, frame,
          f"expected an Original Versus session, found {state.session}")
    check(state.scene[2:5] == (2, 3, 2) and state.players == 3, folder, frame,
          f"Original did not enter a two-player battle: {state.scene}, players={state.players}")
    check(not any(any(lineup) for lineup in lineups) and not state.locked and not state.sides
          and all(not d.picks and not d.ready for d in state.draft), folder, frame,
          "an Ultimate draft or lineup survived in Original")
    actual = tuple(tuple((fighter, assist) for fighter, _, assist in side) for side in state.fighters)
    check(actual == TEAMS, folder, frame, f"Original selected {actual}, expected {TEAMS}")


def sample(folder, frame, symbols, rule):
    check_combat_state(folder, frame, symbols, rule == RULE_ULTIMATE)
    session = read_region(folder, frame, symbols["session"])
    battle = read_region(folder, frame, symbols["vs_sys_work"])
    works = read_works(folder, frame, symbols)
    check(struct.unpack_from("<3i", session) == (1, VERSUS, rule) and battle[0] == VS_FIGHT,
          folder, frame, "expected live Versus combat with the selected rule")
    check(works[0][0:2] == bytes((1, TEAMS[0][0][0])) and works[0][0x411] == 0,
          folder, frame, "Ruby Heart is no longer on point")
    # Offsets documented in include/vs_sys.h and include/pl_work.h.
    return Sample(
        struct.unpack_from("<h", battle, 0x7C)[0],
        struct.unpack_from("<h", battle, 0x80)[0],
        struct.unpack_from("<h", battle, 0x56)[0],
        battle[0x5A],
        works[0][0x1FC] != 0,
        tuple(struct.unpack_from("<h", work, 0x420)[0] for work in works),
    )


def check_probe(folder, start, symbols, rule):
    before, first, second = trace = tuple(sample(folder, frame, symbols, rule) for frame in marks(start))
    gain = (first.meter - before.meter, second.meter - first.meter)
    expected = (2, 1) if rule == RULE_ULTIMATE else (2, 2)
    check(not before.jumping and first.jumping and second.jumping, folder, start,
          f"both normals must happen during the super jump: {trace}")
    check((first.attacks - before.attacks, second.attacks - first.attacks) == (1, 1)
          and before.hits == first.hits == second.hits == 0, folder, start,
          f"expected two clean whiffs: {trace}")
    check(all(s.health == (144,) * 6 and s.bars == 1 for s in trace), folder, start,
          f"the gauge or health fixture changed unexpectedly: {trace}")
    check(gain == expected, folder, start, f"whiffs paid {gain} meter units, expected {expected}")
    return gain


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("game", type=Path, help="Unstripped Linux installation")
    parser.add_argument("disc", type=Path, help="Extracted USA disc")
    args = parser.parse_args()
    game, disc = args.game.resolve(), args.disc.resolve()
    symbols = game_symbols(game / "umvc2", "session", "vs_sys_work", *COMBAT_STATE)

    select_ultimate, last = controls(VERSUS, TEAMS)
    ultimate_entry, ultimate_probe = last + 1310, last + 1450
    pause = ultimate_probe + 190
    menu = pause + 460
    # The pause exit returns with Versus in focus. Original is the first
    # choice on the rules page when entering it from the mode menu.
    reopen = inputs(menu, ((30, "b4"), (75, "b4")))
    stage = menu + 345
    original_probe = stage + 2650
    transition_marks = (ultimate_entry, *marks(ultimate_probe), menu, original_probe - 15, *marks(original_probe))
    transition = (select_ultimate, *probe(ultimate_probe), *quit_versus(pause), *reopen,
                  *original(stage), *probe(original_probe))

    with tempfile.TemporaryDirectory(prefix="mvc2-rules-transition-") as tmp:
        root = Path(tmp)
        run(game, root / "boot", disc, None, (), 500, (), 180)
        card = root / "boot/savegame.bin"
        folder = root / "transition"
        run(game, folder, disc, card, transition, transition_marks[-1] + 10, transition_marks, 360, versus=True)
        verify(folder, VERSUS, TEAMS, ultimate_entry, symbols, check_gauge=True)
        ultimate_gain = check_probe(folder, ultimate_probe, symbols, RULE_ULTIMATE)
        check_menu(folder, menu, symbols)
        check_original(folder, original_probe - 15, symbols)
        restored = check_probe(folder, original_probe, symbols, RULE_ORIGINAL)

        clean_probe = 875 + 2650
        clean_marks = (clean_probe - 15, *marks(clean_probe))
        clean = root / "original"
        run(game, clean, disc, card, ("520:right,560:b4,605:b4", *original(875), *probe(clean_probe)),
            clean_marks[-1] + 10, clean_marks, 240, versus=True)
        check_original(clean, clean_probe - 15, symbols)
        baseline = check_probe(clean, clean_probe, symbols, RULE_ORIGINAL)
        if restored != baseline:
            raise AssertionError(f"Original after Ultimate paid {restored}, fresh Original paid {baseline}")
        print(f"Ultimate paid {ultimate_gain}, Original after Quit Game paid {restored}, "
              f"fresh Original paid {baseline}")


if __name__ == "__main__":
    main()
