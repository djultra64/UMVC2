/*
 * stage_fill_fire.c  The burning city of Capcom vs. SNK 2 (stage 9, wide id 41) in 16:9 (stage_fill.h): its city spread
 * out from the middle (stage_layout_x). The rooftop continues down into the fire on both sides. The painted street
 * meets the flanking buildings behind the ruins, and the distant towers and castle extend down to the sea of fire.
 * All textures come from the player's disc. The layout is independent of the camera. The stage works move the
 * buildings and fires in src/stg_fire.c.
 */

#include "stage_fill_cvs2.h"

#include <math.h>

#define BURNING_CITY 41

/* the sky's texture slide, told by the stage's kind 1 each frame (src/stg_fire.c): the game's objects have no flag for it */
static float scroll_u;

void host_stage_fire_scroll(float u) {
    scroll_u = u;
}

static void slide(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)pos, (void)argb;
    uv[0] += *(const float*)user;
}

/* The sky's one painting (model 1: y 6132..11056, leaning from z -32935 to -23729, v 0.502 at its lower edge) ends well
   above the horizon, where that game shows black and this one's wider and higher views look. The same sheet once more,
   upright under that edge: the painting's lowest, brightest rows drawn down behind the ground. */
static void skirt(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    slide(i, pos, uv, argb, user);
    if (pos[1] > 7000.0f) {
        pos[1] = 6180.0f; /* tuck behind the sloping sheet, including subpixel rounding */
        uv[1] = 0.502f;
    } else {
        pos[1] = -600.0f;
        uv[1] = 0.56f;
    }
    pos[2] = -32935.0f;
}

/* The layout. A place at depth z is d = 772 - z from the eye, and what is seen there grows with d, so the spread is in
   proportion to it: nothing near the middle moves much, the ends move out. A building is rigid: all of it moves by the
   distance of its one anchor (the same anchors as src/stg_fire.c's). Only the floor, the lava and the far painted
   strips are spread vertex by vertex. */
static float city_x(float x, float z, float k) {
    float d = 772.0f - z;
    d = d > 400.0f ? d : 400.0f;
    return stage_layout_x(x, 0.5f * d, k * d);
}

typedef struct {
    float x, z;
} ANCHOR;

static const ANCHOR at_left = { -920.0f, -1800.0f };     /* building 30 and its sign (37.15) */
static const ANCHOR at_wall = { -1460.0f, -1705.0f };    /* 37.3 */
static const ANCHOR at_mid = { -1000.0f, -4500.0f };     /* building 31 and its signs (37.2, 37.13) */
static const ANCHOR at_right = { 560.0f, -700.0f };      /* building 34 and the near ruin beside it */
static const ANCHOR at_far_right = { 1350.0f, -9000.0f }; /* building 35 and its sign (37.0) */
static const ANCHOR at_far_left = { -4800.0f, -16000.0f }; /* 37.5 */
static const ANCHOR at_temple = { 130.0f, -18500.0f };

/* The camera travels farther across the right-hand ruins than the original.
   Place the near wall by the right corner and leave a view of the tower behind it. */
static float offset(const ANCHOR* a) {
    float k = a == &at_right ? 0.77f : a == &at_far_right ? 0.76f : 0.2f;
    return city_x(a->x, a->z, k) - a->x;
}

float host_stage_fire_offset(int model, float z, int flame) {
    static const ANCHOR m32 = { -1040.0f, -6800.0f }, m33 = { -1240.0f, -9000.0f };
    static const ANCHOR* const building[] = { &at_left, &at_mid, &m32, &m33, &at_right, &at_far_right };
    const ANCHOR* a = model == 37 ? &at_temple : building[model - 30];
    return offset(a) * (flame ? (772.0f - z) / (772.0f - a->z) : 1.0f);
}

static void rigid(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    const ANCHOR* a = (const ANCHOR*)user;
    (void)i, (void)uv, (void)argb;
    pos[0] += offset(a);
}

/* The near ruin on the right ends in vertices of pure black: that game's picture ends before them. Here they are on
   screen as black holes in the wall, so they are only as dark as the rest of its shadow. */
static void rigid_lit(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    uint32_t c = *argb, out = c & 0xff000000u;
    int shift;
    rigid(i, pos, uv, argb, user);
    for (shift = 0; shift <= 16; shift += 8) {
        uint32_t k = c >> shift & 255u;
        out |= (k < 0x88u ? 0x88u : k) << shift;
    }
    *argb = out;
}

static void surface(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb;
    pos[0] = city_x(pos[0], pos[2], *(const float*)user);
}

/* Translate the left pile after spreading it, including the added faces and supports.
   The slab's tip moves from z=3 to -445, behind the first row of paving. The post
   stays in front of the flame at -860 and just left of the neighbouring rubble. */
static void move_heap(float* x, float* z) {
    *x -= 80.0f;
    *z -= 448.0f;
}

static void rubble(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    surface(i, pos, uv, argb, user);
    /* In model 0 group 0 the post, long slab and stacked blocks share a strip
       at v=0.252..0.416. The rest of the rubble starts at v=0.428. */
    if (uv[1] < 0.42f) {
        move_heap(&pos[0], &pos[2]);
    }
}

/* the far picture's buildings (model 36) are three clusters apart from each other, each moved whole */
static float picture_dx(float x) {
    float ax = x > 1000.0f ? 3100.0f : x < -3000.0f ? -4400.0f : -1900.0f;
    return city_x(ax, -24000.0f, ax > 0.0f ? 0.74f : 0.2f) - ax;
}

static void picture(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    pos[0] += picture_dx(pos[0]);
}

/* Group 21 is the far flames and, in the same material, a sloping grid of flat light under the castle: in the wide
   view a slab with ruled edges in mid air, hiding what the castle stands on. The far sea (below) takes its place, so
   only the flames are left of it. */
static void glow(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    float z = pos[2];
    surface(i, pos, uv, argb, user);
    if (z < -16500.0f || z > -15100.0f) {
        *argb &= 0x00ffffffu;
    }
}

#define FLOOR_LEFT (-692.0f)

static void floor_fn(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    /* The back stones stop at -689.42. Meet their mirrored edges on the
       same seam as the front stones now that the pile no longer covers it. */
    if (pos[0] < FLOOR_LEFT + 3.0f) {
        pos[0] = FLOOR_LEFT;
    }
    pos[0] = stage_layout_x(pos[0], 700.0f, 300.0f);
}

/* the city (model 37), group by group */
static void city(int* obj) {
    static const float k_near = 0.2f, k_band = 0.35f;
    static const struct {
        int grp;
        const ANCHOR* at;
    } solid[] = { { 0, &at_far_right }, { 1, &at_right },  { 2, &at_mid },      { 3, &at_wall },    { 5, &at_far_left },
                  { 9, &at_right },     { 10, &at_right }, { 11, &at_temple },  { 13, &at_mid },    { 14, &at_temple },
                  { 15, &at_left },     { 16, &at_temple }, { 17, &at_right },  { 18, &at_right },  { 19, &at_right },
                  { 20, &at_right } };
    static const int soft[] = { 6, 8, 12 };
    int i;
    for (i = 0; i < (int)(sizeof solid / sizeof solid[0]); i++) {
        nlObjReplaceGroup(obj, solid[i].grp, solid[i].grp == 18 || solid[i].grp == 19 ? rigid_lit : rigid,
                          (void*)solid[i].at);
    }
    nlObjReplaceGroup(obj, 4, surface, (void*)&k_band);
    /* The thin bank in front of the castle ends in mid-air above the new sea when seen from a jump. */
    nlObjHideGroup(obj, 7);
    nlObjReplaceGroup(obj, 21, glow, (void*)&k_band);
    for (i = 0; i < 3; i++) {
        nlObjReplaceGroup(obj, soft[i], surface, (void*)&k_near);
    }
}

/* The floor (model 0) is a rectangle of rubble about 1500 by 470: beyond it that game shows nothing. It goes on as
   itself: its floor group (1) again, mirrored at each seam so the stones meet, out to both sides and a little way back,
   where broken rock takes over (below, ground). */
/* the floor group's own ends after floor_fn, and its depth */
#define FLOOR_Z0 30.0f
#define FLOOR_Z1 (-437.0f)
#define FLOOR_ROWS 4
#define FLOOR_STEP 0.78f
typedef struct {
    int col, row;
} TILE;

static void floor_tile(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    /* no two neighbours alike in tone, so the repeat does not read as one */
    static const uint32_t tone[] = { 256, 208, 236, 188, 248, 198, 224 };
    const TILE* t = (const TILE*)user;
    float lo = stage_layout_x(FLOOR_LEFT, 700.0f, 300.0f), hi = stage_layout_x(722.0f, 700.0f, 300.0f);
    float w = hi - lo, x, step = (FLOOR_Z0 - FLOOR_Z1) * FLOOR_STEP;
    uint32_t c, k = tone[(t->col * 3 + t->row * 5 + 14) % 7], out;
    int shift;
    floor_fn(i, pos, uv, argb, NULL);
    x = t->col & 1 ? lo + hi - pos[0] : pos[0];
    pos[0] = x + (float)t->col * w;
    pos[2] = (t->row & 1 ? FLOOR_Z0 + FLOOR_Z1 - pos[2] : pos[2]) - (float)t->row * step;
    /* rows overlap, each a little under the one before it: the broken back edges are covered and nothing is coplanar */
    pos[1] -= 7.0f * (float)t->row;
    c = *argb, out = c & 0xff000000u;
    for (shift = 0; shift <= 16; shift += 8) {
        out |= ((c >> shift & 255u) * k >> 8) << shift;
    }
    *argb = out;
}

