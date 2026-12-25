/*
 * stage_fill_desert.c  The desert (stages 1 and 10) in 16:9: what is drawn past the old 640 edges (stage_fill.h)
 */

#include "stage_fill.h"

/* the all-stages row off for this model: the work is done by `before` and `draw` (ends of groups warped outward, pieces) */
static const SIDE_ROW rows[] = {
    { 1, -1, -1, 3, 0, -1, 1e9f, 0.05f, 0.0f, 0.0f },
    { 10, -1, -1, 3, 0, -1, 1e9f, 0.05f, 0.0f, 0.0f },
};

static const STAGE_BACKDROP backdrops[] = {
    { 1, 0xffef8e4f, 0xff8a4a22 },
    { 10, 0xffef8e4f, 0xff8a4a22 },
};

static void same(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)pos, (void)uv, (void)argb, (void)user;
}

/* the far rock (g65) ends at the texture's left edge in a straight cut: its mirror image goes on past it */
static const float m_g65[16] = { -1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, -10686.4f, 0, 0, 1 };

/* Keep the skyline and the cliff on the same continuous surface. At z -9093 the rightmost view reaches
   x 6167. Widen the last mesa from its foot so the texture ends at x 6323, outside the shot. */
static void mesa(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    if (pos[0] > 1500.0f) {
        pos[0] += (pos[0] - 1500.0f) * 0.27f;
    }
}

static void desert_before(int stage, int list, int ord, int* obj) {
    if ((stage == 1 || stage == 10) && list == -1 && ord == 0) {
        nlObjReplaceGroup(obj, 51, mesa, NULL); /* foothills */
        nlObjReplaceGroup(obj, 54, mesa, NULL); /* translucent skyline */
        nlObjReplaceGroup(obj, 55, mesa, NULL); /* opaque cliff */
    }
}

/* The floor ends in a slanted edge on each side: the groups that reach it (g68, g70 on the left, g69 on the right) are drawn
   once more with every vertex mirrored in x about that edge, x' = 2 B(z) - x, B the edge's x at the vertex's depth (the
   edge's own vertices stay where they are, so the join is exact and the floor goes on past it). B: z, x from the near end. */
typedef struct {
    int n;
    float z[4], x[4];
} EDGE;

static const EDGE edge_l = { 3, { 236.0f, -257.0f, -920.0f }, { -1278.0f, -1488.0f, -1856.0f } };
static const EDGE edge_r = { 3, { 236.0f, -271.0f, -861.0f }, { 1197.0f, 1496.0f, 1820.0f } };

static void mirror_edge(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    const EDGE* e = (const EDGE*)user;
    int k = 0;
    float t;
    (void)i, (void)uv, (void)argb;
    while (k < e->n - 2 && pos[2] < e->z[k + 1]) {
        k++;
    }
    t = (pos[2] - e->z[k]) / (e->z[k + 1] - e->z[k]);
    pos[0] = 2.0f * (e->x[k] + (e->x[k + 1] - e->x[k]) * t) - pos[0];
}

static void desert_draw(int stage, int list, int ord, int* obj) {
    if ((stage != 1 && stage != 10) || list != -1 || ord != 0) {
        return;
    }
    nlObjPutGroupFn(obj, 68, NULL, mirror_edge, (void*)&edge_l);
    nlObjPutGroupFn(obj, 70, NULL, mirror_edge, (void*)&edge_l);
    nlObjPutGroupFn(obj, 69, NULL, mirror_edge, (void*)&edge_r);
    nlObjPutGroupFn(obj, 65, m_g65, same, NULL);
}

const STAGE_FILL fill_desert = {
    rows, (int)(sizeof rows / sizeof rows[0]), backdrops, (int)(sizeof backdrops / sizeof backdrops[0]), desert_before, desert_draw,
};
