/* Side readouts and controller legends on a transparent ARGB layer.
   All numbers come from the same verdicts as the team selector. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "input_sdl.h"
#include "menu_font.h"
#include "menu_type.h"
#include "team_hud.h"
#include "team_roster.h"
#include "team_rules.h"
#include "team_select.h"

enum { PAD = 7, MARGIN = 6, TOP = 5, KEY_H = 11 };

typedef struct {
    uint32_t accent, light, dark, ink;
} Skin;

static const Skin skins[2] = {
    { 0xFF4C86FF, 0xFFBBD4FF, 0xFF0B1A44, 0xFFFFFFFF },     /* 1P blue */
    { 0xFFF2B93B, 0xFFFFE6A0, 0xFF3A2808, 0xFF2A1A00 },     /* 2P gold */
};

#define C_WHITE 0xFFFFFFFFu
#define C_DIM 0xFFAEB8D4u
#define C_WARN 0xFFFF7A66u
#define C_GOOD 0xFF8CF0A0u
#define C_SHADOW 0xFF000000u
#define C_BASE 0xFF05070Fu

typedef struct {
    uint32_t *px;
    int w, h;
    int draw;       /* 0 only measures: the panel's shape depends on what the body holds */
    int panel, legend;
    int dim;        /* the side that isn't being edited */
} Cv;

/* ---- pixels ---- */

static uint32_t mix(uint32_t a, uint32_t b, int t) {    /* t of 256 towards b, alpha included */
    uint32_t out = 0;
    for (int sh = 0; sh < 32; sh += 8) {
        int ca = (int)((a >> sh) & 255), cb = (int)((b >> sh) & 255);
        out |= (uint32_t)(ca + (cb - ca) * t / 256) << sh;
    }
    return out;
}

static uint32_t tone(const Cv *c, uint32_t col) {
    return c->dim ? mix(col, 0xFF566082u, 120) : col;
}

static void put(Cv *c, int x, int y, uint32_t argb) {      /* straight alpha, source over */
    uint32_t sa = argb >> 24, da, *d;
    if (!c->draw || x < 0 || y < 0 || x >= c->w || y >= c->h || sa == 0) {
        return;
    }
    d = &c->px[y * c->w + x];
    da = *d >> 24;
    if (sa == 255 || da == 0) {
        *d = argb;
        return;
    }
    uint32_t oa = sa + da * (255 - sa) / 255, out = oa << 24;
    for (int sh = 0; sh < 24; sh += 8) {
        uint32_t sc = (argb >> sh) & 255, dc = (*d >> sh) & 255;
        uint32_t v = (sc * sa * 255 + dc * da * (255 - sa)) / (oa * 255);
        out |= (v > 255 ? 255 : v) << sh;
    }
    *d = out;
}

static void rect(Cv *c, int x, int y, int wd, int ht, uint32_t argb) {
    for (int j = 0; j < ht; ++j) {
        for (int i = 0; i < wd; ++i) {
            put(c, x + i, y + j, argb);
        }
    }
}

static void frame(Cv *c, int x, int y, int wd, int ht, uint32_t argb) {
    rect(c, x, y, wd, 1, argb);
    rect(c, x, y + ht - 1, wd, 1, argb);
    rect(c, x, y, 1, ht, argb);
    rect(c, x + wd - 1, y, 1, ht, argb);
}

static void disc(Cv *c, int cx, int cy, int r, uint32_t argb) {
    for (int j = -r; j <= r; ++j) {
        for (int i = -r; i <= r; ++i) {
            if (i * i + j * j <= r * r + r / 2) {
                put(c, cx + i, cy + j, argb);
            }
        }
    }
}

static void bits7(Cv *c, const uint8_t rows[7], int x, int y, uint32_t argb) {   /* 7 by 7, bit 6 on the left */
    for (int j = 0; j < 7; ++j) {
        for (int i = 0; i < 7; ++i) {
            if (rows[j] & (0x40 >> i)) {
                put(c, x + i, y + j, argb);
            }
        }
    }
}

static void bits5(Cv *c, const uint8_t rows[7], int x, int y, uint32_t argb) {   /* 5 by 7, bit 4 on the left */
    for (int j = 0; j < 7; ++j) {
        for (int i = 0; i < 5; ++i) {
            if (rows[j] & (0x10 >> i)) {
                put(c, x + i, y + j, argb);
            }
        }
    }
}

