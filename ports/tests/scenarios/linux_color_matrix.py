"""Visit every Color Edit slot on disposable cards, with and without the extra colors."""
import argparse
from binascii import crc_hqx
import json
from pathlib import Path
import struct
import tempfile

from linux_colors import OPTIONS, rgb24
from linux_media import new_card, play, prepare
from linux_profile import read_file, system

# Dreamcast home order, empty corners left out. Start each row in column 2.
ROWS = ((32, 28, 56, 7, 45, 54), (35, 2, 21, 6, 57, 46),
        (39, 31, 0, 20, 22, 8, 47, 43), (33, 30, 1, 19, 23, 9, 40, 53),
        (37, 55, 4, 18, 11, 12, 41, 49), (38, 3, 34, 16, 15, 14, 44, 50),
        (36, 5, 17, 10, 13, 51), (58, 29, 27, 48, 42, 52))
DOUBLE = (7, 11, 16, 18, 45, 52, 57)


def purchased(seed, dest):
    """Build a disposable test profile. Never edit an existing VMU in place."""
    original = bytearray(seed.read_bytes())
    image = read_file(original, b"MVLVSCP2_SYS", 5)
    owned = sum(1 << i for row in ROWS for i in row)
    struct.pack_into("<Q", image, 0x280 + 28, owned)
    data = image[0x280:0x280+0x724]
    struct.pack_into("<HH", image, 0x280 + 0x724, sum(struct.unpack("<914H", data)) & 65535,
                     sum(data) & 65535)
    image[0x46:0x48] = bytes(2)
    struct.pack_into("<H", image, 0x46, crc_hqx(image[:0x9a8], 0))
    entry = original.index(b"MVLVSCP2_SYS", 241 * 512, 254 * 512)
    block = struct.unpack_from("<H", original, entry - 2)[0]
    for off in range(0, len(image), 512):
        assert block < 200
        original[block * 512:(block + 1) * 512] = image[off:off + 512]
        block = struct.unpack_from("<H", original, 254 * 512 + 2 * block)[0]
    assert block == 0xfffa and not dest.exists()
    dest.write_bytes(original)
    assert int.from_bytes(system(dest)[28:36], "little") == owned
    return dest


def signature(fighter, color, bank):
    return 0x800 + 12 * fighter + 2 * color + bank


def exercise(folder, disc, renderer, row, unlocked):
    line = ROWS[row]
    first = 2 if len(line) == 8 else 1
    line = line[first:] + line[:first]
    keys = [OPTIONS]
    checks = {}
    t = 1000

    def key(action, check=None):
        nonlocal t
        keys.append(f"{t}:{action}")
        if check is not None:
            checks[t + 3] = check
        t += 9

    for _ in range((row - 2) % 8):
        key("down")
    for fighter in line:
        key("b4")
        for index in range(6):
            if index:
                key("down")
            locked = index >= 4 and not unlocked
            key("b4", (fighter, index, -1 if locked else 0))
            if locked:
                continue
            if fighter in DOUBLE:
                key("up")
                key("right", (fighter, index, 1))
            key("b5")
        key("b5")
        key("right")
    (folder / "umvc2.cfg").write_text(f"renderer = {renderer}\nvsync = off\n")
    paths = [folder / "savegame.bin", folder / "umvc2_colors.json"]
    before = [p.read_bytes() for p in paths]
    log = play(folder, disc, ",".join(keys), t + 8, checks, MVC2_UNLOCK="1",
               SDL_VIDEO_DRIVER="dummy" if renderer == "soft" else "offscreen")
    if renderer != "soft":
        assert f"renderer: {renderer} (" in log, log[:1200]
    assert before == [p.read_bytes() for p in paths], "Browsing wrote player data"
    for frame, (fighter, index, bank) in checks.items():
        shot = folder / f"shot_{frame}.bmp"
        data = shot.read_bytes()
        shot.unlink()
        offset = struct.unpack_from("<I", data, 10)[0]
        w, h = struct.unpack_from("<ii", data, 18)
        assert (w, h) == (854, 480)

        def pixel(x, y):
            return struct.unpack_from("<I", data, offset + ((h - 1 - y) * w + x) * 4)[0] & 0xffffff

        key_info = renderer, row, frame, fighter, index, bank
        if bank < 0:
            # Both LOCKED labels remain in the list, with a gold rejection notice.
            for n in (4, 5):
                label = (pixel(x, y) for y in range(126 + n * 52, 140 + n * 52) for x in range(725, 809))
                assert sum(c >> 16 > 235 and (c & 255) < 200 for c in label) > 15, key_info
            tip = (pixel(x, y) for y in range(433, 449) for x in range(200, 655))
            assert sum(c >> 16 > 235 and (c & 255) < 100 for c in tip) > 25, key_info
            continue
        value = signature(fighter, index, bank)
        rgb = rgb24(value)
        colors = [pixel(516 + (i % 5) * 67, 152 + (i // 5) * 41) for i in range(15)]
        assert rgb in colors and all(c in (rgb, 0x080722) for c in colors), (key_info, hex(rgb), colors)
    return len(line) * 6, sum(bank == 1 for _, _, bank in checks.values())


def matrix(install, disc, root, renderers, rows):
    seed = new_card(install, disc, root)
    extra = purchased(seed, root / "extra.bin")
    changes = [["A1", fighter, color, bank, entry, signature(fighter, color, bank)]
               for line in ROWS for fighter in line for color in range(6)
               for bank in range(1 + int(fighter in DOUBLE)) for entry in range(1, 16)]
    assert set(i for line in ROWS for i in line) == set(range(59)) - {24, 25, 26}
    designs = json.dumps({"version": 1, "changes": changes})
    for renderer in renderers:
        for owned in (True, False):
            total = banks = 0
            for row in rows:
                with tempfile.TemporaryDirectory(dir=root) as temp:
                    folder = Path(temp) / "game"
                    prepare(install, folder, extra if owned else seed)
                    (folder / "umvc2_colors.json").write_text(designs, encoding="ascii")
                    count, second = exercise(folder, disc, renderer, row, owned)
                    total += count
                    banks += second
            print(f"{renderer}, extras {'owned' if owned else 'locked'}: {total} choices, {banks} second banks",
                  flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("install", type=Path)
    parser.add_argument("disc", type=Path)
    parser.add_argument("--renderer", choices=("soft", "gpu", "gl", "all"), default="soft")
    parser.add_argument("--row", type=int, choices=range(8))
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="mvc2-matrix-") as directory:
        matrix(args.install.resolve(), args.disc.resolve(), Path(directory),
               ("soft", "gpu", "gl") if args.renderer == "all" else [args.renderer],
               range(8) if args.row is None else [args.row])
