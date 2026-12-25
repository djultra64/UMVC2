#include <math.h>

#include "stage_fill_cvs2.h"

#define OSAKA_STORM 40

/* The storm's sky (model 12, 13 in a flash: two groups, x +-2560, y -200..2360, drawn by a work of the stage) turned over
   about each of its edges and corners. A work with a negative scale would be culled, so the copies are drawn here. */
static void storm_sky(int* obj) {
    static const float edge_x[3] = { -2559.0f, 0.0f, 2559.0f }, edge_y[3] = { -199.0f, 0.0f, 2359.0f }; /* a unit inside */
    int i, j, g;
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 3; j++) {
            float m[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
            if (i == 1 && j == 1) {
                continue;
            }
            if (i != 1) {
                m[0] = -1.0f, m[12] = 2.0f * edge_x[i];
            }
            if (j != 1) {
                m[5] = -1.0f, m[13] = 2.0f * edge_y[j];
            }
            for (g = 0; g < 2; g++) {
                nlObjPutGroup(obj, g, m);
            }
        }
    }
}

/* The storm's roof ends at x +-965, short of where the camera sees past a corner. Nothing of it is stretched (the tiles,
   the house, the water on them and the flash's white sheen are drawn to lie on each other):
   - the floor's tiles go on at their own size, its middle segments moved sideways in pairs that abut exactly;
   - the house and the roof behind (with their water and sheen) are drawn again, turned over the line x +-VALLEY, where
     the two roofs meet in a valley and the next gable rises; near that line the roof behind levels out and the gable's
     eave board runs on to it, so that the two halves join in one curve (rear_roof, gable_board);
   - the front trim, whose ends came forward over the floor, runs along the floor's back edge there instead, so that
     it hides neither the fighters' feet nor their shadows. */
#define VALLEY STAGE_ROOF_VALLEY
/* the two middle segments span x -332..0 and 0..333: moved by a whole pair they abut, by 333 they left a unit open */
#define PAIR 665.0f
#define FLOOR_END PAIR      /* where the copies take over from the disc's front strip */
#define FLOOR_BACK -150.0f  /* the floor goes back at least this far everywhere, under the fighters and their shadows */
#define RIPPLE_SHIFT 1050.0f    /* seven of the disc's ripples, 150 apart: the next seven on each side */

/* the floor's cross-section, z, y and the texture's v: the grooves between the tiles, and their ridges */
static const float groove[7][3] = { { -200, 150, 1.000f }, { -172, 96, 0.885f }, { -131, 49, 0.733f }, { -84, 9, 0.566f },
                                    { -30, -21, 0.381f },  { 28, -40, 0.189f },  { 86, -52, 0.000f } };
static const float ridge[7][3] = { { -189, 150, 0.965f }, { -162, 99, 0.856f }, { -123, 54, 0.712f }, { -79, 16, 0.553f },
                                   { -28, -12, 0.377f },  { 28, -31, 0.195f },  { 83, -42, 0.015f } };

/* column k (1 y, 2 v) of a cross-section at depth z */
static float section_at(const float p[7][3], float z, int k) {
    int i;
    if (z <= p[0][0]) {
        return p[0][k];
    }
    for (i = 1; i < 7; i++) {
        if (z <= p[i][0]) {
            return p[i - 1][k] + (p[i][k] - p[i - 1][k]) * (z - p[i - 1][0]) / (p[i][0] - p[i - 1][0]);
        }
    }
    return p[6][k];
}

/* how far back the floor goes at x: the disc's diagonal along the roof down to FLOOR_BACK, and the same turned over
   the valley */
static float floor_back(float x) {
    static const float edge[2][2] = { { 379, -200 }, { 445, FLOOR_BACK } };
    float a = fabsf(x);
    if (a > VALLEY) {
        a = 2.0f * VALLEY - a;
    }
    a = fabsf(a);
    if (a <= edge[0][0]) {
        return edge[0][1];
    }
    if (a < edge[1][0]) {
        return edge[0][1] + (edge[1][1] - edge[0][1]) * (a - edge[0][0]) / (edge[1][0] - edge[0][0]);
    }
    return edge[1][1];
}

