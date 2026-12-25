#include <math.h>
#include <string.h>

#include "stage_fill_cvs2.h"

#define KINDERDIJK 35

/* Kinderdijk: the three near windmills' towers (groups 4-6, 7, 8-9), at their sails' x (src/stg_kinderdijk.c, whose span
   and extra must be these). The farthest tower (10, 11), the trees (15, 16) and the bushes (12-14) are below. */
static const CVS2_PIECE kinderdijk_pieces[] = {
    { 4, 60.0f }, { 5, 60.0f }, { 6, 60.0f }, { 7, 1100.0f }, { 8, -1260.0f }, { 9, -1260.0f },
    /* Four vertices along this narrow strip are shared with the main tower (group 5). */
    { 17, 60.0f },
};

/* ---- the farthest windmill ------------------------------------------------------------------------------------------
   The model has it half the size of the others, a speck on the horizon: here as large as they are, so only its distance
   makes it small. Scale about the foot, with the same anchor as the animated sails. */
static void far_tower(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb;
    pos[0] = STAGE_KIN_FAR_X + *(const float*)user + STAGE_KIN_FAR_SCALE * (pos[0] - STAGE_KIN_FAR_X);
    pos[1] = STAGE_KIN_FAR_Y + STAGE_KIN_FAR_SCALE * (pos[1] - STAGE_KIN_FAR_Y);
    pos[2] = STAGE_KIN_FAR_Z + STAGE_KIN_FAR_SCALE * (pos[2] - STAGE_KIN_FAR_Z);
}

/* ---- the model's own ground -----------------------------------------------------------------------------------------
   Groups 0 (meadow and hills), 1 (near bank), 2 (path) and 3 (right bank) are read where they are, so that the land
   made here meets them at their own height and colour: it passes just under them and leaves their edges at the height
   they end at. Its own camera never sees those edges; MvC2's does. */
#define GROUND_TRIS 2600
#define GROUND_EDGE 1200

typedef struct {
    float x, y, z, c[3];    /* c: the colour as drawn, texture times vertex colour */
} GV;

static GV ground_tri[GROUND_TRIS][3], ground_edge[GROUND_EDGE];
static int ground_tris, ground_edges;

static uint32_t word(const uint8_t* p) {
    uint32_t w;
    memcpy(&w, p, 4);
    return w;
}

static void mix(float out[3], const float a[3], const float b[3], float t) {
    int k;
    for (k = 0; k < 3; k++) {
        out[k] = a[k] + (b[k] - a[k]) * t;
    }
}

static float smooth(float t) {
    t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
    return t * t * (3.0f - 2.0f * t);
}

/* the average colour of the texture around a vertex: group 0's atlas (texture 11) has a flat green that pales to the
   right, its hills' green and their pale paint; the other groups are grass or earth all over */
static void texel(int grp, float u, float v, float out[3]) {
    static const float flat[3] = { 131, 186, 98 }, pale[3] = { 222, 236, 180 }, hill[3] = { 142, 182, 70 },
                       haze[3] = { 218, 230, 180 }, rock[3] = { 148, 158, 104 }, bank[3] = { 110, 118, 58 },
                       path[3] = { 104, 160, 55 }, earth[3] = { 141, 150, 80 }, sward[3] = { 136, 177, 82 };
    if (grp == 0 && v > 0.6f && v < 0.76f && u < 0.26f) {
        float t = (u - 0.13f) / 0.118f;
        mix(out, flat, pale, t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t);
    } else {
        const float* c = grp == 1 ? bank : grp == 2 ? path : grp == 3 ? (v > 0.5f ? sward : earth) : v >= 0.3f ? rock : u < 0.66f ? hill : haze;
        memcpy(out, c, sizeof(float) * 3);
    }
}

/* the least height of the model's ground over x, z; 0 where there is none */
static int ground_at(float x, float z, float* low) {
    int i, hits = 0;
    for (i = 0; i < ground_tris; i++) {
        const GV* a = &ground_tri[i][0];
        const GV* b = &ground_tri[i][1];
        const GV* c = &ground_tri[i][2];
        float den = (b->z - c->z) * (a->x - c->x) + (c->x - b->x) * (a->z - c->z), l1, l2, y;
        if (fabsf(den) < 1.0f) {
            continue;
        }
        l1 = ((b->z - c->z) * (x - c->x) + (c->x - b->x) * (z - c->z)) / den;
        l2 = ((c->z - a->z) * (x - c->x) + (a->x - c->x) * (z - c->z)) / den;
        if (l1 < -0.001f || l2 < -0.001f || l1 + l2 > 1.001f) {
            continue;
        }
        y = l1 * a->y + l2 * b->y + (1.0f - l1 - l2) * c->y;
        if (!hits || y < *low) {
            *low = y;
        }
        hits++;
    }
    return hits > 0;
}

/* The model's ground goes on to the sides with its own groups turned over, a little under the originals: the near bank
   at both ends and the right bank at its right end. That last end is crooked, so the right bank
   is turned over about its outline itself, depth by depth: both halves share the outline's points and no seam shows.
   These copies are ground too, so the land passes under them. */
