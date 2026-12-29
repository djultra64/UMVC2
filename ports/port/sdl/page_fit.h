/* A page laid out for 16:9, shown whole in the 4:3 picture: smaller, with free rows above and below. */
#ifndef PAGE_FIT_H
#define PAGE_FIT_H

#include <stdint.h>

/* src sw by sh, straight alpha, into rows [top, bottom) of dst dw by dh (free rows are cleared). Only downwards, by less than 2. */
static inline void page_fit(uint32_t *dst, int dw, int dh, const uint32_t *src, int sw, int sh, int top, int bottom) {
    int high = dw * sh / sw, above = (dh - high) / 2;
    unsigned step = ((unsigned)sw << 16) / (unsigned)dw;
    for (int y = top < 0 ? 0 : top; y < bottom && y < dh; ++y) {
        uint32_t *out = dst + y * dw;
        if (y < above || y >= above + high) {
            for (int x = 0; x < dw; ++x) out[x] = 0;
            continue;
        }
        unsigned at = (unsigned)(y - above) * step, v = at >> 8 & 255;
        int row = (int)(at >> 16);
        const uint32_t *p = src + (row < sh ? row : sh - 1) * sw, *q = row + 1 < sh ? p + sw : p;
        for (unsigned x = 0, u = 0; x < (unsigned)dw; ++x, u += step) {
            unsigned i = u >> 16, j = i + 1 < (unsigned)sw ? i + 1 : i, f = u >> 8 & 255;
            uint32_t c[4] = {p[i], p[j], q[i], q[j]};
            if (c[0] == c[1] && c[1] == c[2] && c[2] == c[3]) {
                out[x] = c[0];
                continue;
            }
            unsigned w[4] = {(256 - f) * (256 - v) >> 8, f * (256 - v) >> 8, (256 - f) * v >> 8, f * v >> 8};
            unsigned a = 0, r = 0, g = 0, b = 0, n = 0;
            for (int k = 0; k < 4; ++k) {
                unsigned t = w[k] * (c[k] >> 24);
                n += w[k], a += t;
                r += t * (c[k] >> 16 & 255) >> 8, g += t * (c[k] >> 8 & 255) >> 8, b += t * (c[k] & 255) >> 8;
            }
            unsigned m = a >> 8;
            if (!m) { out[x] = 0; continue; }
            r /= m, g /= m, b /= m, a /= n ? n : 1;
            out[x] = (a > 255 ? 255 : a) << 24 | (r > 255 ? 255 : r) << 16 | (g > 255 ? 255 : g) << 8 | (b > 255 ? 255 : b);
        }
    }
}

#endif
