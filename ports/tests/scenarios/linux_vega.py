"""Exercise Vega from the globe through real local battles.

    python3 -B ports/tests/scenarios/linux_vega.py GAME DATA [--case NAME]

Use an unstripped Linux installation and Disc Setup data with all four additions.
Fixtures provide a stage, meter and low health for KO tests. The mask
matrix isolates each damage modifier. Separate tests fix pickup distances
and reset a Training session with both players disarmed. All other
equipment cases use only natural gameplay inputs.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import struct
import tempfile
from typing import NamedTuple

from linux_kyosuke import check_cell, check_square_sprite, number, objects, versus
from linux_selection import MENUS, TRAINING, ULTIMATE, VERSUS, game_symbols, run
from linux_training_stage import MENUS as TRAINING_MENUS, keys as menu_keys
from linux_ultimate import CVS2_GRID, picks, read_region, read_works

VEGA, KYOSUKE, MAKI = 65, 59, 63
JILL, BISON, RUBY, SENTINEL, MAGNETO, SERVBOT = 0x11, 0x26, 0x13, 0x34, 0x2C, 0x3A
P1, P2 = 0, 1
HIT_BANK, SPRITE, SLOT, GROUP = 0x174, 0x144, 0x158, 0x159
TEAM_TYPE, COMBO, LOST, ORDER, HEALTH, ASSIST = 0x255, 0x260, 0x2A4, 0x411, 0x420, 0x4C9
ID, LOAD_ID, ACTIVE, ACTION = 0x01, 0x52C, 0, 0x1D0
SPECIAL, ALTERNATE = 21, 25
LIFE, METER = 144, 0x5A
ROUTINE, DIRECTION, DAMAGE_ATTACK, CAUGHT, HIT_MARKS = 0x05, 0x1D2, 0x1A2, 2, 0x60
DOT_X, DOT_Y = 5 / 3, 15 / 7
# The tick where Bloody High Claw's upward claw, PL08 row 98, lands.
STRIKES = {"bloody": 182, "bloody-ko": 182, "p2-bloody": 182, "bloody-corner": 902}
PIERCE = 32    # VG_PIERCE_TICKS, the time on the claw
LAUNCH = 37    # VG_LAUNCH_POSE: Bloody High Claw's last stroke as the near launcher
CG_TYPE, CG_ATCK, SPEED = 0x141, 0x14A, 0x5C
SJUMP, SJUMP_AIR, TURN = 13, 14, 8
HIT_STOP, GET_UP, DOWN, EDGE = 0x1A0, 17, 23, 1245
# The air Izuna Drop: the flash, the ticks held and the landing. DROPPED is
# VEGA_LOCAL_W's flag of a rival already held in this combo.
DROP_FLASH, DROP_HOLD, DROP_LAND, DROPPED = 126, (165, 175, 185, 195, 205), 211, LOST + 0x5C
EYE, HALF_SCREEN = 0x0C, 285
SUPER, AIR_GUARD, THROW_SAFE = 29, 19, 0x1ED    # THROW_SAFE is catch_ng_timer
# Vega's own travel in the air Izuna Drop outside a combo, and a tick or two of
# the fall after it.
GLIDE = (4 * 10 + 4) * DOT_X
# Vega's and the rival's places while the match starts, for a Vega facing right.
# P2 mirrors them. The camera needs those ticks to reach a corner.
PLACES = {"throw-p-corner": (EDGE - 80, EDGE), "throw-p-own-corner": (-EDGE, 80 - EDGE),
          "throw-p-corner-turn": (EDGE - 80, EDGE), "throw-k-corner-turn": (EDGE - 80, EDGE),
          "mirage-corner": (EDGE - 145, EDGE), "mirage-sentinel": (-70, 70),
          "mirage-small": (-70, 70), "mirage-guard": (-70, 70),
          "air-drop-corner": (EDGE - 80, EDGE), "air-drop-own-corner": (-EDGE, 80 - EDGE),
          # Outside a combo: 36 source units apart unless the case is about reach.
          "free-drop-corner": (EDGE - 80, EDGE), "free-drop-own-corner": (-EDGE, 80 - EDGE),
          "free-drop-glide": (-100, 100), "free-drop-far": (-130, 130), "free-drop-punished": (-170, 60),
          "free-drop-twice": (-170, 60), "free-drop-sentinel": (-60, 60),
          "free-drop-sentinel-ground": (-60, 60), "free-drop-busy": (-130, 130),
          "free-drop-single": (-130, 130), "free-drop-reeling": (-130, 130)}


def press(t, *keys):
    return [(t, key) for key in keys]


def hold(t, length, *keys):
    return [(i, key) for i in range(t, t + length, 5) for key in keys]


DIRECTIONS = {"1": ("down", "left"), "2": ("down",), "3": ("down", "right"), "4": ("left",), "5": (),
              "6": ("right",), "7": ("up", "left"), "8": ("up",), "9": ("up", "right")}


def motion(t, path, *buttons, side=""):
    """Numpad directions for a fighter facing right, one every five ticks, and the
    buttons with the last. With side "p2" the directions mirror for P2 facing left."""
    turn = {"left": "right", "right": "left"} if side else {}
    events = [(t + i * 5, side + turn.get(key, key)) for i, digit in enumerate(path) for key in DIRECTIONS[digit]]
    return events + [(t + (len(path) - 1) * 5, side + button) for button in buttons]


class Case(NamedTuple):
    inputs: list
    end: int
    life: int
    # Each entry gives a tick, animation group and sequence for Vega.
    poses: tuple
    bars: int = 3
    combo: tuple = ()    # tick and consecutive hits
    marks: tuple = ()    # additional observations, including the other team
    meter: int = 3       # bars for both sides at the start


def cases():
    close = hold(1, 48, "right")
    down = hold(0, 70, "down")
    charge = down + hold(0, 70, "left")
    approach = hold(0, 60, "p2left")
    roll = charge + approach
    # The hypers are MvC2 motions with both buttons of one kind, ending on tick 80.
    mirage = approach + motion(60, "63214", "b4", "b5")
    bloody = approach + motion(70, "623", "b1", "b2")
    # The motion ends forward, so Vega takes the wall beyond the rival, as with
    # CvS2's up-forward. Steer back toward the rival on the descent.
    izuna = motion(60, "41236", "b4", "b5") + hold(152, 25, "left") + press(182, "down", "b1")
    barcelona = down + press(70, "up", "b5")
    sky = down + press(70, "up", "b2")
    chain = (close + press(52, "down", "b2") + hold(60, 17, "up") +
             [(78 + i * 12, "b" + key) for i, key in enumerate("14142")])
    air = ((55, ALTERNATE, LAUNCH), (80, 11, 3), (94, 12, 3), (106, 11, 4), (118, 12, 4), (130, 11, 5))
    # The air Izuna Drop: the launcher, four air normals and a quarter circle
    # forward with both punches, ending on tick 124.
    four = chain[:-1]
    drop = four + motion(114, "236", "b1", "b2")
    held = ((DROP_FLASH, SPECIAL, 5), (170, SPECIAL, 12))
    kick = ((130, 11, 5),)    # the fifth normal, a heavy punch, in its place
    slam = ((84, SPECIAL, 4), (115, SPECIAL, 26), (160, SPECIAL, 5),
            (200, SPECIAL, 27), (380, SPECIAL, 28))
    # Scarlet Mirage's nine kicks end on tick 203.
    finisher = (((100, SPECIAL, 34), (238, SPECIAL, 37)), 2, (205, 9), (202, 207, 235, 265, 269, 280))
    tag = press(5, "b1", "b4")
    team = close + press(57, "b3", "b6")
    # Stand guard through a stream of Ruby Heart's jabs. No modification of
    # the RNG, tlocal, position or attack data is needed to lose both items.
    # Each drop rolls Rnd(). com_nml_ck draws Rnd() too, for each step of a
    # motion matched, so holding back moves these ticks: the claw falls on
    # tick 442 and the mask on tick 910.
    wear = (hold(1, 50, "p2left") + hold(40, 1060, "left") +
            [(t, "p2b1") for t in range(60, 1060, 18)] + hold(60, 1000, "p2left"))
    guard = (400, 440, 445, 905, 915, 1080)
    result = {
        "intro-ryu": Case([], 10, LIFE, ((-879, 18, 0),), marks=(-840, -680)),
        "intro-maki": Case([], 10, LIFE, ((-879, 18, 1),)),
        "intro-zangief": Case([], 10, LIFE, ((-879, 18, 3),)),
        "dash": Case(press(2, "right") + press(10, "right"), 60, LIFE, ((18, 2, 0), (30, 2, 2))),
        "dash-pp": Case(press(2, "right", "b1", "b2"), 60, LIFE, ((12, 2, 0), (24, 2, 2))),
        "backdash": Case(press(2, "left") + press(10, "left"), 60, LIFE, ((18, 2, 1), (30, 2, 3))),
        "taunt": Case(press(2, "taunt"), 100, LIFE, ((15, SPECIAL, 0),)),
        "standing-hk": Case(hold(2, 38, "right") + press(45, "b5"), 110, 134, ((55, 8, 2),)),
        "pushblock": Case(hold(1, 50, "p2left") + hold(40, 55, "left") + press(53, "p2b2") +
                          press(66, "b1", "b2"), 130, LIFE, ((60, 5, 3),), marks=(66, 102)),
        "negative-edge": Case(hold(0, 70, "left") + hold(20, 50, "b1") + press(70, "right"),
                              150, LIFE, ((25, 7, 0), (75, SPECIAL, 1))),
        "dhc-out": Case(mirage + press(130, "down") + press(133, "right") + press(136, "b4", "b5"), 360, 101,
                        ((105, SPECIAL, 34), (175, 24, 2)), 1, marks=(180,)),
        "combo": Case(chain, 245, 103, air, combo=(140, 6)),
        "combo-small": Case(chain, 245, 95, air, combo=(140, 6)),
        "slide": Case(press(4, "down", "b5"), 70, LIFE, ((20, 10, 2),)),
        "forward-hk": Case(press(4, "right", "b5"), 60, LIFE, ((15, ALTERNATE, 30),)),
        "forward-mk": Case(close + press(52, "b4") + press(63, "right", "b4"),
                           135, 133, ((54, 8, 0), (72, ALTERNATE, 31))),
        "jump": Case(press(4, "up") + press(15, "b4"), 60, LIFE, ((-879, 18, 1), (18, 12, 0))),
        "jump-forward": Case(press(4, "up", "right") + press(15, "b4"), 70, 141,
                             ((18, ALTERNATE, 27),)),
        "wall": Case(press(4, "up", "left") + hold(17, 20, "up", "right"), 85, LIFE,
                     ((18, ALTERNATE, 35), (24, 1, 10))),
        "back-slash": Case(press(4, "b1", "b2"), 75, LIFE, ((12, SPECIAL, 45), (44, SPECIAL, 45)),
                           marks=(34,)),
        "short-back-slash": Case(press(4, "b4", "b5"), 60, LIFE, ((14, SPECIAL, 46), (33, SPECIAL, 47))),
        "evade": Case(hold(1, 50, "p2left") + press(53, "p2b2") + press(50, "b1", "b2"),
                      125, LIFE, ((57, SPECIAL, 45),)),
        "roll-lp": Case(roll + press(70, "right", "b1"), 175, 128, ((74, SPECIAL, 1),), combo=(110, 3)),
        "roll-hp": Case(roll + press(70, "right", "b2"), 180, 128, ((74, SPECIAL, 3),), combo=(140, 5)),
        "roll-guard": Case(roll + press(70, "right", "b2") + hold(54, 125, "p2right"),
                           200, 140, ((74, SPECIAL, 3),), combo=(140, 0)),
        "scarlet-lk": Case(roll + press(70, "right", "b4"), 140, 132, ((78, SPECIAL, 20), (104, SPECIAL, 23))),
        "scarlet-hk": Case(roll + press(70, "right", "b5"), 140, 135, ((78, SPECIAL, 22), (108, SPECIAL, 25))),
        "sky": Case(sky, 220, 131, ((94, SPECIAL, 7), (103, SPECIAL, 13), (135, SPECIAL, 17))),
        "sky-punch": Case(sky + press(105, "b1"), 210, 130, ((110, SPECIAL, 16),), combo=(125, 1)),
        "sky-late": Case(down + press(70, "up") + press(75, "b2"), 210, 131, ((110, SPECIAL, 13),)),
        "barcelona-late": Case(down + press(70, "up") + press(75, "b5"), 200, LIFE,
                                ((96, SPECIAL, 7), (110, SPECIAL, 5), (150, SPECIAL, 11))),
        "barcelona-right": Case(barcelona + hold(70, 15, "right"), 200, LIFE,
                                 ((96, SPECIAL, 7), (110, SPECIAL, 5))),
        "barcelona-slash": Case(barcelona + hold(102, 15, "right") + press(122, "b1"), 190, 130,
                                 ((128, SPECIAL, 10), (150, SPECIAL, 11)), combo=(140, 1)),
        "izuna-drop": Case(barcelona + hold(102, 35, "right") + press(132, "down", "b1"), 245, 114,
                            ((140, SPECIAL, 12),), combo=(150, 1)),
        "rolling-izuna": Case(izuna, 450, 97, slam, 2, (380, 4), (240, 280, 325)),
        "rolling-izuna-ko": Case(izuna, 400, 0, slam, 2, (380, 4), (240, 280, 325)),
        "mirage": Case(mirage, 320, 108, *finisher),
        "mirage-corner": Case(motion(60, "63214", "b4", "b5"), 320, 108, *finisher),
        "mirage-small": Case(motion(60, "63214", "b4", "b5"), 320, 101, *finisher),
        "mirage-sentinel": Case(motion(60, "63214", "b4", "b5"), 320, 116, *finisher),
        "mirage-guard": Case(motion(60, "63214", "b4", "b5") + hold(75, 200, "p2right"), 320, 139,
                             ((100, SPECIAL, 34),), 2, (205, 0), tuple(range(125, 240, 3))),
        "mirage-no-bar": Case(mirage, 120, LIFE, ((94, SPECIAL, 46),), 0, meter=0),
        "bloody": Case(bloody, 295, 100, ((105, SPECIAL, 38), (150, SPECIAL, 39)), 0, (190, 2), meter=1),
        "bloody-ko": Case(bloody, 230, 0, ((105, SPECIAL, 38), (150, SPECIAL, 39)), 0, marks=(175,), meter=1),
        "bloody-guard": Case(bloody + hold(70, 145, "p2right"), 245, 143,
                             ((105, SPECIAL, 38), (145, SPECIAL, 38)), 0, (145, 0), meter=1),
        # The same motion with the lever back to neutral: without the bar, both punches are Back Slash.
        "bloody-no-bar": Case(approach + motion(70, "6235", "b1", "b2"), 170, LIFE, ((93, SPECIAL, 45),), 0,
                              meter=0),
        # One button of the pair is a normal attack and spends nothing.
        "hyper-single": Case(motion(10, "412365", "b5") + motion(80, "632145", "b5") + motion(150, "6235", "b2"),
                             230, LIFE, ((45, 8, 2), (115, 8, 2), (175, 7, 2))),
        "gear-range": Case(wear + hold(1125, 18, "down"), 1186, LIFE, (),
                           marks=guard + (1114, 1129, 1142, 1153, 1167)),
        "gear-pickup": Case(wear + hold(1120, 95, "right") + hold(1110, 120, "p2right") + press(1240, "b1"),
                            1290, 141, ((1242, 7, 0),), marks=guard + (1134, 1190, 1198)),
        "gear-tag": Case(wear + press(1125, "b1", "b4") + press(1305, "b1", "b4"),
                         1450, 125, ((1320, 20, 8),), marks=guard + (1250,)),
        "gear-punch": Case(wear + press(1115, "b1") + press(1155, "down", "b1") + press(1200, "b2"),
                           1270, 136, ((1118, ALTERNATE, 33), (1158, ALTERNATE, 34)), marks=guard),
        "gear-bloody": Case(wear + motion(1120, "6235", "b1", "b2"), 1250, LIFE, ((1143, SPECIAL, 45),), marks=guard),
        "tag": Case(tag + press(200, "b1", "b4"), 350, 125, ((235, 20, 8), (260, 20, 9)), marks=(150,)),
        "snap": Case(close + press(55, "down") + press(58, "right") + press(61, "b6"), 240, 135,
                     ((90, ALTERNATE, 36),), 2, (115, 1)),
        "snap-first": Case(close + press(55, "down") + press(58, "right") + press(61, "b3"), 240, 135,
                           ((90, ALTERNATE, 36),), 2, (115, 1)),
        "counter": Case(hold(0, 75, "right") + hold(82, 17, "left") + press(86, "p2b2") +
                        press(98, "down") + press(102, "b3"), 240, 142, ((130, SPECIAL, 52), (155, SPECIAL, 53)), 2),
        "dhc": Case(close + press(56, "down") + press(59, "right") + press(62, "b4", "b5") +
                    motion(145, "63214", "b4", "b5"), 355, 81, ((205, SPECIAL, 34),), 1, marks=(155,)),
        "mirror": Case(hold(0, 70, "p2right", "left", "down", "p2down") +
                       press(70, "right", "b2", "p2left", "p2b2") + press(230, "b1", "b4", "p2b1", "p2b4") +
                       press(423, "b3", "p2b3"), 600, 143, ((-879, 18, 2), (80, SPECIAL, 3), (450, SPECIAL, 21)),
                       marks=(-851, -680, 340)),
    }
    def mirror(events):
        return [(t, "p2" + {"left": "right", "right": "left"}.get(key, key)) for t, key in events]

    seen = (118, *DROP_HOLD, DROP_LAND - 3, DROP_LAND + 1, 230, 250, 258)
    for name, life in (("air-drop", 81), ("air-drop-corner", 81), ("air-drop-own-corner", 81),
                       ("air-drop-sentinel", 94), ("air-drop-magneto", 75), ("air-drop-small", 70)):
        result[name] = Case(drop, 330, life, held, 2, (170, 6), seen)
        if name in ("air-drop", "air-drop-corner", "air-drop-own-corner"):
            result["p2-" + name] = Case(mirror(drop), 330, life, held, 2, (170, 6), seen)
    result["air-drop-one-bar"] = Case(drop, 330, 81, held, 0, (170, 6), seen, meter=1)
    result["air-drop-ko"] = Case(drop, 330, 0, held, 0, (170, 6), seen, meter=1)
    # The rival mashes a roll and attacks from the flash to the get-up.
    result["air-drop-roll"] = Case(drop + [e for t in range(130, 256, 4) for e in press(t, "p2left", "p2down", "p2b1", "p2b4")],
                                   330, 81, held, 2, (170, 6), seen)
    # Asked for again throughout the hold and the landing: one bar, one hold. From
    # tick 175 the same motion with punches could also call the partner's hyper.
    result["air-drop-again"] = Case(drop + motion(158, "236", "b1"), 330, 81, held, 2, (170, 6), seen)
    # Nothing starts and no bar goes: no bar, one punch, one punch pressed as the
    # other comes up, a hold already made in this combo, the launcher alone, a
    # block and the ground.
    result["air-drop-no-bar"] = Case(drop, 300, 103, kick, 0, (140, 6), meter=0)
    result["air-drop-hp"] = Case(four + motion(114, "236", "b2"), 300, 103, kick, 3, (140, 6))
    result["air-drop-lp"] = Case(four + motion(114, "236", "b1"), 300, 111, ((124, 12, 4),), 3, (124, 5))
    result["air-drop-release"] = Case(four + motion(114, "236", "b2") + press(119, "b1"), 300, 103, kick, 3, (140, 6))
    result["air-drop-used"] = Case(drop, 300, 103, kick, 3, (140, 6))
    result["air-drop-launcher"] = Case(chain[:len(close) + 2 + 2 * 4 - 4] + motion(74, "236", "b1", "b2"), 280, 121,
                                       ((90, 11, 5),), 3, (90, 2))
    result["air-drop-guard"] = Case(close + press(50, "up", "p2up") + hold(55, 40, "p2right") + press(62, "b1") +
                                    motion(66, "236", "b1", "b2"), 200, LIFE, ((80, 11, 2),), 3, (90, 0))
    result["air-drop-ground"] = Case(motion(60, "236", "b1", "b2"), 150, LIFE, ((74, 7, 2),), 3)
    # The rival reaches the floor during the flash. The bar is spent once, with no
    # refund, and Vega lands into neutral.
    result["air-drop-lost"] = Case(drop, 260, 111, ((DROP_FLASH, SPECIAL, 5), (193, SPECIAL, 19)), 2, (124, 5), (118, 220))
    # Vega's slide passes Ruby Heart, so forward turns. The longest route: eight hits.
    result["air-drop-slide"] = Case(close + press(50, "down", "b5") + hold(55, 60, "down") + press(91, "down", "b4") +
                                    press(103, "down", "b2") + hold(111, 17, "up") +
                                    [(129 + i * 12, "b" + key) for i, key in enumerate("1414")] +
                                    motion(170, "214", "b1", "b2"), 400, 74, ((186, SPECIAL, 5), (230, SPECIAL, 12)), 2, (235, 8))
    # The partner's hyper takes over once the rival is on the floor, or lets him go.
    delay = [(208, "down"), (211, "right"), (214, "b4"), (214, "b5")]
    result["air-drop-dhc"] = Case(drop + delay, 480, 42, held, 1, (170, 6))
    result["air-drop-dhc-hold"] = Case(drop + [(t - 14, key) for t, key in delay], 480, 102, held, 1, (170, 6))
    # Outside a combo, the same motion from a free jump. Both jump on tick 50 and
    # the punches come on tick 70. check_free_drop follows every tick.
    both, alone, ask = press(50, "up", "p2up"), press(50, "up"), motion(60, "236", "b1", "b2")
    every = tuple(range(60, 215))

    def swap(events):
        turn = {"left": "right", "right": "left"}
        flipped = [(t, key[2:] if key.startswith("p2") else "p2" + key) for t, key in events]
        return [(t, "p2" + turn.get(key[2:], key[2:]) if key.startswith("p2") else turn.get(key, key)) for t, key in flipped]

    grabs = {"": Case(both + ask, 215, 111, (), 2, (110, 1), every),
             "-corner": Case(both + ask, 215, 111, (), 2, (110, 1), every),
             "-own-corner": Case(both + ask, 215, 111, (), 2, (110, 1), every),
             "-one-bar": Case(both + ask, 215, 111, (), 0, (110, 1), every, meter=1),
             # Vega's own glide closes the last of the distance.
             "-glide": Case(both + ask, 215, 111, (), 2, (120, 1), every)}
    # A standing rival is held too, unless Vega is well above him: from a super
    # jump the same grab passes over his head.
    grabs["-ground"] = Case(alone + ask, 215, 111, (), 2, (118, 1), every)
    # The quarter circle on the floor, up forward and the punches on takeoff.
    grabs["-low"] = Case(press(46, "down") + press(51, "down", "right") + press(56, "up", "right") + press(63, "b1", "b2"),
                         215, 111, (), 2, (110, 1), every)
    misses = {"-far": Case(both + ask, 215, LIFE, (), 2, (110, 0), every),
              "-high": Case(press(48, "down") + press(53, "up") + motion(66, "236", "b1", "b2"), 260, LIFE, (), 2,
                            (118, 0), tuple(range(60, 260)))}
    refusals = {"-no-bar": Case(both + ask, 215, 111, ((75, 15, 2),), 0, (85, 1), every, meter=0)}
    for name, case in {**grabs, **misses, **refusals}.items():
        result["free-drop" + name] = case
        result["p2-free-drop" + name] = case._replace(inputs=swap(case.inputs))
    result["free-drop-sentinel"] = grabs[""]._replace(life=117)
    result["free-drop-ko"] = grabs[""]._replace(life=0)
    # The second punch may come a tick after the first, as with every hyper.
    result["free-drop-split"] = Case(both + motion(60, "236", "b1") + press(71, "b2"), 215, 111, (), 2, (112, 1), every)
    result["free-drop-super"] = Case(press(48, "down", "p2down") + press(53, "up", "p2up") + motion(66, "236", "b1", "b2"),
                                     240, 111, ((70, 1, 6),), 2, (118, 1), tuple(range(60, 240)))
    # Asked for again all through the hold and the landing.
    result["free-drop-again"] = Case(both + ask + [e for t in range(98, 164, 13) for e in motion(t, "236", "b1", "b2")],
                                     230, 111, (), 0, (110, 1), tuple(range(60, 230)), meter=1)
    # A miss is paid for and open to punishment, even holding back.
    result["free-drop-punished"] = Case(alone + ask + hold(100, 70, "left") + press(130, "p2b5"), 215, LIFE, (), 2, (110, 0), every)
    # Vega lands from a miss, jumps again and pays again.
    result["free-drop-twice"] = Case(alone + ask + press(155, "up", "p2up") + motion(165, "236", "b1", "b2"), 330, 111,
                                     (), 1, (215, 1), tuple(range(60, 330)))
    # A rival in his air guard from the partner's assist, and one who can't be thrown.
    result["free-drop-guard"] = Case(press(40, "b3") + both + ask + hold(51, 90, "p2right"), 215, LIFE, (), 2, (110, 0), every)
    result["free-drop-safe"] = Case(both + ask, 215, LIFE, (), 2, (110, 0), every)
    result["free-drop-sentinel-ground"] = grabs["-ground"]._replace(life=117)
    result["free-drop-small-ground"] = grabs["-ground"]._replace(
        inputs=alone + motion(64, "236", "b1", "b2"), life=105, combo=(122, 1))
    # Nothing starts and no bar goes: one punch, a move of Vega's own still under
    # way and a rival reeling from the partner's assist.
    result["free-drop-single"] = Case(alone + motion(60, "236", "b2"), 215, LIFE, ((75, 11, 2),), 3, (110, 0), every)
    result["free-drop-busy"] = Case(alone + press(58, "b4") + ask, 215, LIFE, ((75, 12, 0),), 3, (110, 0), every)
    result["free-drop-reeling"] = Case(press(34, "b6") + alone + ask, 260, 122, (), 3, (), tuple(range(60, 260)))
    p2_approach = hold(0, 60, "right")
    result["p2-izuna"] = Case(motion(60, "41236", "b4", "b5", side="p2") + hold(152, 25, "p2right") +
                              press(182, "p2down", "p2b1"), 450, 97, slam, 2, (380, 4), (240, 280, 325))
    result["p2-mirage"] = Case(p2_approach + motion(60, "63214", "b4", "b5", side="p2"), 320, 108, *finisher)
    result["p2-mirage-corner"] = Case(motion(60, "63214", "b4", "b5", side="p2"), 320, 108, *finisher)
    # Vega walks back to the left edge, -1245, with the rival close. The toss
    # over him meets the edge.
    result["bloody-corner"] = Case(hold(0, 760, "left") + hold(60, 700, "p2left") + motion(790, "623", "b1", "b2"),
                                   1045, 100, ((825, SPECIAL, 38), (870, SPECIAL, 39)), 0, (910, 2), meter=1)
    result["p2-bloody"] = Case(p2_approach + motion(70, "623", "b1", "b2", side="p2"), 295, 100,
                               ((105, SPECIAL, 38), (150, SPECIAL, 39)), 0, (190, 2), meter=1)
    for slot, name in enumerate(("throw-p", "throw-k", "throw-air-p", "throw-air-k")):
        jump = press(50, "up", "p2up") if slot >= 2 else []
        hit = press(63 if jump else 50, "right", "b5" if slot % 2 else "b2")
        result[name] = Case(close + jump + hit, 170, 111 if jump else 115, ((75, 15, slot),), combo=(85, 1),
                            marks=() if jump else (49, 90, 105))
    # The shoulder throw goes on past Vega. Repeat it as P2 and at both edges.
    for pad in ("", "p2"):
        toss = press(50, pad + ("left" if pad else "right"), pad + "b2")
        for place in ("", "-corner", "-own-corner"):
            name = ("p2-" if pad else "") + "throw-p" + place
            if name != "throw-p":
                walk = [] if place else [(t, "p2left") for t, _ in close]
                result[name] = Case(walk + toss, 170, 115, ((75, 15, 0),), combo=(85, 1), marks=(49, 90, 105))
    # The lever picks the side, also when it goes back just after the press. Later
    # than that, the throw is on its way.
    for slot, name in enumerate(("throw-p", "throw-k", "throw-air-p", "throw-air-k")):
        air = slot >= 2
        at, button, life = 63 if air else 50, "b5" if slot % 2 else "b2", 111 if air else 115
        if not air:
            at = 56    # the walk is over: the lever goes back from neutral
        for turn, lever in (("-back", hold(at, 15, "left")), ("-turn", press(at, "right") + hold(at + 6, 15, "left")),
                            ("-late", press(at, "right") + hold(at + 30, 15, "left"))):
            hit = (press(50, "up", "p2up") if air else []) + press(at, button) + lever
            for pad in ("", "p2-"):
                start = [(t, "p2left") for t, _ in close] if pad else close
                played = start + (swap(hit) if pad else hit)
                result[pad + name + turn] = Case(played, 170, life, ((75, 15, slot),), combo=(85, 1), marks=(49, 90, 105))
        if not air:
            result[name + "-corner-turn"] = Case(press(at, button, "right") + hold(at + 6, 15, "left"), 170, life,
                                                 ((75, 15, slot),), combo=(85, 1), marks=(49, 90, 105))
    for assist, (slot, life) in enumerate(((21, 126), (2, 120), (15, 120))):
        result[f"assist-{assist}"] = Case(tag + press(200, "b3"), 395, life, ((252, SPECIAL, slot),), marks=(150,))
    for assist, (tick, slot, life) in enumerate(((125, 34, 98), (125, 42, 105), (175, 31, 72))):
        result[f"team-{assist}"] = Case(team, 290, life, ((tick, SPECIAL, slot),), 0)
    for lost, life in enumerate((130, 130, 127, 126)):
        result[f"mask-{lost}"] = Case(close + press(52, "down", "b2"), 110, life, ((57, ALTERNATE, LAUNCH),),
                                       combo=(65, 1), marks=(51,))
    # Crouching HP within 58 source units of the rival's push box is the
    # near launcher. Both Vegas have 22-unit push boxes, so the boundary is
    # 80 units (133.3 in position) between them. Holding up chases.
    launch, chase = press(52, "down", "b2"), hold(60, 17, "up")
    near, far = ((57, ALTERNATE, LAUNCH),), ((57, 9, 2),)
    p2 = [(t, "p2" + key.replace("right", "left")) for t, key in close + launch + chase]
    result["launcher-near"] = Case(close + launch + chase, 230, 130, near, combo=(75, 1), marks=(51, 66, 100))
    result["launcher-near-p2"] = Case(p2, 260, LIFE, (), marks=(51, 57, 66, 75, 100))
    # The edge and far cases place the points 130 and 137 apart at tick 48.
    result["launcher-edge"] = Case(launch, 110, 130, near, combo=(75, 1), marks=(51,))
    result["launcher-edge-p2"] = Case([(t, "p2" + key) for t, key in launch], 260, LIFE, (), marks=(51, 57, 75))
    result["launcher-far"] = Case(launch, 110, 130, far, combo=(75, 1), marks=(51,))
    result["launcher-far-p2"] = Case([(t, "p2" + key) for t, key in launch], 260, LIFE, (), marks=(51, 57, 75))
    result["launcher-chain"] = Case(close + press(52, "down", "b4") + press(60, "down", "b2"), 150, 127, (),
                                    marks=(51, *range(54, 90, 2)))
    # Without the claw after Ruby Heart's jabs, both are placed close together
    # left of the fallen mask (walking there would pick it up). The near
    # launcher strikes with the bare hand and its bank.
    result["gear-launcher"] = Case(wear + press(1115, "down", "b2"), 1200, 134,
                                   ((1120, ALTERNATE, LAUNCH),), combo=(1140, 1), marks=guard + (1114, 1124))
    return result


def lineups(name):
    """Select through real tiles. Work 2 is P1's first reserve."""
    assist = int(name[-1]) if name.startswith(("assist-", "team-")) else 0
    opponent = {"combo-small": 58, "intro-ryu": 0, "intro-zangief": 1, "intro-maki": MAKI, "mirage-sentinel": SENTINEL,
                "mirage-small": SERVBOT, "air-drop-sentinel": SENTINEL, "air-drop-magneto": MAGNETO, "air-drop-small": SERVBOT,
                "free-drop-sentinel": SENTINEL, "free-drop-sentinel-ground": SENTINEL,
                "free-drop-small-ground": SERVBOT}.get(name, 19)
    if name in ("counter", "dhc", "mirror") or name.startswith(("mask-", "team-", "p2-", "launcher-")):
        left = ((0, 0), (VEGA, assist), (KYOSUKE, 1))
        right = ((19, 0), (39, 1), (15, 2))
        slot = 2
        if name.startswith("p2-"):
            left, right, slot = right, ((VEGA, 0), (KYOSUKE, 1), (0, 0)), P2
        if name == "dhc":
            left = ((KYOSUKE, 0), (VEGA, 0), (0, 0))
        if name == "mirror" or name.startswith(("mask-", "launcher-")):
            left, right = ((VEGA, 0), (KYOSUKE, 1), (19, 2)), ((VEGA, 2), (KYOSUKE, 1), (0, 0))
            slot, opponent = 0, VEGA
        keys, last = picks(VERSUS, (left, right), 1060, CVS2_GRID)
        for t in range(last, last + 360, 60):
            keys.extend((f"{t}:b4", f"{t}:p2b4"))
        return [MENUS["versus", ULTIMATE], *keys], last + 1400, slot, opponent, assist
    keys, start = versus(opponent=opponent, assist_type=assist, fighter=VEGA)
    return keys, start, 0, opponent, assist


