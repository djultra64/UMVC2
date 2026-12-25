/*
 * stage_fill_shanghai.c  Capcom vs. SNK 2's Shanghai tent (stage 1, wide id 33) in 16:9 (stage_fill.h). Its floor is the
 * stage's own model; the rest of the stage is its works, built STAGE_SHANGHAI_WIDE times as large (src/stg_shanghai.c, which
 * says why). The floor and its fence are widened to match, at their own height, so that the fighters stand on it as before.
 */

#include "stage_fill.h"
#include "stage_mods.h"

#define SHANGHAI 33
/* The tent's places are STAGE_SHANGHAI_WIDE apart, but its banners and gates are not that large: each, with its crowd,
   is made THING as large about its own foot (src/stg_shanghai.c, the same number, does the lanterns). The
   model turns with the tent, and so do these, being the model's own places. */
#define THING STAGE_SHA_PROP_SCALE

static void wide(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    pos[0] *= STAGE_SHANGHAI_WIDE;
    pos[2] *= STAGE_SHANGHAI_WIDE;
}

/* The floor's fence (the stage's model, group 1) is widened the same, but its posts keep near their own thickness. */
static void fence(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    static const float post[][2] = { { 120, -601 }, { 316, -532 }, { 467, -370 }, { 591, -173 }, { 632, 81 } };
    float a = pos[0] < 0.0f ? -pos[0] : pos[0], s = pos[0] < 0.0f ? -1.0f : 1.0f;
    int k;
    (void)uv, (void)argb;
    for (k = 0; k < (int)(sizeof post / sizeof post[0]); k++) {
        float dx = a - post[k][0], dz = pos[2] - post[k][1];
        if (dx * dx + dz * dz < 24.0f * 24.0f) {
            pos[0] = s * (post[k][0] * STAGE_SHANGHAI_WIDE + dx * 1.2f);
            pos[2] = post[k][1] * STAGE_SHANGHAI_WIDE + dz * 1.2f;
            return;
        }
    }
    wide(i, pos, uv, argb, user);
}

static void shrink(float pos[3], float x, float y, float z) {
    pos[0] = x + (pos[0] - x) * THING;
    pos[1] = y + (pos[1] - y) * THING;
    pos[2] = z + (pos[2] - z) * THING;
}

/* a banner at the side (x +-) with its rail and crowd, and a gate at the front or back (z +-) with its signs and crowd */
static void side_thing(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    shrink(pos, pos[0] < 0.0f ? -1150.0f : 1150.0f, 44.0f, 0.0f);
}

static void gate_thing(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    shrink(pos, 0.0f, 0.0f, pos[2] < 0.0f ? -950.0f : 950.0f);
}

/* The balconies stay at their original radius when the gates shrink. Keep the crowd behind
   their rails, with the inner end of each row over the solid part of the balcony (|x| > 139).
   The innermost vertices cross x = 0, so choose the side for the entire row. */
static void gate_crowd(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb;
    shrink(pos, user ? -660.0f : 660.0f, 178.0f, pos[2] < 0.0f ? -1180.0f : 1180.0f);
}

/* Continue the wall under the last post (|x| = 74). The smaller gate leaves this end exposed. */
static void gate_wall(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    if (pos[0] > -150.0f && pos[0] < 150.0f) {
        pos[0] = pos[0] < 0.0f ? -70.0f : 70.0f;
    }
}

/* the tent's steps (groups 17, 18): only those in front of a gate go with it */
static void gate_steps(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    if (pos[0] > -200.0f && pos[0] < 200.0f) {
        gate_thing(i, pos, uv, argb, user);
    }
}

/* The gate figures are cropped at the bottom. Anchor them to the rotating counters
   (top y 69, |z| 640..720, |x| 220..360) so the counter hides the cut even on a super jump.
   Original centre and foot, then new centre and depth. Group 3 stands just in front of group 2. */
static const struct {
    float x, y, to_x, to_z;
} figure[4] = {
    { -329.0f, 55.0f, -329.0f, 705.0f },    /* Hsien-Ko */
    { 314.5f, 35.0f, 302.0f, 712.0f },      /* the bearded one in green */
    { 354.0f, 15.0f, 340.0f, 700.0f },      /* the one in orange */
    { -329.0f, 55.0f, -329.0f, 705.0f },    /* Cammy */
};
#define FIGURE_FOOT 62.0f

static void on_counter(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    int k = (int)(uintptr_t)user;
    (void)i, (void)uv, (void)argb;
    pos[0] = figure[k].to_x + (pos[0] - figure[k].x) * THING;
    pos[1] = FIGURE_FOOT + (pos[1] - figure[k].y) * THING;
    pos[2] = pos[2] < 0.0f ? -figure[k].to_z : figure[k].to_z;
}

/* the model's place in the stage's file, -1 none of them */
static int model_no(const int* obj) {
    const uint32_t* file = (const uint32_t*)host_stage_models();
    int k, n = host_stage_model_count();
    for (k = 0; file != NULL && k < n; k++) {
        if ((uintptr_t)obj == file[4 + k]) {
            return k;
        }
    }
    return -1;
}

static void shanghai_before(int stage, int list, int ord, int* obj) {
    int k, g;
    if (stage != SHANGHAI) {
        return;
    }
    if (list == -1) {
        if (ord == 0) {
            nlObjReplaceGroup(obj, 0, wide, NULL);
            nlObjReplaceGroup(obj, 1, fence, NULL);
        }
        return;
    }
    k = model_no(obj);
    if (k == 5) {               /* the tent */
        for (g = 1; g <= 4; g++) {
            nlObjReplaceGroup(obj, g, on_counter, (void*)(uintptr_t)(g - 1));
        }
        for (g = 5; g <= 8; g++) {
            nlObjReplaceGroup(obj, g, side_thing, NULL);
        }
        for (g = 9; g <= 15; g += 2) {
            nlObjReplaceGroup(obj, g, gate_wall, NULL);
        }
        for (g = 17; g <= 18; g++) {
            nlObjReplaceGroup(obj, g, gate_steps, NULL);
        }
        for (g = 21; g <= 26; g++) {
            nlObjReplaceGroup(obj, g, gate_thing, NULL);
        }
    } else if (k >= 24 && k <= 35) {    /* the crowd over the side banners */
        nlObjReplaceGroup(obj, 0, side_thing, NULL);
    } else if (k >= 36 && k <= 59) {    /* six frames per row, right then left at each gate */
        nlObjReplaceGroup(obj, 0, gate_crowd, (void*)(uintptr_t)((k - 36) / 6 & 1));
    }
}

const STAGE_FILL fill_shanghai = { NULL, 0, NULL, 0, shanghai_before, NULL };
