/* The disc's capitals at any size: 16 texels tall, scaled with the bilinear filter the disc's own words go through. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "disc_type.h"
#include "menu_type.h"
#include "rd.h"

/* A letter's tile: the ink PAD from the left, the capitals' top at row PAD, and room around for the widest outline. */
enum { PAD = 6, TALL = 32, WIDE = DISC_INK_COLS + 2 * PAD, ATLAS_W = 512, ATLAS_H = 256, LEVELS = 2, FIRST = '!', LAST = '~',
       LINE_MAX = 256 };
_Static_assert(WIDE % (1 << LEVELS) == 0 && ATLAS_W / WIDE * (ATLAS_H / TALL) > LAST - FIRST, "every letter has its tile");

/* One sheet for the faces and one per outline, 1 to VARIANTS - 1 half texels wide. They are made when first used and never
   change, so a frame under way can keep pointing to them. */
enum { VARIANTS = 11, TEXT_SHEET = VARIANTS };
static uint8_t *cover[VARIANTS + 1];
static RD_TEXTURE atlases[VARIANTS + 1];

static float clamp(float x, float lo, float hi) {
    return x < lo ? lo : x > hi ? hi : x;
}

int type_ready(void) {
    return disc_type_ready();
}

static int upper(unsigned char ch) {
    if (ch >= 'a' && ch <= 'z') return ch - 'a' + 'A';
    return ch >= FIRST && ch <= LAST ? ch : '?';
}

static int tile_x(int ch) { return (ch - FIRST) % (ATLAS_W / WIDE) * WIDE; }
static int tile_y(int ch) { return (ch - FIRST) / (ATLAS_W / WIDE) * TALL; }

/* The coverage of every letter's face, or of the face grown by its outline. */
static const uint8_t *sheet(int variant) {
    if (cover[variant]) return cover[variant];
    uint8_t *to = calloc(ATLAS_H, ATLAS_W);
    if (!to) return NULL;
    int face = variant == TEXT_SHEET ? DISC_TEXT : DISC_CAPS;
    int height = face == DISC_TEXT ? DISC_TEXT_CAP : DISC_CAP;
    float reach = 1 + variant * .5f;    /* solid to a texel less than this, as the disc's own outlines fall off */
    int r = variant && face == DISC_CAPS ? (int)ceilf(reach) : 0;
    for (int ch = FIRST; ch <= LAST; ch++) {
        int width, x0 = tile_x(ch) + PAD, y0 = tile_y(ch) + PAD - (DISC_INK_BASE - height);
        if (face == DISC_CAPS && ch >= 'a' && ch <= 'z') continue;
        const uint8_t *ink = disc_type_ink(face, ch, &width);
        for (int y = -r; y < DISC_INK_ROWS + r; y++) {
            for (int x = -r; x < width + r; x++) {
                float best = 0;
                if (y0 + y < tile_y(ch) || y0 + y >= tile_y(ch) + TALL || x < -PAD || x >= WIDE - PAD) continue;
                for (int j = -r; j <= r; j++) {
                    for (int i = -r; i <= r; i++) {
                        if ((unsigned)(y + j) >= DISC_INK_ROWS || (unsigned)(x + i) >= (unsigned)width) continue;
                        float v = ink[(y + j) * DISC_INK_COLS + x + i];
                        if (r) v *= clamp(reach - sqrtf((float)(i * i + j * j)), 0, 1);
                        if (v > best) best = v;
                    }
                }
                to[(y0 + y) * ATLAS_W + x0 + x] = (uint8_t)(best + .5f);
            }
        }
    }
    return cover[variant] = to;
}

static const RD_TEXTURE *atlas(int variant) {
    RD_TEXTURE *t = &atlases[variant];
    if (t->texels) return t;
    const uint8_t *from = sheet(variant);
    size_t n = ATLAS_W * ATLAS_H;
    uint16_t *pixels = from ? malloc((n + n / 4 + n / 16) * sizeof *pixels) : NULL;
    if (!pixels) return NULL;
    *t = (RD_TEXTURE){.width = ATLAS_W, .height = ATLAS_H, .format = RD_ARGB4444, .texels = pixels,
                      .serial = 1, .levels = LEVELS};
    for (int level = 0; level <= LEVELS; level++) {
        int step = 1 << level;
        if (level) t->mip[level] = pixels;
        for (int y = 0; y < ATLAS_H; y += step) {
            for (int x = 0; x < ATLAS_W; x += step) {
                int sum = 0;
                for (int j = 0; j < step; j++)
                    for (int i = 0; i < step; i++) sum += from[(y + j) * ATLAS_W + x + i];
                unsigned a = (unsigned)(sum * 15.0f / (255 * step * step) + .5f);
                *pixels++ = (uint16_t)(a << 12 | 0x0FFF);       /* white all over: filtering can't darken an edge */
            }
        }
    }
    return t;
}

