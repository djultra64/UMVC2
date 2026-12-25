/*
 * netmenu_sdl.h  Netplay's screens (netmenu_sdl.c): the screen while connecting, why a session ended, and the code
 * field that screen and the options' NETWORK page share
 */

#ifndef NETMENU_SDL_H
#define NETMENU_SDL_H

#include <stdint.h>

#include "sdl_front.h"

void netmenu_lobby_draw(uint32_t* frame, int w, int h);
int netmenu_lobby_event(const SDL_Event* e);   /* 0: the player gave up */
void netmenu_said_draw(uint32_t* frame, int w, int h, const char* text, int back);
int netmenu_said_event(const SDL_Event* e);    /* 1: read */
/* the same pages in the menu's own look, on a canvas (RD_WIDTH by RD_HEIGHT), when lobby_kit.c has its frames */
void netmenu_lobby_draw_kit(uint32_t* canvas);
void netmenu_said_draw_kit(uint32_t* canvas, const char* text, int back);

/* a code or an address typed, pasted, or put together a character at a time on a pad */
enum { FIELD = 40 };
typedef struct {
    char text[FIELD + 1];
    int editing, cursor;    /* a pad's: the cursor on one of the code's 18 characters */
} FIELD_TEXT;

int field_char(char c);
void field_add(FIELD_TEXT* f, const char* s);
void field_paste(FIELD_TEXT* f);
int field_at(const FIELD_TEXT* f);              /* the place on the line of the cursor's character */
void field_edit(FIELD_TEXT* f);                 /* a code put together on a pad: 000000-000000-000000 */
void field_turn(FIELD_TEXT* f, int way);        /* a pad's up or down on the cursor's character */
int field_key(FIELD_TEXT* f, const SDL_Event* e);   /* a key on the field's line: 1 when it took it */

/* netplay.c: the game started again from its boot, as --host or --join VALUE, or without netplay (flag NULL) */
void net_relaunch(const char* flag, const char* value);

#endif
