/*
 * lobby_kit.h  The netplay pages' look (lobby_kit.c): the OPTION MODE's own wallpaper, band, title, logo and glass window as the menu
 * drew them (kept when the player chose to host or join, which starts the game again), and its lettering, put on them in software
 */

#ifndef LOBBY_KIT_H
#define LOBBY_KIT_H

#include <stdint.h>

/* the menu, as the game draws it: 0 its page, 1 the template's window, 2 the window and its two fields */
int host_kit_mode(void);

/* options_host.c: the player chose to host or join: the template is kept from the next frames, then the game starts again with flag, value */
void kit_request(const char* flag, const char* value);
int kit_capturing(void);
void kit_frame(const uint32_t* canvas);    /* main_sdl.c: a canvas (RD_WIDTH by RD_HEIGHT) just drawn while kit_capturing */

/* netplay.c: the template kept by the last run; 1 when there is one (else the pages are the plain ones) */
int kit_load(void);
int kit_ready(void);

enum { KIT_TITLE, KIT_CODE, KIT_YELLOW, KIT_WHITE, KIT_RED, KIT_GREY, KIT_STYLES };
enum { KIT_LEFT, KIT_MID };
enum { KIT_FIELD_1 = 1, KIT_FIELD_2 = 2 };      /* the window's two fields */

void kit_window(uint32_t* canvas, int fields);  /* the template into canvas, with the fields asked for */
float kit_text_w(float cap, const char* s);
/* s (capitals) with its middle (or left end) at x and the middle of its capitals at y, in the 854 picture's pixels, capitals cap high,
   no wider than maxw */
void kit_text(uint32_t* canvas, int style, int align, float x, float y, float cap, float maxw, const char* s);
void kit_fill(uint32_t* canvas, int x0, int y0, int x1, int y1, uint32_t color);

#endif
