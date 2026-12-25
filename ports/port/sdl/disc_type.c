/* DM0C's lettering as it is on the disc: one quad per line, from a picture set letter by letter in the sheets' texels. */
#include <math.h>
#include <string.h>

#include "disc_type.h"
#include "../nl/nl_port.h"

#define DM0C_TEX    0x850       /* the file's first texture in the common textures (tex_load.c) */

enum { FIRST = '!', LAST = '~', COUNT = LAST - FIRST + 1, ROWS = DISC_INK_ROWS, ABOVE = DISC_INK_BASE, COLS = DISC_INK_COLS };

/* Where each letter's ink is: columns x0 up to x1, over the baseline y (the first row below the capitals). The bearings are
   the room the disc's own words leave on each side, in hundredths of a texel, fitted over every pair on the sheets. */
typedef struct {
    char ch;
    uint8_t sheet, white, x0, x1, y;
    int8_t left, right;
} CUT;

static const CUT caps_cut[] = {
    {'A', 6,1,  84,100, 92, -24, 98}, {'B', 6,1,   5, 18,139,  50, 30}, {'C', 6,1, 106,121, 20,  70,-15},
    {'D', 6,1, 226,240, 44,  23, 28}, {'E', 6,1,  22, 34, 20,  54, 45}, {'F', 6,1,  94,107, 44, -52, 68},
    {'G', 6,1,  85,101, 68,   2, 30}, {'H', 7,1, 121,135, 68,  23,107}, {'I', 6,1, 218,222, 20,  37, 33},
    {'J', 6,1, 136,146,164,  67, 46}, {'K', 6,1,  97,112,116, -29,-17}, {'L', 6,1,  65, 77,139,  62, 57},
    {'M', 6,1,   4, 21, 20,  75, -7}, {'N', 6,1,  71, 84, 68,  68, 89}, {'O', 6,1, 155,170, 44,  30, 83},
    {'P', 6,1, 191,203, 20,  95, 24}, {'R', 6,1,  68, 81, 20,  18, 37}, {'S', 6,1,   5, 18, 92, 108, 15},
    {'T', 6,1,  73, 87, 44,  97,-33}, {'U', 6,1, 147,161,164,  55, 19}, {'V', 6,1, 114,129, 68,  50,  5},
    {'W', 6,1,  48, 67,116,  37, 53}, {'X', 6,1, 220,236,116,  54, 60}, {'Y', 6,1,  82, 97, 20,  78,  0},
    {'Z', 6,1, 120,133,139, -14, 47},
    {'0', 6,1,   6, 19,212, 100,100}, {'1', 6,1,  33, 40,212, 100,100}, {'2', 6,1,  55, 67,212, 100,100},
    {'3', 6,1,  78, 90,212, 100,100}, {'4', 6,1, 102,114,212, 100,100}, {'5', 6,1, 127,138,212, 100,100},
    {'6', 6,1, 150,162,212, 100,100}, {'7', 6,1, 174,185,212, 100,100}, {'8', 6,1, 197,209,212, 100,100},
    {'9', 6,1, 221,233,212, 100,100}, {'.', 7,1, 212,216, 93, 100,100},
};

