/*
 * rd.c  The frame's triangles, gathered by list for a back end
 */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "host_cache.h"
#include "rd.h"
#include "rd_list.h"

void host_log(const char* fmt, ...);   /* naomi_host.h */

uint32_t rd_palette[1024];
uint32_t rd_palette_serial;
int rd_palette_mode = 2;

static RD_FRAME first_frame;
RD_FRAME* rd_frame = &first_frame;
RD_QUALITY rd_q;

void rd_quality(const char* words) {
    rd_q.half = words != NULL && strstr(words, "half") != NULL;
    rd_q.fast = words != NULL && strstr(words, "fast") != NULL;
    rd_q.nofog = words != NULL && strstr(words, "nofog") != NULL;
    rd_q.nosort = words != NULL && strstr(words, "nosort") != NULL;
    rd_q.lite = words != NULL && strstr(words, "lite") != NULL;
}

#ifdef RD_SHARED_POOL
/* each list's part of the pool: its share of their recent most, each with a quarter more and 512 over. A list that
   ran out with the pool full is taken to want twice its part. Its most falls by a 64th a frame */
static void share_pool(RD_FRAME* f) {
    static int most[RD_LISTS];
    int want[RD_LISTS], i, sum = 0, at = 0;
    for (i = 0; i < RD_LISTS; i++) {
        int n = f->room[i] > 0 && f->ntris[i] >= f->room[i] ? f->room[i] * 2 : f->ntris[i];
        most[i] = n > most[i] - most[i] / 64 ? n : most[i] - most[i] / 64;
        want[i] = most[i] + most[i] / 4 + 512;
        sum += want[i];
    }
    for (i = 0; i < RD_LISTS; i++) {
        int room = (int)((int64_t)RD_POOL_TRIS * want[i] / sum);
        f->tris[i] = &f->pool[at];
        f->room[i] = room;
        at += room;
    }
    f->dropped = 0;
    f->moved = 0;
}

/* a list's part full: the parts laid out again, each keeping its triangles, the list given half of the pool's unused
   rest and the others the other half. 0 when none is left */
static int grow_part(RD_FRAME* f, int list) {
    int start[RD_LISTS], room[RD_LISTS], i, used = 0, spare, mine, at = 0;
    for (i = 0; i < RD_LISTS; i++) {
        used += f->ntris[i];
    }
    spare = RD_POOL_TRIS - used;
    if (spare <= 0) {
        return 0;
    }
    mine = (spare + 1) / 2;
    for (i = 0; i < RD_LISTS; i++) {
        room[i] = f->ntris[i] + (i == list ? mine : (spare - mine) / (RD_LISTS - 1));
        start[i] = at;
        at += room[i];
    }
    room[RD_LISTS - 1] += RD_POOL_TRIS - at;
    /* those moving up from the last, then those moving down from the first: none lands on one not yet moved */
    for (i = RD_LISTS - 1; i >= 0; i--) {
        if (&f->pool[start[i]] > f->tris[i]) {
            memmove(&f->pool[start[i]], f->tris[i], (size_t)f->ntris[i] * sizeof(RD_TRI));
        }
    }
    for (i = 0; i < RD_LISTS; i++) {
        if (&f->pool[start[i]] < f->tris[i]) {
            memmove(&f->pool[start[i]], f->tris[i], (size_t)f->ntris[i] * sizeof(RD_TRI));
        }
        f->tris[i] = &f->pool[start[i]];
        f->room[i] = room[i];
    }
    f->moved++;
    return 1;
}
#endif

/* The title and credits use the same scrolling tunnel. Other screens can request
   extra scenery behind the sides of the original picture. */
static int fill_frames, fill_title;
/* a strip as wide as the scenery's floors and walls: the cards, tiles and logos are narrower */
static int scenery_wide(const RD_VTX* v, int n) {
    float lo = 1e30f, hi = -1e30f;
    int i;
    for (i = 0; i < n; i++) {
        lo = v[i].x < lo ? v[i].x : lo, hi = v[i].x > hi ? v[i].x : hi;
    }
    return hi - lo >= 300.0f;
}

void host_wide_fill(void) {
    fill_frames = 3;
    fill_title = 0;
}

void host_wide_title(void) {
    fill_frames = 3;
    fill_title = 1;
}

/* how many pixels the 16:9 frame shows past each side of the 4:3 screen, for scenes that spawn or recycle works at its edges */
int host_side_width(void) {
    return RD_X0;
}

void host_wide_fill_off(void) {
    fill_frames = 0;
}

static void red_frame(void);

void rd_begin_frame(void) {
    int i;
    red_frame();
    {   /* MVC2_RDPEAK=1: the busiest frame so far (triangles, states, those dropped), logged when it grows */
        static int on = -1, peak_t, peak_s, peak_d;
        if (on < 0) {
            on = getenv("MVC2_RDPEAK") != NULL;
        }
        if (on && rd_frame != NULL) {
            int t = rd_frame->ntris[0] + rd_frame->ntris[1] + rd_frame->ntris[2], s = rd_frame->nstates, d = 0;
#ifdef RD_SHARED_POOL
            d = rd_frame->dropped;
#endif
            if (t > peak_t || s > peak_s || d > peak_d) {
                peak_t = t > peak_t ? t : peak_t, peak_s = s > peak_s ? s : peak_s, peak_d = d > peak_d ? d : peak_d;
                host_log("rdpeak tris %d (of %d) states %d (of %d) dropped %d", peak_t, RD_POOL_TRIS, peak_s, RD_MAX_STATES, peak_d);
            }
        }
    }
    if (fill_frames > 0) {
        fill_frames--;
    }
#ifdef RD_SHARED_POOL
    share_pool(rd_frame);
#else
    for (i = 0; i < RD_LISTS; i++) {
        rd_frame->tris[i] = &rd_frame->pool[i * RD_MAX_TRIS];
        rd_frame->room[i] = RD_MAX_TRIS;
    }
#endif
    for (i = 0; i < RD_LISTS; i++) {
        rd_frame->ntris[i] = 0;
    }
    rd_frame->nstates = 0;
    rd_frame->nputs = 0;
    rd_frame->ngroups = 0;
}

