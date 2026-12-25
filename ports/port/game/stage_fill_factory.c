/*
 * stage_fill_factory.c  The factory (stage 2) in 16:9: what is drawn past the old 640 edges (stage_fill.h)
 *
 * No rows and no gates: the stage's own groups are widened at their ends (nlObjReplaceGroup, the vertices of the
 * outermost columns moved outward with their uv kept), the rail's missing posts are added (nlObjPutMesh), and the
 * backdrop's dark frame is stretched, so that everything is there at any camera position.
 */

#include "stage_fill.h"

/* the stage's own model: the groups used here (modeldump.py 2) */
#define G_FLOOR 2       /* the floor, x -1696..1696 */
#define G_STRUCT 7      /* the big olive structure at the left, x -1466..-1022 */
#define G_RAIL 10       /* the rail and its posts, x -1410..1410 */
#define G_PICTURE 9     /* the ship and sea picture, x -1636..6812 (far away at z -12903) */
#define G_FRAME 33      /* the dark frame round the picture */
#define G_BLEND 36      /* a translucent group (alpha blended, the texture's alpha ignored): the material of the picture's fade */

/* the floor: its outermost columns go out */
static void floor_fn(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    if (pos[0] < -1600.0f) {
        pos[0] = -3200.0f;
    } else if (pos[0] > 1600.0f) {
        pos[0] = 3200.0f;
    }
}

/* the rail: its bars go out at both ends */
static void rail_fn(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    if (pos[0] < -1400.0f) {
        pos[0] = -3200.0f;
    } else if (pos[0] > 1400.0f) {
        pos[0] = 3200.0f;
    }
}

/* the picture's frame: the left stretched (it is dark), the right kept the colour of the picture's edge (uv u .78) */
static void frame_fn(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)argb, (void)user;
    if (pos[0] < -1600.0f) {
        pos[0] = -1619.6f + (pos[0] + 1619.6f) * 4.0f;
    } else if (pos[0] > 6700.0f) {
        pos[0] = 6788.0f + (pos[0] - 6788.0f) * 3.0f;
        uv[0] = 0.78f;
    }
}

static void before(int stage, int list, int ord, int* obj) {
    (void)ord;
    if (stage != 2 || list != -1) {
        return;
    }
    nlObjReplaceGroup(obj, G_FLOOR, floor_fn, NULL);
    nlObjReplaceGroup(obj, G_RAIL, rail_fn, NULL);
    nlObjReplaceGroup(obj, G_FRAME, frame_fn, NULL);
}


/* The picture's right end: its texture ends in the middle of the hull's cylinder, a straight cut. Over the last stretch
   (x 5900..6812 of the picture, and the dark teal colour that goes on past it) a mesh a little in front of the picture
   blends into that colour: alpha 0 -> 1 along x, one colour a row (the picture's own edge column, the hull's rows left out).
   The material is group 36's, at a flat spot of its texture (a uniform 230 grey, uv .27 .5): vertex colour = colour / 0.9. */
