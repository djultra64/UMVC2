"""Exercise Color Edit with the Linux port and a disposable VMU."""

import argparse
import json
from pathlib import Path
import subprocess
import tempfile
import time

from linux_colors_match import bitmap
from linux_media import environment, new_card, play, prepare


OPTIONS = "250:start,400:start,520:down,555:right,590:right,655:b4,805:down,845:right,935:b4"
RYU = "982:b4,995:down,1008:down,1021:b4"
DESIGN = (RYU + ",1055:b4,1085:right,1120:start,1155:compare,1200:save,1250:change,1280:left,"
          "1310:confirm,1340:b5,1370:b5,1400:b5")
FACTORY = 0x012
SAVED = 0x312
OTHER = ["A1", 0, 0, 0, 1, 0x5F1]
RYU_03 = ["A1", 0, 2, 0, 1, SAVED]
PREVIEW = (273, 160, 150, 190)
HEADER = (290, 36, 286, 18)
FOOTER = (20, 433, 814, 16)
SWITCH_TITLE = (276, 143, 302, 33)


def document(changes):
    return {"version": 1, "changes": changes}


def design_file(folder):
    return folder / "umvc2_colors.json"


def setup(install, root, seed, name, changes=None):
    folder = root / name
    prepare(install, folder, seed)
    if changes is not None:
        design_file(folder).write_text(json.dumps(document(changes)) + "\n", encoding="ascii")
    return folder


def run_case(folder, disc, seed, sequence, frames, shots, **options):
    play(folder, disc, OPTIONS + "," + sequence, frames, shots, **options)
    assert (folder / "savegame.bin").read_bytes() == seed.read_bytes(), f"{folder.name}: Color Edit changed the VMU"


def check_design(folder, changes):
    path = design_file(folder)
    assert path.is_file(), f"{folder.name}: Color Edit did not save a design"
    actual = json.loads(path.read_text(encoding="ascii"))
    assert actual == document(changes), (folder.name, actual)


def region(folder, frame, bounds):
    pixels, width, height = bitmap(folder, frame)
    x, y, w, h = bounds
    result = []
    for row in range(y, y + h):
        start = (height - 1 - row if height > 0 else row) * width + x
        result.extend(pixel & 0xFFFFFF for pixel in pixels[start:start + w])
    return tuple(result)


def swatch(folder, frame):
    return region(folder, frame, (518, 140, 1, 1))[0]


def notice(pixels):
    # The gold notice uses a vertical gradient, unlike the normal ice-blue tip.
    return sum((c >> 16) > 240 and (c >> 8 & 255) > 165 and (c & 255) < 115 for c in pixels) > 25


def rgb24(rgb):
    return ((rgb >> 8) & 15) * 0x110000 | ((rgb >> 4) & 15) * 0x1100 | (rgb & 15) * 0x11


def editor(install, disc, root, seed):
    folder = setup(install, root, seed, "editor")
    # Ryu HP is color 03. Its first swatch starts as ARGB 0xf012 on the USA disc.
    run_case(folder, disc, seed, DESIGN, 1480, (1105, 1140, 1157, 1240))
    check_design(folder, [["A1", 0, 2, 0, 1, 0x112]])
    print("Edited and saved Ryu 03. Color Edit preserved the VMU.", flush=True)


def reopen(install, disc, root, seed):
    folder = setup(install, root, seed, "reopen")
    # Leave Sakura on the grid, back out to Option Mode and confirm without moving.
    sequence = "990:down,1010:down,1030:down,1060:b5,1190:b4"
    run_case(folder, disc, seed, sequence, 1320, (980, 1050, 1300))
    stage = (220, 172, 180, 180)
    sakura = region(folder, 1050, stage)
    assert region(folder, 980, stage) != sakura, "The roster did not move from Ryu to Sakura"
    assert region(folder, 1300, stage) == sakura, "Color Edit did not reopen on the last fighter"
    assert not design_file(folder).exists(), "Browsing wrote a design"
    print("Back returned to Color Edit in Option Mode. Confirm reopened the grid on Sakura.", flush=True)


