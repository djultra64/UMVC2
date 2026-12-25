#ifndef ULTIMATE_GUARD_FIXTURE_H
#define ULTIMATE_GUARD_FIXTURE_H

#include "player.h"

int fixture_air_guard(PLAYER_WORK *p);
int fixture_jump_attack(PLAYER_WORK *p);
int fixture_threat(int defender_side);
int fixture_block_contact(PLAYER_WORK *victim, PLAYER_WORK *attack);
void fixture_ko_entry(PLAYER_WORK *outgoing);
void fixture_voluntary_tag(PLAYER_WORK *outgoing);
void fixture_snapback(PLAYER_WORK *outgoing);
void fixture_dhc(PLAYER_WORK *outgoing);
void fixture_move_air_guard(PLAYER_WORK *p);
void fixture_move_crouch_hp(PLAYER_WORK *p);
void fixture_chun_jump_kick(PLAYER_WORK *p);
void fixture_sentinel_jump_punch(PLAYER_WORK *p);
void fixture_move_stomp(PLAYER_WORK *p);
void fixture_move_knockaway(PLAYER_WORK *p);
void fixture_move_air_recovery(PLAYER_WORK *p);

void fixture_reset(int ultimate, int side);
void fixture_input(PLAYER_WORK *p, Uint16 input);
void fixture_record_hit_list(void);
int fixture_beam_reaches(PLAYER_WORK *beam, PLAYER_WORK *victim);
void fixture_starts_crouch_hp(PLAYER_WORK *p);
void fixture_body_threat(PLAYER_WORK *p);
void fixture_prepare_stomp(PLAYER_WORK *p);
void fixture_prepare_defender(PLAYER_WORK *p);
int fixture_test_fourth_starter(int mode, int side);

#endif
