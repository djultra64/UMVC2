"""Replay local autosaves against disposable VMUs and an extracted USA disc."""

import argparse
from binascii import crc_hqx
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import time

from linux_setup import scenario_environment
from linux_selection import game_symbols
from linux_ultimate_arcade import ORIGINAL, ROUND_TIME, VITAL, VITAL_RED, selection


def require(test, message):
    if not test:
        raise SystemExit(message)


def read_file(card, name, blocks):
    """Follow the actual VMU block chain, including fragmented system files."""
    require(len(card) == 131072, "Wrong card size")
    for page in range(253, 240, -1):
        for pos in range(page * 512, (page + 1) * 512, 32):
            if card[pos + 4:pos + 16] != name:
                continue
            require(int.from_bytes(card[pos + 24:pos + 26], "little") == blocks, "Wrong block count")
            block = int.from_bytes(card[pos + 2:pos + 4], "little")
            result = bytearray()
            for _ in range(blocks):
                require(block < 200, "Invalid VMU data block")
                result.extend(card[block * 512:(block + 1) * 512])
                block = struct.unpack_from("<H", card, 254 * 512 + 2 * block)[0]
            require(block == 0xfffa, "Invalid VMU chain terminator")
            return result
    raise SystemExit(f"Missing VMU file {name!r}")


def system(card):
    file = read_file(card.read_bytes(), b"MVLVSCP2_SYS", 5)
    crc = struct.unpack_from("<H", file, 0x46)[0]
    file[0x46:0x48] = bytes(2)
    require(crc_hqx(file[:0x9a8], 0) == crc, "Bad system file CRC")
    data = file[0x280:0x9a8]
    words, octets = struct.unpack_from("<HH", data, 0x724)
    require(sum(struct.unpack("<914H", data[:0x724])) & 65535 == words, "Bad word checksum")
    require(sum(data[:0x724]) & 65535 == octets, "Bad byte checksum")
    return data[:0x724]


def balance(stats):
    pages = stats[0x6ee] if stats[0x33] == 0xd3 else 0
    return int.from_bytes(stats[14:16], "little") + pages * 10000


def play(root, install, title, seed, keys, frames, fault=None, shot=None, changes=()):
    folder = root / title
    folder.mkdir()
    for name in ("umvc2", "libSDL3.so.0"):
        shutil.copy2(install / name, folder)
    (folder / "umvc2.cfg").write_text("vsync = off\nrenderer = soft\n")
    card = folder / "savegame.bin"
    if seed:
        shutil.copyfile(seed, card)
    if fault:
        card.chmod(0o444)
    env = scenario_environment()
    env.update(SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy", MVC2_DISC_FILES="1",
               MVC2_CLOCK="1700000000", MVC2_UNLOCK="0", MVC2_VMU=str(card), MVC2_RDTHREADS="3",
               MVC2_FRAMES=str(frames), MVC2_PRESS=keys, MVC2_RDQUALITY="fast+half")
    if changes:
        env["MVC2_POKE"] = ",".join(changes)
    if fault or shot:
        env["MVC2_SHOT"] = str(fault or shot)
    log = folder / "game.log"
    with log.open("wb") as output:
        proc = subprocess.Popen([str(folder / "umvc2"), str(root / "disc")], cwd=folder,
                                env=env, stdout=output, stderr=subprocess.STDOUT)
        try:
            if fault:
                limit = time.monotonic() + 180
                while not (folder / f"shot_{fault}.bmp").exists():
                    require(proc.poll() is None and time.monotonic() < limit, f"{title} missed checkpoint")
                    time.sleep(0.01)
                require(seed.read_bytes() == card.read_bytes(), f"{title} damaged the last good card")
                card.chmod(0o600)  # The final flush now retries the same image.
            require(proc.wait(timeout=180) == 0, f"{title} failed")
        finally:
            if proc.poll() is None:
                proc.kill()
                proc.wait()
    text = log.read_text()
    require(f"after {frames} frames shown" in text, f"{title} ended early")
    require(text.count("Save failed. Unsaved changes") == int(bool(fault)), f"{title} error reporting")
    print(title, "passed", flush=True)
    return card


def compare(previous, current, changes, name):
    # Ignore play time. All other fields, including classic rankings, must match.
    previous[0x25:0x28] = current[0x25:0x28]
    for start, raw in changes:
        previous[start:start + len(raw)] = raw
    diff = [hex(i) for i, (a, b) in enumerate(zip(previous, current)) if a != b]
    require(not diff, f"{name} unexpected changes at {diff[:12]}")


