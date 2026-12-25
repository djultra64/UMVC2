/* The Training's input history on a transparent ARGB layer (training_inputs.h). Every symbol is drawn from shapes once for
   the layer's size and kept: a frame only copies them. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "menu_font.h"
#include "menu_type.h"
#include "training_inputs.h"

enum { ROW = 21, ROWS = (TRAINING_INPUTS_BOTTOM - TRAINING_INPUTS_TOP) / ROW, FRAMES_MAX = 999 };
/* In lines of 480: the edge's margin, a digit's pitch and capitals' height, the symbols' pitch and cell. */
enum { MARGIN = 5, DIGIT = 9, CAP = 10, COUNT = 3 * DIGIT, PITCH = 19, CELL = 20 };
enum { ARROWS = 8, BUTTONS = 7, DIGITS = 10, EITHER = 2, ART = ARROWS + BUTTONS + DIGITS + EITHER, SAMPLES = 4 };

typedef struct {
    unsigned inputs;
    int frames;
} Stretch;

typedef struct {
    Stretch row[ROWS];
    int newest, count;
} History;

static History history[2];

void host_training_inputs_reset(void) {
    memset(history, 0, sizeof history);
}

void host_training_inputs_add(int side, unsigned inputs) {
    if ((unsigned)side >= 2) return;
    History *h = &history[side];
    Stretch *now = &h->row[h->newest];
    inputs &= TRAINING_IN_ALL;
    if (h->count && now->inputs == inputs) {
        if (now->frames < FRAMES_MAX) now->frames++;
        return;
    }
    h->newest = (h->newest + ROWS - 1) % ROWS;
    h->row[h->newest] = (Stretch){ inputs, 1 };
    if (h->count < ROWS) h->count++;
}

/* ---- the symbols: a color for a point, x to the right and y down from the cell's middle ---- */

typedef struct { float ax, ay, bx, by, r; } Stroke;

static float clampf(float v, float lo, float hi) {
    return v < lo ? lo : v > hi ? hi : v;
}

static float length(float x, float y) {
    return sqrtf(x * x + y * y);
}

static float stroke_distance(const Stroke *s, float x, float y) {
    float dx = s->bx - s->ax, dy = s->by - s->ay, n = dx * dx + dy * dy;
    float t = n > 0 ? clampf(((x - s->ax) * dx + (y - s->ay) * dy) / n, 0, 1) : 0;
    return length(x - s->ax - t * dx, y - s->ay - t * dy) - s->r;
}

static int inside(const Stroke *strokes, int count, float x, float y) {
    for (int i = 0; i < count; ++i)
        if (stroke_distance(&strokes[i], x, y) <= 0) return 1;
    return 0;
}

static uint32_t shade(uint32_t top, uint32_t bottom, float t) {
    uint32_t out = 0xFF000000u;
    t = clampf(t, 0, 1);
    for (int sh = 0; sh < 24; sh += 8) {
        float a = (float)(top >> sh & 255), b = (float)(bottom >> sh & 255);
        out |= (uint32_t)(a + (b - a) * t + .5f) << sh;
    }
    return out;
}

#define INK 0xFF060A1Cu
#define PAPER 0xFFFFFFFFu

static uint32_t arrow(int turn, float x, float y) {
    static const float at[7][2] = { { 7.4f, 0 }, { .6f, -6.4f }, { .6f, -2.5f }, { -7.2f, -2.5f },
                                    { -7.2f, 2.5f }, { .6f, 2.5f }, { .6f, 6.4f } };
    static const float way[ARROWS] = { 1, .70710678f, 0, -.70710678f, -1, -.70710678f, 0, .70710678f };     /* cosines */
    float cs = way[turn], sn = way[(turn + 6) % ARROWS];
    float u = x * cs + y * sn, v = y * cs - x * sn, near = 100;
    int in = 0;
    for (int i = 0, j = 6; i < 7; j = i++) {
        Stroke side = { at[i][0], at[i][1], at[j][0], at[j][1], 0 };
        near = fminf(near, stroke_distance(&side, u, v));
        if ((at[i][1] > v) != (at[j][1] > v) &&
            u < (at[j][0] - at[i][0]) * (v - at[i][1]) / (at[j][1] - at[i][1]) + at[i][0]) in = !in;
    }
    if (in && near >= .9f) return shade(0xFFFFFFFFu, 0xFFA9BED2u, (y + 6) / 12);
    return in || near <= .5f ? INK : 0;
}

