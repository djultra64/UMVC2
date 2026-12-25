"""The Training Tools' DUMMY RECORDING and INPUT DELAY, from the menu to the fighters, in Original and Ultimate.

recording: each player in turn moves the dummy, goes past RECORD on the menu's line to PLAY, then puts LOOP on and starts
the fight again. The fighter who is not being moved must stand still; what the dummy is given must be the recording,
frame by frame; and from the same start it must do the same as it did while recorded.
facing: the dummy is recorded walking up to player 1, who is then put behind it. It must walk up to them again.
delay: the longest, measured from the pad to the fighter.

  python3 -B ports/tests/scenarios/linux_training_replay.py GAME DATA
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import struct
import tempfile

from linux_selection import game_symbols, run

MENUS = {"original": ("520:left", "570:b4", "610:b4"), "ultimate": ("520:left", "570:b4", "600:down", "640:b4")}
SYMBOLS = ("train_replay", "train_offer", "training_work", "vs_sys_work", "pause_work", "sw_work")
OFF, RECORD, PLAY, LOOP = range(4)
RECORDING, DELAY = 4, 6             # lines of the Training Tools
START, UP, DOWN, LEFT, RIGHT, LP, HP, LK = 0x8000, 0x2000, 0x1000, 0x800, 0x400, 0x200, 0x100, 0x40
FIGHT, LONGEST = 4, 8
FIRST = 2800
# the pad while it moves a dummy who stands on the right: (from, for, key). A dummy on the left is given the other way.
MOVES = ((0, 20, "left"), (30, 10, "down"), (35, 10, "left"), (45, 5, "b1"), (85, 5, "b2"), (112, 5, "up"),
         (112, 5, "left"), (130, 5, "b4"), (175, 20, "down"), (185, 5, "b2"))
KEYS = {"left": LEFT, "right": RIGHT, "up": UP, "down": DOWN, "b1": LP, "b2": HP, "b4": LK}
TAIL = 210


def hold(at, frames, key):
    """MVC2_PRESS holds a key for five frames."""
    return [f"{at + i}:{key}" for i in range(0, frames - 4, 5)]


def taps(at, *names):
    return [f"{at + 20 * i}:{name}" for i, name in enumerate(names)]


def moves(at, player):
    turned = {"left": "right"} if player else {}
    return [event for start, frames, key in MOVES for event in hold(at + start, frames, turned.get(key, key))]


def chosen(rules):
    """From the title to the fight, with whoever the cursors are on."""
    return [*MENUS[rules], *(f"{frame}:b1" for frame in range(1060, 2300, 40))]


def of(player, events):
    """The same buttons on that player's pad."""
    return [event.replace(":", ":p2") for event in events] if player else events


def play(args, name, player, events, marks, **options):
    """Run the game and read what is asked for after each of the marks."""
    folder = args.root / name
    options["MVC2_STATE_RAM"] = "0c000000-0c000010"
    run(args.game, folder, args.data, None, of(player, events), marks[-1] + 5, marks, 600, bool(player), options)
    return {mark: read(folder, mark, args.symbols) for mark in marks}


def tools(at, line, *steps):
    """Pause, open the tools and change a line. The fight goes on 500 frames later."""
    return [f"{at}:start", *taps(at + 50, "down", "b4"), *taps(at + 120, "right", "down", "down", "b4"),
            *taps(at + 280, *["down"] * line, *steps), f"{at + 499}:start"]


def read(folder, mark, symbols):
    """The regions a check needs, and the rest of the dump off the disk."""
    path = folder / f"state_{mark}.bin"
    rows = [row.split(maxsplit=2) for row in path.with_suffix(".txt").read_text().splitlines()]
    found = {}
    with path.open("rb") as data:
        offset = 0
        for base, length, _ in rows:
            base, length = int(base, 16), int(length)
            for name, (address, size) in symbols.items():
                if base <= address and address + size <= base + length:
                    data.seek(offset + address - base)
                    found[name] = data.read(size)
            offset += length
    path.unlink()
    path.with_suffix(".txt").unlink()
    if symbols.keys() - found.keys():
        raise AssertionError(f"frame {mark}: no {symbols.keys() - found.keys()} in the state")
    return Frame(found)