/* Just under the tiles, the roof's own slab: what the broken stones leave open shows stone, not the streets below. */
static void slab(int* obj) {
    static const float x = 4200.0f, near_z = 900.0f, far_z = -1150.0f, y = -104.0f;
    static const uint16_t tri[6] = { 0, 1, 2, 2, 1, 3 };
    const NL_PV v[4] = { { -x, y, near_z, -x / 900.0f, near_z / 900.0f, 0xff706058u },
                         { x, y, near_z, x / 900.0f, near_z / 900.0f, 0xff706058u },
                         { -x, y, far_z, -x / 900.0f, far_z / 900.0f, 0xff584840u },
                         { x, y, far_z, x / 900.0f, far_z / 900.0f, 0xff584840u } };
    nlObjPutMesh(obj, 1, v, 4, tri, 2, NL_UV_REPEAT, NULL);
}

static void floor_on(int* obj) {
    TILE t;
    slab(obj);
    for (t.row = 0; t.row < FLOOR_ROWS; t.row++) {
        /* wider as it goes back: what the camera sees of the floor spreads with the distance */
        int cols = t.row < 2 ? 2 : 3;
        for (t.col = -cols; t.col <= cols; t.col++) {
            if (t.row || t.col) {
                nlObjPutGroupFn(obj, 1, NULL, floor_tile, &t);
            }
        }
    }
}

/* The buildings of the two sides. That game's ruins are single walls, seen from one place; this camera sees past them,
   round them and between them. Behind them stand whole buildings of the same textures: a face to the camera and a face
   to the street, tall enough that no roof is ever looked onto (the eye's highest is about 665). The city's model (37)
   lends the materials, so they bob with it. */
typedef struct {
    int grp;                /* the city's group whose material it takes */
    float u0, v0, u1, v1;   /* the part of its texture one bay takes (v is upward) */
    float w, h;             /* a bay's size */
} SKIN;

enum { SKIN_WINDOWS, SKIN_BALCONY, SKIN_OFFICE, SKIN_RED, SKIN_STONE };
static const SKIN skins[] = {
    { 5, 0.585f, 0.010f, 0.990f, 0.610f, 390.0f, 570.0f },   /* texture 4: the lit window grid */
    { 5, 0.110f, 0.010f, 0.420f, 0.980f, 300.0f, 930.0f },   /* texture 4: the balconies */
    { 17, 0.125f, 0.450f, 0.985f, 0.985f, 620.0f, 400.0f },  /* texture 0: the office floors */
    { 2, 0.010f, 0.010f, 0.480f, 0.980f, 420.0f, 860.0f },   /* texture 2: the red wall and its windows */
    { 8, 0.450f, 0.050f, 0.930f, 0.950f, 380.0f, 700.0f },   /* texture 1: the cracked stone */
};

typedef struct {
    int nv, ntri, grp;
    int* obj;
    NL_PV v[NL_MESH_VTX];
    uint16_t tri[NL_MESH_VTX * 2];
} BATCH;

static void flush(BATCH* b) {
    if (b->ntri) {
        nlObjPutMesh(b->obj, b->grp, b->v, b->nv, b->tri, b->ntri, NL_UV_CLAMP | NL_MESH_VTXCOL, NULL);
    }
    b->nv = b->ntri = 0;
}

/* a quad a b c d (a-b the lower edge), its texture's part and a colour for each corner */
static void quad_c(BATCH* b, int grp, const float p[4][3], float u0, float v0, float u1, float v1,
                   const uint32_t argb[4]) {
    static const uint16_t order[6] = { 0, 1, 2, 2, 1, 3 };
    float u[4] = { u0, u1, u0, u1 }, v[4] = { v0, v0, v1, v1 };
    int i;
    if (b->grp != grp || b->nv + 4 > NL_MESH_VTX) {
        flush(b);
        b->grp = grp;
    }
    for (i = 0; i < 4; i++) {
        NL_PV* a = &b->v[b->nv + i];
        a->x = p[i][0], a->y = p[i][1], a->z = p[i][2];
        a->u = u[i], a->v = v[i];
        a->argb = argb[i];
    }
    for (i = 0; i < 6; i++) {
        b->tri[b->ntri * 3 + i] = (uint16_t)(b->nv + order[i]);
    }
    b->nv += 4;
    b->ntri += 2;
}

/* the same, one colour for the lower edge and one for the upper */
static void quad(BATCH* b, int grp, const float p[4][3], float u0, float v0, float u1, float v1, uint32_t low,
                 uint32_t high) {
    const uint32_t argb[4] = { low, low, high, high };
    quad_c(b, grp, p, u0, v0, u1, v1, argb);
}

static uint32_t shade(float r, float g, float b, float k) {
    return 0xff000000u | (uint32_t)(r * k) << 16 | (uint32_t)(g * k) << 8 | (uint32_t)(b * k);
}

/* The heap on the left (model 0 group 0: the post, the long slab, the stacked blocks and the rubble) has only the faces
   that game's one view saw: from the left end of this camera's range the slab and the blocks showed their insides and
   what was behind them. The missing sides, backs, undersides and ends, from the pieces' own corners (the disc's numbers,
   spread as surface() spreads them, so that they meet), in the group's own material and its strip of the texture. */
typedef struct {
    float p[4][3];  /* a b the lower edge, c above a, d above b */
    float u0, u1;
    uint8_t low, high;
} CAP;

static const CAP caps[] = {
    /* the post: left, back, top, underside */
    { { { -801, 67, -389 }, { -802, 55, -268 }, { -787, 222, -374 }, { -788, 231, -253 } }, 0.861f, 0.994f, 0x58, 0x98 },
    { { { -752, 62, -389 }, { -801, 67, -389 }, { -738, 218, -374 }, { -787, 222, -374 } }, 0.861f, 0.994f, 0x48, 0x80 },
    { { { -788, 231, -253 }, { -739, 227, -253 }, { -787, 222, -374 }, { -738, 218, -374 } }, 0.861f, 0.994f, 0x80, 0x90 },
    { { { -802, 55, -268 }, { -753, 50, -268 }, { -801, 67, -389 }, { -752, 62, -389 } }, 0.861f, 0.994f, 0x30, 0x30 },
    /* the long slab: left, the end by the fighters, back, underside */
    { { { -732, -54, 3 }, { -732, -17, -506 }, { -732, 54, 3 }, { -732, 91, -501 } }, 0.002f, 0.369f, 0x50, 0x9c },
    { { { -732, -54, 3 }, { -679, -54, 3 }, { -732, 54, 3 }, { -679, 54, 3 } }, 0.002f, 0.130f, 0x48, 0x84 },
    { { { -679, -17, -506 }, { -732, -17, -506 }, { -679, 91, -501 }, { -732, 91, -501 } }, 0.300f, 0.369f, 0x48, 0x80 },
    { { { -732, -54, 3 }, { -679, -54, 3 }, { -732, -17, -506 }, { -679, -17, -506 } }, 0.002f, 0.369f, 0x30, 0x30 },
    /* the four blocks behind: left, back, underside */
    { { { -716, 19, -570 }, { -716, 24, -503 }, { -716, 119, -577 }, { -716, 124, -510 } }, 0.377f, 0.486f, 0x58, 0x98 },
    { { { -666, 19, -570 }, { -716, 19, -570 }, { -666, 119, -577 }, { -716, 119, -577 } }, 0.377f, 0.486f, 0x48, 0x80 },
    { { { -716, 24, -503 }, { -666, 24, -503 }, { -716, 19, -570 }, { -666, 19, -570 } }, 0.377f, 0.486f, 0x30, 0x30 },
    { { { -703, 31, -640 }, { -703, 45, -573 }, { -703, 128, -661 }, { -703, 125, -584 } }, 0.494f, 0.588f, 0x58, 0x98 },
    { { { -703, 128, -661 }, { -703, 125, -584 }, { -703, 128, -661 }, { -703, 143, -602 } }, 0.494f, 0.588f, 0x98, 0x98 },
    { { { -653, 31, -640 }, { -703, 31, -640 }, { -653, 128, -661 }, { -703, 128, -661 } }, 0.494f, 0.588f, 0x48, 0x80 },
    { { { -703, 45, -573 }, { -653, 45, -573 }, { -703, 31, -640 }, { -653, 31, -640 } }, 0.494f, 0.588f, 0x30, 0x30 },
    { { { -687, 14, -667 }, { -689, 17, -654 }, { -685, 112, -687 }, { -687, 115, -674 } }, 0.596f, 0.666f, 0x58, 0x98 },
    { { { -637, 14, -660 }, { -687, 14, -667 }, { -635, 112, -681 }, { -685, 112, -687 } }, 0.596f, 0.666f, 0x48, 0x80 },
    { { { -689, 17, -654 }, { -639, 17, -647 }, { -687, 14, -667 }, { -637, 14, -660 } }, 0.596f, 0.666f, 0x30, 0x30 },
    { { { -669, -7, -734 }, { -669, 7, -667 }, { -669, 71, -757 }, { -669, 105, -688 } }, 0.666f, 0.775f, 0x58, 0x98 },
    { { { -669, 71, -757 }, { -669, 105, -688 }, { -669, 91, -755 }, { -669, 105, -688 } }, 0.666f, 0.775f, 0x98, 0x98 },
    { { { -619, -7, -734 }, { -669, -7, -734 }, { -619, 71, -757 }, { -669, 71, -757 } }, 0.666f, 0.775f, 0x48, 0x80 },
    { { { -619, 71, -757 }, { -669, 71, -757 }, { -619, 91, -748 }, { -669, 91, -755 } }, 0.666f, 0.775f, 0x80, 0x80 },
    { { { -669, 7, -667 }, { -619, 7, -667 }, { -669, -7, -734 }, { -619, -7, -734 } }, 0.666f, 0.775f, 0x30, 0x30 },
};

