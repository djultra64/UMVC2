/* Disc-free by default. A local extracted disc directory can be passed for coverage. */
#include "color_preview.h"
#include "fighter.h"
#include "naomi_host.h"

#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { if (!(condition)) fail(__LINE__, #condition); } while (0)

enum {
    W = 424,
    H = 560,
    CELLS = 0x40,
    CELL0 = 8,
    CELL1 = CELL0 + 4 + 32 + 4,
    SPRITES = CELLS + CELL1 + 4 + 128 + 16,
    SPRITE0 = SPRITES + 8,
    SPRITE1 = SPRITE0 + 2 + 2 * 8,
    PALETTES = SPRITE1 + 2 + 2 * 8,
    ANIMATION = PALETTES + 6 * 256,
    ANIMATION_SIZE = 0x240,
    STANDING_FRAME = 0x214,
    FIXTURE_SIZE = ANIMATION + ANIMATION_SIZE
};

const signed char col_cnt_tbl[PL_SERVBOT + 1] = {
    1, 1, 1, 1, 1, 1, 1, 2, 1, 1, 1, 2, 1, 1, 1, 1, 2, 1, 2, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 2, 1, 1, 1, 1, 1, 1, 2, 1, 1, 1, 1, 2, 1
};

struct DC_FILE { FILE *disk; };
static struct DC_FILE test_file;
static uint8_t fixture[FIXTURE_SIZE];
static const char *disc;
static int reads, opens, closes, short_read;
static const uint32_t background = 0xff101010;

static void fail(int line, const char *condition) {
    fprintf(stderr, "line %d: %s\n", line, condition);
    exit(1);
}

const char *dc_gd_path(const char *name) {
    return name;
}

DC_FILE *dc_file_open(const char *name, long *size) {
    if (disc) {
        char path[2048];
        int used = snprintf(path, sizeof path, "%s/%s", disc, name);
        CHECK(used > 0 && (size_t)used < sizeof path);
        test_file.disk = fopen(path, "rb");
        if (!test_file.disk)
            return NULL;
        CHECK(fseek(test_file.disk, 0, SEEK_END) == 0);
        *size = ftell(test_file.disk);
    } else {
        CHECK(strcmp(name, "PL00_DAT.BIN") == 0 || strcmp(name, "PL34_DAT.BIN") == 0);
        *size = sizeof fixture;
    }
    ++opens;
    return &test_file;
}

size_t dc_file_read(DC_FILE *file, long offset, void *data, size_t size) {
    CHECK(offset == 0);
    ++reads;
    if (file->disk) {
        CHECK(fseek(file->disk, offset, SEEK_SET) == 0);
        return fread(data, 1, size, file->disk);
    }
    CHECK(size == sizeof fixture);
    memcpy(data, fixture, size);
    return size - (unsigned)short_read;
}

void dc_file_close(DC_FILE *file) {
    if (file->disk) {
        CHECK(fclose(file->disk) == 0);
        file->disk = NULL;
    }
    ++closes;
}

static void put16(size_t at, unsigned value) {
    fixture[at] = (uint8_t)value;
    fixture[at + 1] = (uint8_t)(value >> 8);
}

static void put32(size_t at, unsigned value) {
    put16(at, value);
    put16(at + 2, value >> 16);
}

static void cell_texel(size_t cell, unsigned x, unsigned y, unsigned value) {
    static const unsigned bits[] = {0, 1, 4, 5, 16, 17, 20, 21, 64, 65, 68, 69, 80, 81, 84, 85};
    unsigned n = (2 * bits[x] + bits[y]) / 2;
    size_t byte = cell + 4 + n + n / 8 + 1;
    fixture[byte] |= (uint8_t)(value << ((y & 1) * 4));
}

