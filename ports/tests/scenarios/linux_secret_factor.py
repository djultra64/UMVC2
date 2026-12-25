"""Test Secret Factor, the Ultimate roster and Arcade CPU on disposable saves.

Run with an unstripped installation and the managed USA game + CvS2 fighter files.
The fixture supplies a balance, health, difficulty and short timers. Team selection,
inputs, contacts, debits, awards and VMU writes all use the game.
"""

import argparse
from pathlib import Path
import tempfile

import linux_ultimate as local
from linux_kyosuke import check_cell, number, objects
from linux_profile import balance, require, system
from linux_selection import MENUS, TRAINING, ULTIMATE, VERSUS, game_symbols, run
from linux_ultimate_arcade import (CPU_FLAG, FIGHTER_ID, GAUGE_LEVEL, ORIGINAL, ROUND_TIME,
                                   TEAM_ORDER, VITAL, VITAL_RED, selection)

SHOP = ("520:b4", "565:left", "615:b4")
BUY = (*SHOP, "820:b4", "942:right", "982:right", "1030:b4", "1100:up", "1160:b4")
RESET = (*SHOP, "820:down", "860:down", "910:b4", "980:up", "1040:b4")
KYOSUKE, YUN, MAKI, VEGA = 59, 61, 63, 65
HIT_FLAG, ATTACK, SPECIAL, HITS_TAKEN = 0x19E, 0x1A1, 0x1E9, 0x26C
LEVEL = 0x83


