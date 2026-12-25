#ifndef COLOR_PICK_H
#define COLOR_PICK_H

/* All state below is local to the presentation. Slots alternate P1 and P2.
   The game chooses the index before asking whether to use the local design. */
typedef struct {
    int fighter, index, controller;
    int custom, pending, both;
} ColorNotice;

void host_color_select_start(unsigned continuing_sides);
int host_color_has_design(int fighter);
int host_color_offer(int slot, int controller, int fighter, int index, int owned,
                     const signed char *counts, const void *object);
/* 0: no question, 1: wait or return to grid, 2: accept factory colors. */
int host_color_answer(int side, int *index);
int host_color_pending(void);
void host_color_hide(int side);
const ColorNotice *host_color_notice(int side);
int host_color_original(int side, int fighter, int index);

struct rd_texture;
const struct rd_texture *host_color_texture(const void *object, int side, const struct rd_texture *source);

#endif