static void make_fixture(unsigned bank) {
    memset(fixture, 0, sizeof fixture);
    put32(0, CELLS);
    put32(4, SPRITES);
    put32(8, PALETTES);
    put32(12, ANIMATION);
    put32(20, ANIMATION);
    put32(24, FIXTURE_SIZE);
    put32(CELLS, CELL0);
    put32(CELLS + 4, CELL1);
    fixture[CELLS + CELL0] = fixture[CELLS + CELL0 + 1] = 1;
    fixture[CELLS + CELL0 + 2] = fixture[CELLS + CELL0 + 3] = 1;
    fixture[CELLS + CELL1] = fixture[CELLS + CELL1 + 1] = 1;
    fixture[CELLS + CELL1 + 2] = fixture[CELLS + CELL1 + 3] = 2;
    /* The first cell covers the near corner, next overlaps it behind. */
    cell_texel(CELLS + CELL0, 0, 7, 1);
    cell_texel(CELLS + CELL0, 1, 6, 2);
    cell_texel(CELLS + CELL0, 7, 0, 3);
    /* Both flips are set for this cell. Its visible rows are raw rows 8–15. */
    cell_texel(CELLS + CELL1, 7, 8, 1);
    cell_texel(CELLS + CELL1, 5, 11, 1);
    put32(SPRITES, SPRITE0 - SPRITES);
    put32(SPRITES + 4, SPRITE1 - SPRITES);
    put16(SPRITE0, 2);
    put16(SPRITE0 + 10 + 4, 0xc000 | bank * 16);
    put16(SPRITE0 + 10 + 6, 1);
    memcpy(fixture + SPRITE1, fixture + SPRITE0, SPRITE1 - SPRITE0);
    put16(SPRITE1 + 10, 0xfffc); /* Move the other bank four pixels right. */
    put32(ANIMATION + 0x100, 0x210);
    put32(ANIMATION + 0x200, 0x210);
    put32(ANIMATION + 0x210, STANDING_FRAME);
    fixture[ANIMATION + STANDING_FRAME + 2] = 1;
    fixture[ANIMATION + STANDING_FRAME + 3] = 0x80;
    for (unsigned i = 0; i < 6; ++i) {
        size_t base = PALETTES + i * 256;
        put16(base, 0xffff); /* The reserved palette entry still stays invisible. */
        put16(base + 2, 0xff00);
        put16(base + 4, 0x8f00);
        put16(base + 6, 0x0fff);
        put16(base + bank * 32 + 2, i == 5 ? 0xff0f : 0xf0f0);
    }
}

static void paint(uint32_t *canvas) {
    for (unsigned i = 0; i < W * H; ++i)
        canvas[i] = background;
}

static uint32_t texel(const uint32_t *canvas, int x, int y) {
    return canvas[(5 + 3 * y) * W + 5 + 7 * x / 3];
}

