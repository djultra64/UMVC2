/* The fighter converter on made-up files: the picture maths, the colours, the boxes, the rewritten animations, and what
   it does with files that are not what they should be. No game data is used. */
#include "fighter_pack.h"
#include "kyosuke_moves.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static uint32_t g32(const uint8_t* p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint32_t g16(const uint8_t* p) { return (uint32_t)(p[0] | p[1] << 8); }
static void p32(uint8_t* p, uint32_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8), p[2] = (uint8_t)(v >> 16), p[3] = (uint8_t)(v >> 24); }
static void p16(uint8_t* p, unsigned v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8); }

/* the layout of an MvC2 player data file */
enum { P_CELLS, P_SPRITES, P_COLOURS, P_CATCH, P_EFPOS, P_ANIM, P_FRAMEBOX, P_BOXES, P_ATTACK, P_CPU0 };
enum { CHAR_OFS = 0x100, GROUPS = 27, FRAME = 20 };

/* ---------- the made-up picture file: two cells, one sprite of two parts, the colours ---------- */
enum { PAK_CELLS = 0x20, PAK_SPRITES = 0x30, PAK_COLOURS = 0x50, PAK_SIZE = 0x50 + 0x600 };

static uint8_t* make_pak(size_t* size) {
    uint8_t* b = calloc(1, PAK_SIZE);
    p32(b, PAK_CELLS), p32(b + 4, PAK_SPRITES), p32(b + 8, PAK_COLOURS);
    /* cells: used 2x1 of 2x3, and 1x1 of 1x1 */
    p32(b + PAK_CELLS, 8), p32(b + PAK_CELLS + 4, 12);
    b[PAK_CELLS + 8] = 2, b[PAK_CELLS + 9] = 1, b[PAK_CELLS + 10] = 2, b[PAK_CELLS + 11] = 3;
    b[PAK_CELLS + 12] = 1, b[PAK_CELLS + 13] = 1, b[PAK_CELLS + 14] = 1, b[PAK_CELLS + 15] = 1;
    /* one sprite, two parts: the first flipped (0x4000) in the cell that is 3 tall, using 1 */
    p32(b + PAK_SPRITES, 4);
    p16(b + PAK_SPRITES + 4, 2);
    p16(b + PAK_SPRITES + 6 + 2, 10), p16(b + PAK_SPRITES + 6 + 4, 0x4000), p16(b + PAK_SPRITES + 6 + 6, 0);
    p16(b + PAK_SPRITES + 14 + 2, 5), p16(b + PAK_SPRITES + 14 + 4, 0), p16(b + PAK_SPRITES + 14 + 6, 1);
    /* colours: colour 0 line 0 holds known entries */
    p16(b + PAK_COLOURS + 2, 0x7fff);       /* white */
    p16(b + PAK_COLOURS + 4, 0x401f);       /* r 16, g 0, b 31 */
    p16(b + PAK_COLOURS + 6, 0x0000);
    p16(b + PAK_COLOURS, 0x7fff);           /* entry 0 is transparent whatever it holds */
    *size = PAK_SIZE;
    return b;
}

/* ---------- the made-up animation file ---------- */
static const int GROUP_N[4] = { 83, 49, 51, 32 };

typedef struct {
    uint8_t* b;
    size_t n;
} Buf;

static void frame(Buf* f, int timer, int flag, int no, int hit, int atck) {
    uint8_t* p = f->b + f->n;
    memset(p, 0, FRAME);
    p[0] = (uint8_t)timer, p[1] = (uint8_t)flag;
    p16(p + 4, (unsigned)no);
    p16(p + 6, 0xffff);                         /* no sound, as CvS2 says it */
    p[8] = (uint8_t)hit, p[9] = (uint8_t)atck;
    f->n += FRAME;
}

/* the shot table's entries, the effect table's, and where the sound of the own animation 3 is */
/* 41 shots: with more than 40 the converter adds the nine turns of entries 32 to 40 three more times, one for each hyper level's box set */
enum { SHOTS_N = 41, EFS_N = 1, OWN_SE = 12345, SHOT_SE = 300, EF_SE = 7 };