static const CUT text_cut[] = {
    {'a',10,0,  80, 90,104, -16, 11}, {'b',10,0, 128,137,104,  82,-27}, {'c',10,0, 185,194,104, -27, 46},
    {'d',10,0,  90,100,104, -12,-27}, {'e',10,0, 165,174,104,   7, 99}, {'f',10,0,  78, 84,146,  30, 28},
    {'g',10,0,  43, 52,167, 111, 33}, {'h',10,0, 221,230,209,  78,-55}, {'i',10,0, 114,117, 83,  86,-54},
    {'j',10,0,  29, 34,146,  32, 49}, {'k',10,0, 153,162,209,  19, 44}, {'l',10,0, 162,164,104,  73, 51},
    {'m', 7,0, 166,181,206, -57,  9}, {'n', 7,0,  52, 61,185, -34, 63}, {'o',10,0, 113,122,104,  67,-12},
    {'p',10,0, 152,161,250, -28,103}, {'r', 7,0, 139,146,185, -30,  9}, {'s',10,0,  77, 85,209,  79,-29},
    {'t',10,0, 106,112,104,  33, 92}, {'u',10,0,  34, 43,146, -20, 90}, {'v',15,0,  66, 75, 42,  56, 50},
    {'w', 7,0, 111,125,206, -31, 20}, {'x', 7,0,  22, 31,164,  50, 32}, {'y',10,0,  29, 38,104,  65, 19},
    {'z',10,0, 210,218, 19, -24,  6},
    {'A', 7,0,  11, 23,206,  30, 97}, {'C',10,0,   6, 17,230,  60, 23}, {'D',10,0,   6, 18,209, 100, 22},
    {'E', 7,0,  11, 21,164, 100, 50}, {'L',12,0,  84, 94,150, 100, 30}, {'M', 7,0, 108,121,164, 100,  6},
    {'N',15,0, 136,147,105, 100, 35}, {'O',15,0,  36, 48,126,  60, 60}, {'P',10,0, 127,136,230, 100, 40},
    {'S',15,0,   4, 14,105,  60, 64}, {'T',10,0,   5, 16, 83,  30, 28}, {'V', 7,0,  96,107,164,  30, 50},
    {'Y',15,0,   8, 20, 20,  30,-30}, {'2',10,0, 170,179, 62, 100,100}, {'.',10,0, 185,188, 62, 100,100},
    {',',10,0, 243,246,146, 100,100}, {'/',10,0, 200,207,167, 100,100},
};

typedef struct {
    uint8_t width;
    int8_t left, right;         /* hundredths of a texel */
    uint8_t ink[ROWS][COLS];    /* row ABOVE is the first below the baseline */
} GLYPH;

static GLYPH glyphs[DISC_FACES][COUNT];
static int available;

static int bar(float x, float y, float l, float t, float r, float b) {
    return x >= l && x < r && y >= t && y < b;
}

static int line(float x, float y, float ax, float ay, float bx, float by, float w) {
    /* a diagonal cut level at its ends, w wide across */
    float t = (y - ay) / (by - ay), half = .5f * w * sqrtf((bx - ax) * (bx - ax) + (by - ay) * (by - ay)) / fabsf(by - ay);
    return t >= 0 && t < 1 && fabsf(x - ax - t * (bx - ax)) < half;
}

static int disk(float x, float y, float cx, float cy, float rx, float ry) {
    x = (x - cx) / rx, y = (y - cy) / ry;
    return x * x + y * y < 1;
}

static int ring(float x, float y, float cx, float cy, float rx, float ry, float w, float h) {
    return disk(x, y, cx, cy, rx, ry) && !disk(x, y, cx, cy, rx - w, ry - h);
}

