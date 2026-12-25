"""Exercise profile migration through the Linux launcher's disc-free prepare command."""
import os
from pathlib import Path
import shutil
import stat
import subprocess
import sys
import tempfile


FILES = (
    ("mvc2.cfg", "umvc2.cfg", b"# Old settings\r\nvolume = 37\r\n", b"# New settings\nvolume = 61\n"),
    ("vmu_save_A1.bin", "savegame.bin", bytes(range(256)) * 512, bytes(reversed(range(256))) * 512),
    ("mvc2_colors.json", "umvc2_colors.json", b'{"version":1,"changes":[]}\n',
     b'{\n  "version": 1,\n  "changes": []\n}\n'),
)


def require(condition, description):
    if not condition:
        raise SystemExit(description)


def snapshot(path):
    info = path.stat()
    return (info.st_dev, info.st_ino, stat.S_IMODE(info.st_mode), info.st_mtime_ns, path.read_bytes())


def write_legacy(profile):
    original = {}
    for old, _, data, _ in FILES:
        path = profile / old
        path.write_bytes(data)
        original[old] = snapshot(path)
    return original


def check_unchanged(folder, original):
    for name, expected in original.items():
        path = folder / name
        require(path.is_file() and not path.is_symlink() and snapshot(path) == expected,
                f"Changed existing profile file {path}")


def check_bytes(path, expected):
    require(path.is_file() and not path.is_symlink() and path.read_bytes() == expected,
            f"Missing or incorrect migrated file {path}")


def prepare(exe, cwd, *, appimage=None, profile=None, library_dir=None):
    env = {
        key: value for key, value in os.environ.items()
        if not key.startswith(("MVC2_", "UMVC2_", "APPIMAGE"))
        and key not in ("APPDIR", "RECOMPLAUNCHER_DATA", "DISPLAY", "WAYLAND_DISPLAY")
    }
    env.update(HOME=str(cwd), XDG_DATA_HOME=str(cwd / "xdg-data"),
               XDG_CONFIG_HOME=str(cwd / "xdg-config"), XDG_CACHE_HOME=str(cwd / "xdg-cache"),
               SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy",
               SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy")
    if appimage is not None:
        env["APPIMAGE"] = str(appimage)
    if profile is not None:
        env["RECOMPLAUNCHER_DATA"] = str(profile)
    if library_dir is not None:
        # A relocated installed executable may load its SDL library via $ORIGIN.
        prior = env.get("LD_LIBRARY_PATH")
        env["LD_LIBRARY_PATH"] = str(library_dir) + (os.pathsep + prior if prior else "")
    result = subprocess.run([exe, "--prepare"], cwd=cwd, env=env, capture_output=True,
                            text=True, errors="replace", timeout=15)
    require(result.returncode == 3,
            f"Expected missing-disc exit 3, got {result.returncode} in {cwd}\n"
            f"{result.stdout}{result.stderr}")


def check_appimage(exe, root):
    folder = root / "AppImage á"
    folder.mkdir()
    image = folder / "Ultimate MvC 2.AppImage"
    originals = write_legacy(folder)
    prepare(exe, root, appimage=image)
    for _, new, data, _ in FILES:
        check_bytes(folder / new, data)
    check_unchanged(folder, originals)

    for _, new, _, data in FILES:
        (folder / new).write_bytes(data)
        originals[new] = snapshot(folder / new)
    prepare(exe, root, appimage=image)
    check_unchanged(folder, originals)


def check_portable(exe, root):
    folder = root / "portable"
    folder.mkdir()
    local_exe = folder / exe.name
    shutil.copy2(exe, local_exe)
    originals = write_legacy(folder)
    for _, new, _, data in FILES[:2]:
        (folder / new).write_bytes(data)
        originals[new] = snapshot(folder / new)
    prepare(local_exe, root, library_dir=exe.parent)
    _, new, colors, _ = FILES[2]
    check_bytes(folder / new, colors)
    check_unchanged(folder, originals)


def check_managed_profile(exe, root):
    installed = root / "managed install"
    profile = root / "managed profile"
    installed.mkdir()
    profile.mkdir()
    install_files = {}
    for old, _, _, other_profile in FILES:
        (installed / old).write_bytes(other_profile)
        install_files[old] = snapshot(installed / old)
    (installed / "umvc2.cfg").write_bytes(b"# Packaged defaults\nvolume = 80\n")
    install_files["umvc2.cfg"] = snapshot(installed / "umvc2.cfg")

    originals = write_legacy(profile)
    prepare(exe, root, appimage=installed / "Ultimate MvC 2.AppImage", profile=profile)
    for _, new, data, _ in FILES:
        check_bytes(profile / new, data)
    check_unchanged(profile, originals)
    check_unchanged(installed, install_files)
    require({path.name for path in installed.iterdir()} == set(install_files),
            "Managed migration wrote files into the installation")


def check_blocked_legacy(exe, root):
    folder = root / "blocked legacy"
    folder.mkdir()
    config = folder / FILES[0][0]
    config.write_bytes(FILES[0][2])
    original_config = snapshot(config)
    card = folder / FILES[1][0]
    card.mkdir()
    marker = card / "keep"
    marker.write_bytes(b"directory contents")
    colors = folder / FILES[2][0]
    colors.symlink_to("missing legacy target")

    config.chmod(0)
    prepare(exe, root, appimage=folder / "Ultimate MvC 2.AppImage")
    current = config.lstat()
    require(stat.S_ISREG(current.st_mode) and stat.S_IMODE(current.st_mode) == 0
            and (current.st_dev, current.st_ino) == original_config[:2],
            "Changed the unreadable legacy settings")
    config.chmod(original_config[2])
    check_unchanged(folder, {config.name: original_config})
    require(card.is_dir() and not card.is_symlink() and marker.read_bytes() == b"directory contents",
            "Changed the legacy save directory")
    require(colors.is_symlink() and colors.readlink() == Path("missing legacy target"),
            "Changed the legacy colors link")
    for _, new, _, _ in FILES:
        require(not os.path.lexists(folder / new), f"Imported unreadable legacy path as {new}")


def check_blocked_destinations(exe, root):
    folder = root / "blocked destinations"
    folder.mkdir()
    originals = write_legacy(folder)
    config = folder / FILES[0][1]
    config.mkdir()
    marker = config / "keep"
    marker.write_bytes(b"directory contents")
    card = folder / FILES[1][1]
    target = folder / "existing link target"
    target.write_bytes(b"link target contents")
    original_target = snapshot(target)
    card.symlink_to(target.name)
    colors = folder / FILES[2][1]
    missing = folder / "missing link target"
    colors.symlink_to(missing.name)

    prepare(exe, root, appimage=folder / "Ultimate MvC 2.AppImage")
    check_unchanged(folder, originals)
    require(config.is_dir() and not config.is_symlink() and marker.read_bytes() == b"directory contents",
            "Replaced the existing settings directory")
    require(card.is_symlink() and card.readlink() == Path(target.name), "Replaced the existing save link")
    check_unchanged(folder, {target.name: original_target})
    require(colors.is_symlink() and colors.readlink() == Path(missing.name) and not os.path.lexists(missing),
            "Replaced the existing colors link or created its target")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit(f"Usage: {Path(sys.argv[0]).name} EXECUTABLE")
    executable = Path(sys.argv[1]).resolve(strict=True)
    with tempfile.TemporaryDirectory(prefix="umvc2 upgrade ") as tmp:
        root = Path(tmp)
        check_appimage(executable, root)
        check_portable(executable, root)
        check_managed_profile(executable, root)
        check_blocked_legacy(executable, root)
        check_blocked_destinations(executable, root)