def position(work):
    return struct.unpack_from("<ff", work, 0x34)


def check_gear(name, works):
    expected = {0: 0, 400: 0, 440: 0, 445: 1, 905: 1, 915: 3, 1080: 3}
    if name == "gear-range":
        expected.update({1114: 3, 1129: 3, 1142: 3, 1153: 1, 1167: 1, 1186: 0})
    elif name == "gear-pickup":
        expected.update({1134: 1, 1190: 1, 1198: 0})
    elif name == "gear-tag":
        expected.update({1250: 3, 1320: 3})
    else:
        expected[max(works)] = 3
    base = struct.unpack_from("<I", works[0][P1], HIT_BANK)[0]
    for tick, lost in expected.items():
        hero = works[tick][P1]
        bank = struct.unpack_from("<I", hero, HIT_BANK)[0]
        # Each pose is a four-entry run. Only the claw selects another
        # bank of 128 HIT_DATA records, each 28 bytes wide.
        if (hero[LOST] != lost or (number(hero, SPRITE) - 1474) % 4 != lost or
                bank - base != (lost & 1) * 128 * 28 or number(hero, HEALTH) != LIFE):
            raise AssertionError(f"{name} gear, picture, attack bank or guard at {tick}")
    if works[400][P1][LOST + 1:LOST + 3] != bytes((8, 8)):
        raise AssertionError(f"{name} wear did not count blocked attacks independently")
    if name == "gear-tag" and (works[1250][P1][ORDER], works[1320][P1][ORDER]) != (1, 0):
        raise AssertionError("Vega never went to the bench and returned")


