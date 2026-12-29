/*
 * nl_obj.c  The NAOMI library's models (libnlobj: nlObjPut and its texture loads)
 *
 * A model: a 6-word header (word 0: draw it; word 1 bit 1: no lighting), then groups, a zero word last.
 * A group: the polygon header, a bounding sphere, texture number (32), lighting byte (36: -1 flat), ambient
 * (40), face and offset ARGB floats (44, 60), primitives' length (76), primitives (80). A primitive: a
 * header word (bit 3 triangles, else a strip; bit 6 Gouraud; bits 0-1 culling; bit 7 a strip going on), a
 * count, then 32-byte vertices (bit 0 of x set) or 8-byte ones pointing back to a position's record.
 * Drawn as nlobjasm.src does, with triangles cut at the near plane.
 */

#include <math.h>
#include <stdlib.h>
#include <string.h>
#if defined(__ARM_NEON) && !defined(__aarch64__)
#include <arm_neon.h>
#endif

#ifdef MVC2_LOCAL_COLORS
#include "color_pick.h"
#endif
#include "host_cache.h"
#include "naomi_host.h"
#include "nl_port.h"
#include "nl_stage.h"
#include "prof.h"

typedef struct {
    float x, y, z;
} NLV3;

/* nlproj.c's projection, in ftrv's order (nl_set_cnv_proj_pers) */
extern float nl_cnv_proj_pers[16];

static NLV3 light = { 1.0f, 0.0f, 0.0f };
static float global_ambience = 0.3f;
static int trnsl_blend = 0x68;      /* nlObjPutSetTrnslMode's form: SRC_ALPHA, INV_SRC_ALPHA */
/* each list's last intensity-mode-1 face colour, which an intensity-mode-2 group takes as the PVR does */
static float last_face[8][4] = { [0 ... 7] = { 1.0f, 1.0f, 1.0f, 1.0f } };

/* nlproj.c's NLOBJPUTPARAM: libnlobj cuts at -znear (0x0c) against the matrix's fourth row, -w */
extern uint8_t nl_objput_param[];

static float near_w = 1e-3f;
#define MAX_VTX 4096

/* a vertex after the transform, before the divide */
typedef struct {
    float w, x, y;
    float u, v;
    float i;            /* the lighting, 1 when unlit */
    uint32_t col;       /* the record's ARGB, in a group of vertex colours */
    uint32_t argb;      /* as drawn */
} OVTX;

/* one being cut at the near plane, its colour as floats (ARGB, 0 to 1) */
typedef struct {
    float w, x, y;
    float u, v;
    float c[4];
} FVTX;

static OVTX ov[MAX_VTX];
static RD_VTX sv[MAX_VTX];          /* for those in front of the near plane */
static const uint8_t* rec[MAX_VTX];
static uint8_t cached[MAX_VTX];     /* sv and w from the group's cache */
static int obj_log;

/* a group's screen vertices by their records' places (8-byte steps from the group's first
   primitive), so that a back-reference takes its record's vertex */
#define CACHE_SLOTS 16384
#define CACHE_VTX 4096
typedef struct {
    RD_VTX s;
    float w;
} CVTX;
static uint32_t slot[CACHE_SLOTS];  /* the group's number above, the vertex below */
static CVTX cache[CACHE_VTX];
static const uint8_t* cache_base;
static uint32_t cache_group;
static int ncache;

/* the SH-4's data is word aligned */
static uint32_t word(const uint8_t* p) {
    uint32_t w;
    memcpy(&w, __builtin_assume_aligned(p, 4), 4);
    return w;
}

static float flt(const uint8_t* p) {
    float f;
    memcpy(&f, __builtin_assume_aligned(p, 4), 4);
    return f;
}

/* d = a x b, 4x4 by rows, d neither of them; a row's four sums made side by side */
static __attribute__((section(".text.nlhot"))) void mul(float* restrict d, const float* restrict a, const float* restrict b) {
    int r;
#pragma GCC unroll 4
    for (r = 0; r < 4; r++) {
        const float* x = a + r * 4;
        float c0 = x[0] * b[0], c1 = x[0] * b[1], c2 = x[0] * b[2], c3 = x[0] * b[3];
        c0 += x[1] * b[4];
        c1 += x[1] * b[5];
        c2 += x[1] * b[6];
        c3 += x[1] * b[7];
        c0 += x[2] * b[8];
        c1 += x[2] * b[9];
        c2 += x[2] * b[10];
        c3 += x[2] * b[11];
        c0 += x[3] * b[12];
        c1 += x[3] * b[13];
        c2 += x[3] * b[14];
        c3 += x[3] * b[15];
        d[r * 4] = c0;
        d[r * 4 + 1] = c1;
        d[r * 4 + 2] = c2;
        d[r * 4 + 3] = c3;
    }
}

/* the PowerVR2 state of a polygon header */

static const RD_TEXTURE* group_texture(uint32_t pcw, uint32_t tcw, int texno) {
    uint32_t index = tcw & 0x1FFFFF;
    if (!(pcw & 8) || texno < 0 || index >= NL_MAX_TEX || !nl_tex[index].loaded) {
        return NULL;
    }
    nl_tex_use(&nl_tex[index]);
    return &nl_tex[index].tex;
}

static uint8_t put_origin;  /* RD_SCENE or RD_FRONT */
static uint8_t put_shifted; /* the model drawn was moved by host_side_shift: it may reach the right canvas edge */
int nl_hud_words;           /* the fight's hit words are being drawn (disp.c): the wide HUD moves them rd_hud_dx out */
static uint8_t put_red;     /* RD_RED_... the model's blue is drawn red (host_red_obj, host_red_logo) */

static void pvr_state(RD_STATE* s, uint32_t pcw, uint32_t isp, uint32_t tsp, uint32_t tcw, const RD_TEXTURE* tex) {
    int list = pcw >> 24 & 7;
    uint32_t* w = (uint32_t*)(void*)s;
    size_t k;
    _Static_assert(sizeof(RD_STATE) % 4 == 0, "zeroed in words");
    for (k = 0; k < sizeof *s / 4; k++) {
        w[k] = 0;   /* its padding too: states are compared in words */
    }
    s->list = list == 2 ? RD_TRANS : list == 4 ? RD_PUNCH : RD_OPAQUE;
    s->depth = (uint8_t)(isp >> 29);
    s->zwrite = !(isp >> 26 & 1);
    s->src = (uint8_t)(tsp >> 29);
    s->dst = (uint8_t)(tsp >> 26 & 7);
    s->use_alpha = tsp >> 20 & 1;
    s->tex_alpha = !(tsp >> 19 & 1);
    s->fog = tsp >> 22 & 3;
    s->bilinear = (tsp >> 13 & 3) != 0;
    s->shading = (uint8_t)(tsp >> 6 & 3);
    s->uv_mode = (uint8_t)(tsp >> 15 & 15);
    s->mip_d = (uint8_t)(tsp >> 8 & 15);
    s->offset = pcw >> 2 & 1;
    s->origin = put_origin;
    s->tex = tex;
    if (tex != NULL) {
        int fmt = tcw >> 27 & 7;
        s->palette = (uint16_t)(fmt == 5 ? (tcw >> 21 & 63) * 16 : fmt == 6 ? (tcw >> 25 & 3) * 256 : 0);
        if (put_red) {
            s->tex = rd_red_texture(tex, s->palette, put_red);
        }
    }
}

/* what a vertex's transform and colour take from its group */
typedef struct {
    float m[16];        /* model to screen, ftrv's order */
    NLV3 l;             /* the light, in the model's space */
    int lit;
    int vtxcol;         /* the vertices carry their colours */
    float ambient;
    float face[4];      /* ARGB, 0 to 1 */
    int face_one;       /* all of face 1: a vertex's colour is drawn as it is */
    uint32_t face_argb; /* the face as drawn */
} XFORM;

typedef struct {
    XFORM xf;
    RD_STATE state;
} GROUP;

static void cache_start(const uint8_t* base) {
    cache_base = base;
    ncache = 0;
    if (++cache_group == 0x10000) {
        memset(slot, 0, sizeof slot);
        cache_group = 1;
    }
}

/* the slot of the record at r, or -1 */
static int cache_slot(const uint8_t* r) {
    uintptr_t off = (uintptr_t)r - (uintptr_t)cache_base;
    return off & 7 || off >> 3 >= CACHE_SLOTS ? -1 : (int)(off >> 3);
}

static const CVTX* cache_find(const uint8_t* r) {
    int k = cache_slot(r);
    return k < 0 || slot[k] >> 16 != cache_group ? NULL : &cache[slot[k] & 0xFFFF];
}

static void cache_put(const uint8_t* r, const RD_VTX* s, float w) {
    int k = cache_slot(r);
    if (k >= 0 && ncache < CACHE_VTX) {
        host_lines_new(&cache[ncache], sizeof cache[0], cache + CACHE_VTX);
        HOST_WRITTEN(HOST_W_VCACHE, sizeof cache[0]);
        cache[ncache].s = *s;
        cache[ncache].w = w;
        slot[k] = cache_group << 16 | ncache++;
    }
}

/* the record at *pp: its position's record, and *pp moved past it */
static inline __attribute__((always_inline)) const uint8_t* record(const uint8_t** pp) {
    const uint8_t* p = *pp;
    if (word(p) & 1) {
        *pp = p + 32;
        return p;
    }
    *pp = p + 8;
    return p + 8 + (int32_t)word(p + 4);
}

/* Project the vertices with the model's actual camera and group records.
   A selection marker follows the portrait even near the globe's edges. */
int nl_object_bounds(const void* obj, const float* model, float bounds[4]) {
    float view[16], m[16];
    float x0 = 1e30f, y0 = 1e30f, x1 = -1e30f, y1 = -1e30f;
    const uint8_t* group = (const uint8_t*)obj + 24;
    mul(view, nl_view_matrix(), nl_cnv_proj_pers);
    mul(m, model, view);
    while (word(group)) {
        const uint8_t* p = group + 80;
        const uint8_t* end = p + word(group + 76);
        while (p < end && (int32_t)word(p) > 0) {
            uint32_t head = word(p);
            int n = (int)word(p + 4) * (head & 8 ? 3 : 1);
            p += 8;
            while (n-- > 0) {
                const uint8_t* v = record(&p);
                float x = flt(v), y = flt(v + 4), z = flt(v + 8);
                float w = x * m[0] + y * m[4] + z * m[8] + m[12];
                if (!(w > 1e-3f)) return 0;
                float u = (x * m[1] + y * m[5] + z * m[9] + m[13]) / w;
                float t = (x * m[2] + y * m[6] + z * m[10] + m[14]) / w;
                if (u < x0) x0 = u;
                if (u > x1) x1 = u;
                if (t < y0) y0 = t;
                if (t > y1) y1 = t;
            }
        }
        group = end;
    }
    if (!(x0 < x1 && y0 < y1)) return 0;
    bounds[0] = x0;
    bounds[1] = y0;
    bounds[2] = x1;
    bounds[3] = y1;
    return 1;
}

