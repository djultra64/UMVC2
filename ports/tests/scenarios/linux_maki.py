"""Maki's moves in real local battles, with the same list of checks on both sides.

    python3 -B ports/tests/scenarios/linux_maki.py GAME DATA [--case NAME] [--side 1|2|both] [--jobs N]
    python3 -B ports/tests/scenarios/linux_maki.py GAME DATA --measure [--case NAME]

GAME is an unstripped i386 installation. DATA contains the two prepared
discs. Every fight is picked on the globe and played with two pads on SDL's
dummy driver. The fixtures supply a stage, the meter and, for a few limits,
a fighter's life. Nothing else is written to the game.

The battle is read on every displayed frame, so a check names what has to
happen and in which order instead of the frame where it was once seen.
Damage comes from PL24's attack rows and the engine's formula. It is never
copied from a run. The tag cases also turn the sound on and read its
requests from the log. --measure prints a fight's events and the failed
checks and decides nothing else. It changes no expected value.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import re
import struct
import tempfile
import time
from typing import NamedTuple

from linux_kyosuke import number, objects
from linux_selection import MENUS, TRAINING, ULTIMATE, game_symbols, run
from linux_training_stage import MENUS as TRAINING_MENUS, keys as menu_keys
from linux_ultimate import CVS2_GRID, picks, read_region, read_works
from linux_vega import (ACTION, ACTIVE, ASSIST, COMBO, GROUP, HEALTH, ID, LOAD_ID, METER,
                        ORDER, SLOT, TEAM_TYPE, hold, press)
from linux_yun import DIRECTIONS, team_battle

MAKI, RYU, RUBY, ROLL, KYOSUKE, SERVBOT, SENTINEL = 63, 0, 19, 29, 59, 58, 52
PSYLOCKE, MAGNETO, SHUMA_GORATH = 8, 44, 45
LIFE, REPPU_LIFE = 144, 6

# PLAYER_WORK, beyond the fields that the other scenarios name.
STATE, STEP, HIT, ATTACK, STRUCK, DIRECTION, MOVE = 5, 6, 0x19E, 0x1A1, 0x1A2, 0x1D2, 0x1E9
CAUGHT, STANCE, WALL, RED = 0x1F6, 0x1F9, 0x1FD, 0x424
# A held body as drawn: rot[2], rot_ofs_y and size_top, and the grip (cg_rival's low byte).
TURN, TURN_LIFT, HEIGHT, GRIP_NO = 0x48, 0x4E, 0x13C, 0x150
NORMAL, CATCH, HELD, DAMAGE = range(4)                  # routine_1
JUMP, SUPER_JUMP, DASH, BACK_DASH = 3, 14, 10, 11        # act_st
ROLLING, GUARD, AIR_GUARD, ATTACKING, SPECIAL, SUPER, CHANGE = 17, 18, 19, 20, 21, 29, 28
OWN, NATIVE, EXTRA_POSES, TEAM_POSES = 21, 25, 20, 24    # animation groups
TAG_KICK, TAG_OUT = 42, 43                               # maki_pack.h, in group 25
DOT_X, DOT_Y = 1.6666666, 2.142857                       # a source pixel in the engine's units

# maki_moves.h
(GENKO, HAYAGAKE, TENGU, HASSOU, REPPU, AJISAI, RAKUYO, TESSHIN, TAUNT, COUNTER, SAKA, SNAP,
 AJISAI2, AJISAI3, RAKUYO2, RAKUYO3, TESSHIN2, TESSHIN3, HASSOU_P, CHAIN_GRAB, CHAIN_MISS) = range(21)

# Attack numbers. 0 to 17 are Marvel's normals, then come PL24's own rows.
(LP, MP, HP, LK, MK, HK, LOW_LP, LOW_MP, LAUNCH, LOW_LK, LOW_MK, SWEEP,
 AIR_LP, AIR_MP, AIR_HP, AIR_LK, AIR_MK, AIR_HK, SNAPBACK) = range(19)
AIR_THROW, TAG, ASSIST_SLIDE, CORNER = 121, 122, 123, 124
TENGU_COMBO = 23                                         # MK_TENGU_COMBO, of 32


def row(n):
    return 18 + n


# The power of each PL24 row (byte 8 of its 32), and the share that
# maki_attacks.inc gives its family. Normals keep all of it.
SOURCE = {
    31: 5, 32: 11, 33: 12, 34: 13, 35: 12, 36: 12, 37: 3, 38: 3, 40: 10, 41: 13, 42: 10, 46: 12,
    48: 14, 49: 27, 50: 27, 51: 8, 52: 8, 54: 10, 55: 8, 56: 2, 57: 3, 58: 4, 59: 3, 60: 4, 61: 5,
    62: 12, 63: 4, 64: 4, 65: 11, 66: 6, 67: 6, 68: 2, 69: 2, 70: 2, 71: 5, 72: 5, 73: 5, 74: 11,
    75: 23, 76: 23, 77: 14, 78: 15, 79: 16, 80: 9, 81: 9, 82: 9, 84: 5, 85: 4, 87: 11, 88: 4, 89: 6,
    90: 5, 91: 6, 92: 15, 93: 9, 94: 9, 95: 9, 96: 8, 97: 8, 98: 6, 99: 6, 100: 7,
}
HYPERS = {*range(48, 55), *range(56, 66), *range(71, 77), *range(80, 83), *range(84, 99)}
GRABS = {40, 41, 42, 45, 68, 69, 70, 77, 78, 79, 83}
SPECIALS = {*range(32, 39), 46, 66, 67}
HEAVY_HYPER = {51, 52, 54, 62, 63, 64, *range(88, 93)}
RAKUYO_ROWS = {*range(74, 77), *range(80, 83)}
POWER = {**dict(enumerate((3, 9, 12, 4, 8, 11, 3, 9, 14, 3, 8, 11, 4, 7, 12, 4, 7, 11, 10))),
         **{row(n): power * (145 if n in HEAVY_HYPER else 140 if n in RAKUYO_ROWS else 165 if n in HYPERS
                             else 185 if n in GRABS else 122 if n in SPECIALS else 100) // 100
            for n, power in SOURCE.items()},
         row(39): 18, row(41): 18, row(45): 0, row(83): 6, AIR_THROW: 18, CORNER: 0, TAG: 10, ASSIST_SLIDE: 12}
KINDS = {**{row(n): "special" for n in SPECIALS}, **{row(n): "hyper" for n in HYPERS},
         SNAPBACK: "special", TAG: "special", ASSIST_SLIDE: "special"}

# chrdef.c: dm_hit_rate_tbl, and Ultimate's defense for the rivals used here.
RATES = (
    (32, 32, 32, 32, 30, 28, 26, 24, 16, 14, 12, 10, 8, 6, 4, 2, 1, 1, 1, 1),
    (32, 32, 32, 32, 31, 30, 29, 28, 27, 26, 24, 22, 20, 18, 16, 14, 12, 10, 9, 8),
    (24, 24, 24, 24, 23, 22, 21, 20, 19, 18, 16, 14, 12, 10, 8, 6, 4, 2, 2, 2),
)
DEFENSE = {RUBY: 32, RYU: 32, KYOSUKE: 32, ROLL: 38, SERVBOT: 38, SENTINEL: 26, PSYLOCKE: 36, MAGNETO: 34,
           SHUMA_GORATH: 36}

GRIP = None                                              # a hold counts as a hit and takes no life


def free(attack):
    """A release. The engine takes its damage and does not count it."""
    return ("free", attack)


def tengu(attack):
    """A blow of Tengu Daoshi on a rival whom her air series was already holding up."""
    return ("tengu", attack)


def one_hit(attack, count, life, defense=32, chain=1, share=32):
    """dm_calc at the default damage level, without handicap."""
    power = POWER[attack]
    if not power:
        return 0
    table = RATES[chain] if KINDS.get(attack) == "hyper" else RATES[0]
    value = max(1, power * table[min(count, 19)] / 32)
    return int(max(1, value * defense / 32 * (20 if life <= 19 else 24 if life <= 36 else 32) / 32) * share / 32)


def health_after(hits, life=LIFE, defense=32, chain=1, count=0):
    """Rival's life after a string of blows, and the number of them that count."""
    for hit in hits:
        kind, attack = hit if isinstance(hit, tuple) else ("", hit)
        count += kind != "free"
        if attack is not GRIP:
            life -= one_hit(attack, count, life, defense, chain, TENGU_COMBO if kind == "tengu" else 32)
    return life, count


