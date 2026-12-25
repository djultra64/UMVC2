"""Replay one scripted Versus fight in Original and Ultimate through the local menus, step by step.

Headless, on an unstripped 32-bit Linux install (umvc2 + libSDL3.so.0) and the extracted USA disc. Nothing is
built and no window opens. Disposable folders go under TMPDIR, so point it at a disk with room for the dumps
(about 70 dumps per run, each the size of the program's data and bss, all kept until the run ends):

  python3 -B ports/tests/scenarios/linux_balance.py GAME DISC
      original  Original Versus. The same fight is replayed in --baseline, or compared with the recorded fixture,
                or, when neither exists, in GAME twice (which only proves the replay is deterministic).
      ultimate  Versus, second entry of the mode's page: selection, fight entry, rules, damage and guard, and the
                same hits as Original. It measures Original first, without comparing it.
      leak      Browse Ultimate, go back, then start Original: the session must be Original.
  ... --baseline BASE    An install built from the Original-only commit (7c09fd0). Its fight is compared field by
                         field with GAME's, and a divergence is narrowed to its first frame.
  ... --record           Original only: store GAME's trace in linux_balance.json, so that later builds are compared
                         with it without keeping the old binary. Run it with the baseline install.
  ... --case NAME        Only the named cases. --step N: a checkpoint every N frames (default 10).
  ... --full-ram         Dump all of the game's RAM too (about 32 MB more per dump).

The fight is Ruby Heart against Ruby Heart so that both sides throw the same hits: P1 faces right and P2 left, each
lands a heavy punch on the other, then each blocks one. Both must lose the same life. Original and Ultimate must
agree on those numbers because Ruby Heart's defense stays 32/32 in docs/ULTIMATE_REBALANCE.md.

Every compared value is a scalar at a fixed offset of PLAYER_WORK, VS_SYS_WORK or SystemWork. Pointers never take
part, so neither do ASLR or the addresses of one build against another: a dump names its regions by host address,
and each variable is read through its own build's symbol table.

The Original route follows linux_colors_match.py. The Ultimate route uses linux_ultimate.py's menu and
pacing. Both fights start at GO. A failed check lists its checkpoints.
"""

import argparse
import hashlib
import json
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
from typing import NamedTuple

from linux_media import new_card, play, prepare


FIXTURE = Path(__file__).with_suffix(".json")
LAYOUT = 1  # Raise when WORK, VS, SYSTEM or FIGHT change: a fixture recorded for another layout is refused.
RULE_ORIGINAL, RULE_ULTIMATE = 0, 2  # port_session.h; RULE_JWONG is 1.
HOME_VERSUS = 1
RUBY_HEART = 0x13
BOOT = "250:start,400:start"
STEP = 10
WINDOW = 430  # Fight frames after GO that are compared.
# The original-only recording fought on stock stage 2. Installing disc 2
# expands the stage draw and selects stage 6 with these same menu inputs.
# Their background effects consume different numbers from the shared RNG.
STAGE = "730:down,770:down,810:down,875:b4"
SMALL_RAM = "0c000000-0c000010"  # Dumps need the program's variables, not the game's 32 MB.