RD_FOG rd_fog;

/* the game's plane, in its 640 by 480: the canvas has it RD_X0 on, and what the game didn't draw goes on along it */
void rd_background_plane(const RD_VTX* v) {
    int i;
    memcpy(rd_frame->background, v, sizeof rd_frame->background);
    for (i = 0; i < 3; i++) {
        rd_frame->background[i].x += RD_X0;
    }
}

void rd_background(uint32_t argb) {
    RD_VTX v[3];
    memset(v, 0, sizeof v);
    v[1].x = RD_GAME_W;
    v[2].y = RD_HEIGHT;
    v[0].base = v[1].base = v[2].base = argb;
    rd_background_plane(v);
}

/* the fog registers keep their values from frame to frame */
void rd_fog_table(const float* table) {
    int i;
    for (i = 0; i < 128; i++) {
        float f = table[i];
        rd_fog.table[i] = (float)(int)((f < 0.0f ? 0.0f : f > 1.0f ? 1.0f : f) * 255.0f + 0.5f) / 255.0f;
    }
}

void rd_fog_color(uint32_t argb) {
    rd_fog.color = argb;
}

void rd_fog_density(uint32_t reg) {
    rd_fog.density = (float)(reg >> 8 & 255) / 128.0f * ldexpf(1.0f, (int8_t)(reg & 255));
}

/* The water of the title, the staff roll and the main menu is blue. Painting it red cannot be a tint (the vertex colour only
   multiplies, and a blue texel times red is black), so the textures of the models the game marks (host_red_obj, each frame the
   model is moved) are drawn from a copy whose channels are mixed again. The copy is made once, here, whatever the back end,
   and the marks lapse a few frames after the game stops making them. */
#define RED_OBJS 16
#define RED_TEXTURES 32    /* more than one frame uses: a copy is not remade while the frame still points to it */
static const void* red_obj[RED_OBJS];
static int red_age[RED_OBJS], red_kind[RED_OBJS];

static void red_mark(const void* obj, int kind) {
    int i, free_slot = -1;
    for (i = 0; i < RED_OBJS; i++) {
        if (red_age[i] > 0 && red_obj[i] == obj) {
            red_age[i] = 3, red_kind[i] = kind;
            return;
        }
        free_slot = red_age[i] <= 0 ? i : free_slot;
    }
    if (free_slot >= 0) {
        red_obj[free_slot] = obj, red_age[free_slot] = 3, red_kind[free_slot] = kind;
    }
}

void host_red_obj(const void* obj) {
    red_mark(obj, RD_RED_WATER);
}

void host_red_logo(const void* obj) {
    red_mark(obj, RD_RED_LOGO);
}

static void red_frame(void) {
    int i;
    for (i = 0; i < RED_OBJS; i++) {
        red_age[i] -= red_age[i] > 0;
    }
}

int rd_red_obj(const void* obj) {
    int i;
    for (i = 0; i < RED_OBJS; i++) {
        if (red_age[i] > 0 && red_obj[i] == obj) {
            return red_kind[i];
        }
    }
    return 0;
}

static int red_unit(unsigned v, int bits) {
    return (int)(v * 255 / ((1u << bits) - 1));
}

/* a texel as 8-bit a, r, g, b */
static void red_decode(int format, unsigned p, int palette, int* c) {
    if (format == RD_PAL4 || format == RD_PAL8) {
        uint32_t q = rd_palette[(palette + p) & 1023];
        c[0] = q >> 24, c[1] = q >> 16 & 255, c[2] = q >> 8 & 255, c[3] = q & 255;
    } else if (format == RD_ARGB1555) {
        c[0] = p & 0x8000 ? 255 : 0, c[1] = red_unit(p >> 10 & 31, 5), c[2] = red_unit(p >> 5 & 31, 5), c[3] = red_unit(p & 31, 5);
    } else if (format == RD_RGB565) {
        c[0] = 255, c[1] = red_unit(p >> 11, 5), c[2] = red_unit(p >> 5 & 63, 6), c[3] = red_unit(p & 31, 5);
    } else {
        c[0] = red_unit(p >> 12, 4), c[1] = red_unit(p >> 8 & 15, 4), c[2] = red_unit(p >> 4 & 15, 4), c[3] = red_unit(p & 15, 4);
    }
}

static unsigned red_encode(int format, const int* c) {
    switch (format) {
    case RD_ARGB1555:
        return (c[0] >= 128 ? 0x8000u : 0) | ((unsigned)(c[1] * 31 + 127) / 255) << 10 | ((unsigned)(c[2] * 31 + 127) / 255) << 5 |
               (unsigned)(c[3] * 31 + 127) / 255;
    case RD_RGB565:
        return ((unsigned)(c[1] * 31 + 127) / 255) << 11 | ((unsigned)(c[2] * 63 + 127) / 255) << 5 | (unsigned)(c[3] * 31 + 127) / 255;
    default:
        return ((unsigned)(c[0] * 15 + 127) / 255) << 12 | ((unsigned)(c[1] * 15 + 127) / 255) << 8 |
               ((unsigned)(c[2] * 15 + 127) / 255) << 4 | (unsigned)(c[3] * 15 + 127) / 255;
    }
}

