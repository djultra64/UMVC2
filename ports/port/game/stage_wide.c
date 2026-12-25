/*
 * stage_wide.c  The fight's stages in 16:9: what the stage draws past its old 640 edges
 *
 * Linked into the front program, not the game's relocatable (it keeps no game data, and the game's data layout
 * stays as it was): src/disp.c (HOST_PORT) calls it with the values it needs. Drawing only, nothing it does
 * feeds back into the game, except the test aids of a MVC2_STAGE_DEBUG build (cmake -DMVC2_STAGE_DEBUG=ON), which
 * put the fighters where a test wants them; a normal build has none of them.
 */

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "naomi_host.h"
#include "stage_fill.h"
#include "stage_mods.h"

static int ordinal[16];
static float cur_eye[3];   /* the camera this frame: x for the rows' gates */
#define cur_eye_x cur_eye[0]
static int cur_stage = -1;
static unsigned stage_frame;   /* the frame a fight's stage last said it is drawing */

/* The stages' families (stage_fill_*.c) each have their rows, backdrop and functions; what is here are the all-stages row
   and the stages that are done: the ship (0, 9; its night's sea in stage_fill_ship.c), the abyss (8), the clock tower (6, 15, further down). */
static const STAGE_FILL* const fills[] = { &fill_desert, &fill_factory, &fill_carnival, &fill_swamp, &fill_cave, &fill_river, &fill_ship,
    &fill_kinderdijk, &fill_barentsburg, &fill_newyork, &fill_osaka, &fill_osakastorm, &fill_fire, &fill_cvs2training, &fill_shanghai, &fill_nairobi, &fill_london };
#define NFILLS ((int)(sizeof fills / sizeof fills[0]))

void stage_fill_eye(float eye[3]) {
    memcpy(eye, cur_eye, sizeof cur_eye);
}

/* Redistribute the original anchors about the centre. Half linear spacing
   plus an exponential ramp keeps a useful gap near x=0. Beyond the last
   anchor, translate the whole end by the same amount to preserve its shape.
   This must never depend on the camera or on the current animation frame. */
float host_stage_layout_x(float x, float span, float extra) {
    float a = fabsf(x);
    float t = a < span ? a / span : 1.0f;
    float delta = extra * (0.5f * t + 0.5f * (exp2f(t) - 1.0f));
    return x < 0.0f ? x - delta : x + delta;
}

#ifdef MVC2_STAGE_DEBUG
extern const int* nl_dbg_obj;
extern int nl_dbg_group, nl_dbg_group_hi;
extern const void* nl_dbg_tex_ptr(unsigned index);   /* nl_tex.c: the renderer's texture of a group's texture index (rdlog's tex%p) */

/* MVC2_SIDEFILL=0: no extra draws at all (to compare with the picture as the game makes it) */
static int fill_on(void) {
    static int on = -1;
    if (on < 0) {
        const char* e = getenv("MVC2_SIDEFILL");
        on = e == NULL || atoi(e) != 0;
    }
    return on;
}
#else
#define fill_on() 1
#endif

/* The game passes 11 (Training) for every stage from outside; a stage of a disc image (its CvS2 index is its kind less one)
   has its own rows, under 32 and that index. */
#define STAGE_DISC(kind) (32 + (kind) - 1)
#define STAGE_AOMORI STAGE_DISC(STAGE_KIND_AOMORI)
#define STAGE_KINDERDIJK STAGE_DISC(STAGE_KIND_KINDERDIJK)
#define STAGE_BARENTSBURG STAGE_DISC(STAGE_KIND_BARENTSBURG)
#define STAGE_NEW_YORK STAGE_DISC(STAGE_KIND_NEW_YORK)
static int wide_id(int stage) {
    int kind = stage == 11 ? host_stage_kind() : 0;
    return kind ? STAGE_DISC(kind) : stage;
}

static unsigned aomori_rowno;       /* next animated row of the crowd this frame */

