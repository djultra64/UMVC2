"""Exercise local rematches, fresh picks and Training on an unstripped Linux build."""

import argparse
from pathlib import Path
import struct
import tempfile

from linux_results import expect, value
from linux_colors_match import bitmap
from linux_selection import TRAINING, VERSUS, game_symbols, read_state, run
from linux_ultimate import REMATCH_START, TRIO, WOLVERINES, controls, picks, read_lineups, read_region, read_works, verify


def at(start, events):
    return ",".join(f"{start + int(n)}:{key}" for n, key in
                    (item.split(":") for item in events.split(",")))


def live_order(works, side):
    members = sorted((p for p in works[side::2] if value(p, 0x420)), key=lambda p: p[0x411])
    return [(p[1], p[0x52D], p[0x4C9]) for p in members]


def rematch(name, game, disc, root, symbols):
    folder = root / name
    fresh = name in ("fresh", "cursor")
    if name == "original":
        rule, start = 0, 3630
        script = "520:right,560:b4,605:b4,875:b4," + ",".join(
            f"{i}:{key}" for i in range(1050, 2050, 45) for key in ("b1", "p2b1"))
    else:
        rule = 2
        script, last = controls(VERSUS, (TRIO, WOLVERINES))
        script += "".join(f",{n}:b6,{n}:p2b3" for n in range(last + 340, last + 781, 5))
        start = last + 1630
        if name == "order":
            script += f",{start - 250}:b1,{start - 250}:b4"  # tag after the opening reorders
    marks = [-270, -20, 435, 500, 1740]
    script += f",{start + 475}:confirm"
    if fresh:
        if name == "cursor":
            script += f",{start+505}:p2down,{start+535}:p2confirm"
        else:
            # Keep Back held into the character screen. The next scene must not exit.
            script += "".join(f",{start + n}:p2back" for n in range(535, 1131, 5))
        script += "," + at(start, "782:b4,842:b4")
        events, end = picks(VERSUS, (WOLVERINES, TRIO), start + 1180)
        script += "," + ",".join(events)
        end -= start
        # The first side to finish chooses the speed.
        script += "".join(f",{start + end + 60*i}:{key}" for i in range(6) for key in ("b4", "p2b4"))
        marks.extend((1080, end + 1310))
    else:
        script += f",{start + 535}:p2confirm"
    # Shorten the round. Damage a player to avoid a tie except for the explicit draw case.
    work, total = symbols["pl_work"]
    changes = f"{symbols['vs_sys_work'][0] + 0x40:x}:2:257@{start}"
    if name != "draw":
        changes += f",{work + total//6 + 0x420:x}:2:22@{start - 6}"
    options = {"MVC2_POKE": changes}
    if name == "cursor":
        options.update(MVC2_RDQUALITY="fast", MVC2_SHOT=f"{start+435},{start+530}")
    run(game, folder, disc, root / "boot/savegame.bin", (script,), start + max(marks) + 15,
        [start + m for m in marks], 230, versus=True, options=options)
    if name == "cursor":
        for offset, y2 in ((435, 255), (530, 286)):
            pixels, width, height = bitmap(folder, start + offset)
            for x, y in ((310, 255), (545, y2)):
                pos = (height - 1 - y if height > 0 else y) * width + x
                expect(pixels[pos] & 0xffffff == 0x00ff15, f"Missing rematch cursor at {x},{y}")
    winner = -1 if name == "draw" else 0
    initial = read_works(folder, start - 270, symbols)
    order = [live_order(initial, side) for side in range(2)]
    if name == "order":
        expect([team[0][0] for team in order] == [16, 57], "initial order not applied")
        expect(live_order(read_works(folder, start - 20, symbols), 0)[0][0] == 56, "missing tag")
    for mark, voted in [(435, 0), (500, 1)]:
        session = read_region(folder, start + mark, symbols["session"])
        decision = struct.unpack_from("<4i", session, REMATCH_START * 4)
        expect(decision == (1, voted, winner, rule), f"{name}: wrong votes or result {decision}")
        for side, team in enumerate(order):
            offset = REMATCH_START + 8 + side * 3
            fighters = struct.unpack_from(f"<{len(team)}i", session, offset * 4)
            expect(fighters == tuple(p[0] for p in team), f"{name}: wrong result order")
    finish = start + max(marks)
    final = read_works(folder, finish, symbols)
    records = [tuple(p[0x540:0x543]) for p in final[:2]]
    expected = [(0, 0, 1)] * 2 if winner == -1 else [(1, 0, 0), (0, 1, 0)]
    expect(records == expected, f"{name}: wrong number of results {records}")
    if fresh:
        expect(all(data[-2:] == (0, 0) for data in read_lineups(folder, start + 1080)), "old lineup")
        blank = read_state(folder, start + 1080, symbols)
        expect(not blank.locked and all(not d.picks and not d.ready for d in blank.draft), "old draft")
        verify(folder, VERSUS, (WOLVERINES, TRIO), finish, symbols)
    else:
        stage = symbols["stage_no"]
        expect(read_region(folder, start - 270, stage) == read_region(folder, finish, stage), "changed stage")
        expect(read_region(folder, finish, symbols["vs_sys_work"])[0] == 4, "failed to restart combat")
        expect([live_order(final, side) for side in range(2)] == order, "lost opening order or color")
        expect(read_lineups(folder, start - 270) == read_lineups(folder, finish), "changed permissions")
        expect(all(value(p, 0x420) in (144, 0) for p in final), "damage carried over")
        expect(read_state(folder, finish, symbols).session == (1, VERSUS, rule), "changed rules")