static const struct {
    int grp;
    float axis, dy;    /* group 3 follows the curved right bank */
} more[] = { { 1, -1110.0f, -3.0f }, { 1, 1000.0f, -5.0f }, { 3, 0.0f, -0.5f } };
#define MORE (int)(sizeof more / sizeof more[0])

/* the right bank's right end: x by z */
static float bank_end(float z) {
    static const float end[][2] = { { -920, 1078 }, { -997, 1108 }, { -1061, 1133 }, { -1119, 1410 }, { -1241, 1451 } };
    int i;
    if (z >= end[0][0]) {
        return end[0][1];
    }
    for (i = 1; i < 5; i++) {
        if (z >= end[i][0]) {
            return end[i - 1][1] + (end[i][1] - end[i - 1][1]) * (z - end[i - 1][0]) / (end[i][0] - end[i - 1][0]);
        }
    }
    return end[4][1];
}

/* the depth of the meadow's pale hill card right of the middle mill (far_card) */
#define FAR_CARD_Z -2452.0f

#define EAST_CROWN 0xffadcd8fu
#define EAST_FOOT  0xff78ad59u

/* Widen only the meadow's outer grass panels and the west end of the track.
   Both the renderer and the terrain sampler use this same contour. */
static void widen(int group, float* x, float* y, float z, float v, uint32_t* colour) {
    if (group == 0 && *x > 540.0f && *x < 1300.0f && z > FAR_CARD_Z + 1.0f && z < -1600.0f && *y < 15.0f
            && (v < 0.14f || v > 0.25f)) {
        /* The far strip of meadow carries a windmill's shadow, hard-edged and left behind now that the mill stands
           further out, and a bluer green that cuts a wedge against the mound in front: one green, the near meadow's. */
        *colour = 0xffd7ef9du;
    } else if (group == 2 && *x < -375.0f) {
        float d = -375.0f - *x;
        *x -= 1.28f * d * d / (d + 118.0f);
    } else if (group == 0 && *x > 1500.0f && z < -2100.0f && v > 0.14f && v < 0.20f) {
        /* The cut end faces the sun. Ease the bright edge into the grass below it. */
        *colour = *y > 0.0f ? EAST_CROWN : EAST_FOOT;
    } else if (group == 0 && v > 0.61f && v < 0.76f) {
        if (*x < -1050.0f) {
            float d = -1050.0f - *x;
            *x -= 2.25f * d * d / (d + 95.0f);
            if (d > 250.0f) {
                *colour = 0xffb8d7a0u;
                *y -= 12.0f;
            }
        } else if (*x > 1150.0f) {
            float d = *x - 1150.0f;
            *x += 1.76f * d * d / (d + 95.0f);
            if (d > 400.0f) {
                *y -= 32.0f * smooth((-z - 1500.0f) / 475.0f);
                *colour = 0xffd7e8c5u;
            }
        }
    }
}

static void widen_track(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)user;
    widen(2, &pos[0], &pos[1], pos[2], uv[1], argb);
}

static void widen_meadow(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)user;
    widen(0, &pos[0], &pos[1], pos[2], uv[1], argb);
    if (fabsf(pos[2] - FAR_CARD_Z) < 1.0f) {
        pos[1] = -400.0f;    /* drawn again by far_card, under the ground here */
    }
}

static const int least[3] = { 0x9a, 0xd0, 0x84 };    /* a copy's darkest vertex colour, red green blue */

static float more_x(int which, float x, float z) {
    if (more[which].grp == 3) {
        /* Keep the curved edge fixed and move the far end of the bank past the camera. */
        float edge = bank_end(z);
        return edge + (edge - x) * 1.57f;
    }
    return 2.0f * more[which].axis - x;
}

