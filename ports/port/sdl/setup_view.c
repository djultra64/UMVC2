/* Disc Setup. All type, relief, brushed metal, disc reflections and controller symbols
   are drawn here, including on the very first boot with no game files on disk. */
#include "setup_view.h"
#include "rd.h"

#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

enum { W = RD_PAGE_W, H = RD_HEIGHT };
static int dst_w = W;    /* the page, or for the hints alone the picture */
typedef uint32_t Color;
static Color* dst;
static Color paper[W * H];
static const Color ink = 0x10091f, ice = 0xb5eeff, white = 0xffffff, gold = 0xffc220;

static int limit(int n, int max) { return n < 0 ? 0 : n > max ? max : n; }
static float unit(float n) { return n < 0 ? 0 : n > 1 ? 1 : n; }
static Color rgb(int r, int g, int b) {
    return 0xff000000u | (limit(r, 255) << 16) | (limit(g, 255) << 8) | limit(b, 255);
}
static Color tint(Color c, int delta) {
    return rgb((int)(c >> 16 & 255) + delta, (int)(c >> 8 & 255) + delta, (int)(c & 255) + delta);
}
static Color mix(Color a, Color b, float amount) {
    unsigned t = (unsigned)(256 * unit(amount)), s = 256 - t;
    unsigned rb = ((a & 0xff00ff) * s + (b & 0xff00ff) * t) >> 8;
    unsigned g = ((a & 0xff00) * s + (b & 0xff00) * t) >> 8;
    return 0xff000000u | (rb & 0xff00ff) | (g & 0xff00);
}
static void pixel(int x, int y, Color c, float alpha) {
    if (x < 0 || x >= dst_w || (unsigned)y >= H || alpha <= 0) return;
    Color* p = dst + y * dst_w + x;
    *p = alpha >= 1 ? c | 0xff000000u : mix(*p, c, alpha);
}

static void rect(int x, int y, int w, int h, Color c, float alpha) {
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++) pixel(i, j, c, alpha);
}

/* A small stroke alphabet. A path is a sequence of (x,y) hex pairs, from
   baseline C to cap line 0. Spaces lift the pen. Glyphs cache the distance
   to the nearest stroke so slanted headings and small captions stay legible. */
typedef struct { unsigned char width; const char* path; } Letter;
static const Letter alphabet[128] = {
    ['A']={10,"0C4060AC 2888"}, ['B']={9,"0C0060828466 0666888A6C0C"},
    ['C']={9,"927020020A2C7C9A"}, ['D']={9,"0C006093996C0C"}, ['E']={8,"80000C8C 0666"},
    ['F']={8,"80000C 0666"}, ['G']={9,"927020020A2C7C9A9656"}, ['H']={9,"000C 909C 0696"},
    ['I']={1,"000C"}, ['J']={8,"808A6C2C0A09"}, ['K']={9,"000C 0890 469C"},
    ['L']={8,"000C8C"}, ['M']={12,"0C0068C0CC"}, ['N']={9,"0C009C90"},
    ['O']={9,"2070929A7C2C0A0220"}, ['P']={9,"0C007092957707"},
    ['Q']={9,"2070929A7C2C0A0220 679C"}, ['R']={9,"0C007092947606 569C"},
    ['S']={9,"92702002042676989A7C2C0A"}, ['T']={10,"00A0 505C"},
    ['U']={9,"000A2C7C9A90"}, ['V']={10,"004C6CA0"}, ['W']={14,"003C76BCE0"},
    ['X']={10,"00AC A00C"}, ['Y']={10,"0057A0 575C"}, ['Z']={9,"00900C9C"},
    ['0']={9,"2070929A7C2C0A0220"}, ['1']={7,"03404C 0C7C"},
    ['2']={9,"02207092947626080C9C"}, ['3']={9,"002070929476 3676989A7C2C0A"},
    ['4']={9,"6009A9 707C"}, ['5']={9,"90000575979A7C2C0A"},
    ['6']={9,"8020020A2C7C9A987606"}, ['7']={9,"0090923C"},
    ['8']={9,"207092947626040220 26080A2C7C9A9876"}, ['9']={9,"929A7C2C 9676260402207092"},
    ['.']={1,"0B0C"}, [',']={2,"1A1C0E"}, [':']={1,"0304 0A0B"}, [';']={2,"1314 191B0D"},
    ['!']={1,"0007 0B0C"}, ['?']={8,"02206082844648 4B4C"},
    ['-']={6,"0666"}, ['_']={8,"0C8C"}, ['+']={8,"0686 424A"}, ['=']={8,"0484 0888"},
    ['/']={7,"700C"}, ['\\']={7,"007C"}, ['(']={4,"4003094C"}, [')']={4,"0043490C"},
    ['[']={4,"40000C4C"}, [']']={4,"00404C0C"}, ['<']={6,"60066C"}, ['>']={6,"00660C"},
    ['%']={12,"C00C 0003232000 9C99C9CC9C"}, ['#']={10,"400C A06C 14A4 0999"},
    ['&']={10,"AC02205072550A2C6CA7"}, ['*']={8,"028A 820A 404C"},
    ['\'']={1,"0003"}, ['"']={5,"0003 5053"}, ['|']={1,"000C"}, ['~']={9,"07255777A5"},
    ['@']={12,"9C2C0A0220A0C2C98A8444488A"}, ['^']={8,"054085"}, ['`']={2,"0022"},
    ['{']={6,"60323206393A6C"}, ['}']={6,"00323666393A0C"}, ['$']={9,"91715121244484985B1B 505C"}
};
enum { TILE = 56, ORIGIN = 11, RES = 3 };
static unsigned char distance_map[128][TILE][TILE];
static int alphabet_ready;
static int coord(char c) { return RES * (c >= 'A' ? c - 'A' + 10 : c - '0') + ORIGIN; }

