/* Presentation only. The disc supplies the poses, portraits, lettering and
   scrolling relief. The glass, chrome and lights are drawn at 2x here. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "color_editor.h"
#include "color_preview.h"
#include "color_portrait.h"
#include "color_pick.h"
#include "color_store.h"
#include "color_ui.h"
#include "input_sdl.h"
#include "menu_type.h"
#include "team_roster.h"
#include "rd.h"

#define WHITE 0xFFFFFFFFu
#define ICE   0xFF7BF8FFu
#define GOLD  0xFFFFDC32u
#define PINK  0xFFFF65CAu
#define INK   0xFF080722u
#define FAINT 0xFFABB3D2u
#define GOOD  0xFF75FFACu
#define ALERT 0xFFFF967Fu

static const char *const attacks[6] = {
    "LIGHT PUNCH", "HEAVY PUNCH", "ASSIST 1", "LIGHT KICK", "HEAVY KICK", "ASSIST 2"
};

enum { W = 2 * RD_PAGE_W, H = 2 * RD_HEIGHT, THUMB = 76, FLOOR = 332 };
static uint32_t portraits[59][THUMB * THUMB];
static signed char loaded[59];
static ColorEditor edit;
static uint32_t layer[W * H];
static int player, redraw, tick, preparing;
static int glyphs[ACTIONS];

int host_editor_active(void) {
    return edit.screen != COLOR_CLOSED;
}

void host_editor_open(const signed char grid[8][8], const signed char *counts, uint32_t low, uint32_t high) {
    int x = edit.x, y = edit.y, last = edit.fighter;
    editor_open(&edit, grid, counts, low, high);
    if (grid[y][x] == last && last >= 0) {
        edit.x = x;
        edit.y = y;
        edit.fighter = last;
    }
    player = input_last_player();
    input_require_release(0);
    input_require_release(1);
    redraw = 1;
    preparing = 1;
    tick = 0;
}

void host_editor_close(void) {
    edit.screen = COLOR_CLOSED;
    color_preview_free();
    color_portrait_free();
    memset(loaded, 0, sizeof loaded);
}

int host_editor_move(void) {
    preparing = 0;  /* Input is live at the end of the native fade. */
    enum ColorScreen before = edit.screen;
    const char *notice = edit.notice;
    int was_comparing = edit.comparing;
    int sound = editor_players(&edit, host_team_buttons(0), host_team_buttons(1), input_last_player(), &player);
    if (sound || notice != edit.notice || was_comparing != edit.comparing) redraw = 1;
    if (before != edit.screen) {
        input_require_release(0);
        input_require_release(1);
        if (edit.screen == COLOR_CLOSED) host_editor_close();
    }
    return sound;
}

/* The layer as the picture shows it. 4:3: a whole page smaller (rows: only those of the page from top to bottom), or the
   match's notices (page 0), which are placed in the picture itself, as they are. */
#if RD_WIDTH == RD_PAGE_W
#define shown(page, top, bottom) layer
#define OUT layer
#else
#include "page_fit.h"
static uint32_t narrow[2 * RD_WIDTH * H];
#define OUT narrow
static const uint32_t *shown(int page, int top, int bottom) {
    if (page) {
        int high = 2 * RD_WIDTH * H / W, above = (H - high) / 2;
        page_fit(narrow, 2 * RD_WIDTH, H, layer, W, H, bottom >= H ? 0 : above + top * high / H - 2,
                 bottom >= H ? H : above + bottom * high / H + 3);
    } else {
        for (int y = 0; y < H; ++y) memcpy(narrow + y * 2 * RD_WIDTH, layer + y * W, 2 * RD_WIDTH * sizeof *layer);
    }
    return narrow;
}
#endif

int color_layer_scale(const uint32_t *pixels) {
    return pixels == OUT ? 2 : 1;
}

/* Mix straight channels at 8-bit precision. */
static uint32_t mix(uint32_t a, uint32_t b, int t) {
    if (t <= 0) return a;
    if (t >= 256) return b;
    const uint32_t mask = 0xFF00FF;
    uint32_t rb = (a & mask) * (256 - t) + (b & mask) * t;
    uint32_t ag = (a >> 8 & mask) * (256 - t) + (b >> 8 & mask) * t;
    return (rb >> 8 & mask) | (ag & ~mask);
}

static void span(int x, int y, int w, uint32_t color) {
    if (x < 0) { w += x; x = 0; }
    if (x + w > W) w = W - x;
    if ((unsigned)y >= H || w <= 0) return;
    uint32_t *row = &layer[y * W + x];
    for (int i = 0; i < w; ++i) row[i] = color;
}

static void box(int x, int y, int w, int h, uint32_t color) {
    for (int j = 0; j < 2 * h; ++j) span(2 * x, 2 * y + j, 2 * w, color);
}

static void rim(int x, int y, int w, int h, int n, uint32_t c) {
    box(x, y, w, n, c);
    box(x, y + h - n, w, n, c);
    box(x, y, n, h, c);
    box(x + w - n, y, n, h, c);
}

static TypeStyle style(uint32_t color, float cap) {
    uint32_t top = mix(color, WHITE, 130), bottom = color;
    if (color == WHITE) bottom = 0xFFB4DAFF;
    if (color == GOLD) { top = 0xFFFFFF79; bottom = 0xFFFFAD12; }
    return (TypeStyle){top, bottom, 0xFF070419, cap * .101f};
}

