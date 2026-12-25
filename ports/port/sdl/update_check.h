#ifndef UPDATE_CHECK_H
#define UPDATE_CHECK_H

#include <stdint.h>
#include "sdl_front.h"

void update_init(int argc, char** argv);
void update_window_ready(void);
int update_check_disabled(void);
void update_check_manual(void);
int update_turn(int front);
void update_leave(void);
int update_event(const SDL_Event* event);
void update_draw(uint32_t* pixels, int width, int height);
int update_restart_requested(void);
void update_keep_playing(void);
void update_shutdown(int restart);

#endif
