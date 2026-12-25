/* Builds an MvC2 player data image for a fighter of Capcom vs. SNK 2 (see fighter_pack.h). The picture file's cells and
   sprites are the game's own format already; what changes is how they are flipped, the palette's format, and the
   animations and boxes, which are rewritten frame by frame from rules below. */
#include "fighter_pack.h"
#include "fighter_cpu.h"
#include "kyosuke_moves.h"
#include "vega_moves.h"
#include "yun_moves.h"
#include "maki_cpu.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* what the engine reads of an image's header: fourteen part offsets, then a marker we set in the bytes it leaves unused */
enum {
    P_CELLS, P_SPRITES, P_COLOURS, P_CATCH, P_EFPOS, P_ANIM, P_FRAMEBOX, P_BOXES, P_ATTACK, P_CPU0, P_CPU1, P_CPU2, P_CPU3, P_CPU4,
    HEAD_SIZE = 0x40,
    MARK_OFS = 0x38,
    CHAR_OFS = 0x100,               /* where the animation groups' table lies in the animation part */
    GROUPS = 27,
    FRAME_SIZE = 20,
    ATT_ROWS = 128,                 /* the engine's attack numbers: atck_no & 0x7f */
    ATT_SIZE = 0x1c,
    ATT_NORMALS = 18,               /* rows 0 to 0x11: the common normals, three strengths of six kinds */
    PUSH_FIRST = 252,               /* PUSH_BOX + stance in pl_data.h */
    BOX_COUNT = 1024,               /* what the converter may build (the engine takes 8191) */
    BOX_BYTES = BOX_COUNT * 8,
    ROW_SIZE = 16,
    AN_CAP = 0x30000,
    ROW_CAP = 3000,
    MEMO_CAP = 3000,
    FLASH_SETS = 8,
    COLOUR_HW = FIGHTER_COLOURS * 128 + FLASH_SETS * FIGHTER_LINES * 16 + 128
};

#define MARK_TAG 0x564f594bu    /* "KYOV" */
#define MARK_VEGA 0x41474556u   /* "VEGA", four poses and two attack banks */
#define MARK_YUN 0x324e5559u    /* "YUN2", one bank shared by Yun and Yang */
#define MARK_MAKI 0x494b414du    /* "MAKI", one bank and light parts in cg_flag1 */
#define MARK_VERSION 2u

/* a source animation's source: the four groups of the animation file */
enum { SRC_N, SRC_D, SRC_O, SRC_A, SRC_S, SRC_E };   /* S: the shot table, E: the effect table */

enum { M_NATIVE, M_RAW };   /* M_RAW: every frame of the source's entry k goes to entry k, as it is (fighter_pack.h) */

enum {
    F_ATTACK = 1,       /* an attack: its frames carry the attack phase, and a throw can't start from it */
    F_SQUAT = 2,        /* takes a squat frame (the take-off) before it, whose code makes the jump wait for it */
    F_T1 = 4,           /* the first frame's code is 1: the move waits for it to pass */
    F_NOSPR = 8,        /* nothing is drawn */
    F_POSE = 16,        /* only its first picture, held */
    F_STUN = 32,        /* the engine ends hit stun when this animation ends */
    F_EVENTS = 128,     /* keep the grab and release events of a throw */
    F_RECOVERY = 64     /* end on the source's held pose so the engine can return to stand */
};

typedef struct {
    uint8_t grp, no;    /* the entry; no 0xff for every entry the group has */
    uint8_t mode;
    uint8_t src;        /* SRC_x */
    uint16_t sno;
    uint8_t flags;
} Rule;

#define N(n) SRC_N, n
#define D(n) SRC_D, n
#define O(n) SRC_O, n
#define A(n) SRC_A, n

/* Common action numbers follow pl_def.h. Exact rules come first; the last of a group is its default. */
static const Rule rules[] = {
    /* 0 stand */
    {0, 0, M_NATIVE, N(0), 0}, {0, 1, M_NATIVE, N(0), 0}, {0, 2, M_NATIVE, N(2), 0}, {0, 3, M_NATIVE, N(3), 0},
    {0, 4, M_NATIVE, N(0), 0}, {0, 5, M_NATIVE, N(0), 0}, {0, 6, M_NATIVE, N(2), 0}, {0, 7, M_NATIVE, N(3), 0},
    {0, 0xff, M_NATIVE, N(0), 0},
    /* 1 jump: the squat frame, then the air frames, which run on into the falling loop */
    {1, 0, M_NATIVE, N(18), F_SQUAT}, {1, 1, M_NATIVE, N(19), F_SQUAT}, {1, 2, M_NATIVE, N(20), F_SQUAT},
    {1, 3, M_NATIVE, N(17), F_RECOVERY}, {1, 4, M_NATIVE, N(17), F_RECOVERY}, {1, 5, M_NATIVE, N(17), F_RECOVERY},
    {1, 6, M_NATIVE, N(18), F_SQUAT}, {1, 7, M_NATIVE, N(19), F_SQUAT}, {1, 8, M_NATIVE, N(20), F_SQUAT},
    {1, 0xff, M_NATIVE, N(51), 0},
    /* 2 dash */
    {2, 0, M_NATIVE, N(32), F_T1}, {2, 1, M_NATIVE, N(33), 0}, {2, 2, M_NATIVE, N(34), 0}, {2, 3, M_NATIVE, N(35), 0},
    {2, 0xff, M_NATIVE, N(0), 0},
    /* 3 crouch: down, held, up; 4 turn; 5 guard; 6 air guard */
    {3, 0, M_NATIVE, N(7), 0}, {3, 1, M_NATIVE, N(1), 0}, {3, 0xff, M_NATIVE, N(4), 0},
    {4, 0, M_NATIVE, N(10), 0}, {4, 0xff, M_NATIVE, N(13), 0},
    {5, 0, M_NATIVE, N(21), 0}, {5, 1, M_NATIVE, N(22), 0}, {5, 2, M_NATIVE, N(23), F_RECOVERY}, {5, 3, M_NATIVE, N(22), 0},
    {5, 4, M_NATIVE, N(24), 0}, {5, 5, M_NATIVE, N(25), 0}, {5, 6, M_NATIVE, N(26), F_RECOVERY}, {5, 0xff, M_NATIVE, N(25), 0},
    {6, 0, M_NATIVE, N(27), 0}, {6, 1, M_NATIVE, N(28), 0}, {6, 0xff, M_NATIVE, N(28), 0},
    /* 7 to 12 the eighteen normals: far versions standing, uppercut A4 for crouching HP */
    {7, 0, M_NATIVE, A(1), F_ATTACK}, {7, 1, M_NATIVE, A(3), F_ATTACK}, {7, 0xff, M_NATIVE, A(5), F_ATTACK},
    {8, 0, M_NATIVE, A(7), F_ATTACK}, {8, 1, M_NATIVE, A(9), F_ATTACK}, {8, 0xff, M_NATIVE, A(11), F_ATTACK},
    {9, 0, M_NATIVE, A(12), F_ATTACK}, {9, 1, M_NATIVE, A(13), F_ATTACK}, {9, 0xff, M_NATIVE, A(4), F_ATTACK},
    {10, 0, M_NATIVE, A(15), F_ATTACK}, {10, 1, M_NATIVE, A(16), F_ATTACK}, {10, 0xff, M_NATIVE, A(17), F_ATTACK},
    {11, 0, M_NATIVE, A(18), F_ATTACK}, {11, 1, M_NATIVE, A(19), F_ATTACK}, {11, 2, M_NATIVE, A(20), F_ATTACK},
    {11, 3, M_NATIVE, A(18), F_ATTACK}, {11, 4, M_NATIVE, A(19), F_ATTACK}, {11, 0xff, M_NATIVE, A(20), F_ATTACK},
    {12, 0, M_NATIVE, A(21), F_ATTACK}, {12, 1, M_NATIVE, A(22), F_ATTACK}, {12, 2, M_NATIVE, A(23), F_ATTACK},
    {12, 3, M_NATIVE, A(21), F_ATTACK}, {12, 4, M_NATIVE, A(22), F_ATTACK}, {12, 0xff, M_NATIVE, A(23), F_ATTACK},
    /* 13 damage */
    {13, 0, M_NATIVE, D(1), F_STUN}, {13, 1, M_NATIVE, D(2), F_STUN}, {13, 2, M_NATIVE, D(3), F_STUN}, {13, 3, M_NATIVE, D(4), F_STUN},
    {13, 4, M_NATIVE, D(5), F_STUN}, {13, 5, M_NATIVE, D(6), F_STUN}, {13, 6, M_NATIVE, D(7), F_STUN}, {13, 7, M_NATIVE, D(8), F_STUN},
    {13, 8, M_NATIVE, D(9), F_STUN}, {13, 9, M_NATIVE, D(46), 0}, {13, 10, M_NATIVE, D(4), 0}, {13, 11, M_NATIVE, D(5), 0},
    {13, 12, M_NATIVE, D(6), 0},
    /* knocked away, by the way he flies: a pose for each, then each one's turn over to head first */
    {13, 16, M_NATIVE, D(36), F_POSE}, {13, 17, M_NATIVE, D(37), F_POSE}, {13, 18, M_NATIVE, D(39), F_POSE},
    {13, 19, M_NATIVE, D(41), F_POSE}, {13, 20, M_NATIVE, D(42), F_POSE}, {13, 21, M_NATIVE, D(36), 0},
    {13, 22, M_NATIVE, D(37), 0}, {13, 23, M_NATIVE, D(39), 0}, {13, 24, M_NATIVE, D(41), 0}, {13, 25, M_NATIVE, D(42), 0},
    /* the bounce, the recovery in the air, spinning upright and head first, lying, the roll away */
    {13, 26, M_NATIVE, D(46), 0}, {13, 27, M_NATIVE, D(24), 0}, {13, 28, M_NATIVE, D(36), F_POSE}, {13, 29, M_NATIVE, D(42), 0},
    {13, 30, M_NATIVE, D(24), 0}, {13, 31, M_NATIVE, D(27), 0}, {13, 32, M_NATIVE, D(24), 0}, {13, 33, M_NATIVE, N(62), 0},
    {13, 0xff, M_NATIVE, D(19), 0},
    {14, 0xff, M_NATIVE, D(26), 0},
    /* 15 ordinary throws. Retain the release events from the source. */
    {15, 0, M_NATIVE, O(1), F_EVENTS}, {15, 1, M_NATIVE, O(2), F_EVENTS}, {15, 0xff, M_NATIVE, A(21), F_EVENTS},
    /* 16 held by a thrower: one pose each, in the order of the hits */
    {16, 0, M_NATIVE, D(1), F_POSE}, {16, 1, M_NATIVE, D(2), F_POSE}, {16, 2, M_NATIVE, D(3), F_POSE},
    {16, 3, M_NATIVE, D(4), F_POSE}, {16, 4, M_NATIVE, D(5), F_POSE}, {16, 5, M_NATIVE, D(6), F_POSE},
    {16, 6, M_NATIVE, D(7), F_POSE}, {16, 7, M_NATIVE, D(8), F_POSE}, {16, 8, M_NATIVE, D(9), F_POSE},
    {16, 9, M_NATIVE, D(4), F_POSE}, {16, 10, M_NATIVE, D(5), F_POSE}, {16, 11, M_NATIVE, D(6), F_POSE},
    {16, 12, M_NATIVE, D(20), F_POSE}, {16, 13, M_NATIVE, D(36), F_POSE}, {16, 14, M_NATIVE, D(37), F_POSE},
    {16, 15, M_NATIVE, D(39), F_POSE}, {16, 16, M_NATIVE, D(41), F_POSE}, {16, 17, M_NATIVE, D(42), F_POSE},
    {16, 18, M_NATIVE, D(36), F_POSE}, {16, 19, M_NATIVE, D(42), F_POSE}, {16, 20, M_NATIVE, D(27), F_POSE},
    {16, 0xff, M_NATIVE, D(19), F_POSE},
    /* 17 getting up, on the spot and rolling; 18 the entrance; 19 the win */
    {17, 0, M_NATIVE, D(25), F_RECOVERY}, {17, 0xff, M_NATIVE, N(62), F_RECOVERY},
    {18, 0xff, M_NATIVE, N(36), 0},  /* his entrance holds for the voice and branches to his idle */
    {19, 0xff, M_NATIVE, N(44), 0},
    /* 20 extra: the taunt, the kick a partner comes in with and its landing */
    {20, 6, M_NATIVE, O(0), 0}, {20, 8, M_NATIVE, A(22), F_ATTACK}, {20, 9, M_NATIVE, N(17), F_RECOVERY},
    {20, 0xff, M_NATIVE, N(0), 0},
    {21, 0xff, M_RAW, SRC_O, 0, 0},     /* the fighter's own animations */
    {22, 0xff, M_RAW, SRC_E, 0, 0},     /* his effects */
    {23, 0xff, M_RAW, SRC_S, 0, 0},     /* his shots */
    /* 24 team changes: tag out, leap away, and the gesture after an assist */
    {24, 0, M_NATIVE, N(44), 0}, {24, 2, M_NATIVE, N(51), 0}, {24, 4, M_NATIVE, O(0), 0},
    {24, 0xff, M_NATIVE, N(0), 0},
    {25, 0xff, M_NATIVE, N(0), 0},
};
#undef N
#undef D
#undef O
#undef A
#define RULE_COUNT ( sizeof(rules) / sizeof(rules[0]) )

typedef struct {
    int8_t timer;
    uint8_t flag, type;
    int8_t prm;
    int16_t no, se;
    uint8_t hit, atck, grip;
    uint32_t frame;
} CvFrame;

typedef struct {
    uint32_t kind, a, b, c, d;
    uint32_t start;
} Memo;

enum { SOURCE_KYOSUKE = 0x25, SOURCE_VEGA = 8, SOURCE_YUN = 0x2c, SOURCE_MAKI = 0x24 };
enum { VG_POSES = 600, VG_HIT_ROWS = 147 };
/* The near launcher's pictures and boxes move this far forward (source units), and its rising
   stroke reaches down to this height. PL08 row 98 is the last stroke of Bloody High Claw. */
enum { VG_STRIKE_SHIFT = 25, VG_SWEEP_FLOOR = 40, VG_STRIKE_ROW = 98 };
typedef struct {
    int count, pose[VG_POSES][4];   /* body, claw, mask and a forward shift */
    uint32_t hit_data, hit_box[4];
    int hit_box_n[4];
    uint8_t att[ATT_ROWS][ATT_SIZE];
} VegaParts;