/* the model's ground read: its triangles, and the vertices of them that lie on its outline */
static void ground_read(const int* obj) {
    static GV seen[GROUND_EDGE * 2];
    const uint8_t* p = (const uint8_t*)obj + 24;
    int g, i, k, nseen = 0, first[5] = { 0 };
    ground_tris = ground_edges = 0;
    for (g = 0; g < 4 && word(p) != 0; g++, p += 80 + (int32_t)word(p + 76)) {
        const uint8_t* prim = p + 80;
        const uint8_t* end = prim + (int32_t)word(p + 76);
        while (prim < end && (int32_t)word(prim) > 0) {
            uint32_t head = word(prim);
            int n = (int32_t)word(prim + 4) * (head & 8 ? 3 : 1);
            GV last[3];
            prim += 8;
            for (i = 0; i < n; i++) {
                int full = word(prim) & 1;
                const uint8_t* r = full ? prim : prim + 8 + (int32_t)word(prim + 4);
                GV v;
                float uv[2], t[3];
                uint32_t argb = word(r + 16);
                prim += full ? 32 : 8;
                memcpy(&v.x, r, 4), memcpy(&v.y, r + 4, 4), memcpy(&v.z, r + 8, 4);
                memcpy(uv, r + 24, 8);
                widen(g, &v.x, &v.y, v.z, uv[1], &argb);
                texel(g, uv[0], uv[1], t);
                for (k = 0; k < 3; k++) {
                    v.c[k] = t[k] * (float)(argb >> (16 - 8 * k) & 255) / 255.0f;
                }
                for (k = 0; k < nseen; k++) {
                    if (fabsf(seen[k].x - v.x) + fabsf(seen[k].y - v.y) + fabsf(seen[k].z - v.z) < 1.0f) {
                        break;
                    }
                }
                if (k == nseen && nseen < GROUND_EDGE * 2) {
                    seen[nseen++] = v;
                }
                last[i % 3] = v;
                if ((head & 8 ? i % 3 == 2 : i >= 2) && ground_tris < GROUND_TRIS) {
                    memcpy(ground_tri[ground_tris++], last, sizeof last);
                }
            }
        }
        first[g + 1] = ground_tris;
    }
    for (k = 0; k < MORE; k++) {
        for (i = first[more[k].grp]; i < first[more[k].grp + 1] && ground_tris < GROUND_TRIS; i++, ground_tris++) {
            int j, at;
            for (j = 0; j < 3; j++) {
                GV v = ground_tri[i][j];
                v.x = more_x(k, v.x, v.z);
                v.y += more[k].dy;
                if (more[k].grp == 3) {    /* lightened as more_ground draws it */
                    static const float earth[3] = { 141, 150, 80 };
                    int at_c;
                    for (at_c = 0; at_c < 3; at_c++) {
                        float floor_c = earth[at_c] * (float)least[at_c] / 255.0f;
                        v.c[at_c] = v.c[at_c] > floor_c ? v.c[at_c] : floor_c;
                    }
                }
                ground_tri[ground_tris][j] = v;
                for (at = 0; at < nseen; at++) {
                    if (fabsf(seen[at].x - v.x) + fabsf(seen[at].y - v.y) + fabsf(seen[at].z - v.z) < 1.0f) {
                        break;
                    }
                }
                if (at == nseen && nseen < GROUND_EDGE * 2) {
                    seen[nseen++] = v;
                }
            }
        }
    }
    for (i = 0; i < nseen; i++) {
        static const float around[8][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 }, { .7f, .7f }, { -.7f, .7f },
                                            { .7f, -.7f }, { -.7f, -.7f } };
        float low;
        for (k = 0; k < 8; k++) {
            if (!ground_at(seen[i].x + 25.0f * around[k][0], seen[i].z + 25.0f * around[k][1], &low)) {
                if (ground_edges < GROUND_EDGE) {
                    ground_edge[ground_edges++] = seen[i];
                }
                break;
            }
        }
    }
}

/* ---- the land beyond the model --------------------------------------------------------------------------------------
   One surface from the near bank to the far hills, the same from every camera: no bands laid over each other, so no
   straight seams between them. */

/* away from the model: level meadow, low hummocks at the far sides, a row of green swells and the pale hills */
static float land_y(float x, float z) {
    float y, side = smooth((fabsf(x) - 1700.0f) / 700.0f) * smooth((-z - 1250.0f) / 400.0f) * smooth((z + 2900.0f) / 500.0f);
    float crest1 = -14.0f + 38.0f * (1.0f + sinf(x / 610.0f + 2.6f)) + 17.0f * (1.0f + sinf(x / 270.0f + 0.3f));
    float crest2 = 50.0f + 75.0f * (1.0f + sinf(x / 870.0f + 0.4f)) + 35.0f * (1.0f + sinf(x / 330.0f + 2.1f));
    if (z >= -4650.0f) {
        y = -34.0f + 26.0f * side * (1.0f + sinf(x / 290.0f + z / 210.0f)) * (0.75f + 0.25f * sinf(x / 530.0f - z / 370.0f));
    } else if (z >= -5250.0f) {
        y = -34.0f + (crest1 + 34.0f) * smooth((-z - 4650.0f) / 600.0f);
    } else if (z >= -6300.0f) {
        y = crest1 + (-48.0f - crest1) * smooth((-z - 5250.0f) / 1050.0f);
    } else {
        y = -48.0f + (crest2 + 48.0f) * smooth((-z - 6300.0f) / 1000.0f);
    }
    y += 10.0f * smooth((-z - 2000.0f) / 900.0f) * smooth((z + 4850.0f) / 650.0f)
            * (1.0f + sinf(0.0042f * x + z / 440.0f)) * (0.8f + 0.2f * sinf(x / 90.0f));
    return y;
}