static uint8_t* make_tbl(size_t* size) {
    uint8_t* b = calloc(1, 0x4000);
    Buf f = { b, 0 };
    uint32_t at, tabs[4];
    int g, k;
    /* the group table at 0x40, the entry tables, then one animation for each entry */
    p32(b, 0x40);
    at = 0x50;
    for (g = 0; g < 4; g++) {
        tabs[g] = at;
        p32(b + 0x40 + (size_t)g * 4, at);
        at += (uint32_t)(GROUP_N[g] + 1) * 4;
    }
    p32(b + 8, at), at += (SHOTS_N + 1) * 4;           /* head word 2: the shots */
    p32(b + 12, at), at += (EFS_N + 1) * 4;            /* head word 3: the effects */
    f.n = at;
    for (k = 0; k < SHOTS_N; k++) {
        p32(b + g32(b + 8) + (size_t)k * 4, (uint32_t)f.n);
        frame(&f, 2, 0, 0, 1, 1);                       /* a frame with its attack box out */
        p16(b + f.n - FRAME + 6, SHOT_SE);
        frame(&f, 2, 0x40, 0, 1, 0);
    }
    for (k = 0; k < EFS_N; k++) {
        uint8_t* e = b + f.n;
        p32(b + g32(b + 12) + (size_t)k * 4, (uint32_t)f.n);
        memset(e, 0, 8);
        e[0] = 2, e[1] = 0x40, p16(e + 6, EF_SE);       /* eight bytes a frame */
        f.n += 8;
    }
    for (g = 0; g < 4; g++) {
        for (k = 0; k < GROUP_N[g]; k++) {
            p32(b + tabs[g] + (size_t)k * 4, (uint32_t)f.n);
            if (g == 2 && k == 0) {
                /* A long taunt with an accented pose in the middle. */
                for (int i = 0; i < 14; ++i)
                    frame(&f, i == 8 ? 16 : 8, i == 13 ? 0x40 : 0, 0, 1, 0);
            } else if (g == 2 && (k == 1 || k == 2)) {
                frame(&f, 3, 0, 0, 1, 0);
                b[f.n - FRAME + 16] = 7;                /* source grip */
                frame(&f, 4, 0x40, 0, 1, 0);
                b[f.n - FRAME + 2] = 9;                 /* parameter on release */
                b[f.n - FRAME + 3] = 1;                 /* release event */
            } else if (g == 2 && k == 3) {
                frame(&f, 4, 0, 0, 1, 1);               /* an own animation with a sound and an attack row */
                p16(b + f.n - FRAME + 6, OWN_SE);
                frame(&f, 4, 0x40, 0, 1, 0);
            } else if (g == 2 && k == 24) {
                for (int i = 0; i < 7; i++) {           /* the Lightning Upper's body: seven frames, a sound on the fourth */
                    frame(&f, 3, i == 6 ? 0x40 : 0, 0, 1, 0);
                    if (i == 3) {
                        p16(b + f.n - FRAME + 6, OWN_SE);
                    }
                }
            } else if (g == 2 && k == 40) {
                frame(&f, 2, 0, 0, 1, 0);               /* lift on the type event, then a separate finisher */
                b[f.n - FRAME + 3] = 1;
                frame(&f, 4, 0x40, 0, 1, 33);
            } else if (g == 2 && (k == 4 || k == 18 || k == 35 || k == 47 || k == 50)) {
                frame(&f, 4, 0, 0, 1, 1);               /* two hits with different rows: the first has more to come */
                frame(&f, 4, 0x40, 0, 1, 2);
            } else if (g == 3 && k == 9) {
                /* Standing MK has three startup poses before its active leg. */
                frame(&f, 3, 0, 0, 1, 0);
                frame(&f, 2, 0, 0, 1, 0);
                frame(&f, 2, 0, 0, 1, 0);
                frame(&f, 5, 0, 0, 1, 1);
                frame(&f, 4, 0x40, 0, 1, 0);
            } else if (g == 3) {
                frame(&f, k == 4 ? 5 : 3, 0, 0, 1, k == 4 ? 9 : 1);
                if (k == 22) p16(b + f.n - FRAME + 6, 0x1224);
                frame(&f, 2, 0x40, 0, 1, 0);
            } else if (g == 0 && k == 0) {
                uint32_t self = (uint32_t)f.n;  /* a loop back to its own start */
                frame(&f, 4, 0, 0, 1, 0);
                frame(&f, 4, 0x80, 0, 1, 0);
                p32(b + f.n, self);
                f.n += 4;
            } else if ((g == 0 && (k == 17 || k == 23 || k == 26 || k == 32)) || (g == 1 && k == 25)) {
                /* Finite recovery and a dash both have a final pose held by source code. */
                frame(&f, 2, 0, 0, 1, 0);
                frame(&f, -1, 0x40, 0, 1, 0);
            } else if (g == 0 && k == 36) {
                /* The entrance holds for the voice, moves quickly, then goes straight to stand. */
                frame(&f, 93, 0, 0, 1, 0);
                frame(&f, 5, 0, 0, 1, 0);
                frame(&f, 7, 0x80, 0, 1, 0);
                p32(b + f.n, g32(b + tabs[0]));
                f.n += 4;
            } else {
                frame(&f, 4, 0x40, 0, 1, 0);
            }
        }
    }
    *size = f.n;
    return b;
}

/* ---------- the made-up hit file ---------- */
enum { GRIP_TABLE = 0x540, GRIPS = 0x5e0, HIT_SIZE = GRIPS + 16 * 8, ROW1_POWER = 20, ROW2_POWER = 25, SET_TBL = 0x180, SETS = 5, SET_ROWS = 0x240 };
static int set_power(int set) { return ROW1_POWER + 10 * set; }   /* the power of row 1 of each box set */

static void box8(uint8_t* p, int x, int y, int lx, int ly) { p16(p, (unsigned)x & 0xffff), p16(p + 2, (unsigned)y & 0xffff), p16(p + 4, (unsigned)lx), p16(p + 6, (unsigned)ly); }

