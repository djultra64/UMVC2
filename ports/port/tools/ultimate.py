"""Render the menu and combat views of the standalone ULTIMATE GLB at build time."""

import json
import math
from pathlib import Path
import struct
import sys


def vertices(path):
    data = path.read_bytes()
    magic, version, size, n, kind = struct.unpack_from("<4sIII4s", data)
    if (magic, version, size, kind) != (b"glTF", 2, len(data), b"JSON"):
        raise ValueError("Expected the ULTIMATE GLB 2.0 file")
    scene = json.loads(data[20:20 + n])
    length, kind = struct.unpack_from("<I4s", data, 20 + n)
    blob = memoryview(data)[28 + n:]
    [mesh] = scene["meshes"]
    [primitive] = mesh["primitives"]
    if (kind != b"BIN\0" or len(blob) != length or "indices" in primitive or primitive.get("mode", 4) != 4):
        raise ValueError("Expected one unindexed triangle list")

    def vectors(name):
        a = scene["accessors"][primitive["attributes"][name]]
        view = scene["bufferViews"][a["bufferView"]]
        if (a["componentType"], a["type"], view.get("byteStride", 12)) != (5126, "VEC3", 12):
            raise ValueError(f"Expected packed float triples for {name}")
        offset = view.get("byteOffset", 0) + a.get("byteOffset", 0)
        return list(struct.iter_unpack("<fff", blob[offset:offset + 12 * a["count"]]))

    positions, colors = vectors("POSITION"), vectors("COLOR_0")
    if not positions or len(positions) != len(colors) or len(positions) % 3:
        raise ValueError("Incomplete badge triangles")
    return list(zip(positions, colors))


def srgb(c):
    return 255 * (12.92 * c if c <= 0.0031308 else 1.055 * c ** (1 / 2.4) - 0.055)


# A 4x4 sample grid per texel, before the final filter.
SS = 4
FOCUS = 320


def raster(points, width, height):
    """Resolve visible faces before averaging. Even the gold lip can be
    narrower than one texel and the sides overlap it in projection."""
    depth = [0.0] * (width * height)
    pixels = [None] * (width * height)
    for i in range(0, len(points), 3):
        (ax, ay, az, a), (bx, by, bz, b), (cx, cy, cz, c) = points[i:i + 3]
        area = (bx-ax)*(cy-ay) - (by-ay)*(cx-ax)
        if abs(area) < 1e-8:
            continue
        flat = a == b == c
        for y in range(int(min(ay, by, cy)), math.ceil(max(ay, by, cy))):
            dy = y + 0.5 - ay
            for x in range(int(min(ax, bx, cx)), math.ceil(max(ax, bx, cx))):
                dx = x + 0.5 - ax
                u = (dx*(cy-ay) - dy*(cx-ax)) / area
                v = (dy*(bx-ax) - dx*(by-ay)) / area
                t = 1 - u - v
                if min(u, v, t) < 0:
                    continue
                z = t*az + u*bz + v*cz
                at = y*width + x
                if z > depth[at]:
                    depth[at] = z
                    pixels[at] = a if flat else tuple(
                        (t*az*r + u*bz*s + v*cz*q) / z for r, s, q in zip(a, b, c))
    return pixels


def resolve(pixels, width, height):
    # Accumulate covered samples only, so the transparent border contributes
    # no black to the silver. Keep coverage separate through the low pass.
    sums = []
    for y in range(height):
        for x in range(width):
            samples = []
            for j in range(SS):
                start = (y*SS+j)*width*SS + x*SS
                samples.extend(p for p in pixels[start:start+SS] if p)
            sums.append((len(samples), *map(sum, zip(*samples))) if samples else (0, 0, 0, 0))

    # A short separable filter in linear light. Most of the weight stays
    # on the centre texel to preserve the counters of A and M at menu size.
    kernel = (1, 5, 1)
    total = (sum(kernel) * SS)**2
    result = [0] * (width*height)
    for y in range(1, height-1):
        for x in range(1, width-1):
            i = y*width+x
            argb = [0] * 4
            for dy, wy in zip((-width, 0, width), kernel):
                for dx, wx in zip((-1, 0, 1), kernel):
                    for k, c in enumerate(sums[i+dy+dx]):
                        argb[k] += wx*wy*c
            alpha, *rgb = argb
            if not alpha:
                continue
            # ARGB4444. Preserve fringe colour even if alpha rounds to zero.
            value = round(15 * alpha / total)
            # A cool fill from the sky lifts the near-black bevels. Dither
            # the four-bit chrome ramp by a fraction of a colour step.
            dither = 0.20 if (x+y) % 2 else -0.20
            for c, light in zip(rgb, (10, 18, 28)):
                channel = srgb(c / alpha) + light
                value = value*16 + min(15, round(channel/17 + dither))
            result[i] = value
    return result


def view(mesh, x, y, distance, size, parent, density, width, height):
    # Project in the same 2D camera as scr_2d_matrix_set. The parent scale
    # applies in x and y only. Keep the centre in local space for the game.
    px, py, scale = parent
    ox, oy = px + x*scale, py + y*scale
    projected = []
    for (vx, vy, vz), rgb in mesh:
        z = 1 / (distance - size*vz)
        dx = FOCUS * ((ox + size*scale*vx)*z - ox/distance)
        dy = FOCUS * ((oy + size*scale*vy)*z - oy/distance)
        u, v = width/2 + dx*density, height/2 - dy*density
        if not (2 <= u <= width-2 and 2 <= v <= height-2):
            raise ValueError("ULTIMATE exceeds the padded view")
        projected.append((u*SS, v*SS, z, rgb))
    pixels = raster(projected, width*SS, height*SS)
    unit = distance / (FOCUS*scale*density)
    return (x, y, -distance, width*unit/2, height*unit/2), width, height, resolve(pixels, width, height)


def main(out, source=None):
    with Path(out).open("w", encoding="ascii", newline="\n") as f:
        f.write('#include "ultimate.h"\n')
        if not source:
            f.write('const BadgeView host_ultimate_views[4] = {0};\n')
            return
        mesh = vertices(Path(source))
        views = [
            # DM07, just forward of the rays at z = -133.
            view(mesh, -57.25, 79.5, 130, 18.35, (0, 0, 1), 1.65, 512, 128),
            # DM0C, the small mark placed by dm0c_mark_move.
            view(mesh, 8.15, -5.55, 13, 0.44, (5.14, -1.03, 0.9), 1.9, 128, 32),
            # DM0C again, on OPTION MODE's pages: the same mark at full size, where its model rests (the
            # menu's own 2.7 texels a pixel, as the page is drawn at 1708 wide).
            view(mesh, 8.15, -5.55, 13, 0.44, (0, 0, 1), 2.7, 192, 48),
            # Straight-on for the space between the two super meters.
            view(mesh, 0, 0, 160, 10, (0, 0, 1), 2, 256, 64),
        ]
        for index, (_, w, h, pixels) in enumerate(views):
            f.write(f"static uint16_t texels{index}[{w*h}] = {{\n")
            for i in range(0, len(pixels), 16):
                f.write("    " + ", ".join(map(hex, pixels[i:i+16])) + ",\n")
            f.write("};\n")
        f.write("const BadgeView host_ultimate_views[4] = {\n")
        for index, (rect, w, h, _) in enumerate(views):
            coords = ", ".join(map(str, rect))
            f.write(f"    {{{coords}, {{.width={w}, .height={h}, .format=RD_ARGB4444, "
                    f".texels=texels{index}, .serial=1}}}},\n")
        f.write("};\n")


if __name__ == "__main__":
    main(*sys.argv[1:])
