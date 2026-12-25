"""Measure the standing figures in the rendered Ultimate select scene, on both sides.

    python3 -B ports/tests/scenarios/linux_selection_aspect.py GAME DATA

GAME is an unstripped i386 installation. DATA contains both prepared discs.
The same frames are rendered with and without the figures, so their
difference is the whole silhouette. The name ribbon is hidden in both, since
it covers the feet. The added fighters are compared with the idle sprite
decoded here from the local files. Each source pixel should be as wide as
it is tall. Two base fighters keep their native 7:9 pixels and provide a
reference for the height of every displayed figure.
"""

import argparse
from collections import Counter
from pathlib import Path
import struct
import tempfile

from linux_colors_match import bitmap, changed_pixels
from linux_selection import MENUS, ULTIMATE, game_symbols, run
from linux_ultimate import CVS2_GRID, DEFAULTS, STEP, read_region, route

FIGHTERS = {59: ("Kyosuke", "25"), 65: ("Vega", "08"), 63: ("Maki", "24"), 61: ("Yun", "2C")}
FACE2_TEX, FACE2_SIZE = 0x0CDF0000, 0x4800
NATIVE, SQUARE = 7 / 9, 1.0
# Allow for the inclined plate, rasterization and VQ compression.
TOLERANCE, SHAPE = 0.025, 0.94
DISP, SIDE = 0x12C, 0x20


def untwiddle(i):
    x = y = 0
    for bit in range(8):
        y |= ((i >> (2 * bit)) & 1) << bit
        x |= ((i >> (2 * bit + 1)) & 1) << bit
    return x, y


def trim(points):
    """The set moved to (0, 0), with its width and height."""
    if not points:
        raise AssertionError("empty figure")
    left, top = min(x for x, _ in points), min(y for _, y in points)
    moved = {(x - left, y - top) for x, y in points}
    return moved, max(x for x, _ in moved) + 1, max(y for _, y in moved) + 1


def texture_mask(raw):
    """Opaque texels of a 256x256 VQ ARGB1555 picture, stored upside down."""
    book = struct.unpack_from("<1024H", raw)
    points = set()
    for i, code in enumerate(raw[2048:]):
        bx, by = untwiddle(i)
        for j in range(4):
            if book[code * 4 + j] >> 15:
                x, y = untwiddle(j)
                points.add((bx * 2 + x, 255 - by * 2 - y))
    return trim(points)


def unpack_cell(data, at, size):
    out = bytearray()
    while len(out) < size:
        flags = data[at]
        at += 1
        for bit in range(7, -1, -1):
            if flags >> bit & 1:
                back, count = (data[at] >> 4) + 1, (data[at] & 15) + 2
                for _ in range(count):
                    out.append(out[-back])
            else:
                out.append(data[at])
            at += 1
            if len(out) >= size:
                break
    return out[:size]