static const uint8_t ICON_CHECK[7] = { 0x01, 0x02, 0x44, 0x28, 0x10, 0x00, 0x00 };
static const uint8_t ICON_CROSS[7] = { 0x41, 0x22, 0x14, 0x08, 0x14, 0x22, 0x41 };
static const uint8_t ICON_WARN[7] = { 0x08, 0x14, 0x14, 0x22, 0x22, 0x41, 0x7F };
static const uint8_t TYPE_GLYPH[3][7] = {       /* alpha, beta, gamma: the font has no Greek */
    { 0x00, 0x0D, 0x12, 0x12, 0x12, 0x0D, 0x00 },
    { 0x0C, 0x12, 0x12, 0x1C, 0x12, 0x12, 0x1C },
    { 0x11, 0x11, 0x0A, 0x0A, 0x04, 0x04, 0x04 },
};
static const char *const TYPE_NAME[3] = { "ALPHA", "BETA", "GAMMA" };

/* ---- text ---- */

static int tw(const char *s, int k) {
    int n = (int)strlen(s);
    return n ? n * 6 * k - k : 0;
}

static void text(Cv *c, int x, int y, const char *s, uint32_t col, int k) {
    if (!c->draw) {
        return;
    }
    menu_text(c->px, c->w, c->h, x + k, y + k, s, C_SHADOW, k);
    menu_text(c->px, c->w, c->h, x, y, s, tone(c, col), k);
}

static void text_right(Cv *c, int right, int y, const char *s, uint32_t col, int k) {
    text(c, right - tw(s, k), y, s, col, k);
}

static void clip_text(char *dst, size_t n, const char *s, int maxw, int k) {
    size_t keep = (size_t)((maxw + k) / (6 * k));
    if (keep >= n) {
        keep = n - 1;
    }
    snprintf(dst, n, "%.*s", (int)keep, s);
}

void host_team_letters(void) {
    type_ready();
}

static int lettering(Cv *c, float x, float y, const char *s, uint32_t ink, float cap, int width) {
    if (!type_ready()) return 0;
    if (c->draw) {
        float fitted = type_fit(cap, width, s);
        TypeStyle style = {ink, mix(ink, ink & 0xFF000000u, 35), 0xFF000222, 0.85f};
        type_draw(c->px, c->w, c->h, 1.0f, x, y + (cap - fitted) * .5f, fitted, &style, s);
    }
    return 1;
}

static void heading(Cv *c, int x, int y, const char *s, uint32_t col, int width) {
    if (c->draw) menu_heading(c->px, c->w, c->h, x, y, width, 15, tone(c, col), s, 0);
}

static const char *pts(int n) {
    return n == 1 ? "PT" : "PTS";
}

/* ---- controls ---- */

static uint32_t face_color(int family, int button) {
    static const uint32_t xbox[4] = { 0xFF5CB85C, 0xFFE0463C, 0xFF3C82E0, 0xFFE8C030 };
    static const uint32_t ps[4] = { 0xFF6FA8FF, 0xFFFF6B6B, 0xFFFF8FD0, 0xFF5FE0A0 };
    int i = button == SDL_GAMEPAD_BUTTON_SOUTH ? 0 : button == SDL_GAMEPAD_BUTTON_EAST ? 1 :
            button == SDL_GAMEPAD_BUTTON_WEST ? 2 : 3;
    return family == FAMILY_PS ? ps[i] : family == FAMILY_XBOX ? xbox[i] : 0xFFD8DCE8;
}

static int face_index(int button) {
    return button == SDL_GAMEPAD_BUTTON_SOUTH ? 0 : button == SDL_GAMEPAD_BUTTON_EAST ? 1 :
           button == SDL_GAMEPAD_BUTTON_WEST ? 2 : button == SDL_GAMEPAD_BUTTON_NORTH ? 3 : -1;
}

static void ps_symbol(Cv *c, int cx, int cy, int which, uint32_t col) {
    switch (which) {
    case 0:                                 /* cross */
        for (int i = -3; i <= 3; ++i) {
            put(c, cx + i, cy + i, col);
            put(c, cx + i, cy - i, col);
        }
        break;
    case 1:                                 /* circle */
        for (int j = -3; j <= 3; ++j)
            for (int i = -3; i <= 3; ++i)
                if (i * i + j * j >= 6 && i * i + j * j <= 11)
                    put(c, cx + i, cy + j, col);
        break;
    case 2:                                 /* square */
        frame(c, cx - 3, cy - 3, 7, 7, col);
        break;
    default:                                /* triangle */
        for (int i = -3; i <= 3; ++i) {
            put(c, cx + i, cy + 3, col);
        }
        for (int j = -3; j <= 2; ++j) {
            put(c, cx - (j + 3) / 2, cy + j, col);
            put(c, cx + (j + 3) / 2, cy + j, col);
        }
        break;
    }
}

