/*
 * stage_fill_london.c  Capcom vs. SNK 2's London (wide id 36) in 16:9 (stage_fill.h). That game's camera never left the
 * middle of the street; MvC2's reaches past its ends and looks over the roofs in a super jump. Only the disc's own models
 * and textures; nothing depends on the camera.
 *
 * Nothing with lettering is drawn twice. The corner building keeps its band and signs. What the disc's
 * street lacks is built here from its own materials (upper floors too, on what ended against the sky):
 * the road goes on to every side on the lattice of its own far tiles,
 * the terrace and its pavement go on past the right end, two blocks of fronts line the avenue's far side with a cross
 * street between them (where the bus goes, src/stg_london.c), and the museum gets the columns missing under its left wing.
 *
 * Model 0's groups: 3, 11, 12, 14, 15 the white car (only its front half exists: left out), 6 and 13 the van (parked at
 * the right kerb instead of the bus's lane), 17 lamps and cafe tables, 4 and 10 carry the pavement's boards beside walls;
 * 5 the road, 10 also the terrace that reaches the right end, 16 the pavement, 18 the far backdrop with the museum.
 *
 * The stage has no sky model: that game's sky is its clear colour, the fog's. Here it is a wall behind everything in
 * the road's material, at a white texel, in that colour. Which look (dusk or night) the fight has is told by the stage's
 * own code (host_stage_london_look, src/stg_london.c).
 */

#include <math.h>
#include <stdlib.h>

#include "stage_fill.h"
#include "stage_mods.h"

#define LONDON 36

/* the spread: none at the middle, SPREAD_X units outward for what stands SPAN_X from it (stage_layout_x) */
#define SPAN_X   1000.0f
#define SPREAD_X 360.0f

static int look;    /* 0 dusk, 1 night: set with the stage, for the whole fight */

int host_stage_london_look(int chosen) {
#ifdef MVC2_STAGE_DEBUG
    const char* e = getenv("MVC2_LONDON_LOOK");     /* a test takes either look */
    if (e != NULL) {
        chosen = atoi(e) != 0;
    }
#endif
    look = chosen != 0;
    return look;
}

/* a wall or a floor of four corners: bottom left, bottom right, top left, top right; u from left to right, v upward */
static void wall_quad(int* obj, int grp, const float c[4][3], float u0, float u1, float v0, float v1, int flags) {
    static const uint16_t tri[6] = { 0, 1, 2, 2, 1, 3 };
    NL_PV v[4];
    int i;
    for (i = 0; i < 4; i++) {
        v[i].x = c[i][0], v[i].y = c[i][1], v[i].z = c[i][2];
        v[i].u = i & 1 ? u1 : u0, v[i].v = i >> 1 ? v1 : v0;
        v[i].argb = 0xffffffffu;
    }
    nlObjPutMesh(obj, grp, v, 4, tri, 2, NL_UV_CLAMP | flags, NULL);
}

/* unlit by the stage's light: its ambient alone */
static void quad(int* obj, int grp, const float c[4][3], float u0, float u1, float v0, float v1) {
    wall_quad(obj, grp, c, u0, u1, v0, v1, 0);
}

/* the fog's own colour on a white texel of the road: the sky meets every faded wall without a seam */
static void sky(int* obj) {
    static const float c[4][3] = { { -40000, -6000, -9800 }, { 40000, -6000, -9800 }, { -40000, 30000, -9800 }, { 40000, 30000, -9800 } };
    static const uint16_t tri[6] = { 0, 1, 2, 2, 1, 3 };
    NL_PV v[4];
    int i;
    for (i = 0; i < 4; i++) {
        v[i].x = c[i][0], v[i].y = c[i][1], v[i].z = c[i][2];
        v[i].u = 0.575f, v[i].v = 0.170f;
        v[i].argb = look ? 0xff0c1933u : 0xffc0cce6u;
    }
    nlObjPutMesh(obj, 5, v, 4, tri, 2, NL_UV_CLAMP | NL_MESH_VTXCOL, NULL);
}

/*
 * The road to every side, a little under the disc's own (which wins wherever it is). The disc's far stretch is one patch
 * of the road's texture, mirrored cell by cell of 350 by 737 units along the avenue's axes; this is the same lattice, so it
 * meets that stretch texel for texel.
 */