static uint8_t* make_hit(size_t* size) {
    uint8_t* b = calloc(1, HIT_SIZE);
    p32(b + 4, 0x40), p32(b + 8, 0x50), p32(b + 12, 0xc0);
    b[0x40 + 8 + 0] = 1, b[0x40 + 8 + 1] = 1;           /* frame box row 1: head 1, body 1 */
    p32(b + 0x50, 0x70), p32(b + 0x54, 0x88), p32(b + 0x58, 0xa0), p32(b + 0x5c, 0x500);
    box8(b + 0x70 + 8, -10, 80, 20, 30);                /* head row 1 */
    box8(b + 0x70 + 16, -1, -1, 0, 0);
    box8(b + 0x88 + 8, -12, 50, 24, 50);                /* body row 1 */
    box8(b + 0x88 + 16, -1, -1, 0, 0);
    box8(b + 0xa0 + 8, -1, -1, 0, 0);
    box8(b + 0x508, 2, 43, 23, 40);                   /* standing push box */
    box8(b + 0x510, -1, -1, 0, 0);                   /* other stances exercise defaults */
    box8(b + 0xc0 + 32, 5, 60, 40, 20);                 /* attack row 1 */
    b[0xc0 + 32 + 8] = ROW1_POWER;
    box8(b + 0xc0 + 64, 5, 60, 40, 20);                 /* attack row 2 */
    b[0xc0 + 64 + 8] = ROW2_POWER;
    box8(b + 0xc0 + 9 * 32, -55, 65, 24, 12);           /* first part of the vertical swing */
    box8(b + 0xc0 + 12 * 32, 5, 60, 40, 20);            /* attack row 12: the box the snapback strikes with */
    b[0xc0 + 12 * 32 + 8] = 7;
    b[0xc0 + 31 * 32 + 8] = 0x84;
    box8(b + 0xc0 + 33 * 32, 32, 54, 12, 16);
    b[0xc0 + 33 * 32 + 8] = 9;
    /* the box sets: the table, then a record of three offsets (frame boxes, body boxes, attack rows) for each; set 0 is the
       main one, the others have their own attack rows, whose row 1 is stronger the higher the set */
    p32(b + 0x1c, SET_TBL);
    for (int set = 0; set < SETS; set++) {
        uint32_t rec = SET_TBL + 0x20 + (uint32_t)set * 12, atk = set ? SET_ROWS + (uint32_t)set * 0x40 : 0xc0;
        p32(b + SET_TBL + (size_t)set * 4, rec);
        p32(b + rec, 0x40), p32(b + rec + 4, 0x70), p32(b + rec + 8, atk);
        if (set) {
            box8(b + atk + 32, 5, 60, 40, 20);
            b[atk + 32 + 8] = (uint8_t)set_power(set);
        }
    }
    p32(b + 16, GRIP_TABLE);
    p32(b + GRIP_TABLE + 0x25 * 4, GRIPS);
    uint8_t* grip = b + GRIPS + 7 * 8;
    p16(grip, 22), p16(grip + 2, 47);
    grip[4] = 1, grip[5] = 1, grip[6] = 3, grip[7] = 64;
    *size = HIT_SIZE;
    return b;
}

static int has_box(const uint8_t* boxes, int x, int w, int y, int h) {
    int i;
    for (i = 1; i < 240; i++) {
        const uint8_t* p = boxes + i * 8;
        if ((int16_t)g16(p) == x && (int16_t)g16(p + 2) == w && (int16_t)g16(p + 4) == y && (int16_t)g16(p + 6) == h) {
            return 1;
        }
    }
    return 0;
}

/* a walk of the built animations that does not share a line with fighter_pack_check */
static void walk(const uint8_t* img) {
    const uint8_t* an = img + g32(img + 4 * P_ANIM);
    int nspr = (int)(g32(img + g32(img + 4 * P_SPRITES)) / 4);
    int g, k;
    for (g = 0; g < GROUPS - 1; g++) {
        uint32_t tab = g32(an + CHAR_OFS + (size_t)g * 4);
        uint32_t end = g32(an + CHAR_OFS + (size_t)(g + 1) * 4);
        int n = (int)(end - tab) / 4;
        CHECK(end >= tab && n <= 160);
        for (k = 0; k < n; k++) {
            uint32_t o = g32(an + tab + (size_t)k * 4);
            int steps = 0, ended = 0;
            while (steps++ < 100) {
                const uint8_t* f = an + o;
                int32_t spr = (int32_t)g32(f + 4);
                CHECK(spr == -1 || (spr >= 0 && spr < nspr));
                if (f[3] & 0x80) {
                    ended = 1;
                    break;
                }
                o += FRAME;
            }
            CHECK(ended);
        }
    }
}

static int build(const FighterSrc* s, uint8_t* out, size_t cap, FighterStats* st, char* err) {
    return kyosuke_pack_build(s, out, cap, st, err, 160);
}

static const uint8_t* animation(const uint8_t* image, int group, int entry) {
    const uint8_t* an = image + g32(image + 4 * P_ANIM);
    return an + g32(an + g32(an + CHAR_OFS + group * 4) + entry * 4);
}

/* Walk every CPU choice reachable by difficulty, event and roll, including
   the last command in the last response table. Offsets are part-relative. */
static void check_cpu(const uint8_t* part, uint32_t size, int index) {
    static const int counts[] = {1, 1, 30, 256, 256};
    for (int record = 0; record < counts[index]; ++record) {
        if (index == 4) {
            uint32_t pos = g32(part + record * 4);
            CHECK(pos < size && part[pos] == 8);       /* return to the caller */
            continue;
        }
        const uint8_t* entry = part + record * 12;
        uint32_t rate = g32(entry), sel = g32(entry + 4), cmd = g32(entry + 8);
        CHECK(rate <= size - 32 && sel <= size - 36 && cmd <= size - 4);
        if (rate > size - 32 || sel > size - 36 || cmd > size - 4) return;
        for (int lv = 0; lv < (index < 2 ? 9 : 1); ++lv) {
            uint32_t dice = index < 2 ? g32(part + sel + lv * 4) : sel;
            CHECK(dice <= size - 32);
            if (dice > size - 32) return;
            for (int roll = 0; roll < 32; ++roll) {
                uint32_t slot = cmd + 4 * part[dice + roll];
                CHECK(slot <= size - 4);
                if (slot > size - 4) return;
                uint32_t script = g32(part + slot);
                CHECK(script <= size - 16 && part[script] != 0);
            }
        }
    }
}

