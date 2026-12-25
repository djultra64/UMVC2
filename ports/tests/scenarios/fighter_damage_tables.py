"""Report per-fighter base damage from the actual converter and the native attack tables.

Build the converter shared library on the test machine from the revision of interest:
cc -O2 -shared -fPIC -Iports/port/include ports/port/sdl/fighter_pack.c -o fighter-pack.so

Run with the shared library and prepared DATA/fighters directory:
python3 ports/tests/scenarios/fighter_damage_tables.py ./fighter-pack.so DATA/fighters
"""

import argparse
import ctypes as c
from pathlib import Path
from statistics import mean
import struct


class Source(c.Structure):
    _fields_ = [(name, kind) for part in ("pak", "tbl", "hit")
                for name, kind in ((part, c.c_char_p), (f"{part}_size", c.c_size_t))]


def convert(lib, folder, name, code):
    parts = [(folder / f"cvs2_PL{code}{suffix}.BIN").read_bytes()
             for suffix in ("PAK", "_TBL", "_HIT")]
    source = Source(*(value for part in parts for value in (part, len(part))))
    image = c.create_string_buffer(0x144000)
    error = c.create_string_buffer(256)
    build = getattr(lib, f"{name.lower()}_pack_build")
    build.argtypes = [c.POINTER(Source), c.c_void_p, c.c_size_t, c.c_void_p,
                      c.c_void_p, c.c_size_t]
    if build(c.byref(source), image, len(image), None, error, len(error)):
        raise ValueError(error.value.decode())
    start = struct.unpack_from("<I", image, 32)[0]
    damage_rows = []
    row_count, row_size = 128, 28
    for bank in range(2 if name == "Vega" else 1):
        offset = start + row_count * row_size * bank
        damage_rows.append([(image[i][0], image[i + 2][0])
                            for i in range(offset, offset + row_count * row_size, row_size)])
    return damage_rows


def category_averages(rows):
    return [
        mean(power for power, _ in rows[:18] if power),
        mean(power for power, kind in rows[18:] if power and kind & 0x10),
        mean(power for power, kind in rows[18:] if power and kind & 0x20),
    ]


def native_rows(path):
    # Empty slots (e.g. Chun-Li's jumping HK) still consume an attack ID.
    rows = []
    for line in path.read_text().splitlines():
        line = line.strip()
        if not line.startswith("{"):
            continue
        if line.startswith("{ 0 }"):
            rows.append((0, 0))
            continue
        dmg, _, kind, _ = line[1:].split(",", 3)
        rows.append((int(dmg, 0), 0x20 if "A_HYPER" in kind else 0x10 if "A_SPECIAL" in kind else 0))
    return rows


def report(name, averages, cr_lk=None, cr_hp=None):
    print(f"{name:26} " + " ".join(f"{x:7.2f}" for x in averages)
          + (f" {cr_lk:5} {cr_hp:5}" if cr_lk is not None else ""))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library", type=Path)
    parser.add_argument("fighters", type=Path)
    parser.add_argument("--check", action="store_true", help="check the imported fighters' damage budget")
    parser.add_argument("--all-native", action="store_true", help="list every native fighter in the comparison sample")
    args = parser.parse_args()
    lib = c.CDLL(str(args.library.resolve()))
    native = Path(__file__).resolve().parents[3] / "data"
    # The three Abyss forms are outside the standard roster.
    abyss = {0x18, 0x19, 0x1A}
    baseline = {}
    for path in sorted(native.glob("hit_dt*.c")):
        if int(path.stem[-2:], 16) in abyss:
            continue
        rows = native_rows(path)
        normals, specials, _ = category_averages(rows)
        if normals >= 10 or specials >= 18:
            continue
        name = path.read_text().split(" (character ", 1)[0].removeprefix("/* ")
        baseline[name] = rows
    if args.check:
        assert len(baseline) == 51, f"unexpected native sample size {len(baseline)}"
    averages = [category_averages(rows) for rows in baseline.values()]
    print(f"{'Fighter':26}  Normal Special   Hyper  cr.LK cr.HP")
    report(f"Native ({len(baseline)})", [mean(column) for column in zip(*averages)])
    names = baseline if args.all_native else ("Hayato", "Cammy", "Chun Li", "Spiderman")
    for name in names:
        rows = baseline[name]
        report(name, category_averages(rows), rows[9][0], rows[8][0])
    for name, code, low, launcher in (("Kyosuke", "25", 3, 13), ("Vega", "08", 3, 14),
                                      ("Yun", "2C", 3, 12), ("Maki", "24", 3, 14)):
        for bank, rows in enumerate(convert(lib, args.fighters, name, code)):
            label = f"{name} (no claw)" if bank else name
            averages = category_averages(rows)
            report(label, averages, rows[9][0], rows[8][0])
            if args.check:
                assert (rows[9][0], rows[8][0]) == (low, 11 if bank else launcher), label
                assert all(minimum <= value <= maximum for value, (minimum, maximum)
                           in zip(averages, ((6, 9), (9, 13), (6, 14)))), label
                if name in ("Kyosuke", "Maki"):
                    air = [power for power, _ in rows[12:18]]
                    assert air == [4, 7, 12, 4, 7, 12 if name == "Kyosuke" else 11], (name, air)
                if name == "Vega" and not bank:
                    # Bloody High Claw spends one bar. Budget both damage events.
                    grab, finish = rows[32][0], rows[33][0]
                    assert 0 < grab < finish and 40 <= grab + finish <= 55, (grab, finish)


if __name__ == "__main__":
    main()