def check_launcher(name, works):
    """Crouching HP: Bloody High Claw's last stroke near the rival and the
    old launcher from afar. Both launch the rival, and holding up chases."""
    side = P2 if name.endswith("-p2") else P1
    foe, near = side ^ 1, not name.startswith("launcher-far")
    end = works[max(works)]

    def check(actual, expected, label):
        if actual != expected:
            raise AssertionError(f"{name} {label} expected {expected}, got {actual}")

    floor = position(works[0][side])[1]
    gap = abs(position(works[51][P1])[0] - position(works[51][P2])[0])
    print(f"{name}: points {gap:.1f} apart before the press", flush=True)
    if name.startswith(("launcher-edge", "launcher-far")):
        check(round(gap, 1), 130.0 if near else 137.0, "spacing")
    if name == "launcher-chain":
        poses = [(works[t][P1][GROUP], works[t][P1][SLOT]) for t in sorted(works)]
        check(poses.count((ALTERNATE, LAUNCH)) > 0, True, "chained near launcher")
        check(max(number(w[P1], COMBO) for w in works.values()), 2, "chain hits")
        return
    check((works[57][side][GROUP], works[57][side][SLOT]), (ALTERNATE, LAUNCH) if near else (9, 2), "pose")
    check(number(works[75][side], COMBO), 1, "launcher hit")
    check(position(works[75][foe])[1] > floor, True, "launched rival")
    if name.startswith("launcher-near"):
        check(works[75][side][ACTION] in (SJUMP, SJUMP_AIR), True, "chase")
        check([position(works[100][i])[1] > floor for i in (side, foe)], [True, True], "air combo height")
    check(number(end[foe], HEALTH), 130, "rival health")
    check((end[side][GROUP], end[side][ACTION]), (0, 0), "Vega's return to neutral")


