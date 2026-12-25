/* What the select scene decides once the teams are chosen: each member's colour and the stage
  , and a debug print of the free texture memory. */
#include "player.h"
#if defined(HOST_PORT) && defined(TARGET_DC)
#include "stage_mods.h"
#endif
#include "select.h"

extern Sint8 sel_color_get( PLAYER_WORK *pl_w, PLAYER_WORK *tw, Sint16 sw ) ;

#if defined(HOST_PORT) && defined(TARGET_DC)
#include "team_select.h"
#include "team_match.h"

#ifdef HOST_PORT
int stage_mod_id ;
/* the stage picked in the training's pause, kept through its character select; training_init puts back its own */
int training_stage_no = STAGE_MOD_BASE, training_stage_mod ;
#endif

extern void fight_load_start( int no ) ;

/* Copy the committed team to the native work slots for loading. */
int sel_team_install( int side, const TeamDraft *d, int human )
{
	int i ;
	if( !team_set_lineup( side, d ) ) return 0 ;
	for( i = 0 ; i < 3 ; i ++ ){
		PLAYER_WORK *tw = &pl_work[2 * i + side] ;
		const TeamPick *pick = &d->picks[i] ;
		tw->pl_type = tw->load_type = pick->id ;
		tw->load_color = pick->color ;
		tw->pl_personal = pick->type ;
		tw->team_order = i ;
		if( human ) pl_cnt_up( tw->load_type ) ;
	}
	return 1 ;
}

/* Keep speculative input out of the disk queue and usage counters. The
   final draft is validated in full before publishing either side. */
int sel_team_commit( void )
{
	TeamSelection *s = session_selection() ;
	int side ;

	if( !s->locked || !team_confirmed( s ) ) return 0 ;
	for( side = 0 ; side < 2 ; side ++ ){
		if( !( s->sides & ( 1 << side ) ) ) continue ;
		if( !sel_team_install( side, &s->draft[side], 1 ) ) return 0 ;
	}
	for( side = 0 ; side < 2 ; side ++ )
		if( s->sides & ( 1 << side ) ) fight_load_start( 13 + side ) ;
	if( ( s->sides | Sys->play_side ) == 3 ) fight_load_start( 2 ) ;
	return 1 ;
}
#endif

/* the stages, by the arcade route and the fight; random rows and columns in a versus game */
Sint8 stage_tbl[4][8] = {
	{ 0, 1, 2, 3, 4, 5, 6, 8 },
	{ 1, 3, 4, 6, 5, 2, 7, 8 },
	{ 6, 5, 0, 7, 1, 3, 2, 8 },
	{ 3, 6, 2, 4, 7, 1, 5, 8 },
} ;

#ifdef TARGET_DC
/* each stage's other look, once it is opened */
Sint8 stage_ex_tbl[9] = { 9, 10, 2, 12, 13, 14, 15, 16, 8 } ;
#endif

/****************************************************************/
/*			The colour of each of the side's three players,		*/
/*			from the button that chose it						*/
/****************************************************************/
void team_color_set( Sint8 side )
{
	PLAYER_WORK *pl_w = &pl_work[side] ;

	for( pl_w->timer1 = 0 ; pl_w->timer1 < 3 ; pl_w->timer1 ++ ){
		pl_work[pl_w->timer1 * 2 + side].load_color = sel_color_get( pl_w, &pl_work[pl_w->timer1 * 2 + side], 0x200 ) ;
#if defined(HOST_PORT) && defined(TARGET_DC)
		if( session_mode() == HOME_ARCADE && session_rules() == RULE_JWONG &&
		    pl_w->timer1 < session_lineup( side )->count ){
			int color = pl_work[pl_w->timer1 * 2 + side].load_color ;
			session_lineup( side )->member[pl_w->timer1].color = color ;
			session_draft( side )->picks[pl_w->timer1].color = color ;
		}
#endif
	}
}

