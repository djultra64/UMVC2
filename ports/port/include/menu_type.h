/* The menus' lettering: the disc's own capitals at the resolution of its sheets (disc_type.h), in any size, color and outline.
   All positions and sizes are in pixels of the 854 by 480 canvas. y is the TOP OF THE CAPITALS. No SDL here: src/ can
   include it. */
#ifndef MENU_TYPE_H
#define MENU_TYPE_H

typedef struct {
    unsigned top, bottom;   /* the face, 0xAARRGGBB, from the capitals' top to the baseline (equal for a flat face) */
    unsigned edge;          /* the outline's color; alpha 0 for none */
    float edge_w;           /* and its width */
} TypeStyle;

/* 1 once the disc's letters can be read. They stay after the menu's textures are gone. */
int type_ready(void);
float type_width(float cap, const char *s);
/* the cap height, at most cap, that keeps s within maxw */
float type_fit(float cap, float maxw, const char *s);

/* Into an ARGB picture of w by h pixels which holds the canvas at `scale` pixels per canvas pixel (1 or 2, say).
   Blended over what is there, straight alpha. */
void type_draw(unsigned *pixels, int w, int h, float scale, float x, float y, float cap, const TypeStyle *style,
               const char *s);

/* Inside the game's frame, at the output's own resolution: z is the menu sprites' depth (dm0c_host_draw.c's TZ), deg
   turns the line counterclockwise about (x, y). */
void type_put(float x, float y, float z, float deg, float cap, const TypeStyle *style, const char *s);

/* Flat sentence case from DISC_TEXT, including exact file names. x is the left edge, y the top of capitals. */
void type_text_put(float x, float y, float z, float cap, unsigned color, const char *s);

#endif