class Frame:
    def __init__(self, found):
        tape = found["train_replay"]
        self.mode, _, self.writing, self.length, self.position, _, self.mirrored, self.active = struct.unpack_from("<8i", tape)
        self.tape = struct.unpack_from("<3600H", tape, 46)
        self.lead = struct.unpack_from("<3i", found["train_offer"])[2]
        self.paused = found["pause_work"][0]
        self.side = found["training_work"][0x0F]
        size = len(found["sw_work"]) // 4
        self.raw = [struct.unpack_from("<H", found["sw_work"], size * side)[0] for side in range(2)]    # the pads themselves
        self.menu = found["training_work"][0x0E]
        self.fighting = found["vs_sys_work"][0] == FIGHT
        work = found["pl_work"]
        size = len(work) // 6
        points = struct.unpack_from("<6I", found["vs_sys_work"], 0x18)
        self.point = [points[0], points[3]]
        self.pads, self.fighters = [], []
        for side in range(2):
            w = work[side * size:(side + 1) * size]
            self.pads.append(struct.unpack_from("<4H", w, 0x4DC))
            x, y = struct.unpack_from("<2f", w, 0x34)
            # where it is and what it does; not how long it has stood there
            self.fighters.append((x, y, w[0x05], w[0x1D0], w[0x1F9], w[0x1A1], w[0x1D2]))


def expected_recording(player):
    """What the pad held, from the first input."""
    keys = [0] * TAIL
    for start, frames, key in MOVES:
        for i in range(start, start + frames):
            keys[i] |= KEYS[key] ^ (LEFT | RIGHT if player and key == "left" else 0)
    return keys


def check(value, text, *more):
    if not value:
        raise AssertionError(" ".join(map(str, (text, *more))))


