"""Enter Ultimate through the local menu and the game's own select scene, and verify all six engine works.

Run it against an unstripped Linux installation and the extracted USA disc:

  python3 -B ports/tests/scenarios/linux_ultimate.py GAME DISC [--mode versus|training]
      Check mirrored trios and all six battle orders on both sides.
  ... --plan
      Validate and print the combinations without starting the game.
"""

import argparse
from collections import deque
import itertools
from pathlib import Path
import struct
import tempfile
from typing import NamedTuple

from linux_selection import TRAINING, VERSUS, game_symbols, read_state, run


# USA home selection grid, independent of the engine's cursor implementation.
GRID = (
    (-1, 32, 28, 56,  7, 45, 54, -1),
    (-1, 35,  2, 21,  6, 57, 46, -1),
    (39, 31,  0, 20, 22,  8, 47, 43),
    (33, 30,  1, 19, 23,  9, 40, 53),
    (37, 55,  4, 18, 11, 12, 41, 49),
    (38,  3, 34, 16, 15, 14, 44, 50),
    (-1, 36,  5, 17, 10, 13, 51, -1),
    (-1, 58, 29, 27, 48, 42, 52, -1),
)
# Ultimate, with all four extra fighters unlocked. Servbot and Roll occupy
# the left corners. Maki and Vega are side by side on the bottom row.
CVS2_GRID = (
    (58, *GRID[0][1:]),
    (59, *GRID[1][1:]),
    *GRID[2:6],
    (61, *GRID[6][1:]),
    (29, 63, 65, *GRID[7][3:]),
)
DEFAULTS = ((19, 20, 21), (23, 22, 6))
TRIO = ((8, 0), (56, 1), (16, 2))
WOLVERINES = ((7, 2), (57, 0), (52, 1))
MENUS = {
    VERSUS: "520:right,560:b4,600:down,640:b4,875:b4",
    TRAINING: "520:left,570:b4,600:down,640:b4",
}


MOVES = (("up", 0, -1), ("right", 1, 0), ("down", 0, 1), ("left", -1, 0))


def neighbor(cell, dx, dy, taken=(), grid=GRID):
    y = next(i for i, row in enumerate(grid) if cell in row)
    x = grid[y].index(cell)
    u, v = (x + dx) % 8, (y + dy) % 8
    # The game's cursor steps over the holes and over the fighters the side already has.
    while grid[v][u] < 0 or grid[v][u] in taken:
        u, v = (u + dx) % 8, (v + dy) % 8
    return grid[v][u]


def route(start, end, taken=(), grid=GRID):
    queue = deque([(start, [])])
    seen = {start}
    while queue:
        cell, steps = queue.popleft()
        if cell == end:
            return steps
        for button, dx, dy in MOVES:
            fighter = neighbor(cell, dx, dy, taken, grid)
            if fighter not in seen:
                seen.add(fighter)
                queue.append((fighter, [*steps, button]))
    raise AssertionError(f"No route from {start} to {end}")


# The game's own selector: a grid step, the wait for the assist board to open, and for it to close again.
STEP, BOARD, NEXT = 16, 90, 210