/* a middle segment's copy, moved by *user along x and cut at the floor's back edge */
static void floor_copy(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    float z;
    (void)i, (void)argb;
    pos[0] += *(const float*)user;
    z = floor_back(pos[0]);
    if (pos[2] < z) {
        const float (*p)[3] = fabsf(uv[1] - section_at(groove, pos[2], 2)) < fabsf(uv[1] - section_at(ridge, pos[2], 2))
                                  ? groove : ridge;
        pos[2] = z;
        pos[1] = section_at(p, z, 1);
        uv[1] = section_at(p, z, 2);
    }
}

/* the disc's front strip, narrowed to its segments: the copies take over there */
static void floor_front(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    pos[0] = pos[0] > FLOOR_END ? FLOOR_END : pos[0] < -FLOOR_END ? -FLOOR_END : pos[0];
}

/* the front trim, and the water and the sheen on it: past x 600 it is four cross-sections (about x 639, 755, 878 and
   1000), each moved whole toward the floor's back edge, a little lower so that it does not stand there as a wall */
static void trim_back(float pos[3], float a) {
    static const float disc_z[4] = { -66, -10, 50, 110 }, disc_bottom[4] = { -27, -50, -62, -67 };
    static const float to_z[4] = { -105, -125, FLOOR_BACK, FLOOR_BACK }, low[4] = { 0.9f, 0.75f, 0.55f, 0.55f };
    int k = a <= 652.0f ? 0 : a <= 768.0f ? 1 : a <= 891.0f ? 2 : 3;
    if (a > 600.0f) {
        pos[1] = section_at(groove, to_z[k], 1) - 26.0f + (pos[1] - disc_bottom[k]) * low[k];
        pos[2] += to_z[k] - disc_z[k];
    }
}

/* The roof behind (models 39 and 40, group 1) reaches the valley still sloping, its courses of tiles (lines of one v)
   too: mirrored there they made a V. From x 500, where its vertices are, each edge bends to arrive level: k is its
   slope at the valley in y, z and v, taken away a little more at each vertex. Its u ends on the atlas's border, whose
   filter picks up the far side (a pale upright line): kept inside. */
static void rear_roof(float pos[3], float uv[2], float a) {
    static const float k[2][3] = { { -0.29f, 0.47f, -0.000254f }, { -0.017f, -0.56f, 0.000254f } }; /* near, far */
    const float* s = k[pos[2] < -700.0f];
    float d = a - 500.0f;
    if (d > 0.0f) {
        d = d * d / (2.0f * (VALLEY - 500.0f));
        pos[1] -= s[0] * d;
        pos[2] -= s[1] * d;
        uv[1] -= s[2] * d;
    }
    if (uv[0] < 0.006f) {
        uv[0] = 0.006f;
    }
}

/* The gable's eave board (models 39 and 40, group 0: the atlas's bottom bar, v past .94) ends at x +-765, so that the
   two halves stood as cut pieces with nothing between: past x 375 it is drawn out to end at the valley, lifted there to
   come in level. The spray along it (model 59) goes with it. */
static void gable_board(float pos[3], float a) {
    float to, t;
    if (a <= 375.0f) {
        return;
    }
    t = (a - 375.0f) / 390.0f;
    to = a >= 735.0f ? VALLEY : a + (VALLEY - 765.0f) * t * t;
    if (to > 600.0f) {
        t = (to - 600.0f) / (VALLEY - 600.0f);
        pos[1] += 36.0f * t * t;
    }
    pos[0] = pos[0] < 0.0f ? -to : to;
}

/* what a group of the house or the roof is, for roof_end */
enum { PLAIN, ON_TRIM, EAVE, REAR_ROOF, GABLE, SPRAY };

/* a piece of the house or the roof, ended at the valley and shaped for it as *user says */
static void roof_end(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    float a = fabsf(pos[0]);
    int what = *(const char*)user;
    (void)i, (void)argb;
    if (what == ON_TRIM || what == EAVE) {
        /* Only the front board uses this atlas. Its lower edge samples the white gutter
           between strips, visible as a bright seam between the raised ends of the tiles. */
        if (what == EAVE && pos[1] < -21.0f && uv[0] > 0.5f && uv[1] >= 0.09f && uv[1] < 0.17f) {
            uv[1] += 4.0f / 256.0f;
        }
        trim_back(pos, a);
    } else if (what == REAR_ROOF) {
        rear_roof(pos, uv, a < VALLEY ? a : VALLEY);
    } else if ((what == GABLE && uv[1] > 0.94f) || (what == SPRAY && a < 760.0f && pos[2] > -1200.0f)) {
        gable_board(pos, a);
        a = fabsf(pos[0]);
    }
    /* The rear roof ends at 964.707. Snap both it and the lightning sheet to the
       mirror plane so that the two halves meet exactly, even at high resolution. */
    if (a > VALLEY || (what == REAR_ROOF && a > VALLEY - 1.0f)) {
        pos[0] = pos[0] < 0.0f ? -VALLEY : VALLEY;
    }
}

