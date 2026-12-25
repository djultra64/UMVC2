"""Run the packaged Linux game from another folder without a display or real profile."""

import argparse
from hashlib import sha256
import os
from pathlib import Path
import shutil
import subprocess
import tarfile
import tempfile
import time

from linux_baseline import check_menu_edges
from linux_colors import DESIGN, OPTIONS, RYU, check_design, rgb24, swatch
from linux_media import environment
from linux_colors_match import bitmap
from linux_selection import BOOT, TRAINING, VERSUS
from linux_setup import check_cvs2_import, check_cvs2_upgrade
from linux_rules_transition import quit_versus
from linux_ultimate import TRIO, WOLVERINES, controls
from linux_music import ARCADE, check, library


PORTABLE_FILES = (
    "umvc2.cfg", "savegame.bin", "umvc2_colors.json", "umvc2.log", "umvc2.old.log", "umvc2_lobby.tmp",
)


def wait_for_unmount(work):
    # The FUSE helper can outlive the AppImage process briefly. Cleaning
    # the parent during that interval can descend into a disconnected mount.
    deadline = time.monotonic() + 5
    while any(name.startswith(".mount_") for name in os.listdir(work)):
        if time.monotonic() >= deadline:
            raise TimeoutError(f"AppImage mount still present under {work}")
        time.sleep(0.02)


def run(image, disc, work, card, keys, frames, marks, extract, missing=False, cvs2=None, prepare_code=None, **options):
    work.mkdir()
    env = environment(work, keys, frames, marks, installed=False, MVC2_VMU=str(card),
                      MVC2_WAV="game.wav", TMPDIR=str(work), **options)
    env.pop("APPIMAGE_EXTRACT_AND_RUN", None)
    command = [str(image)]
    if extract:
        command.append("--appimage-extract-and-run")
    if prepare_code is not None:
        command.append("--prepare")
    env.pop("MVC2_DISC_FILES", None)
    if disc is not None:
        command.extend(["--disc", str(disc)])
    if cvs2 is not None:
        command.extend(["--cvs2-disc", str(cvs2)])
    result = subprocess.run(command, cwd=work, env=env, stdin=subprocess.DEVNULL, capture_output=True,
                            text=True, timeout=300, start_new_session=True)
    if not extract:
        wait_for_unmount(work)
    log = result.stdout + result.stderr
    if prepare_code is not None:
        assert result.returncode == prepare_code and "frames shown" not in log, log[-1600:]
        return log
    if missing:
        assert result.returncode == 1 and "Marvel vs. Capcom 2 (USA) is required" in log, log[-1600:]
        assert not card.exists()
        return
    assert not result.returncode and f"after {frames} frames shown" in log, log[-1600:]
    misplaced = [name for name in PORTABLE_FILES if (work / name).exists()]
    assert not misplaced, f"Wrote player files under the working directory: {misplaced}"
    assert card.stat().st_size == 131072
    return log


def badge_pixels(work, frame):
    pixels, width, height = bitmap(work, frame)

    def rgb(x, y):
        row = height - 1 - y if height > 0 else y
        return pixels[row * width + x] & 0xffffff

    return {(x, y, rgb(x, y)) for y in range(69, 93) for x in range(379, 475)
            if (rgb(x, y) & 255) > 120 and (rgb(x, y) >> 16) > 120}


def answers(folder, mark):
    pixels, width, height = bitmap(folder, mark)
    region = [pixels[(height - 1 - y if height > 0 else y) * width + x] & 0xffffff
              for y in range(245, 315) for x in range(370, 484)]
    assert region.count(0x00ff15) > 300, f"Missing native pause cursor at {mark}"
    return region


def check_badge(image, tmp, card, extract, original):
    # Different stages leave only the opaque silver lettering in common.
    views = []
    for mode, name in ((VERSUS, "versus"), (TRAINING, "training")):
        script, last = controls(mode, (TRIO, WOLVERINES))
        work = tmp / name
        mark = last + 1310
        options = {"MVC2_TEST_PADS": "2"} if mode == VERSUS else {}
        options["MVC2_RDQUALITY"] = "fast"
        marks = (mark,)
        if mode == VERSUS:
            pause = last + 1680
            script += "," + ",".join(quit_versus(pause))
            marks += (pause + 85, pause + 106)
        run(image, None, work, card, f"{BOOT},{script}", marks[-1] + 5, marks, extract, **options)
        views.append(badge_pixels(work, mark))
    common = views[0] & views[1]
    assert len(common) > 300, f"Missing Ultimate badge beneath clock ({len(common)} matching pixels)"
    xs, ys, _ = zip(*common)
    assert 84 <= max(xs) - min(xs) <= 95 and 10 <= max(ys) - min(ys) <= 20
    assert abs(min(xs) + max(xs) - 853) <= 4, "Badge is off center"
    assert len(common & badge_pixels(original, 2220)) < 10, "Ultimate badge in Original Arcade"
    print(f"Badge below timer in Ultimate Versus and Training, absent in Original ({len(common)} pixels)")
    assert answers(tmp / "versus", pause + 85) != answers(tmp / "versus", pause + 106), "Pause answers did not change"


