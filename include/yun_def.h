#ifndef YUN_DEF_H
#define YUN_DEF_H
#include "yun_command.h"

/* Slot-local inputs and choreography. A mirror match can run two Yang
   actors, even if both teams have the same fighters in the same order. */
typedef struct YUN_LOCAL_W {
	YunInput input ;
	PLAYER_WORK *yang ;
	Float start_x, start_y ;
	Sint32 timer ;
	Uint8 lvl, flash, stage, contact, count, normal, chain, cancel ;
	Uint8 scene, landed, partner_row, partner_done ;
	Uint8 steer;	/* ticks left to turn a normal throw */
} YUN_LOCAL_W ;

#define YN_LW( w ) ( ( YUN_LOCAL_W * )( w )->tlocal )
enum { YN_STEP_START = 1, YN_STEP_MOVE, YN_STEP_RECOVERY } ;

static inline int yun_step_locked( PLAYER_WORK *w )
{
	return w->pl_type == PL_YUN && ( w->act_st == N_DASH || w->act_st == N_BACK_DASH ) &&
		w->routine_2 < YN_STEP_RECOVERY ;
}

static inline Float yn_fwd( PLAYER_WORK *w, Float distance )
{
	return w->pl_dir ? distance : -distance ;
}

void host_fighter_frame_se_req( PLAYER_WORK *w, Uint16 code );
static inline void yn_voice( PLAYER_WORK *w, Uint16 row )
{
	host_fighter_frame_se_req( w, 0x3000 | row ) ;
}

enum { YN_MAHA_ACTOR, YN_TWIN_ACTOR, YN_PALM_SHIELD } ;
int yun_actor( PLAYER_WORK *w, int kind );
int yun_actor_active( PLAYER_WORK *w );
void yun_appear( PLAYER_WORK *w );
void yun_win( PLAYER_WORK *w );
void yun_effect( PLAYER_WORK *w, int kind );
#endif
