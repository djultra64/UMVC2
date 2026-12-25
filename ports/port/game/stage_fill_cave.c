/*
 * stage_fill_cave.c  The cave (stages 5 and 14) in 16:9: what is drawn past the old 640 edges (stage_fill.h)
 *
 * The cave's own model is stretched out to both sides: the vertices at each end of a wide group go on out past the widest view,
 * the group's texture clamps (the rock's own edge texels), so the near rock goes on as rock and the far walls and the floor and
 * water reach the screen's edge. World-space and always there: no draw depends on the camera.
 */

#include "stage_fill.h"

static const SIDE_ROW rows[] = {
    /* stage list place sides mode group minw inset zf gate: nothing reaches this width; it only switches the all-stages row off */
    { 5, -1, -1, 3, 0, -1, 1e9f, 0.05f, 0.0f, 0.0f },
    { 14, -1, -1, 3, 0, -1, 1e9f, 0.05f, 0.0f, 0.0f },
};

static const STAGE_BACKDROP backdrops[] = {
    { 5, 0xff1b3641, 0xff1b3641 },
    { 14, 0xff2b180b, 0xff2b180b },
};

/* a group's end vertices: those left of lo go out by pl to the left, those right of hi by pr to the right */
typedef struct {
    int grp;
    float lo, hi, pl, pr;
} ENDS;

static const ENDS ends[] = {
    /* grp lo hi pl pr: each as far as the widest view needs, a little more (a longer stretch only smears the edge texels) */
    { 13, -1360.0f, 1e9f, 320.0f, 0.0f },         /* the near rock at the left */
    { 11, -1e9f, 1390.0f, 0.0f, 700.0f },         /* the near rock at the right */
    { 10, -1480.0f, 1370.0f, 800.0f, 800.0f },    /* the floor */
    { 31, -3400.0f, 1e9f, 2500.0f, 0.0f },
    { 32, -4500.0f, 1e9f, 4500.0f, 0.0f },
    { 35, -2650.0f, 1e9f, 1500.0f, 0.0f },
    { 45, -3400.0f, 1e9f, 4000.0f, 0.0f },
    { 48, -3250.0f, 1e9f, 5000.0f, 0.0f },
    { 49, -2300.0f, 1e9f, 4500.0f, 0.0f },
    { 51, -2950.0f, 540.0f, 1500.0f, 3500.0f },
    { 42, -1e9f, 2850.0f, 0.0f, 1000.0f },
    { 34, -1e9f, 5900.0f, 0.0f, 1500.0f },
    { 44, -1e9f, 3250.0f, 0.0f, 3500.0f },
    { 47, -1e9f, 4950.0f, 0.0f, 2500.0f },
    { 7, -1e9f, 2950.0f, 0.0f, 4500.0f },
    { 33, -1700.0f, 1300.0f, 9000.0f, 9000.0f },    /* the far walls: always behind, they close any gap between nearer ones */
    { 43, -500.0f, 1300.0f, 9000.0f, 9000.0f },
    { 46, -1250.0f, 950.0f, 9000.0f, 9000.0f },
};

static void fn_ends(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    const ENDS* e = (const ENDS*)user;
    (void)i, (void)uv, (void)argb;
    if (pos[0] < e->lo) {
        pos[0] -= e->pl;
    } else if (pos[0] > e->hi) {
        pos[0] += e->pr;
    }
}

/* the water sheet (list 5, place 0): both ends */
static const ENDS sheet = { 0, -3000.0f, 3000.0f, 8000.0f, 8000.0f };

static void cave_before(int stage, int list, int ord, int* obj) {
    int i;
    if (stage != 5 && stage != 14) {
        return;
    }
    if (list == -1) {
        for (i = 0; i < (int)(sizeof ends / sizeof ends[0]); i++) {
            nlObjReplaceGroup(obj, ends[i].grp, fn_ends, (void*)&ends[i]);
        }
    } else if (list == 5 && ord == 0) {
        nlObjReplaceGroup(obj, 0, fn_ends, (void*)&sheet);
    }
}

const STAGE_FILL fill_cave = {
    rows, (int)(sizeof rows / sizeof rows[0]), backdrops, (int)(sizeof backdrops / sizeof backdrops[0]), cave_before, NULL,
};