def check(game, data, root):
    symbols = game_symbols(game / "umvc2", "Global_work", "sel_cell_main", "ef05_main",
                           "vs_sys_work", "CS_Secret_Work", "secret_bank")
    fight = symbols["vs_sys_work"][0]
    work, size = symbols["pl_work"]
    stride = size // 6

    def play(name, keys, length, seed=None, changes=(), marks=(), pads=False, level=None):
        options = dict(MVC2_DATA=str(data), RECOMPLAUNCHER_DATA="", MVC2_STAGE="102",
                       MVC2_POKE=",".join(changes), MVC2_STATE_RAM="0c000000-0c000010")
        if level is not None:
            options["MVC2_KEEP"] = f"{symbols['SystemWork'][0] + LEVEL:x}:1:{level}@675"
        folder = root / name
        run(game, folder, None, seed, keys, length, marks, 180, pads, options)
        return folder

    def reduce(slots, frame, health):
        return [f"{work + stride * slot + offset:x}:2:{health}@{frame}"
                for slot in slots for offset in (VITAL, VITAL_RED)]

    funds = (f"{symbols['CS_Secret_Work'][0] + 2:x}:2:2420@705",
             f"{symbols['secret_bank'][0]:x}:2:30@705")
    empty = system(play("no-funds", BUY, 1235) / "savegame.bin")
    require(not balance(empty) and not empty[0x6ef], "Insufficient points bought an added fighter")
    card = play("purchase", BUY, 1235, changes=funds) / "savegame.bin"
    bought = system(card)
    require(balance(bought) == 300420 and bought[0x6ef] == 1, "Wrong debit or extra unlock mask")
    require(bought[20:37] == empty[20:37], "The purchase changed original fighters, colours or stages")
    # Available profiles are sold in ID order. The VMU bits stay at
    # ID minus 59, including the gaps in the roster.
    pair = play("yun-purchase", BUY, 1235, card) / "savegame.bin"
    first_two = system(pair)
    require(first_two[0x6ef] == 5 and balance(first_two) == 298420 and first_two[20:37] == bought[20:37],
            "Yun overwrote Kyosuke, changed retail unlocks or cost the wrong amount")
    trio = play("maki-purchase", BUY, 1235, pair) / "savegame.bin"
    first_three = system(trio)
    require(first_three[0x6ef] == 0x15 and balance(first_three) == 296420 and first_three[20:37] == bought[20:37],
            "Maki overwrote a prior purchase, changed retail unlocks or cost the wrong amount")
    full = play("vega-purchase", BUY, 1235, trio) / "savegame.bin"
    unlocked = system(full)
    require(unlocked[0x6ef] == 0x55 and balance(unlocked) == 294420 and unlocked[20:37] == bought[20:37],
            "Vega overwrote a prior purchase, changed retail unlocks or cost the wrong amount")
    reset = play("reset", RESET, 1150, full) / "savegame.bin"
    cleared = system(reset)
    require(not balance(cleared) and not cleared[0x6ef], "Reset left points or an unlocked fighter")
    for name, rule, seed, count in (("original", ORIGINAL, full, 0), ("owned", ULTIMATE, card, 1),
                                    ("pair", ULTIMATE, pair, 2), ("trio", ULTIMATE, trio, 3),
                                    ("full", ULTIMATE, full, 4), ("cleared", ULTIMATE, reset, 0)):
        folder = play(name, (MENUS["versus", rule],), 1062, seed, marks=(1060,), pads=True)
        check_cell(folder, symbols, bool(count), False)
        tiles = [obj[0x21] for obj in objects(folder, 1060, symbols, "ef05_main")]
        for index, fighter in enumerate((YUN, MAKI, VEGA), 1):
            require(tiles.count(fighter) == int(count > index), f"Wrong unlock state for {fighter} in {name}")
    print("purchase, reload, Original isolation and reset passed", flush=True)

    # Only the timing of the menu confirmation changes between the two teams.
    # No random seed override, forced opponent ID, CPU input or fabricated hit.
    arcade = selection(ULTIMATE, 59)
    locked = play("locked-cpu", arcade, 2700, reset, marks=(2693,), level=7)
    require(all(w[FIGHTER_ID] != KYOSUKE for w in local.read_works(locked, 2693, symbols)[1::2]),
            "The CPU drew a locked extra")
    # Set low life so the point fighter can also hand off to a healthier partner after the combo.
    changes = reduce((1,), 2639, 20)
    contacts = {2676: 8, 2693: 12, 2703: 15, 2713: 13, 2728: 16}
    point = play("cpu-point", arcade, 3030, card, changes, (*contacts, 2821, 3019), level=7)
    for count, (frame, attack) in enumerate(contacts.items(), 1):
        player, cpu, _, partner, *_ = local.read_works(point, frame, symbols)
        require(cpu[FIGHTER_ID] == KYOSUKE and cpu[CPU_FLAG] and cpu[TEAM_ORDER] == 0, "Wrong point fighter")
        require(cpu[ATTACK] == attack and cpu[HIT_FLAG] == 0x80 and number(player, HITS_TAKEN) == count,
                f"CPU dropped launcher or air chain at {frame}")
        if count == 2:
            require(partner[0] and partner[TEAM_ORDER] == 1, "The CPU did not call its reserve")
    player, cpu = local.read_works(point, 2821, symbols)[:2]
    require(cpu[SPECIAL] == 6 and number(player, HITS_TAKEN) >= 11 and
            not local.read_region(point, 2821, symbols["vs_sys_work"])[GAUGE_LEVEL + 1],
            "Air hyper did not connect or spend its bar")
    cpu, partner, _ = local.read_works(point, 3019, symbols)[1::2]
    require(cpu[TEAM_ORDER] and not partner[TEAM_ORDER] and partner[CPU_FLAG], "Low-life tag failed")

    keys = [*selection(ULTIMATE, 143), *(f"{frame}:b1" for frame in range(2741, 2823, 6))]
    reserve = play("cpu-reserve", keys, 3450, card, reduce((1,), 2723, 1), (2747, 2980, 3443), level=3)
    first, promoted, last = (local.read_works(reserve, mark, symbols) for mark in (2747, 2980, 3443))
    require(first[3][FIGHTER_ID] == KYOSUKE and first[3][TEAM_ORDER] == 1 and
            last[3][CPU_FLAG] and not last[3][TEAM_ORDER] and not number(last[1], VITAL) and
            not promoted[3][TEAM_ORDER] and number(last[0], VITAL) < number(promoted[0], VITAL),
            "Reserve failed to take over and fight")
    meter = f"{fight + GAUGE_LEVEL + 1:x}:1:3@2639"
    special = play("cpu-symphony", arcade, 3000, card, [meter], (2673, 2977), level=0)
    before, after = (local.read_region(special, mark, symbols["vs_sys_work"])[GAUGE_LEVEL + 1]
                     for mark in (2673, 2977))
    player, cpu = local.read_works(special, 2977, symbols)[:2]
    require((before, after) == (3, 0) and cpu[SPECIAL] == 10 and number(player, HITS_TAKEN) == 13,
            "Final Symphony missed a participant or spent the wrong amount of meter")
    print("Arcade draw, assist, launcher, air hyper, tag, reserve and Final Symphony passed", flush=True)

    # A real Arcade draw puts Yun on point. Check the launch, the
    # shoulder cancel and the three-bar route without forcing inputs.
    start = 2609
    inputs = selection(ULTIMATE, 29)
    locked = play("yun-locked", inputs, start + 50, card, marks=(start,), level=7)
    require(all(w[FIGHTER_ID] != YUN for w in local.read_works(locked, start, symbols)[1::2]),
            "Arcade exposed a locked Yun")
    for bars, contacts in ((1, {28: 8, 44: 12, 52: 15, 68: 13, 84: 16, 96: 17,
                                196: 56, 252: 81, 274: 82, 290: 83, 304: 84, 332: 85, 342: 86, 350: 87, 360: 88}),
                           (3, {72: 68, 100: 69, 140: 70})):
        meter = f"{fight + GAUGE_LEVEL + 1:x}:1:{bars}@{start}"
        marks = [start + t for t in contacts]
        match = play(f"yun-cpu-{bars}", inputs, marks[-1] + 2, full, [meter], marks, level=7)
        for tick, attack in contacts.items():
            player, cpu = local.read_works(match, start + tick, symbols)[:2]
            require(cpu[FIGHTER_ID] == YUN and cpu[CPU_FLAG] and not cpu[TEAM_ORDER] and
                    cpu[ATTACK] == attack and cpu[HIT_FLAG] == 0x80, f"Yun missed attack {attack} at {tick}")
        require(number(player, HITS_TAKEN) == (9 if bars == 1 else 3) and
                not local.read_region(match, marks[-1], symbols["vs_sys_work"])[GAUGE_LEVEL + 1],
                "Yun dropped the combo or spent the wrong amount of meter")
    print("Yun draw, launch, shoulder cancel, Rengeki and You Hou passed", flush=True)

    # A 39-frame delay draws ticket 63, the high bit in the second word.
    # The first two purchases still leave Maki locked.
    start = 2619
    inputs = selection(ULTIMATE, 39)
    locked = play("maki-locked", inputs, start + 50, pair, marks=(start,), level=7)
    require(all(w[FIGHTER_ID] != MAKI for w in local.read_works(locked, start, symbols)[1::2]),
            "Arcade exposed a locked Maki")
    # Give the CPU three bars. At this distance she uses Ajisai, then
    # confirms Genko into a second Ajisai with her two remaining bars.
    meter = f"{fight + GAUGE_LEVEL + 1:x}:1:3@{start}"
    contacts = {35: (5, 1, 3), 115: (74, 1, 2), 131: (76, 2, 2), 151: (77, 3, 2),
                171: (78, 4, 2), 195: (83, 5, 2), 295: (51, 1, 2), 355: (75, 2, 0),
                371: (102, 3, 0), 391: (103, 4, 0), 411: (78, 5, 0), 431: (79, 6, 0),
                459: (105, 7, 0)}
    match = play("maki-cpu", inputs, start + 464, full, [meter], [start+t for t in contacts], level=7)
    for tick, (attack, hits, bars) in contacts.items():
        player, cpu = local.read_works(match, start + tick, symbols)[:2]
        require(cpu[FIGHTER_ID] == MAKI and cpu[CPU_FLAG] and not cpu[TEAM_ORDER] and
                cpu[ATTACK] == attack and cpu[HIT_FLAG] == 0x80 and number(player, HITS_TAKEN) == hits,
                f"Maki missed attack {attack} or dropped the combo at {tick}")
        require(local.read_region(match, start + tick, symbols["vs_sys_work"])[GAUGE_LEVEL + 1] == bars,
                f"Maki spent the wrong amount of meter at {tick}")
    print("Maki purchase, CPU draw, Ajisai and Genko into level two passed", flush=True)

    # Ticket 25 is Vega in a regular fight. The boss still uses retail ID 25.
    start = 2597
    inputs = selection(ULTIMATE, 17)
    locked = play("vega-locked", inputs, start + 50, card, marks=(start,), level=7)
    require(all(w[FIGHTER_ID] != VEGA for w in local.read_works(locked, start, symbols)[1::2]),
            "Arcade exposed a locked Vega")
    meter = f"{fight + GAUGE_LEVEL + 1:x}:1:3@{start}"
    chain = {24: 0, 36: 8, 52: 12, 64: 15, 76: 13, 88: 16, 100: 17}
    # PL08's airborne dash closes the gap. At this distance, he cancels
    # the roll into Scarlet Mirage. With the revised damage the target
    # survives and Vega spends the second bar on Bloody High Claw.
    finish = {248: (1, 3, 79), 268: (1, 3, 78), 320: (8, 2, 73),
              372: (8, 2, 55), 400: (8, 2, 40), 452: (5, 2, 35), 484: (9, 1, 35)}
    marks = [start + tick for tick in (*chain, *finish)]
    cpu_match = play("vega-cpu", inputs, marks[-1] + 2, full, [meter], marks, level=7)
    for count, (tick, attack) in enumerate(chain.items(), 1):
        player, cpu = local.read_works(cpu_match, start + tick, symbols)[:2]
        require(cpu[FIGHTER_ID] == VEGA and cpu[CPU_FLAG] and not cpu[TEAM_ORDER] and
                cpu[ATTACK] == attack and cpu[HIT_FLAG] == 0x80 and number(player, HITS_TAKEN) == count,
                f"Vega dropped the CPU air chain at {tick}")
    def check_specials(folder, sequence):
        for tick, expected in sequence.items():
            player, cpu = local.read_works(folder, start + tick, symbols)[:2]
            bars = local.read_region(folder, start + tick, symbols["vs_sys_work"])[GAUGE_LEVEL + 1]
            actual = (cpu[SPECIAL], bars, number(player, VITAL))
            require(cpu[FIGHTER_ID] == VEGA and cpu[CPU_FLAG] and cpu[0x159] == 21 and actual == expected,
                    f"Vega CPU move at {tick} expected {expected}, got {actual}")

    check_specials(cpu_match, finish)
    # Exercise the KO separately, lowering life just before the first kick.
    # Check that the victim survives the lead-in and only the finisher kills.
    finish_ko = {385: (8, 2, 7), 400: (8, 2, 0)}
    marks = [start + tick for tick in finish_ko]
    low = [meter, *reduce((0,), start + 300, 24)]
    knockout = play("vega-mirage-ko", inputs, marks[-1] + 2, full, low, marks, level=7)
    check_specials(knockout, finish_ko)
    # Blocking and backing away leaves room for a wall route. One bar
    # buys Rolling Izuna after the blocked and clean Sky High Claws.
    retreat = (*inputs, *(f"{start + t}:left" for t in range(0, 180, 5)))
    meter = f"{fight + GAUGE_LEVEL + 1:x}:1:1@{start}"
    wall = {116: (4, 1, 138), 156: (4, 1, 136), 244: (4, 1, 120),
            340: (6, 0, 120), 404: (6, 0, 104), 420: (6, 0, 91), 428: (6, 0, 73)}
    marks = [start + tick for tick in wall]
    wall_match = play("vega-wall", retreat, marks[-1] + 2, full, [meter], marks, level=5)
    check_specials(wall_match, wall)
    print("Vega draw, seven-hit launch, roll cancel, Scarlet Mirage KO, Sky High Claw and Rolling Izuna passed",
          flush=True)

    # Time out a single team battle. Neither mode needs a complete ladder or a second fight.
    teams = [tuple((fighter, 0) for fighter in team) for team in local.DEFAULTS]
    for rules, played in ((ORIGINAL, 188), (ULTIMATE, 68)):
        for won in (False, True):
            changes = [*reduce(range(int(won), 6, 2), 2800, 8), f"{fight + ROUND_TIME:x}:2:257@2800"]
            name = f"arcade-{rules}-{won}"
            result = play(name, selection(rules), 2930, changes=changes)
            require(balance(system(result / "savegame.bin")) == played + 300 * won, f"{name} credit")
        for mode, label, timeout, expected in ((VERSUS, "versus", 3500, 569), (TRAINING, "training", 4000, 0)):
            buttons, _ = local.controls(mode, teams)
            buttons = buttons.replace(local.MENUS[mode], MENUS[label, rules])
            changes = [*reduce((1, 3, 5), timeout, 8), f"{fight + ROUND_TIME:x}:2:257@{timeout}"]
            name = f"{label}-{rules}"
            result = play(name, [buttons], timeout + 460, changes=changes, pads=True)
            require(balance(system(result / "savegame.bin")) == expected, f"{name} credit")
    print("single-fight wins and losses, local Versus and Training exclusion passed", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("data", type=Path)
    args = parser.parse_args()
    if not all((args.data / "fighters" / f"cvs2_PL{code}_TBL.BIN").is_file() for code in ("08", "24", "25", "2C")):
        parser.error("extract the CvS2 fighter files into the managed data directory first")
    with tempfile.TemporaryDirectory(prefix="secret-factor-") as temp:
        check(args.game.resolve(), args.data.resolve(), Path(temp))


if __name__ == "__main__":
    main()
