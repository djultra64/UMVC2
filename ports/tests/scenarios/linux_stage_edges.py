"""Check the 16:9 stage edges with a Linux MVC2_STAGE_DEBUG build and an extracted USA disc."""

import argparse
from pathlib import Path
import re
from statistics import correlation, mean, pstdev
import subprocess
import tempfile
import time

from linux_colors import region
from linux_colors_match import bitmap
from linux_media import environment, prepare


# Same teams and poses as the review build. Down/up pairs trigger real super jumps.
TEAM = ("250:start,400:start,520:b4,640:b4,1040:up,1056:left,1072:b1,1088:confirm,1104:left,1120:b1,"
        "1136:confirm,1152:up,1168:up,1184:left,1200:b1,1216:confirm,1232:ready," +
        ",".join(f"{n}:b4" for n in range(1248, 1669, 60)))
ICE = range(2400, 2760, 10)  # one full bobbing cycle, including the two crossings of the old shelf
CVS2_START = 17  # first disc stage in review mode
CVS2 = ("AOMORI", "SHANGHAI", "NAIROBI", "KINDERDIJK", "LONDON", "BARENTSBURG", "NEW YORK",
        "OSAKA", "OSAKA STORM", "BURNING CITY", "TRAINING GRID")
DRUMS = range(2200, 2260, 10)
FESTIVAL = range(2200, 4770, 10)  # cover a complete slide, turn and return
SWEEP = range(2200, 2941, 5)  # both ends, including the scoreboard seam at frame 2600
RALLY = {3290: (457, 295), 3595: (408, 303)}  # patch just below each car's path over the far ridge
FLAGS = (3965, 3995, 4020, 4200)  # bare ropes, unfurling, fully extended and swinging


def jump_together(frame):
    return f",{frame}:down,{frame + 5}:up,{frame}:p2down,{frame + 5}:p2up"


def capture(install, disc, folder, stage, *, route=None, gpu=False, **options):
    prepare(install, folder)
    if gpu:
        # During scripted input the window shows a loading label. Capture the
        # game texture directly so every requested frame contains the fight.
        (folder / "umvc2.cfg").write_text("vsync = off\nrenderer = gpu\nwindow = 854x480\n", encoding="ascii")
        options.update(SDL_VIDEO_DRIVER="offscreen", MVC2_SHOTVIEW="1")
    if route is not None:
        keys, shots = route
        positions = None
    elif stage == CVS2_START:
        keys = TEAM + ",2550:down,2555:up,3300:down,3305:up,3680:down,3685:up"
        positions = "1960:-105:105,2250:-1270:-1090,3020:1090:1270,3470:-1270:-1090"
        # Look down behind the float without either fighter or an offscreen player arrow in the way.
        keys += jump_together(4020) + jump_together(4270) + jump_together(4520)
        positions += ",3840:-105:105,4140:215:425,4390:-425:-215"
        shots = DRUMS if options.get("MVC2_PIECES") == "0" else FESTIVAL
    elif stage > CVS2_START:
        keys = TEAM + ",2550:down,2555:up,2820:down,2825:up"
        positions, shots = "1960:-105:105,2250:-1270:-1090,2650:1090:1270", SWEEP
        if CVS2[stage - CVS2_START] == "NAIROBI":
            positions += ",3020:-105:105"
            keys += jump_together(3250) + jump_together(3555)
            shots = (*SWEEP, *RALLY)
        elif CVS2[stage - CVS2_START] == "BARENTSBURG":
            # Leave the camera at rest while the ship starts its engines.
            keys = TEAM + ",2550:down,2555:up,2865:down,2870:up"
            options["MVC2_CAMLOG"] = "1"
            shots = (*SWEEP, *FLAGS)
    elif stage == 7:
        keys, positions, shots = TEAM, "2200:1210:1340", ICE
    else:
        keys = TEAM + ",2442:down,2447:up,2872:down,2877:up"
        positions, shots = "2200:-1100:-1250,2600:1100:1250", (2440, 2485, 2870, 2915)
    env = environment(folder, keys, 0, shots, MVC2_STAGE=str(stage),
                      MVC2_REVIEW="1", MVC2_SKIPTO=str(shots[-1] + 20), MVC2_FPS="0", **options)
    if positions is not None:
        env["MVC2_TESTX"] = positions
    del env["MVC2_FRAMES"]  # interactive review keeps the opponent still and the fight clock stopped
    last = folder / f"shot_{shots[-1]}.bmp"
    log = folder / "review.log"
    with log.open("wb") as output:
        child = subprocess.Popen(["./umvc2", str(disc)], cwd=folder, env=env, stdin=subprocess.DEVNULL,
                                 stdout=output, stderr=subprocess.STDOUT)
        try:
            deadline = time.monotonic() + 180
            while not last.is_file() or last.stat().st_size < 854 * 480 * 4:
                if child.poll() is not None or time.monotonic() > deadline:
                    raise AssertionError(f"Stage {stage} stopped before capture\n{log.read_text()[-1500:]}")
                time.sleep(0.03)
        finally:
            if child.poll() is None:
                child.terminate()
                try:
                    child.wait(timeout=8)
                except subprocess.TimeoutExpired:
                    child.kill()
                    child.wait()
    output = log.read_text()
    if gpu:
        assert "renderer: gpu" in output, "The GPU renderer did not start"
    assert f"review: stage {stage + 1}," in output, "Build with -DMVC2_STAGE_DEBUG=ON"
    if stage >= CVS2_START:
        name = CVS2[stage - CVS2_START]
        assert f"review: stage {stage + 1}, {name} " in output and "stages: loaded " in output, name


