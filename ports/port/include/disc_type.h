/* The main menu's two letterings as the disc draws them, at the resolution of its sheets: the wide capitals of the ovals and
   the sentence case of the center oval. Letters are cut from the live DM0C textures. The few that no sheet has are drawn to
   the same stems. This sets fixed words beside the disc's own. menu_type.h sets the same capitals at any size, color and
   outline, for text that changes. */
#ifndef MVC2_DISC_TYPE_H
#define MVC2_DISC_TYPE_H

#include <stdio.h>

enum {
    DISC_CAPS,      /* white capitals 16 texels tall in a black outline. The color tints the face. Lower case reads as capitals */
    DISC_TEXT,      /* black sentence case, capitals 13 texels tall, in a white outline */
    DISC_FACES
};

/* 1 once the letters have been read from the disc's sheets. They stay after the textures are gone. */
int disc_type_ready(void);
int disc_type_width(int face, const char *s);   /* in texels, outline left out */

/* On the 854 by 480 canvas: x is the left of the first letter, y the baseline, z the menu sprites' depth. scale is canvas
   pixels per texel. The face goes from left to right (0xRRGGBB) and shade dims it. */
void disc_type_put(int face, float x, float y, float z, float scale, unsigned left, unsigned right, float shade, const char *s);

/* A line in an ARGB4444 picture of DISC_LINE_W by DISC_LINE_H, top row first, the first letter DISC_LINE_PAD from the left
   and the baseline at row DISC_LINE_BASE. Returns the width used, 0 when the line doesn't fit or the letters aren't ready. */
enum { DISC_LINE_W = 512, DISC_LINE_H = 32, DISC_LINE_PAD = 4, DISC_LINE_BASE = 22 };
int disc_type_line(int face, const char *s, unsigned short *texels);

/* For menu_type.c, once the letters are ready: each letter's column into at[] (-1 for a space), returning the line's width,
   and a letter's ink, DISC_INK_ROWS by DISC_INK_COLS coverages with the baseline at row DISC_INK_BASE. */
enum { DISC_INK_ROWS = 22, DISC_INK_COLS = 20, DISC_INK_BASE = 17, DISC_CAP = 16, DISC_TEXT_CAP = 13 };
int disc_type_place(int face, const char *s, int *at);
const unsigned char *disc_type_ink(int face, int ch, int *width);

/* The lobby's next process starts without the disc's textures. Its saved frames carry the letters. */
int disc_type_write(FILE *file);
int disc_type_read(FILE *file);

#endif