/* A clenched hand: four fingers, the thumb across them, the heel of the hand and the wrist. */
static const Stroke fist[] = {
    { -3.75f, -2.9f, -3.75f, -.3f, 1 }, { -1.25f, -3.5f, -1.25f, -.3f, 1 },
    { 1.25f, -3.5f, 1.25f, -.3f, 1 }, { 3.75f, -2.9f, 3.75f, -.3f, 1 },
    { -3.6f, 2.1f, 1.2f, 2.1f, 1.15f }, { 3.75f, 1.5f, 3.6f, 2.4f, 1 }, { -1.7f, 4.7f, 1.9f, 4.7f, .95f },
};
/* A boot: the leg, the heel, the instep and the toe. The cell's circle has no room for more of the leg. */
static const Stroke boot[] = {
    { -2.3f, -5.6f, -2.1f, 1.0f, 1.8f }, { -2.2f, 1.0f, -2.4f, 3.0f, 1.9f }, { -1.0f, 1.2f, 3.2f, 3.0f, 1.3f },
    { -2.0f, 3.2f, 3.8f, 3.2f, 1.5f },
};

static uint32_t attack(int kick, int heavy, float x, float y) {
    static const uint32_t face[2][2] = { { 0xFF3FA9F2u, 0xFF0F4E9Eu }, { 0xFFF0434Cu, 0xFF940F22u } };
    float d = length(x, y);
    if (d > 8.9f) return 0;
    if (d > 7.9f) return INK;
    if (d > 6.9f) return shade(face[heavy][0], PAPER, .55f);
    if (kick ? y > -5 && y < 4.4f && inside(boot, sizeof boot / sizeof *boot, x, y) : inside(fist, sizeof fist / sizeof *fist, x, y))
        return PAPER;
    return shade(face[heavy][0], face[heavy][1], (y + 7) / 14);
}

static uint32_t assist(int second, float x, float y) {
    static const Stroke a[] = { { -5.1f, 3.6f, -3, -3.6f, .8f }, { -3, -3.6f, -.9f, 3.6f, .8f }, { -4.3f, 1.4f, -1.7f, 1.4f, .7f } };
    static const Stroke one[] = { { 3.2f, -3.6f, 3.2f, 3.6f, .85f }, { 1.6f, -2.3f, 3.2f, -3.6f, .75f } };
    static const Stroke two[] = { { 1.5f, -2.5f, 2.3f, -3.6f, .75f }, { 2.3f, -3.6f, 4, -3.6f, .75f }, { 4, -3.6f, 4.8f, -2.5f, .75f },
                                  { 4.8f, -2.5f, 4.6f, -.9f, .75f }, { 4.6f, -.9f, 1.4f, 3.6f, .75f }, { 1.4f, 3.6f, 4.9f, 3.6f, .75f } };
    /* a square with round corners: not to be taken for a heavy attack */
    float d = length(fmaxf(fabsf(x) - 5.4f, 0), fmaxf(fabsf(y) - 5.4f, 0));
    if (d > 3.3f) return 0;
    if (d > 2.4f) return INK;
    if (inside(a, 3, x, y) || (second ? inside(two, 6, x, y) : inside(one, 2, x, y))) return PAPER;
    if (d > 1.5f) return 0xFFFFD06Au;
    return shade(0xFFC07A12u, 0xFF5E3204u, (y + 7) / 14);
}

static uint32_t symbol(int n, float x, float y) {
    if (n < ARROWS) return arrow(n, x, y);
    if (n >= ARROWS + BUTTONS + DIGITS) return attack(n - ARROWS - BUTTONS - DIGITS, x + y > 0, x, y);    /* both strengths' colors */
    n -= ARROWS;
    if (n == 6) {
        static const Stroke t[] = { { -3.2f, -3.7f, 3.2f, -3.7f, 1 }, { 0, -3, 0, 4, 1 } };
        float d = length(x, y);
        if (d > 8.9f) return 0;
        if (d > 7.9f) return INK;
        if (inside(t, 2, x, y)) return PAPER;
        return shade(0xffb66bef, 0xff622b91, (y + 7) / 14);
    }
    return n < 4 ? attack(n >> 1, n & 1, x, y) : assist(n & 1, x, y);
}

