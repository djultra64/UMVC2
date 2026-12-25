/*
 * stage_fill_ship.c  The ship at night (stage 9) in 16:9: what a super jump shows past the old left edge, and the deck's
 * front (stage_fill.h)
 *
 * The rest of the ship, by day too (stage 0), is in stage_wide.c.
 */

#include "stage_fill.h"

#define G_SKY 67        /* the dome, in vertex colours */
#define G_SHADE 79      /* the night's shade over the sea, darkest at its left edge */

/* The shade ended inside the picture and left a lighter strip of sea beyond it. Its left edge goes on outward: the
   texture's column there (u 0.031) and the edge's own points, so the two meet without a line. */
#define SHADE_U 0.03125f
#define SHADE_OUT 24000.0f
static const NL_PV shade[] = {
    { -1380.0f, 101.0f, -295.6f, SHADE_U, 1.0f, 0xffffffff },
    { -16135.8f, 224.4f, -29068.3f, SHADE_U, 0.0f, 0xffffffff },
    { -1380.0f - SHADE_OUT, 101.0f, -295.6f, SHADE_U, 1.0f, 0xffffffff },
    { -16135.8f - SHADE_OUT, 224.4f, -29068.3f, SHADE_U, 0.0f, 0xffffffff },
    /* the second half has the texture once more */
    { -16135.8f, 224.4f, -29068.3f, SHADE_U, 1.0f, 0xffffffff },
    { -31131.8f, 264.4f, -52241.3f, SHADE_U, 0.0f, 0xffffffff },
    { -16135.8f - SHADE_OUT, 224.4f, -29068.3f, SHADE_U, 1.0f, 0xffffffff },
    { -31131.8f - SHADE_OUT, 264.4f, -52241.3f, SHADE_U, 0.0f, 0xffffffff },
};
static const uint16_t shade_tri[] = { 0, 1, 2, 2, 1, 3, 4, 5, 6, 6, 5, 7 };

/* one more face of the dome at its left end, each height in the end's own colour */
#define FACE(x, y, z, c) { x, y, z, 0, 0, c }, { (x) * 1.12f, y, (z) * 0.84f, 0, 0, c }
static const NL_PV sky[] = {
    FACE(-38564.1f, 38063.6f, -75767.7f, 0xff000000),
    FACE(-41480.5f, 33334.2f, -77716.4f, 0xff000308),
    FACE(-43997.4f, 28283.8f, -79398.2f, 0xff000b19),
    FACE(-46090.6f, 22961.0f, -80796.8f, 0xff001228),
    FACE(-47740.0f, 16417.1f, -81898.8f, 0xff001836),
    FACE(-48929.6f, 9705.4f, -82693.7f, 0xff001e43),
    FACE(-49647.9f, 2881.0f, -83173.7f, 0xff002450),
    FACE(-49888.2f, 0.0f, -83334.2f, 0xff281f50),
};

/* The deck ends just short of what the camera sees at the ground: a black wedge along the bottom of the picture. Each of
   its four pieces goes on from its front edge, a quarter of its own length, the planks' picture turned over there. */
static const struct {
    int grp;
    NL_PV v[4];
} deck[] = {
    { 59, { { -64.06f, -0.97f, 223.15f, 0.0635f, 0.5011f, 0xffffffff },
            { -120.84f, -0.76f, 578.07f, 0.0635f, 0.6031f, 0xffffffff },
            { 594.06f, -0.99f, 326.33f, 0.9985f, 0.5011f, 0xffc8d2dc },
            { 538.86f, -0.78f, 681.53f, 0.9985f, 0.6031f, 0xffc8d2dc } } },
    { 60, { { -735.55f, -0.85f, 203.70f, 0.0635f, 0.5011f, 0xffffffff },
            { -797.24f, -0.62f, 579.30f, 0.0635f, 0.6031f, 0xffffffff },
            { -77.06f, -0.87f, 306.96f, 0.9985f, 0.5011f, 0xffffffff },
            { -137.09f, -0.63f, 682.84f, 0.9985f, 0.6031f, 0xffffffff } } },
    { 61, { { 609.74f, -0.57f, 223.07f, 0.0381f, 0.0010f, 0xffffffff },
            { 558.46f, -0.26f, 552.46f, 0.0381f, 0.0903f, 0xffffffff },
            { 1267.33f, -0.59f, 326.17f, 0.9678f, 0.0010f, 0xffaeb3b7 },
            { 1217.53f, -0.28f, 655.81f, 0.9678f, 0.0903f, 0xffaeb3b7 } } },
    { 66, { { -1427.13f, -0.62f, 253.83f, 0.0381f, 0.0010f, 0xff737b79 },
            { -1495.29f, -0.34f, 668.09f, 0.0381f, 0.0903f, 0xff737b79 },
            { -759.69f, -0.43f, 358.66f, 0.9678f, 0.0010f, 0xffffffff },
            { -827.41f, -0.09f, 772.99f, 0.9678f, 0.0903f, 0xffffffff } } },
};

static void ship_draw(int stage, int list, int ord, int* obj) {
    int i;
    if (stage != 9 || list != -1 || ord != 0) {
        return;
    }
    nlObjPutMesh(obj, G_SKY, sky, (int)(sizeof sky / sizeof sky[0]), NULL, 0, NL_UV_GROUP, NULL);
    for (i = 0; i < (int)(sizeof deck / sizeof deck[0]); i++) {
        nlObjPutMesh(obj, deck[i].grp, deck[i].v, 4, NULL, 0, NL_UV_GROUP, NULL);
    }
    nlObjPutMesh(obj, G_SHADE, shade, (int)(sizeof shade / sizeof shade[0]), shade_tri, 4, NL_UV_CLAMP, NULL);
}

const STAGE_FILL fill_ship = {
    NULL, 0, NULL, 0, NULL, ship_draw,
};