typedef struct {
    const FighterSrc* s;
    int source;
    VegaParts* vega;
    char* err;
    size_t err_n;
    uint32_t cell_off, spr_off, col_off;
    int ncell, nspr;
    uint8_t (*chead)[4];
    uint8_t* an;
    size_t an_n;
    uint8_t* rows;                      /* the new frame box rows */
    int nrow;
    int16_t box[BOX_COUNT][4];
    int nbox;
    uint8_t reserved[BOX_COUNT];
    uint32_t hit_fb, hit_box[4], hit_data;
    int hit_fb_n, hit_box_n[4];
    uint8_t att[ATT_ROWS][ATT_SIZE];    /* HIT_DATA, built from scratch */
    uint8_t att_mine[ATT_ROWS];
    int dmg_pct;                        /* the damage scale of the animation being converted (a hyper is tuned to the engine's hypers) */
    int all_early;                      /* every hit of the animation being converted leaves the opponent where he is (the pillar's blows) */
    int contact_policy;                 /* also part of the conversion cache key */
    int norm_src[18];                   /* the source row each of the eighteen normals' attack rows is built from */
    uint32_t partner_data;              /* PL2C second attack table */
    uint32_t set_tbl;                   /* the hit file's box sets (a shot's own frame boxes, body boxes and attacks) */
    Memo* memo;
    int nmemo;
    int nframes, nchunks;
    int fail;
} Ctx;

