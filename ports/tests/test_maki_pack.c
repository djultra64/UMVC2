/* Exercise bounds without a disc. Set MVC2_TEST_CVS2_REAL to a PL24
   extraction or the managed fighters folder to check the full image. */
#include "fighter_pack.h"
#include "maki_moves.h"
#include "maki_cpu.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { FRAME = 20, SPRITES = 640, CELLS = 3467 };

static unsigned u16(const uint8_t* p) { return p[0] | (unsigned)p[1] << 8; }
static int s16(const uint8_t* p) { return (int16_t)u16(p); }
static unsigned u32(const uint8_t* p) { return u16(p) | u16(p + 2) << 16; }
static void write32(uint8_t* p, unsigned v) {
    for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8 * i));
}

static uint8_t* read_file(const char* dir, const char* name, size_t* size) {
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    FILE* f = fopen(path, "rb");
    if (!f) {
        snprintf(path, sizeof path, "%s/cvs2_%s", dir, name);
        f = fopen(path, "rb");
    }
    if (!f) return NULL;
    assert(!fseek(f, 0, SEEK_END));
    long n = ftell(f);
    assert(n > 0 && n < 2000000);
    rewind(f);
    uint8_t* data = malloc((size_t)n);
    assert(data && fread(data, 1, (size_t)n, f) == (size_t)n);
    fclose(f);
    *size = (size_t)n;
    return data;
}

static uint8_t* anim(uint8_t* out, int group, int slot) {
    uint8_t* a = out + u32(out + 20);
    unsigned offset = u32(a + 0x100 + 4 * group);
    return a + u32(a + offset + 4 * slot);
}

static unsigned length(const uint8_t* out, unsigned g) {
    const uint8_t* p = out + u32(out + 20) + 0x100 + 4 * g;
    return (u32(p + 4) - u32(p)) / 4;
}

/* The ticks of an animation up to its end, or up to its last active frame. */
static int ticks(const uint8_t* f, int active) {
    int n = 0, upto = 0;
    for (;; f += FRAME) {
        n += f[2];
        if (f[10] == 0x80) upto = n;
        if (f[3] & 0x80) return active ? upto : n;
    }
}

static uint8_t* boxes(uint8_t* out, const uint8_t* frame) {
    return out + u32(out + 24) + u16(frame + 18) * 16;
}

static const uint8_t* box(const uint8_t* out, unsigned id) { return out + u32(out + 28) + (id & 0x1fff) * 8; }

static void rejected(FighterSrc src, uint8_t* out, size_t cap) {
    FighterStats st;
    char err[160] = {0};
    assert(maki_pack_build(&src, out, cap, &st, err, sizeof err) < 0 && err[0]);
}

/* The box of PL24's attack row, as the image must hold it. */
static void same_box(const uint8_t* out, unsigned id, const uint8_t* hit, int row) {
    const uint8_t *b = box(out, id), *p = hit + u32(hit + 12) + row * 32;
    assert(s16(b) == s16(p) && s16(b + 2) == s16(p + 4) && s16(b + 4) == -s16(p + 2) && s16(b + 6) == s16(p + 6));
}

static uint32_t source_entry(const uint8_t* tbl, int table, int k) {
    unsigned at = table < 0 ? u32(tbl + 12) : u32(tbl + u32(tbl) + table * 4);
    return u32(tbl + at + 4 * k);
}

/* Every frame of her own table against the disc's: picture, time, sound,
   light, attack, grip and body boxes. Returns the frames seen. */
