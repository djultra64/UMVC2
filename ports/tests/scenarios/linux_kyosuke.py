"""Check the extra fighter in an unstripped Linux build with the user's extracted data.

    python3 -B ports/tests/scenarios/linux_kyosuke.py GAME DATA

GAME contains umvc2 and libSDL3.so.0. DATA needs the USA game and the Japanese
CvS2 fighter files. All controller inputs, saves and state dumps stay in a temporary
directory. No character override is used to pick Kyosuke.
"""

import argparse
from pathlib import Path
import struct
import tempfile

from linux_selection import MENUS, ULTIMATE, game_symbols, run
from linux_ultimate import CVS2_GRID, STEP, choose, read_region, read_works, route


def versus(mixed=False, opponent=19, assist_type=0, *, fighter=59):
    path = route(19, fighter, grid=CVS2_GRID)
    events = [f"{1060 + i * STEP}:{key}" for i, key in enumerate(path)]
    pick = 1060 + len(path) * STEP
    events.append(f"{pick}:b1")
    board = pick + 45
    events.extend(f"{board + i * 20}:down" for i in range(assist_type))
    events.append(f"{board + 45}:b1")
    if mixed:
        # Ryu and Ruby Heart are teammates, selected through their own cells.
        events.extend(("1350:up", "1366:left", "1382:b1", "1472:b1", "1592:b1", "1682:b1"))
    else:
        events.extend(("1350:b1", "1395:down", "1440:b1", "1560:b1", "1605:down", "1625:down", "1650:b1"))
    other, last = choose(((opponent, 0), (39, 0), (15, 0)), 1, 1060, CVS2_GRID)
    events.extend(f"{t}:p2{key}" for t, key in other)
    for t in range(last, last + 360, 60):
        events.extend((f"{t}:b4", f"{t}:p2b4"))
    return [MENUS["versus", ULTIMATE], *events], last + 1400


def opponent_for(name):
    if name == "combo-small":
        return 58
    return TAGS[name][0] if name in TAGS else 19


def action(name):
    if name in ASSISTS:
        # Tag out, then call Kyosuke back as the first reserve.
        events = ["5:b1", "5:b4", "200:b3"]
        if name == "assist-upper-guard":
            # Approach first so walking backwards cannot take the defender out of range.
            events.extend(f"{t}:right" for t in range(180, 195, 5))
            events.extend(f"{t}:p2right" for t in range(204, 277, 5))
        return events
    if name in UPPERS:
        events = [] if name == "upper-miss" else [f"{t}:right" for t in range(0, 43, 5)]
        events += ["55:right", "60:down", "65:down", "65:right", f"68:b{1 if UPPERS[name] == 0 else 2}"]
        if name.endswith("-guard"):
            events.extend(f"{t}:p2right" for t in range(44, 125, 5))
        if name == "upper-lp-guard":
            events.extend(f"{t}:p2down" for t in range(44, 125, 5))
        if name in ("upper-follow", "upper-hp-guard", "upper-miss"):
            events += ["79:down", "84:down", "84:right", "89:right", "91:b5"]
        return events
    if name in CHAINS:
        # Launch directly, after standing LK, or from a crouching chain.
        events = [f"{t}:right" for t in range(0, 46, 5)]
        if name == "combo-hp":
            events += ["53:down", "53:b2"]
            jump, first = 61, 79
        elif name == "combo-hk":
            events += ["48:b4", "59:down", "59:b2"]
            jump, first = 67, 80
        else:
            events += ["48:down", "48:b4", "53:down", "58:down", "59:b2"]
            jump, first = 67, 80
        events.extend(f"{t}:up" for t in range(jump, jump + 17, 5))
        events.extend(f"{first + i * 12}:b{key}" for i, key in enumerate("1414"))
        if name in ("combo-kick", "combo-double"):
            events += ["118:down", "123:down", "123:right", "128:right", "130:b5"]
            if name == "combo-double":
                events.append("130:b4")
        else:
            events.append(f"{first + 48}:b{5 if name == 'combo-hk' else 2}")
        return events
    if name in TAGS:
        events = ["5:b1", "5:b4", "200:b1", "200:b4"]
        if name == "tag-guard":
            return events + [f"{t}:p2right" for t in range(215, 255, 5)]
        # Try to attack while airborne. A recoverable launch lets the rival hit back.
        return events + [f"{t}:p2b1" for t in range(244, 285, 10)]
    if name in ("dash", "backdash"):
        direction = "left" if name == "backdash" else "right"
        return [f"2:{direction}", f"10:{direction}"]
    if name in CLOSE:
        return [*(f"{t}:right" for t in range(0, 46, 5)), *CLOSE[name]]
    if name == "jump":
        return ["0:up"]
    if name == "guard":
        return [*(f"{t}:p2left" for t in range(0, 43, 5)), "46:p2b2",
                *(f"{t}:left" for t in range(47, 74, 5))]
    if name.startswith("breaker"):
        # Cancel a connected normal into the heavy hop. Its hit flag must not fire the bolt.
        events = [f"{t}:right" for t in range(0, 45, 5)]
        if name == "breaker-miss":
            # The launcher hits, but the heavy hop passes below the airborne opponent.
            return events + ["48:b2", "48:down", "53:down", "53:left", "58:left", "60:b2"]
        if name == "breaker":
            events.append("48:b1")
        if name == "breaker-block":
            events.extend(f"{t}:p2right" for t in range(36, 128, 5))
        return events + ["52:down", "57:down", "57:left", "62:left", "64:b2"]
    if name == "symphony":
        return [*(f"{t}:right" for t in range(0, 43, 5)), "43:right", "48:right", "48:down",
                "53:down", "58:down", "58:left", "63:left", "65:b4", "65:b5"]
    air = name.startswith("air")
    events = [f"{t}:right" for t in range(0, 31 if air else 43, 5)]
    if air:
        events.append("51:up")
    t = {"kick": 63, "air-kick": 67, "double": 63, "air-double": 73}[name]
    events.extend((f"{t}:down", f"{t+5}:down", f"{t+5}:right", f"{t+10}:right", f"{t+12}:b4"))
    if name.endswith("double"):
        events.append(f"{t+12}:b5")
    return events