/* fields a shade apart, paling toward the horizon */
static void land_colour(float x, float z, float c[3]) {
    static const float meadow[3] = { 106, 160, 60 }, far_off[3] = { 204, 222, 166 };
    float k = 1.0f + 0.09f * sinf(x / 530.0f + z / 910.0f) * sinf(x / 1370.0f - z / 430.0f + 1.3f)
            + 0.04f * sinf(x / 170.0f - z / 260.0f) * sinf(x / 310.0f + z / 190.0f);
    int i;
    mix(c, meadow, far_off, smooth((-z - 2900.0f) / 4400.0f));
    for (i = 0; i < 3; i++) {
        c[i] *= k;
    }
}

typedef struct {
    float y, c[3];
} NODE;

/* the land at x, z, one vertex of a grid of half steps hx, hz: just under the model's ground where that covers it, else
   going from the height and colour of the model's outline to the open land's. Behind the outline (away from the camera)
   the model's hills come down more quickly, so as not to grow round the windmills' feet. */
static void land_at(float x, float z, float hx, float hz, NODE* n) {
    float low = 0.0f, lowest = 0.0f, sum = 0.0f, y = 0.0f, c[3] = { 0, 0, 0 }, near = 1e30f, far_c[3], t;
    int i, k, hits = 0, samples = 0;
    for (i = -1; i <= 1; i++) {
        for (k = -1; k <= 1; k++, samples++) {
            if (ground_at(x + (float)i * hx, z + (float)k * hz, &low)) {
                lowest = !hits || low < lowest ? low : lowest;
                hits++;
            }
        }
    }
    for (i = 0; i < ground_edges; i++) {
        const GV* e = &ground_edge[i];
        float dx = x - e->x, dz = z - e->z, d2 = dx * dx + dz * dz * (dz < 0.0f ? 3.0f : 1.0f), w;
        near = d2 < near ? d2 : near;
        w = 1.0f / ((d2 + 1600.0f) * (d2 + 1600.0f));
        sum += w;
        y += w * e->y;
        for (k = 0; k < 3; k++) {
            c[k] += w * e->c[k];
        }
    }
    n->y = land_y(x, z);
    land_colour(x, z, n->c);
    if (sum > 0.0f) {
        t = smooth(sqrtf(near) / 650.0f);
        n->y = (y / sum - 8.0f) + (n->y - (y / sum - 8.0f)) * t;
        memcpy(far_c, n->c, sizeof far_c);
        for (k = 0; k < 3; k++) {
            c[k] /= sum;
        }
        mix(n->c, c, far_c, t);
    }
    if (hits == samples) {
        n->y = lowest - 9.0f;
    } else if (hits && n->y > lowest - 9.0f) {
        n->y = lowest - 9.0f;
    }
}

#define COLS 105            /* every 82.5 units as far as the camera sees, then every 425 out to 8400 */
static float col_x(int c) {
    return c < 12 ? -8400.0f + 425.0f * (float)c : c <= 92 ? -3300.0f + 82.5f * (float)(c - 12) : 3300.0f + 425.0f * (float)(c - 92);
}

/* the near land takes the path's grass, the rest one plain colour, as the model's own ground does */
static const float near_z[] = { -640, -700, -760, -840, -920, -1000, -1080, -1160, -1250 };
static const float land_z[] = { -1250, -1330, -1420, -1510, -1600, -1700, -1800, -1900, -2000, -2100, -2200, -2300, -2400,
                                -2500, -2650, -2850, -3100, -3400, -3750, -4150, -4650, -4950, -5250, -5700, -6300, -6800,
                                -7300 };
#define NEAR_ROWS (int)(sizeof near_z / sizeof near_z[0])
#define LAND_ROWS (int)(sizeof land_z / sizeof land_z[0])
static NODE near_land[NEAR_ROWS][COLS], land[LAND_ROWS][COLS];
static int land_made;

static void land_rows(NODE (*out)[COLS], const float* z, int rows) {
    int r, c;
    for (r = 0; r < rows; r++) {
        float hz = 0.5f * fabsf(z[r + 1 < rows ? r + 1 : r - 1] - z[r]);
        for (c = 0; c < COLS; c++) {
            float hx = 0.5f * (col_x(c + 1 < COLS ? c + 1 : c) - col_x(c ? c - 1 : c)) * 0.5f;
            land_at(col_x(c), z[r], hx, hz < 70.0f ? hz : 70.0f, &out[r][c]);
        }
    }
}

static uint32_t argb_of(const float c[3], const float of[3]) {
    uint32_t out = 0xff000000u;
    int k;
    for (k = 0; k < 3; k++) {
        float v = c[k] * 255.0f / of[k];
        out |= (uint32_t)(v < 0.0f ? 0 : v > 255.0f ? 255 : (int)v) << (16 - 8 * k);
    }
    return out;
}

/* The near land's grass is one even strip of the path's texture (v 0.76 to 0.99), there and back row by row: its average
   colour is the same everywhere, so it meets the plain land without a line. */
static const float sward[3] = { 121, 176, 71 };