/* models 14 to 59 that are the roof: their groups, and what each group is */
static int roof_model(int* obj, const char** what) {
    static const struct {
        int first, last, groups;
        char what[7];
    } parts[] = { { 39, 39, 2, { GABLE, REAR_ROOF } }, { 40, 40, 3, { GABLE, REAR_ROOF, ON_TRIM } },
                  { 41, 41, 7, { PLAIN, EAVE } }, { 54, 56, 1, { ON_TRIM } }, { 57, 58, 1, { PLAIN } },
                  { 59, 59, 1, { SPRAY } } };
    int k, m;
    for (k = 0; k < (int)(sizeof parts / sizeof parts[0]); k++) {
        for (m = parts[k].first; m <= parts[k].last; m++) {
            if (cvs2_is_model(obj, m)) {
                *what = parts[k].what;
                return parts[k].groups;
            }
        }
    }
    return 0;
}

/* the model's place in the stage's file, if it is one of first..last, else -1 */
static int model_in(int* obj, int first, int last) {
    int m;
    for (m = first; m <= last; m++) {
        if (cvs2_is_model(obj, m)) {
            return m;
        }
    }
    return -1;
}

static void osakastorm_before(int stage, int list, int ord, int* obj) {
    const char* what;
    int g, groups;
    (void)ord;
    if (stage != OSAKA_STORM || list < 0) {
        return;
    }
    if (cvs2_is_model(obj, 14)) {
        nlObjReplaceGroup(obj, 0, floor_front, NULL);
    }
    /* the disc's two end segments are cut along a diagonal: whole segments take their place (osakastorm_draw) */
    if (model_in(obj, 15, 20) >= 0 || model_in(obj, 33, 38) >= 0) {
        nlObjHideGroup(obj, 0);
    }
    groups = roof_model(obj, &what);
    for (g = 0; g < groups; g++) {
        nlObjReplaceGroup(obj, g, roof_end, (void*)(what + g));
    }
}

static void osakastorm_draw(int stage, int list, int ord, int* obj) {
    const char* what;
    int g, groups, side;
    (void)ord;
    if (stage != OSAKA_STORM || list < 0) {
        return;
    }
    if (cvs2_is_model(obj, 12) || cvs2_is_model(obj, 13)) {
        storm_sky(obj);
        return;
    }
    groups = roof_model(obj, &what);
    for (g = 0; g < groups; g++) {
        for (side = -1; side <= 1; side += 2) {
            const float over[16] = { -1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, side * 2.0f * VALLEY, 0, 0, 1 };
            nlObjPutGroupFn(obj, g, over, roof_end, (void*)(what + g));
        }
    }
    /* the floor: models 21 to 26 are the segment left of the middle, 27 to 32 the one right of it, each in its frames;
       each is moved one and two pairs to either side, so that no segment stands beside its own twin */
    if (model_in(obj, 21, 32) >= 0) {
        static float move[4] = { -PAIR * 2, -PAIR, PAIR, PAIR * 2 };
        for (g = 0; g < 4; g++) {
            nlObjPutGroupFn(obj, 0, NULL, floor_copy, &move[g]);
        }
    }
    /* the ripples (models 42 to 53, placed by their works at x -450..450) go on as far as the tiles */
    if (model_in(obj, 42, 53) >= 0) {
        for (side = -1; side <= 1; side += 2) {
            const float move[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, side * RIPPLE_SHIFT, 0, 0, 1 };
            nlObjPutGroup(obj, 0, move);
        }
    }
}

const STAGE_FILL fill_osakastorm = { NULL, 0, NULL, 0, osakastorm_before, osakastorm_draw };
