#include "stage_fill_cvs2.h"
#include <math.h>

#define BARENTSBURG 37

/* Move the entire dock with the arriving ship, keeping the ramps attached. */
static void dock(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    pos[2] += STAGE_BAR_DOCK_Z;
}

/* The frozen ridge on the horizon (104) and its reflection (105) end where the wide view sees it. Both go to the right,
   far enough for their right ends to stay out of the picture. */
static void ridge(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    pos[0] += 1850.0f;
}

/* The big iceberg (groups 11 to 13 and 19) was made to fill a narrower picture, seen from a little higher than its top:
   from the dock's place its summit and its left cut both show. The ice itself is left as it is (the polar bears stand on
   its ledge and a flag line is tied to it). More of it is drawn, at its own size and with its own textures.
   The left cut itself is bent back into the ice behind, well left of the ledge, and the foot's level summit is broken.
   Behind it go the two tall slabs turned over above themselves, the rocky foot again to the left at other sizes and
   depths, and a wall of ice. (The foot is not turned over: beside its own mirror image it reads as one odd shape.) */
#define BERG_TURN 1020.0f            /* the height the slabs are turned over */
#define BERG_LEAN 0.2f              /* their lean, x per unit of height */
#define BERG_END (-700.0f)          /* left of this the end turns away */
static void bend_end(float pos[3]) {
    float d = BERG_END - pos[0];
    if (d > 0.0f) {
        pos[2] -= 3.0f * d;
        pos[1] *= 1.0f - d / 420.0f;
    }
    if (pos[0] < -505.0f && pos[1] > 735.0f && pos[1] < 800.0f) {     /* the foot's level summit, no slab's vertex */
        pos[1] += 120.0f * sinf(0.047f * pos[0]) + 70.0f * sinf(0.113f * pos[0]);
    }
}

static void berg_end(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    bend_end(pos);
    dock(i, pos, uv, argb, user);
}

static void berg_cap(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)user;
    bend_end(pos);
    /* Groups 12 and 13 share a sloping rim at y 970..1070. Keep that row
       fixed on both halves, so the upper faces cannot cross the originals. */
    if (pos[1] < 900.0f) {
        pos[1] = 2.0f * BERG_TURN - pos[1];
        pos[0] += 2.0f * BERG_LEAN * (pos[1] - BERG_TURN);
    }
    dock(i, pos, uv, argb, NULL);
}

/* the foot again: x = at + size * x, scaled about the ground, set back */
typedef struct {
    float at, size, back;
    float peak_x, peak_y;
} FOOT;
static void foot_pos(float pos[3], const FOOT* f) {
    bend_end(pos);
    pos[0] = f->at + f->size * pos[0];
    pos[1] *= f->size;
    pos[2] = -560.0f + (pos[2] + 560.0f) * f->size - f->back + STAGE_BAR_DOCK_Z;
}

static void berg_foot(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb;
    foot_pos(pos, user);
}

/* The original upper edge of group 11 is buried in the taller slabs. Out on the
   left its last three faces are exposed. Fold their texture over a short ridge,
   sharing the edge's transform so it stays attached as the camera rises. */
static void berg_peak(int* obj, const FOOT* f) {
    float p[][3] = {
        { -682.440f, 767.469f, -588.710f }, { -642.706f, 767.469f, -666.471f },
        { -509.165f, 758.199f, -597.483f }, { -547.697f, 748.929f, -920.083f },
        { f->peak_x, f->peak_y, -705.0f },
    };
    NL_PV v[] = {
        { 0, 0, 0, 0.4004f, 0.9980f, 0xff9fffffu }, { 0, 0, 0, 0.4766f, 0.9961f, 0xff80ffffu },
        { 0, 0, 0, 0.5729f, 0.9974f, 0xff80ffffu }, { 0, 0, 0, 0.8411f, 0.9961f, 0xff4f84e1u },
        { 0, 0, 0, 0.5420f, 0.8050f, 0xffedffffu },
    };
    static const uint16_t tri[] = { 0, 1, 4, 1, 2, 4, 2, 3, 4 };
    for (int i = 0; i < 5; i++) {
        foot_pos(p[i], f);
        v[i].x = p[i][0];
        v[i].y = p[i][1];
        v[i].z = p[i][2];
    }
    nlObjPutMesh(obj, 11, v, 5, tri, 3, NL_UV_CLAMP | NL_MESH_VTXCOL, NULL);
}