/* The rubble's missing sides: flat faces from corner to corner (a b below, c above a, d above b) */
static const float lumps[][4][3] = {
    { { -456, -35, -627 }, { -404, 70, -1223 }, { -553, 44, -621 }, { -501, 149, -1217 } },
    { { -404, 70, -1223 }, { -386, 105, -1354 }, { -501, 149, -1217 }, { -483, 179, -1360 } },
    { { -386, 105, -1354 }, { -387, 145, -1362 }, { -483, 179, -1360 }, { -483, 179, -1360 } },
    { { -456, -35, -627 }, { -553, 44, -621 }, { -457, 44, -613 }, { -457, 44, -613 } },
    { { -240, -39, -567 }, { -199, -41, -566 }, { -229, 68, -532 }, { -195, 66, -531 } },
    { { -248, -54, -472 }, { -204, -56, -471 }, { -247, -46, -519 }, { -197, -48, -518 } },
    { { -247, -46, -519 }, { -197, -48, -518 }, { -240, -39, -567 }, { -199, -41, -566 } },
    { { -181, -32, -578 }, { -37, -56, -563 }, { -166, 56, -541 }, { -37, 31, -529 } },
    { { -196, -54, -483 }, { -52, -70, -469 }, { -188, -43, -531 }, { -44, -67, -516 } },
    { { -188, -43, -531 }, { -44, -67, -516 }, { -181, -32, -578 }, { -37, -56, -563 } },
};

/* and its broad slab's top back and left edges, open too: each goes on straight down into the floor */
static const float open_edges[][2][3] = {
    { { -455, 79, -576 }, { -444, 59, -582 } },
    { { -264, 54, -582 }, { -252, 28, -596 } },
    { { -623, 76, -576 }, { -455, 79, -576 } },
    { { -658, 45, -481 }, { -623, 76, -576 } },
    { { -674, 0, -391 }, { -658, 45, -481 } },
    { { -674, -24, -420 }, { -674, 0, -391 } },
    { { -444, 59, -582 }, { -354, 67, -582 } },
    { { -354, 67, -582 }, { -264, 54, -582 } },
};

static void heap_caps(int* obj) {
    static BATCH b;
    int i, k;
    b.obj = obj;
    b.nv = b.ntri = 0;
    b.grp = -1;
    for (i = 0; i < (int)(sizeof caps / sizeof caps[0]); i++) {
        const CAP* c = &caps[i];
        uint32_t low = 0xff000000u | c->low * 0x010101u, high = 0xff000000u | c->high * 0x010101u;
        float p[4][3];
        for (k = 0; k < 4; k++) {
            p[k][0] = city_x(c->p[k][0], c->p[k][2], 0.2f);
            p[k][1] = c->p[k][1];
            p[k][2] = c->p[k][2];
            move_heap(&p[k][0], &p[k][2]);
        }
        quad(&b, 0, p, c->u0, 0.252f, c->u1, 0.408f, low, high);
    }
    for (i = 0; i < (int)(sizeof lumps / sizeof lumps[0]); i++) {
        float p[4][3];
        for (k = 0; k < 4; k++) {
            p[k][0] = city_x(lumps[i][k][0], lumps[i][k][2], 0.2f), p[k][1] = lumps[i][k][1], p[k][2] = lumps[i][k][2];
        }
        if (i < 4) { /* the far slab's underside, in its own strip and lit from the fire below it */
            quad(&b, 0, p, 0.52f, 0.43f, 0.96f, 0.58f, 0xffc08868u, 0xffe8b890u);
        } else {
            quad(&b, 0, p, 0.05f, 0.76f, 0.25f, 0.87f, 0xff484848u, 0xff848484u);
        }
    }
    for (i = 0; i < (int)(sizeof open_edges / sizeof open_edges[0]); i++) {
        float p[4][3];
        for (k = 0; k < 4; k++) {
            const float* e = open_edges[i][k & 1];
            p[k][0] = city_x(e[0], e[2], 0.2f), p[k][1] = k < 2 ? -70.0f : e[1], p[k][2] = e[2];
        }
        quad(&b, 0, p, 0.05f, 0.76f, 0.25f, 0.87f, 0xff404040u, 0xff787878u);
    }
    flush(&b);
}

#define BASE_Y (-950.0f)
/* A face from (x0, z0) to (x1, z1) up to top, in bays of the skins of the list in turn, every other one mirrored;
   lit from the fires below. ragged: how far the top of a bay may be broken off (only for tops far above the eye). */
static void face(BATCH* b, float x0, float z0, float x1, float z1, float top, const int* list, int nlist,
                 float light, float ragged) {
    static const float broken[] = { 0.0f, 0.8f, 0.3f, 1.0f, 0.1f, 0.6f, 0.45f };
    float len = hypotf(x1 - x0, z1 - z0), at = 0.0f;
    int c;
    for (c = 0; at < len - 1.0f; c++) {
        const SKIN* s = &skins[list[c % nlist]];
        float w = s->w < len - at ? s->w : len - at, part = w / s->w;
        float ax = x0 + (x1 - x0) * at / len, az = z0 + (z1 - z0) * at / len;
        float bx = x0 + (x1 - x0) * (at + w) / len, bz = z0 + (z1 - z0) * (at + w) / len;
        float end = top - ragged * broken[c % 7], y;
        int flip = (c / nlist) & 1;
        float ua = flip ? s->u1 : s->u0, ub = ua + (flip ? s->u0 - s->u1 : s->u1 - s->u0) * part;
        for (y = BASE_Y; y < end; y += s->h) {
            float h = y + s->h < end ? s->h : end - y;
            const float p[4][3] = { { ax, y, az }, { bx, y, bz }, { ax, y + h, az }, { bx, y + h, bz } };
            float k0 = y < 300.0f ? 1.0f : y > 1900.0f ? 0.5f : 1.0f - (y - 300.0f) / 3200.0f;
            float k1 = y + h > 1900.0f ? 0.5f : 1.0f - (y + h - 300.0f) / 3200.0f;
            quad(b, s->grp, p, ua, s->v0, ub, s->v0 + (s->v1 - s->v0) * h / s->h, shade(255, 205, 175, light * k0),
                 shade(235, 185, 175, light * k1));
        }
        at += w;
    }
}

/* a ledge along a face, out by (dx, dz): its underside and its edge, which give the wall its depth */
static void ledge(BATCH* b, float x0, float z0, float x1, float z1, float dx, float dz, float y) {
    const SKIN* s = &skins[SKIN_STONE];
    int i, n = (int)(hypotf(x1 - x0, z1 - z0) / 420.0f) + 1;
    for (i = 0; i < n; i++) {
        float ax = x0 + (x1 - x0) * i / n, az = z0 + (z1 - z0) * i / n;
        float bx = x0 + (x1 - x0) * (i + 1) / n, bz = z0 + (z1 - z0) * (i + 1) / n;
        const float under[4][3] = { { ax + dx, y, az + dz }, { bx + dx, y, bz + dz }, { ax, y, az }, { bx, y, bz } };
        const float edge[4][3] = { { ax + dx, y, az + dz },
                                   { bx + dx, y, bz + dz },
                                   { ax + dx, y + 34.0f, az + dz },
                                   { bx + dx, y + 34.0f, bz + dz } };
        quad(b, s->grp, under, s->u0, s->v0, s->u1, s->v0 + 0.2f, 0xff705040u, 0xff503428u);
        quad(b, s->grp, edge, s->u0, s->v1 - 0.1f, s->u1, s->v1, 0xffc8805cu, 0xffe0a078u);
    }
}

/* side -1 left, 1 right. A building: its face to the camera at zf from the street wall (x) outward to xo, its street
   wall from zf back to zb. */
typedef struct {
    float side, x, xo, zf, zb, top, ragged;
    int front[3], nfront, wall[3], nwall;
} BLOCK;

static const BLOCK blocks[] = {
    /* right: one tall house behind the ruins and the bank's wall (its far edge is x 1480 and it ends at z -4261) */
    { 1, 1505, 2900, -885, -4420, 3300, 0,
      { SKIN_BALCONY, SKIN_OFFICE, SKIN_WINDOWS }, 3, { SKIN_OFFICE, SKIN_STONE, SKIN_BALCONY }, 3 },
    /* left: a street of them, stepping out as it goes back, so the castle stays in the open. Only the first one's
       face to the camera can be seen: the others start behind the wall before them */
    { -1, -1545, -2900, -960, -3300, 3300, 0,
      { SKIN_RED, SKIN_WINDOWS, SKIN_STONE }, 3, { SKIN_RED, SKIN_BALCONY, SKIN_OFFICE }, 3 },
    { -1, -1800, 0, -3300, -5600, 2300, 380, { 0 }, 0, { SKIN_WINDOWS, SKIN_STONE, SKIN_BALCONY }, 3 },
    { -1, -2150, 0, -5600, -8600, 2000, 450, { 0 }, 0, { SKIN_RED, SKIN_WINDOWS }, 2 },
    { -1, -2600, 0, -8600, -12500, 1700, 500, { 0 }, 0, { SKIN_WINDOWS, SKIN_OFFICE }, 2 },
};

/* Far under the roof, the streets on fire: the city's own sea of flames (model 37 group 12, texture 3) on one sheet,
   mirrored over and over, darker close by where the buildings shade it. */
