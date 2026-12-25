"""Check Ultimate Arcade and its native Abyss encounter in the Linux port.

Run with an unstripped Linux installation and the extracted USA disc:

    python3 -B ports/tests/scenarios/linux_ultimate_arcade.py GAME DISC

The test enters through the regular menus. It advances the route by shortening
the opening fight and giving it the penultimate encounter number. It then
shortens all three Abyss forms. The game's normal result and replacement
routines handle each transition. A separate Original run checks the native
boss arrangement.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import struct
import tempfile
from typing import NamedTuple

from linux_selection import game_symbols, run
from linux_ultimate import COMBAT_STATE, check_combat_state
from linux_ultimate import DEFAULTS, WOLVERINES, choose, read_lineups, read_region, read_works


ARCADE, ORIGINAL, ULTIMATE = 0, 0, 2
FIGHT = 4
ABYSS_STAGE, FINAL_ENCOUNTER = 8, 7
ABYSS_FORMS = (0x18, 0x19, 0x1A)
OPENING_WIN = 2420
BOSS_WINS = (4730, 5830, 7050)
OPENING_MARKS = (2100, 2300)
BOSS_MARKS = (4700, 5800, 7020)
# The Ultimate run walks the globe to its picks, so its fights start this much later than Original's.
ULTIMATE_DELAY = 520

# Byte offsets from include/system.h, include/vs_sys.h, and include/pl_work.h.
STAGE_COUNT, PLAY_SIDE, BOSS_FLAG = 0x81, 0x84, 0xAB
ROUND_TIME, ROUND_COUNT, GAME_MODE, GAUGE_LEVEL = 0x40, 0x45, 0x48, 0x5A
FIGHTER_ID, ON_SCREEN, TEAM_ORDER = 0x01, 0x00, 0x411
VITAL, VITAL_RED, ASSIST_TYPE, CPU_FLAG = 0x420, 0x424, 0x4C9, 0x525


class Snapshot(NamedTuple):
    scene: tuple
    encounter: int
    boss: int
    human: int
    rules: tuple
    boss_override: int
    stage: int
    phase: int
    round_number: int
    mode: int
    bars: tuple
    teams: tuple
    lineups: tuple


class Member(NamedTuple):
    fighter: int
    on_screen: bool
    order: int
    cpu: bool
    health: int
    assist: int


def snapshot(folder, mark, symbols):
    system = read_region(folder, mark, symbols["SystemWork"])
    session = read_region(folder, mark, symbols["session"])
    battle = read_region(folder, mark, symbols["vs_sys_work"])
    stage = read_region(folder, mark, symbols["stage_no"])[0]
    works = read_works(folder, mark, symbols)
    teams = tuple(tuple(Member(
        work[FIGHTER_ID], bool(work[ON_SCREEN]), work[TEAM_ORDER], bool(work[CPU_FLAG]),
        struct.unpack_from("<h", work, VITAL)[0], work[ASSIST_TYPE],
    ) for work in works[side::2]) for side in range(2))
    return Snapshot(
        tuple(system[2:5]), system[STAGE_COUNT], system[BOSS_FLAG], system[PLAY_SIDE],
        struct.unpack_from("<3i", session), struct.unpack_from("<i", session, len(session) - 4)[0],
        stage, battle[0], battle[ROUND_COUNT], battle[GAME_MODE], tuple(battle[GAUGE_LEVEL:GAUGE_LEVEL + 2]),
        teams, read_lineups(folder, mark),
    )


def selection(rule, ultimate_delay=0):
    if rule == ORIGINAL:
        # The native selector confirms each default fighter and assist in turn.
        return ("520:b4,560:b4", *(f"{frame}:b1" for frame in range(1060, 2050, 40)))
    picks, end = choose(WOLVERINES, 0, 1060 + ultimate_delay)
    return (f"520:b4,570:down,{630 + ultimate_delay}:b4",
            *(f"{frame}:{key}" for frame, key in picks),
            *(f"{end + 60*i}:b4" for i in range(6)))


def shorten_fights(symbols, delay):
    system = symbols["SystemWork"][0]
    battle = symbols["vs_sys_work"][0]
    work, works_size = symbols["pl_work"]
    stride = works_size // 6

    def poke(address, size, value, frame):
        return f"{address:x}:{size}:{value}@{frame + delay}"

    # The next win increments this to 7, so the native CPU picker installs
    # Abyss. Lower only the CPU's life and time out to invoke normal results.
    changes = [poke(system + STAGE_COUNT, 1, FINAL_ENCOUNTER - 1, OPENING_WIN)]
    endings = [(OPENING_WIN, (1, 3, 5))]
    endings.extend((frame, (slot,)) for frame, slot in zip(BOSS_WINS, (1, 3, 5)))
    for frame, targets in endings:
        for slot in targets:
            for field in (VITAL, VITAL_RED):
                changes.append(poke(work + stride * slot + field, 2, 8, frame))
        # Set both round_time and time_frame to 1.
        changes.append(poke(battle + ROUND_TIME, 2, 0x0101, frame))
    return ",".join(changes)


def verify(state, folder, frame, rule, *, phase, opening=False, form=None):
    def check(condition, message):
        if not condition:
            raise AssertionError(f"{folder.name} frame {frame}: {message}\n{state}")

    expected_boss = int(form is not None)
    check(state.scene == (2, 3, 2) and state.phase == phase and state.human == 1,
          "expected single-player Arcade combat")
    check(state.rules == (1, ARCADE, rule), "the selected Arcade rule changed")
    check(state.boss == expected_boss and (state.stage == ABYSS_STAGE) == bool(expected_boss),
          "native boss stage flag differs from the encounter")
    check(state.boss_override == int(rule == ULTIMATE and expected_boss),
          "the match-wide Original override differs from the encounter")
    check(all(not p.cpu for p in state.teams[0]) and all(p.cpu for p in state.teams[1]),
          "the human and CPU must control opposite trios")

    actual = tuple((p.fighter, p.assist) for p in state.teams[0])
    expected = WOLVERINES if rule == ULTIMATE else tuple((fighter, 0) for fighter in DEFAULTS[0])
    check(actual == expected, "the human team or assists changed")
    check(not any(any(lineup) for lineup in state.lineups), "a managed lineup was used")
    cpu_team = state.teams[1]
    cpu_ids = tuple(p.fighter for p in cpu_team)
    if form is None:
        check(state.encounter == 0 and state.round_number == 0 and state.mode != ABYSS_STAGE,
              "the first opponent used boss progression")
        check(len(set(cpu_ids)) == 3 and all(0 <= p <= 0x3A and p not in ABYSS_FORMS for p in cpu_ids),
              "the regular CPU team must contain three distinct playable fighters")
        check(all(0 <= p.assist <= 2 for p in cpu_team), "invalid CPU assist type")
        check(state.bars == (1, 1), "each side should start with one bar")
        if opening:
            check(all(p.health == 144 for team in state.teams for p in team),
                  "one or more fighters did not start with 144 health")
        return

    check(state.encounter == FINAL_ENCOUNTER and state.mode == ABYSS_STAGE and state.round_number == form,
          "wrong Arcade encounter or boss round")
    check(cpu_ids == ABYSS_FORMS, "Abyss must use the three native works")
    active = tuple((p.fighter, p.order, p.on_screen) for p in cpu_team if p.health > 0)
    check(active == ((ABYSS_FORMS[form], 0, True),), "the expected Abyss form did not become point alone")


def check_route(game, disc, root, symbols, rule):
    folder = root / ("ultimate" if rule == ULTIMATE else "original")
    delay = ULTIMATE_DELAY if rule == ULTIMATE else 0
    opening = tuple(mark + delay for mark in OPENING_MARKS)
    bosses = tuple(mark + delay for mark in BOSS_MARKS)
    result = BOSS_WINS[-1] + delay + 200
    marks = (*opening, *bosses, result)
    run(game, folder, disc, root / "boot/savegame.bin", selection(rule), marks[-1] + 10, marks, 300,
        options={"MVC2_POKE": shorten_fights(symbols, delay)})
    entry, combat = opening
    verify(snapshot(folder, entry, symbols), folder, entry, rule, phase=FIGHT, opening=True)
    verify(snapshot(folder, combat, symbols), folder, combat, rule, phase=FIGHT)
    check_combat_state(folder, combat, symbols, rule == ULTIMATE)
    for form, mark in enumerate(bosses):
        check_combat_state(folder, mark, symbols, False)
        verify(snapshot(folder, mark, symbols), folder, mark, rule, phase=FIGHT, form=form)
    # The last three session words hold elapsed ticks, credited points and the boss override.
    totals = [struct.unpack_from("<iii", read_region(folder, t, symbols["session"]), -12)
              for t in (*bosses, result)]
    opening_points = totals[0][1]
    if not 300 < opening_points < 600 or any(p != opening_points for _, p, _ in totals[:3]):
        raise AssertionError(f"{folder.name} paid for an intermediate boss form: {totals}")
    if not (0 < totals[0][0] < totals[1][0] < totals[2][0] and totals[-1][0] == 0):
        raise AssertionError(f"{folder.name} dropped or repeated boss time: {totals}")
    # Thirty ticks between the marker and the shortened timer, then a 96-tick countdown.
    boss_ticks = totals[2][0] + BOSS_WINS[-1] - BOSS_MARKS[-1] + 96
    if totals[-1][1] - opening_points != 300 + (boss_ticks * 14 + 59) // 60:
        raise AssertionError(f"{folder.name} expected one team bonus for all three forms: {totals}")
    print(f"{folder.name}: opening trio, three Abyss forms and a single boss award passed", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("game", type=Path, help="Unstripped Linux installation")
    parser.add_argument("disc", type=Path, help="Extracted USA disc")
    args = parser.parse_args()
    game, disc = args.game.resolve(), args.disc.resolve()
    symbols = game_symbols(game / "umvc2", "session", "stage_no", "vs_sys_work", *COMBAT_STATE)
    with tempfile.TemporaryDirectory(prefix="mvc2-ultimate-arcade-") as tmp:
        root = Path(tmp)
        run(game, root / "boot", disc, None, (), 500, (), 180)
        with ThreadPoolExecutor(max_workers=2) as pool:
            results = [pool.submit(check_route, game, disc, root, symbols, rule)
                       for rule in (ULTIMATE, ORIGINAL)]
            for result in results:
                result.result()


if __name__ == "__main__":
    main()