def compare(install, disc, root, seed):
    folder = setup(install, root, seed, "compare", [OTHER])
    prior = design_file(folder).read_bytes()
    # Every scripted press lasts five frames. Adjacent compare presses form one continuous hold.
    hold = ",".join(f"{frame}:compare" for frame in range(1155, 1205, 5))
    sequence = f"{RYU},1055:apply,1085:right,1120:apply,{hold}"
    held = (1157, 1177, 1202)
    run_case(folder, disc, seed, sequence, 1260, (1035, 1140, *held, 1230))
    original = region(folder, 1035, PREVIEW)
    edited = region(folder, 1140, PREVIEW)
    assert edited != original, "The RGB change did not reach the preview"
    for frame in held:
        assert region(folder, frame, PREVIEW) == original, f"Compare stopped showing original colors at {frame}"
        assert swatch(folder, frame) == rgb24(FACTORY + 0x100), f"Compare replaced the draft at {frame}"
    assert region(folder, 1230, PREVIEW) == edited, "Releasing Compare did not restore the edited preview"
    assert design_file(folder).read_bytes() == prior, "Compare wrote or removed a saved design"
    print("Held Compare for 50 frames. Preview returned to the same unsaved draft after release.", flush=True)


def restore(install, disc, root, seed):
    folder = setup(install, root, seed, "restore", [OTHER, RYU_03])
    # Left from Copy wraps to Save, then Compare and Restore.
    sequence = RYU + ",1050:rules,1070:left,1090:left,1110:left,1120:apply,1170:save"
    run_case(folder, disc, seed, sequence, 1220, (1035, 1140))
    assert swatch(folder, 1035) == rgb24(SAVED) and swatch(folder, 1140) == rgb24(FACTORY), (
        "Restore did not replace the edited swatch with its factory shade"
    )
    check_design(folder, [OTHER])
    print("Restore removed only the selected fighter/color design.", flush=True)


def cancel_and_discard(install, disc, root, seed):
    folder = setup(install, root, seed, "cancel-discard", [OTHER, RYU_03])
    prior = design_file(folder).read_bytes()
    sequence = (RYU + ",1055:apply,1085:right,1120:editorback,1165:apply,1190:right,1215:apply,"
                "1240:editorback,1270:back,1310:editorback,1340:up,1370:confirm,1410:b4")
    run_case(folder, disc, seed, sequence, 1470, (1100, 1140, 1290, 1435))
    values = [swatch(folder, frame) for frame in (1100, 1140, 1290, 1435)]
    expected = [rgb24(value) for value in (SAVED + 0x100, SAVED, SAVED + 0x100, SAVED)]
    assert values == expected, ("RGB cancel, dialog cancel, or discard changed the wrong draft", values, expected)
    assert design_file(folder).read_bytes() == prior, "Cancel or Discard wrote the profile's design"
    print("Cancel restored the RGB swatch. Back kept the draft, and Discard reloaded the saved design.", flush=True)


def locked(install, disc, root, seed):
    folder = setup(install, root, seed, "locked")
    # Inspect both locked list entries, then repeat in the switch dialog.
    sequence = ("982:start,995:up,1010:b4,1050:up,1065:confirm,1100:down,1115:down,1130:b4,"
                "1160:change,1180:left,1200:confirm,1240:left,1260:start,1300:b5")
    run_case(folder, disc, seed, sequence, 1350, (990, 1040, 1090, 1140, 1190, 1220, 1280, 1320), MVC2_UNLOCK="1")
    roster = region(folder, 990, HEADER)
    for frame in (1040, 1090):
        assert region(folder, frame, HEADER) == roster, f"Locked color opened the editor at {frame}"
        assert notice(region(folder, frame, FOOTER)), f"The editor did not report a locked color at {frame}"
    normal = region(folder, 1140, HEADER)
    assert normal != roster, "Selecting color 01 did not open the editor"
    # The glass is translucent over the scrolling wallpaper. Check the gold title.
    assert notice(region(folder, 1190, SWITCH_TITLE)), "Change Color did not open the switch dialog"
    for frame in (1220, 1280):
        assert notice(region(folder, frame, SWITCH_TITLE)), f"A locked color closed the switch dialog at {frame}"
        assert notice(region(folder, frame, FOOTER)), f"The switch dialog did not report a locked color at {frame}"
    assert region(folder, 1320, HEADER) == normal, "Back did not keep the editable standard color"
    assert not design_file(folder).exists(), "A temporary unlock wrote a palette override"
    print("Colors 05 and 06 remained locked with MVC2_UNLOCK=1, in the roster and color switch.", flush=True)