/* a vertex's colour, ARGB 0 to 1 */
static inline __attribute__((always_inline)) void colour(const XFORM* g, const OVTX* o, float* c) {
    if (g->vtxcol) {
        c[0] = g->face[0] * (o->col >> 24) / 255.0f;
        c[1] = g->face[1] * (o->col >> 16 & 255) / 255.0f;
        c[2] = g->face[2] * (o->col >> 8 & 255) / 255.0f;
        c[3] = g->face[3] * (o->col & 255) / 255.0f;
    } else {
        c[0] = g->face[0];
        c[1] = g->face[1] * o->i;
        c[2] = g->face[2] * o->i;
        c[3] = g->face[3] * o->i;
    }
}

static inline __attribute__((always_inline)) void transform(const XFORM* g, const uint8_t* r, OVTX* o) {
    float x = flt(r), y = flt(r + 4), z = flt(r + 8);
    const float* m = g->m;
#if defined(__ARM_NEON) && !defined(__aarch64__)
    /* w, x and y at once, each sum in the same order (the A9's NEON multiply-add rounds the product first, as
       the VFP's does) */
    float32x4_t a = vmulq_n_f32(vld1q_f32(m), x);
    a = vmlaq_n_f32(a, vld1q_f32(m + 4), y);
    a = vmlaq_n_f32(a, vld1q_f32(m + 8), z);
    a = vaddq_f32(a, vld1q_f32(m + 12));
    vst1_f32(&o->w, vget_low_f32(a));
    vst1q_lane_f32(&o->y, a, 2);
#else
    o->w = x * m[0] + y * m[4] + z * m[8] + m[12];
    o->x = x * m[1] + y * m[5] + z * m[9] + m[13];
    o->y = x * m[2] + y * m[6] + z * m[10] + m[14];
#endif
    o->u = flt(r + 24);
    o->v = flt(r + 28);
    if (g->vtxcol) {
        o->col = word(r + 16);
        if (g->face_one) {
            o->argb = o->col;       /* a byte over 255, and back, is the byte */
        } else {
            float c[4];
            colour(g, o, c);
            o->argb = nl_float_argb(c[0], c[1], c[2], c[3]);
        }
    } else if (g->lit) {
        float d = flt(r + 12) * g->l.x + flt(r + 16) * g->l.y + flt(r + 20) * g->l.z;
        float i = g->ambient + (d > 0.0f ? d : 0.0f);
        o->i = i;
        o->argb = (g->face_argb & 0xFF000000u) | nl_float_byte(g->face[1] * i) << 16 |
                  nl_float_byte(g->face[2] * i) << 8 | nl_float_byte(g->face[3] * i);
    } else {
        o->i = 1.0f;
        o->argb = g->face_argb;
    }
}

static void screen(const OVTX* o, RD_VTX* d) {
    float rw = 1.0f / o->w;
    d->x = o->x * rw;
    d->y = o->y * rw;
    d->z = rw;
    d->u = o->u;
    d->v = o->v;
    d->base = o->argb;
    d->offset = 0;
}

static FVTX with_colour(const GROUP* g, const OVTX* o) {
    FVTX f;
    f.w = o->w;
    f.x = o->x;
    f.y = o->y;
    f.u = o->u;
    f.v = o->v;
    colour(&g->xf, o, f.c);
    return f;
}

static void screen_cut(const FVTX* o, RD_VTX* d) {
    float rw = 1.0f / o->w;
    d->x = o->x * rw;
    d->y = o->y * rw;
    d->z = rw;
    d->u = o->u;
    d->v = o->v;
    d->base = nl_float_argb(o->c[0], o->c[1], o->c[2], o->c[3]);
    d->offset = 0;
}

static FVTX lerp(const FVTX* a, const FVTX* b) {
    float t = (near_w - a->w) / (b->w - a->w);
    FVTX o;
    int k;
    o.w = near_w;
    o.x = a->x + (b->x - a->x) * t;
    o.y = a->y + (b->y - a->y) * t;
    o.u = a->u + (b->u - a->u) * t;
    o.v = a->v + (b->v - a->v) * t;
    for (k = 0; k < 4; k++) {
        o.c[k] = a->c[k] + (b->c[k] - a->c[k]) * t;
    }
    return o;
}

/* one triangle, cut at the near plane (w = znear) */
static void triangle(const GROUP* g, const OVTX* a, const OVTX* b, const OVTX* c) {
    if (a->w >= near_w && b->w >= near_w && c->w >= near_w) {
        RD_VTX v[3];
        screen(a, &v[0]);
        screen(b, &v[1]);
        screen(c, &v[2]);
        rd_strip(&g->state, v, 3);
        return;
    }
    FVTX in[3] = { with_colour(g, a), with_colour(g, b), with_colour(g, c) };
    FVTX poly[4];
    RD_VTX v[4];
    int n = 0, k;
    for (k = 0; k < 3; k++) {
        const FVTX *p = &in[k], *q = &in[(k + 1) % 3];
        if (p->w >= near_w) {
            poly[n++] = *p;
        }
        if ((p->w >= near_w) != (q->w >= near_w)) {
            poly[n++] = lerp(p, q);
        }
    }
    if (n < 3) {
        return;
    }
    for (k = 0; k < n; k++) {
        screen_cut(&poly[k], &v[k]);
    }
    if (n == 3) {
        rd_strip(&g->state, v, 3);
    } else {
        RD_VTX s[4] = { v[0], v[1], v[3], v[2] };
        rd_strip(&g->state, s, 4);
    }
}

/* a primitive at p (its header word read): the data after it */
static __attribute__((noinline)) const uint8_t* primitive(GROUP* g, const XFORM* x, uint32_t head, const uint8_t* p) {
    int n = (int)word(p), k, front = 1;
    p += 4;
    g->state.cull = (uint8_t)(head & 3);
    g->state.flat = !(head & 64);
    if (head & 8) {
        while (n-- > 0) {
            for (k = 0; k < 3; k++) {
                transform(x, record(&p), &ov[k]);
            }
            triangle(g, &ov[0], &ov[1], &ov[2]);
        }
        return p;
    }
    if (n > MAX_VTX) {
        n = MAX_VTX;
    }
    for (k = 0; k < n; k++) {
        int full = word(p) & 1;
        const CVTX* c;
        host_prefetch(p + 128);
        rec[k] = record(&p);
        c = full ? NULL : cache_find(rec[k]);
        cached[k] = c != NULL;
        if (c != NULL) {
            sv[k] = c->s;
            ov[k].w = c->w;
        } else {
            transform(x, rec[k], &ov[k]);
        }
        front &= ov[k].w >= near_w;
    }
    if (front && n >= 3) {
        /* all in front: each vertex to the screen once */
        for (k = 0; k < n; k++) {
            if (!cached[k]) {
                screen(&ov[k], &sv[k]);
                cache_put(rec[k], &sv[k], ov[k].w);
            }
        }
        rd_strip(&g->state, sv, n);
        return p;
    }
    for (k = 0; k < n; k++) {
        if (cached[k]) {
            transform(x, rec[k], &ov[k]);
        }
    }
    for (k = 2; k < n; k++) {
        if (k & 1) {
            triangle(g, &ov[k - 1], &ov[k - 2], &ov[k]);
        } else {
            triangle(g, &ov[k - 2], &ov[k - 1], &ov[k]);
        }
    }
    return p;
}

/* nlproj.c's window and focus */
extern float nl_focusX2, nl_focusY2;
extern float nl_projectMatrixLeft, nl_projectMatrixTop, nl_projectMatrixWidth, nl_projectMatrixHeight;

enum { SPHERE_OUT, SPHERE_FRONT, SPHERE_CUT };

#ifdef MVC2_STAGE_DEBUG
static int words_wide(void) {      /* MVC2_WORDS=0: the words are culled at the old edge (to compare) */
    static int on = -1;
    if (on < 0) {
        const char* e = getenv("MVC2_WORDS");
        on = e == NULL || atoi(e) != 0;
    }
    return on;
}
#else
#define words_wide() 1
#endif

/* nlobjasm's test of a group's bounding sphere (s: centre, radius): out of sight, wholly in front of the
   near limit, or across it. *limit is the limit's float bits (-znear, against the fourth row, -w) with the
   last group's cut flag in bit 0, one register in Sega's code. */
static int sphere(const float* m, const uint8_t* s, float scale, uint32_t* limit) {
    float x = flt(s), y = flt(s + 4), z = flt(s + 8), r = flt(s + 12) * scale;
    float w = x * m[0] + y * m[4] + z * m[8] + m[12];
    float sx = x * m[1] + y * m[5] + z * m[9] + m[13];
    float sy = x * m[2] + y * m[6] + z * m[10] + m[14];
    float t = x * m[3] + y * m[7] + z * m[11] + m[15];
    float zn, rx, ry, dx, dy, span;
    float side = nl_projectMatrixWidth >= 639.0f ? (float)RD_X0 : 0.0f;
    int seen = SPHERE_FRONT;
    memcpy(&zn, limit, 4);
    *limit &= ~1u;
    t += r;
    if (t > zn) {
        t -= r;
        t -= r;
        *limit |= 1;
        if (t > zn) {
            return SPHERE_OUT;
        }
        seen = SPHERE_CUT;
    }
    rx = nl_focusX2 * -r;
    ry = nl_focusY2 * -r;
    /* dx starts at the wide left edge. Scene models need both margins.
       Front-end layouts park hidden menu pieces just past the original right edge. */
    span = nl_projectMatrixWidth + side;
    if (put_origin == RD_SCENE || put_shifted) span += side;
    else if (nl_hud_words && rd_hud_dx > 0 && words_wide()) span += (float)rd_hud_dx;   /* a word's letter reaches in from the old edge */
    dx = sx - (nl_projectMatrixLeft - side) * w;
    dy = sy - nl_projectMatrixTop * w;
    if (!(dx > rx) || !(dy > ry) || dx > span * w - rx || dy > nl_projectMatrixHeight * w - ry) {
        return SPHERE_OUT;
    }
    return seen;
}

