"""Exercise Maki's six costumes, drawn layers and mirror matches.

    python3 -B ports/tests/scenarios/linux_maki_art.py GAME DATA

Use a Linux game with symbols and both imported discs. Select the two Makis
with the six attack actions. The fixture supplies only the stage, unlocks
and meter. Every pose and effect comes from a played move.
"""
import argparse
from collections import Counter
from pathlib import Path
import tempfile

from linux_colors_match import bitmap
from linux_kyosuke import check_square_sprite, objects
from linux_selection import game_symbols, run
from linux_ultimate import read_works
from linux_vega import GROUP, ID, MAKI, METER, SLOT, hold, press
from linux_yun import motion, team_battle


def layers(folder, frame, symbols, expected):
    players = read_works(folder, frame, symbols)[:2]
    seen = [[], []]
    for layer in objects(folder, frame, symbols, "mk_effect_move"):
        side, slot = layer[2], layer[SLOT]
        owner = players[side]
        seen[side].append(slot)
        if (owner[ID] != MAKI or layer[ID] != MAKI or layer[GROUP] != 22 or
                layer[3] != 3 or layer[0x114] != 1 or layer[0x1A1] or any(layer[0x19C:0x19E])):
            raise AssertionError(f"Invalid Maki light {slot} on frame {frame}")
        if layer[0x15C:0x16C] != owner[0x15C:0x16C] or layer[0x12D:0x130] != owner[0x12D:0x130]:
            raise AssertionError(f"Wrong image or palette for light {slot} on P{side+1}")
        if slot != 28 and (layer[0x34:0x40] != owner[0x34:0x40] or layer[0x130:0x132] != owner[0x130:0x132]):
            raise AssertionError(f"Detached light {slot} on frame {frame}")
        if slot < 28:
            mark = owner[0x14B]
            priority = (owner[0x31] + (1 if mark & 128 else -1)) & 255
            if slot != mark & 127 or layer[0x24] != owner[0x24] or layer[0x31] != priority:
                raise AssertionError(f"Incorrect depth or pose for attached light {slot} on frame {frame}")
        check_square_sprite(layer, f"Light {slot} on P{side+1}")
    seen = [sorted(slots) for slots in seen]
    if expected is not None and seen != expected:
        raise AssertionError(f"Frame {frame} shows {seen}, expected {expected}")
    return players, seen


def costumes(game, data, root, symbols):
    # Midtone of the gi in each of PL24's six palettes. A different assist
    # icon, background or facing direction cannot satisfy this check.
    cloth = (0xAA0000, 0x0044AA, 0xBB3355, 0x446600, 0x662200, 0x332244)
    for index, (left, right) in enumerate((("b1", "b4"), ("b2", "b5"), ("b3", "b6"))):
        # The assist changes the HUD background independently of the costume.
        keys, first = team_battle((((MAKI, index), (59, 1), (65, 2)), ((MAKI, index), (39, 0), (15, 0))))
        for prefix, button in (("", left), ("p2", right)):
            pick = next(i for i, key in enumerate(keys) if key.endswith(f":{prefix}b1"))
            keys[pick] = f"{keys[pick].split(':')[0]}:{prefix}{button}"
        keys.extend(f"{first+32}:{key}" for key in ("b4", "b5", "p2b4", "p2b5"))
        folder = root / f"colours-{index}"
        marks = [first+i for i in (0, 50, 73, 130)]
        run(game, folder, data, None, keys, first+135, marks, 600, True,
            dict(MVC2_UNLOCK="1", MVC2_STAGE="102", MVC2_RDQUALITY="", MVC2_SHOT=str(first),
                 MVC2_STATE_RAM="0c000000-0c000010"))
        players, _ = layers(folder, first, symbols, [[], []])
        pixels, width, height = bitmap(folder, first)
        for side, w in enumerate(players):
            if (w[ID], w[0x52D], w[0x4C9]) != (MAKI, index * 2 + side, index):
                raise AssertionError(f"Wrong pick on P{side+1} for costume pair {index}")
            x = 143 + 435 * side
            colours = Counter(pixel & 0xFFFFFF for y in range(226, 426)
                              for start in [(height-1-y if height > 0 else y)*width+x]
                              for pixel in pixels[start:start+140])
            if colours[cloth[index*2+side]] < 750:
                raise AssertionError(f"Wrong costume on screen for P{side+1} in pair {index}")
        layers(folder, first+50, symbols, [[25, 29], [25, 29]])
        layers(folder, first+73, symbols, [[27, 30], [27, 30]])
        layers(folder, first+130, symbols, [[], []])
    print("Six costumes, three assist types and both Reppu animations passed", flush=True)


def hypers(game, data, root, symbols):
    """The one-bar hypers. Every light drawn along the way has to be sound, and none may stay behind."""
    tests = (
        ("tesshin", motion(67, "236", "kK") + press(125, "b4"), range(80, 331, 3), 40),
        ("rakuyo", motion(67, "214", "pP"), range(80, 421, 5), 3),
    )
    for name, actions, marks, pose in tests:
        keys, first = team_battle((((MAKI, 0), (59, 1), (65, 2)), ((19, 0), (39, 0), (15, 0))))
        keys.extend(f"{first+t}:{key}" for t, key in hold(1, 48, "right") + actions)
        folder = root / name
        bars = f"{symbols['vs_sys_work'][0] + METER:x}:2:771@{first-30}"
        run(game, folder, data, None, keys, first+marks[-1]+3, [first+t for t in marks], 240, True,
            dict(MVC2_UNLOCK="1", MVC2_STAGE="102", MVC2_POKE=bars, MVC2_STATE_RAM="0c000000-0c000010"))
        shown, poses, behind = {}, set(), False
        for t in marks:
            (w, _), (lights, others) = layers(folder, first+t, symbols, None)
            poses.add((w[GROUP], w[SLOT]))
            behind |= bool(w[0x14B] & 128 and lights)
            if others:
                raise AssertionError(f"{name} lit the rival on frame {t}")
            if lights:
                shown[t] = lights
        if (21, pose) not in poses:
            raise AssertionError(f"{name} never started")
        if marks[-1] in shown:
            raise AssertionError(f"{name} left {shown[marks[-1]]} behind")
        # Only higher levels add the rear arc and the landing spark.
        expected = {t: [1] for t in range(131, 156, 3)} if name == "tesshin" else {}
        if shown != expected or behind:
            raise AssertionError(f"Unexpected {name} lights {shown}, behind={behind}")
        print(f"{name} layers and cleanup passed", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("data", type=Path)
    args = parser.parse_args()
    game, data = args.game.resolve(), args.data.resolve()
    symbols = game_symbols(game / "umvc2", "Global_work", "vs_sys_work", "mk_effect_move")
    with tempfile.TemporaryDirectory(prefix="maki-art-") as directory:
        root = Path(directory)
        costumes(game, data, root, symbols)
        hypers(game, data, root, symbols)


if __name__ == "__main__":
    main()
