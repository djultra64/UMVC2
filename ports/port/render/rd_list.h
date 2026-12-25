/*
 * rd_list.h  The frame's lists, as the back ends read them
 */

#ifndef RD_LIST_H
#define RD_LIST_H

#include <string.h>

#include "rd.h"

#define RD_LISTS 3
#define RD_MAX_TRIS 32768
#define RD_POOL_TRIS (RD_LISTS * RD_MAX_TRIS)
#define RD_MAX_STATES 8192

typedef struct {
    uint16_t state;
    uint8_t share;      /* v[0] and v[1] as the list's triangle before: in bits 0-1 and 2-3, its corner + 1 (0: not known) */
    uint8_t stays;      /* 1: not culled by its area (its state culls nothing, or the area, summed as the back ends
                           sum it, is at least RD_CULL_VAL across and faces the drawn way); 0: not known */
    RD_VTX v[3];        /* on the canvas */
    float gx[3];        /* the corners' x as the game's 640 by 480 has them (a fade's, past its edges): v[].x less
                           RD_X0, but exact. rd_soft draws from these, so the game's picture comes out as before */
} RD_TRI;

#define RD_SHARE(a, b) (((a) + 1) | ((b) + 1) << 2)


#define RD_CULL_VAL 0.02    /* FPU_CULL_VAL, as libnaomi sets it: a smaller triangle is culled when its state culls */

#define RD_GPU_PUTS 128
#define RD_GPU_GROUPS 512

typedef struct {
    float m[16];
    float near_w;
} RD_GPU_PUT;

typedef struct {
    RD_GPU_GROUP g;
    uint16_t put, state;
    int at;                 /* its list's triangles before it */
} RD_GPU_DRAW;


typedef struct {
    RD_TRI* tris[RD_LISTS];     /* each list's part of pool, set by rd_begin_frame */
    int ntris[RD_LISTS];
    int room[RD_LISTS];         /* its part's size */
    RD_STATE states[RD_MAX_STATES];
    int nstates;
    RD_VTX background[3];   /* its corners: top left, top right, bottom left */
    RD_GPU_PUT puts[RD_GPU_PUTS];
    int nputs;
    RD_GPU_DRAW groups[RD_GPU_GROUPS];
    int ngroups;
    RD_TRI pool[RD_POOL_TRIS];
#ifdef RD_SHARED_POOL
    int dropped;                    /* triangles past a full pool */
    int moved;                      /* times the parts were laid out again for a full one */
#endif
} RD_FRAME;

extern RD_FRAME* rd_frame;   /* the one the game fills: a back end may give it another */

/* memcmp(a, b, sizeof *a) == 0, a word at a time without the call */
static inline int rd_same_state(const RD_STATE* a, const RD_STATE* b) {
    uint32_t d = 0, x, y;
    int i;
#pragma GCC unroll 8
    for (i = 0; i < (int)(sizeof *a / 4); i++) {
        memcpy(&x, (const char*)a + 4 * i, 4);
        memcpy(&y, (const char*)b + 4 * i, 4);
        d |= x ^ y;
    }
    return d == 0;
}

typedef struct {
    float table[128];       /* 0 to 1, in steps of 1/255 as the registers hold them */
    uint32_t color;
    float density;
} RD_FOG;

extern RD_FOG rd_fog;

/* the quality words rd_quality last took, each 1 when given; a back end does what it can of them */
typedef struct {
    uint8_t half, fast, nofog, nosort, lite;
} RD_QUALITY;

extern RD_QUALITY rd_q;

#endif