/* ---- the sheet: each symbol and digit in a square cell ---- */

static struct {
    uint32_t *px;
    int cell, lettered;     /* lettered: with the disc's digits */
    float scale;
} sheet;

/* The capitals' height at which every digit, its outline too, keeps clear of the next one's face. */
static float digits_cap(void) {
    char s[2] = { '0', 0 };
    float cap = CAP;
    for (; s[0] <= '9'; ++s[0]) cap = type_fit(cap, DIGIT - 1.25f, s);
    return cap;
}

static void digit(uint32_t *to, int cell, float k, int n, float cap) {
    char s[2] = { (char)('0' + n), 0 };
    if (cap > 0) {
        static const TypeStyle style = { 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFF000000u, .8f };
        type_draw(to, cell, cell, k, (CELL - type_width(cap, s)) * .5f, (CELL - cap) * .5f, cap, &style, s);
        return;
    }
    int size = (int)(k + .5f) > 0 ? (int)(k + .5f) : 1, x = (cell - 5 * size) / 2, y = (cell - 7 * size) / 2;
    menu_text(to, cell, cell, x + size, y + size, s, 0xFF000000u, size);
    menu_text(to, cell, cell, x, y, s, 0xFFFFFFFFu, size);
}

static int sheet_ready(float k) {
    int lettered = type_ready();
    if (sheet.px && sheet.scale == k && sheet.lettered == lettered) return 1;
    int cell = (int)ceilf(CELL * k);
    uint32_t *px = calloc((size_t)cell * cell, ART * sizeof *px);
    if (!px) return 0;
    float cap = lettered ? digits_cap() : 0;
    for (int n = 0; n < ART; ++n) {
        uint32_t *to = px + (size_t)n * cell * cell;
        if (n >= ARROWS + BUTTONS && n < ARROWS + BUTTONS + DIGITS) {
            digit(to, cell, k, n - ARROWS - BUTTONS, cap);
            continue;
        }
        for (int y = 0; y < cell; ++y) {
            for (int x = 0; x < cell; ++x) {
                unsigned sum[3] = {0}, hits = 0;
                for (int s = 0; s < SAMPLES * SAMPLES; ++s) {
                    uint32_t c = symbol(n, (x + (s % SAMPLES + .5f) / SAMPLES - cell * .5f) / k,
                                        (y + (s / SAMPLES + .5f) / SAMPLES - cell * .5f) / k);
                    if (!c) continue;
                    hits++;
                    for (int i = 0; i < 3; ++i) sum[i] += c >> i * 8 & 255;
                }
                if (!hits) continue;
                uint32_t out = (hits * 255 / (SAMPLES * SAMPLES)) << 24;
                for (int i = 0; i < 3; ++i) out |= (sum[i] + hits / 2) / hits << i * 8;
                to[y * cell + x] = out;
            }
        }
    }
    free(sheet.px);
    sheet.px = px, sheet.cell = cell, sheet.scale = k, sheet.lettered = lettered;
    return 1;
}

/* ---- the layer ---- */

static uint32_t over(uint32_t top, uint32_t under) {
    unsigned a = top >> 24, b = under >> 24;
    if (a == 255 || !b) return top;
    unsigned kept = b * (255 - a), alpha = a * 255 + kept;    /* of 255 * 255 */
    uint32_t out = ((alpha + 127) / 255) << 24;
    for (int sh = 0; sh < 24; sh += 8)
        out |= (((top >> sh & 255) * a * 255 + (under >> sh & 255) * kept + alpha / 2) / alpha) << sh;
    return out;
}

static void stamp(uint32_t *pixels, int w, int h, int n, float cx, float cy) {
    const uint32_t *from = sheet.px + (size_t)n * sheet.cell * sheet.cell;
    /* halves go the same way on both sides of zero, or the hundreds would stand a pixel apart */
    int left = (int)floorf(cx - sheet.cell * .5f + .5f), top = (int)floorf(cy - sheet.cell * .5f + .5f);
    for (int y = 0; y < sheet.cell; ++y) {
        if ((unsigned)(top + y) >= (unsigned)h) continue;
        for (int x = 0; x < sheet.cell; ++x) {
            uint32_t c = from[y * sheet.cell + x], *to;
            if (!(c >> 24) || (unsigned)(left + x) >= (unsigned)w) continue;
            to = &pixels[(top + y) * w + left + x];
            *to = over(c, *to);
        }
    }
}