static void build_alphabet(void) {
    if (alphabet_ready) return;
    alphabet_ready = 1;
    memset(distance_map, 255, sizeof distance_map);
    for (int ch = 0; ch < 128; ch++) {
        const char* p = alphabet[ch].path;
        if (!p) continue;
        while (*p) {
            if (*p == ' ') { ++p; continue; }
            int ax = coord(p[0]), ay = coord(p[1]);
            p += 2;
            if (*p == ' ' || !*p) continue;
            int dx = coord(p[0]) - ax, dy = coord(p[1]) - ay;
            float len = sqrtf((float)(dx * dx + dy * dy));
            if (!len) continue;
            for (int y = 0; y < TILE; y++) {
                for (int x = 0; x < TILE; x++) {
                    float along = ((x - ax) * dx + (y - ay) * dy) / len;
                    float across = ((x - ax) * dy - (y - ay) * dx) / len;
                    float beyond = fmaxf(-along, along - len);
                    float d = dx && dy && beyond > 0 ? sqrtf(across * across + beyond * beyond)
                                                      : fmaxf(fabsf(across), beyond);
                    unsigned char* value = &distance_map[ch][y][x];
                    if (d * 8 < *value) *value = (unsigned char)(d * 8);
                }
            }
        }
    }
}

static int glyph(unsigned char ch) {
    if (ch >= 'a' && ch <= 'z') ch -= 'a' - 'A';
    if (ch >= 128 || (!alphabet[ch].path && ch != ' ')) return '?';
    return ch;
}
static int advance(int ch) { return ch == ' ' ? 8 : alphabet[ch].width + 6; }

static float sample(int ch, float x, float y) {
    int u = (int)x, v = (int)y;
    if (x < 0 || u >= TILE - 1 || y < 0 || v >= TILE - 1) return 32;
    const unsigned char* a = &distance_map[ch][v][u];
    const unsigned char* b = &distance_map[ch][v + 1][u];
    float t = x - u;
    return ((a[0] + (a[1] - a[0]) * t) * (1 - (y - v)) +
            (b[0] + (b[1] - b[0]) * t) * (y - v)) * .125f;
}

/* Rotate a whole line about its centre. The outside edge is painted as a
   separate pass, so a neighbouring outline never obscures a letter. */
static void line(int cx, int cy, int h, int maxw, const char* text, Color top, Color low,
                 float angle, float slant, float edge, int left) {
    int units = 0, chars[160], n = 0;
    for (const unsigned char* p = (const unsigned char*)text; p && *p && n < 160; p++) {
        if ((*p & 0xc0) == 0x80) continue;
        chars[n] = glyph(*p);
        units += advance(chars[n++]);
    }
    if (units < 1 || maxw <= 0) return;
    units -= 3;
    float sy = h / 15.f, sx = fminf(sy, (float)maxw / units);
    float co = cosf(angle), si = sinf(angle);
    float weight = h >= 15 ? 1.6f : 1.33f;
    for (int pass = edge > 0 ? 0 : 1; pass <= 1; pass++) {
        float at = (left ? 0 : -.5f * units) + 1.5f;
        for (int i = 0; i < n; ++i) {
            int ch = chars[i];
            float x0 = cx + at * sx * co, y0 = cy + at * sx * si;
            at += advance(ch);
            if (ch == ' ') continue;
            float rad = h * (.55f + fabsf(slant) + fabsf(si)) + edge + 2;
            int start = (int)(x0 - rad), end = (int)(x0 + rad + alphabet[ch].width * sx);
            for (int y = (int)(y0 - rad); y <= y0 + rad; y++) {
                for (int x = start; x <= end; x++) {
                    float dy = (y - y0 - !pass) * co - (x - x0) * si;
                    float dx = (x - x0) * co + (y - y0 - !pass) * si + dy * slant;
                    float tx = ORIGIN + RES * dx / sx, ty = ORIGIN + RES * (6 + dy / sy);
                    float d = (sample(ch, tx, ty) / RES - weight) * sy;
                    if (d > edge + .5f) continue;
                    if (!pass) pixel(x, y, ink, .5f + edge - d);
                    else pixel(x, y, mix(top, low, .5f + dy / h), .5f - d);
                }
            }
        }
    }
}