/* Sizing and rasterizing all the swatch numbers and legends is the costly
   part of a key repeat. Keep a bounded set of text runs with transparent
   edges so they can be reused over different pills and colors. */
static void label(int cx, int cy, int width, int cap, uint32_t color, const char *s) {
    typedef struct {
        char text[64];
        uint32_t color, *image;
        int width, cap, w, h;
    } Run;
    enum { RUNS = 160, PIXELS = 1024 * 1024 };
    static Run cache[RUNS];
    static uint32_t pixels[PIXELS];
    static int used, next;
    int i;
    for (i = 0; i < RUNS; ++i) {
        const Run *r = &cache[i];
        if (r->color == color && r->cap == cap && r->width == width && !strcmp(r->text, s)) break;
    }
    if (i == RUNS) {
        if (!type_ready()) return;
        float height = type_fit(cap, width, s), ink = type_width(height, s);
        TypeStyle face = style(color, height);
        int w = 2 * (int)ceilf(ink + height*.4f), h = 2 * (int)ceilf(height*1.5f);
        if (w*h > PIXELS) return;
        if (used + w*h > PIXELS) used = 0;
        /* Wrap without invalidating the whole alphabet on a single move. */
        for (int k = 0; k < RUNS; ++k) {
            Run *old = &cache[k];
            if (old->image && old->image < pixels + used + w*h && old->image + old->w*old->h > pixels + used)
                old->color = 0;
        }
        i = next;
        next = (next + 1) % RUNS;
        Run *r = &cache[i];
        *r = (Run){.width = width, .cap = cap, .color = color, .image = pixels+used, .w = w, .h = h};
        snprintf(r->text, sizeof r->text, "%s", s);
        memset(r->image, 0, w*h*sizeof *pixels);
        type_draw(r->image, w, h, 2, w*.25f - ink*.5f, h*.25f - height*.5f, height, &face, s);
        used += w*h;
    }
    const Run *r = &cache[i];
    int x = 2*cx - r->w/2, y = 2*cy - r->h/2;
    for (int j = 0; j < r->h; ++j) {
        if ((unsigned)(y+j) >= H) continue;
        uint32_t *row = layer + (y+j)*W;
        for (int k = 0; k < r->w; ++k) {
            uint32_t c = r->image[j*r->w+k];
            unsigned a = c >> 24;
            if (!a || (unsigned)(x+k) >= W) continue;
            uint32_t dst = row[x+k];
            if (a == 255 || !(dst >> 24)) row[x+k] = c;
            else row[x+k] = mix(dst, c | 0xFF000000, a);
        }
    }
}

/* A thin bright edge catches light above a dark reflected horizon. */
static uint32_t metal(int v) {
    if (v < 104) return mix(0xFF7888BB, WHITE, v * 3);
    if (v < 150) return mix(0xFF333552, 0xFF58699F, (v - 104) * 5);
    return mix(0xFF58699F, 0xFFF5D9FF, (v - 150) * 3);
}

enum Finish { GLASS, STEEL, VALUE, SELECTED, DIM, KEY, BUTTON };
static void plate(int x, int y, int w, int h, enum Finish finish) {
    int panel = finish == GLASS, key = finish == KEY, hot = finish == SELECTED;
    int radius = panel ? 24 : key ? 7 : h;
    int bevel = panel ? 8 : key ? 3 : 5;
    uint32_t top = 0xFF638CAC, bottom = 0xFF2C526F;
    if (panel) { top = 0xE41B2552; bottom = 0xE614113B; }
    if (finish == VALUE) { top = 0xFF531D65; bottom = 0xFF281437; }
    if (key || finish == BUTTON) { top = 0xFF4D506D; bottom = 0xFF171A38; }
    if (finish == DIM) { top = 0xFF484A68; bottom = 0xFF21243E; }
    if (hot) { top = 0xFFD820AE; bottom = 0xFF7E0D62; }
    for (int j = 0; j < h * 2; ++j) {
        int d = j < h ? j : 2 * h - j - 1;
        int cut = d >= radius ? 0 : radius - d;
        if (!panel && cut) cut = radius - (int)sqrtf((float)(radius * radius - cut * cut));
        int left = 2 * x + cut, n = 2 * (w - cut), v = 128 * j / h;
        uint32_t c = mix(top, bottom, v);
        if (v < 112) c = mix(c, WHITE, (112 - v) * (panel ? 1 : 2) / 4);
        if (d < bevel + 3) c = mix(c, INK, (bevel + 3 - d) * 24);
        uint32_t rail = metal(v);
        if (finish == VALUE) rail = mix(rail, 0xFFFF32D2, 150);
        if (hot) rail = mix(0xFFFFFFAE, 0xFFFF9227, v);
        if (d < bevel && d > 0) rail = mix(rail, j < h ? WHITE : INK, (bevel - d)*125/bevel);
        if (d == 0) rail = INK;
        if (d == 1 && j < h) rail = WHITE;
        span(left, 2*y + j, n, rail);
        if (d < bevel) continue;
        int side = bevel + (cut > 0 ? bevel / 2 : 0);
        span(left + side, 2*y + j, n - side * 2, c);
        layer[(2*y + j) * W + left] = INK;
        layer[(2*y + j) * W + left + n - 1] = INK;
        if (panel) {
            for (int k = 1; k < side; ++k) {
                layer[(2*y + j) * W + left + k] = metal(255 - k * 255 / side);
                layer[(2*y + j) * W + left + n - 1 - k] = metal(k * 255 / side);
            }
        }
    }
}

