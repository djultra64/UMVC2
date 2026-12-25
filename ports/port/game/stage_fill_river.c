/*
 * stage_fill_river.c  The river (stage 7, with snow) in 16:9: what is drawn past the old 640 edges (stage_fill.h)
 *
 * Stage 16 (raft, no snow) is done and stays pixel-identical: nothing here may touch it.
 */

#include "stage_fill.h"

/* the all-stages row off for stage 7: it only drew copies of the ice wall's ends behind the real ones, nothing anyone sees */
static const SIDE_ROW rows[] = {
    { 7, -1, -1, 3, 0, -1, 1e9f, 0.05f, 0.0f, 0.0f },
};

/* On the right, reflecting the whole shelf filled the inlet where the third floe in set07_02.c bobs.
   Extend just the outer three vertices. Bring the inside corner of the inlet forward slightly so the new
   rear edge passes in front of the floe's nearest point (x 1192, z -412) throughout its vertical travel. */
static void right_shelf(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    if (pos[0] > 1300.0f) {
        pos[0] += 256.0f;
    } else if (pos[0] > 1000.0f && pos[2] < -400.0f) {
        pos[2] += 12.0f;
    }
}

static void river_before(int stage, int list, int ord, int* obj) {
    if (stage == 7 && list == -1 && ord == 0) {
        nlObjReplaceGroup(obj, 1, right_shelf, NULL);
    }
}

/* The left shelf continues in reflection about its slanted edge x(z). Collapse the part behind the last
   point to that point to keep the river open. */
static void mirror_left(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    static const float z[] = { -0.9f, -280.3f, -305.6f, -525.2f, -606.6f };
    static const float x[] = { -1484.2f, -1433.8f, -1411.6f, -1269.1f, -949.2f };
    int k = 0;
    float t;
    (void)i, (void)uv, (void)argb, (void)user;
    if (pos[2] < z[4]) {
        pos[0] = x[4], pos[1] = 2.1f, pos[2] = z[4];
        return;
    }
    while (k < 3 && pos[2] < z[k + 1]) {
        k++;
    }
    t = (pos[2] - z[k]) / (z[k + 1] - z[k]);
    pos[0] = 2.0f * (x[k] + (x[k + 1] - x[k]) * t) - pos[0];
}

static void river_draw(int stage, int list, int ord, int* obj) {
    if (stage != 7 || list != -1 || ord != 0) {
        return;
    }
    nlObjPutGroupFn(obj, 1, NULL, mirror_left, NULL);
}

const STAGE_FILL fill_river = {
    rows, (int)(sizeof rows / sizeof rows[0]), NULL, 0, river_before, river_draw,
};