# Scalars of PLAYER_WORK (include/pl_work.h), six interleaved works: side = index & 1, slot = index >> 1.
WORK = (
    ("be_flag", 0x000, "B"), ("pl_type", 0x001, "B"), ("routine", 0x004, "4B"),
    ("pos", 0x034, "3i"), ("spd", 0x05C, "3i"),  # Floats, kept as their bits.
    ("cg_ctr", 0x142, "b"), ("char_no", 0x158, "H"),
    ("atck_flag", 0x19C, "b"), ("dm_flag", 0x19D, "b"), ("hit_flag", 0x19E, "B"), ("hit_stop", 0x1A0, "b"),
    ("atck_no", 0x1A1, "B"), ("dm_atck_no", 0x1A2, "B"),
    ("act_st", 0x1D0, "B"), ("pl_dir", 0x1D2, "B"), ("ko_flag", 0x1DC, "B"), ("guard_timer", 0x1DE, "B"),
    ("atck_pow", 0x205, "B"), ("def_pow", 0x206, "B"), ("guard_cnt", 0x211, "B"), ("dm_no", 0x233, "B"),
    ("combo_cnt", 0x260, "h"), ("combo_dm_cnt", 0x26C, "h"), ("vital_dm", 0x32E, "h"),
    ("team_no", 0x411, "B"), ("vital_new", 0x420, "h"), ("vital_red", 0x424, "h"),
)
# VS_SYS_WORK (include/vs_sys.h) and SystemWork (the scene bytes, the game's timer, the players).
VS = (
    ("vs_st", 0x00, "B"), ("ctrl_flag", 0x01, "B"), ("first_hit", 0x02, "B"), ("fight_frame", 0x10, "h"),
    ("vs_timer", 0x12, "h"), ("ko_cnt", 0x36, "2b"), ("round_time", 0x40, "b"), ("time_frame", 0x41, "b"),
    ("combo_total", 0x4E, "2h"), ("gauge", 0x56, "2h"), ("gauge_level", 0x5A, "2b"),
    ("atck_cnt", 0x7C, "2h"), ("hit_cnt", 0x80, "2h"),
)
SYSTEM = (("scene", 0x00, "5B"), ("timer", 0x1C, "I"), ("players", 0x84, "B"))
SIZES = {"pl_work": 6 * 0x5A4, "vs_sys_work": 0xC0, "SystemWork": 0, "nl_random_next": 4, "Krnd0": 1, "Krnd1": 1}
REQUIRED = ("pl_work", "vs_sys_work", "SystemWork")
# The same random numbers at the entrances in every build, as ports/tools/hunt/menu.py sets them.
PINS = (("nl_random_next", 4, 0x2468ACE1), ("Krnd0", 1, 1), ("Krnd1", 1, 0x55))
RNG = {"nl_random_next": "rng.next", "Krnd0": "rng.k0", "Krnd1": "rng.k1"}

# Frames after GO at which the checks read the fight: before and after each of the four contacts.
BEFORE_H1, AFTER_H1, BEFORE_H2, AFTER_H2, BEFORE_G1, AFTER_G1, BEFORE_G2, AFTER_G2, END = (
    75, 125, 175, 225, 265, 315, 365, 415, 430)
# The scripted fight: (what, (first frame, end frame, key) ...), in frames after GO. A key is pressed every five
# frames from the first to before the end. P1's forward is right and P2's is left; b2 is the heavy punch. A
# defender holds back from the attack's first frame, so it has barely walked away when the blow lands.
FIGHT = (
    ("walk in", (0, 70, "right"), (0, 70, "p2left")),
    ("P1 hits P2", (80, 81, "b2")),
    ("P2 steps in", (140, 175, "p2left")),
    ("P2 hits P1", (180, 181, "p2b2")),
    ("P2 steps in again", (240, 265, "p2left")),
    ("P2 attacks, P1 blocks", (270, 271, "p2b2"), (270, 295, "left")),
    ("P1 steps in", (320, 365, "right")),
    ("P1 attacks, P2 blocks", (370, 371, "b2"), (370, 395, "p2right")),
)


class Flow(NamedTuple):
    name: str
    keys: str  # Menu, selection and the presses up to the fight.
    go: int  # First frame of FIGHT.
    select: int  # A frame still inside team selection.


class Build(NamedTuple):
    name: str
    install: Path
    card: Path
    syms: dict
    config_name: str


def original_flow():
    # linux_colors_match.py's stock Versus: P2 steps left to Ruby Heart's cell to mirror P1's default pick. The
    # fight is on (vs_st 4) at 2450 there, and its assists are called from 2510.
    pick = ",".join(f"{n}:{p}b1" for n in range(1260, 2281, 50) for p in ("", "p2"))
    keys = f"{BOOT},520:right,560:b4,600:b4,{STAGE},924:p2b4,1080:p2left,1120:b1,1140:p2b1,1200:p2confirm,{pick}"
    return Flow("original", keys, 2470, 1199)