void host_stage_frame(int stage, float eye_x, float eye_y, float eye_z, float left, float right, float* x1, float* x2, int stage_drawn) {
    stage = wide_id(stage);
    cur_eye[0] = eye_x, cur_eye[1] = eye_y, cur_eye[2] = eye_z;
    cur_stage = stage;
    stage_frame = host_frame();
    {
        /* the side backdrop goes in first, before anything else is drawn this frame, so nothing real is ever covered by it */
        extern float nl_back_z;
        extern void nlStageBackdrop(float z);
        /* only in a frame that draws the stage: the flash and the hyper background are black all across */
        if (stage_drawn) {
            nlStageBackdrop(nl_back_z);
        }
    }
    memset(ordinal, 0, sizeof ordinal);
    aomori_rowno = 0;
#ifdef MVC2_STAGE_DEBUG
    {
        static int every = -1, place_read;
        static const char* place;
        if (!place_read) {
            place = getenv("MVC2_TESTX");
            place_read = 1;
        }
        /* MVC2_TESTX=frame:x1:x2,...: a test run puts both fighters at those x from that frame on (the camera follows
           them to its end: the walls, at stage_left/right +-320 for the eye), to take shots at a stage's corners */
        if (place != NULL) {
            const char* p = place;
            unsigned f;
            float a, b;
            int n, hit = 0;
            float ha = 0, hb = 0;
            while (sscanf(p, "%u:%f:%f%n", &f, &a, &b, &n) == 3) {
                if (host_frame() >= f) {
                    hit = 1, ha = a, hb = b;
                }
                p += n;
                if (*p == ',') {
                    p++;
                }
            }
            if (hit) {
                *x1 = ha;
                *x2 = hb;
            }
        }
        /* MVC2_TESTY=frame:y,...: from that frame on both fighters are put at that height (the floor is 0; a super jump's
           top is about 300), so the camera follows as in a jump; the game's own pull on them (gravity) acts between frames. */
        {
            static const char* heights;
            static int heights_read;
            if (!heights_read) {
                heights = getenv("MVC2_TESTY");
                heights_read = 1;
            }
            if (heights != NULL) {
                const char* p = heights;
                unsigned f;
                float y;
                int n, hit = 0;
                float hy = 0;
                while (sscanf(p, "%u:%f%n", &f, &y, &n) == 2) {
                    if (host_frame() >= f) {
                        hit = 1, hy = y;
                    }
                    p += n;
                    if (*p == ',') {
                        p++;
                    }
                }
                if (hit) {
                    x1[1] = hy;
                    x2[1] = hy;
                }
            }
        }
        /* MVC2_CAMLOG=n: every n frames of a fight the camera, to check where a test shot is taken from */
        if (every < 0) {
            const char* e = getenv("MVC2_CAMLOG");
            every = e != NULL ? atoi(e) : 0;
        }
        if (every > 0 && host_frame() % (unsigned)every == 0) {
            host_log("cam f=%u stage=%d eye=(%.1f %.1f %.1f) stage_left=%.0f stage_right=%.0f", host_frame(), stage, eye_x,
                     eye_y, eye_z, left, right);
        }
    }
#else
    (void)eye_x, (void)eye_y, (void)eye_z, (void)left, (void)right, (void)x1, (void)x2;
#endif
}

/* a disc stage's model by its place in its file (the works' order in a list changes when one blinks), -1 if none */
static int disc_model_index(const void* obj) {
    const uint32_t* file = (const uint32_t*)host_stage_models();
    int k, n = host_stage_model_count();
    for (k = 0; file != NULL && k < n; k++) {
        if ((uintptr_t)obj == file[4 + k]) {
            return k;
        }
    }
    return -1;
}

#ifdef MVC2_STAGE_DEBUG
/* a model's real extent: its vertices (a group's primitives: a header word, a count, 32-byte vertices with bit 0 of x
   set, or 8-byte references back; a triangle primitive has 3 per count) */
/* MVC2_VTXDUMP=n: with MVC2_STAGEDUMP, the vertices (x y z) of the list 5 place n's model, to place a stretch by */
static void vertex_dump(const int* obj) {
    const unsigned char* p = (const unsigned char*)obj + 24;
    while (*(const int*)p != 0) {
        const unsigned char *prim = p + 80, *end = prim + *(const int*)(p + 76);
        while (prim < end && *(const int*)prim > 0) {
            int head = *(const int*)prim, cnt = *(const int*)(prim + 4) * (head & 8 ? 3 : 1);
            prim += 8;
            while (cnt-- > 0) {
                if (*(const int*)prim & 1) {
                    float v[3];
                    memcpy(v, prim, sizeof v);
                    host_log("vtx %.0f %.0f %.0f", v[0], v[1], v[2]);
                    prim += 32;
                } else {
                    prim += 8;
                }
            }
        }
        p += 80 + *(const int*)(p + 76);
    }
}