def check_throw(name, works, side):
    """Every throw launches the rival away from Vega, to the side he faced
    before the throw or, with the lever back, to the other."""
    foe = side ^ 1
    before = works[49]
    ahead = 1 if position(before[foe])[0] > position(before[side])[0] else -1
    if name.endswith(("-back", "-turn")):
        ahead = -ahead
    apart = [(position(works[t][foe])[0] - position(works[t][side])[0]) * ahead for t in (90, 105)]
    x = round(position(works[105][foe])[0] * ahead)
    cornered = name.removeprefix("p2-") == "throw-p-corner"
    print(f"{name}: rival {apart[0]:.0f} and {apart[1]:.0f} ahead of Vega", flush=True)
    if apart[0] < (50 if "-air-k" in name else 80) or (x != EDGE if cornered else apart[1] - apart[0] < 120):
        raise AssertionError(f"{name} sent the rival the wrong way: {apart}, at {x}")


def check_mirage(name, works, side):
    """The last kick stops both fighters longer and knocks the rival away and
    down until he gets up. A block gets the short stop and stays standing."""
    foe = side ^ 1
    floor = position(works[0][foe])[1]
    if name == "mirage-guard":
        stops = max(w[i][HIT_STOP] for w in works.values() for i in (side, foe))
        if stops > 8 or any(position(w[foe])[1] != floor for w in works.values()):
            raise AssertionError(f"a blocked Scarlet Mirage stopped for {stops} ticks or lifted the rival")
        return
    stops = [works[207][i][HIT_STOP] for i in (side, foe)]
    ahead = 1 if position(works[202][foe])[0] > position(works[202][side])[0] else -1
    travel = (position(works[265][foe])[0] - position(works[202][foe])[0]) * ahead
    height = position(works[235][foe])[1] - floor
    # Servbot arcs higher and lands a few ticks later than Sentinel.
    grounded = 269 if name == "mirage-small" else 265
    actions = [works[t][foe][ACTION] for t in (grounded, 280, 320)]
    print(f"{name}: stop {stops}, flight {travel:.0f} by {height:.0f}, actions {actions}", flush=True)
    if min(stops) < 10 or abs(stops[0] - stops[1]) > 1:
        raise AssertionError(f"{name} last kick's pause is {stops}")
    if height < 200 or (not name.endswith("-corner") and travel < 300) or actions != [DOWN, GET_UP, 0]:
        raise AssertionError(f"{name} did not knock the rival away and down")