/* the water: the texture's blue is almost always full, and the picture is in its green and blue */
static void red_water(int* c) {
    float g = c[2] / 255.0f, b = c[3] / 255.0f, lit = 0.4f * b + 0.6f * g, out[3];
    int i;
    lit = lit < 0.0f ? 0.0f : lit > 1.0f ? 1.0f : lit;
    /* dark troughs and bright crests of a deep red, whose highlights lean a little towards pink */
    out[0] = powf(lit, 1.3f);
    out[1] = 0.01f + 0.22f * powf(lit, 6.0f);
    out[2] = 0.015f + 0.17f * powf(lit, 5.0f);
    for (i = 0; i < 3; i++) {
        c[1 + i] = (int)(255.0f * (out[i] < 0.0f ? 0.0f : out[i] > 1.0f ? 1.0f : out[i]) + 0.5f);
    }
}

/* the logo: only what is blue (a bevel, a ring, the violet inside a letter) turns red, red and blue swapped and the green lowered; the
   yellow, the magenta, the white and the black stay */
void rd_red_face(float* rgb) {
    float r = rgb[0], g = rgb[1], b = rgb[2], w = (b - (r > g * 0.9f ? r : g * 0.9f) - 0.04f) / 0.25f;
    w = w < 0.0f ? 0.0f : w > 1.0f ? 1.0f : w;
    rgb[0] = r + w * (b - r), rgb[1] = g + w * (0.45f * g - g), rgb[2] = b + w * (r - b);
}

static void red_logo(int* c) {
    float rgb[3];
    int i;
    for (i = 0; i < 3; i++) {
        rgb[i] = c[1 + i] / 255.0f;
    }
    rd_red_face(rgb);
    for (i = 0; i < 3; i++) {
        c[1 + i] = (int)(255.0f * (rgb[i] < 0.0f ? 0.0f : rgb[i] > 1.0f ? 1.0f : rgb[i]) + 0.5f);
    }
}

typedef struct {
    const RD_TEXTURE* src;
    int palette, kind;
    uint32_t serial, palette_serial;
    size_t room;
    uint16_t* buf;
    RD_TEXTURE tex;
} RED_TEXTURE;
static RED_TEXTURE red_tex[RED_TEXTURES];

const RD_TEXTURE* rd_red_texture(const RD_TEXTURE* t, int palette, int kind) {
    static int next;
    static uint32_t stamp = 0x40000000u;
    RED_TEXTURE* e = NULL;
    int pal = t != NULL && (t->format == RD_PAL4 || t->format == RD_PAL8), format, k, i;
    size_t total = 0;
    uint16_t* out;
    if (t == NULL || t->texels == NULL || t->unpack != NULL) {
        return t;
    }
    palette = pal ? palette : 0;
    for (i = 0; i < RED_TEXTURES && e == NULL; i++) {
        e = red_tex[i].src == t && red_tex[i].palette == palette && red_tex[i].kind == kind ? &red_tex[i] : NULL;
    }
    if (e == NULL) {
        e = &red_tex[next++ % RED_TEXTURES];
        e->src = t, e->palette = palette, e->kind = kind, e->serial = t->serial - 1;
    }
    if (e->serial == t->serial && (!pal || e->palette_serial == rd_palette_serial)) {
        return &e->tex;
    }
    format = pal ? RD_ARGB4444 : t->format;
    for (k = 0; k <= t->levels; k++) {
        int w = t->width >> k, h = t->height >> k;
        total += (size_t)(w < 1 ? 1 : w) * (h < 1 ? 1 : h);
    }
    if (e->room < total) {
        free(e->buf);
        e->buf = malloc(total * sizeof *e->buf);
        e->room = e->buf != NULL ? total : 0;
        if (e->buf == NULL) {
            e->src = NULL;
            return t;
        }
    }
    e->tex = *t;
    e->tex.texels = e->buf;
    out = e->buf;
    for (k = 0; k <= t->levels; k++) {
        int w = t->width >> k, h = t->height >> k, n, j;
        const void* from = k == 0 ? t->texels : t->mip[k];
        w = w < 1 ? 1 : w, h = h < 1 ? 1 : h, n = w * h;
        if (k > 0) {
            e->tex.mip[k] = out;
        }
        for (j = 0; j < n; j++) {
            int c[4];
            unsigned p = pal ? ((const uint8_t*)from)[j] : ((const uint16_t*)from)[j];
            red_decode(t->format, p, palette, c);
            kind == RD_RED_LOGO ? red_logo(c) : red_water(c);
            out[j] = (uint16_t)red_encode(format, c);
        }
        out += n;
    }
    e->tex.format = format;
    e->tex.twiddled = NULL;
    e->serial = t->serial, e->palette_serial = rd_palette_serial;
    e->tex.serial = ++stamp;
    return &e->tex;
}

/* the frame's copy of s: the last one again when it is the same */
static __attribute__((section(".text.nlhot"))) int add_state(const RD_STATE* s) {
    if (rd_frame->nstates > 0 && rd_same_state(&rd_frame->states[rd_frame->nstates - 1], s)) {
        return rd_frame->nstates - 1;
    }
    if (rd_frame->nstates == RD_MAX_STATES) {
        return -1;
    }
    rd_frame->states[rd_frame->nstates] = *s;
    return rd_frame->nstates++;
}

