"""With the base roster unlocked, the two modes must agree to the pixel.

The same buttons choose a trio on each side in Original and in Ultimate. Every sampled frame of the scene, from the
cursors to the assist boards, the doors and the figures going back, must be the same picture in both. The trios avoid
each side's first default, since Ultimate alone refuses a repeated fighter once the whole roster is open.
Use the native character and colour bits, keeping added fighters unpurchased. linux_secret_factor.py
and linux_kyosuke.py check their tiles and availability separately.

Random Select is the same scene with Left or Right held for each side's first fighter: it must land far from the
default, the same in both rules, and leave the assist to the player.
"""

import argparse
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
from typing import NamedTuple

from linux_setup import scenario_environment


BOOT = "250:start,400:start"
VERSUS = 1
TRAINING = 2
ULTIMATE = 2


class Draft(NamedTuple):
    picks: tuple
    ready: bool


class State(NamedTuple):
    session: tuple
    draft: tuple
    phase: tuple
    cursor: tuple
    sides: int
    training: int
    leave: int
    locked: bool
    scene: tuple
    players: int
    fighters: tuple


def game_symbols(game, *extra):
    names = {"SystemWork", "pl_work", *extra}
    rows = subprocess.check_output(["nm", "-S", "--defined-only", str(game)], text=True).splitlines()
    symbols = {}
    for row in rows:
        fields = row.split()
        if len(fields) == 4 and fields[3] in names:
            symbols[fields[3]] = (int(fields[0], 16), int(fields[1], 16))
    if names - symbols.keys():
        raise AssertionError(f"Missing executable symbols {names - symbols.keys()}")
    return symbols


def read_state(folder, frame, symbols):
    system, _ = symbols["SystemWork"]
    work, work_size = symbols["pl_work"]
    binary = folder / f"state_{frame}.bin"
    offset = 0
    session = scene = players = fighters = None
    with binary.open("rb") as data:
        for row in binary.with_suffix(".txt").read_text().splitlines():
            address, size, name = row.split(maxsplit=2)
            address, size = int(address, 16), int(size)
            if name == "session":
                # The first 34 words carry rules and selection. Later fields may be added.
                prefix = struct.Struct("<34i")
                if size < prefix.size:
                    raise AssertionError("Missing Ultimate selection in the host session")
                data.seek(offset)
                session = prefix.unpack(data.read(prefix.size))
            if address <= system and system + 0x85 <= address + size:
                data.seek(offset + system - address)
                scene = tuple(data.read(5))
                data.seek(offset + system - address + 0x84)
                players = data.read(1)[0]
            if address <= work and work + work_size <= address + size:
                # pl_work.h: six interleaved works, with fighter, color and assist at fixed offsets.
                stride = work_size // 6
                fighters = []
                for i in range(6):
                    base = offset + work - address + stride * i
                    data.seek(base + 1)
                    fighter = data.read(1)[0]
                    data.seek(base + 0x52D)
                    color = data.read(1)[0]
                    data.seek(base + 0x4C9)
                    assist = data.read(1)[0]
                    fighters.append((fighter, color, assist))
            offset += size
    binary.unlink()
    if session is None or scene is None or players is None or fighters is None:
        raise AssertionError(f"Missing state regions in {folder.name} frame {frame}")
    drafts = []
    for side in range(2):
        start = 3 + side * 11
        count = session[start + 9]
        if not 0 <= count <= 3:
            raise AssertionError(f"Invalid team size in {folder.name} frame {frame}: {count}")
        picks = tuple(tuple(session[i:i + 3]) for i in range(start, start + count * 3, 3))
        drafts.append(Draft(picks, bool(session[start + 10])))
    sides, training, leave, locked = session[30:34]
    return State(session[:3], tuple(drafts), session[25:27], session[27:29], sides, training, leave,
                 bool(locked), scene, players, (tuple(fighters[::2]), tuple(fighters[1::2])))


def run(install, folder, disc, seed, inputs, frames, marks, timeout, versus=False, options=None,
        *, config_name="umvc2.cfg"):
    folder.mkdir()
    for name in ("umvc2", "libSDL3.so.0"):
        shutil.copy2(install / name, folder)
    card = folder / "savegame.bin"
    if seed:
        shutil.copyfile(seed, card)
    env = scenario_environment()
    env.update(
        SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy", MVC2_DISC_FILES="1",
        MVC2_CLOCK="1700000000", MVC2_UNLOCK="0", MVC2_FRAMES=str(frames),
        MVC2_PRESS=",".join((BOOT, *inputs)), MVC2_VMU=str(card), MVC2_RDTHREADS="3", MVC2_RDQUALITY="fast+half",
        MVC2_STATE_MIN="all", MVC2_STATE_UNDO="0",
        XDG_CACHE_HOME=str(folder / "cache"), XDG_DATA_HOME=str(folder / "data"),
        XDG_CONFIG_HOME=str(folder / "config"),
    )
    if options:
        env.update(options)
    if marks:
        env["MVC2_STATE_DUMP"] = ",".join(map(str, marks))
    if versus:
        env["MVC2_TEST_PADS"] = "2"
    (folder / config_name).write_text("vsync = off\nrenderer = soft\n", encoding="ascii")
    # A managed data directory (MVC2_DATA) is selected by starting without a disc argument.
    command = [str(folder / "umvc2")]
    if disc is not None and (disc / "manifest.txt").is_file():
        env.update(MVC2_DATA=str(disc), RECOMPLAUNCHER_DATA="")
    elif disc is not None:
        command.append(str(disc))
    result = subprocess.run(command, cwd=folder, env=env,
                            capture_output=True, text=True, timeout=timeout)
    if result.returncode or f"after {frames} frames shown" not in result.stderr:
        raise AssertionError(f"{folder.name} stopped before frame {frames}\n{result.stderr}\n{result.stdout}")
    if not card.is_file() or card.stat().st_size != 131072:
        raise AssertionError(f"{folder.name} did not produce a 128 KiB VMU")
    return result.stderr