def check_air_drop(name, works, side, life, bars, eyes):
    """One bar goes with the flash. Vega holds the reeling rival inside the
    picture, and the landing takes life once and knocks him down until Vega
    is free. Rolling does not help."""
    foe = side ^ 1
    paid = [bars(t) for t in (118, DROP_FLASH, *DROP_HOLD, DROP_LAND + 1, 258)]
    if paid != [paid[0], *[paid[0] - 1] * (len(paid) - 1)]:
        raise AssertionError(f"{name} meter through the hyper: {paid}")
    for t in DROP_HOLD:
        if works[t][foe][ROUTINE] != CAUGHT or works[t][foe][ACTIVE] != 1:
            raise AssertionError(f"{name} let the rival go at {t}")
        apart = [abs(position(works[t][i])[0] - eyes(t)) for i in (side, foe)]
        if max(apart) > HALF_SCREEN:
            raise AssertionError(f"{name} left the picture at {t}: {apart}")
    before, after = (number(works[t][foe], HEALTH) for t in (DROP_LAND - 3, DROP_LAND + 1))
    actions = [works[t][foe][ACTION] for t in (230, 250)]
    print(f"{name}: life {before} to {after}, rival's actions {actions}, Vega's {works[258][side][ACTION]}", flush=True)
    if before != number(works[118][foe], HEALTH) or not before > after == life:
        raise AssertionError(f"{name} landing took the wrong life: {before} to {after}")
    if name.endswith("-ko"):
        return
    if name.removeprefix("p2-") in ("air-drop", "air-drop-corner", "air-drop-own-corner", "air-drop-one-bar",
                                    "air-drop-roll", "air-drop-again") and actions != [DOWN, GET_UP]:
        raise AssertionError(f"{name} did not keep the rival down: {actions}")
    if works[258][side][ACTION] not in (0, TURN) or works[258][foe][ACTION] == 0:
        raise AssertionError(f"{name} left Vega free after the rival")