/* The cursor pulses in place. Only these highlights need to change on idle frames. */
enum { SHINE_W = 84, SHINE_H = 26 };
static struct {
    int x, y, w, h, square, shine;
    uint32_t under[SHINE_H][SHINE_W];
} focus;

static void cursor(int x, int y, int w, int h, int square) {
    focus.x = x; focus.y = y; focus.w = w; focus.h = h; focus.square = square;
    focus.shine = 0;
}

static void pulse(void) {
    if (!focus.w) return;
    int t = (int)(127 + 126 * sinf(.083f * tick));
    uint32_t glow = mix(0xFFFFAB15, 0xFFFFFF9A, t);
    int x = focus.x, y = focus.y, w = focus.w, h = focus.h;
    int top = 2*y - SHINE_H/2 + 3;
    if (focus.shine) {
        for (int j = 0; j < SHINE_H; ++j)
            memcpy(layer + (top+j)*W + focus.shine, focus.under[j], sizeof focus.under[j]);
        focus.shine = 0;
    }
    if (focus.square) {
        rim(x, y, w, h, 3, glow);
        for (int i = 0; i < 2; ++i) {
            for (int j = 0; j < 2; ++j) {
                box(x - 1 + i * (w - 10), y - 1 + j * (h - 3), 12, 5, WHITE);
                box(x - 1 + i * (w - 3), y - 1 + j * (h - 10), 5, 12, WHITE);
            }
        }
    } else {
        box(x + h/2, y + 1, w - h, 1, glow);
        box(x + h/2, y + h - 2, w - h, 1, glow);
    }
    /* One specular glint travels along the selected rail. Save its small
       footprint so the rest of the picture can stay untouched. */
    if (tick >= 84) return;
    int left = 2*x + w + (tick - 42)*(w - 16)/42 - SHINE_W/2;
    int strength = 42 - abs(tick - 42);
    focus.shine = left;
    for (int j = 0; j < SHINE_H; ++j) {
        uint32_t *row = layer + (top+j)*W + left;
        memcpy(focus.under[j], row, sizeof focus.under[j]);
        for (int k = 0; k < SHINE_W; ++k) {
            int dx = abs(k - SHINE_W/2), dy = abs(j - SHINE_H/2);
            int a = 340 - 8*dx - 26*dy - dx*dy*2;
            if (a <= 0) continue;
            int intensity = strength*a/42;
            if (!(row[k] >> 24)) row[k] = ((unsigned)(intensity/2) << 24) | 0xFFFFA0;
            else row[k] = mix(row[k], WHITE, intensity);
        }
    }
}

static void pill(int x, int y, int w, int h, const char *s, int active, int enabled) {
    plate(x, y, w, h, active ? SELECTED : enabled ? STEEL : DIM);
    label(x + w/2, y + h/2, w - 20, 15, active ? GOLD : enabled ? WHITE : FAINT, s);
    if (active) cursor(x, y, w, h, 0);
}

/* The tilted DM0C medallion, including the two lines of disc type. */
static void medallion(void) {
    enum { TW = 560, TH = 360 };
    static uint32_t text[TW * TH];
    static int ready;
    for (int i = 0; !ready && i < 2; ++i) {
        const char *s = i ? "EDIT" : "COLOR";
        float cap = type_fit(17, 85, s);
        TypeStyle title = {0xFFFFFF4A, 0xFFFFC317, 0xFF100512, 2.15f};
        type_draw(text, TW, TH, 4, 70 - type_width(cap, s)/2, 34 + i*22 - cap/2, cap, &title, s);
    }
    ready = type_ready();
    for (int j = -88; j <= 88; ++j) {
        for (int i = -138; i <= 138; ++i) {
            float u = i * .965926f - j * .258819f, v = i * .258819f + j * .965926f;
            float d = u*u/(129*129) + v*v/(73*73);
            if (d > 1.06f) continue;
            uint32_t c = 0xFFEF43DB;
            if (d < .92f) c = metal(128 - (int)(v * 1.7f + u * .36f));
            if (d < .74f) {
                c = mix(0xFFFCEBFF, 0xFFCD6BDB, 128 + (int)(v * 1.55f));
                if (v < -4) c = mix(c, WHITE, 49);
                uint32_t p = text[(int)(180 + v*2) * TW + (int)(280 + u*2)];
                c = mix(c, p | 0xFF000000, p >> 24);
            }
            uint32_t *pixel = &layer[(90 + j) * W + 203 + i];
            *pixel = d < 1.035f ? c : mix(*pixel, c, (int)((1.06f - d)*10240));
        }
    }
}

static void stripe(int y, int h) {
    for (int j = 0; j < h * 2; ++j) {
        span(0, y*2+j, W, mix(0xFFFB62F2, 0xFFC825C7, j * 128/h));
        int x = 1370 - j;
        span(x, y*2+j, W-x, 0xFFB326BA);
        span(x + 14, y*2+j, 23, 0xFFEA52D7);
        span(x + 49, y*2+j, 10, 0xFFEA52D7);
    }
}

