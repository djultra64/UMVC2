/* The synthetic layer test needs no game. MVC2_TEST_CVS2_REAL optionally
   points at a local PL08 folder or the managed data's fighters directory. */
#include "fighter_pack.h"
#include "vega_moves.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned u16(const uint8_t* p) { return p[0] | (unsigned)p[1] << 8; }
static unsigned u32(const uint8_t* p) { return u16(p) | u16(p + 2) << 16; }
static int s16(const uint8_t* p) { return (int16_t)u16(p); }
static void write32(uint8_t* p, unsigned v) {
    for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8 * i));
}

static void layers(void) {
    uint8_t t[160] = {0}, h[1120] = {0};
    FighterSrc s = {.tbl = t, .tbl_size = sizeof t, .hit = h, .hit_size = sizeof h};
    const size_t frame = 64;
    int parts[2];
    write32(t + 16, 28);
    write32(t + 28, 36);
    write32(t + 32, 48);
    write32(t + 36 + 8, 112);
    write32(t + 48 + 4, 128);
    write32(t + 116, 500);
    write32(t + 132, 0xffff);
    write32(h + 32, 40);
    write32(h + 44, 60);
    t[frame + 18] = 1;
    t[frame + 19] = 8;
    write32(h + 60 + 264 * 4, 2 | 1u << 16);
    assert(!vega_frame_layers(&s, frame, parts) && parts[0] == 500 && parts[1] == -1);
    assert(vega_frame_layers(NULL, frame, parts) < 0);
    assert(vega_frame_layers(&s, SIZE_MAX - 4, parts) < 0);
    --s.hit_size;
    assert(vega_frame_layers(&s, frame, parts) < 0);
    ++s.hit_size;
    write32(t + 132, VEGA_FIRST_POSE);
    assert(vega_frame_layers(&s, frame, parts) < 0);
    write32(t + 132, 45);
    assert(!vega_frame_layers(&s, frame, parts) && parts[1] == 45);
    write32(t + 52, sizeof t - 7);
    assert(vega_frame_layers(&s, frame, parts) < 0);
    write32(t + 52, 128);
    write32(h + 60 + 264 * 4, 512);
    assert(vega_frame_layers(&s, frame, parts) < 0);
    write32(h + 32, 0xfffffffe);
    assert(vega_frame_layers(&s, frame, parts) < 0);
    assert(vega_hyper_cost(VG_SP_IZUNA) == 1 && vega_hyper_cost(VG_SP_MIRAGE) == 1);
    assert(vega_hyper_cost(VG_SP_BLOODY) == 1 && VG_BLOODY_COST == 1);
    assert(PL_VEGA == 65 && VG_AT_LAUNCH == 8 && VG_AT_DYNAMIC < 128);
    assert(VG_AT_MIRAGE_END == VG_AT_MIRAGE_LIFT + 1 && VG_AT_DROP == VG_AT_MIRAGE_END + 1 && VG_AT_DYNAMIC == VG_AT_DROP + 1);
    /* The air Izuna Drop costs a bar and stays out of the computer's 16 move numbers. */
    assert(vega_hyper_cost(VG_SP_DROP) == 1 && VG_SP_DROP > VG_SP_TEAM_ROLL && VG_SP_DROP >= 16);
    assert(VG_DROP_STEP == 12 && VG_DROP_TICKS == 10 && VG_DROP_GLIDE == 4);
    assert(VG_SLIDE_RECOVERY == 3 && VG_MIRAGE_PAUSE == 10 && VG_MIRAGE_STEP == 12 && VG_MIRAGE_NEAR == 8);
    assert(VG_LAUNCH_POSE == 37 && VG_LAUNCH_NEAR == 58 && VG_LAUNCH_WINDUP == 5 && VG_LAUNCH_STEP == 12);
}

