"""Compare the game's state between hosts, frame by frame (MVC2_STATE_XLOG).

  state_x.py syms OUT_DIR NAME=NM,PROGRAM.o,EXE ...
      the names each host's program keeps in .data and .bss (hashed each frame), and its code, read-only data and
      strings (where pointers point), the ones all hosts have, at each host's places with the smallest size, and
      the other hosts' places: OUT_DIR/NAME.xsyms, for MVC2_STATE_XSYMS
  state_x.py cmp A.xsyms A.xlog B.xsyms B.xlog
      the first frame where the hosts differ, and what differs then and later
"""
import bisect
import difflib
import re
import struct
import subprocess
import sys


def nm(tool, path):
    """the symbols in the table's own order: (address, size or None, kind, name)"""
    out = subprocess.run([tool, "-p", "-S", path], capture_output=True, text=True, check=True).stdout
    for line in out.splitlines():
        f = line.split()
        if len(f) == 4:
            yield int(f[0], 16), int(f[1], 16), f[2], f[3]
        elif len(f) == 3:
            yield int(f[0], 16), None, f[1], f[2]


def key(name):
    name = name.lstrip("_")
    return re.sub(r"\.\d+$", "", name)


CLASSES = (("d", "dD"), ("b", "bB"), ("r", "rR"), ("t", "tT"))


def sections(tool, exe):
    """the executable's sections: name -> (address, size, file offset)"""
    objdump = re.sub(r"nm(\.exe)?$", r"objdump\1", tool)
    out = subprocess.run([objdump, "-h", exe], capture_output=True, text=True, check=True).stdout
    return {f[1]: (int(f[3], 16), int(f[2], 16), int(f[5], 16)) for f in (line.split() for line in out.splitlines())
            if len(f) >= 6 and f[0].isdigit()}


def strings(exe, secs):
    """the strings in the read-only data: (address, size with the NUL, content)"""
    with open(exe, "rb") as f:
        image = f.read()
    for name in (".rodata", ".rdata"):
        if name not in secs:
            continue
        addr, size, off = secs[name]
        data = image[off:off + size]
        i = 0
        while i < len(data):
            j = data.find(b"\0", i)
            if j < 0:
                break
            # the printable end of the run: a string can follow other data with no NUL between
            k = j
            while k > i and j - k < 256 and (data[k - 1] >= 0x20 or data[k - 1] in (9, 10, 13)):
                k -= 1
            if k < j:
                yield addr + k, j - k + 1, data[k:j]
            i = j + 1


def program_syms(tool, obj, exe):
    """the program's names: (class, name, rank) -> (place, size, address in the executable), data and bss places
    being offsets in their span, code and read-only data places offsets from the span's data in the executable;
    and the strings, (address, size, content)"""
    syms = [s for s in nm(tool, obj) if s[2] not in "UuwvN" and not s[3].startswith((".", "$"))]
    bounds = {}
    for addr, size, kind, name in syms:
        k = key(name)
        if k.startswith("span_") and k[5:] in ("data_begin", "data_end", "bss_begin", "bss_end"):
            bounds[k[5:]] = addr
    # each one's address in the executable, its table aligned with the program's
    exe_syms = [s for s in nm(tool, exe) if s[2] not in "UuwvN" and not s[3].startswith((".", "$"))]
    on = [s[3] for s in syms]
    en = [s[3] for s in exe_syms]
    start = next(i for i in range(len(en)) if en[i:i + 30] == on[:30])
    window = exe_syms[start:]
    at_exe = {}
    in_program = set()
    for b in difflib.SequenceMatcher(None, on, [s[3] for s in window], autojunk=False).get_matching_blocks():
        for k in range(b.size):
            at_exe[b.a + k] = window[b.b + k][0]
            in_program.add(start + b.b + k)
    span = {k[5:]: at_exe[i] for i, s in enumerate(syms) for k in [key(s[3])] if k in ("span_data_begin", "span_bss_begin")}
    base = span["data_begin"]
    sizes = {}
    for cls, kinds in CLASSES:
        mine = sorted((s[0], i) for i, s in enumerate(syms) if s[2] in kinds)
        for n, (a, i) in enumerate(mine):
            nxt = mine[n + 1][0] if n + 1 < len(mine) else None
            gap = nxt - a if nxt is not None else syms[i][1] or 4
            sizes[i] = min(syms[i][1], gap) if syms[i][1] is not None else gap
    out = {}
    ranks = {}
    for i, (addr, size, kind, name) in enumerate(syms):
        cls = next((c for c, kinds in CLASSES if kind in kinds), None)
        k = key(name)
        if cls is None or k.startswith("span_"):
            continue
        rank = ranks.get((cls, k), 0)
        ranks[(cls, k)] = rank + 1
        if cls in "db":
            sec = "data" if cls == "d" else "bss"
            lo, hi = bounds[sec + "_begin"], bounds[sec + "_end"]
            if lo <= addr < hi and sizes[i] > 0:
                out[(cls, k, rank)] = (addr - lo, min(sizes[i], hi - addr), span[sec + "_begin"] + addr - lo)
        elif i in at_exe and (cls == "t" or sizes[i] > 0):
            out[(cls, k, rank)] = (at_exe[i] - base, 2 if cls == "t" else sizes[i], at_exe[i])
    # the host's own routines, which the game's work can point at too
    for i, (addr, size, kind, name) in enumerate(exe_syms):
        if kind in "tT" and i not in in_program:
            k = key(name)
            rank = ranks.get(("x", k), 0)
            ranks[("x", k)] = rank + 1
            out[("x", k, rank)] = (addr - base, 2, addr)
    return out, [(addr, size, text, addr - base) for addr, size, text in strings(exe, sections(tool, exe))]