static int icon_width(int action) {
    char s[32];
    input_prompt(player, action, s, sizeof s);
    int button = input_prompt_button(player, action);
    if (button >= SDL_GAMEPAD_BUTTON_SOUTH && button <= SDL_GAMEPAD_BUTTON_NORTH) return 26;
    int width = (int)type_width(12, s) + 14;
    return width < 27 ? 27 : width > 85 ? 85 : width;
}

static void icon(int cx, int cy, int action) {
    char s[32];
    input_prompt(player, action, s, sizeof s);
    int w = icon_width(action), button = input_prompt_button(player, action);
    int face = button >= SDL_GAMEPAD_BUTTON_SOUTH && button <= SDL_GAMEPAD_BUTTON_NORTH;
    int ps = face && input_family(player) == FAMILY_PS;
    plate(cx - w/2, cy - 13, w, 26, face ? BUTTON : KEY);
    if (!ps) {
        label(cx, cy, w - 8, face ? 15 : 12, WHITE, s);
        return;
    }
    /* PlayStation face symbols follow physical position. */
    for (int j = -16; j <= 16; ++j) {
        for (int i = -16; i <= 16; ++i) {
            int x = abs(i), y = abs(j);
            uint32_t c = 0;
            switch (button) {
            case SDL_GAMEPAD_BUTTON_SOUTH: if (abs(x-y) <= 3 && x+y < 24) c = ICE; break;
            case SDL_GAMEPAD_BUTTON_EAST: if (x*x+y*y >= 100 && x*x+y*y < 225) c = ALERT; break;
            case SDL_GAMEPAD_BUTTON_WEST: if ((x >= 9 || y >= 9) && x < 14 && y < 14) c = PINK; break;
            case SDL_GAMEPAD_BUTTON_NORTH:
                if (2*x <= j+16 && j <= 12 && (j >= 8 || 2*x > j+7)) c = GOOD;
                break;
            }
            if (c) layer[(cy*2+j)*W + cx*2+i] = c;
        }
    }
}

typedef struct { int action; const char *verb; } Hint;

/* Old profiles may still bind Save to Start, which always confirms. */
static int shortcut(int action) {
    int key = glyphs[action];
    return key && key != glyphs[ACT_CONFIRM] && key != glyphs[ACT_START] &&
           key != glyphs[ACT_APPLY] && key != glyphs[ACT_BACK] && key != glyphs[ACT_EDITOR_BACK];
}

static void footer(const Hint *hints, int count, const char *help) {
    box(0, 428, RD_PAGE_W, 52, 0xC70A0822);
    stripe(428, 2);
    label(427, 440, 795, 12, edit.notice ? GOLD : ICE, edit.notice ? edit.notice : help);
    int width = 0;
    for (int i = 0; i < count; ++i)
        width += icon_width(hints[i].action) + 7 + (int)type_width(13, hints[i].verb);
    int gap = (RD_PAGE_W - width) / count;
    if (gap > 38) gap = 38;
    int x = (RD_PAGE_W - width - gap * (count - 1)) / 2;
    for (int i = 0; i < count; ++i) {
        int gw = icon_width(hints[i].action), tw = (int)type_width(13, hints[i].verb);
        icon(x + gw/2, 462, hints[i].action);
        label(x + gw + 7 + tw/2, 462, tw + 1, 13, WHITE, hints[i].verb);
        x += gw + 7 + tw + gap;
    }
}
#define FOOT(hints, help) footer((hints), (int)(sizeof(hints)/sizeof((hints)[0])), help)

static const uint32_t *portrait(int id) {
    if ((unsigned)id >= 59) return NULL;
    if (!loaded[id]) loaded[id] = color_portrait(id, portraits[id], THUMB) ? 1 : -1;
    return loaded[id] > 0 ? portraits[id] : NULL;
}

/* A wash of light on a curved backdrop, with an inset stage and a
   foreshortened grid. This pass is cached until the panel layout changes. */
static void stage(int x, int w, int cx, int warm) {
    uint32_t sky = warm ? 0xFF351349 : 0xFF101945;
    uint32_t light = warm ? 0xFFDF78C0 : 0xFF6ACFFA;
    uint32_t ring = warm ? 0xFFFFBAFC : 0xFFA8F5FF;
    int radius = w > 250 ? 113 : 90;
    for (int y = 87*2; y < 373*2; ++y) {
        int dy = y - FLOOR*2;
        int height = y - 174;
        int beam = 74 + height/4;
        int horizon = dy + 79;
        uint32_t *row = layer + y*W;
        for (int i = 2*x; i < 2*(x+w); ++i) {
            int dx = abs(i - 2*cx);
            int fill = 160 - (dx*dx)/550 - (dy+124)*(dy+124)/1000;
            uint32_t c = mix(sky, light, fill);
            if (dx < beam) c = mix(c, ring, 45 - dx*32/beam);
            if (dx < beam - 18 && dx > beam - 25) c = mix(c, ring, 24);
            if (dx >= beam + 12 && dx < beam + 65) c = mix(c, light, 20);
            if (horizon >= 0) {
                c = mix(sky, light, 113 - horizon/2);
                int line = (dx * 100 / (horizon + 40)) % 76;
                if (line < 2 || horizon == 0 || horizon == 13 || horizon == 36 ||
                    horizon == 67 || horizon == 109 || horizon == 160) c = mix(c, ring, 80);
                int r = dx*dx * 256 / (4*radius*radius) + dy*dy * 256 / (41*41);
                if (r < 315) c = mix(c, INK, 160);
                if (r < 282) c = mix(ring, light, 100);
                if (r < 263) c = sky;
                if (r < 248) c = mix(light, sky, r/2 + 4);
                if (r > 197 && r < 207) c = ring;
                if (r > 187 && r < 191) c = sky;
            } else if ((i & 7) == (y & 8)/2 && !(y & 3)) c = mix(c, ring, 36);
            row[i] = c;
        }
    }
}