#define UNDER_Y (-900.0f)
#define UNDER_X 2600.0f   /* one turn of the painting across */
#define UNDER_Z 3400.0f   /* and back */
static void under_city(int* obj) {
    static const float depth[] = { 900.0f,    -600.0f,   -2500.0f,  -5000.0f,  -8500.0f,
                                   -13000.0f, -19000.0f, -28000.0f, -40000.0f, -60000.0f };
    static const float across[] = { -60000.0f, -20000.0f, -8000.0f, -2600.0f, 2600.0f, 8000.0f, 20000.0f, 60000.0f };
    enum { ROWS = sizeof depth / sizeof depth[0], COLS = sizeof across / sizeof across[0] };
    static NL_PV v[ROWS * COLS];
    static uint16_t tri[(ROWS - 1) * (COLS - 1) * 6];
    int r, c, n = 0;
    for (r = 0; r < ROWS; r++) {
        float k = depth[r] > -2000.0f ? 0.34f : depth[r] > -8000.0f ? 0.6f : 0.85f;
        for (c = 0; c < COLS; c++) {
            NL_PV* p = &v[r * COLS + c];
            p->x = across[c], p->y = UNDER_Y, p->z = depth[r];
            p->u = across[c] / UNDER_X, p->v = depth[r] / UNDER_Z;
            p->argb = shade(255, 190, 150, k);
        }
    }
    for (r = 0; r < ROWS - 1; r++) {
        for (c = 0; c < COLS - 1; c++) {
            uint16_t a = (uint16_t)(r * COLS + c), b = (uint16_t)(a + COLS);
            tri[n++] = a, tri[n++] = b, tri[n++] = (uint16_t)(a + 1);
            tri[n++] = (uint16_t)(a + 1), tri[n++] = b, tri[n++] = (uint16_t)(b + 1);
        }
    }
    nlObjPutMesh(obj, 12, v, ROWS * COLS, tri, n / 3, NL_UV_MIRROR | NL_MESH_VTXCOL, NULL);
}

static void buildings(int* obj) {
    static BATCH b;
    int i, k;
    b.obj = obj;
    b.nv = b.ntri = 0;
    b.grp = -1;
    for (i = 0; i < (int)(sizeof blocks / sizeof blocks[0]); i++) {
        const BLOCK* h = &blocks[i];
        if (h->nfront) {
            face(&b, h->x, h->zf, h->xo, h->zf, h->top, h->front, h->nfront, h->side > 0 ? 0.9f : 0.66f, h->ragged);
        }
        face(&b, h->x, h->zf, h->x, h->zb, h->top, h->wall, h->nwall, 0.86f, h->ragged);
        for (k = 0; k < 3; k++) {
            float y = 250.0f + 430.0f * (float)k;
            if (h->nfront) {
                ledge(&b, h->x, h->zf, h->xo, h->zf, 0.0f, 45.0f, y);
            }
            ledge(&b, h->x, h->zf, h->x, h->zb, -h->side * 45.0f, 0.0f, y);
        }
    }
    flush(&b);
}

/* The far towers stop in mid air: their bases are where that game's view ends. Each of their lowest faces goes on
   down along its own lean into the lava, its texture mirrored at the seam (and once more on the way), warmer below. */
typedef struct {
    float x, y, z, u;
} FOOT;
typedef struct {
    FOOT a, b;             /* the face's lower edge, as on the disc */
    float a_top[3], b_top[3]; /* a point above each, on the same edge of the tower */
    float v_foot, span;    /* the atlas row at the join and the height of one mirrored section */
} TOWER_FACE;

static void towers(int* obj) {
    static const TOWER_FACE face_of[] = {
        { { -5816, 2717, -23304, 0.002f }, { -4381, 2352, -22766, 0.131f },
          { -5217, 6292, -22477 }, { -3782, 5927, -21939 }, 0.0879f, 0.45f },
        { { -4381, 2352, -22766, 0.131f }, { -3783, 2584, -24204, 0.244f },
          { -3782, 5927, -21939 }, { -3183, 6159, -23377 }, 0.0879f, 0.45f },
        { { -2868, 3367, -27975, 0.002f }, { -1409, 3316, -27385, 0.131f },
          { -2994, 8269, -27240 }, { -1535, 8218, -26650 }, 0.0879f, 0.45f },
        { { -1409, 3316, -27385, 0.131f }, { -818, 3548, -28827, 0.244f },
          { -1535, 8218, -26650 }, { -928, 7837, -28184 }, 0.0879f, 0.45f },
        /* The right tower uses a different strip. Below v=0.6152 are unrelated horizontal details. */
        { { 2078, 2714, -23968, 0.252f }, { 2238, 2658, -23650, 0.322f },
          { 2090, 4557, -23647 }, { 2249, 4501, -23330 }, 0.6152f, 0.2891f },
        { { 2238, 2658, -23650, 0.322f }, { 2612, 2687, -23834, 0.385f },
          { 2249, 4501, -23330 }, { 2624, 4530, -23513 }, 0.6152f, 0.2891f },
        { { 2612, 2687, -23834, 0.385f }, { 4173, 2810, -24597, 0.623f },
          { 2624, 4530, -23513 }, { 4185, 4653, -24277 }, 0.6152f, 0.2891f },
    };
    static BATCH b;
    int i, row, k;
    b.obj = obj;
    b.nv = b.ntri = 0;
    b.grp = -1;
    for (i = 0; i < (int)(sizeof face_of / sizeof face_of[0]); i++) {
        const TOWER_FACE* f = &face_of[i];
        float p[4][3], dx = picture_dx(f->a.x), v_foot = f->v_foot;
        for (row = 0; row < 2; row++) {
            for (k = 0; k < 4; k++) {
                /* corners: a, b of the row's lower edge, then of its upper one */
                const FOOT* o = k & 1 ? &f->b : &f->a;
                const float* top = k & 1 ? f->b_top : f->a_top;
                float y = o->y + (UNDER_Y - o->y) * (float)(row + (k < 2)) * 0.5f;
                float t = (y - o->y) / (top[1] - o->y);
                p[k][0] = o->x + (top[0] - o->x) * t + dx;
                p[k][1] = y;
                p[k][2] = o->z + (top[2] - o->z) * t;
            }
            quad(&b, 0, p, f->a.u, row ? v_foot : v_foot + f->span, f->b.u, row ? v_foot + f->span : v_foot,
                 row ? 0xffffa878u : 0xffffd8c0u, row ? 0xffffd8c0u : 0xffffffffu);
        }
    }
    flush(&b);
}

/* The far sea (model 37 group 4) is one painted strip that ends in a ruled line above the horizon, and short of the
   right side: under it and past its ends showed bare sky. The same painting goes on, mirrored downward into the lava
   and turn after turn to both sides, its ends at the same places so the seam does not show. */
static void far_sea(int* obj) {
    static const float x[] = { -25351.0f, -18081.0f, -10811.0f, -6911.0f, 359.0f, 5939.0f, 13209.0f, 20479.0f };
    static const struct {
        float y0, z0, v0, y1, z1, v1;
    } band[] = {
        { UNDER_Y, -30381.0f, 0.800f, 1240.0f, -30381.0f, 0.504f },  /* from the lava up, */
        { 1240.0f, -30381.0f, 0.504f, 3380.0f, -30381.0f, 0.800f },  /* to the strip's lower edge */
        { 3380.0f, -30381.0f, 0.504f, 6516.0f, -32511.0f, 0.988f },  /* the strip itself */
    };
    static const float k_band = 0.35f;
    static BATCH b;
    int c, r, i;
    b.obj = obj;
    b.nv = b.ntri = 0;
    b.grp = -1;
    for (c = 0; c + 1 < (int)(sizeof x / sizeof x[0]); c++) {
        /* below the strip everywhere; level with it only past its ends */
        int beside = x[c] >= 5939.0f || x[c + 1] <= -10811.0f;
        for (r = 0; r < (beside ? 3 : 2); r++) {
            float p[4][3];
            for (i = 0; i < 4; i++) {
                p[i][1] = i < 2 ? band[r].y0 : band[r].y1;
                p[i][2] = i < 2 ? band[r].z0 : band[r].z1;
                p[i][0] = city_x(x[c + (i & 1)], p[i][2], k_band);
            }
            quad(&b, 4, p, 0.0f, band[r].v0, 1.0f, band[r].v1, 0xffffffffu, 0xffffffffu);
        }
    }
    flush(&b);
}

/* The castle ends at its lowest roof, above the lava. It gets the stone footing such a castle stands on, of the
   city's cracked stone, flaring down into the fire. */
static void footing(int* obj) {
    /* the lowest roof's corners: left, front, right, back */
    static const float eave[4][3] = {
        { -1744, 1670, -18641 }, { -57, 1233, -16627 }, { 2004, 1638, -18265 }, { 317, 2075, -20279 } };
    static const float cx = 130.0f, cz = -18450.0f;
    const SKIN* s = &skins[SKIN_STONE];
    static BATCH b;
    float dx = offset(&at_temple);
    int side, col, row, i;
    b.obj = obj;
    b.nv = b.ntri = 0;
    b.grp = -1;
    for (side = 0; side < 4; side++) {
        const float* e0 = eave[side];
        const float* e1 = eave[(side + 1) & 3];
        for (col = 0; col < 2; col++) {
            for (row = 0; row < 3; row++) {
                float p[4][3];
                for (i = 0; i < 4; i++) {
                    float at = (float)(col + (i & 1)) * 0.5f, up = (float)(row + (i >= 2)) / 3.0f;
                    /* wide at the foot, drawn in under the eaves */
                    float out = 1.02f - 0.30f * up * (2.0f - up);
                    float x = e0[0] + (e1[0] - e0[0]) * at, z = e0[2] + (e1[2] - e0[2]) * at;
                    float y = e0[1] + (e1[1] - e0[1]) * at + 160.0f;
                    p[i][0] = cx + (x - cx) * out + dx;
                    p[i][1] = UNDER_Y + (y - UNDER_Y) * up;
                    p[i][2] = cz + (z - cz) * out;
                }
                {
                    float k = side == 1 ? 0.8f : 1.0f;
                    float low = 1.0f - 0.25f * (float)row, high = 1.0f - 0.25f * (float)(row + 1);
                    float ua = col ? s->u1 : s->u0, ub = col ? s->u0 : s->u1;
                    quad(&b, s->grp, p, ua, row & 1 ? s->v1 : s->v0, ub, row & 1 ? s->v0 : s->v1,
                         shade(255, 120 + 120 * low, 60 + 90 * low, k), shade(255, 120 + 120 * high, 60 + 90 * high, k));
                    /* the fire's light on it, a shade just in front: the dark stone alone reads as a hole */
                    for (i = 0; i < 4; i++) {
                        p[i][0] = dx + cx + (p[i][0] - dx - cx) * 1.01f;
                        p[i][2] = cz + (p[i][2] - cz) * 1.01f;
                    }
                    quad(&b, 21, p, 0.315f, 0.415f, 0.320f, 0.425f, (uint32_t)(40 + 110 * low) << 24 | 0xff6010u,
                         (uint32_t)(40 + 110 * high) << 24 | 0xff6010u);
                }
            }
        }
    }
    flush(&b);
}