static void title(int x, int y, int h, int width, const char* text, Color hi, Color lo) {
    line(x, y, h, width, text, hi, lo, 0, .06f, h > 18 ? 2.3f : 1.6f, 0);
}
static void caption(int x, int y, int h, int width, const char* text, Color c) {
    line(x, y, h, width, text, c, c, 0, 0, 1, 0);
}

/* A mottled burgundy relief with a recessed racing crest. Generate it once,
   together with the fixed chrome, and reuse it for every step. */
static unsigned grain(unsigned x, unsigned y) {
    unsigned a = x * 0x12bd7f29u ^ y * 0x7f4a7c15u;
    a = (a ^ (a >> 16)) * 0x45d9f3bu;
    return (a ^ (a >> 15)) & 255;
}
static float clouds(int x, int y, int size) {
    int u = x / size, v = y / size;
    float tx = (float)(x % size) / size, ty = (float)(y % size) / size;
    float a = (1 - tx) * grain(u, v) + tx * grain(u + 1, v);
    float b = (1 - tx) * grain(u, v + 1) + tx * grain(u + 1, v + 1);
    return a * (1 - ty) + b * ty - 128;
}
static void wallpaper(void) {
    for (int j = -1; j < 5; j++) {
        for (int i = -1; i < 5; i++) {
            int x = 236 * i + 72 + (j & 1) * 118, y = 109 * j + 51;
            for (int k = -33; k < 34; k++) {
                int len = 36 + (33 - abs(k)) * 2;
                rect(x - len - k / 2, y + k, len * 2, 1, white, 1);
                if (abs(k) < 30) rect(x - len + 8 - k / 2, y + k, len * 2 - 16, 1, 0, 1);
                if (abs(k) > 22 && abs(k) < 27) rect(x - len + 19 - k / 2, y + k, len * 2 - 38, 1, white, 1);
            }
            line(x, y, 17, 153, "ULTIMATE", white, white, 0, .25f, 0, 0);
            for (int k = -2; k <= 2; k++) {
                int d = k * 8;
                rect(x - 114 + abs(k) * 8 - d / 2, y + d, 19 + abs(k) * 6, 3, white, 1);
                rect(x + 95 - abs(k) * 14 - d / 2, y + d, 19 + abs(k) * 6, 3, white, 1);
            }
        }
    }
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            int u = y * W + x;
            int bevel = !!(dst[u] & 255) - !!(dst[(y + 1 < H && x + 1 < W) ? u + W + 1 : u] & 255);
            float xx = (x - W * .5f) / W, yy = (y - H * .5f) / H;
            float light = 1 - 2.0f * xx * xx - 1.7f * yy * yy;
            float t = .086f * clouds(x, y, 43) + .11f * clouds(x, y, 13) + .12f * clouds(x, y, 5)
                    + .107f * clouds(x, y, 2) + .115f * ((int)grain(x, y) - 128);
            t += 23 * bevel - (dst[u] & 255 ? 5 : 0);
            dst[u] = rgb(44 + 71 * light + t, 19 + 22 * light + .63f * t, 37 + 39 * light + .8f * t);
        }
    }
}

static void ribbon(int left, int y, int cut) {
    for (int j = -12; j <= 11; ++j) {
        int begin = left ? left - j : 0;
        for (int i = begin; i < W; ++i) {
            int d = i + j - cut;
            if (left && (d < -30 || (d < 0 && (d + 36) % 18 > 7))) continue;
            Color c = d < 0 || (d < 50 && d % 20 > 8) ? 0xe844df : 0xba22bd;
            pixel(i, y + j, tint(c, j == -12 ? 50 : j == 11 ? -32 : -j), 1);
        }
    }
}

/* A raised tilted oval, lit from above. */
static void badge(void) {
    float co = .965926f, si = -.258819f;
    for (int y = -64; y <= 64; ++y) {
        for (int x = -84; x <= 84; ++x) {
            float u = (x * co + y * si) / 80, v = (y * co - x * si) / 55;
            float r = sqrtf(u*u + v*v);
            int px = x + 158, py = y + 76;
            if (r > 1.04f) continue;
            Color rim = mix(0xfcffff, 0x363171, unit(v * 4 + .65f));
            if (v > .5f) rim = mix(rim, 0xcecafe, (v - .5f) * 2);
            Color c = r > .92f ? 0xe846eb : r > .825f ? rim :
                      mix(0xd17ade, 0xffc8fd, .43f + v * .66f);
            pixel(px + 2, py + 3, 0x15051c, (1 - r) * 8);
            pixel(px, py, c, (1 - r) * 55);
        }
    }
    line(155, 63, 21, 96, "DISC", 0xfffe83, gold, -.262f, 0, 2.8f, 0);
    line(161, 90, 21, 105, "SETUP", 0xfffe68, gold, -.262f, 0, 2.8f, 0);
}