def number(work, offset):
    return struct.unpack_from("<H", work, offset)[0]


def check_square_sprite(work, label):
    """A copied sprite bank keeps its pixel aspect through camera zoom."""
    sx, sy = struct.unpack_from("<ff", work, 0x50)
    x, y = struct.unpack_from("<ff", work, 0xEC)
    if not (x > 0 and y > 0 and sx > 0 and sy > 0 and abs(x / sx - y / sy) < 0.0001):
        raise AssertionError(f"{label} draws at {x} × {y} for scale {sx} × {sy}")


def objects(folder, frame, symbols, routine):
    raw = read_region(folder, frame, symbols["Global_work"])
    size = 0x1D0
    for start in range(0, len(raw), size):
        obj = raw[start:start + size]
        if obj[0x12C] and struct.unpack_from("<I", obj, 0x10)[0] == symbols[routine][0]:
            yield obj


def check_cell(folder, symbols, present, gold):
    tiles = [obj for obj in objects(folder, 1060, symbols, "ef05_main") if obj[0x21] == 59]
    borders = [obj for obj in objects(folder, 1060, symbols, "sel_cell_main") if obj[0x21] == 59]
    if len(tiles) != int(present) or len(borders) != int(gold):
        raise AssertionError(f"{folder.name} has {len(tiles)} extra tiles and {len(borders)} gold borders")
    if present and struct.unpack_from("<fff", tiles[0], 0x34) != (-114.0, 83.5, 140.5):
        raise AssertionError("Kyosuke's tile must sit in front of the luminous globe")