/* the light in the model's space: the transpose of the model matrix's turn, over its scale */
static NLV3 model_light(const float* m, float inv_scale) {
    NLV3 l;
    l.x = light.x * m[0] + light.y * m[1] + light.z * m[2];
    l.y = light.x * m[4] + light.y * m[5] + light.z * m[6];
    l.z = light.x * m[8] + light.y * m[9] + light.z * m[10];
    l.x *= inv_scale;
    l.y *= inv_scale;
    l.z *= inv_scale;
    return l;
}

/* models on the GPU (rd_gpu_tl): a group's records as a mesh, kept by the group's address and made when they hash
   the same in two frames. Each draw hashes the group's bounding sphere and a 64th of the records, in turn, the
   whole pass checked against the records the mesh was made from: a new sphere makes it again, other records mark
   the group as one the game moves, drawn here from then on. */
#define MESH_SLOTS 1024
#define MESH_VTX 2048
#define MESH_TRI 2048
#define MESH_SPANS 64
#define MESH_RECS 8192      /* a group's records' bytes over 8 */

/* a mesh's triangles' planes, for one that may be drawn in two passes */
typedef struct {
    uint16_t ntri;
    uint16_t seen[2];       /* the triangles last found facing each way */
    float plane[][4];
} PLANES;

/* two cache lines: a draw finds and checks its mesh in the first */
typedef struct __attribute__((aligned(64))) {
    const uint8_t* group;   /* NULL: a free slot */
    uint32_t len;           /* the records' bytes */
    uint32_t used;
    int16_t id;             /* the renderer's, or -1: drawn here */
    uint8_t kind;
    uint8_t turn;           /* the slice hashed next */
    uint32_t retry;         /* with no mesh: the frame to try again from, or 0 for never */
    uint32_t head;          /* the bounding sphere's hash */
    uint32_t sum, run;      /* the records' hash, and the pass's so far */
    float lo[3], hi[3];
    PLANES* planes;         /* NULL for one drawn in one pass */
} MESH;

_Static_assert(sizeof(MESH) == 64, "a mesh slot is two cache lines");

/* a mesh as it is made */
typedef struct {
    NL_MVTX v[MESH_VTX];
    uint16_t idx[MESH_TRI * 3];
    NL_MSPAN span[MESH_SPANS];
    uint16_t map[MESH_RECS];    /* a record's shared vertex + 1, by its 8-byte place */
} MAKING;

static MESH* meshes;        /* both made when first wanted; meshes on a 64-byte boundary in meshes_at */
static void* meshes_at;
static MAKING* making;
static int nmeshes;
static uint32_t mesh_full;  /* the frame the renderer last had no room: no more tries until the next */
static int gpu_put;         /* the put's record, -1 none yet, -2 none to be had */

/* in four lanes of words, so the multiplies overlap */
static __attribute__((hot, section(".text.nlhot"))) uint32_t mesh_hash(const uint8_t* p, uint32_t n) {
    uint32_t a = 2166136261u ^ n, b = 0x9E3779B9u, c = 0x85EBCA6Bu, d = 0xC2B2AE35u, k;
    for (k = 0; k + 16 <= n; k += 16) {
        a = (a ^ word(p + k)) * 0x9E3779B1u;
        b = (b ^ word(p + k + 4)) * 0x85EBCA77u;
        c = (c ^ word(p + k + 8)) * 0xC2B2AE3Du;
        d = (d ^ word(p + k + 12)) * 0x27D4EB2Fu;
    }
    for (; k < n; k += 4) {
        a = (a ^ word(p + k)) * 0x9E3779B1u;
    }
    return a ^ (b << 7 | b >> 25) ^ (c << 13 | c >> 19) ^ (d << 21 | d >> 11);
}

/* MVC2_MESH_CHECK=n: a made mesh's records hashed again an nth at a time, one a draw (0: never) */
static int mesh_check = -1;

/* an nth of the records, in whole 32-byte steps */
static inline __attribute__((always_inline)) uint32_t mesh_slice(uint32_t len) {
    uint32_t c = mesh_check > 0 ? (uint32_t)mesh_check : 64;
    uint32_t n = (((c & (c - 1)) == 0 ? len >> __builtin_ctz(c) : len / c) + 31) & ~31u;
    return n != 0 ? n : 32;
}

static uint32_t mesh_fold(uint32_t run, const uint8_t* p, uint32_t len, uint32_t off, uint32_t n) {
    return (run + mesh_hash(p + 80 + off, off + n < len ? n : len - off)) * 0x2545F491u;
}

/* the records' hash, a slice at a time as the draws take them */
static uint32_t mesh_sum(const uint8_t* p, uint32_t len) {
    uint32_t n = mesh_slice(len), off, run = len;
    for (off = 0; off < len; off += n) {
        run = mesh_fold(run, p, len, off, n);
    }
    return run;
}

static void mesh_bounds(NL_MESH* m, const NL_MVTX* v) {
    float p[3] = { v->x, v->y, v->z };
    int k;
    for (k = 0; k < 3; k++) {
        if (p[k] < m->lo[k]) {
            m->lo[k] = p[k];
        }
        if (p[k] > m->hi[k]) {
            m->hi[k] = p[k];
        }
    }
}

/* a vertex from the record at r, with c's normal or colour */
static int mesh_vertex(NL_MESH* m, const uint8_t* r, const uint8_t* c) {
    NL_MVTX* v;
    if (m->nv == MESH_VTX) {
        return -1;
    }
    v = &making->v[m->nv];
    memset(v, 0, sizeof *v);
    v->x = flt(r);
    v->y = flt(r + 4);
    v->z = flt(r + 8);
    v->u = flt(r + 24);
    v->v = flt(r + 28);
    if (m->kind == RD_GPU_LIT) {
        v->nx = flt(c + 12);
        v->ny = flt(c + 16);
        v->nz = flt(c + 20);
    } else if (m->kind == RD_GPU_VTXCOL) {
        v->argb = word(c + 16);
    }
    mesh_bounds(m, v);
    return m->nv++;
}

/* a shared vertex: the one already made from r, or a new one */
static int mesh_shared(NL_MESH* m, const uint8_t* prim, const uint8_t* r) {
    uint16_t* s = &making->map[(r - prim) >> 3];
    int i;
    if (*s != 0) {
        return *s - 1;
    }
    if ((i = mesh_vertex(m, r, r)) >= 0) {
        *s = (uint16_t)(i + 1);
    }
    return i;
}

static int mesh_triangle(NL_MESH* m, const uint8_t* prim, const uint8_t* a, const uint8_t* b, const uint8_t* c,
                         int flat) {
    uint16_t* t = &making->idx[m->ntri * 3];
    int i0, i1, i2;
    if (m->ntri == MESH_TRI) {
        return 0;
    }
    if (flat) {
        i0 = mesh_vertex(m, a, c);
        i1 = mesh_vertex(m, b, c);
        i2 = mesh_vertex(m, c, c);
    } else {
        i0 = mesh_shared(m, prim, a);
        i1 = mesh_shared(m, prim, b);
        i2 = mesh_shared(m, prim, c);
    }
    if (i0 < 0 || i1 < 0 || i2 < 0) {
        return 0;
    }
    t[0] = (uint16_t)i0;
    t[1] = (uint16_t)i1;
    t[2] = (uint16_t)i2;
    making->span[m->nspan - 1].count++;
    m->ntri++;
    return 1;
}

/* the group at p as a mesh: 0 if it can't be one (env-mapped, a record outside it, too big) */
static __attribute__((noinline, cold)) int mesh_build(NL_MESH* m, const uint8_t* p, int kind) {
    const uint8_t *prim = p + 80, *end = prim + word(p + 76), *q = prim;
    NL_MSPAN* span = making->span;
    int k;
    if (end - prim > MESH_RECS * 8) {
        return 0;
    }
    memset(making->map, 0, (size_t)((end - prim) >> 3) * sizeof making->map[0]);
    memset(m, 0, sizeof *m);
    m->kind = kind;
    m->v = making->v;
    m->idx = making->idx;
    m->span = span;
    for (k = 0; k < 3; k++) {
        m->lo[k] = INFINITY;
        m->hi[k] = -INFINITY;
    }
    while (q < end) {
        uint32_t head = word(q);
        int n, flat;
        if ((int32_t)head <= 0) {
            break;
        }
        if (head & 0x100) {
            return 0;
        }
        n = (int)word(q + 4) * (head & 8 ? 3 : 1);
        q += 8;
        if (n < 0 || n > MAX_VTX) {
            return 0;
        }
        for (k = 0; k < n; k++) {
            if (q + 8 > end) {
                return 0;
            }
            rec[k] = record(&q);
            if (rec[k] < prim || rec[k] + 32 > end || (rec[k] - prim) & 7) {
                return 0;
            }
        }
        if (q > end) {
            return 0;
        }
        flat = !(head & 64) && kind != RD_GPU_UNLIT;
        if (m->nspan == 0 || span[m->nspan - 1].cull != (head & 3) || span[m->nspan - 1].flat != flat) {
            if (m->nspan == MESH_SPANS) {
                return 0;
            }
            span[m->nspan].first = (uint16_t)m->ntri;
            span[m->nspan].count = 0;
            span[m->nspan].cull = (uint8_t)(head & 3);
            span[m->nspan].flat = (uint8_t)flat;
            m->nspan++;
        }
        if (head & 8) {
            for (k = 0; k + 2 < n; k += 3) {
                if (!mesh_triangle(m, prim, rec[k], rec[k + 1], rec[k + 2], flat)) {
                    return 0;
                }
            }
        } else {
            for (k = 2; k < n; k++) {
                const uint8_t *a = k & 1 ? rec[k - 1] : rec[k - 2], *b = k & 1 ? rec[k - 2] : rec[k - 1];
                if (!mesh_triangle(m, prim, a, b, rec[k], flat)) {
                    return 0;
                }
            }
        }
    }
    return m->ntri > 0;
}

