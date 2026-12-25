/* Exercise bounds without a disc. Set MVC2_TEST_CVS2_REAL to a PL2C
   extraction or the managed fighters folder to check the full image. */
#include "fighter_art.h"
#include "fighter_pack.h"
#include "yun_moves.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Link the actual portrait layout without the game, renderer or driver. */
extern const FighterDef yun_fighter;
const FighterPictures fighter_cvs2_pictures = {0};
const FighterCpu yun_cpu = {0};
const FighterSound yun_sound = {0};
void yun_tbl_set(struct PLAYER_WORK* w) { (void)w; }

static void portrait(void) {
    const FighterPortrait* p = yun_fighter.portrait;
    assert(yun_fighter.id == PL_YUN && p && p->part == 1);
    assert(!strcmp(yun_fighter.face_file, "PL2C_FAC.BIN"));
    /* On the upright 256-wide source, the fingers reach x=38. Leave
       that entire edge out of the signed crops, even under resampling.
       Include the crown (y=24), brim and chin (y=127) on both panels. */
    const FighterCrop panels[] = {p->versus, p->hyper};
    for (unsigned i = 0; i < 2; ++i) {
        FighterCrop c = panels[i];
        assert(c.w < 0 && c.x + c.w >= 40 && c.x + c.w < 63 && c.x > 141);
        assert(c.y >= 0 && c.y < 24 && c.y + c.h > 127);
    }
    assert(-p->versus.w == p->versus.h);
    assert(p->hyper.x == p->sleeves.x && p->hyper.w == p->sleeves.w);
    assert(p->hyper.y + p->hyper.h == p->sleeves.y && p->sleeves.y + p->sleeves.h == 256);
}

static unsigned u16(const uint8_t* p) { return p[0] | (unsigned)p[1] << 8; }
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

static unsigned length(const uint8_t* out, unsigned g) {
    const uint8_t* p = out + u32(out + 20) + 0x100 + 4 * g;
    return (u32(p + 4) - u32(p)) / 4;
}

static uint8_t* boxes(uint8_t* out, const uint8_t* frame) {
    return out + u32(out + 24) + u16(frame + 18) * 16;
}

static void rejected(FighterSrc src, uint8_t* out, size_t cap) {
    FighterStats st;
    char err[160] = {0};
    assert(yun_pack_build(&src, out, cap, &st, err, sizeof err) < 0 && err[0]);
}