/* The wall: ribs and hollows from the left of every view to behind the iceberg, with a broken crest. It is textured with
   the ice face of group 12, turned over at each step so that it has no seam. */
#define WALL_NX 9
#define WALL_NY 5
static void berg_wall(int* obj) {
    static const float x[WALL_NX] = { -3120, -2790, -2520, -2160, -1890, -1530, -1270, -930, -660 };
    static const float rib[WALL_NX] = { -1760, -1960, -1720, -1940, -1780, -1990, -1740, -1930, -1800 };
    static const float crest[WALL_NX] = { 1640, 1880, 1590, 1960, 1700, 1850, 1560, 1770, 1520 };
    static const float u[3] = { 0.29f, 0.64f, 0.99f }, v[3] = { 0.03f, 0.49f, 0.95f };
    static const float level[WALL_NY] = { -2.0f, 0.25f, 0.50f, 0.76f, 1.0f };      /* of the crest's height */
    NL_PV m[WALL_NX * WALL_NY];
    uint16_t tri[(WALL_NX - 1) * (WALL_NY - 1) * 6];
    int j, k, t = 0;
    for (j = 0; j < WALL_NY; j++) {
        for (k = 0; k < WALL_NX; k++) {
            int a = j * WALL_NX + k, b = a + WALL_NX;
            float y = j ? level[j] * crest[k] : level[j];
            float step = j & 1 ? (k & 1 ? 45.0f : -60.0f) : 0.0f;      /* the ribs are not ruled */
            uint32_t col = k & 1 ? (j & 1 ? 0xff6f9fe0u : 0xff86b4ecu) : (j & 1 ? 0xffe4f4ffu : 0xffffffffu);
            m[a] = (NL_PV){ x[k] + 0.16f * y + step, y, rib[k] + STAGE_BAR_DOCK_Z + step,
                            u[k % 4 == 3 ? 1 : k % 4], v[j % 4 == 3 ? 1 : j % 4], col };
            if (j + 1 < WALL_NY && k + 1 < WALL_NX) {
                tri[t++] = a, tri[t++] = b, tri[t++] = a + 1;
                tri[t++] = a + 1, tri[t++] = b, tri[t++] = b + 1;
            }
        }
    }
    nlObjPutMesh(obj, 12, m, WALL_NX * WALL_NY, tri, t / 3, NL_UV_CLAMP | NL_MESH_VTXCOL, NULL);
}

/* The polar bears of model 106 (the card left of x -300; the other one is the seal, which stays on its rock) stand a
   little higher and nearer on the ledge: seen from this height the ledge covers them to the shoulders. */
static void bears(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    if (pos[0] < -300.0f) {
        pos[1] += 20.0f;
        pos[2] += 100.0f;
    }
}

/* The far hull (model 1's groups 3 to 6) stops at the ice's height and would hang over the water: its foot goes under. */
static void keel(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    if (pos[1] < 1.0f) {
        pos[1] = -36.0f;
    }
}

/* Barentsburg's ground (model 0): groups 0-10 the ice in front, 1 the long ice path (x -532..159), 16 the sky (x -3300..5675,
   y -231..4609), 17 the sea (x -500..3000, z -7300..-2325). Past the path's left and right there is nothing but the sky,
   and below the horizon nothing at all. */

/* the sky, its lower edge taken down below any view and its upper edge up above any */
static void sky_low(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    if (pos[1] < 0.0f) {
        pos[1] = -3000.0f;
    } else if (pos[1] > 4000.0f) {
        pos[1] = 6500.0f;
    }
    if (pos[0] > 4000.0f) {     /* its slanted right end made upright, to be turned over it */
        pos[0] = 5588.0f;
    }
}

/* and the same turned over its ends */
static void sky_side(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    sky_low(i, pos, uv, argb, NULL);
    pos[0] = 2.0f * *(const float*)user - pos[0];
}

