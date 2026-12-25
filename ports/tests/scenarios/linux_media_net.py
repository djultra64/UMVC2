"""Check local media in a two-peer Linux match. Requires ffmpeg and the extracted USA disc."""

import argparse
from contextlib import ExitStack
import json
from pathlib import Path
import re
import shutil
import socket
import subprocess
import tempfile
import time

from linux_media import environment, prepare
from linux_music import TRACKS, amplitude, library


FRAMES = 3400
# a game log line's time and frame, before the message (naomi_board.c's host_log_stamp)
LOG_PREFIX = r"(?:[0-9:.-]{12} +\d+\.\d{3} f[0-9-]* *\t)?"
SHOTS = (3000, 3050, 3100, 3150, 3200, 3220, 3250, 3300, 3350)
# Direct play skips the local profile. Start goes to the title, then to the menu.
PRESS = ("400:start,540:start,680:right,750:b4,920:b4,1030:b4," +
         ",".join(f"{i}:{p}b1" for i in range(1140, 2610, 44) for p in ("", "p2")))


def start_peer(stack, folder, disc, mode, connection):
    options = environment(folder, PRESS, FRAMES, SHOTS, MVC2_NET_STUN="off", MVC2_NET_MODE=mode,
                          MVC2_NET_LOG="checks.log", MVC2_WAV="game.wav")
    del options["MVC2_VMU"]
    output = stack.enter_context((folder / "out.log").open("wb"))
    process = subprocess.Popen(["./umvc2", *connection, str(disc)], cwd=folder, env=options,
                               stdin=subprocess.DEVNULL, stdout=output, stderr=subprocess.STDOUT)

    def reap():
        if process.poll() is None:
            process.kill()
            process.wait()

    stack.callback(reap)
    return process


def read_log(folder):
    return (folder / "out.log").read_text(encoding="utf-8", errors="replace")


def play_pair(host, peer, disc, mode, timeout, config=False):
    """config: connect from each folder's umvc2.cfg (net_host, net_join) instead of the command line."""
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as probe:
        probe.bind(("127.0.0.1", 0))
        port = str(probe.getsockname()[1])
    if config:
        with (host / "umvc2.cfg").open("a", encoding="ascii") as cfg:
            cfg.write(f"net_host = {port}\n")
        with (peer / "umvc2.cfg").open("a", encoding="ascii") as cfg:
            cfg.write(f"net_join = 127.0.0.1:{port}\n")
    with ExitStack() as stack:
        deadline = time.monotonic() + timeout
        host_process = start_peer(stack, host, disc, mode, () if config else ("--host", port))
        while f"hosting on port {port}" not in read_log(host):
            if host_process.poll() is not None or time.monotonic() >= deadline:
                raise AssertionError(f"{mode}: host did not start\n{read_log(host)[-2500:]}")
            time.sleep(0.02)
        peer_process = start_peer(stack, peer, disc, mode, () if config else ("--join", f"127.0.0.1:{port}"))
        try:
            status = [process.wait(timeout=max(0, deadline - time.monotonic()))
                      for process in (host_process, peer_process)]
        except subprocess.TimeoutExpired as error:
            raise AssertionError(f"{mode}: peers timed out\n{read_log(host)[-1500:]}\n"
                                 f"{read_log(peer)[-1500:]}") from error
    if any(status):
        raise AssertionError(f"{mode}: exit status {status}\n{read_log(host)[-1500:]}\n{read_log(peer)[-1500:]}")


def checksums(folder):
    checks = {}
    for line in (folder / "checks.log").read_text(encoding="ascii").splitlines():
        frame, value = line.split()
        if value != "00000000":
            checks[int(frame)] = value
    return checks