/* set by rd_strip and rd_quad for a flat piece that covers the game's whole width: a fade, a flash, a box over the
   scene. Its corners at the game's edges go to the canvas's, so it covers the sides as well */
static int edge_cover;

/* a vertex as the canvas has it: the game's x moved in, and a covering piece's edge corners out to the canvas's edge */
static void canvas_vtx(RD_VTX* d, float* gx, const RD_VTX* s) {
    *d = *s;
    d->x += RD_X0;
    *gx = s->x;
    if (edge_cover) {
        if (s->x >= -0.5f && s->x <= 0.5f) {
            d->x = 0.0f, *gx = -RD_X0;
        } else if (s->x >= RD_GAME_W - 0.5f && s->x <= RD_GAME_W + 0.5f) {
            d->x = RD_WIDTH, *gx = RD_GAME_W + RD_X0;
        }
    }
}

/* flat and from edge to edge of the game's picture */
static int covers_width(const RD_STATE* s, const RD_VTX* v, int n) {
    float lo = 1e30f, hi = -1e30f;
    int i;
    if (s->tex != NULL) {
        return 0;
    }
    for (i = 0; i < n; i++) {
        lo = v[i].x < lo ? v[i].x : lo;
        hi = v[i].x > hi ? v[i].x : hi;
    }
    return lo >= -0.5f && lo <= 0.5f && hi >= RD_GAME_W - 0.5f && hi <= RD_GAME_W + 0.5f;
}

/* A screen-facing additive light spans nearly the whole picture. The title maps
   its true bounds to the canvas. Other screens mirror the light at either end. */
static int light_cover(const RD_STATE* s, const RD_VTX* v, float* lo, float* hi) {
    float l = 1e30f, h = -1e30f;
    int i;
    if (s->tex == NULL || s->list != RD_TRANS || s->dst != RD_ONE || s->origin != RD_FRONT) {
        return 0;
    }
    for (i = 0; i < 4; i++) {
        l = v[i].x < l ? v[i].x : l, h = v[i].x > h ? v[i].x : h;
        if (v[i].z != v[0].z) {
            return 0;
        }
    }
    *lo = l, *hi = h;
    return h - l >= 600.0f && l >= -8.0f && l <= 8.0f && h >= RD_GAME_W - 8.0f && h <= RD_GAME_W + 8.0f;
}

/* A wallpaper is tiles of one repeating texture on a plane facing the screen (the OPTION MODE's: six squares of 250
   pixels, u and v each one apart), laid past the game's edges as far as the game's 640 needed. A tile at the game's
   left or right edge gets one more beside it, the same picture, if that lands in the canvas's sides (its vertices take the edge's own
   colours, the game's shading, row by row, not the far side's): the pattern goes
   on, and where a tile is already there, the same pixels are drawn over it. Not the pictures the game clamps (its
   sprites and art: uv_mode 1 and 2) */
static int wallpaper_tile(const RD_STATE* s, const RD_VTX* v, float* w, float* left) {
    float lo = 1e30f, hi = -1e30f, ulo = 1e30f, uhi = -1e30f, vlo = 1e30f, vhi = -1e30f;
    int i;
    if (s->tex == NULL || (s->uv_mode & 3) != 0 || s->origin != RD_FRONT) {
        return 0;
    }
    for (i = 0; i < 4; i++) {
        lo = v[i].x < lo ? v[i].x : lo, hi = v[i].x > hi ? v[i].x : hi;
        ulo = v[i].u < ulo ? v[i].u : ulo, uhi = v[i].u > uhi ? v[i].u : uhi;
        vlo = v[i].v < vlo ? v[i].v : vlo, vhi = v[i].v > vhi ? v[i].v : vhi;
        if (v[i].z != v[0].z) {
            return 0;
        }
    }
    *w = hi - lo, *left = lo;
    return *w >= 100.0f && uhi - ulo > 0.99f && uhi - ulo < 1.01f && vhi - vlo > 0.99f && vhi - vlo < 1.01f;
}

int rd_hud_skip;    /* 1: rd_hud_obj leaves the model drawn now: host_side_shift moved it, or it is the clock's (host_hud_stay) */
int rd_hud_force;   /* 1: rd_hud_dx (signed) moves every triangle, as a string of text does */
static int hud_mark[RD_LISTS];

/* The wide HUD moves a whole model (one work of the front list): rd_hud_obj(1) marks where its triangles begin, and
   rd_hud_obj(0) moves the ones since by rd_hud_dx outwards if all of them lie on one side of the picture's middle;
   a model across the middle (the timer, a banner) stays. Drawing only */
