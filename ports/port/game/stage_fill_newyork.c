#include "stage_fill_cvs2.h"

#define NEW_YORK 38

/* New York: the building at the left (9-12, and 20 behind it), the fence at the right (14 and 16, with model 12, moved in
   src/stg_newyork.c), the billboard with what is at its foot (7 and 13, with the figure and the sign) and the skylights
   (8). The camera at its ends otherwise goes past the side buildings' walls, which have no back: their stairs and roofs
   are left in the air. Span and extra as src/stg_newyork.c's. */
static const CVS2_PIECE new_york_pieces[] = {
    { 9, -850.0f }, { 10, -850.0f }, { 11, -850.0f }, { 12, -850.0f }, { 20, -850.0f }, { 14, 850.0f }, { 16, 850.0f },
    { 7, 350.0f }, { 13, 350.0f }, { 8, -477.0f },
};

/* New York: the sky (model 11, one quad x -1807..1905, y -150..1693, drawn by a work of the stage) turned over each of
   its edges and corners */
static void new_york_sky(int* obj) {
    static const float edge_x[2] = { -1806.0f, 1903.0f }, edge_y[2] = { -149.0f, 1692.0f };    /* a unit inside: no seam */
    int i, j;
    for (i = -1; i < 2; i++) {
        for (j = -1; j < 2; j++) {
            float m[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
            if (i < 0 && j < 0) {
                continue;
            }
            if (i >= 0) {
                m[0] = -1.0f, m[12] = 2.0f * edge_x[i];
            }
            if (j >= 0) {
                m[5] = -1.0f, m[13] = 2.0f * edge_y[j];
            }
            nlObjPutGroup(obj, 0, m);
        }
    }
}

/* New York: the roof's floor is model 0's groups 17 and 18, with the step up to its raised left side in group 19 and a
   curb along each side (x +-650..680, 30 high). From this camera it has gaps: the game's culling drops the step's faces,
   two of them are not there (x -262 from z -850 to -551, and z -551, which the model has at z -850, under the raised
   floor), and the curbs are open at their near end (z 290) with no floor under them. The faces are drawn from both sides
   instead, the two made in the same material, the curbs closed, and all of it turned over x +-680 with the floor. */
static void new_york_roof(int* obj) {
    static const NL_PV step_x[4] = { { -262, 0, -850, 0.361f, 0.139f, 0xffffffffu }, { -262, 0, -551, 0.550f, 0.139f, 0xffffffffu },
                                     { -262, 10, -850, 0.361f, 0.127f, 0xffffffffu }, { -262, 10, -551, 0.550f, 0.127f, 0xffffffffu } };
    static const NL_PV step_z[4] = { { -340, 0, -551, 0.0f, 0.127f, 0xffffffffu }, { -262, 0, -551, 0.061f, 0.127f, 0xffffffffu },
                                     { -340, 10, -551, 0.0f, 0.139f, 0xffffffffu }, { -262, 10, -551, 0.061f, 0.139f, 0xffffffffu } };
    /* the near ends, in the curbs' own side texture and shade */
    static const NL_PV end_l[4] = { { -680, 0, 290, 0.064f, 0.486f, 0xff976ad9u }, { -650, 0, 290, 0.064f, 0.502f, 0xff976ad9u },
                                    { -680, 30, 290, 0.033f, 0.486f, 0xff976ad9u }, { -650, 30, 290, 0.033f, 0.502f, 0xff976ad9u } };
    static const NL_PV end_r[4] = { { 650, 0, 290, 0.939f, 0.998f, 0xff976ad7u }, { 680, 0, 290, 0.939f, 0.982f, 0xff976ad7u },
                                    { 650, 30, 290, 0.971f, 0.998f, 0xff976ad7u }, { 680, 30, 290, 0.971f, 0.982f, 0xff976ad7u } };
    static const float turn[3][2] = { { 1.0f, 0.0f }, { -1.0f, -1360.0f }, { -1.0f, 1360.0f } };    /* x' = x * [0] + [1] */
    int i, g;
    for (i = 0; i < 3; i++) {
        float m[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
        m[0] = turn[i][0], m[12] = turn[i][1];
        for (g = 17; i > 0 && g <= 18; g++) {
            nlObjPutGroup(obj, g, m);
        }
        nlObjPutGroup(obj, 19, m);
        nlObjPutMesh(obj, 19, step_x, 4, NULL, 0, NL_UV_GROUP, m);
        nlObjPutMesh(obj, 19, step_z, 4, NULL, 0, NL_UV_GROUP, m);
        nlObjPutMesh(obj, 18, end_l, 4, NULL, 0, NL_UV_GROUP, m);
        nlObjPutMesh(obj, 18, end_r, 4, NULL, 0, NL_UV_GROUP, m);
    }
}

static void newyork_before(int stage, int list, int ord, int* obj) {
    if (stage != NEW_YORK) {
        return;
    }
    if (list == -1 && ord == 0) {
        cvs2_spread(obj, new_york_pieces, (int)(sizeof new_york_pieces / sizeof new_york_pieces[0]), STAGE_NYC_SPAN, STAGE_NYC_EXTRA);
        nlObjHideGroup(obj, 19);    /* drawn by new_york_roof */
    }
}

static void newyork_draw(int stage, int list, int ord, int* obj) {
    if (stage != NEW_YORK) {
        return;
    }
    if (list >= 0 && cvs2_is_model(obj, 11)) {
        new_york_sky(obj);
    }
    if (list == -1 && ord == 0) {
        /* the far city (group 3, z -2800) stops at y -80, above the sky's lower edge: in a jump it shows past the roof's
           far edge with sky under it. It goes on down, turned over that edge. */
        static const float city[16] = { 1, 0, 0, 0, 0, -1, 0, 0, 0, 0, 1, 0, 0, -160, 0, 1 };
        nlObjPutGroup(obj, 3, city);
        new_york_roof(obj);
    }
}

const STAGE_FILL fill_newyork = { NULL, 0, NULL, 0, newyork_before, newyork_draw };