def check_tag(works, name, tick, taken, check):
    hero, rival, partner = works[:3]
    _, first_life, final_life = TAGS[name]
    life = number(rival, 0x420)
    check(partner[1] == partner[0x52C] == 0 and partner[0x554:0x558] != bytes(4),
          "Ryu lost his identity or program")
    if tick in (56, 86, 253, 283):
        # Sample both tags on the rise and fall. No air recovery until the ground.
        pose = 28 if tick in (56, 253) else 29
        check(rival[0x1D0] == 32 and rival[0x233] == 10 and rival[0x234] == 1,
              "tag failed to keep the rival in the airborne knock-away reaction")
        check(rival[0x158:0x15A] == bytes((pose, 13)) and struct.unpack_from("<f", rival, 0x38)[0] > 300,
              "missing tag flight or turnover")
        check(taken == 1, "tag must register exactly one hit")
    elif tick == 100:
        check(partner[0x12C] and not hero[0x12C], "Ryu failed to enter")
        check(life == first_life, "wrong damage from first tag")
    elif tick == 225:
        check(hero[0x158:0x15A] == bytes((8, 20)), "missing Kyosuke's tag attack")
    elif tick == 235:
        check(rival[0x1D0] == 18 and taken == 0 and life == first_life,
              "blocked tag launched the rival or did chip damage")
    elif tick == 265:
        check(hero[0x1D0] == 28 and hero[0x158:0x15A] == bytes((9, 20)),
              "tag recovered as quickly as an ordinary jump")
        check(rival[0x1D0] == 0, "guarding rival cannot punish the landing")
    elif tick == 278:
        check(hero[0x1D0] == 0, "tag landing held too long")
    elif tick == 300:
        check(rival[0x158:0x15A] == bytes((26, 13)) and rival[0x1F9] == 3, "missing knockdown")
    else:
        check(hero[0x12C] and not partner[0x12C] and rival[0x1D0] == 0, "failed to reset after tag")
        check(life == final_life, "wrong return tag damage")


def check_upper(hero, rival, shots, name, tick, marks, check):
    strength = UPPERS[name]
    before = 134 if name in ASSISTS else 144  # the initial tag already hit
    guarded = name.endswith("-guard")
    missed = name == "upper-miss"
    life = number(rival, 0x420)
    if tick == marks[0]:
        check(life == before, "damage before the column became active")
        if name not in ASSISTS:
            check(len(shots) == 1 and shots[0][0x14A] & 0x80 and shots[0][0x14F] == 0,
                  "expected the guard cue before the first active frame")
        return
    if tick == marks[1]:
        columns = [s for s in shots if s[0x20] == 1]
        check(len(columns) == 1 and columns[0][0x158] == 6 + strength, "wrong Lightning Upper column")
        shot = columns[0]
        check_square_sprite(shot, "Lightning Upper")
        check(shot[0x1A1] == shot[0x14F] != 0, "column used the standing jab's attack row")
        if not missed:
            check(rival[0x1D0] == (18 if guarded else 32), "wrong guard or hit reaction")
        check(number(rival, 0x26C) == int(not guarded and not missed), "unexpected Lightning Upper combo count")
    if tick == 107 and name in ("upper-follow", "upper-hp-guard", "upper-miss"):
        followed = name == "upper-follow"
        check((hero[0x158:0x15A] == bytes((43, 21))) == followed, "wrong Genei Kick follow-up")
        check(number(rival, 0x26C) == (3 if followed else 0), "wrong follow-up combo count")
    damage = 0 if missed else 1 if guarded else 8
    if name == "upper-follow" and tick >= 107:
        damage = 16
    check(life == before - damage, f"unexpected life after Lightning Upper: {life}")


def check_assist(hero, name, tick, check):
    kind, attack, end = ASSISTS[name]
    anim = tuple(hero[0x158:0x15A])
    sprite = number(hero, 0x144)
    check(hero[0x4C9] == kind, "wrong assist type")
    if tick == 210:
        check(anim == (1, 1) and hero[0x12C], "missing assist entry")
    elif tick == 234:
        check(anim == (attack, 21), "missing selected assist move")
    elif tick == end + 35:
        check(anim == (2, 24) and hero[0x12C], "late or missing assist exit")
    elif tick == 360:
        check(not hero[0] and not hero[0x12C], "reserve stayed on screen")
    else:
        poses = {0: 283, 18: 291, 30: 183}
        check(anim == (4, 24) and sprite == poses[tick - end], f"wrong assist gesture {sprite}")
        check(hero[0x19D] and not hero[0x1A1], "gesture should be vulnerable and unable to attack")