/* a translucent mesh with none of its triangles culled, and not flat, kept with its triangles' planes so that a
   deep one can be drawn in two passes, its back faces then its front: right for a convex shell. 0 for any other. */
static __attribute__((noinline, cold)) int mesh_planes(MESH* e, const NL_MESH* m) {
    PLANES* q;
    float *f = NULL, big = 0.0f, size = 0.0f;
    int k, flat = 1;
    for (k = 0; k < m->nspan; k++) {
        if (m->span[k].cull > 1) {
            return 0;
        }
    }
    if ((q = host_try_malloc(sizeof *q + (size_t)m->ntri * sizeof q->plane[0])) == NULL) {
        return 0;
    }
    for (k = 0; k < m->ntri; k++) {
        const NL_MVTX *a = &m->v[m->idx[3 * k]], *b = &m->v[m->idx[3 * k + 1]], *c = &m->v[m->idx[3 * k + 2]];
        float ux = b->x - a->x, uy = b->y - a->y, uz = b->z - a->z;
        float vx = c->x - a->x, vy = c->y - a->y, vz = c->z - a->z;
        float* p = q->plane[k];
        p[0] = uy * vz - uz * vy;
        p[1] = uz * vx - ux * vz;
        p[2] = ux * vy - uy * vx;
        p[3] = -(p[0] * a->x + p[1] * a->y + p[2] * a->z);
        if (p[0] * p[0] + p[1] * p[1] + p[2] * p[2] > big) {
            big = p[0] * p[0] + p[1] * p[1] + p[2] * p[2];
            f = p;
        }
    }
    for (k = 0; k < 3; k++) {
        size = fmaxf(size, m->hi[k] - m->lo[k]);
    }
    /* flat: every vertex within a thousandth of the mesh's size of its largest triangle's plane */
    for (k = 0; f != NULL && flat && k < m->nv; k++) {
        flat = fabsf(f[0] * m->v[k].x + f[1] * m->v[k].y + f[2] * m->v[k].z + f[3]) <= 1e-3f * size * sqrtf(big);
    }
    if (flat) {
        free(q);
        return 0;
    }
    q->ntri = (uint16_t)m->ntri;
    q->seen[0] = q->seen[1] = 0;
    e->planes = q;
    return 1;
}

/* faces of q facing both ways as seen through m: the eye, in the model's space, is what m's three rows take to 0 */
static int mesh_both_ways(PLANES* q, const float* m) {
    float a0 = m[0], a1 = m[4], a2 = m[8], a3 = m[12];
    float b0 = m[1], b1 = m[5], b2 = m[9], b3 = m[13];
    float c0 = m[2], c1 = m[6], c2 = m[10], c3 = m[14];
    float ex = a1 * (b2 * c3 - b3 * c2) - a2 * (b1 * c3 - b3 * c1) + a3 * (b1 * c2 - b2 * c1);
    float ey = -(a0 * (b2 * c3 - b3 * c2) - a2 * (b0 * c3 - b3 * c0) + a3 * (b0 * c2 - b2 * c0));
    float ez = a0 * (b1 * c3 - b3 * c1) - a1 * (b0 * c3 - b3 * c0) + a3 * (b0 * c1 - b1 * c0);
    float ew = -(a0 * (b1 * c2 - b2 * c1) - a1 * (b0 * c2 - b2 * c0) + a2 * (b0 * c1 - b1 * c0));
    int k, found = 0;
    for (k = 0; k < 2; k++) {
        const float* p = q->plane[q->seen[k]];
        float s = p[0] * ex + p[1] * ey + p[2] * ez + p[3] * ew;
        found |= s > 0.0f ? 1 : s < 0.0f ? 2 : 0;
    }
    for (k = 0; found != 3 && k < q->ntri; k++) {
        const float* p = q->plane[k];
        float s = p[0] * ex + p[1] * ey + p[2] * ez + p[3] * ew;
        if (s > 0.0f && !(found & 1)) {
            found |= 1;
            q->seen[0] = (uint16_t)k;
        } else if (s < 0.0f && !(found & 2)) {
            found |= 2;
            q->seen[1] = (uint16_t)k;
        }
    }
    return found == 3;
}

/* e's mesh let go */
static __attribute__((noinline, cold)) void mesh_drop(MESH* e) {
    rd_gpu_mesh_free(e->id);
    free(e->planes);
    e->planes = NULL;
    e->id = -1;
}

/* every mesh let go, for a table grown full of groups no longer drawn */
static __attribute__((noinline, cold)) void mesh_clear(void) {
    int k;
    for (k = 0; k < MESH_SLOTS; k++) {
        if (meshes[k].group != NULL && meshes[k].id >= 0) {
            mesh_drop(&meshes[k]);
        }
    }
    memset(meshes, 0, MESH_SLOTS * sizeof *meshes);
    nmeshes = 0;
}

/* up to 8 of the least lately drawn meshes not drawn for two frames let go, their room the renderer's again once
   the frames drawing them are done */
static __attribute__((noinline, cold)) void mesh_evict(uint32_t f) {
    int n, k;
    for (n = 0; n < 8; n++) {
        MESH* old = NULL;
        for (k = 0; k < MESH_SLOTS; k++) {
            MESH* e = &meshes[k];
            if (e->group != NULL && e->id >= 0 && e->used + 2 < f && (old == NULL || e->used < old->used)) {
                old = e;
            }
        }
        if (old == NULL) {
            return;
        }
        mesh_drop(old);
        old->retry = f + 1;
    }
}

static uint32_t mesh_home(const uint8_t* p) {
    return (uint32_t)((uintptr_t)p >> 3) * 2654435761u >> 22;
}

static inline __attribute__((always_inline)) uint32_t mesh_slot(const uint8_t* p) {
    uint32_t h = mesh_home(p);
    while (meshes[h].group != NULL && meshes[h].group != p) {
        h = (h + 1) & (MESH_SLOTS - 1);
    }
    return h;
}

/* the mesh of the group at p, made or made again as needed: NULL to draw it here. A make the renderer has no
   room for is tried again in a later frame, never again in this one. sides: its planes kept, if it may be drawn in
   two passes. */
static MESH* mesh_find(const uint8_t* p, int kind, int sides) {
    uint32_t len = word(p + 76), head = mesh_hash(p + 16, 16), n = mesh_slice(len), off, f = host_frame();
    MESH* e = &meshes[mesh_slot(p)];
    NL_MESH m;
    int k;
    if (e->group == p && e->len == len && e->kind == kind && e->head == head) {
        if (e->id >= 0 && mesh_check == 0) {
            e->used = f;
            return e;
        }
        if (e->id >= 0) {
            off = e->turn * n;
            e->run = mesh_fold(e->run, p, len, off, n);
            e->turn++;
            if (off + n >= len) {
                if (e->run != e->sum) {
                    mesh_drop(e);
                    e->retry = 0;
                    return NULL;
                }
                e->turn = 0;
                e->run = len;
            }
            e->used = f;
            return e;
        }
        if (e->retry == 0 || f < e->retry || mesh_full == f) {
            return NULL;
        }
        if (mesh_sum(p, len) != e->sum) {
            e->retry = 0;
            return NULL;
        }
    } else {
        if (e->group == NULL) {
            if (nmeshes == MESH_SLOTS * 3 / 4) {
                mesh_clear();
                e = &meshes[mesh_slot(p)];
            }
            nmeshes++;
            e->group = p;
        } else if (e->id >= 0) {
            mesh_drop(e);
        }
        e->id = -1;
        e->len = len;
        e->kind = (uint8_t)kind;
        e->head = head;
        e->used = f;
        e->retry = f + 1;
        e->sum = mesh_sum(p, len);
        return NULL;
    }
    e->used = f;
    e->turn = 0;
    e->run = len;
    if (!mesh_build(&m, p, kind)) {
        e->retry = 0;
        return NULL;
    }
    if ((k = rd_gpu_mesh_make(&m)) < 0) {
        e->retry = f + 1;
        mesh_full = f;
        mesh_evict(f);
        return NULL;
    }
    e->id = (int16_t)k;
    for (k = 0; k < 3; k++) {
        e->lo[k] = m.lo[k];
        e->hi[k] = m.hi[k];
    }
    if (sides) {
        mesh_planes(e, &m);
    }
    return e;
}

/* the float's exponent not all ones */
static int finite_bits(float f) {
    uint32_t u;
    memcpy(&u, &f, 4);
    return (u & 0x7F800000u) != 0x7F800000u;
}

/* MVC2_PROF_GROUPS=n in a profiling build: one group in n timed in its parts, a tick read each (taken off), its
   times taken n times */
#define GROUP_NOW() 0u
#define GROUP_ADD(zone, a, b) ((void)(a), (void)(b))

/* the mesh table, made on first use: 0 if there is no room for it */
static __attribute__((noinline, cold)) int gpu_setup(void) {
    static int failed;
    if (mesh_check < 0) {
#ifdef MVC2_STAGE_DEBUG
        const char* c = getenv("MVC2_MESH_CHECK");
        mesh_check = c == NULL ? 64 : atoi(c) < 0 ? 0 : atoi(c) > 255 ? 255 : atoi(c);
#else
        mesh_check = 64;
#endif
    }
    if (meshes == NULL) {
        if (failed || (meshes_at = host_try_calloc(MESH_SLOTS + 1, sizeof *meshes)) == NULL ||
            (making = host_try_malloc(sizeof *making)) == NULL) {
            free(meshes_at);
            meshes_at = NULL;
            failed = 1;
            return 0;
        }
        meshes = (MESH*)(((uintptr_t)meshes_at + sizeof *meshes - 1) & ~(uintptr_t)(sizeof *meshes - 1));
    }
    return 1;
}

