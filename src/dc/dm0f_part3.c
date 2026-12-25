/* DM0F, a part whose model follows Sys->r_no_4, the item chosen. */
#include "player.h"

void dm0f_part3_move( PLAYER_WORK *w ) ;

void dm0f_part3_set( void )
{
	PLAYER_WORK *w ;

	if( ( w = work_get( 0, CHAIN_PIT, LIST_END ) ) ){
		w->disp_flag = 1 ;
		w->jmp_addr = dm0f_part3_move ;
		w->type = 138 ;
	}
}

void dm0f_part3_move( PLAYER_WORK *w )
{
#ifdef HOST_PORT
	w->disp_flag = Sys->r_no_4 != 2 ;
#endif
	w->obj = obj_dm0f->obj[Sys->r_no_4 + 138] ;
}
