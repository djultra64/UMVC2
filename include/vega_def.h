#ifndef VEGA_DEF_H
#define VEGA_DEF_H

#include "vega_moves.h"

typedef struct VG_DROP {
	Float x, y, vx, vy;
	PLAYER_WORK *picture;
	Uint8 landed, dir;
} VG_DROP;

/* One record per roster slot. Tags and hit reactions leave the dropped
   equipment in place. There is no external mutable simulation state. */
typedef struct VEGA_LOCAL_W {
	Uint8 lost, wear[2], reaction;
	VG_DROP drop[2];
	VegaCharge charge;
	Uint8 lvl, flash, contact, stage;
	Uint8 turn, count;
	Uint8 up_window, jump_started, normal;
	Sint32 timer;
	Float start_x, start_y;
	Uint8 dropped;	/* the air Izuna Drop has held a rival in this combo */
	Uint8 quarter, quarter_time;	/* the air Izuna Drop's motion begun on the floor */
	Uint8 ready;	/* free in the air: 2 on this tick, 1 on the tick before */
	Uint8 steer;	/* ticks left to turn a normal throw */
} VEGA_LOCAL_W;

#define VG_LW( w ) ( ( VEGA_LOCAL_W * )( w )->tlocal )

/* A step leaves the ground. The host's regular dash cancels become
   available when the landing pictures start (three ticks later on backstep). */
enum { VG_STEP_START = 1, VG_STEP_AIR, VG_STEP_BACK_LAND, VG_STEP_RECOVERY };
static inline int vega_step_locked( PLAYER_WORK *w )
{
	return w->pl_type == PL_VEGA && ( w->act_st == N_DASH || w->act_st == N_BACK_DASH ) &&
		w->routine_2 < VG_STEP_RECOVERY ;
}

/* Called immediately after a native frame is copied and on pickup/drop.
   Effects can have the player's ID and number too, but own no equipment. */
static inline void vega_frame( PLAYER_WORK *w )
{
	int state, base, alt ;
	CHAR_DATA *frame ;
	if( w->work_no >= 6 || w != &pl_work[w->work_no] || !w->cg_adrs ) return ;
	frame = ( CHAR_DATA * )w->cg_adrs ;
	memcpy( &base, frame->unk_04, sizeof( base ) ) ;
	if( base < VEGA_FIRST_POSE ) return ;
	state = VG_LW( w )->lost & 3 ;
	w->spr_no = base + state ;
	w->frame_box = &w->frame_box_tbl[frame->frame_box_no] ;
	alt = w->frame_box->unk_0e ;
	if( ( state & VEGA_NO_CLAW ) && alt < 0 ) w->frame_box = &w->frame_box_tbl[-1 - alt] ;
}

void host_fighter_frame_se_req( PLAYER_WORK *w, Uint16 code );
static inline void vega_sound_row( PLAYER_WORK *w, Uint16 row )
{
	host_fighter_frame_se_req( w, 0x3000 | row ) ;
}

/* During the entrance pl_set still points target_w at the fighter's
   own lead. Both team orders have already been resolved. */
static inline PLAYER_WORK *vega_scene_rival( PLAYER_WORK *w )
{
	return vs_sys_work.team_w[w->pl_no ^ 1][0] ;
}

enum { VG_FALLING, VG_ROSE, VG_SHINE };
void vega_scene_effect( PLAYER_WORK *w, int kind );
void vega_gear_step( PLAYER_WORK *w );
void vega_gear_bank( PLAYER_WORK *w );
#endif
