/*
 * stage_fill_swamp.c  The swamp (stage 4) and the garden (13) in 16:9: what is drawn past the old 640 edges (stage_fill.h)
 */

#include "stage_fill.h"

static const SIDE_ROW rows[] = {
    /* stage list place sides mode group minw inset zf gate: nothing reaches this width; it only switches the all-stages row off */
    { 4, -1, -1, 3, 0, -1, 1e9f, 0.05f, 0.0f, 0.0f },
    { 13, -1, -1, 3, 0, -1, 1e9f, 0.05f, 0.0f, 0.0f },
};

static const STAGE_BACKDROP backdrops[] = {
    { 4, 0xfff4f5d2, 0xfff4f5d2 },
    { 13, 0xfff5cdd0, 0xfff5cdd0 },
};

/* The distant paintings and the far end of the water sit around z -17700. The view reaches x 10710 there.
   The water's left edge slopes inward to x 204 in the foreground. */
static void fn_plane(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    pos[0] = pos[0] < 1000.0f ? -10900.0f : 10900.0f;
}

/* the water sheets of the props (list 5, places 1 and 7): their outer ends go on out past the screen's edge */
static void fn_sheet_r(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    if (pos[0] > 1000.0f) {
        pos[0] += 6000.0f;
    }
}

static void fn_sheet_l(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    if (pos[0] < -1000.0f) {
        pos[0] -= 6000.0f;
    }
}

/* The next rock back recedes more slowly as the camera pans. Bring its front lip behind the cliff
   so daylight cannot show between them on the approach to the left wall. */
static void rear_cliff(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    if (pos[2] > -2270.0f) {
        pos[0] -= 160.0f;
    }
}

/* Widen the original faces from the inner ridge, leaving the rest of each silhouette in place. At the left
   wall the cliff needs to reach x -1955, the nearer inscription x -1547. Leave some extra room for the dark
   margin of the cliff texture. The whole overhang follows the same bend, including its underside in a jump. */
static void cliff(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    if (pos[0] < -1480.0f) {
        pos[0] += (pos[0] + 1480.0f) * 1.04f;
    }
}

static void overhang(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    if (pos[0] < -1160.0f) {
        pos[0] += (pos[0] + 1160.0f) * 0.55f;
    }
}

/* the right ends of the floor strip, the water and arches, and the far hills: the end vertices go on out past the screen's edge */
static void fn_end_floor(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    if (pos[0] > 1150.0f) {
        pos[0] += (pos[0] - 1150.0f) * 0.6f;
    } else if (pos[0] < -1700.0f) {
        pos[0] -= 2400.0f;
    }
}

static void fn_end_arch(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    if (pos[0] > 1500.0f) {
        pos[0] += (pos[0] - 1500.0f) * 0.9f;
    }
}

static void fn_end_hill(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    if (pos[0] > 7900.0f) {
        pos[0] += 5000.0f;
    }
}

/* every group that goes on past the old edges: the props' water sheets (list 5), then the stage's own model (list -1) */
static void swamp_before(int stage, int list, int ord, int* obj) {
    if (stage == 4 && list == 5 && ord == 1) {
        nlObjReplaceGroup(obj, 0, fn_sheet_l, NULL);
        nlObjReplaceGroup(obj, 1, fn_sheet_l, NULL);
    } else if (stage == 4 && list == 5 && ord == 7) {
        nlObjReplaceGroup(obj, 0, fn_sheet_r, NULL);
    } else if (stage == 13 && list == 5 && ord == 0) {
        nlObjReplaceGroup(obj, 0, fn_sheet_l, NULL);
        nlObjReplaceGroup(obj, 1, fn_sheet_l, NULL);
        nlObjReplaceGroup(obj, 2, fn_sheet_l, NULL);
    } else if (stage == 13 && list == 5 && ord == 1) {
        nlObjReplaceGroup(obj, 0, fn_sheet_r, NULL);
    }
    if (stage == 4 && list == -1) {
        nlObjReplaceGroup(obj, 2, fn_plane, NULL);
        nlObjReplaceGroup(obj, 49, fn_plane, NULL);
        nlObjReplaceGroup(obj, 61, fn_plane, NULL);
        nlObjReplaceGroup(obj, 14, rear_cliff, NULL);
        nlObjReplaceGroup(obj, 15, cliff, NULL);
        nlObjReplaceGroup(obj, 54, overhang, NULL);
        nlObjReplaceGroup(obj, 43, fn_end_floor, NULL);
        nlObjReplaceGroup(obj, 56, fn_end_arch, NULL);
        nlObjReplaceGroup(obj, 5, fn_end_hill, NULL);
        nlObjReplaceGroup(obj, 29, fn_end_hill, NULL);
        nlObjReplaceGroup(obj, 10, fn_end_hill, NULL);
    }
    if (stage == 13 && list == -1) {
        nlObjReplaceGroup(obj, 1, fn_plane, NULL);
        nlObjReplaceGroup(obj, 47, fn_plane, NULL);
        nlObjReplaceGroup(obj, 103, fn_plane, NULL);
        nlObjReplaceGroup(obj, 8, rear_cliff, NULL);
        nlObjReplaceGroup(obj, 9, cliff, NULL);
        nlObjReplaceGroup(obj, 32, overhang, NULL);
        nlObjReplaceGroup(obj, 25, fn_end_floor, NULL);
        nlObjReplaceGroup(obj, 34, fn_end_arch, NULL);
        nlObjReplaceGroup(obj, 101, fn_sheet_l, NULL);
        nlObjReplaceGroup(obj, 100, fn_sheet_l, NULL);
        nlObjReplaceGroup(obj, 102, fn_sheet_l, NULL);
    }
}

/* Continue the garden colonnade behind the last root. The shaft and the three gold bands share one transform. */
static void swamp_draw(int stage, int list, int ord, int* obj) {
    static const float column[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 573, -90, 0, 1 };
    if (stage == 13 && list == -1 && ord == 0) {
        nlObjPutGroup(obj, 92, column);
        nlObjPutGroup(obj, 63, column);
        nlObjPutGroup(obj, 64, column);
        nlObjPutGroup(obj, 65, column);
    }
}

const STAGE_FILL fill_swamp = {
    rows, (int)(sizeof rows / sizeof rows[0]), backdrops, (int)(sizeof backdrops / sizeof backdrops[0]), swamp_before, swamp_draw,
};