def check_chain(hero, rival, name, tick, combo, taken, check):
    starter = int(name != "combo-hp")
    steps = {54: (3 if name == "combo-hk" else 9, 1), 67: (8, 1 + starter),
             87: (12, 2 + starter), 99: (15, 3 + starter), 111: (13, 4 + starter), 124: (16, 5 + starter)}
    if tick in steps:
        attack, count = steps[tick]
        check(hero[0x1A1] == attack, f"expected attack {attack}, got {hero[0x1A1]}")
        if tick >= 87:
            check(hero[0x1F9] == rival[0x1F9] == 2, "air chain touched down early")
            check(hero[0x1D7] == 1, "super jump missed its first-hit slowdown")
    elif name == "combo-double":
        count = 7 if tick == 180 else 18
        check(hero[0x1E9] == 6 and rival[0x233] == (19 if tick == 180 else 1), "missing Double Genei")
    elif name == "combo-kick":
        count = 7 if tick == 139 else 8
        check(hero[0x1E9] == 3 and rival[0x233] == (19 if tick == 139 else 2), "missing air Genei")
        if tick == 146:
            check(rival[0x234:0x236] == bytes((1, 0)), "missing knockdown or unwanted camera cut")
    else:
        count = 6 + starter
        check(hero[0x1A1] == (17 if name == "combo-hk" else 14) and rival[0x233] == 2,
              "missing air finisher")
    check(combo == taken == count, f"expected chain of {count}, got {combo}/{taken}")


def check_fight(folder, symbols, name, start, marks):
    def check(condition, message):
        if not condition:
            raise AssertionError(f"{name} at {frame} {message}")

    for tick in marks:
        frame = start + tick
        works = read_works(folder, frame, symbols)
        hero, rival = works[:2]
        sprite = number(hero, 0x144)
        check(hero[1] == hero[0x52C] == 59 and rival[1] == opponent_for(name),
              f"unexpected point fighters {hero[1]} (load {hero[0x52C]}) and {rival[1]}")
        check(hero[0x554:0x558] == bytes(4), "extra fighter loaded a disc program")
        shots = list(objects(folder, frame, symbols, "shot_main"))
        if name in UPPERS:
            check_upper(hero, rival, shots, name, tick, marks, check)
        if name in ASSISTS:
            check_assist(hero, name, tick, check)
            continue
        if tick < 0:
            check(sprite == INTRO[frame], f"unexpected intro pose {sprite}")
            continue
        effects = {(o[0x20], o[0x158]) for o in objects(folder, frame, symbols, "ef_main")}
        combo, taken = number(hero, 0x260), number(rival, 0x26C)
        if name in ("double", "air-double", "symphony") and tick == marks[0]:
            meter = read_region(folder, frame, symbols["vs_sys_work"])[0x5A]
            expected = 0 if name == "symphony" else 2
            check(meter == expected, f"expected {expected} bars after the flash, got {meter}")
        if tick == marks[-1]:
            check(hero[0x1D0] == 0 and hero[0x159] == 0 and 183 <= sprite <= 197, "missing idle")
            check(not shots and not effects, "partner, shot or trail still present")
        if name in TAGS:
            check_tag(works, name, tick, taken, check)
        elif name == "jump":
            if tick == 41:
                check(hero[0x1D0] == 4, "missing landing")
            else:
                check(sprite == IDLE[tick] and 1 <= hero[0x142] <= 8, f"unexpected idle pose {sprite}")
        elif name == "guard":
            if tick == 58:
                check(hero[0x1D0] == 18, "expected a guarded attack")
        elif tick == marks[-1]:
            check(rival[0x1D0] == 0, "rival still trapped")
        elif name in CHAINS:
            check_chain(hero, rival, name, tick, combo, taken, check)
        elif name in ("dash", "backdash"):
            back = int(name == "backdash")
            phase = 0 if tick == 11 else 2
            check(hero[0x158:0x15A] == bytes((phase + back, 2)), "wrong dash phase")
            x = struct.unpack_from("<f", hero, 0x34)[0]
            check(x < -250 if back else x > -150, "dash moved in the wrong direction")
        elif name in THROWS:
            variant, life = THROWS[name]
            check(hero[0x158:0x15A] == bytes((variant, 15)) and rival[0x1D0] == 31, "missing grip")
            check(combo == taken == 1, "throw must register once")
            check(number(rival, 0x420) == (144 if tick == marks[0] else life), "wrong throw damage timing")
        elif name == "launcher":
            check(hero[0x158:0x15A] == bytes((2, 9)) and combo == taken == 1, "missing crouching launcher")
            if tick == 82:
                check(390 < struct.unpack_from("<f", rival, 0x38)[0] < 430, "wrong launch height")
                check(abs(struct.unpack_from("<f", rival, 0x34)[0] -
                          struct.unpack_from("<f", hero, 0x34)[0]) < 100, "launcher pushed the rival away")
        elif name.startswith("breaker"):
            check(hero[0x158:0x15A] == bytes((14, 21)), "missing heavy Shadow Breaker")
            confirmed = name == "breaker" and tick >= 89
            check(((2, 25) in effects) == confirmed, "mistimed ground bolt")
            if confirmed:
                check(number(rival, 0x420) == 126 and rival[0x233] == 1, "missing impact")
            elif name == "breaker-miss":
                check(number(rival, 0x420) == 131 and not hero[0x19E], "hop should miss after launcher")
            elif tick == 93 and name == "breaker-block":
                check(hero[0x19E] & 1, "expected a guard")
        elif name.endswith("kick"):
            if tick == 94:
                check(combo == taken == 2 and (1, 20) in effects, "missing kick or trail")
            else:
                check(combo == taken == 1 and rival[0x233] == 19, "first kick failed to stagger")
        elif name.endswith("double"):
            if tick in (135, 139):
                check((1, 31) in effects, "missing first trail")
            elif tick == 153:
                check(combo == taken == 3 and rival[0x233] == 19, "gap in the juggle")
                check(not effects, "first trail held too long")
            elif tick == 169:
                check((1, 36) in effects, "missing rising trail")
            else:
                check(combo == taken == 12 and rival[0x233] == 1, "missing final launch")
        elif name == "symphony":
            screen = read_region(folder, frame, symbols["scr_work"])
            if tick < 380:
                check(screen[1:3] == bytes((1, 7)), "throw camera lost the group")
                check(all(o[0x114] == 0 for o in shots), "additive partner")
                expected = {200: 5, 305: 10, 374: 13}[tick]
                check(combo == taken == expected, f"expected {expected} contacts, got {combo}/{taken}")
                check(((2, 25) in effects) == (tick == 374), "bolt must accompany only the finishing strike")
                check({o[0x20] for o in shots} == ({3} if tick == 200 else {3, 4}), "missing partner")
                if tick == 374:
                    check(sprite == 722 and {number(o, 0x144) for o in shots} == {644, 679},
                          "three attacks did not finish together")
            else:
                check(screen[1:3] == bytes(2) and number(rival, 0x420) < 100, "throw failed to release")