static void backdrop(int editing) {
    /* Only the left side holds the stage. Caching both layouts here costs
       less than another full overlay and keeps Back as fast as moving. */
    enum { SW = 458*2, SH = 417*2 };
    static uint32_t scenery[2][SH][SW];
    static int ready[2];
    memset(layer, 0, sizeof layer);
    stripe(34, 23);
    if (editing) plate(466, 80, 364, 300, GLASS);
    if (ready[editing]) {
        for (int y = 0; y < SH; ++y)
            memcpy(layer + y*W, scenery[editing][y], sizeof scenery[0][0]);
        return;
    }
    if (editing) {
        plate(24, 80, 434, 300, GLASS);
        stage(30, 209, 135, 0);
        stage(243, 209, 347, 1);
    } else {
        plate(24, 80, 427, 337, GLASS);
        stage(30, 415, 311, 0);
    }
    medallion();
    for (int y = 0; y < SH; ++y)
        memcpy(scenery[editing][y], layer + y*W, sizeof scenery[0][0]);
    ready[editing] = 1;
}

/* The watermark takes its halftone from the very same select tile. */
static void watermark(void) {
    const uint32_t *tile = portrait(edit.fighter);
    if (!tile) return;
    for (int j = 0; j < 2*266; ++j) {
        int sy = 5 + (j * (THUMB - 10)) / (2*266);
        uint32_t *row = layer + (174 + j) * W + 60;
        for (int i = 0; i < 2*266; ++i) {
            int sx = 5 + (i * (THUMB - 10)) / (2*266);
            uint32_t p = tile[sy*THUMB + sx];
            int luma = ((p >> 16 & 255)*2 + (p >> 8 & 255)*5 + (p & 255)) / 8;
            int fade = 233 - i * 209/532;
            if (j > 407) fade = fade * (532-j)/125;
            if (i > 330) fade = fade * (532-i)/202;
            uint32_t c = mix(0xFF0C103E, 0xFF99B8EB, luma);
            if ((j & 3) == 0) c = mix(c, INK, 55);
            row[i] = mix(row[i], c, fade);
        }
    }
}

static void fighter(int cx, const uint16_t *body) {
    ColorPose p = color_preview_pose(cx*2, FLOOR*2, 200);
    if (!p.w || p.y < 0 || p.y + p.h > H) return;
    /* Project the ellipse through both soles. A horizontal oval leaves
       the rear foot above its shadow on deep stances. */
    int middle = (p.shadow_left + p.shadow_right) / 2;
    int rx = (p.shadow_right - p.shadow_left)*3/5 + 16, ry = 7 + rx/12;
    for (int i = -rx; i <= rx; ++i) {
        int x = middle + i;
        if (abs(x - 2*cx) >= 207) continue;
        int t = 128 + i*224/rx;
        t = t < 0 ? 0 : t > 256 ? 256 : t;
        int y = p.left_y + (p.right_y - p.left_y)*t/256;
        if (y > 2*356 - ry) y = 2*356 - ry;
        for (int j = -ry; j <= ry; ++j) {
            if (y+j < 0 || y+j >= 2*356) continue;
            int a = 335 - 335*i*i/(rx*rx) - 335*j*j/(ry*ry);
            uint32_t *dst = &layer[(y+j)*W+x];
            if (a > 0) *dst = mix(*dst, 0xFF0B0C31, a);
        }
    }
    color_preview_draw(layer, W, H, p, body);
}

static void grid(void) {
    for (int r = 0; r < 8; ++r) {
        for (int c = 0; c < 8; ++c) {
            int id = edit.grid[r][c];
            if ((unsigned)id >= 59) continue;
            int x = 476 + c * 43, y = 83 + r * 42;
            const uint32_t *tile = portrait(id);
            box(x - 2, y - 2, 42, 42, INK);
            rim(x - 1, y - 1, 40, 40, 1, 0xFFFFCF68);
            if (tile) {
                for (int j = 0; j < THUMB; ++j)
                    memcpy(layer + (2*y + j)*W + 2*x, tile + j*THUMB, THUMB*sizeof *tile);
            } else label(x+19, y+19, 37, 11, WHITE, team_name(id));
        }
    }
    int x = 476 + edit.x * 43, y = 83 + edit.y * 42;
    rim(x-10, y-10, 58, 58, 3, INK);
    rim(x-8, y-8, 54, 54, 4, 0xFFFF298D);
    rim(x-5, y-5, 48, 48, 2, INK);
    uint32_t face[88 * 88];
    if (color_portrait(edit.fighter, face, 88)) {
        for (int j = 0; j < 88; ++j)
            memcpy(layer + (2*y-6+j)*W + 2*x-6, face + j*88, 88*sizeof *face);
    }
    cursor(x-8, y-8, 54, 54, 1);
}