#define CELLS_I 31
static void ground(int* obj) {
    static const float ox = -1965.0f, oz = -5566.0f;
    static const float wx = 0.9397f * 350.0f, wz = -0.3420f * 350.0f, ax = 0.3420f * 737.0f, az = 0.9397f * 737.0f;
    NL_PV v[2 * (CELLS_I + 1)];
    uint16_t tri[CELLS_I * 6];
    int i, j;
    for (j = -4; j < 11; j++) {
        for (i = 0; i <= CELLS_I; i++) {
            const int ii = i - 15;
            int k;
            for (k = 0; k < 2; k++) {
                NL_PV* p = &v[2 * i + k];
                p->x = ox + wx * (float)ii + ax * (float)(j + k);
                p->y = -4.0f;
                p->z = oz + wz * (float)ii + az * (float)(j + k);
                p->u = ii & 1 ? 0.826f : 0.662f;
                p->v = (j + k) & 1 ? 0.514f : 0.994f;
                p->argb = 0xffffffffu;
            }
        }
        for (i = 0; i < CELLS_I; i++) {
            uint16_t a = (uint16_t)(2 * i), *t = &tri[6 * i];
            t[0] = a, t[1] = (uint16_t)(a + 2), t[2] = (uint16_t)(a + 1);
            t[3] = (uint16_t)(a + 1), t[4] = (uint16_t)(a + 2), t[5] = (uint16_t)(a + 3);
        }
        nlObjPutMesh(obj, 5, v, 2 * (CELLS_I + 1), tri, 2 * CELLS_I, NL_UV_CLAMP, NULL);
    }
}

/*
 * A front of the terrace's texture from (x0, z0) to (x1, z1), h high: its two window bays and three arches, never the
 * plaque (left of u 0.36). Every other one is turned over, so neighbours meet on the same column of stone.
 */
static void front(int* obj, float x0, float z0, float x1, float z1, float h, int turned) {
    const float c[4][3] = { { x0, -4, z0 }, { x1, -4, z1 }, { x0, h, z0 }, { x1, h, z1 } };
    quad(obj, 10, c, turned ? 0.997f : 0.372f, turned ? 0.372f : 0.997f, 0.002f, 0.994f);
}

/*
 * The highest the camera sees at depth z: its eye at the top of a super jump (900), looking level with its view shifted
 * up, sees 0.417 units higher for each unit away from it (it stands at z 812), and a margin over that.
 */
static float skyline(float z) {
    return 990.0f + 0.42f * (812.0f - z);
}

/*
 * Upper floors on a front, from y0 to past the skyline, each on its cornice: the terrace's two rows of windows (v 0.485
 * up, u as the front under them), or with flutes the corner building's fluted stone (group 1, the same texture, above v
 * 0.745: below it is the plaque's frame). No lettering in either. The cornice is the
 * terrace's, at the texture's own scale (1184 units to its width). lit: over the disc's buildings, which are.
 */
#define CORNICE 70.0f
static void storeys(int* obj, float x0, float z0, float x1, float z1, float y0, float u0, float u1, int flutes, int lit) {
    const int flags = lit ? NL_MESH_PLANAR : 0;
    const float top = skyline(z0 < z1 ? z0 : z1);
    const float rise = flutes ? 295.0f : 641.0f;
    float w = hypotf(x1 - x0, z1 - z0) / 1184.0f;
    float y;
    if (w > 0.54f) {
        w = 0.54f;
    }
    for (y = y0 - 2.0f; y < top; y += CORNICE + rise) {     /* 2 under: no pinholes at the joint */
        const float band[4][3] = { { x0, y, z0 }, { x1, y, z1 }, { x0, y + CORNICE, z0 }, { x1, y + CORNICE, z1 } };
        const float wall[4][3] = { { x0, y + CORNICE, z0 }, { x1, y + CORNICE, z1 }, { x0, y + CORNICE + rise, z0 },
                                   { x1, y + CORNICE + rise, z1 } };
        wall_quad(obj, 10, band, 0.45f, 0.45f + w, 0.425f, 0.455f, flags);
        wall_quad(obj, flutes ? 1 : 10, wall, u0, u1, flutes ? 0.745f : 0.485f, flutes ? 0.997f : 0.994f, flags);
    }
}