/* the sea all round, from in front of the ice to the far sky */
static void sea(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    pos[0] = (pos[0] - 1250.0f) * 5.0f;
    pos[1] -= 6.0f;
    pos[2] = -14500.0f + (pos[2] + 7300.0f) * (14500.0f - 300.0f) / (7300.0f - 2325.0f);
}

/* The water the ship comes in on. Where the ice ends, by depth (world z): a broken line well to the left of the hull's
   waterline where the ship lies, which only narrows as it lies farther off, so its way in leaves room beside the ice. It
   runs aslant across the picture: a line that runs toward the eye would show as an upright cut. */
#define WATER_Y (-22.0f)
static const float shore[][2] = {
    { -7500.0f, 120.0f }, { -5900.0f, 190.0f }, { -5100.0f, 170.0f }, { -4300.0f, 290.0f }, { -3800.0f, 270.0f },
    { -3300.0f, 405.0f }, { -2850.0f, 420.0f }, { -2500.0f, 505.0f }, { -2200.0f, 480.0f }, { -1850.0f, 580.0f },
    { -1600.0f, 610.0f }, { -1300.0f, 605.0f }, { -1000.0f, 660.0f }, { -840.0f, 635.0f },  { -660.0f, 662.0f },
    { -480.0f, 648.0f },  { -350.0f, 658.0f },  { -240.0f, 625.0f },
};
#define NSHORE ((int)(sizeof shore / sizeof shore[0]))

static float shore_x(float z) {
    int j;
    if (z <= shore[0][0]) {
        return shore[0][1];
    }
    for (j = 1; j < NSHORE; j++) {
        if (z <= shore[j][0]) {
            return shore[j - 1][1] + (shore[j][1] - shore[j - 1][1]) * (z - shore[j - 1][0]) / (shore[j][0] - shore[j - 1][0]);
        }
    }
    return shore[NSHORE - 1][1];
}

/* The pieces of the ice path (models 15 to 24, at the dock's depth) end at the shore too, a little inside it: their long
   straight ends must not cross the broken edge. */
static void path_trim(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    float x = shore_x(pos[2] + STAGE_BAR_DOCK_Z) - 130.0f;
    (void)i, (void)uv, (void)argb, (void)user;
    if (pos[0] > x) {
        pos[0] = x;
    }
}

/* a grid of n rows of NX quads: row(j) gives its depth, its two ends and its colour. uv: a tile of the group's texture,
   turned over at each step so that it has no seam */
#define NX 8
static void sheet(int* obj, int grp, int n, const float (*row)[3], const uint32_t* col, float y, const float tile[4]) {
    NL_PV v[(NX + 1) * (NSHORE + 2)];
    uint16_t tri[NX * (NSHORE + 1) * 6];
    int j, k, t = 0;
    for (j = 0; j < n; j++) {
        for (k = 0; k <= NX; k++) {
            int a = j * (NX + 1) + k, b = a + NX + 1;
            v[a] = (NL_PV){ row[j][1] + (row[j][2] - row[j][1]) * (float)k / NX, y, row[j][0],
                            tile[k & 1], tile[2 + (j & 1)], col[j] };
            if (j + 1 < n && k < NX) {
                tri[t++] = a, tri[t++] = b, tri[t++] = a + 1;
                tri[t++] = a + 1, tri[t++] = b, tri[t++] = b + 1;
            }
        }
    }
    nlObjPutMesh(obj, grp, v, n * (NX + 1), tri, t / 3, NL_UV_CLAMP | NL_MESH_VTXCOL, NULL);
}

/* Barentsburg's ground for this view: the ice under the fighters and left of the shore, the water right of it, and the
   broken edges between them. The model's own floes lie on both. */
static const float ice_tile[4] = { 0.002f, 0.998f, 0.502f, 0.998f };    /* group 10's */
/* the water in the sea's texture, with the header of the ice path (group 1, the same texture) */
static const float sea_tile[4] = { 0.502f, 0.998f, 0.504f, 0.744f };

#define NFRONT 25
_Static_assert(NSHORE <= NFRONT, "broken()'s strip holds the shore too");

