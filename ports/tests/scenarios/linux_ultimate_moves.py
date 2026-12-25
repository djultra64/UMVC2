"""Play move commands on virtual pads through real Versus selection and combat.

Use an unstripped Linux install and the extracted USA game files. The only
controlled battle fields are initial spacing and the starting bar count.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import struct
import tempfile

from linux_selection import VERSUS, game_symbols, run
from linux_ultimate import CVS2_GRID, controls, read_region, read_works
from linux_ultimate_damage import ORIGINAL, ULTIMATE, VS_FIGHT, original_controls


def life(player):
    return struct.unpack_from("<h", player, 0x420)[0]


def x(player):
    return struct.unpack_from("<f", player, 0x34)[0]


def command(pad, events):
    return [(t, pad + key) for t, keys in events for key in keys.split()]


def replay(game, disc, root, symbols, name, fighter, events, steps, *, rule=ULTIMATE,
           side=0, bars=1, partner=(0x10, 0), spacing=(), wait=1520):
    teams = [((fighter, 0), partner, (0x15, 0)), ((0, 0), (0x11, 0), (0x14, 0))]
    if side:
        teams.reverse()
    if rule == ULTIMATE:
        script, last = controls(VERSUS, teams, CVS2_GRID)
        keys = [script]
    else:
        keys, last = original_controls(teams)
    start = last + wait
    keys.extend(f"{start + t}:{key}" for t, key in events)
    base, size = symbols["pl_work"]
    changes = [f"{base + size // 6 * slot + 0x34:x}:4:f{pos}@{start + step}"
               for step, slot, pos in spacing]
    if bars != 1:
        changes.append(f"{symbols['vs_sys_work'][0] + 0x5a + side:x}:1:{bars}@{start - 15}")
    options = {"MVC2_RDTHREADS": "2", "MVC2_UNLOCK": "1", "MVC2_STATE_RAM": "0c000000-0c000010"}
    if changes:
        options["MVC2_POKE"] = ",".join(changes)
    folder = root / name
    marks = [start - 4, *(start + step for step in steps)]
    run(game, folder, disc, root / "boot/savegame.bin", keys, marks[-1] + 5, marks, 240,
        versus=True, options=options)
    states = {}
    # Offsets from include/pl_work.h and include/vs_sys.h.
    for mark in marks:
        session = read_region(folder, mark, symbols["session"])
        battle = read_region(folder, mark, symbols["vs_sys_work"])
        assert struct.unpack_from("<3i", session) == (1, VERSUS, rule) and battle[0] == VS_FIGHT, (name, mark)
        w = read_works(folder, mark, symbols)
        states[mark - start] = (w[side], w[side ^ 1], w[side + 2], w[side + 4], battle[0x5a + side])
    p, v, reserve, _, levels = states[-4]
    assert (p[1], v[1], reserve[1], reserve[0x4c9]) == (fighter, 0, *partner), name
    assert levels == bars and not p[0x525] and not v[0x525] and life(v) == 144, name
    return states


def thanos(play, side, direction, tech=False, far=False, rule=ULTIMATE):
    pad, other = ("p2", "") if side else ("", "p2")
    events = command(pad, [(0, "up"), (14, f"{direction} b2")]) + [(0, other + "up")]
    if tech:
        events += command(other, [(24, "right b2" if side else "left b2")])
    gap = () if far else ((-10, 0, -27), (-10, 1, 27))
    s = play(0x36, events, (10, 16, 34, 40, 45, 100), side=side, rule=rule, spacing=gap)
    p, v = s[16][:2]
    if far or rule == ORIGINAL:
        assert p[0x1d0] == 20 and p[5] == v[5] == 0 and v[0x1f7] == 0
        assert life(s[100][1]) == (144 if far else 131)
        return
    assert (p[5], v[5], p[0x1f7], v[0x1f7]) == (1, 2, 2, 2)
    if tech:
        assert s[34][1][0x1d0] == 27 and life(s[100][1]) == 144
        return
    sign = 1 if direction == "right" else -1
    # A reversed vector can deal the right damage but pull the victim back.
    assert (x(v) - x(p)) * sign > 0 and (x(s[40][1]) - x(v)) * sign > 0
    assert (x(s[100][1]) - x(s[100][0])) * sign > 300
    assert life(s[40][1]) == life(s[100][1]) == 132
    assert s[45][1][5:7] == bytes((2, 3)) and s[100][1][5] == 0


def rogue(play, side, bars, rule=ULTIMATE):
    pad, back = ("p2", "right") if side else ("", "left")
    keys = command(pad, [(0, "down"), (3, back), (6, "b1 b2")])
    s = play(0x0a, keys, (8, 30, 100, 200), side=side, rule=rule, bars=bars)
    for t in (8, 30, 100):
        p, _, first, second, levels = s[t]
        assert not first[0] and not second[0]
        assert levels == bars - (rule == ULTIMATE)
        assert ((p[0x1d0], p[0x1e9]) == (29, 24)) == (rule == ULTIMATE)
    assert life(s[200][1]) == (102 if rule == ULTIMATE else 144)


def sakura(play, bars, third=None, rule=ULTIMATE):
    keys = command("", [(0, "left"), (5, "down"), (8, "left b4")])
    marks = [10, 120]
    if third is not None:
        for t in (155, 215, third):
            keys += command("", [(t, "left"), (t + 5, "down"), (t + 8, "left b1 b2")])
        marks += [164, 214, 224, 274, 284, 332, 335, 341]
    s = play(0x22, keys, marks, bars=bars, rule=rule)
    if third is None:
        assert all(not s[t][0][0xcc] and s[t][4] == bars for t in marks)
        return
    assert s[10][0][0x1e9] == 20 and s[120][0][0xcc] and s[10][4] == s[120][4] == 0
    # Default turbo runs five active steps per four video frames. These
    # two scripts separate the first and third starts by 149 and 150 steps.
    for t in (164, 224, 284):
        assert s[t][0][0x1e9] == 17 and s[t][0][0x1d0] == 29
    # The earlier third input already walks back at 274. Both scripts
    # must have regained control after each of the first two teleports.
    assert s[214][0][0x1d0] == s[341][0][0x1d0] == 0
    assert s[274][0][0x1d0] == (1 if third == 274 else 0)
    if third == 274:
        p = s[332][0]
        assert p[6] == 4 and struct.unpack_from("<h", p, 0x1c)[0] == 12
        assert p[0x19d] and p[0x158:0x15a] == s[-4][0][0x158:0x15a]
    else:
        assert s[335][0][0x1d0] == 0


def corridor(play, side, rule):
    s = play(0x13, [(0, "p2b3" if side else "b3")], (24, 80), partner=(0x38, 1),
             rule=rule, side=side, spacing=((-10, 0, -65), (-10, 1, 65)))
    assert s[24][2][0x255] == 8 and s[80][1][0x1a2] == 0x4e
    assert life(s[80][1]) == 144 - (18 if rule == ULTIMATE else 22)


def juggernaut(play, charged, tag):
    keys = command("", [(0, "right"), (5, "down"), (8, "right b1 b2")]) if charged else []
    if tag:
        keys += command("", [(100, "b1 b4"), (580, "b3")])
        s = play(0x29, keys, (85, 440, 570, 605, 620, 710), spacing=((570, 2, -70), (570, 1, 70)))
        assert not s[440][0][0] and s[440][2][0] and s[605][0][0x255] == 8
        assert bool(s[605][0][0x2a8]) == charged and not s[620][0][0x2a8]
        assert life(s[570][1]) - life(s[620][1]) == (12 if charged else 8)
        assert life(s[620][1]) - life(s[710][1]) == 11
    else:
        # Whiff, have Ryu block once, then repeat unblocked.
        keys += [(70, "b1"), (125, "b1"), (250, "b1")]
        keys += [(t, "p2right") for t in range(121, 142, 5)]
        spacing = [(t, i, pos) for t in (115, 240) for i, pos in ((0, -38), (1, 38))]
        s = play(0x29, keys, (85, 115, 145, 270), spacing=spacing)
        assert s[85][0][0x1d0] == 20 and s[115][0][0x2a8] == 1
        assert s[145][1][0x1d0] == 18 and not s[145][0][0x2a8] and life(s[145][1]) == 144
        assert life(s[270][1]) == 137


def shuma(play, button, rule=ULTIMATE):
    early = button == 44
    jump_hit = (31, "b4") if early else (32, "b1")
    keys = command("", [(0, "up"), jump_hit, (button - 6, "down"),
                        (button - 3, "right"), (button, "b4 b5")])
    s = play(0x2d, keys, (38, 45, 47, 48, 49, 68, 110), rule=rule, bars=2,
             spacing=((-10, 0, -34), (-10, 1, 34)))
    assert life(s[38][1]) == 140 and s[45][4] == 2
    if early or rule == ORIGINAL:
        assert (s[48][0][0x1d0], s[48][0][0x1a1]) == (20, 0x11)  # normal jump kick
        assert s[49][4] == 2
        if early:
            assert s[68][0][0x1d0] == 0 and s[68][4] == 2
        return
    assert s[47][0][0x1f9] == 2 and s[48][0][0x1d0] == 4 and s[48][4] == 2
    for t in (49, 68):
        p = s[t][0]
        assert (p[0x1d0], p[0x1e9], p[0x1f9], s[t][4]) == (29, 5, 0, 1)
    assert life(s[110][1]) < 140 and s[110][4] == 1


def tron(play, rule):
    keys = [(0, "up"), (32, "down"), (35, "right"), (38, "b4"),
            (92, "down"), (95, "right"), (98, "b1")]
    s = play(0x10, keys, (77, 98, 99, 100, 103), rule=rule, partner=(0x13, 0), wait=1521,
             spacing=((-10, 0, -62), (-10, 1, 62)))
    assert s[77][1][0x1a2] == 0x42 and life(s[77][1]) == 127  # air drill's last hit
    assert s[98][0][0x1f9] == 2 and s[99][0][0x1d0] == 4
    assert s[100][0][0x1d0] == (21 if rule == ULTIMATE else 4)
    assert s[103][0][0x1e9] == 1 and s[103][0][0x1a1] == 0x3f


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("disc", type=Path)
    parser.add_argument("--jobs", type=int, default=3)
    args = parser.parse_args()
    game, disc = args.game.resolve(), args.disc.resolve()
    symbols = game_symbols(game / "umvc2", "session", "vs_sys_work")
    cases = [
        (thanos, 0, "right", False, False, ORIGINAL), (thanos, 0, "right", False, True),
        (rogue, 0, 1, ORIGINAL), (rogue, 0, 1), (rogue, 1, 2),
        (sakura, 2, None, ORIGINAL), (sakura, 1), (sakura, 2, 274), (sakura, 2, 275),
        (juggernaut, True, True), (juggernaut, False, True), (juggernaut, True, False),
        (shuma, 47, ORIGINAL), (shuma, 44), (shuma, 46), (shuma, 47), (shuma, 48),
        (tron, ORIGINAL), (tron, ULTIMATE),
    ]
    for side in (0, 1):
        cases += [(thanos, side, "right"), (thanos, side, "left"),
                  (thanos, side, "left" if side else "right", True),
                  (corridor, side, ORIGINAL), (corridor, side, ULTIMATE)]
    with tempfile.TemporaryDirectory(prefix="mvc2-moves-") as tmp:
        root = Path(tmp)
        run(game, root / "boot", disc, None, (), 500, (), 180)

        def check(case):
            test, *params = case
            name = "-".join(map(str, (test.__name__, *params)))
            try:
                test(lambda *a, **kw: replay(game, disc, root, symbols, name, *a, **kw), *params)
            except AssertionError as error:
                raise AssertionError(f"{name} failed: {error}") from error
            return name

        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            for name in pool.map(check, cases):
                print(name, "passed", flush=True)


if __name__ == "__main__":
    main()