static uint32_t r32(const uint8_t* p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint16_t r16(const uint8_t* p) { return (uint16_t)(p[0] | p[1] << 8); }
static void w32(uint8_t* p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
static void w16(uint8_t* p, unsigned v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }

static int fail(Ctx* c, const char* fmt, ...) {
    va_list ap;
    if (c->err && c->err_n && !c->fail) {
        va_start(ap, fmt);
        vsnprintf(c->err, c->err_n, fmt, ap);
        va_end(ap);
    }
    c->fail = 1;
    return -1;
}

static int span_ok(size_t size, size_t off, size_t len) { return off <= size && len <= size - off; }

/* ---------- the picture file ---------- */

static int conv_cells(Ctx* c, uint8_t* dst, size_t room, size_t* used) {
    const uint8_t* pak = c->s->pak;
    size_t len = c->spr_off - c->cell_off, i;
    uint32_t first;
    if (len > room) {
        return fail(c, "the cells do not fit");
    }
    if (len < 8) {
        return fail(c, "the cell table is short");
    }
    first = r32(pak + c->cell_off);
    if (first < 4 || first % 4 || first > len) {
        return fail(c, "the cell table's first offset is %u", first);
    }
    c->ncell = (int)(first / 4);
    c->chead = calloc((size_t)c->ncell, 4);
    if (!c->chead) {
        return fail(c, "out of memory");
    }
    memcpy(dst, pak + c->cell_off, len);
    for (i = 0; i < (size_t)c->ncell; i++) {
        uint32_t o = r32(pak + c->cell_off + i * 4);
        uint8_t* h;
        if (o < first || !span_ok(len, o, 4)) {
            return fail(c, "cell %zu lies outside the cells", i);
        }
        h = dst + o;
        if (!h[2] || !h[3] || h[2] > 16 || h[3] > 16) {
            return fail(c, "cell %zu has a size %ux%u", i, h[2], h[3]);
        }
        if (h[0] > h[2]) {
            h[0] = h[2];
        }
        c->chead[i][0] = h[0];
        c->chead[i][1] = h[1] > h[3] ? h[3] : h[1];
        c->chead[i][2] = h[2];
        c->chead[i][3] = h[3];
        h[1] = h[3];    /* the full height is the used one: the flip below then anchors the top where it was */
    }
    *used = len;
    return 0;
}

static int conv_sprites(Ctx* c, uint8_t* dst, size_t room, size_t* used) {
    const uint8_t* pak = c->s->pak;
    size_t len = c->col_off - c->spr_off, i;
    uint32_t first;
    if (len > room) {
        return fail(c, "the sprites do not fit");
    }
    if (len < 8) {
        return fail(c, "the sprite table is short");
    }
    first = r32(pak + c->spr_off);
    if (first < 4 || first % 4 || first > len) {
        return fail(c, "the sprite table's first offset is %u", first);
    }
    c->nspr = (int)(first / 4);
    memcpy(dst, pak + c->spr_off, len);
    for (i = 0; i < (size_t)c->nspr; i++) {
        uint32_t o = r32(pak + c->spr_off + i * 4);
        unsigned n, k;
        long prev = 0;
        if (o < first || !span_ok(len, o, 2)) {
            return fail(c, "sprite %zu lies outside the sprites", i);
        }
        n = r16(dst + o);
        if (!span_ok(len, o + 2, (size_t)n * 8)) {
            return fail(c, "sprite %zu runs past the sprites", i);
        }
        for (k = 0; k < n; k++) {
            uint8_t* p = dst + o + 2 + (size_t)k * 8;
            unsigned cell = r16(p + 6), attr = r16(p + 4);
            long shift = 0, y;
            if (cell >= (unsigned)c->ncell) {
                return fail(c, "sprite %zu names cell %u", i, cell);
            }
            if (attr & 0x4000) {
                shift = -(long)(c->chead[cell][3] - c->chead[cell][1]) * 8;
            }
            y = (int16_t)r16(p + 2) + prev - shift;
            if (y < -32768 || y > 32767) {
                return fail(c, "sprite %zu's cell %u is too far off", i, k);
            }
            w16(p + 2, (unsigned)y & 0xffff);
            w16(p + 4, attr ^ 0x4000);
            prev = shift;
        }
    }
    *used = len;
    return 0;
}

#include "vega_layers.inc"

static unsigned c4(unsigned v5) { return (v5 * 15 + 15) / 31; }

static int conv_colours(Ctx* c, uint8_t* dst, size_t room, size_t* used) {
    const uint8_t* pak = c->s->pak + c->col_off;
    int k, l, i, s;
    static const unsigned tint[FLASH_SETS][3] = {
        {15, 15, 4}, {15, 15, 8}, {2, 2, 15}, {5, 9, 15}, {14, 5, 15}, {12, 8, 15}, {15, 5, 10}, {15, 10, 11}
    };
    if (c->s->pak_size - c->col_off < (size_t)8 * FIGHTER_LINES * 16 * 2) {
        return fail(c, "the colours are short");
    }
    if (room < (size_t)COLOUR_HW * 2) {
        return fail(c, "the colours do not fit");
    }
    memset(dst, 0, (size_t)COLOUR_HW * 2);
    for (k = 0; k < FIGHTER_COLOURS; k++) {
        for (l = 0; l < FIGHTER_LINES; l++) {
            for (i = 0; i < 16; i++) {
                unsigned v = r16(pak + ((size_t)(k * FIGHTER_LINES + l) * 16 + (size_t)i) * 2), out = 0;
                if (i) {
                    out = 0xf000 | c4(v >> 10 & 31) << 8 | c4(v >> 5 & 31) << 4 | c4(v & 31);
                }
                w16(dst + ((size_t)k * 128 + (size_t)l * 16 + (size_t)i) * 2, out);
            }
        }
    }
    /* the flash sets: the first colour's lines tinted, brighter where the colour is */
    for (s = 0; s < FLASH_SETS; s++) {
        for (l = 0; l < FIGHTER_LINES; l++) {
            for (i = 1; i < 16; i++) {
                unsigned v = r16(dst + ((size_t)l * 16 + (size_t)i) * 2);
                unsigned lum = ((v >> 8 & 15) * 30 + (v >> 4 & 15) * 59 + (v & 15) * 11) / 100;
                unsigned f = 40 + 60 * lum / 15, ch[3], m;
                for (m = 0; m < 3; m++) {
                    ch[m] = (tint[s][m] * f + 50) / 100;
                    if (ch[m] > 15) {
                        ch[m] = 15;
                    }
                }
                w16(dst + ((size_t)0x300 + ((size_t)s * FIGHTER_LINES + (size_t)l) * 16 + (size_t)i) * 2,
                    0xf000 | ch[0] << 8 | ch[1] << 4 | ch[2]);
            }
        }
    }
    for (i = 0; i < 128; i++) {
        w16(dst + ((size_t)0x300 + (size_t)FLASH_SETS * FIGHTER_LINES * 16 + (size_t)i) * 2, 0xf000);
    }
    *used = (size_t)COLOUR_HW * 2;
    return 0;
}

/* ---------- boxes ---------- */

static int box_alloc(Ctx* c, int x, int w, int y, int h) {
    int i;
    if (w <= 0 || h <= 0 || x < -32768 || x > 32767 || y < -32768 || y > 32767 || w > 32767 || h > 32767) {
        return 0;
    }
    for (i = 1; i < c->nbox; i++) {
        if (!c->reserved[i] && c->box[i][0] == x && c->box[i][1] == w && c->box[i][2] == y && c->box[i][3] == h) {
            return i;
        }
    }
    for (i = c->nbox > 1 ? c->nbox : 1; i < BOX_COUNT && c->reserved[i]; i++) {
    }
    if (i >= BOX_COUNT) {
        fail(c, "more than %d different boxes", BOX_COUNT);
        return 0;
    }
    c->box[i][0] = (int16_t)x;
    c->box[i][1] = (int16_t)w;
    c->box[i][2] = (int16_t)y;
    c->box[i][3] = (int16_t)h;
    c->nbox = i + 1;
    return i;
}

/* A box of the hit file: table 0 to 2 are head, body and foot, 3 the push boxes. Row 0 is none. */
static int cv_box_at(Ctx* c, uint32_t base, int rows, unsigned row) {
    const uint8_t* p;
    int x, y, lx, ly;
    if (!row || row >= (unsigned)rows) {
        return 0;
    }
    p = c->s->hit + base + (size_t)row * 8;
    x = (int16_t)r16(p);
    y = (int16_t)r16(p + 2);
    lx = (int16_t)r16(p + 4);
    ly = (int16_t)r16(p + 6);
    return box_alloc(c, x, lx, -y, ly);
}

static int cv_box(Ctx* c, int table, unsigned row) { return cv_box_at(c, c->hit_box[table], c->hit_box_n[table], row); }

/* the attack boxes of a table of attack rows: the main table, or the one a shot's box set names */
static int cv_attack_box_at(Ctx* c, uint32_t base, unsigned row) {
    const uint8_t* p;
    if (!row || !span_ok(c->s->hit_size, base + (size_t)row * 32, 32)) {
        return 0;
    }
    p = c->s->hit + base + (size_t)row * 32;
    return box_alloc(c, (int16_t)r16(p), (int16_t)r16(p + 4), -(int16_t)r16(p + 2), (int16_t)r16(p + 6));
}

static int cv_attack_box(Ctx* c, unsigned row) { return cv_attack_box_at(c, c->hit_data, row); }

static int row_get(Ctx* c, const int16_t v[8]) {
    int i;
    uint8_t key[ROW_SIZE];
    for (i = 0; i < 8; i++) {
        w16(key + i * 2, (unsigned)v[i] & 0xffff);
    }
    for (i = 0; i < c->nrow; i++) {
        if (!memcmp(c->rows + (size_t)i * ROW_SIZE, key, ROW_SIZE)) {
            return i;
        }
    }
    if (c->nrow >= ROW_CAP) {
        fail(c, "too many frame box rows");
        return 0;
    }
    memcpy(c->rows + (size_t)c->nrow * ROW_SIZE, key, ROW_SIZE);
    return c->nrow++;
}

/* Standard positions are indexed by stance. The source push boxes are already
   half-extents. The dedicated throw boxes use the same units as box_ck. */
static void stance_boxes(Ctx* c) {
    static const int16_t fallback[4][4] = {
        {0, 22, 40, 40}, {0, 22, 26, 26}, {0, 22, 64, 30}, {0, 22, 6, 6}
    };
    for (int i = 0; i < 4; ++i) {
        int id = cv_box(c, 3, (unsigned)i + 1);
        c->reserved[PUSH_FIRST + i] = 1;
        int16_t* push = c->box[PUSH_FIRST + i];
        memcpy(push, id ? c->box[id] : fallback[i], sizeof fallback[i]);
        /* pl_push adds the height above the feet. box_ck subtracts it.
           Never negate a deduplicated hit box in place. */
        if (id) push[2] = (int16_t)-push[2];
    }
}

/* Shared source poses can have different startup, contact or voice rules. */
enum {
    TAKEOFF_SJ = 1, INCOMING_TAG, ASSIST_TAUNT, SOURCE_SCENE, TAG_GESTURE,
    CR_LK = 9, SJ_LP = 12, SJ_MP, SJ_HP, SJ_LK, SJ_MK, SJ_HK,
    VG_STRIKE, VG_SWEEP,    /* the near launcher's held and rising strokes (vega_launch) */
    KY_STAND_MK
};

typedef struct {
    int16_t reach, catch_box;
    int16_t hold;           /* tick at which to release hit stun, the incoming kick or its landing */
    uint8_t throw_no;
    uint8_t variant;
} FramePolicy;

static void maki_policy(int g, int k, FramePolicy* p);

static FramePolicy frame_policy(Ctx* c, int group, int entry, unsigned flags) {
    FramePolicy p = {0};
    if (flags & F_EVENTS) p.throw_no = (uint8_t)entry;
    if (group == 1 && (flags & F_SQUAT) && entry >= 6) p.variant = TAKEOFF_SJ;
    if (group == 9 && entry == 2) p.variant = KY_AT_LAUNCH;
    if (c->source == SOURCE_KYOSUKE && group == 8 && entry == 1) p.variant = KY_STAND_MK;
    if ((group == 11 || group == 12) && entry >= 3) p.variant = (uint8_t)((group == 11 ? SJ_LP : SJ_LK) + entry - 3);
    int air = (group == 1 && (entry < 3 || entry >= 6)) || group == 6 || group == 11 || group == 12;
    int crouch = group == 3 || (group == 5 && entry >= 4) || group == 9 || group == 10;
    int y = air ? -60 : crouch ? -30 : -48;
    if (group <= 12 || (c->source != SOURCE_KYOSUKE && group == 25)) p.catch_box = (int16_t)box_alloc(c, 0, 15, y, air ? 23 : 22);
    if (group == 0 || group == 2 || group == 3 || group == 4 || (group == 1 && air)) {
        int box = box_alloc(c, -27, 20, y, 20);
        p.reach = (int16_t)(0x8000 | box);
    }
    if (flags & F_STUN) p.hold = (int16_t)(11 + 4 * (entry % 3));
    if (group == 20 && entry == 8) {
        p.variant = INCOMING_TAG;
        p.hold = 26;  /* keep the downward kick out until landing */
    }
    if (group == 20 && entry == 9) p.hold = 40;   /* tag recovery, separate from jump landing */
    if (c->source != SOURCE_KYOSUKE && (group == 18 || group == 19)) p.variant = SOURCE_SCENE;
    if (group == 24 && entry == 4) p.variant = ASSIST_TAUNT;
    if (c->source == SOURCE_MAKI) maki_policy(group, entry, &p);
    return p;
}

static int cv_table(Ctx* c, int group, uint32_t* ents, int max) {
    const uint8_t* t = c->s->tbl;
    uint32_t grp = r32(t), tab;
    int n = 0;
    if (!span_ok(c->s->tbl_size, 16, 0) || c->s->tbl_size < 16) {
        return fail(c, "the animation file is short");
    }
    if (group >= SRC_S) {
        tab = r32(t + (size_t)(group - SRC_S + 2) * 4);     /* head words 2 (shots) and 3 (effects) */
    } else {
        if (!span_ok(c->s->tbl_size, grp, 16)) {
            return fail(c, "the animation file's group table is outside it");
        }
        tab = r32(t + grp + (size_t)group * 4);
    }
    /* PL2C's own table ends exactly where the shot table starts.
       There is no zero terminator between these two pointer arrays. */
    if (c->source == SOURCE_YUN && group == SRC_O &&
        (!span_ok(c->s->tbl_size, tab, YN_OWN_COUNT * 4) || tab + YN_OWN_COUNT * 4 != r32(t + 8)))
        return fail(c, "invalid PL2C move table");
    for (;;) {
        uint32_t e;
        if (c->source == SOURCE_YUN && group == SRC_O && n == YN_OWN_COUNT) break;
        if (!span_ok(c->s->tbl_size, tab + (size_t)n * 4, 4)) {
            return fail(c, "an animation table runs off the file");
        }
        e = r32(t + tab + (size_t)n * 4);
        if (!e) {
            break;
        }
        if (n >= max) {
            return fail(c, "an animation table is too long");
        }
        if (!span_ok(c->s->tbl_size, e, FRAME_SIZE)) {
            return fail(c, "an animation lies outside the file");
        }
        ents[n++] = e;
    }
    return n;
}

static void cv_frame(Ctx* c, uint32_t o, CvFrame* f) {
    const uint8_t* p = c->s->tbl + o;
    f->frame = o;
    f->timer = (int8_t)p[0];
    f->flag = p[1];
    f->type = p[3];
    f->prm = (int8_t)p[2];
    f->no = (int16_t)r16(p + 4);
    f->se = (int16_t)r16(p + 6);
    f->hit = p[8];
    f->atck = p[9];
    f->grip = p[16];
}

typedef struct {
    int kind, no;
} Src;

static uint32_t src_off(Ctx* c, Src s) {
    uint32_t ents[128];
    int n = cv_table(c, s.kind, ents, 128);
    if (n < 0 || s.no >= n) {
        fail(c, "animation %d of group %d is not there", s.no, s.kind);
        return 0;
    }
    return ents[s.no];
}

/* the first chunk of a source animation, as the frames up to the one that loops or ends */
#define SEQ_MAX 400
typedef struct {
    CvFrame f[SEQ_MAX];
    int n;
    uint32_t after;     /* the offset after the last frame */
} Seq;

static int seq_read(Ctx* c, uint32_t o, Seq* q) {
    q->n = 0;
    for (;;) {
        if (!span_ok(c->s->tbl_size, o, FRAME_SIZE)) {
            return fail(c, "an animation runs off the file");
        }
        if (q->n >= SEQ_MAX) {
            return fail(c, "an animation has no end");
        }
        cv_frame(c, o, &q->f[q->n]);
        o += FRAME_SIZE;
        if (q->f[q->n++].flag & 0xc0) {
            break;
        }
    }
    q->after = o;
    return 0;
}

static uint32_t* memo_find(Ctx* c, uint32_t kind, uint32_t a, uint32_t b, uint32_t cc, uint32_t d) {
    int i;
    for (i = 0; i < c->nmemo; i++) {
        Memo* m = &c->memo[i];
        if (m->kind == kind && m->a == a && m->b == b && m->c == cc && m->d == d) {
            return &m->start;
        }
    }
    return NULL;
}

static uint32_t* memo_add(Ctx* c, uint32_t kind, uint32_t a, uint32_t b, uint32_t cc, uint32_t d, uint32_t start) {
    Memo* m;
    if (c->nmemo >= MEMO_CAP) {
        fail(c, "too many animations");
        return NULL;
    }
    m = &c->memo[c->nmemo++];
    m->kind = kind;
    m->a = a;
    m->b = b;
    m->c = cc;
    m->d = d;
    m->start = start;
    return &m->start;
}

static int an_room(Ctx* c, size_t n) {
    if (c->an_n + n > AN_CAP) {
        return fail(c, "the animations do not fit");
    }
    return 0;
}

/* se is a CvS2 sound number, -1 for none: the frame carries it plus one in two bytes, p[12] low and p[14] high (pl_char.c) */
static void put_frame(uint8_t* p, int prm, int type, int ctr, int end, int spr, int prio, int shadow, int atck, int flag1, int zoom, int se,
                      int flag2, unsigned rival, unsigned box) {
    p[0] = (uint8_t)prm;
    p[1] = (uint8_t)type;
    p[2] = (uint8_t)ctr;
    p[3] = (uint8_t)end;
    w32(p + 4, (uint32_t)spr);
    p[8] = (uint8_t)prio;
    p[9] = (uint8_t)shadow;
    p[10] = (uint8_t)atck;
    p[11] = (uint8_t)flag1;
    p[12] = (uint8_t)(se + 1);
    p[13] = (uint8_t)zoom;
    p[14] = (uint8_t)((se + 1) >> 8);
    p[15] = (uint8_t)flag2;
    w16(p + 16, rival);
    w16(p + 18, box);
}

static int body_boxes(Ctx* c, unsigned hit, unsigned atck_row, int attack, FramePolicy t, int16_t* v, int bare) {
    const uint32_t* table = bare ? c->vega->hit_box : c->hit_box;
    const int* counts = bare ? c->vega->hit_box_n : c->hit_box_n;
    const uint8_t* fb;
    memset(v, 0, 8 * sizeof(int16_t));
    if (hit < (unsigned)c->hit_fb_n) {
        fb = c->s->hit + c->hit_fb + (size_t)hit * 8;
        v[2] = (int16_t)cv_box_at(c, table[0], counts[0], fb[0]);
        v[3] = (int16_t)cv_box_at(c, table[1], counts[1], fb[1]);
        v[4] = (int16_t)cv_box_at(c, table[2], counts[2], fb[2]);
    }
    if (attack && atck_row) {
        v[0] = (int16_t)cv_attack_box_at(c, bare ? c->vega->hit_data : c->hit_data, atck_row);
        if (v[0] && (t.variant == KY_AT_LAUNCH || t.variant >= SJ_LP)) {
            const int16_t* box = c->box[v[0]];
            int x = box[0], w = box[1], y = box[2], h = box[3];
            /* Cover the striking forearm or leg of the rising variant. */
            switch (t.variant) {
            case KY_AT_LAUNCH:
                /* Include the start of the swing, below waist height, on the first contact. */
                if (atck_row == (c->vega ? 109 : c->source == SOURCE_YUN ? 17 : 9)) { y += 14; h += 14; }
                /* Maki's tonfa starts higher: down to Kyosuke's reach, so it meets a crouching opponent. */
                if (c->source == SOURCE_MAKI && atck_row == 17) { y += 23; h += 23; }
                break;
            case SJ_LP: case SJ_MP:
                y += 16; h += 20;
                /* Let Vega catch a low launch with his rising forearm. */
                if (c->vega && t.variant == SJ_LP) { y += 5; h += 5; }
                break;
            case SJ_HP: case SJ_HK:
                w += 6; y -= 3; h += 13;
                if (c->source == SOURCE_YUN) { y += 6; h += 6; }
                break;
            case SJ_LK:
                w += 8; y += 2; h += 19;
                if (c->source == SOURCE_YUN) { x += 4; w += 5; y += 6; h += 6; }
                if (c->vega) { y += 6; h += 6; }
                if (c->source == SOURCE_MAKI) { y += 8; h += 8; }     /* her high kick, down to the hip */
                break;
            case SJ_MK: x -= 5; w += 7; y -= 16; h += 16; break;
            case VG_SWEEP:
                /* The claw rises from the chest: keep the top, reach down to the waist. */
                h = (h - y - VG_SWEEP_FLOOR) / 2;
                y = -(VG_SWEEP_FLOOR + h);
                x -= VG_STRIKE_SHIFT;
                break;
            case VG_STRIKE: x -= VG_STRIKE_SHIFT; break;
            case KY_STAND_MK:
                /* Cover the leg's upward swing as well as the final high kick. */
                y += 19; h += 19;
                break;
            }
            v[0] = (int16_t)box_alloc(c, x, w, y, h);
        } else if (v[0] && c->vega && (atck_row == 85 || atck_row == 88)) {
            /* Include the rising shin on Scarlet Mirage's two high kicks so
               the sequence stays connected against Servbot. */
            const int16_t* leg = c->box[v[0]];
            v[0] = (int16_t)box_alloc(c, leg[0], leg[1], leg[2] + 10, leg[3] + 10);
        } else if (v[0] && c->source == SOURCE_YUN && atck_row == 24 && !t.variant) {
            /* Jump HK's boot box sits high. Cover the shin on the same
               active frame so grounded rivals can meet the leg as Yun falls. */
            const int16_t* boot = c->box[v[0]];
            v[1] = (int16_t)box_alloc(c, boot[0] + 3, 14, boot[2] + 28, 10);
        }
    }
    if (!attack) {
        v[1] = t.reach;
    }
    v[6] = t.catch_box;
    return c->fail ? -1 : 0;
}

/* A negative second catch box encodes the unarmed frame row. Only positive
   values are eligible for the engine's second catch test.
   No writable tables are shared between matching fighters. */
static int body_row(Ctx* c, unsigned hit, unsigned atck_row, int attack, FramePolicy t, int16_t* v) {
    if (body_boxes(c, hit, atck_row, attack, t, v, 0)) return -1;
    if (c->vega) {
        int16_t alt[8];
        if (body_boxes(c, hit, atck_row, attack, t, alt, 1)) return -1;
        v[7] = (int16_t)(-1 - row_get(c, alt));
    }
    return c->fail ? -1 : 0;
}

/* act_change_assist_end allows 40 ticks before the leap. Scale the pose boundaries
   together so the longer accent survives and rounding never cuts off the return.
   A tag-out gesture is fitted the same way to the native cast's 26 ticks. */
static void fit_ticks(Seq* q, int ticks) {
    int total = 0, elapsed = 0, used = 0;
    for (int i = 0; i < q->n; ++i)
        if (q->f[i].timer > 0) total += q->f[i].timer;
    if (total <= ticks) return;
    for (int i = 0; i < q->n; ++i) {
        CvFrame* f = &q->f[i];
        if (f->timer <= 0) continue;
        elapsed += f->timer;
        int end = (elapsed * ticks + total / 2) / total;
        f->timer = (int8_t)(end > used ? end - used : 1);
        used += f->timer;
    }
}

static int maki_frame_ok(const Ctx* c, const CvFrame* f);
static int maki_mark(Ctx* c, const CvFrame* f);

/* One chunk of a rewritten animation: the frames up to one that loops or ends, then the word it goes on from. The
   chunk it goes on to is converted after it, once, whoever reaches it. */
static int conv_native(Ctx* c, uint32_t soff, unsigned flags, FramePolicy t, int pre_spr, uint32_t* start) {
    Seq* q;
    uint32_t* memo;
    int i, last_act = -1, any = 0, em = 0, first = 1, rc = 0, ticks = 0;
    size_t slot, nfr;
    uint32_t chunk_at, last_frame_at;
    unsigned key = flags | (unsigned)(pre_spr + 2) << 8 | (unsigned)t.throw_no << 24 | (unsigned)t.variant << 26;
    memo = memo_find(c, 0, soff, key, (uint32_t)(uint16_t)t.reach, (uint32_t)(uint16_t)t.catch_box | (uint32_t)(uint16_t)t.hold << 16);
    if (memo) {
        *start = *memo;
        return 0;
    }
    q = malloc(sizeof(*q));
    if (!q) {
        return fail(c, "out of memory");
    }
    if (seq_read(c, soff, q) < 0) {
        free(q);
        return -1;
    }
    if (t.variant == ASSIST_TAUNT) fit_ticks(q, 40);
    if (t.variant == TAG_GESTURE) fit_ticks(q, MK_TAG_TICKS);
    if (flags & F_POSE) {
        q->n = 1;
        q->f[0].timer = -1;
        q->f[0].flag = 0x40;
    }
    for (i = 0; i < q->n; i++) {
        if (q->f[i].atck) {
            last_act = i;
            any = 1;
        }
    }
    nfr = (size_t)q->n + (pre_spr >= -1 ? 1u : 0u);
    if (an_room(c, nfr * FRAME_SIZE + 4) < 0) {
        free(q);
        return -1;
    }
    chunk_at = (uint32_t)c->an_n;
    if (!memo_add(c, 0, soff, key, (uint32_t)(uint16_t)t.reach, (uint32_t)(uint16_t)t.catch_box | (uint32_t)(uint16_t)t.hold << 16, chunk_at)) {
        free(q);
        return -1;
    }
    c->nchunks++;
    if (pre_spr >= -1) {
        int16_t v[8];
        body_row(c, q->f[0].hit, 0, 0, t, v);
        put_frame(c->an + c->an_n, 0, 1, t.variant == TAKEOFF_SJ ? 4 : 2, 0, pre_spr, 0x80, 0, 0, 0, 0, -1, 0, 0, (unsigned)row_get(c, v));
        c->an_n += FRAME_SIZE;
        c->nframes++;
        first = 0;
    }
    /* the frames that count: a timer of 0 would only be skipped */
    for (i = 0; i < q->n; i++) {
        if (q->f[i].timer) {
            em++;
        }
    }
    if (!em) {
        if (q->n < 1) {
            free(q);
            return fail(c, "empty animation");
        }
        q->f[q->n - 1].timer = 1;
        em = 1;
    }
    {
        int done = 0;
        for (i = 0; i < q->n; i++) {
            const CvFrame* f = &q->f[i];
            int16_t v[8];
            int ctr, spr, atck = 0, type = 0, se = f->se;
            if (!f->timer) {
                continue;
            }
            done++;
            ctr = f->timer > 0 ? f->timer : 255;
            /* Keep every pose. Shorten the wind-up only for the super-jump variants. */
            if (t.variant >= SJ_LP && t.variant <= SJ_HK && i < last_act && !f->atck) {
                int cap = (t.variant == SJ_LP || (i && t.variant != SJ_MP && t.variant != SJ_MK)) ? 1 : 2;
                if (ctr > cap) ctr = cap;
            }
            /* The tag's kiai replaces A22's optional shout. Keep the swing. */
            if (t.variant == INCOMING_TAG && (se & 0xf000) == 0x1000) se &= 0xf0ff;
            /* CvS2 waits for code to release a -1 pose. Landing, guard release and
               get-up in this engine wait for the last picture to expire instead. */
            if ((flags & F_ATTACK) && t.hold && i == last_act && ticks + ctr < t.hold) {
                ctr = t.hold - ticks;
            } else if ((flags & F_RECOVERY) && t.hold) {
                /* Give the low landing pose two beats, then one per pose as he stands.
                   Bound each timer even if the source supplies more poses than ticks. */
                ctr = (done + 1) * t.hold / (em + 1) - ticks;
                if (ctr < 1) ctr = 1;
            } else if ((flags & F_RECOVERY) && done == em && f->timer < 0) {
                ctr = 1;
            } else if ((flags & F_STUN) && f->timer <= 0) {
                ctr = t.hold > ticks ? t.hold - ticks : 1;
            }
            ticks += ctr;
            spr = (flags & F_NOSPR) || f->no < 0 || f->no >= c->nspr ? -1 : f->no;
            if (c->source == SOURCE_YUN && (f->no < -1 || f->no >= c->nspr ||
                f->atck >= YN_BODY_ROWS || f->hit >= c->hit_fb_n || f->grip >= 16)) {
                rc = fail(c, "invalid PL2C player frame at %u", f->frame);
                break;
            }
            if (c->source == SOURCE_MAKI && !maki_frame_ok(c, f)) {
                rc = fail(c, "invalid PL24 player frame at %u", f->frame);
                break;
            }
            if (c->vega && !(flags & F_NOSPR)) spr = vega_pose(c, f->no, f->frame);
            if ((flags & F_ATTACK) && any) {
                atck = i <= last_act ? 0x80 : 0x40;
            }
            if (first && (flags & F_T1)) {
                type = 1;
            }
            body_row(c, f->hit, f->atck, (flags & F_ATTACK) != 0, t, v);
            if (c->fail) {
                rc = -1;
                break;
            }
            if ((flags & F_EVENTS) || t.variant == SOURCE_SCENE || (c->source != SOURCE_KYOSUKE && (flags & F_ATTACK))) type = f->type;
            /* The air throw uses the first active frame of the aerial kick.
               The shoulder throw turns before the grip, the other two stay facing forward. */
            int grip = flags & F_EVENTS ? f->grip & 15 : 0;
            if (c->source == SOURCE_YUN) {
                /* Native normals keep the source row for their chains.
                   The thrower's grip lives in the low byte. */
                if (flags & F_ATTACK) grip = f->atck << 8;
            } else if (c->source == SOURCE_MAKI) {
                /* The same split as the fighter's own group. */
                grip = flags & F_EVENTS ? f->grip : flags & F_ATTACK ? f->atck << 8 : 0;
            } else if (c->vega && (flags & F_EVENTS)) {
                grip = f->grip;
                if (grip >= 34) { rc = fail(c, "PL08 throw grip is out of range"); break; }
            } else if ((flags & F_EVENTS) && t.throw_no == 0) grip += 16;
            if (!c->vega && c->source != SOURCE_MAKI && (flags & F_EVENTS) && t.throw_no == 2) {
                grip = 2;
                type = f->atck != 0;
            }
            int mark = c->source == SOURCE_YUN ? c->s->tbl[f->frame + 12] : 0;
            if (c->source == SOURCE_MAKI && (mark = maki_mark(c, f)) < 0) {
                rc = -1;
                break;
            }
            int events = (flags & F_EVENTS) || (c->source != SOURCE_KYOSUKE && (flags & F_ATTACK)) ||
                         ((c->source == SOURCE_YUN || c->source == SOURCE_MAKI) && t.variant == SOURCE_SCENE);
            put_frame(c->an + c->an_n, events ? f->prm : 0, type, ctr, done == em ? 0x80 : 0,
                      spr, 0x80, 0, atck, mark, 0, se, 0, grip, (unsigned)row_get(c, v));
            c->an_n += FRAME_SIZE;
            c->nframes++;
            first = 0;
        }
    }
    if (rc < 0 || c->fail) {
        free(q);
        return -1;
    }
    last_frame_at = (uint32_t)c->an_n - FRAME_SIZE;
    slot = c->an_n;
    c->an_n += 4;
    if (q->f[q->n - 1].flag & 0x80) {
        uint32_t target, to;
        if (!span_ok(c->s->tbl_size, q->after, 4)) {
            free(q);
            return fail(c, "a loop has no target");
        }
        target = r32(c->s->tbl + q->after);
        if (target == soff) {
            to = chunk_at;
        } else if (conv_native(c, target, 0, target == src_off(c, (Src){SRC_N, 0}) ?
                               frame_policy(c, 0, 0, 0) : t, -2, &to) < 0) {
            free(q);
            return -1;
        }
        w32(c->an + slot, to);
    } else {
        w32(c->an + slot, last_frame_at);   /* a last frame holds */
    }
    free(q);
    *start = chunk_at;
    return 0;
}

/* These attacks have their own reactions, independent of the host character. */
enum { CONTACT_DEFAULT, KICK_NORMAL, KICK_AERIAL, KICK_DOUBLE, KICK_WAVE, SYMPHONY_PARTNER };

static int contact_policy(int src, int k) {
    if (src == SRC_S && k >= 13 && k <= 15) return SYMPHONY_PARTNER;
    if (src == SRC_S && k >= 16 && k <= 18) return KICK_WAVE;
    if (src != SRC_O) return CONTACT_DEFAULT;
    if ((k >= 33 && k <= 35) || (k >= 48 && k <= 50)) return KICK_DOUBLE;
    if (k >= 45 && k <= 47) return KICK_AERIAL;
    if ((k >= 18 && k <= 20) || k == 43 || k == 44) return KICK_NORMAL;
    return CONTACT_DEFAULT;
}

/* Build these HIT_DATA records independently of the load slot. Reaction 19 is the engine's
   timed stagger. The owner renews it between kicks only for an opponent it actually hit.
   A wave has two records with the same damage, one to juggle and one to launch. */
static void kick_attack(uint8_t out[ATT_SIZE], const uint8_t* cv, int policy, int early, int pct) {
    int hyper = policy != KICK_NORMAL && policy != KICK_AERIAL;
    int launch = policy != KICK_DOUBLE && !early;
    int power = (cv[8] & 0x7f) * pct / 100;
    int stop = (int8_t)cv[16];
    memset(out, 0, ATT_SIZE);
    out[0] = (uint8_t)(power < 1 ? 1 : power > 96 ? 96 : power);
    out[1] = launch ? 0x81 : 19;            /* no wall push on the launch */
    out[2] = hyper ? 0x20 : 0x10;          /* guardable hyper or special */
    out[3] = launch ? 0x30 : 0x20;         /* heavy or medium reaction */
    out[5] = (uint8_t)(hyper ? (stop >= 1 && stop <= 8 ? stop : 2) : launch ? 10 : 6);
    out[6] = launch ? 30 : 8;              /* air recovery or stagger timeout */
    out[8] = launch ? 28 : 26;             /* direction of knock-back / spark */
    out[9] = launch ? 8 : 0;
    out[11] = 3;                           /* hit mark */
    out[13] = 12;                          /* kick hit sound */
    out[15] = 90;                          /* armour */
    out[18] = 4;                           /* ignore weight */
    if (policy == KICK_AERIAL && launch) out[18] |= 0x80; /* AERIAL_FINISH */
    out[25] = 3;                           /* CPU response */
}

/* The throw handler supplies the contact and holds the victim. Each striker supplies
   its own damage, including all three blows of the simultaneous finish. */
static void symphony_attack(uint8_t out[ATT_SIZE], const uint8_t* cv, unsigned row, int partner) {
    int finish = partner ? row == 12 || row == 15 : row == 33;
    int damage = (cv[8] & 0x7f) * (finish ? (partner ? 2 : 4) : 1);
    memset(out, 0, ATT_SIZE);
    out[0] = (uint8_t)(damage < 1 ? 1 : damage > 96 ? 96 : damage);
    out[1] = 0x81;
    out[2] = 0x20;
    out[3] = finish ? 0x30 : 0x20;
    out[6] = 30;
    out[8] = 29;
    out[9] = 8;
    out[11] = finish ? 3 : 1;
    out[13] = finish ? 12 : 10;
    out[18] = 4;
}

/* The host reads these 28 bytes as HIT_DATA (pl_data.h). Strength controls
   stun and guard time. Guard class and impact sound depend on the limb. */
static void impact(uint8_t out[ATT_SIZE], int power, int reaction, int kind, int strength,
                   int kick, int stop, int vector, int force) {
    memset(out, 0, ATT_SIZE);
    out[0] = (uint8_t)(power < 1 ? 1 : power > 96 ? 96 : power);
    out[1] = (uint8_t)reaction;
    out[2] = (uint8_t)kind;
    out[3] = (uint8_t)(strength << 4);
    out[4] = (uint8_t)(strength * 2);
    out[5] = (uint8_t)stop;
    out[6] = 30;
    out[7] = 12;
    out[8] = (uint8_t)vector;
    out[9] = (uint8_t)force;
    out[11] = (uint8_t)strength;
    out[13] = (uint8_t)((kick ? 9 : 0) + strength);
    out[14] = (uint8_t)(kind & 0x20 ? 0x40 : strength * 2);
    out[15] = (uint8_t)(30 * strength);
    out[25] = (uint8_t)strength;
}

/* A standard incoming tag uses dm_away (10) through landing. NO_VEC keeps
   the victim's arc independent of the partner's forward and downward speed. */
static void tag_attack(uint8_t out[ATT_SIZE]) {
    impact(out, 10, 0x40 | 10, 0x10, 3, 1, 10, 31, 10);
    out[4] = 0;                          /* no extra stun points */
    out[6] = 10;                         /* air recovery timer */
    out[7] = 0;                          /* no added down time */
    out[14] = 0;                         /* default gauge gain */
    out[18] = 0x80 | 0x04 | 0x02;       /* aerial finish, ignore weight, no chip */
}

static void fixed_attacks(Ctx* c) {
    impact(c->att[KY_AT_THROW_P], 34, 1, 8, 3, 0, 8, 26, 10);
    impact(c->att[KY_AT_THROW_K], 33, 1, 8, 3, 1, 8, 28, 10);
    impact(c->att[KY_AT_THROW_AIR], 32, 1, 8, 3, 1, 8, 20, 11);
    tag_attack(c->att[KY_AT_TAG]);
    impact(c->att[KY_AT_SNAP], 10, 12, 0x10, 3, 0, 10, 25, 12);
}

/* PL08 flags NoDeath on the lead-in to the finishing strike. MvC2 has
   native blade hits (13..15) as well as their bare-hand equivalents. */
static void vega_hit(uint8_t* out, const uint8_t* cv, int bare) {
    if (cv[8] & 0x80) out[18] |= 0x20;   /* NO_KO */
    if (cv[15] >= 6 && cv[15] <= 8)
        out[13] = (uint8_t)((bare ? 5 : 13) + cv[15] - 6);
}

enum { PCT_FAN = 92, PCT_PILLAR = 120, PCT_KICKS = 118 };
static void att_build(Ctx* c, uint8_t out[ATT_SIZE], uint32_t base, unsigned row, int normal_id, int early) {
    const uint8_t* cv = c->s->hit + base + (size_t)row * 32;
    int power = (cv[8] & 0x7f) * c->dmg_pct / 100;
    int stop = (int8_t)cv[16];
    if (normal_id == KY_AT_LAUNCH) {
        /* The engine's vertical launcher. Neither dash momentum nor weight changes the arc. */
        int launcher = (c->vega || c->source == SOURCE_MAKI) ? 14 : c->source == SOURCE_YUN ? 12 : 13;
        impact(out, launcher, 0x41, 0, 3, 0, 10, 0, 11);
        out[6] = 24;
        out[7] = 0;
        out[18] = 0x44;  /* BLACK_COMBO | NO_WEIGHT */
    } else if (normal_id >= SJ_LP && normal_id <= SJ_HK) {
        /* A progressively smaller lift follows the jump towards its apex.
           Index zero still applies the engine's smallest upward impulse. */
        static const uint8_t force[] = {6, 1, 8, 6, 0, 8};
        static const uint8_t recovery[] = {10, 16, 24};
        static const uint8_t air_power[] = {4, 7, 12};
        int level = normal_id % 3;
        /* Keep the full launch string near the host's seven-hit routes. */
        if (c->source == SOURCE_KYOSUKE || c->source == SOURCE_MAKI)
            power = c->source == SOURCE_MAKI && normal_id == SJ_HK ? 11 : air_power[level];
        impact(out, power, 0x40, 2, level + 1, normal_id >= SJ_LK,
               level == 1 ? 11 : 10, level == 2 ? 24 : 0, force[normal_id - SJ_LP]);
        out[6] = recovery[level];
        out[7] = 0;
        out[18] = level == 2 ? 0x84 : 0x04;  /* AERIAL_FINISH on HP/HK, NO_WEIGHT on all */
    } else if (normal_id >= 0) {
        int type = normal_id / 3, strength = normal_id % 3 + 1;
        int guard = type == 3 ? 4 : 0;
        int sweep = type == 3 && strength == 3;
        if (c->source == SOURCE_YUN && normal_id == CR_LK) power = 3;
        impact(out, power, sweep ? 4 : 0, guard, strength, type & 1,
               stop >= 4 && stop <= 20 ? stop : 4 + 2 * strength, 25, 2 + strength);
    } else {
        int hyper = (int8_t)cv[19] > 1 || c->dmg_pct == PCT_FAN || c->all_early;
        int launch = !early && (cv[10] >= 64 || hyper);
        if (early) stop = stop >= 1 && stop <= 8 ? stop : 6;
        else if (stop < 4 || stop > 20) stop = 10;
        impact(out, power, launch ? 1 : 0, hyper ? 0x20 : 0x10, 3, 0,
               stop, launch ? 28 : 25, early ? 0 : launch ? 9 : 5);
    }
    if (c->vega) {
        int bare = base == c->vega->hit_data;
        vega_hit(out, cv, bare);
        if (normal_id == VG_AT_LAUNCH && bare) {
            int armed = c->s->hit[c->hit_data + row * 32 + 8] & 127;
            if (armed) out[0] = (uint8_t)(out[0] * (cv[8] & 127) / armed);
        }
    }
}

/* Zero denotes a frame without an attack. Never alias a missing row to the
   standing light punch when the file is invalid or the table is full. */
#include "vega_attacks.inc"
#include "yun_attacks.inc"
#include "maki_attacks.inc"

static int att_id(Ctx* c, uint32_t base, unsigned row, int l3, int early) {
    uint8_t b[ATT_SIZE];
    int id;
    if (!row) return 0;
    if (!span_ok(c->s->hit_size, base + (size_t)row * 32, 32)) {
        return fail(c, "attack row %u is outside the hit file", row);
    }
    if (c->source == SOURCE_YUN) return yun_attack_id(c, base, row);
    if (c->source == SOURCE_MAKI)
        return row < MK_BODY_ROWS ? MK_AT_BODY + (int)row : fail(c, "invalid PL24 attack %u", row);
    if (c->vega) return vega_attack_id(c, row, early);
    if (c->contact_policy == SYMPHONY_PARTNER || l3 == 1) {
        symphony_attack(b, c->s->hit + base + (size_t)row * 32, row, c->contact_policy == SYMPHONY_PARTNER);
    } else if (c->contact_policy) {
        kick_attack(b, c->s->hit + base + (size_t)row * 32, c->contact_policy, early, c->dmg_pct);
    } else {
        att_build(c, b, base, row, -1, early);
    }
    for (id = KY_AT_DYNAMIC; id < ATT_ROWS; id++) {
        if (c->att_mine[id] && !memcmp(c->att[id], b, ATT_SIZE)) {
            return id;
        }
    }
    for (id = KY_AT_DYNAMIC; id < ATT_ROWS && c->att_mine[id]; id++) {
    }
    if (id >= ATT_ROWS) {
        return fail(c, "out of attack rows while converting row %u", row);
    }
    memcpy(c->att[id], b, ATT_SIZE);
    c->att_mine[id] = 1;
    return id;
}

/* The snapback has no CvS2 move. It is the Lightning Upper's pose (its column is not thrown) with a strike on the rising
   frames: the attack box of one of his far standing blows. The row for it (KY_AT_SNAP) is set by the code, so the
   frames carry no row. It is the entry after his last "own" one. */
enum { SNAP_FROM = 24, SNAP_FLAG = 4, SNAP_FIRST = 4, SNAP_LAST = 6, SNAP_BOX_ROW = 12 };

/* How a raw entry's frames are read: the entry's source frame size, and where its boxes come from. */
enum { R_OWN, R_SHOT, R_EF };

/* a shot's box set: its frame boxes, body boxes and attack rows, from the hit file's set table (the first of its three
   vitality forms). Returns 0, or -1 when it is not there. */
static int set_get(Ctx* c, int set, uint32_t* fb, int* fb_n, uint32_t* body, int* body_n, uint32_t* atk) {
    const uint8_t* h = c->s->hit;
    size_t n = c->s->hit_size;
    uint32_t so, f, b, a;
    int rows = 0;
    if (!c->set_tbl || !span_ok(n, c->set_tbl + (size_t)set * 4, 4)) {
        return -1;
    }
    so = r32(h + c->set_tbl + (size_t)set * 4);
    if (!span_ok(n, so, 12)) {
        return -1;
    }
    f = r32(h + so);
    b = r32(h + so + 4);
    a = r32(h + so + 8);
    if (!span_ok(n, f, 8) || !span_ok(n, b, 8) || !span_ok(n, a, 32)) {
        return -1;
    }
    while (span_ok(n, b + (size_t)rows * 8, 8) && rows < 300 &&
           !((int16_t)r16(h + b + (size_t)rows * 8) == -1 && (int16_t)r16(h + b + (size_t)rows * 8 + 2) == -1)) {
        rows++;
    }
    *fb = f;
    *fb_n = b > f ? (int)((b - f) / 8) : 0;
    *body = b;
    *body_n = rows;
    *atk = a;
    return 0;
}

/* One chunk of an entry whose frames are converted one to one: the animation's own, a shot's, an effect's. All 20 bytes in
   the engine's frame; fighter_pack.h says where each CvS2 field goes. */
/* 1 when a later frame of the animation hits with another row: the hit of frame i is not the animation's last */
static int row_early(const CvFrame* f, int n, int i) {
    int k;
    for (k = i + 1; k < n; k++) {
        if (f[k].atck && f[k].atck != f[i].atck) {
            return 1;
        }
    }
    return 0;
}

static int conv_raw(Ctx* c, uint32_t soff, int kind, int set, int l3, uint32_t* start) {
    uint32_t* memo;
    uint32_t chunk_at, slot, stride = kind == R_EF ? 8 : FRAME_SIZE;
    uint32_t fb = 0, body = 0, atk = 0;
    int fb_n = 0, body_n = 0, n = 0, i, last_act = -1, rc = 0, lifted = 0;
    CvFrame f[SEQ_MAX];
    uint32_t after;
    memo = memo_find(c, 2, soff, (uint32_t)(kind | set << 8 | l3 << 16), c->contact_policy, c->dmg_pct);
    if (memo) {
        *start = *memo;
        return 0;
    }
    if (kind == R_SHOT && set_get(c, set, &fb, &fb_n, &body, &body_n, &atk) < 0) {
        return fail(c, "a shot's box set %d is not in the hit file", set);
    }
    for (;;) {
        const uint8_t* p;
        if (!span_ok(c->s->tbl_size, soff + (size_t)n * stride, stride)) {
            return fail(c, "an animation runs off the file");
        }
        if (n >= SEQ_MAX) {
            return fail(c, "an animation has no end");
        }
        p = c->s->tbl + soff + (size_t)n * stride;
        memset(&f[n], 0, sizeof(f[n]));
        f[n].timer = (int8_t)p[0];
        f[n].flag = p[1];
        f[n].prm = (int8_t)p[2];
        f[n].type = p[3];
        f[n].no = (int16_t)r16(p + 4);
        f[n].se = (int16_t)r16(p + 6);
        if (kind != R_EF) {
            f[n].frame = soff + (uint32_t)n * stride;
            f[n].grip = p[16];
            f[n].hit = p[8];
            f[n].atck = p[9];
        }
        if (c->source == SOURCE_YUN && (f[n].no < -1 || f[n].no >= c->nspr ||
            (kind == R_OWN && (f[n].atck >= YN_BODY_ROWS || f[n].hit >= c->hit_fb_n || f[n].grip >= 16)) ||
            (kind == R_SHOT && (f[n].atck >= YN_YANG_ROWS || f[n].hit >= fb_n))))
            return fail(c, "invalid PL2C frame %d at %u", n, soff);
        if (c->source == SOURCE_MAKI && !maki_frame_ok(c, &f[n]))
            return fail(c, "invalid PL24 frame %d at %u", n, soff);
        if (f[n++].flag & 0xc0) {
            break;
        }
    }
    after = soff + (uint32_t)n * stride;
    if (an_room(c, (size_t)n * FRAME_SIZE + 4) < 0) {
        return -1;
    }
    chunk_at = (uint32_t)c->an_n;
    if (!memo_add(c, 2, soff, (uint32_t)(kind | set << 8 | l3 << 16), c->contact_policy, c->dmg_pct, chunk_at)) {
        return -1;
    }
    c->nchunks++;
    if (l3 & SNAP_FLAG) {
        for (i = 0; i < n; i++) {
            f[i].se = -1;       /* not the Upper's voice: the flash has its own sound */
            if (i >= SNAP_FIRST && i <= SNAP_LAST) {
                f[i].atck = SNAP_BOX_ROW;
            }
        }
    }
    for (i = 0; i < n; i++) {
        if (f[i].atck) {
            last_act = i;
        }
    }
    for (i = 0; i < n; i++) {
        int16_t v[8];
        int ctr, spr, atck = 0, last = i == n - 1;
        memset(v, 0, sizeof(v));
        ctr = f[i].timer > 0 ? f[i].timer : f[i].timer < 0 ? 255 : 0;
        if (last && !ctr) {
            ctr = 1;        /* an end frame that took no time would loop the engine forever */
        }
        spr = f[i].no < 0 || f[i].no >= c->nspr ? -1 : f[i].no;
        if (kind == R_SHOT) {
            unsigned hit = f[i].hit;
            if (hit < (unsigned)fb_n && span_ok(c->s->hit_size, fb + (size_t)hit * 8, 8)) {
                const uint8_t* b = c->s->hit + fb + (size_t)hit * 8;
                v[2] = (int16_t)cv_box_at(c, body, body_n, b[0]);
                v[3] = (int16_t)cv_box_at(c, body, body_n, b[1]);
                v[4] = (int16_t)cv_box_at(c, body, body_n, b[2]);
            }
            v[0] = (int16_t)cv_attack_box_at(c, atk, f[i].atck);
            atck = v[0] ? 0x80 : 0;     /* a shot hits only on frames with its attack box out */
        } else if (kind == R_OWN) {
            if (c->vega) spr = vega_pose(c, f[i].no, f[i].frame);
            FramePolicy pose = {0};
            int attack = 1;
            if (c->vega && set == 1) {
                /* Barcelona can catch standing and airborne opponents. */
                pose.reach = (int16_t)(0x8000 | cv_attack_box(c, 46));
                attack = 0;
            }
            if (c->source == SOURCE_YUN) {
                if (set == 1 && f[i].type && !f[i].grip) {
                    pose.reach = (int16_t)(0x8000 | cv_attack_box(c, 47));
                    attack = 0;
                }
            }
            if (c->source == SOURCE_MAKI && maki_grabs(set, &f[i])) {
                pose.reach = (int16_t)(0x8000 | cv_attack_box(c, (unsigned)set));
                attack = 0;
            }
            if (c->vega && f[i].atck == 98) attack = 0; /* held opponent only */
            body_row(c, f[i].hit, f[i].atck, attack, pose, v);
            if (c->source == SOURCE_YUN && v[0])
                yun_reach(c, v, f[i].atck, !i || !f[i-1].atck);
            /* Both versions of Genei can cross from waist to overhead in one tick.
               Sweep through the preceding foot position on consecutive contacts.
               A gap between kicks still clears both boxes. */
            if ((c->contact_policy == KICK_NORMAL || c->contact_policy == KICK_AERIAL ||
                 c->contact_policy == KICK_DOUBLE) &&
                i && f[i].atck && f[i - 1].atck && f[i].atck != f[i - 1].atck) {
                v[1] = (int16_t)cv_attack_box(c, f[i - 1].atck);
            }
            /* The same two leg poses carry different attack heights by
               strength. Cover the low end of the visible arc on the
               grounded medium/heavy versions too, including short targets.
               Keep their own damage, timing, guard and release rows. */
            if ((c->contact_policy == KICK_NORMAL || c->contact_policy == KICK_AERIAL) &&
                f[i].atck >= 43 && f[i].atck <= 46) {
                v[1] = (int16_t)cv_attack_box(c, 41);
            }
            if (l3 & 3) {
                /* the level 3 grab: the reach frames hold a throw's box (a negative second box) in place of a blow, and the
                   frames after it hold nothing to hit with: the damage comes with the throw's own row */
                int box = (l3 & 2) && f[i].atck ? cv_attack_box(c, f[i].atck) : 0;
                v[0] = 0;
                v[1] = (int16_t)(box ? 0x8000 | box : 0);
            }
            if (last_act >= 0) {
                atck = i <= last_act ? 0x80 : 0x40;
            }
        }
        if (c->fail) {
            rc = -1;
            break;
        }
        unsigned row = l3 & (SNAP_FLAG | 2) ? 0 : f[i].atck;
        /* CvS2 starts the lift with catch_out(31) on the first type event.
           Its last body strike has a box, used only against the captured opponent. */
        if (l3 == 1 && !lifted && !row && f[i].type && i < last_act) {
            row = 31;
            lifted = 1;
        }
        uint32_t base = kind == R_SHOT ? atk : c->hit_data;
        int early = c->contact_policy == KICK_WAVE || c->all_early || row_early(f, n, i);
        int id = kind == R_EF ? 0 : att_id(c, base, row, l3, early);
        /* Keep the source contact separate from the deduplicated damage record.
           The wave needs its launch row and the throw needs its private strike box. */
        int contact = c->contact_policy ? (int)row : 0;
        if (c->contact_policy == KICK_WAVE) contact = att_id(c, base, row, l3, 0);
        if (l3 == 1 && f[i].atck) contact = cv_attack_box(c, f[i].atck);
        if (c->vega) {
            contact = f[i].grip;
            /* A different box in the same swing is not another hit. PL08
               even changes the contact number of Scarlet Terror's second
               frame between the two banks. Grips still use the low byte. */
            if (!contact && row && row < VG_HIT_ROWS) {
                contact = c->s->hit[c->hit_data + row * 32 + 14] |
                          c->s->hit[c->vega->hit_data + row * 32 + 14] << 8;
            }
        }
        if (c->source == SOURCE_YUN || c->source == SOURCE_MAKI) contact = (int)row << 8 | f[i].grip;
        if (id < 0 || contact < 0 || c->fail) return -1;
        int mark = c->source == SOURCE_YUN && kind != R_EF ? c->s->tbl[f[i].frame + 12] : 0;
        if (c->source == SOURCE_MAKI && kind == R_OWN && (mark = maki_mark(c, &f[i])) < 0) return -1;
        put_frame(c->an + c->an_n, f[i].prm, (int8_t)f[i].type, ctr, f[i].flag & 0xc0 ? 0x80 : 0, spr, 0x80, 0, atck, mark, 0,
                  f[i].se, id, contact,
                  kind == R_EF ? 0 : (unsigned)row_get(c, v));
        c->an_n += FRAME_SIZE;
        c->nframes++;
    }
    if (rc < 0) {
        return -1;
    }
    slot = (uint32_t)c->an_n;
    c->an_n += 4;
    if (f[n - 1].flag & 0x80) {
        uint32_t target, to;
        if (!span_ok(c->s->tbl_size, after, 4)) {
            return fail(c, "a loop has no target");
        }
        target = r32(c->s->tbl + after);
        if (target >= soff && target < after && (target - soff) % stride == 0) {
            to = chunk_at + ((target - soff) / stride) * FRAME_SIZE;
        } else if (conv_raw(c, target, kind, set, l3, &to) < 0) {
            return -1;
        }
        w32(c->an + slot, to);
    } else {
        w32(c->an + slot, chunk_at + (uint32_t)(n - 1) * FRAME_SIZE);   /* a last frame holds */
    }
    *start = chunk_at;
    return 0;
}

/* the row of the first frame of a source animation that has an attack, 0 when none */
static unsigned first_atck_row(Ctx* c, uint32_t soff) {
    Seq* q = malloc(sizeof(*q));
    unsigned row = 0;
    int i;
    if (!q) {
        fail(c, "out of memory");
        return 0;
    }
    if (seq_read(c, soff, q) == 0) {
        for (i = 0; i < q->n && !row; i++) {
            row = q->f[i].atck;
        }
    }
    free(q);
    return row;
}

/* which of a CvS2 fighter's box sets a shot animation reads its boxes and attacks from: the shots that hold the fighter's
   different strengths (the last three) take one set each */
enum { SHOT_SPIN_FIRST = 32, SHOT_SPIN_LAST = 40, SHOT_SPIN_EXTRA = 27 };   /* the cutter's nine turns, and the copies made for the three hyper levels */

/* Damage as a percentage of the source power, by move and hit. */
static int dmg_pct_of(int g, int src, int k) {
    (void)g;
    if (src == SRC_S) {
        if (k >= 9 && k <= 11) {
            return PCT_PILLAR;
        }
        if (k >= 16 && k <= 18) {
            return PCT_KICKS;
        }
        if ((k >= 19 && k <= 21) || k >= 41) {
            return PCT_FAN;
        }
    }
    if (src == SRC_O && k >= 33 && k <= 38) {
        return PCT_KICKS;
    }
    return 100;
}

static int shot_set_of(int no) {
    if ((no >= 9 && no <= 12) || (no >= 16 && no <= 18)) {
        return 1;
    }
    if (no >= 19 && no <= 21) {
        return no - 17;     /* sets 2 to 4 */
    }
    return 0;
}

static const Rule* rule_for(int grp, int no) {
    size_t i;
    for (i = 0; i < RULE_COUNT; i++) {
        if (rules[i].grp == grp && (rules[i].no == no || rules[i].no == 0xff)) {
            return &rules[i];
        }
    }
    return NULL;
}

int fighter_pack_slot_count(void) { return (int)RULE_COUNT; }

/* Entry counts follow the indices used by the common actions in pl_def.h.
   Groups 21..23 are variable length. The last offset is an end sentinel. */
/* Use the common engine slots, with PL08's own launcher, incoming kick,
   throws, victory poses, alternate lights and directional normals. */
static Rule vega_rule(int g, int k, Rule r) {
    if (g == 9 && k == 2) r.sno = 14;
    if (g == 15) r = (Rule){g, k, M_NATIVE, SRC_O, 48 + k, F_EVENTS};
    if (g == 18) r.sno = k ? 79 + k : 36;
    if (g == 19) r.sno = 44 + k;
    if (g == 20 && k == 8) r.sno = 27;
    if (g == 25) {
        if (k < 35) r = (Rule){g, k, M_NATIVE, SRC_A, k, F_ATTACK};
        else if (k == 35) r = (Rule){g, k, M_NATIVE, SRC_N, 60, 0};
        else r = (Rule){g, k, M_NATIVE, SRC_A, 5, F_ATTACK}; /* snapback */
    }
    return r;
}

/* The near launcher (group 25, VG_LAUNCH_POSE) is the last stroke of Bloody
   High Claw, taken from the paired sequence (O39) without the hold, the flip
   before it or the backflip after it: two crouched wind-up pictures, the
   rising stroke, the raised claw and the return to the crouch. The crouched
   pictures stand 25 units behind the usual crouch, so every layer and box
   moves forward by that much. The wind-up is cut from 8 ticks to the
   launcher's 5, and like the old launcher it stays active for 12 ticks:
   the rising stroke and the first two raised-claw pictures. Code supplies
   the attack row, the source frames the boxes: standing or crouching body
   boxes, the rising stroke down to the waist, then the strike's own box
   over the head. */
static int vega_launch(Ctx* c, uint32_t* start) {
    static const struct { uint8_t src, ticks, upright, variant; } plan[] = {
        {12, VG_LAUNCH_WINDUP - 2, 0, 0}, {13, 2, 0, 0}, {14, 4, 1, VG_SWEEP}, {15, 4, 1, VG_STRIKE}, {16, 4, 1, VG_STRIKE},
        {17, 4, 1, VG_STRIKE}, {18, 4, 1, VG_STRIKE}, {19, 4, 1, 0}, {20, 4, 0, 0}, {21, 8, 0, 0}
    };
    enum { STEPS = sizeof plan / sizeof *plan, LAST_HIT = 4 };
    CvFrame stand, crouch;
    Seq* q = malloc(sizeof(*q));
    if (!q) return fail(c, "out of memory");
    uint32_t pose = src_off(c, (Src){SRC_O, 39});
    cv_frame(c, src_off(c, (Src){SRC_N, 0}), &stand);
    cv_frame(c, src_off(c, (Src){SRC_N, 1}), &crouch);
    if (c->fail || seq_read(c, pose, q) < 0) {
        free(q);
        return -1;
    }
    for (int i = 0; i < STEPS; i++) {
        const CvFrame* f = &q->f[plan[i].src];
        if (q->n <= plan[i].src || f->timer <= 0 || f->atck != (plan[i].variant == VG_STRIKE ? VG_STRIKE_ROW : 0)) {
            free(q);
            return fail(c, "unexpected PL08 Bloody High Claw stroke");
        }
    }
    if (an_room(c, STEPS * FRAME_SIZE + 4) < 0) {
        free(q);
        return -1;
    }
    FramePolicy t = frame_policy(c, 9, 2, F_ATTACK);    /* the crouching launcher's throw box */
    *start = (uint32_t)c->an_n;
    for (int i = 0; i < STEPS && !c->fail; i++) {
        const CvFrame* f = &q->f[plan[i].src];
        int16_t v[8];
        int sweep = plan[i].variant == VG_SWEEP;
        int spr = vega_shifted_pose(c, f->no, f->frame, VG_STRIKE_SHIFT);
        t.variant = plan[i].variant;
        if (body_row(c, plan[i].upright ? stand.hit : crouch.hit, i <= LAST_HIT && t.variant ? VG_STRIKE_ROW : 0, 1, t,
                     v) < 0)
            break;
        /* Type 1 marks the stroke, where the step ends. Keep its swing, not the hyper's shout. */
        put_frame(c->an + c->an_n, 0, sweep, plan[i].ticks, i == STEPS - 1 ? 0x80 : 0, spr, 0x80, 0,
                  i <= LAST_HIT ? 0x80 : 0x40, 0, 0, sweep ? f->se : -1, 0, 0, (unsigned)row_get(c, v));
        c->an_n += FRAME_SIZE;
        c->nframes++;
    }
    free(q);
    if (c->fail) return -1;
    w32(c->an + c->an_n, (uint32_t)c->an_n - FRAME_SIZE);   /* the last frame holds */
    c->an_n += 4;
    c->nchunks++;
    return 0;
}

static int conv_anim(Ctx* c) {
    uint32_t tabs[GROUPS], ents[128];
    int ne[GROUPS] = {8, 12, 4, 3, 2, 8, 4, 3, 3, 3, 3, 6, 6, 40, 1, 3, 32, 4, 1, 4, 12, 0, 0, 0, 5, 2, 0};
    int g, k;
    size_t tab_at;
    if (c->vega) {
        ne[15] = 4;
        ne[18] = 4;
        ne[19] = 5;
        ne[25] = VG_LAUNCH_POSE + 1;
    }
    if (c->source == SOURCE_YUN) {
        ne[18] = 7;
        ne[19] = 6;
        ne[25] = YN_FAR_HK + 1;
    }
    if (c->source == SOURCE_MAKI) {
        ne[18] = 4;
        ne[19] = 6;
        ne[25] = MK_POSES;
    }
    for (g = 0; g < GROUPS - 1; g++) {
        const Rule* r = rule_for(g, 0);
        if (r && r->mode == M_RAW) {
            int n = cv_table(c, r->src, ents, 128);
            if (n < 0) {
                return -1;
            }
            if (!n) {
                return fail(c, "the animation file has no entries for group %d", g);
            }
            ne[g] = n;
            if (c->source == SOURCE_YUN) {
                if ((g == 21 && n != YN_OWN_COUNT) || (g == 22 && n != YN_EFFECT_COUNT) ||
                    (g == 23 && n != YN_SHOT_COUNT))
                    return fail(c, "unexpected PL2C animation count in group %d", g);
                continue;
            }
            if (c->source == SOURCE_MAKI) {
                if (n != (g == 21 ? MK_OWN_COUNT : g == 22 ? MK_EFFECT_COUNT : MK_SHOT_COUNT))
                    return fail(c, "unexpected PL24 animation count in group %d", g);
                continue;
            }
            if (c->vega) {
                if ((g == 21 && n != 62) || (g == 22 && n != 12) || (g == 23 && n != 5))
                    return fail(c, "unexpected PL08 animation count in group %d", g);
                continue;
            }
            if (r->src == SRC_S && n > SHOT_SPIN_LAST) {
                ne[g] = n + SHOT_SPIN_EXTRA;        /* the cutter's turns again for each hyper level's own box set */
            }
            if (r->src == SRC_O && n > SNAP_FROM) {
                ne[g] = n + 1;                      /* one more: the snapback, made from the Lightning Upper's body */
            }
        }
    }
    tab_at = CHAR_OFS + GROUPS * 4;
    for (g = 0; g < GROUPS; g++) {
        tabs[g] = (uint32_t)tab_at;
        tab_at += (size_t)ne[g] * 4;
    }
    for (g = 0; g < GROUPS; g++) {
        w32(c->an + CHAR_OFS + (size_t)g * 4, tabs[g]);
    }
    c->an_n = tab_at;
    for (g = 0; g < GROUPS - 1; g++) {
        for (k = 0; k < ne[g]; k++) {
            const Rule* r = rule_for(g, k);
            c->dmg_pct = 100;
            c->all_early = 0;
            c->contact_policy = CONTACT_DEFAULT;
            uint32_t start = 0;
            if (!r) {
                return fail(c, "no rule for group %d entry %d", g, k);
            }
            Rule adjusted;
            if (c->source == SOURCE_YUN) {
                adjusted = yun_rule(g, k, *r);
                r = &adjusted;
            }
            if (c->source == SOURCE_MAKI) {
                adjusted = maki_rule(g, k, *r);
                r = &adjusted;
            }
            if (c->vega) {
                adjusted = vega_rule(g, k, *r);
                r = &adjusted;
                if (g == 25 && k == VG_LAUNCH_POSE) {
                    if (vega_launch(c, &start) < 0) return -1;
                    w32(c->an + tabs[g] + (size_t)k * 4, start);
                    continue;
                }
            }
            if (r->mode == M_RAW) {
                int n = cv_table(c, r->src, ents, 128);
                if (n < 0) {
                    return -1;
                }
                if (c->source == SOURCE_YUN) {
                    int kind = g == 21 ? R_OWN : g == 22 ? R_EF : R_SHOT;
                    if (kind == R_SHOT && k > YN_YANG_FIRST) {
                        /* The 66 following entries point inside Yang's
                           first paired sequence, including two out of order. */
                        uint32_t diff = ents[k] - ents[YN_YANG_FIRST];
                        uint32_t first = r32(c->an + tabs[g] + YN_YANG_FIRST * 4);
                        if (diff % FRAME_SIZE || diff / FRAME_SIZE > 66 ||
                            !span_ok(c->an_n - first, diff, FRAME_SIZE))
                            return fail(c, "bad PL2C partner pose %d", k);
                        start = first + diff;
                    } else if (conv_raw(c, ents[k], kind, kind == R_OWN && k == 29, 0, &start) < 0) return -1;
                    w32(c->an + tabs[g] + (size_t)k * 4, start);
                    continue;
                }
                if (c->source == SOURCE_MAKI) {
                    int kind = r->src == SRC_O ? R_OWN : R_EF;
                    int entry = g == MK_NORMAL ? r->sno : k;
                    /* The one shot only marks the table's end: a still
                       picture without boxes, read as its first 8 bytes. */
                    if (conv_raw(c, ents[entry], kind, kind == R_OWN ? maki_grab(g, k) : 0, 0, &start) < 0) return -1;
                    w32(c->an + tabs[g] + (size_t)k * 4, start);
                    continue;
                }
                if (c->vega) {
                    /* Both of Vega's secondary tables use short effect frames. */
                    int kind = r->src == SRC_O ? R_OWN : R_EF;
                    int can_grab = kind == R_OWN && k == 5;
                    if (conv_raw(c, ents[k], kind, can_grab, 0, &start) < 0) return -1;
                    w32(c->an + tabs[g] + (size_t)k * 4, start);
                    continue;
                }
                int set = r->src == SRC_S ? shot_set_of(k) : 0;
                int source = k;
                if (k >= n) {
                    if (r->src == SRC_O) source = SNAP_FROM;
                    else {
                        source = SHOT_SPIN_FIRST + (k - n) % 9;
                        set = 2 + (k - n) / 9;
                    }
                }
                c->dmg_pct = dmg_pct_of(g, r->src, k);
                c->contact_policy = contact_policy(r->src, k);
                c->all_early = r->src == SRC_S && k >= 9 && k <= 11;     /* the pillar re-arms its blow: none of them may throw him out of it */
                int l3 = (r->src == SRC_O && k == 39) ? 3 : (r->src == SRC_O && k == 40);     /* the level 3 grab; shots 3 to 5 are the air cutters, of normal size */
                if (r->src == SRC_O && n > SNAP_FROM && k == n) {
                    l3 = SNAP_FLAG;
                }
                if (conv_raw(c, ents[source], r->src == SRC_S ? R_SHOT : r->src == SRC_E ? R_EF : R_OWN, set,
                             l3, &start) < 0) {
                    return -1;
                }
                w32(c->an + tabs[g] + (size_t)k * 4, start);
                continue;
            }
            {
                Src sel = {r->src, r->sno};
                FramePolicy t = frame_policy(c, g, k, r->flags);
                int pre = -2;
                if (r->flags & F_SQUAT) {
                    Seq* q = malloc(sizeof(*q));
                    Src sq = {SRC_N, 16};
                    if (!q) {
                        return fail(c, "out of memory");
                    }
                    if (seq_read(c, src_off(c, sq), q) < 0) {
                        free(q);
                        return -1;
                    }
                    pre = q->f[0].no >= 0 && q->f[0].no < c->nspr ? q->f[0].no : -1;
                    if (c->vega) pre = vega_pose(c, pre, q->f[0].frame);
                    free(q);
                }
                if (conv_native(c, src_off(c, sel), r->flags, t, pre, &start) < 0) {
                    return -1;
                }
                if ((r->flags & F_ATTACK) && g >= 7 && g <= 12 && k < 3) {
                    /* the normal's attack row (the engine's number: its kind, then the strength) is built from the source's */
                    c->norm_src[(g - 7) * 3 + k] = (int)first_atck_row(c, src_off(c, sel));
                }
            }
            if (c->fail) {
                return -1;
            }
            w32(c->an + tabs[g] + (size_t)k * 4, start);
        }
    }
    return 0;
}

/* ---------- the hit file ---------- */

static int hit_prepare(Ctx* c) {
    const uint8_t* h = c->s->hit;
    size_t n = c->s->hit_size;
    uint32_t bt;
    int i;
    if (n < 0x40) {
        return fail(c, "the hit file is short");
    }
    c->hit_fb = r32(h + 4);
    bt = r32(h + 8);
    c->hit_data = r32(h + 12);
    c->set_tbl = span_ok(n, r32(h + 0x1c), 4) ? r32(h + 0x1c) : 0;
    if (c->hit_fb > bt || (bt - c->hit_fb) % 8 || !span_ok(n, bt, 20)) {
        return fail(c, "the hit file's frame boxes are not as expected");
    }
    c->hit_fb_n = (int)((bt - c->hit_fb) / 8);
    for (i = 0; i < 4; i++) {
        uint32_t o = r32(h + bt + (size_t)i * 4);
        int rows = 0;
        if (!span_ok(n, o, 8)) {
            return fail(c, "the hit file's box table %d is outside it", i);
        }
        c->hit_box[i] = o;
        while (span_ok(n, o + (size_t)rows * 8, 8) && rows < 300) {
            if ((int16_t)r16(h + o + (size_t)rows * 8) == -1 && (int16_t)r16(h + o + (size_t)rows * 8 + 2) == -1) {
                break;
            }
            rows++;
        }
        if (rows >= 300 || !span_ok(n, o + (size_t)rows * 8, 8)) {
            return fail(c, "the hit file's box table %d has no end", i);
        }
        c->hit_box_n[i] = rows;
    }
    if (c->vega) {
        uint32_t ext = r32(h + 32);
        if (!span_ok(n, ext, 8)) return fail(c, "missing PL08 extra tables");
        uint32_t alt = r32(h + ext);
        if (!span_ok(n, alt, 20)) return fail(c, "missing PL08 unarmed boxes");
        for (int b = 0; b < 4; b++) {
            uint32_t off = r32(h + alt + b * 4);
            int count = c->hit_box_n[b];
            if (!span_ok(n, off, (count + 1u) * 8) || r32(h + off + count * 8) != UINT32_MAX)
                return fail(c, "invalid PL08 unarmed box table %d", b);
            c->vega->hit_box[b] = off;
            c->vega->hit_box_n[b] = count;
        }
        c->vega->hit_data = r32(h + alt + 16);
        if (!span_ok(n, c->hit_data, VG_HIT_ROWS * 32) || !span_ok(n, c->vega->hit_data, VG_HIT_ROWS * 32))
            return fail(c, "missing PL08 attack rows");
    }
    if (c->source == SOURCE_YUN) {
        uint32_t fb, body, atk;
        int frames, boxes;
        if (!span_ok(n, c->hit_data, YN_BODY_ROWS * 32) ||
            set_get(c, 0, &fb, &frames, &body, &boxes, &atk) < 0 ||
            !span_ok(n, atk, YN_YANG_ROWS * 32) || atk <= c->hit_data || !boxes || !frames)
            return fail(c, "missing PL2C combat tables");
        c->partner_data = atk;
    }
    if (c->source == SOURCE_MAKI && (!span_ok(n, c->hit_data, MK_BODY_ROWS * 32) || !c->hit_fb_n))
        return fail(c, "missing PL24 combat tables");
    if (c->hit_data < 32 || !span_ok(n, c->hit_data, 32)) {
        return fail(c, "the hit file's attack table is outside it");
    }
    return 0;
}

/* ---------- putting it together ---------- */

static size_t align16(size_t v) { return (v + 15) & ~(size_t)15; }

/* The thrower owns its grip path. Use Kyosuke's own body as the reference
   for the two CvS2 throws, then let the host adjust for the victim's size. */
enum { GRIP_BYTES = 128 * 8, THROW_GRIPS = 16 };
static int build_grips(Ctx* c, uint8_t* dst) {
    const uint8_t* h = c->s->hit;
    size_t len = c->s->hit_size;
    uint32_t table = r32(h + 16);
    int source = c->source;
    int grips = c->vega ? 34 : source == SOURCE_MAKI ? MK_GRIPS : THROW_GRIPS;
    if (table < 0x40) return fail(c, "throw table is missing");
    if (!span_ok(len, table, (source + 1) * 4)) return fail(c, "throw table is short");
    uint32_t base = r32(h + table + source * 4);
    if (base < 0x40 || !span_ok(len, base, grips * 8)) return fail(c, "throw positions are short");
    for (int i = 0; i < grips; ++i) {
        const uint8_t* p = h + base + i * 8;
        uint8_t* d = dst + i * 8;
        w16(d, r16(p));
        w16(d + 2, r16(p + 2));
        d[4] = p[6] <= 20 ? p[6] : c->source != SOURCE_KYOSUKE ? 13 + (p[6] % 5) : 0;
        if (source == SOURCE_MAKI) d[4] = (uint8_t)maki_caught_pose(p[6]);
        d[5] = p[4] & 1;
        d[6] = p[5] ? 1 : 0;
        d[7] = p[7];
        uint8_t* reverse = d + grips * 8;
        memcpy(reverse, d, 8);
        w16(reverse, (unsigned)-(int16_t)r16(p));
        reverse[5] ^= 1;
    }
    return 0;
}

/* Commands consumed by em_script.c. The CPU chooses a sequence, never
   a slot or a move from the original cast. Mode 0 resets, events return. */
enum { CPU_LEVELS = 9, CPU_DICE = 32, CPU_EVENTS = 30, CPU_ANSWERS = 256, CPU_EXTRA = 256 };
/* Normal lists restart with 3. An event, including the rising response,
   must return with 8. Command 17 takes move, mash, punch/kick, strength, stick. */
static const uint8_t scripts[FC_COUNT][16] = {
    [FC_APPROACH]   = {1, 0, 68, 11, 0, 3},
    [FC_JAB]        = {11, 0, 3},
    [FC_KICK]       = {12, 1, 3},
    [FC_SHOT]       = {17, KY_SP_CUTTER, 0, 0, 2, 0, 4, 9, 3},
    [FC_RUSH]       = {17, KY_SP_GENEI, 0, 1, 2, 0, 3},
    [FC_HOP]        = {17, KY_SP_HOP, 0, 0, 0, 0, 3},
    [FC_ASSIST]     = {72, 4, 8, 3},
    [FC_CLOSE]      = {1, 0, 112, 3},
    [FC_BLOCK]      = {26, 12, 3},
    [FC_RISE]       = {17, KY_SP_UPPER, 0, 0, 0, 0, 3},
    [FC_COUNTER]    = {11, 0, 17, KY_SP_GENEI, 0, 1, 0, 0, 8},
    [FC_STEP]       = {2, 0, 36, 3},
    [FC_FOLLOW]     = {12, 0, 11, 1, 8},
    [FC_LAUNCH]     = {6, 11, 1, 7, 3},
    [FC_LOW]        = {6, 12, 0, 7, 3},
    [FC_HYPER_SHOT] = {17, KY_SP_SCUTTER, 0, 0, 2, 0, 3},
    [FC_HYPER_RISE] = {17, KY_SP_SUPPER, 0, 0, 2, 0, 3},
    [FC_HYPER_KICK] = {17, KY_SP_DGENEI, 0, 1, 2, 0, 3},
    [FC_FINISH]     = {17, KY_SP_GRAB, 0, 1, 2, 0, 3},
    [FC_TAG]        = {68, 4, 12, 3},
    [FC_WAIT]       = {4, 14, 3},
    [FC_ANTI_AIR]   = {17, KY_SP_UPPER, 0, 0, 0, 0, 8},
    [FC_DEFEND]     = {26, 12, 8},
    [FC_RETREAT]    = {2, 0, 36, 8},
};
enum { SCRIPT_COUNT = sizeof scripts / sizeof scripts[0] };

static size_t cpu_records(int part) {
    return part == P_CPU3 ? CPU_ANSWERS : part == P_CPU2 ? CPU_EVENTS : 1;
}

static size_t cpu_size(int part) {
    if (part == P_CPU4) return align16(CPU_EXTRA * 4 + 1);
    size_t lists = part <= P_CPU1 ? CPU_LEVELS * 4 + CPU_LEVELS * CPU_DICE : 4 * CPU_DICE;
    return align16(cpu_records(part) * 12 + CPU_DICE + lists + SCRIPT_COUNT * 4 + sizeof scripts);
}

static void build_cpu(uint8_t* dst, int part, int source) {
    if (part == P_CPU4) {
        for (int i = 0; i < CPU_EXTRA; ++i) w32(dst + i * 4, CPU_EXTRA * 4);
        dst[CPU_EXTRA * 4] = 8;
        return;
    }
    uint32_t count = (uint32_t)cpu_records(part);
    uint32_t rate = count * 12, sel = rate + CPU_DICE;
    uint32_t cmd = sel + (part <= P_CPU1 ? CPU_LEVELS * (4 + CPU_DICE) : 4 * CPU_DICE);
    for (uint32_t i = 0; i < count; ++i) {
        w32(dst + i * 12, rate);
        w32(dst + i * 12 + 4, sel + (part >= P_CPU2 ? (i % 4) * CPU_DICE : 0));
        w32(dst + i * 12 + 8, cmd);
    }
    for (int i = 0; i < CPU_DICE; ++i) dst[rate + i] = (uint8_t)(5 + i / 2);
    if (part <= P_CPU1) {
        static const uint8_t neutral[] = {FC_APPROACH, FC_SHOT, FC_KICK, FC_APPROACH, FC_RUSH, FC_JAB, FC_HOP, FC_ASSIST};
        for (int lv = 0; lv < CPU_LEVELS; ++lv) {
            uint32_t list = sel + CPU_LEVELS * 4 + lv * CPU_DICE;
            w32(dst + sel + lv * 4, list);
            for (int i = 0; i < CPU_DICE; ++i) {
                int choice = neutral[i % (lv < 3 ? 5 : 8)];
                if (lv == 8) choice = FC_CLOSE;  /* the engine's walk-only mode */
                dst[list + i] = (uint8_t)(part == P_CPU1 ? FC_FOLLOW : choice);
            }
        }
    } else {
        static const uint8_t responses[] = {FC_DEFEND, FC_ANTI_AIR, FC_COUNTER, FC_RETREAT};
        for (int i = 0; i < 4 * CPU_DICE; ++i)
            dst[sel + i] = i % CPU_DICE < 12 ? FC_DEFEND : responses[i / CPU_DICE];
    }
    uint32_t code = cmd + SCRIPT_COUNT * 4;
    for (int i = 0; i < SCRIPT_COUNT; ++i) w32(dst + cmd + i * 4, code + (uint32_t)(i * sizeof scripts[0]));
    memcpy(dst + code, scripts, sizeof scripts);
    if (source == SOURCE_YUN) {
        static const struct { uint8_t script, move, kick; } cmd_map[] = {
            {FC_SHOT, YN_DASH_PUNCH, 0}, {FC_RUSH, YN_SHOULDER, 0},
            {FC_HOP, YN_PALM, 0}, {FC_RISE, YN_UPKICKS, 1}, {FC_COUNTER, YN_SHOULDER, 0},
            {FC_HYPER_SHOT, YN_MAHA, 1}, {FC_HYPER_RISE, YN_RENGEKI, 0},
            {FC_HYPER_KICK, YN_RENGEKI, 0}, {FC_FINISH, YN_YOUHOU, 0}, {FC_ANTI_AIR, YN_UPKICKS, 1}
        };
        for (size_t i = 0; i < sizeof cmd_map / sizeof *cmd_map; ++i) {
            int script = cmd_map[i].script;
            uint8_t* command = dst + code + script * sizeof scripts[0] + (script == FC_COUNTER ? 2 : 0);
            command[1] = cmd_map[i].move;
            command[3] = cmd_map[i].kick;
        }
    }
    if (source == SOURCE_MAKI) maki_cpu_scripts((uint8_t (*)[16])(dst + code));
    if (source == SOURCE_VEGA) {
        static const uint8_t moves[] = {
            [FC_SHOT] = VG_SP_SKY, [FC_RUSH] = VG_SP_ROLL, [FC_HOP] = VG_SP_BARCELONA,
            [FC_RISE] = VG_SP_SCARLET, [FC_COUNTER] = VG_SP_ROLL,
            [FC_HYPER_SHOT] = VG_SP_IZUNA, [FC_HYPER_RISE] = VG_SP_MIRAGE,
            [FC_HYPER_KICK] = VG_SP_MIRAGE, [FC_FINISH] = VG_SP_BLOODY,
            [FC_ANTI_AIR] = VG_SP_SCARLET
        };
        for (size_t i = 0; i < sizeof moves; i++) {
            int m = moves[i];
            if (!m) continue;
            uint8_t* command = dst + code + i * sizeof scripts[0] + (i == FC_COUNTER ? 2 : 0);
            command[1] = (uint8_t)m;
            command[3] = m != VG_SP_SKY && m != VG_SP_ROLL && m != VG_SP_BLOODY;
        }
    }
}

static int pack_build(int source, const FighterSrc* src, uint8_t* out, size_t cap, FighterStats* stats,
                       char* err, size_t err_size) {
    Ctx* c = calloc(1, sizeof(*c));
    int rc = -1, i, j;
    size_t at = HEAD_SIZE, used = 0;
    uint32_t off[FIGHTER_PARTS];
    if (!c) {
        return -1;
    }
    int vega = source == SOURCE_VEGA;
    c->source = source;
    c->s = src;
    c->err = err;
    c->err_n = err_size;
    if (err && err_size) {
        err[0] = 0;
    }
    c->memo = calloc(MEMO_CAP, sizeof(Memo));
    c->an = calloc(1, AN_CAP);
    c->rows = calloc(ROW_CAP, ROW_SIZE);
    if (vega) c->vega = calloc(1, sizeof(*c->vega));
    if (!c->memo || !c->an || !c->rows || (vega && !c->vega)) {
        fail(c, "out of memory");
        goto done;
    }
    if (cap > FIGHTER_IMAGE_MAX) {
        cap = FIGHTER_IMAGE_MAX;
    }
    if (!src || !src->pak || !src->tbl || !src->hit || !out || cap < HEAD_SIZE ||
        src->pak_size < 0x20 + 0x600 || src->tbl_size < 0x40) {
        fail(c, "a file is too short");
        goto done;
    }
    c->cell_off = r32(src->pak);
    c->spr_off = r32(src->pak + 4);
    c->col_off = r32(src->pak + 8);
    if (c->cell_off < 12 || c->cell_off > c->spr_off || c->spr_off > c->col_off || c->col_off > src->pak_size) {
        fail(c, "the picture file's parts are not in order");
        goto done;
    }
    if (hit_prepare(c) < 0) {
        goto done;
    }
    stance_boxes(c);
    if (vega) vega_fixed(c);
    else if (source == SOURCE_YUN) yun_fixed(c);
    else if (source == SOURCE_MAKI) maki_fixed(c);
    else fixed_attacks(c);
    memset(out, 0, cap);
    if (conv_cells(c, out + at, cap - at, &used) < 0) {
        goto done;
    }
    off[P_CELLS] = (uint32_t)at;
    at = align16(at + used);
    if (at > cap || conv_sprites(c, out + at, cap - at, &used) < 0) {
        goto done;
    }
    if (source == SOURCE_YUN && (c->nspr != 868 || c->ncell != 4423)) {
        fail(c, "unexpected PL2C sprite or cell count");
        goto done;
    }
    if (source == SOURCE_MAKI && (c->nspr != MK_SPRITES || c->ncell != MK_CELLS)) {
        fail(c, "unexpected PL24 sprite or cell count");
        goto done;
    }
    if (conv_anim(c) < 0 || (vega && vega_sprites(c, out + at, cap - at, &used) < 0)) goto done;
    off[P_SPRITES] = (uint32_t)at;
    at = align16(at + used);
    if (at > cap || cap - at < (size_t)COLOUR_HW * 2 || conv_colours(c, out + at, cap - at, &used) < 0) {
        fail(c, "the colours do not fit");
        goto done;
    }
    off[P_COLOURS] = (uint32_t)at;
    at = align16(at + used);
    c->dmg_pct = 100;
    for (i = 0; i < ATT_NORMALS; i++) {
        if (source == SOURCE_YUN && (c->norm_src[i] <= 0 || c->norm_src[i] >= YN_BODY_ROWS)) {
            fail(c, "invalid PL2C normal %d", i);
            goto done;
        }
        if (source == SOURCE_MAKI && (c->norm_src[i] <= 0 || c->norm_src[i] >= MK_BODY_ROWS)) {
            fail(c, "invalid PL24 normal %d", i);
            goto done;
        }
        if (vega && (c->norm_src[i] <= 0 || c->norm_src[i] >= VG_HIT_ROWS)) {
            fail(c, "invalid PL08 normal %d", i);
            goto done;
        }
        if (c->norm_src[i] > 0 && span_ok(src->hit_size, c->hit_data + (size_t)c->norm_src[i] * 32, 32)) {
            uint8_t b[ATT_SIZE];
            att_build(c, b, c->hit_data, (unsigned)c->norm_src[i], i, 0);
            memcpy(c->att[i], b, ATT_SIZE);
            if (vega) att_build(c, c->vega->att[i], c->vega->hit_data, (unsigned)c->norm_src[i], i, 0);
        }
    }
    /* Added fighters keep a single, model-relative grip table. The common
       resolver in pl_dm.c dispatches by thrower before indexing the table. */
    {
        size_t need = GRIP_BYTES + align16(c->an_n) + (size_t)(c->nrow + 1) * ROW_SIZE +
                      BOX_BYTES + sizeof c->att * (vega ? 2u : 1u);
        for (i = P_CPU0; i <= P_CPU4; ++i) need += cpu_size(i);
        if (!span_ok(cap, at, need)) {
            fail(c, "the image would be %zu bytes, over the %zu there is room for", at + need, cap);
            goto done;
        }
    }
    off[P_CATCH] = (uint32_t)at;
    if (build_grips(c, out + at) < 0) goto done;
    at += GRIP_BYTES;
    off[P_EFPOS] = 0;
    off[P_ANIM] = (uint32_t)at;
    memcpy(out + at, c->an, c->an_n);
    at = align16(at + c->an_n);
    off[P_FRAMEBOX] = (uint32_t)at;
    memcpy(out + at, c->rows, (size_t)c->nrow * ROW_SIZE);
    at = align16(at + (size_t)c->nrow * ROW_SIZE + ROW_SIZE);
    off[P_BOXES] = (uint32_t)at;
    for (i = 0; i < BOX_COUNT; i++) {
        uint8_t* b = out + at + (size_t)i * 8;
        if (i < c->nbox || c->reserved[i]) {
            for (j = 0; j < 4; j++) {
                w16(b + j * 2, (unsigned)c->box[i][j] & 0xffff);
            }
        }
    }
    at += BOX_BYTES;
    off[P_ATTACK] = (uint32_t)at;
    memcpy(out + at, c->att, sizeof c->att);
    at += sizeof c->att;
    if (vega) {
        memcpy(out + at, c->vega->att, sizeof c->vega->att);
        at += sizeof c->vega->att;
    }
    for (i = P_CPU0; i <= P_CPU4; ++i) {
        off[i] = (uint32_t)at;
        build_cpu(out + at, i, source);
        at += cpu_size(i);
    }
    for (i = 0; i < FIGHTER_PARTS; i++) {
        w32(out + (size_t)i * 4, off[i]);
    }
    w32(out + MARK_OFS, vega ? MARK_VEGA : source == SOURCE_YUN ? MARK_YUN : source == SOURCE_MAKI ? MARK_MAKI : MARK_TAG);
    w32(out + MARK_OFS + 4, MARK_VERSION);
    if (stats) {
        stats->size = at;
        stats->cells = c->ncell;
        stats->sprites = c->nspr;
        stats->boxes = c->nbox;
        stats->box_rows = c->nrow;
        stats->frames = c->nframes;
        stats->chunks = c->nchunks;
    }
    if (fighter_pack_check(out, at, err, err_size) < 0) {
        goto done;
    }
    rc = 0;
done:
    if (rc < 0 && err && err_size && !err[0]) {
        snprintf(err, err_size, "the fighter could not be built");
    }
    free(c->vega);
    free(c->chead);
    free(c->memo);
    free(c->an);
    free(c->rows);
    free(c);
    return rc;
}

/* ---------- checking an image ---------- */

int kyosuke_pack_build(const FighterSrc* src, uint8_t* out, size_t cap,
                       FighterStats* stats, char* err, size_t err_size) {
    return pack_build(SOURCE_KYOSUKE, src, out, cap, stats, err, err_size);
}

int vega_pack_build(const FighterSrc* src, uint8_t* out, size_t cap,
                    FighterStats* stats, char* err, size_t err_size) {
    return pack_build(SOURCE_VEGA, src, out, cap, stats, err, err_size);
}

int yun_pack_build(const FighterSrc* src, uint8_t* out, size_t cap,
                   FighterStats* stats, char* err, size_t err_size) {
    return pack_build(SOURCE_YUN, src, out, cap, stats, err, err_size);
}

int maki_pack_build(const FighterSrc* src, uint8_t* out, size_t cap,
                    FighterStats* stats, char* err, size_t err_size) {
    return pack_build(SOURCE_MAKI, src, out, cap, stats, err, err_size);
}

int fighter_pack_is_image(const uint8_t* img, size_t size) {
    if (!img || size < HEAD_SIZE || r32(img + MARK_OFS + 4) != MARK_VERSION) return 0;
    uint32_t tag = r32(img + MARK_OFS);
    return tag == MARK_TAG || tag == MARK_VEGA || tag == MARK_YUN || tag == MARK_MAKI;
}

static int bad(char* err, size_t n, const char* fmt, ...) {
    va_list ap;
    if (err && n) {
        va_start(ap, fmt);
        vsnprintf(err, n, fmt, ap);
        va_end(ap);
    }
    return -1;
}

int fighter_pack_check(const uint8_t* img, size_t size, char* err, size_t err_size) {
    uint32_t off[FIGHTER_PARTS], len[FIGHTER_PARTS];
    int i, j, g, k, nspr, nrows;
    uint32_t grp[GROUPS], an_len, minent = 0xffffffffu;
    const uint8_t* an;
    if (size < HEAD_SIZE || size > FIGHTER_IMAGE_MAX) {
        return bad(err, err_size, "the image has a size of %zu", size);
    }
    for (i = 0; i < FIGHTER_PARTS; i++) {
        off[i] = r32(img + (size_t)i * 4);
        if (off[i] && (off[i] < HEAD_SIZE || off[i] >= size)) {
            return bad(err, err_size, "part %d lies outside the image", i);
        }
    }
    for (i = 0; i < FIGHTER_PARTS; i++) {
        uint32_t next = (uint32_t)size;
        len[i] = 0;
        if (!off[i]) {
            continue;
        }
        for (j = 0; j < FIGHTER_PARTS; j++) {
            if (off[j] > off[i] && off[j] < next) {
                next = off[j];
            }
        }
        len[i] = next - off[i];
    }
    for (i = 0; i < FIGHTER_PARTS; i++) {
        if (i != P_EFPOS && !off[i]) {
            return bad(err, err_size, "part %d is missing", i);
        }
    }
    int vega = r32(img + MARK_OFS) == MARK_VEGA;
    if (len[P_CATCH] < GRIP_BYTES || len[P_ATTACK] < ATT_ROWS * ATT_SIZE * (vega ? 2u : 1u)) {
        return bad(err, err_size, "a combat table is short");
    }
    for (i = P_CPU0; i <= P_CPU4; ++i) {
        if (len[i] < cpu_size(i)) return bad(err, err_size, "CPU table %d is short", i - P_CPU0);
    }
    if (len[P_SPRITES] < 4 || len[P_BOXES] < BOX_BYTES || len[P_FRAMEBOX] < ROW_SIZE || len[P_ANIM] < CHAR_OFS + GROUPS * 4) {
        return bad(err, err_size, "a part is too short");
    }
    nspr = (int)(r32(img + off[P_SPRITES]) / 4);
    int yun = r32(img + MARK_OFS) == MARK_YUN;
    int maki = r32(img + MARK_OFS) == MARK_MAKI;
    if (vega || yun || maki) {
        const uint8_t* table = img + off[P_SPRITES];
        if (yun && (nspr != 868 || r32(table) > len[P_SPRITES]))
            return bad(err, err_size, "invalid PL2C sprite count");
        if (maki && (nspr != MK_SPRITES || r32(table) > len[P_SPRITES]))
            return bad(err, err_size, "invalid PL24 sprite count");
        if (vega && (nspr <= VEGA_FIRST_POSE || (nspr - VEGA_FIRST_POSE) % VEGA_VARIANTS ||
            nspr > VEGA_FIRST_POSE + VG_POSES * VEGA_VARIANTS || r32(table) > len[P_SPRITES]))
            return bad(err, err_size, "invalid PL08 sprite count");
        for (i = 0; i < nspr; i++) {
            unsigned rel = r32(table + 4 * i);
            if (rel < r32(table) || !span_ok(len[P_SPRITES], rel, 2) ||
                !span_ok(len[P_SPRITES], rel, 2 + r16(table + rel) * 8u))
                return bad(err, err_size, "invalid %s sprite %d", yun ? "PL2C" : maki ? "PL24" : "PL08", i);
        }
    }
    nrows = (int)(len[P_FRAMEBOX] / ROW_SIZE);
    an = img + off[P_ANIM];
    an_len = len[P_ANIM];
    for (g = 0; g < GROUPS; g++) {
        grp[g] = r32(an + CHAR_OFS + (size_t)g * 4);
    }
    for (g = 0; g < GROUPS - 2; g++) {
        for (k = 0; k < 128 + SHOT_SPIN_EXTRA && span_ok(an_len, grp[g] + (size_t)k * 4, 4) && grp[g] + (uint32_t)k * 4 < grp[g + 1]; k++) {
            uint32_t e = r32(an + grp[g] + (size_t)k * 4);
            if (e && e < minent) {
                minent = e;
            }
        }
    }
    for (g = 0; g < GROUPS - 1; g++) {
        uint32_t nxt = g < GROUPS - 2 ? grp[g + 1] : minent;
        int cnt = 0;
        if (!grp[g] || grp[g] % 4 || !span_ok(an_len, grp[g], 4)) {
            return bad(err, err_size, "group %d is outside the animations", g);
        }
        for (k = 0; k < 128 + SHOT_SPIN_EXTRA; k++) {
            uint32_t e, o;
            int frames = 0, ended = 0;
            if (nxt && grp[g] + (uint32_t)k * 4 >= nxt) {
                break;
            }
            if (!span_ok(an_len, grp[g] + (size_t)k * 4, 4)) {
                break;
            }
            e = r32(an + grp[g] + (size_t)k * 4);
            cnt++;
            o = e;
            for (;;) {
                const uint8_t* f;
                int spr;
                unsigned box;
                if (o < CHAR_OFS + GROUPS * 4 || o % 4 || !span_ok(an_len, o, FRAME_SIZE)) {
                    return bad(err, err_size, "group %d entry %d runs outside the animations at %u", g, k, o);
                }
                f = an + o;
                spr = (int32_t)r32(f + 4);
                box = r16(f + 18);
                if (spr != -1 && (spr < 0 || spr >= nspr)) {
                    return bad(err, err_size, "group %d entry %d draws sprite %d, and there are %d", g, k, spr, nspr);
                }
                if (vega && spr >= VEGA_FIRST_POSE && (spr - VEGA_FIRST_POSE) % VEGA_VARIANTS)
                    return bad(err, err_size, "PL08 pose does not begin with both pieces");
                if (maki && !maki_light_valid(f[11]))
                    return bad(err, err_size, "group %d entry %d has invalid PL24 light 0x%02x", g, k, f[11]);
                if ((int)box >= nrows) {
                    return bad(err, err_size, "group %d entry %d uses frame box row %u, and there are %d", g, k, box, nrows);
                }
                frames++;
                if (f[3] & 0x80) {
                    uint32_t to;
                    if (!span_ok(an_len, o + FRAME_SIZE, 4)) {
                        return bad(err, err_size, "group %d entry %d has no word after its last frame", g, k);
                    }
                    to = r32(an + o + FRAME_SIZE);
                    if (to < CHAR_OFS + GROUPS * 4 || to % 4 || !span_ok(an_len, to, FRAME_SIZE)) {
                        return bad(err, err_size, "group %d entry %d goes on outside the animations", g, k);
                    }
                    ended = 1;
                    break;
                }
                if (frames > 500) {
                    break;
                }
                o += FRAME_SIZE;
            }
            if (!ended) {
                return bad(err, err_size, "group %d entry %d does not reach a last frame", g, k);
            }
        }
        if (!cnt) {
            return bad(err, err_size, "group %d has no animations", g);
        }
    }
    for (i = 0; i < nrows; i++) {
        const uint8_t* p = img + off[P_FRAMEBOX] + (size_t)i * ROW_SIZE;
        int alt = (int16_t)r16(p + 14);
        if (alt < 0 && -1 - alt >= nrows)
            return bad(err, err_size, "frame box row %d has a missing unarmed variant", i);
        for (j = 0; j < 7; j++) {
            unsigned v = r16(p + (size_t)j * 2);
            if (j == 1 && v & 0x8000) {
                v &= 0x1fff;
            }
            if (j == 2 || j == 3 || j == 4 || j == 5) {
                v &= 0x1fff;
            }
            if (v >= BOX_COUNT) {
                return bad(err, err_size, "frame box row %d names box %u", i, v);
            }
        }
    }
    return 0;
}