/*==============================================================*/
/*			The stage: random in a versus game, else the		*/
/*			next on the player's route							*/
/*==============================================================*/
static void stage_no_set( void )
{
	int col, row ;

	if( ( Sys->new_side | Sys->play_side ) == 3 ){
		col = nlRand() % 6 ;
		row = nlRand() % 4 ;
		stage_no = stage_tbl[row][col] ;
		Sys->boss_flag = 0 ;
	} else {
		if( ( Sys->new_side | Sys->play_side ) == 1 ) stage_no = stage_tbl[pl_work[0].route_no][Sys->stage_cnt] ;
		else stage_no = stage_tbl[pl_work[1].route_no][Sys->stage_cnt] ;
		if( stage_no == 8 ) Sys->boss_flag = 1 ;
		else Sys->boss_flag = 0 ;
	}
}

#ifdef TARGET_DC
/*==============================================================*/
/*			The stage, by the home game's mode: the versus's	*/
/*			is chosen, the training has its own, the network	*/
/*			game takes one both sides agree on; the others		*/
/*			show an opened stage's other look half the time		*/
/*==============================================================*/
static void mode_stage_no_set( void )
{
	int mode, r ;
	Sint8 max ;

	if( Sys->home_mode == HOME_VERSUS ) return ;
#ifdef HOST_PORT
	stage_mod_id = 0 ;
#endif
	if( Sys->home_mode == HOME_TRAINING ){
#ifdef HOST_PORT
		stage_mod_id = training_stage_mod ;
		stage_no = training_stage_no ;
#else
		stage_no = 11 ;
#endif
		return ;
	}
	if( Sys->home_mode == HOME_NETWORK ){
		stage_no = ( net_win_cnt + net_vs_win_cnt + net_win_add + net_vs_win_add ) & 7 ;
		return ;
	}
	stage_no_set() ;
	mode = Sys->home_mode ;
#ifdef HOST_PORT
	/* Only regular local Arcade fights participate. Keep the route's
	   stage on a stock roll, including its usual alternate look. No
	   stage comes twice in a run (port_session.c). */
	if( mode == HOME_ARCADE && stage_no != 8 && host_stage_draw_count() ){
		int pick = session_stage_draw( stage_no, host_stage_draw_count(), nlRand() ) ;

		session_stage_decided( pick ) ;
		if( pick < 8 ) stage_no = pick ;
		else {
			stage_mod_id = host_stage_draw( pick - 8 ) ;
			stage_no = STAGE_MOD_BASE ;
			return ;
		}
	}
#endif
	if( ( !mode || mode == 7 ) && sel_w.stage_ex_cnt ){
		r = nlRand() ;
		if( r & 1 ){
			max = sel_w.stage_ex_cnt - 1 ;
			if( stage_no <= max ) stage_no = stage_ex_tbl[stage_no] ;
		}
	}
}
#endif

/****************************************************************/
void stage_decide( void )
{
#ifdef TARGET_DC
	mode_stage_no_set() ;
#else
	stage_no_set() ;
#endif
#ifdef HOST_PORT
	/* a test run (MVC2_STAGE=n) fights on a stage of its own choosing */
	{
		extern int host_stage_force( void ) ;
		int force = host_stage_force() ;
		if( force >= 0 && force < 17 ){
#ifdef TARGET_DC
			stage_mod_id = 0 ;
#endif
			stage_no = force ;
		}
#ifdef TARGET_DC
		/* 100 and up: the stage pack of that number less 99 */
		if( force >= 100 && force - 99 <= host_stage_count() ){
			stage_mod_id = force - 99 ;
			stage_no = STAGE_MOD_BASE ;
		}
#endif
	}
#endif
}

/****************************************************************/
/*			The free texture memory, for debugging				*/
/****************************************************************/
void tex_mem_disp( void )
{
	Uint32 mem ;

	mem = nlCommonTextureGetFreeMem() ;
#ifndef TARGET_DC
	mem -= 0x800000 ;	/* the board has twice the console's texture memory */
#endif
	STrPrint( 8, 20, 0, "%x/%x", mem, 0x400000 ) ;
}

/*==============================================================*/
/*	End of File.												*/
/*==============================================================*/
/* "sel_decide.c" End of File	*/