def ultimate_flow():
    # linux_ultimate.py's menu and pacing through the game's own selector. Each side takes its default cursor cells
    # in turn, each pick and its assist confirmed. P2 first steps left to Ruby Heart.
    menu = f"520:right,560:b4,600:down,640:b4,{STAGE}"
    events = [BOOT, menu, "1060:p2left"]
    events += [f"{at}:{pad}b1" for i in range(3) for at in (1090 + 210*i, 1180 + 210*i) for pad in ("", "p2")]
    last = 1180 + 420
    events += [f"{last + 60 * i}:{pad}b4" for i in range(6) for pad in ("", "p2")]
    return Flow("ultimate", ",".join(events), last + 1360, 1200)


# Browse Ultimate and back out, then the Original route 120 frames later than linux_colors_match.py's.
LEAK = Flow("leak", f"{BOOT},520:right,560:b4,600:down,640:b5,680:b4,720:b4,995:b4,1044:p2b4", 0, 1300)


def fight_events(go):
    return [f"{go + at}:{key}" for _, *parts in FIGHT for start, end, key in parts
            for at in range(start, max(end, start + 1), 5)]


# A guard shows in a few frames (the attacker's result flag, the defender's counters), and a checkpoint sees only its
# own frame: the two blocked attacks, each landing about 8 frames after its key, are sampled every 3 frames.
CONTACTS = (*range(274, 314, 3), *range(374, 414, 3))


def frames_of(flow, step):
    rel = {-2, *range(0, WINDOW + 1, step), BEFORE_H1, AFTER_H1, BEFORE_H2, AFTER_H2, BEFORE_G1, AFTER_G1,
           BEFORE_G2, AFTER_G2, END, *CONTACTS}
    return sorted(flow.go + n for n in rel)


# ---- the build's symbols and a state dump ------------------------------------------------------------------------

def symbols(exe):
    """{name: (address, size)} for the variables the checks read; each must be defined exactly once."""
    rows = subprocess.check_output(["nm", "-S", "--defined-only", str(exe)], text=True).splitlines()
    found = {}
    for row in rows:
        fields = row.split()
        if len(fields) == 4 and fields[3] in SIZES:
            address, size = int(fields[0], 16), int(fields[1], 16)
            if size == SIZES[fields[3]] or (not SIZES[fields[3]] and size >= 0x90):
                found.setdefault(fields[3], set()).add((address, size))
    for name in REQUIRED:
        if len(found.get(name, ())) != 1:
            raise SystemExit(f"{exe}: expected exactly one {name}, found {sorted(found.get(name, ()))}. "
                             "Use the unstripped, non-PIE binary of the install.")
    return {name: next(iter(places)) for name, places in found.items() if len(places) == 1}


class Dump:
    """state_N.bin, indexed by state_N.txt: one `address size name` row per saved region, in file order."""

    def __init__(self, folder, frame):
        self.binary = folder / f"state_{frame}.bin"
        self.index = self.binary.with_suffix(".txt")
        self.regions, offset = [], 0
        for row in self.index.read_text(encoding="ascii").splitlines():
            address, size, name = row.split(maxsplit=2)
            self.regions.append((int(address, 16), int(size), offset, name))
            offset += int(size)
        if self.binary.stat().st_size != offset:
            raise AssertionError(f"Incomplete state dump for frame {frame}")
        self.data = self.binary.read_bytes()

    def read(self, address, size):
        for start, length, offset, _ in self.regions:
            if start <= address and address + size <= start + length:
                return self.data[offset + address - start:offset + address - start + size]
        raise AssertionError(f"No saved region holds {size} bytes at {address:#x}. "
                             "Is the binary position-independent or stripped?")

    def session(self):
        for _, length, offset, name in self.regions:
            if name == "session" and length >= 12:
                return struct.unpack_from("<3i", self.data, offset)
        raise AssertionError("No session region in the dump")

    def discard(self):
        self.binary.unlink()
        self.index.unlink()


def decode(table, data, prefix, out):
    for name, offset, fmt in table:
        values = struct.unpack_from("<" + fmt, data, offset)
        for i, value in enumerate(values):
            out[f"{prefix}{name}" + (f"[{i}]" if len(values) > 1 else "")] = value