def retry(install, disc, root, seed):
    folder = setup(install, root, seed, "save-retry", [OTHER, RYU_03])
    path = design_file(folder)
    prior = path.read_bytes()
    path.chmod(0o444)
    fault, saved, frames = 1190, 1595, 1630
    sequence = RYU + ",1055:apply,1085:right,1120:apply,1170:save,1580:save"
    env = environment(folder, OPTIONS + "," + sequence, frames, (fault, saved), MVC2_STATE_UNDO="0")
    log = folder / "out.log"
    with log.open("wb") as output:
        child = subprocess.Popen(["./umvc2", str(disc)], cwd=folder, env=env, stdin=subprocess.DEVNULL,
                                 stdout=output, stderr=subprocess.STDOUT)
        try:
            deadline = time.monotonic() + 90
            while not (folder / f"shot_{fault}.bmp").is_file():
                assert child.poll() is None and time.monotonic() < deadline, log.read_text()[-2500:]
                time.sleep(0.005)
            assert path.read_bytes() == prior, "A failed save changed the existing profile"
            path.chmod(0o600)
            assert child.wait(timeout=90) == 0, log.read_text()[-2500:]
        finally:
            if child.poll() is None:
                child.kill()
                child.wait()
    assert f"after {frames} frames shown" in log.read_text(encoding="utf-8", errors="replace")
    assert (folder / "savegame.bin").read_bytes() == seed.read_bytes(), "Retry changed the VMU"
    assert swatch(folder, fault) == rgb24(SAVED + 0x100), "A failed save discarded the pending draft"
    error_notice, saved_notice = (region(folder, frame, FOOTER) for frame in (fault, saved))
    assert notice(error_notice), "The editor did not report the failed save"
    assert notice(saved_notice) and error_notice != saved_notice, "Retry did not report the successful save"
    check_design(folder, [OTHER, [*RYU_03[:-1], SAVED + 0x100]])
    print("A read-only design file rejected Save. Retrying in the same editor kept both designs intact.", flush=True)


def second_bank(install, disc, root, seed):
    folder = setup(install, root, seed, "second-bank")
    # The roster starts on Ryu (row 2, column 2). Wolverine is at row 0, column 4.
    sequence = ("980:up,1005:up,1030:right,1055:right,1080:confirm,1100:start,1120:up,1150:right,1180:down,"
                "1210:apply,1240:right,1270:apply,1300:save")
    run_case(folder, disc, seed, sequence, 1340, (1200, 1280))
    assert swatch(folder, 1200) == rgb24(0x000) and swatch(folder, 1280) == rgb24(0x100), (
        "Wolverine's second-bank swatch did not change from the expected on-disc black"
    )
    check_design(folder, [["A1", 7, 0, 1, 1, 0x100]])
    print("Wolverine's change was saved in bank 2, with bank 1 untouched.", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("install", type=Path, help="Linux game folder containing umvc2 and libSDL3.so.0")
    parser.add_argument("disc", type=Path, help="Extracted USA disc folder")
    parser.add_argument("--extended", action="store_true", help="Exercise comparison, restore, cancel, locks and retry")
    args = parser.parse_args()
    install, disc = args.install.resolve(), args.disc.resolve()
    with tempfile.TemporaryDirectory(prefix="mvc2-colors-") as tmp:
        root = Path(tmp)
        seed = new_card(install, disc, root)
        editor(install, disc, root, seed)
        if args.extended:
            for case in (reopen, compare, restore, cancel_and_discard, locked, retry, second_bank):
                case(install, disc, root, seed)


if __name__ == "__main__":
    main()
