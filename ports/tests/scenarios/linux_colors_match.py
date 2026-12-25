"""Check local designs, mirror prompts and team changes in selection and combat."""

import argparse
from array import array
from dataclasses import dataclass
import json
from pathlib import Path
import struct
import sys
import tempfile

from linux_media import new_card, play, prepare
from linux_selection import game_symbols

RUBY_HEART = 0x13

VERSUS = "250:start,400:start,520:right,560:b4,600:b4,875:b4,924:p2b4,"
PREPARE = VERSUS + "1080:p2left,1120:b1,1140:p2b1,"
PICKS = ",".join(f"{n}:{p}b1" for n in range(1260, 2281, 50) for p in ("", "p2"))
# Tag to SonSon, then call Ruby from the first reserve slot.
ASSIST_INPUT = ",2510:b1,2510:b4,2650:b3,2680:b3"
BEFORE, AFTER, REPICK = 1199, 1220, 1248
FIGHT, ASSIST, BACK_FIGHT = 2450, 2676, 2730
PINK = 0xFF00CC


@dataclass(frozen=True)
class Fighter:
    id: int
    selected_color: int
    fight_color: int
    assist_type: int
    active: bool
    team_position: int
    position: bytes
    health: int
    action: int
    obj_flag: int
    armor: int
    hyper_stop: int
    team_move: int
    tackle_frames: int


@dataclass(frozen=True)
class State:
    scene: tuple
    players: int
    stage: int
    fight: int
    fighters: tuple
    palette: bytes


def snapshot(folder, frame, symbols):
    binary = folder / f"state_{frame}.bin"
    index = binary.with_suffix(".txt")
    regions = []
    offset = 0
    for row in index.read_text(encoding="ascii").splitlines():
        addr, size, name = row.split(maxsplit=2)
        start, length = int(addr, 16), int(size)
        regions.append((start, length, offset, name))
        offset += length
    assert binary.stat().st_size == offset, f"Incomplete state dump at frame {frame}"
    with binary.open("rb") as data:
        def read(address, size):
            start, _, pos, _ = next(r for r in regions if r[0] <= address and address + size <= r[0] + r[1])
            data.seek(pos + address - start)
            return data.read(size)

        system = read(*symbols["SystemWork"])
        work = read(*symbols["pl_work"])
        versus = read(*symbols["vs_sys_work"])
        stage = read(*symbols["stage_no"])[0]
        palette = next((addr, size) for addr, size, _, name in regions if name == "palette")
        palette = read(*palette)
    binary.unlink()
    index.unlink()

    # PLAYER_WORK has six interleaved slots. Use the game's documented 32-bit layout.
    stride = len(work) // 6
    fighters = tuple(
        Fighter(block[1], block[0x52D], block[0x25], block[0x4C9], bool(block[0]), block[0x411],
                block[0x34:0x40], struct.unpack_from("<h", block, 0x420)[0], block[0x1d0],
                struct.unpack_from("<i", block, 0xcc)[0], block[0x202], block[0x248], block[0x255],
                struct.unpack_from("<i", block, 0x2a4 + 4 * 9)[0] if block[1] == 58 else 0)
        for block in (work[i * stride:(i + 1) * stride] for i in range(6))
    )
    return State(tuple(system[:5]), system[0x84], stage, versus[0], fighters, palette)


def bitmap(folder, frame):
    raw = (folder / f"shot_{frame}.bmp").read_bytes()
    offset = struct.unpack_from("<I", raw, 10)[0]
    width, height, _, bits = struct.unpack_from("<iiHH", raw, 18)
    assert raw[:2] == b"BM" and (width, abs(height), bits) == (854, 480, 32), (width, height, bits)
    pixels = array("I")
    pixels.frombytes(raw[offset:])
    if sys.byteorder != "little":
        pixels.byteswap()
    assert len(pixels) == width * abs(height), frame
    return pixels, width, height


def changed_pixels(original, changed):
    before, width, height = original
    after, new_width, new_height = changed
    assert (width, height) == (new_width, new_height)
    for i, (a, b) in enumerate(zip(before, after)):
        if a != b:
            y = height - 1 - i // width if height > 0 else i // width
            yield i % width, y, b & 0xFFFFFF


