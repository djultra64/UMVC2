/*
 * netplay.h  The SDL front end's netplay (netplay.c, on port/net/net_play.c)
 */

#ifndef NETPLAY_H
#define NETPLAY_H

#include "net_play.h"
#include "sdl_front.h"

int net_connect(SDL_Window* window, int back);  /* before the game starts: the other side found, and its settings
                                                  agreed; back: a refusal's screen says back to the game */
void net_said(const char* text, int back);      /* why a session ended, till the player has read it */
int net_quit_asked(void);                       /* the window was closed on one of those screens */
int net_relaunching(void);                      /* the netplay page asked for the game to start again */
void net_relaunch_go(char** argv);              /* then, with the window gone: argv, net_args' */
void net_set_rate(double hz);           /* the frames a second both sides keep (main_sdl.c) */

#endif
