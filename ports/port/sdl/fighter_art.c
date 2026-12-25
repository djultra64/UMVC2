/* Pictures of the Capcom vs. SNK 2 fighters for MvC2's scenes (see fighter_mods.h), made from the player's own
   files while a scene loads: nothing here is stored, and a missing file just means no picture (and no cell). */
#include "fighter_art.h"
#include "fighter_mods.h"
#include "stage_pack.h"
#include "rd.h"
#include "naomi_host.h"

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#ifdef MVC2_SDL3
#include <SDL3/SDL.h>
#endif

enum { FAC_MAX = 0x20000, TILE = 64, EDGE = 3, FAC_PARTS = 4 };

extern int nl_tex_offset;
void nlSetCommonTextureOffset(int ofs);
int nlObjPutLoadTexture(int* obj, const void* thd);

/* the same layout as player.h's NLthd (that header is the game's, not the port's) */
typedef struct {
    int16_t width, height;
    int32_t type;
    void* address;
    int32_t globl_index;
} TILE_THD;

static uint32_t spread(uint32_t v) {
    v = (v | v << 8) & 0x00ff00ff;
    v = (v | v << 4) & 0x0f0f0f0f;
    v = (v | v << 2) & 0x33333333;
    return (v | v << 1) & 0x55555555;
}

/* The local face file is a table of four LZ16 offsets. */
static long fac_part(const FighterDef* def, int n, uint16_t* out, size_t cap) {
    uint8_t* raw;
    long size = host_fighter_file_size(def->id, def->face_file), got;
    uint32_t off[FAC_PARTS + 1];
    long r = -1;
    int i;
    if (!out || !cap || n < 0 || n >= FAC_PARTS || size < 16 || size > FAC_MAX) {
        return -1;
    }
    raw = malloc((size_t)size);
    if (raw == NULL) {
        return -1;
    }
    got = host_fighter_file_read(def->id, def->face_file, raw, size);
    if (got == size) {
        memcpy(off, raw, 16);
        off[FAC_PARTS] = (uint32_t)size;
        for (i = 0; i < FAC_PARTS; i++) {
            if (off[i] < 16 || (off[i] & 1) || off[i] >= off[i + 1]) {
                break;
            }
        }
        if (i == FAC_PARTS && off[0] == 16) {
            r = stage_pack_unpack(raw + off[n], off[n + 1] - off[n], out, cap, 0);
        }
    }
    free(raw);
    return r;
}

static uint32_t word(const uint8_t* p) {
    uint32_t v;
    memcpy(&v, p, 4);
    return v;
}

enum { BODY = 256, VQ_BYTES = 0x4800 };

typedef struct { uint8_t r, g, b, a; } INK;
typedef struct { float r, g, b, a; } SAMPLE;
typedef FighterCrop CROP;

enum { GROUP = 24, STRIP = GROUP + 80, VERTEX = STRIP + 8, END = VERTEX + 4 * 32 };
typedef struct {
    const FighterDef* def;
    const FighterPortrait* layout;
    INK* body;
    uint16_t* strip;
    uint8_t* small;
    int32_t* file;
    int tile[(END + 4) / 4];
    TILE_THD thd[2];
    RD_TEXTURE icon;
    uint16_t icon_pixels[TILE * TILE];
#ifdef MVC2_SDL3
    SDL_Thread* thread;
#endif
} Art;

static Art cache[FIGHTER_EXTRA_CAPACITY];

static Art* pictures(int id) {
    Art* a = &cache[id - FIGHTER_FIRST];
#ifdef MVC2_SDL3
    if (a->thread) {
        SDL_WaitThread(a->thread, NULL);
        a->thread = NULL;
    }
#endif
    return a;
}

static void release(int id) {
    Art* a = pictures(id);
    free(a->body);
    free(a->strip);
    free(a->small);
    free(a->file);
    free(a->thd[0].address);
    memset(a, 0, sizeof *a);
}

static float unit(float v) {
    return v < 0 ? 0 : v > 1 ? 1 : v;
}

static float smooth(float v) {
    v = unit(v);
    return v * v * (3 - 2 * v);
}

static uint8_t channel(float v) {
    return v <= 0 ? 0 : v >= 255 ? 255 : (uint8_t)(v + 0.5f);
}

static float light(float r, float g, float b) {
    return 0.299f * r + 0.587f * g + 0.114f * b;
}

static uint16_t source_at(const uint16_t* tex, int x, int y) {
    return tex[spread((uint32_t)x) << 1 | spread((uint32_t)(BODY - 1 - y))];
}

/* Strengthen the ink before reduction. Ignore hidden RGB, including just outside the silhouette. */
static INK ink_at(const uint16_t* tex, int x, int y, int left) {
    uint16_t p = source_at(tex, x, y);
    float r, g, b, l, detail = 0, shade;
    int i;
    if (!(p >> 15)) {
        return (INK){ 0, 0, 0, 0 };
    }
    r = (p >> 10 & 31) * (255.0f / 31), g = (p >> 5 & 31) * (255.0f / 31), b = (p & 31) * (255.0f / 31);
    l = light(r, g, b);
    shade = 155 + 1.24f * (l - 180);
    for (i = 0; i < 4; i++) {
        int xx = x + (i == 0) - (i == 1), yy = y + (i == 2) - (i == 3);
        if ((unsigned)xx < BODY && (unsigned)yy < BODY) {
            uint16_t q = source_at(tex, xx, yy);
            if (q >> 15) {
                detail += (l - light(q >> 10 & 31, q >> 5 & 31, q & 31) * (255.0f / 31)) * 0.18f;
            } else {
                shade -= 42;
            }
        }
    }
    shade += detail < -46 ? -46 : detail > 22 ? 22 : detail;
    /* Light the forward cheek and leave the far ear in shadow. */
    if (left) x = 248 - x;
    shade -= 28 * smooth((128 - x) / 34.0f) * smooth((y - 27) / 34.0f);
    shade += 16 * smooth((x - 131) / 15.0f) * smooth((108 - y) / 18.0f);
    return (INK){ channel(shade + 1.34f * (r - l)), channel(shade + 1.34f * (g - l)),
                  channel(shade + 1.34f * (b - l)), 1 };
}

static int load_body(Art* a) {
    uint16_t* tex;
    int x, y;
    tex = malloc(BODY * BODY * sizeof(*tex));
    if (tex && fac_part(a->def, a->layout->part, tex, BODY * BODY) == BODY * BODY) {
        a->body = malloc(BODY * BODY * sizeof(*a->body));
        if (a->body) {
            for (y = 0; y < BODY; y++) {
                for (x = 0; x < BODY; x++) {
                    a->body[y * BODY + x] = ink_at(tex, x, y, a->layout->faces_left);
                }
            }
        }
    }
    free(tex);
    return a->body != NULL;
}

/* Average the covered area. At magnification use a one-texel box (bilinear). */
static SAMPLE portrait(const Art* art, const CROP* crop, int x, int y, int w, int h) {
    float dx = crop->w / w, dy = crop->h / h;
    float bw = fabsf(dx) < 1 ? 1 : fabsf(dx), bh = dy < 1 ? 1 : dy;
    float x0 = crop->x + (x + 0.5f) * dx - bw / 2, y0 = crop->y + (y + 0.5f) * dy - bh / 2;
    float x1 = x0 + bw, y1 = y0 + bh;
    SAMPLE s = { 0 };
    int ix, iy;
    for (iy = y0 < 0 ? 0 : (int)y0; iy < BODY && iy < y1; iy++) {
        float wy = (iy + 1 < y1 ? iy + 1 : y1) - (iy > y0 ? iy : y0);
        for (ix = x0 < 0 ? 0 : (int)x0; ix < BODY && ix < x1; ix++) {
            INK p = art->body[iy * BODY + ix];
            if (p.a) {
                float wx = (ix + 1 < x1 ? ix + 1 : x1) - (ix > x0 ? ix : x0);
                float a = wx * wy;
                s.r += a * p.r, s.g += a * p.g, s.b += a * p.b, s.a += a;
            }
        }
    }
    if (s.a > 0) {
        s.r /= s.a, s.g /= s.a, s.b /= s.a;
        s.a = unit(s.a / (bw * bh));
    }
    return s;
}

