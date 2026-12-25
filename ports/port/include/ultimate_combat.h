/* Host-only combat hooks. The disc's player and effect layouts are immutable. */
#ifndef ULTIMATE_COMBAT_H
#define ULTIMATE_COMBAT_H

#include "player.h"
#include "port_session.h"

void ultimate_reset(void);
void ultimate_round(void);
void ultimate_end(void);
int ultimate_slot(const PLAYER_WORK *p);
unsigned ultimate_activation(const PLAYER_WORK *p);
unsigned ultimate_sequence(const PLAYER_WORK *p);
int ultimate_can_defend(const PLAYER_WORK *p);
void ultimate_spawn(PLAYER_WORK *effect);
void ultimate_action(PLAYER_WORK *p, Uint8 action);
void ultimate_tick(void);
int ultimate_step(PLAYER_WORK *p);
void ultimate_dive_input(const PLAYER_WORK *p);
int ultimate_dive_ready(const PLAYER_WORK *p);
void ultimate_depart(PLAYER_WORK *p);
void ultimate_arrive(PLAYER_WORK *p);
int ultimate_reblock(const PLAYER_WORK *p);
int ultimate_air_confirm(const PLAYER_WORK *p);
int ultimate_two_lights(const PLAYER_WORK *p);
void ultimate_advance(PLAYER_WORK *p);
void ultimate_restore(PLAYER_WORK *p);
int ultimate_laser_threat(int defending_side);
void ultimate_prioritize(void);
void ultimate_box(const PLAYER_WORK *p, const PLAYER_WORK *victim, int no, HIT_BOX *box);
int ultimate_startup(PLAYER_WORK *p, int units);
void ultimate_contact(PLAYER_WORK *victim, PLAYER_WORK *attack);
void ultimate_hit(PLAYER_WORK *victim, PLAYER_WORK *attack);
int ultimate_defense(int fighter, int original);
int ultimate_base_damage(PLAYER_WORK *victim, PLAYER_WORK *attack, int base);
int ultimate_curse_locked(const PLAYER_WORK *victim);
void ultimate_beam(PLAYER_WORK *segment, const PLAYER_WORK *cable);
void ultimate_power_up(PLAYER_WORK *p);
int ultimate_charged(const PLAYER_WORK *p);
void ultimate_capture(PLAYER_WORK *p, PLAYER_WORK *victim);
int ultimate_hit_power(PLAYER_WORK *p, PLAYER_WORK *victim);

#endif