/* All gameplay tables must exist without any other fighter files. */
static void check_profile(const uint8_t* image, size_t size) {
    const uint8_t* boxes = image + g32(image + 4 * P_FRAMEBOX);
    const uint8_t* idle = animation(image, 0, 0);
    const uint8_t* stand = boxes + 16 * g16(idle + 18);
    CHECK((int16_t)g16(stand + 2) < 0);       /* can initiate a throw */
    const uint8_t* physical = image + g32(image + 4 * P_BOXES);
    const uint8_t* reach = physical + 8 * (g16(stand + 2) & 0x1fff);
    CHECK((int16_t)g16(reach) < 0);            /* in front of the thrower */
    /* pl_push adds height, box_ck subtracts it. The two signs differ. */
    CHECK((int16_t)g16(physical + 8 * 252 + 4) == 43);
    CHECK((int16_t)g16(physical + 8 * 253 + 4) > 0);
    CHECK((int16_t)g16(reach + 4) < 0);
    CHECK((int16_t)g16(stand + 12) > 0);      /* can be thrown */
    const uint8_t* attacks = image + g32(image + 4 * P_ATTACK);
    const uint8_t* grip = image + g32(image + 4 * P_CATCH) + 7 * 8;
    const uint8_t* reverse = grip + 16 * 8;
    CHECK(g16(grip) == 22 && g16(grip + 2) == 47 && grip[4] == 3 && grip[5] == 1 && grip[7] == 64);
    CHECK((int16_t)g16(reverse) == -22 && !reverse[5] && reverse[6] == 1);
    for (int k = 0; k < 2; ++k) {
        const uint8_t* path = animation(image, 15, k);
        CHECK(g16(path + 16) == (k ? 7 : 23));
        CHECK(!path[1] && path[FRAME] == 9 && path[FRAME + 1] == 1);
    }
    CHECK(animation(image, 15, 2)[1] == 1);
    /* Crouching HP always uses the uppercut motion and a vertical, weight-independent launch. */
    const uint8_t* launch = attacks + 8 * 28;
    CHECK(KY_AT_LAUNCH == 8 && animation(image, 9, 2)[2] == 5);
    const uint8_t* swing = boxes + 16 * g16(animation(image, 9, 2) + 18);
    const uint8_t* low = physical + 8 * g16(swing);
    CHECK((int16_t)g16(low + 4) == -51 && g16(low + 6) == 26);
    CHECK(animation(image, 1, 0)[2] == 2 && animation(image, 1, 6)[2] == 4);
    CHECK(g16(animation(image, 11, 0) + 18) != g16(animation(image, 11, 3) + 18));
    CHECK(g16(animation(image, 12, 1) + 18) != g16(animation(image, 12, 4) + 18));
    CHECK(launch[0] == 13 && launch[1] == 0x41 && launch[5] == 10 && launch[6] == 24);
    CHECK(launch[8] == 0 && launch[9] == 11 && launch[18] == 0x44);
    static const uint8_t lift[] = {6, 1, 8, 6, 0, 8};
    static const uint8_t power[] = {4, 7, 12};
    for (int i = 12; i < 18; ++i) {
        const uint8_t* air = attacks + i * 28;
        int level = i % 3;
        CHECK(air[0] == power[level]);
        CHECK(air[1] == 0x40 && air[2] == 2 && air[5] == (level == 1 ? 11 : 10));
        CHECK(air[8] == (level == 2 ? 24 : 0) && air[9] == lift[i - 12]);
        CHECK(air[18] == (level == 2 ? 0x84 : 4));
    }
    CHECK(attacks[KY_AT_THROW_P * 28] == 34 && attacks[KY_AT_THROW_K * 28] == 33);
    CHECK(attacks[KY_AT_THROW_AIR * 28] == 32);
    /* A tag knocks the target away on its own arc, regardless of the incoming kick's speed. */
    const uint8_t* tag = attacks + KY_AT_TAG * 28;
    CHECK(tag[1] == (0x40 | 10) && tag[8] == 31 && tag[9] == 10);
    CHECK(tag[0] == 10 && tag[4] == 0 && tag[5] == 10 && tag[6] == 10 && tag[7] == 0);
    CHECK(tag[2] == 0x10 && tag[14] == 0 && tag[18] == (0x80 | 0x04 | 0x02));
    CHECK(attacks[KY_AT_SNAP * 28 + 1] == 12);
    for (int i = 0; i < 5; i++) {
        uint32_t at = g32(image + 4 * (P_CPU0 + i));
        uint32_t end = i == 4 ? (uint32_t)size : g32(image + 4 * (P_CPU0 + i + 1));
        CHECK(at && at < end && end <= size);
        if (at && at < end && end <= size) check_cpu(image + at, end - at, i);
    }
}

static uint32_t rnd(uint32_t* s) {
    *s ^= *s << 13, *s ^= *s >> 17, *s ^= *s << 5;
    return *s;
}

