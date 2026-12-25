#ifndef COLOR_PREVIEW_H
#define COLOR_PREVIEW_H

#include <stdint.h>

/* Menu-thread preview cache for one fighter from the mounted Dreamcast disc.
   Load returns 1 on success. Free it when closing the editor or changing the disc. */
int color_preview_load(int fighter, const signed char *col_cnt_tbl);
void color_preview_free(void);
int color_preview_banks(void);

/* Select the base index (0 to 5) for draw and return its 128 factory entries.
   The pointer remains valid until another fighter is loaded or the cache is freed. */
const uint16_t *color_preview_factory(int index);

/* Coordinates in the 1708 x 960 menu layer. All poses use the same native
   7:9 pixel aspect and scale, relative to the game's player origin. */
typedef struct {
    int x, y, w, h;
    int shadow_left, shadow_right, left_y, right_y;
} ColorPose;

ColorPose color_preview_pose(int center, int ground, int half_width);
void color_preview_draw(uint32_t *pixels, int w, int h, ColorPose pose, const uint16_t *body);

/* Recolor a local copy of the native 256 × 256 lateral select image. The
   decoded ARGB1555 image uses the original texture's bottom-first orientation.
   Body uses the selected base palette's first one or two banks, or NULL for
   that palette's factory colors. Returns 1 if any texel changes. */
int color_preview_recolor(uint16_t *argb1555, const uint16_t *body);

#endif
