/*
 * menu_sdl.h  The join link's question, and what main_sdl.c gives the options (menu_sdl.c, options_host.c)
 */

#ifndef MENU_SDL_H
#define MENU_SDL_H

#include <stdint.h>

#include "sdl_front.h"
#include "menu_font.h"

int menu_active(void);
enum { SAVE_WAIT, SAVE_RETRY, SAVE_BACK, SAVE_DISCARD };
void menu_save_begin(int leaving);
int menu_save_event(const SDL_Event* e);
void menu_save_draw(uint32_t* frame, int w, int h);
void menu_open_join(const char* code);  /* asks whether to join the game of a mvc2://join/CODE link */
int menu_event(const SDL_Event* e);         /* 1 when it took the event: the question's, or the options' */
enum { MENU_ASK_NONE, MENU_ASK_RESTART };
int menu_take_ask(void);                    /* does what the options queued; what they asked of the loop: MENU_ASK_* */
enum { RENDERER_SOFT, RENDERER_GL, RENDERER_GPU };
int renderer_gpu(void);                     /* main_sdl.c */
int renderer_kind(void);                    /* RENDERER_SOFT, _GL or _GPU */
int renderer_set(int want);                 /* RENDERER_GPU: SDL_GPU, else OpenGL, else soft; what started */
void view_settings(void);                   /* the GPU's picture, from umvc2.cfg */
void view_drawn(int* fw, int* fh);          /* the size the GPU draws it at, in this window */
enum { FULL_OFF, FULL_DESKTOP, FULL_EXCLUSIVE };
int fullscreen_kind(void);                  /* FULL_OFF, _DESKTOP or _EXCLUSIVE */
void fullscreen_set(int kind);              /* exclusive where it can be (not on Wayland), else the desktop's */
void menu_draw(uint32_t* frame, int w, int h);   /* the question */
int options_event(const SDL_Event* e);      /* options_host.c: the keys and pads while it reads them: 1 when it took one */
int options_apply(void);                    /* what the options queued, done; MENU_ASK_* */
const char* scaling_name(void);             /* main_sdl.c: the picture's scaling now, and the next (way 1) or last (-1) */
void scaling_turn(int way);
void page_show_wide(const uint32_t* canvas);   /* main_sdl.c: a whole canvas picture, RD_WIDTH by RD_HEIGHT */
void page_show(const uint32_t* pixels);     /* main_sdl.c: a screen of the front end's own, RD_GAME_W by RD_HEIGHT, centred */
int page_window_event(const SDL_Event* e);  /* the window's keys and changes on such a screen: 1 when it took one */
int sdl_audio_outputs(void);                /* sdl_audio.c: the outputs, listed again */
const char* sdl_audio_output(int i);        /* each one's name */
void sdl_audio_use(const char* name);       /* at once; NULL or "default", the system's default */
int sdl_audio_on_default(void);             /* 1 when audio_device's output isn't there */
enum { AUDIO_SHARED, AUDIO_EXCLUSIVE, AUDIO_REFUSED };
int sdl_audio_mode(void);                   /* AUDIO_*, as audio_exclusive asks and as it went; -1 not offered */
void sdl_audio_mode_changed(void);          /* audio_exclusive, at once */
void sdl_audio_turn(int paused);            /* main_sdl.c, each turn: the menu open over the game, or not */

#endif