def chip(attack):
    return max(1, one_hit(attack, 0, LIFE) // 8) if attack in KINDS else 0


def motion(t, path, buttons, side="", pace=5):
    """Numpad directions, then the buttons together with the last. A final 5 waits until the lever is free."""
    names = {**DIRECTIONS, "5": (), "8": ("up",)}
    events = [(t + i * pace, side + key) for i, digit in enumerate(path) for key in names[digit]]
    last = t + (len(path) - 1) * pace + (5 - pace if path.endswith("5") else 0)
    return events + [(last, side + {"p": "b1", "P": "b2", "k": "b4", "K": "b5"}[b]) for b in buttons]


class Case(NamedTuple):
    inputs: list
    end: int
    moves: tuple = ()      # every special and hyper she starts, in order, and no other
    poses: tuple = ()      # animation group and number, in order, others allowed in between
    hits: tuple = ()       # blows on the rival
    guards: tuple = ()     # blows that the rival blocks
    cost: int = 0          # life Maki loses, or None where the rival strikes her
    bars: int = 3
    never: tuple = ()      # poses she must not show
    meter: int = 3
    rival: int = RUBY
    assist: int = 0
    second: bool = False   # Maki starts as the first reserve
    partner: int = RYU     # the DHC cases need somebody with a hyper on 236KK
    team: bool = False     # partners strike too, so life and combo have their own checks
    sound: bool = False    # play the sound and log its requests


def cases():
    close = hold(1, 48, "right")                         # ends in contact, 41 source pixels between centres
    together = press(51, "up", "p2up")
    stand, low = ("p2right",), ("p2right", "p2down")
    run_in = motion(5, "236", "k")
    back_run = motion(5, "214", "k")
    to_wall = hold(1, 54, "left") + press(45, "up", "left")
    tag = press(5, "b1", "b4")
    knee = ((GRIP,) + (row(69),) + (row(70),) * 5 + (row(70), free(row(68))))
    target = close + press(52, "b1") + press(61, "b1") + press(74, "b2")
    series = (close + press(52, "down", "b2") + hold(60, 17, "up") +
              [(78 + i * 12, "b" + key) for i, key in enumerate("14142")])
    # A14 and the super jump have separate Marvel variants in this image.
    launch_pose = (9, 2)
    series_poses = (launch_pose, (11, 3), (12, 3), (11, 4), (12, 4), (11, 5))
    series_hits = (LAUNCH, AIR_LP, AIR_LK, AIR_MP, AIR_MK, AIR_HP)
    dhc = close + press(56, "down") + press(59, "right") + press(62, "b4", "b5")
    slide, hop = (row(37), GRIP, free(row(42))), (row(38), GRIP, row(41), free(row(83)))

    def own(*numbers):
        return tuple((OWN, n) for n in numbers)

    def native(*numbers):
        return tuple((NATIVE, n) for n in numbers)

    def medium(path, button, heavy):
        # A held heavy and a new light. Her first heavy misses before the rival walks in.
        return hold(3, 113, heavy) + hold(28, 55, "p2left") + motion(92, path, button)

    result = {
        # Movement
        "dash": Case(press(2, "right") + press(10, "right"), 70, poses=((2, 0), (2, 2))),
        "dash-pp": Case(press(2, "b1", "b2", "right"), 70, poses=((2, 0), (2, 2))),
        "backdash": Case(press(2, "left") + press(10, "left"), 70, poses=((2, 1), (2, 3))),
        "taunt": Case(press(2, "taunt"), 130, (TAUNT,), ((20, 6), (OWN, 58))),

        # Normals, then Marvel's launcher and air series
        "recovery": Case(press(2, "b1") + press(45, "b2") + press(110, "b4") + press(150, "b5") +
                         press(205, "down", "b1") + press(245, "down", "b2") + press(295, "down", "b4") +
                         press(335, "down", "b5"), 400, poses=(*native(1, 5, 7, 11, 12), launch_pose, *native(15, 17))),
        "air-neutral": Case([e for i, b in enumerate(("b1", "b2", "b4", "b5"))
                             for e in press(5 + i * 75, "up") + press(17 + i * 75, b)], 310,
                            poses=native(18, 20, 21, 23)),
        "air-diagonal": Case([e for i, (b, x) in enumerate((("b1", "left"), ("b2", "right"), ("b4", "left"),
                                                          ("b5", "right")))
                              for e in press(5 + i * 75, "up", x) + press(17 + i * 75, b)], 310,
                             poses=native(24, 26, 27, 29)),
        "close-lp": Case(close + press(52, "b1"), 120, poses=native(1), hits=(LP,)),
        "close-lk": Case(close + press(52, "b4"), 120, poses=native(6), hits=(LK,)),
        "close-hk": Case(close + press(52, "b5"), 150, poses=native(10), hits=(HK,)),
        "low-string": Case(close + press(52, "down", "b4") + press(62, "down", "b4") + press(74, "down", "b5"),
                           220, poses=native(15, 16, 17), hits=(LOW_LK, LOW_MK, SWEEP)),
        "low-stand-guard": Case(close + press(52, "down", "b4") + hold(51, 50, *stand), 130,
                                poses=native(15), hits=(LOW_LK,)),
        "low-low-guard": Case(close + press(52, "down", "b4") + hold(51, 50, *low), 130,
                              poses=native(15), guards=(LOW_LK,)),
        "launcher-low": Case(close + press(52, "down", "b2") + hold(1, 60, "p2down"), 200, poses=(launch_pose,),
                             hits=(LAUNCH,)),
        "launcher": Case(close + press(52, "down", "b2"), 200, poses=(launch_pose,), hits=(LAUNCH,)),
        "series": Case(series, 290, poses=series_poses, hits=series_hits),
        "series-small": Case(series, 290, poses=series_poses, hits=series_hits, rival=SERVBOT),
        "series-roll": Case(series, 290, poses=series_poses, hits=series_hits, rival=ROLL),
        "series-kick": Case(series[:-1] + press(126, "b5"), 290, poses=(*series_poses[:-1], (12, 5)),
                            hits=(*series_hits[:-1], AIR_HK), rival=SERVBOT),
        "series-big": Case(series, 290, poses=series_poses, hits=series_hits, rival=SENTINEL),
        "jump-low-guard": Case(hold(1, 2, "right") + press(32, "up", "right") + press(64, "b2") +
                               hold(45, 60, *low), 170, poses=native(26), hits=(AIR_HP,)),

        # Target chain, its two ends and the elbow
        "chain-kick": Case(target + press(92, "b5"), 200, poses=native(1, 31, 32, 33),
                           hits=(LP, row(31), row(99), row(100))),
        "chain-grab": Case(target + press(100, "down", "b2"), 240, (CHAIN_GRAB,),
                           (*native(1, 31, 32), (OWN, 1)), (LP, row(31), row(99), GRIP, free(row(40)))),
        "chain-grab-soon": Case(target + press(93, "down", "b2"), 240, (CHAIN_GRAB,),
                                (*native(1, 31, 32), (OWN, 1)), (LP, row(31), row(99), GRIP, free(row(40)))),
        "chain-guard": Case(target + hold(51, 60, *stand), 170, poses=native(1, 31),
                            guards=(LP, row(31), row(99)), never=own(1)),
        "chain-miss": Case(press(52, "b1") + press(61, "b1") + press(74, "b2") + press(92, "b5"), 180,
                           poses=native(1), never=native(31, 32, 33)),
        "elbow": Case(hold(1, 13, "right") + press(32, "up", "right") + press(52, "down", "b1", "b2"), 140,
                      poses=native(30), hits=(row(55),)),
        "elbow-low-guard": Case(hold(1, 13, "right") + press(32, "up", "right") + press(52, "down", "b1", "b2") +
                                hold(45, 60, *low), 140, poses=native(30), hits=(row(55),)),
        "elbow-neutral": Case(close + press(51, "up") + press(74, "down", "b1", "b2"), 140, poses=native(30),
                              hits=(row(55),)),

        # Throws
        "toss-forward": Case(close + press(52, "right", "b2"), 220, poses=((15, 0),),
                             hits=(GRIP, free(row(39)))),
        "toss-back": Case(close + press(52, "left", "b2"), 220, poses=((15, 0),), hits=(GRIP, free(row(39)))),
        "knees": Case(close + press(52, "right", "b5"), 300, poses=((15, 1), (OWN, 54)), hits=knee),
        "knees-last-life": Case(close + press(52, "right", "b5"), 300, poses=((15, 1), (OWN, 54)), team=True),
        "knees-escape": Case(close + press(52, "right", "b5") +
                             [(t, "p2" + "b1 left b4 right".split()[i % 4]) for i, t in enumerate(range(60, 200, 3))],
                             340, poses=((15, 1), (OWN, 54)), team=True),
        "throw-air": Case(close + press(51, "up", "p2up") + press(65, "right", "b2"), 200, poses=((15, 2),),
                          hits=(GRIP, free(AIR_THROW))),

        # Genko and its cancels
        "genko-lp": Case(close + motion(52, "236", "p"), 190, (GENKO,), own(5), (row(32),)),
        "genko-mp": Case(medium("236", "p", "b2"), 230, (GENKO,), own(6), (row(33),)),
        "genko-hp": Case(close + motion(52, "236", "P"), 190, (GENKO,), own(7), (row(34),)),
        "genko-miss": Case(motion(5, "236", "P"), 90, (GENKO,), own(7)),
        "genko-guard": Case(close + motion(52, "236", "P") + hold(51, 60, *stand), 180, (GENKO,), own(7),
                            guards=(row(34),)),
        "genko-release": Case(hold(3, 60, "b2") + motion(53, "236", ""), 165, (GENKO,), own(7)),
        # One button let go on the frame the other goes down is no pair: the special, and no bar
        "genko-swap": Case(hold(3, 60, "b1") + motion(53, "236", "P"), 165, (GENKO,), own(7), never=own(49, 50, 51)),
        "hayagake-swap": Case(hold(3, 60, "b4") + motion(53, "236", "K"), 190, (HAYAGAKE,), own(11, 12),
                              never=own(40, 41, 42)),
        "rakuyo-swap": Case(hold(3, 60, "b1") + motion(53, "214", "P"), 165, never=own(3)),
        "hp-genko": Case(close + press(52, "b2") + motion(55, "236", "P"), 220, (GENKO,),
                         (*native(4), *own(7)), (HP, row(34))),
        "genko-ajisai": Case(close + motion(52, "236", "P") + motion(69, "236", "pP"), 340, (GENKO, AJISAI),
                             own(7, 49), (row(34), *map(row, (56, 58, 59, 60, 65))), bars=2),
        "genko-miss-cancel": Case(motion(5, "236", "P") + motion(22, "236", "pP"), 120, (GENKO,), own(7)),

        # Reppu Kyaku: one blow throws the rival out of the whirl
        "reppu": Case(close + press(56, "b4", "b5"), 200, (REPPU,), own(8, 9, 10), (row(35),), cost=REPPU_LIFE),
        "reppu-miss": Case(press(5, "b4", "b5"), 130, (REPPU,), own(8, 9, 10), cost=REPPU_LIFE),
        "reppu-guard": Case(close + press(56, "b4", "b5") + hold(55, 70, *stand), 200, (REPPU,), own(8, 9, 10),
                            guards=(row(35), row(36)), cost=REPPU_LIFE),
        "reppu-last": Case(press(5, "b4", "b5"), 130, (REPPU,), own(8, 9, 10), cost=REPPU_LIFE),
        "reppu-denied": Case(press(5, "b4", "b5"), 130),
        "reppu-split": Case(press(5, "b4") + press(8, "b5"), 130),

        # The runs. Every choice of kick, both turns and nobody's kick
        "run-stop": Case(run_in + press(40, "b4"), 110, (HAYAGAKE,), own(11, 12)),
        "run-idle": Case(run_in, 130, (HAYAGAKE,), own(11, 12)),
        "run-slide": Case(run_in + press(46, "b4", "b5"), 200, (HAYAGAKE,), own(11, 13, 19, 20, 21), slide),
        "run-slide-uneven": Case(run_in + press(46, "b4") + press(47, "b5"), 200, (HAYAGAKE,),
                                 own(11, 13, 19, 20, 21), slide),
        "run-slide-stand-guard": Case(run_in + press(46, "b4", "b5") + hold(30, 45, *stand), 200, (HAYAGAKE,),
                                      own(11, 13, 19, 20, 21), slide),
        "run-slide-low-guard": Case(run_in + press(46, "b4", "b5") + hold(30, 60, *low), 160, (HAYAGAKE,),
                                    own(11, 13), guards=(row(37),), never=own(19)),
        "run-hop": Case(run_in + press(50, "b5"), 200, (HAYAGAKE,), own(11, 14, 16, 17, 18), hop),
        "run-hop-low-guard": Case(run_in + press(34, "b5") + hold(30, 60, *low), 200, (HAYAGAKE,),
                                  own(11, 14, 16, 17, 18), hop),
        "run-hop-stand-guard": Case(run_in + press(50, "b5") + hold(30, 70, *stand), 200, (HAYAGAKE,),
                                    own(11, 14, 15), guards=(row(38),), never=own(16)),
        "run-turn": Case(run_in + motion(35, "214", "K"), 160, (HAYAGAKE, SAKA), own(11, 61, 60)),
        "run-struck": Case(run_in + press(36, "p2b2"), 160, (HAYAGAKE,), own(11), cost=None),
        "saka-stop": Case(back_run + press(35, "b4"), 100, (SAKA,), own(61, 60)),
        "saka-jump": Case(back_run + press(35, "b4", "b5"), 180, (SAKA,), (*own(61, 63), (1, 7))),
        "saka-jump-back": Case(back_run + press(35, "b5"), 180, (SAKA,), (*own(61, 64), (1, 8))),
        "saka-turn": Case(back_run + motion(26, "236", "K") + press(70, "b4"), 160, (SAKA, HAYAGAKE),
                          own(61, 62, 12)),

        # In the air and off the wall
        "tengu-miss": Case(press(30, "up") + motion(33, "4123", "P", pace=4), 130, (TENGU,), native(39)),
        "wall-none": Case(press(30, "up") + motion(35, "214", "k"), 120, never=own(25, 29)),
        "hassou-lk": Case(to_wall + motion(58, "214", "k"), 150, (HASSOU,), own(29, 30)),
        "hassou-hk-miss": Case(to_wall + motion(58, "214", "K"), 160, (HASSOU,), own(25, 26)),
        "hassou-mk-miss": Case(to_wall + hold(1, 80, "b5") + motion(58, "214", "k"), 160, (HASSOU,),
                               own(25, 26)),
        "hassou-lp": Case(to_wall + motion(58, "214", "p"), 170, (HASSOU_P,), (*own(29), (1, 1))),
        "hassou-hp-miss": Case(to_wall + motion(58, "214", "P"), 170, (HASSOU_P,), own(27, 28)),

        # Meter rules
        "super-last-bar": Case(close + motion(52, "236", "pP"), 300, (AJISAI,), own(49),
                               tuple(map(row, (56, 58, 59, 60, 65))), bars=0, meter=1),
        "super-no-meter": Case(close + motion(52, "236", "pP"), 190, (GENKO,), own(7), (row(34),),
                               bars=0, meter=0),
        "ajisai-pp": Case(close + motion(52, "236", "pP"), 300, (AJISAI,), own(49),
                          tuple(map(row, (56, 58, 59, 60, 65))), bars=2),
        "tesshin-kk": Case(close + motion(52, "236", "kK") + press(115, "b4"), 300, (TESSHIN,), own(40, 43, 46),
                           tuple(map(row, (96, 97, 98))), bars=2),
        "rakuyo-pp": Case(close + motion(52, "214", "pP"), 340, (RAKUYO,),
                          own(3, 31, 32, 33, 34, 35), (GRIP, row(80), row(80), free(row(74))), bars=2),

        # The full motions of old, with one button: the special at their end or nothing, and never a bar
        "double-qcf-lp": Case(close + motion(52, "236236", "p"), 200, (GENKO,), own(5), (row(32),)),
        "double-qcf-hp": Case(close + motion(52, "236236", "P"), 200, (GENKO,), own(7), (row(34),)),
        "double-qcf-lk": Case(motion(5, "236236", "k"), 150, (HAYAGAKE,), own(11, 12), never=own(40)),
        "double-qcb-lp": Case(motion(5, "214214", "p"), 130, never=own(3)),
        "double-qcb-hp": Case(motion(5, "214214", "P"), 130, never=own(3)),
        "double-qcb-air": Case(press(30, "up") + motion(33, "214214", "p", pace=4), 130, never=own(38, 39)),

        # Supers that miss, are blocked or must not kill too soon. The pair goes down on frame 77 of
        # those that start in contact.
        "ajisai-miss": Case(hold(1, 30, "p2right") + motion(50, "236", "pP"), 280, (AJISAI,), own(49, 52), bars=2),
        "ajisai-guard": Case(close + motion(67, "236", "pP") + hold(70, 200, *stand), 360, (AJISAI,), own(49, 52),
                             guards=tuple(map(row, (56, 58, 59, 60, 65))), bars=2),
        "tesshin-idle": Case(motion(20, "236", "kK"), 220, (TESSHIN,), own(40, 65), bars=2, never=own(43)),
        "tesshin-guard": Case(close + motion(67, "236", "kK") + press(125, "b4") + hold(70, 100, *stand), 280,
                              (TESSHIN,), own(40, 43, 46), guards=tuple(map(row, (96, 97, 98))), bars=2),
        "rakuyo-miss": Case(motion(20, "214", "pP"), 180, (RAKUYO,), own(3), bars=2, never=own(31)),
        "rakuyo-jumped": Case(close + motion(67, "214", "pP") + press(73, "p2up"), 260, (RAKUYO,), own(3),
                              bars=2, never=own(31)),
        "rakuyo-ko": Case(close + motion(67, "214", "pP"), 300, (RAKUYO,), own(3, 31, 32, 33, 34),
                          bars=2, team=True),
        "ajisai-ko": Case(close + motion(67, "236", "pP"), 330, (AJISAI,), own(49), bars=2, team=True),

        # Team play
        "snap": Case(close + press(55, "down") + press(58, "right") + press(61, "b6"), 260, (SNAP,), native(34),
                     (SNAPBACK,), bars=2),
        "tag": Case(tag + press(200, "b1", "b4"), 380, poses=((20, 8), (20, 9)), team=True),
        "counter": Case(hold(0, 75, "right") + hold(82, 11, "left") + press(86, "p2b2") + press(94, "down") +
                        press(97, "b3"), 260, (COUNTER,), own(55, 56, 57), (row(66),), bars=2, second=True),
        "dhc-in": Case(dhc + motion(155, "236", "pP"), 420, (AJISAI,), own(49), bars=1, second=True, team=True,
                       partner=KYOSUKE),
        "dhc-one-button": Case(dhc + motion(153, "236236", "P"), 440, bars=2, second=True, team=True,
                               partner=KYOSUKE),
        "dhc-out": Case(close + motion(67, "236", "pP") + press(160, "down") + press(163, "right") +
                        press(166, "b4", "b5"), 440, (AJISAI,), own(49), bars=1, team=True, partner=KYOSUKE),
        "pushblock": Case(hold(1, 50, "p2left") + hold(40, 55, "left") + press(53, "p2b2") +
                          press(66, "b1", "b2"), 140, poses=((5, 3),)),
        "guard-low": Case(hold(1, 50, "p2left") + hold(40, 50, "left", "down") + press(53, "p2down", "p2b5"), 150),
        "guard-air": Case(hold(1, 50, "p2left") + press(52, "up", "p2up") + hold(57, 45, "left") +
                          press(66, "p2b2"), 160),
        "mirror": Case(run_in + motion(5, "214", "k", "p2") + motion(22, "214", "K"), 160, (HAYAGAKE, SAKA),
                       own(11, 61), rival=MAKI),
    }
    # One bar each. The two and three bar versions belong to the computer: see test_maki_cpu.c.
    result["ajisai-1"] = Case(close + motion(67, "236", "pP"), 370, (AJISAI,), own(49, 52),
                              tuple(map(row, (56, 58, 59, 60, 65))), bars=2)
    result["tesshin-1"] = Case(close + motion(67, "236", "kK") + press(125, "b4"), 330, (TESSHIN,), own(40, 43, 46),
                               tuple(map(row, (96, 97, 98))), bars=2)
    result["rakuyo-1"] = Case(close + motion(67, "214", "pP"), 420, (RAKUYO,), own(3, 31, 32, 33, 34, 35),
                              (GRIP, row(80), row(80), free(row(74))), bars=2)
    # HP with a direction is a throw in reach of one, so let go of the lever first.
    result["rakuyo-air-1"] = Case(close + together + motion(62, "2145", "pP", pace=4), 440, (RAKUYO,),
                                  ((OWN, 39), *own(32, 33, 34, 35)), (GRIP, row(80), row(80), free(row(48))), bars=2)
    for level in range(3):
        # The medium needs a heavy held since before they meet, or the same button is a toss.
        late = 45 if level == 1 else 0
        grab = close + together + motion(54, "41235", "P" if level == 2 else "p", pace=4)
        result[f"tengu-{'lmh'[level]}p"] = Case([(t + late, key) for t, key in grab] +
                                               (hold(1, 125, "b2") if late else []), 260 + late, (TENGU,),
                                               ((NATIVE, 37 + level) if level else (OWN, 4), *own(22, 23, 24)),
                                               (GRIP, row(71 + level), row(77 + level), free(row(45))))
        result[f"assist-{level}"] = Case(tag + hold(168, 34, "right") + press(200, "b3"), 400,
                                        ((GENKO,), (REPPU,), (HAYAGAKE,))[level], own((6, 8, 13)[level]),
                                        assist=level, team=True)
        result[f"team-{level}"] = Case(close + press(57, "b3", "b6"), 420, (TESSHIN if level == 1 else AJISAI,),
                                      own(40 if level == 1 else 49), bars=0, assist=level, team=True)
    # The reverse spin ends in the regular air grab motion. Neither
    # direction may call Rakuyo with just one punch.
    for name, turn, button in (("spin-lp", ("up", "right", "down", "left"), "b1"),
                               ("spin-back-hp", ("up", "left", "down", "right"), "b2")):
        spin = [(50 + i * 4, key) for i, key in enumerate(turn * 2)]
        result[name] = Case(spin + press(83, button), 190, (TENGU,) if button == "b2" else (), never=own(3, 38, 39))
    for name in ("ajisai", "tesshin"):
        for size, rival in (("tiny", SERVBOT), ("short", ROLL)):
            result[f"{name}-1-{size}"] = result[f"{name}-1"]._replace(rival=rival)
    result["snap-first"] = result["snap"]._replace(inputs=close + press(55, "down") + press(58, "right") +
                                                  press(61, "b3"))
    result["snap-small"] = result["snap"]._replace(rival=SERVBOT)
    for which, source, tick in (("air", "throw-air", 73), ("knees", "knees", 60), ("toss", "toss-forward", 60)):
        throw = result[source]
        result[f"tech-{which}"] = Case(throw.inputs + hold(tick-3, 12, "p2left") + press(tick, "p2b2"),
                                      250, poses=throw.poses[:1], team=True)
    result["tech-last"] = result["tech-air"]
    # Repeat the grips against the screen edge. Move both characters there
    # with real inputs so their facing and the camera follow the approach.
    edge = hold(1, 300, "right") + hold(1, 300, "p2right")
    for name in ("throw-air", "knees", "toss-forward", "toss-back", "rakuyo-1", "rakuyo-air-1", "tengu-hp"):
        original = result[name]
        commands = [(t + 266, key) for t, key in original.inputs if t >= 51]
        result[f"corner-{name}"] = original._replace(inputs=edge + commands, end=720)
    struggle = [(t, ("b1", "left", "b4", "right")[i % 4]) for i, t in enumerate(range(60, 223, 3))]
    result["knees-mash"] = result["knees"]._replace(inputs=result["knees"].inputs + struggle, team=True)
    # Enter a motion without pressing a button in the first DHC window.
    # Starting another Double Genei Kick must leave Maki in reserve.
    result["delay-clear"] = Case(close + motion(52, "236", "kK") + motion(204, "236", "") +
                                 motion(372, "236", "kK"), 660, partner=KYOSUKE, second=True, team=True, bars=1)
    for name, keys in (("stand", stand), ("low", low)):
        slide_call = result["assist-2"]
        result[f"assist-{name}"] = slide_call._replace(inputs=slide_call.inputs + hold(205, 120, *keys))
    for i in range(3):
        # Ruby hits the point fighter just as the assist attacks. Genko
        # and the slide can be stopped, Reppu protects Maki at startup.
        assist = result[f"assist-{i}"]
        attack = press(222, "p2down", "p2b2") if i == 2 else press(222, "p2b2")
        result[f"intercept-{i}"] = assist._replace(inputs=assist.inputs + attack, end=450, cost=None)
    result["dhc-grab"] = Case(result["rakuyo-1"].inputs + motion(146, "236", "kK"), 490, (RAKUYO,),
                              own(3, 31, 32), partner=KYOSUKE, team=True, bars=1)
    # An incoming enemy assist can stop the throw before it begins, but
    # cannot dislodge the victim during the invulnerable part of a hold.
    result["knees-interrupted"] = Case(result["knees"].inputs + press(17, "p2b3"), 270, cost=None)
    result["knees-protected"] = result["knees"]._replace(inputs=result["knees"].inputs + press(35, "p2b3"))
    result["tengu-protected"] = result["tengu-hp"]._replace(inputs=result["tengu-hp"].inputs + press(49, "p2b6"))
    # Two buttons with the lever back are a throw beside a rival, but the command comes first.
    result["rakuyo-air-pp"] = Case(close + together + motion(54, "214", "pP"), 440, (RAKUYO,),
                                   own(38, 39, 32, 33, 34, 35), (GRIP, row(80), row(80), free(row(48))), bars=2)
    # Both walk to the end of the stage. A heavy held from the start gives the medium and no jumping normal.
    corner = hold(1, 300, "left") + hold(1, 300, "p2left")
    leave = press(318, "up", "left")
    result["hassou-mk"] = Case(corner + leave + hold(1, 350, "b5") + motion(328, "214", "k"), 450, (HASSOU,),
                               own(25, 26), (row(46),))
    result["hassou-mk-low-guard"] = Case(result["hassou-mk"].inputs + hold(316, 60, *low), 450, (HASSOU,),
                                         own(25, 26), (row(46),))
    result["hassou-mp"] = Case(corner + hold(302, 12, "p2right") + leave + hold(1, 350, "b2") +
                               motion(328, "214", "p"), 490, (HASSOU_P, HAYAGAKE), own(27, 16, 17, 18),
                               (GRIP, row(41), free(row(83))))
    # The same hold on the biggest body. Jumping beside her, Roll and Servbot pass under the
    # grab. Roll is held after the series below. Servbot stays out of reach there too.
    result["tengu-hp-big"] = result["tengu-hp"]._replace(rival=SENTINEL)
    # The hop throw at the end of the stage leaves the rival down for a low kick, the launcher and the
    # series. Up and forward: the wall pushes her back, and a straight jump falls short.
    held_blows = (GRIP, tengu(row(73)), tengu(row(79)), free(row(45)))
    hop_low = (row(38), GRIP, row(41), free(CORNER), LOW_LK, LAUNCH)
    hop_run = edge + motion(316, "236", "K") + press(338, "b5")
    hop_route = (hop_run + press(442, "down", "b4") + press(456, "down", "b2") + hold(464, 17, "up", "right") +
                 [(464 + t, "b" + key) for t, key in zip((18, 30, 42, 54), "1414")])
    hop_poses = (*own(11, 14, 16, 17, 18), *native(15), *series_poses)
    result["hop-corner"] = Case(hop_route + press(530, "b2"), 720, (HAYAGAKE,), hop_poses,
                                (*hop_low, *series_hits[1:]))
    result["hop-corner-tengu"] = Case(hop_route + motion(521, "4123", "P", pace=3), 760, (HAYAGAKE, TENGU),
                                      (*hop_poses[:-1], (NATIVE, 39), *own(22, 23, 24)),
                                      (*hop_low, *series_hits[1:-1], *held_blows))
    # The rival may still roll away from the floor, and the low kick meets nobody.
    result["hop-corner-roll"] = Case(hop_run + press(442, "down", "b4") + press(456, "down", "b2") +
                                     press(413, "p2left") + press(417, "p2left", "p2down") +
                                     press(421, "p2down") + press(425, "p2b1"),
                                     600, (HAYAGAKE,), own(11, 14, 16, 17, 18), (*hop_low[:4],))
    # In the open the same buttons find a rival who has already recovered.
    result["hop-open"] = Case(run_in + press(50, "b5") + press(155, "down", "b4") + press(169, "down", "b2"), 330,
                              (HAYAGAKE,), own(11, 14, 16, 17, 18), hop)
    # Tengu Daoshi ends the air series. The rival still reels from the medium kick.
    ender = series[:-1] + motion(117, "4123", "P", pace=3)
    ender_poses = (*series_poses[:-1], (NATIVE, 39), *own(22, 23, 24))
    ender_hits = (*series_hits[:-1], *held_blows)
    result["series-tengu"] = Case(ender, 340, (TENGU,), ender_poses, ender_hits)
    result["series-tengu-short"] = result["series-tengu"]._replace(rival=ROLL)
    # Struck in the air, these three carry only the second of their four body boxes.
    for name, rival in (("psylocke", PSYLOCKE), ("magneto", MAGNETO), ("shuma", SHUMA_GORATH)):
        result[f"series-tengu-{name}"] = result["series-tengu"]._replace(rival=rival)
    # Asked again while she holds, and again before landing from a miss: one per jump.
    result["series-tengu-twice"] = result["series-tengu"]._replace(inputs=ender + motion(150, "4123", "P", pace=3))
    result["tengu-twice"] = Case(press(30, "up") + motion(33, "4123", "P", pace=4) + motion(50, "4123", "P", pace=4),
                                 130, (TENGU,), native(39))
    # Out, in, out and in again. Each second tag takes the other pose and line.
    turns = tag + press(195, "b1", "b4") + press(385, "b1", "b4") + press(575, "b1", "b4")
    turn_poses = ((TEAM_POSES, 0), (EXTRA_POSES, 8), (EXTRA_POSES, 9), (NATIVE, TAG_OUT), (NATIVE, TAG_KICK),
                  (EXTRA_POSES, 9))
    result["tag-turns"] = Case(turns, 760, poses=turn_poses, team=True, sound=True)
    result["tag-turns-ruby"] = result["tag-turns"]._replace(partner=RUBY)
    return result


class Frame(NamedTuple):
    t: int
    works: list
    battle: bytes
    screen: bytes


def mirrored(events):
    swap = {"left": "right", "right": "left"}
    for t, key in events:
        rival = key.startswith("p2")
        name = key[2:] if rival else key
        yield t, ("" if rival else "p2") + swap.get(name, name)


def teams(case, side):
    rival = {MAKI: ((MAKI, 1), (RUBY, 0), (SENTINEL, 0))}.get(case.rival, ((case.rival, 0), (39, 0), (15, 0)))
    if case.second:
        own = ((case.partner, 0), (MAKI, case.assist), (KYOSUKE if case.partner == RYU else RYU, 2))
    else:
        own = ((MAKI, case.assist), (case.partner, 0), (KYOSUKE if case.partner == RYU else RYU, 2))
    return (rival, own) if side else (own, rival)


def position(work):
    return struct.unpack_from("<ff", work, 0x34)


def watch(game, folder, symbols, settings, keys, start, first, last, changes):
    """Play and read every frame. Only one dump stays on disk at a time. Returns the frames and the log."""
    marks = list(range(start + first, start + last + 1))
    options = dict(settings, MVC2_UNLOCK="1", MVC2_POKE=",".join(changes))
    frames = []
    with ThreadPoolExecutor(1) as pool:
        job = pool.submit(run, game, folder, None, None, keys, marks[-1] + 3, marks, 600, True, options)
        for mark, after in zip(marks, (*marks[1:], None)):
            following = folder / f"state_{after}.txt"
            while not job.done() and (after is None or not following.exists()):
                time.sleep(0.005)
            if job.done():
                job.result()
            frames.append(Frame(mark - start, read_works(folder, mark, symbols),
                                read_region(folder, mark, symbols["vs_sys_work"]),
                                read_region(folder, mark, symbols["scr_work"])))
            (folder / f"state_{mark}.bin").unlink()
            (folder / f"state_{mark}.txt").unlink()
        log = job.result()
    return frames, log


def spans(frames, test):
    """First and last tick of every uninterrupted run of frames that pass test."""
    found, begin, last = [], None, None
    for f in frames:
        if test(f):
            begin = f.t if begin is None else begin
            last = f.t
        elif begin is not None:
            found.append((begin, last))
            begin = None
    return found + ([(begin, last)] if begin is not None else [])


class Report:
    def __init__(self, name):
        self.name, self.failures = name, []
        self.log, self.start, self.notes = "", 0, []   # the game's log, the fight's first frame, measurements

    def check(self, actual, wanted, label):
        if actual != wanted:
            self.failures.append(f"{self.name} {label}: {actual!r}, expected {wanted!r}")

    def true(self, condition, label):
        if not condition:
            self.failures.append(f"{self.name} {label}")


def describe(frames, me, foe, side):
    """One line for every frame where something changes."""
    last, lines = None, []
    for f in frames:
        a, b = f.works[me], f.works[foe]
        state = (*(a[n] for n in (ACTIVE, STATE, ACTION, MOVE, STEP, GROUP, SLOT, ORDER, ATTACK, WALL)),
                 *(b[n] for n in (STATE, ACTION, GROUP, SLOT)), number(a, HEALTH), number(b, HEALTH),
                 number(a, COMBO), f.battle[METER + side])
        if state != last:
            (x, y), (u, v) = position(a), position(b)
            lines.append(
                f"{f.t:5} on{a[0]} r{a[STATE]} act{a[ACTION]:<2} mv{a[MOVE]:<2}.{a[STEP]:<2} "
                f"{a[GROUP]:>2}:{a[SLOT]:<3}at{a[ATTACK]:<3} ({x:6.0f},{y:4.0f}) w{a[WALL]} | "
                f"r{b[STATE]} act{b[ACTION]:<2} {b[GROUP]:>2}:{b[SLOT]:<3}({u:6.0f},{v:4.0f}) by{b[STRUCK]:<3} | "
                f"{number(a, HEALTH):3}/{number(b, HEALTH):<3} hit{number(a, COMBO):<2} "
                f"bar{f.battle[METER + side]} ord{a[ORDER]}")
        last = state
    return lines


def check_poses(report, case, frames, me):
    seen = []
    for f in frames:
        pose = (f.works[me][GROUP], f.works[me][SLOT])
        if not seen or seen[-1] != pose:
            seen.append(pose)
    rest = iter(seen)
    for wanted in case.poses:
        if wanted not in rest:
            report.true(False, f"never reached {wanted} in {case.poses}, saw {seen}")
            break
    for pose in case.never:
        report.true(pose not in seen, f"showed {pose}")


def check_battle(report, name, case, frames, side):
    me, foe = side + 2 * case.second, side ^ 1
    first, last = frames[0], frames[-1]
    hero = first.works[me]
    report.check((hero[ID], hero[LOAD_ID], hero[ASSIST], first.works[foe][ID]),
                 (MAKI, MAKI, case.assist, case.rival), "draft")
    report.check(first.battle[METER + side], case.meter, "starting meter")

    moves = []
    for f in frames:
        w = f.works[me]
        # A step with no act of its own never starts a move.
        if w[ACTIVE] and w[STATE] == NORMAL and w[ACTION] in (SPECIAL, SUPER):
            if not moves or moves[-1] != w[MOVE]:
                moves.append(w[MOVE])
    report.check(tuple(moves), case.moves, "moves")
    check_poses(report, case, frames, me)
    report.check(last.battle[METER + side], case.bars, "meter")

    life = number(last.works[foe], HEALTH)
    if not case.team:
        wanted, count = health_after(case.hits, defense=DEFENSE.get(case.rival, 32))
        if case.guards:
            chips = [chip(a) for a in case.guards]
            floor = LIFE - (sum(chips) if len(chips) > 1 else chips[0])
            # Push back may take the rival out of reach of a string. Never of its first blow.
            report.true(floor <= life <= LIFE - chips[0],
                        f"blocked damage left {life}, from {floor} to {LIFE - chips[0]}")
            report.true(any(f.works[foe][ACTION] == GUARD for f in frames), "nothing was blocked")
        else:
            report.check(life, wanted, "rival's life")
        report.check(max(number(f.works[me], COMBO) for f in frames), count, "hits")
        if not case.hits:
            report.true(all(f.works[foe][STATE] == NORMAL for f in frames), "rival was struck or held")
    if case.cost is not None and name != "reppu-last":
        report.check(number(last.works[me], HEALTH), LIFE - case.cost if name != "reppu-denied" else REPPU_LIFE,
                     "Maki's life")

    # Everyone free, the camera handed back, nobody left in a hold.
    if not name.endswith("-ko"):
        for label, w in (("Maki", last.works[me]), ("rival", last.works[foe])):
            if w[ACTIVE]:
                report.check((w[STATE], w[ACTION], w[GROUP]), (NORMAL, 0, 0), f"{label} back to neutral")
        report.check(last.screen[1:3], bytes(2), "camera mode")
    name = name.removeprefix("corner-")
    extra = EXTRA.get(name) or EXTRA.get(name.rsplit("-", 1)[0])
    if extra:
        extra(report, name, case, frames, me, foe, side)


# ---- what a single number cannot say --------------------------------------------------------------------------

def travel(frames, me, side):
    sign = -1 if side else 1
    return [(f.t, sign * (position(f.works[me])[0] - position(frames[0].works[me])[0])) for f in frames]


def check_step(report, name, case, frames, me, foe, side):
    act, sign = (BACK_DASH, -1) if name == "backdash" else (DASH, 1)
    steps = spans(frames, lambda f: f.works[me][ACTION] == act)
    report.check(len(steps), 1, "number of steps")
    way = [sign * x for _, x in travel(frames, me, side)]
    report.true(way[-1] > 60 and min(way) > -12, f"travelled {way[-1]:.0f}")
    report.check(position(frames[-1].works[me])[1], position(frames[0].works[me])[1], "landing height")


# Source length in ticks of A1, A5... The fight runs 1.25 ticks in a frame.
RECOVERY = {1: 15, 5: 50, 7: 19, 11: 34, 12: 15, 14: 31, 15: 16, 17: 38}


def check_recovery(report, name, case, frames, me, foe, side):
    for pose, ticks in RECOVERY.items():
        busy = spans(frames, lambda f: (f.works[me][ACTION], f.works[me][GROUP], f.works[me][SLOT]) ==
                     ((ATTACKING, 9, 2) if pose == 14 else (ATTACKING, NATIVE, pose)))
        length = [b - a + 1 for a, b in busy]
        report.true(len(length) == 1 and abs(length[0] - ticks * 0.8) <= 2,
                    f"normal {pose} lasts {length} frames, source {ticks * 0.8:.1f}")


def check_whiff(report, name, case, frames, me, foe, side):
    busy = spans(frames, lambda f: f.works[me][ACTION] == SPECIAL)
    length = [b - a + 1 for a, b in busy]
    report.true(len(length) == 1 and abs(length[0] - 52 * 0.8) <= 2, f"Genko lasts {length} frames, source 41.6")
    report.true(travel(frames, me, side)[-1][1] > 20, "Genko did not advance")


def check_taunt(report, name, case, frames, me, foe, side):
    gauge = [number(f.battle, METER - 4 + 2 * (side ^ 1)) for f in frames]
    report.check(gauge[-1] - gauge[0], 21, "rival's gauge")


def check_reppu(report, name, case, frames, me, foe, side):
    life = [number(f.works[me], HEALTH) for f in frames]
    start = spans(frames, lambda f: f.works[me][MOVE] == REPPU and f.works[me][ACTION] == SPECIAL)
    if name == "reppu-last":
        report.check((life[0], life[-1]), (REPPU_LIFE + 1, 1), "life before and after")
    elif name == "reppu-denied":
        report.check((life[0], min(life)), (REPPU_LIFE, REPPU_LIFE), "life before and lowest")
        report.true(any(f.works[me][ACTION] == ATTACKING for f in frames), "two kicks gave no normal either")
    elif name == "reppu-split":
        report.true(any(f.works[me][ACTION] == ATTACKING for f in frames), "no kick came out")
    elif start:
        # Paid at once, before anything can touch.
        paid = next(i for i, n in enumerate(life) if n < LIFE)
        report.true(abs(frames[paid].t - start[0][0]) <= 1, f"paid at {frames[paid].t}, began at {start[0][0]}")
        report.check(len(set(life)), 2, "separate payments")


def check_run(report, name, case, frames, me, foe, side):
    way = dict(travel(frames, me, side))
    if name in ("run-turn", "saka-turn"):
        second = case.moves[1]
        turns = spans(frames, lambda f: f.works[me][MOVE] == second and f.works[me][ACTION] == SPECIAL)
        if not turns:
            return
        begin, end = turns[0]
        gain = (way[end] - way[begin]) * (-1 if second == SAKA else 1)
        report.true(gain > 100, f"second run covered {gain:.0f}")
        facing = {f.works[me][DIRECTION] for f in frames if f.t <= end}
        report.check(len(facing), 1, "facings during the turn")
    elif name in ("run-idle", "run-stop"):
        running = spans(frames, lambda f: (f.works[me][GROUP], f.works[me][SLOT]) == (OWN, 11))
        report.check(len(running), 1, "runs")
        if running and name == "run-idle":
            report.true(abs(running[0][1] - running[0][0] + 1 - 48) <= 2,
                        f"ran for {running}, sixty ticks are 48 frames")
        report.true(max(way.values()) > 100, "she did not run")
    elif name == "run-struck":
        report.true(number(frames[-1].works[me], HEALTH) < LIFE, "the run was not stopped")
        hurt = spans(frames, lambda f: f.works[me][STATE] == DAMAGE)
        later = [f for f in frames if hurt and f.t > hurt[-1][1]]
        report.true(hurt and not any(f.works[me][ACTION] == SPECIAL for f in later), "the run went on after the blow")


def check_saka(report, name, case, frames, me, foe, side):
    way = travel(frames, me, side)
    report.true(min(x for _, x in way) < -60, "she did not run back")
    if name == "saka-turn":
        check_run(report, name, case, frames, me, foe, side)
    if "jump" in name:
        air = spans(frames, lambda f: f.works[me][ACTION] == SUPER_JUMP)
        report.check(len(air), 1, "super jumps")
        if air:
            path = [x for t, x in way if air[0][0] <= t <= air[0][1]]
            report.true(path[-1] - path[0] > 200 if name == "saka-jump" else path[-1] <= path[0] + 1,
                        f"super jump covered {path[-1] - path[0]:.0f}")
            report.true(max(position(f.works[me])[1] for f in frames) > 250, "too low for a super jump")


def check_wall(report, name, case, frames, me, foe, side):
    begin = next((i for i, f in enumerate(frames) if f.works[me][ACTION] == SPECIAL), None)
    if begin is None:
        return
    before = [f.works[me] for f in frames[max(begin - 3, 0):begin + 1]]
    report.true(all(w[STANCE] == 2 for w in before) and any(w[WALL] for w in before),
                "left from somewhere but the wall")
    x = [a for _, a in travel(frames, me, side)]
    gain = x[-1] - x[begin]
    if name == "hassou-lk":
        report.true(abs(gain) < 10, f"the light kick falls straight down, not {gain:.0f}")
    elif name != "hassou-mk":
        # The medium dives steeply and the others fly, but only the light kick falls on the spot.
        report.true(gain > (30 if name == "hassou-mk-miss" else 100), f"only {gain:.0f} away from the wall")


def check_side(report, name, case, frames, me, foe, side):
    """A hold: the rival obeys it from the grip to the release, once."""
    held = spans(frames, lambda f: f.works[foe][STATE] == HELD)
    report.check(len(held), 1, "holds")
    lives = [number(f.works[foe], HEALTH) for f in frames]
    report.true(all(a >= b for a, b in zip(lives, lives[1:])), "rival's life went up")


def body(work):
    """Where a body stands, and its bottom and top as drawn. A half-turned body turns about a point the lift
    above its feet, so its feet end up twice the lift above them and its head a body's height lower."""
    x, y = position(work)
    turned = struct.unpack_from("<i", work, TURN)[0] & 0xFFFF
    lift = struct.unpack_from("<h", work, TURN_LIFT)[0]
    height = work[HEIGHT] * DOT_Y
    if turned == 0x8000 and lift < 0:
        top = y - 2 * lift * DOT_Y
        return x, top - height, top
    return x, y, y + height


# Every air grip holds the body within 40 source pixels across, and the
# bodies overlap by far more than 8 pixels in height. A half-turned body
# left a body's height too high overlapped her by none.
REACH, OVERLAP = 48, 8


def check_air_hold(report, name, case, frames, me, foe, side):
    """Held off the floor: the body overlaps hers on every frame, and keeps its place by her while the grip stays."""
    check_side(report, name, case, frames, me, foe, side)
    held = [f for f in frames if f.works[foe][STATE] == HELD and not f.works[foe][CAUGHT]]
    report.true(held, "never held")
    seen, apart, slips, last = [], [], [], None
    for f in held:
        a, b = f.works[me], f.works[foe]
        (mx, mlo, mhi), (vx, vlo, vhi) = body(a), body(b)
        overlap = (min(mhi, vhi) - max(mlo, vlo)) / DOT_Y
        across = abs(vx - mx) / DOT_X
        seen.append(f"{f.t}:{a[GRIP_NO]}/{overlap:.0f}/{across:.0f}")
        if overlap < OVERLAP or across > REACH:
            apart.append(f"{f.t} grip {a[GRIP_NO]}: {overlap:.0f} high, {across:.0f} across")
        grip = (a[GRIP_NO], b[GROUP], b[SLOT], struct.unpack_from("<i", b, TURN)[0])
        offset = (vx - mx, vlo - mlo)
        if last and last[0] == grip and max(abs(p - q) for p, q in zip(last[1], offset)) > 1.0:
            slips.append(f.t)
        last = (grip, offset)
    report.check(apart[:6], [], "frames apart from her")
    report.check(slips, [], "frames where the body trailed her grip")
    report.notes.append("held (frame:grip/overlap/across) " + " ".join(seen))


ANIM_FRAME = 0x154                                       # cg_adrs


def check_tengu_once(report, name, case, frames, me, foe, side):
    """One Tengu Daoshi a jump. Its animation never starts over."""
    def tengu(f):
        return f.works[me][ACTION] == SPECIAL and f.works[me][MOVE] == TENGU
    report.check(len(spans(frames, tengu)), 1, "Tengu Daoshi")
    places = [struct.unpack_from("<I", f.works[me], ANIM_FRAME)[0] for f in frames if tengu(f)]
    moved = next((i for i, a in enumerate(places) if a != places[0]), len(places))
    report.true(places[0] not in places[moved:] if places else False, "Tengu Daoshi started over")
    if name != "tengu-twice":
        check_air_hold(report, name, case, frames, me, foe, side)
        # The catch took the rival out of hit stun in the air.
        first = next((i for i, f in enumerate(frames) if f.works[foe][STATE] == HELD), 0)
        before = frames[first - 1].works[foe] if first else None
        report.true(before and before[STATE] == DAMAGE and before[STANCE] == 2, "rival was not reeling in the air")


def check_knees(report, name, case, frames, me, foe, side):
    check_side(report, name, case, frames, me, foe, side)
    count = max(number(f.works[me], COMBO) for f in frames)
    lives = [number(f.works[foe], HEALTH) for f in frames]
    knees = (GRIP, row(69), *(row(70),) * (count - 2), free(row(68)))
    if name == "knees-last-life":
        # No knee kills. Only the kick that lets go may.
        released = next(f.t for f in frames if f.works[foe][CAUGHT] == 1 and f.works[foe][STATE] == HELD)
        report.check(min(number(f.works[foe], HEALTH) for f in frames if f.t < released - 1), 1, "life in her hands")
        report.check(lives[-1], 0, "life after the release")
    elif name == "knees-escape":
        report.true(3 <= count < 8, f"{count} hits against a rival who struggles, 8 without")
        report.check(lives[-1], health_after(knees)[0], "rival's life")
    elif name == "knees-mash":
        report.true(count > 8, f"{count} hits with extra inputs, 8 without")
        report.check(lives[-1], health_after(knees)[0], "rival's life")


def check_hop(report, name, case, frames, me, foe, side):
    """Only the end of the stage changes the release, once. A rival who rolls or recovers ends the combo."""
    held = spans(frames, lambda f: f.works[foe][STATE] == HELD)
    report.check(len(held), case.hits.count(GRIP), "holds")
    freed = {f.works[foe][STRUCK] & 127 for f in frames} & {CORNER, row(83)}
    report.check(freed, {row(83) if name == "hop-open" else CORNER}, "release")
    hits = [number(f.works[me], COMBO) for f in frames]
    report.check(hits[-1], 0, "hits at the end")
    if name == "hop-corner-roll":
        report.true(any(f.works[foe][ACTION] == ROLLING for f in frames), "the rival did not roll")


def check_toss(report, name, case, frames, me, foe, side):
    check_side(report, name, case, frames, me, foe, side)
    # The damage falls in one piece, after the hold.
    lives = [number(f.works[foe], HEALTH) for f in frames]
    report.check(sorted(set(lives)), [LIFE - POWER[row(39)], LIFE], "steps of the damage")


def check_payment(report, name, case, frames, me, foe, side):
    """The bar goes at the flash, before the first blow, and only one."""
    bars = [f.battle[METER + side] for f in frames]
    paid = next((i for i, b in enumerate(bars) if b != bars[0]), None)
    struck = next((i for i, f in enumerate(frames) if number(f.works[foe], HEALTH) < LIFE), len(frames))
    report.true(paid is not None and paid < struck, "struck before paying")
    report.check(len(set(bars)), 2, "payments")


def check_ko(report, name, case, frames, me, foe, side):
    lives = [number(f.works[foe], HEALTH) for f in frames]
    report.check(lives[-1], 0, "rival's life")
    if name == "rakuyo-ko":
        dead = next((f for f in frames if not number(f.works[foe], HEALTH)), None)
        report.check(min(n for n in lives if n), 1, "life before the fall")
        report.true(dead and dead.works[me][STEP] >= 9, "the walls must not kill")


# maki_seq in fighter_audio.c: the sequences of her tag lines, then MvC2's common sounds.
LINES = {0x05: 9, 0x06: 10, 0x07: 12, 0x0C: 15, 0x19: 27}
WHOOSH, FALLS = 50, (52, 53)


def requests(report, side):
    """Her lines and her side's common sounds from the log: (frame of the fight, "line" or "common", number)."""
    found = []
    for code, frame in re.findall(r"sound: request ([0-9A-F]{8}) \(frame (\d+)\)", report.log):
        code, t = int(code, 16), int(frame) - report.start
        if code & 0xFFFF == 0x74A9 + side and code >> 16 in LINES:
            found.append((t, "line", LINES[code >> 16]))
        elif code & 0xFFFF == 0x3CA9 + side:
            found.append((t, "common", code >> 16))
    return found


def tag_times(frames, w):
    """Frames of each tag in, from the jump to control, and each tag out, with its gesture's share.
    A tag in starts on the last pose of the leap away, so only the gesture tells them apart."""
    ins, outs = [], []
    for begin, end in spans(frames, lambda f: f.works[w][ACTIVE] and f.works[w][ACTION] == CHANGE):
        inside = [f.works[w] for f in frames if begin <= f.t <= end]
        gesture = sum(1 for x in inside if (x[GROUP], x[SLOT]) in ((TEAM_POSES, 0), (NATIVE, TAG_OUT)))
        if gesture:
            outs.append((end - begin + 1, gesture))
        else:
            ins.append(end - begin + 1)
    return ins, outs


def check_tag_turns(report, name, case, frames, me, foe, side):
    """Every second tag takes the other pose and line, each with its sounds, as long as the partner's."""
    orders = [f.works[me][ORDER] for f in frames]
    report.check([o for i, o in enumerate(orders) if not i or o != orders[i - 1]], [0, 1, 0, 1, 0], "places in the team")
    sounds = [s for s in requests(report, side) if s[0] >= 0]
    report.check([n for _, kind, n in sounds if kind == "line"], [9, 27, 15, 10, 27, 12], "her tag lines")

    def near(t, numbers):
        return any(abs(u - t) <= 2 and kind == "common" and n in numbers for u, kind, n in sounds)
    cries = [t for t, kind, n in sounds if kind == "line" and n == 27]
    report.true(cries and all(near(t, (WHOOSH,)) for t in cries), "a leap away without its whoosh")
    poses = [(f.t, f.works[me][GROUP], f.works[me][SLOT]) for f in frames]
    landings = [t for (t, *p), (_, *q) in zip(poses[1:], poses) if p == [EXTRA_POSES, 9] and q != p]
    report.check(len(landings), 2, "landings")
    report.true(all(near(t, FALLS) for t in landings), "a landing without its sound")
    mine, partner = tag_times(frames, me), tag_times(frames, me + 2)
    # 26 ticks of gesture are 20.8 frames.
    report.true(len(mine[1]) == 2 and all(19 <= g <= 23 for _, g in mine[1]), f"her gestures {mine[1]}")
    report.true(len(mine[0]) == 2 and partner[0] and all(abs(n - partner[0][0]) <= 6 for n in mine[0]),
                f"her tags in last {mine[0]} frames, her partner's {partner[0]}")
    report.notes.append(f"Maki in {mine[0]} out (total, gesture) {mine[1]}; partner in {partner[0]} out {partner[1]}")
    report.notes.append("sounds " + " ".join(f"{t}:{kind[0]}{n}" for t, kind, n in sounds))


def check_tag(report, name, case, frames, me, foe, side):
    orders = [f.works[me][ORDER] for f in frames]
    report.check((orders[0], max(orders), orders[-1]), (0, 1, 0), "place in the team")
    report.check(number(frames[-1].works[foe], HEALTH), LIFE - 20, "two tag blows")
    report.check(number(frames[-1].works[me], HEALTH), LIFE, "Maki's life")


def check_assist(report, name, case, frames, me, foe, side):
    called = [f for f in frames if f.t > 200 and f.works[me][ACTIVE]]
    report.true(called and all(f.works[me][ORDER] == 1 for f in called), "she came in on point")
    report.check((frames[-1].works[me][ACTIVE], frames[-1].works[me][ORDER]), (0, 1), "back on the bench")
    blow = (row(33), row(35), ASSIST_SLIDE)[case.assist]
    expected = LIFE - 10 - chip(blow) if name == "assist-low" else health_after((blow,), LIFE - 10)[0]
    report.check(number(frames[-1].works[foe], HEALTH), expected, "rival's life")
    # Pulling back triggers the pre-guard animation even when a low kick
    # gets through. The attack's contact flags distinguish hit from block.
    contacts = {f.works[me][HIT] & 0x81 for f in called if f.works[me][ATTACK] == blow and f.works[me][HIT] & 0x80}
    report.check(contacts, {0x81 if name == "assist-low" else 0x80}, "assist hit or block")
    report.true(not any(f.works[foe][STATE] == HELD for f in frames), "a partner's call held the rival")
    report.check(number(frames[-1].works[me], HEALTH), LIFE, "a call costs no life")


def check_team(report, name, case, frames, me, foe, side):
    blows = {f.works[me][ATTACK] for f in frames if f.works[me][ACTION] == SUPER and f.works[me][ATTACK]}
    wanted = (96, 97, 98) if case.assist == 1 else (56, 58, 59, 60, 65)
    report.check(blows, set(map(row, wanted)), "her own share of the team hyper")
    report.true(number(frames[-1].works[foe], HEALTH) < LIFE, "nobody touched the rival")
    report.check([frames[-1].works[side + 2 * i][ORDER] for i in range(3)], [0, 1, 2], "team order")


def check_intercept(report, name, case, frames, me, foe, side):
    called = [f.works[me] for f in frames if f.t > 200 and f.works[me][ACTIVE]]
    report.true(called and all(w[ORDER] == 1 for w in called), "missing reserve")
    report.true(any(f.works[side + 2][STATE] == DAMAGE for f in frames if f.t > 200), "point fighter escaped")
    if case.assist == 1:
        check_assist(report, name, case, frames, me, foe, side)
        return
    report.true(any(w[STATE] == DAMAGE and number(w, HEALTH) < LIFE for w in called), "reserve was not hit")
    report.check((frames[-1].works[me][ACTIVE], frames[-1].works[me][ORDER]), (0, 1), "back on the bench")
    report.check(number(frames[-1].works[foe], HEALTH), LIFE - 10, "only the tag hit")


def check_enemy_call(report, name, case, frames, me, foe, side):
    reserve = foe + (4 if name.startswith("tengu") else 2)
    report.true(any(f.works[reserve][ACTIVE] for f in frames), "rival did not call an assist")
    if name == "knees-interrupted":
        report.true(any(f.works[me][STATE] == DAMAGE for f in frames), "did not take damage before the throw")
    else:
        check_side(report, name, case, frames, me, foe, side)
        report.true(any(f.works[foe][STATE] == HELD and f.works[reserve][ACTIVE] for f in frames),
                    "assist never on screen with captured rival")


def check_dhc(report, name, case, frames, me, foe, side):
    bars = [f.battle[METER + side] for f in frames]
    report.check(sorted(set(bars), reverse=True), [3, 2, case.bars], "each hyper pays for itself")
    if name in ("dhc-out", "dhc-grab"):
        if name == "dhc-grab":
            check_side(report, name, case, frames, me, foe, side)
            incoming = [f for f in frames if f.works[side + 2][ACTION] == SUPER]
            report.true(incoming and all(f.works[foe][STATE] != HELD for f in incoming),
                        "rival still held during partner's hyper")
        report.check((frames[-1].works[me][ACTIVE], frames[-1].works[me][ORDER], frames[-1].works[side + 2][ORDER]),
                     (0, 2, 0), "rotation")
        return
    mine = [f for f in frames if f.works[me][ACTION] == SUPER and f.works[me][ACTIVE]]
    report.true(mine and all(f.works[me][TEAM_TYPE] == 6 for f in mine[:4]), "did not come in through a DHC")
    report.check(frames[-1].works[me][ORDER], 0, "Maki on point")
    rows = {row(n) for n in (56, 58, 59, 60, 65)}
    landed = {f.works[foe][STRUCK] & 127 for f in mine if f.works[foe][STATE] == DAMAGE}
    report.true(rows <= landed, f"blows that landed: {sorted(landed)}, expected {sorted(rows)}")


def check_counter(report, name, case, frames, me, foe, side):
    entry = [f for f in frames if f.works[me][MOVE] == COUNTER and f.works[me][ACTION] == SPECIAL]
    report.true(entry and entry[0].works[me][TEAM_TYPE] == 3, "not a variable counter")
    report.check((frames[-1].works[me][ORDER], number(frames[-1].works[me], HEALTH)), (0, LIFE), "order and life")


def check_snap(report, name, case, frames, me, foe, side):
    requested = 1 if name == "snap-first" else 2
    members = frames[-1].works[foe::2]
    report.check([i for i, w in enumerate(members) if w[ACTIVE] and not w[ORDER]], [requested], "forced change")


def check_tech(report, name, case, frames, me, foe, side):
    target = [f.works[foe] for f in frames]
    report.true(any(w[STATE] == HELD and w[7] == 4 for w in target), "no pending escape")
    report.true(any(w[ACTION] == 27 for w in target), "escape did not happen")
    report.check({number(w, HEALTH) for w in target}, {3 if name == "tech-last" else LIFE}, "life during escape")


def check_delay_clear(report, name, case, frames, me, foe, side):
    supers = spans(frames, lambda f: f.works[side][ACTION] == SUPER)
    report.check(len(supers), 2 if name == "delay-clear" else 1, "point hypers")
    report.true(all(not f.works[me][ACTIVE] and f.works[me][ORDER] == 1 for f in frames), "unrequested DHC")


def check_guarding(report, name, case, frames, me, foe, side):
    act = AIR_GUARD if name == "guard-air" else GUARD
    blocked = spans(frames, lambda f: f.works[me][ACTION] == act and f.works[foe][HIT] & 1)
    report.true(blocked, "she blocked nothing")
    if name == "pushblock" and blocked:
        begin = blocked[0][0]
        gap = {f.t: abs(position(f.works[foe])[0] - position(f.works[me])[0]) for f in frames}
        report.true(max(gap.values()) - gap[begin] > 250, f"pushed only {max(gap.values()) - gap[begin]:.0f}")


def check_mirror(report, name, case, frames, me, foe, side):
    other = {f.works[foe][MOVE] for f in frames if f.works[foe][ACTION] == SPECIAL}
    report.check(other, {HAYAGAKE}, "moves of the other Maki")


EXTRA = {
    **dict.fromkeys(("dash", "dash-pp", "backdash"), check_step), "recovery": check_recovery,
    "genko-miss": check_whiff, "taunt": check_taunt, "mirror": check_mirror,
    **dict.fromkeys(("reppu", "reppu-miss", "reppu-last", "reppu-denied", "reppu-split"), check_reppu),
    **dict.fromkeys(("run-idle", "run-stop", "run-turn", "run-struck"), check_run),
    **dict.fromkeys(("saka-stop", "saka-jump", "saka-jump-back", "saka-turn"), check_saka),
    **dict.fromkeys(("hassou-lk", "hassou-hk-miss", "hassou-mk-miss", "hassou-lp", "hassou-hp-miss"), check_wall),
    **dict.fromkeys(("knees", "knees-escape", "knees-last-life"), check_knees),
    **dict.fromkeys(("toss-forward", "toss-back"), check_toss),
    **dict.fromkeys(("throw-air", "hassou-mp"), check_side),
    **dict.fromkeys(("hop-open", "hop-corner", "hop-corner-roll"), check_hop),
    **dict.fromkeys(("tengu-lp", "tengu-mp", "tengu-hp", "tengu-hp-big", "rakuyo-1", "rakuyo-air-1",
                     "rakuyo-air-pp"), check_air_hold),
    **dict.fromkeys(("series-tengu", "series-tengu-short", "series-tengu-psylocke", "series-tengu-magneto",
                     "series-tengu-shuma", "series-tengu-twice", "tengu-twice"), check_tengu_once),
    **dict.fromkeys(("tag-turns", "tag-turns-ruby"), check_tag_turns),
    **dict.fromkeys(("ajisai-1", "tesshin-1", "ajisai-pp", "tesshin-kk", "super-last-bar"), check_payment),
    "rakuyo-ko": check_ko, "ajisai-ko": check_ko, "tag": check_tag, "snap": check_snap, "counter": check_counter,
    "tech": check_tech, "delay-clear": check_delay_clear, "dhc-one-button": check_delay_clear,
    **dict.fromkeys(("dhc-in", "dhc-out", "dhc-grab"), check_dhc),
    **dict.fromkeys(("knees-interrupted", "knees-protected", "tengu-protected"), check_enemy_call),
    "intercept": check_intercept,
    "assist": check_assist, **{f"team-{i}": check_team for i in range(3)},
    **dict.fromkeys(("pushblock", "guard-low", "guard-air"), check_guarding),
}


def fixtures(name, case, side, symbols, start):
    address, size = symbols["pl_work"]
    stride = size // 6

    def life(index, value):
        # Both bars, so a red bar cannot restore it.
        base = address + stride * index
        return [f"{base + HEALTH:x}:2:{value}@{start - 2}", f"{base + RED:x}:2:{value}@{start - 2}"]

    changes = [f"{symbols['vs_sys_work'][0] + METER:x}:2:{case.meter * 257}@{start - 30}"]
    if name in ("reppu-last", "reppu-denied"):
        changes += life(side, REPPU_LIFE + (name == "reppu-last"))
    if name.endswith("-ko") or name in ("knees-last-life", "tech-last"):
        changes += life(side ^ 1, 9 if name.endswith("-ko") else 3)
    return changes


def fight(game, root, symbols, settings, name, case, side, measure):
    keys, start = team_battle(teams(case, side))
    events = mirrored(case.inputs) if side else case.inputs
    keys.extend(f"{start + t}:{key}" for t, key in events)
    if case.sound:
        settings = dict(settings, MVC2_SOUND="1", MVC2_SNDLOG="1")
    frames, log = watch(game, root / "fight", symbols, settings, keys, start, 0, case.end,
                        fixtures(name, case, side, symbols, start))
    report = Report(f"{name} P{side + 1}")
    report.log, report.start = log, start
    check_battle(report, name, case, frames, side)
    if measure:
        print("\n".join((f"== {name} P{side + 1}", *describe(frames, side + 2 * case.second, side ^ 1, side),
                         *report.notes)), flush=True)
    return report.failures


def check_reset(game, root, symbols, settings):
    """Reset Training in the middle of a hold, then fight on."""
    pair = (((MAKI, 0), (KYOSUKE, 1), (RYU, 2)), ((MAKI, 2), (RUBY, 1), (RYU, 0)))
    inputs, last = picks(TRAINING, pair, 1060, CVS2_GRID)
    menu = last + 1510
    after = menu + 1000
    # Rakuyo has the dummy in the air when the menu opens.
    ahead = menu - 160
    events = [TRAINING_MENUS["ultimate"], *inputs, *(f"{last + 60 * j}:b4" for j in range(6)),
              *(f"{ahead + t}:{key}" for t, key in hold(1, 48, "right") + motion(67, "214", "pP")),
              f"{menu}:start", *menu_keys(menu + 50, "down", "down", "down", "b4"),
              *(f"{after + t}:{key}" for t, key in motion(10, "236", "P"))]
    changes = [f"{symbols['vs_sys_work'][0] + METER:x}:1:3@{ahead - 10}"]
    folder = root / "reset"
    marks = (ahead - 5, menu - 5, after, after + 40, after + 110)
    run(game, folder, None, None, events, marks[-1] + 3, marks, 300, True,
        dict(settings, MVC2_UNLOCK="1", MVC2_STAGE="11", MVC2_POKE=",".join(changes)))
    report = Report("reset")
    works = {t: read_works(folder, t, symbols)[:2] for t in marks}
    camera = {t: read_region(folder, t, symbols["scr_work"])[1:3] for t in marks}
    for t in marks:
        report.check([(w[ID], w[ACTIVE]) for w in works[t]], [(MAKI, 1)] * 2, f"fighters at {t - menu}")
    held = works[marks[1]]
    report.check((held[0][MOVE], held[1][STATE]), (RAKUYO, HELD), "hold before the menu")
    report.true(any(camera[marks[1]]), "camera free during the hold")
    fresh, start = works[after], works[marks[0]]
    report.check([(w[STATE], w[ACTION], number(w, HEALTH)) for w in fresh], [(NORMAL, 0, LIFE)] * 2, "after the reset")
    report.check(camera[after], bytes(2), "camera after the reset")
    places = [[round(position(w)[0]) for w in pair] for pair in (fresh, start)]
    report.check(*places, "places after the reset")
    again = works[marks[3]][0]
    report.check((again[ACTION], again[MOVE]), (SPECIAL, GENKO), "command after the reset")
    report.check([(w[STATE], w[ACTION]) for w in works[marks[4]]], [(NORMAL, 0)] * 2, "end")
    return report.failures


def check_board(game, root, symbols, settings):
    """Check the two rulesets with a fresh profile and the unlock override."""
    report = Report("board")
    # Home-board positions and the two open corners. A missing addition
    # must leave its own partner in place even if the other swap is live.
    vega = 65
    home = {SERVBOT: (-77, -114, 143), ROLL: (-47, -114, 156)}
    for name, rule, unlock in (("original", 0, "1"), ("locked", ULTIMATE, "0"), ("all", ULTIMATE, "1"),
                               ("no-maki", ULTIMATE, "1"), ("no-vega", ULTIMATE, "1")):
        folder = root / name
        opts = dict(settings, MVC2_UNLOCK=unlock)
        want = dict(home)
        if name in ("no-maki", "no-vega"):
            partial = root / f"{name}-files"
            partial.mkdir()
            missing = "PL24" if name == "no-maki" else "PL08"
            for group in ("fighters", "sounds"):
                for source in (Path(settings["MVC2_DATA"]) / group).glob("cvs2_*"):
                    if missing not in source.name:
                        (partial / source.name[5:]).symlink_to(source)
            opts["MVC2_CVS2_FILES"] = str(partial)
        if name in ("all", "no-vega"):
            want[MAKI], want[SERVBOT] = home[SERVBOT], (-103, 113, 126)
        if name in ("all", "no-maki"):
            want[vega], want[ROLL] = home[ROLL], (-103, -113, 126)
        events, steps = [MENUS["versus", rule]], {}
        if name == "all":
            # Bring both cursors to Vega from the initial centre cells, then
            # cross both edges of the board and come back to the two guests.
            events += ["1060:left", "1060:p2left", "1076:p2left"]
            for i, key in enumerate(("down", "down", "down", "down", "left", "left", "down", "up", "right", "right")):
                t = 1100 + i * 24
                events.extend((f"{t}:{key}", f"{t}:p2{key}"))
                if i >= 3:
                    steps[t + 20] = (vega, MAKI, ROLL, SERVBOT, ROLL, MAKI, vega)[i-3]
        marks = [1060, *steps]
        run(game, folder, None, None, events, marks[-1] + 2, marks, 240, True, opts)
        for routine, depth in (("ef05_main", 0), ("sel_cell_main", 0.5)):
            tiles = list(objects(folder, 1060, symbols, routine))
            for fighter in (MAKI, vega, SERVBOT, ROLL):
                actual = [struct.unpack_from("<fff", o, 0x34) for o in tiles if o[0x21] == fighter]
                if name == "locked" and fighter in home:
                    continue  # native unlocks depend on the fresh save
                expected = []
                if fighter in want:
                    x, y, z = want[fighter]
                    expected.append((x, y, z + depth))
                report.check(actual, expected, f"{name} {routine} {fighter}")
        for t, fighter in steps.items():
            sel = read_region(folder, t, symbols["sel_w"])
            report.check(tuple(sel[0x30:0x32]), (fighter + 1,) * 2, f"cursor focus at {t}")
            report.check(tuple(w[LOAD_ID] for w in read_works(folder, t, symbols)[:2]),
                         (fighter,) * 2, f"selected fighters at {t}")
    return report.failures


def main():
    tests = cases()
    alone = {"board": check_board, "reset": check_reset}
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("game", type=Path)
    parser.add_argument("data", type=Path)
    parser.add_argument("--case", action="append", choices=[*alone, *tests], metavar="NAME",
                        help="may be repeated: " + ", ".join([*alone, *tests]))
    parser.add_argument("--side", choices=("1", "2", "both"), default="both")
    parser.add_argument("--jobs", type=int, choices=range(1, 9), default=2)
    parser.add_argument("--measure", action="store_true", help="print the events of each fight, pass or fail")
    args = parser.parse_args()
    game, data = args.game.resolve(), args.data.resolve()
    if not all((data / "fighters" / f"cvs2_PL{n}_TBL.BIN").is_file() for n in ("08", "24", "25", "2C")):
        parser.error("prepare the CvS2 fighters with Disc Setup first")
    symbols = game_symbols(game / "umvc2", "Global_work", "vs_sys_work", "scr_work", "sel_cell_main", "ef05_main", "sel_w")
    settings = dict(MVC2_DATA=str(data), RECOMPLAUNCHER_DATA="", MVC2_STAGE="102", MVC2_RDTHREADS="1",
                    MVC2_STATE_RAM="0c000000-0c000010")
    sides = {"1": (0,), "2": (1,), "both": (0, 1)}[args.side]

    def exercise(name, side):
        label = name if side is None else f"{name} P{side + 1}"
        with tempfile.TemporaryDirectory(prefix=f"maki-{name}-") as temp:
            if side is None:
                failures = alone[name](game, Path(temp), symbols, settings)
            else:
                failures = fight(game, Path(temp), symbols, settings, name, tests[name], side, args.measure)
        print(f"{label} {'failed' if failures else 'passed'}", *failures, sep="\n  ", flush=True)
        return failures

    jobs = [(name, side) for name in dict.fromkeys(args.case or [*alone, *tests])
            for side in ((None,) if name in alone else sides)]
    with ThreadPoolExecutor(args.jobs) as pool:
        tasks = {job: pool.submit(exercise, *job) for job in jobs}
    broken = [job for job, task in tasks.items() if task.exception() or task.result()]
    for job, task in tasks.items():
        if task.exception():
            print(f"{job} stopped: {task.exception()}")
    print(f"{len(jobs) - len(broken)} of {len(jobs)} Maki scenarios passed")
    raise SystemExit(bool(broken))


if __name__ == "__main__":
    main()