# At turbo speed 120 simulation ticks occupy 96 displayed frames.
INTRO = {2210: 303, 2284: 304, 2288: 305, 2292: 306, 2296: 230, 2301: 231, 2305: 183}
IDLE = {46 + round(i * 96 / 15): 183 + i % 15 for i in range(16)}
CLOSE = {
    "throw-p": ("46:right", "46:b2"),
    "throw-k": ("46:right", "46:b5"),
    "throw-air": ("48:up", "48:p2up", "61:right", "61:b5"),
    "launcher": ("53:down", "53:right", "53:b2"),
}
THROWS = {"throw-p": (0, 110), "throw-k": (1, 111), "throw-air": (2, 112)}
# Opponent and remaining life after each tag. Servbot takes more damage than Ruby Heart.
TAGS = {"tag": (19, 134, 124), "tag-small": (58, 133, 122), "tag-guard": (19, 134, 134)}
# Board choice, attack animation and first displayed frame of the exit gesture.
ASSISTS = {"assist-upper": (0, 25, 268), "assist-upper-guard": (0, 25, 268),
           "assist-cutter": (1, 4, 278), "assist-genei": (2, 19, 278)}
# Lightning Upper uses the middle strength when called as an assist.
UPPERS = {"upper-lp": 0, "upper-lp-guard": 0, "assist-upper": 1, "assist-upper-guard": 1,
          "upper-hp": 2, "upper-hp-guard": 2, "upper-follow": 2, "upper-miss": 2}
