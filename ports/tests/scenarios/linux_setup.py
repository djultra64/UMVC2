"""Exercise Disc Setup and the required two-disc import on a disposable Linux install.

Pass an unstripped Linux installation, a USA MvC2 disc and a Japanese CvS2 disc.
Both images and loose-file folders work. The originals are only read.
"""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile


STAGES = ("AOMORI", "SHANGHAI", "NAIROBI", "KINDERDIJK", "LONDON", "BARENTSBURG",
          "NEW YORK", "OSAKA", "OSAKA STORM", "BURNING CITY", "TRAINING GRID")
VEGA_FILES = {
    "fighters/cvs2_PL08PAK.BIN": 834560,
    "fighters/cvs2_PL08_TBL.BIN": 40784,
    "fighters/cvs2_PL08_HIT.BIN": 27558,
    "fighters/cvs2_PL08_FAC.BIN": 87152,
    "sounds/cvs2_SND_PL08.BIN": 356164,
}
YUN_FILES = {
    "fighters/cvs2_PL2CPAK.BIN": 1064096,
    "fighters/cvs2_PL2C_TBL.BIN": 33672,
    "fighters/cvs2_PL2C_HIT.BIN": 11722,
    "fighters/cvs2_PL2C_FAC.BIN": 85136,
    "sounds/cvs2_SND_PL2C.BIN": 350520,
}
MAKI_FILES = {
    "fighters/cvs2_PL24PAK.BIN": 817280,
    "fighters/cvs2_PL24_TBL.BIN": 28168,
    "fighters/cvs2_PL24_HIT.BIN": 26886,
    "fighters/cvs2_PL24_FAC.BIN": 105456,
    "sounds/cvs2_SND_PL24.BIN": 423404,
}


def check_cvs2_import(data):
    rows = (data / "manifest.txt").read_bytes().splitlines()
    assert b"g\t1\t5\t70" in rows
    assert sum(row.startswith(b"f\t1\t") for row in rows) == 70
    assert len(list(data.glob("*/cvs2_*"))) == 70
    for relative, size in (VEGA_FILES | YUN_FILES | MAKI_FILES).items():
        assert (data / relative).stat().st_size == size, relative


def check_cvs2_upgrade(data, second, run, version):
    missing = {2: VEGA_FILES.keys() | YUN_FILES.keys() | MAKI_FILES.keys(),
               3: YUN_FILES.keys() | MAKI_FILES.keys(), 4: MAKI_FILES.keys()}[version]
    manifest = data / "manifest.txt"
    v5 = manifest.read_bytes()
    disc1 = {}
    old_rows = []
    removed = set()
    # Recreate the previous installed set and its valid manifest in this disposable copy.
    for row in v5.splitlines(keepends=True):
        fields = row.split(b"\t")
        if fields[:2] == [b"g", b"1"]:
            assert row == b"g\t1\t5\t70\n"
            row = f"g\t1\t{version}\t{70 - len(missing)}\n".encode("ascii")
        elif fields[:2] == [b"f", b"0"]:
            path = data / fields[4].decode("ascii")
            stat = path.stat()
            disc1[path] = (stat.st_ino, stat.st_mtime_ns)
        elif fields[:2] == [b"f", b"1"]:
            relative = fields[4].decode("ascii")
            if relative in missing:
                (data / relative).unlink()
                removed.add(relative)
                continue
        elif fields[0] == b"z":
            continue
        old_rows.append(row)
    assert removed == missing
    old_manifest = b"".join(old_rows)
    checksum = 1469598103934665603
    for byte in old_manifest:
        checksum = ((checksum ^ byte) * 1099511628211) & ((1 << 64) - 1)
    previous = old_manifest + f"z\t{checksum:016x}\n".encode("ascii")
    manifest.write_bytes(previous)
    log = run("--prepare", code=3)
    assert "wrong-input cvs2 " in log and "wrong-input mvc2 " not in log and "progress 1 " not in log
    assert manifest.read_bytes() == previous
    log = run("--prepare", "--cvs2-disc", second)
    assert "progress 1 Done" in log and "Extracting Marvel" not in log
    # All original entry names, locations, sizes and hashes must survive the upgrade.
    assert manifest.read_bytes() == v5
    for path, original in disc1.items():
        stat = path.stat()
        assert (stat.st_ino, stat.st_mtime_ns) == original, path
    check_cvs2_import(data)
    assert "progress 1 Already built" in run("--prepare")