/* The glyph of the action as this player has it bound. Returns its width; y is the top of an 11 pixel row. */
static int glyph(Cv *c, int x, int y, int pl, int action) {
    char lab[40];
    int g = input_prompt(pl, action, lab, sizeof lab);
    int button = input_prompt_button(pl, action);
    int family = input_family(pl);
    if (button == SDL_GAMEPAD_BUTTON_LEFT_STICK) strcpy(lab, family == FAMILY_PS ? "L3" : "LS");
    if (button == SDL_GAMEPAD_BUTTON_RIGHT_STICK) strcpy(lab, family == FAMILY_PS ? "R3" : "RS");
    int face = button >= 0 ? face_index(button) : -1;
    if (g != 0 && face >= 0) {
        uint32_t col = face_color(family, button);
        disc(c, x + 5, y + 5, 5, 0xFF10162A);
        if (family == FAMILY_PS) {
            disc(c, x + 5, y + 5, 4, 0xFF1C2440);
            ps_symbol(c, x + 5, y + 5, face, col);
        } else {
            char one[2] = { lab[0], 0 };
            disc(c, x + 5, y + 5, 4, col);
            if (c->draw) {
                menu_text(c->px, c->w, c->h, x + 3, y + 2, one, 0xFF10162A, 1);
            }
        }
        return 11;
    }
    {
        char clipped[16];
        int bw, keyboard = input_prompt_keyboard(pl, action);
        uint32_t edge = g == 0 ? 0xFFFF7A66 : keyboard ? 0xFFC8D0E8 : 0xFF9CC4FF;
        clip_text(clipped, sizeof clipped, lab, 72, 1);
        bw = tw(clipped, 1) + 7;
        rect(c, x, y, bw, KEY_H, 0xFF10162A);
        frame(c, x, y, bw, KEY_H, edge);
        if (keyboard) {
            rect(c, x + 1, y + KEY_H - 2, bw - 2, 1, mix(0xFF10162A, edge, 90));    /* the key's lower edge */
        }
        if (c->draw) {
            menu_text(c->px, c->w, c->h, x + 4, y + 2, clipped, edge == 0xFFFF7A66 ? C_WARN : C_WHITE, 1);
        }
        return bw;
    }
}

void menu_heading(uint32_t *pixels, int w, int h, int x, int y, int width, int cap,
                  uint32_t ink, const char *title, int center) {
    Cv c = {.px = pixels, .w = w, .h = h, .draw = 1};
    float left = x;
    if (center && type_ready()) left += (width - type_width(type_fit(cap, width, title), title)) * .5f;
    if (!lettering(&c, left, y, title, ink, cap, width)) {
        int scale = cap >= 14 && tw(title, 2) <= width ? 2 : 1;
        text(&c, center ? x + (width - tw(title, scale)) / 2 : x,
             y + (cap - 7 * scale) / 2, title, ink, scale);
    }
}

int menu_action_icon(uint32_t *pixels, int w, int h, int x, int y, int player, int action, int scale) {
    uint32_t icon[80 * KEY_H] = {0};
    Cv c = {.px = icon, .w = 80, .h = KEY_H, .draw = pixels != NULL};
    int wd = glyph(&c, 0, 0, player, action);
    if (pixels) {
        for (int j = 0; j < KEY_H * scale; ++j)
            for (int i = 0; i < wd * scale; ++i) {
                uint32_t pixel = icon[j / scale * 80 + i / scale];
                if (pixel && (unsigned)(x + i) < (unsigned)w && (unsigned)(y + j) < (unsigned)h)
                    pixels[(y + j) * w + x + i] = pixel;
            }
    }
    return wd * scale;
}

typedef struct {
    int a1, a2;             /* actions whose glyphs lead the item; -1 for none */
    const char *label;
} Item;

static int item_width(Cv *c, int pl, const Item *it) {
    int draw = c->draw, wd = 0;
    c->draw = 0;
    if (it->a1 >= 0) wd += glyph(c, 0, 0, pl, it->a1) + 3;
    if (it->a2 >= 0) wd += glyph(c, 0, 0, pl, it->a2) + 3;
    c->draw = draw;
    return wd + tw(it->label, 1) + 10;
}