/* the broken side of the ice along the n points of x, z */
static void broken(int* obj, const float (*p)[2], int n) {
    NL_PV v[2 * NFRONT];
    int j;
    for (j = 0; j < n; j++) {
        float u = j & 1 ? 0.996f : 0.004f;
        v[2 * j] = (NL_PV){ p[j][0], -1.0f, p[j][1], u, 0.998f, 0xfff4fcffu };
        v[2 * j + 1] = (NL_PV){ p[j][0] + 4.0f, WATER_Y - 8.0f, p[j][1] - 4.0f, u, 0.878f, 0xff6aa6d8u };
    }
    nlObjPutMesh(obj, 10, v, 2 * n, NULL, 0, NL_UV_CLAMP | NL_MESH_VTXCOL, NULL);
}

static void ground(int* obj) {
    /* how far back the ice reaches behind the fighters, from the shore's near end to the right, broken and not ruled. It
       stops well short of the hull's cut at the ice's height (z -566): from this low a view, water only shows before the
       bow's foot where the ice ends nearer than z -320 */
    static const float front_z[NFRONT] = { -240, -200, -130, -270, -110, -220, -160, -290, -100, -250, -140, -230, -120,
                                           -280, -170, -260, -110, -270, -130, -240, -120, -290, -180, -270, -150 };
    float ice[NSHORE + 2][3], water[NSHORE + 2][3], front[NFRONT][2], side[NSHORE][2];
    uint32_t ice_col[NSHORE + 2], water_col[NSHORE + 2];
    NL_PV v[2 * NFRONT + 2];
    int j;
    for (j = 0; j < NFRONT; j++) {
        front[j][0] = shore[NSHORE - 1][1] + 95.0f * j;
        front[j][1] = front_z[j];
    }
    for (j = 0; j < NSHORE; j++) {
        float z = shore[NSHORE - 1 - j][0], x = shore[NSHORE - 1 - j][1];
        float far_off = (float)j / (NSHORE - 1);
        ice[j][0] = z, ice[j][1] = -2800.0f, ice[j][2] = x;
        ice_col[j] = far_off > 0.6f ? 0xff9fc4f0u : 0xffe9f6ffu;
        water[j][0] = z, water[j][1] = x, water[j][2] = 9000.0f;
        water_col[j] = far_off > 0.6f ? 0xff5f9fd8u : j & 1 ? 0xff2a74b4u : 0xff3684c4u;
        side[j][0] = x, side[j][1] = z;
    }
    water[NSHORE][0] = -14500.0f, water[NSHORE][1] = shore[0][1], water[NSHORE][2] = 9000.0f;
    water_col[NSHORE] = 0xff8fc4ecu;
    /* the water first: it runs under the front ice's broken edge, which is drawn over it */
    sheet(obj, 1, NSHORE + 1, water, water_col, WATER_Y, sea_tile);
    /* the front of the ice: the whole width, its back edge the broken line */
    v[0] = (NL_PV){ -2800.0f, -1.0f, 300.0f, ice_tile[0], ice_tile[2], 0xffe9f6ffu };
    v[1] = (NL_PV){ -2800.0f, -1.0f, front_z[0], ice_tile[0], ice_tile[3], 0xffe9f6ffu };
    for (j = 0; j < NFRONT; j++) {
        float u = ice_tile[~j & 1];
        v[2 * j + 2] = (NL_PV){ front[j][0], -1.0f, 300.0f, u, ice_tile[2], 0xffe9f6ffu };
        v[2 * j + 3] = (NL_PV){ front[j][0], -1.0f, front_z[j], u, ice_tile[3], 0xffe9f6ffu };
    }
    nlObjPutMesh(obj, 10, v, 2 * NFRONT + 2, NULL, 0, NL_UV_CLAMP | NL_MESH_VTXCOL, NULL);
    sheet(obj, 10, NSHORE, ice, ice_col, -1.0f, ice_tile);
    broken(obj, side, NSHORE);
    broken(obj, front, NFRONT);
}