def check_aomori(scene, without_pieces):
    # A repeated deck can cover the entire festival without leaving a single clear pixel.
    # The strip between the fighters must match the view without the extra geometry.
    for frame in DRUMS:
        strip = (365, 345, 98, 46)
        assert region(scene, frame, strip) == region(without_pieces, frame, strip), f"Obscured crowd at {frame}"
    check_deck(scene)
    # The grandstands used to end in an upright cut at each jump apex.
    # Average down each column to ignore the individual heads in a row.
    for frame, x, y, outward in ((2590, 4, 414, -1), (3340, 794, 378, 1)):
        profile = list(map(mean, zip(*rows(scene, frame, x, y, 30, 20))))
        assert max(outward * (b - a) for a, b in zip(profile, profile[6:])) < 55, f"Cut Aomori crowd at {frame}"
    check_float_crowd(scene)


def check_float_crowd(scene):
    # Beneath the float and beside it, gaps showed vertically stretched
    # texels. Compare rows two pixels apart even at half render resolution.
    for frame, x, y in ((4060, 505, 425), (4310, 519, 393), (4560, 523, 425)):
        patch = rows(scene, frame, x, y, 40, 9)
        detail = mean(abs(a - b) for r, s in zip(patch, patch[2:]) for a, b in zip(r, s))
        assert detail > 15, f"Stretched Aomori crowd at {frame}"


def check_deck(scene):
    # The duplicated gold rim flashed across the background just above the real rim
    # as the barrels entered the picture. Allow small gold details in the festival.
    for start, x in ((2280, 550), (3110, 10)):
        for frame in range(start, start + 120, 10):
            band = region(scene, frame, (x, 383, 290, 5))
            gold = sum((p >> 16) > 195 and (p >> 8 & 255) > 150 and (p & 255) < 80 for p in band)
            assert gold < 200, f"Repeated Aomori deck rim at {frame}"


def check_coverage(scene, frames, name):
    for frame in frames:
        pixels, _, _ = bitmap(scene, frame)
        assert 0xffff00ff not in pixels and 0xff00ff not in pixels, f"Open {name} at {frame}"