static uint16_t over565(SAMPLE s, uint16_t bg, int limited) {
    float a = 1 - s.a;
    int r = channel(s.r * s.a + (bg >> 11) * (255.0f / 31) * a);
    int g = channel(s.g * s.a + (bg >> 5 & 63) * (255.0f / 63) * a);
    int b = channel(s.b * s.a + (bg & 31) * (255.0f / 31) * a);
    /* The small faces use fewer tones. Leave the atlas and gauge backgrounds exact. */
    if (limited && s.a > 0) {
        g = (g * 31 + 127) / 255, b = (b * 15 + 127) / 255;
        g = g * 2 + (g >> 4), b = b * 2 + (b >> 3);
    } else {
        g = (g * 63 + 127) / 255, b = (b * 31 + 127) / 255;
    }
    return (uint16_t)((r * 31 + 127) / 255 << 11 | g << 5 | b);
}

/* The globe reads left to right, the P1 gauge right to left. Both read from the bottom. */
static void head_upright(const Art* a, uint16_t* out, int n, int edge, uint16_t ring, uint16_t ground) {
    int x, y, inner = n - 2 * edge;
    for (y = 0; y < n; y++) {
        for (x = 0; x < n; x++) {
            int u = n == TILE ? x : n - 1 - x;
            uint16_t c = ring;
            if (x >= edge && x < n - edge && y >= edge && y < n - edge) {
                SAMPLE p = portrait(a, &a->layout->head, x - edge, y - edge, inner, inner);
                c = over565(p, ground, 1);
            }
            out[spread((uint32_t)u) << 1 | spread((uint32_t)(n - 1 - y))] = c;
        }
    }
}

/* An upright, linear version of the select portrait for the PC menu renderer. */
static void icon(int id, float cx, float cy, float z, float size) {
    Art* a = pictures(id);
    static unsigned serial;
    if (!a->body || rd_discard) return;
    if (!a->icon.texels) {
        for (int y = 0; y < TILE; ++y) {
            for (int x = 0; x < TILE; ++x) {
                uint16_t p = 0xc618;
                if (x >= EDGE && y >= EDGE && x < TILE - EDGE && y < TILE - EDGE)
                    p = over565(portrait(a, &a->layout->head, x - EDGE, y - EDGE,
                                         TILE - 2 * EDGE, TILE - 2 * EDGE), 0x194a, 1);
                a->icon_pixels[y * TILE + x] = p;
            }
        }
        a->icon = (RD_TEXTURE){.width = TILE, .height = TILE, .format = RD_RGB565,
                               .texels = a->icon_pixels, .serial = ++serial};
    }
    RD_STATE state = {.list = RD_TRANS, .depth = RD_GEQUAL, .src = RD_SRC_ALPHA, .dst = RD_INV_SRC_ALPHA,
                      .shading = RD_MODULATE_ALPHA, .bilinear = 1, .fog = RD_FOG_NONE, .uv_mode = 3,
                      .origin = RD_SCENE, .tex = &a->icon};
    RD_VTX v[4];
    for (int i = 0; i < 4; ++i) {
        float u = i == 1 || i == 2, down = i >= 2;
        v[i] = (RD_VTX){cx - RD_X0 + (u - .5f) * size, cy + (down - .5f) * size,
                        1 / z, u, down, 0xffffffff, 0};
    }
    rd_quad(&state, v);
}

static uint16_t* tile_texture(const Art* a, uint16_t edge) {
    uint16_t* out = a->body ? malloc(TILE * TILE * sizeof(*out)) : NULL;
    if (out) {
        head_upright(a, out, TILE, EDGE, edge, 0xffff);   /* the model shades white to grey */
    }
    return out;
}

/* One 64x256 strip copied as four twiddled squares. */
static uint16_t* strip_make(const Art* a) {
    uint16_t* strip = malloc(64 * BODY * sizeof(*strip));
    int x, y;
    if (!strip) return NULL;
    for (y = 0; y < BODY; y++) {
        for (x = 0; x < 64; x++) {
            size_t i = (size_t)(y / 64) * 4096 + (spread((uint32_t)x) << 1 | spread((uint32_t)y & 63));
            strip[i] = over565(portrait(a, &a->layout->card, x, BODY - 1 - y, 64, BODY), 0xffff, 1);
        }
    }
    return strip;
}

/* The strip, copied as four twiddled squares on each visit. */
static void face(int id, uint8_t* tex, int q) {
    const uint16_t* strip;
    int y;
    if (tex == NULL || (unsigned)q >= 4 || !(strip = pictures(id)->strip)) {
        return;
    }
    for (y = 0; y < BODY; y += 64) {
        size_t i = spread((uint32_t)(q * 64)) << 1 | spread((uint32_t)y);
        memcpy(tex + 2 * i, strip + y * 64, 64 * 64 * 2);
    }
}

/* ---- vector-quantised pictures: the game's 256x256 ARGB1555 pictures are a codebook of 256 2x2 blocks (2048 bytes) and
   a twiddled 128x128 table of indices, 0x4800 bytes in all ---- */

enum { DIM = 16 };

static uint32_t rng(uint32_t* seed) {
    *seed = *seed * 1664525u + 1013904223u;
    return *seed >> 8;
}

/* Match channel weights without losing RGB565's low green bit. */
static void chan_of(uint16_t p, int is1555, uint8_t* c) {
    if (is1555) {
        c[0] = (uint8_t)(p >> 10 & 31), c[1] = (uint8_t)(p >> 5 & 31), c[2] = (uint8_t)(p & 31), c[3] = (uint8_t)(p >> 15 ? 31 : 0);
    } else {
        c[0] = (uint8_t)(p >> 10 & 62), c[1] = (uint8_t)(p >> 5 & 63), c[2] = (uint8_t)((p & 31) * 2), c[3] = 31;
    }
}

static uint16_t texel_of(const uint8_t* c, int is1555) {
    if (is1555) {
        return (uint16_t)((c[3] >= 16 ? 0x8000 : 0) | c[0] << 10 | c[1] << 5 | c[2]);
    }
    return (uint16_t)((c[0] + 1) / 2 << 11 | c[1] << 5 | (c[2] + 1) / 2);
}

/* k-means over the n x n picture's 2x2 blocks into the game's VQ form (2048 bytes of 256 codes, then the twiddled table
   of (n/2)^2 indices); transparent texels count as such, so edges stay clean. 1 when it worked. */