static void colors(void) {
    label(645, 93, 334, 13, ICE, "MATCH BUTTON");
    for (int i = 0; i < 6; ++i) {
        int y = 111 + i*52, action = editor_action(i), selected = i == edit.index;
        int unlocked = editor_unlocked(&edit, i);
        int saved = color_store_has("A1", edit.fighter, i);
        char s[8];
        snprintf(s, sizeof s, "%02d", i + 1);
        plate(466, y, 364, 44, selected ? SELECTED : unlocked ? STEEL : DIM);
        if (selected) cursor(466, y, 364, 44, 0);
        plate(472, y+5, 51, 34, VALUE);
        label(497, y+22, 36, 20, unlocked ? GOLD : FAINT, s);
        int gw = icon_width(action);
        int left = 549 + gw/2;
        if (gw > 39) left = 529 + gw;
        icon(left - gw/2, y+22, action);
        label((left+722)/2, y+22, 706-left, 14, !unlocked ? FAINT : selected ? GOLD : WHITE, attacks[action-ACT_B1]);
        label(767, y+22, 83, 11, !unlocked ? ALERT : saved ? GOOD : ICE,
              !unlocked ? "LOCKED" : saved ? "CUSTOM" : "ORIGINAL");
    }
}

static void fighter_name(int cx, int cy, int width, int cap, uint32_t color) {
    char name[40], *dst = name;
    for (const char *p = team_name(edit.fighter); *p && dst < name + sizeof name - 2; ++p) {
        if (*p == ' ') *dst++ = ' ';
        *dst++ = *p;
    }
    *dst = 0;
    label(cx, cy, width, cap, color, name);
}

static void roster(void) {
    int list = edit.screen == COLOR_LIST;
    label(427, 45, 420, 27, WHITE, list ? "COLOR  SELECT" : "FIGHTER  SELECT");
    watermark();
    if (color_preview_load(edit.fighter, edit.counts)) {
        const uint16_t *original = color_preview_factory(edit.index);
        uint16_t body[COLOR_ENTRIES];
        memcpy(body, original, sizeof body);
        if (editor_unlocked(&edit, edit.index))
            color_store_apply("A1", edit.fighter, edit.index, body, color_preview_banks());
        fighter(311, body);
    }
    /* Slashed name band, laid over the stage's bottom rail. */
    for (int j = 0; j < 85; ++j) {
        int x = 95 - j/2;
        span(x, 733+j, 793, j < 3 || j >= 82 ? 0xFFFFC5F6 : mix(0xFF981A89, 0xFF3D154E, j*3));
        for (int k = 0; k < 3; ++k) span(x+14+15*k, 733+j, 7, 0xFFF567B9);
    }
    fighter_name(242, 387, 330, 28, GOLD);
    if (list) colors();
    else grid();
    const Hint hints[] = {{ACT_CONFIRM, list ? "EDIT" : "SELECT"}, {ACT_BACK, "BACK"}};
    const char *help = list ? "CHOOSE A COLOR TO EDIT." : "CHOOSE A FIGHTER.";
    if (list && !editor_unlocked(&edit, edit.index)) help = "UNLOCK THIS COLOR IN SECRET FACTOR.";
    FOOT(hints, help);
}

static uint32_t shade(uint16_t value) {
    return 0xFF000000u | (uint32_t)((value >> 8) & 15) * 0x110000u |
           (uint32_t)((value >> 4) & 15) * 0x1100u | (value & 15) * 0x11u;
}

static void swatches(void) {
    char s[40];
    snprintf(s, sizeof s, "BANK %d / %d", edit.bank + 1, edit.banks);
    int bank = edit.row == ROW_BANK;
    plate(482, 91, 152, 28, bank ? SELECTED : edit.banks > 1 ? STEEL : VALUE);
    label(558, 105, 122, 14, bank ? GOLD : WHITE, s);
    if (bank) cursor(482, 91, 152, 28, 0);
    snprintf(s, sizeof s, "SWATCH %02d", edit.swatch);
    label(729, 105, 158, 15, ICE, s);
    for (int i = 0; i < 15; ++i) {
        int x = 486 + i%5 * 67, y = 130 + i/5 * 41;
        int offset = edit.bank * 16 + i + 1;
        uint16_t v = edit.draft[offset];
        int current = i + 1 == edit.swatch;
        uint32_t c = v & 0xF000 ? shade(v) : INK;
        box(x-2, y-2, 60, 34, INK);
        box(x-1, y-1, 58, 32, current ? ICE : 0xFFA99DCA);
        box(x, y, 56, 30, c);
        box(x, y, 56, 2, mix(c, WHITE, 96));
        box(x, y+28, 56, 2, mix(c, INK, 100));
        if (current && edit.row >= ROW_FIRST && edit.row <= ROW_LAST) {
            if (edit.screen == COLOR_RGB) rim(x-3, y-3, 62, 36, 2, ICE);
            else cursor(x-4, y-4, 64, 38, 1);
        }
        snprintf(s, sizeof s, "%02d", i + 1);
        label(x+12, y+21, 20, 10, current ? GOLD : WHITE, s);
        if (!(v & 0xF000)) label(x+32, y+9, 44, 10, FAINT, "LOCK");
        if (v != edit.saved[offset]) {
            box(x+46, y+3, 8, 8, INK);
            box(x+47, y+4, 6, 6, GOLD);
        }
    }
}

