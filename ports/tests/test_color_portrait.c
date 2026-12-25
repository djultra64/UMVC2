/* Disc-free by default. Pass a local extracted disc directory for real atlas checks. */
#include "color_portrait.h"
#include "fighter.h"
#include "naomi_host.h"

#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { if (!(condition)) fail(__LINE__, #condition); } while (0)

enum { OFFSET = 0xEE000, EDGE = 512, TILE = 64, BYTES = EDGE * EDGE * 2, THUMB = 44 };

struct DC_FILE { FILE *disk; };
static struct DC_FILE test_file;
static uint8_t fixture[BYTES];
static const char *disc;
static int opens, reads, closes;
static int missing_file, short_file, short_read;

/* Layout read from the face quads in DM01POL, top row first. */
static const int grid[8][8] = {
    { 0, 1, 2, 3, 35, 36, 37, 38 },
    { 4, 5, 6, 7, 39, 40, 41, 42 },
    { 8, 9, 10, 11, 43, 44, 45, 46 },
    { 12, 13, 14, 15, 47, 48, 49, 50 },
    { 16, 17, 18, 19, 51, 52, 53, 54 },
    { 20, 21, 22, 23, 55, 56, 57, 58 },
    { 27, 28, 29, 30, -1, -1, -1, -1 },
    { 31, 32, 33, 34, -1, -1, -1, -1 }
};

static void fail(int line, const char *condition) {
    fprintf(stderr, "line %d: %s\n", line, condition);
    exit(1);
}

const char *dc_gd_path(const char *name) {
    return name;
}

DC_FILE *dc_file_open(const char *path, long *size) {
    CHECK(strcmp(path, "DM01TEX.BIN") == 0);
    if (missing_file)
        return NULL;
    if (disc) {
        char name[2048];
        int used = snprintf(name, sizeof name, "%s/%s", disc, path);
        CHECK(used > 0 && (size_t)used < sizeof name);
        test_file.disk = fopen(name, "rb");
        if (!test_file.disk)
            return NULL;
        CHECK(fseek(test_file.disk, 0, SEEK_END) == 0);
        *size = ftell(test_file.disk);
    } else {
        *size = OFFSET + BYTES - short_file;
    }
    ++opens;
    return &test_file;
}

size_t dc_file_read(DC_FILE *file, long offset, void *out, size_t count) {
    CHECK(offset == OFFSET && count == BYTES);
    ++reads;
    if (file->disk) {
        CHECK(fseek(file->disk, offset, SEEK_SET) == 0);
        return fread(out, 1, count, file->disk);
    }
    memcpy(out, fixture, count);
    return count - (size_t)short_read;
}

void dc_file_close(DC_FILE *file) {
    if (file->disk) {
        CHECK(fclose(file->disk) == 0);
        file->disk = NULL;
    }
    ++closes;
}

static void put(unsigned x, unsigned y, unsigned rgb) {
    y = EDGE - 1 - y;
    unsigned morton = 0;
    for (unsigned b = 0; b < 9; ++b) {
        unsigned position = 1u << (2 * b);
        if ((y >> b) & 1)
            morton |= position;
        if ((x >> b) & 1)
            morton |= 2 * position;
    }
    fixture[2 * morton] = (uint8_t)rgb;
    fixture[2 * morton + 1] = (uint8_t)(rgb >> 8);
}

static unsigned tile_color(unsigned x, unsigned y) {
    return ((y * 4 + x + 1) & 31) << 11 | ((y * 8 + x) << 5) | ((x * 4 + y + 1) & 31);
}

static uint32_t expected_rgb(unsigned color) {
    unsigned r = (color / 2048) * 255 / 31;
    unsigned g = (color / 32 % 64) * 255 / 63;
    unsigned b = (color % 32) * 255 / 31;
    return 0xff000000u + r * 65536u + g * 256u + b;
}

static void fixture_tiles(void) {
    for (unsigned y = 0; y < EDGE; ++y) {
        for (unsigned x = 0; x < EDGE; ++x)
            put(x, y, tile_color(x / TILE, y / TILE));
    }
    /* Four different corners establish the face's orientation and crop. */
    put(0, 0, 0xf800);
    put(63, 0, 0x07e0);
    put(0, 63, 0x001f);
    put(63, 63, 0xffff);
    put(31, 31, 0xf800);
    put(32, 31, 0x07e0);
    put(31, 32, 0x001f);
    put(32, 32, 0xffff);
}