/* The ground. The floor's rectangle ended over the lava, the heap on the left and its beam stood on nothing, and the
   painted ramp to the castle (model 37 group 12) had ruled sides and slabs hung beside it. One piece of broken rock goes
   from under the roof's back edge to both buildings, falls into the lava, narrows to a neck where the ramp comes out of
   it, and follows the ramp with a ragged bank on its left side (on its right the ramp itself goes on: street). Its textures are the disc's (the city's cracked stone, the
   floor's slabs, the ramp's painted rock), lit from the lava below, and it is placed by numbers of its own: nothing in
   it changes from frame to frame. */
#define LAVA_Y (-940.0f) /* a little under the sheet of fire, so that the rock goes into it */

static float noise(int i, int j, int k) {
    uint32_t h = (uint32_t)i * 374761393u + (uint32_t)j * 668265263u + (uint32_t)k * 2246822519u;
    h = (h ^ h >> 13) * 1274126177u;
    return (float)((h ^ h >> 16) & 1023u) / 511.5f - 1.0f; /* -1..1 */
}

/* The ramp of the disc: its sides in the disc's x, its height at a depth */
#define RAMP_LEFT (-799.0f)
#define RAMP_RIGHT 946.0f
static float ramp_y(float z) {
    if (z > -11564.0f) {
        return -1048.0f + (17.0f - -1048.0f) * (-6086.0f - z) / (11564.0f - 6086.0f);
    }
    return 17.0f + (508.0f - 17.0f) * (-11564.0f - z) / (14089.0f - 11564.0f);
}

/* Rock's colour at a point: grey-brown where the floor is, and the more orange the nearer the lava. face: how much the
   face is turned up (1) or stands (0). */
static uint32_t rock_argb(const float* p, float face, float tone) {
    float h = (p[1] - LAVA_Y) / (-LAVA_Y); /* 0 at the lava, 1 at the floor */
    float deep = (-1500.0f - p[2]) / 3500.0f; /* 0 by the floor, 1 out among the flames */
    float low, k;
    h = h < 0.0f ? 0.0f : h > 1.0f ? 1.0f : h;
    deep = deep < 0.0f ? 0.0f : deep > 1.0f ? 1.0f : deep;
    low = (1.0f - h) * (1.0f - h);
    low = low + (1.0f - low) * 0.45f * deep;
    k = tone * (0.6f + 0.4f * face);
    k = k + (1.0f - k) * low; /* the fire's light reaches under every face */
    k = k > 1.0f ? 1.0f : k;
    return shade(222.0f + 33.0f * low, 176.0f - 20.0f * low, 152.0f - 76.0f * low, k);
}

/* a face of rock: a b its lower edge, c d its upper one. Near, the city's cracked stone; past the neck, where the dense
   red fog would leave that dark stone the colour of the lava behind it, the painted rock of the ramp's own slabs (group
   12), shaded by how the face is turned. */
#define PAINTED_Z (-6500.0f)
static void rock_face(BATCH* b, const float p[4][3], int i, int j) {
    static const SKIN painted = { 12, 0.275f, 0.545f, 0.645f, 0.815f, 0, 0 };
    static const SKIN paving = { 20, 0.02f, 0.2f, 0.33f, 0.8f, 0, 0 }; /* the floor's cracked slabs (texture 10) */
    int distant = p[0][2] + p[3][2] < 2.0f * PAINTED_Z;
    const SKIN* s = distant ? &painted : &skins[SKIN_STONE];
    float ax = p[3][0] - p[0][0], ay = p[3][1] - p[0][1], az = p[3][2] - p[0][2];
    float bx = p[2][0] - p[1][0], by = p[2][1] - p[1][1], bz = p[2][2] - p[1][2];
    float nx = ay * bz - az * by, ny = az * bx - ax * bz, nz = ax * by - ay * bx;
    float len = sqrtf(nx * nx + ny * ny + nz * nz);
    float face = len > 0.0f ? fabsf(ny) / len : 1.0f;
    float tone = 0.93f + 0.2f * noise(i, j, 7);
    if (!distant && face > 0.72f) {
        s = &paving;
    }
    float u0 = noise(i, j, 8) > 0.0f ? s->u0 : s->u1, u1 = u0 == s->u0 ? s->u1 : s->u0;
    float v0 = noise(i, j, 9) > 0.0f ? s->v0 : s->v1, v1 = v0 == s->v0 ? s->v1 : s->v0;
    uint32_t argb[4];
    int k;
    for (k = 0; k < 4; k++) {
        if (distant) {
            float light = tone * (0.36f + 0.56f * face) + (k < 2 ? 0.1f : 0.0f);
            argb[k] = shade(255.0f, 205.0f, 180.0f, light > 1.0f ? 1.0f : light);
        } else {
            argb[k] = rock_argb(p[k], face, tone);
        }
    }
    quad_c(b, s->grp, p, u0, v0, u1, v1, argb);
}

/* a loose stone: its foot (cx, y, cz), half its width and depth, its height */
static void boulder(BATCH* b, float cx, float y, float cz, float rx, float rz, float h, int seed) {
    float foot[4][3], top[4][3];
    int k;
    for (k = 0; k < 4; k++) {
        float sx = k == 1 || k == 2 ? 1.0f : -1.0f, sz = k < 2 ? 1.0f : -1.0f;
        foot[k][0] = cx + sx * rx * (1.0f + 0.3f * noise(seed, k, 1));
        foot[k][1] = y - 40.0f;
        foot[k][2] = cz + sz * rz * (1.0f + 0.3f * noise(seed, k, 2));
        top[k][0] = cx + sx * rx * (0.52f + 0.3f * noise(seed, k, 3));
        top[k][1] = y + h * (1.0f + 0.35f * noise(seed, k, 4));
        top[k][2] = cz + sz * rz * (0.52f + 0.3f * noise(seed, k, 5));
    }
    for (k = 0; k < 4; k++) {
        int n = (k + 1) & 3;
        float p[4][3];
        int c;
        for (c = 0; c < 3; c++) {
            p[0][c] = foot[k][c], p[1][c] = foot[n][c], p[2][c] = top[k][c], p[3][c] = top[n][c];
        }
        rock_face(b, p, seed, k);
    }
    {
        float p[4][3];
        int c;
        for (c = 0; c < 3; c++) {
            p[0][c] = top[0][c], p[1][c] = top[1][c], p[2][c] = top[3][c], p[3][c] = top[2][c];
        }
        rock_face(b, p, seed, 4);
    }
}

/* What the left heap's own pieces stand on. The beam (model 0 group 0) begins 50 units above the floor and the stones
   behind it 14 to 31: that game's one view hides it. A broken stump of rock under each, its top inside the piece's
   underside, and rubble at its foot. cx, cz: the middle of the underside; rx, rz: half its size; top: its height. */
static void pedestal(BATCH* b, float cx, float cz, float rx, float rz, float top, int seed) {
    static const float ux[8] = { -1, 0, 1, 1, 1, 0, -1, -1 }, uz[8] = { 1, 1, 1, 0, -1, -1, -1, 0 };
    float ring[3][8][3];
    int row, k, c;
    move_heap(&cx, &cz);
    for (row = 0; row < 3; row++) {
        float out = row == 0 ? 1.55f : row == 1 ? 1.15f : 1.0f, rough = row == 2 ? 0.04f : 0.26f;
        for (k = 0; k < 8; k++) {
            ring[row][k][0] = cx + ux[k] * rx * out * (1.0f + rough * noise(seed + row, k, 61));
            ring[row][k][1] = row == 0 ? -40.0f : row == 1 ? top * 0.45f + 16.0f * noise(seed, k, 63) : top;
            ring[row][k][2] = cz + uz[k] * rz * out * (1.0f + rough * noise(seed + row, k, 62));
        }
    }
    for (row = 0; row < 2; row++) {
        for (k = 0; k < 8; k++) {
            float p[4][3];
            for (c = 0; c < 3; c++) {
                p[0][c] = ring[row][k][c], p[1][c] = ring[row][(k + 1) & 7][c];
                p[2][c] = ring[row + 1][k][c], p[3][c] = ring[row + 1][(k + 1) & 7][c];
            }
            rock_face(b, p, seed + row, k);
        }
    }
    /* and across its top: from a jump its inside showed round the piece */
    for (k = 0; k < 8; k += 2) {
        const float centre[3] = { cx, top, cz };
        float p[4][3];
        for (c = 0; c < 3; c++) {
            p[0][c] = centre[c], p[1][c] = ring[2][k][c];
            p[2][c] = ring[2][(k + 2) & 7][c], p[3][c] = ring[2][k + 1][c];
        }
        rock_face(b, p, seed + 3, k);
    }
    for (k = 0; k < 3; k++) {
        boulder(b, cx + (float)(k - 1) * rx * 1.7f, -5.0f, cz + rz * (1.1f + 0.3f * noise(seed, k, 64)), rx * 0.5f,
                rz * 0.4f, 16.0f + 12.0f * fabsf(noise(seed, k, 65)), seed + 10 + k);
    }
}

/* The terrain's cross sections from the roof back to the castle: how deep, where its two sides meet the lava (or the
   buildings), where its two banks are and how high, and the height between them. On the ramp's stretch (ramp 1) the
   banks and the middle are the ramp's own. */
typedef struct {
    float z, foot_l, foot_r, foot_y, bank_l, bank_r, bank_y, mid_y;
    int ramp;
} SECTION;