def snapshot(folder, frame, syms):
    """Every compared value of one frame, as a flat {name: scalar}."""
    dump = Dump(folder, frame)
    out = dict(zip(("session.active", "session.mode", "session.rules"), dump.session()))
    decode(SYSTEM, dump.read(syms["SystemWork"][0], 0x90), "sys.", out)
    decode(VS, dump.read(*syms["vs_sys_work"]), "vs.", out)
    work, size = syms["pl_work"]
    blob, stride = dump.read(work, size), size // 6
    for i in range(6):
        decode(WORK, blob[i * stride:(i + 1) * stride], f"w{i}.", out)
    for name, key in RNG.items():
        if name in syms:
            out[key] = int.from_bytes(dump.read(*syms[name]), "little")
    dump.discard()
    return out


def pretty(key):
    if key[0] == "w" and key[1].isdigit():
        return f"P{(int(key[1]) & 1) + 1}.{int(key[1]) >> 1}{key[2:]}"
    return key


def bits(value):
    return struct.unpack("<f", struct.pack("<i", value))[0]


# ---- running and comparing -------------------------------------------------------------------------------------------

def run(build, disc, root, flow, frames, label, fight=True, full_ram=False):
    """One headless run; returns {frame: snapshot} for each requested frame."""
    folder = root / f"{build.name}-{flow.name}-{label}"
    prepare(build.install, folder, build.card, config_name=build.config_name)
    keys = flow.keys + ("," + ",".join(fight_events(flow.go)) if fight else "")
    options = {"MVC2_TEST_PADS": "2", "MVC2_STATE_MIN": "all", "MVC2_STATE_DUMP": ",".join(map(str, frames))}
    if fight and all(name in build.syms for name, *_ in PINS):
        options["MVC2_POKE"] = ",".join(f"{build.syms[name][0]:x}:{width}:{value}@{flow.go - 3}"
                                        for name, width, value in PINS)
    if not full_ram:
        options["MVC2_STATE_RAM"] = SMALL_RAM
    play(folder, disc, keys, max(frames) + 5, **options)
    megabytes = sum(path.stat().st_size for path in folder.glob("state_*.bin")) >> 20
    print(f"  {folder.name}: {len(frames)} frames, {megabytes} MB of dumps", flush=True)
    return {frame: snapshot(folder, frame, build.syms) for frame in frames}


def fight_trace(build, disc, root, flow, step, label, full_ram):
    """The fight's checkpoints, and the selection frame kept apart."""
    trace = run(build, disc, root, flow, [flow.select, *frames_of(flow, step)], label, full_ram=full_ram)
    return trace.pop(flow.select), trace


def game_state(snap):
    """What a build's fight is made of. The session region is the port's own, and the Original-only commit does not
    start one for Original Versus: it takes no part in comparing builds."""
    return {key: value for key, value in snap.items() if not key.startswith("session.")}


def difference(a, b):
    """The first frame two traces differ at, and what differs there."""
    for frame in sorted(a.keys() & b.keys()):
        x, y = game_state(a[frame]), game_state(b[frame])
        delta = [(key, x.get(key), y.get(key)) for key in sorted(x.keys() | y.keys()) if x.get(key) != y.get(key)]
        if delta:
            return frame, delta
    return None


def describe(delta):
    return "; ".join(f"{pretty(k)} {x} != {y}" for k, x, y in delta[:12]) + ("; ..." if len(delta) > 12 else "")


def digest(snap):
    return hashlib.sha256(json.dumps(sorted(game_state(snap).items())).encode("ascii")).hexdigest()[:16]


def table(trace, go):
    """The checkpoints a failed check saw, to place GO and FIGHT again."""
    def side(s, w):
        return (f"{bits(s[f'w{w}.pos[0]']):8.1f} {s[f'w{w}.vital_new']:5d} {s[f'w{w}.hit_flag']:#6x} "
                f"{s[f'w{w}.act_st']:3d} {s[f'w{w}.guard_cnt']:2d}/{s[f'w{w}.guard_timer']:<3d}")

    lines = ["   rel vs_st ctrl |  P1 x   life flag  act g/t | P2 x   life flag  act g/t"]
    lines += [f"{f - go:+6d} {trace[f]['vs.vs_st']:5d} {trace[f]['vs.ctrl_flag']:4d} | {side(trace[f], 0)} | "
              f"{side(trace[f], 1)}" for f in sorted(trace)]
    return "\n".join(lines)


# ---- what the fight must show ---------------------------------------------------------------------------------------

