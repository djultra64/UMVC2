#ifndef RD_TEXEL_H
#define RD_TEXEL_H

#include <math.h>

#include "rd_list.h"

enum { RD_GRID_FREE, RD_GRID_CPS2, RD_GRID_SQUARE, RD_GRID_DOUBLE };

/* Once a whole texel fits an integer number of screen pixels, align its
   edges to output pixels. shader_x maps the whole canvas to the rounded
   framebuffer width, which may differ from RD_WIDTH * scale. */
static inline float rd_square_grid_x(float x, float scale, int width) {
    return roundf(x * scale) * ((float)RD_WIDTH / width);
}

/* Find the two texel axes from the projected triangle, including flipped or clipped cells. */
static inline int rd_texel_grid(const RD_STATE* s, const RD_TRI* o) {
    const RD_VTX *a = &o->v[0], *p = &o->v[1], *c = &o->v[2];
    double area = ((double)p->x - a->x) * ((double)c->y - a->y) - ((double)p->y - a->y) * ((double)c->x - a->x);
    double dux, duy, dvx, dvy;
    if (area == 0) {
        return RD_GRID_FREE;
    }
    dux = ((p->u - a->u) * ((double)c->y - a->y) - (c->u - a->u) * ((double)p->y - a->y)) / area * s->tex->width;
    duy = ((c->u - a->u) * ((double)p->x - a->x) - (p->u - a->u) * ((double)c->x - a->x)) / area * s->tex->width;
    dvx = ((p->v - a->v) * ((double)c->y - a->y) - (c->v - a->v) * ((double)p->y - a->y)) / area * s->tex->height;
    dvy = ((c->v - a->v) * ((double)p->x - a->x) - (p->v - a->v) * ((double)c->x - a->x)) / area * s->tex->height;
    if (fabs(duy) >= 1e-4 || fabs(dvx) >= 1e-4) return RD_GRID_FREE;
    int normal_y = fabs(fabs(dvy) - 7.0 / 15) < 1e-4;
    if (normal_y && fabs(fabs(dux) - 0.6) < 1e-4) return RD_GRID_CPS2;
    /* Square-pixel fighters at normal zoom use either 15/7 or 2 game pixels
       per axis. Keep menus, pictures and scene geometry off these grids. */
    if (s->origin == RD_SPRITE && s->tex->format == RD_PAL4) {
        if (normal_y && fabs(fabs(dux) - 7.0 / 15) < 1e-4) return RD_GRID_SQUARE;
        if (fabs(fabs(dux) - 0.5) < 1e-4 && fabs(fabs(dvy) - 0.5) < 1e-4) return RD_GRID_DOUBLE;
    }
    return RD_GRID_FREE;
}

#endif
