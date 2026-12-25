/*
 * setup_screen.h  The first start's screens (port/sdl/setup_screen.c): the player's discs chosen, checked and copied
 * into the data folder. What the screens do to the disc files is setup_discs.h's.
 */

#ifndef SETUP_SCREEN_H
#define SETUP_SCREEN_H

/* after pick_game: whatever the data folder still needs (from --disc and --cvs2-disc, a disc found in an older
   install, or the player's choice on screen). 1 only with both games ready, 0 to quit.
   A legacy direct mount supplies the first game only. */
int setup_screen_run(int argc, char** argv);

/* main_sdl.c: the window, opened for these screens before the game's start; 0 when it can't be */
int page_window_open(void);

#endif
