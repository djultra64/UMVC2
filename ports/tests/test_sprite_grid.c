#include <assert.h>

#include "rd_texel.h"

static RD_TRI tile(float dx, float dy, int size, int flip) {
    float u = (flip & 1 ? -1 : 1) * size / 32.0f;
    float v = (flip & 2 ? -1 : 1) * size / 32.0f;
    float x = 480.25f, y = 137.25f;
    RD_TRI t = { 0 };
    t.v[0] = (RD_VTX){ x, y, 1, 0, 0 };
    t.v[1] = (RD_VTX){ x + size * dx, y, 1, u, 0 };
    t.v[2] = (RD_VTX){ x, y + size * dy, 1, 0, v };
    return t;
}

int main(void) {
    RD_TEXTURE tex = { .width = 32, .height = 32, .format = RD_PAL4 };
    RD_STATE s = { .origin = RD_SPRITE, .tex = &tex };
    float x = 640.0f / 384, y = 480.0f / 224;
    int flip, size;
    RD_TRI t;
    for (size = 8; size <= 32; size *= 2) {
        for (flip = 0; flip < 4; flip++) {
            t = tile(x, y, size, flip);
            assert(rd_texel_grid(&s, &t) == RD_GRID_CPS2);
            t = tile(y, y, size, flip);
            assert(rd_texel_grid(&s, &t) == RD_GRID_SQUARE);
            t = tile(2, 2, size, flip);
            assert(rd_texel_grid(&s, &t) == RD_GRID_DOUBLE);
            t.v[2].x += 2;
            assert(rd_texel_grid(&s, &t) == RD_GRID_FREE);
        }
    }
    t = tile(0, y, 32, 0);
    assert(rd_texel_grid(&s, &t) == RD_GRID_FREE);
    t = tile(y, y * 1.1f, 32, 0);
    assert(rd_texel_grid(&s, &t) == RD_GRID_FREE);
    t = tile(y, y, 32, 0);
    s.origin = RD_FRONT;
    assert(rd_texel_grid(&s, &t) == RD_GRID_FREE);
    s.origin = RD_SPRITE;
    tex.format = RD_RGB565;
    assert(rd_texel_grid(&s, &t) == RD_GRID_FREE);

    /* The 2016-line output rounds 854 * 4.2 to 3587. The first and last
       columns of the same fighter must land on one nine-pixel grid. */
    for (int i = -40; i <= 340; i++) {
        float left = rd_square_grid_x(RD_X0 + i * y, 4.2f, 3587) * 3587 / RD_WIDTH;
        assert(fabsf(left - (449 + i * 9)) < 0.001f);
    }
    return 0;
}