static int own_frames(uint8_t* out, const uint8_t* tbl, const uint8_t* hit, int* lights) {
    int count = 0;
    for (int k = 0; k < MK_OWN_COUNT; ++k) {
        const uint8_t* p = tbl + source_entry(tbl, 2, k);
        uint8_t* f = anim(out, 21, k);
        for (;; p += FRAME, f += FRAME) {
            int timer = (int8_t)p[0], end = (p[1] & 0xc0) != 0;
            assert(s16(p + 4) == (int32_t)u32(f + 4) && p[2] == f[0] && p[3] == f[1]);
            assert(f[2] == (timer < 0 ? 255 : timer ? timer : end) && end == (f[3] == 0x80));
            assert(((u16(p + 6) + 1) & 0xffff) == (f[12] | (unsigned)f[14] << 8));
            assert(f[15] == (p[9] ? MK_AT_BODY + p[9] : 0));
            assert(maki_row(u16(f + 16)) == p[9] && maki_grip(u16(f + 16)) == p[16]);
            assert(f[11] == (p[19] ? p[19] | MK_LIGHT_BEHIND : p[18]));
            *lights += f[11] != 0;
            uint8_t* v = boxes(out, f);
            int grab = (u16(v + 2) & 0x8000) != 0;
            assert(!grab || !u16(v));
            if (p[9] && !grab && u32(hit + u32(hit + 12) + p[9] * 32 + 4)) same_box(out, u16(v), hit, p[9]);
            const uint8_t* fb = hit + u32(hit + 4) + p[8] * 8;
            for (int t = 0; t < 3; ++t) {
                const uint8_t* q = hit + u32(hit + u32(hit + 8) + t * 4) + fb[t] * 8;
                const uint8_t* b = box(out, u16(v + 4 + t * 2));
                if (!fb[t] || s16(q + 4) <= 0 || s16(q + 6) <= 0) { assert(!u16(v + 4 + t * 2)); continue; }
                assert(s16(b) == s16(q) && s16(b + 4) == -s16(q + 2) && s16(b + 2) == s16(q + 4) && s16(b + 6) == s16(q + 6));
            }
            ++count;
            if (end) break;
        }
    }
    return count;
}

static void grab(uint8_t* out, const uint8_t* hit, int g, int k, int frame, int row) {
    uint8_t* f = anim(out, g, k) + frame * FRAME;
    uint8_t* v = boxes(out, f);
    assert(!u16(v) && (u16(v + 2) & 0x8000));
    same_box(out, u16(v + 2), hit, row);
    /* and not on the frame before it */
    assert(!frame || !u16(boxes(out, f - FRAME) + 2));
}

static void attacks(const uint8_t* a, const uint8_t* hit) {
#define AT(n) (a + 28 * (MK_AT_BODY + (n)))
    static const uint8_t held[] = {69, 70, 71, 72, 73, 80, 81, 82};
    static const uint8_t strings[] = {51, 52, 93, 94, 96, 97, 56, 57, 58, 59, 60, 61, 62, 63, 64, 84, 85, 86, 88, 89, 90, 91};
    static const uint8_t ends[] = {53, 54, 95, 98, 65, 87, 92, 48, 49, 50, 74, 75, 76};
    assert((a[MK_AT_LAUNCH * 28 + 18] & 0x44) == 0x44);
    for (int i = 0; i < 18; ++i) assert(a[i * 28]);
    for (int i = 1; i < MK_BODY_ROWS; ++i) {
        const uint8_t* p = hit + u32(hit + 12) + i * 32;
        assert(AT(i)[MK_CONTACT_BYTE] == p[14]);
        assert((AT(i)[0] != 0) == ((p[8] & 127) != 0 || i == 39 || i == 83));
    }
    for (unsigned i = 0; i < sizeof held; ++i) assert(AT(held[i])[18] & 0x20);
    for (unsigned i = 0; i < sizeof strings; ++i)
        assert(AT(strings[i])[1] == 19 && AT(strings[i])[6] == 10 && AT(strings[i])[2] == 0x20);
    for (unsigned i = 0; i < sizeof ends; ++i) {
        assert(AT(ends[i])[1] == 1 && !(AT(ends[i])[18] & 0x20) && (AT(ends[i])[2] & 0x20));
        assert(AT(ends[i])[0] > 0 && AT(ends[i])[0] <= 96);
    }
    assert(!AT(45)[0] && !AT(47)[0] && AT(39)[0] == 18 && a[MK_AT_AIR * 28] == 18);
    /* The hop throw: 24 points in the open. The corner release keeps the slam's 18, and differs from the
       other release only in its damage and in how long the rival stays down. */
    assert(AT(41)[0] == 18 && AT(83)[0] == 6);
    const uint8_t* corner = a + MK_AT_CORNER * 28;
    assert(!corner[0] && corner[6] == 60 && corner[7] == 20 && AT(83)[6] < 60 && AT(83)[7] < 20);
    for (int i = 1; i < 28; ++i) assert(i == 6 || i == 7 || corner[i] == AT(83)[i]);
    assert(AT(37)[1] == 19 && AT(38)[1] == 19 && AT(47)[1] == 19 && AT(99)[6] == 22);
    assert((AT(37)[2] & 6) == 4 && (AT(38)[2] & 6) == 2 && (AT(46)[2] & 6) == 2);
    assert((AT(54)[2] & 6) == 2 && (AT(55)[2] & 6) == 2 && (AT(18)[2] & 6) == 4);
    /* Genko grows with its strength. */
    assert(AT(32)[0] < AT(33)[0] && AT(33)[0] < AT(34)[0]);
    assert(a[MK_AT_TAG * 28] && a[MK_AT_SNAP * 28] && a[MK_AT_AIR * 28]);
    const uint8_t* slide = a + MK_AT_ASSIST_SLIDE * 28;
    assert(slide[0] == 12 && slide[1] == 1 && slide[2] == 0x14 && slide[13] >= 9);
#undef AT
}