static int vq_encode(const uint16_t* lin, int n, int is1555, uint8_t* out) {
    int h = n / 2, blocks = h * h;
    uint8_t* v = malloc((size_t)blocks * DIM);
    uint8_t* idx = malloc((size_t)blocks);
    int* near_d = malloc((size_t)blocks * sizeof(int));
    int* sum = calloc(256 * DIM, sizeof(int));
    int* cnt = calloc(256, sizeof(int));
    uint8_t code[256][DIM];
    int bx, by, k, c, d, it, ok = 0;
    if (!v || !idx || !near_d || !sum || !cnt) {
        goto done;
    }
    for (by = 0; by < h; by++) {
        for (bx = 0; bx < h; bx++) {
            uint8_t* b = v + (size_t)(by * h + bx) * DIM;
            for (k = 0; k < 4; k++) {
                chan_of(lin[(by * 2 + (k & 1)) * n + bx * 2 + (k >> 1)], is1555, b + k * 4);
            }
        }
    }
    /* Weight RGB565 seeds by squared error so the broad gradients get codes too.
       Keep the farthest-block rule for the standing sprite. */
    uint32_t seed = 12345;
    memcpy(code[0], v + (size_t)(rng(&seed) % (uint32_t)blocks) * DIM, DIM);
    for (c = 0; c < blocks; c++) {
        near_d[c] = 1 << 30;
    }
    for (k = 1; k < 256; k++) {
        int best = 0, bd = -1;
        uint32_t total = 0;
        for (c = 0; c < blocks; c++) {
            int dist = 0;
            for (d = 0; d < DIM; d++) {
                int e = v[(size_t)c * DIM + d] - code[k - 1][d];
                dist += e * e;
            }
            if (dist < near_d[c]) {
                near_d[c] = dist;
            }
            if (!is1555) {
                total += (uint32_t)near_d[c];
            } else if (near_d[c] > bd) {
                bd = near_d[c], best = c;
            }
        }
        if (total) {
            int pick = (int)(((uint64_t)rng(&seed) * total) >> 24);
            for (best = 0; best < blocks - 1 && pick >= near_d[best]; best++) {
                pick -= near_d[best];
            }
        }
        memcpy(code[k], v + (size_t)best * DIM, DIM);
    }
    for (it = 0; it < 4; it++) {
        memset(sum, 0, 256 * DIM * sizeof(int));
        memset(cnt, 0, 256 * sizeof(int));
        for (c = 0; c < blocks; c++) {
            int best = 0, bd = 1 << 30;
            for (k = 0; k < 256; k++) {
                int dist = 0;
                for (d = 0; d < DIM && dist < bd; d++) {
                    int e = v[(size_t)c * DIM + d] - code[k][d];
                    dist += e * e;
                }
                if (dist < bd) {
                    bd = dist, best = k;
                }
            }
            idx[c] = (uint8_t)best;
            cnt[best]++;
            for (d = 0; d < DIM; d++) {
                sum[best * DIM + d] += v[(size_t)c * DIM + d];
            }
        }
        for (k = 0; k < 256; k++) {
            for (d = 0; cnt[k] && d < DIM; d++) {
                code[k][d] = (uint8_t)((sum[k * DIM + d] + cnt[k] / 2) / cnt[k]);
            }
        }
    }
    for (k = 0; k < 256; k++) {
        for (d = 0; d < 4; d++) {
            uint16_t p = texel_of(code[k] + d * 4, is1555);
            memcpy(out + k * 8 + d * 2, &p, 2);
        }
    }
    for (by = 0; by < h; by++) {
        for (bx = 0; bx < h; bx++) {
            out[2048 + (spread((uint32_t)by) | spread((uint32_t)bx) << 1)] = idx[by * h + bx];
        }
    }
    ok = 1;
done:
    free(v), free(idx), free(near_d), free(sum), free(cnt);
    return ok;
}

/* ---- the select's standing figure: the first frame of his stance, drawn from the profile's sprite and animation files the way MvC2's pictures are: its sprite pixel for pixel, the origin of the sprite
   on the shared baseline at (128, 211). ---- */

enum { CANVAS_W = 640, CANVAS_H = 512, ORG_X = 320, ORG_Y = 400, PIC_OX = 128, PIC_OY = 211 };

static uint32_t rd32(const uint8_t* p, size_t size, size_t at) {
    uint32_t v = 0;
    if (at <= size && size - at >= 4) {
        memcpy(&v, p + at, 4);
    }
    return v;
}

static int rd16s(const uint8_t* p, size_t size, size_t at) {
    int16_t v = 0;
    if (at <= size && size - at >= 2) {
        memcpy(&v, p + at, 2);
    }
    return v;
}

/* a cell's 4-bit pixels: the file's byte LZ (a flag byte, then per bit a literal byte or a copy: high nibble + 1 back, low
   nibble + 2 long). n bytes into out; 1 when it all came out. */
static int unpack_cell(const uint8_t* d, size_t size, size_t at, uint8_t* out, size_t n) {
    size_t o = 0;
    unsigned flags = 0, bit = 0;
    while (o < n) {
        if (!bit) {
            if (at >= size) {
                return 0;
            }
            flags = d[at++], bit = 0x80;
        }
        if (at >= size) {
            return 0;
        }
        if (flags & bit) {
            size_t back = (size_t)(d[at] >> 4) + 1, len = (size_t)(d[at] & 15) + 2;
            at++;
            if (back > o) {
                return 0;
            }
            for (; len && o < n; len--, o++) {
                out[o] = out[o - back];
            }
        } else {
            out[o++] = d[at++];
        }
        bit >>= 1;
    }
    return 1;
}

/* sprite number `no`, colour line 0 of his first colour, into a 640x512 ARGB1555 canvas; 1 when it was all there */
static int draw_sprite(const uint8_t* pak, size_t size, uint32_t no, uint16_t* canvas) {
    uint32_t c0 = rd32(pak, size, 0), s0 = rd32(pak, size, 4), p0 = rd32(pak, size, 8), so, n, k;
    int x = 0, y = 0;
    uint8_t* tex = malloc(16 * 8 * 16 * 8 / 2);
    int ok = 0;
    if (tex == NULL || c0 >= size || s0 >= size || p0 >= size || no >= rd32(pak, size, s0) / 4) {
        goto done;
    }
    so = s0 + rd32(pak, size, s0 + (size_t)no * 4);
    n = (uint32_t)rd16s(pak, size, so) & 0xffff;
    if (so >= size || n == 0 || n > 64) {
        goto done;
    }
    for (k = 0; k < n; k++) {
        size_t at = (size_t)so + 2 + (size_t)k * 8;
        unsigned attr = (unsigned)rd16s(pak, size, at + 4) & 0xffff, cell = (unsigned)rd16s(pak, size, at + 6) & 0xffff;
        size_t q;
        int fw, fh, w, h, b, blocks, m, i, line = (int)(attr & 0x3ff) >> 4;
        size_t used = 0;
        x -= rd16s(pak, size, at), y -= rd16s(pak, size, at + 2);
        if (at + 8 > size || cell >= rd32(pak, size, c0) / 4) {
            goto done;
        }
        q = (size_t)c0 + rd32(pak, size, c0 + (size_t)cell * 4);
        if (q + 4 > size) {
            goto done;
        }
        fw = pak[q], fh = pak[q + 1], w = pak[q + 2] * 8, h = pak[q + 3] * 8;
        if (w == 0 || h == 0 || w > 128 || h > 128 || line > 40 || !unpack_cell(pak, size, q + 4, tex, (size_t)w * h / 2)) {
            goto done;
        }
        b = w < h ? w : h, blocks = w * h / (b * b);
        for (m = 0; m < blocks; m++) {
            int bx = w >= h ? m * b : 0, by = w >= h ? 0 : m * b;
            for (i = 0; i < b * b; i++) {
                size_t t = used + (size_t)i;
                unsigned v = tex[t >> 1] >> (4 * (t & 1)) & 15;
                int X, Y;
                uint16_t col, raw;
                /* texel i of a b x b block: the even bits of i are y, the odd bits x (the same twiddle as the textures') */
                int tx = 0, ty = 0, bit;
                for (bit = 0; bit < 7; bit++) {
                    ty |= (i >> (2 * bit) & 1) << bit, tx |= (i >> (2 * bit + 1) & 1) << bit;
                }
                if (v == 0) {
                    continue;
                }
                X = bx + tx, Y = by + ty;
                if (attr & 0x8000) {
                    X = fw * 8 - 1 - X;
                }
                if (attr & 0x4000) {
                    Y = fh * 8 - 1 - Y;
                }
                X += x + ORG_X, Y += y + ORG_Y;
                if (X < 0 || X >= CANVAS_W || Y < 0 || Y >= CANVAS_H) {
                    continue;
                }
                raw = (uint16_t)rd16s(pak, size, (size_t)p0 + ((size_t)line * 16 + v) * 2);
                col = (uint16_t)(0x8000 | (raw & 0x7fff));
                canvas[Y * CANVAS_W + X] = col;
            }
            used += (size_t)b * b;
        }
    }
    ok = 1;
done:
    free(tex);
    return ok;
}

