"""The Training's input history, read back from the picture and compared with the keys that were pressed.

The display is turned on from Training Menu > Training Tools, as a player would. Then:

  keys      the eight directions, the six buttons and several at once, newest first, each held as long as it was;
            a button that the button config changed; a pause, which adds nothing; a fight started again, which clears it
  players   both sides at once with two pads, the second one mirrored
  clean     off, damage alone, and damage with both histories: the fight is the same to the byte, and the history
            covers neither the damage readout nor anything outside its two columns

  python3 -B ports/tests/scenarios/linux_training_inputs.py GAME DATA [--case NAME] [--jobs N]
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
from itertools import groupby
from math import cos, floor, pi, sin
from pathlib import Path
import struct
import tempfile

from linux_colors_match import bitmap
from linux_selection import game_symbols, run
from linux_training_stage import MENUS
from linux_ultimate import read_region

# training_inputs.h's column, and the places training_inputs_hud.c gives its cells on the 854 by 480 canvas
WIDTH, TOP, UNDER_DAMAGE, BOTTOM, ROW, CELL = 172, 106, 187, 424, 21, 20
SYMBOL, STEP, DIGIT, PITCH = 35, 19, 18, 9
SYMBOLS = 7
FACES = {"light": (0x2C, 0x85, 0xD1), "heavy": (0xCC, 0x2F, 0x3B), "assist": (0x99, 0x5E, 0x0C)}
HEADINGS = ("right", "right down", "down", "down left", "left", "left up", "up", "right up")
BUTTONS = {"b1": "LP", "b2": "HP", "b4": "LK", "b5": "HK", "b3": "A1", "b6": "A2"}
ORDER = ("LP", "HP", "LK", "HK", "A1", "A2")
PRESS = 5                               # frames MVC2_PRESS holds a key
OPEN = 2700
PLAY = OPEN + 440                       # the fight goes on, with the display set


class Picture:
    def __init__(self, folder, frame):
        self.pixels, self.width, height = bitmap(folder, frame)
        self.height, self.upward = abs(height), height > 0

    def at(self, x, y):
        row = self.height - 1 - y if self.upward else y
        value = self.pixels[row * self.width + x]
        return value >> 16 & 255, value >> 8 & 255, value & 255

    def cell(self, left, top):
        """A cell's pixel by its place from the middle."""
        return lambda dx, dy: self.at(left + floor(CELL / 2 + dx), top + floor(CELL / 2 + dy))


def digit_mask(cell):
    return tuple(min(cell(x, y)) > 200 for y in range(-7, 7) for x in range(-4, 5))


def symbol(cell, first=True):
    color = cell(-6, -2)
    kind = next((name for name, face in FACES.items() if all(abs(a - b) < 14 for a, b in zip(color, face))), None)
    if kind == "assist":
        return "A1" if min(cell(3.2, -1.5)) > 200 else "A2"
    if kind:
        return ("L" if kind == "light" else "H") + ("P" if min(cell(3.75, -1.5)) > 200 else "K")
    for turn, name in enumerate(HEADINGS if first else ()):     # an arrow only ever leads
        c, s = cos(turn * pi / 4), sin(turn * pi / 4)
        if all(min(cell(x * c - y * s, x * s + y * c)) > 140 for x, y in ((4.4, 0), (2.6, 2.6), (2.6, -2.6))):
            return name
    return None


def read_rows(picture, side, digits, top=TOP):
    """[(symbols, frames)], the newest first."""
    rows = []
    for y in range(top + 3, BOTTOM - ROW + 1, ROW):
        # the counts keep their reading order on both sides
        units = picture.width - 19 if side else DIGIT
        masks = [digit_mask(picture.cell(units - PITCH * i, y)) for i in range(3)]
        if not any(masks[0]):
            break
        count = "".join(digits[mask] for mask in reversed(masks) if any(mask))
        lefts = [picture.width - 54 - STEP * i if side else SYMBOL + STEP * i for i in range(SYMBOLS)]
        names = [symbol(picture.cell(left, y), left == lefts[0]) for left in lefts]
        shown = [name for name in names if name]
        assert names[:len(shown)] == shown, f"a gap between symbols: {names}"
        rows.append((tuple(shown), int(count)))
    return rows


def learn_digits(folder, released):
    """The counts of ten frames in a row, from one just after a button is let go: the disc's digits, whatever their look."""
    glyphs = [digit_mask(Picture(folder, released + i).cell(DIGIT, TOP + 3)) for i in range(10)]
    digits = {glyph: str((i + 1) % 10) for i, glyph in enumerate(glyphs)}
    assert len(digits) == 10, "ten frames in a row did not count from 1 to 10"
    return digits