/* The outline's sheet for a width in canvas pixels at this cap height, 0 for none. */
static int outline(const TypeStyle *style, float cap) {
    if (!(style->edge >> 24) || style->edge_w <= 0) return 0;
    return (int)clamp(roundf(style->edge_w * DISC_CAP / cap * 2), 1, VARIANTS - 1);
}

static int set(const char *s, int at[LINE_MAX], char line[LINE_MAX]) {
    size_t n = strlen(s);
    if (n >= LINE_MAX) n = LINE_MAX - 1;
    memcpy(line, s, n);
    line[n] = 0;
    int width = disc_type_place(DISC_CAPS, line, at), shift = 0;
    for (n = 0; line[n]; n++) {     /* the ovals' words are short: a sentence needs its spaces a little wider */
        if (at[n] < 0) shift += 3;
        else at[n] += shift;
    }
    return width > 0 ? width + shift : 0;
}

float type_width(float cap, const char *s) {
    int at[LINE_MAX];
    char line[LINE_MAX];
    if (!type_ready()) return (float)strlen(s) * cap * .85f;
    return (float)set(s, at, line) * cap / DISC_CAP;
}

float type_fit(float cap, float maxw, const char *s) {
    float w = type_width(cap, s);
    return w > maxw && w > 0 ? cap * fmaxf(0, maxw) / w : cap;
}

static float sample(const uint8_t *sheet, int ch, float x, float y) {
    x += PAD - .5f;
    y += PAD - .5f;
    if (x < 0 || y < 0 || x >= WIDE - 1 || y >= TALL - 1) return 0;
    int ix = (int)x, iy = (int)y;
    const uint8_t *p = &sheet[(tile_y(ch) + iy) * ATLAS_W + tile_x(ch) + ix];
    x -= ix;
    y -= iy;
    float a = p[0] + x * (p[1] - p[0]), b = p[ATLAS_W] + x * (p[ATLAS_W + 1] - p[ATLAS_W]);
    return (a + y * (b - a)) / 255;
}

static unsigned gradient(unsigned top, unsigned bottom, float t) {
    unsigned color = 0;
    for (int shift = 0; shift <= 24; shift += 8) {
        int a = (top >> shift) & 255, b = (bottom >> shift) & 255;
        color |= (unsigned)(a + t * (b - a) + .5f) << shift;
    }
    return color;
}

static void blend(unsigned *pixel, unsigned color, float coverage) {
    float a = coverage * (color >> 24) / 255, under = (*pixel >> 24) / 255.0f * (1 - a), alpha = a + under;
    if (a <= 0) return;
    unsigned out = (unsigned)(alpha * 255 + .5f) << 24;
    for (int shift = 0; shift < 24; shift += 8)
        out |= (unsigned)((a * (float)(color >> shift & 255) + under * (float)(*pixel >> shift & 255)) / alpha + .5f) << shift;
    *pixel = out;
}

void type_draw(unsigned *pixels, int w, int h, float scale, float x, float y, float cap, const TypeStyle *style,
               const char *s) {
    int at[LINE_MAX];
    char line[LINE_MAX];
    if (scale <= 0 || cap <= 0 || !type_ready()) return;
    float size = scale * cap / DISC_CAP;
    int variant = outline(style, cap);
    set(s, at, line);
    y *= scale;
    /* every outline goes under every face: neighbors are closer than the outline is wide */
    for (int pass = !variant; pass < 2; pass++) {
        const uint8_t *from = sheet(pass ? 0 : variant);
        if (!from) return;
        for (int n = 0; line[n]; n++) {
            int ch = upper((unsigned char)line[n]);
            if (at[n] < 0) continue;
            float pen = x * scale + at[n] * size;
            int l = (int)fmaxf(0, floorf(pen - PAD * size)), r = (int)fminf(w, ceilf(pen + (WIDE - PAD) * size));
            int t = (int)fmaxf(0, floorf(y - PAD * size)), b = (int)fminf(h, ceilf(y + (TALL - PAD) * size));
            for (int j = t; j < b; j++) {
                unsigned color = pass ? gradient(style->top, style->bottom, clamp((j + .5f - y) / (cap * scale), 0, 1))
                                      : style->edge;
                for (int i = l; i < r; i++) {
                    float v = 0;
                    for (int sub = 0; sub < 4; sub++)
                        v += sample(from, ch, (i + .25f + .5f * (sub & 1) - pen) / size, (j + .25f + .5f * (sub >> 1) - y) / size);
                    blend(&pixels[j * w + i], color, v * .25f);
                }
            }
        }
    }
}

