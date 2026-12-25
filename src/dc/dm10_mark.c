/* DM10, a mark beside the memory card menu's line (Sys->r_no_4); nothing sets it. */
#include "player.h"

void dm10_mark_move( PLAYER_WORK *w ) ;

static Float dm10_mark_y[3] = { 3.77f, 1.69f, -0.39f } ;

void dm10_mark_set( void )
{
	PLAYER_WORK *w ;

	if( !( w = work_get( 0, CHAIN_PIT, LIST_END ) ) ) return ;
	w->disp_flag = 1 ;
	w->jmp_addr = dm10_mark_move ;
	w->obj = obj_dm10->obj[73] ;
	w->obj_flag = OBJ_POS ;
	w->pos.z = -12.99f ;
}

void dm10_mark_move( PLAYER_WORK *w )
{
	w->pos.y = dm10_mark_y[Sys->r_no_4] ;
}
