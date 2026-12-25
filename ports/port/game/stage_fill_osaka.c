#include "stage_fill_cvs2.h"

#include <math.h>
#ifdef MVC2_STAGE_DEBUG
#include <stdlib.h>
#endif

/* The arena's two looks take turns, a fight each. The count is the port's own, outside the game's state, so it is never
   part of a replay (src/stg_osaka.c asks as it sets the stage). */
int host_stage_osaka_look(void) {
    static int next;
    int look = next;
    next ^= 1;
#ifdef MVC2_STAGE_DEBUG
    {
        const char* e = getenv("MVC2_OSA_LOOK");    /* 1 or 2: that look every time */
        if (e != NULL && atoi(e) != 0) {
            look = atoi(e) == 2;
        }
    }
#endif
    return look;
}

#define OSAKA_ARENA 39

/* The arena's sky is a dome, tilted and turning (model 4 by day, 25 later; a disc in x, y whose -z is up), whose rim
   shows in the top right corner of a super jump: the dome once more, wider and higher, so it is only seen past the rim. */
static void arena_sky(int* obj) {
    float m[16] = { 1.6f, 0, 0, 0, 0, 1.6f, 0, 0, 0, 0, 1, 0, 0, 0, -7000.0f, 1 };
    nlObjPutGroup(obj, 0, m);
}

/* Its ground (model 57, group 3, x +-3932 at y -500) ends inside the bottom corners at the far ends: opened out. */
static void ground_wide(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    pos[0] = stage_layout_x(pos[0], 3932.0f, 2000.0f);
}

/* The far light towers (models 49 and 50, 59 and 60 in the other look; each on its own side) stand further out, as
   they are. */
static void lights_out(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    pos[0] += pos[0] < 0.0f ? -1300.0f : 1300.0f;
}

/* The side stands and their walls (models 0, 57 and the crowds 55, 56) end at z -4271, past which the far ends' view
   goes under them: their straight run, from z -9250, drawn 1.7 times as long, toward the camera. */
static void stands_near(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    if (pos[2] > -9250.0f) {
        pos[2] = -9250.0f + (pos[2] + 9250.0f) * 1.7f;
    }
}

/* From the middle of a super jump the empty seats show in a slit between two rows of the crowd (models 55 and 56: rows of
   standing cards, up the stands). Behind them each row once more, half a step inward and down, so that the slit shows more
   crowd: between it and the row below, in front of the seats. A deck's lowest row (y -100..213 and 975..1287) has no row
   below, so its copy is folded to nothing. The steps are 753 wide and 176 high below, 1010 and 287 above; past z -9250
   the rows curve round the far end, and the step is taken toward the curve's middle. */
static void crowd_under(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    float y = pos[1], in = y < 800.0f ? 376.0f : 505.0f;
    (void)i, (void)uv, (void)argb;
    if (fabsf(y + 100.0f) < 2.0f || fabsf(y - 213.0f) < 2.0f || fabsf(y - 975.0f) < 2.0f || fabsf(y - 1287.0f) < 2.0f) {
        pos[0] = 0.0f, pos[1] = -600.0f, pos[2] = -19000.0f;
        return;
    }
    {
        float dz = pos[2] < -9250.0f ? pos[2] + 9250.0f : 0.0f;
        float n = sqrtf(pos[0] * pos[0] + dz * dz);
        pos[1] -= y < 800.0f ? 88.0f : 143.0f;
        if (n > 1.0f) {
            pos[2] -= in * dz / n;
            pos[0] -= in * pos[0] / n;
        }
    }
    stands_near(i, pos, uv, argb, user);
}

/* The side ropes (models 61 to 66, 67 to 72 in the other look; from their post toward the camera, z 0..580) stop short of
   the picture's sides at the far ends: drawn 1.7 times as long. */
static void rope_long(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    pos[2] *= 1.7f;
}

/* The lowered rig's side wings (model 23 group 4, model 24 group 3): their rails run on from each tower toward the eye.
   The one under the screens (y 400..475: a dark green sheet and its lattice side) is left out: it ends at the tower's
   front face (z -500), where the tower has its own girder. The one over the screens, which they hang from, runs on past
   the last of them (z -286) and ends bare, a slab that hangs cut off in a super jump: it ends with the screens. */
static void wing_rails(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    float end = pos[1] < 500.0f ? -500.0f : -286.0f;
    (void)i, (void)uv, (void)argb, (void)user;
    if (pos[2] > end) {
        pos[2] = end;
    }
}