static int model_extent(const int* obj, float lo[3], float hi[3], int dump) {
    const unsigned char* p = (const unsigned char*)obj + 24;
    int n = 0, k;
    for (k = 0; k < 3; k++) {
        lo[k] = 1e30f, hi[k] = -1e30f;
    }
    while (*(const int*)p != 0 && n < 4096) {
        const unsigned char *prim = p + 80, *end = prim + *(const int*)(p + 76);
        float glo = 1e30f, ghi = -1e30f, zlo = 1e30f, zhi = -1e30f, ylo = 1e30f, yhi = -1e30f;
        while (prim < end && *(const int*)prim > 0) {
            int head = *(const int*)prim, cnt = *(const int*)(prim + 4) * (head & 8 ? 3 : 1);
            prim += 8;
            while (cnt-- > 0) {
                if (*(const int*)prim & 1) {
                    float v[3];
                    memcpy(v, prim, sizeof v);
                    for (k = 0; k < 3; k++) {
                        lo[k] = v[k] < lo[k] ? v[k] : lo[k];
                        hi[k] = v[k] > hi[k] ? v[k] : hi[k];
                    }
                    glo = v[0] < glo ? v[0] : glo;
                    ghi = v[0] > ghi ? v[0] : ghi;
                    zlo = v[2] < zlo ? v[2] : zlo;
                    zhi = v[2] > zhi ? v[2] : zhi;
                    ylo = v[1] < ylo ? v[1] : ylo;
                    yhi = v[1] > yhi ? v[1] : yhi;
                    prim += 32;
                } else {
                    prim += 8;
                }
            }
        }
        if (dump) {
            host_log("  group %d tex %d tcw %x rdtex %p lighting %d head %x x %.0f..%.0f y %.0f..%.0f z %.0f..%.0f", n, *(const int*)(p + 32),
                     *(const unsigned*)(p + 12) & 0x1FFFFFu, nl_dbg_tex_ptr(*(const unsigned*)(p + 12) & 0x1FFFFFu),
                     (int)(signed char)p[36], *(const unsigned*)p, glo, ghi, ylo, yhi, zlo, zhi);
        }
        p += 80 + *(const int*)(p + 76);
        n++;
    }
    return n;
}
#endif

#ifdef MVC2_STAGE_DEBUG
/* MVC2_FNTEST=mode:group[:arg] tries nl_stage.h's draws on the stage's own model (list -1), for whoever writes a stage file:
   1 the group is hidden; 2 it is replaced by a copy stretched in x by arg (default 1.3) about x 0; 3 that copy drawn in
   addition, moved arg (default 400) in x; 4 a made mesh in the group's material, two triangles at x 600..1000, y 0..300, z 0
   (texture repeats arg times, default 1); 5 as 4 clamped (uv 0..2: the second half is the edge texel) */
typedef struct {
    int mode, grp;
    float arg;
} FNTEST;

static const FNTEST* fntest(void) {
    static FNTEST t;
    static int read;
    if (!read) {
        const char* e = getenv("MVC2_FNTEST");
        read = 1;
        if (e != NULL && sscanf(e, "%d:%d:%f", &t.mode, &t.grp, &t.arg) >= 2) {
            read = 2;
        }
    }
    return read == 2 ? &t : NULL;
}

static void fn_stretch(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb;
    pos[0] *= *(float*)user;
}

static void fn_move(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb;
    pos[0] += *(float*)user;
}

static void fntest_before(int list, int* obj) {
    const FNTEST* t = fntest();
    static float k;
    if (t == NULL || list != -1) {
        return;
    }
    k = t->mode == 2 && t->arg != 0 ? t->arg : 1.3f;
    if (t->mode == 1) {
        nlObjHideGroup(obj, t->grp);
    } else if (t->mode == 2) {
        nlObjReplaceGroup(obj, t->grp, fn_stretch, &k);
    }
}

static void fntest_draw(int list, int* obj) {
    const FNTEST* t = fntest();
    static float k;
    if (t == NULL || list != -1) {
        return;
    }
    if (t->mode == 3) {
        k = t->arg != 0 ? t->arg : 400.0f;
        nlObjPutGroupFn(obj, t->grp, NULL, fn_move, &k);
    } else if (t->mode == 4 || t->mode == 5) {
        float r = t->mode == 5 ? 2.0f : (t->arg != 0 ? t->arg : 1.0f);
        NL_PV v[4] = { { 600, 0, 0, 0, r, 0xffffffffu }, { 1000, 0, 0, r, r, 0xffffffffu }, { 600, 300, 0, 0, 0, 0xffffffffu },
                       { 1000, 300, 0, r, 0, 0xffffffffu } };
        uint16_t tri[6] = { 0, 1, 2, 2, 1, 3 };
        nlObjPutMesh(obj, t->grp, v, 4, tri, 2, t->mode == 5 ? NL_UV_CLAMP : NL_UV_GROUP, NULL);
    }
}
#endif

/* Clock tower. The left edge of the distant town at z -15434 is visible on the way up past the roofs.
   Keep the end behind the castle fixed and carry the other end past the widest view (x -9500). */
static void town_edge(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    if (pos[0] < -8000.0f) {
        pos[0] = -9800.0f;
    }
}

#ifdef MVC2_STAGE_DEBUG
static int pieces_on(void) {     /* MVC2_PIECES=0: without the added pieces (to compare) */
    const char* e = getenv("MVC2_PIECES");
    return e == NULL || atoi(e) != 0;
}
#else
#define pieces_on() 1
#endif

/* The star field and the distant skyline are less than one percent apart.
   On a 16-bit depth buffer the sky can win their depth test in a jump.
   Move each star along its view ray, preserving its exact screen position. */
static void aomori_sky(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    for (int k = 0; k < 3; k++) {
        pos[k] = 2.0f * pos[k] - cur_eye[k];
    }
}

