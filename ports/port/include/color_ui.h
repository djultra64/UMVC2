#ifndef COLOR_UI_H
#define COLOR_UI_H
#include <stdint.h>

void host_editor_open(const signed char grid[8][8], const signed char *counts,
                      uint32_t low, uint32_t high);
int host_editor_move(void);
int host_editor_active(void);
void host_editor_close(void);
const uint32_t *color_layer(void);
int color_layer_scale(const uint32_t *pixels);
void color_overlay(uint32_t *pixels, int w, int h, const uint32_t *layer);

#endif