static const SECTION sections[] = {
    { -1100, -2300, 1900, -110, -1500, 1420, -110, -110, 0 }, /* under the floor's slab */
    { -1520, -2300, 1900, -80, -1420, 1360, -54, -48, 0 },    /* under its last stones, the heap and the beam */
    { -2150, -2300, 1900, -110, -1100, 1150, -56, -52, 0 },
    { -2900, -2000, 1800, -180, -960, 1060, -56, -54, 0 },
    { -3700, -1700, 1650, -260, -860, 1000, -62, -60, 0 },
    { -4550, -1500, 1550, -520, -760, 940, -84, -92, 0 }, /* the block's middle ends: a broken face down into the fire */
    { -5250, -1450, 1550, LAVA_Y, -740, 920, -430, -500, 0 },
    { -6100, -1450, 1650, LAVA_Y, -780, 990, -640, -720, 0 }, /* the neck */
    { -6900, 0, 0, LAVA_Y, 0, 0, 0, 0, 1 },
    { -7700, 0, 0, LAVA_Y, 0, 0, 0, 0, 1 },
    { -8500, 0, 0, LAVA_Y, 0, 0, 0, 0, 1 },
    { -9400, 0, 0, LAVA_Y, 0, 0, 0, 0, 1 },
    { -10400, 0, 0, LAVA_Y, 0, 0, 0, 0, 1 },
    { -11564, 0, 0, LAVA_Y, 0, 0, 0, 0, 1 },
    { -12800, 0, 0, LAVA_Y, 0, 0, 0, 0, 1 },
    { -14100, 0, 0, LAVA_Y, 0, 0, 0, 0, 1 },
    { -14900, -700, 900, LAVA_Y, -500, 700, -500, -700, 0 }, /* its back */
};

enum { SECT = sizeof sections / sizeof sections[0], ACROSS = 11 };

/* the points of a section, from the left foot to the right one */
static void section_points(int j, float out[ACROSS][3]) {
    const SECTION* c = &sections[j];
    float z = c->z, bank_l = c->bank_l, bank_r = c->bank_r, foot_l = c->foot_l, foot_r = c->foot_r;
    float bank_y = c->bank_y, mid_y = c->mid_y;
    int i;
    if (c->ramp) {
        float y = ramp_y(z);
        float l = city_x(RAMP_LEFT, z, 0.2f), r = city_x(RAMP_RIGHT, z, 0.2f);
        /* a lip of rock just past the ramp's left side; the middle stays under its painting */
        bank_l = l - 40.0f, bank_r = r + 40.0f;
        foot_l = l - 640.0f - 180.0f * noise(j, 0, 11);
        /* on the right the street goes on from the painting (street, below): no bank there */
        bank_r = r - 160.0f, foot_r = r - 60.0f;
        bank_y = y + 46.0f, mid_y = y - 46.0f;
    }
    for (i = 0; i < ACROSS; i++) {
        float x, y, rough = 1.0f;
        if (i == 0 || i == ACROSS - 1) {
            x = i ? foot_r : foot_l, y = c->foot_y;
            rough = 0.25f;
        } else if (i == 1 || i == ACROSS - 2) {
            /* between the foot and the bank: a shoulder, so that the flank is broken and not one flat slope */
            float foot = i == 1 ? foot_l : foot_r, bank = i == 1 ? bank_l : bank_r;
            x = bank + (foot - bank) * (0.46f + 0.2f * noise(j, i, 12));
            y = bank_y + (c->foot_y - bank_y) * (0.42f + 0.26f * noise(j, i, 13));
        } else if (i == 2 || i == ACROSS - 3) {
            x = i == 2 ? bank_l : bank_r, y = bank_y;
            rough = 0.7f;
        } else {
            x = bank_l + (bank_r - bank_l) * (float)(i - 2) / (float)(ACROSS - 5);
            y = mid_y;
            if (i == 3 || i == ACROSS - 4) {
                y = (mid_y + bank_y) * 0.5f;
            }
        }
        if (j > 0 && j < SECT - 1) {
            x += rough * 95.0f * noise(j, i, 14);
            if (c->ramp && i > 2 && i < ACROSS - 3) {
                y -= 30.0f * fabsf(noise(j, i, 15)); /* never through the painting */
            } else if (i > 0 && i < ACROSS - 1) {
                y += rough * (c->ramp ? 62.0f : j < 2 ? 14.0f : 66.0f) * noise(j, i, 15);
            }
        }
        out[i][0] = x, out[i][1] = y;
        out[i][2] = z + (j > 0 && j < SECT - 1 && !c->ramp && i > 0 && i < ACROSS - 1 ? 160.0f * noise(j, i, 16) : 0.0f);
    }
}

/* The slabs beside the ramp (pieces of group 12, the disc's x, their undersides) each on a column of rock from the lava */
static void column(BATCH* b, float x0, float x1, float y, float z0, float z1, int seed) {
    float cx = (city_x(x0, z0, 0.2f) + city_x(x1, z0, 0.2f)) * 0.5f, cz = (z0 + z1) * 0.5f;
    float rx = (city_x(x1, z0, 0.2f) - city_x(x0, z0, 0.2f)) * 0.5f, rz = fabsf(z1 - z0) * 0.5f;
    float ring[4][8][3];
    int row, k;
    for (row = 0; row < 4; row++) {
        float up = (float)row / 3.0f;
        float out = 1.34f - 0.42f * up; /* wide in the fire, drawn in under the slab */
        float h = LAVA_Y + (y + 36.0f - LAVA_Y) * up;
        for (k = 0; k < 8; k++) {
            static const float ux[8] = { -1, 0, 1, 1, 1, 0, -1, -1 }, uz[8] = { 1, 1, 1, 0, -1, -1, -1, 0 };
            float n = row == 3 ? 0.05f : 0.2f;
            ring[row][k][0] = cx + ux[k] * rx * out * (1.0f + n * noise(seed + row, k, 21));
            ring[row][k][1] = h + (row == 1 || row == 2 ? 70.0f * noise(seed + row, k, 22) : 0.0f);
            ring[row][k][2] = cz + uz[k] * rz * out * (1.0f + n * noise(seed + row, k, 23));
        }
    }
    for (row = 0; row < 3; row++) {
        for (k = 0; k < 8; k++) {
            int n = (k + 1) & 7, c;
            float p[4][3];
            for (c = 0; c < 3; c++) {
                p[0][c] = ring[row][k][c], p[1][c] = ring[row][n][c];
                p[2][c] = ring[row + 1][k][c], p[3][c] = ring[row + 1][n][c];
            }
            rock_face(b, p, seed + row, k);
        }
    }
}

/* The block's two sides stay at the floor's height as far as the buildings go on, a terrace on each side of the fire
   the castle stands in: from inside the buildings (wall) to a broken edge (lip), and a cliff from the edge down. */
typedef struct {
    float z, wall, lip, y;
} LEDGE;

#define LEDGES 8
static const LEDGE ledges[2][LEDGES] = {
    { { -1520, -2500, -760, -46 },  { -2250, -2500, -640, -26 },  { -3050, -2500, -860, -18 }, { -3900, -2450, -730, -8 },
      { -4800, -2450, -940, -30 },  { -5700, -2500, -860, -22 },  { -6700, -2350, -1190, -64 }, { -7500, -2100, -1480, -240 } },
    { { -1520, 2100, 790, -46 },    { -2250, 2100, 660, -28 },    { -3050, 2100, 880, -20 },   { -3900, 2100, 720, -12 },
      { -4800, 2150, 980, -34 },    { -5700, 2300, 930, -24 },    { -6700, 2250, 1260, -66 },  { -7500, 2000, 1540, -250 } },
};

static void terrace(BATCH* b, int side) {
    static float pt[2][6][3];
    float out = side ? 1.0f : -1.0f;
    int i, j, k;
    for (j = 0; j < LEDGES; j++) {
        float(*prev)[3] = pt[(j + 1) & 1];
        float(*next)[3] = pt[j & 1];
        const LEDGE* l = &ledges[side][j];
        for (i = 0; i < 6; i++) {
            /* across: two points inside the top, the lip, then down the cliff to the lava */
            static const float in[6] = { 0.0f, 0.55f, 1.0f, 1.0f, 1.0f, 1.0f };
            static const float down[6] = { 0.0f, 0.0f, 0.0f, 0.22f, 0.6f, 1.0f };
            static const float step[6] = { 0.0f, 0.0f, 0.0f, 40.0f, -30.0f, 90.0f };
            float* p = next[i];
            p[0] = l->wall + (l->lip - l->wall) * in[i];
            p[1] = l->y + (LAVA_Y - l->y) * down[i];
            p[2] = l->z;
            p[0] -= out * step[i];
            if (i) {
                p[0] += 75.0f * noise(side * 40 + j, i, 31);
                p[1] += (i < 3 ? 26.0f : i < 5 ? 80.0f : 0.0f) * noise(side * 40 + j, i, 32);
                p[2] += j ? 150.0f * noise(side * 40 + j, i, 33) : 0.0f;
            }
        }
        if (j) {
            for (i = 0; i < 5; i++) {
                float p[4][3];
                for (k = 0; k < 3; k++) {
                    p[0][k] = prev[i][k], p[1][k] = prev[i + 1][k], p[2][k] = next[i][k], p[3][k] = next[i + 1][k];
                }
                rock_face(b, p, 300 + side * 40 + j, i);
            }
        }
    }
}

/* The left bank of the fire the ramp crosses. Its painting and the slabs hung beside it end in ruled edges; from the
   outermost painted thing of that side the rock falls, broken, to the lava, out toward its buildings. x is the disc's. */
typedef struct {
    float z, x, y, reach;
} SHORE;

