#ifndef ULTIMATE_H
#define ULTIMATE_H

#include "rd.h"

typedef struct {
    float x, y, z, half_width, half_height;
    RD_TEXTURE texture;
} BadgeView;

extern const BadgeView host_ultimate_views[4];

void host_ultimate_draw(int menu, float opacity);
void host_ultimate_fight_draw(float opacity);

#endif