AIR_BUTTONS = (67, 87, 99, 111, 124)
CHAINS = {
    "combo-hp": (*AIR_BUTTONS, 139, 270),
    "combo-hk": (54, *AIR_BUTTONS, 139, 270),
    "combo-small": (54, *AIR_BUTTONS, 139, 270),
    "combo-kick": (54, *AIR_BUTTONS, 139, 146, 285),
    "combo-double": (54, *AIR_BUTTONS, 180, 280, 390),
}
MOVES = {
    **CHAINS,
    **{name: (76, 80, 107, 216) for name in UPPERS if name not in ASSISTS},
    **{name: (210, 234, end, end + 18, end + 30, end + 35, 360)
       for name, (_, _, end) in ASSISTS.items()},
    "tag": (56, 86, 100, 225, 253, 283, 300, 340),
    "tag-small": (100, 225, 253, 283, 340),
    "tag-guard": (100, 225, 235, 265, 278, 340),
    "dash": (11, 24, 40),
    "backdash": (11, 25, 40),
    "throw-p": (50, 90, 170),
    "throw-k": (50, 72, 170),
    "throw-air": (65, 75, 190),
    "launcher": (58, 82, 220),
    "breaker": (69, 83, 92, 95, 220),
    "breaker-block": (69, 83, 93, 220),
    "breaker-miss": (64, 69, 83, 87, 90, 220),
    "jump": (41, *IDLE),
    "guard": (58, 106),
    "kick": (85, 94, 170),
    "air-kick": (87, 94, 170),
    "double": (135, 153, 169, 212, 270),
    "air-double": (139, 153, 169, 235, 310),
    "symphony": (200, 305, 374, 389, 480),
}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("data", type=Path)
    args = parser.parse_args()
    game, data = args.game.resolve(), args.data.resolve()
    if not (data / "fighters" / "cvs2_PL25_TBL.BIN").is_file():
        parser.error("extract the CvS2 fighter files into the managed data directory first")
    symbols = game_symbols(game / "umvc2", "Global_work", "vs_sys_work", "scr_work",
                           "ef05_main", "sel_cell_main", "shot_main", "ef_main")
    settings = dict(MVC2_DATA=str(data), RECOMPLAUNCHER_DATA="", MVC2_STAGE="102", MVC2_STATE_RAM="0c000000-0c000010")
    with tempfile.TemporaryDirectory(prefix="kyosuke-") as temp:
        for name, rules, unlocked in (("original", 0, "1"), ("locked", ULTIMATE, "0"),
                                      ("partial", ULTIMATE, "0"), ("gold", ULTIMATE, "1")):
            folder = Path(temp) / name
            options = dict(settings, MVC2_UNLOCK=unlocked)
            if name == "partial":
                # Only Ryu owns his extra colours. His unlock must not affect an added tile.
                options["MVC2_KEEP"] = f"{symbols['SystemWork'][0] + 56:x}:4:1@570"
            run(game, folder, None, None, [MENUS["versus", rules]], 1062, [1060], 120, True, options)
            check_cell(folder, symbols, name == "gold", name == "gold")
        print("Original and Ultimate selection passed", flush=True)
        for name, marks in MOVES.items():
            with tempfile.TemporaryDirectory(dir=temp, prefix=name) as case:
                folder = Path(case) / "game"
                keys, start = versus(mixed=name in TAGS, opponent=opponent_for(name),
                                     assist_type=ASSISTS[name][0] if name in ASSISTS else 0)
                for event in action(name):
                    tick, key = event.split(":")
                    keys.append(f"{start + int(tick)}:{key}")
                if name == "jump":
                    marks = (*(frame - start for frame in INTRO), *marks)
                # Set meter once so the flash must pay for the move. Every movement, capture and damage event runs in the game.
                meter = f"{symbols['vs_sys_work'][0] + 0x5a:x}:2:771@{start-30}"
                run(game, folder, None, None, keys, start + marks[-1] + 2, [start + t for t in marks],
                    180, True, dict(settings, MVC2_UNLOCK="1", MVC2_POKE=meter))
                check_fight(folder, symbols, name, start, marks)
            print(f"{name} passed", flush=True)


if __name__ == "__main__":
    main()