static void meters(void) {
    static const char *const channel[] = {"R", "G", "B", "ALL"};
    static const uint32_t lights[] = {0xFFFF3558, 0xFF2AE46E, 0xFF398FFF};
    int value = edit.draft[editor_offset(&edit)];
    for (int i = 0; i < 4; ++i) {
        int active = edit.screen == COLOR_RGB && edit.channel == i;
        int y = 267 + i*29;
        if (active) {
            plate(476, y-14, 344, 28, SELECTED);
            cursor(476, y-14, 344, 28, 0);
        }
        label(503, y, 39, 13, active ? GOLD : WHITE, channel[i]);
        plate(759, y-12, 51, 24, VALUE);
        if (i == 3) {
            label(637, y, 210, 12, active ? GOLD : ICE, "DARKEN  /  LIGHTEN");
            box(769, y-6, 31, 12, shade(value));
            rim(768, y-7, 33, 14, 1, WHITE);
            continue;
        }
        int n = (value >> (8 - 4*i)) & 15;
        for (int k = 0; k < 8; ++k) {
            int x = 530 + k*27;
            box(x-1, y-7, 26, 14, INK);
            box(x, y-6, 24, 12, 0xFF40436C);
            int width = n*192/15 - k*24;
            if (width <= 0) continue;
            if (width > 24) width = 24;
            box(x, y-6, width, 12, lights[i]);
            box(x, y-5, width, 3, mix(lights[i], WHITE, 135));
        }
        char s[8];
        snprintf(s, sizeof s, "%02d", n);
        label(784, y, 37, 13, active ? GOLD : WHITE, s);
    }
}

static const char *const tools[] = {"COPY", "PASTE", "UNDO", "RESTORE", "COMPARE", "SAVE"};

static void toolbar(void) {
    for (int i = 0; i < TOOL_COUNT; ++i) {
        int enabled = (i != TOOL_PASTE || edit.copied) && (i != TOOL_UNDO || edit.depth);
        int x = 25 + i*136;
        pill(x, 387, 125, 34, tools[i], edit.row == ROW_TOOLS && edit.tool == i, enabled);
        if (i == TOOL_SAVE && editor_dirty(&edit)) {
            box(x+98, 400, 8, 8, INK);
            box(x+99, 401, 6, 6, GOLD);
        }
    }
}

static void editing_page(void) {
    int compare = edit.comparing || edit.screen == COLOR_COMPARE;
    int color = edit.row == ROW_COLOR;
    fighter_name(315, 45, 271, 25, WHITE);
    plate(462, 24, 362, 42, color ? SELECTED : VALUE);
    if (color) cursor(462, 24, 362, 42, 0);
    char s[32];
    snprintf(s, sizeof s, "COLOR %02d", edit.index + 1);
    label(533, 45, 115, 16, GOLD, s);
    int action = editor_action(edit.index), gw = icon_width(action);
    icon(603 + gw/2, 45, action);
    label((1410 + gw)/2, 45, 195 - gw, 15, WHITE, attacks[action-ACT_B1]);

    fighter(135, NULL);
    fighter(347, compare ? NULL : edit.draft);
    label(135, 364, 180, 15, ICE, "ORIGINAL");
    label(347, 364, 185, 15, GOLD, compare ? "COMPARING" : "PREVIEW");
    swatches();
    meters();
    toolbar();
    if (edit.screen == COLOR_RGB) {
        static const Hint hints[] = {{ACT_CONFIRM, "APPLY"}, {ACT_BACK, "CANCEL"}, {ACT_COMPARE, "HOLD COMPARE"}};
        footer(hints, 2 + shortcut(ACT_COMPARE), "UP / DOWN  CHANNEL      LEFT / RIGHT  ADJUST");
    } else if (edit.screen == COLOR_TRANSFER) {
        const char *action = edit.row == ROW_BANK ? "BANK" : edit.tool == TOOL_COPY ? "COPY" : "PASTE";
        const Hint hints[] = {{ACT_CONFIRM, action}, {ACT_BACK, "CANCEL"}};
        FOOT(hints, edit.tool == TOOL_COPY ? "CHOOSE A SHADE TO COPY." : "CHOOSE THE DESTINATION SWATCH.");
    } else if (edit.screen == COLOR_COMPARE) {
        static const Hint hints[] = {{ACT_CONFIRM, "RETURN"}, {ACT_BACK, "BACK"}};
        FOOT(hints, "SHOWING ORIGINAL COLORS.");
    } else {
        const char *verb = "EDIT RGB";
        const char *help = editor_dirty(&edit) ? "UNSAVED CHANGES" : "CHOOSE A SWATCH.";
        if (edit.row == ROW_TOOLS) {
            verb = tools[edit.tool];
            static const char *const tips[] = {
                "CHOOSE A SHADE TO COPY.", "PASTE THE COPIED SHADE.", "UNDO THE LAST CHANGE.",
                "RESET THE DRAFT TO ORIGINAL COLORS.", "VIEW ORIGINAL COLORS.", "SAVE THIS DESIGN."
            };
            help = tips[edit.tool];
        } else if (color) {
            verb = "COLOR";
            help = "CHANGE THE MATCH COLOR.";
        } else if (edit.row == ROW_BANK) {
            verb = "BANK";
            help = "LEFT / RIGHT  CHANGE BANK";
        } else if (edit.bank && (edit.fighter == 11 || edit.fighter == 45 || edit.fighter == 52)) {
            help = "THIS BANK APPEARS IN OTHER POSES.";
        }
        Hint hints[4] = {{ACT_CONFIRM, verb}, {ACT_BACK, "BACK"}};
        int count = 2;
        if (shortcut(ACT_COMPARE)) hints[count++] = (Hint){ACT_COMPARE, "HOLD COMPARE"};
        if (shortcut(ACT_SAVE)) hints[count++] = (Hint){ACT_SAVE, "SAVE"};
        footer(hints, count, help);
    }
}