/* Navy, thinner toward the fighters. */
static void backdrop(uint32_t *pixels, int w, int h, int side, float k, int top) {
    int wide = (int)lroundf(TRAINING_INPUTS_W * k), y0 = (int)lroundf(top * k), y1 = (int)lroundf(TRAINING_INPUTS_BOTTOM * k);
    if (y1 > h) y1 = h;
    for (int y = y0; y < y1; ++y) {
        uint32_t *to = &pixels[y * w + (side ? w - 1 : 0)];
        for (int i = 0; i < wide && i < w; ++i, to += side ? -1 : 1)
            *to = over((uint32_t)(168 - 104 * i / wide) << 24 | 0x000C1A58u, *to);
    }
}

/* Clockwise from the right, as the arrows are turned. -1 with the stick in the middle. */
static int heading(unsigned inputs) {
    static const signed char turn[3][3] = { { 5, 6, 7 }, { 4, -1, 0 }, { 3, 2, 1 } };
    int x = !!(inputs & TRAINING_IN_RIGHT) - !!(inputs & TRAINING_IN_LEFT);
    int y = !!(inputs & TRAINING_IN_DOWN) - !!(inputs & TRAINING_IN_UP);
    return turn[y + 1][x + 1];
}

static void line(uint32_t *pixels, int w, int h, int side, float k, float y, const Stretch *s) {
    float right = side ? w - MARGIN * k : (MARGIN + COUNT) * k;     /* the count's */
    float x = (MARGIN + COUNT + 3 + PITCH * .5f) * k, step = PITCH * k;
    int turn = heading(s->inputs), n = s->frames, i = 0;
    do {
        stamp(pixels, w, h, ARROWS + BUTTONS + n % 10, right - (i++ + .5f) * DIGIT * k, y);
    } while (n /= 10);
    /* both columns have the count at the picture's edge and grow toward the fighters */
    if (turn >= 0 && (s->inputs >> 4) == (1u << BUTTONS) - 1) step = 16 * k;
    if (side) x = w - x, step = -step;
    if (turn >= 0) {
        stamp(pixels, w, h, turn, x, y);
        x += step;
    }
    for (int b = 0; b < BUTTONS; ++b) {
        if (!(s->inputs & (unsigned)TRAINING_IN_LP << b)) continue;
        stamp(pixels, w, h, ARROWS + b, x, y);
        x += step;
    }
}

void host_training_inputs_draw(uint32_t *pixels, int w, int h, int sides, int damage_sides) {
    if (!pixels || w <= 0 || h <= 0 || !(sides & 3)) return;
    float k = h / 480.0f;
    for (int side = 0; side < 2; ++side) {
        const History *from = &history[side];
        int top = damage_sides >> side & 1 ? TRAINING_INPUTS_UNDER_DAMAGE : TRAINING_INPUTS_TOP;
        int rows = (TRAINING_INPUTS_BOTTOM - top) / ROW;
        if (!(sides >> side & 1) || !from->count || !sheet_ready(k)) continue;
        backdrop(pixels, w, h, side, k, top);
        for (int i = 0; i < rows && i < from->count; ++i)
            line(pixels, w, h, side, k, (top + 2 + ROW * (i + .5f)) * k, &from->row[(from->newest + i) % ROWS]);
    }
}

void host_training_input_button(uint32_t *pixels, int w, int h, int key, int x, int y) {
    if ((unsigned)key > TRAINING_KEY_K || !sheet_ready(h / 480.0f)) return;
    stamp(pixels, w, h, key < TRAINING_KEY_P ? ARROWS + key : ARROWS + BUTTONS + DIGITS + key - TRAINING_KEY_P, x, y);
}

void host_training_input_arrow(uint32_t *pixels, int w, int h, int direction, int x, int y) {
    static const int turn[] = { -1, 3, 2, 1, 4, -1, 0, 5, 6, 7 };
    if ((unsigned)direction < 10 && turn[direction] >= 0 && sheet_ready(h / 480.0f))
        stamp(pixels, w, h, turn[direction], x, y);
}