def check(root, install, legacy=None):
    def run(*args, **kwargs):
        return play(root, install, *args, **kwargs)

    def temporary(name, bad):
        temp = run(name, bad, boot + ",600:start,760:b4", 870, shot=820)
        require(bad.read_bytes() == temp.read_bytes(), "Damaged an unreadable profile")
        require("Temporary session" in (temp.parent / "game.log").read_text(), "No temporary session")
        return (temp.parent / "shot_820.bmp").read_bytes()  # Arcade submenu with current balance

    boot = "250:start,400:start"
    seed = run("automatic creation", None, "", 210)
    default = system(seed)
    require(default[12:16] == b"\x01\0\0\0", "Wrong initial progress")
    bad = root / "invalid.bin"
    data = bytearray(seed.read_bytes())
    # The first data in the 5-block system file starts in its second block.
    head = struct.unpack_from("<H", data, 253 * 512 + 2)[0]
    second = struct.unpack_from("<H", data, 254 * 512 + 2 * head)[0]
    data[second * 512 + 0x80 + 14] = 79
    bad.write_bytes(data)
    empty = temporary("bad container", bad)
    # Repair the outer CRC only. The rejected 79 points must never reach the submenu.
    image = read_file(data, b"MVLVSCP2_SYS", 5)
    image[0x46:0x48] = bytes(2)
    struct.pack_into("<H", data, head * 512 + 0x46, crc_hqx(image[:0x9a8], 0))
    bad.write_bytes(data)
    require(temporary("bad system data", bad) == empty, "Rejected SYS balance reached the temporary session")
    options = boot + ",520:down,545:right,570:right,645:b4,820:b4,990:right"
    changed = run("settings before menu exit", seed, options, 996)
    compare(system(seed), system(changed), [(0x6f0, bytes([default[0x6f0] + 1]))], "difficulty")
    # One real result, without clearing the ladder. Shorten both the CPU team's
    # life and the round timer, as in linux_ultimate_arcade.py.
    symbols = game_symbols(install / "umvc2", "vs_sys_work", "CS_Secret_Work")
    players, size = symbols["pl_work"]
    end = [f"{players + size // 6 * slot + field:x}:2:8@2800"
           for slot in (1, 3, 5) for field in (VITAL, VITAL_RED)]
    end.append(f"{symbols['vs_sys_work'][0] + ROUND_TIME:x}:2:257@2800")
    earned = run("one win and retry", seed, ",".join((boot, *selection(ORIGINAL))), 3100, 3010,
                 changes=end)
    stats = system(earned)
    points = balance(stats)
    require(300 < points < 600 and stats[13] == points // 10, "Missing or repeated team award")
    shop = boot + ",520:b4,565:left,615:b4,"
    buy = shop + "820:b4,955:b4,1010:up,1060:b4"
    bought = run("purchase and retry", earned, buy, 1340, 1160)
    bought_data = system(bought)
    require(balance(bought_data) == points - 100, "Purchase did not deduct exactly 100")
    extras = int.from_bytes(bought_data[28:36], "little")
    require(extras.bit_count() == 1, "Purchase did not unlock exactly one color")
    compare(system(earned), bought_data, [(14, struct.pack("<H", points - 100)),
                                         (28, extras.to_bytes(8, "little"))], "purchase")
    again = run("reload", bought, options, 1050)
    compare(system(bought), system(again), [(0x6f0, bytes([default[0x6f0] + 1]))], "reload")

    reset = shop + "820:down,860:down,910:b4,"
    cancelled = run("reset defaults to no", again, reset + "978:b4,1050:down,1110:b4", 1270)
    compare(system(again), system(cancelled), [], "cancelled reset")
    cleared = run("reset and retry", again, reset + "978:up,1040:b4", 1260, 1150)
    compare(system(again), system(cleared),
            [(12, default[12:37]), (0x32, default[0x32:0x34]), (0x6ee, bytes(2))], "reset")
    require(balance(system(cleared)) == 0, "Reset left a balance")
    if legacy:
        # Optional, local-only fixture from an older build, with no purchases.
        # The PC menu no longer creates these executable files.
        before = read_file(legacy.read_bytes(), b"MVLVSCP2__VM", 64)
        data = bytearray(legacy.read_bytes())
        data[5 * 512 + 0x50] ^= 1
        bad.write_bytes(data)
        require(temporary("bad export", bad) == empty, "Partial profile reached the temporary session")
        imported = run("legacy export", legacy, buy, 1280,
                       changes=[f"{symbols['CS_Secret_Work'][0] + 2:x}:2:100@715"])
        after = read_file(imported.read_bytes(), b"MVLVSCP2__VM", 64)
        require(before[:2560] == after[:2560] and before[3072:] == after[3072:], "Changed export program")
        block = after[2560:3072]
        require(block[0x50] == sum(block[:0x50]) & 255 and block[0x44:0x46] == bytes(2), "Invalid export")
        extras = int.from_bytes(system(imported)[28:36], "little")
        require(extras.bit_count() == 1 and any(b & 64 and 1 << (b & 63) == extras for b in block[:56]),
                "Legacy export lost the purchase")
        again = run("reload with export", imported, options, 1050)
        compare(system(imported), system(again), [(0x6f0, bytes([default[0x6f0] + 1]))], "legacy reload")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("install", type=Path)
    parser.add_argument("disc", type=Path)
    parser.add_argument("--legacy-export", type=Path, help="Older blank VMU with an existing VS.COM export")
    args = parser.parse_args()
    require((args.disc / "1ST_READ.BIN").is_file(), "Expected an extracted USA disc")
    with tempfile.TemporaryDirectory(prefix="mvc2 profile ") as tmp:
        disc = Path(tmp) / "disc"
        disc.mkdir()
        for item in args.disc.iterdir():
            if item.is_file() and item.suffix.upper() in (".BIN", ".PVR", ".INI"):
                shutil.copyfile(item, disc / item.name)
        check(Path(tmp), args.install, args.legacy_export)