def guarded(trace, go, attacker, defender, start, end):
    """Contact without damage: the attacker's result has the guard bit, or the defender's guard counters ran."""
    return any(s[f"w{attacker}.hit_flag"] & 1 or s[f"w{defender}.guard_cnt"] or s[f"w{defender}.guard_timer"]
               for f, s in trace.items() if go + start < f <= go + end)


def check_fight(trace, go, rules):
    """Both facings, hit and block. Returns the numbers that Original and Ultimate must share."""
    def fail(message):
        raise AssertionError(f"{message}\n{table(trace, go)}")

    def at(n):
        return trace[go + n]

    def life(work, n):
        return at(n)[f"w{work}.vital_new"]

    for n in (BEFORE_H1, END):
        s = at(n)
        if (s["vs.vs_st"], s["session.rules"], s["session.mode"]) != (4, rules, HOME_VERSUS):
            fail(f"GO{n:+d}: vs_st {s['vs.vs_st']}, rules {s['session.rules']}, mode {s['session.mode']}; the "
                 f"fight should be on under rules {rules} in Versus. Check GO.")
        if (s["w0.pl_type"], s["w1.pl_type"], s["w0.team_no"], s["w1.team_no"]) != (RUBY_HEART, RUBY_HEART, 0, 0):
            fail(f"GO{n:+d}: the points are {s['w0.pl_type']:#x} and {s['w1.pl_type']:#x}, not Ruby Heart")
        if (s["w0.pl_dir"], s["w1.pl_dir"]) != (1, 0):
            fail(f"GO{n:+d}: facings {s['w0.pl_dir']} and {s['w1.pl_dir']}, expected 1 (right) and 0 (left)")
    if (life(0, BEFORE_H1), life(1, BEFORE_H1)) != (144, 144):
        fail("The fighters are not at 144 life before the first hit")

    hit1 = life(1, BEFORE_H1) - life(1, AFTER_H1)
    hit2 = life(0, BEFORE_H2) - life(0, AFTER_H2)
    if hit1 <= 0 or life(0, AFTER_H1) != 144:
        fail(f"P1's heavy punch (facing right) took {hit1} from P2. It must connect and cost P1 nothing. "
             f"P1's result flag is {at(AFTER_H1)['w0.hit_flag']:#x}.")
    if hit2 <= 0 or life(1, AFTER_H2) != 144 - hit1:
        fail(f"P2's heavy punch (facing left) took {hit2} from P1, and P2 stands at {life(1, AFTER_H2)}. It must "
             "connect and leave P2 as the first hit left it.")
    if hit1 != hit2:
        fail(f"The mirrored hits differ: {hit1} on P2, {hit2} on P1")

    # P2 hits P1 and P1 blocks (the defender faces right); then the other way round. Contact without damage.
    for label, attacker, defender, before, after in (("P1 blocking", 1, 0, BEFORE_G1, AFTER_G1),
                                                     ("P2 blocking", 0, 1, BEFORE_G2, AFTER_G2)):
        if life(defender, before) != life(defender, after):
            fail(f"{label}: life fell from {life(defender, before)} to {life(defender, after)}. "
                 "A blocked heavy punch must not hurt.")
        if not guarded(trace, go, attacker, defender, before, after):
            fail(f"{label}: no sign of a block in the checkpoints between GO{before:+d} and GO{after:+d}. The attack "
                 "probably whiffed (the defender walked away, or the steps in FIGHT no longer meet), or its "
                 "guard stun fell between two checkpoints: see CONTACTS.")
    return {"hit1": hit1, "hit2": hit2, "def_pow": (at(END)["w0.def_pow"], at(END)["w1.def_pow"]),
            "gauge": (at(END)["vs.gauge[0]"], at(END)["vs.gauge[1]"]),
            "level": (at(END)["vs.gauge_level[0]"], at(END)["vs.gauge_level[1]"])}


def in_selection(snap, flow):
    if (snap["sys.scene[2]"], snap["sys.scene[3]"]) != (1, 3):
        scene = [snap[f"sys.scene[{i}]"] for i in range(5)]
        raise AssertionError(f"Frame {flow.select} should be inside team selection, scene {scene}")


# ---- cases ----------------------------------------------------------------------------------------------------------