/* Leave the centre boards unchanged. Keep the rail and deck connected at
   their shared x, distributing the extra width over the remaining boards. */
static void aomori_deck(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    float a = fabsf(pos[0]);
    (void)i, (void)uv, (void)argb, (void)user;
    if (a > 215.0f) {
        float edge = pos[0] < 0 ? 819.0f : 684.0f;
        pos[0] = copysignf(215.0f + stage_layout_x(a - 215.0f, edge - 215.0f, 1700.0f - edge), pos[0]);
    }
}

static void aomori_shadow(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    pos[0] -= STAGE_AOMORI_BARREL_OFFSET;
}

/* Fold the original one-sided wave panel flat into its bottom seam. The rest
   of this group (deck, lanterns and signs) must keep the original draw order. */
static void aomori_panel(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    if (pos[1] > 810.0f) {
        pos[0] = pos[2] > 900 ? -560.937f : pos[2] < -900 ? -387.500f : -477.604f;
        pos[1] = 438.789f;
        pos[2] = pos[2] > 900 ? 969.676f : pos[2] < -900 ? -1037.641f : 5.199f;
    }
}

/* Continue the wave fabric around the back of the turning float. The lower
   edge sits below the deck, the upper one folds in under the warrior's belt.
   Both ends meet the inside edge so the camera can look down into a turn. */
static void aomori_skirt(int* obj) {
    static const float ribs[][3] = {
        { 145, 1030, 440 }, { -130, 1020, 550 }, { -350, 940, 605 }, { -480, 800, 650 },
        { -525, 600, 680 }, { -540, 390, 706 }, { -535, 175, 720 }, { -510, -40, 725 },
        { -485,-255, 715 }, { -455,-465, 695 }, { -410,-640, 665 }, { -345,-795, 630 },
        { -235,-905, 590 }, {  -60,-980, 540 }, {  145,-995, 440 }
    };
    enum { N = sizeof ribs / sizeof ribs[0] };
    NL_PV side[2 * N], top[2 * N];
    for (int i = 0; i < N; i++) {
        float x = ribs[i][0], z = ribs[i][1], y = ribs[i][2];
        float u = 0.006f + 0.325f * (float)i / (N - 1);
        float fold = (i & 1) ? 0.04f : 0.0f;
        side[2 * i] = (NL_PV){ x, 180, z, u, 0.005f, 0xff505070 };
        side[2 * i + 1] = (NL_PV){ x + (145 - x) * (0.17f + fold), y, z * 0.84f, u, 0.098f,
                                   (i & 1) ? 0xffafbac8 : 0xfff0f0ff };
        top[2 * i] = side[2 * i + 1];
        top[2 * i + 1] = (NL_PV){ 145, 440, z * 0.84f, u, 0.005f, 0xff555555 };
    }
    nlObjPutMesh(obj, 0, side, 2 * N, NULL, 0, NL_UV_CLAMP, NULL);
    nlObjPutMesh(obj, 0, top, 2 * N, NULL, 0, NL_UV_CLAMP, NULL);
}

/* Only the last cross section of the blade extends along its axis. The same group also
   contains the hand and guard, which would be repeated by drawing a copy of the group. */
static void aomori_blade(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    if (pos[2] > 740.0f) {
        pos[0] += 22.0f;
        pos[1] += 800.0f;
        pos[2] += 1290.0f;
    }
}

static float aomori_row_at[3];

static int aomori_row(int model) {
    return model >= 6 && model <= 10; /* Models 11 and 12 are the drummers. */
}

/* During a strong hit the eye can dip below 90. That reveals the front
   edge of the platform at z 198. Close it with the dark wood of the deck
   just inside the irregular edge, keeping the top surface unchanged. */
static void put_aomori_fascia(int* obj) {
    enum { PANELS = 12 };
    NL_PV edge[2 * (PANELS + 1)];
    for (int i = 0; i <= PANELS; i++) {
        float x = (i - PANELS / 2) * 286.0f;
        float u = (i & 1) ? 0.49f : 0.01f;
        edge[2 * i]     = (NL_PV){ x, -16.9f, 196, u, 0.115f, 0xffeed599 };
        edge[2 * i + 1] = (NL_PV){ x, -62, 196, u, 0.005f, 0xff6c4521 };
    }
    nlObjPutMesh(obj, 0, edge, 2 * (PANELS + 1), NULL, 0, NL_UV_CLAMP | NL_MESH_VTXCOL, NULL);
}

/* The 19 animated crowd rows in stg_aomori.c stop short of the far stands.
   At the top of a jump we can see the black bottoms of the old stand cards
   and look through the gaps to the buildings. Overlap successive tiers in
   depth, keeping the nearest heads below the original rows at ground level.
   The two tiers at the foot of the skyline have less parallax to match it. */