/* The sentence case's letters that no sheet has, h (13) texels from the top of the capitals to the baseline, s the stem. */
static float text_shape(int ch, float x, float y, int measure) {
    const float s = 2.3f, t = 2.0f, h = 13;
    if (measure) {
        switch (ch) {
        case 'B': return 10; case 'F': return 9; case 'G': return 12; case 'H': return 10.5f; case 'I': return s;
        case 'J': return 8; case 'K': return 11; case 'Q': return 12; case 'R': return 10.5f; case 'U': return 10;
        case 'W': return 16; case 'X': return 11.5f; case 'Z': return 10;
        case '0': case '3': case '4': case '5': case '6': case '7': case '8': case '9': return 9; case '1': return 5;
        case '!': case ':': case ';': case '\'': return 2.4f; case '"': return 6; case '?': return 9; case '-': return 5;
        case '+': return 9; case '(': case ')': return 4; case '%': return 14; case '&': return 12;
        case '_': return 9;
        default: return 0;
        }
    }
    switch (ch) {
    case 'B': return bar(x,y, 0,0, s,h) || (x >= s - .2f && (ring(x,y, 5.6f,3.5f, 3.9f,3.5f, s,t) || ring(x,y, 5.8f,9.2f, 4.2f,3.8f, s,t)) && x > 5.4f) ||
                     bar(x,y, s-.1f,0, 5.6f,t) || bar(x,y, s-.1f,5.4f, 5.7f,7.2f) || bar(x,y, s-.1f,h-t, 5.8f,h);
    case 'F': return bar(x,y, 0,0, s,h) || bar(x,y, 0,0, 9,t) || bar(x,y, 0,5.5f, 8.2f,7.5f);
    case 'G': return (ring(x,y, 6,6.5f, 6,6.8f, s,t) && !(x > 7 && y > 4.1f && y < 6.8f)) || bar(x,y, 6.4f,6.6f, 12,8.4f) || bar(x,y, 10,6.6f, 12,h);
    case 'H': return bar(x,y, 0,0, s,h) || bar(x,y, 10.5f-s,0, 10.5f,h) || bar(x,y, 0,5.4f, 10.5f,7.4f);
    case 'I': return bar(x,y, 0,0, s,h);
    case 'J': return bar(x,y, 8-s,0, 8,9) || (y >= 8.6f && ring(x,y, 4,9, 4,4.3f, s,t));
    case 'K': return bar(x,y, 0,0, s,h) || line(x,y, 9.2f,0, 1.6f,8.6f, s) || (y > 5 && line(x,y, 3.9f,4.4f, 9.6f,h, s));
    case 'Q': return ring(x,y, 6,6.5f, 6,6.8f, s,t) || line(x,y, 6.8f,8.2f, 10.8f,13.4f, 2);
    case 'R': return bar(x,y, 0,0, s,h) || bar(x,y, s-.1f,0, 6,t) || bar(x,y, s-.1f,5.8f, 6,7.7f) || (x > 5.8f && ring(x,y, 6,3.85f, 4.2f,3.85f, s,t)) ||
                     line(x,y, 5.4f,7, 9.2f,h, s);
    case 'U': return (y < 8.6f && (bar(x,y, 0,0, s,9) || bar(x,y, 10-s,0, 10,9))) || (y >= 8.6f && ring(x,y, 5,8.6f, 5,4.6f, s,t));
    case 'W': return line(x,y, 1.2f,0, 4.4f,h, 2.1f) || line(x,y, 8,0, 4.6f,h, 2.1f) || line(x,y, 8,0, 11.4f,h, 2.1f) || line(x,y, 14.8f,0, 11.6f,h, 2.1f);
    case 'X': return line(x,y, 1.5f,0, 10,h, s) || line(x,y, 10,0, 1.5f,h, s);
    case 'Z': return bar(x,y, .4f,0, 9.8f,t) || bar(x,y, 0,h-t, 10,h) || (y >= t && y < h - t && line(x,y, 8.6f,t-.4f, 1.4f,h-t+.4f, s));
    case '0': return ring(x,y, 4.5f,6.5f, 4.5f,6.7f, s,t);
    case '1': return bar(x,y, 2.7f,0, 5,h) || line(x,y, 3.6f,.3f, 0,3.4f, 1.6f);
    case '3': return (ring(x,y, 4.4f,3.6f, 4.1f,3.7f, s,t) && (x > 4 || y < 3)) || (ring(x,y, 4.4f,9.3f, 4.5f,3.9f, s,t) && (x > 4 || y > 9.6f));
    case '4': return bar(x,y, 5.4f,0, 7.6f,h) || bar(x,y, 0,8.2f, 9,10) || (y < 9 && line(x,y, 6.2f,0, .9f,9, 1.7f));
    case '5': return bar(x,y, 1.2f,0, 8.4f,t) || line(x,y, 2.2f,0, 1.4f,7, 2) || (ring(x,y, 4.4f,8.8f, 4.5f,4.4f, s,t) && (x > 3.4f || y > 9.6f || y < 7));
    case '6': return ring(x,y, 4.5f,9, 4.5f,4.2f, s,t) || (ring(x,y, 4.7f,6.5f, 4.7f,6.7f, s,t) && (x < 4 || y < 3.4f) && y < 9.5f);
    case '7': return bar(x,y, 0,0, 9,t) || (y >= t - .2f && line(x,y, 7.7f,t-.4f, 3.2f,h, s));
    case '8': return ring(x,y, 4.5f,3.4f, 4,3.6f, s,t) || ring(x,y, 4.5f,9.3f, 4.5f,3.9f, s,t);
    case '9': return text_shape('6', 9 - x, h - y, 0);
    case '!': return bar(x,y, 0,0, 2.4f,8.8f) || bar(x,y, 0,10.6f, 2.4f,h);
    case ':': return bar(x,y, 0,4, 2.4f,6.4f) || bar(x,y, 0,10.6f, 2.4f,h);
    case ';': return bar(x,y, 0,4, 2.4f,6.4f) || bar(x,y, 0,10.6f, 2.4f,h) || line(x,y, 1.7f,h-.2f, .5f,15, 1.2f);
    case '\'': return bar(x,y, .1f,0, 2.3f,2.4f) || line(x,y, 1.6f,2.2f, .5f,4.6f, 1.3f);
    case '"': return bar(x,y, 0,0, 2.2f,4) || bar(x,y, 3.8f,0, 6,4);
    case '?': return (ring(x,y, 4.5f,3.9f, 4.5f,4.1f, s,t) && (y < 4 || x > 5)) || bar(x,y, 3.3f,7, 5.6f,9) || line(x,y, 6.6f,5.6f, 4.4f,8, 2) || bar(x,y, 3.3f,10.6f, 5.7f,h);
    case '-': return bar(x,y, 0,7, 5,9);
    case '_': return bar(x,y, 0,14, 9,16);
    case '+': return bar(x,y, 0,6, 9,8) || bar(x,y, 3.5f,2.5f, 5.5f,11.5f);
    case '(': return ring(x,y, 6.2f,6.5f, 6.2f,9, 1.9f,1.4f) && x < 4 && y > -1 && y < 15;
    case ')': return text_shape('(', 4 - x, y, 0);
    case '%': return ring(x,y, 3,3.2f, 3,3.3f, 1.7f,1.6f) || ring(x,y, 11,9.8f, 3,3.3f, 1.7f,1.6f) || line(x,y, 10.2f,0, 3.8f,h, 1.6f);
    case '&': return ring(x,y, 4.6f,3, 3.2f,3.1f, 1.9f,1.7f) || (ring(x,y, 4.4f,9.4f, 4.4f,3.8f, s,t) && (x < 7.4f || y > 8)) || line(x,y, 3,3.8f, 10.4f,h, s) || line(x,y, 10.6f,6.6f, 8.2f,11.2f, 1.9f);
    }
    return 0;
}