def pink_sides(bitmap_data):
    pixels, width, height = bitmap_data
    rows = range(180, 460)
    sides = (range(100, 340), range(500, 780))
    return tuple(sum((pixels[(height - 1 - y if height > 0 else y) * width + x] & 0xFFFFFF) == PINK
                     for y in rows for x in xs) for xs in sides)


def select_pixels(folder, frame, side):
    # RGB4444 pink appears as RGB555 in the native compressed side sprite.
    pixels, width, height = bitmap(folder, frame)
    xs = range(0, 160) if side == 0 else range(687, 854)
    return sum((pixels[(height - 1 - y if height > 0 else y) * width + x] & 0xf0f0f0) == 0xf000c0
               for y in range(180, 420) for x in xs)


def ruby_colors(state, expected, fighting=False):
    point = state.fighters[:2]
    assert tuple(p.id for p in point) == (RUBY_HEART, RUBY_HEART), point
    assert tuple(p.selected_color for p in point) == expected, (point, expected)
    if fighting:
        assert state.scene[2:4] == (2, 3) and state.fight == 4 and state.players == 3, state.scene
        assert tuple(p.fight_color for p in point) == expected, (point, expected)
        assert all(p.active and p.team_position == 0 for p in point), point
    else:
        assert state.scene[2:4] == (1, 3), state.scene


def run_case(install, disc, root, symbols, seed, name, colors, answer, frames, marks, shots, assist=True):
    folder = root / name
    prepare(install, folder, seed)
    if colors:
        changes = [["A1", RUBY_HEART, index, 0, swatch, 0xF0C] for index in colors for swatch in range(1, 16)]
        (folder / "umvc2_colors.json").write_text(json.dumps({"version": 1, "changes": changes}) + "\n",
                                               encoding="ascii")
    play(folder, disc, PREPARE + answer + PICKS + (ASSIST_INPUT if assist else ""), frames, shots,
         MVC2_TEST_PADS="2", MVC2_STATE_MIN="all", MVC2_STATE_DUMP=",".join(map(str, marks)))
    states = {frame: snapshot(folder, frame, symbols) for frame in marks}
    assert (folder / "savegame.bin").read_bytes() == seed.read_bytes(), f"{name} changed the virtual VMU"
    return folder, states


def controls(install, disc, root, symbols, seed):
    cases = (run_case(install, disc, root, symbols, seed, name, colors, "1200:p2confirm,", 2710,
                      (BEFORE, FIGHT, ASSIST), (1130, BEFORE, FIGHT, ASSIST))
             for name, colors in (("stock", ()), ("p1-only", (0,))))
    (stock, stock_state), (p1, p1_state) = cases
    ruby_colors(stock_state[BEFORE], (0, 1))
    ruby_colors(stock_state[FIGHT], (0, 1), fighting=True)
    assert stock_state == p1_state, "P1's custom design changed logical state or the source palette"

    assert select_pixels(stock, 1130, 0) < 64 and select_pixels(p1, 1130, 0) > 5000
    assert all(x < 270 for x, y, rgb in changed_pixels(bitmap(stock, 1130), bitmap(p1, 1130))), (
        "Editing the left sprite affected the globe or the other player"
    )
    changed = list(changed_pixels(bitmap(stock, FIGHT), bitmap(p1, FIGHT)))
    assert len(changed) > 5000, "The first Ruby did not use her custom design"
    assert all(100 <= x < 340 and 180 <= y < 460 and rgb == PINK for x, y, rgb in changed), (
        "The custom design changed pixels outside Ruby's sprite or used an unexpected color"
    )

    # The same Ruby is a reserve with a live assist while SonSon (slot 2) stays on point.
    ruby, sonson = (p1_state[ASSIST].fighters[i] for i in (0, 2))
    assert ruby.active and ruby.team_position == 1 and sonson.active and sonson.team_position == 0, (ruby, sonson)
    assist = list(changed_pixels(bitmap(stock, ASSIST), bitmap(p1, ASSIST)))
    assert sum(rgb == PINK for _, _, rgb in assist) > 5000, "Ruby's assist did not use her custom design"
    assert all(330 <= x < 540 and 200 <= y < 460 for x, y, _ in assist), "The assist changed pixels elsewhere"
    print(f"Stock and P1 design agree in game state and VMU. Ruby has {len(changed)} changed fight pixels "
          f"and {len(assist)} changed assist pixels.", flush=True)
    return p1, p1_state


