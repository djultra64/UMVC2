/* The globe is drawn once. Each side owns its half of a shared cursor. */
#include <string.h>

#include "team_hud.h"
#include "color_ui.h"
#include "team_mark.h"
#include "menu_font.h"
#include "../nl/nl_port.h"

typedef struct {
    int id;
    int sides;
    float rect[4];
} Tile;

static Tile focus[2];
static int opponent = -1;

void host_team_opponent(int side) {
    opponent = side;
}

void host_team_tile(int id, const void *obj, const float *matrix) {
    int sides = team_focus(session_selection(), id);
    if (!sides) return;
    Tile *tile = &focus[sides == 2];
    tile->id = id;
    tile->sides = nl_object_bounds(obj, matrix, tile->rect) ? sides : 0;
}

static void rect(uint32_t *buf, int x, int y, int w, int h, uint32_t color) {
    for (int row = y; row < y + h; ++row) {
        if ((unsigned)row >= RD_HEIGHT) continue;
        for (int col = x; col < x + w; ++col)
            if ((unsigned)col < RD_WIDTH) buf[row * RD_WIDTH + col] = color;
    }
}

static void outline(uint32_t *buf, int x0, int y0, int x1, int y1, int side, int shared,
                    int thickness, uint32_t color) {
    int mid = (x0 + x1) / 2;
    int l = shared && side ? mid : x0;
    int r = shared && !side ? mid : x1;
    rect(buf, l, y0, r - l, thickness, color);
    rect(buf, l, y1 - thickness, r - l, thickness, color);
    if (!shared || !side) rect(buf, x0, y0, thickness, y1 - y0, color);
    if (!shared || side) rect(buf, x1 - thickness, y0, thickness, y1 - y0, color);
}

static int clamp(int n, int lo, int hi) {
    return n < lo ? lo : n > hi ? hi : n;
}

static void markers(uint32_t *buf, const Tile *t, const TeamSelection *s, int inset) {
    const uint32_t ink = 0xFF071533u;
    int shared = t->sides == 3;
    if (!t->sides || team_focus(s, t->id) != t->sides) return;
    float l = t->rect[0] + RD_X0, r = t->rect[2] + RD_X0;
    float top = t->rect[1], bottom = t->rect[3];
    int end = RD_WIDTH - inset;
    if (!(l < end && r > inset && top < RD_HEIGHT && bottom > 0)) return;
    int x0 = l > inset + 2 ? (int)l - 1 : inset + 1;
    int x1 = r < end - 3 ? (int)r + 2 : end - 1;
    int y0 = top > 2 ? (int)top - 1 : 1;
    int y1 = bottom < RD_HEIGHT - 3 ? (int)bottom + 2 : RD_HEIGHT - 1;
    outline(buf, x0 - 1, y0 - 1, x1 + 1, y1 + 1, 0, 0, 5, ink);
    for (int side = 0; side < 2; ++side) {
        if (!(t->sides & (1 << side))) continue;
        int blocked = team_preview(s, side).reason != TEAM_OK;
        uint32_t color = side ? 0xFFFFCD41u : 0xFF56ECFFu;
        int tag_w = blocked ? 22 : 16;
        int x = clamp(side ? x1 - tag_w : x0, inset + 1, end - tag_w - 1);
        int y = clamp(side ? y1 - 9 : y0 - 2, 1, RD_HEIGHT - 12);
        outline(buf, x0, y0, x1, y1, side, shared, 3, color);
        outline(buf, x0, y0, x1, y1, side, shared, 1, 0xFFFFFFFFu);
        rect(buf, x - 1, y - 1, tag_w + 2, 13, ink);
        rect(buf, x, y, tag_w, 11, color);
        menu_text(buf, RD_WIDTH, RD_HEIGHT, x + 2, y + 2, side ? "2P" : "1P", ink, 1);
        if (blocked) menu_text(buf, RD_WIDTH, RD_HEIGHT, x + 15, y + 2, "X", 0xFF9E1128u, 1);
    }
}

const uint32_t *team_layer(int x0) {
    static uint32_t pixels[RD_WIDTH * RD_HEIGHT];
    const TeamSelection *s = session_selection();
    int cpu = opponent;
    opponent = -1;
    /* Local rematches and Ultimate's exit confirmation use the native pause window. */
    if (session_rematch()->active) return NULL;
    if ((unsigned)cpu < 2 && s->rules == RULE_JWONG) {
        memset(focus, 0, sizeof focus);
        memset(pixels, 0, sizeof pixels);
        team_opponent_draw(pixels, RD_WIDTH, RD_HEIGHT, cpu, s);
        return pixels;
    }
    if (!team_selecting(s) || (s->cursor[0] < 0 && s->cursor[1] < 0)) {
        memset(focus, 0, sizeof focus);
        return NULL;
    }
    if (s->rules == RULE_ULTIMATE) return NULL;
    memset(pixels, 0, sizeof pixels);
    markers(pixels, &focus[0], s, x0);
    markers(pixels, &focus[1], s, x0);
    memset(focus, 0, sizeof focus);
    team_hud_draw(pixels, RD_WIDTH, RD_HEIGHT, x0, s);
    return pixels;
}

/* Software presentation and off-screen captures use the same ARGB layer. */
static uint32_t downsample(const uint32_t *src, int pitch) {
    uint32_t a = src[0], b = src[1], c = src[pitch], d = src[pitch + 1];
    if (a == b && b == c && c == d) return a;
    /* Average in premultiplied alpha so transparent edges stay bright. */
    unsigned weight = (a >> 24) + (b >> 24) + (c >> 24) + (d >> 24);
    if (!weight) return 0;
    uint32_t out = ((weight + 2) / 4) << 24;
    for (int sh = 0; sh < 24; sh += 8) {
        unsigned sum = (a >> sh & 255) * (a >> 24) + (b >> sh & 255) * (b >> 24) +
                       (c >> sh & 255) * (c >> 24) + (d >> sh & 255) * (d >> 24);
        out |= ((sum + weight / 2) / weight) << sh;
    }
    return out;
}

static void overlay(uint32_t *pixels, int w, int h, const uint32_t *layer, int scale) {
    int pitch = RD_WIDTH * scale;
    int half = scale == 2 && w == RD_WIDTH && h == RD_HEIGHT;
    for (int y = 0; y < h; ++y) {
        const uint32_t *row = layer + (y * RD_HEIGHT * scale / h) * pitch;
        for (int x = 0; x < w; ++x) {
            uint32_t color = half ? downsample(row + x * 2, pitch) : row[x * pitch / w];
            unsigned a = color >> 24;
            if (!a) continue;
            uint32_t *p = pixels + y * w + x;
            if (a == 255) {
                *p = color;
            } else {
                uint32_t bg = *p;
                *p = 0xFF000000u;
                for (int shift = 0; shift <= 16; shift += 8) {
                    unsigned channel = ((color >> shift & 255) * a + (bg >> shift & 255) * (255 - a) + 127) / 255;
                    *p |= channel << shift;
                }
            }
        }
    }
}

void team_overlay(uint32_t *pixels, int w, int h, const uint32_t *layer) {
    overlay(pixels, w, h, layer, 1);
}

void color_overlay(uint32_t *pixels, int w, int h, const uint32_t *layer) {
    overlay(pixels, w, h, layer, 2);
}