/* Faceted glass with a silver and violet double rim. */
static void pane(void) {
    for (int y = 121; y <= 382; ++y) {
        for (int x = 61; x <= 793; ++x) {
            int dx = 366 - abs(x - 427), dy = 130 - abs(y - 251);
            int d = dx < dy ? dx : dy;
            if (dx + dy - 18 < d) d = dx + dy - 18;
            if (d < 0) continue;
            float f = (y - 121) / 260.f;
            Color steel = mix(0xf8ffff, 0x252249, f * 3);
            if (f > .55f) steel = mix(0x3c3461, 0xaaa5ec, (f - .55f) * 2.6f);
            Color c;
            if (d == 0) c = 0x291734;
            else if (d < 6) c = tint(steel, d == 1 ? 22 : 12 - d * 8);
            else if (d == 6 || d == 9) c = 0x0a071b;
            else if (d == 7 || d == 8) c = mix(0xff82ef, 0xc523cc, f);
            else {
                float light = unit(1.f - fabsf((x - 220) / 248.f) - fabsf((y - 247) / 210.f));
                c = mix(0x412058, 0x170f2a, f * 1.4f);
                c = mix(c, 0x395398, light * .78f);
                if (x + 2 * y < 615) c = tint(c, 9);
                if (y % 3 == 0) c = tint(c, 3);
                if (d == 10 || d == 11) c = tint(c, -10);
            }
            pixel(x + 3, y + 4, ink, .65f);
            pixel(x, y, c, d < 10 ? 1 : .91f);
        }
    }
}

static void background(void) {
    dst = paper;
    build_alphabet();
    wallpaper();
    ribbon(0, 76, 461);
    ribbon(602, 441, 632);
    pane();
    badge();
}

/* A compact disc reflects a pair of fans of spectral colour. Only the
   reflections turn, so the printed label always reads the right way up. */
static void spark(int x, int y, float t) {
    float s = unit(2.f * sinf(t) - 1);
    for (int d = -14; d <= 14; d++) {
        float a = s * unit(1 - fabsf(d / 14.f));
        pixel(x + d, y, white, a);
        pixel(x, y + d, white, a);
        pixel(x + d / 2, y + d / 2, white, .55f * a);
        pixel(x + d / 2, y - d / 2, white, .55f * a);
    }
}

static void disc(int cx, int cy, int radius, int game, float t) {
    Color accent = game ? 0xff4eab : 0x3feaff;
    static const Color rainbow[] = { 0xff669f, 0xffc163, 0xfeffa0, 0x61fbba, 0x58dcff, 0x9389ff, 0xff9bfc };
    for (int j = -radius; j <= radius; ++j) {
        for (int i = -radius; i <= radius; ++i) {
            float d = sqrtf((float)(i*i + j*j)), r = d / radius;
            if (r > 1 || r < .116f) continue;
            int x = cx + i, y = cy + j;
            float angle = atan2f(j, i), phase = angle + .21f * sinf(t * .8f) + .32f;
            float shine = .5f + .5f * cosf(2 * phase - 1.6f);
            Color c = mix(0x7b81ae, 0xffffff, shine);
            if (r < .175f) {
                c = r < .135f ? 0x100c32 : r < .145f ? 0xfefbff : mix(0x30225e, 0xb1c5f2, shine);
            } else if (r < .27f) {
                c = r < .193f || r > .252f ? tint(c, -32) : mix(0x4a4788, 0xe6faff, shine);
            } else if (r < .31f) {
                c = r < .28f || r > .30f ? 0x252344 : accent;
            } else if (r < .94f) {
                float a = sinf(phase) * (1.48f - .52f * r);
                float b = cosf(phase + .58f) * 1.5f;
                float streak = fabsf(a) < fabsf(b) ? a : b;
                float spectrum = unit(.5f + streak * 1.65f) * 5.999f;
                int k = (int)spectrum;
                Color hue = mix(rainbow[k], rainbow[k + 1], spectrum - k);
                c = mix(c, hue, .76f * unit(1.4f - 3.3f * fabsf(streak)));
                c = mix(c, white, .83f * unit(1 - fabsf(streak - .19f) * 19));
                c = tint(c, (int)(6 * sinf(2.5f * d) + 10 * cosf(7 * phase)));
                if (r < .36f || r > .9f) c = mix(c, 0x352758, .32f);
                if (r > .82f && r < .88f && (int)((angle + 3.2f) * 80) % 3) c = tint(c, -35);
                if (fabsf(r - .38f) < .006f || fabsf(r - .76f) < .005f) c = tint(c, 35);
            } else if (r < .96f) c = 0x514a78;
            else if (r > .987f) c = 0xfafcff;
            pixel(x + 4, y + 7, 0x0b0924, .76f);
            pixel(x, y, c, unit(radius - d) * unit(d - .116f * radius));
        }
    }
    float tilt = -.17f;
    line(cx - 8, cy - radius / 2, radius / 6, radius, "DISC", white, accent, tilt, .1f, 1.7f, 0);
    line(cx + 10, cy + radius / 2, radius / 3, radius, game ? "02" : "01",
         white, accent, tilt, .15f, 2.5f, 0);
    spark(cx + radius * 7 / 10, cy - radius * 7 / 10, t * 2.2f);
    spark(cx - radius * 8 / 10, cy + radius * 4 / 10, t * 2.2f + 2.8f);
}