/* The items in a row that wraps at the box's width. Returns the rows; draws only if c->draw. */
static int flow(Cv *c, int x, int y, int pl, const Item *items, int count) {
    int cx = x + PAD, cy = y + 5, rows = 1;
    for (int i = 0; i < count; ++i) {
        if (cx > x + PAD && cx + item_width(c, pl, &items[i]) > x + c->legend - PAD + 8) {
            cx = x + PAD;
            cy += 14;
            rows++;
        }
        if (items[i].a1 >= 0) cx += glyph(c, cx, cy, pl, items[i].a1) + 3;
        if (items[i].a2 >= 0) cx += glyph(c, cx, cy, pl, items[i].a2) + 3;
        text(c, cx, cy + 2, items[i].label, items[i].a1 >= 0 ? C_WHITE : C_DIM, 1);
        cx += tw(items[i].label, 1) + 10;
    }
    return rows;
}

/* Place hints near the bottom edge, clear of the globe. */
static void legend(Cv *c, int x, int pl, int side, const Item *items, int count) {
    int draw = c->draw, ht, rows, y;
    c->draw = 0;
    rows = flow(c, x, 0, pl, items, count);
    c->draw = draw;
    ht = rows * 14 + 8;
    y = c->h - ht - 4;
    rect(c, x, y, c->legend, ht, 0xC0070A16);
    rect(c, x, y, c->legend, 1, skins[side].accent);
    rect(c, x, y, 2, ht, skins[side].accent);
    flow(c, x, y, pl, items, count);
}

/* ---- panel ---- */

static void panel(Cv *c, int x, int y, int ht, int side) {
    const Skin *k = &skins[side];
    uint32_t top = (k->dark & 0xFFFFFF) | (c->dim ? 0xB0000000u : 0xE6000000u);
    uint32_t bottom = (C_BASE & 0xFFFFFF) | (c->dim ? 0x98000000u : 0xD2000000u);
    uint32_t edge = c->dim ? mix(k->accent, 0xFF566082u, 150) : k->accent;
    uint32_t hair = mix(edge, 0, 120) & 0xFFFFFF;
    int cut = 10;
    for (int r = 0; r < ht; ++r) {
        int il = 0, ir = 0, e = r - (ht - 1 - cut), t = r < 4 ? 4 - r : 0;
        uint32_t col = mix(top, bottom, r * 256 / ht);
        if (e > 0) {
            if (side == 0) ir = e; else il = e;
        }
        if (side == 0) il += t; else ir += t;
        for (int xx = il; xx < c->panel - ir; ++xx) {
            put(c, x + xx, y + r, col);
        }
        if (r == 0 || r == ht - 1) {
            for (int xx = il; xx < c->panel - ir; ++xx) {
                put(c, x + xx, y + r, edge);
            }
        }
        put(c, x + il, y + r, edge);
        put(c, x + c->panel - ir - 1, y + r, edge);
        if (r >= 3 && r <= ht - 4) {
            uint32_t h = hair | 0x70000000u;
            put(c, x + il + 3, y + r, h);
            put(c, x + c->panel - ir - 4, y + r, h);
            if (r == 3 || r == ht - 4) {
                for (int xx = il + 3; xx < c->panel - ir - 3; ++xx) {
                    put(c, x + xx, y + r, h);
                }
            }
        }
    }
    rect(c, x + 3, y + 4, c->panel - 6, 19, (k->accent & 0xFFFFFF) | 0x38000000u);   /* header band */
}

/* ---- one side's contents ---- */

typedef struct {
    int active;
    int pad;
    int focus;          /* fighter ID in focus, or -1 */
    const char *role;   /* Training's side name */
} View;

static void badge(Cv *c, const Skin *skin, int side, int ix, int y) {
    rect(c, ix, y, 27, 16, skin->accent);
    rect(c, ix, y, 27, 1, skin->light);
    menu_text(c->px, c->w, c->h, ix + 3, y + 1, side ? "2P" : "1P", tone(c, skin->ink), 2);
}

/* Keep the budget, the price and the forecast in separate positions.
   During review, show the actual member order and chosen types. */
