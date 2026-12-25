/* DM0F, a part chosen by CS_Secret_Work.unk_11; nothing sets it. */
#include "player.h"

void dm0f_part4_nop( PLAYER_WORK *w ) ;

void dm0f_part4_set( void )
{
	PLAYER_WORK *w ;

	if( ( w = work_get( 0, CHAIN_PIT, LIST_END ) ) ){
		w->disp_flag = 1 ;
		w->jmp_addr = dm0f_part4_nop ;
		w->obj = obj_dm0f->obj[127 - CS_Secret_Work.unk_11] ;
	}
}

void dm0f_part4_nop( PLAYER_WORK *w )
{
}
