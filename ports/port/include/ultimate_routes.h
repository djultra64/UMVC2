#ifndef ULTIMATE_ROUTES_H
#define ULTIMATE_ROUTES_H

#include "player.h"

void ultimate_routes_reset(void);
void ultimate_routes_step(PLAYER_WORK *fighter);
void ultimate_routes_end_step(void);
void ultimate_routes_action(PLAYER_WORK *fighter, Uint8 action);

int ultimate_routes_intercept(PLAYER_WORK *victim, PLAYER_WORK *attack);
void ultimate_routes_hit(PLAYER_WORK *victim, PLAYER_WORK *attack);
void ultimate_routes_protect(PLAYER_WORK *victim);
int ultimate_routes_protected(const PLAYER_WORK *victim);

void ultimate_routes_fang_capture(PLAYER_WORK *owner, PLAYER_WORK *victim);
void ultimate_routes_fang_release(PLAYER_WORK *owner, PLAYER_WORK *victim);
void ultimate_routes_stomp_bounce(PLAYER_WORK *owner);
void ultimate_routes_lariat_end(PLAYER_WORK *owner);

unsigned ultimate_demon_volley(const PLAYER_WORK *shell);
Uint8 ultimate_routes_demon_capture(PLAYER_WORK *victim, unsigned volley);
void ultimate_routes_demon_release(PLAYER_WORK *victim, unsigned volley, Uint8 generation);

#endif