def measure_original(current, disc, root, step, full_ram):
    flow = original_flow()
    selecting, trace = fight_trace(current, disc, root, flow, step, "fight", full_ram)
    in_selection(selecting, flow)
    return flow, trace, check_fight(trace, flow.go, RULE_ORIGINAL)


def narrow(current, other, disc, root, flow, trace, first, full_ram):
    """Both builds again with every frame between the last equal checkpoint and the first different one."""
    grid = sorted(trace)
    start = grid[grid.index(first) - 1] + 1 if grid.index(first) else first
    if first - start < 1:
        return None
    frames = range(start, first + 1)
    return difference(run(current, disc, root, flow, frames, "narrow", full_ram=full_ram),
                      run(other, disc, root, flow, frames, "narrow", full_ram=full_ram))


def compare_original(current, baseline, disc, root, step, record, full_ram, flow, trace, summary):
    rel = {f - flow.go: digest(s) for f, s in trace.items()}
    if record:
        FIXTURE.write_text(json.dumps({
            "version": 1,
            "note": "Original trace recorded by linux_balance.py --record. Delete it to compare with --baseline only.",
            "original": {"layout": LAYOUT, "go": flow.go, "step": step, "frames": {str(n): h for n, h in rel.items()}},
        }, indent=2) + "\n")
        print(f"Recorded {len(rel)} Original checkpoints in {FIXTURE.name}.")
        return
    saved = json.loads(FIXTURE.read_text()).get("original") if FIXTURE.is_file() else None
    if baseline:
        _, other = fight_trace(baseline, disc, root, flow, step, "fight", full_ram)
        found = difference(trace, other)
        if found:
            found = narrow(current, baseline, disc, root, flow, trace, found[0], full_ram) or found
            raise AssertionError(f"Original is not the baseline from frame GO{found[0] - flow.go:+d}: "
                                 f"{describe(found[1])}")
        source = f"the {baseline.name} build"
    elif saved and (saved["layout"], saved["go"], saved["step"]) == (LAYOUT, flow.go, step):
        bad = [int(n) for n, h in saved["frames"].items() if rel.get(int(n)) != h]
        if bad:
            raise AssertionError(f"Original differs from the recorded trace from GO{min(bad):+d} (or the "
                                 "checkpoint before it). Run with --baseline to see which fields.")
        source = FIXTURE.name
    else:
        _, again = fight_trace(current, disc, root, flow, step, "again", full_ram)
        found = difference(trace, again)
        if found:
            raise AssertionError(f"The same run differs from itself at GO{found[0] - flow.go:+d}: {describe(found[1])}")
        print("  no baseline and no recorded trace: only this build's replay was checked", flush=True)
        source = "its own replay"
    print(f"original passed: hits {summary['hit1']} and {summary['hit2']}, both blocks held, "
          f"{len(trace)} checkpoints equal to {source}", flush=True)


def check_ultimate(current, disc, root, step, full_ram, reference):
    flow = ultimate_flow()
    selecting, trace = fight_trace(current, disc, root, flow, step, "ultimate", full_ram)
    in_selection(selecting, flow)
    summary = check_fight(trace, flow.go, RULE_ULTIMATE)
    s = trace[flow.go + BEFORE_H1]
    teams = [{s[f"w{i}.pl_type"] for i in range(side, 6, 2)} for side in (0, 1)]
    if any(len(team) != 3 for team in teams):
        raise AssertionError(f"Each side must field three different fighters, got {teams}")
    if (s["sys.scene[2]"], s["sys.scene[3]"]) != (2, 3):
        raise AssertionError(f"GO{BEFORE_H1:+d} is not a fight, scene {[s[f'sys.scene[{i}]'] for i in range(5)]}")
    # The same fighter and hits: Ultimate may not change what its rules leave alone.
    for key in ("hit1", "hit2", "def_pow"):
        if summary[key] != reference[key]:
            raise AssertionError(f"Ruby Heart's {key} is {summary[key]} in Ultimate and {reference[key]} in Original")
    print(f"ultimate passed: three fighters a side, rules {RULE_ULTIMATE}, the same hits as Original "
          f"({summary['hit1']} and {summary['hit2']}), both blocks held. Gauge {summary['gauge']}, "
          f"levels {summary['level']} at the end", flush=True)