/* sprite number of the first picture of animation 0 of the first group of his animation file, or -1 */
static long stance_sprite(const uint8_t* tbl, size_t size, size_t* frame) {
    uint32_t head = rd32(tbl, size, 0), grp, anim;
    int f;
    if (head == 0 || head >= size) {
        return -1;
    }
    grp = rd32(tbl, size, head);
    anim = grp && grp < size ? rd32(tbl, size, grp) : 0;
    for (f = 0; anim && f < 32; f++) {
        int no = rd16s(tbl, size, (size_t)anim + (size_t)f * 20 + 4);
        if ((size_t)anim + (size_t)(f + 1) * 20 > size) {
            return -1;
        }
        if (no >= 0) {
            *frame = (size_t)anim + (size_t)f * 20;
            return no;
        }
    }
    return -1;
}

/* the sprite in the 256x256 ARGB1555 picture, upside down as the game's pictures are, scaled down (box filter) only as much
   as it takes to stay inside: x within the picture, up to the top, down to its bottom edge */
static void stance_picture(const uint16_t* canvas, uint16_t* lin) {
    int x, y, x0 = CANVAS_W, x1 = -1, y0 = CANVAS_H, y1 = -1;
    float k = 1.0f;
    for (y = 0; y < CANVAS_H; y++) {
        for (x = 0; x < CANVAS_W; x++) {
            if (canvas[y * CANVAS_W + x] >> 15) {
                x0 = x < x0 ? x : x0, x1 = x > x1 ? x : x1, y0 = y < y0 ? y : y0, y1 = y > y1 ? y : y1;
            }
        }
    }
    if (x1 < 0) {
        return;
    }
    {
        float left = (float)(ORG_X - x0 + 1), right = (float)(x1 + 1 - ORG_X), up = (float)(ORG_Y - y0 + 1), down = (float)(y1 + 1 - ORG_Y);
        if (left > PIC_OX) {
            k = PIC_OX / left;
        }
        if (right > BODY - PIC_OX && (BODY - PIC_OX) / right < k) {
            k = (BODY - PIC_OX) / right;
        }
        if (up > PIC_OY && PIC_OY / up < k) {
            k = PIC_OY / up;
        }
        if (down > BODY - PIC_OY && (BODY - PIC_OY) / down < k) {
            k = (BODY - PIC_OY) / down;
        }
    }
    for (y = 0; y < BODY; y++) {
        for (x = 0; x < BODY; x++) {
            /* the source box of the picture's texel (x, y from the top) */
            float sx0 = ORG_X + (x - PIC_OX) / k, sx1 = ORG_X + (x + 1 - PIC_OX) / k;
            float sy0 = ORG_Y + (y - PIC_OY) / k, sy1 = ORG_Y + (y + 1 - PIC_OY) / k;
            float sr = 0, sg = 0, sb = 0, sa = 0, sw = 0;
            int ix, iy;
            for (iy = (int)(sy0 < 0 ? 0 : sy0); iy < CANVAS_H && iy < sy1; iy++) {
                for (ix = (int)(sx0 < 0 ? 0 : sx0); ix < CANVAS_W && ix < sx1; ix++) {
                    float wx = (ix + 1 < sx1 ? ix + 1 : sx1) - (ix > sx0 ? ix : sx0);
                    float wy = (iy + 1 < sy1 ? iy + 1 : sy1) - (iy > sy0 ? iy : sy0);
                    float w = wx * wy;
                    uint16_t p = canvas[iy * CANVAS_W + ix];
                    if (w <= 0) {
                        continue;
                    }
                    sw += w;
                    if (p >> 15) {
                        sr += w * (p >> 10 & 31), sg += w * (p >> 5 & 31), sb += w * (p & 31), sa += w;
                    }
                }
            }
            if (sw > 0 && sa * 2 >= sw) {
                lin[(BODY - 1 - y) * BODY + x] = (uint16_t)(0x8000 | (int)(sr / sa + 0.5f) << 10 | (int)(sg / sa + 0.5f) << 5 | (int)(sb / sa + 0.5f));
            }
        }
    }
}

/* The standing figure of the select (the "big face"), 0x4800 bytes of VQ picture, the same for both sides (the model
   turns the second side's round). Made once and kept. 0 when his files do not give it. */
static int stance_layers(const FighterDef* def, const uint8_t* pak, const uint8_t* tbl, size_t frame, uint16_t* canvas) {
    if (!def->portrait->layers) return 1;
    long n = def->files[2].size;
    if (n <= 0 || n > 0x20000) return 0;
    uint8_t* hit = malloc((size_t)n);
    FighterSrc src = {pak, (size_t)def->files[0].size, tbl, (size_t)def->files[1].size, hit, (size_t)n};
    int parts[2];
    int ok = hit && host_fighter_file_read(def->id, def->files[2].name, hit, n) == n &&
             !def->portrait->layers(&src, frame, parts);
    free(hit);
    for (int i = 0; ok && i < 2; i++) {
        if (parts[i] >= 0) ok = draw_sprite(pak, src.pak_size, (uint32_t)parts[i], canvas);
    }
    return ok;
}

static uint8_t* small_make(const FighterDef* def) {
    uint8_t* kept = NULL;
    size_t frame;
    long ps = def->files[0].size, ts = def->files[1].size, no;
    uint8_t *pak = NULL, *tbl = NULL;
    uint16_t *canvas = NULL, *lin = NULL;
    if (ps > 0 && ps <= 0x200000 && ts > 0 && ts <= 0x20000) {
        pak = malloc((size_t)ps), tbl = malloc((size_t)ts);
        canvas = calloc((size_t)CANVAS_W * CANVAS_H, 2), lin = calloc((size_t)BODY * BODY, 2);
    }
    if (pak && tbl && canvas && lin && host_fighter_file_read(def->id, def->files[0].name, pak, ps) == ps &&
        host_fighter_file_read(def->id, def->files[1].name, tbl, ts) == ts && (no = stance_sprite(tbl, (size_t)ts, &frame)) >= 0 &&
        draw_sprite(pak, (size_t)ps, (uint32_t)no, canvas) && stance_layers(def, pak, tbl, frame, canvas)) {
        stance_picture(canvas, lin);
        kept = malloc(VQ_BYTES);
        if (kept && !vq_encode(lin, BODY, 1, kept)) {
            free(kept);
            kept = NULL;
        }
    }
    free(pak), free(tbl), free(canvas), free(lin);
    return kept;
}