static void real(const char* dir) {
    FighterSrc s = {0};
    uint8_t* pak = read_file(dir, "PL24PAK.BIN", &s.pak_size);
    uint8_t* tbl = read_file(dir, "PL24_TBL.BIN", &s.tbl_size);
    uint8_t* hit = read_file(dir, "PL24_HIT.BIN", &s.hit_size);
    if (!pak || !tbl || !hit) { fprintf(stderr, "no PL24 files in %s\n", dir); exit(EXIT_FAILURE); }
    uint8_t* out = malloc(FIGHTER_IMAGE_MAX);
    char err[256];
    FighterStats st;
    s.pak = pak; s.tbl = tbl; s.hit = hit;
    assert(out);
    if (maki_pack_build(&s, out, FIGHTER_IMAGE_MAX, &st, err, sizeof err)) { fprintf(stderr, "%s\n", err); abort(); }
    printf("size 0x%zx cells %d sprites %d boxes %d rows %d frames %d chunks %d\n", st.size, st.cells, st.sprites,
           st.boxes, st.box_rows, st.frames, st.chunks);
    assert(st.size < FIGHTER_IMAGE_MAX && st.cells == CELLS && st.sprites == SPRITES);
    assert(fighter_pack_is_image(out, st.size));
    assert(!fighter_pack_check(out, st.size, err, sizeof err));
    assert(length(out, 18) == 4 && length(out, 19) == 6 && length(out, 15) == 3);
    assert(length(out, 21) == MK_OWN_COUNT && length(out, 22) == MK_EFFECT_COUNT);
    assert(length(out, 23) == MK_SHOT_COUNT && length(out, MK_NORMAL) == MK_POSES);

    int lights = 0, frames = own_frames(out, tbl, hit, &lights);
    printf("own frames %d, with light %d\n", frames, lights);
    assert(frames == 648 && lights == 69);
    for (int k = 0; k < MK_EFFECT_COUNT; ++k) {
        const uint8_t* p = tbl + source_entry(tbl, -1, k);
        uint8_t* f = anim(out, 22, k);
        assert((int32_t)u32(f + 4) == s16(p + 4) && !f[10] && !f[11] && !f[15]);
    }
    /* The wind of the three Tesshins ends on an empty picture. */
    uint8_t* wind = anim(out, 22, 1);
    while (!(wind[3] & 0x80)) wind += FRAME;
    assert(u32(wind + 4) == UINT32_MAX);

    grab(out, hit, 21, 3, 3, 74);
    grab(out, hit, 21, 4, 2, 77);
    grab(out, hit, MK_NORMAL, MK_TENGU_M, 2, 78);
    grab(out, hit, MK_NORMAL, MK_TENGU_H, 2, 79);
    grab(out, hit, 21, 27, 7, 47);
    grab(out, hit, 21, 38, 3, 48);
    grab(out, hit, MK_NORMAL, MK_AIR_RAKUYO_2, 3, 49);
    grab(out, hit, MK_NORMAL, MK_AIR_RAKUYO_3, 3, 50);

    /* The normals keep their own row and have the engine's attack phase. */
    for (int k = 0; k < MK_NORMAL_COUNT; ++k) {
        uint8_t* f = anim(out, MK_NORMAL, k);
        int seen = 0;
        for (;; f += FRAME) {
            int row = maki_row(u16(f + 16));
            assert(row < MK_BODY_ROWS && !maki_grip(u16(f + 16)) && !f[15] && (f[10] == 0x80 || f[10] == 0x40));
            if (row) { seen = 1; same_box(out, u16(boxes(out, f)), hit, row); }
            if (f[3] & 0x80) break;
        }
        assert(seen);
    }
    assert(!anim(out, MK_NORMAL, MK_CHAIN_MISS)[10]);
    assert(maki_row(u16(anim(out, MK_NORMAL, MK_DODGE_P) + 2 * FRAME + 16)) == 101);

    /* Ordinary throws carry PL24's own grips and release event. */
    uint8_t* toss = anim(out, 15, 0);
    assert(u32(toss + 4) == 575 && u16(toss + 16) == 7 && toss[2 * FRAME + 1] == 1);
    assert(u16(anim(out, 15, 1) + 16) == 51 && u16(anim(out, 15, 2) + 16) == 27);
    const uint8_t* grips = out + u32(out + 12);
    const uint8_t* src = hit + u32(hit + u32(hit + 16) + 0x24 * 4);
    for (int i = 0; i < MK_GRIPS; ++i) {
        const uint8_t *g = grips + i * 8, *m = g + MK_GRIPS * 8, *p = src + i * 8;
        assert(s16(g) == s16(p) && s16(g + 2) == s16(p + 2) && g[4] == maki_caught_pose(p[6]) && g[5] == (p[4] & 1));
        assert(s16(m) == -s16(g) && m[5] == (g[5] ^ 1) && m[4] == g[4] && m[7] == g[7]);
    }
    attacks(out + u32(out + 32), hit);

    /* Both tag-out gestures take the native cast's 26 ticks. Both jump-in
       kicks stay out as long, then land. */
    printf("tag out %d %d, tag in %d %d\n", ticks(anim(out, 24, 0), 0), ticks(anim(out, MK_NORMAL, MK_TAG_OUT), 0),
           ticks(anim(out, 20, 8), 1), ticks(anim(out, MK_NORMAL, MK_TAG_KICK), 1));
    assert(ticks(anim(out, 24, 0), 0) == MK_TAG_TICKS && ticks(anim(out, MK_NORMAL, MK_TAG_OUT), 0) == MK_TAG_TICKS);
    assert(ticks(anim(out, 20, 8), 1) == MK_TAG_TICKS && ticks(anim(out, MK_NORMAL, MK_TAG_KICK), 1) == MK_TAG_TICKS);

    /* Every CPU table ends with her own command lists. */
    uint8_t lists[FC_COUNT][16] = {{0}};
    maki_cpu_scripts(lists);
    for (int part = 9; part < 13; ++part) {
        const uint8_t* cpu = out + u32(out + 4 * part);
        const uint8_t* cmd = cpu + u32(cpu + 8);
        assert(!memcmp(cpu + u32(cmd + 4 * FC_SHOT), lists[FC_SHOT], 16));
        assert(!memcmp(cpu + u32(cmd + 4 * FC_FINISH), lists[FC_FINISH], 16));
        assert(cpu[u32(cmd + 4 * FC_SHOT) + 1] == MK_HAYAGAKE);
    }

    /* Her lines end at the sixth, which is all the host uploads. */
    const uint8_t* spr = out + u32(out + 4);
    unsigned most = 0;
    for (int i = 0; i < SPRITES; ++i) {
        const uint8_t* p = spr + u32(spr + 4 * i);
        if (u16(p) > most) most = u16(p);
        for (unsigned n = 0; n < u16(p); ++n) assert((u16(p + 2 + n * 8 + 4) & 0x3ff) >> 4 < FIGHTER_LINES);
    }
    printf("most cells in a sprite %u\n", most);

    uint8_t* f = anim(out, 21, 43);
    uint8_t keep[FRAME];
    memcpy(keep, f, FRAME);
    write32(f + 4, SPRITES);
    assert(fighter_pack_check(out, st.size, err, sizeof err) < 0);
    memcpy(f, keep, FRAME);
    f[11] = MK_EFFECT_COUNT;
    assert(fighter_pack_check(out, st.size, err, sizeof err) < 0);
    f[11] = 28;   /* impact picture, never an attached part */
    assert(fighter_pack_check(out, st.size, err, sizeof err) < 0);
    f[11] = 14;   /* the rear arc must stay behind the body */
    assert(fighter_pack_check(out, st.size, err, sizeof err) < 0);
    f[11] = 0x80;
    assert(fighter_pack_check(out, st.size, err, sizeof err) < 0);
    memcpy(f, keep, FRAME);
    assert(!fighter_pack_check(out, st.size, err, sizeof err));

    /* A short or altered file must be refused, not read past. */
    rejected(s, out, st.size - 1);
    FighterSrc bad = s;
    bad.hit_size /= 2; rejected(bad, out, FIGHTER_IMAGE_MAX);
    bad = s; bad.pak_size = u32(pak + 8); rejected(bad, out, FIGHTER_IMAGE_MAX);
    bad = s; bad.tbl_size /= 2; rejected(bad, out, FIGHTER_IMAGE_MAX);
    uint8_t* p = tbl + source_entry(tbl, 2, 43);
    static const struct { int at, value; } wrong[] = {
        {9, MK_BODY_ROWS}, {16, MK_GRIPS}, {8, 255}, {18, MK_EFFECT_COUNT}, {5, 0x7f},
        {18, 14}, {18, 28}, {18, 2}, {18, 0x8e}, {19, 1}, {19, 30}, {19, 0x8e}
    };
    for (unsigned i = 0; i < sizeof wrong / sizeof *wrong; ++i) {
        uint8_t old = p[wrong[i].at];
        p[wrong[i].at] = (uint8_t)wrong[i].value;
        rejected(s, out, FIGHTER_IMAGE_MAX);
        p[wrong[i].at] = old;
    }
    p[18] = 1; p[19] = 14;      /* a frame never has both */
    rejected(s, out, FIGHTER_IMAGE_MAX);
    free(out); free(hit); free(tbl); free(pak);
}

int main(void) {
    uint8_t p[0x620] = {0}, t[64] = {0}, h[64] = {0}, out[128] = {0};
    FighterSrc s = {p, sizeof p, t, sizeof t, h, sizeof h};
    assert(PL_MAKI == 63 && MK_AT_BODY + MK_BODY_ROWS == MK_AT_AIR && MK_AT_CORNER < 128 && MK_TENGU_COMBO < 32);
    assert(maki_light(0x8e) == 14 && maki_light_behind(0x8e) && !maki_light_behind(1));
    assert(maki_row(43 << 8 | 7) == 43 && maki_grip(43 << 8 | 7) == 7);
    rejected(s, out, sizeof out);
    write32(p, 32); write32(p + 4, 36); write32(p + 8, 40);
    write32(h, UINT32_MAX);
    rejected(s, out, sizeof out);
    assert(!fighter_pack_is_image(out, sizeof out));
    const char* dir = getenv("MVC2_TEST_CVS2_REAL");
    if (dir && *dir) real(dir);
    return 0;
}
