#ifndef FIGHTER_ART_H
#define FIGHTER_ART_H
#include "fighter_roster.h"

/* Local CvS2 portrait processing. Source coordinates are in the upright
   256x256 illustration. A negative width mirrors a panel. Each letter
   identifies a column and a white run in the shared select font atlas. */
enum { FIGHTER_NAME_MAX = 12 };
typedef struct { float x, y, w, h; } FighterCrop;
typedef struct { uint8_t name, run; } FighterLetter;
typedef struct FighterPortrait {
    FighterCrop head, card, versus, hyper, sleeves, win_top, win_bottom;
    FighterLetter letters[FIGHTER_NAME_MAX];
    int part;
    int faces_left;
    uint8_t shadow_lift, highlight_cut;  /* tone adjustments before VQ for the two gold panels */
    int ribbon;     /* an intact name column when present, zero to assemble letters */
    int (*layers)(const FighterSrc*, size_t frame, int sprites[2]);
    float (*win_edge)(float x, float y); /* optional inset from clipped source edges, in texels */
} FighterPortrait;

extern const FighterPictures fighter_cvs2_pictures;
int* host_fighter_corner_tile(int slot, const int* geometry, int* portrait);

#endif
