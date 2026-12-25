"""Headless media scenarios for the Linux port. All writes stay in disposable game folders."""

from pathlib import Path
import shutil
import subprocess

from linux_setup import scenario_environment
from linux_selection import run


def new_card(install, disc, root, *, config_name="umvc2.cfg"):
    boot = root / "boot"
    run(install, boot, disc, None, (), 500, (), 180, options={"HOME": str(boot)}, config_name=config_name)
    return boot / "savegame.bin"


def prepare(install, folder, card=None, *, config_name="umvc2.cfg"):
    folder.mkdir()
    for name in ("umvc2", "libSDL3.so.0"):
        shutil.copy2(install / name, folder / name)
    (folder / config_name).write_text("vsync = off\nrenderer = soft\n", encoding="ascii")
    if card:
        shutil.copyfile(card, folder / "savegame.bin")


def environment(folder, keys, frames, marks=(), *, installed=True, **options):
    env = scenario_environment(installed=installed)
    env.update(
        HOME=str(folder), XDG_CACHE_HOME=str(folder / "cache"),
        XDG_DATA_HOME=str(folder / "data"), XDG_CONFIG_HOME=str(folder / "config"),
        SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy",
        MVC2_CLOCK="1700000000", MVC2_UNLOCK="0", MVC2_DISC_FILES="1",
        MVC2_VMU=str(folder / "savegame.bin"), MVC2_RDTHREADS="3", MVC2_RDQUALITY="fast+half",
        MVC2_FRAMES=str(frames), MVC2_SHOT=",".join(map(str, marks)),
        MVC2_PRESS=keys, MVC2_SNDLOG="1",
    )
    env.update(options)
    return env


def play(folder, disc, keys, frames, marks=(), **options):
    env = environment(folder, keys, frames, marks, MVC2_STATE_UNDO="0", **options)
    proc = subprocess.run(["./umvc2", str(disc)], cwd=folder, env=env, capture_output=True,
                          text=True, timeout=600)
    log = proc.stdout + proc.stderr
    if proc.returncode or (not options.get("MVC2_HUNT") and f"after {frames} frames shown" not in log):
        raise AssertionError(f"{folder.name}: game exited {proc.returncode}\n{log[-2600:]}")
    assert (folder / "savegame.bin").stat().st_size == 131072
    return log


def frame_hashes(folder):
    lines = (folder / "frames.log").read_text().splitlines()
    column = lines[0].split().index("hash")
    return [(int(row[0]), row[column]) for row in map(str.split, lines[1:])]