def check_free_drop(name, works, side, case, bars, eyes):
    """The air Izuna Drop outside a combo, tick by tick. Each flash takes one
    bar. Vega pulls nobody in: he glides ahead and holds an airborne rival his
    arms reach. A miss leaves him open until he lands. A refusal spends nothing."""
    foe, ticks = side ^ 1, sorted(t for t in works if t >= 60)
    place = name.removeprefix("p2-").removeprefix("free-drop")

    def fail(why):
        raise AssertionError(f"{name} {why}")

    def pose(t):
        return works[t][side][GROUP], works[t][side][SLOT]

    def x(t, who):
        return position(works[t][who])[0]

    pairs = list(zip(ticks, ticks[1:]))
    flashes = [b for a, b in pairs if pose(b) == (SPECIAL, 5) != pose(a)]
    paid = [b for a, b in pairs if bars(a) != bars(b)]
    grabs = [b for a, b in pairs if pose(b) == (SPECIAL, 12) != pose(a)]
    free = [t for t in ticks if flashes and t > flashes[-1] and works[t][side][ACTION] in (0, TURN)]
    print(f"{name}: flash {flashes}, paid {paid}, held {grabs}, free {free[:1]}", flush=True)
    if paid != flashes or len(paid) != case.meter - case.bars or bars(ticks[0]) != case.meter:
        fail("did not take one bar with each flash")
    if place in ("-no-bar", "-single", "-busy", "-reeling"):
        if flashes or grabs:
            fail("started")
        if place == "-reeling" and works[69][foe][ACTION] != 32:
            fail("rival was not reeling when asked")
        return
    if not free and place != "-ko":
        fail("never gave control back")
    flash, floor = flashes[-1], position(works[0][side])[1]
    if place in ("-far", "-high", "-guard", "-safe", "-punished"):
        if grabs or any(works[t][foe][ROUTINE] == CAUGHT for t in ticks):
            fail("held a rival it can't reach")
        if place == "-guard" and works[flash + 40][foe][ACTION] != AIR_GUARD:
            fail("rival was not guarding in the air")
        if abs(x(flash + 45, side) - x(flash, side)) > GLIDE:
            fail("carried Vega farther than his glide")
        if place == "-punished":
            if number(works[max(works)][side], HEALTH) >= LIFE:
                fail("left no opening after a miss")
            return
        # The glide ends 46 ticks after the flash. Nothing else until the landing.
        if any(works[t][side][ACTION] != SUPER for t in range(flash, flash + 60)) or free[0] < flash + 72:
            fail("recovered too soon after a miss")
        if (SPECIAL, 19) not in {pose(t) for t in ticks if position(works[t][side])[1] == floor}:
            fail("skipped the landing pose")
        return
    if len(grabs) != 1:
        fail("did not hold the rival once")
    grab = grabs[0]
    standing = place == "-low" or place.endswith("-ground")
    if works[grab - 1][foe][ROUTINE] != 0 or (position(works[grab - 1][foe])[1] <= floor) != standing:
        fail("held a rival who was not free, or not where he should be")
    if x(grab - 1, foe) != x(flash, foe) or abs(x(grab - 1, side) - x(flash, side)) > GLIDE:
        fail("pulled the rival in")
    if place == "-glide" and grab < flash + 39:
        fail("did not need the glide")
    held = [t for t in ticks if t >= grab and pose(t) == (SPECIAL, 12) and works[t][foe][ROUTINE] == CAUGHT]
    wide = max(abs(x(t, who) - eyes(t)) for t in held for who in (side, foe))
    if wide > HALF_SCREEN:
        fail(f"left the picture: {wide:.0f}")
    lives = [number(works[t][foe], HEALTH) for t in ticks if t >= grab]
    if sum(a != b for a, b in zip(lives, lives[1:])) != 1 or lives[-1] != case.life:
        fail(f"did not take life once: {sorted(set(lives))}")
    if place == "-ko":
        return
    if not {DOWN, GET_UP} <= {works[t][foe][ACTION] for t in ticks if t > grab} or works[free[0]][foe][ACTION] == 0:
        fail("did not keep the rival down until Vega was free")


def check_slide_combo(game, root, symbols, settings):
    """Like Jill's, Vega's slide leaves time to lift the lying rival with
    crouching LK and launch. A rival who rolls escapes from both."""
    address, size = symbols["pl_work"]
    stride = size // 6
    for fighter in (VEGA, JILL):
        for side, roll in ((P1, False), (P2, False), (P1, True), (P2, True)):
            name = f"slide-{fighter}-{side}-{'roll' if roll else 'combo'}"
            team, foes = ((fighter, 0), (39, 1), (15, 2)), ((RUBY, 0), (39, 1), (15, 2))
            keys, last = picks(VERSUS, (foes, team) if side else (team, foes), 1060, CVS2_GRID)
            for t in range(last, last + 360, 60):
                keys.extend((f"{t}:b4", f"{t}:p2b4"))
            start = last + 1400
            pad, him, back = ("p2", "", "left") if side else ("", "p2", "right")
            events = press(4, pad + "down", pad + "b5") + hold(9, 60, pad + "down") + press(45, pad + "b4")
            events += press(57, pad + "b2")
            if roll:
                events += press(18, him + back) + press(23, him + back, him + "down")
                events += press(28, him + "down", him + "b1")
            keys = [MENUS["versus", ULTIMATE], *keys, *(f"{start + t}:{key}" for t, key in events)]
            changes = [f"{address + stride * i + 0x34:x}:4:f{x}@{start}" for i, x in ((P1, -80), (P2, 80))]
            folder = root / name
            run(game, folder, None, None, keys, start + 113, [start + t for t in (0, 40, 54, 75)], 240, True,
                dict(settings, MVC2_UNLOCK="1", MVC2_POKE=",".join(changes)))
            works = {t: read_works(folder, start + t, symbols) for t in (0, 40, 54, 75)}
            hits = [number(works[t][side], COMBO) for t in (40, 54, 75)]
            life = [number(works[t][side ^ 1], HEALTH) for t in (40, 75)]
            rose = position(works[75][side ^ 1])[1] - position(works[0][side ^ 1])[1]
            print(f"{name}: hits {hits}, rival's life {life}, height {rose:.0f}", flush=True)
            if works[0][side][ID] != fighter or life[0] >= LIFE:
                raise AssertionError(f"{name} did not land the slide")
            if roll and (life[1] != life[0] or rose > 60):
                raise AssertionError(f"{name} hit a rival who rolled")
            if not roll and (hits != [1, 2, 3] or rose < 100):
                raise AssertionError(f"{name} did not continue the combo")