def outside(found, table, sizes):
    """the strings that are not in one of the read-only names, at the size all hosts give it"""
    ro = sorted((v[2], v[2] + sizes[k]) for k, v in table.items() if k[0] == "r" and k in sizes)
    starts = [r[0] for r in ro]
    for f in found:
        n = bisect.bisect_right(starts, f[0]) - 1
        if n < 0 or f[0] >= ro[n][1]:
            yield f


def syms(out_dir, specs):
    hosts = {}
    for spec in specs:
        name, rest = spec.split("=", 1)
        tool, obj, exe = rest.split(",")
        hosts[name] = program_syms(tool, obj, exe)
    common = set.intersection(*(set(h[0]) for h in hosts.values()))
    order = sorted(common, key=lambda k: ("dbrtx".index(k[0]), k[1], k[2]))
    sizes = {k: min(h[0][k][1] for h in hosts.values()) for k in order}
    for name, (table, found) in hosts.items():
        with open(f"{out_dir}/{name}.xsyms", "w", newline="\n") as f:
            f.write("xsyms 3\n")
            for i, k in enumerate(order):
                size = min(h[0][k][1] for h in hosts.values())
                rank = f"#{k[2]}" if k[2] else ""
                kind = k[0] if k[0] in "db" else "t"
                f.write(f"{kind} {table[k][0] & 0xffffffff:x} {size:x} {i:x} {k[1]}{rank}\n")
            # a string is compared by what it holds from where it is pointed at
            for addr, size, text, place in outside(found, table, sizes):
                f.write(f"s {place & 0xffffffff:x} {size:x} 0\n")
            for other, (o_table, o_found) in hosts.items():
                if other == name:
                    continue
                for i, k in enumerate(order):
                    f.write(f"o {o_table[k][2]:x} {min(h[0][k][1] for h in hosts.values()):x} {i:x}\n")
                for addr, size, text, place in outside(o_found, o_table, sizes):
                    f.write(f"q {addr:x} {size:x} {text.hex()}\n")
    n = sum(1 for k in order if k[0] in "db")
    print(f"{n} names hashed and {len(order) - n} more pointed at, in all {len(hosts)} hosts")


def read_names(path):
    with open(path) as f:
        f.readline()
        return [line.split()[4] for line in f if line[0] in "db"]


def frames(path):
    with open(path, "rb") as f:
        data = f.read()
    i = 0
    while i + 12 <= len(data):
        at, nx, nb = struct.unpack_from("<3I", data, i)
        i += 12
        h = struct.unpack_from(f"<{3 * (nx + nb)}I", data, i)
        i += 12 * (nx + nb)
        # each one's three: with the pointers made the same, with only main RAM's, and as it is; any equal is the same
        h = [h[k:k + 3] for k in range(0, len(h), 3)]
        yield at, h[:nx], h[nx:]


def same(a, b):
    return a[0] == b[0] or a[1] == b[1] or a[2] == b[2]


def cmp(a_syms, a_log, b_syms, b_log):
    names = read_names(a_syms)
    if names != read_names(b_syms):
        sys.exit("the two hosts' name lists differ: make them with one state_x.py syms")
    first = None
    count = {}
    blocks = {}
    n = 0
    for (at, xa, ra), (bt, xb, rb) in zip(frames(a_log), frames(b_log)):
        if at != bt:
            sys.exit(f"frame {at} against {bt}")
        n += 1
        diff = [names[i] for i in range(len(xa)) if not same(xa[i], xb[i])]
        rdiff = [i for i in range(min(len(ra), len(rb))) if not same(ra[i], rb[i]) and ra[i][0] and rb[i][0]]
        if (diff or rdiff) and first is None:
            first = at
            print(f"first difference after frame {at}")
            for d in diff[:40]:
                print(f"  {d}")
            for r in rdiff[:40]:
                print(f"  ram {0x0C000000 + r * 65536:08X}")
        for d in diff:
            count[d] = count.get(d, 0) + 1
        for r in rdiff:
            blocks[r] = blocks.get(r, 0) + 1
    print(f"{n} frames compared, {'no difference' if first is None else 'first at %d' % first}")
    for d, c in sorted(count.items(), key=lambda x: -x[1])[:30]:
        print(f"  {c:6d} {d}")
    for r, c in sorted(blocks.items(), key=lambda x: -x[1])[:30]:
        print(f"  {c:6d} ram {0x0C000000 + r * 65536:08X}")


if __name__ == "__main__":
    if len(sys.argv) >= 4 and sys.argv[1] == "syms":
        syms(sys.argv[2], sys.argv[3:])
    elif len(sys.argv) == 6 and sys.argv[1] == "cmp":
        cmp(*sys.argv[2:])
    else:
        sys.exit(__doc__)