/* The capitals' signs, 16 texels tall in the heavy stems of the ovals. Q is O with a tail (see disc_type_ready). */
static float caps_shape(int ch, float x, float y, int measure) {
    const float d = 4, h = 16;
    if (measure) {
        switch (ch) {
        case ':': case '!': case '\'': return d; case ',': case ';': return d; case '-': return 9; case '+': return 13;
        case '?': return 13; case '/': return 9; case '&': return 15; case '(': case ')': return 6; case '%': return 18;
        case '"': case '_': case '=': case '\\': case '^': return 9; case '`': return 5; case '|': return 3;
        case '[': case ']': return 6; case '{': case '}': return 7; case '<': case '>': case '*': return 8;
        case '~': return 10; case '#': return 12; case '$': return 11; case '@': return 14;
        default: return 0;
        }
    }
    switch (ch) {
    case ':': return bar(x,y, 0,4, d,8) || bar(x,y, 0,12, d,h);
    case '!': return bar(x,y, 0,0, d,10.6f) || bar(x,y, 0,12.2f, d,h);
    case '\'': return bar(x,y, 0,0, d,3.6f) || line(x,y, 2.8f,3.4f, 1.2f,6.6f, 2);
    case ',': return bar(x,y, 0,12.2f, d,h) || line(x,y, 2.8f,h-.2f, 1.2f,18.6f, 1.9f);
    case ';': return caps_shape(':', x, y, 0) || caps_shape(',', x, y, 0);
    case '-': return bar(x,y, 0,7, 9,10.2f);
    case '+': return bar(x,y, 0,7.4f, 13,10.6f) || bar(x,y, 4.9f,2.5f, 8.1f,15.5f);
    case '?': return (ring(x,y, 6.5f,5, 6.5f,5.2f, 4,3.2f) && (y < 5 || x > 6.5f)) || line(x,y, 9.4f,7, 6.5f,10.8f, 3.6f) || bar(x,y, 4.4f,12.2f, 8.4f,h);
    case '/': return line(x,y, 7.4f,0, 1.6f,h, 2.8f);
    case '&': return ring(x,y, 6,4, 4.6f,4.2f, 2.8f,2.4f) || (ring(x,y, 5.8f,11.3f, 5.8f,4.9f, 3.6f,2.9f) && (x < 9 || y > 10)) || line(x,y, 4.4f,5, 13,h, 3.6f) || line(x,y, 13.4f,8, 10.4f,14, 2.8f);
    case '(': return ring(x,y, 8.6f,8, 8.6f,11, 3.4f,2.4f) && x < 6 && y > -.5f && y < 18;
    case ')': return caps_shape('(', 6 - x, y, 0);
    case '%': return ring(x,y, 4,4, 4,4.2f, 2.4f,2.2f) || ring(x,y, 14,12, 4,4.2f, 2.4f,2.2f) || line(x,y, 13,0, 5,h, 2.6f);
    case '"': return bar(x,y, 0,0, 3.4f,5) || bar(x,y, 5.6f,0, 9,5);
    case '`': return line(x,y, 1.5f,0, 3.5f,4, 2.6f);
    case '_': return bar(x,y, 0,14.6f, 9,17);
    case '=': return bar(x,y, 0,4, 9,7) || bar(x,y, 0,9.4f, 9,12.4f);
    case '\\': return caps_shape('/', 9 - x, y, 0);
    case '|': return bar(x,y, 0,0, 3,h);
    case '[': return bar(x,y, 0,0, 3,h) || bar(x,y, 0,0, 6,2.5f) || bar(x,y, 0,h-2.5f, 6,h);
    case ']': return caps_shape('[', 6 - x, y, 0);
    case '{': return bar(x,y, 2.2f,1.6f, 4.8f,6.6f) || bar(x,y, 0,6.6f, 3.6f,9.4f) || bar(x,y, 2.2f,9.4f, 4.8f,h-1.6f) ||
                     bar(x,y, 3,0, 7,2.4f) || bar(x,y, 3,h-2.4f, 7,h);
    case '}': return caps_shape('{', 7 - x, y, 0);
    case '<': return line(x,y, 6.2f,2.8f, 1.8f,8.4f, 2.7f) || line(x,y, 1.8f,8.4f, 6.2f,14, 2.7f);
    case '>': return caps_shape('<', 8 - x, y, 0);
    case '^': return line(x,y, 4.5f,0, 1.6f,6, 2.5f) || line(x,y, 4.5f,0, 7.4f,6, 2.5f);
    case '*': return bar(x,y, 2.9f,.5f, 5.1f,8.5f) || line(x,y, 1.4f,2.2f, 6.6f,6.8f, 2) || line(x,y, 6.6f,2.2f, 1.4f,6.8f, 2);
    case '~': return fabsf(y - 8.5f + 1.5f * sinf(x * .63f)) < 1.4f;
    case '#': return bar(x,y, 0,4, 12,6.3f) || bar(x,y, 0,9.7f, 12,12) || line(x,y, 4.8f,1, 3,15, 2.2f) || line(x,y, 9.2f,1, 7.4f,15, 2.2f);
    case '$': return bar(x,y, 4.6f,-1, 6.4f,17) || (ring(x,y, 5.5f,4.6f, 5.3f,4.2f, 3.2f,2.3f) && (y < 4.6f || x < 6)) ||
                     (ring(x,y, 5.5f,11.4f, 5.4f,4.4f, 3.2f,2.3f) && (y > 11.4f || x > 5));
    case '@': return (ring(x,y, 7,8, 7,8, 2.2f,2) && (x < 10 || y < 11.5f)) || ring(x,y, 6.7f,8, 3.7f,4, 1.6f,1.7f) ||
                     bar(x,y, 8.8f,4.6f, 10.6f,11.6f) || bar(x,y, 9.6f,9.8f, 13,11.6f);
    }
    return 0;
}

