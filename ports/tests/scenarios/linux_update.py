"""Exercise a signed update through the real AppImages on a private X11 display."""

import argparse
import hashlib
import os
from pathlib import Path
import shutil
import signal
import subprocess
import tarfile
import time
from PIL import ImageGrab
from Xlib import X, display, error
from Xlib.protocol.event import ClientMessage


def run(*args, **kwargs):
    kwargs.setdefault("text", True)
    kwargs.setdefault("timeout", 6)
    return subprocess.run(args, check=True, **kwargs)


def wait_for(action, message, timeout=45):
    last = None
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        try:
            result = action()
        except (OSError, subprocess.CalledProcessError) as error:
            last = error
        else:
            if result:
                return result
        time.sleep(0.04)
    raise RuntimeError(f"{message} ({last})")


def read_env(pid):
    return dict(item.split(b"=", 1) for item in Path(f"/proc/{pid}/environ").read_bytes().split(b"\0") if b"=" in item)


def unpack_image(package, version):
    with tarfile.open(package, "r:gz") as archive:
        member = archive.extractfile(f"umvc2-linux-{version}/umvc2-{version}-i686.AppImage")
        if member is None:
            raise RuntimeError(f"No AppImage for {version}")
        return member.read()


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def game_window():
    result = subprocess.run(("xdotool", "search", "--onlyvisible", "--name", "^Ultimate Marvel Vs. Capcom 2"),
                            capture_output=True, text=True, timeout=6)
    connection = display.Display()
    try:
        for ident in reversed(result.stdout.splitlines()):
            window = connection.create_resource_object("window", int(ident))
            try:
                geometry = window.get_geometry()
                if (geometry.width, geometry.height) == (854, 480):
                    return ident
            except (error.BadDrawable, error.BadWindow):
                continue
    finally:
        connection.close()
    return None


def press(window, *keys):
    run("xdotool", "windowfocus", window)
    for key in keys:
        run("xdotool", "keydown", key)
        time.sleep(0.055)
        run("xdotool", "keyup", key)
        time.sleep(0.075)


def close_window(ident):
    connection = display.Display()
    try:
        window = connection.create_resource_object("window", int(ident))
        delete_window = connection.intern_atom("WM_DELETE_WINDOW")
        protocols = connection.intern_atom("WM_PROTOCOLS")
        event = ClientMessage(window=window, client_type=protocols,
                              data=(32, [delete_window, X.CurrentTime, 0, 0, 0]))
        window.send_event(event)
        connection.sync()
    finally:
        connection.close()


def window_picture(ident):
    connection = display.Display()
    try:
        window = connection.create_resource_object("window", int(ident))
        geometry = window.get_geometry()
        corner = connection.screen().root.translate_coords(window, 0, 0)
    finally:
        connection.close()
    bounds = (corner.x, corner.y, corner.x + geometry.width, corner.y + geometry.height)
    return ImageGrab.grab(bbox=bounds, xdisplay=os.environ["DISPLAY"])


def screenshot(window, path):
    window_picture(window).save(path)


def pixel_at(window, x, y):
    return bytes(window_picture(window).getpixel((x, y))[:3])


def panel_visible(window):
    return pixel_at(window, 150, 92) == bytes((0x52, 0xc9, 0xee))


def selected(window, y):
    return pixel_at(window, 220, y) == bytes((0x26, 0x57, 0x85))


def wait_offer():
    started = False
    begin = time.monotonic()

    def prompt():
        nonlocal started
        window = game_window()
        if not window:
            return False
        if panel_visible(window):
            return window
        if not started and time.monotonic() - begin > 3:
            press(window, "1")
            started = True
        return False

    return wait_for(prompt, "Update offer never appeared")


def game_pid(window):
    return run("xdotool", "getwindowpid", window, capture_output=True).stdout.strip()


def open_menu(window):
    # The default highlighted mode has green lettering in this part of the screen.
    for _ in range(7):
        label = window_picture(window).crop((103, 107, 195, 151)).tobytes()
        if sum(label[i] < 100 and label[i + 1] > 160 and label[i + 2] < 150
               for i in range(0, len(label), 3)) >= 35:
            time.sleep(0.35)
            return
        press(window, "1")
        time.sleep(0.9)
    raise RuntimeError("Could not open the main menu")


def checking_thread(pid):
    for task in Path(f"/proc/{pid}/task").iterdir():
        try:
            if (task / "comm").read_text().strip() == "update-check":
                return True
        except FileNotFoundError:
            continue
    return False


def interrupt_check(window):
    pid = game_pid(window)
    wait_for(lambda: checking_thread(pid), "The background check did not start")
    wait_for(lambda: not checking_thread(pid), "The check kept running into the attract demo", timeout=58)
    window = wait_for(game_window, "The attract demo has no game window")
    assert not panel_visible(window)
    press(window, "1")


