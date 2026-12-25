"""Browse every music example with both players, then return to normal options."""

import argparse
from pathlib import Path
import tempfile

from linux_selection import game_symbols, run
from linux_ultimate import read_region


def exercise(install, data, root, side):
    prefix = "p2" if side else ""
    keys = ["520:right", "544:right", "568:down", "605:b4", "895:down", "935:b4"]
    # In scripted JVS input B4 and B5 are the menu bits produced by the
    # logical Confirm and Back actions. test_input.c tests the actual mappings.
    expected = {983: (7, 2, 0, 0, 0)}
    frame = 1002

    def press(key, state):
        nonlocal frame
        keys.append(f"{frame}:{prefix}{key}")
        expected[frame + 14] = state
        frame += 25

    press("b4", (7, 3, 0, 0, 0))
    press("left", (7, 3, 6, 0, 0))
    press("right", (7, 3, 0, 0, 0))
    for fmt in range(3):
        for step in range(1, 8):
            press("right", (7, 3, step % 7, fmt, 0))
        press("b4", (7, 3, 0, (fmt + 1) % 3, 0))
    press("b4", (7, 3, 0, 1, 0))
    press("right", (7, 3, 1, 1, 0))
    press("b5", (7, 2, 0, 0, 0))
    press("down", (7, 2, 0, 0, 1))
    press("up", (7, 2, 0, 0, 0))
    press("b4", (7, 3, 0, 0, 0))
    press("b5", (7, 2, 0, 0, 0))
    keys.append(f"{frame}:{prefix}b5")
    expected[frame + 70] = (0, 0, 0, 0, 3)
    folder = root / f"p{side + 1}"
    symbol = game_symbols(install / "umvc2")["SystemWork"]
    run(install, folder, data, None, keys, frame + 75, expected, 240, True,
        {"MVC2_STATE_RAM": "0c000000-0c000010"})
    for mark, want in expected.items():
        got = tuple(read_region(folder, mark, symbol)[4:9])
        assert got == want, (side + 1, mark, want, got)
    assert (folder / "umvc2.cfg").read_text() == "vsync = off\nrenderer = soft\n"
    print(f"P{side+1} browsed all seven pages in all formats and left audio settings intact")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("install", type=Path)
    parser.add_argument("data", type=Path, help="Game data prepared from both discs")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="music-menu-") as tmp:
        for player in range(2):
            exercise(args.install.resolve(), args.data.resolve(), Path(tmp), player)