static int small(int id, uint8_t* out) {
    const uint8_t* kept = pictures(id)->small;
    if (kept == NULL) {
        return 0;
    }
    memcpy(out, kept, VQ_BYTES);
    return 1;
}

/* The in-memory picture file contains three LZ16 streams. */
enum { CELL = 32, HUD_WORDS = 0x1000, VS_N = 128, FILE_MAX = 0x10000 };

/* LZ16 with no matches: a flag word of zeros before every 16 words, and the end mark (a set flag, then two zero words) */
static size_t lz_literal(const uint16_t* in, size_t words, uint16_t* out) {
    size_t i, at = 0, flag = 0;
    for (i = 0; i < words; i++) {
        if (i % 16 == 0) {
            flag = at++;
            out[flag] = 0;
        }
        out[at++] = in[i];
    }
    if (words % 16 == 0) {
        flag = at++;
        out[flag] = 0;
    }
    out[flag] |= (uint16_t)(0x8000 >> (words % 16));
    out[at++] = 0;
    out[at++] = 0;
    return at;
}

/* a 32x32 cell's texel (memory order) */
static uint16_t* cell_at(uint16_t* cell, int x, int y) {
    return &cell[spread((uint32_t)x) << 1 | spread((uint32_t)y)];
}

/* A compact fallback for a missing source or a name too long for full-width letters. */
static const uint8_t glyph[26][8] = {
    {0x1e, 0x33, 0x33, 0x33, 0x3f, 0x33, 0x33, 0x33},  /* A */
    {0x3e, 0x33, 0x33, 0x3e, 0x33, 0x33, 0x33, 0x3e},  /* B */
    {0x1e, 0x33, 0x30, 0x30, 0x30, 0x30, 0x33, 0x1e},  /* C */
    {0x3c, 0x36, 0x33, 0x33, 0x33, 0x33, 0x36, 0x3c},  /* D */
    {0x3f, 0x30, 0x30, 0x3e, 0x30, 0x30, 0x30, 0x3f},  /* E */
    {0x3f, 0x30, 0x30, 0x3e, 0x30, 0x30, 0x30, 0x30},  /* F */
    {0x1e, 0x33, 0x30, 0x30, 0x37, 0x33, 0x33, 0x1e},  /* G */
    {0x33, 0x33, 0x33, 0x3f, 0x33, 0x33, 0x33, 0x33},  /* H */
    {0x1e, 0x0c, 0x0c, 0x0c, 0x0c, 0x0c, 0x0c, 0x1e},  /* I */
    {0x0f, 0x03, 0x03, 0x03, 0x03, 0x33, 0x33, 0x1e},  /* J */
    {0x33, 0x33, 0x36, 0x3c, 0x3c, 0x36, 0x33, 0x33},  /* K */
    {0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x3f},  /* L */
    {0x33, 0x3f, 0x3f, 0x37, 0x33, 0x33, 0x33, 0x33},  /* M */
    {0x33, 0x3b, 0x3b, 0x37, 0x37, 0x37, 0x33, 0x33},  /* N */
    {0x1e, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x1e},  /* O */
    {0x3e, 0x33, 0x33, 0x33, 0x3e, 0x30, 0x30, 0x30},  /* P */
    {0x1e, 0x33, 0x33, 0x33, 0x33, 0x37, 0x1e, 0x03},  /* Q */
    {0x3e, 0x33, 0x33, 0x33, 0x3e, 0x36, 0x33, 0x33},  /* R */
    {0x1f, 0x30, 0x30, 0x1e, 0x03, 0x03, 0x03, 0x3e},  /* S */
    {0x3f, 0x0c, 0x0c, 0x0c, 0x0c, 0x0c, 0x0c, 0x0c},  /* T */
    {0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x1e},  /* U */
    {0x33, 0x33, 0x33, 0x33, 0x33, 0x1e, 0x1e, 0x0c},  /* V */
    {0x33, 0x33, 0x33, 0x33, 0x37, 0x3f, 0x3f, 0x33},  /* W */
    {0x33, 0x33, 0x1e, 0x0c, 0x0c, 0x1e, 0x33, 0x33},  /* X */
    {0x33, 0x33, 0x33, 0x1e, 0x0c, 0x0c, 0x0c, 0x0c},  /* Y */
    {0x3f, 0x03, 0x06, 0x0c, 0x18, 0x30, 0x30, 0x3f},  /* Z */
};

static void fallback_name(const char* name, uint16_t* cell) {
    uint16_t lin[CELL][CELL];
    int x, y, i, gx, gy;
    int n = (int)strlen(name);
    int advance = n > 9 ? 64 / n : 7;
    int offset = (65 - advance * n) / 2;
    for (y = 0; y < CELL; ++y)
        for (x = 0; x < CELL; ++x)
            lin[y][x] = y >= 8 && y < 24 ? 0x0804 : 0x813a;
    for (i = 0; i < n; i++) {
        int letter = name[i] - 'A';
        if ((unsigned)letter >= 26) continue;
        for (gy = 0; gy < 8; gy++) {
            for (gx = 0; gx < advance - 1; gx++) {
                int at = offset + i * advance + gx;
                int bit = 5 - (gx * 5 + (advance - 2) / 2) / (advance - 2);
                if (glyph[letter][gy] & (1 << bit))
                    lin[(at < 32 ? 16 : 8) + 7 - gy][at & 31] = 0xffff;
            }
        }
    }
    for (y = 0; y < CELL; y++) {
        for (x = 0; x < CELL; x++) {
            *cell_at(cell, x, y) = lin[y][x];
        }
    }
}

#ifdef MVC2_DC
/* A gauge plate is four 32x8 bands packed in one twiddled cell. The two
   outer bands carry the purple streaks. The middle pair spells 64x8. */
static uint16_t* plate_at(uint16_t* cell, int x, int y) {
    return cell_at(cell, x & 31, (x < 32 ? 23 : 15) - y);
}

static struct {
    uint16_t plate[CELL * CELL];
    uint8_t mask[26][8], width[26];
    int ready;
} gauge;

/* Read the first stream of the player's own face files once on the game
   thread, before starting the portrait workers. The disc path is shared. */
static void prepare_gauge(void) {
    static const struct { const char *file, *text; int start; } sources[] = {
        {"PL17_FAC.BIN", "CABLE", 11}, {"PL00_FAC.BIN", "RYU", 19},
        {"PL22_FAC.BIN", "SAKURA", 6}, {"PL15_FAC.BIN", "AMINGO", 8},
        {"PL0E_FAC.BIN", "VENOM", 10},
    };
    uint8_t raw[0x3000];
    uint16_t hud[HUD_WORDS];
    uint16_t* cell = hud + 2 * CELL * CELL;
    static int prepared;
    if (prepared) return;
    prepared = 1;
    for (size_t i = 0; i < sizeof sources / sizeof sources[0]; i++) {
        long size = dc_gd_read_file(sources[i].file, raw, sizeof raw);
        if (size < 12 || word(raw) != 12 || word(raw + 4) <= 12 || word(raw + 4) > (uint32_t)size ||
            stage_pack_unpack(raw + 12, word(raw + 4) - 12, hud, HUD_WORDS, 0) != HUD_WORDS)
            continue;
        if (!i) {
            memcpy(gauge.plate, cell, sizeof gauge.plate);
            /* Clear only the white lettering. Preserve both striped ends
               and the colour changes at the edges of the writing area. */
            for (int y = 0; y < 8; y++) for (int x = 0; x < 64; x++) {
                uint16_t* p = plate_at(gauge.plate, x, y);
                if (*p == 0xffff) *p = 0x0804;
            }
            gauge.ready = 1;
        }
        int at = sources[i].start;
        for (const char* c = sources[i].text; *c; c++) {
            int letter = *c - 'A', width = *c == 'I' ? 3 : 8;
            if (at + width > 64) break;
            for (int y = 0; y < 8; y++) {
                uint8_t bits = 0;
                for (int x = 0; x < width; x++)
                    if (*plate_at(cell, at + x, y) == 0xffff) bits |= 1u << x;
                gauge.mask[letter][y] = bits;
            }
            gauge.width[letter] = width;
            at += width + 1;
        }
    }
}
#endif