static void test_fixture(void) {
    static uint32_t canvas[W * H];
    make_fixture(1);
    CHECK(color_preview_load(PL_SENTINEL, col_cnt_tbl));
    CHECK(color_preview_load(PL_SENTINEL, col_cnt_tbl));
    CHECK(opens == 1 && reads == 1 && closes == 1);
    CHECK(color_preview_banks() == 2);
    CHECK(color_preview_factory(-1) == NULL && color_preview_factory(6) == NULL);
    const uint16_t *base = color_preview_factory(0);
    CHECK(base && base[0] == 0xffff && base[1] == 0xff00 && base[17] == 0xf0f0);
    paint(canvas);
    color_preview_draw(canvas, W, H, color_preview_pose(4, 4, 32), NULL);
    CHECK(texel(canvas, 0, 0) == 0xffff0000);
    CHECK(texel(canvas, 1, 1) == 0xff8f0707);
    CHECK(texel(canvas, 2, 3) == 0xff00ff00);
    CHECK(texel(canvas, 7, 7) == background);
    CHECK(texel(canvas, 3, 3) == background);
    CHECK(canvas[0] == background && canvas[W * H - 1] == background);

    uint16_t draft[32];
    memcpy(draft, base, sizeof draft);
    draft[1] = 0x000f;
    draft[3] = 0xffff;
    draft[17] = 0x0ff0;
    paint(canvas);
    color_preview_draw(canvas, W, H, color_preview_pose(4, 4, 32), draft);
    CHECK(texel(canvas, 0, 0) == 0xff0000ff);
    CHECK(texel(canvas, 2, 3) == 0xffffff00);
    CHECK(texel(canvas, 7, 7) == background);
    paint(canvas);
    color_preview_draw(canvas, W, H, color_preview_pose(-12, -12, 32), NULL);
    CHECK(canvas[W * H - 1] == background);

    color_preview_free();
    make_fixture(7);
    CHECK(color_preview_load(PL_RYU, col_cnt_tbl));
    CHECK(color_preview_banks() == 1);
    CHECK(color_preview_factory(5)[113] == 0xff0f);
    paint(canvas);
    color_preview_draw(canvas, W, H, color_preview_pose(4, 4, 32), draft);
    CHECK(texel(canvas, 2, 3) == 0xffff00ff);
    CHECK(!color_preview_load(PL_ABYSS1, col_cnt_tbl));
    CHECK(color_preview_banks() == 0 && color_preview_factory(0) == NULL);

    short_read = 1;
    CHECK(!color_preview_load(PL_RYU, col_cnt_tbl));
    short_read = 0;
    int attempts = opens;
    for (int frame = 0; frame < 60; ++frame)
        CHECK(!color_preview_load(PL_RYU, col_cnt_tbl));
    CHECK(opens == attempts);
    color_preview_free();
    fixture[CELLS + CELL0 + 4] = 0x80; /* An impossible first back-reference. */
    CHECK(!color_preview_load(PL_RYU, col_cnt_tbl));
    color_preview_free();
    make_fixture(7);
    put32(SPRITES, FIXTURE_SIZE + 1);
    CHECK(!color_preview_load(PL_RYU, col_cnt_tbl));
    color_preview_free();
    make_fixture(7);
    CHECK(color_preview_load(PL_RYU, col_cnt_tbl));
    color_preview_free();
    CHECK(reads == opens && opens == closes);
}

static void test_select_mask(void) {
    static uint16_t texture[256 * 256], backup[256 * 256];
    const int top = 80 * 256 + 100, partial = 79 * 256 + 101, second_bank = 77 * 256 + 102;
    const int transparent = 76 * 256 + 104, unrelated = 81 * 256 + 104, outside = 80 * 256 + 39;

    make_fixture(1);
    CHECK(color_preview_load(PL_SENTINEL, col_cnt_tbl));
    texture[top] = texture[partial] = 0xfc00;
    texture[second_bank] = 0x83e0;
    texture[transparent] = 0x001f;
    texture[unrelated] = texture[outside] = 0x83e0;
    memcpy(backup, texture, sizeof texture);
    CHECK(color_preview_factory(0));
    CHECK(!color_preview_recolor(texture, NULL));
    CHECK(memcmp(texture, backup, sizeof texture) == 0);
    const uint16_t *base = color_preview_factory(5);
    CHECK(base && base[17] == 0xff0f);
    uint16_t draft[32];
    memcpy(draft, base, sizeof draft);
    draft[1] = 0x000f;
    draft[3] = 0xffff;
    for (size_t i = 0; i < sizeof texture / sizeof *texture; ++i)
        texture[i] = 0xffff;
    CHECK(!color_preview_recolor(texture, draft));
    for (size_t i = 0; i < sizeof texture / sizeof *texture; ++i)
        CHECK(texture[i] == 0xffff);
    memcpy(texture, backup, sizeof texture);
    CHECK(color_preview_recolor(texture, draft));
    CHECK(texture[top] == 0x801f && texture[second_bank] == 0xfc1f);
    CHECK(texture[partial] == 0xfc00 && texture[transparent] == 0x001f);
    CHECK(texture[unrelated] == 0x83e0 && texture[outside] == 0x83e0);
    CHECK(!color_preview_recolor(texture, draft));
    color_preview_free();

    make_fixture(1);
    fixture[ANIMATION + STANDING_FRAME + 3] = 0;
    fixture[ANIMATION + STANDING_FRAME + 20 + 2] = 1;
    fixture[ANIMATION + STANDING_FRAME + 20 + 3] = 0x80;
    put32(ANIMATION + STANDING_FRAME + 20 + 4, 1);
    CHECK(color_preview_load(PL_SENTINEL, col_cnt_tbl));
    CHECK(color_preview_factory(5));
    memcpy(texture, backup, sizeof texture);
    texture[second_bank] = 0;
    texture[second_bank + 4] = texture[top + 4] = 0x83e0;
    CHECK(color_preview_recolor(texture, draft));
    CHECK(texture[top] == 0x801f && texture[second_bank + 4] == 0xfc1f && texture[top + 4] == 0xfc1f);
    CHECK(texture[unrelated] == 0x83e0 && texture[outside] == 0x83e0);
    color_preview_free();
    CHECK(!color_preview_recolor(texture, draft));
}