void rd_hud_obj(int begin) {
    int l, k, j;
    float lo = 1e30f, hi = -1e30f;
    int skip = rd_hud_skip;
    if (begin) {
        rd_hud_skip = 0;
    }
    if (rd_hud_dx == 0 || rd_hud_force || (!begin && skip)) {
        return;
    }
    if (begin) {
        for (l = 0; l < RD_LISTS; l++) {
            hud_mark[l] = rd_frame->ntris[l];
        }
        return;
    }
    for (l = 0; l < RD_LISTS; l++) {
        for (k = hud_mark[l]; k < rd_frame->ntris[l]; k++) {
            for (j = 0; j < 3; j++) {
                float x = rd_frame->tris[l][k].gx[j];
                lo = x < lo ? x : lo, hi = x > hi ? x : hi;
            }
        }
    }
    {
        if (hi < lo) {
            return;
        }
        if (hi <= RD_GAME_W / 2 || lo >= RD_GAME_W / 2) {
            /* all on one side: it moves. The clock's digits are such models too and say so themselves: a nearly
               empty vital bar is as small and stands as near the middle, so neither size nor place tells them apart */
            float dx = hi <= RD_GAME_W / 2 ? -(float)rd_hud_dx : (float)rd_hud_dx;
            for (l = 0; l < RD_LISTS; l++) {
                for (k = hud_mark[l]; k < rd_frame->ntris[l]; k++) {
                    for (j = 0; j < 3; j++) {
                        rd_frame->tris[l][k].gx[j] += dx;
                        rd_frame->tris[l][k].v[j].x += dx;
                    }
                }
            }
            return;
        }
        {
            /* a model with a triangle over the middle is one piece (the timer, a banner): it stays, unless it is at the
               bottom, where the gauges' model has both sides' pieces */
            int piece = 0;
            for (l = 0; l < RD_LISTS && !piece; l++) {
                for (k = hud_mark[l]; k < rd_frame->ntris[l] && !piece; k++) {
                    const RD_TRI* t = &rd_frame->tris[l][k];
                    float tlo = t->gx[0], thi = t->gx[0];
                    for (j = 1; j < 3; j++) {
                        tlo = t->gx[j] < tlo ? t->gx[j] : tlo, thi = t->gx[j] > thi ? t->gx[j] : thi;
                    }
                    piece = tlo <= 330.0f && thi >= 310.0f && thi - tlo < 250.0f && t->v[0].y > 100.0f && t->v[0].y < 380.0f;
                }
            }
            if (piece) {
                return;
            }
        }
        /* across the middle: one model for both sides (the gauges, the bars' frame): each triangle on its own, but
           what is the timer's (the top, between 285 and 355) stays */
        for (l = 0; l < RD_LISTS; l++) {
            for (k = hud_mark[l]; k < rd_frame->ntris[l]; k++) {
                RD_TRI* t = &rd_frame->tris[l][k];
                float tlo = t->gx[0], thi = t->gx[0], dx = 0.0f;
                float zl = (t->v[0].y + t->v[1].y + t->v[2].y) < 210.0f ? 285.0f : (float)RD_GAME_W / 2;
                float zh = zl < 300.0f ? 355.0f : (float)RD_GAME_W / 2;
                for (j = 1; j < 3; j++) {
                    tlo = t->gx[j] < tlo ? t->gx[j] : tlo, thi = t->gx[j] > thi ? t->gx[j] : thi;
                }
                if (thi <= zl) {
                    dx = -(float)rd_hud_dx;
                } else if (tlo >= zh) {
                    dx = (float)rd_hud_dx;
                }
                for (j = 0; j < 3; j++) {
                    t->gx[j] += dx;
                    t->v[j].x += dx;
                }
            }
        }
    }
}

int rd_hud_dx;   /* the wide HUD's shift in game pixels, 0 when off (set by the host around the HUD's drawing) */

static int add_tri_whole(int list, int state, const RD_VTX* a, const RD_VTX* b, const RD_VTX* c, int share, int stays, int culled);

/* The stage's extra draws (port/game/stage_wide.c) may only land between these game x: the sides, never the 4:3
   picture. A triangle across a limit is cut there: x, 1/w and colours along the edge, u and v as u/w and v/w */
float rd_clip_lo = -1e30f, rd_clip_hi = 1e30f;
float rd_clip_z = 1.0f;     /* what a clipped draw's 1/w is scaled by: below 1 it lies behind what is drawn there already */

static RD_VTX clip_cut(const RD_VTX* p, const RD_VTX* q, float x) {
    float t = (x - p->x) / (q->x - p->x), z = p->z + t * (q->z - p->z);
    RD_VTX r;
    uint32_t* d = &r.base;
    int k, ch;
    r.x = x;
    r.y = p->y + t * (q->y - p->y);
    r.z = z;
    r.u = z != 0.0f ? (p->u * p->z + t * (q->u * q->z - p->u * p->z)) / z : p->u;
    r.v = z != 0.0f ? (p->v * p->z + t * (q->v * q->z - p->v * p->z)) / z : p->v;
    for (k = 0; k < 2; k++) {
        uint32_t a = k ? p->offset : p->base, b = k ? q->offset : q->base, o = 0;
        for (ch = 0; ch < 32; ch += 8) {
            float ca = (float)(a >> ch & 255), cb = (float)(b >> ch & 255);
            o |= (uint32_t)(ca + t * (cb - ca) + 0.5f) << ch;
        }
        *d = o;
        d = &r.offset;
    }
    return r;
}

static int add_tri(int list, int state, const RD_VTX* a, const RD_VTX* b, const RD_VTX* c, int share, int stays, int culled) {
    RD_VTX poly[2][8];
    const RD_VTX* in[3] = { a, b, c };
    int n = 3, k, i, from = 0, ok = 0;
    if (rd_clip_lo < -1e29f && rd_clip_hi > 1e29f) {
        return add_tri_whole(list, state, a, b, c, share, stays, culled);
    }
    for (i = 0; i < 3; i++) {
        poly[0][i] = *in[i];
    }
    for (k = 0; k < 2 && n > 0; k++) {     /* x >= lo, then x <= hi */
        float lim = k == 0 ? rd_clip_lo : rd_clip_hi, sgn = k == 0 ? 1.0f : -1.0f;
        int m = 0;
        for (i = 0; i < n; i++) {
            const RD_VTX *p = &poly[from][i], *q = &poly[from][(i + 1) % n];
            int pin = sgn * (p->x - lim) >= 0.0f, qin = sgn * (q->x - lim) >= 0.0f;
            if (pin) {
                poly[1 - from][m++] = *p;
            }
            if (pin != qin) {
                poly[1 - from][m++] = clip_cut(p, q, lim);
            }
        }
        from = 1 - from;
        n = m;
    }
    for (i = 1; i + 1 < n; i++) {
        RD_VTX v0 = poly[from][0], v1 = poly[from][i], v2 = poly[from][i + 1];
        if (rd_frame->nstates > state && rd_frame->states[state].flat) {
            v0.base = v1.base = v2.base = c->base, v0.offset = v1.offset = v2.offset = c->offset;
        }
        v0.z *= rd_clip_z, v1.z *= rd_clip_z, v2.z *= rd_clip_z;
        ok |= add_tri_whole(list, state, &v0, &v1, &v2, 0, 0, 0);
    }
    return ok;
}