static void steps(const SetupView* v) {
    caption(351, 76, 13, 197, v->ready[0] && v->ready[1] ? "BOTH DISCS READY" : "BOTH DISCS REQUIRED", white);
    for (int i = 0; i < 2; i++) {
        int at = 553 + i * 139;
        int active = i == v->game && v->page != PAGE_DONE;
        Color tint1 = v->ready[i] ? 0x92ff4c : active ? 0xffdf3d : 0xb795cc;
        for (int y = -19; y <= 19; y++) {
            for (int x = -19; x <= 19; x++) {
                float r = sqrtf(x*x + y*y);
                if (r > 19) continue;
                Color c = r >= 18 ? ink : r > 14 ? mix(white, 0x716a9b, (y + 12) / 23.f) :
                          mix(0x150b24, tint1, (y + 15) / 72.f);
                pixel(at + x, 76 + y, c, 19 - r);
            }
        }
        if (v->ready[i]) {
            for (int x = -8; x <= 8; ++x) {
                int y = x < -3 ? x + 8 : 2 - x;
                rect(at + x, 74 + y, 2, 4, tint1, 1);
            }
        } else {
            title(at, 76, 15, 16, i ? "2" : "1", tint1, tint1);
        }
        title(at + 57, 76, 17, 69, i ? "CVS2" : "MVC2", active || v->ready[i] ? white : tint1, tint1);
    }
}

typedef struct { int x, y, w, h; } Box;

int setup_visible(int page) { return page == PAGE_BROWSE ? 7 : 4; }

static Box row_box(int page, int count, int row, int focus) {
    if (page == PAGE_BROWSE) return (Box){ 91, 171 + row * 30, 672, 27 };
    int compact = count >= 4;
    int w = focus ? 378 : 350;
    int cy = page == PAGE_DONE ? 330 : compact ? 226 + row * 36 : 239 + row * 46;
    return (Box){ 535 - w / 2, cy, w, (compact ? 26 : 33) + 4 * focus };
}

/* Local coordinates from the left edge and vertical centre of the oval. */
static float button_depth(Box b, float x, float y) {
    float ry = .5f * b.h;
    float side = fmaxf(0, fabsf(x - .5f * b.w) - .5f * b.w + ry * 1.47f);
    return ry - sqrtf(side * side * .46f + y * y);
}

int setup_hit(int page, int top, int count, int selected, float x, float y) {
    if (page == PAGE_COPY) return -1;
    int n = page == PAGE_DONE ? 1 : count - top;
    for (int i = 0; i < n && i < setup_visible(page); ++i) {
        int active = page == PAGE_DONE || top + i == selected;
        Box b = row_box(page, count, i, active);
        if (page == PAGE_BROWSE && !active) {
            if (x >= b.x + 10 && x < b.x + b.w - 10 && y >= b.y - 13 && y < b.y + 13) return top + i;
        } else if (x >= b.x && x < b.x + b.w && button_depth(b, x - b.x, y - b.y) > 0) {
            return top + i;
        }
    }
    return -1;
}