static void barentsburg(int* obj) {
    static const float sky_l = -3300.0f, sky_r = 5588.0f;   /* the sky's ends */
    static const FOOT base = { 0.0f, 1.0f, 0.0f, -697.0f, 1100.0f };
    static const FOOT foot[3] = {
        { -300.0f, 1.3f, 110.0f, -590.0f, 1025.0f },  /* its right end behind the iceberg's left cut */
        { -1330.0f, 0.75f, 40.0f, -656.0f, 1140.0f },
        { -1750.0f, 1.15f, 330.0f, -558.0f, 980.0f },
    };
    int k;
    nlObjPutGroupFn(obj, 17, NULL, sea, NULL);
    nlObjPutGroupFn(obj, 16, NULL, sky_side, (void*)&sky_l);
    nlObjPutGroupFn(obj, 16, NULL, sky_side, (void*)&sky_r);
    berg_wall(obj);
    berg_peak(obj, &base);
    for (k = 0; k < 3; k++) {
        nlObjPutGroupFn(obj, 11, NULL, berg_foot, (void*)&foot[k]);
        berg_peak(obj, &foot[k]);
    }
    nlObjPutGroupFn(obj, 12, NULL, berg_cap, NULL);
    nlObjPutGroupFn(obj, 13, NULL, berg_cap, NULL);
    ground(obj);
}

/* A flat stroke from a to b, 2 * w wide, in the stage's ice darkened: ropes, the crane's cable and the flag lines'
   fastenings. It is turned toward +z, where the camera always is, so it keeps its width from every view. */
static void stroke(int* obj, const float a[3], const float b[3], float w, uint32_t dark, uint32_t lit) {
    float dx = b[0] - a[0], dy = b[1] - a[1], len = sqrtf(dx * dx + dy * dy);
    float nx = len > 0.0f ? -dy / len * w : w, ny = len > 0.0f ? dx / len * w : 0.0f;
    NL_PV v[4] = {
        { a[0] - nx, a[1] - ny, a[2], 0.10f, 0.60f, dark }, { b[0] - nx, b[1] - ny, b[2], 0.10f, 0.90f, dark },
        { a[0] + nx, a[1] + ny, a[2], 0.12f, 0.60f, lit },  { b[0] + nx, b[1] + ny, b[2], 0.12f, 0.90f, lit },
    };
    nlObjPutMesh(obj, 10, v, 4, NULL, 0, NL_UV_CLAMP | NL_MESH_VTXCOL, NULL);
}

/* an eight-sided iron disc of radius r facing +z */
static void disc(int* obj, const float c[3], float r, uint32_t rim, uint32_t face) {
    static const float ring[8][2] = { { 1.0f, 0.0f },  { 0.707f, 0.707f },   { 0.0f, 1.0f },  { -0.707f, 0.707f },
                                      { -1.0f, 0.0f }, { -0.707f, -0.707f }, { 0.0f, -1.0f }, { 0.707f, -0.707f } };
    static const uint16_t tri[24] = { 0, 1, 2, 0, 2, 3, 0, 3, 4, 0, 4, 5, 0, 5, 6, 0, 6, 7, 0, 7, 8, 0, 8, 1 };
    NL_PV v[9] = { { c[0], c[1], c[2], 0.11f, 0.75f, face } };
    for (int i = 0; i < 8; i++) {
        v[i + 1] = (NL_PV){ c[0] + r * ring[i][0], c[1] + r * ring[i][1], c[2], 0.11f, 0.75f, rim };
    }
    nlObjPutMesh(obj, 10, v, 9, tri, 8, NL_UV_CLAMP | NL_MESH_VTXCOL, NULL);
}

/* The camera crew's cage (model 109) hangs from a crane that is out of the picture. Its four ropes meet at APEX, beside
   the model's origin: the cable ends in a shackle there. All of it is drawn in the cage's own space, so it comes down and
   rocks with it (its turn is on x, a couple of degrees, which leaves the cable upright in the picture). */
static void cable(int* obj) {
    static const float apex[3] = { 10.5f, 1.0f, -5.5f }, top[3] = { 10.5f, 2600.0f, -5.5f };
    static const float knot[3] = { 10.5f, 1.0f, -0.5f };
    stroke(obj, apex, top, 2.5f, 0xff1c2430u, 0xff3a4454u);
    disc(obj, knot, 8.0f, 0xff1c2430u, 0xff4a5464u);
}

/* The two lines of flags (models 79 and 94, as they are once strung) each get an iron staple where they are made fast to
   the ice. The places are in the world, on the ice's own triangles (this file's and model 0's groups 11 to 19), a few
   units proud of them. Both begin just inside the ice, so their staples are where they come out of it.
   The top line's far end passes over the bow: a spar stands on the deck there (model 7, its top at y 628) to take it. */