def choose(team, side, start, grid=GRID):
    """Timed (frame, key) pairs for one side's trio, and the frame its last assist is confirmed."""
    if len(team) != 3 or len({fighter for fighter, _ in team}) != 3:
        raise ValueError(f"Expected a trio of different fighters, got {team}")
    events, taken, frame, last = [], set(), start, start
    for fighter, assist in team:
        for key in route(next(i for i in DEFAULTS[side] if i not in taken), fighter, taken, grid):
            events.append((frame, key))
            frame += STEP
        events.append((frame, "b1"))
        taken.add(fighter)
        events.extend((frame + BOARD//2 + 20*i, "down") for i in range(assist))
        last = frame + BOARD
        events.append((last, "b1"))
        frame += NEXT
    return events, last


def picks(mode, teams, start, grid=GRID):
    """Both trios' keys. Training's one pad chooses the dummy's after its own."""
    events, end = [], start
    for side, team in enumerate(teams):
        prefix = "p2" if mode == VERSUS and side else ""
        chosen, last = choose(team, side, end + NEXT - BOARD if mode == TRAINING and side else start, grid)
        events.extend(f"{frame}:{prefix}{key}" for frame, key in chosen)
        end = max(end, last)
    return events, end


def controls(mode, teams, grid=GRID):
    events, end = picks(mode, teams, 1060, grid)
    last = end
    # The speed, then the stage in Versus.
    for i in range(6):
        events.append(f"{last + 60 * i}:b4")
        if mode == VERSUS:
            events.append(f"{last + 60 * i}:p2b4")
    return ",".join((MENUS[mode], *events)), last


LINEUP_START = 37
REMATCH_START = LINEUP_START + 22


def read_lineups(folder, mark):
    # Two 11-word lineups follow the selection state and settlement flag.
    path = folder / f"state_{mark}.bin"
    offset = 0
    for row in path.with_suffix(".txt").read_text().splitlines():
        _, length, name = row.split(maxsplit=2)
        if name == "session":
            with path.open("rb") as data:
                data.seek(offset)
                words = struct.unpack(f"<{REMATCH_START}i", data.read(REMATCH_START * 4))
            return tuple(words[i:i + 11] for i in range(LINEUP_START, REMATCH_START, 11))
        offset += int(length)
    raise AssertionError("Missing committed lineups")


def read_region(folder, mark, symbol):
    address, size = symbol
    path = folder / f"state_{mark}.bin"
    offset = 0
    for row in path.with_suffix(".txt").read_text().splitlines():
        base, length, _ = row.split(maxsplit=2)
        base, length = int(base, 16), int(length)
        if base <= address and address + size <= base + length:
            with path.open("rb") as data:
                data.seek(offset + address - base)
                return data.read(size)
        offset += length
    raise AssertionError(f"Missing state region at {address:x}")


# The five side tables belong to the saved program BSS, never to a fighter's disc layout.
COMBAT_STATE = ("ult_combat", "ult_landing", "ult_routes", "ult_powers", "ult_projectiles")


def check_combat_state(folder, mark, symbols, active):
    changed = [name for name in COMBAT_STATE if any(read_region(folder, mark, symbols[name]))]
    if active and "ult_combat" not in changed:
        raise AssertionError(f"{folder.name} frame {mark}: no live Ultimate activation state")
    if not active and changed:
        raise AssertionError(f"{folder.name} frame {mark}: retained Ultimate state in {changed}")


def read_works(folder, mark, symbols):
    works = read_region(folder, mark, symbols["pl_work"])
    stride = len(works) // 6
    return [works[i:i + stride] for i in range(0, len(works), stride)]


def verify(folder, mode, teams, mark, symbols, orders=None, check_gauge=False):
    works = read_works(folder, mark, symbols)
    if check_gauge:
        battle = read_region(folder, mark, symbols["vs_sys_work"])
        if battle[0x5A:0x5C] != b"\x01\x01":
            raise AssertionError(f"{folder.name}: both teams should start with one bar")
    lineups = read_lineups(folder, mark)
    state = read_state(folder, mark, symbols)
    if state.session != (1, mode, 2) or state.scene[2:5] != (2, 3, 2):
        raise AssertionError(f"{folder.name}: failed to enter battle at {mark}, {state}")
    # The parked selector's draft and lineup stay empty: the game chose, and all three may be called.
    if (state.locked or state.sides or any(d.picks or d.ready for d in state.draft)
            or any(any(lineup) for lineup in lineups)):
        raise AssertionError(f"{folder.name}: Ultimate used the managed selector, {state}")
    for side, team in enumerate(teams):
        for slot, work in enumerate(works[side::2]):
            vital, red = struct.unpack_from("<h2xh", work, 0x420)
            order = orders[side][slot] if orders else slot
            on_point = int(order == 0)
            actor = (work[0], vital, red, work[0x413])
            expected = (on_point, 144, 144, 0)
            if work[0x1DC]:
                raise AssertionError(f"{folder.name}: starts KO'd, side {side}, slot {slot}")
            if actor != expected or work[0x411] != order:
                raise AssertionError(f"{folder.name}: side {side}, slot {slot} has {actor}, expected {expected}")
            if (work[1], work[0x4C9]) != team[slot]:
                raise AssertionError(f"{folder.name}: wrong fighter or assist on side {side}, slot {slot}")


# --permutations -------------------------------------------------------------------------------------------------
#
# A side's battle order is its draft order moved by at most one swap in the start demo (start_demo.c): Assist 1
# swaps positions 0 and 1, Assist 2 positions 0 and 2, both together positions 1 and 2. Three-cycles are
# therefore reached only by drafting in another order. Training uses the draft order.

KEY_A1, KEY_A2 = 0x80, 0x10  # key.h: Assist 1 is pad button 3, Assist 2 is button 6
HOLDS = {"none": (), "a1": ("b3",), "a2": ("b6",), "both": ("b3", "b6")}
NAMES = {8: "Psylocke", 16: "Tron Bonne", 56: "Captain Commando"}


class Case(NamedTuple):
    final: tuple      # base-team index standing at each battle position
    hold: str         # start-demo hold, a key of HOLDS
    draft: tuple      # picks in draft order
    positions: tuple  # battle position of each draft slot, as pl_work.team_no ends up


def start_demo_positions(hold):
    """Map draft slots to battle positions after team_order_set()."""
    sw = sum(KEY_A1 if key == "b3" else KEY_A2 for key in HOLDS[hold])
    order = [0, 1, 2]
    if not sw:
        return tuple(order)
    a, b = (1 if sw == KEY_A1 | KEY_A2 else 0), (1 if sw == KEY_A1 else 2)
    order[a], order[b] = order[b], order[a]
    return tuple(order)


def build_cases(versus):
    finals = tuple(itertools.permutations(range(3)))
    holds = tuple(HOLDS) if versus else ("none",)
    cases = []
    for k in range(max(len(finals), len(holds))):
        final, hold = finals[k % len(finals)], holds[k % len(holds)]
        positions = start_demo_positions(hold)
        draft = tuple(TRIO[final[positions[slot]]] for slot in range(3))
        cases.append(Case(final, hold, draft, positions))
    return cases


def build_plan(versus):
    """One run per case: P1 plays case k and P2 case k + 1, so both sides see every case and never the same one."""
    cases = build_cases(versus)
    return [(cases[k], cases[(k + 1) % len(cases)]) for k in range(len(cases))]


def describe(case):
    drafted = " > ".join(NAMES[fighter] for fighter, _ in case.draft)
    fights = " > ".join(NAMES[case.draft[slot][0]] for slot in sorted(range(len(case.draft)), key=case.positions.__getitem__))
    return f"drafted {drafted}, hold {case.hold}, fights {fights}"


def check_plan(versus):
    """Check route generation and full order coverage before running the game."""
    plan = build_plan(versus)
    seen = [set(), set()]
    holds = set()
    for k, pair in enumerate(plan):
        for side, case in enumerate(pair):
            where = f"trio case {k}, P{side + 1}"
            choose(case.draft, side, 0)
            fights = tuple(case.draft[slot] for slot in sorted(range(3), key=case.positions.__getitem__))
            if fights != tuple(TRIO[i] for i in case.final):
                raise AssertionError(f"{where}: fights {fights}, expected {case.final}")
            if not versus and case.hold != "none":
                raise AssertionError(f"{where}: Training has no start-demo hold")
            seen[side].add(case.final)
            holds.add(tuple(i for i, p in enumerate(case.positions) if p != i))
        if pair[0].final == pair[1].final:
            raise AssertionError(f"trio case {k}: both sides have the same order")
    everything = set(itertools.permutations(range(3)))
    if seen != [everything, everything]:
        raise AssertionError(f"Trio plan misses orders: {everything - seen[0]}, {everything - seen[1]}")
    if versus and holds != {(), (0, 1), (0, 2), (1, 2)}:
        raise AssertionError(f"Trio plan covers the swaps {holds}")
    return plan


def verify_permutation(folder, mode, cases, mark, symbols):
    teams = tuple(case.draft for case in cases)
    orders = [list(case.positions) for case in cases]
    verify(folder, mode, teams, mark, symbols, orders, check_gauge=True)


def run_cases(game, disc, root, symbols, mode, name):
    for k, cases in enumerate(check_plan(mode == VERSUS)):
        script, last = controls(mode, tuple(case.draft for case in cases))
        if mode == VERSUS:
            for side, case in enumerate(cases):
                prefix = "p2" if side else ""
                script += "".join(f",{n}:{prefix}{key}" for key in HOLDS[case.hold]
                                  for n in range(last + 340, last + 781, 5))
        mark = last + 1310
        folder = root / f"{name}-order-{k}"
        run(game, folder, disc, root / "boot/savegame.bin", (script,), mark + 5, (mark,), 230,
            versus=mode == VERSUS)
        verify_permutation(folder, mode, cases, mark, symbols)
        print(f"{folder.name} passed: P1 {describe(cases[0])}; P2 {describe(cases[1])}", flush=True)

    teams = (WOLVERINES, WOLVERINES)
    script, last = controls(mode, teams)
    mark = last + 1310
    folder = root / f"{name}-mirrors"
    run(game, folder, disc, root / "boot/savegame.bin", (script,), mark + 5, (mark,), 230,
        versus=mode == VERSUS)
    verify(folder, mode, teams, mark, symbols, check_gauge=True)
    print(f"{folder.name} passed", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("game", type=Path, nargs="?", help="Unstripped Linux installation")
    parser.add_argument("disc", type=Path, nargs="?", help="Extracted USA disc")
    parser.add_argument("--mode", choices=["versus", "training"])
    parser.add_argument("--plan", action="store_true", help="Validate and print the script combinations")
    args = parser.parse_args()
    modes = tuple((mode, name) for mode, name in ((VERSUS, "versus"), (TRAINING, "training"))
                  if not args.mode or args.mode == name)
    if args.plan:
        for mode, name in modes:
            print(f"{name}-mirrors: both Wolverines and Sentinel")
            for k, cases in enumerate(check_plan(mode == VERSUS)):
                print(f"{name}-order-{k}: P1 {describe(cases[0])}; P2 {describe(cases[1])}")
        return
    if not args.game or not args.disc:
        parser.error("the game and disc folders are required")
    game, disc = args.game.resolve(), args.disc.resolve()
    symbols = game_symbols(game / "umvc2", "vs_sys_work")
    with tempfile.TemporaryDirectory(prefix="mvc2-ultimate-") as tmp:
        root = Path(tmp)
        run(game, root / "boot", disc, None, (), 500, (), 180)
        for mode, name in modes:
            run_cases(game, disc, root, symbols, mode, name)


if __name__ == "__main__":
    main()