static void test_disc(void) {
    static uint32_t original[W * H], edited[W * H];
    unsigned count = 0;
    for (int fighter = PL_RYU; fighter <= PL_SERVBOT; ++fighter) {
        if (fighter >= PL_ABYSS1 && fighter <= PL_ABYSS3)
            continue;
        if (!color_preview_load(fighter, col_cnt_tbl)) {
            fprintf(stderr, "could not load fighter %02X from the extracted disc\n", (unsigned)fighter);
            fail(__LINE__, "color_preview_load(fighter, col_cnt_tbl)");
        }
        CHECK(color_preview_banks() == col_cnt_tbl[fighter]);
        ColorPose pose = color_preview_pose(W / 2, 490, 200);
        CHECK(pose.x >= 12 && pose.x + pose.w <= W - 12);
        CHECK(pose.y >= 0 && pose.y + pose.h <= H);
        CHECK(pose.shadow_left < pose.shadow_right && pose.shadow_left >= pose.x);
        CHECK(pose.shadow_right <= pose.x + pose.w);
        CHECK(pose.left_y >= 490 - 5 * 3 && pose.right_y <= 490 + 16 * 3);
        if (fighter == PL_MARROW) CHECK(pose.left_y == 475 && pose.right_y == 508);
        if (fighter == PL_RYU) CHECK(pose.h == 93 * 3 && pose.y == 490 - 91 * 3);
        if (fighter == PL_SERVBOT) CHECK(pose.h == 35 * 3);
        if (fighter == PL_BLACKHEART) CHECK(pose.h == 176 * 3);
        if (fighter == PL_JUGGERNAUT) CHECK(pose.w == 162 * 7 / 3);
        for (int index = 0; index < 6; ++index) {
            const uint16_t *base = color_preview_factory(index);
            CHECK(base && base[0] == 0);
            uint16_t draft[32];
            size_t entries = (size_t)color_preview_banks() * 16;
            for (size_t i = 0; i < entries; ++i)
                draft[i] = (uint16_t)(base[i] ^ 0x0fff);
            paint(original);
            paint(edited);
            color_preview_draw(original, W, H, pose, NULL);
            color_preview_draw(edited, W, H, pose, draft);
            CHECK(memcmp(original, edited, sizeof original) != 0);
            unsigned visible = 0;
            for (size_t i = 0; i < W * H; ++i)
                visible += original[i] != background;
            CHECK(visible > 100);
            ++count;
        }
    }
    color_preview_free();
    CHECK(count == 56 * 6 && reads == opens && opens == closes);
    printf("Color Edit disc coverage: %u palettes\n", count);
}

int main(int argc, char **argv) {
    CHECK(argc == 1 || argc == 2);
    test_fixture();
    test_select_mask();
    if (argc == 2) {
        disc = argv[1];
        test_disc();
    }
    puts("Color Edit preview: ok");
    return 0;
}