typedef struct {
    int model;
    float at[3];        /* the line's place (kind 11's, src/stg_barentsburg.c): its first end */
    float ice[3];       /* the staple */
} TIE;

static void line_ties(int* obj, const int* model) {
    static const TIE tie[2] = {
        { 79, { -345.99f, 585.15f, -2445.8f }, { -332.9f, 581.2f, -2435.0f } },
        { 94, { -514.49f, 489.13f, -1964.7f }, { -501.6f, 489.2f, -1956.0f } },
    };
    static const float deck[3] = { 760.0f, 615.0f, -1540.0f }, masthead[3] = { 853.0f, 857.0f, -1539.0f };
    static const float end[3] = { 1366.0f, 360.0f, 427.3f };      /* model 94's far end, from its place */
    for (int i = 0; i < 2; i++) {
        const TIE* t = &tie[i];
        float to[3];
        if (!cvs2_is_model(model, t->model)) {
            continue;
        }
        for (int k = 0; k < 3; k++) {
            to[k] = t->ice[k] - t->at[k];
        }
        disc(obj, to, 17.0f, 0xff1c2430u, 0xff3a4454u);
        to[2] += 0.5f;
        disc(obj, to, 7.0f, 0xff8090a8u, 0xffc8d8ecu);
        if (t->model == 94) {
            float foot[3], head[3];
            for (int k = 0; k < 3; k++) {
                foot[k] = deck[k] - t->at[k];
                head[k] = masthead[k] - t->at[k];
            }
            stroke(obj, foot, head, 9.0f, 0xff28303cu, 0xff8894a8u);
            disc(obj, head, 13.0f, 0xff1c2430u, 0xff8894a8u);
            disc(obj, end, 6.0f, 0xff6a3440u, 0xffc07078u);
        }
    }
}

static void barentsburg_before(int stage, int list, int ord, int* obj) {
    if (stage != BARENTSBURG) {
        return;
    }
    if (list >= 0 && (cvs2_is_model(obj, 104) || cvs2_is_model(obj, 105))) {
        nlObjReplaceGroup(obj, 0, ridge, NULL);
    }
    if (list >= 0 && cvs2_is_model(obj, 106)) {
        nlObjReplaceGroup(obj, 0, bears, NULL);
    }
    for (int g = 3; list >= 0 && g <= 6 && cvs2_is_model(obj, 1); g++) {
        nlObjReplaceGroup(obj, g, keel, NULL);
    }
    for (int k = 15; list >= 0 && k <= 24; k++) {
        if (cvs2_is_model(obj, k)) {
            nlObjReplaceGroup(obj, 0, path_trim, NULL);
            nlObjReplaceGroup(obj, 1, path_trim, NULL);    /* only the last piece has a second group */
        }
    }
    if (list == -1 && ord == 0) {
        for (int g = 0; g <= 20; g++) {
            if (g <= 10 || g == 14 || g == 15 || g == 18 || g == 20) {
                nlObjReplaceGroup(obj, g, dock, NULL);
            }
        }
        nlObjReplaceGroup(obj, 16, sky_low, NULL);
        nlObjReplaceGroup(obj, 11, berg_end, NULL);
        nlObjReplaceGroup(obj, 12, berg_end, NULL);
        nlObjReplaceGroup(obj, 13, dock, NULL);
        nlObjReplaceGroup(obj, 19, dock, NULL);
    }
}

static void barentsburg_draw(int stage, int list, int ord, int* obj) {
    if (stage != BARENTSBURG) {
        return;
    }
    if (list == -1 && ord == 0) {
        barentsburg(obj);
    } else if (list >= 0) {
        const uint32_t* file = (const uint32_t*)host_stage_models();
        int* ice = (int*)(uintptr_t)file[4];     /* model 0, whose group 10 the ropes are made of */
        if (cvs2_is_model(obj, 109)) {
            cable(ice);
        } else {
            line_ties(ice, obj);
        }
    }
}

const STAGE_FILL fill_barentsburg = { NULL, 0, NULL, 0, barentsburg_before, barentsburg_draw };