static int add_tri_whole(int list, int state, const RD_VTX* a, const RD_VTX* b, const RD_VTX* c, int share, int stays, int culled) {
    RD_TRI* t;
    int i = rd_frame->ntris[list];
    if (i >= rd_frame->room[list]) {
#ifdef RD_SHARED_POOL
        if (!grow_part(rd_frame, list)) {
            rd_frame->dropped++;
            return 0;
        }
#else
        return 0;
#endif
    }
    t = &rd_frame->tris[list][rd_frame->ntris[list]++];
    host_lines_new(t, sizeof *t, rd_frame->tris[list] + rd_frame->room[list]);
    HOST_WRITTEN(HOST_W_TRIS, sizeof *t);
    t->state = (uint16_t)state;
    t->share = (uint8_t)share;
    t->stays = (uint8_t)stays;
    if (rd_hud_force && rd_hud_dx != 0) {
        /* a string of the wide HUD's text: every triangle of it moves by rd_hud_dx (signed) */
        RD_VTX va = *a, vb = *b, vc = *c;
        va.x += (float)rd_hud_dx, vb.x += (float)rd_hud_dx, vc.x += (float)rd_hud_dx;
        canvas_vtx(&t->v[0], &t->gx[0], &va);
        canvas_vtx(&t->v[1], &t->gx[1], &vb);
        canvas_vtx(&t->v[2], &t->gx[2], &vc);
        return 1;
    }
    canvas_vtx(&t->v[0], &t->gx[0], a);
    canvas_vtx(&t->v[1], &t->gx[1], b);
    canvas_vtx(&t->v[2], &t->gx[2], c);
    (void)culled;   /* the 3DS finds it again with the triangle's info, as its lists are built */
    return 1;
}

int rd_discard;

/* the back ends' area, from the same corners in the same order: in floats where doubles are library calls (the
   PSP's FPU has none) */
typedef double RD_AREA;

static RD_AREA area(const RD_VTX* a, const RD_VTX* b, const RD_VTX* c) {
    return ((RD_AREA)b->x - a->x) * ((RD_AREA)c->y - a->y) - ((RD_AREA)b->y - a->y) * ((RD_AREA)c->x - a->x);
}

static int tiny(RD_AREA d) {
    return (d < 0 ? -d : d) < (RD_AREA)RD_CULL_VAL;
}


/* set while a model is drawn turned over (the stage's side fill): its faces wind the other way, so the culling's
   two directions swap (2: a copy seen from both sides, nothing is culled) */
int rd_mirror;


/* The title's two scrolling water meshes are mipmapped and fogged. They share an
   open end just outside the original picture. Widen both together so the opening
   stays offscreen. Patching the gap with another additive layer lights the edge
   twice. The light above them has its own fractional bounds, inset from 0..640. */
static int title_background(const RD_STATE* s, const RD_VTX* v, int n, float* left, float* right) {
    if (s->origin != RD_FRONT || s->tex == NULL) {
        return 0;
    }
    if (n == 4 && light_cover(s, v, left, right)) {
        return 1;
    }
    *left = 0.0f;
    *right = RD_GAME_W;
    return s->fog == RD_FOG_TABLE && s->tex->levels > 0 && s->zwrite &&
           ((s->list == RD_OPAQUE && s->src == RD_ONE && s->dst == RD_ZERO) ||
            (s->list == RD_TRANS && s->src == RD_SRC_ALPHA && s->dst == RD_ONE));
}