def scenario_environment(*, installed=True):
    """Keep test saves and configuration local even when launched under an AppImage or launcher."""
    env = {k: v for k, v in os.environ.items()
           if not k.startswith(("MVC2_", "RECOMPLAUNCHER", "APPIMAGE")) and k not in ("DISPLAY", "WAYLAND_DISPLAY")}
    # Scenarios reading the USA disc directly still need the complete second import.
    if installed and env.get("UMVC2_TEST_DATA"):
        data = Path(env["UMVC2_TEST_DATA"]).resolve()
        if not (data / "manifest.txt").is_file():
            raise ValueError("UMVC2_TEST_DATA must point to the data directory prepared from both discs")
        env["MVC2_DATA"] = str(data)
    return env


def check(game, first, second, folder):
    for name in ("umvc2", "libSDL3.so.0"):
        shutil.copy2(game / name, folder)
    data = folder / "data"
    cfg = folder / "umvc2.cfg"
    settings = "vsync = off\nrenderer = soft\n"
    cfg.write_text(settings)
    env = scenario_environment(installed=False)
    env.update(SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy", MVC2_FRAMES="4",
               MVC2_VMU=str(folder / "test.bin"), HOME=str(folder), XDG_DATA_HOME=str(folder / "home"))

    def run(*args, script=None, code=0, **changes):
        options = {**env, **changes}
        if script:
            options["MVC2_SETUP_SCRIPT"] = script
        result = subprocess.run([folder / "umvc2", *args], cwd=folder, capture_output=True,
                                env=options, timeout=90, text=True)
        log = result.stdout + result.stderr
        assert result.returncode == code, (args, result.returncode, log[-1300:])
        if code:
            assert "frames shown" not in log, log[-1300:]
        return log

    def roster(log):
        assert "after 4 frames shown" in log, log[-800:]
        for stage in STAGES:
            assert log.count(f"stages: found {stage} in the data folder") == 1, stage
        for fighter in ("kyosuke", "vega", "yun", "maki"):
            assert f"fighters: {fighter} built" in log.lower(), log[:1200]

    # No game resources or system file picker are needed for the first page.
    log = run(script="shot:first.bmp,key:Return,shot:places.bmp,key:Escape,key:Escape", code=1)
    assert "shot:places.bmp (page browse)" in log
    first_page = (folder / "first.bmp").read_bytes()
    assert first_page != (folder / "places.bmp").read_bytes()
    cfg.write_text(settings + "p1 confirm = key:V, pad:x\np1 back = key:G, pad:b\n")
    log = run(script="key:Return,shot:still.bmp,key:V,shot:open.bmp,key:G,key:G,key:Escape,key:Escape", code=1)
    assert "shot:still.bmp (page disc1)" in log and "shot:open.bmp (page browse)" in log
    cfg.write_text(settings)
    assert not (folder / "test.bin").exists()
    print("empty install, browser navigation and remapped controls passed", flush=True)

    log = run("--prepare", "--disc", first, code=3)
    assert "wrong-input cvs2 " in log and "progress 1 Done" not in log
    original = data / "system" / "1ST_READ.BIN"
    stamp = original.stat().st_mtime_ns
    log = run(script="shot:second.bmp,pad:b,key:Escape", code=1)
    assert "shot:second.bmp (page disc2)" in log
    assert first_page != (folder / "second.bmp").read_bytes()
    run("--setup-cvs2", script="key:Escape", code=1)
    run("--prepare", "--cvs2-disc=", code=3)
    assert "wrong-input cvs2 " in run("--prepare", "--cvs2-disc", first, code=2)
    assert "disc2" in run("--cvs2-disc", first, script="shot:wrong.bmp,key:Escape", code=1)
    run(code=3, RECOMPLAUNCHER="1")
    if first.is_dir():
        run(first, code=1)
        run(code=1, MVC2_DC_DISC=str(first))
    assert original.stat().st_mtime_ns == stamp and not (folder / "test.bin").exists()
    print("no skip on missing or wrong second disc, first import retained", flush=True)

    log = run("--prepare", "--cvs2-disc", second)
    assert "progress 1 Done" in log and "Extracting Marvel" not in log
    assert "progress 1 Already built" in run("--prepare")
    check_cvs2_import(data)
    if first.is_dir():
        roster(run(first))
        roster(run(MVC2_DC_DISC=str(first)))
    roster(run(MVC2_UNLOCK="0"))
    roster(run(MVC2_UNLOCK="1"))
    roster(run("--setup", script="page:disc1,key:Return,page:disc2,key:Return,page:done,shot:done.bmp,key:Return"))
    print("both discs offline, eleven stages, Kyosuke, Vega, Yun and Maki with either unlock setting passed", flush=True)

    for version in (4, 3, 2):
        check_cvs2_upgrade(data, second, run, version)
        roster(run(MVC2_UNLOCK="0"))
        roster(run(MVC2_UNLOCK="1"))
        print(f"v{version} to v5 upgrade reused disc 1 and loaded all four fighters and eleven stages", flush=True)

    for rel in ("fighters/cvs2_PL25_HIT.BIN", "fighters/cvs2_PL08_HIT.BIN", "fighters/cvs2_PL2C_HIT.BIN",
                "stages/cvs2_STG0ATEX.BIN",
                "stages/cvs2_STGE5TEX.BIN", "sounds/cvs2_SND_PL25.BIN", "sounds/cvs2_SND_PL08.BIN",
                "sounds/cvs2_SND_PL2C.BIN", *MAKI_FILES, "music/cvs2_ADX_ST00.BIN"):
        target = data / rel
        expected = target.read_bytes()
        if rel.startswith(("music/", "sounds/")):
            target.write_bytes(bytes([expected[0] ^ 1]) + expected[1:])  # Same length, wrong checksum.
        else:
            target.unlink()
        log = run(script="shot:repair.bmp,key:Escape", code=1)
        assert "shot:repair.bmp (page disc2)" in log
        run("--prepare", code=3)
        run("--prepare", "--cvs2-disc", second)
        assert target.read_bytes() == expected and original.stat().st_mtime_ns == stamp
    roster(run())
    print("fighter, stage, variant and audio repair without reimporting disc 1 passed", flush=True)

    # Exercise both browser steps without leaving the disposable installation. The two
    # source folders share filenames, as the original discs do. No real disc is modified.
    home = folder / "Player home"
    sources = [home / "USA FILES", home / "JAPAN FILES"]
    for source in sources:
        source.mkdir(parents=True)
    for line in (data / "manifest.txt").read_text().splitlines():
        if line.startswith("f\t"):
            _, game_id, _, _, relative, name = line.split("\t")
            dest = sources[int(game_id)] / name
            dest.parent.mkdir(exist_ok=True, parents=True)
            dest.symlink_to(data / relative)
    browse = "key:Return,find:HOME,key:Return,find:{},key:Return,find:USE THE DISC FILES,key:Return"
    script = ",".join(("page:disc1", browse.format(sources[0].name), "page:disc2",
                       browse.format(sources[1].name), "page:done", "shot:ready.bmp", "key:Return"))
    imported = folder / "Browser install"
    log = run(script=script, MVC2_DATA=str(imported), HOME=str(home))
    roster(log)
    assert "no row with" not in log and "shot:ready.bmp (page done)" in log
    check_cvs2_import(imported)
    print("both discs chosen in the game browser, confirmed and launched passed", flush=True)

    # A previous version could use an image from mods/fighters. Find a loose set there
    # as well, then verify the game still starts with no source folder.
    legacy = folder / "mods" / "fighters" / "Japan"
    legacy.parent.mkdir(parents=True)
    legacy.symlink_to(sources[1], target_is_directory=True)
    (imported / "sounds/cvs2_SND_PL25.BIN").unlink()
    roster(run(MVC2_DATA=str(imported)))
    legacy.unlink()
    roster(run(MVC2_DATA=str(imported)))
    print("legacy automatic discovery and offline restart passed", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("game", "mvc2", "cvs2"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="disc setup ") as tmp:
        check(args.game.resolve(), args.mvc2.resolve(), args.cvs2.resolve(), Path(tmp))