static void land_draw(int* obj) {
    static const float white[3] = { 255, 255, 255 };
    NL_PV m[2 * COLS];
    int r, c, k;
    for (r = 0; r + 1 < NEAR_ROWS; r++) {
        for (c = 0; c < COLS; c++) {
            for (k = 0; k < 2; k++) {
                const NODE* n = &near_land[r + k][c];
                m[2 * c + k] = (NL_PV){ col_x(c), n->y, near_z[r + k], col_x(c) / 640.0f, (r + k) & 1 ? 0.99f : 0.76f,
                                        argb_of(n->c, sward) };
            }
        }
        nlObjPutMesh(obj, 2, m, 2 * COLS, NULL, 0, NL_UV_MIRROR | NL_MESH_VTXCOL, NULL);
    }
    for (r = 0; r + 1 < LAND_ROWS; r++) {
        for (c = 0; c < COLS; c++) {
            for (k = 0; k < 2; k++) {
                const NODE* n = &land[r + k][c];
                /* a patch of plain white in the meadow's atlas: the vertex colour is the colour drawn */
                m[2 * c + k] = (NL_PV){ col_x(c), n->y, land_z[r + k], c & 1 ? 0.32f : 0.27f, k ? 0.73f : 0.68f,
                                        argb_of(n->c, white) };
            }
        }
        nlObjPutMesh(obj, 0, m, 2 * COLS, NULL, 0, NL_UV_CLAMP | NL_MESH_VTXCOL, NULL);
    }
}

/* under the near land's front edge, the bank's face goes on down past the bottom of the screen */
static void land_apron(int* obj) {
    NL_PV m[2 * COLS];
    int c;
    for (c = 0; c < COLS; c++) {
        const NODE* n = &near_land[0][c];
        float shade[3] = { n->c[0] * 0.7f, n->c[1] * 0.7f, n->c[2] * 0.7f };
        m[2 * c] = (NL_PV){ col_x(c), n->y - 420.0f, near_z[0], col_x(c) / 640.0f, 0.99f, argb_of(shade, sward) };
        m[2 * c + 1] = (NL_PV){ col_x(c), n->y, near_z[0], col_x(c) / 640.0f, 0.76f, argb_of(n->c, sward) };
    }
    nlObjPutMesh(obj, 2, m, 2 * COLS, NULL, 0, NL_UV_MIRROR | NL_MESH_VTXCOL, NULL);
}

/* A copy of a ground group (one of more). Lighten the far bank where its original shadow
   would land in open grass. */
static void more_ground(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    int which = *(const int*)user, k;
    (void)i, (void)uv;
    pos[0] = more_x(which, pos[0], pos[2]);
    pos[1] += more[which].dy;
    if (more[which].grp == 3) {
        uint32_t out = *argb & 0xff000000u;
        for (k = 0; k < 3; k++) {
            int v = *argb >> (16 - 8 * k) & 255;
            out |= (uint32_t)(v > least[k] ? v : least[k]) << (16 - 8 * k);
        }
        *argb = out;
    }
}

/* The model's ground has two hills that are upright cards cut off in the middle (at x -1450 and x 1561): each goes on
   outward from the cut's own height and colours, coming down to the land and taking its colour. */
typedef struct {
    float edge, side, z, top, foot;
    uint32_t argb_top, argb_foot;
    float paint[3];    /* the card's texture there */
} HILL;

static const HILL hills[2] = {
    { -1450.0f, -1.0f, -1527.0f, 62.0f, -40.0f, 0xffa1b38du, 0xff7ca052u, { 121, 144, 83 } },
    { 1561.0f, 1.0f, -2222.0f, 78.0f, -40.0f, EAST_CROWN, EAST_FOOT, { 218, 230, 180 } },
};

#define HILL_COLS 24

static void hill_on(int* obj, const HILL* h) {
    static const float white[3] = { 255, 255, 255 };
    NL_PV m[2 * HILL_COLS];
    int i, k, row;
    for (row = 0; row < 2; row++) {
        for (i = 0; i < HILL_COLS; i++) {
            float t = (float)i / (HILL_COLS - 1), x = h->edge + h->side * (620.0f * t - 2.0f);
            float top = h->foot + (h->top - h->foot) * (1.0f - smooth(t * (1.45f - 0.45f * t)));
            top -= 48.0f * t * (1.0f - t) * (1.0f - t);
            for (k = 0; k < 2; k++) {
                float up = 0.5f * (float)(row + k), land_c[3], c[3];
                int j;
                land_colour(x, h->z, land_c);
                for (j = 0; j < 3; j++) {
                    float foot = (float)(h->argb_foot >> (16 - 8 * j) & 255), crown = (float)(h->argb_top >> (16 - 8 * j) & 255);
                    c[j] = h->paint[j] * (foot + (crown - foot) * up) / 255.0f;
                }
                mix(c, c, land_c, smooth(t * 1.3f));
                m[2 * i + k] = (NL_PV){ x, h->foot + (top - h->foot) * up, h->z + 42.0f * t + (h->side > 0.0f ? 26.0f : 0.0f) * (1.0f - up), k ? 0.32f : 0.27f, i & 1 ? 0.73f : 0.68f,
                                        argb_of(c, white) };
            }
        }
        nlObjPutMesh(obj, 0, m, 2 * HILL_COLS, NULL, 0, NL_UV_CLAMP | NL_MESH_VTXCOL, NULL);
    }
}