# The menus differ by one line, and both reach the select scene on the same frame.
MENUS = {
    ("versus", 0): "520:right,560:b4,640:b4,875:b4",
    ("versus", 2): "520:right,560:b4,600:down,640:b4,875:b4",
    ("training", 0): "520:left,570:b4,640:b4",
    ("training", 2): "520:left,570:b4,600:down,640:b4",
}
DEFAULTS = ((19, 20, 21), (23, 22, 6))
# One step from each side's first default, with another assist each time.
STEPS = (("left", "down", "up"), ("right", "down", "up"))
FIGHTERS = (((1, 0), (18, 1), (20, 2)), ((9, 0), (11, 1), (22, 2)))


# Held past the half second, then let go: where one step and an ordinary pick would leave the cursor.
HELD = (("left", 1), ("right", 9))


def picks(mode):
    events, start = [], 1060
    if mode == "random":
        events = [f"{at}:{pad}{key}" for at in range(start, start + 120, 5)
                  for pad, key in (("", "left"), ("p2", "right"))]
        events += [f"{at}:{pad}b1" for at in (start + 140, start + 250) for pad in ("", "p2")]
        start += 130
    for side, steps in enumerate(STEPS):
        pad = "p2" if side and mode != "training" else ""
        if side and mode == "training":
            start += 700
        for i, step in enumerate(steps):
            if mode == "random" and i == 0:
                continue
            at = start + 220*i
            events += [f"{at}:{pad}{step}", f"{at + 20}:{pad}b{i + 1}"]
            events += [f"{at + 65 + 20*n}:{pad}down" for n in range(i)]
            events.append(f"{at + 130}:{pad}b1")
    last = start + 440 + 130
    events += [f"{last + 60*i}:{pad}b4" for i in range(6) for pad in (("",) if mode == "training" else ("", "p2"))]
    return events, last


def compare(install, root, disc, seed, symbols, mode, timeout):
    # SystemWork.char_open[0:2] and char_open_all[0:2] in include/system.h. Unlock All
    # would also draw Ultimate's additional cells and deliberately change the picture.
    masks = (0xf8ffffff, 0x07ffffff) * 2
    owned = ",".join(f"{symbols['SystemWork'][0] + 0x30 + 4*i:x}:4:{value}@570" for i, value in enumerate(masks))
    events, last = picks(mode)
    shots = range(1000, last + 1, 6)
    folders = []
    for rules in (0, ULTIMATE):
        folder = root / f"{mode}-{'ultimate' if rules else 'original'}"
        menu = MENUS["training" if mode == "training" else "versus", rules]
        run(install, folder, disc, seed, (menu, *events), last + 1320, (last + 1310,), timeout,
            versus=mode != "training", options={"MVC2_KEEP": owned, "MVC2_SHOT": ",".join(map(str, shots)),
                                              "MVC2_STATE_RAM": "0c000000-0c000010"})
        state = read_state(folder, last + 1310, symbols)
        teams = tuple(tuple((fighter, assist) for fighter, _, assist in side) for side in state.fighters)
        number = TRAINING if mode == "training" else VERSUS
        if mode == "random":
            first = tuple(team[0] for team in teams)
            if any(fighter in DEFAULTS[side] or fighter == HELD[side][1] or assist
                   for side, (fighter, assist) in enumerate(first)) or first[0] == first[1]:
                raise AssertionError(f"{folder.name}: Random Select left the cursors on {first}")
            expected = tuple((pick, *team[1:]) for pick, team in zip(first, FIGHTERS))
            if folders and first != chosen:
                raise AssertionError(f"{folder.name}: drew {first}, Original {chosen}")
            chosen = first
        else:
            expected = FIGHTERS
        if state.session != (1, number, rules) or state.scene[2:4] != (2, 3) or teams != expected:
            raise AssertionError(f"{folder.name}: expected a fight with {expected}, got {state}")
        folders.append(folder)
    pictures = [[(folder / f"shot_{n}.bmp").read_bytes() for n in shots] for folder in folders]
    different = [n for n, a, b in zip(shots, *pictures) if a != b]
    if different:
        raise AssertionError(f"{mode}: the select scene differs from Original on frames {different}")
    if len(set(pictures[0])) < len(shots) // 2:
        raise AssertionError(f"{mode}: the select scene did not move")
    print(f"{mode}: {len(shots)} select frames match Original", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("game", type=Path, help="Linux game folder containing umvc2 and libSDL3.so.0")
    parser.add_argument("disc", type=Path, help="Managed game directory with both discs imported")
    parser.add_argument("--case", choices=("versus", "training", "random"), action="append", help="Run only the selected modes")
    parser.add_argument("--timeout", type=int, default=230, help="Timeout in seconds per game run")
    args = parser.parse_args()
    game, disc = args.game.resolve(), args.disc.resolve()
    symbols = game_symbols(game / "umvc2")
    with tempfile.TemporaryDirectory(prefix="mvc2-selection-") as directory:
        root = Path(directory)
        run(game, root / "boot", disc, None, (), 500, (), args.timeout)
        for mode in args.case or ("versus", "training", "random"):
            compare(game, root, disc, root / "boot/savegame.bin", symbols, mode, args.timeout)


if __name__ == "__main__":
    main()