typedef struct { float x, y, z, scale, cs, sn; } Line;

/* Rows top to bottom, counted from the capitals' top, of a letter whose ink starts at column x. */
static void band(const RD_STATE *state, const Line *line, int ch, float x, int top, int bottom, unsigned c0, unsigned c1) {
    RD_VTX v[4];
    for (int i = 0; i < 4; i++) {
        int u = i == 1 || i == 2 ? WIDE : 0, down = i >= 2, y = down ? bottom : top;
        float dx = (x + u - PAD) * line->scale, dy = y * line->scale;
        v[i] = (RD_VTX){line->x + dx * line->cs + dy * line->sn, line->y - dx * line->sn + dy * line->cs,
                        line->z, (float)(tile_x(ch) + u) / ATLAS_W, (float)(tile_y(ch) + PAD + y) / ATLAS_H,
                        down ? c1 : c0, 0};
    }
    rd_quad(state, v);
}

/* A single, immutable alphabet for text that changes every page. Never cache a texture per file name. */
void type_text_put(float x, float y, float z, float cap, unsigned color, const char *s) {
    int at[LINE_MAX];
    if (rd_discard || cap <= 0 || z <= 0 || !*s || !type_ready() || strlen(s) >= LINE_MAX) return;
    Line line = {x - RD_X0, y, 1 / z, cap / DISC_TEXT_CAP, 1, 0};
    RD_STATE state = {.list = RD_TRANS, .depth = RD_GEQUAL, .src = RD_SRC_ALPHA, .dst = RD_INV_SRC_ALPHA,
                      .shading = RD_MODULATE_ALPHA, .use_alpha = 1, .tex_alpha = 1, .bilinear = 1,
                      .fog = RD_FOG_NONE, .uv_mode = 3, .origin = RD_SCENE, .tex = atlas(TEXT_SHEET)};
    if (!state.tex) return;
    disc_type_place(DISC_TEXT, s, at);
    for (int i = 0; s[i]; ++i) {
        int ch = (unsigned char)s[i];
        if (at[i] < 0) continue;
        if (ch < FIRST || ch > LAST) ch = '?';
        band(&state, &line, ch, at[i], -PAD, TALL - PAD, color, color);
    }
}

void type_put(float x, float y, float z, float deg, float cap, const TypeStyle *style, const char *s) {
    int at[LINE_MAX];
    char text[LINE_MAX];
    if (rd_discard || cap <= 0 || z <= 0 || !*s || !type_ready()) return;
    int variant = outline(style, cap);
    float angle = deg * (3.14159265358979323846f / 180);
    Line line = {x - RD_X0, y, 1 / z, cap / DISC_CAP, cosf(angle), sinf(angle)};
    RD_STATE state = {.list = RD_TRANS, .depth = RD_GEQUAL, .src = RD_SRC_ALPHA, .dst = RD_INV_SRC_ALPHA,
                      .shading = RD_MODULATE_ALPHA, .use_alpha = 1, .tex_alpha = 1, .bilinear = 1,
                      .fog = RD_FOG_NONE, .uv_mode = 3, .origin = RD_SCENE};
    set(s, at, text);
    for (int pass = !variant; pass < 2; pass++) {
        if (!(state.tex = atlas(pass ? 0 : variant))) return;
        if (pass) line.z += .00001f;
        for (int n = 0; text[n]; n++) {
            int ch = upper((unsigned char)text[n]);
            if (at[n] < 0) continue;
            if (!pass) band(&state, &line, ch, at[n], -PAD, TALL - PAD, style->edge, style->edge);
            else {
                band(&state, &line, ch, at[n], -PAD, 0, style->top, style->top);
                band(&state, &line, ch, at[n], 0, DISC_CAP, style->top, style->bottom);
                band(&state, &line, ch, at[n], DISC_CAP, TALL - PAD, style->bottom, style->bottom);
            }
        }
    }
}
