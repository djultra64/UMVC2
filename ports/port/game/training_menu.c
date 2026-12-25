/*
 * training_menu.c  The Training Menu for 16:9, with STAGE CHANGE and TRAINING TOOLS (training_menu.h)
 *
 * The menu's pages are models of the training stage's file: a group for each button's shadow, face and lettering. On the
 * disc every button has its own width and place. Here each page is made again: buttons of one size on a grid, and the
 * settings in two columns. A page that names the stage is added. All of it is the disc's own art: the buttons are copies of
 * its groups, and the added words are set from the letters in its textures.
 * Made as a training fight loads, never while it runs.
 */

#include <string.h>

#include "training_menu.h"

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned u32;

/* a letter: the texture (3 or 4 of the file), its first row there and its columns. The rows run from its foot up. */
typedef struct {
    char c;
    u8 tex, row, x0, x1;
} LETTER;
static const LETTER letters[] = {
    { 'A', 4, 163, 36, 52 }, { 'B', 3, 115, 5, 18 }, { 'C', 4, 115, 67, 82 }, { 'D', 4, 211, 8, 22 },
    { 'E', 4, 163, 84, 96 }, { 'F', 4, 187, 54, 66 }, { 'G', 4, 163, 68, 83 }, { 'H', 4, 163, 21, 35 },
    { 'I', 4, 187, 67, 71 }, { 'J', 3, 91, 136, 146 }, { 'K', 4, 235, 201, 216 }, { 'L', 4, 115, 38, 51 },
    { 'M', 4, 235, 7, 24 }, { 'N', 4, 163, 53, 67 }, { 'O', 4, 115, 189, 205 }, { 'P', 4, 211, 207, 219 },
    { 'Q', 4, 115, 189, 205 }, { 'R', 4, 187, 153, 166 }, { 'S', 4, 115, 10, 23 }, { 'T', 4, 115, 83, 98 },
    { 'U', 4, 211, 23, 37 }, { 'V', 3, 187, 114, 129 }, { 'W', 3, 139, 48, 67 }, { 'X', 3, 139, 220, 236 },
    { 'Y', 4, 115, 112, 128 }, { 'Z', 3, 115, 120, 133 }, { '0', 3, 43, 6, 19 }, { '1', 3, 43, 33, 40 },
    { '2', 3, 43, 55, 67 }, { '3', 3, 43, 78, 90 }, { '4', 3, 43, 102, 114 }, { '5', 3, 43, 127, 138 },
    { '6', 3, 43, 150, 162 }, { '7', 3, 43, 174, 185 }, { '8', 3, 43, 197, 209 }, { '9', 3, 43, 221, 233 },
    { '-', 3, 91, 219, 237 },
};
#define LETTER_H 20     /* rows taken: the letters have 17 to 19 */
#define SPACE 9         /* between words, as the disc's */

#define TEX_N 256
#define LINE_H 24       /* a word's strip of the added textures, its edge included */
#define LINES (TEX_N / LINE_H)
#define EDGE 3
#define WORDS 131       /* STAGE CHANGE, STAGE, TRAINING TOOLS, and a name for each stage */
#define TEXTURES ((WORDS + LINES - 1) / LINES)
#define UNIT (1.0f / 23.0f)     /* a texture's step in the menu's units: the disc's words are 23 rows, one unit high */

static u32 file[0x30000 / 4];
static u16 sheet[TEX_N * TEX_N];
static u32 made[0x10000];       /* the added models */
static u32 *made_end;
static int *table[TRAINING_NAMES + WORDS];
static int widths[WORDS];       /* each word's, its edges included */

void *host_training_room(void) { return file; }

static u32 twiddle(u32 v) {
    u32 r = 0;
    for (int i = 0; i < 8; i++) r |= (v >> i & 1) << (2 * i);
    return r;
}

#define AT(x, y) (twiddle(x) << 1 | twiddle(y))