def mirror(install, disc, root, symbols, seed, p1, p1_state):
    confirm, states = run_case(install, disc, root, symbols, seed, "mirror-confirm", (0, 1), "1200:p2confirm,",
                               2710, (AFTER, FIGHT, ASSIST), (BEFORE, AFTER, FIGHT, ASSIST))
    assert select_pixels(confirm, BEFORE, 1) > 5000 and select_pixels(confirm, AFTER, 1) < 64
    ruby_colors(states[AFTER], (0, 1))
    ruby_colors(states[FIGHT], (0, 1), fighting=True)
    for frame in (FIGHT, ASSIST):
        expected = p1_state[frame]
        assert states[frame] == expected, f"Confirm changed the battle state or source palette at frame {frame}"
        assert bitmap(confirm, frame) == bitmap(p1, frame), f"Confirm did not restore P2's native sprite at frame {frame}"
    assert bitmap(confirm, BEFORE) != bitmap(p1, BEFORE), "P2's identical design did not open a selection prompt"
    print("Mirror confirm preserved P2's index 1 and the original sprite through the fight.", flush=True)

    back, states = run_case(install, disc, root, symbols, seed, "mirror-back", (0, 1),
                            "1200:p2back,1235:p2b2,", 2770, (REPICK, BACK_FIGHT), (BEFORE, BACK_FIGHT), assist=False)
    ruby_colors(states[REPICK], (0, 2))
    ruby_colors(states[BACK_FIGHT], (0, 2), fighting=True)
    left, right = pink_sides(bitmap(back, BACK_FIGHT))
    assert left > 5000 and right < 64, ("Expected only P1's custom sprite after P2 selected color 03", left, right)
    print("Mirror back let P2 select color 03 and kept P1's custom sprite and the VMU.", flush=True)


def borrowed(install, disc, root, symbols, seed):
    # With a new card, Unlock All permits selecting 05 but leaves its design locked.
    # Give P1 a stored pink design for 05. Have P2 copy the *factory* 05 into 01.
    folder = root / "borrowed"
    prepare(install, folder, seed)
    with (disc / f"PL{RUBY_HEART:02X}_DAT.BIN").open("rb") as data:
        data.seek(8)
        base = struct.unpack("<I", data.read(4))[0]
        data.seek(base + 4 * 256)
        factory = struct.unpack("<16H", data.read(32))
    changes = [["A1", RUBY_HEART, i, 0, k, c & 0xfff if i == 0 else 0xf0c]
               for i in (0, 4) for k, c in enumerate(factory) if k and c >> 12]
    path = folder / "umvc2_colors.json"
    path.write_text(json.dumps({"version": 1, "changes": changes}), encoding="ascii")
    before = path.read_bytes()
    script = PREPARE.replace("1120:b1", "1120:b3") + "1200:p2back,1235:p2b2," + PICKS
    play(folder, disc, script, 1300, (BEFORE,), MVC2_TEST_PADS="2", MVC2_UNLOCK="1",
         MVC2_STATE_MIN="all", MVC2_STATE_DUMP=f"{BEFORE},{REPICK}")
    ruby_colors(snapshot(folder, BEFORE, symbols), (4, 0))
    ruby_colors(snapshot(folder, REPICK, symbols), (4, 2))
    assert select_pixels(folder, BEFORE, 0) < 64
    assert path.read_bytes() == before and (folder / "savegame.bin").read_bytes() == seed.read_bytes()
    print("Borrowed 05 used its factory look. P2 could repick after copying that look into 01.", flush=True)


