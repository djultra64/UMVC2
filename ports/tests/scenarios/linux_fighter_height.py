"""Measure Kyosuke against Ken and compare Maki and Yun to their source sprites in combat.

    python3 -B ports/tests/scenarios/linux_fighter_height.py GAME DATA

Play the same match twice per side. Hiding both bodies in the second pass
isolates the sprites from the stage, shadows and HUD without a colour key.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from statistics import mean
import struct
import tempfile

from linux_colors_match import bitmap, changed_pixels
from linux_fighter_aspect import KEN, KYOSUKE, MAKI, YUN
from linux_selection_aspect import FIGHTERS, draw, measure, trim
from linux_selection import game_symbols, run
from linux_ultimate import read_region, read_works
from linux_yun import team_battle


def sample(game, data, pair, symbols, root):
    teams = (((pair[0], 0), (19, 1), (10, 2)), ((pair[1], 0), (23, 1), (15, 2)))
    keys, start = team_battle(teams)
    marks = range(start + 60, start + 188, 4)
    visible, empty = root / "both", root / "neither"
    players, size = symbols["pl_work"]
    # disp_flag only. Keep the same idle animation and gameplay for both passes.
    hide = ",".join(f"{players + side * (size // 6) + 0x12c:x}:1:0@{marks[0]-10}" for side in (0, 1))

    def render(folder):
        # A frame's state is captured when it finishes simulating. The
        # sprite list it built appears on the following present.
        options = dict(MVC2_UNLOCK="1", MVC2_STAGE="102", MVC2_RDQUALITY="",
                       MVC2_SHOT=",".join(str(t + 1) for t in marks), MVC2_STATE_RAM="0c000000-0c000010")
        if folder == empty:
            options["MVC2_KEEP"] = hide
        run(game, folder, data, None, keys, marks[-1] + 3, marks, 600, True, options)

    with ThreadPoolExecutor(2) as pool:
        list(pool.map(render, (visible, empty)))

    heights = {fighter: [] for fighter in pair}
    # PL24 and PL2C use the source sprite indices directly. Sample the actual
    # animation on each side to catch a squashed body even if the matrix is correct.
    banks = {fighter: (data / "fighters" / f"cvs2_PL{FIGHTERS[fighter][1]}PAK.BIN").read_bytes()
             for fighter in pair if fighter in (MAKI, YUN)}
    poses = {}
    for frame in marks:
        if read_region(visible, frame, symbols["scr_work"]) != read_region(empty, frame, symbols["scr_work"]):
            raise AssertionError(f"Camera moved between passes at {frame}")
        actual, hidden = (read_works(folder, frame, symbols)[:2] for folder in (visible, empty))
        for side, (a, b) in enumerate(zip(actual, hidden)):
            if a[1] != pair[side] or a[0x1d0] or not a[0x12c] or b[0x12c]:
                raise AssertionError(f"Unexpected idle or visibility on P{side+1} at {frame}")
            if struct.unpack_from("<ff", a, 0x50) != (1., 1.):
                raise AssertionError(f"Gameplay scale changed on P{side+1} at {frame}")
            for lo, hi in ((1, 2), (0x34, 0x40), (0x50, 0x58), (0x144, 0x148), (0x1d0, 0x1d1)):
                if a[lo:hi] != b[lo:hi]:
                    raise AssertionError(f"P{side+1} pose changed between passes at {frame}")
        picture = bitmap(visible, frame + 1)
        silhouettes = (set(), set())
        for x, y, _ in changed_pixels(bitmap(empty, frame + 1), picture):
            silhouettes[x >= picture[1] // 2].add((x, y))
        for fighter, work, pixels in zip(pair, actual, silhouettes):
            drawn = trim(pixels)
            _, width, height = drawn
            heights[fighter].append(height)
            if fighter not in banks:
                continue
            sprite = struct.unpack_from("<H", work, 0x144)[0]
            key = fighter, sprite
            if key not in poses:
                source = set()
                draw(banks[fighter], sprite, source)
                poses[key] = trim(source)
            source, w, h = poses[key]
            unit = 480 / 224
            across, down, similarity = measure(poses[key], drawn)
            if (abs(width - w * unit) > 2 or abs(height - h * unit) > 2 or
                    abs(across / down - 1) > 0.025 or similarity < 0.94 or
                    abs(len(pixels) / (len(source) * unit * unit) - 1) > 0.03):
                raise AssertionError(f"Fighter {fighter}, sprite {sprite} spans {width}x{height} at {frame}, "
                                     f"expected {w * unit:.1f}x{h * unit:.1f} with square pixels, "
                                     f"aspect {across/down:.3f}, silhouette {similarity:.3f}")

    if banks:
        for fighter in banks:
            count = sum(owner == fighter for owner, _ in poses)
            if count < 2:
                raise AssertionError(f"Missing idle animation for {fighter}")
            print(f"{FIGHTERS[fighter][0]} P{pair.index(fighter)+1}, {count} idle poses, "
                  f"mean height {mean(heights[fighter]):.2f} px, square pixels", flush=True)
        return

    ky, ken = heights[KYOSUKE], heights[KEN]
    print(f"Kyosuke P{pair.index(KYOSUKE)+1} {mean(ky):.2f} px ({min(ky)}-{max(ky)}), "
          f"Ken {mean(ken):.2f} px ({min(ken)}-{max(ken)})", flush=True)
    # At 854×480, allow two pixels of rasterization variance around each
    # measured mean. Even Ken's tallest idle pose must stay below Kyosuke's.
    if min(ky) <= max(ken) or abs(mean(ky) - 217) > 2 or abs(mean(ken) - 204) > 2:
        raise AssertionError("Unexpected standing heights for Kyosuke and Ken")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("data", type=Path)
    args = parser.parse_args()
    game, data = args.game.resolve(), args.data.resolve()
    symbols = game_symbols(game / "umvc2", "scr_work")
    for pair in ((KYOSUKE, KEN), (KEN, KYOSUKE), (MAKI, YUN), (YUN, MAKI)):
        with tempfile.TemporaryDirectory(prefix="fighter-height-") as folder:
            sample(game, data, pair, symbols, Path(folder))


if __name__ == "__main__":
    main()