/* The model's pale hill behind the small tree is a flat card of five straight edges that stops short, in sight to the
   right of the middle mill. The same card, with a curved ridge through much the same heights that goes on down to the
   ground behind the right mill: its own texture and vertex colours. */
typedef struct {
    float x, u, v;    /* v: the texture's row at the ridge */
    uint32_t argb_top, argb_foot;
} RIDGE;

static const RIDGE ridge[] = {
    { 400.0f, 0.564f, 0.155f, 0xff8eb666u, 0xff8eb666u },
    { 560.0f, 0.640f, 0.193f, 0xff99c36fu, 0xff99bf6eu },
    { 716.0f, 0.750f, 0.228f, 0xffb4cb9du, 0xffb4d791u },
    { 840.0f, 0.830f, 0.222f, 0xffcfe2b8u, 0xffaaca87u },
    { 980.0f, 0.916f, 0.207f, 0xffdcebc8u, 0xff99b87au },
    { 1130.0f, 0.830f, 0.190f, 0xffc4d8a8u, 0xff99b87au },
    { 1320.0f, 0.700f, 0.155f, 0xff99b87au, 0xff99b87au },
};
#define RIDGE_POINTS (int)(sizeof ridge / sizeof ridge[0])
#define RIDGE_COLS 48
#define RIDGE_CREST 980.0f
#define RIDGE_LOW (-19.0f)
#define RIDGE_HIGH 79.0f

static uint32_t argb_mix(uint32_t a, uint32_t b, float t) {
    uint32_t out = 0xff000000u;
    int k;
    for (k = 0; k < 24; k += 8) {
        float from = (float)(a >> k & 255), to = (float)(b >> k & 255);
        out |= (uint32_t)(from + (to - from) * t + 0.5f) << k;
    }
    return out;
}

static void far_card(int* obj) {
    const float left = ridge[0].x, right = ridge[RIDGE_POINTS - 1].x;
    NL_PV m[2 * RIDGE_COLS];
    int c, i = 0;
    for (c = 0; c < RIDGE_COLS; c++) {
        float x = left + (right - left) * (float)c / (RIDGE_COLS - 1), t, rise, u;
        const RIDGE* a;
        const RIDGE* b;
        while (i + 2 < RIDGE_POINTS && x > ridge[i + 1].x) {
            i++;
        }
        a = &ridge[i], b = &ridge[i + 1];
        t = (x - a->x) / (b->x - a->x);
        /* a quarter wave up to the crest, half a wave down: no corner anywhere along it */
        rise = x < RIDGE_CREST ? sinf(1.5707963f * (x - left) / (RIDGE_CREST - left))
                               : 0.5f + 0.5f * cosf(3.14159265f * (x - RIDGE_CREST) / (right - RIDGE_CREST));
        u = a->u + (b->u - a->u) * t;
        m[2 * c] = (NL_PV){ x, -30.0f, FAR_CARD_Z, u, 0.152f, argb_mix(a->argb_foot, b->argb_foot, t) };
        m[2 * c + 1] = (NL_PV){ x, RIDGE_LOW + (RIDGE_HIGH - RIDGE_LOW) * rise, FAR_CARD_Z, u, a->v + (b->v - a->v) * t,
                                argb_mix(a->argb_top, b->argb_top, t) };
    }
    nlObjPutMesh(obj, 0, m, 2 * RIDGE_COLS, NULL, 0, NL_UV_CLAMP | NL_MESH_VTXCOL, NULL);
}

/* ---- bushes and trees ------------------------------------------------------------------------------------------------
   The model's three bush cards end in a straight upright cut through the foliage (its camera never saw the cuts). Each
   is drawn here with the cut end's height brought round to the ground, the leaves' own outline with it, and its foot
   following the land. */
typedef struct {
    int grp;
    float u0, u1, v0, v1;    /* foot v0, crown v1 */
    float cut_left, cut_right;    /* how much of the width is rounded off at each end; 0 where the leaves end on their own */
} BUSH;

static const BUSH bush_kind[3] = {
    { 12, 0.004f, 0.996f, 0.504f, 0.996f, 0.36f, 0.0f },
    { 13, 0.004f, 0.395f, 0.256f, 0.488f, 0.0f, 0.40f },
    /* crown short of the atlas's next picture (v 0.5), whose edge showed as a fine line round the cut end */
    { 14, 0.473f, 0.996f, 0.002f, 0.480f, 0.44f, 0.0f },
};

#define BUSH_COLS 13
#define BUSH_FADE 0.3f

static float round_off(float t, float width) {
    float k;
    /* Rounding a natural end squeezed the whole height of the texture into a sliver: a fine pale line. */
    if (width <= 0.0f || t >= width) {
        return 1.0f;
    }
    k = 1.0f - t / width;
    return sqrtf(1.0f - k * k);
}