void rd_strip(const RD_STATE* s, const RD_VTX* v, int n) {
    int st, i, added = 0;
    RD_STATE mirrored_state;
    float left, right;
    if (rd_discard) {
        return;
    }
    if (RD_X0 != 0 && fill_frames > 0 && fill_title && n >= 3 && n <= 64 && title_background(s, v, n, &left, &right)) {
        RD_STATE scene = *s;
        RD_VTX wide[64];
        float scale = RD_WIDTH / (right - left);
        /* Sample the sloped surfaces at the same positions as their depth buffer.
           The arcade HUD grid otherwise drops pixels along their shared edges. */
        scene.origin = RD_SCENE;
        for (i = 0; i < n; i++) {
            wide[i] = v[i];
            wide[i].x = (v[i].x - left) * scale - RD_X0;
        }
        rd_strip(&scene, wide, n);
        return;
    }
    if (rd_mirror && s->cull >= 2) {
        mirrored_state = *s;
        mirrored_state.cull = (uint8_t)(rd_mirror == 2 ? 0 : 5 - s->cull);
        s = &mirrored_state;
    }
    if ((st = add_state(s)) < 0) {
        return;
    }
    {
        static int again;
        float w, lo;
        if (RD_X0 != 0 && !again && n == 4 && wallpaper_tile(s, v, &w, &lo)) {
            RD_VTX t[4];
            int k;
            again = 1;
            for (k = 0; k < 2; k++) {
                if (k == 0 ? lo <= 0.5f && lo > -RD_X0 : lo + w >= RD_GAME_W - 0.5f && lo + w < RD_GAME_W + RD_X0) {
                    memcpy(t, v, sizeof t);
                    for (i = 0; i < 4; i++) {
                        int j;
                        t[i].x += k == 0 ? -w : w;
                        /* the tile's colours are the game's shading (darker towards the picture's edge, baked in the vertices): the copy
                           beyond the edge goes on with the edge's own colours, row by row, not with the far side's as a plain copy would */
                        for (j = 0; j < 4; j++) {
                            float ex = k == 0 ? lo : lo + w, dy = v[j].y - v[i].y;
                            if (v[j].x > ex - 0.5f && v[j].x < ex + 0.5f && dy > -0.5f && dy < 0.5f) {
                                t[i].base = v[j].base, t[i].offset = v[j].offset;
                                break;
                            }
                        }
                    }
                    rd_strip(s, t, 4);
                }
            }
            again = 0;
        }
    }
    {
        /* The title band of the option pages is two flat bars: a light one whose left end is cut slantwise a little inside the picture's
           left edge, and a darker one that ends square a little inside the right edge. Each gets a flat piece of its own colour out to the
           canvas's side (behind the bar, from its end past the cut), so that the ends don't show the wall through. The tiles go on above */
        static int band;
        float x0 = 1e30f, x1 = 1e30f, hi = -1e30f, y0 = 1e30f, y1 = -1e30f;
        if (RD_X0 != 0 && !band && n == 4 && s->tex == NULL && s->origin == RD_FRONT && s->list == 0) {
            for (i = 0; i < 4; i++) {
                y0 = v[i].y < y0 ? v[i].y : y0, y1 = v[i].y > y1 ? v[i].y : y1;
                hi = v[i].x > hi ? v[i].x : hi;
                if (v[i].x < x0) {
                    x1 = x0, x0 = v[i].x;
                } else if (v[i].x < x1) {
                    x1 = v[i].x;
                }
            }
            /* the band is of every page's own colour (the OPTION MODE's, the memory card's, the training menu's...): by its place and size */
            if (y0 > 60.0f && y0 < 80.0f && y1 - y0 > 19.0f && y1 - y0 < 27.0f &&
                ((x0 < -40.0f && x0 > -90.0f) || (hi > RD_GAME_W && hi < RD_WIDTH - RD_X0 + 120.0f))) {
                RD_VTX t[4];
                RD_STATE ns = *s;
                int left = x0 < -40.0f && x0 > -90.0f;
                float xa = left ? (float)-RD_X0 - 2.0f : hi - 2.0f, xb = left ? x1 + 40.0f : (float)RD_WIDTH - RD_X0 + 2.0f;
                band = 1;
                ns.cull = 0;
                for (i = 0; i < 4; i++) {
                    t[i] = v[0];
                    t[i].x = i < 2 ? xa : xb;
                    t[i].y = (i & 1) ? y1 : y0;
                }
                rd_strip(&ns, t, 4);
                band = 0;
            }
        }
    }
    {
        static int mirrored;
        float lo, hi;
        if (RD_X0 != 0 && !mirrored && n == 4 && light_cover(s, v, &lo, &hi)) {
            RD_VTX t[4];
            int k, i2;
            mirrored = 1;
            for (k = 0; k < 2; k++) {
                for (i2 = 0; i2 < 4; i2++) {
                    t[i2 ^ 1] = v[i2];      /* swapped in pairs: the mirror faces the other way */
                    t[i2 ^ 1].x = k == 0 ? 2 * lo - v[i2].x : 2 * hi - v[i2].x;
                }
                {
                    /* only beside the picture: none of its columns is touched */
                    float lo0 = rd_clip_lo, hi0 = rd_clip_hi;
                    /* in 16:9 the right copy also covers the game's last column, which the rays leave dark */
                    rd_clip_lo = k == 0 ? -1e9f : (float)RD_GAME_W - 1.0f;
                    rd_clip_hi = k == 0 ? 0.0f : 1e9f;
                    rd_strip(s, t, 4);
                    rd_clip_lo = lo0, rd_clip_hi = hi0;
                }
            }
            mirrored = 0;
        }
    }
    if (RD_X0 != 0 && fill_frames > 0 && !fill_title && s->list == 0 && s->tex != NULL && s->src == 1 && s->dst == 0 && n >= 3 && n <= 64 &&
        s->fog == 0 && rd_clip_lo < -1e29f && rd_clip_hi > 1e29f) {
        if (scenery_wide(v, n)) {
            RD_VTX t[64];
            float lo0 = rd_clip_lo, hi0 = rd_clip_hi, z0 = rd_clip_z;
            int k;
            for (k = 0; k < 2; k++) {
                for (i = 0; i < n; i++) {
                    t[i] = v[i];
                    t[i].x = 320.0f + (v[i].x - 320.0f) * 3.0f;
                }
                rd_clip_lo = k == 0 ? -1e9f : 640.0f;
                rd_clip_hi = k == 0 ? 0.0f : 1e9f;
                rd_clip_z = 0.001f;
                rd_strip(s, t, n);
            }
            rd_clip_lo = lo0, rd_clip_hi = hi0, rd_clip_z = z0;
        }
    }
    edge_cover = covers_width(s, v, n);
    for (i = 2; i < n; i++) {
        /* one winding for the whole strip */
        const RD_VTX *a = i & 1 ? &v[i - 1] : &v[i - 2], *b = i & 1 ? &v[i - 2] : &v[i - 1];
        int stays = 1;
        if (s->cull != 0) {
            RD_AREA d = area(a, b, &v[i]);
            /* every back end culls it by its winding (cull 2: area below 0, 3: above) */
            if (s->cull >= 2 && (s->cull == 2 ? d < 0 : d > 0)) {
                added = 0;
                continue;
            }
            stays = !tiny(d);
        }
        added = add_tri(s->list, st, a, b, &v[i], !added ? 0 : i & 1 ? RD_SHARE(2, 1) : RD_SHARE(0, 2), stays,
                        s->cull != 0 && !stays);
    }
}