#define SHORES 10
static const SHORE shores[SHORES] = {
    { -6500, -800, -900, 420 },  { -7700, -850, -640, 620 },  { -8600, -860, -470, 760 },  { -9600, -810, -200, 820 },
    { -10500, -800, -90, 800 },  { -11400, -890, 120, 950 },  { -12200, -900, 380, 1100 }, { -12900, -880, 440, 1100 },
    { -13600, -810, 420, 900 },  { -14400, -760, 300, 500 },
};

static void shore(BATCH* b) {
    static float pt[2][5][3];
    int i, j, k;
    for (j = 0; j < SHORES; j++) {
        float(*prev)[3] = pt[(j + 1) & 1];
        float(*next)[3] = pt[j & 1];
        const SHORE* h = &shores[j];
        float edge = city_x(h->x, h->z, 0.2f);
        for (i = 0; i < 5; i++) {
            /* from just under the painted edge: a rim over it, two ledges and the foot */
            static const float reach[5] = { -0.12f, 0.08f, 0.38f, 0.66f, 1.0f };
            static const float down[5] = { 0.05f, -0.04f, 0.3f, 0.62f, 1.0f };
            float* p = next[i];
            p[0] = edge - h->reach * reach[i];
            p[1] = h->y + (LAVA_Y - h->y) * down[i];
            p[2] = h->z;
            if (i) {
                p[0] += (i == 1 ? 50.0f : 150.0f) * noise(j, i, 51);
                p[1] += (i == 1 ? 45.0f : i < 4 ? 110.0f : 0.0f) * noise(j, i, 52);
                p[2] += 170.0f * noise(j, i, 53);
            }
        }
        if (j) {
            for (i = 0; i < 4; i++) {
                float p[4][3];
                for (k = 0; k < 3; k++) {
                    p[0][k] = prev[i][k], p[1][k] = prev[i + 1][k], p[2][k] = next[i][k], p[3][k] = next[i + 1][k];
                }
                rock_face(b, p, 700 + j, i);
            }
        }
    }
}

/* The street of fire. The disc's painted ramp (model 37 group 12) is a strip with a ruled right side, and between it and
   the house on the right the flat sheet of fire far below showed as an empty red band. The same street goes on from that
   side to the buildings: the ramp's own plane (ramp_y), its painting mirrored at the seam (the same coordinates and
   colours along the edge, so there is none to see). It is broken across by a chasm that opens from the old edge toward the
   house: the near part sags into it, the far one stands up with its broken face and the fire in it, and the street goes
   on to the ramp's far end. */
#define RAMP_NEAR_Z (-6086.0f)
#define RAMP_NECK_Z (-11564.0f)
#define RAMP_FAR_Z (-14089.0f)
#define CHASM_Z (-10350.0f)

/* a side of the ramp (the disc's x) as it is drawn: straight between the ramp's three rows of vertices, spread */
static float ramp_side(float x, float z) {
    float z0 = z > RAMP_NECK_Z ? RAMP_NEAR_Z : RAMP_NECK_Z, z1 = z > RAMP_NECK_Z ? RAMP_NECK_Z : RAMP_FAR_Z;
    float a = city_x(x, z0, 0.2f);
    return a + (city_x(x, z1, 0.2f) - a) * (z - z0) / (z1 - z0);
}

enum { ST_ROWS = 11, ST_COLS = 9, ST_NEAR_LIP = 5 };

/* the ramp's colour at its right edge (side) and in its middle (else), as on the disc's vertices */
static uint32_t street_argb(float z, float inward, float k) {
    float t = z > RAMP_NECK_Z ? (RAMP_NEAR_Z - z) / (RAMP_NEAR_Z - RAMP_NECK_Z) : (RAMP_NECK_Z - z) / (RAMP_NECK_Z - RAMP_FAR_Z);
    int far = z <= RAMP_NECK_Z;
    float er = far ? 255.0f + (250.0f - 255.0f) * t : 198.0f + (255.0f - 198.0f) * t;
    float eg = far ? 159.0f + (149.0f - 159.0f) * t : 159.0f;
    float eb = far ? 159.0f + (102.0f - 159.0f) * t : 140.0f + (159.0f - 140.0f) * t;
    float mg = far ? 223.0f + (255.0f - 223.0f) * t : 255.0f + (223.0f - 255.0f) * t;
    float mb = far ? 223.0f + (191.0f - 223.0f) * t : 255.0f + (223.0f - 255.0f) * t;
    return shade(er + (255.0f - er) * inward, eg + (mg - eg) * inward, eb + (mb - eb) * inward, k);
}

static void street(int* obj, BATCH* b) {
    static const float depth[ST_ROWS] = { RAMP_NEAR_Z, -6900.0f, -7700.0f, -8500.0f, -9300.0f, -10050.0f,
                                          -10720.0f,   RAMP_NECK_Z, -12300.0f, -13100.0f, RAMP_FAR_Z };
    /* out from the ramp's edge: the house (building 35) begins about 1200 out, the rest runs under and behind it */
    static const float out[ST_COLS] = { 0.0f, 210.0f, 450.0f, 720.0f, 1020.0f, 1400.0f, 1950.0f, 2800.0f, 3900.0f };
    static NL_PV v[ST_ROWS * ST_COLS];
    static uint16_t tri[(ST_ROWS - 1) * (ST_COLS - 1) * 6];
    int r, c, n = 0;
    for (r = 0; r < ST_ROWS; r++) {
        int lip = r == ST_NEAR_LIP || r == ST_NEAR_LIP + 1;
        for (c = 0; c < ST_COLS; c++) {
            NL_PV* a = &v[r * ST_COLS + c];
            float open = out[c] < 700.0f ? out[c] / 700.0f : 1.0f; /* the chasm closes at the old edge */
            float z = depth[r], y, edge, width, inward;
            if (lip) {
                /* it runs off slanting toward the far end, ragged: not a ruled line across the street */
                z = CHASM_Z + (z - CHASM_Z) * open - 0.3f * (out[c] < 1500.0f ? out[c] : 1500.0f) + 260.0f * open * noise(r, c, 91);
            } else if (c && r && r < ST_ROWS - 1 && depth[r] != RAMP_NECK_Z) {
                z += 150.0f * noise(r, c, 92);
            }
            edge = ramp_side(RAMP_RIGHT, z);
            width = edge - ramp_side(RAMP_LEFT, z);
            a->x = edge + out[c] + (c ? 70.0f * noise(r, c, 93) : 0.0f);
            y = ramp_y(z) + (c ? 34.0f * noise(r, c, 94) : 0.0f);
            if (r == ST_NEAR_LIP) {
                y -= 230.0f * open;
            } else if (r == ST_NEAR_LIP - 1) {
                y -= 80.0f * open;
            } else if (r == ST_NEAR_LIP + 1) {
                y += 60.0f * open;
            }
            a->y = y, a->z = z;
            a->u = 1.0f + (a->x - edge) / width;
            a->v = z > RAMP_NECK_Z ? (RAMP_NEAR_Z - z) / (RAMP_NEAR_Z - RAMP_NECK_Z)
                                   : 1.0f - 0.615f * (RAMP_NECK_Z - z) / (RAMP_NECK_Z - RAMP_FAR_Z);
            inward = (a->u - 1.0f) * 2.0f;
            /* the new ground's own broken light; none at the seam */
            a->argb = street_argb(z, inward > 1.0f ? 1.0f : inward, c ? 0.93f - 0.11f * fabsf(noise(r, c, 97)) : 1.0f);
        }
    }
    for (r = 0; r < ST_ROWS - 1; r++) {
        for (c = 0; c < ST_COLS - 1 && r != ST_NEAR_LIP; c++) {
            uint16_t a = (uint16_t)(r * ST_COLS + c), d = (uint16_t)(a + ST_COLS);
            tri[n++] = a, tri[n++] = (uint16_t)(a + 1), tri[n++] = d;
            tri[n++] = d, tri[n++] = (uint16_t)(a + 1), tri[n++] = (uint16_t)(d + 1);
        }
    }
    nlObjPutMesh(obj, 12, v, ST_ROWS * ST_COLS, tri, n / 3, NL_UV_MIRROR | NL_MESH_VTXCOL, NULL);

    /* The chasm's two faces: a crust of broken stone, and under it the painting's brightest part, the fire that the
       crack goes down into. */
    for (r = ST_NEAR_LIP; r <= ST_NEAR_LIP + 1; r++) {
        for (c = 0; c < ST_COLS - 1; c++) {
            const NL_PV* a = &v[r * ST_COLS + c];
            const NL_PV* d = a + 1;
            float open_a = out[c] < 700.0f ? out[c] / 700.0f : 1.0f;
            float open_d = out[c + 1] < 700.0f ? out[c + 1] / 700.0f : 1.0f;
            int far = r > ST_NEAR_LIP;
            float crust_a = (110.0f + 70.0f * fabsf(noise(r, c, 95))) * open_a;
            float crust_d = (110.0f + 70.0f * fabsf(noise(r, c + 1, 95))) * open_d;
            float deep_a = (far ? 520.0f : 200.0f) * open_a, deep_d = (far ? 520.0f : 200.0f) * open_d;
            const float crust[4][3] = { { a->x, a->y - crust_a, a->z }, { d->x, d->y - crust_d, d->z },
                                        { a->x, a->y, a->z },           { d->x, d->y, d->z } };
            const float fire[4][3] = { { a->x, a->y - deep_a, a->z + 40.0f * open_a },
                                       { d->x, d->y - deep_d, d->z + 40.0f * open_d },
                                       { a->x, a->y - crust_a, a->z },
                                       { d->x, d->y - crust_d, d->z } };
            float u0 = c & 1 ? 0.62f : 0.30f, u1 = c & 1 ? 0.30f : 0.62f;
            quad(b, skins[SKIN_STONE].grp, crust, 0.47f, 0.30f, 0.91f, 0.42f, 0xff582018u, 0xffc87040u);
            quad(b, 12, fire, u0, 0.06f, u1, 0.50f, 0xffffe0a0u, 0xff801c0cu);
            {
                /* the edge of the street itself, scorched and split, just over the surface on its side of the crack */
                float back = far ? -1.0f : 1.0f;
                float wa = (90.0f + 150.0f * fabsf(noise(r, c, 98))) * open_a;
                float wd = (90.0f + 150.0f * fabsf(noise(r, c + 1, 98))) * open_d;
                /* from the lip itself (no slit under it), rising a little off the street further in */
                const float rim[4][3] = { { a->x, a->y + 1.0f, a->z },
                                          { d->x, d->y + 1.0f, d->z },
                                          { a->x, a->y + 12.0f, a->z + back * wa },
                                          { d->x, d->y + 12.0f, d->z + back * wd } };
                quad(b, skins[SKIN_STONE].grp, rim, 0.47f, 0.55f, 0.91f, 0.70f, 0xff6c2814u, 0xffe8904cu);
            }
        }
    }

    /* the broken outer side and far end, falling to the fire */
    for (r = 0; r < ST_ROWS - 1; r++) {
        const NL_PV* a = &v[r * ST_COLS + ST_COLS - 1];
        const NL_PV* d = a + ST_COLS;
        const float side[4][3] = { { a->x + 200.0f, LAVA_Y, a->z }, { d->x + 200.0f, LAVA_Y, d->z },
                                   { a->x, a->y, a->z },            { d->x, d->y, d->z } };
        rock_face(b, side, 900 + r, 0);
    }
    for (c = 0; c < ST_COLS - 1; c++) {
        const NL_PV* a = &v[(ST_ROWS - 1) * ST_COLS + c];
        const NL_PV* d = a + 1;
        float ha = 90.0f + 110.0f * fabsf(noise(c, 0, 96)), hd = 90.0f + 110.0f * fabsf(noise(c + 1, 0, 96));
        const float end[4][3] = { { a->x, a->y - 40.0f, a->z },
                                  { d->x, d->y - 40.0f, d->z },
                                  { a->x, a->y + (c ? ha : 0.0f), a->z - 60.0f },
                                  { d->x, d->y + hd, d->z - 60.0f } };
        rock_face(b, end, 920 + c, 1);
    }
}