static void bush_card(NL_PV* low, NL_PV* high, int kind, float x, float z, float w, float h, int flip) {
    const BUSH* b = &bush_kind[kind];
    int i;
    for (i = 0; i < BUSH_COLS; i++) {
        /* columns closer together toward both ends, where the outline turns */
        float t = 0.5f - 0.5f * cosf(3.14159265f * (float)i / (BUSH_COLS - 1));
        float at = x + (flip ? 0.5f - t : t - 0.5f) * w, u = b->u0 + (b->u1 - b->u0) * t;
        float tall = h * round_off(t, b->cut_left) * round_off(1.0f - t, b->cut_right), foot;
        /* Shade the foot against the meadow without relying on alpha blending of a cutout. */
        float mid_v = b->v0 + (b->v1 - b->v0) * BUSH_FADE;
        NODE n;
        land_at(at, z, 20.0f, 20.0f, &n);
        foot = n.y - 9.0f;
        low[2 * i] = (NL_PV){ at, foot, z, u, b->v0, 0xff90a870u };
        low[2 * i + 1] = (NL_PV){ at, foot + tall * BUSH_FADE, z, u, mid_v, 0xffd8e4c4u };
        high[2 * i] = low[2 * i + 1];
        high[2 * i + 1] = (NL_PV){ at, foot + tall, z, u, b->v1, 0xffffffffu };
    }
}

/* a clump: two or three cards of different kinds, overlapped so that no two clumps have one outline */
typedef struct {
    float dx, dz, w, h;
    int kind, flip;    /* w 0: no card */
} CARD;

static const CARD clump_cards[3][3] = {
    { { 0, 0, 450, 275, 2, 0 }, { -170, 7, 230, 150, 1, 0 }, { 190, 13, 330, 175, 0, 1 } },
    { { 0, 0, 420, 215, 0, 0 }, { 175, 8, 210, 175, 1, 1 }, { 0, 0, 0, 0, 0, 0 } },
    { { 0, 0, 250, 250, 2, 1 }, { -150, 9, 320, 160, 0, 0 }, { 130, 15, 170, 115, 1, 0 } },
};

static const struct {
    float x, z, size;
    int clump;
} clumps[] = {
    { -4300.0f, -4300.0f, 1.0f, 0 }, { -3350.0f, -3500.0f, 0.8f, 2 }, { -3150.0f, -4500.0f, 1.1f, 1 },
    { 250.0f, -4550.0f, 0.9f, 2 }, { 1550.0f, -4100.0f, 1.0f, 1 }, { 2050.0f, -3300.0f, 0.7f, 2 },
    { 2750.0f, -4600.0f, 1.2f, 0 }, { 3600.0f, -3700.0f, 0.9f, 1 }, { 4500.0f, -4400.0f, 1.0f, 2 },
};

/* The bushes and trees stand on fixed ground. Fit each column once while
   building the terrain. Their supports do not change with the camera. */
static struct {
    int group;
    NL_PV low[2 * BUSH_COLS], high[2 * BUSH_COLS];
} foliage[3 * (2 + sizeof clumps / sizeof clumps[0])];
static int foliage_count;

/* Bake a soft contact shadow into the same terrain vertices as the meadow. */
static void shade_ground(float x, float z, float rx, float rz, float strength) {
    int row, col;
    for (row = 0; row < LAND_ROWS; row++) {
        float dz = (land_z[row] - z) / rz;
        if (fabsf(dz) >= 1.0f) {
            continue;
        }
        for (col = 0; col < COLS; col++) {
            float dx = (col_x(col) - x) / rx;
            float weight = 1.0f - dx * dx - dz * dz;
            if (weight > 0.0f) {
                for (int k = 0; k < 3; k++) {
                    land[row][col].c[k] *= 1.0f - strength * weight * weight;
                }
            }
        }
    }
}

static void clump(int which, float x, float z, float size) {
    shade_ground(x, z + 30.0f, 500.0f * size, 390.0f, 0.18f);
    for (int i = 0; i < 3; i++) {
        const CARD* c = &clump_cards[which][i];
        if (c->w > 0.0f) {
            foliage[foliage_count].group = bush_kind[c->kind].grp;
            bush_card(foliage[foliage_count].low, foliage[foliage_count].high, c->kind,
                      x + c->dx * size, z + c->dz, c->w * size, c->h * size, c->flip);
            foliage_count++;
        }
    }
}