static void name_cell(const char* name, uint16_t* cell) {
#ifdef MVC2_DC
    int width = -1;
    for (const char* c = name; *c; c++) {
        unsigned index = (unsigned)(*c - 'A');
        if (index >= 26 || !gauge.width[index]) {
            fallback_name(name, cell);
            return;
        }
        width += gauge.width[index] + 1;
    }
    if (gauge.ready && width > 0 && width <= 64) {
        int at = (64 - width) / 2;
        memcpy(cell, gauge.plate, sizeof gauge.plate);
        for (const char* c = name; *c; c++) {
            int letter = *c - 'A';
            for (int y = 0; y < 8; y++) for (int x = 0; x < gauge.width[letter]; x++)
                if (gauge.mask[letter][y] & (1u << x)) *plate_at(cell, at + x, y) = 0xffff;
            at += gauge.width[letter] + 1;
        }
        return;
    }
#endif
    fallback_name(name, cell);
}

/* Standard gauge colours for point, partner and opponent. */
static void face_cell(const Art* a, uint16_t* cell, uint16_t edge) {
    head_upright(a, cell, CELL, 0, edge, edge);
}

/* The warm key light comes from the opponent's side. */
static void ramp_colour(SAMPLE* p, int x, int y, int n, const FighterPortrait* layout) {
    static const uint8_t ramp[][3] = {
        { 18, 12, 3 }, { 62, 36, 10 }, { 104, 60, 16 }, { 145, 88, 27 }, { 182, 114, 39 },
        { 219, 149, 57 }, { 250, 190, 96 }, { 255, 215, 153 }, { 255, 239, 205 },
    };
    float l = light(p->r, p->g, p->b);
    float d = 0.84f * l + 6 + 18 * smooth((l - 70) / 55) + 31 * smooth((l - 130) / 40) + 7 * smooth((l - 178) / 26);
    float f, hi, r, g, b;
    int i;
    /* Broken diagonal strokes only in the middle shadows, crossed in the deepest folds. */
    if (l > 8 && l < 170) {
        float phase = 0.83f * x - y + 2.6f * sinf(0.055f * y + 0.04f * x) + 0.18f * sinf(3.9f * x + 1.5f * y);
        float lines = unit(cosf(phase * 1.72f)) + 0.52f * unit(cosf((x + 0.65f * y) * 1.71f)) * smooth((145 - l) / 90);
        d -= (58 * lines - 11) * smooth((170 - l) / 60) * smooth((l - 8) / 64);
    }
    /* A fair-haired face can span both ends of the palette. Preserve the
       ink at the hairline and the light on the face after compression. */
    d += layout->shadow_lift * (1 - smooth((d - 88) / 103)) - layout->highlight_cut * smooth((d - 168) / 82);
    d = 255 * unit(d / 255);
    f = d * (8.0f / 255);
    i = f >= 8 ? 7 : (int)f;
    f -= i;
    r = ramp[i][0] * (1 - f) + ramp[i + 1][0] * f;
    g = ramp[i][1] * (1 - f) + ramp[i + 1][1] * f;
    b = ramp[i][2] * (1 - f) + ramp[i + 1][2] * f;
    hi = smooth((d - 158) / 60);
    if (n == VS_N) {
        /* The small hexagons keep their local colours under the amber light.
           Carry the source chroma through the ink and shadow hatching. */
        float ink = 0.64f * d + 0.36f * light(r, g, b) + 7 * smooth((d - 55) / 85);
        /* Keep the warmth in midtones without turning the skin orange.
           More saturated fabric and cool shadows retain their pigment. */
        float colour = 0.69f + 0.40f * smooth((p->r - p->g - 88) / 60) +
                       0.68f * smooth((p->b - p->g) / 26);
        float glow = 0.76f * unit((0.85f - (float)x / n) * 1.40f) * (1 - 0.45f * smooth((p->b - p->g) / 22));
        p->r = (ink + colour * (p->r - l) + 11) * (1 - glow) + 255 * glow;
        p->g = (ink + colour * (p->g - l)) * (1 - glow) + (155 + 67 * hi) * glow;
        p->b = (ink + colour * (p->b - l) - 12) * (1 - glow) + (31 + 95 * hi) * glow;
        return;
    }
    float coat = 0.88f * smooth((p->b - p->r) / 29);
    float glow = 0.84f * unit((0.905f - (float)x / n) * 1.39f);
    p->r = (r * (1 - coat) + 0.84f * d * coat) * (1 - glow) + 255 * glow;
    p->g = (g * (1 - coat) + 0.91f * d * coat) * (1 - glow) + (164 + 52 * hi) * glow;
    p->b = (b * (1 - coat) + (1.04f * d + 18) * coat) * (1 - glow) + (48 + 92 * hi) * glow;
}

/* The 128px panel faces left. Broad streaks flare towards the rival, with
   a few narrow, darker gaps that survive the softening and 2x2 VQ blocks. */
static uint16_t versus_streak(int x, int y) {
    static const struct {
        float row, radius, slope, left, right;
    } bands[] = {
        { 15, 13,  6,  0.23f,  0.24f}, { 22,  3,  4, -0.12f, -0.17f},
        { 29,  7, -4,  0.16f,  0.06f}, { 35,  6, -4, -0.09f, -0.12f},
        { 41,  5, -3,  0.05f,  0.10f}, { 46,  6, -4, -0.06f, -0.10f},
        { 55, 10, -3,  0.05f,  0.06f}, { 63,  4, -2, -0.04f, -0.07f},
        { 73, 10,  1,  0.16f,  0.11f}, { 82,  6,  1, -0.08f, -0.09f},
        { 94, 12, -3,  0.06f,  0.13f}, {102,  4, -3, -0.05f, -0.03f},
        {116,  8, -4, -0.10f, -0.08f}, {127,  9, -6,  0.10f,  0.12f},
    };
    float u = (float)x / (VS_N - 1);
    float t = 0.20f + 0.44f * smooth(y / 55.0f) + 0.17f * smooth((y - 40) / 38.0f)
              - 0.10f * smooth((y - 93) / 22.0f) - u * (0.29f + 0.04f * smooth(y / 40.0f));
    for (size_t i = 0; i < sizeof bands / sizeof bands[0]; ++i) {
        float d = fabsf(y - bands[i].row - u * bands[i].slope);
        t += smooth(1 - d / bands[i].radius) * (bands[i].left * (1 - u) + bands[i].right * u);
    }
    /* Fine horizontal grain. No reads from the match RNG. */
    unsigned h = (unsigned)y * 2654435761u + (unsigned)x * 23128741u;
    t = unit(t + ((int)(h >> 27) - 15) * 0.0015f);
    int g = channel(116 + 126 * unit(t * 1.82f) + 13 * smooth((t - 0.55f) / 0.45f));
    int b = channel(32 + 32 * t + 169 * smooth((t - 0.37f) / 0.63f));
    return (uint16_t)(0xf800 | (g >> 2) << 5 | (b >> 3));
}