def expected(events, start, end, buttons=BUTTONS):
    """The stretches held from start to end, the newest first, from the keys alone."""
    held = [set() for _ in range(start, end)]
    for frame, key in events:
        for t in range(max(frame, start), min(frame + PRESS, end)):
            held[t - start].add(key)
    rows = []
    for names, frames in groupby(held, key=frozenset):
        heading = next((name for name in HEADINGS if set(name.split()) == {n for n in names if n not in BUTTONS}), None)
        actions = {action for name in names if name in BUTTONS for action in buttons[name].split()}
        rows.append((((heading,) if heading else ()) + tuple(a for a in ORDER if a in actions), len(list(frames))))
    return rows[::-1]


def tools(damage, inputs):
    """Pause, the Training Menu, Training Tools: DAMAGE (0) on or not, INPUTS (2) moved on this many times, and back."""
    steps = [(OPEN, "start"), (OPEN + 50, "down"), (OPEN + 70, "b4"),
             *((OPEN + 120 + 15 * i, key) for i, key in enumerate(("right", "down", "down"))), (OPEN + 210, "b4")]
    if damage:
        steps.append((OPEN + 270, "right"))
    steps += [(OPEN + 290, "down"), (OPEN + 305, "down"), *((OPEN + 325 + 15 * i, "right") for i in range(inputs))]
    return [*steps, (OPEN + 400, "start")]


def play(args, name, events, end, shots, marks=(), pokes=(), versus=False):
    folder = args.root / name
    options = {"MVC2_SHOT": ",".join(map(str, sorted(set(shots))))}
    if pokes:
        options["MVC2_KEEP"] = ",".join(pokes)
    boot = [MENUS["ultimate"], *(f"{frame}:b1" for frame in range(1060, 2300, 40))]
    run(args.game, folder, args.data, None, [*boot, *(f"{frame}:{key}" for frame, key in events)], end, marks, 300,
        versus=versus, options=options)
    return folder


def fight_frame(args, folder, mark):
    return struct.unpack_from("<h", read_region(folder, mark, args.symbols["vs_sys_work"]), 0x10)[0]


def together(start, *groups):
    """One group of keys after another, none let go between."""
    return [(start + PRESS * i, key) for i, group in enumerate(groups) for key in group.split()]


def check_rows(got, want, what):
    assert got[:len(want)] == want, f"{what}\n  shown    {got}\n  expected {want}"


def keys_case(args):
    calibrate, turns, chords, config, pause, again = (PLAY + n for n in (0, 60, 200, 420, 520, 760))
    learn = calibrate + PRESS
    turn = together(turns, "down", "down right", "right", "right up", "up", "up left", "left", "left down")
    singles = [(turns + 60 + 10 * i, key) for i, key in enumerate(("b1", "b2", "b4"))]
    chord = together(chords, "b5", "b3", "b6", "b1 b2", "b4 b5", "down b1 b4", "left up b2 b5", "b1 b1", "right b1 b2 b4 b5 b3 b6")
    remapped = [(config, "b1"), (config + 20, "b2")]
    # A button held into the pause, then the pause's own keys, which are not the fight's.
    paused = [(pause, "b2"), (pause + 30, "start"), *((pause + 60 + 15 * i, "down" if i % 2 else "up") for i in range(6)),
              (pause + 170, "start")]
    restart = [(again, "start"), *((again + 50 + 20 * i, key) for i, key in enumerate(("down", "down", "down", "b4")))]
    events = [*tools(0, 1), (calibrate, "b1"), *turn, *singles, *chord, *remapped, *paused, *restart]

    after_turns, after_chords, after_config = turns + 100, chords + 60, config + 40
    before_pause, after_pause = pause + 20, pause + 220
    cleared = again + 1000
    marks = (before_pause, after_pause)
    # option_w.key_config[0]: LP does LP+LK (key_func_tbl's 8), HP does A2 (5)
    table = args.symbols["option_w"][0] + 0x20
    folder = play(args, "keys", events, cleared + 3,
                  [*range(learn, learn + 13), after_turns, after_chords, after_config, *marks, cleared], marks,
                  (f"{table:x}:2:8@{config - 20}", f"{table + 2:x}:2:5@{config - 20}"))

    # The picture is behind the key by a few frames, always the same: the count that starts at 1 says how many.
    lag = next(i for i in range(4) if not symbol(Picture(folder, learn + i).cell(SYMBOL, TOP + 3)))
    digits = learn_digits(folder, learn + lag)
    show = lambda frame, events, start, buttons=BUTTONS: (
        read_rows(Picture(folder, frame), 0, digits), expected(events, start, frame - lag + 1, buttons))
    got, want = show(after_turns, turn + singles, turns)
    check_rows(got, want, "the directions and buttons")
    got, want = show(after_chords, chord, chords)
    check_rows(got, want, "several at once")
    got, want = show(after_config, remapped, config, {**BUTTONS, "b1": "LP LK", "b2": "A2"})
    check_rows(got, want, "after the button config")

    before, after = (read_rows(Picture(folder, mark), 0, digits) for mark in marks)
    ran = fight_frame(args, folder, after_pause) - fight_frame(args, folder, before_pause)
    assert 0 < ran < after_pause - before_pause - 100, f"the pause did not hold the fight: {ran} frames"
    assert before[0][0] == ()
    assert after == [((), before[0][1] + ran), *before[1:]], f"{ran} frames fought\n  {before}\n  {after}"

    rows = read_rows(Picture(folder, cleared), 0, digits)
    assert len(rows) <= 3 and rows[0][0] == () and rows[0][1] < cleared - again, f"kept from the fight before: {rows}"


