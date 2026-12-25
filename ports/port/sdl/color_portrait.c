#include "color_portrait.h"

#include "fighter.h"
#include "naomi_host.h"
#include "team_roster.h"

#include <stdlib.h>
#include <string.h>

enum {
    /* USA DM01POL texture 11: address 0xCCEE000 relative to TEX_ADRS. */
    ATLAS_OFFSET = 0xEE000,
    ATLAS_EDGE = 512,
    TILE_EDGE = 64,
    ATLAS_BYTES = ATLAS_EDGE * ATLAS_EDGE * 2,
    TILE_BYTES = TILE_EDGE * TILE_EDGE * 2,
    MAX_SIZE = 1024,
    SAMPLE_ONE = 256,
    SAMPLE_AREA = SAMPLE_ONE * SAMPLE_ONE
};

static uint8_t *atlas;

void color_portrait_free(void) {
    free(atlas);
    atlas = NULL;
}

static int load_atlas(void) {
    if (atlas)
        return 1;
    long length;
    DC_FILE *file = dc_file_open(dc_gd_path("DM01TEX.BIN"), &length);
    if (!file)
        return 0;
    uint8_t *data = length >= ATLAS_OFFSET + ATLAS_BYTES ? malloc(ATLAS_BYTES) : NULL;
    int ok = data && dc_file_read(file, ATLAS_OFFSET, data, ATLAS_BYTES) == ATLAS_BYTES;
    dc_file_close(file);
    if (ok)
        atlas = data;
    else
        free(data);
    return ok;
}

static unsigned spread(unsigned n) {
    unsigned result = 0;
    for (unsigned bit = 0; n; bit += 2, n >>= 1)
        result |= (n & 1) << bit;
    return result;
}

static const uint8_t *portrait_tile(int fighter) {
    /* ef05_uv_tbl packs 32 faces at left, with the rest in the right four
       columns. Abyss has no tile. V increases from the bottom of the texture. */
    unsigned tile = (unsigned)fighter, first_column = 0;
    if (fighter >= PL_DAN) {
        tile -= PL_DAN;
        first_column = 4;
    } else if (fighter >= PL_CHUN_LI) {
        tile -= PL_CHUN_LI - PL_ABYSS1;
    }
    unsigned column = first_column + tile % 4;
    unsigned row = ATLAS_EDGE / TILE_EDGE - 1 - tile / 4;
    unsigned morton = (spread(column) << 1) | spread(row);
    return atlas + morton * TILE_BYTES;
}

static uint32_t rgb565(const uint8_t *pixel) {
    unsigned value = (unsigned)pixel[0] | (unsigned)pixel[1] << 8;
    unsigned r = (value >> 11) * 255 / 31;
    unsigned g = (value >> 5 & 63) * 255 / 63;
    unsigned b = (value & 31) * 255 / 31;
    return 0xff000000u | (r << 16) | (g << 8) | b;
}

static void decode_tile(uint32_t image[TILE_EDGE * TILE_EDGE], const uint8_t *tile) {
    unsigned col[TILE_EDGE];
    for (unsigned x = 0; x < TILE_EDGE; ++x)
        col[x] = spread(x) << 1;
    for (unsigned y = 0; y < TILE_EDGE; ++y) {
        unsigned row = spread(TILE_EDGE - 1 - y);
        for (unsigned x = 0; x < TILE_EDGE; ++x)
            image[y * TILE_EDGE + x] = rgb565(tile + 2 * (col[x] + row));
    }
}

static unsigned sample_coordinate(int i, int size) {
    int at = (2 * i + 1) * TILE_EDGE * SAMPLE_ONE / (2 * size) - SAMPLE_ONE / 2;
    if (at < 0)
        return 0;
    if (at > (TILE_EDGE - 1) * SAMPLE_ONE)
        return (TILE_EDGE - 1) * SAMPLE_ONE;
    return (unsigned)at;
}

static uint32_t sample_pixel(const uint32_t *image, unsigned x, unsigned y) {
    unsigned x0 = x / SAMPLE_ONE, y0 = y / SAMPLE_ONE;
    unsigned x1 = x0 < TILE_EDGE - 1 ? x0 + 1 : x0;
    unsigned y1 = y0 < TILE_EDGE - 1 ? y0 + 1 : y0;
    unsigned fx = x % SAMPLE_ONE, fy = y % SAMPLE_ONE;
    uint32_t a = image[y0 * TILE_EDGE + x0], b = image[y0 * TILE_EDGE + x1];
    uint32_t c = image[y1 * TILE_EDGE + x0], d = image[y1 * TILE_EDGE + x1];
    uint32_t result = 0xff000000u;
    for (unsigned shift = 0; shift <= 16; shift += 8) {
        unsigned top = (a >> shift & 255) * (SAMPLE_ONE - fx) + (b >> shift & 255) * fx;
        unsigned bottom = (c >> shift & 255) * (SAMPLE_ONE - fx) + (d >> shift & 255) * fx;
        unsigned value = (top * (SAMPLE_ONE - fy) + bottom * fy + SAMPLE_AREA / 2) / SAMPLE_AREA;
        result |= value << shift;
    }
    return result;
}

int color_portrait(int fighter, uint32_t *out, int size) {
    if (!out || size < 1 || size > MAX_SIZE || !team_fighter(fighter) || !load_atlas())
        return 0;
    uint32_t image[TILE_EDGE * TILE_EDGE];
    decode_tile(image, portrait_tile(fighter));
    if (size == TILE_EDGE) {
        memcpy(out, image, sizeof image);
        return 1;
    }
    unsigned coords[MAX_SIZE];
    for (int i = 0; i < size; ++i)
        coords[i] = sample_coordinate(i, size);
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x)
            out[y * size + x] = sample_pixel(image, coords[x], coords[y]);
    }
    return 1;
}
