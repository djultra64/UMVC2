/* The computer's team at the select scene. */
#include "player.h"
#include "select.h"

extern Sint8 sel_personal_tbl[];	/* each character's assist type to start with */

#if defined(HOST_PORT) && defined(TARGET_DC)
#include "team_cpu.h"
#include "team_match.h"
#include "port_menu.h"
#include "fighter_mods.h"

static int sel_ratio_cpu( int side, const PLAYER_WORK *human )
{
	TeamDraft draft ;
	int rule = session_rules() ;
	int size = team_cpu_size( rule, Sys->stage_cnt ) ;
	uint64_t defeated = ( (uint64_t)human->beat_flag[1] << 32 ) | human->beat_flag[0] ;

	memset( &draft, 0, sizeof draft ) ;
	if( !team_cpu_complete( rule, &draft, size, nlRand(), defeated, NULL ) ) return 0 ;
	if( !sel_team_install( side, &draft, 0 ) ) return 0 ;
	*session_draft( side ) = draft ;
	return 1 ;
}
#endif

/****************************************************************/
/*			The computer's team, from the characters the		*/
/*			other side can take: sixteen random tries, then		*/
/*			a search in order									*/
/****************************************************************/
void sel_cpu_team_set( Sint8 side )
{
	PLAYER_WORK *pl_w, *ow ;
	Uint32 got[2] ;
	Uint32 cnt, bit, i ;
	Sint8 hi ;
	Uint8 no ;
#if defined(HOST_PORT) && defined(TARGET_DC)
	Uint32 pool[2], extras, opening = 0 ;
#define CPU_OPEN( bank ) pool[bank]
#else
#define CPU_OPEN( bank ) sel_w.char_open[ow->pl_index][bank]
#endif

	pl_w = &pl_work[side] ;
	ow = &pl_work[side ^ 1] ;
	sel_w.pick_flag[side] = 0 ;
#if defined(HOST_PORT) && defined(TARGET_DC)
	if( session_mode() == HOME_ARCADE && session_rules() == RULE_JWONG ){
		/* This also runs between fights, without sel_init. Reset the
		   CPU draft before creating a new team or the native boss. */
		memset( session_lineup( side ), 0, sizeof( TeamLineup ) ) ;
		memset( session_draft( side ), 0, sizeof( TeamDraft ) ) ;
		if( Sys->stage_cnt != 7 ){
			if( !sel_ratio_cpu( side, ow ) ) host_return_rules() ;
			return ;
		}
	}
#endif
	if( Sys->stage_cnt == 7 ){
		for( pl_w->timer1 = 0 ; pl_w->timer1 < 3 ; pl_w->timer1 ++ ){
			pl_work[pl_w->timer1 * 2 + side].load_type = pl_w->timer1 + 24 ;
			pl_work[pl_w->timer1 * 2 + side].pl_type = pl_w->timer1 + 24 ;
			pl_work[pl_w->timer1 * 2 + side].pl_personal = 0 ;
			sel_w.pick_flag[side] |= 0x11 << pl_w->timer1 ;
		}
		return ;
	}
#if defined(HOST_PORT) && defined(TARGET_DC)
	/* The random draw and both fallback scans use the same eligibility.
	   The boss round above never interprets its IDs as extra tickets. */
	pool[0] = sel_w.char_open[ow->pl_index][0] & 0xf8ffffffu ;
	pool[1] = sel_w.char_open[ow->pl_index][1] & 0x07ffffffu ;
	extras = host_fighter_cells() ;
	for( i = FIGHTER_FIRST ; i < FIGHTER_END ; ++ i ){
		int ticket = fighter_ticket( i ) ;
		if( extras & fighter_bit( i ) ) pool[ticket >> 5] |= 1u << ( ticket & 31 ) ;
	}
	if( extras && session_mode() == HOME_ARCADE && !Sys->stage_cnt ) opening = Sys->system_timer ;
#endif
	got[0] = got[1] = 0 ;
	for( pl_w->timer1 = 0 ; pl_w->timer1 < 3 ; pl_w->timer1 ++ ){
		for( cnt = 0 ; cnt < 16 ; cnt ++ ){
			bit = nlRand() ;
			bit &= 31 ;
			hi = nlRand() & 1 ;
			no = bit ;
#if defined(HOST_PORT) && defined(TARGET_DC)
			if( opening ){
				int ticket = fighter_opening_ticket( hi * 32 + no, opening, pl_w->timer1 ) ;
				hi = ticket >> 5 ;
				no = ticket & 31 ;
			}
			bit = 1u << no ;
#else
			bit = 1u << bit ;
#endif
			if( !( ow->beat_flag[hi] & bit ) && ( CPU_OPEN( hi ) & bit ) ){
				if( !( got[hi] & bit ) ) goto found ;
			}
		}
		for( hi = 0 ; hi < 2 ; hi ++ ){
			for( i = 0 ; i < 32 ; i ++ ){
				bit = ~ow->beat_flag[hi] & CPU_OPEN( hi ) ;
				if( bit & ( 1u << i ) ){
					bit = 1u << i ;
					no = i ;
					if( !( got[hi] & bit ) ) goto found ;
				}
			}
		}
		for( hi = 0 ; hi < 2 ; hi ++ ){
			for( i = 0 ; i < 32 ; i ++ ){
				bit = CPU_OPEN( hi ) ;
				if( bit & ( 1u << i ) ){
					bit = 1u << i ;
					no = i ;
					if( !( got[hi] & bit ) ) goto found ;
				}
			}
		}
#undef CPU_OPEN
found:
		got[hi] |= bit ;
		sel_w.pick_flag[side] |= 0x11 << pl_w->timer1 ;
		no += hi * 32 ;
#if defined(HOST_PORT) && defined(TARGET_DC)
		no = fighter_draw_id( no ) ;
#endif
		pl_work[pl_w->timer1 * 2 + side].load_type = no ;
		pl_work[pl_w->timer1 * 2 + side].pl_type = pl_work[pl_w->timer1 * 2 + side].load_type ;
		pl_work[pl_w->timer1 * 2 + side].pl_personal = FIGHTER_FIELD( no, sel_personal_tbl, assist ) ;
	}
}

/*==============================================================*/
/*	End of File.												*/
/*==============================================================*/
/* "sel_cpu.c" End of File	*/