static void make_bushes(void) {
    int k;
    float spread;
    foliage_count = 0;
    shade_ground(stage_layout_x(STAGE_KIN_FAR_X, STAGE_KIN_SPAN, STAGE_KIN_EXTRA), STAGE_KIN_FAR_Z + 90.0f, 605.0f, 550.0f, 0.24f);
    shade_ground(STAGE_KIN_FAR_X + STAGE_KIN_MILL_SHIFT, STAGE_KIN_FAR_Z + 90.0f, 605.0f, 550.0f, 0.24f);
    /* the model's own clump, where its three bushes stood, out past the windmill beside it and clear to its left */
    spread = stage_layout_x(-1633.0f, STAGE_KIN_SPAN, STAGE_KIN_EXTRA) - 340.0f;
    clump(0, spread - 260.0f, -2925.0f, 1.0f);
    clump(1, spread - 60.0f, -3060.0f, 0.75f);
    for (k = 0; k < (int)(sizeof clumps / sizeof clumps[0]); k++) {
        clump(clumps[k].clump, clumps[k].x, clumps[k].z, clumps[k].size);
    }
}

/* a tree moved aside stands on the land of its new place as it stood on that of its old one */
typedef struct {
    float dx, dy;
} MOVE;

static void move(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb;
    pos[0] += ((const MOVE*)user)->dx;
    pos[1] += ((const MOVE*)user)->dy;
}

static MOVE tree[2];

/* Read once in a run: the disc's model is the same file every time. Ahead of the first fight (stage_mods.c), as it takes
   longer than a frame. */
static void land_make(const int* obj) {
    static const float tree_x[2] = { 1131.0f, 760.0f }, tree_z[2] = { -1582.0f, -2215.0f };
    if (land_made) {
        return;
    }
    ground_read(obj);
    land_rows(near_land, near_z, NEAR_ROWS);
    land_rows(land, land_z, LAND_ROWS);
    make_bushes();
    for (int k = 0; k < 2; k++) {
        NODE was, is;
        tree[k].dx = stage_layout_x(tree_x[k], STAGE_KIN_SPAN, STAGE_KIN_EXTRA) - tree_x[k];
        land_at(tree_x[k], tree_z[k], 30.0f, 30.0f, &was);
        land_at(tree_x[k] + tree[k].dx, tree_z[k], 30.0f, 30.0f, &is);
        tree[k].dy = is.y - was.y - (k == 1 ? 7.0f : 0.0f);  /* sink the exposed end of the small trunk */
    }
    land_made = 1;
}

void kinderdijk_prepare(const unsigned* file) {
    land_make((const int*)(uintptr_t)file[4]);
}

static void kinderdijk(int* obj) {
    int k;
    /* the near bank goes on to both sides, turned over its ends, a little lower than the model's own */
    for (k = 0; k < MORE; k++) {
        nlObjPutGroupFn(obj, more[k].grp, NULL, more_ground, &k);
    }
    land_draw(obj);
    land_apron(obj);
    hill_on(obj, &hills[0]);
    hill_on(obj, &hills[1]);
    far_card(obj);
    for (k = 0; k < foliage_count; k++) {
        nlObjPutMesh(obj, foliage[k].group, foliage[k].low, 2 * BUSH_COLS, NULL, 0, NL_UV_CLAMP | NL_MESH_VTXCOL, NULL);
        nlObjPutMesh(obj, foliage[k].group, foliage[k].high, 2 * BUSH_COLS, NULL, 0, NL_UV_CLAMP | NL_MESH_VTXCOL, NULL);
    }
    /* Second tower. Apply precisely the same pivot and scale as the first one. */
    {
        const float dx = STAGE_KIN_MILL_SHIFT;
        nlObjPutGroupFn(obj, 10, NULL, far_tower, (void*)&dx);
        nlObjPutGroupFn(obj, 11, NULL, far_tower, (void*)&dx);
    }
}

static void kinderdijk_before(int stage, int list, int ord, int* obj) {
    static float far_dx;    /* read when the model is drawn, after this returns */
    int k;
    if (stage != KINDERDIJK || list != -1 || ord != 0) {
        return;
    }
    land_make(obj);
    nlObjReplaceGroup(obj, 0, widen_meadow, NULL);
    nlObjReplaceGroup(obj, 2, widen_track, NULL);
    cvs2_spread(obj, kinderdijk_pieces, (int)(sizeof kinderdijk_pieces / sizeof kinderdijk_pieces[0]), STAGE_KIN_SPAN, STAGE_KIN_EXTRA);
    far_dx = stage_layout_x(STAGE_KIN_FAR_X, STAGE_KIN_SPAN, STAGE_KIN_EXTRA) - STAGE_KIN_FAR_X;
    nlObjReplaceGroup(obj, 10, far_tower, &far_dx);
    nlObjReplaceGroup(obj, 11, far_tower, &far_dx);
    for (k = 0; k < 2; k++) {
        nlObjReplaceGroup(obj, 15 + k, move, &tree[k]);
    }
    for (k = 12; k <= 14; k++) {
        nlObjHideGroup(obj, k);    /* drawn again by clump */
    }
}

static void kinderdijk_draw(int stage, int list, int ord, int* obj) {
    if (stage != KINDERDIJK || list != -1 || ord != 0) {
        return;
    }
    kinderdijk(obj);
}

const STAGE_FILL fill_kinderdijk = { NULL, 0, NULL, 0, kinderdijk_before, kinderdijk_draw };