def manual_checks(window, root, source, log, new_version):
    open_menu(window)
    press(window, "Right")
    time.sleep(0.22)
    press(window, "Right")
    time.sleep(0.22)
    press(window, "Return")
    time.sleep(1.2)
    press(window, "Up", "Up", "Return")
    wait_for(lambda: panel_visible(window), "CHECK FOR UPDATES did not open")
    screenshot(window, root / "05-checking.png")
    wait_for(lambda: log.read_text().count(f"running {new_version}, no newer release") >= 2,
             "Manual check did not report the current version")
    time.sleep(0.1)
    screenshot(window, root / "06-latest-version.png")
    press(window, "Return")
    wait_for(lambda: not panel_visible(window), "CLOSE did not dismiss the manual result")
    source.rename(root / "source-unavailable")
    press(window, "Return")
    wait_for(lambda: "CANNOT OPEN LOCAL UPDATE FOLDER" in log.read_text(), "Manual check did not report its error")
    time.sleep(0.1)
    screenshot(window, root / "07-check-error.png")
    press(window, "Return")
    wait_for(lambda: not panel_visible(window), "CLOSE did not dismiss the manual error")
    print("Manual check displayed CHECKING, the current version, and a source error. CLOSE dismissed both results.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("old_package", type=Path)
    parser.add_argument("new_package", type=Path)
    parser.add_argument("data", type=Path)
    parser.add_argument("save", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--direct", action="store_true", help="Use the versioned filename and choose LATER")
    parser.add_argument("--extracted", action="store_true", help="Use the AppImage runtime's extract-and-run mode")
    parser.add_argument("--details", action="store_true", help="Also test a bad signature, retry, and the manual check")
    parser.add_argument("--interrupt-check", action="store_true", help="Check that the attract demo pauses the check")
    parser.add_argument("--lobby", action="store_true", help="Start in a LAN lobby without a peer")
    args = parser.parse_args()
    if args.lobby and (args.direct or args.details or args.interrupt_check):
        parser.error("Use --lobby by itself or with --extracted.")
    if not os.environ.get("DISPLAY"):
        parser.error("Run with xvfb-run -a and a private display.")
    if not Path(f"{args.new_package}.sig").is_file():
        parser.error("The new package needs its .sig beside it.")
    old_version = args.old_package.name.removeprefix("umvc2-linux-").removesuffix(".tar.gz")
    new_version = args.new_package.name.removeprefix("umvc2-linux-").removesuffix(".tar.gz")

    root = args.output.resolve()
    root.mkdir()
    source = root / "source"
    source.mkdir()
    shutil.copyfile(args.new_package, source / args.new_package.name)
    signature_source = Path(f"{args.new_package}.sig")
    signature = source / signature_source.name
    shutil.copyfile(signature_source, signature)
    if args.details:
        signature.write_text("00" * 64 + "\n", encoding="ascii")
    install = root / "install"
    install.mkdir()
    image = install / f"umvc2-{old_version}-i686.AppImage"
    image.write_bytes(unpack_image(args.old_package, old_version))
    image.chmod(0o755)
    old_sha = sha(image)
    shortcut = install / "umvc2-0.3.0-internal.1-i686.AppImage"
    shortcut.symlink_to(image.name)
    target = image if args.direct else shortcut
    shutil.copytree(args.data, install / "data")
    card = install / "savegame.bin"
    shutil.copyfile(args.save, card)
    cfg = install / "umvc2.cfg"
    cfg.write_text("renderer = soft\nrender = fast\nvsync = off\nwindow = 854x480\n"
                   "fullscreen = off\nnet_stun = off\nupdate_check = on\n")
    script = install / "Jugar.sh"
    script.write_text(f'#!/bin/sh\nexec "./{image.name}" "$@"\n')
    script.chmod(0o755)
    for name in ("mods", "Capturas"):
        (install / name).mkdir()
        (install / name / "fixture.txt").write_text(name)
    preserved = [card, cfg, script, *sorted((install / "data").rglob("*")),
                 install / "mods/fixture.txt", install / "Capturas/fixture.txt"]
    before = {p: sha(p) for p in preserved if p.is_file()}

    env = {k: v for k, v in os.environ.items()
           if not k.startswith(("MVC2_", "UMVC2_", "RECOMPLAUNCHER", "APPIMAGE", "APPDIR", "SDL_"))}
    env.update(UMVC2_UPDATE_FROM=str(source), SDL_VIDEO_DRIVER="x11",
               SDL_AUDIODRIVER="dummy", SDL_AUDIO_DRIVER="dummy", LD_LIBRARY_PATH=str(root / "old-mount"))
    if args.interrupt_check:
        env["UMVC2_UPDATE_TEST_DELAY_MS"] = "60000"
    if args.extracted:
        env["APPIMAGE_EXTRACT_AND_RUN"] = "1"
    assert run(str(target), "--version", env=env, capture_output=True).stdout.strip() == f"umvc2 {old_version}"
    print(f"Initial build: umvc2 {old_version}")

    log = install / "umvc2.log"
    flags = ["--host", "17119"] if args.lobby else ["--net", "off"]
    with (root / "console.log").open("wb") as output:
        process = subprocess.Popen([str(target), *flags], cwd=install, env=env,
                                   stdout=output, stderr=subprocess.STDOUT, start_new_session=True)
        try:
            if args.interrupt_check:
                interrupt_check(wait_for(game_window, "AppImage window never appeared"))
            wait_for(lambda: log.is_file() and f"version {new_version} available" in log.read_text(),
                     "Startup did not discover the new version")
            window = wait_offer()
            if args.interrupt_check:
                assert sha(image) == old_sha
                screenshot(window, root / "attract-retry.png")
                close_window(window)
                assert process.wait(timeout=25) == 0
                print("The attract demo stopped the check. Returning to the title retried it and offered the update.")
                return
            pid = game_pid(window)
            runtime_image = Path(os.fsdecode(read_env(pid)[b"APPIMAGE"]))
            print(f"Launch via {target.name}; APPIMAGE={runtime_image.name}; link={runtime_image.is_symlink()}")

            screenshot(window, root / "01-version-available.png")
            press(window, "Up")
            press(window, "Return")
            wait_for(lambda: selected(window, 260), "Download progress never appeared", timeout=2)
            screenshot(window, root / "02-download-progress.png")
            if args.details:
                wait_for(lambda: "PACKAGE SIGNATURE DOES NOT MATCH" in log.read_text(), "Bad signature was accepted")
                wait_for(lambda: selected(window, 236), "The download error screen never appeared")
                screenshot(window, root / "04-signature-failure.png")
                assert sha(image) == old_sha
                shutil.copyfile(signature_source, signature)
                press(window, "Return")
                print("Bad signature refused, original AppImage intact. TRY AGAIN used the corrected signature.")
            wait_for(lambda: f"version {new_version} installed" in log.read_text(), "AppImage was not installed")
            wait_for(lambda: selected(window, 302), "Restart prompt never appeared")
            screenshot(window, root / "03-restart-now.png")
            old_process = pid

            if args.direct:
                press(window, "Return")  # LATER is initially selected.
                wait_for(lambda: not panel_visible(window), "LATER did not dismiss the installed prompt")
                assert game_pid(window) == old_process
                close_window(window)
                assert process.wait(timeout=25) == 0
                command = [str(script), "--net", "off"]
                process = subprocess.Popen(command, cwd=install, env=env, stdout=output, stderr=subprocess.STDOUT,
                                           start_new_session=True)
            else:
                press(window, "Up", "Return")

            wait_for(lambda: log.is_file() and f"running {new_version}, no newer release" in log.read_text(),
                     "The restarted AppImage did not report the new build")
            window = wait_for(game_window, "The new version has no game window")
            if not args.direct:
                pid = game_pid(window)
                assert not read_env(pid).get(b"LD_LIBRARY_PATH")
                assert Path(f"/proc/{pid}/cmdline").read_bytes().split(b"\0")[1:3] == [os.fsencode(a) for a in flags]
                print("Restart preserved the arguments and cleared the old LD_LIBRARY_PATH.")
            if args.lobby:
                assert "hosting on port 17119" in log.read_text()
                print("The new AppImage reopened the lobby on the same UDP port.")
            if args.details:
                manual_checks(window, root, source, log, new_version)
            close_window(window)
            assert process.wait(timeout=25) == (1 if args.lobby else 0)
        except (RuntimeError, AssertionError):
            window = game_window()
            if window:
                screenshot(window, root / "failure-window.png")
            raise
        finally:
            if process.poll() is None:
                os.killpg(process.pid, signal.SIGTERM)
                process.wait(timeout=10)
    version = run(str(target), "--version", env=env, capture_output=True).stdout.strip()
    assert version == f"umvc2 {new_version}"
    assert image.read_bytes() == unpack_image(args.new_package, new_version)
    assert shortcut.is_symlink() and shortcut.resolve() == image
    assert sha(image.with_name(image.name + ".old")) == old_sha
    assert not image.with_name(image.name + ".new").exists()
    assert all(sha(p) == expected for p, expected in before.items())
    print(f"Updated build: {version}; rollback matches {old_version}; {len(before)} profile files unchanged.")
    if args.direct:
        print("LATER kept the current process running; Jugar.sh started the new image on the next launch.")


if __name__ == "__main__":
    main()