static void test_fixture(void) {
    static uint32_t upscaled[128 * 128];
    uint32_t exact[TILE * TILE], boxed[THUMB * THUMB + 2] = {0}, center;
    fixture_tiles();

    CHECK(!color_portrait(PL_ABYSS1, boxed, THUMB));
    CHECK(!color_portrait(-1, boxed, THUMB));
    CHECK(!color_portrait(PL_SERVBOT + 1, boxed, THUMB));
    CHECK(!color_portrait(PL_RYU, NULL, THUMB));
    CHECK(!color_portrait(PL_RYU, boxed, 0));
    CHECK(!color_portrait(PL_RYU, boxed, 1025));
    CHECK(opens == 0);
    missing_file = 1;
    CHECK(!color_portrait(PL_RYU, boxed, THUMB));
    missing_file = 0;
    short_file = 1;
    CHECK(!color_portrait(PL_RYU, boxed, THUMB));
    short_file = 0;
    short_read = 1;
    CHECK(!color_portrait(PL_RYU, boxed, THUMB));
    short_read = 0;
    CHECK(opens == 2 && reads == 1 && closes == 2);
    for (unsigned i = 0; i < sizeof boxed / sizeof *boxed; ++i)
        CHECK(boxed[i] == 0);

    CHECK(color_portrait(PL_RYU, exact, TILE));
    CHECK(exact[0] == 0xffff0000 && exact[63] == 0xff00ff00);
    CHECK(exact[63 * TILE] == 0xff0000ff && exact[63 * TILE + 63] == 0xffffffff);
    CHECK(color_portrait(PL_RYU, upscaled, 128));
    CHECK(upscaled[0] == exact[0] && upscaled[127] == exact[63]);
    CHECK(upscaled[127 * 128] == exact[63 * TILE] && upscaled[128 * 128 - 1] == exact[TILE * TILE - 1]);
    CHECK(color_portrait(PL_RYU, &center, 1) && center == 0xff808080);

    for (unsigned y = 0; y < 8; ++y) {
        for (unsigned x = 0; x < 8; ++x) {
            if (grid[y][x] <= 0)
                continue;
            CHECK(color_portrait(grid[y][x], boxed + 1, THUMB));
            uint32_t color = expected_rgb(tile_color(x, y));
            for (unsigned i = 1; i <= THUMB * THUMB; ++i)
                CHECK(boxed[i] == color);
            CHECK(!boxed[0] && !boxed[THUMB * THUMB + 1]);
        }
    }
    CHECK(opens == 3 && reads == 2 && closes == 3);
    put(0, 0, 0xffff);
    CHECK(color_portrait(PL_RYU, exact, TILE) && exact[0] == 0xffff0000);
    color_portrait_free();
    CHECK(color_portrait(PL_RYU, exact, TILE) && exact[0] == 0xffffffff);
    CHECK(opens == 4 && reads == 3 && closes == 4);
    color_portrait_free();
}

static void test_disc(void) {
    uint32_t pixels[THUMB * THUMB], hashes[56];
    unsigned portraits = 0;
    int previous_reads = reads;
    for (int fighter = PL_RYU; fighter <= PL_SERVBOT; ++fighter) {
        if (fighter >= PL_ABYSS1 && fighter <= PL_ABYSS3)
            continue;
        CHECK(color_portrait(fighter, pixels, THUMB));
        unsigned varied = 0;
        uint32_t hash = 2166136261u;
        for (unsigned i = 0; i < THUMB * THUMB; ++i) {
            CHECK((pixels[i] >> 24) == 255);
            varied += pixels[i] != pixels[0];
            hash = (hash ^ pixels[i]) * 16777619u;
        }
        CHECK(varied > 1024);
        for (unsigned i = 0; i < portraits; ++i)
            CHECK(hashes[i] != hash);
        CHECK(portraits < 56);
        hashes[portraits++] = hash;
    }
    color_portrait_free();
    CHECK(portraits == 56 && reads == previous_reads + 1 && opens == closes);
    printf("Color Edit disc coverage: %u portraits at %d × %d\n", portraits, THUMB, THUMB);
}

int main(int argc, char **argv) {
    CHECK(argc == 1 || argc == 2);
    test_fixture();
    if (argc == 2) {
        disc = argv[1];
        test_disc();
    }
    puts("Color Edit portraits: ok");
    return 0;
}