def test(archive, disc, cvs2, tmp, extract, chd=None):
    assert archive.name.startswith("umvc2-linux-") and archive.name.endswith(".tar.gz"), archive.name
    version = archive.name.removeprefix("umvc2-linux-").removesuffix(".tar.gz")
    checksum = archive.with_suffix(".gz.sha256").read_text().split()
    assert checksum == [sha256(archive.read_bytes()).hexdigest(), archive.name]
    with tarfile.open(archive) as packed:
        packed.extractall(tmp, filter="data")
    folder = tmp / "Juego local á"
    (tmp / archive.name.removesuffix(".tar.gz")).rename(folder)
    image = folder / f"umvc2-{version}-i686.AppImage"
    assert os.access(image, os.X_OK)
    assert (folder / "umvc2.cfg").is_file()
    for relay in folder.glob("*-relay"):
        assert relay.name == "umvc2-relay" and os.access(relay, os.X_OK), relay
    stages = folder / "mods/music/stages"
    assert stages.is_dir() and not any(stages.iterdir())
    assert not list(folder.rglob("*.pdf"))
    card = folder / "savegame.bin"
    run(image, None, tmp / "missing", card, "", 10, (), extract, missing=True)
    if chd:
        # Default startup from a private copy. Never unpack into the original folder.
        copy = folder / "disc" / chd.name
        shutil.copyfile(chd, copy)
        run(image, None, tmp / "boot", card, "", 500, (), extract, cvs2=cvs2)
        copy.unlink()
    else:
        run(image, disc, tmp / "boot", card, "", 500, (), extract, cvs2=cvs2)
    for name in ("system/1ST_READ.BIN", "fighters/PL00_DAT.BIN", "music/ADX_MENU.BIN", "scenes/DM01TEX.BIN"):
        assert (folder / "data" / name).read_bytes() == (disc / Path(name).name).read_bytes(), name
    check_cvs2_import(folder / "data")
    seed = card.read_bytes()
    prepare_runs = tmp / "prepare"
    prepare_runs.mkdir()

    def prepare(action, option=None, second=None, *, code=0):
        assert action == "--prepare" and option in (None, "--cvs2-disc")
        work = prepare_runs / ("reimport" if second else f"check-{code}")
        return run(image, None, work, card, "", 0, (), extract, cvs2=second, prepare_code=code)

    check_cvs2_upgrade(folder / "data", cvs2, prepare, 4)
    assert card.read_bytes() == seed
    # All subsequent launches must use the imported files without either disc.
    disc = None
    # Generate tones at startup only in the extracted test copy.
    shutil.copytree(library(tmp), folder / "mods", dirs_exist_ok=True)
    edit = tmp / "editor"
    log = run(image, disc, edit, card, OPTIONS + "," + DESIGN, 1480, (520, 1240), extract)
    for key in ("kyosuke", "vega", "yun", "maki"):
        assert f"fighters: {key} built" in log.lower(), log[:1600]
    check_menu_edges(edit / "shot_520.bmp")
    check_design(folder, [["A1", 0, 2, 0, 1, 0x112]])
    assert swatch(edit, 1240) == rgb24(0x112)
    assert card.read_bytes() == seed
    resume = tmp / "restart"
    run(image, disc, resume, card, OPTIONS + "," + RYU, 1110, (1070,), extract)
    assert swatch(resume, 1070) == rgb24(0x112) and card.read_bytes() == seed
    arcade = tmp / "arcade"
    run(image, disc, arcade, card, ARCADE, 2420, (2220,), extract)
    for frame, track in ((140, None), (308, None), (623, 20), (1230, 21), (1700, None), (2190, 1)):
        check(arcade, frame, track)
    check_design(folder, [["A1", 0, 2, 0, 1, 0x112]])
    check_badge(image, tmp, card, extract, arcade)
    method = "extract and run" if extract else "FUSE"
    print(f"{method}: verified archive, missing game data, full-width menu, Color Edit save/reload, VMU, title, menu, select and fight music")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("disc", type=Path)
    parser.add_argument("--cvs2", type=Path, required=True, help="Japanese Dreamcast disc or its extracted files")
    parser.add_argument("--chd", type=Path, help="Unpack a private CHD copy and use its files for all runs")
    parser.add_argument("--extract", action="store_true", help="Use the AppImage runtime's FUSE-free mode")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="mvc2-appimage-") as temp:
        test(args.archive.resolve(), args.disc.resolve(), args.cvs2.resolve(), Path(temp), args.extract, args.chd)