def players_case(args):
    start, shot = PLAY + 60, PLAY + 160
    first = together(start, "down", "down right", "right b1") + [(start + 40, "b5")]
    second = together(start, "down", "down left", "left b2 b1") + [(start + 30, "b3"), (start + 60, "b4")]
    calibrate = [(PLAY, "b1")]
    learn = PLAY + PRESS
    training = args.symbols["training_work"][0]
    folder = play(args, "players", [*tools(0, 3), *calibrate, *first, *((t, "p2" + key) for t, key in second)], shot + 3,
                  [*range(learn, learn + 13), shot], versus=True,
                  pokes=(f"{training + 4:x}:1:2@{PLAY - 20}", f"{training + 15:x}:1:0@{PLAY - 20}"))
    lag = next(i for i in range(4) if not symbol(Picture(folder, learn + i).cell(SYMBOL, TOP + 3)))
    digits = learn_digits(folder, learn + lag)
    picture = Picture(folder, shot)
    for side, events in enumerate((first, second)):
        check_rows(read_rows(picture, side, digits), expected(events, start, shot - lag + 1), f"player {side + 1}")


def clean_case(args):
    fight = [*together(PLAY + 20, "down", "down right", "right b2"), *((PLAY + 60 + 5 * i, "right") for i in range(12)),
             *((PLAY + 130 + 12 * i, key) for i, key in enumerate(("b1", "b2", "b4", "b5"))), (PLAY + 200, "b3")]
    marks = (PLAY + 100, PLAY + 190, PLAY + 300)
    # A build that only draws the frames asked for shows the menu's last one first, so take one before each.
    shots = [frame for mark in marks for frame in (mark - 1, mark)]
    # Four steps go around INPUTS, back to OFF.
    settings = {"off": (0, 4), "damage": (1, 4), "both": (1, 3)}
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        jobs = {name: pool.submit(play, args, name, [*tools(*values), *fight], marks[-1] + 3, shots, marks)
                for name, values in settings.items()}
    folders = {name: job.result() for name, job in jobs.items()}
    for mark in marks:
        for region in ("pl_work", "vs_sys_work"):
            states = {read_region(folder, mark, args.symbols[region]) for folder in folders.values()}
            assert len(states) == 1, f"frame {mark}: {region} is not the same with the display on"
        off, damage, both = ([color & 0xFFFFFF for color in Picture(folders[name], mark).pixels]
                             for name in ("off", "damage", "both"))
        view = Picture(folders["off"], mark)
        place = lambda i: (i % view.width, view.height - 1 - i // view.width if view.upward else i // view.width)
        readout = {place(i) for i, (a, b) in enumerate(zip(off, damage)) if a != b}
        history = {place(i) for i, (a, b) in enumerate(zip(damage, both)) if a != b}
        assert readout and history, f"frame {mark}: {len(readout)} pixels of damage, {len(history)} of inputs"
        assert not readout & history, f"frame {mark}: the history is over the damage readout"
        assert all((x < WIDTH or x >= view.width - WIDTH) and TOP <= y < BOTTOM for x, y in history), "out of its columns"
        assert {x < WIDTH for x, _ in history} == {True, False}, "a side is missing"


CASES = {"keys": keys_case, "players": players_case, "clean": clean_case}


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("game", type=Path)
    parser.add_argument("data", type=Path, help="Managed data with both Dreamcast games imported")
    parser.add_argument("--case", action="append", choices=CASES)
    parser.add_argument("--jobs", type=int, choices=range(1, 4), default=2, help="games at once")
    args = parser.parse_args()
    args.game, args.data = args.game.resolve(), args.data.resolve()
    args.symbols = game_symbols(args.game / "umvc2", "training_work", "vs_sys_work", "option_w")
    with tempfile.TemporaryDirectory(prefix="umvc2-training-inputs-") as folder:
        args.root = Path(folder)
        for name in args.case or CASES:
            CASES[name](args)
            print(f"{name}: passed", flush=True)


if __name__ == "__main__":
    main()