/* The larger individual hyper has its own lighting. */
static uint16_t streak(int x, int y, int n) {
    if (n == VS_N) return versus_streak(x, y);
    float t = (float)y / (n - 1);
    float center = 1.0f - fabsf(2.0f * t - 0.93f);
    unsigned h = (unsigned)y * 2654435761u;
    float band = ((int)(h >> 27) - 15) * (1.0f + (float)(x % 21) / 60.0f);
    float glow = smooth((center - 0.1f) / 0.78f);
    int r = channel(255.0f - 64.0f * (1.0f - smooth(t * 6.0f)));
    int g = channel(102.0f + 158.0f * smooth((center + 0.08f) / 0.62f) + band);
    int b = channel(37.0f + 145.0f * glow + 1.6f * band);
    return (uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | (b >> 3));
}

static void bust_picture(const Art* a, uint16_t* out, int n) {
    int x, y;
    for (y = 0; y < n; y++) {
        for (x = 0; x < n; x++) {
            SAMPLE p;
            uint16_t bg = streak(x, y, n);
            if (n == VS_N) {
                p = portrait(a, &a->layout->versus, x, y, n, n);
            } else if (y < 160) {
                p = portrait(a, &a->layout->hyper, x, y, n, 160);
            } else {
                p = portrait(a, &a->layout->sleeves, x, y - 160, n, n - 160);
            }
            if (p.a > 0) {
                ramp_colour(&p, x, y, n, a->layout);
            }
            out[(n - 1 - y) * n + x] = over565(p, bg, 0);
        }
    }
}

/* Soften the illustration and its fine strokes together, before VQ. Separable
   1:4:1 kernel, with clamped ends so the opposite edges never bleed across. */
static void soften_versus(const uint16_t* src, uint16_t* dst, int step) {
    for (int i = 0; i < VS_N * VS_N; ++i) {
        int pos = (i / step) % VS_N;
        unsigned c = src[i], a = pos ? src[i - step] : c, b = pos + 1 < VS_N ? src[i + step] : c;
        unsigned r = ((a >> 11) + 4 * (c >> 11) + (b >> 11) + 3) / 6;
        unsigned g = ((a >> 5 & 63) + 4 * (c >> 5 & 63) + (b >> 5 & 63) + 3) / 6;
        unsigned blue = ((a & 31) + 4 * (c & 31) + (b & 31) + 3) / 6;
        dst[i] = (uint16_t)(r << 11 | g << 5 | blue);
    }
}

/* Build the gauge, hyper and versus file using only the player's own face
   source and the host interface palette. */
static int32_t* pic_make(const Art* a) {
    static const uint16_t edge[4] = {0x0680, 0xf800, 0, 0x085f};
    int32_t* file;
    uint16_t *hud, *vs, *cut, *lin, *tmp;
    size_t at, w0, w1, w2;
    int k;
    hud = malloc(HUD_WORDS * 2);
    vs = malloc(0x1800), cut = malloc(VQ_BYTES), lin = malloc((size_t)BODY * BODY * 2), tmp = malloc(FILE_MAX * 2);
    file = malloc(FILE_MAX * 2);
    if (!hud || !vs || !cut || !lin || !tmp || !file) {
        goto fail;
    }
    /* part 0: three faces on the three edge colours, and the name */
    for (k = 0; k < 4; k++) {
        if (k == 2) {
            name_cell(a->def->name, hud + k * 0x400);
        } else {
            face_cell(a, hud + k * 0x400, edge[k]);
        }
    }
    /* part 2, VERSUS */
    bust_picture(a, lin, VS_N);
    soften_versus(lin, tmp, 1);
    soften_versus(tmp, lin, VS_N);
    if (!vq_encode(lin, VS_N, 0, (uint8_t*)vs)) {
        goto fail;
    }
    /* part 1, the hyper cut-in */
    bust_picture(a, lin, BODY);
    if (!vq_encode(lin, BODY, 0, (uint8_t*)cut)) {
        goto fail;
    }
    w0 = lz_literal(hud, HUD_WORDS, tmp);
    memcpy(file + 3, tmp, w0 * 2);
    at = 12 + w0 * 2;
    w1 = lz_literal((const uint16_t*)cut, VQ_BYTES / 2, tmp);
    memcpy((uint8_t*)file + at, tmp, w1 * 2);
    file[0] = 12, file[1] = (int32_t)at, file[2] = (int32_t)(at + w1 * 2);
    at += w1 * 2;
    w2 = lz_literal((const uint16_t*)vs, 0xc00, tmp);
    memcpy((uint8_t*)file + at, tmp, w2 * 2);
    free(hud), free(vs), free(cut), free(lin), free(tmp);
    return file;
fail:
    free(hud), free(vs), free(cut), free(lin), free(tmp), free(file);
    return NULL;
}

static int32_t* picture(int id) {
    Art* a = pictures(id);
    return a->strip && a->small ? a->file : NULL;
}

/* Warm each profile once before the selection scene. Each worker has
   its own source, seed, buffers and texture. A missing file hides only
   this entry. Synchronous generation handles a failed thread start. */
static int make_art(void* data) {
    Art* a = data;
    if (!load_body(a)) return 0;
    a->strip = strip_make(a);
    a->small = small_make(a->def);
    a->file = pic_make(a);
    return 0;
}

#ifdef MVC2_SDL3
static int SDLCALL worker(void* data) {
    SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_LOW);
    return make_art(data);
}
#endif

static void begin(int id) {
    const FighterDef* def = host_fighter_def(id);
    Art* a = pictures(id);
    if (!def || !def->portrait || !def->face_file || strlen(def->name) > FIGHTER_NAME_MAX) return;
    if (a->def) return;
    a->def = def;
    a->layout = def->portrait;
#ifdef MVC2_DC
    prepare_gauge();
#endif
#ifdef MVC2_SDL3
    a->thread = SDL_CreateThread(worker, "fighter art", a);
    if (a->thread) return;
#endif
    make_art(a);
}

/* The ranking shows more torso than the CvS2 bust contains. Fit the head first, then let the sleeves
   reach the bottom of the quad. Only covered samples contribute colour at the edge. */
static int win(int id, uint16_t* dst) {
    const Art* a = pictures(id);
    int x, y;
    if (!dst || !a->body) {
        return 0;
    }
    for (y = 0; y < BODY; y++) {
        for (x = 0; x < BODY; x++) {
            const CROP* crop = y < 128 ? &a->layout->win_top : &a->layout->win_bottom;
            SAMPLE p = portrait(a, crop, x, y % 128, BODY, 128);
            if (p.a && a->layout->win_edge) {
                float d = a->layout->win_edge(crop->x + (x + 0.5f) * crop->w / BODY,
                                              crop->y + (y % 128 + 0.5f) * crop->h / 128);
                /* Keep a narrow ink line where an illustration originally
                   extended past its frame. Leave the face and colours alone. */
                float ink = 0.15f + 0.85f * unit(d - 1);
                p.a *= unit(d + 0.5f);
                p.r *= ink;
                p.g *= ink;
                p.b *= ink;
            }
            uint16_t c = (uint16_t)(channel(p.a * 15) << 12 | (channel(p.r) >> 4) << 8 |
                                    (channel(p.g) >> 4) << 4 | (channel(p.b) >> 4));
            dst[spread((uint32_t)x) << 1 | spread((uint32_t)(BODY - 1 - y))] = c;
        }
    }
    return 1;
}