/* word n into its strip of sheet: the letters' white, then the black edge around them */
static int word_set(int n, const char *text, const u16 *const tex[2]) {
    static u8 white[LINE_H][TEX_N];
    int x = EDGE, y0 = n % LINES * LINE_H;
    memset(white, 0, sizeof white);
    for (const char *s = text; *s; s++) {
        const LETTER *l = NULL;
        for (int i = 0; i < (int)(sizeof letters / sizeof *letters); i++)
            if (letters[i].c == (*s >= 'a' && *s <= 'z' ? *s - 32 : *s)) l = &letters[i];
        if (!l) {
            x += SPACE;
            continue;
        }
        if (x + l->x1 - l->x0 + EDGE > TEX_N) break;
        for (int r = 0; r < LETTER_H; r++)
            for (int c = l->x0; c < l->x1; c++) {
                u32 p = tex[l->tex - 3][AT((u32)c, (u32)(l->row + r))];
                int v = (int)((p >> 4 & 15) * (p >> 12));      /* 0 to 225 */
                white[r + 3][x + c - l->x0] = (u8)(v / 15);
            }
        x += l->x1 - l->x0 + 1;
    }
    int width = x - 1 + EDGE;
    for (int y = 0; y < LINE_H; y++) {
        for (int c = 0; c < TEX_N; c++) {
            static const u8 ring[4][4] = { { 15, 15, 15, 5 }, { 15, 15, 13, 3 }, { 15, 13, 7, 0 }, { 5, 3, 0, 0 } };
            int alpha = 0;
            for (int dy = -3; dy <= 3; dy++)
                for (int dx = -3; dx <= 3; dx++) {
                    if (y + dy < 0 || y + dy >= LINE_H || c + dx < 0 || c + dx >= TEX_N) continue;
                    int a = white[y + dy][c + dx] * ring[dy < 0 ? -dy : dy][dx < 0 ? -dx : dx] / 15;
                    alpha = a > alpha ? a : alpha;
                }
            u32 v = white[y][c];
            sheet[AT((u32)c, (u32)(y0 + y))] = (u16)(alpha << 12 | v << 8 | v << 4 | v);
        }
    }
    return width;
}

/* the groups of a model: a header of 80 bytes (its sphere at 16, its size at 76), then its strips */
static const u32 *group_at(const int *model, int n) {
    const u32 *p = (const u32 *)model + 6;
    while (n--) p += 20 + p[19] / 4;
    return p;
}

static float get(const u32 *p) {
    float f;
    memcpy(&f, p, 4);
    return f;
}

static void put(u32 *p, float f) { memcpy(p, &f, 4); }

/* x carries a record's mark in its lowest bit */
static void put_x(u32 *p, float f) {
    memcpy(p, &f, 4);
    *p |= 1;
}

static int *model_begin(const int *like) {
    u32 *m = made_end;
    memcpy(m, like, 24);
    made_end += 6;
    return (int *)m;
}

static void model_end(void) {
    *made_end++ = 0;
    *made_end++ = 0;
}

/* a copy of group n of a model, moved */
static u32 *group_move(const int *model, int n, float dx, float dy) {
    const u32 *p = group_at(model, n);
    u32 *g = made_end, *q = g + 20, *end;
    memcpy(g, p, 80 + p[19]);
    made_end = end = q + p[19] / 4;
    put(g + 4, get(g + 4) + dx);
    put(g + 5, get(g + 5) + dy);
    while (q < end && (int)q[0] > 0) {
        u32 cnt = q[1] * (q[0] & 8 ? 3 : 1);
        for (q += 2; cnt--; q += q[0] & 1 ? 8 : 2)
            if (q[0] & 1) put_x(q, get(q) + dx), put(q + 1, get(q + 1) + dy);
    }
    return g;
}

typedef struct { float x0, y0, x1, y1, z; } BOX;

static void box_add(BOX *b, const u32 *p) {
    const u32 *q = p + 20, *end = q + p[19] / 4;
    while (q < end && (int)q[0] > 0) {
        u32 cnt = q[1] * (q[0] & 8 ? 3 : 1);
        for (q += 2; cnt--; q += q[0] & 1 ? 8 : 2) {
            if (!(q[0] & 1)) continue;
            float x = get(q), y = get(q + 1);
            if (!b->z) *b = (BOX){ x, y, x, y, -get(q + 2) };
            b->x0 = x < b->x0 ? x : b->x0, b->x1 = x > b->x1 ? x : b->x1;
            b->y0 = y < b->y0 ? y : b->y0, b->y1 = y > b->y1 ? y : b->y1;
        }
    }
}

/* a copy of group n with its middle at (px, py) of the 854 by 480 picture, width pixels wide, or as wide as it is for 0 */
static void group_fit(const int *model, int n, float px, float py, float width) {
    const u32 *p = group_at(model, n);
    BOX b = { 0 };
    box_add(&b, p);
    float mx = (b.x0 + b.x1) / 2, my = (b.y0 + b.y1) / 2, cx = TRAINING_UX(px, b.z), cy = TRAINING_UY(py, b.z);
    float k = width > 0 && b.x1 > b.x0 ? width * b.z / 320 / (b.x1 - b.x0) : 1;
    u32 *g = group_move(model, n, 0, 0), *q = g + 20, *end = q + g[19] / 4;
    put(g + 4, cx + (get(g + 4) - mx) * k);
    put(g + 5, cy + get(g + 5) - my);
    if (k > 1) put(g + 7, get(g + 7) * k);
    while (q < end && (int)q[0] > 0) {
        u32 cnt = q[1] * (q[0] & 8 ? 3 : 1);
        for (q += 2; cnt--; q += q[0] & 1 ? 8 : 2)
            if (q[0] & 1) put_x(q, cx + (get(q) - mx) * k), put(q + 1, cy + get(q + 1) - my);
    }
}

