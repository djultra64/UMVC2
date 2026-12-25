"""Record a two-player corner-to-corner review from a Linux MVC2_STAGE_DEBUG install."""

import argparse
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

from linux_stage_edges import CVS2, CVS2_START, TEAM, capture, check_coverage


FRAMES = range(2220, 3660)
BUS_FRAMES = range(3360, 4560)
ARRIVAL_FRAMES = range(2880, 4800)
RATE = 60000 / 1001


def walk(delay=0, *, bus=False):
    # Both pads hold each scripted input for five frames. Let collision, jumps
    # and the camera run in the game, with no test position overrides.
    presses = [TEAM]
    for begin, end, direction in (
        (2280, 2520, "left"), (2540, 2545, "down"), (2545, 2550, "up"),
        (2660, 3100, "right"), (3140, 3145, "down"), (3145, 3150, "up"),
        # Stay by the van for the second entry, then follow the bus into the side street.
        (3580, 3980, "left") if bus else (3260, 3470, "left"),
    ):
        for frame in range(begin, end, 5):
            presses.extend((f"{frame + delay}:{direction}", f"{frame + delay}:p2{direction}"))
    return ",".join(presses)


def check_route(log, delay=0, *, bus=False):
    camera = {int(frame) - delay: (float(x), float(y)) for frame, x, y in
              re.findall(r"cam f=(\d+) stage=\d+ eye=\(([-\d.]+) ([-\d.]+) ", log)}
    for wall, start in ((-960, 2540), (960, 3140)):
        # Barentsburg shakes the camera on frame 3140, the first down input.
        # Check the grounded frame immediately before that input and the landing.
        path = [camera[f] for f in range(start - 1, start + 100)]
        assert all(x == wall for x, _ in path), f"Camera left the wall at {wall}"
        assert path[0][1] == path[-1][1] == 95 and max(y for _, y in path) > 650, f"Missing super jump at {wall}"
    if bus:
        assert camera[BUS_FRAMES[0]][0] == 960 and camera[BUS_FRAMES[-1]][0] == -960, "Missed the second bus"
    else:
        assert abs(camera[FRAMES[-1]][0]) < 100, "Camera did not return to centre"


def record(install, disc, image, output, stage, look, *, gpu=False, bus=False, arrival=False):
    name = CVS2[stage - CVS2_START]
    title = name + (f" {look}" if name in ("LONDON", "OSAKA") else "")
    delay = 2260 if name == "BARENTSBURG" and look == 2 else 0
    if delay:
        title += " docked"
    if bus:
        title += " bus"
        frames = BUS_FRAMES
    elif arrival:
        title += " arrival"
        frames = ARRIVAL_FRAMES
    else:
        frames = range(FRAMES.start + delay, FRAMES.stop + delay)
    # A run needs 2–3 GiB of BMPs plus the game, logs, audio and output. A
    # tmpfs may be smaller than that even on a machine with ample disk space.
    scratch = Path(tempfile.gettempdir())
    required = len(frames) * 854 * 480 * 4 + 128 * 1024**2
    if shutil.disk_usage(scratch).free < required:
        scratch = output
    if shutil.disk_usage(scratch).free < required:
        raise OSError(f"Set TMPDIR to a volume with at least {required / 1024**3:.2f} GiB free for {title}")
    with tempfile.TemporaryDirectory(prefix="mvc2-video-", dir=scratch) as tmp:
        scene = Path(tmp) / "review"
        capture(install, disc, scene, stage, route=(walk(delay, bus=bus), frames), gpu=gpu, MVC2_STAGE_DISC=str(image),
                MVC2_WAV="mix.wav", MVC2_CAMLOG="1", MVC2_RDQUALITY="full", MVC2_BGMAGENTA="1",
                MVC2_LONDON_LOOK=str(look - 1), MVC2_OSA_LOOK=str(look))
        check_route((scene / "review.log").read_text(), delay, bus=bus)
        check_coverage(scene, frames, title)
        subprocess.run([
            "ffmpeg", "-nostdin", "-v", "error", "-y", "-framerate", "60000/1001",
            "-start_number", str(frames[0]), "-i", "shot_%d.bmp",
            "-ss", str(frames[0] / RATE), "-i", "mix.wav", "-t", str(len(frames) / RATE),
            "-c:v", "libx264", "-pix_fmt", "yuv420p", "-preset", "veryfast", "-crf", "16",
            "-g", "60", "-c:a", "aac", "-b:a", "192k", "-metadata", f"title={title}",
            "-movflags", "+faststart", str(output / (title.lower().replace(" ", "-") + ".mp4")),
        ], cwd=scene, check=True)
        print(f"{title} recorded", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("install", "disc", "cvs2", "output"):
        parser.add_argument(arg, type=Path)
    parser.add_argument("--stage", type=str.upper, choices=CVS2, action="append", help="repeat for selected stages")
    parser.add_argument("--gpu", action="store_true", help="capture the offscreen GPU renderer")
    parser.add_argument("--bus", action="store_true", help="also follow the second bus in both London looks")
    parser.add_argument("--arrival", action="store_true", help="also record the docking and camera crew in Barentsburg")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    for name in args.stage or CVS2:
        for look in ((1, 2) if name in ("LONDON", "OSAKA", "BARENTSBURG") else (1,)):
            sources = (args.install.resolve(), args.disc.resolve(), args.cvs2.resolve(), args.output.resolve(),
                       CVS2_START + CVS2.index(name), look)
            record(*sources, gpu=args.gpu)
            if args.bus and name == "LONDON":
                record(*sources, gpu=args.gpu, bus=True)
            if args.arrival and name == "BARENTSBURG" and look == 1:
                record(*sources, gpu=args.gpu, arrival=True)
