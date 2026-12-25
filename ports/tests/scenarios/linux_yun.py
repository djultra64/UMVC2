"""Yun, from the real Ultimate globe to a local battle.

    python3 -B ports/tests/scenarios/linux_yun.py GAME DATA [--case NAME] [--sweep [ID]]

GAME is an unstripped i386 installation. DATA contains the two prepared
discs. The fixtures supply a stage, meter, low health for the KO checks and
a repeatable entrance draw. Selection, combat and team changes use inputs.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import struct
import tempfile

from linux_colors_match import bitmap
from linux_kyosuke import check_square_sprite, number, objects, versus
from linux_selection import MENUS, TRAINING, ULTIMATE, VERSUS, game_symbols, run
from linux_training_stage import MENUS as TRAINING_MENUS, keys as menu_keys
from linux_ultimate import CVS2_GRID, picks, read_region, read_works
from linux_vega import (ACTION, ACTIVE, ASSIST, COMBO, GROUP, HEALTH, ID, LOAD_ID, METER,
                        ORDER, SLOT, TEAM_TYPE, Case, hold, press)

YUN, VEGA, KYOSUKE = 61, 65, 59
SPECIAL, NATIVE = 21, 25
POWER = 0x205    # PLAYER_WORK's atck_pow: 32nds, 0 for the plain rate
BUTTONS = {"p": "b1", "P": "b2", "k": "b4", "K": "b5"}
DIRECTIONS = {"2": ("down",), "4": ("left",), "6": ("right",),
              "1": ("down", "left"), "3": ("down", "right")}


def motion(t, path, buttons, side=""):
    events = []
    for i, digit in enumerate(path):
        tick = t + i * 5
        events.extend((tick, side + key) for key in DIRECTIONS[digit])
    return events + [(tick, side + BUTTONS[b]) for b in buttons]


def cases():
    close = hold(1, 48, "right")
    approach = hold(1, 55, "p2left")
    target = close + press(52, "b1") + press(61, "b1") + press(76, "b2") + press(95, "left", "b2")
    hop = close + press(52, "b4") + press(63, "right", "b4")
    jump = hold(1, 26, "right") + press(30, "up")
    chain = (close + press(52, "down", "b2") + hold(60, 17, "up") +
             [(78 + i * 12, "b" + key) for i, key in enumerate("14142")])
    launch = ((55, 9, 2), (82, 11, 3), (94, 12, 3), (106, 11, 4), (120, 12, 4), (132, 11, 5))
    ryu = motion(10, "214", "P", "p2")
    twins = jump + motion(54, "214", "kK")
    team = close + press(57, "b3", "b6")
    tag = press(5, "b1", "b4")
    dhc = close + press(56, "down") + press(59, "right") + press(62, "b4", "b5")
    rush = close + motion(67, "236", "pP")
    partner = close + motion(67, "236", "kK")
    result = {
        "intro": Case([], 8, 144, ((-850, 18, 0), (-770, 18, 1))),
        "skate": Case([], 8, 144, ((-850, 18, 2),), marks=(-822, -615)),
        "brothers": Case([], 8, 144, ((-850, 18, 3),), marks=(-823, -615)),
        "chun": Case([], 8, 144, ((-850, 18, 5), (-766, 18, 6))),
        "taunt": Case(press(2, "taunt"), 130, 144, ((10, 20, 6),), marks=(1, 6)),
        "dash": Case(press(2, "right") + press(10, "right"), 65, 144, ((18, 2, 0), (30, 2, 2))),
        "backdash": Case(press(2, "left") + press(10, "left"), 65, 144, ((18, 2, 1), (39, 2, 3))),
        "close-hp": Case(close + press(52, "b2"), 155, 126, ((56, NATIVE, 4),), combo=(75, 2)),
        "close-hk": Case(close + press(52, "b5"), 175, 125, ((56, NATIVE, 10),), combo=(80, 2)),
        "low": Case(close + press(52, "down", "b5") + hold(51, 78, "p2right"),
                    185, 133, ((65, NATIVE, 17),)),
        "low-block": Case(close + press(52, "down", "b5") + hold(51, 78, "p2down", "p2right"),
                          185, 144, ((65, NATIVE, 17),)),
        "overhead": Case(hop + hold(50, 100, "p2right", "p2down"), 170, 136, ((82, NATIVE, 30),)),
        "overhead-block": Case(hop + hold(55, 165, "p2right"), 230, 144, ((82, NATIVE, 30),)),
        "mk-jump": Case(close + press(52, "b4") + press(64, "b4") + hold(69, 18, "up") + press(91, "b2"),
                        195, 137, ((72, NATIVE, 8), (86, 1, 6), (96, 11, 5))),
        "target-kick": Case(close + press(52, "b1") + press(61, "b4") + press(74, "b1"),
                            155, 135, ((54, NATIVE, 0), (68, NATIVE, 6), (84, NATIVE, 35)), combo=(92, 3)),
        "target-punch": Case(target, 160, 126, ((68, NATIVE, 2), (84, NATIVE, 33), (104, NATIVE, 34)),
                             combo=(115, 4)),
        "target-cancel": Case(target + motion(104, "214", "p"), 200, 126, ((132, SPECIAL, 18),)),
        "target-late": Case(target + motion(117, "214", "p"), 200, 126, ((132, NATIVE, 34),)),
        "target-air": Case(close + press(51, "up", "p2up") + press(60, "b1") + press(73, "right", "b2"),
                           160, 133, ((65, NATIVE, 18), (82, NATIVE, 36)), combo=(90, 2)),
        "dive": Case(hold(1, 10, "right") + press(41, "up", "right") + press(61, "down", "right", "b5"),
                     166, 138, ((72, NATIVE, 31),)),
        "dive-neutral": Case(press(5, "up") + press(23, "down", "right", "b4"),
                             95, 144, ((32, NATIVE, 31), (48, NATIVE, 32))),
        "dive-back": Case(hold(1, 29, "right") + press(41, "up", "left") + press(61, "down", "right", "b5"),
                          165, 144, ((72, NATIVE, 29),)),
        "shoulder": Case(approach + motion(52, "623", "p"), 155, 136, ((75, SPECIAL, 15),)),
        "shoulder-hp": Case(motion(52, "623", "P"), 165, 133, ((85, SPECIAL, 17),)),
        "shoulder-cancel": Case(close + motion(56, "623", "P") + motion(83, "236", "pP"),
                                300, 103, ((77, SPECIAL, 17), (140, SPECIAL, 24)), 2, (260, 9)),
        "punch": Case(approach + motion(52, "236", "p"), 150, 133, ((80, SPECIAL, 3),)),
        "punch-hp": Case(motion(52, "236", "P"), 160, 131, ((85, SPECIAL, 5),)),
        "release": Case(hold(3, 60, "b2") + motion(53, "236", ""), 165, 131, ((8, NATIVE, 5), (85, SPECIAL, 5))),
        "kicks": Case(close + motion(52, "236", "k"), 165, 131, ((80, SPECIAL, 6), (105, SPECIAL, 9))),
        "kicks-hk": Case(close + motion(52, "236", "K"), 165, 130,
                         ((80, SPECIAL, 8), (110, SPECIAL, 11), (128, SPECIAL, 14))),
        "palm": Case(close + motion(52, "214", "P"), 160, 127, ((82, SPECIAL, 20),)),
        "feint": Case(close + motion(52, "214", "pP"), 130, 144, ((74, SPECIAL, 21),)),
        "shield": Case(ryu + motion(10, "214", "p"), 175, 144, ((36, SPECIAL, 18),)),
        "shield-feint": Case(ryu + motion(10, "214", "pP"), 175, 144, ((36, SPECIAL, 21),)),
        "tenshin": Case(close + motion(52, "63214", "k") + press(124, "b2"),
                        180, 133, ((84, SPECIAL, 29), (128, NATIVE, 5)), marks=(115,)),
        "tenshin-miss": Case(motion(52, "63214", "k"), 155, 144, ((74, SPECIAL, 29), (88, SPECIAL, 30))),
        # A second quarter circle and one button must not spend meter.
        "double-punch": Case(motion(52, "236236", "P"), 180, 133, ((91, SPECIAL, 17),)),
        "double-kick": Case(motion(52, "236236", "K"), 180, 144, ()),
        "double-back": Case(motion(52, "214214", "P"), 180, 144, ()),
        "double-air": Case(jump + motion(39, "214214", "K"), 180, 144, ()),
        "maha-short": Case(close + motion(52, "236", "kK"), 330, 108, ((110, SPECIAL, 31),), 2),
        "maha-guard": Case(partner + hold(60, 200, "p2right"), 280, 143, ((126, SPECIAL, 31),), 2, (151, 0)),
        "maha-miss": Case(motion(67, "236", "kK"), 290, 144, ((126, SPECIAL, 31),), 2),
        "maha-stop": Case(close + motion(67, "236", "kK") + press(125, "p2b2"),
                          300, 133, ((132, 13, 2),), 2, marks=(130, 230)),
        "hiten-guard": Case(twins + hold(47, 200, "p2right"), 270, 144,
                            ((80, SPECIAL, 32), (124, SPECIAL, 33), (150, SPECIAL, 34)), 0, (124, 0)),
        "hiten-miss": Case(press(20, "up", "right") + motion(30, "214", "kK"),
                           190, 144, ((72, SPECIAL, 32), (104, SPECIAL, 34)), 0),
        "hiten-ground": Case(motion(52, "214214", "K"), 180, 144, ((84, NATIVE, 11),)),
        "hiten-ko": Case(twins, 449, 0, ((210, SPECIAL, 35),), 0, marks=(272, 305)),
        "mirror": Case(motion(33, "236", "kK") + motion(33, "214", "kK", "p2"),
                       275, 144, ((96, SPECIAL, 31),), 2, marks=(148,)),
        "right-side": Case(hold(1, 51, "p2left") + motion(67, "214", "pP", "p2"),
                           300, 144, (), marks=(118,)),
        "tag": Case(tag + press(200, "b1", "b4"), 365, 124, ((230, 20, 8), (258, 20, 9)), marks=(150,)),
        "snap": Case(close + press(55, "down") + press(58, "right") + press(61, "b6"),
                     250, 134, ((94, NATIVE, 37),), 2, (115, 1)),
        "snap-first": Case(close + press(55, "down") + press(58, "right") + press(61, "b3"),
                           250, 134, ((94, NATIVE, 37),), 2, (115, 1)),
        "delay-clear": Case(close + motion(52, "236", "kK") + motion(194, "236236", "") +
                            motion(372, "236", "kK"), 660, 99, (), 1, marks=(170, 460)),
        "counter": Case(hold(0, 75, "right") + hold(82, 15, "left") + press(86, "p2b2") +
                        press(95, "down") + press(99, "b3"), 235, 138,
                        ((132, SPECIAL, 36), (156, SPECIAL, 37), (170, SPECIAL, 38)), 2),
        "dhc-in": Case(dhc + motion(168, "236", "pP"), 399, 82, ((210, SPECIAL, 24),), 1),
        "dhc-one-button": Case(dhc + motion(153, "236236", "P"), 399, 99, (), 2),
        "dhc-fixed": Case(dhc + motion(170, "623", "pP"), 401, 99, ((210, SPECIAL, 28),), 1),
        "dhc-out": Case(rush + press(160, "down") + press(163, "right") + press(166, "b4", "b5"),
                        340, 110, ((131, SPECIAL, 24), (222, 24, 2)), 1),
    }
    # Holding the heavier button while pressing the lighter one is a
    # medium. The initial whiff takes place before the rival approaches.
    for key, seq, heavy, light, pose, life in (
            ("shoulder", "623", "b2", "p", 16, 135), ("punch", "236", "b2", "p", 4, 132),
            ("palm", "214", "b2", "p", 19, 128), ("kicks", "236", "b5", "k", 7, 130)):
        buttons = hold(3, 113, heavy) + hold(28, 55, "p2left") + motion(92, seq, light)
        result[f"medium-{key}"] = Case(buttons, 220, life, ((116, SPECIAL, pose),))
    for key, buttons in (("light", ("b4",)), ("medium", ("b4", "b5")), ("heavy", ("b5",))):
        result[f"angle-{key}"] = Case(hold(1, 21, "right") + press(41, "up", "right") +
                                      press(61, "down", "right", *buttons), 155, 138, ((80, NATIVE, 31),))
    result["punch-small"] = Case(approach + motion(52, "236", "p"), 170, 131, ((80, SPECIAL, 3),))
    result["kicks-small"] = Case(close + motion(52, "236", "K"), 180, 128, ((80, SPECIAL, 8),))
    result["throw-small"] = Case(close + press(51, "right", "b2"), 185, 110, ((60, SPECIAL, 2),))
    # Replace the final aerial HP with Hiten while both players are high
    # above the floor. All five earlier hits must still be on the counter.
    # They deal 33 damage. The dive adds 20 here, 71 when it starts the combo.
    result["hiten-chain"] = Case(chain[:-1] + motion(116, "214", "kK"), 494, 91,
                                 ((139, SPECIAL, 32), (248, SPECIAL, 35)), 0, (376, 19), (270,))
    # A ground string first: seven hits for 37, then 16 more from the dive.
    ground = close + press(52, "b1") + hold(58, 22, "down") + press(60, "b4") + press(74, "b2")
    rise = hold(86, 17, "up") + hold(86, 12, "right") + [(104 + i * 12, "b" + key) for i, key in enumerate("1414")]
    result["long-chain"] = Case(ground + rise, 400, 107, combo=(150, 7), poses=())
    result["hiten-long"] = Case(ground + rise + motion(142, "214", "kK"), 520, 91,
                                ((165, SPECIAL, 32), (230, SPECIAL, 35)), 0, (400, 21), (290,))
    result["hiten-short"] = Case(jump + motion(39, "214", "kK"), 409, 73,
                                  ((65, SPECIAL, 32), (155, SPECIAL, 35)), 0, (301, 14))
    for button, life, slot in (("b2", 115, (21, 2)), ("b5", 111, (15, 1))):
        for direction in ("left", "right"):
            result[f"throw-{direction}-{button}"] = Case(close + press(51, direction, button),
                                                         187, life, ((60, *slot),))
        result[f"throw-air-{button}"] = Case(close + press(51, "up", "p2up") + press(65, "right", button),
                                             160, 114, ((80, 15, 2),))
    result["rengeki-chain"] = Case(hold(1, 44, "right") + press(50, "b2") + motion(67, "236", "pP"),
                                   310, 97, (), 2, (246, 10))
    for suffix, life in (("", (103, 111, 108, 75, 73)), ("-small", (97, 106, 99, 63, 61)),
                         ("-big", (112, 119, 117, 90, 89))):
        result["combo" + suffix] = Case(chain, 244, life[0], launch, combo=(140, 6))
        result["rengeki" + suffix] = Case(rush, 300, life[1],
                                           ((120, SPECIAL, 24), (252, SPECIAL, 27)), 2, (240, 8))
        result["maha" + suffix] = Case(partner, 330, life[2], ((120, SPECIAL, 31),), 2, (220, 7), (185,))
        result["you-hou" + suffix] = Case(close + motion(67, "623", "pP"), 300, life[3],
                                         ((144, SPECIAL, 28),), 0, (205, 3))
        result["hiten" + suffix] = Case(twins, 408, life[4], ((80, SPECIAL, 32), (160, SPECIAL, 35)),
                                       0, (310, 14), (180, 256))
    for i, (slot, life, hyper, final) in enumerate(((7, 120, 22, 53), (4, 122, 31, 75), (19, 118, 22, 53))):
        result[f"assist-{i}"] = Case(tag + hold(168, 34, "right") + press(200, "b3"),
                                     390, life, ((240, SPECIAL, slot),), marks=(150,))
        result[f"team-{i}"] = Case(team, 390, final, ((135, SPECIAL, hyper),), 0)
    return result


def team_battle(teams):
    keys, last = picks(VERSUS, teams, 1060, CVS2_GRID)
    for t in range(last, last + 360, 60):
        keys.extend((f"{t}:b4", f"{t}:p2b4"))
    return [MENUS["versus", ULTIMATE], *keys], last + 1400


def lineups(name):
    assist = int(name[-1]) if name.startswith(("assist-", "team-")) else 0
    opponent = 58 if name.endswith("-small") else 52 if name.endswith("-big") else 19
    if name.startswith("shield"):
        opponent = 0
    if name == "chun":
        opponent = 27
    if name in ("counter", "dhc-in", "dhc-one-button", "dhc-fixed", "mirror", "right-side", "delay-clear"):
        left = ((0, 0), (YUN, 0), (KYOSUKE, 2))
        right = ((19, 0), (39, 1), (15, 2))
        slot = 2
        if name.startswith("dhc") or name == "delay-clear":
            left = ((KYOSUKE, 0), (YUN, 0), (0, 0))
        elif name in ("mirror", "right-side"):
            left = ((YUN, 0), (VEGA, 0), (KYOSUKE, 2))
            right = ((YUN, 0), (KYOSUKE, 1), (VEGA, 2))
            slot, opponent = 0, YUN
        keys, start = team_battle((left, right))
        return keys, start, slot, opponent, assist
    keys, start = versus(opponent=opponent, assist_type=assist, fighter=YUN)
    return keys, start, 0, opponent, assist


def check_portraits(folder, frame):
    # Sample both top hexagons before the VS flash. The cap should fill
    # the upper centre, with clear gold streaks beyond the end of the brim.
    pixels, width, height = bitmap(folder, frame)
    for cx, cy, facing in ((215, 105, 1), (493, 94, -1)):
        def red(dx, dy):
            y = cy + dy
            row = height - 1 - y if height > 0 else y
            return (pixels[row * width + cx + facing * dx] >> 16) & 255

        cap = sum(red(x, y) < 192 for y in range(-58, -43) for x in range(-32, 24))
        edge = sum(red(x, y) < 210 for y in range(-43, -12) for x in range(49, 84 + y // 2))
        if cap < 600 or edge > 12:
            raise AssertionError(f"Yun versus framing at {cx}, {cy} has {cap} cap and {edge} edge pixels")


def check_battle(game, root, symbols, settings, name, case):
    def check(actual, wanted, label):
        if actual != wanted:
            raise AssertionError(f"{name} {label}: {actual!r}, expected {wanted!r}")

    keys, start, slot, opponent, assist = lineups(name)
    keys.extend(f"{start + t}:{key}" for t, key in case.inputs)
    marks = {0, case.end, *case.marks, *(t for t, _, _ in case.poses)}
    if case.combo:
        marks.add(case.combo[0])
    address, size = symbols["pl_work"]
    stride = size // 6
    meter = 5 if name == "dhc-fixed" else 3
    changes = [f"{symbols['vs_sys_work'][0] + METER:x}:2:{meter * 257}@{start - 30}"]
    if name in ("skate", "brothers"):
        changes += [f"{symbols['Krnd0'][0]:x}:1:4@{start - 888}",
                    f"{symbols['Krnd1'][0]:x}:1:{1 if name == 'skate' else 2}@{start - 888}"]
    if name == "hiten-ko":
        changes.append(f"{address + stride + HEALTH:x}:2:9@{start - 2}")
    folder = root / name
    options = dict(settings, MVC2_UNLOCK="1", MVC2_POKE=",".join(changes))
    if name == "mirror":
        options["MVC2_SHOT"] = str(start - 1072)
    run(game, folder, None, None, keys, start + case.end + 3, [start + t for t in sorted(marks)], 240, True,
        options)
    works = {t: read_works(folder, start + t, symbols) for t in marks}

    def vs(t):
        return read_region(folder, start + t, symbols["vs_sys_work"])

    def actors(t, routine="yn_actor_move"):
        return list(objects(folder, start + t, symbols, routine))

    hero = works[0][slot]
    last = works[case.end]
    check((hero[ID], hero[LOAD_ID], hero[ASSIST], works[0][1][ID]), (YUN, YUN, assist, opponent), "draft")
    for t, group, pose in case.poses:
        w = works[t][slot]
        check((w[GROUP], w[SLOT]), (group, pose), f"pose at {t}")
    check(number(last[1], HEALTH), case.life, "opponent life")
    check(vs(case.end)[METER], case.bars, "P1 meter")
    if case.combo:
        tick, hits = case.combo
        check(number(works[tick][slot], COMBO), hits, f"hits at {tick}")
    check(len(actors(case.end)), 0, "unreleased Yang")
    if name in ("skate", "brothers"):
        for tick, count in zip(case.marks, (1, 0)):
            pictures = actors(tick, "yn_effect_move")
            check(len(pictures), count, f"intro objects at {tick}")
            for picture in pictures:
                check_square_sprite(picture, f"Yun {name} entrance")
    elif name == "taunt":
        check(number(vs(6), METER - 2) - number(vs(1), METER - 2), 21, "opposing gauge")
    elif name.startswith("angle-"):
        dx = struct.unpack_from("<f", works[80][0], 0x34)[0]
        check(round(dx), {"angle-light": 150, "angle-medium": 167, "angle-heavy": 183}[name], "dive travel")
    elif name == "tenshin":
        p, q = works[115][:2]
        check(struct.unpack_from("<f", p, 0x34)[0] > struct.unpack_from("<f", q, 0x34)[0], True, "side swap")
        check(number(q, HEALTH), 144, "throw dealt damage before the follow-up")
    elif name in ("shield", "shield-feint", "maha-stop", "right-side"):
        check(number(last[0], HEALTH), {"shield": 144, "shield-feint": 129, "maha-stop": 130,
                                        "right-side": 109}[name], "P1 life")
        if name == "maha-stop":
            check((len(actors(130)), len(actors(230))), (1, 0), "interrupt cleanup")
            check([w[ACTION] for w in last[:2]], [0, 0], "interrupt recovery")
        if name == "right-side":
            check((works[118][1][GROUP], works[118][1][SLOT], vs(case.end)[METER + 1]), (21, 24, 2), "P2")
    elif name == "mirror":
        check_portraits(folder, start - 1072)
        check(len(actors(148)), 2, "independent Yang objects")
        check({o[1] for o in actors(148)}, {YUN}, "Yang player data")
        for actor in actors(148):
            check_square_sprite(actor, "Yang")
        check(vs(case.end)[METER + 1], 2, "P2 meter")
        check([w[ACTION] for w in last[:2]], [0, 0], "mirror recovery")
    elif name == "hiten-ko":
        check(number(works[272][1], HEALTH), 1, "KO before the final hit")
    elif name.startswith(("maha", "hiten")) and case.marks:
        for t in case.marks:
            check(len(actors(t)), 1, f"missing Yang at {t}")
            if name.startswith("hiten"):
                check(works[t][slot][POWER], 18 if name in ("hiten-chain", "hiten-long") else 0, f"rate at {t}")
        check(last[slot][POWER], 0, "rate left behind")
    elif name == "tag" or name.startswith("assist-"):
        check((works[150][0][ORDER], last[0][ORDER]), (1, int(name != "tag")), "team order")
    elif name in ("snap", "snap-first"):
        requested = 1 if name == "snap-first" else 2
        check([i for i, w in enumerate(last[1::2]) if w[ACTIVE] and not w[ORDER]], [requested], "forced switch")
    elif name == "delay-clear":
        for t in (170, 460, case.end):
            check((works[t][slot][ACTIVE], works[t][slot][ORDER]), (0, 1), "unrequested DHC")
    elif name == "dhc-out":
        check((works[222][2][TEAM_TYPE], last[0][ACTIVE], last[0][ORDER], last[2][ORDER]),
              (6, 0, 2, 0), "DHC rotation")
    elif name == "dhc-one-button":
        check((last[slot][ACTIVE], last[slot][ORDER]), (0, 1), "spurious DHC")
    elif name == "counter" or name.startswith("dhc-"):
        check(last[slot][ORDER], 0, "team order")
        check(works[case.poses[0][0]][slot][TEAM_TYPE], 3 if name == "counter" else 6, "incoming action")
    if name != "hiten-ko" and last[slot][ACTIVE]:
        check((last[slot][GROUP], last[slot][ACTION]), (0, 0), "return to neutral")


def check_board(game, root, symbols, settings):
    positions = {KYOSUKE: (-114, 83.5, 140.5), YUN: (-114, -83.5, 140.5), VEGA: (-47, -114, 156)}
    for name, rule, unlock in (("original", 0, "1"), ("locked", ULTIMATE, "0"), ("all", ULTIMATE, "1")):
        folder = root / name
        run(game, folder, None, None, [MENUS["versus", rule]], 1062, [1060], 150, True,
            dict(settings, MVC2_UNLOCK=unlock))
        for routine in ("ef05_main", "sel_cell_main"):
            tiles = list(objects(folder, 1060, symbols, routine))
            for fighter, position in positions.items():
                found = [o for o in tiles if o[0x21] == fighter]
                if len(found) != int(name == "all"):
                    raise AssertionError(f"wrong {routine} count for fighter {fighter} in {name}")
                if found and routine == "ef05_main" and struct.unpack_from("<fff", found[0], 0x34) != position:
                    raise AssertionError(f"wrong globe position for fighter {fighter}")


def check_reset(game, root, symbols, settings):
    teams = (((YUN, 0), (KYOSUKE, 1), (VEGA, 2)), ((YUN, 2), (VEGA, 1), (KYOSUKE, 0)))
    inputs, last = picks(TRAINING, teams, 1060, CVS2_GRID)
    menu = last + 1510
    events = [TRAINING_MENUS["ultimate"], *inputs, *(f"{last + 60 * j}:b4" for j in range(6)),
              *(f"{t}:{key}" for t, key in motion(menu - 95, "236", "kK")),
              f"{menu}:start", *menu_keys(menu + 50, "down", "down", "down", "b4")]
    changes = f"{symbols['vs_sys_work'][0] + METER:x}:1:3@{menu - 120}"
    folder = root / "reset"
    marks = (menu - 130, menu - 5, menu + 1000)
    run(game, folder, None, None, events, marks[-1] + 3, marks, 240, True,
        dict(settings, MVC2_UNLOCK="1", MVC2_STAGE="11", MVC2_POKE=changes))
    for tick, count in zip(marks, (0, 1, 0)):
        fighters = read_works(folder, tick, symbols)
        if [w[ID] for w in fighters] != [YUN, YUN, KYOSUKE, VEGA, VEGA, KYOSUKE] or not all(
                w[ACTIVE] for w in fighters[:2]):
            raise AssertionError(f"wrong Training lineup at {tick}")
        if len(list(objects(folder, tick, symbols, "yn_actor_move"))) != count:
            raise AssertionError(f"wrong number of Yang actors at {tick}")
        if tick == marks[-1] and any(w[ACTION] for w in fighters[:2]):
            raise AssertionError("Yun did not return to neutral after Training reset")


# One snapshot inside the final hit window for every opponent. Exact damage
# depends on defense. The regular cases above also check individual health.
SWEEP = {"combo": (142, 6), "throw-right-b2": (78, 2), "rengeki": (238, 8),
         "maha": (222, 7), "you-hou": (206, 3), "hiten": (310, 14), "hiten-chain": (376, 19)}


def check_matchup(game, root, symbols, settings, name, case, rival):
    tick, hits = SWEEP[name]
    # Use two other reserves when the point fighter is in the normal pair.
    if rival in (39, 15):
        teams = (((YUN, 0), (19, 0), (0, 0)), ((rival, 0), (52, 1), (27, 2)))
        keys, start = team_battle(teams)
    else:
        keys, start = versus(opponent=rival, fighter=YUN)
    keys.extend(f"{start + t}:{k}" for t, k in case.inputs)
    hit, end = start + tick, start + max(422, case.end)
    meter = f"{symbols['vs_sys_work'][0] + METER:x}:2:771@{start - 30}"
    folder = root / "match"
    run(game, folder, None, None, keys, end + 3, (hit, end), 240, True,
        dict(settings, MVC2_UNLOCK="1", MVC2_POKE=meter))
    contact = read_works(folder, hit, symbols)
    p1, p2 = read_works(folder, end, symbols)[:2]
    if (p1[ID], p2[ID]) != (YUN, rival) or not all(p[ACTIVE] for p in (p1, p2)):
        raise AssertionError("unexpected point fighters")
    if number(contact[0], COMBO) != hits or not 0 < number(p2, HEALTH) < 144:
        raise AssertionError(f"expected {hits} hits at {hit}, got {number(contact[0], COMBO)}")
    if read_region(folder, end, symbols["vs_sys_work"])[METER] != case.bars:
        raise AssertionError("wrong final meter")
    # routine_1 and the action both return to zero in neutral.
    if any(p[ACTION] or p[5] for p in (p1, p2)) or any(objects(folder, end, symbols, "yn_actor_move")):
        raise AssertionError("either fighter or Yang did not recover")


def main():
    tests = cases()
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("data", type=Path)
    parser.add_argument("--case", action="append", choices=["board", "reset", *tests])
    parser.add_argument("--jobs", type=int, choices=range(1, 5), default=2)
    parser.add_argument("--sweep", nargs="?", const="all", metavar="ID",
                        help="test seven routes against all available rivals, or one decimal fighter ID")
    args = parser.parse_args()
    opponents = [None]
    selected = args.case or ["board", "reset", *tests]
    if args.sweep is not None:
        roster = sorted(i for row in CVS2_GRID for i in row if i >= 0)
        if args.sweep != "all" and args.sweep not in {str(i) for i in roster}:
            parser.error("--sweep expects a playable fighter ID or no argument")
        opponents = roster if args.sweep == "all" else [int(args.sweep)]
        selected = args.case or list(SWEEP)
        if not set(selected) <= SWEEP.keys():
            parser.error("--sweep supports only " + ", ".join(SWEEP))
    game, data = args.game.resolve(), args.data.resolve()
    if not all((data / "fighters" / f"cvs2_PL{n}_TBL.BIN").is_file() for n in ("08", "24", "25", "2C")):
        parser.error("prepare all four fighters with Disc Setup first")
    symbols = game_symbols(game / "umvc2", "Global_work", "vs_sys_work", "ef05_main", "sel_cell_main",
                           "yn_actor_move", "yn_effect_move", "Krnd0", "Krnd1")
    settings = dict(MVC2_DATA=str(data), RECOMPLAUNCHER_DATA="", MVC2_STAGE="102", MVC2_STATE_RAM="0c000000-0c000010")

    def exercise(name, opponent):
        label = name if opponent is None else f"{name} vs {opponent}"
        with tempfile.TemporaryDirectory(prefix=f"yun-{name}-") as temp:
            if opponent is not None:
                check_matchup(game, Path(temp), symbols, settings, name, tests[name], opponent)
            elif name == "board":
                check_board(game, Path(temp), symbols, settings)
            elif name == "reset":
                check_reset(game, Path(temp), symbols, settings)
            else:
                check_battle(game, Path(temp), symbols, settings, name, tests[name])
        print(f"{label} passed", flush=True)

    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        tasks = {(name, rival): pool.submit(exercise, name, rival)
                 for name in dict.fromkeys(selected) for rival in opponents}
        failures = [f"{key}: {task.exception()}" for key, task in tasks.items() if task.exception()]
    if failures:
        raise SystemExit("\n".join(failures))
    print(f"{len(tasks)} Yun scenarios passed")


if __name__ == "__main__":
    main()
