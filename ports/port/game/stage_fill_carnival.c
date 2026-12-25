/*
 * stage_fill_carnival.c  The carnival (stages 3 and 12) in 16:9: what is drawn past the old 640 edges (stage_fill.h)
 *
 * No rows and no gates: everything past the old edges is geometry of the stage's own groups that is always there
 * (the floor's outermost columns go out, the haunted house's left end is turned over), so nothing depends on where the
 * camera is. The little car that circles the carousel is changed in src/set03_06.c (HOST_PORT), not here.
 */

#include "stage_fill.h"

/* the stage's own model: the groups used here (modeldump.py 3) */
#define G_HOUSE 0       /* the haunted house's wall, x -2288..649 */
#define G_FLOOR 13      /* the floor, x -2123..2123 */

/* the floor is a disc about (0, -1199): its outer ring of vertices goes out (x 3.2 times, depth 1.5 times from the centre),
   with the texture coordinates, so the floor goes on at both sides and its edge keeps its shape */
static void floor_fn(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    if (pos[0] <= -1600.0f || pos[0] >= 1600.0f) {
        pos[0] *= 3.2f;
        pos[2] = -1199.0f + (pos[2] + 1199.0f) * 1.5f;
    }
}

/* the house's left end goes on along the way its wall runs there (the real wall's last bay is dark, so it stretches unseen) */
static void house_fn(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    if (pos[0] < -1790.0f) {
        float d = pos[0] + 1790.0f;
        pos[0] += d * 2.4f;
        pos[2] += d * 1.9f;
        if (pos[1] < 10.0f) {
            pos[1] = -200.0f;       /* the wall's foot goes down under the floor: no sky between them */
        }
    }
}

static void before(int stage, int list, int ord, int* obj) {
    (void)ord;
    if ((stage != 3 && stage != 12) || list != -1) {
        return;
    }
    nlObjReplaceGroup(obj, G_FLOOR, floor_fn, NULL);
    nlObjReplaceGroup(obj, G_HOUSE, house_fn, NULL);
}

static const SIDE_ROW rows[] = {
    /* stage list place sides mode group minw inset zf gate */
    /* the all-stages row off for this model: nothing is that wide */
    { 3, -1, -1, 3, 0, -1, 1e9f, 0.05f, 0.0f, 0.0f },
    { 12, -1, -1, 3, 0, -1, 1e9f, 0.05f, 0.0f, 0.0f },
};

static const STAGE_BACKDROP backdrops[] = {
    { 3, 0, 0 },                       /* 0 = none: the sky is the clear colour (change here for another look) */
    { 12, 0, 0 },
};

const STAGE_FILL fill_carnival = {
    rows, (int)(sizeof rows / sizeof rows[0]), backdrops, (int)(sizeof backdrops / sizeof backdrops[0]), before, NULL,
};