static void draw_shape(int face, int ch) {
    float (*shape)(int, float, float, int) = face == DISC_CAPS ? caps_shape : text_shape;
    GLYPH *g = &glyphs[face][ch - FIRST];
    float width = shape(ch, 0, 0, 1);
    int tall = face == DISC_CAPS ? 16 : 13;
    if (width <= 0) return;
    g->width = (uint8_t)ceilf(width);
    g->left = g->right = face == DISC_CAPS ? 110 : 60;
    for (int y = 0; y < ROWS; y++) {
        for (int x = 0; x < g->width; x++) {
            int n = 0;
            for (int k = 0; k < 64; k++)
                n += shape(ch, x + (k % 8 + .5f) / 8, y - ABOVE + tall + (k / 8 + .5f) / 8, 0) != 0;
            g->ink[y][x] = (uint8_t)(n * 255 / 64);
        }
    }
}

/* A sheet's texels, NULL until the menu's file is in. They are kept bottom row first. */
static const uint16_t *sheet(int n) {
    NL_TEX *t = &nl_tex[DM0C_TEX + n];
    if (!t->loaded) return NULL;
    nl_tex_use(t);
    return t->tex.format == RD_ARGB4444 && t->tex.width == 256 && t->tex.height == 256 ? t->tex.texels : NULL;
}