static int groups(const int *model) {
    const u32 *p = (const u32 *)model + 6;
    int n = 0;
    for (; p[0]; p += 20 + p[19] / 4) n++;
    return n;
}

/* The whole of model no with its middle at (px, py). spread moves its groups apart, and widens the bars of a meter: they
   are taller than the letters at its ends. */
static void model_fit(int **models, int no, float px, float py, float spread) {
    const int *from = models[no];
    BOX all = { 0 };
    int n = groups(from);
    if (!n) return;
    for (int i = 0; i < n; i++) box_add(&all, group_at(from, i));
    table[no] = model_begin(from);
    for (int i = 0; i < n; i++) {
        BOX b = { 0 };
        box_add(&b, group_at(from, i));
        float px_of = 320 / b.z, x = ((b.x0 + b.x1) - (all.x0 + all.x1)) / 2 * px_of * spread;
        int bar = (b.y1 - b.y0) * px_of > 15;
        group_fit(from, i, px + x, py, bar && spread != 1 ? (b.x1 - b.x0) * px_of * spread : 0);
    }
    model_end();
}

/* A line of the settings: what each of its groups is. P the label's plate, I its inside, W the label; L M R the value's
   capsule: its left end, middle and right end. */
static void line_fit(int **models, int no, const char *parts, float y, int middle) {
    const float end = 30, left = TRAINING_VALUE_X - TRAINING_VALUE_W / 2.0f, right = left + TRAINING_VALUE_W;
    const float x = middle ? TRAINING_MID : TRAINING_LABEL_X;
    const int *from = models[no];
    if (groups(from) != (int)strlen(parts)) return;
    table[no] = model_begin(from);
    for (int i = 0; parts[i]; i++) {
        switch (parts[i]) {
        case 'P': group_fit(from, i, x, y, TRAINING_LABEL_W); break;
        case 'I': group_fit(from, i, x, y, TRAINING_LABEL_W - 12); break;
        case 'W': group_fit(from, i, x, y, 0); break;
        case 'L': group_fit(from, i, left + end / 2, y, 0); break;
        case 'R': group_fit(from, i, right - end / 2, y, 0); break;
        case 'M': group_fit(from, i, TRAINING_VALUE_X, y, TRAINING_VALUE_W - 2 * end + 6); break;
        }
    }
    model_end();
}

static void settings_make(int **models) {
    static const struct { u8 page, line, no; const char *parts; } lines[] = {
        { 0, 0, 9, "RLMPWI" }, { 0, 1, 15, "WRLMPI" }, { 0, 2, 16, "WRLMPI" }, { 0, 3, 18, "WRMLPI" },
        { 0, 4, 22, "WRLMPI" }, { 0, 5, 23, "WRLMPI" }, { 0, 6, 24, "WPI" },
        { 1, 0, 4, "PMLRWI" }, { 1, 1, 5, "IPRLMW" }, { 1, 2, 10, "PMLRWI" }, { 1, 3, 11, "PRLMWI" }, { 1, 4, 14, "IPW" },
    };
    /* the values each line shows */
    static const struct { u8 page, line, first, last; float spread; } values[] = {
        { 0, 0, 33, 34, 1 }, { 0, 1, 59, 60, 1 }, { 0, 2, 31, 32, 1 }, { 0, 3, 51, 58, 1 }, { 0, 4, 26, 28, 1.8f },
        { 0, 4, 30, 30, 1.8f }, { 0, 5, 64, 64, 1 }, { 0, 5, 67, 68, 1 },
        { 1, 0, 35, 38, 1 }, { 1, 1, 40, 42, 1 }, { 1, 2, 44, 45, 1 }, { 1, 3, 13, 13, 1 }, { 1, 3, 21, 21, 1 },
    };
    for (int i = 0; i < (int)(sizeof lines / sizeof *lines); i++)
        line_fit(models, lines[i].no, lines[i].parts,
                 lines[i].page ? TRAINING_DUMMY_Y(lines[i].line) : TRAINING_OPTION_Y(lines[i].line), !lines[i].parts[3]);
    for (int i = 0; i < (int)(sizeof values / sizeof *values); i++)
        for (int no = values[i].first; no <= values[i].last; no++)
            model_fit(models, no, TRAINING_VALUE_X,
                      values[i].page ? TRAINING_DUMMY_Y(values[i].line) : TRAINING_OPTION_Y(values[i].line), values[i].spread);
    model_fit(models, 25, TRAINING_MID, TRAINING_OPTION_Y(7), 1);   /* EXIT's capsules */
    model_fit(models, 12, TRAINING_MID, TRAINING_DUMMY_Y(5), 1);
}