def check_new_york(scene, without_sky):
    # The sky can show through missing step faces and the near ends of the curbs.
    # At ground height, the bottom 104 rows are entirely below the roof's far edge.
    floor = (0, 376, 854, 104)
    sky = (0, 70, 854, 245)
    assert region(scene, 2200, sky) != region(without_sky, 2200, sky), "New York sky was not hidden"
    for frame in SWEEP:
        if frame < 2550 or 2660 <= frame < 2820 or frame >= 2930:
            assert region(scene, frame, floor) == region(without_sky, frame, floor), f"Sky through roof at {frame}"


def check_nairobi(scene):
    # Follow the foot of the right dune on the approach and at the wall.
    # A hard change of sand texture darkened a whole row in a single step.
    for frame, x in ((2775, 325), (2800, 298)):
        light = list(map(mean, rows(scene, frame, x, 287, 12, 10)))
        assert max(a - b for a, b in zip(light, light[1:])) < 9, f"Square sand seam at {frame}"
    # The pale sky used to show directly below both cars on their first rise.
    for frame, (x, y) in RALLY.items():
        sand = region(scene, frame, (x, y, 20, 6))
        sky = sum((p >> 16) > 250 and (p >> 8 & 255) >= 224 and (p & 255) > 157 for p in sand)
        assert sky < len(sand) // 2, f"Sky under Nairobi car at {frame}"


def check_kinderdijk(scene):
    # At the centre and on the way to the right wall a blade is already
    # visible against the sky before the far tower enters the frame.
    for frame, bounds in ((2200, (845, 305, 9, 11)), (2715, (838, 285, 16, 10))):
        blade = region(scene, frame, bounds)
        assert sum((p >> 16) < 210 for p in blade) > 20, f"Culled Kinderdijk sail at {frame}"
    # The far tower used to be half scale. At the left wall its hub and blades
    # must be above the green ridge and occupy part of this patch of pale sky.
    mill = region(scene, 2500, (427, 272, 45, 26))
    assert sum((p >> 16) < 205 for p in mill) > 200, "Kinderdijk mill hidden behind ridge"
    # As the fighters jump clear, the left clump should be out from behind
    # the mill. A blank strip of meadow here has almost no variation across it.
    leaves = rows(scene, 2570, 35, 385, 47, 14)
    assert mean(map(pstdev, leaves)) > 12, "Kinderdijk shrubs missing from the left meadow"


def check_barentsburg(scene):
    # Stage SE 10 is the gangway touching down. The next camera update
    # should start one short shake, never during the ship's approach.
    log = (scene / "review.log").read_text()
    impacts = re.findall(r"sound: request 000555A9 \(frame (\d+)\)", log)
    assert len(impacts) == 1, f"Expected one Barentsburg gangway impact, found {impacts}"
    landing = int(impacts[0])
    eye = {int(f): float(y) for f, y in re.findall(r"cam f=(\d+) stage=\d+ eye=\([-.\d]+ ([-.\d]+) ", log)}
    grounded = (*range(2800, 2865), *range(3040, FLAGS[-1] + 1))
    shaken = [f for f in grounded if abs(eye[f] - 95) > 0.1]
    assert shaken and shaken[0] == landing + 1 and shaken[-1] <= landing + 20, (
        f"Barentsburg camera shake at {shaken}, gangway landed at {landing}")

    # From the right wall the ice is clear below the two international flag
    # lines. The old bottom rope crossed it even before its red pennants opened.
    def red(frame, bounds):
        return sum((p >> 16) > (p & 255) + 10 for p in region(scene, frame, bounds))

    for frame in FLAGS:
        assert red(frame, (5, 275, 140, 50)) < 20, f"Lower Barentsburg rope or pennants at {frame}"
    for bounds in ((5, 135, 205, 95), (130, 236, 150, 52)):
        assert red(FLAGS[-1], bounds) > 300, f"Missing Barentsburg flags at {bounds}"