static void readout(Cv *c, const TeamSelection *s, int side, int x, const View *v) {
    const TeamDraft *d = &s->draft[side];
    const Skin *skin = &skins[side];
    const TeamFighter *f = team_fighter(v->focus);
    TeamVerdict now = team_evaluate(s->rules, d), preview = team_preview(s, side);
    int rules = v->active && (s->held[v->pad] & (1u << ACT_RULES)) && !s->leave;
    int review = s->phase[side] == PICK_REVIEW;
    int y = TOP + 5, ix = x + PAD, right = x + c->panel - PAD;
    int width = right - ix;
    int spent = now.cost;
    const char *role = v->role ? v->role : "JWONG 2022";
    char buf[64];
    panel(c, x, TOP, s->leave ? 53 : rules ? 100 : review ? 89 : 61, side);
    badge(c, skin, side, ix, y);
    snprintf(buf, sizeof buf, "%d/%d", JWONG_BUDGET - spent, JWONG_BUDGET);
    heading(c, ix + 33, y + 1, buf, C_WHITE, 34);
    text(c, ix + 69, y + 7, "PTS", C_DIM, 1);
    if (v->role && c->panel < 180) role = v->pad == side ? "PLAYER" : "DUMMY";
    if (c->panel < 180 && !v->role) role = "JWONG";
    text_right(c, right, y + 5, role, skin->light, 1);
    y += 21;
    if (s->leave) {
        heading(c, ix, y + 1, s->leave & (1 << side) ? "WAITING..." : "LEAVE TEAM SELECT?", C_WARN, width);
        return;
    }
    if (rules) {
        heading(c, ix, y, "3 FIGHTERS / 7 PTS", skin->light, width);
        text(c, ix, y + 21, "NO REPEATS ON ONE TEAM", C_WHITE, 1);
        text(c, ix, y + 34, "ALL ASSIST TYPES", C_WHITE, 1);
        if (f) {
            snprintf(buf, sizeof buf, "%s  %d %s", team_name(v->focus), f->cost, pts(f->cost));
            text(c, ix, y + 47, buf, skin->light, 1);
        }
        if (d->count) {
            const TeamFighter *last = team_fighter(d->picks[d->count - 1].id);
            if (!last) return;
            snprintf(buf, sizeof buf, "UNDO REFUNDS %d %s", last->cost, pts(last->cost));
            text(c, ix, y + 59, buf, C_WHITE, 1);
        }
        return;
    }
    if (review) {
        heading(c, ix, y, d->ready ? "READY" : "REVIEW TEAM", d->ready ? C_GOOD : skin->light, width);
        for (int i = 0; i < d->count; ++i) {
            const TeamPick *p = &d->picks[i];
            int row = y + 20 + i * 12;
            snprintf(buf, sizeof buf, "%d  %s", i + 1, team_name(p->id));
            text(c, ix, row, buf, C_WHITE, 1);
            if ((unsigned)p->type < 3) bits5(c, TYPE_GLYPH[p->type], right - 8, row, skin->light);
        }
        return;
    }
    if (!v->active || !f) {
        heading(c, ix, y + 5, "WAITING", C_DIM, width);
        return;
    }
    text(c, ix, y, team_name(v->focus), C_WHITE, 1);
    snprintf(buf, sizeof buf, "COST %d", f->cost);
    text_right(c, right, y, buf, skin->light, 1);
    y += 12;
    if (s->phase[side] == PICK_ASSIST) {
        int type = d->picks[d->count - 1].type;
        snprintf(buf, sizeof buf, "ASSIST  %s", TYPE_NAME[(unsigned)type < 3 ? type : 0]);
        heading(c, ix, y, buf, skin->light, width);
        return;
    }
    const uint8_t *icon;
    if (preview.reason == TEAM_OK) {
        int left = JWONG_BUDGET - preview.cost;
        snprintf(buf, sizeof buf, "LEAVES %d %s", left, pts(left));
        icon = ICON_CHECK;
    } else if (preview.reason == TEAM_OVER_BUDGET) {
        int need = preview.cost - JWONG_BUDGET;
        snprintf(buf, sizeof buf, "NEED %d %s", need, pts(need));
        icon = ICON_WARN;
    } else {
        snprintf(buf, sizeof buf, "%s", preview.reason == TEAM_DUPLICATE ? "ALREADY PICKED" : "UNAVAILABLE");
        icon = ICON_CROSS;
    }
    bits7(c, icon, ix, y + 4, preview.reason == TEAM_OK ? C_GOOD : C_WARN);
    heading(c, ix + 11, y, buf, preview.reason == TEAM_OK ? C_WHITE : C_WARN, width - 11);
}