/* The outer ellipse and text of the active option expand together. */
static void button(Box b, int active, float t) {
    float ry = b.h * .5f;
    float pulse = .5f + .5f * sinf(4.7f * t);
    for (int j = -(b.h / 2); j <= b.h / 2; j++) {
        float ny = j / ry, f = (ny + 1) * .5f;
        Color edge = mix(0xf6f4ff, 0x27213d, f * 1.75f);
        if (f > .7f) edge = mix(0x27213d, 0x958ab5, (f - .7f) * 3);
        Color bar = mix(0x215268, 0x102137, f);
        if (active) {
            edge = mix(0xf4ff94, 0x49cd00, f);
            bar = mix(0xc6ff23, 0x30ce03, f);
        }
        for (int x = 0; x < b.w; x++) {
            float d = button_depth(b, x, j);
            if (d <= 0) continue;
            Color c = d < 1 ? ink : d < 2.8f ? edge : d < 4 && !active ? 0x0e071c : bar;
            if (active && d > 3) {
                float shine = unit(1 - fabsf(x + j - fmodf(t * 153, 560) + 80) / 38);
                c = mix(c, white, .19f * pulse + .38f * shine);
            }
            pixel(b.x + x + 1, b.y + j + 2, ink, .8f * d);
            pixel(b.x + x, b.y + j, c, d);
        }
    }
    if (active) {
        int x = b.x - 22 + (int)(3 * sinf(5 * t));
        for (int i = 0; i < 2; i++) {
            for (int y = -11; y <= 11; y++) {
                int a = x + 10 * i - abs(y);
                rect(a - 1, b.y + y, 10, 1, ink, 1);
                rect(a, b.y + y, 7, 1, mix(0xfff57f, 0xff9624, (y+11) / 22.f), 1);
            }
        }
    }
}

/* Preserve the end of a path, especially the extension. Never shorten the
   path passed to the importer. Non-ASCII names get one fallback per glyph. */
static void fit(char* result, const char* value, int max) {
    char buf[1280];
    int n = 0;
    for (const unsigned char* p = (const unsigned char*)value; p && *p && n < (int)sizeof buf - 1; p++) {
        if ((*p & 0xc0) != 0x80) buf[n++] = (char)glyph(*p);
    }
    buf[n] = 0;
    if (n > max) {
        memcpy(result, "...", 3);
        memcpy(result + 3, buf + n - max + 3, max - 2);
    } else memcpy(result, buf, n + 1);
}

static void game_name(int game) {
    title(535, 163, 23, 440, game ? "CAPCOM VS. SNK 2" : "MARVEL VS. CAPCOM 2", 0xffffaf, gold);
    caption(535, 193, 13, 335, game ? "DREAMCAST  /  JAPAN" : "DREAMCAST  /  USA", ice);
}

static void more(int x, int y, int dir) {
    for (int j = 0; j < 8; j++) rect(x - j, y + dir * (4 - j), j * 2 + 1, 1, gold, 1);
}

static void options(const SetupView* v, float t) {
    disc(211, 250, 97, v->game, t);
    game_name(v->game);
    for (int j = 0; j < setup_visible(v->page) && v->top + j < v->count; j++) {
        int id = v->top + j, active = id == v->selected;
        const SetupRow* r = &v->rows[id];
        Box b = row_box(v->page, v->count, j, active);
        button(b, active, t);
        Color hi = 0xc4faff, lo = 0x2bbfff;
        if (r->kind == ROW_QUIT) { hi = 0xffbbb2; lo = 0xff2b49; }
        if (r->kind == ROW_FOUND || r->kind == ROW_KEEP) { hi = 0xfaffbe; lo = 0xffcf3d; }
        if (r->kind == ROW_BROWSE) { hi = 0xf4cfff; lo = 0xbc76ff; }
        if (active) hi = lo = white;
        if (r->off && !active) hi = lo = 0xb3b0cb;
        char name[64];
        fit(name, r->text, 28);
        title(535, b.y, v->count >= 4 || r->kind == ROW_FOUND ? 14 : 17, 306, name, hi, lo);
    }
    if (v->top) more(752, 225, -1);
    if (v->top + setup_visible(v->page) < v->count) more(752, 332, 1);
}

static void folder(int x, int y, int kind) {
    if (kind == ROW_FILE) {
        for (int j = -9; j <= 9; ++j) {
            for (int i = -9; i <= 9; ++i) {
                int r = i * i + j * j;
                if (r <= 80) pixel(x + i, y + j, r < 7 ? ink : mix(0x8bbbff, white, (i + 8) / 15.f), 1);
            }
        }
    } else if (kind == ROW_UP) {
        more(x, y - 5, -1);
        rect(x - 2, y - 2, 5, 9, gold, 1);
    } else {
        rect(x - 10, y - 6, 21, 14, 0x8a4414, 1);
        rect(x - 9, y - 8, 9, 4, gold, 1);
        rect(x - 9, y - 5, 19, 12, 0xffc848, 1);
        rect(x - 9, y - 3, 19, 2, 0xfff8bd, 1);
    }
}