def check_burning_city(scene):
    # At the left wall the long slab used to hide the blue paving. By the
    # fighters' feet the red post support, or a gap in the mirrored paving,
    # would show up against the dark road.
    for frame in (2390, 2500):
        paving = region(scene, frame, (506, 420, 42, 16))
        seam = region(scene, frame, (400, 424, 14, 12))
        assert sum((p & 255) - (p >> 16) > 5 for p in paving) > len(paving) // 2, f"Slab in walking lane at {frame}"
        assert sum((p >> 16) - (p & 255) > 5 for p in seam) < len(seam) // 8, f"Broken paving at {frame}"
    # Check that the warm support moved with the post. Through either open
    # face of the slab the same red rock would replace the cool stone.
    support = region(scene, 2500, (372, 359, 20, 22))
    assert sum((p >> 16) - (p & 255) > 5 for p in support) > 3 * len(support) // 4, "Missing post support"
    for bounds in ((402, 369, 16, 19), (426, 371, 28, 27)):
        side = region(scene, 2500, bounds)
        assert sum((p & 255) > (p >> 16) for p in side) > len(side) // 2, f"Open side of Burning City rubble at {bounds}"
    # A lava backdrop can shine through a missing support even when the frame
    # is fully covered. Sample the left beam, the adjacent rubble and the
    # right terrace. Leave a margin for occasional sparks crossing the rock.
    for frame, bounds in ((2500, (372, 359, 20, 22)), (2500, (422, 385, 35, 5)), (2780, (201, 377, 60, 10))):
        rock = region(scene, frame, bounds)
        assert sum((p >> 16) >= 140 for p in rock) < len(rock) // 5, f"Burning City support missing at {frame}, {bounds}"
    # In a jump the yellow ramp must reach the building to its right. In
    # the gap the distant red backdrop had much less green than the street.
    street = region(scene, 2570, (625, 329, 43, 20))
    assert mean((c >> 8) & 255 for c in street) > 85, "Missing right side of Burning City street"
    # At the opposite wall the road should also meet the left facade, behind the bent lamp.
    for frame, y in ((2800, 314), (2845, 334)):
        corner = region(scene, frame, (276, y, 9, 9))
        assert mean((c >> 8) & 255 for c in corner) > 125, f"Missing left side of Burning City street at {frame}"


def check_london(scene):
    # At each jump apex the opposite edge shows the upper storey of the curved pub.
    # The sky wall behind it hides missing faces from the magenta check. These
    # patches are below the cornice, clear of the HUD, the fighters and the bus.
    for frame, bounds in ((2595, (804, 110, 44, 43)), (2865, (54, 109, 138, 32))):
        facade = region(scene, frame, bounds)
        assert len(set(facade)) > 8, f"Missing upper pub facade at {frame}"


def check_osaka_rails(scene):
    # Halfway to either wall, the underside of the lowered video wall used to
    # project past its tower. Compare the space beside the tower to nearby sky.
    for frame, x, offset in ((2280, 164, -48), (2745, 656, 48)):
        edge = rows(scene, frame, x, 113, 16, 16)
        sky = rows(scene, frame, x + offset, 113, 16, 16)
        assert mean(map(mean, sky)) - mean(map(mean, edge)) < 25, f"Protruding Osaka rail at {frame}"


def check_cvs2(install, disc, image, stage):
    name = CVS2[stage - CVS2_START]
    looks = {
        "LONDON": ({"MVC2_LONDON_LOOK": "0"}, {"MVC2_LONDON_LOOK": "1"}),
        "OSAKA": ({"MVC2_OSA_LOOK": "1"}, {"MVC2_OSA_LOOK": "2"}),
    }.get(name, ({},))
    options = dict(MVC2_STAGE_DISC=str(image), MVC2_BGMAGENTA="1")
    for look in looks:
        # Discard captures after each variant to limit disk use.
        with tempfile.TemporaryDirectory(prefix="mvc2-cvs2-") as tmp:
            scene, bare = Path(tmp) / "scene", Path(tmp) / "bare"
            capture(install, disc, scene, stage, **look, **options)
            check_coverage(scene, FESTIVAL if name == "AOMORI" else SWEEP, name)
            if name == "AOMORI":
                capture(install, disc, bare, stage, MVC2_PIECES="0", **options)
                check_aomori(scene, bare)
            elif name == "NEW YORK":
                capture(install, disc, bare, stage, MVC2_SKIP="5:0:-1", **options)
                check_new_york(scene, bare)
            elif name == "NAIROBI":
                check_coverage(scene, RALLY, name)
                check_nairobi(scene)
            elif name == "KINDERDIJK":
                check_kinderdijk(scene)
            elif name == "BARENTSBURG":
                check_coverage(scene, FLAGS, name)
                check_barentsburg(scene)
            elif name == "BURNING CITY":
                check_burning_city(scene)
            elif name == "LONDON":
                check_london(scene)
            elif look.get("MVC2_OSA_LOOK") == "2":
                check_osaka_rails(scene)