enum { AOMORI_ROWS = 19, AOMORI_LOWER_TIERS = 6 };
typedef struct {
    unsigned sections;
    float shift, y, z, follow;
} AOMORI_TIER;

static const AOMORI_TIER aomori_tiers[] = {
    {  8, -312,  -760,  -4800, 0 },
    { 10,  312,  -760,  -7200, 0 },
    { 12, -312,  -850,  -9600, 0 },
    { 14,  312,  -995, -13000, 0 },
    { 15, -312, -1085, -14500, 0.42f },
    { 16,  312, -1200, -16000, 0.80f },
    { 18, 1250,  -775, -16800, 0 },
    { 19, 1040,  -515, -17500, 0 },
    { 18, 1250,  -255, -18200, 0 },
};

/* Give consecutive sections to consecutive rows, each of which already has
   its own animation phase. Each tier is at most AOMORI_ROWS sections wide,
   so all the sections of one phase fit in a single draw. */
static void put_aomori_rows(int* obj, int model) {
    enum { TIERS = sizeof aomori_tiers / sizeof aomori_tiers[0] };
    static const uint16_t indices[] = { 0, 1, 2, 2, 1, 3 };
    NL_PV p[4 * TIERS];
    uint16_t tris[6 * TIERS];
    float m[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
    unsigned k = aomori_rowno++, n = 0;
    /* The five crowd frames are 51 texels apart in the same 256px atlas. */
    float v = 0.992f - (model - 6) * (51.0f / 256.0f);

    for (unsigned i = 0; i < TIERS; i++) {
        const AOMORI_TIER* t = &aomori_tiers[i];
        if (k < t->sections) {
            float x = ((float)k - 0.5f * (t->sections - 1)) * 1250.0f + t->shift + t->follow * cur_eye[0];
            float y = t->y + t->follow * cur_eye[1];
            float z = t->z + t->follow * cur_eye[2];
            /* Only the rear two rows are in the shade. Lower tiers need the
               full length of the crowd texture even during a camera shake. */
            float hem = i < AOMORI_LOWER_TIERS ? 110.0f : 0.0f;
            float bottom = v - (i < AOMORI_LOWER_TIERS ? 0.188f : 0.148f);
            uint32_t light = i == TIERS - 1 ? 0xff9c6b34 : i == TIERS - 2 ? 0xffcb9158 : 0xfff6cf8a;
            uint32_t shade = i == TIERS - 1 ? 0xff682e15 : i == TIERS - 2 ? 0xff7c4528 : 0xffaf733a;
            /* Adjacent sections share their end vertices and mirror at the same texel. */
            for (unsigned u = 0; u < 2; u++) {
                float px = x + (u ? 625.0f : -625.0f), py = y, pz = z;
                float tu = ((k + u) & 1) ? 0.535f : 0.008f;
                float dy = ((k + u + 2 * i) % 5 - 2.0f) * 9.0f;
                if (i >= AOMORI_LOWER_TIERS) {
                    /* Leave the route of the floats open in the middle and
                       turn the left end in front of the wall by the viaduct. */
                    float side = fmaxf(0, fminf(1, (fabsf(px) - 2150) / 2000));
                    float turn = fmaxf(0, fminf(1, (-px - 3100) * 0.00022f));
                    py = -1330 + side * (y + 1330) + turn * 20;
                    pz += turn * 4350;
                }
                p[4 * n + 2 * u]     = (NL_PV){ px, py + 396 + dy, pz - 248, tu, v, light };
                p[4 * n + 2 * u + 1] = (NL_PV){ px, py - hem, pz, tu, bottom, shade };
            }
            for (unsigned j = 0; j < 6; j++) {
                tris[6 * n + j] = 4 * n + indices[j];
            }
            n++;
            k += AOMORI_ROWS;
        }
        k -= t->sections;
    }
    if (n != 0) {
        for (int j = 0; j < 3; j++) {
            m[12 + j] = -aomori_row_at[j];
        }
        nlObjPutMesh(obj, 0, p, 4 * n, tris, 2 * n, NL_UV_CLAMP | NL_MESH_VTXCOL, m);
    }
}

/* Register group replacements before this model's draw. They apply to that draw only. */
void host_stage_obj(int stage, int list, void* obj, float* pos, float* scale, int flag) {
    (void)stage, (void)list, (void)obj, (void)pos, (void)scale, (void)flag;
    if (obj != NULL && list >= -1 && list <= 13 && fill_on()) {
        int f;
        stage = wide_id(stage);
#ifdef MVC2_STAGE_DEBUG
        fntest_before(list, (int*)obj);
#endif
        if (stage == STAGE_AOMORI && list == -1) {
            nlObjReplaceGroup((int*)obj, 0, aomori_deck, NULL);
            nlObjReplaceGroup((int*)obj, 3, aomori_shadow, NULL);
            nlObjReplaceGroup((int*)obj, 5, aomori_sky, NULL);
            nlObjHideGroup((int*)obj, 2); /* one-sided sign and supports, replaced by the right stack */
        }
        if (stage == STAGE_AOMORI && list == 5 && pieces_on()) {
            int model = disc_model_index(obj);
            if (model == 39 || model == 40) {
                /* The continuous stands below replace the loose crowd cards. */
                nlObjHideGroup((int*)obj, 0);
                if (model == 39) {
                    nlObjHideGroup((int*)obj, 1);
                }
            } else if (model == 19) {
                nlObjReplaceGroup((int*)obj, 0, aomori_panel, NULL);
            } else if (model == 28) {
                nlObjReplaceGroup((int*)obj, 0, aomori_blade, NULL);
            } else if (pos != NULL && aomori_row(model)) {
                memcpy(aomori_row_at, pos, sizeof aomori_row_at);
            }
        }
        if (list == -1 && (stage == 6 || stage == 15)) {
            nlObjReplaceGroup((int*)obj, 44, town_edge, NULL);
        }
        for (f = 0; f < NFILLS; f++) {
            if (fills[f]->before != NULL) {
                fills[f]->before(stage, list, list < 0 ? 0 : ordinal[list], (int*)obj);
            }
        }
    }
#ifdef MVC2_STAGE_DEBUG
    {
        /* MVC2_SKIP=list:place:group[:last]. List -1 is the stage. Group -1 also omits the model's side pieces. */
        static int at = -2, sk_list = -99, sk_ord, sk_grp, sk_hi = -99;
        nl_dbg_obj = NULL;
        if (sk_list == -99) {
            const char* e = getenv("MVC2_SKIP");
            sk_list = e != NULL && sscanf(e, "%d:%d:%d:%d", &sk_list, &sk_ord, &sk_grp, &sk_hi) >= 3 ? sk_list : -98;
        }
        if (sk_list != -98 && list == sk_list && ordinal[list < 0 ? 0 : list] == (list < 0 ? 0 : sk_ord)) {
            nl_dbg_obj = (const int*)obj, nl_dbg_group = sk_grp, nl_dbg_group_hi = sk_hi != -99 ? sk_hi : sk_grp;
        }
        /* MVC2_STAGEDUMP=frame logs every stage model once at that frame (list -1 is the stage's own model, with its
           groups; pos/scale only for the lists' works) */
        if (at == -2) {
            const char* e = getenv("MVC2_STAGEDUMP");
            at = e != NULL ? atoi(e) : -1;
        }
        if (at >= 0 && host_frame() == (unsigned)at && obj != NULL && list != 11) {
            float lo[3], hi[3];
            int n = model_extent((const int*)obj, lo, hi, list == -1 || getenv("MVC2_STAGEDUMP_GROUPS") != NULL);
            if (list == 5 && getenv("MVC2_VTXDUMP") != NULL && ordinal[5] == atoi(getenv("MVC2_VTXDUMP"))) {
                vertex_dump((const int*)obj);
            }
            {
                host_log("stageobj model %d", disc_model_index(obj));
            }
            host_log("stageobj %d list %d ord %d obj %p groups %d flag %x pos %.0f,%.0f,%.0f x %.0f..%.0f y %.0f..%.0f z %.0f..%.0f",
                     stage, list, ordinal[list < 0 ? 0 : list], obj, n, flag, pos ? pos[0] : 0, pos ? pos[1] : 0, pos ? pos[2] : 0,
                     lo[0], hi[0], lo[1], hi[1], lo[2], hi[2]);
        }
    }
#else
    (void)pos, (void)scale, (void)flag;
#endif
}

static const SIDE_ROW side_rows[] = {
    /* stage list place sides mode group minw inset zf gate (stage_fill.h); a stage's own rows for a model replace the all-stages row */
    /* all stages: the models' wide groups that end in the side, turned over their ends */
    { -1, -1, -1, 3, 0, -1, 300.0f, 0.05f, 0.0f, 0.0f },
    /* 0, 9 (ship): only the plain day sky and the near ends of the left planks and trim. */
    { 0, -1, -1, 3, 2, 37, 0.0f, 0.01f, 1.0f, 0.0f },
    { 0, -1, -1, 1, 3, 28, 0.0f, -0.251f, 0.99f, 0.0f },
    { 0, -1, -1, 1, 3, 55, 0.0f, -0.251f, 0.99f, 0.0f },
    { 9, -1, -1, 1, 3, 28, 0.0f, -0.166f, 0.99f, 0.0f },
    { 9, -1, -1, 1, 3, 54, 0.0f, -0.166f, 0.99f, 0.0f },
};


/* the backdrops (STAGE_BACKDROP) of the stages that are here; the families' are in their files */
static const STAGE_BACKDROP backdrops[] = {
    { 0, 0, 0 },                       /* the stage's own sky, group 37 */
    { 9, 0, 0 },                       /* 0 = none: the sky is the clear colour (change here for another look) */
    { 8, 0xff1d2732, 0xff1d2732 },
};

/* the colours for the frame's backdrop (nl_sys.c asks when it sets the clear colour); 0 when this isn't a fight or the stage has none */
int host_stage_backdrop(uint32_t* top, uint32_t* bottom) {
    unsigned i;
    int f;
    if (cur_stage < 0 || host_frame() > stage_frame + 1 || !fill_on()) {
        return 0;
    }
#ifdef MVC2_STAGE_DEBUG
    {
        const char* e = getenv("MVC2_SIDEBACK");
        if (e != NULL && atoi(e) == 0) {
            return 0;
        }
    }
#endif
    for (i = 0; i < sizeof backdrops / sizeof backdrops[0]; i++) {
        if (backdrops[i].stage == cur_stage && backdrops[i].top != 0) {
            *top = backdrops[i].top, *bottom = backdrops[i].bottom;
            return 1;
        }
    }
    for (f = 0; f < NFILLS; f++) {
        for (i = 0; i < (unsigned)fills[f]->nbackdrops; i++) {
            if (fills[f]->backdrops[i].stage == cur_stage && fills[f]->backdrops[i].top != 0) {
                *top = fills[f]->backdrops[i].top, *bottom = fills[f]->backdrops[i].bottom;
                return 1;
            }
        }
    }
    return 0;
}

/* The added pieces: a group of the stage's own model drawn once more through a matrix, over the whole canvas (nlObjPutGroup).
   Clock tower (6, 15): the arch over the red stairs has only its left pillar and corridor wall (group 23, texture 9), the
   stairs run symmetrical about the plane x + z = 636 and the model ends there, so the right pillar is that group
   reflected in it, x' = 636 - z, z' = 636 - x (a row-vector matrix, translation in the last row), its height 0.985 so that
   its top meets the round tower's underside (y 463), which the left pillar never reaches. The left group once
   more, behind its own wall (60 units), higher (160) and farther down the corridor (400), closes the slit between that wall's
   top and the tower and the view past its end, at the eyes where the new pillar doesn't yet hide them. */
typedef struct {
    int stage, grp;
    float m[16];
} PIECE;

static const PIECE pieces[] = {
    { 6, 23, { 0, 0, -1, 0, 0, 0.985f, 0, 0, -1, 0, 0, 0, 636, -0.5f, 636, 1 } },
    { 6, 23, { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 340, 160, -460, 1 } },
    { 15, 23, { 0, 0, -1, 0, 0, 0.985f, 0, 0, -1, 0, 0, 0, 636, -0.5f, 636, 1 } },
    { 15, 23, { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 340, 160, -460, 1 } },
};

/* Continue both rows of roofs in front of the town, with the same parallax and weather as the originals. */
static void put_houses(int* obj) {
    static const float house[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, -1940, 200, -1100, 1 };
    nlObjPutGroup(obj, 32, house);
    nlObjPutGroup(obj, 35, house);
}

/* The outer wall of that arch: the corridor's right side has none, and the stairs run past the mirrored inner wall. A strip
   of the tower shaft's own bricks (texture 10, taken from group `grp` of that stage's model) on the vertical plane
   x + z = 1060, the pillar's outer edge, from the pillar's outer profile (near edge, by height) to x 1995, z -935; its top
   is the tower's underside (463). u runs along the wall (0.69 is one turn of the shaft's bricks, 822 units), v over its
   height (0.60 is 448 units: the 500 of the wall take it all). The colour darkens upward, under the overhang. */
static const struct { int stage, grp; } walls[] = { { 6, 66 }, { 15, 65 } };
static const struct { float y, x, z; uint32_t argb; } wall_rows[] = {
    { 463, 1599, -539, 0xff606060 }, { 269, 1599, -539, 0xff787878 }, { 173, 1568, -508, 0xff909090 },
    { 93, 1528, -468, 0xffa0a0a0 }, { 45, 1468, -408, 0xffa8a8a8 }, { -37, 1468, -408, 0xffa8a8a8 },
};
#define WALL_FAR_X 1995.0f
#define WALL_FAR_Z -935.0f

static void put_wall(int* obj, int grp) {
    float v[12][5];
    uint32_t argb[12];
    unsigned i;
    for (i = 0; i < 6; i++) {
        float y = wall_rows[i].y, t = (y + 37.0f) / 500.0f * 0.60f;
        float un = ((wall_rows[i].x - wall_rows[i].z) * 0.70711f - 1326.0f) * (0.69f / 822.0f);
        float uf = ((WALL_FAR_X - WALL_FAR_Z) * 0.70711f - 1326.0f) * (0.69f / 822.0f);
        float* a = v[2 * i];
        float* b = v[2 * i + 1];
        a[0] = wall_rows[i].x, a[1] = y, a[2] = wall_rows[i].z, a[3] = un, a[4] = t;
        b[0] = WALL_FAR_X, b[1] = y, b[2] = WALL_FAR_Z, b[3] = uf, b[4] = t;
        argb[2 * i] = argb[2 * i + 1] = wall_rows[i].argb;
    }
    nlObjPutStrip(obj, grp, (const float(*)[5])v, argb, 12);
}

/* the rows of one table for this model: those of the stage (pass 0) or of all stages (pass 1) that fit it, drawn; how many fit */
static int rows_run(const SIDE_ROW* rows, int n, int pass, int stage, int list, int ord, int* obj, float minw_dbg, int mode_dbg) {
    int i, hits = 0;
    for (i = 0; i < n; i++) {
        const SIDE_ROW* r = &rows[i];
        if ((pass == 0 ? r->stage == stage : r->stage == -1) && r->list == list && (r->ord == -1 || r->ord == ord)) {
            float minw = minw_dbg >= 0 ? minw_dbg : r->minw;
            int mode = mode_dbg >= 0 ? mode_dbg : r->mode;
            float zf = r->zf > 0.0f ? r->zf : FAR_ZF;
            hits++;
            if ((r->sides & 1) && (r->gate <= 0.0f || cur_eye_x <= -r->gate)) {
                nlObjPutSide(obj, -1, minw, r->inset, mode, zf, r->grp);
            }
            if ((r->sides & 2) && (r->gate <= 0.0f || cur_eye_x >= r->gate)) {
                nlObjPutSide(obj, 1, minw, r->inset, mode, zf, r->grp);
            }
        }
    }
    return hits;
}

void host_stage_side(int stage, int list, void* obj) {
    static int last = -1;
    stage = wide_id(stage);
    unsigned i;
    int ord, pass, f;
    int mode_dbg = -1;
    float minw_dbg = -1.0f;
#ifdef MVC2_STAGE_DEBUG
    static int dbg_read;
    static int mode_env = -1;
    static float minw_env = -1.0f;
    if (!dbg_read) {
        const char* e = getenv("MVC2_SIDEMINW");    /* test aids: every row's narrowest group and mode */
        minw_env = e != NULL ? (float)atof(e) : -1.0f;
        e = getenv("MVC2_SIDEMODE");
        mode_env = e != NULL ? atoi(e) : -1;
        dbg_read = 1;
    }
    minw_dbg = minw_env, mode_dbg = mode_env;
#endif
    if (stage != last) {
        nlObjPutSideReset();
        last = stage;
    }
    if (obj == NULL || list < -1 || list > 13) {
        return;
    }
    ord = list < 0 ? 0 : ordinal[list]++;
#ifdef MVC2_STAGE_DEBUG
    if (obj == nl_dbg_obj && nl_dbg_group == -1) {
        return;
    }
#endif
    if (!fill_on()) {
        return;
    }
    if (stage == STAGE_AOMORI && pieces_on()) {
        if (list == -1) {
            const float shadow[16] = { -1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, STAGE_AOMORI_BARREL_OFFSET, 0, 0, 1 };
            nlObjPutGroup((int*)obj, 3, shadow);
            put_aomori_fascia((int*)obj);
        } else if (list == 5) {
            int model = disc_model_index(obj);
            if (model == 19) {
                aomori_skirt((int*)obj);
            } else if (aomori_row(model)) {
                put_aomori_rows((int*)obj, model);
            }
        }
    }
    if (list == -1 && (stage == 6 || stage == 15) && pieces_on()) {
        put_houses((int*)obj);
    }
    for (i = 0; list < 0 && pieces_on() && i < sizeof pieces / sizeof pieces[0]; i++) {
        if (pieces[i].stage == stage) {
            nlObjPutGroup((int*)obj, pieces[i].grp, pieces[i].m);
        }
    }
    for (i = 0; list < 0 && pieces_on() && i < sizeof walls / sizeof walls[0]; i++) {
        if (walls[i].stage == stage) {
            put_wall((int*)obj, walls[i].grp);
        }
    }
    /* Disc stages own their layout. The stock fallback would silently reflect
       wide models over the new positions whenever no explicit row matched. */
    for (pass = 0; pass < (stage >= STAGE_DISC(1) ? 1 : 2); pass++) {
        int hits = rows_run(side_rows, (int)(sizeof side_rows / sizeof side_rows[0]), pass, stage, list, ord, (int*)obj, minw_dbg, mode_dbg);
        if (pass == 0) {
            for (f = 0; f < NFILLS; f++) {
                hits += rows_run(fills[f]->rows, fills[f]->nrows, 0, stage, list, ord, (int*)obj, minw_dbg, mode_dbg);
            }
        }
        if (hits) {
            break;
        }
    }
#ifdef MVC2_STAGE_DEBUG
    fntest_draw(list, (int*)obj);
#endif
    for (f = 0; f < NFILLS; f++) {
        if (fills[f]->draw != NULL) {
            fills[f]->draw(stage, list, ord, (int*)obj);
        }
    }
}