def check_battle(game, root, symbols, settings, name, case):
    keys, start, slot, opponent, assist = lineups(name)
    keys.extend(f"{start + t}:{key}" for t, key in case.inputs)
    marks = {0, case.end, *case.marks, *(t for t, _, _ in case.poses)}
    if name in STRIKES:
        marks.update(STRIKES[name] + t for t in (-30, -1, 0, 6, PIERCE - 8, PIERCE + 12))
    if case.combo:
        marks.add(case.combo[0])
    changes = [f"{symbols['vs_sys_work'][0] + METER:x}:2:{case.meter * 257}@{start - 30}"]
    address, size = symbols["pl_work"]
    stride = size // 6
    if name.startswith("mask-"):
        lost = int(name[-1])
        for side in (P1, P2):
            changes.append(f"{address + stride * side + LOST:x}:1:{2 if lost & (1 << side) else 0}@{start + 49}")
    if name == "gear-range":
        # The mask settles at -655 and the claw at -390 in CvS2 units. Keep
        # the rival out of push range and step from distance 24 to 23 for each
        # item. Before the claw, the rival moves behind so both stay in view.
        for slot_no, x, t in ((1, -900, 1110), (0, -1132.5, 1110), (0, -1130.8, 1128),
                              (1, -1000, 1150), (0, -690.8, 1165), (0, -689.2, 1180)):
            changes.append(f"{address + stride * slot_no + 0x34:x}:4:f{x}@{start + t}")
    place = name.removeprefix("p2-")
    if place in PLACES or place.startswith("free-drop"):
        turn = -1 if slot == P2 else 1
        for side, x in zip((slot, slot ^ 1), PLACES.get(place, (-30, 30))):
            changes.extend(f"{address + stride * side + 0x34:x}:4:f{x * turn}@{start + t}" for t in range(-300, 45, 10))
    if name.endswith("-ko"):
        # The air Izuna Drop follows five hits, so its rival starts with more.
        changes.append(f"{address + size // 6 + HEALTH:x}:2:{24 if name == 'air-drop-ko' else 8 if name == 'free-drop-ko' else 9}@{start - 2}")
    if name == "free-drop-safe":
        changes.extend(f"{address + stride * P2 + THROW_SAFE:x}:1:40@{start + t}" for t in range(60, 125, 5))
    if name == "air-drop-used":
        changes.append(f"{address + DROPPED:x}:1:1@{start + 100}")
    if name == "air-drop-lost":
        changes.append(f"{address + stride * P2 + 0x38:x}:4:f1@{start + 150}")
    if name == "gear-launcher":
        # 73.3 apart, as in launcher-near; the mask lies about 108 to the right.
        for side, x in ((P1, -1200), (P2, -1126.7)):
            changes.append(f"{address + stride * side + 0x34:x}:4:f{x}@{start + 1105}")
    if name.startswith(("launcher-edge", "launcher-far")):
        # 130 apart is 56 source units from the rival's push box, 137 is 60.2.
        half = 65 if name.startswith("launcher-edge") else 68.5
        for side, x in ((P1, -half), (P2, half)):
            changes.append(f"{address + stride * side + 0x34:x}:4:f{x}@{start + 48}")
    folder = root / name
    run(game, folder, None, None, keys, start + case.end + 3, [start + t for t in sorted(marks)], 240, True,
        dict(settings, MVC2_UNLOCK="1", MVC2_POKE=",".join(changes)))
    works = {t: read_works(folder, start + t, symbols) for t in marks}

    def check(actual, expected, label):
        if actual != expected:
            raise AssertionError(f"{name} {label} expected {expected}, got {actual}")

    def bars(t):
        return read_region(folder, start + t, symbols["vs_sys_work"])[METER + (slot & 1)]

    def eye(t):
        return struct.unpack_from("<f", read_region(folder, start + t, symbols["scr_work"]), EYE)[0]

    victim = P1 if slot == P2 else P2
    hero, rival = works[0][slot], works[0][victim]
    check((hero[ID], hero[LOAD_ID], hero[ASSIST], rival[ID]), (VEGA, VEGA, assist, opponent), "draft")
    for tick, group, no in case.poses:
        w = works[tick][slot]
        check((w[ID], w[GROUP], w[SLOT]), (VEGA, group, no), f"pose at {tick}")
    last = works[case.end]
    check(number(last[victim], HEALTH), case.life, "remaining health")
    check(bars(case.end), case.bars, "meter")
    if case.combo:
        t, hits = case.combo
        check(number(works[t][slot & 1], COMBO), hits, f"combo at {t}")
    if name in STRIKES:
        # The tossed fighter falls onto the claw above and just behind Vega:
        # row 98's box spans 41 dots behind to 7 in front and 87 to 153 up.
        # The position is the fighter's feet, so allow 27 dots more below for
        # the body. Damage and hit mark land once, on the strike's first tick.
        # The former arc ended 60 dots in front and 32 up, and fails here.
        t = STRIKES[name]
        held, hit = works[t - 1], works[t]
        facing = 1 if held[slot][DIRECTION] else -1
        behind = (position(held[slot])[0] - position(held[victim])[0]) * facing / DOT_X
        height = (position(held[victim])[1] - position(held[slot])[1]) / DOT_Y
        check(held[victim][ROUTINE], CAUGHT, "fighter held before the strike")
        check((-7 <= behind <= 41, 60 <= height <= 153), (True, True), f"strike place {behind:.0f}, {height:.0f}")

        def hit_marks(tick):
            return read_region(folder, start + tick, symbols["vs_sys_work"])[HIT_MARKS]

        check((number(held[victim], HEALTH) > case.life, hit_marks(t - 1)), (True, 0), "before the strike")
        check((number(hit[victim], HEALTH), hit[victim][DAMAGE_ATTACK], hit_marks(t) > 0),
              (case.life, 33, True), "the strike")
        # Nothing may strike Vega while he holds the rival.
        check([works[t + n][slot][THROW_SAFE] > 0 for n in (-30, -1, 6, PIERCE - 8)], [True] * 4, "protection")
        # The rival stays run through on the claw, then drops.
        feet = [position(works[t + n][victim])[1] / DOT_Y for n in (6, PIERCE - 8, PIERCE + 12)]
        # A KO slows the game, so there the drop comes later.
        check((feet[0] > 50, 0 < feet[0] - feet[1] < 12, name == "bloody-ko" or feet[2] < feet[1] - 40), (True, True, True), f"time on the claw {feet}")
    if name in ("intro-ryu", "mirror"):
        for t in (case.marks[0], -680):
            effects = list(objects(folder, start + t, symbols, "scene_picture"))
            check(len(effects), 0 if t == -680 else 2 if name == "mirror" else 1, f"rose effects at {t}")
            for effect in effects:
                check_square_sprite(effect, "Vega entrance")
    if name.startswith("mask-"):
        for side, w in enumerate(works[51][:2]):
            check(w[LOST], 2 if int(name[-1]) & (1 << side) else 0, f"mask state on side {side}")
    elif name.startswith("gear-"):
        check_gear(name, works)
        drops = list(objects(folder, start + 1080, symbols, "gear_picture"))
        check(len(drops), 2, "detached mask and claw")
        for drop in drops:
            check_square_sprite(drop, "Vega equipment")
        if name == "gear-launcher":
            for t in (1120, 1124):
                check((number(works[t][P1], SPRITE) - 1474) % 4, 3, f"bare stroke picture at {t}")
    elif name.startswith("launcher-"):
        check_launcher(name, works)
    elif place.startswith("air-drop") and case.poses[-1][1:] == (SPECIAL, 12) and DROP_LAND + 1 in marks:
        check_air_drop(name, works, slot, case.life, bars, eye)
    elif place.startswith("free-drop"):
        check_free_drop(name, works, slot, case, bars, eye)
    elif place.startswith("mirage") and name != "mirage-no-bar":
        check_mirage(name, works, slot)
    elif place.startswith("throw-") and 49 in works:
        check_throw(name, works, slot)
    elif name.startswith(("rolling-izuna", "p2-izuna")):
        damage = [number(works[t][victim], HEALTH) for t in (240, 280, 325)]
        check(damage, [2, 1, 1] if name.endswith("-ko") else [133, 122, 111], "intermediate slams")
    elif name == "bloody-ko":
        check(number(works[175][P2], HEALTH), 3, "life before the final strike")
    elif name in ("barcelona-late", "barcelona-right"):
        check(position(works[96][P1])[0] > 0, name == "barcelona-right", "physical wall")
    elif name in ("dash", "dash-pp", "backdash"):
        air, land = (pose[0] for pose in case.poses)
        start_x, floor = position(hero)
        mid_x, height = position(works[air][P1])
        end_x, y = position(works[land][P1])
        travel = -1 if name == "backdash" else 1
        check((height > floor, y, position(last[P1])), (True, floor, (end_x, floor)), "hop and stop")
        check(((mid_x - start_x) * travel > 50, (end_x - mid_x) * travel > 10),
              (True, True), "travel direction")
    elif name == "pushblock":
        check(number(last[P1], HEALTH), LIFE, "blocked hit")
        check(position(works[102][P2])[0] - position(works[66][P2])[0] > 250, True, "advancing guard")
    elif name == "dhc-out":
        check((bars(105), works[180][2][TEAM_TYPE], last[P1][ACTIVE], last[2][ORDER]),
              (2, 6, 0, 0), "second hyper and team order")
    elif name == "back-slash":
        check([position(works[t][P1])[1] > 0 for t in (12, 34, 44)], [True, False, True], "two arcs")
    elif name == "evade":
        check(number(last[P1], HEALTH), LIFE, "evasion")
    elif name in ("slide", "forward-hk", "wall"):
        check(position(last[P1])[0] - position(hero)[0] > 100, True, "horizontal travel")
    elif name in ("snap", "snap-first"):
        requested = 1 if name == "snap-first" else 2
        check([i for i, w in enumerate(last[P2::2]) if w[ACTIVE] and not w[ORDER]], [requested], "forced switch")
    elif name == "tag" or name.startswith("assist-"):
        check((works[150][P1][ACTIVE], works[150][2][ACTIVE]), (0, 1), "outgoing tag")
        check(last[P1][ACTIVE], int(name == "tag"), "return to point or bench")
    elif name == "mirror":
        check(tuple(w[ID] for w in works[0]), (65, 65, 59, 59, 19, 0), "mirror teams")
        check(tuple(works[340][i][ORDER] for i in range(4)), (1, 1, 0, 0), "simultaneous switch")
        for t, seq in ((80, 3), (450, 6)):
            check((works[t][P2][GROUP], works[t][P2][SLOT]), (SPECIAL, seq), f"P2 move at {t}")
    elif slot == 2:
        team_type = {"counter": 3, "dhc": 6}.get(name, 5)
        check(works[case.poses[0][0]][slot][TEAM_TYPE], team_type, "team action")
        check(last[slot][ORDER], int(team_type == 5), "team order after hyper or counter")
        if name == "dhc":
            check((works[155][P1][ID], bars(155)), (KYOSUKE, 2), "first hyper")
    if not name.endswith("-ko") and last[slot][ACTIVE]:
        check((last[slot][GROUP], last[slot][ACTION]), (0, 0), "return to neutral")