static uint8_t* read_file(const char* dir, const char* name, size_t* size) {
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    FILE* f = fopen(path, "rb");
    if (!f) {
        snprintf(path, sizeof path, "%s/cvs2_%s", dir, name);
        f = fopen(path, "rb");
    }
    if (!f) { perror(path); exit(EXIT_FAILURE); }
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

static const uint8_t* sprite(const uint8_t* table, unsigned index) {
    return table + u32(table + 4 * index);
}

/* Compare absolute positions as well as the cell number and style. A
   correct count alone can hide equipment stuck to the previous layer. */
static void check_pose(const uint8_t* table, int base, int body, const int parts[2], int lost, int shift) {
    const uint8_t* result = sprite(table, base + lost);
    int order[] = {parts[0], parts[1], body};
    int seen = 0, x = 0, y = 0;
    for (int k = 0; k < 3; ++k) {
        if (order[k] < 0 || (k < 2 && (lost & (1 << k)))) continue;
        const uint8_t* layer = sprite(table, (unsigned)order[k]);
        int px = 0, py = 0;
        for (int j = 0; j < (int)u16(layer); ++j) {
            assert(seen < (int)u16(result));
            const uint8_t *a = layer + 2 + 8 * j, *b = result + 2 + 8 * seen++;
            px += s16(a); py += s16(a + 2);
            x += s16(b); y += s16(b + 2);
            assert(x == px + shift && y == py && !memcmp(a + 4, b + 4, 4));
        }
    }
    assert(seen == (int)u16(result));
}

/* The near launcher is O39's frames 12 to 21: Bloody High Claw's last
   stroke, drawn 25 units forward, without the hold or the backflip. */
static void check_launch(const FighterSrc* s, uint8_t* out, const uint8_t* sprites, const uint8_t* rows, int nrows) {
    static const int source_frame[] = {12, 13, 14, 15, 16, 17, 18, 19, 20, 21};
    static const int ticks[] = {3, 2, 4, 4, 4, 4, 4, 4, 4, 8};
    const uint8_t* tbl = s->tbl;
    const uint8_t* hitbox = out + u32(out + 28);
    const uint8_t* base = out + u32(out + 20);
    unsigned seq = u32(tbl + u32(tbl + u32(tbl) + 8) + 4 * 39);
    uint8_t* f = anim(out, 25, VG_LAUNCH_POSE);
    int parts[2], total = 0;
    for (int i = 0; i < 10; ++i, f += 20) {
        unsigned source = seq + 20 * (unsigned)source_frame[i];
        const uint8_t* armed = rows + u16(f + 18) * 16;
        int alt = -1 - s16(armed + 14);
        assert(alt >= 0 && alt < nrows);
        const uint8_t* bare = rows + alt * 16;
        assert(!vega_frame_layers(s, source, parts) && u32(f + 4) >= VEGA_FIRST_POSE);
        for (int lost = 0; lost < 4; ++lost)
            check_pose(sprites, (int)u32(f + 4), (int)u16(tbl + source + 4), parts, lost, 25);
        assert(f[1] == (i == 2) && f[2] == ticks[i] && f[10] == (i <= 4 ? 0x80 : 0x40));
        assert(!!(f[3] & 0x80) == (i == 9) && !f[15] && !u16(f + 16));
        assert(u16(armed + 4) && u16(armed + 6) && u16(armed + 12) && !u16(armed + 2));
        for (int b = 0; b < 2; ++b) {
            unsigned box = u16(b ? bare : armed) & 0x1fff;
            assert(!!box == (i >= 2 && i <= 4));    /* 12 active ticks, as the old launcher */
            if (!box) continue;
            const uint8_t* h = hitbox + box * 8;
            /* PL08 row 98 is (17, 120, 24, 33). The rising stroke reaches the waist. */
            assert(s16(h) == -8 && s16(h + 2) == 24);
            assert(i == 2 ? s16(h + 4) == -96 && s16(h + 6) == 56 : s16(h + 4) == -120 && s16(h + 6) == 33);
        }
        total += f[2];
    }
    assert(total == 41 && u32(f) == (unsigned)(f - 20 - base));
}

/* Scarlet Mirage by strength. Every kick keeps the rival standing until type 1
   leaves the ground. From there each one lifts him, and only the last one
   knocks him down (reaction 21: neither recovery nor roll). */
static void check_mirage(uint8_t* out, const uint8_t* att, const uint8_t* bare) {
    static const int ground[] = {3, 3, 6}, air[] = {2, 3, 3};
    for (int level = 0; level < 3; ++level) {
        const uint8_t* f = anim(out, 21, 32 + level);
        int seen[2] = {0, 0}, contact = 0, rising = 0, last = 0;
        for (int i = 0; i < 128; ++i, f += 20) {
            /* The first type 1 belongs to the hyper's flash. */
            if (f[1] && contact) rising = 1;
            if (f[15] && f[16] != contact) {
                contact = f[16];
                last = f[15];
                ++seen[rising];
                assert(rising ? last == VG_AT_MIRAGE_LIFT || last == VG_AT_MIRAGE_END : last >= VG_AT_DYNAMIC);
                assert(rising || (!att[28 * last + 1] && !bare[28 * last + 1]));
                assert(last != VG_AT_MIRAGE_END || seen[1] == air[level]);
            }
            if (f[3] & 0x80) break;
        }
        assert(seen[0] == ground[level] && seen[1] == air[level] && last == VG_AT_MIRAGE_END);
    }
    for (int b = 0; b < 2; ++b) {
        const uint8_t* lift = (b ? bare : att) + 28 * VG_AT_MIRAGE_LIFT;
        const uint8_t* end = (b ? bare : att) + 28 * VG_AT_MIRAGE_END;
        assert(lift[1] == 2 && end[1] == 21 && lift[2] == 0x20 && end[2] == 0x20);
        assert(end[0] > 3 * lift[0] && lift[5] == 5 && end[5] == 8 && lift[9] == 0 && end[9] == 10);
    }
}

static void check_real(const char* dir) {
    FighterSrc s = {0};
    uint8_t* pak = read_file(dir, "PL08PAK.BIN", &s.pak_size);
    uint8_t* tbl = read_file(dir, "PL08_TBL.BIN", &s.tbl_size);
    uint8_t* hit = read_file(dir, "PL08_HIT.BIN", &s.hit_size);
    s.pak = pak; s.tbl = tbl; s.hit = hit;
    FighterStats st;
    char err[256];
    uint8_t* out = malloc(FIGHTER_IMAGE_MAX);
    assert(out && !vega_pack_build(&s, out, FIGHTER_IMAGE_MAX, &st, err, sizeof err));
    assert(fighter_pack_is_image(out, st.size));
    assert(!fighter_pack_check(out, st.size, err, sizeof err));
    assert(st.size < FIGHTER_IMAGE_MAX && st.cells == 4076 && st.box_rows > 200);
    assert(st.sprites > VEGA_FIRST_POSE && !( (st.sprites - VEGA_FIRST_POSE) % VEGA_VARIANTS ));
    uint8_t* sprites = out + u32(out + 4);
    uint8_t* att = out + u32(out + 32);
    uint8_t* bare = att + 128 * 28;
    assert(bare + 128 * 28 <= out + u32(out + 36));
    assert(att[0] == 4 && bare[0] == 3 && att[13] == 13 && bare[13] == 5);
    assert(att[28 * VG_AT_LAUNCH] > bare[28 * VG_AT_LAUNCH]);
    assert((att[28 * VG_AT_LAUNCH + 18] & 0x44) == 0x44);
    assert(bare[28 * VG_AT_THROW_K] > att[28 * VG_AT_THROW_K]);
    assert(bare[28 * VG_AT_IZUNA] > att[28 * VG_AT_IZUNA]);
    for (int b = 0; b <= 1; ++b) {
        uint8_t* bank = b ? bare : att;
        assert(bank[28 * VG_AT_BLOODY + 18] & 0x20);
        assert(!(bank[28 * VG_AT_BLOODY_END + 18] & 0x20));
        /* The air Izuna Drop is a hyper that can knock out. Its rival can
           neither recover nor roll. Stronger than the Izuna Drop, whose row it shares. */
        const uint8_t* drop = bank + 28 * VG_AT_DROP;
        assert(drop[1] == 21 && drop[2] == 0x20 && drop[7] == 24 && !(drop[18] & 0x20));
        assert(drop[0] > bank[28 * VG_AT_IZUNA] && drop[0] < bank[28 * VG_AT_IZUNA] * 5 / 4);
        for (int j = VG_AT_ROLL_FIRST; j <= VG_AT_ROLL_LAST; j += 2) {
            assert(bank[28 * j + 18] & 0x20);
            assert(!(bank[28 * (j + 1) + 18] & 0x20));
        }
    }
    uint8_t* boxes = out + u32(out + 24);
    unsigned frame = u32(tbl + u32(tbl + u32(tbl)));
    int parts[2];
    assert(!vega_frame_layers(&s, frame, parts) && parts[0] >= 0 && parts[1] >= 0);
    int base = (int)u32(anim(out, 0, 0) + 4);
    for (int lost = 0; lost < 4; ++lost)
        check_pose(sprites, base, (int)u16(tbl + frame + 4), parts, lost, 0);
    uint8_t* row = boxes + u16(anim(out, 7, 0) + 20 + 18) * 16;
    int alt = -1 - s16(row + 14);
    assert(alt >= 0 && alt < st.box_rows && u16(row) && u16(row) != u16(boxes + alt * 16));
    /* The air Izuna Drop grabs in this pose, with or without the claw. */
    for (int i = 0; i < 8; ++i) {
        uint8_t* reach = boxes + 16 * u16(anim(out, 21, 5) + 20 * i + 18);
        int bare_reach = -1 - s16(reach + 14);
        assert(s16(reach + 2) < 0 && bare_reach >= 0 && bare_reach < st.box_rows);
        assert(s16(boxes + 16 * bare_reach + 2) == s16(reach + 2));
    }
    assert(anim(out, 21, 20)[3 * 20 + 16] == 1 && anim(out, 21, 20)[3 * 20 + 17] == 2);
    for (int i = 0; i < 4; ++i) assert(u32(anim(out, 15, i) + 4) >= VEGA_FIRST_POSE);
    for (int i = 0; i <= VG_LAUNCH_POSE; ++i) assert(u32(anim(out, 25, i) + 4) >= VEGA_FIRST_POSE);
    check_launch(&s, out, sprites, boxes, st.box_rows);
    check_mirage(out, att, bare);
    /* Intros and wins keep their pose events. Compare all the planes
       for these and the entire bank of specials against the source. */
    for (int i = 0; i < 4 + 5 + 62; ++i) {
        int group = i < 4 ? 18 : i < 9 ? 19 : 21;
        int slot = i < 4 ? i : i < 9 ? i - 4 : i - 9;
        int seq = i < 4 ? (i ? 79 + i : 36) : i < 9 ? 44 + slot : slot;
        unsigned source = u32(tbl + u32(tbl + u32(tbl) + (group == 21 ? 8 : 0)) + 4 * seq);
        uint8_t* f = anim(out, group, slot);
        for (int j = 0;; ++j, f += 20, source += 20) {
            assert(j < 128 && source + 20 <= s.tbl_size && f[15] < 128);
            assert(!vega_frame_layers(&s, source, parts));
            for (int lost = 0; lost < 4; ++lost)
                check_pose(sprites, (int)u32(f + 4), (int)u16(tbl + source + 4), parts, lost, 0);
            assert(f[1] == tbl[source + 3] && f[2] == tbl[source]);
            assert(!!(f[3] & 0x80) == !!(tbl[source + 1] & 0xc0));
            if (f[3] & 0x80) break;
        }
    }
    /* Reject a dangling equipment reference or truncated second bank. */
    unsigned saved = u32(sprites + (base + 1) * 4);
    write32(sprites + (base + 1) * 4, 0xffffffff);
    assert(fighter_pack_check(out, st.size, err, sizeof err) < 0);
    write32(sprites + (base + 1) * 4, saved);
    saved = u32(out + 36);
    write32(out + 36, (unsigned)(bare - out));
    assert(fighter_pack_check(out, st.size, err, sizeof err) < 0);
    write32(out + 36, saved);
    assert(!fighter_pack_check(out, st.size, err, sizeof err));
    assert(vega_pack_build(&s, out, st.size - 1, NULL, err, sizeof err) < 0);
    write32(hit + 32, 0xfffffff0);
    assert(vega_pack_build(&s, out, FIGHTER_IMAGE_MAX, NULL, err, sizeof err) < 0);
    free(out); free(pak); free(tbl); free(hit);
    puts("PL08 layers, relative coordinates, attacks, throws and failure cases passed");
}

int main(void) {
    layers();
    const char* dir = getenv("MVC2_TEST_CVS2_REAL");
    if (dir && *dir) check_real(dir);
    puts("vega_pack ok");
    return 0;
}