static void browser(const SetupView* v, float t) {
    char name[96];
    fit(name, v->directory && *v->directory ? v->directory : "CHOOSE A LOCATION", 59);
    line(96, 144, 12, 573, name, 0xfffcbb, gold, 0, 0, 1, 1);
    snprintf(name, sizeof name, "%d / %d", v->count ? v->selected + 1 : 0, v->count);
    caption(726, 144, 11, 80, name, ice);
    int visible = setup_visible(v->page);
    for (int j = 0; j < visible && v->top + j < v->count; j++) {
        int id = v->top + j, focus = id == v->selected;
        const SetupRow* r = &v->rows[id];
        Box b = row_box(v->page, v->count, j, focus);
        if (focus) button(b, 1, t);
        else rect(b.x + 10, b.y - 13, b.w - 20, 26, 0x070723, j % 2 ? .22f : .38f);
        folder(117, b.y, r->kind);
        fit(name, r->text, r->kind == ROW_PLACE ? 26 : 51);
        int wide = r->kind == ROW_PLACE ? 222 : r->kind == ROW_FILE ? 498 : 596;
        line(141, b.y, 13, wide, name, white, focus ? white : 0xdae5ff, 0, 0, 1.4f, 1);
        if (r->kind == ROW_FILE) {
            if (r->bytes < 1048576) snprintf(name, sizeof name, "%lld KB", (r->bytes + 1023) / 1024);
            else snprintf(name, sizeof name, "%lld MB", r->bytes >> 20);
            caption(697, b.y, 11, 93, name, white);
        }
        if (r->kind == ROW_PLACE) {
            fit(name, r->path, 40);
            line(373, b.y, 10, 362, name, ice, ice, 0, 0, 1, 1);
        }
    }
    if (v->count > visible) {
        int size = limit(198 * visible / v->count, 198);
        if (size < 14) size = 14;
        rect(770, 160, 6, 198, ink, 1);
        rect(770, 160 + (198 - size) * v->top / (v->count - visible), 6, size, gold, 1);
    }
}

static void progress(const SetupView* v, float t) {
    char s[84];
    disc(211, 250, 97, v->game, t * 3);
    game_name(v->game);
    float f = v->total ? unit((float)v->used / v->total) : 0;
    if (v->total) snprintf(s, sizeof s, "IMPORTING   %d%%", (int)(100 * f));
    else snprintf(s, sizeof s, "READING DISC...");
    title(535, 236, 18, 365, s, white, ice);
    for (int j = 0; j < 30; j++) {
        int x = 333 - j / 2, y = 258 + j;
        rect(x, y, 417, 1, j < 3 ? 0xf8f4ff : j >= 27 ? 0x837fac : 0x101026, 1);
        if (j < 5 || j >= 25) continue;
        for (int k = 0; k < 34; k++) {
            int full = v->total ? k < f * 34 : (k + 34 - (int)(t * 28) % 34) % 34 < 6;
            Color c = mix(0x2eeeff, 0xa9ff28, k / 34.f);
            if (k > 25) c = mix(0x9fff20, gold, (k - 25) / 8.f);
            rect(x + 5 + k * 12, y, 10, 1, full ? tint(c, 44 - 4 * j) : 0x262449, 1);
        }
    }
    if (v->total) {
        snprintf(s, sizeof s, "%.1f / %.1f MB", v->used / 1024., v->total / 1024.);
        caption(535, 312, 14, 360, s, white);
    }
    fit(s, v->file, 44);
    caption(535, 340, 11, 407, s, ice);
}

static void done(const SetupView* v, float t) {
    char s[86];
    disc(151, 213, 69, 0, t);
    disc(259, 285, 69, 1, t + 2);
    title(535, 174, 25, 410, "SETUP COMPLETE", 0xffffcf, gold);
    caption(535, 216, 15, 412, "11 EXTRA STAGES", ice);
    caption(535, 242, 15, 412, "NEW FIGHTERS IN ULTIMATE", ice);
    snprintf(s, sizeof s, "%d FILES   /   %u MB", v->files, v->total / 1024);
    caption(535, 280, 12, 356, s, white);
    Box b = row_box(PAGE_DONE, 1, 0, 1);
    button(b, 1, t);
    title(535, b.y, 18, 294, "START GAME", white, white);
}

/* Help stays below the list. A bad disc or a failed copy gets two lines
   without moving the focus or covering an action. */