static int read_face(int face, const CUT *cut, int n) {
    int above = face == DISC_CAPS ? 17 : 14, below = face == DISC_CAPS ? 1 : 4;
    for (; n > 0; n--, cut++) {
        const uint16_t *texels = sheet(cut->sheet);
        GLYPH *g = &glyphs[face][cut->ch - FIRST];
        if (!texels) return 0;
        g->width = cut->x1 - cut->x0, g->left = cut->left, g->right = cut->right;
        for (int y = -above; y < below; y++) {
            for (int x = cut->x0; x < cut->x1; x++) {
                unsigned p = texels[(255 - cut->y - y) * 256 + x], lit = p >> 4 & 15;
                unsigned ink = (p >> 12) * (cut->white ? lit : 15 - lit);
                g->ink[ABOVE + y][x - cut->x0] = (uint8_t)(ink > 20 ? ink * 255 / 225 : 0);   /* not the next letter's fringe */
            }
        }
    }
    return 1;
}

int disc_type_ready(void) {
    if (available) return 1;
    if (!read_face(DISC_CAPS, caps_cut, (int)(sizeof caps_cut / sizeof *caps_cut)) ||
        !read_face(DISC_TEXT, text_cut, (int)(sizeof text_cut / sizeof *text_cut))) return 0;
    /* q is p turned over, and the capitals' Q is O with a tail */
    GLYPH *q = &glyphs[DISC_TEXT]['q' - FIRST], *p = &glyphs[DISC_TEXT]['p' - FIRST];
    *q = *p, q->left = 60, q->right = 0;
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < p->width; x++) q->ink[y][x] = p->ink[y][p->width - 1 - x];
    q = &glyphs[DISC_CAPS]['Q' - FIRST];
    *q = glyphs[DISC_CAPS]['O' - FIRST];
    for (int y = 0; y < ROWS; y++) {
        for (int x = 0; x < q->width; x++) {
            int n = 0;
            for (int k = 0; k < 16; k++)
                n += line(x + (k % 4 + .5f) / 4, y - ABOVE + 16 + (k / 4 + .5f) / 4, 8.5f, 9.5f, 13.6f, 17, 3.2f);
            if (n * 255 / 16 > q->ink[y][x]) q->ink[y][x] = (uint8_t)(n * 255 / 16);
        }
    }
    for (int face = 0; face < DISC_FACES; face++)
        for (int ch = FIRST; ch <= LAST; ch++)
            if (!glyphs[face][ch - FIRST].width) draw_shape(face, ch);
    return available = 1;
}

