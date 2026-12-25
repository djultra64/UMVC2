#ifndef COLOR_DISPLAY_H
#define COLOR_DISPLAY_H

#include <stdint.h>

/* Local presentation state for the six Dreamcast player work slots. */
void host_color_clear(void);

/* Cache the resolved palette and its local design. Factory has one or two
   consecutive banks of 16 ARGB4444 entries. Original forces the factory look.
   An invalid fighter, index, bank count or factory pointer clears a valid slot. */
void host_color_slot(int slot, int fighter, int index, int banks, const uint16_t *factory, int original);

/* Record the current armor highlight without modifying a game palette. */
void host_color_shine(int slot, const uint16_t *animated);

/* Return 1 if a change was written to the separate 1024-entry destination.
   Return 0 without writing dest when no visible color changes are needed. */
int host_color_render(uint16_t *dest, const uint16_t *raw);

/* Compare two resolved colors of one fighter when either has a local design.
   Factory_base has all six factory palettes with a stride of 128 entries.
   Only indices in the designs mask can use a saved design in this matchup. */
int host_color_clash(int fighter, int first, int second, int banks,
                     const uint16_t *factory_base, unsigned designs);

#endif