/* the group at p for the GPU to draw: 0 to draw it here, as a lit one whose light isn't finite (a model scaled to 0) */
static int gpu_group(const uint8_t* p, const GROUP* g) {
    int kind = g->xf.vtxcol ? RD_GPU_VTXCOL : g->xf.lit ? RD_GPU_LIT : RD_GPU_UNLIT, k;
    const float* m = g->xf.m;
    MESH* e;
    RD_GPU_GROUP r;
    uint32_t t0 = GROUP_NOW(), t1;
    if ((mesh_check < 0 || meshes == NULL) && !gpu_setup()) {
        return 0;
    }
    if ((g->state.list == RD_TRANS && !rd_gpu_tl_trans) || gpu_put == -2 ||
        (kind == RD_GPU_LIT && !(finite_bits(g->xf.l.x) && finite_bits(g->xf.l.y) && finite_bits(g->xf.l.z))) ||
        (e = mesh_find(p, kind, rd_gpu_tl_two_pass && g->state.list == RD_TRANS)) == NULL) {
        return 0;
    }
    t1 = GROUP_NOW();
    GROUP_ADD(PZ_NLG_FIND, t0, t1);
    if (gpu_put == -1 && (gpu_put = rd_gpu_put(m, near_w)) < 0) {
        gpu_put = -2;
        return 0;
    }
    r.mesh = e->id;
    r.kind = kind;
    memcpy(r.face, g->xf.face, sizeof r.face);
    r.face_argb = g->xf.face_argb;
    r.l[0] = g->xf.l.x;
    r.l[1] = g->xf.l.y;
    r.l[2] = g->xf.l.z;
    r.ambient = g->xf.ambient;
    r.wlo = r.whi = r.key = m[12];
    for (k = 0; k < 3; k++) {
        float a = m[4 * k] * e->lo[k], b = m[4 * k] * e->hi[k];
        r.wlo += a < b ? a : b;
        r.whi += a < b ? b : a;
        r.key += m[4 * k] * (e->lo[k] + e->hi[k]) * 0.5f;
    }
    /* a deep one drawn in two passes only if it has faces facing each way: never a flat one */
    r.two_sided = e->planes != NULL && rd_gpu_tl_trans_deep > 0.0f &&
                  !(r.wlo > 0.0f && r.whi <= r.wlo * rd_gpu_tl_trans_deep) && mesh_both_ways(e->planes, m);
    /* the box centre's 1/w; for two passes, the middles of its far and near halves' */
    r.key_far = (r.key + r.whi) * 0.5f;
    r.key_near = (r.wlo + r.key) * 0.5f;
    r.key = g->state.list == RD_TRANS && r.key > near_w ? 1.0f / r.key : 0.0f;
    r.key_far = g->state.list == RD_TRANS && r.key_far > near_w ? 1.0f / r.key_far : 0.0f;
    r.key_near = g->state.list == RD_TRANS && r.key_near > near_w ? 1.0f / r.key_near : r.key_far;
    r.faces = 0;
    k = rd_gpu_group(gpu_put, &g->state, &r);
    GROUP_ADD(PZ_NLG_PUT, t1, GROUP_NOW());
    return k;
}

/* the stage's extra draws (nlObjPutSide): the one group being drawn again, and the x it is turned over */
static const uint8_t* side_group;
static float side_axis;
static int side_z;
static int side_shift;  /* moved by side_axis along its x (1) or z (2), not turned over */
static int side_scratch;  /* the group drawn is in a buffer that the next piece reuses: never a mesh on the GPU, which is kept by address */
static const float* side_matrix;    /* nlObjPutGroup's: the matrix the group goes through first, instead of any of those */
#ifdef MVC2_STAGE_DEBUG
/* MVC2_SKIP=list:place:group[:last] (stage_wide.c): one model's groups, or all of it (-1), left out of the real draw */
const int* nl_dbg_obj;
int nl_dbg_group = -2, nl_dbg_group_hi = -2;
#endif

/* Groups of a model changed at run time (nlObjHideGroup, nlObjReplaceGroup, nlObjPutGroupFn): the game's model is never
   written. The next draw of the model leaves a group out, or draws instead of it a copy whose vertices a function may
   change, in the group's own place in the order (so its list, its translucency and what it hides stay as the game's).
   The copy is made when it is drawn, in a static buffer: the group's primitives with their back references written out
   as whole 32-byte vertex records. */
#define COPY_VTX 4096       /* vertices of a copy (the references written out), and primitives */
#define COPY_PRIM 1024
static uint32_t copy_model[(24 + 80 + 8 * COPY_PRIM + 32 * COPY_VTX + 8) / 4] __attribute__((aligned(8)));

#define REPS 24
typedef struct {
    const int* obj;
    int grp;
    NL_VTXFN fn;            /* NULL: the group is left out */
    void* user;
} REP;
static REP reps[REPS];
static int nreps;

static void rep_add(const int* obj, int grp, NL_VTXFN fn, void* user) {
    int i;
    for (i = 0; i < nreps; i++) {
        if (reps[i].obj == obj && reps[i].grp == grp) {
            break;
        }
    }
    if (i == REPS) {
        return;
    }
    reps[i].obj = obj, reps[i].grp = grp, reps[i].fn = fn, reps[i].user = user;
    nreps = i == nreps ? nreps + 1 : nreps;
}

static const REP* rep_find(const int* obj, int grp) {
    int i;
    for (i = 0; i < nreps; i++) {
        if (reps[i].obj == obj && reps[i].grp == grp) {
            return &reps[i];
        }
    }
    return NULL;
}

static void rep_clear(const int* obj) {
    int i, k = 0;
    for (i = 0; i < nreps; i++) {
        if (reps[i].obj != obj) {
            reps[k++] = reps[i];
        }
    }
    nreps = k;
}

void nlObjHideGroup(int* obj, int grp) {
    rep_add(obj, grp, NULL, NULL);
}

void nlObjReplaceGroup(int* obj, int grp, NL_VTXFN fn, void* user) {
    rep_add(obj, grp, fn, user);
}

/* a copy of group p of obj, its vertices through fn (position, UV, colour: a colour only where the group's vertices carry
   one, lighting byte -3; the index counts the vertices in the copy's primitives' order), in copy_model's one group; NULL
   when it has no room (the caller draws the real group). Bit 0 of a record's x is its mark: kept. The group's sphere is
   made again, from the changed vertices. */
static const uint8_t* group_copy(const int* obj, const uint8_t* p, NL_VTXFN fn, void* user) {
    uint8_t* g = (uint8_t*)copy_model + 24;
    const uint8_t *prim = p + 80, *end = prim + word(p + 76), *q;
    uint8_t* o = g + 80;
    int nv = 0, np = 0, k, vtxcol = (int8_t)p[36] == -3;
    float lo[3] = { 1e30f, 1e30f, 1e30f }, hi[3] = { -1e30f, -1e30f, -1e30f }, c[4];
    for (q = prim; q < end && (int32_t)word(q) > 0;) {
        int cnt = (int)word(q + 4) * (word(q) & 8 ? 3 : 1);
        q += 8, nv += cnt, np++;
        while (cnt-- > 0) {
            q += word(q) & 1 ? 32 : 8;
        }
    }
    if (nv == 0 || nv > COPY_VTX || np > COPY_PRIM) {
        return NULL;
    }
    nv = 0;
    memcpy(copy_model, obj, 24);
    memcpy(g, p, 80);
    for (q = prim; q < end && (int32_t)word(q) > 0;) {
        int cnt = (int)word(q + 4) * (word(q) & 8 ? 3 : 1);
        memcpy(o, q, 8);
        o += 8, q += 8;
        while (cnt-- > 0) {
            float pos[3], uv[2];
            uint32_t argb, x;
            memcpy(o, record(&q), 32);
            memcpy(pos, o, 12), memcpy(uv, o + 24, 8), memcpy(&argb, o + 16, 4);
            fn(nv++, pos, uv, &argb, user);
            memcpy(o, pos, 12), memcpy(o + 24, uv, 8);
            if (vtxcol) {
                memcpy(o + 16, &argb, 4);
            }
            memcpy(&x, o, 4);
            x |= 1;
            memcpy(o, &x, 4);
            for (k = 0; k < 3; k++) {
                lo[k] = pos[k] < lo[k] ? pos[k] : lo[k];
                hi[k] = pos[k] > hi[k] ? pos[k] : hi[k];
            }
            o += 32;
        }
    }
    memset(o, 0, 8);                        /* the model's end */
    {
        uint32_t len = (uint32_t)(o - (g + 80));
        memcpy(g + 76, &len, 4);
    }
    for (k = 0; k < 3; k++) {
        c[k] = (lo[k] + hi[k]) * 0.5f;
    }
    c[3] = sqrtf((hi[0] - lo[0]) * (hi[0] - lo[0]) + (hi[1] - lo[1]) * (hi[1] - lo[1]) + (hi[2] - lo[2]) * (hi[2] - lo[2])) * 0.5f + 1.0f;
    memcpy(g + 16, c, 16);
    return g;
}