int main(void) {
    size_t pak_n, tbl_n, hit_n, i;
    uint8_t *pak = make_pak(&pak_n), *tbl = make_tbl(&tbl_n), *hit = make_hit(&hit_n);
    uint8_t* out = calloc(1, FIGHTER_IMAGE_MAX);
    FighterSrc src;
    FighterStats st;
    char err[160];
    uint32_t seed = 12345;

    src.pak = pak, src.pak_size = pak_n, src.tbl = tbl, src.tbl_size = tbl_n, src.hit = hit, src.hit_size = hit_n;
    CHECK(build(&src, out, FIGHTER_IMAGE_MAX, &st, err) == 0);
    if (failures) {
        printf("build said: %s\n", err);
        return 1;
    }
    CHECK(fighter_pack_is_image(out, st.size) && st.size < FIGHTER_IMAGE_MAX);
    CHECK(fighter_pack_check(out, st.size, err, sizeof err) == 0);
    CHECK(st.cells == 2 && st.sprites == 1 && st.frames > 0 && st.chunks > 0);
    CHECK(fighter_pack_slot_count() >= 80);
    CHECK(!fighter_pack_is_image(pak, pak_n));

    /* the cells: the used height becomes the full one, the sizes stay */
    {
        const uint8_t* cells = out + g32(out + 4 * P_CELLS);
        const uint8_t* c0 = cells + g32(cells), *c1 = cells + g32(cells + 4);
        CHECK(c0[0] == 2 && c0[1] == 3 && c0[2] == 2 && c0[3] == 3);
        CHECK(c1[0] == 1 && c1[1] == 1 && c1[2] == 1 && c1[3] == 1);
    }
    /* the sprite: flipped parts toggle the bit and the y follows the height that was not used: 10 + 16, then 5 - 16 */
    {
        const uint8_t* spr = out + g32(out + 4 * P_SPRITES);
        const uint8_t* s0 = spr + g32(spr);
        CHECK(g16(s0) == 2);
        CHECK((int16_t)g16(s0 + 2 + 2) == 26 && g16(s0 + 2 + 4) == 0x0000);
        CHECK((int16_t)g16(s0 + 2 + 8 + 2) == -11 && g16(s0 + 2 + 8 + 4) == 0x4000);
    }
    /* the colours: 1555 to 4444, entry 0 clear, the flash sets and the effect colours present */
    {
        const uint8_t* col = out + g32(out + 4 * P_COLOURS);
        CHECK(g16(col) == 0 && g16(col + 2) == 0xffff && g16(col + 4) == 0xf80f && g16(col + 6) == 0xf000);
        CHECK(g16(col + 2 * 0x300 + 2) >> 12 == 0xf);
    }
    /* the boxes: converted with the y turned over, preserving the source body and attack */
    {
        const uint8_t* boxes = out + g32(out + 4 * P_BOXES);
        CHECK(has_box(boxes, -10, 20, -80, 30));
        CHECK(has_box(boxes, -12, 24, -50, 50));
        CHECK(has_box(boxes, 5, 40, -60, 20));
        CHECK(g16(boxes) == 0 && g16(boxes + 2) == 0);
    }
    /* The first active frame of each source normal supplies its power. */
    CHECK(out[g32(out + 4 * P_ATTACK)] == ROW1_POWER);
    CHECK(g32(out + 4 * P_EFPOS) == 0);
    {
        const uint8_t* an = out + g32(out + 4 * P_ANIM);
        uint32_t tab, e, o;
        const uint8_t* f;
        int steps;
        /* stand loops on its own first frame */
        tab = g32(an + CHAR_OFS);
        e = g32(an + tab);
        for (o = e, steps = 0; steps < 10 && !(an[o + 3] & 0x80); o += FRAME, steps++) {
        }
        CHECK(steps == 1 && g32(an + o + FRAME) == e);
        CHECK(an[e + 2] == 4 && an[e + FRAME + 2] == 4);
        /* Changing the load slot's timing must never stretch the entrance or drop a pose. */
        tab = g32(an + CHAR_OFS + 18 * 4);
        f = an + g32(an + tab);
        CHECK(f[2] == 93 && f[FRAME + 2] == 5 && f[2 * FRAME + 2] == 7);
        CHECK(!f[3] && !f[FRAME + 3] && (f[2 * FRAME + 3] & 0x80));
        CHECK(g32(f + 3 * FRAME) == e);
        /* Returning to stand cannot wait 255 ticks for a source-only sentinel. */
        const int recovery[][2] = {{1, 3}, {1, 4}, {1, 5}, {5, 2}, {5, 6}, {17, 0}};
        for (size_t i = 0; i < sizeof recovery / sizeof recovery[0]; ++i) {
            tab = g32(an + CHAR_OFS + 4 * recovery[i][0]);
            f = an + g32(an + tab + 4 * recovery[i][1]);
            CHECK(f[2] == 2 && f[FRAME + 2] == 1 && (f[FRAME + 3] & 0x80));
        }
        /* Extending standing MK must not shorten its startup to a super-jump normal's. */
        f = animation(out, 8, 1);
        CHECK(f[2] == 3 && f[FRAME + 2] == 2 && f[2 * FRAME + 2] == 2);
        CHECK(f[3 * FRAME + 2] == 5 && f[4 * FRAME + 2] == 4);
        /* Only the tag holds the kick active through the descent. */
        f = animation(out, 20, 8);
        CHECK(f[10] == 0x80 && f[2] >= 24 && f[FRAME + 10] == 0x40);
        CHECK(f[12] == 0x25 && f[14] == 0x10);  /* swing only, incoming tag has its own voice */
        CHECK(animation(out, 12, 1)[14] == 0x12 && animation(out, 12, 4)[14] == 0x12);
        CHECK(animation(out, 12, 1)[2] == 3);
        /* The same source landing plays longer after a tag than after a jump. */
        f = animation(out, 20, 9);
        CHECK(f[2] > 0 && f[FRAME + 2] > 0 && f[2] + f[FRAME + 2] == 40);
        CHECK((f[FRAME + 3] & 0x80) && !f[10] && !f[FRAME + 10]);
        /* A reserve must finish the gesture before the engine sends it offscreen.
           Retiming the shared source must not shorten either manual taunt. */
        f = animation(out, 24, 4);
        int ticks = 0;
        for (int i = 0; i < 14; ++i, f += FRAME) {
            CHECK(f[2] > 0 && !f[10] && !f[15]);
            CHECK(animation(out, 20, 6)[i * FRAME + 2] == (i == 8 ? 16 : 8));
            CHECK(animation(out, 21, 0)[i * FRAME + 2] == (i == 8 ? 16 : 8));
            if (i == 8) CHECK(f[2] >= 5);
            ticks += f[2];
            CHECK(!!(f[3] & 0x80) == (i == 13));
            if (f[3] & 0x80) break;
        }
        CHECK(ticks == 40);
        /* The dash is explicitly held by its movement routine. */
        f = an + g32(an + g32(an + CHAR_OFS + 2 * 4));
        CHECK(f[FRAME + 2] == 255);
        /* a far light punch: the active frame carries the attack phase to its last hit frame, then the recovery */
        tab = g32(an + CHAR_OFS + 7 * 4);
        f = an + g32(an + tab);
        CHECK(f[10] == 0x80 && f[FRAME + 10] == 0x40 && (f[FRAME + 3] & 0x80) && !(f[3] & 0x80));
        CHECK(f[2] == 3 && f[FRAME + 2] == 2);
        CHECK(g32(f + 4) == 0);
        /* it never asks for a sound */
        CHECK(f[12] == 0 && f[FRAME + 12] == 0);
        /* his own animations, group 21: entry 3 has a sound (stored plus one, low byte and high byte), an attack row of its own
           with the CvS2 power, and the attack phase on its first frame */
        {
            const uint8_t* att = out + g32(out + 4 * P_ATTACK);
            tab = g32(an + CHAR_OFS + 21 * 4);
            f = an + g32(an + tab + 3 * 4);
            CHECK(f[12] == ((OWN_SE + 1) & 0xff) && f[14] == ((OWN_SE + 1) >> 8));
            CHECK(f[FRAME + 12] == 0 && f[FRAME + 14] == 0);
            CHECK(f[10] == 0x80 && f[FRAME + 10] == 0x40);
            CHECK(f[15] >= 18 && f[15] < 128 && att[f[15] * 0x1c] == ROW1_POWER);
            CHECK(g32(an + tab + 50 * 4) != 0);                 /* all 51 are there */
            /* the snapback is one more, after them: the Upper's frames with no sound and no row of its own, and a strike (an
               attack box) on frames 4 to 6 only */
            {
                const uint8_t* rows = out + g32(out + 4 * P_FRAMEBOX);
                CHECK(g32(an + tab + 51 * 4) != 0 && g32(an + tab + 51 * 4) != g32(an + tab + 24 * 4));
                f = an + g32(an + tab + 51 * 4);
                for (int i = 0; i < 7; i++) {
                    const uint8_t* q = f + (size_t)i * FRAME;
                    int box0 = (int16_t)(rows[(size_t)(q[18] | q[19] << 8) * 16] | rows[(size_t)(q[18] | q[19] << 8) * 16 + 1] << 8);
                    CHECK(q[12] == 0 && q[14] == 0 && q[15] == 0);
                    CHECK((box0 != 0) == (i >= 4));
                }
                f = an + g32(an + tab + 24 * 4);
                CHECK(f[3 * FRAME + 12] == ((OWN_SE + 1) & 0xff));       /* the Upper itself keeps its sound */
            }
            /* the effects, group 22: eight-byte frames come out as full ones, with their sound */
            tab = g32(an + CHAR_OFS + 22 * 4);
            f = an + g32(an + tab);
            CHECK(f[2] == 2 && f[12] == EF_SE + 1 && f[14] == 0 && (f[3] & 0x80));
            /* the shots, group 23: the frame with the attack box out hits and carries its row */
            tab = g32(an + CHAR_OFS + 23 * 4);
            f = an + g32(an + tab);
            CHECK(f[12] == ((SHOT_SE + 1) & 0xff) && f[14] == ((SHOT_SE + 1) >> 8));
            CHECK(f[10] == 0x80 && f[15] >= 18 && att[f[15] * 0x1c] == ROW1_POWER);
            /* The held sequence has its own lift and finish, with no damage from the load slot.
               The last strike keeps a contact box outside the regular hit list. */
            f = an + g32(an + g32(an + CHAR_OFS + 21 * 4) + 40 * 4);
            CHECK(f[15] && att[f[15] * 0x1c] == 4 && att[f[15] * 0x1c + 2] == 0x20);
            CHECK(f[FRAME + 15] && att[f[FRAME + 15] * 0x1c] == 36 && g16(f + FRAME + 16) > 0);
            CHECK(!g16(out + g32(out + 4 * P_FRAMEBOX) + 16 * g16(f + FRAME + 18)));
            for (int i = 13; i <= 15; i++) {
                f = an + g32(an + tab + i * 4);
                CHECK(g16(f + 16) == 1 && f[15] && att[f[15] * 0x1c + 2] == 0x20);
            }
            /* the cutter's nine turns read box set 0; the copies after the 41 entries read sets 2 to 4, nine for each, and
               a hyper's fan (here 19 to 21 and the copies) is scaled to 92 percent of the row's power */
            for (int i = 0; i < 9; i++) {
                f = an + g32(an + tab + (size_t)(32 + i) * 4);
                CHECK(f[15] >= 18 && att[f[15] * 0x1c] == set_power(0));
                for (int lv = 0; lv < 3; lv++) {
                    f = an + g32(an + tab + (size_t)(SHOTS_N + 9 * lv + i) * 4);
                    CHECK(f[15] >= 18 && att[f[15] * 0x1c] == set_power(2 + lv) * 92 / 100);
                    CHECK(f[10] == 0x80);
                }
            }
            for (int lv = 0; lv < 3; lv++) {
                f = an + g32(an + tab + (size_t)(19 + lv) * 4);
                CHECK(att[f[15] * 0x1c] == set_power(2 + lv) * 92 / 100);
            }
            CHECK(g32(an + tab + (size_t)(SHOTS_N + 26) * 4) != 0);      /* the last of the 27 copies is there */
            /* the air cutter (entry 3) is of the row's own power, not a level 3 hyper's three times; the pillar (entries 9 to 11)
               is scaled to 120 percent and its blows leave the opponent in place, with no knock-back strength */
            f = an + g32(an + tab + 3 * 4);
            CHECK(f[15] >= 18 && att[f[15] * 0x1c] == set_power(0));
            f = an + g32(an + tab + 10 * 4);
            CHECK(f[15] >= 18 && att[f[15] * 0x1c] == set_power(1) * 120 / 100 && att[f[15] * 0x1c + 9] == 0);
            CHECK(att[f[15] * 0x1c + 5] == 6);
            /* An intermediate hit must stagger without the finisher's knockback. */
            tab = g32(an + CHAR_OFS + 21 * 4);
            f = an + g32(an + tab + 4 * 4);
            CHECK(f[15] >= 18 && f[FRAME + 15] >= 18 && f[15] != f[FRAME + 15]);
            CHECK(att[f[15] * 0x1c] == ROW1_POWER && att[f[FRAME + 15] * 0x1c] == ROW2_POWER);
            CHECK(att[f[15] * 0x1c + 5] == 6 && att[f[15] * 0x1c + 2] == 0x10);
            CHECK(att[f[15] * 0x1c + 9] == 0 && att[f[FRAME + 15] * 0x1c + 9] > 0);
            /* Genei and Double Genei have their own reactions. The two source contacts must stay
               distinct even if their scaled damage happens to match. */
            for (int air = 0; air < 2; air++) {
                for (int hyper = 0; hyper < 2; hyper++) {
                    int k = hyper ? (air ? 50 : 35) : (air ? 47 : 18);
                    f = an + g32(an + tab + k * 4);
                    const uint8_t* first = att + f[15] * 0x1c;
                    const uint8_t* last = att + f[FRAME + 15] * 0x1c;
                    CHECK(g16(f + 16) == 1 && g16(f + FRAME + 16) == 2);
                    CHECK(first[1] == 19 && first[2] == (hyper ? 0x20 : 0x10) && first[9] == 0);
                    CHECK(last[1] == (hyper ? 19 : 0x81) && last[2] == first[2]);
                    CHECK(!(first[18] & 0x80) && (last[18] & 0x80) == (air && !hyper ? 0x80 : 0));
                    CHECK(first[16] == 0 && last[16] == 0);
                    const uint8_t* boxes = out + g32(out + 4 * P_FRAMEBOX);
                    const uint8_t* from = boxes + 16 * g16(f + 18);
                    const uint8_t* to = boxes + 16 * g16(f + FRAME + 18);
                    CHECK(!g16(from + 2) && g16(to + 2) == g16(from));
                }
            }
            /* Only the last contact of the kick's projectile can launch. */
            tab = g32(an + CHAR_OFS + 23 * 4);
            f = an + g32(an + tab + 18 * 4);
            CHECK(f[15] && att[f[15] * 0x1c + 1] == 19);
            CHECK(g16(f + 16) > 0 && g16(f + 16) < 128 && att[g16(f + 16) * 0x1c + 1] == 0x81);
            CHECK(!g16(f + FRAME + 16) && !f[FRAME + 15]);
        }
    }
    walk(out);
    check_profile(out, st.size);

    /* Kyosuke requires the grip path for both ground throws. */
    p32(hit + 16, 0);
    CHECK(build(&src, out, FIGHTER_IMAGE_MAX, NULL, err) == -1 && strstr(err, "throw"));
    p32(hit + 16, GRIP_TABLE);
    p32(hit + GRIP_TABLE + 0x25 * 4, 0);
    CHECK(build(&src, out, FIGHTER_IMAGE_MAX, NULL, err) == -1 && strstr(err, "throw"));
    p32(hit + GRIP_TABLE + 0x25 * 4, GRIPS);

    /* too little room, and files that are too short */
    CHECK(build(&src, out, st.size - 1, NULL, err) == -1 && err[0]);
    {
        FighterSrc s = src;
        s.pak_size = 0x100;
        CHECK(build(&s, out, FIGHTER_IMAGE_MAX, NULL, err) == -1);
        s = src, s.tbl_size = 0x20;
        CHECK(build(&s, out, FIGHTER_IMAGE_MAX, NULL, err) == -1);
        s = src, s.hit_size = 0x10;
        CHECK(build(&s, out, FIGHTER_IMAGE_MAX, NULL, err) == -1);
    }
    /* a cell with no size, a sprite naming a cell that is not there, a group table off the file */
    {
        uint8_t* bad = malloc(pak_n);
        FighterSrc s = src;
        memcpy(bad, pak, pak_n);
        bad[PAK_CELLS + 10] = 0;
        s.pak = bad;
        CHECK(build(&s, out, FIGHTER_IMAGE_MAX, NULL, err) == -1 && strstr(err, "cell"));
        memcpy(bad, pak, pak_n);
        p16(bad + PAK_SPRITES + 6 + 6, 9);
        CHECK(build(&s, out, FIGHTER_IMAGE_MAX, NULL, err) == -1);
        free(bad);
        bad = malloc(tbl_n);
        memcpy(bad, tbl, tbl_n);
        p32(bad, 0xfffffff0u);
        s = src, s.tbl = bad;
        CHECK(build(&s, out, FIGHTER_IMAGE_MAX, NULL, err) == -1);
        free(bad);
    }
    /* An invalid contact must never become attack zero, the standing light punch. */
    {
        FighterSrc s = src;
        uint8_t* bad = malloc(tbl_n);
        memcpy(bad, tbl, tbl_n);
        uint32_t move = g32(bad + g32(bad + 0x40 + 2 * 4) + 35 * 4);
        bad[move + 9] = 255;
        s.tbl = bad;
        CHECK(build(&s, out, FIGHTER_IMAGE_MAX, NULL, err) == -1 && strstr(err, "attack row"));
        free(bad);
    }
    /* an animation that never ends before the file does */
    {
        uint8_t* bad = malloc(tbl_n);
        FighterSrc s = src;
        uint32_t e;
        memcpy(bad, tbl, tbl_n);
        e = g32(bad + g32(bad + 0x40 + 3 * 4) + 4);     /* the far light punch's source: group 3, number 1 */
        memset(bad + e + FRAME, 0, tbl_n - e - FRAME);
        s.tbl = bad;
        CHECK(build(&s, out, FIGHTER_IMAGE_MAX, NULL, err) == -1 && err[0]);
        free(bad);
    }
    /* every file cut short at every length: never beyond it, never a image that does not check */
    for (i = 0; i < tbl_n; i += 97) {
        FighterSrc s = src;
        int rc;
        uint8_t* cut = malloc(i ? i : 1);
        memcpy(cut, tbl, i);
        s.tbl = cut, s.tbl_size = i;
        rc = build(&s, out, FIGHTER_IMAGE_MAX, &st, err);
        CHECK(rc == -1 || fighter_pack_check(out, st.size, err, sizeof err) == 0);
        free(cut);
    }
    for (i = 0; i < pak_n; i += 29) {
        FighterSrc s = src;
        int rc;
        uint8_t* cut = malloc(i ? i : 1);
        memcpy(cut, pak, i);
        s.pak = cut, s.pak_size = i;
        rc = build(&s, out, FIGHTER_IMAGE_MAX, &st, err);
        CHECK(rc == -1 || fighter_pack_check(out, st.size, err, sizeof err) == 0);
        free(cut);
    }
    for (i = 0; i < hit_n; i += 7) {
        FighterSrc s = src;
        int rc;
        uint8_t* cut = malloc(i ? i : 1);
        memcpy(cut, hit, i);
        s.hit = cut, s.hit_size = i;
        rc = build(&s, out, FIGHTER_IMAGE_MAX, &st, err);
        CHECK(rc == -1 || fighter_pack_check(out, st.size, err, sizeof err) == 0);
        free(cut);
    }
    /* flipped bytes everywhere in the three files */
    for (i = 0; i < 1500; i++) {
        FighterSrc s = src;
        uint8_t* cp[3];
        const uint8_t* orig[3] = { pak, tbl, hit };
        size_t len[3] = { pak_n, tbl_n, hit_n };
        int which = (int)(rnd(&seed) % 3), n, rc;
        for (n = 0; n < 3; n++) {
            cp[n] = malloc(len[n]);
            memcpy(cp[n], orig[n], len[n]);
        }
        for (n = (int)(rnd(&seed) % 4) + 1; n > 0; n--) {
            cp[which][rnd(&seed) % len[which]] = (uint8_t)rnd(&seed);
        }
        s.pak = cp[0], s.tbl = cp[1], s.hit = cp[2];
        rc = build(&s, out, FIGHTER_IMAGE_MAX, &st, err);
        CHECK(rc == -1 || fighter_pack_check(out, st.size, err, sizeof err) == 0);
        for (n = 0; n < 3; n++) {
            free(cp[n]);
        }
    }

    /* the check on an image from outside: garbage, cut-short images, damaged tables */
    CHECK(build(&src, out, FIGHTER_IMAGE_MAX, &st, err) == 0);
    {
        size_t last = g32(out + 4 * 13);
        uint8_t* img = malloc(st.size);
        memcpy(img, out, st.size);
        CHECK(fighter_pack_check(img, 10, err, sizeof err) == -1);
        for (i = 0; i < last; i += 211) {
            CHECK(fighter_pack_check(img, i, err, sizeof err) == -1);
        }
        p32(img + 4 * P_ANIM, (uint32_t)st.size + 8);
        CHECK(fighter_pack_check(img, st.size, err, sizeof err) == -1);
        memcpy(img, out, st.size);
        {
            uint8_t* an = img + g32(img + 4 * P_ANIM);
            p32(an + CHAR_OFS + 4 * 5, 0x7fffff00u);
            CHECK(fighter_pack_check(img, st.size, err, sizeof err) == -1);
        }
        memcpy(img, out, st.size);
        {
            uint8_t* an = img + g32(img + 4 * P_ANIM);
            uint32_t tab = g32(an + CHAR_OFS), e = g32(an + tab);
            p32(an + e + 4, 5000);              /* a sprite that does not exist */
            CHECK(fighter_pack_check(img, st.size, err, sizeof err) == -1 && strstr(err, "sprite"));
        }
        memcpy(img, out, st.size);
        {
            uint8_t* an = img + g32(img + 4 * P_ANIM);
            uint32_t tab = g32(an + CHAR_OFS + 4 * 7), e = g32(an + tab);
            size_t room = g32(img + 4 * P_FRAMEBOX) - g32(img + 4 * P_ANIM);
            memset(an + e, 0, room - e);        /* nothing ends the animation, to the end of the data */
            CHECK(fighter_pack_check(img, st.size, err, sizeof err) == -1);
        }
        for (i = 0; i < 3000; i++) {
            size_t at = rnd(&seed) % st.size;
            memcpy(img, out, st.size);
            img[at] = (uint8_t)rnd(&seed);
            img[rnd(&seed) % st.size] = (uint8_t)rnd(&seed);
            (void)fighter_pack_check(img, st.size, err, sizeof err);
        }
        free(img);
    }
    {
        uint8_t junk[256];
        for (i = 0; i < sizeof junk; i++) {
            junk[i] = (uint8_t)rnd(&seed);
        }
        CHECK(fighter_pack_check(junk, sizeof junk, err, sizeof err) == -1);
        CHECK(!fighter_pack_is_image(junk, sizeof junk));
        CHECK(!fighter_pack_is_image(junk, 8));
    }

    free(pak), free(tbl), free(hit), free(out);
    if (failures) {
        printf("%d failures\n", failures);
        return 1;
    }
    printf("fighter_pack ok\n");
    return 0;
}