/* In the other look the two cameras (models 30 and 28) stand at the end of a long arm that rises toward the eye and is
   cut off by the top of the picture: the arm is left out, and each camera's basket stands on a mast from the arena's
   ground instead, a leg of the side tower (model 1, group 1: x 480..580, y -136..790, z -830..-730). This is in the
   arm's own space, so the mast follows its camera; the ground, y -500, is 710 below it. */
static void camera_mast(void) {
    const uint32_t* file = (const uint32_t*)host_stage_models();
    static const float m[16] = { 0.8f, 0, 0, 0, 0, 0.691f, 0, 0, 0, 0, 0.8f, 0, -424.0f, -616.0f, 524.0f, 1 };
    if (file != NULL && host_stage_model_count() > 1) {
        nlObjPutGroup((int*)(uintptr_t)file[4 + 1], 1, m);
    }
}

/* The ring (models 20 and 21, 22 in the other look, x +-676, its ropes at +-640) is narrower than where this game's fighters go (about
   +-1250): its corners, posts and all, move out by 640 as they are, and the floor between them opens to meet them, less
   in the middle than toward the corners. OSA_RING_OUT in src/stg_osaka.c moves the side ropes the same. */
static void ring_wide(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    pos[0] = stage_layout_x(pos[0], 450.0f, 640.0f);
}

/* At the apex of a super jump the bottom corners behind the scoreboard can
   clear the stands by two pixels. Extend only the bottom edge of each half. */
static void screen_base(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    if (pos[1] < 374.0f) {
        pos[1] -= 48.0f;
    }
}

static void osaka_before(int stage, int list, int ord, int* obj) {
    static const struct {
        int model, grp;
    } stands[] = { { 0, 1 }, { 0, 2 }, { 57, 2 }, { 57, 4 }, { 55, 0 }, { 56, 0 } };
    int k;
    (void)ord;
    (void)list;
    if (stage != OSAKA_ARENA) {
        return;
    }
    if (cvs2_is_model(obj, 0) || cvs2_is_model(obj, 57)) {
        nlObjReplaceGroup(obj, 0, screen_base, NULL);
    } else if (cvs2_is_model(obj, 20) || cvs2_is_model(obj, 22)) {
        nlObjReplaceGroup(obj, 0, ring_wide, NULL);
        nlObjReplaceGroup(obj, 1, ring_wide, NULL);
    } else if (cvs2_is_model(obj, 21)) {
        nlObjReplaceGroup(obj, 0, ring_wide, NULL);
    }
    for (k = 61; k <= 72; k++) {
        if (cvs2_is_model(obj, k)) {
            nlObjReplaceGroup(obj, 0, rope_long, NULL);
        }
    }
    if (cvs2_is_model(obj, 30) || cvs2_is_model(obj, 28)) {
        nlObjHideGroup(obj, 0);
    } else if (cvs2_is_model(obj, 23)) {
        nlObjReplaceGroup(obj, 4, wing_rails, NULL);
    } else if (cvs2_is_model(obj, 24)) {
        nlObjReplaceGroup(obj, 3, wing_rails, NULL);
    }
    if (cvs2_is_model(obj, 57)) {
        nlObjReplaceGroup(obj, 3, ground_wide, NULL);
    } else if (cvs2_is_model(obj, 49) || cvs2_is_model(obj, 50) || cvs2_is_model(obj, 59) || cvs2_is_model(obj, 60)) {
        nlObjReplaceGroup(obj, 0, lights_out, NULL);
    }
    for (k = 0; k < (int)(sizeof stands / sizeof stands[0]); k++) {
        if (cvs2_is_model(obj, stands[k].model)) {
            nlObjReplaceGroup(obj, stands[k].grp, stands_near, NULL);
        }
    }
}

static void osaka_draw(int stage, int list, int ord, int* obj) {
    (void)ord;
    if (stage == OSAKA_ARENA) {
        if (list >= 0 && (cvs2_is_model(obj, 4) || cvs2_is_model(obj, 25))) {
            arena_sky(obj);
        }
        if (cvs2_is_model(obj, 55) || cvs2_is_model(obj, 56)) {
            nlObjPutGroupFn(obj, 0, NULL, crowd_under, NULL);
        } else if (cvs2_is_model(obj, 30) || cvs2_is_model(obj, 28)) {
            camera_mast();
        }
    }
}

const STAGE_FILL fill_osaka = { NULL, 0, NULL, 0, osaka_before, osaka_draw };
