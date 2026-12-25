"""Training's hit boxes: on the picture where the game compares them, and nothing else changed.

The same fight runs with HITBOXES on and off, in Original and in Ultimate. The boxes are worked out here again
from the fighters and shots in the game's memory, then painted over the picture without them: the result must be
the picture with them. The game's own memory must be the same in both runs.

  python3 -B ports/tests/scenarios/linux_training_boxes.py GAME DATA
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
import math
from pathlib import Path
import struct
import tempfile

from linux_selection import game_symbols, run
from linux_ultimate import TRAINING, picks

RULES = {"original": "520:left,570:b4,640:b4", "ultimate": "520:left,570:b4,600:down,640:b4"}
# Ryu, with Amingo and Doctor Doom, against Cable: a dummy who stands still
TEAMS = (((0, 0), (21, 0), (15, 0)), ((23, 0), (9, 0), (11, 0)))
WIDTH, HEIGHT, LEFT = 854, 480, 107
BODY, PUSH, ATTACK, SPENT = range(4)
# the paint, first to last: body, push and attack fills, body, push, spent and attack edges, the origin's cross
INK = (0x407878FF, 0x401EF0DC, 0x58FF2020, 0xE67878FF, 0xF01EDCC3, 0xB0FF5050, 0xFFFF4040, 0xFFFFFFFF)
FILL, EDGE, CROSS = (1, 2, 4, 0), (8, 16, 64, 32), 128
# After the menu: a fireball, an assist, a jump, then a sweep and a standing punch up close
EVENTS = ("20:down", "24:down", "24:right", "28:right", "30:b1", "150:b3", "290:up", "294:up",
          *(f"{t}:right" for t in range(380, 440, 5)), "460:b2", *(f"{t}:down" for t in range(520, 545, 5)), "530:b5")
STILL = (10, 44, 50, 185, 200, 215, 310, 320, 445)      # nobody is struck about these
BLOWS = (*range(462, 480), *range(530, 552))


class Memory:
    def __init__(self, folder, mark):
        path = folder / f"state_{mark}.bin"
        self.data, self.regions, offset = path.read_bytes(), [], 0
        for row in path.with_suffix(".txt").read_text().splitlines():
            base, size, name = row.split(maxsplit=2)
            self.regions.append((int(base, 16), int(size), offset, name))
            offset += int(size)
        path.unlink()

    def read(self, address, form):
        size = struct.calcsize(form)
        for base, length, offset, _ in self.regions:
            if base <= address and address + size <= base + length:
                return struct.unpack_from(form, self.data, offset + address - base)
        raise AssertionError(f"No memory at {address:x}")

    def region(self, name):
        return next((base, self.data[offset:offset + size]) for base, size, offset, row in self.regions if row == name)


class Work:
    """include/pl_work.h"""
    def __init__(self, memory, address):
        self.memory, self.address = memory, address
        self.on, _, self.side, self.chain, _, self.routine = memory.read(address, "<6B")
        self.x, self.y = memory.read(address + 0x34, "<2f")
        self.sx, self.sy = memory.read(address + 0x50, "<2f")
        self.drawn, = memory.read(address + 0x130, "<h")
        self.boxes, = memory.read(address + 0x170, "<I")
        self.attacks, self.struck, self.hit = memory.read(address + 0x19C, "<3b")
        self.frame, = memory.read(address + 0x1C0, "<I")

    def box(self, no):
        return self.memory.read(self.boxes + 8 * no, "<4h")

    def place(self, no):
        x, w, y, h = self.box(no)
        x = -x if self.drawn else x
        return self.x + x * self.sx * 5 / 3, self.y - y * self.sy * 15 / 7, w * self.sx * 5 / 3, h * self.sy * 15 / 7

    def compared(self):
        if not self.frame:
            return
        first, second, *body = self.memory.read(self.frame, "<6h")
        if self.struck:
            for no in (n & 0x1FFF for n in body):
                if no and self.box(no)[1] and self.box(no)[3]:
                    yield BODY, self.place(no)
        if self.attacks:
            for no in (first & 0x1FFF, second if second > 0 else 0):
                if no:
                    yield SPENT if self.hit else ATTACK, self.place(no)


def read_boxes(memory, symbols):
    works, size = symbols["pl_work"]
    size //= 6
    boxes, origins = [], []
    for i in range(6):
        work = Work(memory, works + i * size)
        if not work.on:
            continue
        origins.append((work.x, work.y))
        facing, = memory.read(work.address + 0x1D2, "<B")
        wait, = memory.read(work.address + 0x1F5, "<B")
        stance, = memory.read(work.address + 0x1F9, "<B")
        if work.routine != 1 and not wait:
            x, w, y, h = work.box(0x7E0 // 8 + stance)
            boxes.append((PUSH, (work.x + (-x if facing else x) * 5 / 3, work.y + y * 15 / 7, w * 5 / 3, h * 15 / 7)))
    counts = memory.read(symbols["hit_work_old"][0], "<2b")
    for side, count in enumerate(counts):
        table = memory.read(symbols["hit_work_w"][0] + side * symbols["hit_work_w"][1] // 2, f"<{count}I")
        for address in table:
            boxes += Work(memory, address).compared()
    return boxes, origins


def camera(memory, symbols):
    """The stage's place on the wide picture: the fight's camera looks straight ahead (src/scr.c)."""
    work, _ = symbols["scr_work"]
    eye, target = memory.read(work + 0x0C, "<3f"), memory.read(work + 0x54, "<3f")
    angle, = memory.read(work + 0x6C, "<f")
    shift, = memory.read(work + 0x80, "<f")
    assert eye[:2] == target[:2], "the camera is turned"
    size = 320 / math.tan(math.radians(angle / 2)) / eye[2]
    return lambda x, y: (LEFT + 320 + (x - eye[0]) * size, 240 * (1 - shift) - (y - eye[1]) * size)


def pixel(value):
    return math.floor(value + 0.5)


def cover(boxes, origins, at):
    marks = {}

    def span(y, left, right, bit):
        if bit and 0 <= y < HEIGHT:
            for x in range(max(left, 0), min(right, WIDTH)):
                marks[y, x] = marks.get((y, x), 0) | bit

    for kind, (x, y, w, h) in boxes:
        left, top = map(pixel, at(x - w, y + h))
        right, bottom = map(pixel, at(x + w, y - h))
        right, bottom = max(right, left + 1), max(bottom, top + 1)
        for row in range(max(top, 0), min(bottom, HEIGHT)):
            if row in (top, bottom - 1):
                span(row, left, right, EDGE[kind])
            else:
                span(row, left, left + 1, EDGE[kind])
                span(row, left + 1, right - 1, FILL[kind])
                span(row, right - 1, right, EDGE[kind])
    for x, y in origins:
        x, y = map(pixel, at(x, y))
        for i in range(-4, 5):
            span(y + i, x, x + 1, CROSS)
            span(y, x + i, x + i + 1, CROSS)
    return marks


def paint(color, bits):
    for i, ink in enumerate(INK):
        if bits >> i & 1:
            alpha = (ink >> 24) / 255
            color = tuple(c + ((ink >> shift & 255) - c) * alpha for c, shift in zip(color, (0, 8, 16)))
    return color


class Picture:
    def __init__(self, folder, mark):
        data = (folder / f"shot_{mark}.bmp").read_bytes()
        self.data, (self.start,) = data, struct.unpack_from("<I", data, 10)
        width, height, _, bits = struct.unpack_from("<iiHH", data, 18)
        assert (width, abs(height)) == (WIDTH, HEIGHT), f"{folder.name}: a {width} by {height} picture"
        self.step, self.down = bits // 8, height < 0
        self.row = (WIDTH * self.step + 3) & ~3

    def __getitem__(self, place):
        y, x = place
        at = self.start + (y if self.down else HEIGHT - 1 - y) * self.row + x * self.step
        return tuple(self.data[at:at + 3])      # blue, green, red

    def changed(self, other):
        """The places where two pictures are not the same."""
        for y in range(HEIGHT):
            at = self.start + (y if self.down else HEIGHT - 1 - y) * self.row
            a, b = self.data[at:at + WIDTH * self.step], other.data[at:at + WIDTH * self.step]
            if a != b:
                yield from {(y, i // self.step) for i in range(len(a)) if a[i] != b[i]}


def readout(y, x):
    """The damage panels, painted over the boxes."""
    return 104 <= y < 185 and (x < 207 or x >= WIDTH - 207)


def differs(a, b, most):
    return any(abs(p - q) > most for p, q in zip(a, b))


def fight(args, rules, on):
    folder = args.root / f"{rules}-{'on' if on else 'off'}"
    chosen, last = picks(TRAINING, TEAMS, 1060)
    pause = last + 1500
    keys = [RULES[rules], *chosen, *(f"{t}:b4" for t in range(last, last + 360, 60)), f"{pause}:start",
            f"{pause + 50}:down", f"{pause + 70}:b4", *(f"{pause + 120 + 20 * i}:{key}" for i, key in enumerate(("right", "down", "down"))),
            f"{pause + 220}:b4", f"{pause + 270}:down", *([f"{pause + 290}:right"] if on else []), f"{pause + 310}:start"]
    start = pause + 400
    keys += [f"{start + int(t)}:{key}" for t, key in (event.split(":") for event in EVENTS)]
    marks = [start + t for t in (*STILL, *BLOWS)]
    # The state is the one a frame leaves, and what it drew is shown by the next one.
    run(args.game, folder, args.data, None, keys, max(marks) + 3, marks, 180,
        options=dict(MVC2_SHOT=",".join(str(mark + 1) for mark in marks)))
    return folder, start


def same_memory(symbols, on, off, label):
    """All the game has, but for the option itself and the log of sounds, which has the menu's as it changed."""
    option = symbols["training_work"][0] + 0x10
    log, size = symbols["snd_log"]
    for name in ("ram", "program data", "program bss"):
        base, first = on.region(name)
        _, second = off.region(name)
        if first == second:
            continue
        changed = [(base + i, a, b) for i, (a, b) in enumerate(zip(first, second)) if a != b]
        changed = [f"{at:x}: {a:02x}/{b:02x}" for at, a, b in changed if at != option and not log <= at < log + size]
        assert not changed, f"{label}: {name} differs in {len(changed)} bytes, on/off at {changed[:8]}"