/* a front and its upper floors */
static void tall_front(int* obj, float x0, float z0, float x1, float z1, float h, int turned) {
    front(obj, x0, z0, x1, z1, h, turned);
    storeys(obj, x0, z0, x1, z1, h, turned ? 0.997f : 0.372f, turned ? 0.372f : 0.997f, 0, 0);
}

/* Four of the six fluted panels stop 155 units below the others. Align only their
   upper edge with the cornice, retaining the original UVs and normals at every join. */
static void corner_top(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    if (pos[1] > 1044.0f && pos[1] < 1200.0f) {
        pos[1] = 1200.0f;
    }
}

/*
 * What the disc's own buildings end in: the corner building's six faces, the terrace right of it (on its own columns),
 * and a wall just behind the avenue's right side, whose roofs are at several heights.
 */
static void disc_uppers(int* obj) {
    static const float corner[7][2] = {
        { -322, -1274 }, { -245, -1105 }, { -140, -979 }, { -5, -884 }, { 155, -841 }, { 319, -842 }, { 498, -892 },
    };
    int i;
    for (i = 0; i < 6; i++) {
        /* the disc's two halves of the fluted panel, in turn */
        const float x0 = corner[i][0], z0 = corner[i][1], x1 = corner[i + 1][0], z1 = corner[i + 1][1];
        const float u0 = i & 1 ? 0.143f : 0.006f, u1 = i & 1 ? 0.279f : 0.143f;     /* 0.006: clear of the dark edge */
        storeys(obj, x0, z0, x1, z1, 1200, u0, u1, 1, 1);
    }
    storeys(obj, 498, -860, 874, -997, 1245, 0.326f, 0.666f, 0, 1);
    storeys(obj, 874, -997, 1250, -1134, 1245, 0.666f, 0.998f, 0, 1);
    for (i = 0; i < 5; i++) {
        const float a = (float)i / 5.0f, b = (float)(i + 1) / 5.0f;
        storeys(obj, -1405 + 1095 * a, -4262 + 2993 * a, -1405 + 1095 * b, -4262 + 2993 * b, 1150,
                i & 1 ? 0.997f : 0.372f, i & 1 ? 0.372f : 0.997f, 0, 1);
    }
}

/* a flat stretch of the avenue's paving, its four corners in order: near left, near right, far left, far right */
static void paving(int* obj, const float c[4][3], int turned) {
    quad(obj, 16, c, turned ? 0.799f : 0.385f, turned ? 0.385f : 0.799f, 0.002f, 0.408f);
}

/*
 * Past the right end, on the line the disc's street already runs (20 degrees back): its pavement with the kerb, and three
 * fronts of its terrace. The pavement's own end is the slant from (957, -1059) to (1122, -606).
 */
static void right_street(int* obj) {
    static const float dx = 0.9397f, dz = -0.3420f;
    static const float h[3] = { 1245, 1140, 1330 };
    int i;
    {
        const float c[4][3] = { { 957, 20, -1059 }, { 1122, 20, -606 }, { 1250, 20, -1134 }, { 1122 + 500 * dx, 20, -606 + 500 * dz } };
        paving(obj, c, 0);
    }
    for (i = 0; i < 5; i++) {
        const float a = 500.0f * (float)i, b = a + 500.0f;
        const float c[4][3] = { { 1122 + a * dx, 20, -606 + a * dz }, { 1122 + b * dx, 20, -606 + b * dz },
                                { 1250 + a * dx, 20, -1134 + a * dz }, { 1250 + b * dx, 20, -1134 + b * dz } };
        const float kerb[4][3] = { { c[0][0], -4, c[0][2] }, { c[1][0], -4, c[1][2] }, { c[0][0], 20, c[0][2] }, { c[1][0], 20, c[1][2] } };
        if (i > 0) {
            paving(obj, c, i & 1);
        }
        quad(obj, 16, kerb, 0.381f, 0.381f, i & 1 ? 0.002f : 0.482f, i & 1 ? 0.482f : 0.002f);
    }
    for (i = 0; i < 3; i++) {
        const float a = 740.0f * (float)i, b = a + 740.0f;
        tall_front(obj, 1250 + a * dx, -1134 + a * dz, 1250 + b * dx, -1134 + b * dz, h[i], !(i & 1));
    }
}