#define quad_culled(s, a, b, c) 0

int rd_snap_x;

void rd_quad(const RD_STATE* s, const RD_VTX* v) {
    RD_VTX q[4];
    int st, first;
    if (rd_discard || (st = add_state(s)) < 0) {
        return;
    }
    edge_cover = covers_width(s, v, 4);
    if (rd_snap_x && v[0].x == v[3].x && v[1].x == v[2].x) {
        /* each side to the first column whose centre is at or past it */
        memcpy(q, v, sizeof q);
        q[0].x = q[3].x = ceilf(v[0].x - 0.5f);
        q[1].x = q[2].x = ceilf(v[1].x - 0.5f);
        v = q;
    }
    first = add_tri(s->list, st, &v[0], &v[1], &v[2], 0, s->cull == 0, quad_culled(s, &v[0], &v[1], &v[2]));
    add_tri(s->list, st, &v[0], &v[2], &v[3], first ? RD_SHARE(0, 2) : 0, s->cull == 0, quad_culled(s, &v[0], &v[2], &v[3]));
}

int rd_gpu_tl;
int rd_gpu_tl_kinds = 7, rd_gpu_tl_max = RD_GPU_GROUPS, rd_gpu_tl_trans;
float rd_gpu_tl_trans_deep;
uint32_t rd_gpu_tl_deep_left;
int rd_gpu_tl_two_pass;
uint32_t rd_gpu_tl_two_passed;
int rd_gpu_tl_nearclip;
uint32_t rd_gpu_tl_near_left;

__attribute__((section(".text.nlhot"))) int rd_gpu_put(const float m[16], float near_w) {
    RD_GPU_PUT* p;
    if (!rd_gpu_tl || rd_discard || rd_frame->nputs == RD_GPU_PUTS) {
        return -1;
    }
    p = &rd_frame->puts[rd_frame->nputs];
    memcpy(p->m, m, sizeof p->m);
    p->near_w = near_w;
    return rd_frame->nputs++;
}

/* in words: gcc calls memcpy for a struct over 64 bytes */
static void copy_words(void* to, const void* from, size_t n) {
    uint32_t w;
    size_t i;
    for (i = 0; i < n / 4; i++) {
        memcpy(&w, (const char*)from + 4 * i, 4);
        memcpy((char*)to + 4 * i, &w, 4);
    }
}

_Static_assert(sizeof(RD_GPU_GROUP) % 4 == 0, "copied in words");

/* drawn where its list's triangles sent so far end */
__attribute__((section(".text.nlhot"))) int rd_gpu_group(int put, const RD_STATE* s, const RD_GPU_GROUP* g) {
    RD_GPU_DRAW* d;
    int st, deep = s->list == RD_TRANS && rd_gpu_tl_trans_deep > 0.0f && !(g->wlo > 0.0f && g->whi <= g->wlo * rd_gpu_tl_trans_deep);
    /* a deep translucent group is sorted whole, at one depth: the triangles it passes through would go wrong,
       but for a two-sided shell, whose back faces are behind its front ones */
    if (deep && !(rd_gpu_tl_two_pass && g->two_sided)) {
        rd_gpu_tl_deep_left++;
        return 0;
    }
    if (rd_gpu_tl_nearclip && put >= 0 && put < rd_frame->nputs && !(g->wlo >= rd_frame->puts[put].near_w)) {
        rd_gpu_tl_near_left++;
        return 0;
    }
    if (put < 0 || put >= rd_frame->nputs || rd_frame->ngroups + 1 + deep > rd_gpu_tl_max || !(rd_gpu_tl_kinds >> g->kind & 1) ||
        (rd_gpu_take != NULL && !rd_gpu_take(s, g, rd_frame->puts[put].m)) || (st = add_state(s)) < 0) {
        return 0;
    }
    d = &rd_frame->groups[rd_frame->ngroups++];
    copy_words(&d->g, g, sizeof *g);
    d->g.faces = 0;
    d->put = (uint16_t)put;
    d->state = (uint16_t)st;
    d->at = rd_frame->ntris[s->list];
    if (deep) {
        d->g.faces = 1;
        d->g.key = g->key_far;
        d[1] = d[0];
        d[1].g.faces = 2;
        d[1].g.key = g->key_near;
        rd_frame->ngroups++;
        rd_gpu_tl_two_passed++;
    }
    return 1;
}

int (*rd_gpu_take)(const RD_STATE* s, const RD_GPU_GROUP* g, const float m[16]);

/* only the 3DS's and the PSP's back ends draw them */
int rd_gpu_mesh_make(const NL_MESH* m) {
    (void)m;
    return -1;
}

void rd_gpu_mesh_free(int id) {
    (void)id;
}

uint32_t rd_gpu_mesh_room(void) {
    return 0;
}