static void draw(const int* obj, const float* model, const float* toscreen, float trnsl, float scale_factor) {
    float scale = fabsf(scale_factor);
    const uint8_t* p = (const uint8_t*)obj + 24;
    uint32_t limit = word(nl_objput_param + 0x0c);
    GROUP g;
    XFORM x;    /* g.xf, where the strips' stores can't reach it */
    float modelm[16];
    int gi = -1;    /* the group's place in the model */
    if (side_group != NULL) {
        /* the model turned over its group's end (x -> 2 axis - x) first */
        float pm[16] = { -1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 2 * side_axis, 0, 0, 1 };
        if (side_z) {
            pm[0] = 1, pm[10] = -1, pm[12] = 0, pm[14] = 2 * side_axis;
        }
        if (side_shift == 1) {
            pm[0] = 1, pm[12] = side_axis;
        } else if (side_shift == 2) {
            pm[0] = 1, pm[12] = 0, pm[14] = side_axis;
        }
        mul(modelm, side_matrix != NULL ? side_matrix : pm, model);
        model = modelm;
    }
    mul(g.xf.m, model, toscreen);
    g.xf.l = model_light(model, 1.0f / scale_factor);
    gpu_put = -1;
    while (word(p) != 0) {
        gi++;
#ifdef MVC2_STAGE_DEBUG
        if (obj == nl_dbg_obj && side_group == NULL && (nl_dbg_group == -1 || (gi >= nl_dbg_group && gi <= nl_dbg_group_hi))) {
            p += 80 + word(p + 76);
            continue;
        }
#endif
        if (side_group != NULL && p != side_group) {
            p += 80 + word(p + 76);
            continue;
        }
        const uint8_t* next = p + 80 + word(p + 76);     /* the model's next group */
        const uint8_t* q = p;                            /* the group drawn: p's, or an edited copy of it */
        int hidden = 0;
        if (nreps != 0 && side_group == NULL) {
            const REP* r = rep_find(obj, gi);
            if (r != NULL) {
                hidden = r->fn == NULL;
                q = r->fn != NULL ? group_copy(obj, p, r->fn, r->user) : NULL;
                q = q != NULL ? q : p;
            }
        }
        uint32_t pcw = word(q), isp = word(q + 4), tsp = word(q + 8), tcw = word(q + 12), t0 = 0;
        int texno = (int32_t)word(q + 32), mode = (int8_t)q[36], k;
        const uint8_t *prim = q + 80, *end = prim + word(q + 76);
        host_prefetch(next);        /* the next group's header */
        host_prefetch(next + 64);
        if (meshes != NULL) {
            host_prefetch(&meshes[mesh_home(p)]);
        }
        if (trnsl < 1.0f) {
            pcw = (pcw | 0x02000000) & ~0x04000000u;
            tsp = ((tsp | 0x001000C0) & 0x03FFFFFF) | (uint32_t)((0xFC ^ trnsl_blend) & 0xFC) << 24;
        }
        if (hidden || sphere(g.xf.m, q + 16, scale, &limit) == SPHERE_OUT) {
            /* poly_skip_fade: one out of sight still sends its face colour, unless it is the model's last */
            if ((pcw >> 4 & 3) == 2 && word(next) != 0) {
                float* f = last_face[pcw >> 24 & 7];
                f[0] = flt(q + 44) * trnsl;
                f[1] = flt(q + 48) * nl_fade_r;
                f[2] = flt(q + 52) * nl_fade_g;
                f[3] = flt(q + 56) * nl_fade_b;
            }
            p = next;
            continue;
        }
        cache_start(prim);
        const RD_TEXTURE *texture = group_texture(pcw, tcw, texno);
#ifdef MVC2_LOCAL_COLORS
        /* Only the two side sprites in character select, never the globe. */
        unsigned index = tcw & 0x1FFFFF;
        if (index == 0x81c || index == 0x81d)
            texture = host_color_texture(obj, index - 0x81c, texture);
#endif
        pvr_state(&g.state, pcw, isp, tsp, tcw, texture);
        if (obj_log) {
            host_log("  group pcw %08X isp %08X tsp %08X tcw %08X tex %d mode %d", pcw, isp, tsp, tcw, texno, mode);
        }
        g.xf.lit = mode >= 0 && !(obj[1] & 2);
        g.xf.vtxcol = mode == -3;
        g.xf.ambient = flt(q + 40) * global_ambience;
        for (k = 0; k < 4; k++) {
            g.xf.face[k] = flt(q + 44 + k * 4);
        }
        if ((pcw >> 4 & 3) == 3 && !g.xf.vtxcol) {
            memcpy(g.xf.face, last_face[pcw >> 24 & 7], sizeof g.xf.face);
        } else {
            if ((pcw >> 4 & 3) != 2 || g.xf.vtxcol) {
                g.xf.face[0] = g.xf.face[1] = g.xf.face[2] = g.xf.face[3] = 1.0f;
            }
            g.xf.face[0] *= trnsl;
            g.xf.face[1] *= nl_fade_r;
            g.xf.face[2] *= nl_fade_g;
            g.xf.face[3] *= nl_fade_b;
            if ((pcw >> 4 & 3) == 2 && !g.xf.vtxcol) {
                memcpy(last_face[pcw >> 24 & 7], g.xf.face, sizeof g.xf.face);
            }
        }
        if (put_red == RD_RED_LOGO) {
            rd_red_face(g.xf.face + 1);
        }
        g.xf.face_one = g.xf.face[0] == 1.0f && g.xf.face[1] == 1.0f && g.xf.face[2] == 1.0f && g.xf.face[3] == 1.0f;
        g.xf.face_argb = nl_float_argb(g.xf.face[0], g.xf.face[1], g.xf.face[2], g.xf.face[3]);
        GROUP_ADD(PZ_NLG_PRE, t0, GROUP_NOW());
        if (rd_gpu_tl && q == p && !side_scratch && gpu_group(p, &g)) {
            p = next;
            continue;
        }
        x = g.xf;
        HOST_WRITTEN(HOST_W_MODELS, word(p + 76));
        t0 = GROUP_NOW();
        while (prim < end) {
            uint32_t head = word(prim);
            if ((int32_t)head <= 0) {
                break;
            }
            prim = primitive(&g, &x, head, prim + 4);
        }
        GROUP_ADD(PZ_NLG_HERE, t0, GROUP_NOW());
        p = next;
    }
}

/* MVC2_OBJLOG=frame: the models drawn in that frame, and their groups' polygon headers (MVC2_STAGE_DEBUG builds) */
#ifdef MVC2_STAGE_DEBUG
static __attribute__((noinline, cold)) int obj_log_frame(int* logged) {
    static int read;
    static const char* e;
    if (!read) {
        e = getenv("MVC2_OBJLOG");
        read = 1;
    }
    return e != NULL && host_frame() == (unsigned)atoi(e) && (*logged)++ < 200;
}
#else
static inline int obj_log_frame(int* logged) {
    (void)logged;
    return 0;
}
#endif

/* The next model drawn is moved sideways on the canvas, a player's panel out to its side (side 0 left, 1 right), as the
   picture of the select scene stands in the middle of a wider canvas: the world and its perspective are not touched */
static float side_shift_x;

void host_side_shift(int side) {
    side_shift_x = side ? (float)RD_X0 : -(float)RD_X0;
    rd_hud_skip = 1;   /* the HUD's own move leaves this model */
}

static __attribute__((section(".text.nlhot"))) void put(const int* obj, float trnsl, int use_view) {
    float to_screen[16], zneg, scale_factor;
    float shift = side_shift_x;
    static int logged;

    side_shift_x = 0.0f;
    put_shifted = shift != 0.0f;
    if (obj == NULL || (obj[0] != 0 && obj[0] != 1)) {
        return;
    }
    scale_factor = nl_take_scale_factor();
    if (rd_discard) {
        if (nreps != 0) {
            rep_clear(obj);
        }
        return;
    }
    memcpy(&zneg, nl_objput_param + 0x0c, 4);
    near_w = -zneg > 0.0f ? -zneg : 1e-3f;     /* before any projection is set */
    if (use_view) {
        mul(to_screen, nl_view_matrix(), nl_cnv_proj_pers);
    } else {
        memcpy(to_screen, nl_cnv_proj_pers, sizeof to_screen);
    }
    if (shift != 0.0f) {
        for (int i = 0; i < 4; i++) {
            to_screen[4 * i + 1] += shift * to_screen[4 * i];   /* sx += shift * w */
        }
    }
    put_origin = use_view ? RD_SCENE : RD_FRONT;
    put_red = rd_red_obj(obj);
    if (obj_log_frame(&logged)) {
        host_log("obj %p view %d trnsl %g", (const void*)obj, use_view, (double)trnsl);
        obj_log = 1;
    }
    {
        PROF_START(t0);
        draw(obj, nl_xmtrx(), to_screen, trnsl, scale_factor);
        if (nreps != 0) {
            rep_clear(obj);
        }
        PROF_STOP(PZ_NL_OBJ, t0);
    }
    obj_log = 0;
}

__attribute__((section(".text.nlhot"))) void nlObjPut(int* obj) {
    put(obj, 1.0f, 0);
}

__attribute__((section(".text.nlhot"))) void nlObjPutUseViewMatrix(int* obj) {
    put(obj, 1.0f, 1);
}

__attribute__((section(".text.nlhot"))) void nlObjPutTrnsl(int* obj, float trs) {
    put(obj, trs, 0);
}

__attribute__((section(".text.nlhot"))) void nlObjPutUseViewMatrixTrnsl(int* obj, float trs) {
    put(obj, trs, 1);
}

/* a group's x range in the model's space (its vertices), kept by the group's place: the models stay where the game
   loaded them until nlObjPutSideReset */
#define SIDE_SLOTS 256
static struct {
    const uint8_t* p;
    float lo, hi, zlo, zhi;
    float elo[3], ehi[3];       /* a vertex at the lowest x, and at the highest */
} side_cache[SIDE_SLOTS];

void nlObjPutSideReset(void) {
    memset(side_cache, 0, sizeof side_cache);
    nreps = 0;
}

static void group_x_range(const uint8_t* p, float* lo, float* hi, float* zlo, float* zhi, float* elo, float* ehi) {
    unsigned h = (unsigned)((uintptr_t)p >> 4) % SIDE_SLOTS;
    const uint8_t *prim, *end;
    if (side_cache[h].p == p) {
        *lo = side_cache[h].lo, *hi = side_cache[h].hi, *zlo = side_cache[h].zlo, *zhi = side_cache[h].zhi;
        memcpy(elo, side_cache[h].elo, 12), memcpy(ehi, side_cache[h].ehi, 12);
        return;
    }
    *lo = *zlo = 1e30f, *hi = *zhi = -1e30f;
    prim = p + 80, end = prim + word(p + 76);
    while (prim < end && (int32_t)word(prim) > 0) {
        uint32_t head = word(prim);
        int n = (int)word(prim + 4) * (head & 8 ? 3 : 1);
        prim += 8;
        while (n-- > 0) {
            if (word(prim) & 1) {
                float x = flt(prim);
                if (x < *lo) {
                    elo[0] = x, elo[1] = flt(prim + 4), elo[2] = flt(prim + 8);
                }
                if (x > *hi) {
                    ehi[0] = x, ehi[1] = flt(prim + 4), ehi[2] = flt(prim + 8);
                }
                *lo = x < *lo ? x : *lo;
                *hi = x > *hi ? x : *hi;
                x = flt(prim + 8);
                *zlo = x < *zlo ? x : *zlo;
                *zhi = x > *zhi ? x : *zhi;
                prim += 32;
            } else {
                prim += 8;
            }
        }
    }
    side_cache[h].p = p, side_cache[h].lo = *lo, side_cache[h].hi = *hi, side_cache[h].zlo = *zlo, side_cache[h].zhi = *zhi;
    memcpy(side_cache[h].elo, elo, 12), memcpy(side_cache[h].ehi, ehi, 12);
}

/* Reflecting z alone reverses the slope of a slanted wall. Shear the reflected half about its
   join so the planks keep running straight, without changing the game's model matrix. */