static const GLYPH *glyph(int face, int ch) {
    if (face == DISC_CAPS && ch >= 'a' && ch <= 'z') ch += 'A' - 'a';
    const GLYPH *g = ch >= FIRST && ch <= LAST ? &glyphs[face][ch - FIRST] : NULL;
    return g && g->width ? g : &glyphs[face]['?' - FIRST];
}

/* Whole texels, as the sheets are: each letter's place is rounded, and the rounding isn't carried to the next */
int disc_type_place(int face, const char *s, int *at) {
    int x = 0, right = 0, n = 0, space = 0;
    const GLYPH *last = NULL;
    for (; *s; s++, n++) {
        if (*s == ' ') {
            space++;
            if (at) at[n] = -1;
            continue;
        }
        const GLYPH *g = glyph(face, (unsigned char)*s);
        x = last || space ? right + (space ? space * (face == DISC_CAPS ? 7 : 6)
                                           : (int)lroundf((last->right + g->left) / 100.0f)) : 0;
        if (at) at[n] = x;
        right = x + g->width, last = g, space = 0;
    }
    return right;
}

const unsigned char *disc_type_ink(int face, int ch, int *width) {
    const GLYPH *g = glyph(face, ch);
    *width = g->width;
    return g->ink[0];
}

int disc_type_write(FILE *file) {
    return disc_type_ready() && fwrite(glyphs, sizeof glyphs, 1, file) == 1;
}

int disc_type_read(FILE *file) {
    static GLYPH in[DISC_FACES][COUNT];
    if (fread(in, sizeof in, 1, file) != 1) return 0;
    if (available) return 1;        /* what is on the screen was made from the ones in use */
    for (int face = 0; face < DISC_FACES; face++)
        for (int ch = FIRST; ch <= LAST; ch++) {
            int n = in[face][ch - FIRST].width;
            if (n > COLS || (!n && !(face == DISC_TEXT || (ch >= 'a' && ch <= 'z')))) return 0;
        }
    memcpy(glyphs, in, sizeof glyphs);
    return available = 1;
}

int disc_type_width(int face, const char *s) {
    return disc_type_ready() ? disc_type_place(face, s, NULL) : 0;
}