static void dialog(void) {
    focus.w = 0;
    for (int i = 0; i < W*H; ++i) layer[i] = 0xDB000000u | ((layer[i] >> 2) & 0x3F3F3Fu);
    if (edit.screen == COLOR_SWITCH) {
        plate(154, 123, 546, 211, GLASS);
        label(427, 159, 465, 23, GOLD, "CHANGE COLOR");
        for (int i = 0; i < 6; ++i) {
            char s[8];
            snprintf(s, sizeof s, "%02d", i + 1);
            pill(190 + 80*i, 192, 74, 37, s, edit.target == i, editor_unlocked(&edit, i));
        }
        int action = editor_action(edit.target);
        icon(317, 263, action);
        label(470, 263, 206, 17, WHITE, attacks[action - ACT_B1]);
        if (!editor_unlocked(&edit, edit.target))
            label(427, 301, 468, 13, ALERT, "UNLOCK THIS COLOR IN SECRET FACTOR.");
    } else {
        static const char *const answers[] = {"KEEP EDITING", "SAVE", "DISCARD"};
        plate(200, 91, 454, 268, GLASS);
        label(427, 129, 402, 23, GOLD, "UNSAVED CHANGES");
        char s[60];
        snprintf(s, sizeof s, "%s   /   COLOR %02d", team_name(edit.fighter), edit.index + 1);
        label(427, 165, 378, 15, ICE, s);
        for (int i = 0; i < LEAVE_COUNT; ++i)
            pill(301, 191 + i*48, 252, 36, answers[i], edit.answer == i, 1);
    }
    static const Hint hints[] = {{ACT_CONFIRM, "CONFIRM"}, {ACT_BACK, "BACK"}};
    FOOT(hints, edit.screen == COLOR_SWITCH ? "LEFT / RIGHT  CHOOSE A COLOR" : "SAVE THIS DESIGN BEFORE LEAVING?");
}

static const uint32_t *selection(void) {
    if (!host_color_notice(0) && !host_color_notice(1)) return NULL;
    memset(layer, 0, sizeof layer);
    for (int side = 0; side < 2; ++side) {
        const ColorNotice *pick = host_color_notice(side);
        if (!pick) continue;
        char title[48];
        snprintf(title, sizeof title, "%dP  COLOR %02d   %s", side + 1, pick->index + 1,
                 pick->pending ? "SAME COLORS" : pick->custom ? "CUSTOM" : "ORIGINAL");
        int width = pick->pending ? 264 : 222, x = side ? RD_WIDTH - width - 10 : 10;
        plate(x, 9, width, pick->pending ? 108 : 34, GLASS);
        label(x + width/2, 26, width - 25, 14, pick->pending ? GOLD : side ? PINK : ICE, title);
        if (pick->pending) {
            player = pick->controller;
            icon(x + 52, 60, ACT_CONFIRM);
            icon(x + 52, 93, ACT_BACK);
            label(x + 172, 60, 158, 14, GOOD, pick->both ? "BOTH ORIGINAL" : "USE ORIGINAL");
            label(x + 172, 93, 158, 14, WHITE, "PICK AGAIN");
        }
    }
    return shown(0, 0, H);
}

const uint32_t *color_layer(void) {
    if (!host_editor_active()) return selection();
    /* Build the caches over the ten-frame fade from Option Mode. Only
       the native wallpaper is visible until the select page is ready. */
    if (preparing) {
        switch (preparing++) {
        case 1: medallion(); return NULL;
        case 2: backdrop(0); return NULL;
        case 3: backdrop(1); return NULL;
        case 4: grid(); return NULL;
        case 5: colors(); return NULL;
        case 6: toolbar(); meters(); return NULL;
        default: preparing = 0; break;
        }
    }
    /* A device can change without navigating, e.g. a stick or pad was
       disconnected. Refresh the legends even if the cursor didn't move. */
    for (int i = ACT_B1; i < ACTIONS; ++i) {
        char name[32];
        int glyph = input_prompt(player, i, name, sizeof name);
        if (glyph != glyphs[i]) redraw = 1;
        glyphs[i] = glyph;
    }
    int editing = edit.screen != COLOR_ROSTER && edit.screen != COLOR_LIST;
    int whole = redraw;
    if (redraw) {
        focus.w = 0;
        backdrop(editing);
        if (editing) {
            editing_page();
            if (edit.screen == COLOR_SWITCH || edit.screen == COLOR_LEAVE) dialog();
        } else roster();
        redraw = 0;
    }
    tick = (tick + 1) % 150;
    pulse();
    (void)whole;
    return shown(1, whole ? 0 : 2 * focus.y - 24, whole ? H : focus.w ? 2 * (focus.y + focus.h) + 24 : 0);
}