/* a quad in the manner of a group of one strip of four: top and bottom at the right end, then at the left, the way round
   that faces the screen (at: x, y, u, v) */
static void quad(const int *model, int n, int tex, const float at[4][4], u32 left, u32 right) {
    u32 *g = group_move(model, n, 0, 0), *q = g + 22;
    float x = 0, y = 0, r = 0;
    if (tex >= 0) g[3] = (g[3] & ~0x1fffffu) | (u32)tex;
    for (int i = 0; i < 4; i++, q += 8) {
        put_x(q, at[i][0]);
        put(q + 1, at[i][1]);
        q[4] = q[5] = i < 2 ? right : left;
        put(q + 6, at[i][2]);
        put(q + 7, at[i][3]);
        x += at[i][0] / 4;
        y += at[i][1] / 4;
    }
    for (int i = 0; i < 4; i++) r += (at[i][0] > x ? at[i][0] - x : x - at[i][0]) + (at[i][1] > y ? at[i][1] - y : y - at[i][1]);
    put(g + 4, x);
    put(g + 5, y);
    put(g + 7, r / 4 + 1.0f);
}

#define WORD_GROUP 1    /* of the first page's: CONTINUE, a strip of four */
static void word_quad(const int *like, int n, float cx, float cy, float most, float ax, float ay, float size, u32 left, u32 right) {
    /* (ax, ay): the line's way, one unit long */
    float w = (float)widths[n], half = w * UNIT * size / 2, h = LINE_H * UNIT * size / 2;
    float v0 = (float)(n % LINES * LINE_H) / TEX_N, v1 = v0 + (float)LINE_H / TEX_N, u1 = w / TEX_N;
    if (half > most) half = most;
    const float at[4][4] = {
        { cx + ax * half - ay * h, cy + ay * half + ax * h, u1, v1 }, { cx + ax * half + ay * h, cy + ay * half - ax * h, u1, v0 },
        { cx - ax * half - ay * h, cy - ay * half + ax * h, 0, v1 }, { cx - ax * half + ay * h, cy - ay * half - ax * h, 0, v0 },
    };
    quad(like, WORD_GROUP, TRAINING_TEX + 10 + n / LINES, at, left, right);
}

/* the sheet's triangle on its side: way 1 points to the right, 0 to the left */
static void arrow(const int *like, float cx, float cy, int way) {
    const float u0 = 2.0f / TEX_N, u1 = 21.0f / TEX_N, v0 = 16.5f / TEX_N, v1 = 38.5f / TEX_N, r = 0.42f;
    const float tip = way ? v1 : v0, tail = way ? v0 : v1;
    const float at[4][4] = { { cx + r, cy + r, u1, tip }, { cx + r, cy - r, u0, tip }, { cx - r, cy + r, u1, tail }, { cx - r, cy - r, u0, tail } };
    quad(like, 13, -1, at, 0xffffff60u, 0xffffff60u);
}

static void list_exit(const int *sub) {
    group_fit(sub, 13, TRAINING_MID, TRAINING_LIST_Y(3), 0);
    group_fit(sub, 5, TRAINING_MID, TRAINING_LIST_Y(3), TRAINING_EXIT_W);
    group_fit(sub, 6, TRAINING_MID, TRAINING_LIST_Y(3), TRAINING_EXIT_W);
}