/* a point by how far up the avenue (s) and how far to the bus's left (p) of where the bus's avenue lane begins */
static void avenue(float s, float p, float y, float out[3]) {
    out[0] = -1205.0f - 0.3420f * s - 0.9397f * p;
    out[1] = y;
    out[2] = -1083.0f - 0.9397f * s + 0.3420f * p;
}

/* tall: with upper floors (the near block; the far one stays under the open sky beside the museum) */
static void block_front(int* obj, float s0, float p0, float s1, float p1, float h, int turned, int tall) {
    float a[3], b[3];
    avenue(s0, p0, 0, a);
    avenue(s1, p1, 0, b);
    (tall ? tall_front : front)(obj, a[0], a[2], b[0], b[2], h, turned);
}

/*
 * The far side of the avenue: a block at the near corner and one past the cross street, each with its front to the
 * camera and its side to the road, and the first one's pavement. The bus turns into the cross street and goes on behind
 * the near block, which hides it from every eye before it is taken back to its start.
 */
static void left_street(int* obj) {
    static const float near_h[3] = { 1330, 1190, 1400 }, far_h[3] = { 1420, 1560, 1300 };
    int i;
    for (i = 0; i < 3; i++) {
        const float s = -150.0f + 550.0f * (float)i;
        block_front(obj, s, 450, s + 550, 450, near_h[i], i & 1, 1);
    }
    for (i = 0; i < 2; i++) {
        const float p = 450.0f + 620.0f * (float)i;
        block_front(obj, -150, p + 620, -150, p, near_h[(i + 2) % 3], !(i & 1), 1);
    }
    for (i = 0; i < 3; i++) {
        const float s = 3100.0f + 640.0f * (float)i;
        block_front(obj, s, 800, s + 640, 800, far_h[i], i & 1, 0);
    }
    for (i = 0; i < 3; i++) {
        const float p = 800.0f + 620.0f * (float)i;
        block_front(obj, 3100, p + 620, 3100, p, far_h[(i + 1) % 3], i & 1, 0);
    }
    for (i = 0; i < 4; i++) {
        const float s = -150.0f + 420.0f * (float)i;
        float c[4][3], kerb[4][3];
        avenue(s, 255, 20, c[0]);
        avenue(s + 420, 255, 20, c[1]);
        avenue(s, 450, 20, c[2]);
        avenue(s + 420, 450, 20, c[3]);
        paving(obj, (const float(*)[3])c, i & 1);
        avenue(s, 255, -4, kerb[0]);
        avenue(s + 420, 255, -4, kerb[1]);
        avenue(s, 255, 20, kerb[2]);
        avenue(s + 420, 255, 20, kerb[3]);
        quad(obj, 16, (const float(*)[3])kerb, 0.381f, 0.381f, i & 1 ? 0.002f : 0.482f, i & 1 ? 0.482f : 0.002f);
    }
}

/*
 * The museum's frieze and pediment reach x -4634, its columns only -3833: the column panel beside, turned over, carries
 * them to the end, and a sliver does the same at the right. Behind the right corner, where the far side left a slot of
 * sky down to the ground, two more fronts.
 */
static void museum(int* obj) {
    {
        const float c[4][3] = { { -4634, -10, -5379 }, { -3833, -10, -5671 }, { -4634, 1698, -5379 }, { -3833, 1698, -5671 } };
        quad(obj, 18, c, 0.001f, 0.194f, 0.004f, 0.422f);
    }
    {
        const float c[4][3] = { { -4634, 1698, -5379 }, { -3833, 1698, -5671 }, { -4634, 1950, -5379 }, { -3833, 1950, -5671 } };
        quad(obj, 18, c, 0.001f, 0.194f, 0.422f, 0.472f);
    }
    {
        const float c[4][3] = { { -1663, -10, -6461 }, { -1560, -10, -6498 }, { -1663, 1950, -6461 }, { -1560, 1950, -6498 } };
        quad(obj, 18, c, 0.390f, 0.362f, 0.004f, 0.472f);
    }
    front(obj, -1560, -6520, -860, -6775, 1760, 0);
    front(obj, -860, -6775, -160, -7030, 1500, 1);
}

