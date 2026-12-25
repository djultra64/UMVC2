#ifndef TEAM_HUD_H
#define TEAM_HUD_H

#include <stdint.h>
#include "team_select.h"

void host_team_letters(void);
/* Reuse the disc alphabet and the player's bound glyphs in local menus. */
void menu_heading(uint32_t *pixels, int w, int h, int x, int y, int width, int cap,
                  uint32_t ink, const char *title, int center);
int menu_action_icon(uint32_t *pixels, int w, int h, int x, int y, int player, int action, int scale);
void team_opponent_draw(uint32_t *pixels, int w, int h, int side, const TeamSelection *s);
void team_hud_draw(uint32_t *pixels, int w, int h, int x0, const TeamSelection *s);
void host_team_tile(int id, const void *obj, const float *matrix);
const uint32_t *team_layer(int x0);
void team_overlay(uint32_t *pixels, int w, int h, const uint32_t *layer);

#endif