def rows(folder, frame, x, y, w, h):
    pixels = region(folder, frame, (x, y, w, h))
    light = [((c >> 16) + (c >> 8 & 255) + (c & 255)) // 3 for c in pixels]
    return [light[i:i + w] for i in range(0, len(light), w)]


def check_edges(folder, stage):
    if stage in (4, 13):
        # The pale face used to have a sawtooth seam on the ground and a wedge of sky under the inscription.
        face = rows(folder, 2440, 62, 105, 22, 68)
        assert sum(max(abs(a - b) for a, b in zip(r, r[1:])) > 20 for r in face) < 10, "Split cliff"
        underside = rows(folder, 2485, 0, 270, 20, 34)
        assert sum(v > 145 for r in underside for v in r) < 50, "Open overhang"
        if stage == 13:
            pillar = region(folder, 2915, (785, 120, 69, 230))
            assert max(sum((p >> 16) - (p >> 8 & 255) > 60 for p in pillar[x::69])
                       for x in range(69)) > 150, "Missing garden column"
    elif stage in (6, 15):
        # The leftmost roofs have horizontal detail even when snow desaturates the town.
        town = rows(folder, 2485, 0, 357, 39, 38)
        assert mean(pstdev(row) for row in town) > 5, "Sky visible through the town"
    elif stage in (1, 10):
        # The old mirrored joint at x 783 repeated the same cliff at 60% width on the other side.
        rock = rows(folder, 2915, 753, 150, 46, 139)
        left = [v for row in rock for v in row[:30:5]]
        right = [v for row in rock for v in row[45:29:-3]]
        assert correlation(left, right) < 0.8, "Mirrored desert seam"


def check_ice(scene, without_floe):
    # Compare the same frame with and without the moving floe. A shelf through its middle splits its silhouette.
    for frame in ICE:
        a, b = (rows(d, frame, 480, 310, 125, 95) for d in (scene, without_floe))
        visible = [i for i, (r, s) in enumerate(zip(a, b)) if sum(abs(x - y) > 5 for x, y in zip(r, s)) > 6]
        assert visible and all(j - i <= 4 for i, j in zip(visible, visible[1:])), f"Clipped floe at {frame}"


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("install", type=Path)
    parser.add_argument("disc", type=Path)
    parser.add_argument("--cvs2", type=Path, help="also check all eleven stages from this CvS2 disc image")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="mvc2-edges-") as tmp:
        for stage in (4, 13, 6, 15, 1, 10, 7):
            folder = Path(tmp) / str(stage)
            capture(args.install.resolve(), args.disc.resolve(), folder, stage)
            if stage == 7:
                hidden = Path(tmp) / "without-floe"
                capture(args.install.resolve(), args.disc.resolve(), hidden, stage, MVC2_SKIP="5:13:0")
                check_ice(folder, hidden)
            else:
                check_edges(folder, stage)
            print(f"Stage {stage} passed", flush=True)
        if args.cvs2:
            for stage, name in enumerate(CVS2, CVS2_START):
                check_cvs2(args.install.resolve(), args.disc.resolve(), args.cvs2.resolve(), stage)
                print(f"{name} passed", flush=True)