/*
 * The van (groups 6 and 13), from the avenue to the right kerb. It lay along the avenue's line already, so a quarter turn
 * lays it along the kerb's, with the side it has a wheel on to the camera. The disc's van leans: that side's wheel ends at
 * y 19 and the other's at 1, one side up on a kerb. It is levelled across its width, both on the road at y -4, and stands
 * wholly on the road: its far side clear of the kerb, its near side clear of the bus (which reaches z -354).
 */
#define VAN_X 1397.0f
#define VAN_Z -515.0f
static void van_place(float pos[3]) {
    const float dx = pos[0] + 1012.0f, dz = pos[2] + 1835.0f;
    pos[1] -= 18.0f / 157.0f * (0.9397f * dx - 0.3420f * dz + 137.0f) + 5.0f;   /* by how far across the van */
    pos[0] = VAN_X - dz;
    pos[2] = VAN_Z + dx;
}

/* and the body's two wheel wells, backed with a tan patch of the texture that read as a hole to the street: a black one */
static void van_move(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)argb, (void)user;
    if (uv[0] > 0.955f && uv[1] > 0.43f && uv[1] < 0.47f) {
        uv[0] = 0.016f, uv[1] = 0.961f;
    }
    van_place(pos);
}

/* the front wheels, which the disc's van does not have: its rear ones once more, 362 units up its length */
static void front_wheel_move(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    pos[0] -= 0.3420f * 362.0f;
    pos[2] -= 0.9397f * 362.0f;
    van_place(pos);
}

/* the van's shadow, in the white car's shadow material: all of it on the road, past the near wheels to be seen */
static void van_shadow(int* obj) {
    static const float dx = 0.9397f * 320.0f, dz = -0.3420f * 320.0f, wx = 0.3420f * 163.0f, wz = 0.9397f * 163.0f;
    static const float x = VAN_X + 0.9397f * 15.0f - 0.3420f * 12.0f, z = VAN_Z - 0.3420f * 15.0f - 0.9397f * 12.0f;
    const float c[4][3] = { { x - dx + wx, 1, z - dz + wz }, { x + dx + wx, 1, z + dz + wz },
                            { x - dx - wx, 1, z - dz - wz }, { x + dx - wx, 1, z + dz - wz } };
    quad(obj, 15, c, 0.004f, 0.446f, 0.432f, 0.558f);
}

/* the backdrop's patch of painted sky, above the museum: left out, its blue was not the fog's */
static void sky_patch_off(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    if (pos[2] < -7000.0f) {
        pos[0] = 0.0f, pos[1] = -20000.0f, pos[2] = -7000.0f;
    }
}

/*
 * What stands free: the vertices of model (its place in the disc's file), group grp (-1: any), between lo and hi in x and
 * under top, move by what the spread gives their anchor. The ranges of one model and group don't overlap.
 */
typedef struct {
    short model, grp;
    float lo, hi, top, anchor;
} PROP;

#define ALL -1e9f, 1e9f, 1e9f
static const PROP props[] = {
    /* lamps and cafe tables, and the lamps' heads and glows */
    { 0, 17, -660, -600, 1e9f, -629 }, { 0, 17, 80, 265, 1e9f, 174 }, { 0, 17, 510, 550, 1e9f, 530 }, { 0, 17, 570, 750, 1e9f, 660 },
    { 2, 2, -660, -590, 1e9f, -629 }, { 2, 2, 480, 560, 1e9f, 530 }, { 2, 4, -660, -590, 1e9f, -629 }, { 2, 4, 480, 560, 1e9f, 530 },
    /* the boards on the pavement */
    { 0, 4, -400, -300, 160, -350 }, { 0, 10, -180, -70, 140, -125 }, { 0, 10, 30, 125, 140, 77 },
    /* people and trees */
    { 3, -1, ALL, 713 }, { 4, -1, ALL, 630 }, { 9, -1, ALL, 298 }, { 10, -1, ALL, -301 },
    { 17, -1, ALL, -366 }, { 18, -1, ALL, -366 }, { 20, -1, ALL, -157 }, { 21, -1, ALL, -157 }, { 23, -1, ALL, -24 }, { 24, -1, ALL, -24 },
    /* the umbrellas, each over its table (the arches that take their place at night belong to the entrance: not moved) */
    { 5, -1, ALL, -392 }, { 6, -1, ALL, 175 }, { 7, -1, ALL, -648 }, { 8, -1, ALL, 661 },
    /* chairs with who stands by them */
    { 28, 1, -460, -290, 1e9f, -356 }, { 28, 1, -10, 130, 1e9f, 62 }, { 28, 1, 450, 590, 1e9f, 520 },
    { 29, 1, -460, -290, 1e9f, -356 }, { 29, 1, -10, 130, 1e9f, 62 }, { 29, 1, 450, 590, 1e9f, 520 },
};
#define NPROPS (int)(sizeof props / sizeof props[0])