def check_board(game, root, symbols, settings):
    for name, rule, unlocked in (("original", 0, "1"), ("locked", ULTIMATE, "0"), ("gold", ULTIMATE, "1")):
        folder = root / name
        run(game, folder, None, None, [MENUS["versus", rule]], 1062, [1060], 150, True,
            dict(settings, MVC2_UNLOCK=unlocked))
        visible = name == "gold"
        check_cell(folder, symbols, visible, visible)
        for routine in ("ef05_main", "sel_cell_main"):
            tiles = [o for o in objects(folder, 1060, symbols, routine) if o[0x21] == VEGA]
            if len(tiles) != int(visible):
                raise AssertionError(f"{name} has {len(tiles)} Vega objects for {routine}")
            if visible and routine == "ef05_main" and struct.unpack_from("<fff", tiles[0], 0x34) != (-47, -114, 156):
                raise AssertionError("Vega left Roll's home cell")


def check_reset(game, root, symbols, settings):
    teams = (((VEGA, 0), (KYOSUKE, 1), (19, 2)), ((VEGA, 2), (KYOSUKE, 1), (0, 0)))
    inputs, last = picks(TRAINING, teams, 1060, CVS2_GRID)
    menu = last + 1370
    events = [TRAINING_MENUS["ultimate"], *inputs, *(f"{last + 60 * j}:b4" for j in range(6)),
              f"{menu}:start", *menu_keys(menu + 50, "down", "down", "down", "b4")]
    address, size = symbols["pl_work"]
    changes = [f"{address + size // 6 * side + LOST:x}:1:3@{menu - 190}" for side in (P1, P2)]
    folder = root / "reset"
    marks = (menu - 205, menu - 95, menu + 1000)
    run(game, folder, None, None, events, marks[-1] + 3, marks, 240, True,
        dict(settings, MVC2_UNLOCK="1", MVC2_STAGE="11", MVC2_POKE=",".join(changes)))
    for tick, lost in zip(marks, (0, 3, 0)):
        for w in read_works(folder, tick, symbols)[:2]:
            if (w[ID], w[ACTIVE], w[LOST], (number(w, SPRITE) - 1474) % 4) != (VEGA, 1, lost, lost):
                raise AssertionError(f"wrong equipment in Training at {tick}")


def check_slides(game, root, symbols, settings):
    """Crouching HK from rest, far from the rival: P1 slides first, then the
    points go back to their marks and P2 slides. Vega must travel at least
    as far as Jill or M. Bison, and at most about 10% further."""
    address, size = symbols["pl_work"]
    stride = size // 6
    windows = ((P1, 4, range(3, 75, 3)), (P2, 84, range(83, 155, 3)))
    travel, smoke = {}, {}
    for fighter in (VEGA, JILL, BISON):
        team = ((fighter, 0), (39, 1), (15, 2))
        keys, last = picks(VERSUS, (team, team), 1060, CVS2_GRID)
        for t in range(last, last + 360, 60):
            keys.extend((f"{t}:b4", f"{t}:p2b4"))
        start = last + 1400
        keys = [MENUS["versus", ULTIMATE], *keys]
        changes = []
        for side, press_at, _ in windows:
            pad = "p2" if side else ""
            keys.extend((f"{start + press_at}:{pad}down", f"{start + press_at}:{pad}b5"))
            changes.extend(f"{address + stride * i + 0x34:x}:4:f{x}@{start + press_at - 3}"
                           for i, x in ((P1, -220), (P2, 220)))
        marks = sorted({0, *windows[0][2], *windows[1][2]})
        folder = root / f"slide-{fighter}"
        run(game, folder, None, None, keys, start + marks[-1] + 3, [start + t for t in marks], 240, True,
            dict(settings, MVC2_UNLOCK="1", MVC2_POKE=",".join(changes)))
        works = {t: read_works(folder, start + t, symbols) for t in marks}
        for side, press_at, ticks in windows:
            first, last_tick = ticks[0], ticks[-1]
            x0, x1 = position(works[first][side])[0], position(works[last_tick][side])[0]
            moved = (x1 - x0) * (-1 if side else 1)
            travel[fighter, side] = moved
            smoke[fighter, side] = sum(len(list(objects(folder, start + t, symbols, "dust_main"))) for t in ticks)
            active = [t for t in ticks[1:] if works[t][side][CG_ATCK] & 0x80 and
                      abs(position(works[t][side])[0] - position(works[t - 3][side])[0]) > 0]
            end = works[last_tick][side]
            print(f"slide {fighter:#04x} P{side + 1}: {moved:.1f} position units ({moved / 1.6666666:.1f} dots), "
                  f"smoke {smoke[fighter, side]}, moving while active at {active}", flush=True)
            resting = position(works[ticks[-2]][side]) == position(end) and (end[GROUP], end[ACTION]) == (0, 0)
            if moved < 50 or not resting or (fighter == VEGA and struct.unpack_from("<f", end, SPEED)[0]):
                raise AssertionError(f"slide {fighter:#04x} P{side + 1} did not slide and stop")
            if number(works[last_tick][side ^ 1], HEALTH) != LIFE or not active:
                raise AssertionError(f"slide {fighter:#04x} P{side + 1} hit the rival or moved only while inactive")
    target = max(travel[f, side] for f in (JILL, BISON) for side in (P1, P2))
    print(f"slide target {target:.1f}; Vega {travel[VEGA, P1]:.1f} and {travel[VEGA, P2]:.1f}", flush=True)
    if abs(travel[VEGA, P1] - travel[VEGA, P2]) > 1 or not all(
            target <= travel[VEGA, side] <= target * 1.1 for side in (P1, P2)):
        raise AssertionError("Vega's slide is outside the Jill and M. Bison range")
    if not all(smoke[VEGA, side] for side in (P1, P2)):
        raise AssertionError("Vega's slide raised no dust")


def main():
    tests = cases()
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("data", type=Path)
    parser.add_argument("--case", action="append", choices=["board", "reset", "slide-distance", "slide-combo", *tests])
    parser.add_argument("--jobs", type=int, choices=range(1, 5), default=2)
    args = parser.parse_args()
    game, data = args.game.resolve(), args.data.resolve()
    if not all((data / "fighters" / f"cvs2_PL{n}_TBL.BIN").is_file() for n in ("08", "24", "25", "2C")):
        parser.error("prepare the CvS2 fighters with Disc Setup first")
    symbols = game_symbols(game / "umvc2", "Global_work", "vs_sys_work", "ef05_main", "sel_cell_main",
                           "scene_picture", "gear_picture", "dust_main", "scr_work")
    settings = dict(MVC2_DATA=str(data), RECOMPLAUNCHER_DATA="", MVC2_STAGE="102", MVC2_STATE_RAM="0c000000-0c000010")

    def exercise(name):
        with tempfile.TemporaryDirectory(prefix=f"vega-{name}-") as temp:
            if name == "board":
                check_board(game, Path(temp), symbols, settings)
            elif name == "reset":
                check_reset(game, Path(temp), symbols, settings)
            elif name == "slide-distance":
                check_slides(game, Path(temp), symbols, settings)
            elif name == "slide-combo":
                check_slide_combo(game, Path(temp), symbols, settings)
            else:
                check_battle(game, Path(temp), symbols, settings, name, tests[name])
        print(f"{name} passed", flush=True)

    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        tasks = [pool.submit(exercise, name) for name in (args.case or ["board", "reset", "slide-distance", "slide-combo", *tests])]
        failures = [str(task.exception()) for task in tasks if task.exception()]
    if failures:
        raise AssertionError("\n".join(failures))


if __name__ == "__main__":
    main()
