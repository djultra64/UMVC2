"""Compare the select ribbons and loaded gauge plates with the player's own data.

    python3 -B ports/tests/scenarios/linux_fighter_names.py GAME DATA
"""
import argparse
from pathlib import Path
import tempfile

from linux_selection import TRAINING, run
from linux_training_stage import MENUS
from linux_ultimate import CVS2_GRID, picks, read_region


# Selection uses two FACE_TEX pages. tex_load_gauge puts six twiddled name
# cells in DM00 texture slots 16..21, three per team in selection order.
FACE_TEX = 0x0CDB0000
GAUGES = 0x0CD94800
REFERENCE = (23, 0, 34, 21, 14, 13)
NAMES = ("CABLE", "RYU", "SAKURA", "AMINGO", "VENOM", "HULK")
WIDTHS = {"YUN": (12, 13, 13), "MAKI": (18, 14, 14, 5),
          "KYOSUKE": (14, 12, 13, 13, 13, 14, 10), "VEGA": (19, 12, 17, 18)}


def spread(n):
    return sum((n >> bit & 1) << (2 * bit) for bit in range(8))


def columns(data, length, height, address):
    """Return the ink in each letter, in reading order, and its starting column."""
    words = memoryview(data).cast("H")
    runs = []
    for col in range(length):
        pixels = [words[address(col, row)] for row in range(height)]
        mask = tuple((p >> 11) >= 30 and (p >> 5 & 63) >= 60 and (p & 31) >= 30 for p in pixels)
        if any(mask):
            if not runs or runs[-1][0] + len(runs[-1][1]) != col:
                runs.append((col, []))
            runs[-1][1].append(mask)
    return runs


def plate(cell):
    def address(x, y):
        return 2 * spread(x % 32) + spread((23 if x < 32 else 15) - y)
    return columns(cell, 64, 8, address)


def check_ribbon(folder, mark, side, name):
    page = read_region(folder, mark, (FACE_TEX + 0x20000 * side, 0x10000))
    runs = columns(page, 256, 32, lambda x, y: 2 * spread(y) + spread(x))
    widths = tuple(len(glyph) for _, glyph in runs)
    assert widths == WIDTHS[name], (name, widths)
    start, end = runs[0][0], runs[-1][0] + widths[-1]
    assert abs(start + end - 256) <= 1, (name, start, end)
    row = [memoryview(page).cast("H")[2 * spread(16) + spread(x)] for x in range(256)]
    for ticks in (row[start-24:start-3], row[end+3:end+24]):
        assert sum(p >> 11 < 16 for p in ticks) >= 3, (name, "missing gold tick pattern")
    assert not any(p >> 11 > 24 and p & 31 < 22 for p in row[start:end]), (name, "gold between letters")


def match(args, folder, lineup, labels=()):
    teams = [tuple((fighter, slot) for slot, fighter in enumerate(trio))
             for trio in (lineup[:3], lineup[3:])]
    events, last = picks(TRAINING, teams, 1060, CVS2_GRID)
    hovered = [int(key.split(":")[0]) - 1 for key in events if key.endswith(":b1")][::2]
    marks = [mark for name, mark in zip(labels, hovered) if name in WIDTHS]
    battle = last + 1500
    run(args.game, folder, args.data, None,
        [MENUS["ultimate"], *events, *(f"{last+60*i}:b4" for i in range(6))],
        battle + 2, [*marks, battle], 240, options={"MVC2_UNLOCK": "1", "MVC2_STAGE": "11"})
    for slot, name in enumerate(labels):
        if name in WIDTHS:
            check_ribbon(folder, hovered[slot], slot // 3, name)
    return [read_region(folder, battle, (GAUGES + 2048 * slot, 2048)) for slot in range(6)]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("data", type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="fighter-names-") as temp:
        root = Path(temp)
        stock = match(args, root / "originals", REFERENCE)
        letters = {}
        for name, cell in zip(NAMES, stock):
            runs = plate(cell)
            assert len(runs) == len(name), name
            for letter, (_, glyph) in zip(name, runs):
                letters.setdefault(letter, glyph)
        # Check both partners and both sides. Cable and Ryu remain unchanged.
        outer = [2 * (2 * spread(x) + spread(y)) for x in range(32) for y in (*range(8), *range(24, 32))]
        for flip in (0, 3):
            ids = (61, 65, 23, 63, 59, 0)
            labels = ("YUN", "VEGA", "CABLE", "MAKI", "KYOSUKE", "RYU")
            labels = labels[flip:] + labels[:flip]
            cells = match(args, root / str(flip), ids[flip:] + ids[:flip], labels)
            for name, cell in zip(labels, cells):
                if name in NAMES:
                    assert cell == stock[NAMES.index(name)], name
                    continue
                assert all(cell[i:i+2] == stock[0][i:i+2] for i in outer), (name, "stripe")
                runs = plate(cell)
                assert [glyph for _, glyph in runs] == [letters[c] for c in name], (name, "font")
                assert abs(runs[0][0] + runs[-1][0] + len(runs[-1][1]) - 64) <= 1, name
    print("Both sides passed with four centered ribbons, native gauge letters and Cable's two striped ends.")


if __name__ == "__main__":
    main()