static void real(const char* dir) {
    FighterSrc s = {0};
    uint8_t* pak = read_file(dir, "PL2CPAK.BIN", &s.pak_size);
    uint8_t* tbl = read_file(dir, "PL2C_TBL.BIN", &s.tbl_size);
    uint8_t* hit = read_file(dir, "PL2C_HIT.BIN", &s.hit_size);
    uint8_t* out = malloc(FIGHTER_IMAGE_MAX);
    char err[256];
    FighterStats st;
    s.pak = pak; s.tbl = tbl; s.hit = hit;
    assert(out && !yun_pack_build(&s, out, FIGHTER_IMAGE_MAX, &st, err, sizeof err));
    assert(st.size < FIGHTER_IMAGE_MAX && st.cells == 4423 && st.sprites == 868);
    assert(st.chunks == 239 && st.frames == 1859 && st.box_rows > 140);
    assert(fighter_pack_is_image(out, st.size));
    assert(!fighter_pack_check(out, st.size, err, sizeof err));
    assert(length(out, 18) == 7 && length(out, 19) == 6);
    assert(length(out, 21) == YN_OWN_COUNT && length(out, 22) == YN_EFFECT_COUNT);
    assert(length(out, 23) == YN_SHOT_COUNT && length(out, YN_NORMAL) == YN_FAR_HK + 1);
    assert(u32(anim(out, 18, 2) + 4) == 397);    /* skateboard */
    assert(u32(anim(out, 18, 3) + 4) == 412);    /* twin entrance */

    /* The grip frame can catch, but cannot punch. The palm has a
       separate invisible, non-damaging target for projectiles. */
    uint8_t* grip = anim(out, 21, 29) + 20;
    uint8_t* shield = anim(out, 23, 11);
    assert(grip[1] && !grip[15] && (u16(boxes(out, grip) + 2) & 0x8000));
    assert(u32(shield + 4) == UINT32_MAX && !shield[15] && u16(boxes(out, shield) + 4));
    uint8_t* kick = anim(out, 21, 6) + 5 * 20;
    assert(kick[15] == YN_AT_BODY + 39 && u16(boxes(out, kick) + 2));
    assert(!u16(boxes(out, kick + 20) + 2));      /* one startup sweep */

    /* Ordinary jump HK covers the shin only during the existing contact.
       Super-jump HK retains its own hitbox for the aerial series. */
    for (int slot = 23; slot <= 29; slot += 6) {
        uint8_t* hk = anim(out, YN_NORMAL, slot) + 3 * 20;
        assert(hk[2] == 4 && u32(hk + 4) == 538 && hk[17] == 24);
        assert(u16(boxes(out, hk)) && u16(boxes(out, hk) + 2));
        assert(!u16(boxes(out, hk - 20)) && !u16(boxes(out, hk + 20)));
    }
    uint8_t* sj_hk = anim(out, 12, 5) + 3 * 20;
    assert(sj_hk[17] == 24 && u16(boxes(out, sj_hk)) && !u16(boxes(out, sj_hk) + 2));

    /* Yang's O35 poses alias the continuous S15 sequence. In particular
       the disc reverses the order of the last two entries. */
    uint8_t* poses = anim(out, 23, YN_YANG_FIRST);
    for (int i = YN_YANG_FIRST; i < YN_SHOT_COUNT; ++i) {
        int n = i == 80 ? 81 : i == 81 ? 80 : i;
        assert(anim(out, 23, i) == poses + (n - YN_YANG_FIRST) * 20);
    }
    uint8_t* f = anim(out, 21, 35) + 40;
    assert(f[0] == 18 && f[15] == YN_AT_BODY + 76 && f[17] == 76);
    assert(anim(out, 23, f[0])[15] == YN_AT_YANG + 6);
    assert(anim(out, 23, 0)[15] == YN_AT_YANG + 1);
    uint8_t* attack = out + u32(out + 32);
    assert(attack + 128 * 28 == out + u32(out + 36));
    assert((attack[YN_AT_LAUNCH * 28 + 18] & 0x44) == 0x44);
    assert(attack[28 * (YN_AT_BODY + 72) + 1] == 19);
    for (int i = 33; i <= 35; ++i) {
        const uint8_t* hit = attack + 28 * (YN_AT_BODY + i);
        /* A plain recoil, or the heavy version's forced knockdown. */
        assert(hit[1] == (0x40 | (i == 35 ? 21 : 0)) && !hit[4] && hit[6] == 60);
    }
    assert(!attack[28 * (YN_AT_BODY + 82)]);      /* capture, no damage */
    assert(attack[28 * (YN_AT_BODY + 82) + 1] == 19);  /* hold through landing */
    /* A random dizzy must not eject the opponent from a confirmed series. */
    for (int i = 75; i <= 82; ++i) assert(!attack[28 * (YN_AT_BODY + i) + 4]);
    for (int i = 1; i < YN_YANG_ROWS; ++i) assert(!attack[28 * (YN_AT_YANG + i) + 4]);
    assert(attack[28 * (YN_AT_YANG + 17) + 18] & 0x20);
    assert(!(attack[28 * (YN_AT_YANG + 18) + 18] & 0x20));
    assert(attack[28 * YN_AT_TAG] && attack[28 * YN_AT_SNAP] && attack[28 * YN_AT_AIR]);
    write32(f + 4, st.sprites);
    assert(fighter_pack_check(out, st.size, err, sizeof err) < 0);

    rejected(s, out, st.size - 1);
    FighterSrc bad = s;
    bad.hit_size /= 2;
    rejected(bad, out, FIGHTER_IMAGE_MAX);
    bad = s;
    bad.pak_size = u32(pak + 8);
    rejected(bad, out, FIGHTER_IMAGE_MAX);
    bad = s;
    bad.tbl_size -= 2048;
    rejected(bad, out, FIGHTER_IMAGE_MAX);
    uint8_t* shots = tbl + u32(tbl + 8);
    uint32_t last = u32(shots + 81 * 4);
    write32(shots + 81 * 4, last + 1);
    rejected(s, out, FIGHTER_IMAGE_MAX);
    write32(shots + 81 * 4, last);
    uint32_t first = u32(shots);
    tbl[first + 9] = YN_YANG_ROWS;      /* cannot read into the next table */
    rejected(s, out, FIGHTER_IMAGE_MAX);
    free(out); free(hit); free(tbl); free(pak);
}

int main(void) {
    uint8_t p[0x620] = {0}, t[64] = {0}, h[64] = {0}, out[128] = {0};
    FighterSrc s = {p, sizeof p, t, sizeof t, h, sizeof h};
    portrait();
    assert(PL_YUN == 61 && YN_AT_BODY + YN_BODY_ROWS == YN_AT_YANG + 1 && YN_AT_TAG == 127);
    rejected(s, out, sizeof out);
    write32(p, 32); write32(p + 4, 36); write32(p + 8, 40);
    write32(h, UINT32_MAX);
    rejected(s, out, sizeof out);
    assert(!fighter_pack_is_image(out, sizeof out));
    const char* dir = getenv("MVC2_TEST_CVS2_REAL");
    if (dir && *dir) real(dir);
    return 0;
}