def reorder(install, disc, root, symbols, seed):
    # Promote P1's second and P2's third pick before the match. Then call
    # the former P1 lead as an assist. Each marker follows the fighter ID.
    hold = ",".join(f"{n}:{btn}" for n in range(1840, 2130, 5) for btn in ("b3", "p2b6"))
    keys = PREPARE + "1200:p2confirm," + PICKS + "," + hold + ",2600:b3"
    folder = root / "reordered"
    prepare(install, folder, seed)
    changes = [["A1", fighter, 0, 0, entry, rgb]
               for fighter, rgb in ((19, 0xf0c), (20, 0x0ef), (22, 0xf80)) for entry in range(1, 16)]
    (folder / "umvc2_colors.json").write_text(json.dumps({"version": 1, "changes": changes}), encoding="ascii")
    frames = (2450, 2630)
    play(folder, disc, keys, 2670, frames, MVC2_TEST_PADS="2", MVC2_STATE_MIN="all",
         MVC2_STATE_DUMP=",".join(map(str, frames)))
    for frame in frames:
        fighters = snapshot(folder, frame, symbols).fighters
        assert [(f.id, f.fight_color) for f in fighters if f.team_position == 0] == [(20, 0), (22, 0)]
        assert fighters[0].id == RUBY_HEART and fighters[0].team_position == 1
        assert fighters[0].active == (frame == 2630)
        pixels = bitmap(folder, frame)[0]
        pink, cyan, orange = (sum((p & 0xffffff) == rgb for p in pixels)
                              for rgb in (PINK, 0x00eeff, 0xff8800))
        assert cyan > 5000 and orange > 5000
        assert (pink > 5000 if frame == 2630 else pink < 64)
    assert (folder / "savegame.bin").read_bytes() == seed.read_bytes()
    print("Both starting order swaps and the reserve assist kept their designs.", flush=True)


def training(install, disc, root, symbols, seed):
    # P2 controls both teams. A P1 confirmation must leave the dummy's
    # identical-color prompt open until the human chooses an appearance.
    folder = root / "training-p2"
    prepare(install, folder, seed)
    cable = 23
    changes = [["A1", cable, color, 0, entry, 0xf0c] for color in (0, 1) for entry in range(1, 16)]
    path = folder / "umvc2_colors.json"
    path.write_text(json.dumps({"version": 1, "changes": changes}), encoding="ascii")
    before = path.read_bytes()
    keys = "250:p2start,400:p2start,520:p2left,570:p2b4,610:p2b4,"
    keys += ",".join(f"{n}:p2b1" for n in range(1040, 1450, 50))
    keys += ",1510:p2right,1550:p2b1,1600:confirm,1650:p2confirm,"
    keys += ",".join(f"{n}:p2b1" for n in range(1700, 2480, 50))
    play(folder, disc, keys, 3000, (1580, 1620, 1670, 2950), MVC2_TEST_PADS="2",
         MVC2_STATE_MIN="all", MVC2_STATE_DUMP="2950")
    assert select_pixels(folder, 1580, 0) > 5000
    assert select_pixels(folder, 1620, 0) > 5000, "P1 accepted P2's prompt"
    assert select_pixels(folder, 1670, 0) < 64, "P2 did not restore the dummy's factory color"
    state = snapshot(folder, 2950, symbols)
    assert state.stage == 11 and state.scene[2:4] == (2, 3)
    assert [(p.id, p.fight_color) for p in state.fighters[:2]] == [(cable, 1), (cable, 0)]
    left, right = pink_sides(bitmap(folder, 2950))
    assert left < 64 and right > 5000, (left, right)
    assert path.read_bytes() == before and (folder / "savegame.bin").read_bytes() == seed.read_bytes()
    print("Training used P2's answer for the dummy and kept P2's own design.", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("install", type=Path, help="Linux install folder with an unstripped executable and libSDL3.so.0")
    parser.add_argument("disc", type=Path, help="Extracted USA disc folder")
    args = parser.parse_args()
    install, disc = args.install.resolve(), args.disc.resolve()
    symbols = game_symbols(install / "umvc2", "stage_no", "vs_sys_work")
    with tempfile.TemporaryDirectory(prefix="mvc2-colors-match-") as tmp:
        root = Path(tmp)
        seed = new_card(install, disc, root)
        p1, p1_state = controls(install, disc, root, symbols, seed)
        mirror(install, disc, root, symbols, seed, p1, p1_state)
        borrowed(install, disc, root, symbols, seed)
        reorder(install, disc, root, symbols, seed)
        training(install, disc, root, symbols, seed)


if __name__ == "__main__":
    main()