def verify_pair(host, peer, mode):
    logs = [read_log(folder) for folder in (host, peer)]
    finishes = []
    mode_label = "delay-based" if mode == "delay" else "rollback"
    for folder, log in zip((host, peer), logs):
        assert "netplay: started" in log and "netplay: 0 desyncs" in log, log[-2500:]
        assert f"netplay: {mode_label}," in log and "netplay: session with 127.0.0.1:" in log, log[-2500:]
        finish = re.search(r"exit: asked for, after (\d+) frames shown", log)
        assert finish, (folder.name, log[-2500:])
        finishes.append(int(finish[1]))
    # The first peer can finish with up to a prediction window in flight on the other peer.
    assert max(finishes) == FRAMES and min(finishes) >= FRAMES - 16, (mode, finishes)

    left, right = checksums(host), checksums(peer)
    shared = sorted(left.keys() & right.keys())
    assert len(shared) > 200 and shared[-1] >= FRAMES - 32, (mode, len(shared), shared[-1:])
    for frame in shared:
        assert left[frame] == right[frame], (mode, frame, left[frame], right[frame])

    tracks = re.findall(r"^" + LOG_PREFIX + r"music: (\w+): playing ", logs[0], flags=re.MULTILINE)
    stage_tracks = {track for track in tracks if track in TRACKS[:19]}
    assert len(stage_tracks) == 1, (mode, tracks)
    assert "music:" not in logs[1], logs[1][-2500:]
    native = [re.findall(r"^" + LOG_PREFIX + r"adx: (ADX_S[0-9A-F]+\.BIN),", log, flags=re.MULTILINE) for log in logs]
    assert len(native[0]) == 1 and native[0] == native[1], (mode, native)
    target = TRACKS.index(stage_tracks.pop())

    equal = []
    for frame in SHOTS:
        shot = f"shot_{frame}.bmp"
        if (host / shot).read_bytes() == (peer / shot).read_bytes():
            equal.append(frame)
    assert equal, (mode, "no identical late fight screenshots", SHOTS)
    frame = equal[0]
    levels = [amplitude(folder, frame, target) for folder in (host, peer)]
    assert levels[0] > 2500 and levels[1] < 800, (mode, frame, TRACKS[target], levels)
    print(f"{mode}: {len(shared)} matching checksums, {len(equal)} matching fight screenshots, "
          f"{TRACKS[target]} at {frame} has host/join levels {levels}", flush=True)


def verify_sync(host, peer, mode):
    """Both peers ran the same fight: no desync, equal checksums."""
    logs = [read_log(folder) for folder in (host, peer)]
    for log in logs:
        assert "netplay: started" in log and "netplay: 0 desyncs" in log, log[-2500:]
    left, right = checksums(host), checksums(peer)
    shared = sorted(left.keys() & right.keys())
    assert len(shared) > 200 and shared[-1] >= FRAMES - 32, (mode, len(shared), shared[-1:])
    for frame in shared:
        assert left[frame] == right[frame], (mode, frame, left[frame], right[frame])
    return len(shared)


def test_asymmetric(install, disc, stage_disc, root, timeout):
    """Only one peer has an external stage (a Capcom vs. SNK 2 image in mods/stages): the stage list feeds the game's
    random rolls, so a session must ignore it however it was started: from the command line or from umvc2.cfg's
    net_host and net_join, with the stage on the host or on the joiner."""
    for how, config in (("cfg", True), ("cli", False)):
        for owner in ("host", "join"):
            host, peer = root / f"{how}-{owner}-host", root / f"{how}-{owner}-join"
            for folder in (host, peer):
                prepare(install, folder)
            holder = host if owner == "host" else peer
            (holder / "mods" / "stages").mkdir(parents=True)
            (holder / "mods" / "stages" / "cvs2.chd").symlink_to(stage_disc)
            play_pair(host, peer, disc, "rollback", timeout, config=config)
            count = verify_sync(host, peer, f"{how}/{owner}")
            print(f"asymmetric install ({how}, stage on {owner}): {count} matching checksums", flush=True)


def test(install, disc, root, timeout):
    tracks = library(root)
    colors = {"version": 1, "changes": [["A1", 19, 0, 0, entry, 0xf49] for entry in range(1, 16)]}
    for mode in ("rollback", "delay"):
        host, peer = root / f"{mode}-host", root / f"{mode}-join"
        for folder in (host, peer):
            prepare(install, folder)
        shutil.copytree(tracks, host / "mods")
        (host / "umvc2_colors.json").write_text(json.dumps(colors) + "\n", encoding="ascii")
        play_pair(host, peer, disc, mode, timeout)
        verify_pair(host, peer, mode)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("install", type=Path, help="Linux game folder containing umvc2 and libSDL3.so.0")
    parser.add_argument("disc", type=Path, help="Extracted USA disc folder")
    parser.add_argument("--stage-disc", type=Path, help="A Capcom vs. SNK 2 (Japan) image: also runs the asymmetric stage install check")
    parser.add_argument("--timeout", type=int, default=120, help="Seconds allowed per peer pair")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="mvc2-net-media-") as directory:
        if args.stage_disc:
            test_asymmetric(args.install.resolve(), args.disc.resolve(), args.stage_disc.resolve(), Path(directory), args.timeout)
        else:
            test(args.install.resolve(), args.disc.resolve(), Path(directory), args.timeout)