def draw(pak, number, points):
    cells, sprites = struct.unpack_from("<II", pak)
    at = sprites + struct.unpack_from("<I", pak, sprites + number * 4)[0]
    x = y = 0
    for k in range(struct.unpack_from("<H", pak, at)[0]):
        dx, dy, attr, cell = struct.unpack_from("<hhHH", pak, at + 2 + k * 8)
        x, y = x - dx, y - dy
        start = cells + struct.unpack_from("<I", pak, cells + cell * 4)[0]
        full_w, full_h, w, h = (n * 8 for n in pak[start:start + 4])
        texels = unpack_cell(pak, start + 4, w * h // 2)
        block = min(w, h)
        for i in range(w * h):
            if not (texels[i >> 1] >> (4 * (i & 1))) & 15:
                continue
            n, rest = divmod(i, block * block)
            tx, ty = untwiddle(rest)
            tx, ty = (tx + n * block, ty) if w >= h else (tx, ty + n * block)
            if attr & 0x8000:
                tx = full_w - 1 - tx
            if attr & 0x4000:
                ty = full_h - 1 - ty
            points.add((x + tx, y + ty))


def source_mask(data, code):
    """Silhouette of the first idle picture, straight from the player's files."""
    folder = data / "fighters"
    pak = (folder / f"cvs2_PL{code}PAK.BIN").read_bytes()
    tbl = (folder / f"cvs2_PL{code}_TBL.BIN").read_bytes()

    def word(raw, at):
        return struct.unpack_from("<I", raw, at)[0]

    frame = word(tbl, word(tbl, word(tbl, 0)))
    while (number := struct.unpack_from("<h", tbl, frame + 4)[0]) < 0:
        frame += 20
    points = set()
    draw(pak, number, points)
    if code == "08":  # Vega's claw and mask are separate pictures.
        hit = (folder / "cvs2_PL08_HIT.BIN").read_bytes()
        pairs = word(hit, word(hit, 32) + 4)
        index = struct.unpack_from(">H", tbl, frame + 18)[0]
        for k, part in enumerate(struct.unpack_from("<HH", hit, pairs + index * 4)):
            table = word(tbl, word(tbl, 16) + k * 4)
            number = struct.unpack_from("<h", tbl, word(tbl, table + part * 4) + 4)[0]
            if number >= 0:
                draw(pak, number, points)
    return trim(points)


def measure(source, drawn):
    """Horizontal and vertical scale, and how well the rows of both silhouettes agree.

    The model leans a little, which shifts each row sideways and stretches the
    bounds of a diagonal pose. The area and the length of each row do not change.
    """
    down = drawn[2] / source[2]
    across = len(drawn[0]) / len(source[0]) / down
    rows = [Counter(y for _, y in points) for points in (source[0], drawn[0])]
    error = sum(abs(rows[1][y] - across * rows[0][int((y + 0.5) / down)]) for y in range(drawn[2]))
    return across, down, 1 - error / len(drawn[0])


def schedule():
    """Keep both cursors on the same added fighter, one after another. The base pair comes first."""
    events, shots, frame = [], {1050: None}, 1060
    cursor = [team[0] for team in DEFAULTS]
    for fighter in FIGHTERS:
        paths = [route(start, fighter, set(), CVS2_GRID) for start in cursor]
        for side, path in enumerate(paths):
            events += [f"{frame + STEP * i}:{'p2' if side else ''}{key}" for i, key in enumerate(path)]
        frame += STEP * max(map(len, paths)) + 40
        shots[frame] = fighter
        frame += 10
        cursor = [fighter, fighter]
    # Leave Yun for the native cell on his right and come back. Test both
    # simultaneous changes (the second upload is deferred) and separate ones.
    switches = []
    for delay in (0, 1):
        for key in ("right", "left"):
            events.extend((f"{frame}:{key}", f"{frame + delay}:p2{key}"))
            switches.append(frame)
            frame += STEP
    return events, shots, switches


def silhouettes(root, frame):
    shown = bitmap(root / "figures", frame)
    middle = shown[1] // 2
    points = (set(), set())
    for x, y, _ in changed_pixels(bitmap(root / "empty", frame), shown):
        points[x >= middle].add((x, y))
    return tuple(trim(p) for p in points)


def check_switches(root, switches):
    """Each side must show either settled silhouette, even on the upload frame."""
    first = switches[0]
    old, new = (silhouettes(root, t) for t in (first, first + 5))
    for side in range(2):
        if old[side][2] == new[side][2]:
            raise AssertionError("Cursors failed to switch between Yun and a native fighter")
    for index, transition in enumerate(switches):
        for frame in range(transition + 1, transition + 6):
            for side, (points, _, _) in enumerate(silhouettes(root, frame)):
                # The background may match a few pixels of the sprite.
                refs = (old, new) if frame < transition + 5 else (old if index % 2 else new,)
                if min(len(points ^ ref[side][0]) for ref in refs) > 0.02 * len(points):
                    raise AssertionError(f"Transient distortion on P{side + 1} at frame {frame}")


def capture(game, folder, data, shots, events, hidden=()):
    options = dict(
        MVC2_DATA=str(data), RECOMPLAUNCHER_DATA="", MVC2_UNLOCK="1", MVC2_RDQUALITY="fast",
        MVC2_SHOT=",".join(map(str, shots)),
        MVC2_STATE_RAM=f"{FACE2_TEX:x}-{FACE2_TEX + 2 * FACE2_SIZE:x}",
        MVC2_KEEP=",".join(f"{address:x}:1:0@1000" for address in hidden))
    run(game, folder, None, None, [MENUS["versus", ULTIMATE], *events], max(shots) + 2, shots, 240, True, options)


def works(folder, shots, symbols, routine):
    """Addresses of the left and right works of a routine, the same on every frame."""
    start, size = symbols["Global_work"]
    found = set()
    for frame in shots:
        raw = read_region(folder, frame, symbols["Global_work"])
        sides = {}
        for at in range(0, size, 0x1D0):
            if struct.unpack_from("<I", raw, at + 0x10)[0] == symbols[routine][0] and raw[at + DISP]:
                sides[raw[at + SIDE]] = start + at + DISP
        found.add((sides.get(0), sides.get(1)))
    if len(found) != 1 or None in next(iter(found)):
        raise AssertionError(f"{routine} did not keep one visible work per side: {found}")
    return next(iter(found))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("game", type=Path)
    parser.add_argument("data", type=Path)
    parser.add_argument("--keep", type=Path, help="Leave the captures in this new folder for a visual check")
    args = parser.parse_args()
    game, data = args.game.resolve(), args.data.resolve()
    if not all((data / "fighters" / f"cvs2_PL{code}_TBL.BIN").is_file() for _, code in FIGHTERS.values()):
        parser.error("prepare all four fighters with Disc Setup first")
    symbols = game_symbols(game / "umvc2", "Global_work", "sel_name_main", "ef05_tag_main")
    events, settled, switches = schedule()
    shots = [*settled, switches[0], *(t + i for t in switches for i in range(1, 6))]
    failures, scales = [], {}
    with tempfile.TemporaryDirectory(prefix="mvc2-aspect-") as temp:
        root = Path(temp)
        if args.keep:
            root = args.keep.resolve()
            root.mkdir(parents=True)
        capture(game, root / "scene", data, shots, events)
        # sel_name_main draws the figure and ef05_tag_main the ribbon over its feet.
        figures = works(root / "scene", shots, symbols, "sel_name_main")
        ribbons = works(root / "scene", shots, symbols, "ef05_tag_main")
        capture(game, root / "figures", data, shots, events, ribbons)
        capture(game, root / "empty", data, shots, events, ribbons + figures)
        check_switches(root, switches)
        for frame, fighter in settled.items():
            for side, drawn in enumerate(silhouettes(root, frame)):
                if fighter is None:
                    name, target = f"base {DEFAULTS[side][0]}", NATIVE
                    textures = read_region(root / "scene", frame, (FACE2_TEX, 2 * FACE2_SIZE))
                    source = texture_mask(textures[side * FACE2_SIZE:(side + 1) * FACE2_SIZE])
                else:
                    name, target = FIGHTERS[fighter][0], SQUARE
                    source = source_mask(data, FIGHTERS[fighter][1])
                across, down, shape = measure(source, drawn)
                label = f"{name} P{side + 1}"
                print(f"{label}: {source[1]}x{source[2]} drawn {drawn[1]}x{drawn[2]}, "
                      f"pixel {across / down:.3f} (expected {target:.3f}), height x{down:.3f}, "
                      f"silhouette {shape:.3f}", flush=True)
                if fighter is None:
                    scales[side] = down
                if abs(across / down / target - 1) > TOLERANCE:
                    failures.append(f"{label}: pixel aspect {across / down:.3f}, expected {target:.3f}")
                expected_height = scales[side] * (14 / 15 if fighter == 59 else 1)
                if abs(down / expected_height - 1) > TOLERANCE:
                    failures.append(f"{label}: height scale {down:.3f}, expected {expected_height:.3f}")
                if shape < SHAPE:
                    failures.append(f"{label}: silhouette match {shape:.3f}, expected {SHAPE:.2f}")
    if failures:
        raise SystemExit("\n".join(failures))
    print(f"{2 * len(settled)} figures and {len(switches)} cursor changes per side keep their proportions")


if __name__ == "__main__":
    main()
