#ifndef COLOR_STORE_H
#define COLOR_STORE_H

#include <stdint.h>

/* Local Color Edit storage, owned by the main thread. Call at startup with
   the umvc2_colors.json path beside umvc2.cfg. A missing file is an empty store.
   Returns 1 on success. Saves recheck the file before replacing it. */
int color_store_load(const char *path);
void color_store_reset(void);

/* A key names a local profile (initially "A1"), Dreamcast fighter ID and
   resolved palette index (0 to 5). Profile IDs are ASCII letters, digits,
   hyphens or underscores, from 1 to 63 characters, and case-sensitive. */
int color_store_has(const char *profile, int fighter, int index);

/* Apply to a caller-owned factory copy of one or two consecutive ARGB4444
   banks of 16 entries. Entry zero and transparent entries are protected. */
void color_store_apply(const char *profile, int fighter, int index, uint16_t *colors, int banks);

/* Save RGB differences for this palette, using the same bank layout as apply.
   Identical RGB restores factory colors. Returns 1 on success. A failed save
   leaves the previous in-memory design and the caller's draft intact. */
int color_store_save(const char *profile, int fighter, int index,
                     const uint16_t *factory, const uint16_t *edited, int banks);

#endif