/* The controls of the side's current step, each as this player has it bound. */
static void controls(Cv *c, const TeamSelection *s, int side, int x, const View *v) {
    const TeamDraft *d = &s->draft[side];
    enum PickPhase ph = s->phase[side];
    Item items[4];
    int n = 0;
    if (s->leave) {
        if (s->leave & (1 << side)) {
            items[n++] = (Item){ ACT_BACK, -1, "KEEP PLAYING" };
        }
        if (!(s->leave & (1 << side)) || s->leave == 3) {
            items[n++] = (Item){ ACT_CONFIRM, -1, "LEAVE" };
            items[n++] = (Item){ ACT_BACK, -1, "KEEP PLAYING" };
        }
    } else if (!v->active) {
        return;
    } else if (d->ready) {
        items[n++] = (Item){ ACT_READY, -1, "WITHDRAW" };
    } else if (ph == PICK_GRID) {
        /* In the grid the Undo control is the one in use, and it is Back while the team is empty */
        items[n++] = (Item){ ACT_UNDO, -1, d->count ? "UNDO" : "BACK" };
        items[n++] = (Item){ ACT_RULES, -1, "HOLD RULES" };
        items[n++] = (Item){ -1, -1, "ATTACK TO PICK" };
    } else if (ph == PICK_ASSIST) {
        items[n++] = (Item){ ACT_CONFIRM, -1, "CONFIRM" };
        items[n++] = (Item){ ACT_BACK, -1, "CANCEL" };
        items[n++] = (Item){ ACT_UP, ACT_DOWN, "TYPE" };
        items[n++] = (Item){ ACT_RULES, -1, "HOLD RULES" };
    } else {
        items[n++] = (Item){ ACT_READY, -1, "READY" };
        items[n++] = (Item){ ACT_UNDO, -1, "UNDO" };
        items[n++] = (Item){ ACT_RULES, -1, "HOLD RULES" };
    }
    legend(c, x, v->pad, side, items, n);
}

void team_hud_draw(uint32_t *pixels, int w, int h, int x0, const TeamSelection *s) {
    Cv c = { .px = pixels, .w = w, .h = h, .draw = 1 };
    int active;
    if (!pixels || !s || w <= 0 || h <= 0 || s->rules != RULE_JWONG) return;
    c.panel = x0 ? 153 : 188;
    c.legend = (w - 2 * x0) / 2 - MARGIN - 4;
    active = team_selecting(s);
    for (int side = 0; side < 2; ++side) {
        View v;
        int x;
        if (!(s->sides & (1 << side)) || (unsigned)s->draft[side].count > 3) {
            continue;
        }
        v.active = (active & (1 << side)) != 0 || s->leave != 0;
        v.pad = s->training ? s->training - 1 : side;
        v.role = s->training ? (side == s->training - 1 ? "YOUR TEAM" : "DUMMY TEAM") : NULL;
        v.focus = -1;
        if (s->phase[side] == PICK_GRID && s->draft[side].count < 3 && s->cursor[side] >= 0) {
            v.focus = s->cursor[side];
        } else if (s->phase[side] == PICK_ASSIST && s->draft[side].count > 0) {
            v.focus = s->draft[side].picks[s->draft[side].count - 1].id;
        }
        x = side == 0 ? x0 + MARGIN : w - x0 - MARGIN - c.panel;
        c.dim = !v.active;
        readout(&c, s, side, x, &v);
        c.dim = 0;
        x = side == 0 ? x0 + MARGIN : w - x0 - MARGIN - c.legend;
        controls(&c, s, side, x, &v);
    }
}

/* The CPU reveal is a rotating globe. Keep its cards in view. */
void team_opponent_draw(uint32_t *pixels, int w, int h, int side, const TeamSelection *s) {
    const TeamDraft *d = &s->draft[side];
    TeamVerdict v = team_evaluate(s->rules, d);
    if (!v.can_finish || s->rules != RULE_JWONG) return;
    char line[56];
    snprintf(line, sizeof line, "CPU TEAM   %d/%d POINTS", v.cost, JWONG_BUDGET);
    Cv c = { .px = pixels, .w = w, .h = h, .draw = 1 };
    int width = tw(line, 2) + 28, x = (w - width) / 2, y = h - 49;
    rect(&c, x, y, width, 32, 0xED09132B);
    rect(&c, x, y, width, 2, skins[side].accent);
    text(&c, x + 14, y + 10, line, C_WHITE, 2);
}
