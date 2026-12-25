#ifndef MAKI_DEF_H
#define MAKI_DEF_H
#include "maki_input.h"

/* One record per roster slot. Everything a mirror match could share stays
   here: inputs, the light she carries, and the place of a held rival.
   tag_in and tag_out count her tags, to take turns between their poses
   and lines; leave marks the sounds of a tag out already made. corner
   marks a hop throw that leaves the rival down at the end of the stage. */
typedef struct MAKI_LOCAL_W {
	MakiInput input ;
	Uint8 lvl, flash, stage, contact, count, normal ;
	Uint8 turn, air, released, spark, kick, roll, camera, scene ;
	Uint8 tag_in, tag_out, leave, corner ;
	PLAYER_WORK *light ;
	Float start_x, start_y, carry ;
	Sint32 timer ;
	Uint8 steer;	/* ticks left to turn a normal throw */
} MAKI_LOCAL_W ;

#define MK_LW( w ) ( ( MAKI_LOCAL_W * )( w )->tlocal )

/* Both of PL24's steps are hops. The host's dash cancels open on landing,
   three ticks later on the way back. */
enum { MK_STEP_START = 1, MK_STEP_AIR, MK_STEP_BACK_LAND, MK_STEP_RECOVERY } ;
static inline int maki_step_locked( PLAYER_WORK *w )
{
	return w->pl_type == PL_MAKI && ( w->act_st == N_DASH || w->act_st == N_BACK_DASH ) &&
		w->routine_2 < MK_STEP_RECOVERY ;
}

static inline Float mk_fwd( PLAYER_WORK *w, Float distance )
{
	return w->pl_dir ? distance : -distance ;
}

void host_fighter_frame_se_req( PLAYER_WORK *w, Uint16 code );
static inline void mk_voice( PLAYER_WORK *w, int row ) { host_fighter_frame_se_req( w, 0x3000 | row ) ; }
static inline void mk_common( PLAYER_WORK *w, int no ) { host_fighter_frame_se_req( w, 0x1000 | no ) ; }
static inline void mk_speech( PLAYER_WORK *w, int no ) { host_fighter_frame_se_req( w, 0xf000 | no ) ; }

/* s_maki_ef.c */
enum { MK_EF_IMPACT, MK_EF_WHIRL } ;
void maki_effect( PLAYER_WORK *w, int kind );
void maki_light_step( PLAYER_WORK *w );
void maki_appear( PLAYER_WORK *w );
void maki_win( PLAYER_WORK *w );
#endif