/* Select names occupy 32-wide columns on a twiddled RGB565 texture.
   The profile specifies the column and letter run for each glyph. */
enum { COL_W = 32, TEX_N = 256, LETTER_PAD = 1 };

static uint16_t texel(const uint8_t* tex, int x, int y) {
    uint16_t c;
    memcpy(&c, tex + 2 * (size_t)(spread((uint32_t)x) << 1 | spread((uint32_t)y)), 2);
    return c;
}

static int is_white(uint16_t c) {
    return (c >> 11) >= 30 && (c >> 5 & 63) >= 60 && (c & 31) >= 30;
}

/* rows [*s, *e) of the run-th letter of the column, or 0 */
static int letter_rows(const uint8_t* tex, int col, int run, int* s, int* e) {
    int y, x, n = 0, in = 0;
    for (y = 0; y < TEX_N; y++) {
        int w = 0;
        for (x = 0; x < COL_W; x++) {
            w |= is_white(texel(tex, col * COL_W + x, y));
        }
        if (w && !in) {
            in = 1;
            if (n == run) {
                *s = y;
            }
        } else if (!w && in) {
            in = 0;
            if (n++ == run) {
                *e = y;
                return 1;
            }
        }
    }
    return 0;
}

/* names: the name pictures of MvC2 (eight 256x256 textures, 0x20000 apart); his name goes in column 0 of tex, over all
   256 rows, on the same stripes the other names are on. 0 when a letter is not where it is expected. */
static int select_name(int id, const uint8_t* names, uint8_t* tex) {
    const Art* a = pictures(id);
    const FighterLetter* name_letter = a->layout->letters;
    int length = (int)strlen(a->def->name);
    /* The narrow names have room for an extra texel of tracking. */
    int gap = length <= 4 ? 2 : 1;
    uint16_t col[TEX_N][COL_W];
    int i, y, x, at = 0, rows[FIGHTER_NAME_MAX][2], total = 0;
    if (!names || !tex) {
        return 0;
    }
    int ribbon = a->layout->ribbon;
    if (ribbon > 0 && ribbon < 64) {
        const uint8_t* t = names + (ribbon >> 3) * 0x20000;
        for (y = 0; y < TEX_N; y++) for (x = 0; x < COL_W; x++) {
            uint16_t p = texel(t, (ribbon & 7) * COL_W + x, y);
            memcpy(tex + 2 * (size_t)(spread((uint32_t)x) << 1 | spread((uint32_t)y)), &p, 2);
        }
        return 1;
    }
    for (i = 0; i < length; i++) {
        if (name_letter[i].name >= 64) return 0;
        const uint8_t* t = names + (name_letter[i].name >> 3) * 0x20000;
        if (!letter_rows(t, name_letter[i].name & 7, name_letter[i].run, &rows[i][0], &rows[i][1]) ||
            rows[i][0] < LETTER_PAD || rows[i][1] > TEX_N - LETTER_PAD) {
            return 0;
        }
        rows[i][0] -= LETTER_PAD, rows[i][1] += LETTER_PAD;
        total += rows[i][1] - rows[i][0] + (i ? gap : 0);
    }
    if (total > TEX_N) {
        return 0;
    }
    /* Keep RYU's gold ticks just outside the first and last letter.
       The inter-letter space uses clean cyan from inside that frame. */
    int left, right, unused;
    if (!letter_rows(names, 0, 0, &left, &unused) || !letter_rows(names, 0, 2, &unused, &right) ||
        left < 3 || right + LETTER_PAD >= TEX_N) return 0;
    at = (TEX_N - total) / 2;
    for (y = 0; y < TEX_N; y++) {
        int row = left - 3;
        if (y < at) row = left - LETTER_PAD + y - at;
        if (y >= at + total) row = right + LETTER_PAD + y - at - total;
        if (row < 0) row = 0;
        if (row >= TEX_N) row = TEX_N - 1;
        for (x = 0; x < COL_W; x++) col[y][x] = texel(names, x, row);
    }
    for (i = 0; i < length; i++) {
        const uint8_t* t = names + (name_letter[i].name >> 3) * 0x20000;
        for (y = rows[i][0]; y < rows[i][1]; y++, at++) {
            for (x = 0; x < COL_W; x++) {
                col[at][x] = texel(t, (name_letter[i].name & 7) * COL_W + x, y);
            }
        }
        at += gap;
    }
    for (y = 0; y < TEX_N; y++) {
        for (x = 0; x < COL_W; x++) {
            memcpy(tex + 2 * (size_t)(spread((uint32_t)x) << 1 | spread((uint32_t)y)), &col[y][x], 2);
        }
    }
    return 1;
}

/* Standard row geometry, one material and a strip of four vertices. */
static int valid_tile(const uint8_t* src) {
    return src && word(src + GROUP) && word(src + GROUP + 76) == END - STRIP &&
           word(src + STRIP) == 22 && word(src + STRIP + 4) == 4 && !word(src + END);
}

/* A native tile in a new corner keeps its own material and UVs. The top
   and bottom strips lean in opposite directions. Copy the new row's
   positions and normals without changing either of the disc's models. */
int* host_fighter_corner_tile(int slot, const int* geometry, int* portrait) {
    static int corners[FIGHTER_EXTRA_CAPACITY][(END + 4) / 4];
    const uint8_t* src = (const uint8_t*)geometry;
    if (!fighter_extra(slot) || !valid_tile(src) || !valid_tile((const uint8_t*)portrait)) return portrait;
    int* tile = corners[slot - FIGHTER_FIRST];
    memcpy(tile, portrait, sizeof corners[0]);
    for (int i = 0; i < 4; i++) {
        size_t at = VERTEX + 32 * i;
        memcpy((uint8_t*)tile + at, src + at, 24);
    }
    return tile;
}

static int* tile_model(int id, const int* like, const void* atlas) {
    Art* a = pictures(id);
    int* tile = a->tile;
    TILE_THD* thd = a->thd;
    int saved;
    if (!thd[0].address) {
        const uint8_t* src = (const uint8_t*)like;
        uint8_t* dst = (uint8_t*)tile;
        uint16_t edge;
        int i;
        if (!atlas || !valid_tile(src)) return NULL;
        memcpy(&edge, atlas, 2);
        thd[0].address = tile_texture(a, edge);
        if (!thd[0].address) {
            return NULL;
        }
        memcpy(tile, src, sizeof a->tile);
        memset(dst + GROUP + 32, 0, 4);
        for (i = 0; i < 4; i++) {
            uint8_t* uv = dst + VERTEX + 32 * i + 24;
            float u = i & 2 ? 1.0f - 0.5f / TILE : 0.5f / TILE;
            float v = i & 1 ? 1.0f - 0.5f / TILE : 0.5f / TILE;
            uint32_t bits;
            memcpy(uv, &u, 4);
            memcpy(&bits, &v, 4);
            bits |= word(uv + 4) & 1;            /* the strip flag lives in v */
            memcpy(uv + 4, &bits, 4);
        }
        thd[0].width = thd[0].height = TILE;
        thd[0].type = 0x101;
    }
    saved = nl_tex_offset;
    nlSetCommonTextureOffset(0x8f0 + id - FIGHTER_FIRST);
    nlObjPutLoadTexture(tile, thd);
    nlSetCommonTextureOffset(saved);
    return tile;
}

const FighterPictures fighter_cvs2_pictures = {
    .begin = begin, .release = release, .tile = tile_model, .face = face,
    .name = select_name, .small = small, .picture = picture, .win = win, .icon = icon
};