static void side_wall(const int* obj, const float* to_screen, float end, float slope) {
    const float* model = nl_xmtrx();
    float m[16];
    int i;
    memcpy(m, model, sizeof m);
    for (i = 0; i < 4; i++) {
        m[8 + i] += 2.0f * slope * model[i];
        m[12 + i] -= end * 2.0f * slope * model[i];
    }
    side_z = 1;
    side_axis = end;
    /* The far end now projects well past the canvas. Keep its near-camera vertices
       out of the GL renderer's frame-wide depth range. */
    if (rd_clip_hi == 0.0f) {
        rd_clip_lo = -(float)RD_X0;
    } else {
        rd_clip_hi = (float)(RD_GAME_W + RD_X0);
    }
    draw(obj, m, to_screen, 1.0f, 1.0f);
}

/* The stage's extra draw for one side of 16:9 (rows in game/stage_wide.c): each group of the model that is at least minw
   wide (its x in the model's space; grp >= 0: only that group) is drawn again where the game drew it as far as its end
   and no farther, only on the canvas's side, never the 4:3 picture (rd_clip_*), and behind what is already drawn there
   (rd_clip_z = zf). mode: 0 turned over its own end in x (side -1: its left end, +1: its right end), but only if that end
   is in or past the side; 1 turned over its near end in z (a floor); 2 as 0 for every wide group;
   3 as 1 for a wall (inset gives its dx/dz slope); +32 over the whole canvas; 4 moved by the group's
   width in x, 5 in z, 6 in z the other way, 7 in x the other way (a copy lit as the original; models' own axes: a hull
   rotated in the world lies either way); +16 translucent groups too. In the current matrix, as nlObjPutUseViewMatrix does. */
void nlObjPutSide(int* obj, int side, float minw, float inset, int mode, float zf, int grp) {
    float to_screen[16], zneg, scale_factor = 1.0f;
    float face[8][4];
    const uint8_t* p;
    int gi = -1;
#ifdef MVC2_STAGE_DEBUG
    static int only = -2, logging;
#endif
    int trans = mode & 16;     /* mode bit 16: translucent groups are drawn again too (a row's choice) */
    int wide = mode & 32;      /* mode bit 32: over the whole canvas, the 4:3 picture too (behind what is drawn there) */
    mode &= 15;
    if (RD_X0 == 0 && !wide) {
        return;     /* 4:3: there are no sides */
    }
    if (obj == NULL || (obj[0] != 0 && obj[0] != 1) || rd_discard) {
        return;
    }
    memcpy(&zneg, nl_objput_param + 0x0c, 4);
    near_w = -zneg > 0.0f ? -zneg : 1e-3f;
    mul(to_screen, nl_view_matrix(), nl_cnv_proj_pers);
    put_origin = RD_SCENE;
    put_red = 0;
    memcpy(face, last_face, sizeof face);
    rd_clip_lo = wide || side < 0 ? -1e30f : (float)RD_GAME_W;
    rd_clip_hi = wide || side > 0 ? 1e30f : 0.0f;
    rd_mirror = mode < 4;      /* modes 4..7 shift the group instead of turning it over: culling keeps its directions */
    rd_clip_z = zf > 0.0f ? zf : 0.01f;     /* stage_wide.c's FAR_ZF is what it passes by default */
#ifdef MVC2_STAGE_DEBUG
    {
        const char* ez = getenv("MVC2_SIDEZ");          /* test aids: every row's depth factor and inset */
        const char* ei = getenv("MVC2_SIDEINSET");
        rd_clip_z = ez != NULL ? (float)atof(ez) : rd_clip_z;
        inset = ei != NULL ? (float)atof(ei) : inset;
    }
#endif
#ifdef MVC2_STAGE_DEBUG
    if (only == -2) {
        const char* e = getenv("MVC2_SIDEGRP");     /* a test aid: only this group of the model gets a copy */
        only = e != NULL ? atoi(e) : -1;
        logging = getenv("MVC2_SIDELOG") != NULL;
    }
#endif
    for (p = (const uint8_t*)obj + 24; word(p) != 0; p += 80 + word(p + 76)) {
        float lo, hi, zlo, zhi, elo[3], ehi[3];
        gi++;
        if (grp >= 0 && gi != grp) {
            continue;
        }
#ifdef MVC2_STAGE_DEBUG
        if (only >= 0 && gi != only) {
            continue;
        }
#endif
        group_x_range(p, &lo, &hi, &zlo, &zhi, elo, ehi);
        if (hi - lo < minw || ((word(p) >> 24 & 7) == 2 && !trans)) {      /* a translucent group is only copied when the row says so: it may be blended twice */
            continue;
        }
        if (mode == 0 && !wide) {
            /* only a group that ends in or past the side: one that ends inside the picture would get a twin there */
            const float* e = side < 0 ? elo : ehi;
            float m[16], w, sx;
            mul(m, nl_xmtrx(), to_screen);
            w = e[0] * m[0] + e[1] * m[4] + e[2] * m[8] + m[12];
            sx = e[0] * m[1] + e[1] * m[5] + e[2] * m[9] + m[13];
            if (w > near_w && (side < 0 ? sx / w > 0.0f : sx / w < (float)RD_GAME_W)) {
                continue;
            }
        }
#ifdef MVC2_STAGE_DEBUG
        if (logging) {
            host_log("side copy obj %p side %d group %d x %.0f..%.0f", (const void*)obj, side, gi, lo, hi);
        }
#endif
        side_group = p;
        if (mode == 3) {
            /* The trim's end is bevelled. Overlap it slightly to close the slit under the lip. */
            side_wall(obj, to_screen, zhi - 0.025f * (zhi - zlo), inset);
            continue;
        }
        side_z = mode == 1;
        /* 4: along the group's x, away from the picture; 5: along its z; 6, 7: the same the other way round (a rotated
           model's own axes can lie either way) */
        side_shift = mode == 4 || mode == 7 ? 1 : mode == 5 || mode == 6 ? 2 : 0;
        side_axis = mode >= 4 ? (side < 0 ? -1.0f : 1.0f) * (mode >= 6 ? -1.0f : 1.0f) * (1.0f - inset) * (mode == 4 || mode == 7 ? hi - lo : zhi - zlo) : mode == 1 ? zhi - inset * (zhi - zlo) : side < 0 ? lo + inset * (hi - lo) : hi - inset * (hi - lo);
        draw(obj, nl_xmtrx(), to_screen, 1.0f, scale_factor);
    }
    side_group = NULL;
    side_shift = 0;
    rd_mirror = 0;
    rd_clip_z = 1.0f;
    rd_clip_lo = -1e30f, rd_clip_hi = 1e30f;
    memcpy(last_face, face, sizeof face);
}

/* draws the group p of obj through m, as nlObjPutGroup says */
static void put_piece(int* obj, const uint8_t* p, const float m[16]) {
    float to_screen[16], zneg, face[8][4];
    memcpy(&zneg, nl_objput_param + 0x0c, 4);
    near_w = -zneg > 0.0f ? -zneg : 1e-3f;
    mul(to_screen, nl_view_matrix(), nl_cnv_proj_pers);
    put_origin = RD_SCENE;
    put_red = 0;
    memcpy(face, last_face, sizeof face);
    rd_mirror = 2;
    side_group = p, side_z = 0, side_shift = 0, side_matrix = m;
    draw(obj, nl_xmtrx(), to_screen, 1.0f, 1.0f);
    side_group = NULL, side_matrix = NULL;
    rd_mirror = 0;
    memcpy(last_face, face, sizeof face);
}

/* The stage's one added piece (rows in game/stage_wide.c): group grp of the model, drawn again through m (in the model's
   space, as the row's reflection is) over the whole canvas, in real depth, from both sides (m turns the faces over, and the
   piece's far side is one the model never shows). The sphere test of draw() is the group's own, in the moved place. */
void nlObjPutGroup(int* obj, int grp, const float m[16]) {
    const uint8_t* p;
    int gi = 0;
    if (obj == NULL || (obj[0] != 0 && obj[0] != 1) || rd_discard) {
        return;
    }
    for (p = (const uint8_t*)obj + 24; word(p) != 0 && gi < grp; p += 80 + word(p + 76)) {
        gi++;
    }
    if (word(p) != 0) {
        put_piece(obj, p, m);
    }
}

/* group number grp of obj, or NULL */
static const uint8_t* group_at(const int* obj, int grp) {
    const uint8_t* p;
    int gi = 0;
    for (p = (const uint8_t*)obj + 24; word(p) != 0 && gi < grp; p += 80 + word(p + 76)) {
        gi++;
    }
    return word(p) != 0 ? p : NULL;
}