#define FADE_COLS 5
#define FADE_ROWS 12
static void fade_draw(int* obj) {
    static const float xs[FADE_COLS] = { 5900.0f, 6300.0f, 6650.0f, 6812.0f, 7400.0f };
    static const float as[FADE_COLS] = { 0.0f, 0.45f, 0.9f, 1.0f, 1.0f };
    static const float ys[FADE_ROWS] = { -1200.0f, -800.0f, -400.0f, 0.0f, 400.0f, 800.0f, 1200.0f, 1600.0f, 2000.0f, 2400.0f, 2800.0f, 3200.0f };
    static const uint8_t cs[FADE_ROWS][3] = {
        { 0, 0, 0 }, { 16, 20, 16 }, { 16, 20, 16 }, { 16, 24, 24 }, { 16, 28, 32 }, { 16, 28, 32 },
        { 16, 28, 32 }, { 16, 28, 32 }, { 16, 28, 32 }, { 16, 28, 32 }, { 16, 28, 32 }, { 16, 28, 32 },
    };
    NL_PV v[FADE_COLS * FADE_ROWS];
    uint16_t tri[(FADE_COLS - 1) * (FADE_ROWS - 1) * 6];
    int c, r, n = 0;
    for (r = 0; r < FADE_ROWS; r++) {
        for (c = 0; c < FADE_COLS; c++) {
            NL_PV* q = v + r * FADE_COLS + c;
            uint32_t a = (uint32_t)(as[c] * 255.0f + 0.5f), cr = (uint32_t)(cs[r][0] / 0.9f + 0.5f), cg = (uint32_t)(cs[r][1] / 0.9f + 0.5f),
                     cb = (uint32_t)(cs[r][2] / 0.9f + 0.5f);
            *q = (NL_PV){ xs[c], ys[r], -12850.0f, 0.27f, 0.5f, a << 24 | cr << 16 | cg << 8 | cb };
        }
    }
    for (r = 0; r + 1 < FADE_ROWS; r++) {
        for (c = 0; c + 1 < FADE_COLS; c++) {
            uint16_t i0 = (uint16_t)(r * FADE_COLS + c), i1 = (uint16_t)(i0 + 1), i2 = (uint16_t)(i0 + FADE_COLS), i3 = (uint16_t)(i2 + 1);
            tri[n++] = i0, tri[n++] = i1, tri[n++] = i2, tri[n++] = i2, tri[n++] = i1, tri[n++] = i3;
        }
    }
    nlObjPutMesh(obj, G_BLEND, v, FADE_COLS * FADE_ROWS, tri, n / 3, NL_UV_CLAMP | NL_MESH_VTXCOL, NULL);
}

/* the rail's posts past its last one (every 150 units, at z -225, as the real ones; the colour of the dark red end) */
static void same_fn(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)pos, (void)uv, (void)argb, (void)user;
}

/* the structure's far end: the group turned over its own left edge, as the real one meets it there */
static const float struct_mirror[16] = { -1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, -2932.0f, 0, 0, 1 };

#define NPOSTS 9
static void draw(int stage, int list, int ord, int* obj) {
    NL_PV v[NPOSTS * 4];
    uint16_t tri[NPOSTS * 6];
    int p;
    (void)ord;
    if (stage != 2 || list != -1) {
        return;
    }
    for (p = 0; p < NPOSTS; p++) {
        float x = -1402.0f - 150.0f * (float)p;
        NL_PV* q = v + p * 4;
        q[0] = (NL_PV){ x, -2.0f, -225.0f, 0.501f, 0.938f, 0xff773322u };
        q[1] = (NL_PV){ x, 118.2f, -225.0f, 0.501f, 0.993f, 0xffffffffu };
        q[2] = (NL_PV){ x + 10.0f, -2.0f, -225.0f, 0.509f, 0.938f, 0xff773322u };
        q[3] = (NL_PV){ x + 10.0f, 118.2f, -225.0f, 0.509f, 0.993f, 0xffffffffu };
        tri[p * 6 + 0] = (uint16_t)(p * 4), tri[p * 6 + 1] = (uint16_t)(p * 4 + 1), tri[p * 6 + 2] = (uint16_t)(p * 4 + 2);
        tri[p * 6 + 3] = (uint16_t)(p * 4 + 2), tri[p * 6 + 4] = (uint16_t)(p * 4 + 1), tri[p * 6 + 5] = (uint16_t)(p * 4 + 3);
    }
    fade_draw(obj);
    nlObjPutGroupFn(obj, G_STRUCT, struct_mirror, same_fn, NULL);
    nlObjPutMesh(obj, G_RAIL, v, NPOSTS * 4, tri, NPOSTS * 2, NL_UV_GROUP, NULL);
}

static const SIDE_ROW rows[] = {
    /* stage list place sides mode group minw inset zf gate */
    /* the all-stages row off for this model: nothing is that wide */
    { 2, -1, -1, 3, 0, -1, 1e9f, 0.05f, 0.0f, 0.0f },
};

static const STAGE_BACKDROP backdrops[] = {
    { 2, 0xff262424, 0xff262424 },
};

const STAGE_FILL fill_factory = {
    rows, (int)(sizeof rows / sizeof rows[0]), backdrops, (int)(sizeof backdrops / sizeof backdrops[0]), before, draw,
};