def recording(args, rules, player):
    dummy = player ^ 1
    name = f"{rules} P{player + 1}"
    first = FIRST + 560
    second = first + TAIL           # the pause that ends it
    replay = second + 500
    third = replay + TAIL + 60
    again = third + 560             # LOOP is on: the fight from its start
    events = [*chosen(rules), *tools(FIRST, RECORDING, "right"), *moves(first, player),
              *tools(second, RECORDING, "right", "right"), *tools(third, RECORDING, "left"),
              f"{again}:start", *taps(again + 50, "down", "down", "down", "b4")]
    recorded = range(first - 2, second, 2)
    played = range(replay, third, 5)
    looped = range(again + 805, again + 1060)      # it begins some 820 frames after the pause
    marks = sorted({FIRST + 490, first - 20, second + 270, second + 490, third - 1, *recorded, *played, *looped})
    frames = play(args, f"{rules}-recording-{player}", player, events, marks)

    check(frames[first - 20].side == 1 << player, name, "is not the player who trains")
    waiting = frames[first - 20]
    check(frames[FIRST + 490].menu and frames[FIRST + 490].mode == RECORD, name, "RECORD was not on in the menu")
    check(waiting.mode == RECORD and not waiting.length and not waiting.position and waiting.fighting,
          name, "did not wait for the first input")
    stood = waiting.fighters[player]
    did = {}
    for mark in recorded:
        frame = frames[mark]
        check(frame.mode == RECORD and not frame.pads[player][0], name, mark, "the player still had the pad")
        if mark < first + 45:       # the dummy's first punch, which may push it
            check(frame.fighters[player][:2] == stood[:2], name, mark, "the player moved while the dummy was recorded")
        if frame.writing or frame.pads[dummy][0]:
            did[frame.length if frame.writing else 0] = frame.fighters[dummy]
    check(len({state[3] for state in did.values()}) > 4, name, "the dummy did not do what was asked of it")

    ended = frames[second + 270]
    check(ended.paused and ended.mode == OFF, name, "the pause did not end the recording")
    pads = expected_recording(player)
    check(ended.tape[:ended.length] == tuple(pads[:ended.length]) and TAIL - 3 <= ended.length <= TAIL,
          name, "recorded", ended.length, "frames, not the pad's")
    ready = frames[second + 490]
    check(ready.mode == PLAY and ready.length == ended.length and ready.tape == ended.tape, name,
          "RECORD on the way to PLAY touched the recording")

    def passes(marks, mode):
        """Each frame's place in the recording, its input checked."""
        for mark in marks:
            frame = frames[mark]
            if not frame.fighting or frame.mode != mode or frame.paused:
                continue
            before = frames.get(mark - 1)
            if before and not before.fighting:      # the fight began in this frame, after the pads were read
                continue
            want = 0 if frame.lead else ended.tape[frame.position]
            if frame.mirrored and want & (LEFT | RIGHT):
                want ^= LEFT | RIGHT
            check(frame.active and frame.pads[dummy][0] == want, name, mark, "the dummy was given",
                  hex(frame.pads[dummy][0]), "not", hex(want))
            check(not frame.pads[player][0] & ~START, name, mark, "the player was given the recording too")
            yield mark, frame

    once = [frame.position for _, frame in passes(played, PLAY) if not frame.lead]
    check(len(once) >= ended.length // 5 - 3 and once == sorted(once), name, "PLAY did not go through it once:", once)
    done = frames[third - 1]
    check(done.mode == OFF and done.length == ended.length and not done.pads[dummy][0], name, "PLAY did not stop")

    # The fight begins again with LOOP on, and both fighters where they were as the recording began.
    turns, last, compared = 0, -1, set()
    for mark, frame in passes(looped, LOOP):
        if frame.lead:
            continue
        if frame.position < last:
            turns += 1
        check(frame.position in (last, last + 1) or not frame.position, name, mark, "a frame of it was lost")
        last = frame.position
        if not turns and last in did:
            check(frame.fighters[dummy] == did[last], name, f"frame {last}: the dummy is at", frame.fighters[dummy],
                  "and was at", did[last])
            compared.add(last)
    check(turns >= 1 and len(compared) > ended.length // 3, name, "LOOP:", turns, "turns,", len(compared), "compared")
    return f"{name}: {ended.length} frames recorded and played; {len(compared)} compared after the fight began again"


def facing(args, rules, player):
    """Recorded with player 1 on the left, played with them on the right."""
    first = FIRST + 560
    second = first + 60
    replay = second + 500
    x = args.symbols["pl_work"][0] + 0x34
    events = [*chosen(rules), *tools(FIRST, RECORDING, "right"), *hold(first, 30, "left"),
              *tools(second, RECORDING, "right", "right")]
    marks = [first - 1, first + 30, *range(replay, replay + 50)]
    frames = play(args, f"{rules}-facing", 0, events, marks, MVC2_KEEP=f"{x:x}:4:f{args.behind}@{second + 100}")
    start, end = frames[first - 1].fighters, frames[first + 30].fighters
    check(end[1][0] < start[1][0] - 20 and start[0][0] < end[1][0], rules, "the dummy did not walk up:", start, end)
    played = [frames[mark] for mark in marks[2:] if frames[mark].mode == PLAY and not frames[mark].paused]
    check(played[-1].fighters[0][0] > played[-1].fighters[1][0], rules, "player 1 is not behind the dummy")
    given = {frame.pads[1][0] for frame in played if frame.position and not frame.lead}
    check(RIGHT in given and given <= {RIGHT, 0} and all(frame.mirrored for frame in played if frame.position),
          rules, "the dummy was given", given)
    walked = played[-1].fighters[1][0] - played[0].fighters[1][0]
    check(abs(walked - (start[1][0] - end[1][0])) < 12, rules, "walked", walked, "and not", start[1][0] - end[1][0])
    return f"{rules}: the dummy walks {walked:.0f} the other way, after them"


def delayed(args, rules, player):
    dummy = player ^ 1
    name = f"{rules} P{player + 1}"
    first = FIRST + 560
    events = [*chosen(rules), *tools(FIRST, DELAY, "left"), *hold(first, 20, "right"), f"{first + 60}:b2"]
    marks = [FIRST + 490, *range(first - 1, first + 80)]
    frames = play(args, f"{rules}-delay-{player}", player, events, marks)
    check(frames[FIRST + 490].menu and frames[FIRST + 490].mode == OFF, name, "the menu was not open")
    for what, key, length in (("walk", RIGHT, 20), ("punch", HP, 5)):
        pad = [mark for mark in marks[1:] if frames[mark].raw[player] & key]
        fighter = [mark for mark in marks[1:] if frames[mark].pads[player][0] & key]
        check(len(pad) == length and fighter == [mark + LONGEST for mark in pad], name, what, "pad", pad, "fighter", fighter)
    check(not any(frames[mark].pads[dummy][0] for mark in marks[1:]), name, "the dummy was given the delayed input")
    return f"{name}: {LONGEST} frames between the pad and the fighter"


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("game", type=Path)
    parser.add_argument("data", type=Path, help="Managed data with both Dreamcast games imported")
    parser.add_argument("--jobs", type=int, default=2, help="Games run at once")
    parser.add_argument("--case", choices=("recording", "facing", "delay"), action="append", help="Run only the selected checks")
    args = parser.parse_args()
    args.game, args.data = args.game.resolve(), args.data.resolve()
    args.symbols = game_symbols(args.game / "umvc2", *SYMBOLS)
    del args.symbols["SystemWork"]
    args.behind = 900.0             # to the right of where the dummy ends its walk
    checks = {"recording": (recording, MENUS, (0, 1)), "facing": (facing, ("ultimate",), (0,)), "delay": (delayed, MENUS, (0, 1))}
    with tempfile.TemporaryDirectory(prefix="umvc2-training-replay-") as folder, ThreadPoolExecutor(args.jobs) as pool:
        args.root = Path(folder)
        jobs = []
        for case in args.case or checks:
            check_case, modes, players = checks[case]
            jobs += [pool.submit(check_case, args, rules, player) for rules in modes for player in players]
        for job in jobs:
            print(job.result(), flush=True)


if __name__ == "__main__":
    main()