int **host_training_make(int **models, int count, const void *pixels, int names, const char *(*name)(int),
                         void (*textures)(int no, int w, int h, void *pixels)) {
    /* each of the first page's words on the disc: its group, by the line it goes to */
    static const u8 word[4] = { 1, 0, 3, 2 };
    const u16 *const tex[2] = { (const u16 *)((const char *)pixels + 0x24000), (const u16 *)((const char *)pixels + 0x44000) };
    if (count != TRAINING_MODELS) return NULL;
    if (names > WORDS - 3) names = WORDS - 3;
    memcpy(table, models, (size_t)count * sizeof *table);
    memset(sheet, 0, sizeof sheet);
    for (int n = 0; n < names + 3; n++) {
        widths[n] = word_set(n, n == 0 ? "STAGE CHANGE" : n == 1 ? "STAGE" : n == 2 ? "TRAINING TOOLS" : name(n - 3), tex);
        if (n % LINES == LINES - 1 || n == names + 2) textures(TRAINING_TEX + 10 + n / LINES, TEX_N, TEX_N, sheet);
    }
    made_end = made;

    const int *first = models[3], *sub = models[20];
    table[TRAINING_PAGE] = model_begin(first);
    group_move(first, 14, 0, 0);
    group_move(first, 15, 0, 0);
    for (int n = 0; n < 6; n++) {
        float x = TRAINING_GRID_X(n), y = TRAINING_GRID_Y(n);
        if (n < 4) group_fit(first, word[n], x, y, 0);
        group_fit(first, 8, x, y, TRAINING_GRID_W);
        group_fit(first, 9, x, y, TRAINING_GRID_W);
    }
    word_quad(first, 0, TRAINING_UX(TRAINING_GRID_X(4), 12.9f), TRAINING_UY(TRAINING_GRID_Y(4), 12.9f), 20, 1, 0, 1, 0xffffb0f0u, 0xffff30c0u);
    word_quad(first, 2, TRAINING_UX(TRAINING_GRID_X(5), 12.9f), TRAINING_UY(TRAINING_GRID_Y(5), 12.9f), 20, 1, 0, 1, 0xffb8ffffu, 0xff30c0ffu);
    group_fit(first, 16, TRAINING_MID, TRAINING_GRID_Y(6), 0);
    group_fit(first, 4, TRAINING_MID, TRAINING_GRID_Y(6), TRAINING_EXIT_W);
    group_fit(first, 5, TRAINING_MID, TRAINING_GRID_Y(6), TRAINING_EXIT_W);
    model_end();

    /* DUMMY SELECT: three buttons of one width, and EXIT */
    table[20] = model_begin(sub);
    group_move(sub, 0, 0, 0);
    group_move(sub, 1, 0, 0);
    for (int n = 0; n < 3; n++) {
        group_fit(sub, 4 - n, TRAINING_MID, TRAINING_LIST_Y(n), 0);
        group_fit(sub, 11, TRAINING_MID, TRAINING_LIST_Y(n), TRAINING_LIST_W);
        group_fit(sub, 12, TRAINING_MID, TRAINING_LIST_Y(n), TRAINING_LIST_W);
    }
    list_exit(sub);
    model_end();
    settings_make(models);

    /* the stage's page: DUMMY SELECT's sign, with STAGE, one of its long buttons in the middle and its EXIT */
    table[TRAINING_STAGE_PAGE] = model_begin(sub);
    group_move(sub, 0, 0, 0);
    group_fit(sub, 11, TRAINING_MID, TRAINING_LIST_Y(1), TRAINING_LIST_W);
    group_fit(sub, 12, TRAINING_MID, TRAINING_LIST_Y(1), TRAINING_LIST_W);
    list_exit(sub);
    {
        /* DUMMY's own slant and size */
        const u32 *q = group_at(sub, 1) + 22;
        float x[4], y[4], cx = 0, cy = 0, dx, dy, len = 1;
        for (int i = 0; i < 4; i++) x[i] = get(q + 8 * i), y[i] = get(q + 8 * i + 1), cx += x[i] / 4, cy += y[i] / 4;
        dx = x[0] - x[2], dy = y[0] - y[2];
        for (int i = 0; i < 20; i++) len = (len + (dx * dx + dy * dy) / len) / 2;
        if (dx < 0) dx = -dx, dy = -dy;
        u32 c = q[4];
        word_quad(first, 1, cx, cy, 20, dx / len, dy / len, 0.93f, c, c);
    }
    arrow(sub, TRAINING_UX(TRAINING_MID - 180, 12.9f), TRAINING_UY(TRAINING_LIST_Y(1), 12.9f), 0);
    arrow(sub, TRAINING_UX(TRAINING_MID + 180, 12.9f), TRAINING_UY(TRAINING_LIST_Y(1), 12.9f), 1);
    model_end();

    for (int n = 0; n < names; n++) {
        table[TRAINING_NAMES + n] = model_begin(first);
        word_quad(first, n + 3, 0, TRAINING_UY(TRAINING_LIST_Y(1), 12.9f), 5.4f, 1, 0, 1, 0xffffffdfu, 0xffffb020u);
        model_end();
    }
    return table;
}
