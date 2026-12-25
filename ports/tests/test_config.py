"""Exercise independent processes against a disposable Linux AppImage settings path."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile


with tempfile.TemporaryDirectory(prefix="mvc2 input ") as tmp:
    root = Path(tmp)
    exe = Path(sys.argv[1]).resolve()
    env = dict(os.environ, APPIMAGE=str(root / "test.AppImage"),
               SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy")
    config = root / "umvc2.cfg"
    unknown = "# Keep custom settings\n" + "".join(f"extra {i} = value {i}\n" for i in range(100))
    unknown += "extension = " + "x" * 3000 + "\n"
    config.write_text(unknown + "p1 b1 = key:Q\np2 b2 = pad:y\n", encoding="ascii")
    subprocess.run([exe, "write"], env=env, cwd=root, check=True)
    if not config.read_text(encoding="ascii").startswith(unknown):
        raise SystemExit("Lost comments or unknown settings")
    subprocess.run([exe, "read"], env=env, cwd=root, check=True)
    old = config.read_bytes()
    subprocess.run([exe, "retry"], env=env, cwd=root, check=True)
    expected = old.replace(b"extra 4 = value 4\n", b"extra 4 = new\n") + b"new setting = pending\n"
    if config.read_bytes() != expected:
        raise SystemExit("Settings retry lost changes or rewrote unrelated lines")
    subprocess.run([exe, "defer"], env=env, cwd=root, check=True)
    if config.read_bytes() != expected + b"batch = latest\nrestart = saved\n":
        raise SystemExit("Batched save or restart flush lost changes or rewrote unrelated lines")
    subprocess.run([exe, "restart"], env=env, cwd=root, check=True)
    for invalid in (b"extension = before\0after\n", b"extra 4 = keep\n"):
        config.write_bytes(invalid)
        if b"\0" not in invalid:
            config.chmod(0)
        try:
            subprocess.run([exe, "protected"], env=env, cwd=root, check=True)
        finally:
            config.chmod(0o600)
        if config.read_bytes() != invalid:
            raise SystemExit("Overwrote an unreadable or invalid configuration file")