/* The corner visible by the bent lamp is the raised left lip of the street (37.12).
   Continue its exposed edge under the building using the same projected endpoints, UVs and vertex colours. */
static void street_left(int* obj) {
    NL_PV v[] = {
        { -907.654f, 249.923f, -11442.945f, 0.267578f, 0.712891f, 0xfffa6235u },
        { -907.654f, 490.726f, -12681.769f, 0.365234f, 0.822266f, 0xffffffffu },
        { -1340.0f, 216.000f, -11449.761f, 0.474300f, 0.659800f, 0xffffd997u },
        { -1340.0f, 455.664f, -12688.584f, 0.566400f, 0.777300f, 0xfffffbecu },
        { -2450.0f, 12.412f, -11489.113f, 0.541000f, 0.544900f, 0xffffd598u },
        { -2450.0f, 253.214f, -12727.936f, 0.646500f, 0.642600f, 0xfffbe2c4u },
        { -907.654f, 12.412f, -11489.112f, 0.255900f, 0.623000f, 0xffddddddu },
        { -1340.0f, 12.412f, -11489.112f, 0.410000f, 0.582500f, 0xffffd598u }
    };
    static const uint16_t tri[] = {
        0, 1, 2, 2, 1, 3, 2, 3, 4, 4, 3, 5, /* top */
        0, 2, 6, 6, 2, 7, 7, 2, 4           /* face visible in a jump */
    };
    int i;
    for (i = 0; i < 8; ++i) {
        v[i].x = city_x(v[i].x, v[i].z, 0.2f);
    }
    nlObjPutMesh(obj, 12, v, 8, tri, 7, NL_UV_CLAMP | NL_MESH_VTXCOL, NULL);
}

static void ground(int* obj) {
    static const float slabs[][5] = { /* x0, x1, underside, near z, far z */
        { -908, -33, 12, -11443, -12728 },   { -872, -249, -715, -7725, -8362 }, { -796, -421, -318, -9767, -10435 },
    };
    /* loose stones on the block: x, z, its foot, half width, half depth, height. Low in the middle, where the view goes on. */
    static const float stones[][6] = {
        { -660, -1360, -105, 190, 150, 94 },   { -1240, -1420, -105, 170, 130, 120 },  { 1020, -1400, -105, 190, 140, 130 },
        { 240, -1750, -95, 120, 100, 72 },     { -420, -2350, -105, 210, 170, 80 },    { 130, -2950, -130, 170, 150, 74 },
        { -90, -3900, -200, 200, 170, 76 },    { 560, -2150, -100, 230, 190, 90 },     { -1160, -1980, -70, 280, 230, 120 },
        { -1560, -2700, -60, 330, 300, 230 },  { -1020, -3400, -50, 230, 210, 92 },    { -1500, -4300, -50, 300, 260, 180 },
        { -1180, -5300, -50, 260, 240, 100 },  { -1800, -5900, -50, 380, 320, 210 },   { 1180, -1850, -70, 250, 220, 112 },
        { 1520, -2700, -60, 300, 300, 220 },   { 1040, -3500, -50, 240, 210, 96 },     { 1440, -4200, -50, 290, 280, 180 },
        { 1240, -5200, -50, 250, 230, 96 },    { 1800, -6100, -70, 360, 320, 190 },
    };
    static float pt[2][ACROSS][3];
    static BATCH b;
    int i, j, k;
    b.obj = obj;
    b.nv = b.ntri = 0;
    b.grp = -1;
    section_points(0, pt[0]);
    for (j = 1; j < SECT; j++) {
        float(*prev)[3] = pt[(j - 1) & 1];
        float(*next)[3] = pt[j & 1];
        section_points(j, next);
        for (i = 0; i + 1 < ACROSS; i++) {
            float p[4][3];
            for (k = 0; k < 3; k++) {
                p[0][k] = prev[i][k], p[1][k] = prev[i + 1][k], p[2][k] = next[i][k], p[3][k] = next[i + 1][k];
            }
            rock_face(&b, p, j, i);
        }
    }
    for (i = 0; i < (int)(sizeof slabs / sizeof slabs[0]); i++) {
        const float* s = slabs[i];
        column(&b, s[0], s[1], s[2], s[3], s[4], i == 0 ? 114 : i == 1 ? 121 : 135); /* each its own rough shape */
    }
    for (i = 0; i < (int)(sizeof stones / sizeof stones[0]); i++) {
        const float* s = stones[i];
        boulder(&b, s[0], s[2], s[1], s[3], s[4], s[5], 200 + i);
    }
    terrace(&b, 0);
    terrace(&b, 1);
    shore(&b);
    /* End the rubble just before z -10300. Farther blocks poke through the raised corner by the lamp. */
    for (j = 0; j < 8; j++) {
        float z = -6900.0f - 430.0f * (float)j;
        float x = city_x(RAMP_LEFT, z, 0.2f) - 60.0f + 110.0f * noise(j, 0, 41);
        boulder(&b, x, ramp_y(z) - 20.0f, z + 130.0f * noise(j, 0, 42), 170.0f + 80.0f * noise(j, 0, 43), 230.0f,
                130.0f + 90.0f * noise(j, 0, 44), 500 + j * 2);
    }
    for (j = 0; j < 7; j++) {
        float l = city_x(RAMP_LEFT, -14089.0f, 0.2f), r = city_x(RAMP_RIGHT, -14089.0f, 0.2f);
        boulder(&b, l + (r - l) * ((float)j + 0.5f) / 7.0f, 440.0f, -14060.0f + 90.0f * noise(j, 2, 45),
                (r - l) / 13.0f, 150.0f, 110.0f + 80.0f * noise(j, 2, 46), 600 + j);
    }
    pedestal(&b, -978.0f, -322.0f, 40.0f, 70.0f, 66.0f, 800);  /* the beam */
    pedestal(&b, -948.0f, -575.0f, 42.0f, 80.0f, 34.0f, 801);  /* the stones behind it */
    pedestal(&b, -920.0f, -668.0f, 42.0f, 48.0f, 26.0f, 802);
    street(obj, &b);
    street_left(obj);
    flush(&b);
}

static void fire_before(int stage, int list, int ord, int* obj) {
    static const float k = 0.2f;
    if (stage != BURNING_CITY) {
        return;
    }
    if (list == -1 && ord == 0) {
        /* the rubble: the heap on the left and the floor the fighters stand on */
        nlObjReplaceGroup(obj, 0, rubble, (void*)&k);
        nlObjReplaceGroup(obj, 1, floor_fn, NULL);
    } else if (list >= 0 && cvs2_is_model(obj, 1)) {
        nlObjReplaceGroup(obj, 0, slide, &scroll_u);
    } else if (list >= 0 && cvs2_is_model(obj, 36)) {
        nlObjReplaceGroup(obj, 0, picture, NULL);
    } else if (list >= 0 && cvs2_is_model(obj, 37)) {
        city(obj);
    }
}

static void fire_draw(int stage, int list, int ord, int* obj) {
    if (stage != BURNING_CITY) {
        return;
    }
    if (list == -1 && ord == 0) {
        floor_on(obj);
        heap_caps(obj);
    } else if (list >= 0 && cvs2_is_model(obj, 36)) {
        towers(obj);
    } else if (list >= 0 && cvs2_is_model(obj, 37)) {
        far_sea(obj);
        under_city(obj);
        ground(obj);
        footing(obj);
        buildings(obj);
    } else if (list >= 0 && cvs2_is_model(obj, 1)) {
        nlObjPutGroupFn(obj, 0, NULL, skirt, &scroll_u);
    }
}

/* black above, the dull orange of the burning horizon below */
static const STAGE_BACKDROP fire_backdrops[] = { { BURNING_CITY, 0xff000000u, 0xff501808u } };

const STAGE_FILL fill_fire = { NULL, 0, fire_backdrops, 1, fire_before, fire_draw };