/* The group's copy through fn, drawn through m now (nlObjPutGroupFn's). */
void nlObjPutGroupFn(int* obj, int grp, const float m[16], NL_VTXFN fn, void* user) {
    static const float identity[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
    const uint8_t* p;
    if (obj == NULL || (obj[0] != 0 && obj[0] != 1) || rd_discard || fn == NULL || (p = group_at(obj, grp)) == NULL) {
        return;
    }
    p = group_copy(obj, p, fn, user);
    if (p != NULL) {
        side_scratch = 1;
        put_piece((int*)copy_model, p, m != NULL ? m : identity);
        side_scratch = 0;
    }
}

/* All vertices of a planar extension share its first triangle's normal. Leave a degenerate face
   at ambient light. The renderer applies the same model transform and stage light as for the original wall. */
static void plane_normal(float n[3], const NL_PV* v, const uint16_t* tri) {
    const NL_PV* a = &v[tri ? tri[0] : 0];
    const NL_PV* b = &v[tri ? tri[1] : 1];
    const NL_PV* c = &v[tri ? tri[2] : 2];
    float u[3] = { b->x - a->x, b->y - a->y, b->z - a->z };
    float w[3] = { c->x - a->x, c->y - a->y, c->z - a->z };
    float len;
    n[0] = u[1] * w[2] - u[2] * w[1];
    n[1] = u[2] * w[0] - u[0] * w[2];
    n[2] = u[0] * w[1] - u[1] * w[0];
    len = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    if (len > 0.0f) {
        n[0] /= len;
        n[1] /= len;
        n[2] /= len;
    }
}

/* A mesh made at run time (nlObjPutMesh's): a model of one group in a static buffer, which has the header of group grp of
   obj (its texture, its lighting), a sphere around the vertices, and one primitive: a strip of its n vertices, or the
   triangles as three whole records each. */
void nlObjPutMesh(int* obj, int grp, const NL_PV* v, int nv, const uint16_t* tri, int ntri, int uvmode, const float m[16]) {
    static const float identity[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
    static uint32_t model[(24 + 80 + 8 + 32 * 3 * NL_MESH_TRI + 8) / 4] __attribute__((aligned(8)));
    const uint8_t* p;
    uint8_t* g = (uint8_t*)model + 24;
    uint8_t* r = g + 80 + 8;
    float lo[3] = { 1e30f, 1e30f, 1e30f }, hi[3] = { -1e30f, -1e30f, -1e30f }, c[4];
    int count = tri != NULL ? ntri * 3 : nv, i, k;
    float normal[3];
    int planar;
    if (obj == NULL || (obj[0] != 0 && obj[0] != 1) || rd_discard || v == NULL || nv < 3 || nv > NL_MESH_VTX ||
        (tri != NULL && (ntri < 1 || ntri > NL_MESH_TRI)) || (p = group_at(obj, grp)) == NULL) {
        return;
    }
    for (i = 0; i < count; i++) {
        if (tri != NULL && tri[i] >= nv) {
            return;
        }
    }
    memset(model, 0, 24 + 80 + 8 + 32 * (size_t)count + 8);
    memcpy(model, obj, 24);
    memcpy(g, p, 80);
    if (uvmode >= 0 && (uvmode & NL_MESH_ALPHA)) {
        /* Only the temporary mesh changes. Use the translucent list, nearer-or-equal
           depth with no writes, and source-over blending ignoring texture alpha. */
        uint32_t pcw = (word(g) & ~(7u << 24)) | (2u << 24);
        uint32_t isp = (word(g + 4) & ~(7u << 29)) | (6u << 29) | (1u << 26);
        uint32_t tsp = (word(g + 8) & 0x03ffffffu) | (4u << 29) | (5u << 26) | (1u << 20) | (1u << 19) | (3u << 6);
        memcpy(g, &pcw, 4);
        memcpy(g + 4, &isp, 4);
        memcpy(g + 8, &tsp, 4);
        uvmode |= NL_MESH_VTXCOL;
    }
    planar = uvmode >= 0 && (uvmode & NL_MESH_PLANAR) && !(uvmode & NL_MESH_VTXCOL) && (int8_t)g[36] >= 0;
    if (planar) {
        plane_normal(normal, v, tri);
    }
    for (i = 0; i < nv; i++) {
        float f[3] = { v[i].x, v[i].y, v[i].z };
        for (k = 0; k < 3; k++) {
            lo[k] = f[k] < lo[k] ? f[k] : lo[k];
            hi[k] = f[k] > hi[k] ? f[k] : hi[k];
        }
    }
    for (i = 0; i < count; i++) {
        const NL_PV* a = &v[tri != NULL ? tri[i] : i];
        uint32_t x;
        memcpy(r, a, 12);
        memcpy(&x, r, 4);
        x |= 1;                            /* a record's own mark */
        memcpy(r, &x, 4);
        if (planar) {
            memcpy(r + 12, normal, sizeof normal);
        } else {
            memcpy(r + 16, &a->argb, 4);
        }
        memcpy(r + 24, &a->u, 8);
        r += 32;
    }
    for (k = 0; k < 3; k++) {
        c[k] = (lo[k] + hi[k]) * 0.5f;
    }
    c[3] = sqrtf((hi[0] - lo[0]) * (hi[0] - lo[0]) + (hi[1] - lo[1]) * (hi[1] - lo[1]) + (hi[2] - lo[2]) * (hi[2] - lo[2])) * 0.5f + 1.0f;
    memcpy(g + 16, c, 16);
    {
        uint32_t len = 8 + 32 * (uint32_t)count, head = tri != NULL ? 0x7A : 0x72, cnt = tri != NULL ? (uint32_t)ntri : (uint32_t)nv;
        memcpy(g + 76, &len, 4);
        memcpy(g + 80, &head, 4);
        memcpy(g + 84, &cnt, 4);
    }
    if (uvmode >= 0) {
        uint32_t tsp;
        memcpy(&tsp, g + 8, 4);
        tsp = (tsp & ~(15u << 15)) | ((uint32_t)uvmode & 15) << 15;
        memcpy(g + 8, &tsp, 4);
        if (uvmode & NL_MESH_VTXCOL) {
            g[36] = (uint8_t)-3;            /* the vertex colours (and alpha) count, whatever the group's own lighting */
        }
    }
    side_scratch = 1;
    put_piece((int*)model, g, m != NULL ? m : identity);
    side_scratch = 0;
}

/* A wall of the stage's own texture, made at run time: one strip of n vertices (x y z u v, and the colour each takes,
   ARGB bytes) with the material of group grp of obj. Drawn as nlObjPutGroup draws a group, from both sides. */
void nlObjPutStrip(int* obj, int grp, const float (*v)[5], const uint32_t* argb, int n) {
    NL_PV pv[NL_MESH_VTX];
    int i;
    if (n < 3 || n > NL_MESH_VTX) {
        return;
    }
    for (i = 0; i < n; i++) {
        pv[i].x = v[i][0], pv[i].y = v[i][1], pv[i].z = v[i][2], pv[i].u = v[i][3], pv[i].v = v[i][4];
        pv[i].argb = argb[i];
    }
    nlObjPutMesh(obj, grp, pv, n, NULL, 0, NL_UV_GROUP, NULL);
}

/* nlobjcem.src: a flagged group's (head bit 8) texture coordinates from its normals turned by the
   matrix; lighting byte -2 left alone, below -2 normals as bytes (z, y, x at 12) */
void nlObjPutCheapEnvMap(int* obj) {
    const float* m = nl_xmtrx();
    uint8_t* p;
    if (obj == NULL || obj[0] < 0) {
        return;
    }
    for (p = (uint8_t*)obj + 24; word(p) != 0; p += 80 + word(p + 76)) {
        int mode = (int8_t)p[36];
        uint8_t *prim = p + 80, *end = prim + word(p + 76);
        if (mode == -2 || !(word(prim) & 0x100)) {
            continue;
        }
        while (prim < end && (int32_t)word(prim) > 0) {
            uint32_t head = word(prim);
            int n = (int)word(prim + 4) * (head & 8 ? 3 : 1);
            prim += 8;
            while (n-- > 0) {
                if (word(prim) & 1) {
                    float nx, ny, nz, u, v, scale = mode < -2 ? 1.0f / 256.0f : 0.5f;
                    uint32_t vw;
                    if (mode < -2) {
                        nz = (int8_t)prim[12], ny = (int8_t)prim[13], nx = (int8_t)prim[14];
                    } else {
                        nx = flt(prim + 12), ny = flt(prim + 16), nz = flt(prim + 20);
                    }
                    u = 0.5f + scale * (m[0] * nx + m[4] * ny + m[8] * nz);
                    v = 0.5f + scale * (m[1] * nx + m[5] * ny + m[9] * nz);
                    memcpy(&vw, &v, 4);
                    vw = (vw & ~1u) | (word(prim + 28) & 1);
                    memcpy(prim + 24, &u, 4);
                    memcpy(prim + 28, &vw, 4);
                    prim += 32;
                } else {
                    prim += 8;
                }
            }
        }
    }
}

void nlObjPutInit(void) {
}

void nlObjPutSetGlobalAmbience(float amb) {
    global_ambience = amb;
}

void nlObjPutSetLightDirectionV(const NLV3* v) {
    light = *v;
}

void nlObjPutSetTrnslMode(int src, int dst) {
    trnsl_blend = (~src & 7) << 5 | (~dst & 7) << 2;
}

void nlObjPutInitTexture(void) {
}

/* each group's texture into the common textures from the offset, its index kept in the group's texture word */
int nlObjPutLoadTexture(int* obj, const NLthd* thd) {
    uint8_t* p;
    if (obj == NULL || obj[0] < 0) {
        return 0;
    }
    for (p = (uint8_t*)obj + 24; word(p) != 0; p += 80 + word(p + 76)) {
        int texno = (int32_t)word(p + 32);
        uint32_t tcw = word(p + 12);
        if (texno >= 0) {
            int index = nl_tex_offset + texno;
            if (index >= 0 && index < NL_MAX_TEX) {
                nl_tex_load(&nl_tex[index], &thd[texno]);
                tcw = (tcw & ~0x1FFFFFu) | (uint32_t)index;
            }
        }
        if ((tcw >> 27 & 7) == 5 || (tcw >> 27 & 7) == 6) {
            tcw = (tcw & 0xF81FFFFF) | (word(p + 60) & 63) << 21;
        }
        memcpy(p + 12, &tcw, 4);
    }
    return 0;
}

/* the stage's backdrop in the two side areas (stage_wide.c says whether and in what colours): an opaque quad at the clear
   colour's own depth that passes only where nothing was drawn (depth equal to the clear's) and writes no depth, so whatever
   the game or a copy draws, before or after, lies over it; the 640 centre is untouched (the quads end at its edges) */
int host_stage_backdrop(uint32_t* top, uint32_t* bottom);

void nlStageBackdrop(float z) {
    uint32_t top, bottom;
    RD_STATE s;
    RD_VTX v[4];
    int k, i;
    if (!host_stage_backdrop(&top, &bottom)) {
        return;
    }
    memset(&s, 0, sizeof s);
    s.list = RD_OPAQUE;
    s.depth = RD_GEQUAL;
    s.zwrite = 0;
    s.src = RD_ONE;
    s.dst = RD_ZERO;
    s.shading = RD_DECAL;
    s.tex_alpha = 1;
    s.fog = RD_FOG_NONE;
    s.origin = RD_SCENE;
    for (k = 0; k < 2 && RD_X0 != 0; k++) {
        float x0 = k == 0 ? -(float)RD_X0 - 4.0f : (float)RD_GAME_W;
        float x1 = k == 0 ? 0.0f : (float)RD_GAME_W + (float)RD_X0 + 4.0f;
        memset(v, 0, sizeof v);
        v[0].x = v[3].x = x0, v[1].x = v[2].x = x1;
        v[0].y = v[1].y = 0.0f, v[2].y = v[3].y = 480.0f;
        for (i = 0; i < 4; i++) {
            v[i].z = z;
            v[i].base = i < 2 ? top : bottom;
        }
        rd_quad(&s, v);
    }
}