static float spread(float x) {
    return stage_layout_x(x, SPAN_X, SPREAD_X) - x;
}

/* user: the model in the high bits, the group in the low eight */
static void prop_move(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    const int model = (int)((uintptr_t)user >> 8), grp = (int)((uintptr_t)user & 0xff);
    int k;
    (void)i, (void)uv, (void)argb;
    for (k = 0; k < NPROPS; k++) {
        const PROP* p = &props[k];
        if (p->model == model && (p->grp < 0 || p->grp == grp) && pos[0] >= p->lo && pos[0] <= p->hi && pos[1] <= p->top) {
            pos[0] += spread(p->anchor);
            return;
        }
    }
}

/* the corner's cone stood in the bus's lane, which that game's bus drove through: beside the van now */
static void cone_move(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    pos[0] += 1489.0f;
    pos[2] -= 354.0f;
}

/* a disc stage's model by its place in its file, -1 if none */
static int model_index(const void* obj) {
    const uint32_t* file = (const uint32_t*)host_stage_models();
    int k, n = host_stage_model_count();
    for (k = 0; file != NULL && k < n; k++) {
        if ((uintptr_t)obj == file[4 + k]) {
            return k;
        }
    }
    return -1;
}

static int group_count(const int* obj) {
    const uint8_t* p = (const uint8_t*)obj + 24;
    int n = 0;
    while (*(const uint32_t*)p != 0) {
        p += 80 + *(const uint32_t*)(p + 76);
        n++;
    }
    return n;
}

static void london_before(int stage, int list, int ord, int* obj) {
    static const int white_car[] = { 3, 11, 12, 14, 15 };
    int model, grp, n, k;
    (void)ord;
    if (stage != LONDON) {
        return;
    }
    model = list < 0 ? 0 : model_index(obj);
    if (model == 0) {
        for (k = 0; k < (int)(sizeof white_car / sizeof white_car[0]); k++) {
            nlObjHideGroup(obj, white_car[k]);
        }
        nlObjReplaceGroup(obj, 1, corner_top, NULL);
        nlObjReplaceGroup(obj, 6, van_move, NULL);
        nlObjReplaceGroup(obj, 13, van_move, NULL);
        nlObjReplaceGroup(obj, 18, sky_patch_off, NULL);
    }
    for (grp = 0, n = model < 0 ? 0 : group_count(obj); grp < n; grp++) {
        if ((model == 28 || model == 29) && grp == 0) {
            nlObjReplaceGroup(obj, grp, cone_move, NULL);
            continue;
        }
        for (k = 0; k < NPROPS; k++) {
            if (props[k].model == model && (props[k].grp < 0 || props[k].grp == grp)) {
                nlObjReplaceGroup(obj, grp, prop_move, (void*)(uintptr_t)((model << 8) | grp));
                break;
            }
        }
    }
}

static void london_draw(int stage, int list, int ord, int* obj) {
    if (stage != LONDON || list != -1 || ord != 0) {
        return;
    }
    sky(obj);
    ground(obj);
    museum(obj);
    left_street(obj);
    right_street(obj);
    disc_uppers(obj);
    van_shadow(obj);
    nlObjPutGroupFn(obj, 13, NULL, front_wheel_move, NULL);
}

const STAGE_FILL fill_london = { NULL, 0, NULL, 0, london_before, london_draw };