def training(name, game, disc, root, symbols):
    folder = root / name
    work, total = symbols["pl_work"]
    teams = (WOLVERINES, TRIO)
    script, last = controls(TRAINING, teams)
    start = last + 1420
    options = {}
    if name.startswith("reset"):
        # Move and reduce both leads' health. Select RESET FIGHT twice from opposite directions.
        events = ("-90:right,-85:right,-80:right,-75:right,0:start,25:down,45:down,65:down,88:b4,"
                  "1300:start,1325:up,1345:up,1365:up,1390:b4")
        options["MVC2_POKE"] = ",".join(f"{work + total//6 * side + offset:x}:2:26@{start - 8}"
                                      for side in (0, 1) for offset in (0x420, 0x424))
        marks = (-100, 80, 1030, 1420, 2470)
    elif name == "stage":
        # Training Menu, STAGE CHANGE: the next one starts the fight again there. Then RESET FIGHT keeps it.
        events = ("0:start,25:down,45:b4,115:right,135:down,195:b4,250:right,280:b4,"
                  "1300:start,1325:down,1345:down,1365:down,1390:b4")
        marks = (-100, 1150, 2450)
    elif name.startswith("auto"):
        events = ("0:start,25:down,45:b4,95:down,115:b4,165:b4,215:down,235:down,255:down,"
                  "275:right,300:b5,350:b5,400:b5,445:start")
        options["MVC2_POKE"] = ",".join(f"{work + total//6 + offset:x}:2:15@{start + 500}"
                                      for offset in (0x420, 0x424))
        marks = (490, 610)
    else:
        # Change player, choose Computer, or switch to two independent controllers.
        mode = ("reselect", "computer", "two-pads").index(name)
        events = "0:start,25:down,45:b4,95:down,"
        if mode == 0:
            events += "115:up,135:right,155:b4"
        elif mode == 1:
            events += "115:b4,165:down,210:b4"
        else:
            events += "115:b4,165:down,185:down,210:b4"
        # Two pads choose together, as in Versus.
        chosen, end = picks(VERSUS if mode == 2 else TRAINING, (TRIO, WOLVERINES), 580)
        events += "," + ",".join(chosen)
        events += "".join(f",{end + i*60}:b4" for i in range(6))
        if mode == 2:
            events += f",{end + 1420}:p2b1,{end + 1420}:p2b4"
        marks = (530, end + 1380, end + 1620)
    run(game, folder, disc, root / "boot/savegame.bin", (script, at(start, events)), start + max(marks) + 15,
        [start + n for n in marks], 230, options=options, versus=name == "two-pads")
    finish = start + max(marks)
    final = read_works(folder, finish, symbols)
    info = read_region(folder, finish, symbols["training_work"])
    expect(not info[0x1C] and read_region(folder, finish, symbols["vs_sys_work"])[0] == 4, "training stopped")
    if name.startswith("reset"):
        before = read_works(folder, start - 100, symbols)
        paused = read_works(folder, start + 80, symbols)
        expect(all(value(p, 0x420) == 26 for p in paused[:2]), "missing damage fixture")
        expect(value(before[0], 0x34, "i") != value(paused[0], 0x34, "i"), "player did not move")
        expect(read_region(folder, start + 1420, symbols["vs_sys_work"])[0] == 0, "second reset ignored")
        for n in (1030, 2470):
            mark = start + n
            after = read_works(folder, mark, symbols)
            for side in (0, 1):
                expect(after[side][0x34:0x38] == before[side][0x34:0x38], "position not restored")
            expect(read_region(folder, mark, symbols["stage_no"]) == read_region(folder, start - 100, symbols["stage_no"]),
                   "changed stage")
            verify(folder, TRAINING, teams, mark, symbols)
    elif name == "stage":
        stages = [read_region(folder, start + n, symbols["stage_no"])[0] for n in marks]
        expect(stages == [11, 0, 0], f"wrong training stages {stages}")
        for n in marks[1:]:
            verify(folder, TRAINING, teams, start + n, symbols)
    elif name.startswith("auto"):
        expect(info[8] == 1 and info[15] == 1, "auto change not enabled for dummy")
        expect(live_order(final, 1)[0][0] in {16, 56}, "wrong partner after auto tag")
        expect(value(final[1], 0x420) == 15, "missing low-health fixture")
    else:
        blank = read_state(folder, start + 530, symbols)
        expect(not blank.locked and all(not d.picks for d in blank.draft), "draft not reset")
        expect((info[4], value(info, 15, "b")) == (mode, (1, -1, 0)[mode]), "wrong dummy control")
        expect([p[0] for p in live_order(final, 0)] == [8, 56, 16], "player not replaced")
        expect(set(p[0] for p in live_order(final, 1)) == {7, 57, 52}, "dummy not replaced")
        expect(final[1][0x525] == int(mode == 1), "wrong CPU control")
        if mode == 2:
            expect(live_order(final, 1)[0][0] == 57, "P2 tag did not reach the dummy")


def main():
    versus = ("original", "order", "draw", "fresh", "cursor")
    practice = ("reset", "stage", "auto", "reselect", "computer", "two-pads")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("disc", type=Path)
    parser.add_argument("--case", action="append", choices=versus + practice)
    args = parser.parse_args()
    game, disc = args.game.resolve(), args.disc.resolve()
    symbols = game_symbols(game / "umvc2", "vs_sys_work", "training_work", "stage_no", "session")
    with tempfile.TemporaryDirectory(prefix="mvc2-replay-") as tmp:
        root = Path(tmp)
        run(game, root / "boot", disc, None, (), 500, (), 180)
        for name in args.case or versus + practice:
            (rematch if name in versus else training)(name, game, disc, root, symbols)
            print(f"{name} passed", flush=True)


if __name__ == "__main__":
    main()