def check_leak(current, disc, root, full_ram):
    s = run(current, disc, root, LEAK, [LEAK.select], "leak", fight=False, full_ram=full_ram)[LEAK.select]
    got = (s["session.active"], s["session.mode"], s["session.rules"], s["sys.scene[2]"], s["sys.scene[3]"])
    expected = (1, HOME_VERSUS, RULE_ORIGINAL, 1, 3)
    if got != expected:
        raise AssertionError(f"After browsing Ultimate and backing out, Original opened as {got}, expected {expected} "
                             "(session active, mode, rules; scene)")
    print("leak passed: browsing Ultimate and going back started Original", flush=True)


def prepare_build(name, install, disc, root, *, allow_legacy=False):
    work = root / name
    work.mkdir()
    config_name = "umvc2.cfg"
    if allow_legacy and not (install / "umvc2").is_file():
        # The old executable still reads its compiled-in config filename.
        # Stage a copy for the current runner and leave the baseline untouched.
        staged = work / "install"
        staged.mkdir()
        shutil.copy2(install / "mvc2dc", staged / "umvc2")
        shutil.copy2(install / "libSDL3.so.0", staged)
        install, config_name = staged, "mvc2.cfg"
    card = new_card(install, disc, work, config_name=config_name)
    return Build(name, install, card, symbols(install / "umvc2"), config_name)


def without_rng(builds):
    """The random numbers are pinned and compared only if every build names all of them, so that no build runs
    on its own. Otherwise none is, and the fight is still the same one: it only starts from its natural numbers."""
    names = {name for name, *_ in PINS}
    missing = {b.name: sorted(names - b.syms.keys()) for b in builds if not names <= b.syms.keys()}
    if not missing:
        return builds
    print(f"  random numbers not pinned: no unique symbol for {missing}", flush=True)
    return [b._replace(syms={k: v for k, v in b.syms.items() if k not in names}) for b in builds]


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("game", type=Path, help="Install folder with an unstripped umvc2 and libSDL3.so.0")
    parser.add_argument("disc", type=Path, help="Extracted USA disc folder")
    parser.add_argument("--baseline", type=Path, help="Install of the Original-only commit, including the old mvc2dc name")
    parser.add_argument("--case", choices=("original", "ultimate", "leak"), action="append")
    parser.add_argument("--step", type=int, default=STEP, help="Frames between checkpoints (default %(default)s)")
    parser.add_argument("--record", action="store_true", help="Store GAME's Original trace in the fixture")
    parser.add_argument("--full-ram", action="store_true", help="Also dump the game's RAM")
    args = parser.parse_args()
    if not 1 <= args.step <= 60:
        parser.error("--step must be between 1 and 60")
    if args.record and (args.baseline or set(args.case or ["original"]) != {"original"}):
        parser.error("--record takes the original case alone and no --baseline")
    cases = ["original"] if args.record else args.case or ["original", "ultimate", "leak"]
    disc = args.disc.resolve()
    if not (disc / "1ST_READ.BIN").is_file():
        parser.error("Expected extracted disc files")
    try:
        installs = [args.game.resolve(), *([args.baseline.resolve()] if args.baseline else [])]
        with tempfile.TemporaryDirectory(prefix="mvc2-balance-") as tmp:
            root = Path(tmp)
            builds = without_rng([prepare_build(name, install, disc, root,
                                                allow_legacy=name == "baseline" or args.record)
                                  for name, install in zip(("game", "baseline"), installs)])
            current, baseline = builds[0], builds[1] if args.baseline else None
            reference = None
            if "original" in cases or "ultimate" in cases:
                flow, trace, reference = measure_original(current, disc, root, args.step, args.full_ram)
            if "original" in cases:
                compare_original(current, baseline, disc, root, args.step, args.record, args.full_ram,
                                 flow, trace, reference)
            if "ultimate" in cases:
                check_ultimate(current, disc, root, args.step, args.full_ram, reference)
            if "leak" in cases:
                check_leak(current, disc, root, args.full_ram)
    except (AssertionError, OSError, subprocess.SubprocessError) as error:
        raise SystemExit(str(error)) from error


if __name__ == "__main__":
    main()
