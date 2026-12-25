#ifndef COLOR_PORTRAIT_H
#define COLOR_PORTRAIT_H

#include <stdint.h>

/* Read a fighter's native character-select portrait into size × size opaque
   ARGB8888 pixels. Returns 1 on success, or 0 without writing out. Size is 1–1024. */
int color_portrait(int fighter, uint32_t *out, int size);

/* Drop the shared disc atlas when leaving the editor or replacing the disc. */
void color_portrait_free(void);

#endif
