"""Follow the opponent through Kyosuke's shoulder throw and Final Symphony, frame by frame.

    python3 -B ports/tests/scenarios/linux_kyosuke_reactions.py GAME DATA [--jobs 4] [--rivals 19,0 | all] [--trace]

GAME contains umvc2 and libSDL3.so.0, DATA the game and the Japanese CvS2 fighter files. Every move is made
with the controller. Only the two starting positions and the meter are set, before the fighters meet.

Checked on both sides, in the middle and with either fighter against the wall:
  - no jump between two displayed frames while held, at the release or in the flight;
  - a hurt pose at all times, never the guard, and no change of facing as Kyosuke lets go;
  - the throw goes behind him with either lever, and lands near Kyosuke, in front of him, on the back;
  - Final Symphony makes its 13 contacts and sends the opponent the way Kyosuke faces.
--rivals all repeats both moves in the middle of the stage against the whole roster.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import struct
import tempfile
from typing import NamedTuple

from linux_kyosuke import number, versus
from linux_selection import game_symbols, run
from linux_ultimate import CVS2_GRID, choose, read_works


WALK = [f"{t}:right" for t in range(0, 43, 5)]
THROW = {"throw": ["46:right", "46:b2"], "throw-back": ["46:left", "46:b2"]}
SYMPHONY = ["43:right", "48:right", "48:down", "53:down", "58:down", "58:left", "63:left", "65:b4", "65:b5"]
# Kyosuke's and the opponent's starting x. Negative mirrors come from the side argument.
PLACES = {"middle": (-150, 60), "rival-wall": (1160, 1235), "kyosuke-wall": (-1235, -1160)}
WALL = 1245
MATES = (39, 15, 19)
CAUGHT, HELD, FLYING, DOWN = 2, 0, 1, 2
TUMBLE_UP, TUMBLE, LYING = (17, 13), (18, 13), (26, 13)
# (animation, group) while held. 13 is damage, 16 being thrown.
POSES = {
    "throw": {(2, 13), (1, 16), (4, 16), (5, 16), (14, 16), (15, 16)},
    "symphony": {(1, 16), (2, 13), (5, 13), TUMBLE_UP, TUMBLE},
}
# Most a target may cover in one simulation step, across and up. Turbo shows some frames two steps apart.
STEP = {"throw": (23, 24), "throw-back": (23, 24), "symphony": (24, 26)}
FLIGHT_STEP = (27, 26)  # let go, the lightest fighters fly faster than they were carried
POSES["throw-back"] = POSES["throw"]


class Frame(NamedTuple):
    tick: int
    me: tuple       # x, y
    him: tuple      # x, y
    facing: int     # Kyosuke's, 1 to the right
    drawn: int      # the opponent's
    act: tuple      # both acts
    routine: int    # the opponent's routine_1
    phase: tuple    # catch_type, routine_2
    pose: tuple
    combo: int
    life: int
    wall: int


def frame(tick, works):
    me, him = works[:2]
    return Frame(tick, struct.unpack_from("<ff", me, 0x34), struct.unpack_from("<ff", him, 0x34), me[0x130],
                 him[0x130], (me[0x1D0], him[0x1D0]), him[5], (him[0x1F6], him[6]), (him[0x158], him[0x159]),
                 number(him, 0x26C), number(him, 0x420), him[0x1FD])


def controls(rival):
    if rival not in MATES[:2]:
        return versus(opponent=rival)
    events, _ = versus()
    events = [e for e in events if ":p2" not in e and not e.endswith(":b4")] + events[:1]
    team = (rival, *(m for m in MATES if m != rival))
    picks, last = choose([(m, 0) for m in team], 1, 1060, CVS2_GRID)
    events = list(dict.fromkeys(events)) + [f"{t}:p2{key}" for t, key in picks]
    for t in range(last, last + 360, 60):
        events += [f"{t}:b4", f"{t}:p2b4"]
    return events, last + 1400


def record(game, data, folder, symbols, move, place, side, rival):
    keys, start = controls(rival)
    events = (WALK if place == "middle" else []) + THROW.get(move, SYMPHONY)
    swap = {"left": "right", "right": "left"} if side < 0 else {}
    for event in events:
        tick, key = event.split(":")
        keys.append(f"{start + int(tick)}:{swap.get(key, key)}")
    base, size = symbols["pl_work"]
    pokes = [f"{symbols['vs_sys_work'][0] + 0x5a:x}:2:771@{start - 30}"]
    # The camera walks to the wall, so hold both there while it does.
    for back in range(20, 21 if place == "middle" else 261, 10):
        for slot, x in enumerate(PLACES[place]):
            bits = struct.unpack("<I", struct.pack("<f", x * side))[0]
            pokes.append(f"{base + size // 6 * slot + 0x34:x}:4:{bits}@{start - back}")
    ticks = range(40, 200) if move in THROW else range(100, 470)
    run(game, folder, None, None, keys, start + ticks[-1] + 2, [start + t for t in ticks], 600, True,
        dict(MVC2_DATA=str(data), RECOMPLAUNCHER_DATA="", MVC2_STAGE="102", MVC2_UNLOCK="1",
             MVC2_STATE_RAM="0c000000-0c000010", MVC2_POKE=",".join(pokes)))
    frames = []
    for tick in ticks:
        frames.append(frame(tick, read_works(folder, start + tick, symbols)))
        (folder / f"state_{start + tick}.bin").unlink()
    return frames


def check(frames, move, place, side):
    def need(condition, message, f=None):
        if not condition:
            raise AssertionError(message + (f"\n  {f}" if f else ""))

    caught = [i for i, f in enumerate(frames) if f.routine == CAUGHT]
    need(caught, "the move never took hold")
    first = caught[0]
    held = [i for i in caught if frames[i].phase[0] == HELD]
    flight = [i for i in caught if frames[i].phase == (1, FLYING)]
    need(held and flight, "the target was never let go")
    release = flight[0]
    need(held[-1] < release <= held[-1] + 9, "the hold and the release are not consecutive")

    # A few fighters stand slightly under the others' floor.
    floor = min(0, frames[first - 1].him[1])
    for i in range(first + 1, flight[-1] + 2):
        a, b = frames[i - 1], frames[i]
        across, up = STEP[move] if i <= release else FLIGHT_STEP
        dx, dy = (abs(q - p) for p, q in zip(a.him, b.him))
        need(dx <= 2 * across and dy <= 2 * up, f"jump of {dx:.0f}, {dy:.0f}", b)
        need(b.him[1] >= floor - 0.01, "target under the floor", b)
    for i in held:
        need(frames[i].pose in POSES[move], f"unexpected pose {frames[i].pose}", frames[i])
    before = frames[held[-1]]
    need(all(frames[i].drawn == before.drawn for i in range(held[-1], flight[-1] + 1)), "turned round at the release",
         frames[release])

    landed = next((f for f in frames[release:] if f.phase == (1, DOWN)), None)
    need(landed and landed.pose == LYING, "did not land on the back", landed)
    ahead = 1 if landed.facing else -1
    need(ahead == (-side if move in THROW else side), "Kyosuke faces the wrong way", landed)
    gone = (landed.him[0] - before.him[0]) * ahead
    at_wall = abs(landed.him[0]) > WALL - 1
    need(gone > 100 or at_wall and gone >= 0, f"left the wrong way, {gone:.0f}", landed)
    if move in THROW:
        distance = (landed.him[0] - landed.me[0]) * ahead
        need(distance < 200 and (distance > 60 or at_wall), f"landed {distance:.0f} away from Kyosuke", landed)
        need(before.combo == 1 and before.life == 144 and landed.life < 144, "the throw must hurt once, as he lets go")
    else:
        need(landed.combo == 13, f"{landed.combo} contacts out of 13", landed)
        for i in range(first + 2, release):
            # The blow counts up to one frame before the new pose shows, and landing also ends the tumble.
            if frames[i - 1].pose == TUMBLE and frames[i].pose != TUMBLE:
                need(frames[i].combo > frames[i - 2].combo or frames[i].him[1] <= 0, "left the tumble without a blow",
                     frames[i])
    # Fighters hop and shift weight in their own idle, but both must be free again.
    need(frames[-1].routine == 0 and frames[-1].act[0] == 0 and frames[-1].act[1] == 0, "still trapped", frames[-1])


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("game", type=Path)
    parser.add_argument("data", type=Path)
    parser.add_argument("--jobs", type=int, default=4)
    parser.add_argument("--rivals", default="19,0")
    parser.add_argument("--trace", action="store_true", help="print every frame recorded")
    args = parser.parse_args()
    game, data = args.game.resolve(), args.data.resolve()
    symbols = game_symbols(game / "umvc2", "vs_sys_work")
    if args.rivals == "all":
        rivals = sorted({c for row in CVS2_GRID for c in row if c >= 0})
        cases = [(move, "middle", side, r) for r in rivals for move, side in (("throw", 1), ("throw-back", -1), ("symphony", -1))]
    else:
        cases = [(move, place, side, int(r)) for r in args.rivals.split(",") for move in ("throw", "throw-back", "symphony")
                 for place in PLACES for side in (1, -1)]
    failed = 0
    with tempfile.TemporaryDirectory(prefix="kyosuke-reactions-") as temp, ThreadPoolExecutor(args.jobs) as pool:
        def one(case):
            move, place, side, rival = case
            name = f"{move} {place} {'right' if side > 0 else 'left'} against {rival}"
            frames = []
            try:
                frames = record(game, data, Path(temp) / name.replace(" ", "-"), symbols, *case)
                check(frames, move, place, side)
                return name, None, frames
            except AssertionError as error:
                return name, error, frames
        for name, error, frames in pool.map(one, cases):
            print(f"{name} {'FAILED: ' + str(error) if error else 'passed'}", flush=True)
            failed += error is not None
            if args.trace:
                print(*frames, sep="\n", flush=True)
    if failed:
        raise SystemExit(f"{failed} of {len(cases)} failed")


if __name__ == "__main__":
    main()
