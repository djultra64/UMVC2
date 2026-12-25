"""Measure Ultimate's defense changes with real hits in headless Versus.

    python3 -B ports/tests/scenarios/linux_ultimate_damage.py GAME DISC

Ruby Heart lands one crouching heavy punch on each selected defender. Every
defender starts at full health and joins through ordinary tags. A position
fixture removes spacing differences from the tag-in. Repeat the same test in
Original, using its native grid and assist picker.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import struct
import tempfile

from linux_selection import VERSUS, game_symbols, run
from linux_ultimate import CVS2_GRID, DEFAULTS, controls, read_region, read_works, route


ORIGINAL, ULTIMATE, VS_FIGHT = 0, 2, 4
RUBY = ((0x13, 0), (0x14, 0), (0x15, 0))
# Fighter ID, name, and defense factors over 32 from ULTIMATE_REBALANCE.md.
DEFENDERS = (
    (0x34, "Sentinel", 24, 26),
    (0x39, "Bone Wolverine", 44, 38),
    (0x05, "Strider Hiryu", 40, 38),
    (0x1D, "Roll", 44, 38),
    (0x04, "Anakaris", 40, 38),
    (0x3A, "Servbot", 44, 38),
    (0x1E, "Akuma", 44, 38),
    (0x07, "Wolverine", 40, 38),
    (0x0C, "Spider-Man", 40, 38),
)
CASES = tuple(DEFENDERS[i:i+3] for i in range(0, len(DEFENDERS), 3))
BASE_DAMAGE = 13  # data/hit_dt13.c, ATCK_CROUCH_HP
CROUCH_HP = 0x08


def original_controls(teams):
    events = ["520:right,560:b4,605:b4,875:b4"]
    end = 1040
    for side, team in enumerate(teams):
        pad = "p2" if side else ""
        frame = 1040
        # With the roster opened by the test, Original starts each pick on
        # this side's first default cell, even after taking that fighter.
        for fighter, assist in team:
            for move in route(DEFAULTS[side][0], fighter):
                events.append(f"{frame}:{pad}{move}")
                frame += 16
            # The native door must finish opening before assist confirmation
            # and close again before the next grid movement.
            events.append(f"{frame}:{pad}b1")
            events.extend(f"{frame + 44 + 20*i}:{pad}down" for i in range(assist))
            events.append(f"{frame + 90}:{pad}b1")
            frame += 190
        end = max(end, frame)
    events.extend(f"{end + 60*i}:{pad}b4" for i in range(6) for pad in ("", "p2"))
    return events, end


def combat(start, side, symbols):
    attack_pad, defense_pad = ("", "p2") if side == 0 else ("p2", "")
    work, size = symbols["pl_work"]
    stride = size // 6
    events, checkpoints, positions = [], [], []
    for slot in range(3):
        hit = start + 430*slot
        target = (side ^ 1) + 2*slot
        # Set just the two points' pos.x fields. Their regular push boxes
        # and facing logic resolve the spacing before the punch.
        for index in (side, target):
            x = -28 if index % 2 == 0 else 28
            positions.append(f"{work + stride*index + 0x34:x}:4:f{x}@{hit - 25}")
        events.extend((f"{hit - 7}:{attack_pad}down", f"{hit - 2}:{attack_pad}down", f"{hit}:{attack_pad}b2"))
        checkpoints.append((hit - 6, hit + 30))
        if slot < 2:
            # Light buttons tag reserve 1. Heavy buttons tag reserve 2.
            for button in (("b1", "b4") if slot == 0 else ("b2", "b5")):
                events.append(f"{hit + 160}:{defense_pad}{button}")
    return events, checkpoints, ",".join(positions)


def measure(folder, symbols, rule, side, defenders, checkpoints):
    def check(condition, frame, detail):
        if not condition:
            raise AssertionError(f"{folder.name} frame {frame}: {detail}")

    result = {}
    for slot, ((fighter, name, stock_rate, ultimate_rate), (before, after)) in enumerate(zip(defenders, checkpoints)):
        start = read_works(folder, before, symbols)
        finish = read_works(folder, after, symbols)
        battle_before = read_region(folder, before, symbols["vs_sys_work"])
        battle_after = read_region(folder, after, symbols["vs_sys_work"])
        session = read_region(folder, before, symbols["session"])
        check(struct.unpack_from("<3i", session) == (1, VERSUS, rule)
              and battle_before[0] == battle_after[0] == VS_FIGHT, before, "wrong mode or battle phase")

        # PLAYER_WORK and VS_SYS_WORK, documented in include/pl_work.h and include/vs_sys.h.
        target = (side ^ 1) + 2*slot
        defender = start[target]
        check(start[side][1] == RUBY[0][0] and defender[1] == fighter, before,
              f"expected Ruby Heart against {name}, found {start[side][1]:02X} / {defender[1]:02X}")
        check(all(start[i][0] and not start[i][0x411] and not start[i][0x525] for i in (side, target)),
              before, f"expected two human point fighters against {name}")
        life = struct.unpack_from("<h", defender, 0x420)[0]
        health = struct.unpack_from("<h", finish[target], 0x420)[0]
        check(life == 144 and not defender[0x206] and not defender[0x3EF], before,
              f"{name} did not start at full health with neutral defense")
        hits = struct.unpack_from("<2h", battle_before, 0x80)
        after_hits = struct.unpack_from("<2h", battle_after, 0x80)
        check(after_hits[side] == hits[side] + 1 and finish[target][0x1A2] & 0x7F == CROUCH_HP,
              after, f"Ruby Heart's crouching heavy punch did not land once on {name}: {hits} → {after_hits}")
        expected = BASE_DAMAGE * (ultimate_rate if rule == ULTIMATE else stock_rate) // 32
        damage = life - health
        check(damage == expected, after, f"{name} lost {damage} health, expected {expected}")
        result[name] = damage
    return result


def run_case(game, disc, root, symbols, group, rule):
    defenders = CASES[group]
    side = group % 2
    defense_team = tuple((fighter, 0) for fighter, *_ in defenders)
    teams = (RUBY, defense_team) if not side else (defense_team, RUBY)
    if rule == ULTIMATE:
        # Unlock All moves Roll and Servbot to the left corners in Ultimate.
        script, last = controls(VERSUS, teams, CVS2_GRID)
        events = [script]
    else:
        events, last = original_controls(teams)
    actions, checkpoints, positions = combat(last + 1520, side, symbols)
    marks = tuple(frame for pair in checkpoints for frame in pair)
    name = "ultimate" if rule == ULTIMATE else "original"
    folder = root / f"{name}-{group+1}"
    run(game, folder, disc, root / "boot/savegame.bin", (*events, *actions), marks[-1] + 10, marks, 240,
        versus=True, options={"MVC2_UNLOCK": "1", "MVC2_STATE_RAM": "0c000000-0c000010", "MVC2_POKE": positions})
    return measure(folder, symbols, rule, side, defenders, checkpoints)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("game", type=Path, help="Unstripped Linux installation")
    parser.add_argument("disc", type=Path, help="Extracted USA disc")
    parser.add_argument("--group", type=int, choices=(1, 2, 3), action="append", help="Run one trio of defenders")
    args = parser.parse_args()
    game, disc = args.game.resolve(), args.disc.resolve()
    symbols = game_symbols(game / "umvc2", "session", "vs_sys_work")
    groups = tuple(dict.fromkeys(group - 1 for group in (args.group or (1, 2, 3))))
    with tempfile.TemporaryDirectory(prefix="mvc2-ultimate-damage-") as tmp:
        root = Path(tmp)
        run(game, root / "boot", disc, None, (), 500, (), 180)
        with ThreadPoolExecutor(max_workers=3) as pool:
            jobs = {(group, rule): pool.submit(run_case, game, disc, root, symbols, group, rule)
                    for group in groups for rule in (ORIGINAL, ULTIMATE)}
            for group in groups:
                original, ultimate = (jobs[group, rule].result() for rule in (ORIGINAL, ULTIMATE))
                for name in original:
                    print(f"P{2 - group % 2} {name}: {original[name]} → {ultimate[name]} damage", flush=True)


if __name__ == "__main__":
    main()
