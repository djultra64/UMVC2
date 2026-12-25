/* The home game's mode 8: the ranking's sheets. */
#include "player.h"
#include "shinobi.h"
#include "dm.h"
#include "secret.h"

static Sint8 mode8_line ;	/* the line mode8_view scrolls to */
#ifdef HOST_PORT
extern void host_ranking_music( int open ) ;
#endif

/****************************************************************/
/*			Mode 8: the three sheets to choose from				*/
/****************************************************************/
void mode8_main( void )
{
	Uint16 sw ;

#ifdef HOST_PORT
	host_ranking_music( 1 ) ;
#endif
	sw = menu_sw_get( 3 ) ;
	switch( Sys->r_no_3 ){
	case 0 :
		Sys->r_no_4 = 0 ;
		Palette_Init() ;
		Texture_Init() ;
		TexLoad( 18 ) ;
	case 1 :
		Sys->r_no_3 = 2 ;
		Sys->r_no_5 = 0 ;
		work_init() ;
		dm_obj_set( 8, obj_dm0f ) ;
		dm0c_wall_paper( 7 ) ;
		headline_set( 13 ) ;
		dm0f_mode8_set() ;
		headline_sub_set( 13 ) ;
		fade_set( 0xff000000, 10, FADE_IN ) ;
		break ;
	case 2 :
		if( !fade_cnt() ){
			Sys->r_no_4 = ud_select_loop( sw, Sys->r_no_4, 2 ) ;
			if( decide_ck() ){
				na_req( 2 ) ;
				fade_set( 0xff000000, 10, FADE_OUT ) ;
				if( Sys->r_no_4 == 2 ){
					Sys->r_no_3 = 4 ;
					return ;
				}
				Sys->r_no_3 = 3 ;
				return ;
			}
			if( cancel_ck() ){
				na_req( 3 ) ;
				Sys->r_no_3 = 4 ;
				fade_set( 0xff000000, 10, FADE_OUT ) ;
				return ;
			}
		}
		break ;
	case 3 :
		if( !fade_cnt() ) mode8_view( sw ) ;
		break ;
	case 4 :
		if( !fade_cnt() ){
#ifdef HOST_PORT
			host_ranking_music( 0 ) ;
#endif
			Sys->r_no_1 = 0 ;
		}
		break ;
	}
}

/****************************************************************/
/*			Mode 8: a sheet, scrolled up and down				*/
/****************************************************************/
void mode8_view( Uint16 sw )
{
	switch( Sys->r_no_5 ){
	case 0 :
		work_init() ;
		Sys->r_no_5 = 1 ;
		Sys->r_no_6 = 0 ;
		Sys->r_no_7 = 0 ;
		Sys->cnt_3 = 0 ;
		mode8_line = 0 ;
		dm_obj_set( 8, obj_dm0f ) ;
		dm0c_wall_paper( 7 ) ;
		headline_set( 14 ) ;
		dm0f_mode8_sheet_set() ;
		dm0f_mode8_frame_set() ;
		dm0f_mode8_title_set() ;
		fade_set( 0xff000000, 10, FADE_IN ) ;
		break ;
	case 1 :
		if( fade_cnt() ) break ;
		else if( !Sys->r_no_7 ){
			mode8_line = ud_select_stop( sw, Sys->r_no_6, 17 ) ;
			if( Sys->r_no_6 != mode8_line ){
				if( Sys->r_no_6 >= mode8_line ) Sys->r_no_7 = 1 ;
				else Sys->r_no_7 = 2 ;
				Sys->cnt_3 = 11 ;
				Sys->r_no_5 = 2 ;
			}
		}
		goto cancel ;
	case 2 :
		Sys->cnt_3 -- ;
		if( Sys->cnt_3 == 0 ){
			Sys->r_no_7 = 0 ;
			Sys->r_no_6 = mode8_line ;
			Sys->r_no_5 = 1 ;
		}
	cancel :
		if( cancel_ck() ){
			na_req( 3 ) ;
			Sys->r_no_5 = 3 ;
			fade_set( 0xff000000, 10, FADE_OUT ) ;
		}
		break ;
	case 3 :
		if( !fade_cnt() ) Sys->r_no_3 = 1 ;
		break ;
	}
}