def check(args, rules):
    with ThreadPoolExecutor(2) as pool:
        (on, start), (off, _) = pool.map(lambda way: fight(args, rules, way), (True, False))
    seen, last_hit, contact, spent = set(), 0, 0, 0
    for tick in (*STILL, *BLOWS):
        label, mark = f"{rules}, frame {tick}", start + tick
        memory = Memory(on, mark)
        same_memory(args.symbols, memory, Memory(off, mark), label)
        boxes, origins = read_boxes(memory, args.symbols)
        at = camera(memory, args.symbols)
        shown, plain = Picture(on, mark + 1), Picture(off, mark + 1)
        hit = Work(memory, args.symbols["pl_work"][0]).hit
        if tick in BLOWS and hit and not last_hit:
            # The check has just changed the one struck: the blow itself must be shown striking.
            box = next(box for kind, box in boxes if kind == SPENT)
            edge = [place for place, bits in cover([(ATTACK, box)], (), at).items() if bits & EDGE[ATTACK]]
            red = sum(not differs(shown[place], (64, 64, 255), 2) for place in edge)
            assert red > len(edge) * 0.9, f"{label}: {red} of the {len(edge)} pixels about the blow are red"
            contact += 1
        elif tick in STILL or hit:
            covered = cover(boxes, origins, at)
            wrong = [place for place in sorted(covered.keys() | set(shown.changed(plain))) if not readout(*place)
                     and differs(shown[place], paint(plain[place], covered.get(place, 0)), 3)]
            assert not wrong, f"{label}: {len(wrong)} pixels of {len(covered)} differ, {wrong[:5]}"
            seen |= {kind for kind, _ in boxes}
            spent += any(kind == SPENT for kind, _ in boxes)
        last_hit = hit
    assert seen >= {BODY, PUSH, ATTACK} and contact and spent, f"{rules}: only {seen}, {contact} blows, {spent} spent"
    print(f"{rules}: {len(STILL) + len(BLOWS)} frames, {contact} blows; the memory is the same without the boxes", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("game", type=Path)
    parser.add_argument("data", type=Path, help="Managed data with both Dreamcast games imported")
    args = parser.parse_args()
    args.game, args.data = args.game.resolve(), args.data.resolve()
    args.symbols = game_symbols(args.game / "umvc2", "hit_work_w", "hit_work_old", "scr_work", "training_work", "snd_log")
    with tempfile.TemporaryDirectory(prefix="umvc2-training-boxes-") as folder:
        args.root = Path(folder)
        for rules in RULES:
            check(args, rules)


if __name__ == "__main__":
    main()