static void help(const SetupView* v) {
    char s[96];
    if (v->page != PAGE_COPY && v->status && v->status[0]) {
        const char* msg = v->status;
        int n = (int)strlen(msg), cut = n;
        if (cut > 75) {
            for (cut = 75; cut > 15 && msg[cut] != ' '; --cut) {}
            if (cut <= 15) cut = 75;
        }
        snprintf(s, sizeof s, "%.*s", cut, msg);
        caption(W / 2, n > cut ? 395 : 403, 12, 760, s, v->status_color);
        if (cut < n) {
            fit(s, msg + cut + (msg[cut] == ' '), 75);
            caption(W / 2, 411, 11, 760, s, v->status_color);
        }
        return;
    }
    const char* message = NULL;
    if (v->page == PAGE_DONE) {
        message = "YOUR GAME DATA IS READY. YOU CAN PLAY WITHOUT THE DISCS.";
    } else if (v->page == PAGE_COPY) {
        strcpy(s, "COPYING TO ");
        fit(s + 11, v->path, 64);
        message = s;
    } else if (v->page == PAGE_BROWSE) {
        message = v->game ? "CHOOSE YOUR JAPANESE CAPCOM VS. SNK 2 DISC." :
                            "CHOOSE YOUR USA MARVEL VS. CAPCOM 2 DISC.";
    } else if (v->count) {
        const SetupRow* row = &v->rows[v->selected];
        if (row->kind == ROW_FOUND) {
            fit(s, row->path, 76);
            message = s;
        } else if (row->kind == ROW_KEEP) message = "USE THE FILES ALREADY IMPORTED.";
        else if (row->kind == ROW_QUIT) message = "QUIT SETUP. COMPLETED IMPORTS ARE SAVED.";
        else if (row->kind == ROW_DIALOG) message = "OPEN YOUR SYSTEM FILE PICKER TO SELECT A DISC IMAGE.";
        else message = "CHOOSE A CHD, GDI, CUE, ISO, TRACK 3 BIN OR DISC FOLDER.";
    }
    if (message) caption(W / 2, 403, 12, 752, message, white);
}

static void icon(int x, int y, const ActionHint* hint, int w) {
    if (hint->shape == HINT_KEY) {
        rect(x, y - 11, w, 23, ink, 1);
        rect(x + 1, y - 10, w - 2, 21, 0xdbe4ff, 1);
        rect(x + 2, y - 8, w - 4, 17, 0x29263a, 1);
        rect(x + 3, y - 7, w - 6, 6, 0x4c516c, 1);
        caption(x + w / 2, y, 11, w - 9, hint->label, white);
        return;
    }
    x += w / 2;
    for (int j = -14; j <= 14; ++j) {
        for (int i = -14; i <= 14; ++i) {
            int r = i*i + j*j, a = abs(i), b = abs(j);
            if (r > 180) continue;
            Color c = r > 155 ? ink : r > 120 ? mix(white, 0x746a96, (j + 10) / 20.f) : 0x18162f;
            if (hint->shape == HINT_CROSS && abs(a-b) < 2 && a+b <= 13) c = 0x8ccaff;
            if (hint->shape == HINT_CIRCLE && r > 29 && r < 66) c = 0xff7c88;
            if (hint->shape == HINT_SQUARE && (a == 6 || b == 6 || a == 5 || b == 5) && a <= 6 && b <= 6) c = 0xff9ed8;
            if (hint->shape == HINT_TRIANGLE && j >= -7 && j <= 5 && a <= 8 &&
                (abs(2*a - j - 7) < 3 || (j >= 4 && a <= 7))) c = 0x60ffda;
            pixel(x+i, y+j, c, 1);
        }
    }
    if (hint->shape == HINT_BUTTON) title(x, y, 13, 15, hint->label, white, white);
}

static void draw_hints(uint32_t* canvas, int center, int y, const ActionHint hints[MAX_ACTION_HINTS]) {
    build_alphabet();
    dst = canvas;
    int keys[MAX_ACTION_HINTS], widths[MAX_ACTION_HINTS], n = 0, total = 0;
    for (int i = 0; i < MAX_ACTION_HINTS; i++) {
        const ActionHint* h = &hints[i];
        if (!h->verb[0]) break;
        keys[i] = h->shape == HINT_KEY ? limit((int)strlen(h->label) * 10, 70) + 13 : 29;
        widths[i] = keys[i] + 9 + (int)strlen(h->verb) * 11;
        total += widths[i];
        n++;
    }
    int gap = n > 1 ? limit((547 - total) / (n - 1), 36) : 0;
    int x = center - (total + gap * (n - 1)) / 2;
    for (int i = 0; i < n; ++i) {
        const ActionHint* h = &hints[i];
        icon(x, y, h, keys[i]);
        line(x + keys[i] + 9, y, 12, widths[i] - keys[i] - 9, h->verb, white, ice, 0, 0, 1.1f, 1);
        x += widths[i] + gap;
    }
}

void setup_draw_hints(uint32_t* canvas, int center, int y, const ActionHint hints[MAX_ACTION_HINTS]) {
    dst_w = RD_WIDTH;
    draw_hints(canvas, center, y, hints);
    dst_w = W;
}

void setup_draw(uint32_t* canvas, const SetupView* v, uint32_t ms) {
    if (!paper[0]) background();
    dst = canvas;
    memcpy(canvas, paper, sizeof paper);
    float t = ms * .001f;
    steps(v);
    switch (v->page) {
    case PAGE_BROWSE: browser(v, t); break;
    case PAGE_COPY: progress(v, t); break;
    case PAGE_DONE: done(v, t); break;
    default: options(v, t); break;
    }
    help(v);
    draw_hints(canvas, 318, 441, v->hints);
}