int disc_type_line(int face, const char *s, unsigned short *texels) {
    static uint8_t ink[DISC_LINE_H][DISC_LINE_W];
    int at[DISC_LINE_W], width;
    if (!disc_type_ready() || strlen(s) >= DISC_LINE_W) return 0;
    width = disc_type_place(face, s, at);
    if (width <= 0 || width + 2 * DISC_LINE_PAD > DISC_LINE_W) return 0;
    memset(ink, 0, sizeof ink);
    for (int n = 0; s[n]; n++) {
        if (at[n] < 0) continue;
        const GLYPH *g = glyph(face, (unsigned char)s[n]);
        for (int y = 0; y < ROWS; y++) {
            for (int x = 0; x < g->width; x++) {
                uint8_t *to = &ink[DISC_LINE_BASE - ABOVE + y][DISC_LINE_PAD + at[n] + x];
                if (g->ink[y][x] > *to) *to = g->ink[y][x];
            }
        }
    }
    /* The sheets' outline is solid for two texels and gone by three and a half. */
    float reach = face == DISC_CAPS ? 3.35f : 3.5f;
    for (int y = 0; y < DISC_LINE_H; y++) {
        for (int x = 0; x < DISC_LINE_W; x++) {
            float alpha = 0;
            for (int j = -3; j <= 3; j++) {
                for (int i = -3; i <= 3; i++) {
                    if ((unsigned)(y + j) >= DISC_LINE_H || (unsigned)(x + i) >= DISC_LINE_W || !ink[y + j][x + i]) continue;
                    float a = reach - sqrtf((float)(i * i + j * j));
                    a = (a > 1 ? 1 : a) * ink[y + j][x + i] / 255;
                    if (a > alpha) alpha = a;
                }
            }
            unsigned a = (unsigned)(alpha * 15 + .5f), lit = (ink[y][x] * 15 + 127) / 255;
            if (face == DISC_TEXT) lit = 15 - lit;
            texels[y * DISC_LINE_W + x] = (unsigned short)(a << 12 | lit << 8 | lit << 4 | lit);
        }
    }
    return width;
}

/* Lines stay once made: the menus have few, and a frame under way may still point to one. */
enum { LINES = 32, LINE_MAX = 64 };
static struct {
    char text[LINE_MAX];
    int face, width;
    uint16_t texels[DISC_LINE_W * DISC_LINE_H];
    RD_TEXTURE tex;
} lines[LINES];
static int made;

void disc_type_put(int face, float x, float y, float z, float scale, unsigned left, unsigned right, float shade, const char *s) {
    int n;
    if (rd_discard || z <= 0 || !*s || strlen(s) >= LINE_MAX || !disc_type_ready()) return;
    for (n = 0; n < made && (lines[n].face != face || strcmp(lines[n].text, s)); n++) {}
    if (n == made) {
        if (made == LINES || !(lines[n].width = disc_type_line(face, s, lines[n].texels))) return;
        lines[n].face = face;
        strcpy(lines[n].text, s);
        lines[n].tex = (RD_TEXTURE){.width = DISC_LINE_W, .height = DISC_LINE_H, .format = RD_ARGB4444,
                                    .texels = lines[n].texels, .serial = 1};
        made++;
    }
    RD_STATE state = {.list = RD_TRANS, .depth = RD_GEQUAL, .src = RD_SRC_ALPHA, .dst = RD_INV_SRC_ALPHA,
                      .shading = RD_MODULATE_ALPHA, .use_alpha = 1, .tex_alpha = 1, .bilinear = 1,
                      .fog = RD_FOG_NONE, .uv_mode = 3, .origin = RD_SCENE, .tex = &lines[n].tex};
    /* the color runs over the letters. The outline beyond them is black or white at either end */
    unsigned color[2] = {0xFF000000u, 0xFF000000u}, side[2] = {left, right};
    for (int i = 0; i < 2; i++)
        for (int bit = 0; bit < 24; bit += 8)
            color[i] |= (unsigned)((float)(side[i] >> bit & 255) * shade + .5f) << bit;
    int across = lines[n].width + 2 * DISC_LINE_PAD;
    RD_VTX v[4];
    for (int i = 0; i < 4; i++) {
        int r = i == 1 || i == 2, down = i >= 2;
        v[i] = (RD_VTX){x - RD_X0 + (float)(r ? across - DISC_LINE_PAD : -DISC_LINE_PAD) * scale,
                        y + (float)(down ? DISC_LINE_H - DISC_LINE_BASE : -DISC_LINE_BASE) * scale, 1 / z,
                        r ? (float)across / DISC_LINE_W : 0, down, color[r], 0};
    }
    rd_quad(&state, v);
}
