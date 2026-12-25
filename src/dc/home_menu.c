/* The home game's mode menu, the system's task 3: the main menu's ring of modes, OPTION, the
   SECRET FACTOR and its shop, the memory card menu and the records. */
#include "player.h"
#include "shinobi.h"
#include "dm.h"

#ifdef HOST_PORT
#include "port_actions.h"
#include "ultimate_combat.h"
#include "port_profile.h"
#include "port_menu.h"
extern int host_opt_on( void ) ;
extern void host_opt_mode( void ) ;
extern void host_font_start( void ) ;
extern void host_font_stop( void ) ;
extern void host_font_frame( void ) ;
extern void host_menu_set( void ) ;
extern int host_handler_pill( int h ) ;
extern int host_pill_move( Uint16 sw, int pill ) ;
extern int host_option_direct( void ) ;
extern int host_opt_unlock( void ) ;
extern void host_opt_unlock_toggle( void ) ;
extern Sint8 host_pill_handler[] ;
extern void option_host( OPTION_WORK *ow ) ;
#endif
extern void entry_init( PLAYER_WORK *pl_w ) ;
extern void disp_menu( void ) ;
extern void dm0c_wall_paper( int no ) ;
extern void dm0c_vm_win_set( int st ) ;
extern void dm0c_vm_msg_set( void ) ;
extern void home_menu_set( void ) ;
extern void headline_sub_set( int no ) ;
extern void option_game_set( void ) ;
extern void option_key_set( void ) ;
extern void option_adjust_set( void ) ;
extern void disp_adjust_clear( void ) ;
extern void sys_set_init( int kind ) ;
extern void stereo_set( void ) ;
extern void mono_set( void ) ;
extern void Vib_req( int pl_no, int no ) ;
extern void disp_adjust_set( void ) ;
extern void d_point_get( void ) ;
extern void v_point_get( void ) ;
extern int decide_ck( void ) ;
extern int cancel_ck( void ) ;
extern int decide_cancel_ck( void ) ;

void home_menu_init( void ) ;
int home_menu_2p_ck( void ) ;
void home_menu_select( void ) ;
void home_menu_mode( void ) ;
int home_menu_sw_ck( Uint16 side ) ;
void home_menu_decide( void ) ;
void home_game_start( void ) ;
void option_main( void ) ;
void option_return( void ) ;
void option_exit( OPTION_WORK *ow ) ;
void option_game( OPTION_WORK *ow ) ;
void option_key( OPTION_WORK *ow ) ;
void option_adjust( OPTION_WORK *ow ) ;
void option_end( OPTION_WORK *ow ) ;
void secret_factor( void ) ;
void vm_menu( void ) ;
void mode8_main( void ) ;
void option_key_move( OPTION_WORK *ow, Uint16 side ) ;
int lr_select( Uint16 sw, int no, int max, int mode ) ;
int ud_select_loop( Uint16 sw, int no, int max ) ;

static Sint32 stereo_keep ;	/* the sound output as OPTION found it */
static Uint16 menu_trg ;	/* both sides' newly pressed buttons */
static Uint16 menu_now ;	/* and those held */
static Float adjust_x_keep ;	/* the screen position as SCREEN ADJUST found it */
static Float adjust_y_keep ;
static Sint32 screen_keep ;

static VEC3 light_dir = { 0.0f, 1.0f, 1.0f } ;	/* the menu's light */

/****************************************************************/
/*			The mode menu, each frame							*/
/****************************************************************/
void home_menu( void )
{
	static void ( *home_menu_jmp[] )( void ) = {
		home_menu_init, home_menu_select, home_menu_mode
	} ;
#ifdef HOST_PORT
	int step = Sys->r_no_1, page = Sys->r_no_4 ;
#endif

	if( soft_reset_ck( 1 ) ) return ;
	menu_trg = sw_work[0].on | sw_work[1].on ;
	menu_now = sw_work[0].now | sw_work[1].now ;
	home_menu_jmp[Sys->r_no_1]() ;
#ifdef HOST_PORT
	host_home_controls( Sys->r_no_0 == 3, step != Sys->r_no_1 || page != Sys->r_no_4 ) ;
	host_font_frame() ;	/* the options' text, made for the frame */
#endif
	Work_move( 11 ) ;
	Work_move( 12 ) ;
	SysTransSet( disp_menu ) ;
}

/****************************************************************/
/*			Its set-up, and its music							*/
/****************************************************************/
void home_menu_init( void )
{
	if( Sys->r_no_2 == 0 ){
#ifdef HOST_PORT
		ultimate_end() ;
#endif
		Sys->r_no_2 ++ ;
#ifdef HOST_PORT
		/* There is no SCREEN ADJUST here to set the picture right again: a position saved by the console is ignored */
		if( host_opt_on() && ( option_w.adjust_x != 0.0f || option_w.adjust_y != 0.0f ) ){
			option_w.adjust_x = option_w.adjust_y = 0.0f ;
			disp_adjust_clear() ;
		}
#endif
		Palette_Init() ;
		Texture_Init() ;
		TexLoad( 16 ) ;
		work_init() ;
		scr_work_init() ;
		fade_init() ;
		back_color_set( 0 ) ;
		light_dir_set( &light_dir ) ;
		light_amb_set( 1.0f ) ;
		Sys->cnt_0 = 0 ;
		home_menu_set() ;
		dm0c_wall_paper( 0 ) ;
		fade_set( 0xff000000, 25, FADE_IN ) ;
	} else if( Sys->ended_mode >= 0 ){
		if( Sys->ended_mode == HOME_ARCADE || Sys->ended_mode == HOME_VERSUS || Sys->ended_mode == HOME_TRAINING
		 || Sys->ended_mode == HOME_SCORE || Sys->ended_mode == HOME_NETWORK ){
			stream_req( 28 ) ;
			s3l_fade_in_set( 1 ) ;
			stream_start() ;
		}
		Sys->r_no_1 ++ ;
		Sys->r_no_2 = 0 ;
	} else {
		Sys->r_no_1 ++ ;
		Sys->r_no_2 = 0 ;
		stream_req( 28 ) ;
		s3l_fade_in_set( 1 ) ;
		stream_start() ;
	}
}

/****************************************************************/
/*			1 if a side has no pad: VERSUS can't be chosen		*/
/****************************************************************/
int home_menu_2p_ck( void )
{
	if( !( port_peri[0]->info->type & PDD_DEVTYPE_CONTROLLER ) || !( port_peri[1]->info->type & PDD_DEVTYPE_CONTROLLER ) ) return 1 ;
	return 0 ;
}

#ifdef HOST_PORT
static void local_menu_select( void )
{
	int accept = ( menu_trg & KEY_START ) || home_menu_sw_ck( 0 ) || home_menu_sw_ck( 1 ) ;

	/* One command per frame, including when both players move. */
	if( accept && ( menu_trg & KEY_HK ) ) return ;
	if( menu_trg & KEY_HK ) host_navigation_move( NAV_BACK ) ;
	else if( accept ) host_navigation_move( NAV_ACCEPT ) ;
	else switch( menu_trg & KEY_LEVER ){
	case KEY_LEFT: host_navigation_move( NAV_LEFT ) ; break ;
	case KEY_RIGHT: host_navigation_move( NAV_RIGHT ) ; break ;
	case KEY_UP: host_navigation_move( NAV_UP ) ; break ;
	case KEY_DOWN: host_navigation_move( NAV_DOWN ) ; break ;
	}
}
#endif

/****************************************************************/
/*			The cursor on the ring of modes						*/
/****************************************************************/
void home_menu_select( void )
{
	static Sint8 ud_tbl[10] = { 4, 2, 1, 0, 0, 8, 7, 6, 6, 6 } ;

	if( !Sys->r_no_2 ){
		if( fade_cnt() ) return ;
		Sys->r_no_2 ++ ;
		Sys->cnt_1 = 8 ;
		Sys->cnt_0 = Sys->home_mode ;
	} else if( Sys->r_no_2 == 1 ){
		if( !Sys->cnt_1 ){
#ifdef HOST_PORT
			if( host_opt_on() ){
				local_menu_select() ;
				return ;
			}
#endif
			if( menu_trg & KEY_LEFT ){
				if( Sys->cnt_0 >= 5 ){
					Sys->cnt_0 ++ ;
					if( Sys->cnt_0 > 8 ) Sys->cnt_0 = 5 ;
					if( Sys->cnt_0 == 5 ) Sys->cnt_0 = 6 ;
				} else {
					Sys->cnt_0 -- ;
					if( Sys->cnt_0 == 1 && home_menu_2p_ck() ) Sys->cnt_0 = 0 ;
					if( Sys->cnt_0 < 0 ) Sys->cnt_0 = 4 ;
				}
				na_req( 1 ) ;
				Sys->cnt_1 = 4 ;
			}
			if( menu_trg & KEY_RIGHT ){
				if( Sys->cnt_0 >= 5 ){
					Sys->cnt_0 -- ;
					if( Sys->cnt_0 < 5 ) Sys->cnt_0 = 8 ;
					if( Sys->cnt_0 == 5 ) Sys->cnt_0 = 8 ;
				} else {
					Sys->cnt_0 ++ ;
					if( Sys->cnt_0 == 1 && home_menu_2p_ck() ) Sys->cnt_0 = 2 ;
					if( Sys->cnt_0 >= 5 ) Sys->cnt_0 = 0 ;
				}
				na_req( 1 ) ;
				Sys->cnt_1 = 4 ;
			}
			if( ( menu_trg & KEY_UP ) || ( menu_trg & KEY_DOWN ) ){
				if( Sys->cnt_0 >= 5 ){
					Sys->cnt_0 = ud_tbl[Sys->cnt_0 - 5] ;
					if( Sys->cnt_0 == 1 && home_menu_2p_ck() ) Sys->cnt_0 = 0 ;
				} else {
					Sys->cnt_0 = ud_tbl[Sys->cnt_0 + 5] ;
				}
				na_req( 1 ) ;
				Sys->cnt_1 = 4 ;
			}
			if( Sys->cnt_0 == 1 && home_menu_2p_ck() ) Sys->cnt_0 = 0 ;
			Sys->home_mode = Sys->cnt_0 ;
			home_menu_decide() ;
		} else {
			if( -- Sys->cnt_1 < 0 ) Sys->cnt_1 = 0 ;
		}
	} else {
		if( fade_cnt() ) return ;
#ifdef HOST_PORT
		ultimate_end() ;
		if( host_opt_on() ){
			Work_chain_init( CHAIN_FRONT ) ;
			host_font_stop() ;
		}
#endif
		Sys->game_status = 64 ;
		Sys->r_no_0 = 1 ;
		Sys->r_no_1 = 7 ;
		Sys->r_no_2 = Sys->r_no_3 = Sys->r_no_4 = Sys->r_no_5 = Sys->r_no_6 = Sys->r_no_7
			= Sys->cnt_0 = Sys->cnt_1 = Sys->cnt_2 = Sys->cnt_3 = 0 ;
		Sys->home_mode = HOME_ARCADE ;
		Sys->ended_mode = 0 ;
	}
}

/****************************************************************/
/*			The mode chosen, each frame							*/
/****************************************************************/
void home_menu_mode( void )
{
	static void ( *home_mode_jmp[] )( void ) = {
		home_game_start, home_game_start, home_game_start, option_main, vm_menu,
		home_game_start, secret_factor, home_game_start, mode8_main
	} ;

	if( Sys->home_mode != HOME_NETWORK && fade_cnt() ) return ;
#ifdef HOST_PORT
	if( host_opt_on() && !Sys->r_no_3 && Sys->home_mode != HOME_OPTION ){
		Work_chain_init( CHAIN_FRONT ) ;
		host_font_stop() ;
	}
#endif
	home_mode_jmp[Sys->home_mode]() ;
}

/****************************************************************/
/*			A side's decide button								*/
/****************************************************************/
int home_menu_sw_ck( Uint16 side )
{
	Uint16 sw ;

#ifdef HOST_PORT
	if( host_opt_on() ) return ( sw_work[side].on & KEY_LK ) != 0 ;
#endif
	if( port_peri[side]->support & ( PDD_DGT_TC | PDD_DGT_TZ ) ) sw = KEY_LK | KEY_A2 ;
	else sw = KEY_LK ;
	if( sw_work[side].on & sw ) return 1 ;
	return 0 ;
}

/****************************************************************/
/*			A mode is decided: the sides that play, and the		*/
/*			mode's rules										*/
/****************************************************************/
void home_menu_decide( void )
{
	PLAYER_WORK *pl_w ;
	Sint8 side = 0 ;
	Sint8 i ;

	if( ( sw_work[0].on & KEY_START ) || home_menu_sw_ck( 0 ) ) side = 1 ;
	if( ( sw_work[1].on & KEY_START ) || home_menu_sw_ck( 1 ) ) side += 2 ;
	if( side != 0 ){
		Sys->r_no_1 ++ ;
		Sys->r_no_2 = 0 ;
		Sys->r_no_3 = 0 ;
		Sys->r_no_4 = 0 ;
		Sys->r_no_5 = 0 ;
		Sys->r_no_6 = 0 ;
		Sys->r_no_7 = 0 ;
		Sys->cnt_0 = 0 ;
		Sys->cnt_1 = 0 ;
		Sys->cnt_2 = 0 ;
		Sys->cnt_3 = 0 ;
		Sys->entry_side = 0 ;
		sys_set_load() ;
		training_init() ;
		switch( Sys->home_mode ){
		case HOME_ARCADE :
			sys_set_load() ;
			break ;
		case HOME_VERSUS :
			Sys->event_flag = 1 ;
			Sys->damage_level = 1 ;
			break ;
		case HOME_TRAINING :
			Sys->no_challenge_flag = -1 ;
			Sys->round_time_no = 3 ;
			Sys->speed_fix = 1 ;
			training_work.side = 0 ;
#ifndef HOST_PORT
			mode_cnt_up() ;
#endif
			break ;
		case HOME_OPTION :
			break ;
		case HOME_CARD :
			break ;
		case HOME_NETWORK :
			Sys->home_mode = HOME_ARCADE ;
			sys_set_load() ;
			break ;
		case HOME_SECRET :
			break ;
		case HOME_SCORE :
			Sys->cont_enable = 0 ;
			Sys->no_challenge_flag = -1 ;
			Sys->renda_level = 1 ;
			Sys->round_time_no = 2 ;
			Sys->damage_level = 1 ;
			Sys->speed_fix = 1 ;
#ifndef HOST_PORT
			mode_cnt_up() ;
#endif
			break ;
		case HOME_RECORDS :
			break ;
		}
		Sys->ended_mode = Sys->home_mode ;
		if( Sys->no_challenge_flag ){
			if( ( sw_work[0].on & KEY_START ) || home_menu_sw_ck( 0 ) ) side = 1 ;
			if( ( sw_work[1].on & KEY_START ) || home_menu_sw_ck( 1 ) ) side = 2 ;
		}
		if( Sys->event_flag ) side = 3 ;
		Sys->entry_side = side ;
		Sys->new_side = side ;
		Sys->game_status = 96 ;
		for( i = 0 ; i < 6 ; i ++ ){
			pl_w = &pl_work[i] ;
			memset( pl_w, 0, sizeof( PLAYER_WORK ) ) ;
			pl_w->pl_index = i ;
			entry_init( pl_w ) ;
		}
		if( Sys->entry_side & 1 ) pl_work[0].entry_routine_1 = ENTRY_PLAY ;
		if( Sys->entry_side & 2 ) pl_work[1].entry_routine_1 = ENTRY_PLAY ;
		pl_work[0].side_bit = 1 ;
		pl_work[1].side_bit = 2 ;
		na_req( 2 ) ;
		fade_set( 0xff000000, 10, FADE_OUT ) ;
	} else if( ( sw_work[0].on & KEY_HK ) || ( sw_work[1].on & KEY_HK ) ){
		Sys->r_no_2 = 2 ;
		na_req( 3 ) ;
		fade_set( 0xff000000, 10, FADE_OUT ) ;
	}
}

/****************************************************************/
/*			A game's mode: into the game						*/
/****************************************************************/
void home_game_start( void )
{
	PLAYER_WORK *pl_w ;
	Sint8 i ;

	if( fade_cnt() ) return ;
#ifdef HOST_PORT
	/* A controller may have disappeared while the confirmation faded out. */
	if( host_opt_on() && Sys->home_mode == HOME_VERSUS && !host_two_controllers() ){
		host_menu_return_rules( host_navigation()->rules ) ;	/* back on the page it was chosen on */
		sys_set_load() ;
		Sys->r_no_1 = Sys->r_no_2 = 0 ;
		return ;
	}
	session_begin( Sys->home_mode, host_opt_on() ? host_navigation()->rules : RULE_ORIGINAL ) ;
	vms_work.d_point = vms_work.v_point = 0 ;
	/* Count the game only once its rule is known. */
	if( Sys->home_mode == HOME_TRAINING || Sys->home_mode == HOME_SCORE ) mode_cnt_up() ;
#endif
	Sys->r_no_0 = 2 ;
	Sys->r_no_1 = 0 ;
	Sys->r_no_2 = 0 ;
	Sys->r_no_3 = 0 ;
	Sys->r_no_4 = 0 ;
	Sys->r_no_5 = 0 ;
	Sys->r_no_6 = 0 ;
	Sys->r_no_7 = 0 ;
	Sys->cnt_0 = 0 ;
	Sys->cnt_1 = 0 ;
	Sys->cnt_2 = 0 ;
	Sys->cnt_3 = 0 ;
	Sys->game_status = 96 ;
	for( i = 0 ; i < 6 ; i ++ ){
		pl_w = &pl_work[i] ;
		memset( pl_w, 0, sizeof( PLAYER_WORK ) ) ;
		pl_w->pl_index = i ;
		entry_init( pl_w ) ;
	}
	if( Sys->entry_side & 1 ) pl_work[0].entry_routine_1 = ENTRY_PLAY ;
	if( Sys->entry_side & 2 ) pl_work[1].entry_routine_1 = ENTRY_PLAY ;
	pl_work[0].side_bit = 1 ;
	pl_work[1].side_bit = 2 ;
	stream_stop() ;
}

/****************************************************************/
/*			OPTION: its four items								*/
/****************************************************************/
void option_main( void )
{
	static void ( *option_jmp[] )( OPTION_WORK *ow ) = {
		option_game, option_key, option_adjust, option_exit, option_end
	} ;

#ifdef HOST_PORT
	OPTION_WORK before = option_w ;
	host_opt_mode() ;	/* the host's keys: Enter and Escape act as confirm and cancel while OPTION MODE runs */
#endif
	switch( Sys->r_no_3 ){
	case 0 :
		if( fade_cnt() ) return ;
#ifdef HOST_PORT
		if( host_opt_on() && host_option_direct() ){	/* the main menu's NETWORK: its page, without the pills */
			Sys->r_no_3 = 4 ;
			Sys->r_no_4 = host_option_direct() ;
			Sys->r_no_5 = Sys->r_no_6 = Sys->r_no_7 = 0 ;
			stereo_keep = conf_stereo ;
			host_font_start() ;
			break ;
		}
#endif
		Sys->r_no_3 ++ ;
		Sys->cnt_0 = Sys->r_no_4 ;
#ifdef HOST_PORT
		if( host_opt_on() ) Sys->cnt_0 = host_handler_pill( Sys->r_no_4 ) ;	/* the pill of the page it came back from */
#endif
		Sys->r_no_4 = 0 ;
		Sys->r_no_5 = 0 ;
		Sys->r_no_6 = 0 ;
		Sys->r_no_7 = 0 ;
		stereo_keep = conf_stereo ;
#ifdef HOST_PORT
		if( host_opt_on() ) host_font_start() ;
#endif
	case 1 :
		Work_chain_init( CHAIN_PIT ) ;
		Work_chain_init( CHAIN_FRONT ) ;
		dm0c_wall_paper( 1 ) ;
		headline_set( 1 ) ;
		headline_sub_set( 1 ) ;
#ifdef HOST_PORT
		if( host_opt_on() ) host_menu_set() ;
		else
#endif
		option_menu_set() ;
		Sys->r_no_3 ++ ;
		fade_set( 0xff000000, 10, FADE_IN ) ;
#ifdef HOST_PORT
		if( !host_opt_on() )
#endif
		disp_adjust_set() ;
		break ;
	case 2 :
		if( !fade_cnt() ) Sys->r_no_3 ++ ;
		break ;
	case 3 :
		if( decide_ck() ){
			Sys->r_no_3 ++ ;
			Sys->r_no_4 = Sys->cnt_0 ;
#ifdef HOST_PORT
			if( host_opt_on() ) Sys->r_no_4 = host_pill_handler[Sys->cnt_0] ;
#endif
			goto fade ;
		} else if( cancel_ck() ){
			Sys->r_no_3 ++ ;
			Sys->r_no_4 = 3 ;
		fade :
			Sys->r_no_5 = 0 ;
			Sys->r_no_6 = 0 ;
			Sys->r_no_7 = 0 ;
			fade_set( 0xff000000, 10, FADE_OUT ) ;
		} else {
#ifdef HOST_PORT
			if( host_opt_on() ) Sys->cnt_0 = host_pill_move( menu_sw_get( 3 ), Sys->cnt_0 ) ;
			else
#endif
			Sys->cnt_0 = ud_select_loop( menu_sw_get( 3 ), Sys->cnt_0, 3 ) ;
		}
		break ;
	case 4 :
#ifdef HOST_PORT
		if( Sys->r_no_4 >= 5 ) option_host( &option_w ) ;
		else
#endif
		option_jmp[Sys->r_no_4]( &option_w ) ;
		break ;
	}
#ifdef HOST_PORT
	if( host_opt_on() && __builtin_memcmp( &before, &option_w, sizeof before ) )
		vms_profile_save( 1 ) ;
#endif
}

/****************************************************************/
/*			Back to the mode menu								*/
/****************************************************************/
void option_return( void )
{
	Sys->r_no_2 = 0 ;
	Sys->r_no_3 = 0 ;
	fade_set( 0xff000000, 10, FADE_OUT ) ;
}

/****************************************************************/
/*			OPTION's EXIT: the points, and the auto save		*/
/****************************************************************/
void option_exit( OPTION_WORK *ow )
{
#ifdef HOST_PORT
	/* No save screens: a mode runs only once the fade out is done, so the card is written here, at once, and OPTION
	   ends in the same black. Only a failed write shows, as the host's Retry question between frames. */
	if( vms_work.d_point ) d_point_get() ;
	if( vms_work.v_point ) v_point_get() ;
	if( vms_work.file_flag == 1 ) vms_task_save_all( vms_work.file_port, 0 ) ;
	Sys->r_no_4 = 4 ;
	Sys->r_no_5 = Sys->r_no_6 = Sys->r_no_7 = 0 ;
#else
	int ret ;

	menu_sw_get( 3 ) ;
	switch( Sys->r_no_6 ){
	case 0 :
		if( vms_work.file_flag != 1 ){
			Sys->r_no_4 = 4 ;
			Sys->r_no_5 = Sys->r_no_6 = Sys->r_no_7 = 0 ;
			if( vms_work.d_point ) d_point_get() ;
			if( vms_work.v_point ) v_point_get() ;
			break ;
		}
		Sys->r_no_6 ++ ;
		Sys->r_no_7 = 0 ;
		work_init() ;
		dm0c_wall_paper( 9 ) ;
		Sys->cnt_0 = 120 ;
		vms_work.card_task_step[0][0] = vms_work.card_task_step[0][1] = 0 ;
		vms_work.card_task_step[1][0] = vms_work.card_task_step[1][1] = 0 ;
		if( vms_work.d_point && vms_work.v_point ){
			vms_work.vm_msg[0] = 3 ;
			dm0c_vm_msg_set() ;
			vms_work.vm_msg[1] = 1 ;
			dm0c_vm_win_set( vms_work.vm_msg[1] ) ;
			fade_set( 0xff000000, 10, FADE_IN ) ;
		} else if( vms_work.d_point ){
			vms_work.vm_msg[0] = 1 ;
			goto msg ;
		} else if( vms_work.v_point ){
			vms_work.vm_msg[0] = 2 ;
		msg :
			dm0c_vm_msg_set() ;
			vms_work.vm_msg[1] = 1 ;
			dm0c_vm_win_set( vms_work.vm_msg[1] ) ;
			fade_set( 0xff000000, 10, FADE_IN ) ;
			break ;
		} else {
			Sys->cnt_0 = 1 ;
			fade_set( 0xff000000, 10, FADE_IN ) ;
		}
		break ;
	case 1 :
		if( !fade_cnt() ) Sys->r_no_6 ++ ;
		break ;
	case 2 :
		if( cancel_ck() ) Sys->cnt_0 = 1 ;
		if( Sys->cnt_0 -- == 0 ){
			Sys->r_no_6 ++ ;
			vms_work.vm_msg[0] = 4 ;
			dm0c_vm_msg_set() ;
			vms_work.vm_msg[1] = 2 ;
			dm0c_vm_win_set( vms_work.vm_msg[1] ) ;
			if( vms_work.d_point ) d_point_get() ;
			if( vms_work.v_point ) v_point_get() ;
		}
		return ;
	case 3 :
		ret = vms_task_save_all( vms_work.file_port, 0 ) ;
		if( ret == 2 ) return ;
		if( ret == 1 ){
			Sys->r_no_6 = 4 ;
			Sys->cnt_0 = 60 ;
			vms_work.vm_msg[0] = 5 ;
			dm0c_vm_msg_set() ;
		} else if( ret == 0 ){
			Sys->r_no_6 = 5 ;
			vms_work.vm_msg[0] = 6 ;
			dm0c_vm_msg_set() ;
		} else if( ret == 3 ){
			Sys->r_no_6 = 5 ;
			vms_work.vm_msg[0] = 7 ;
			dm0c_vm_msg_set() ;
		}
		return ;
	case 4 :
		if( decide_cancel_ck() ) Sys->cnt_0 = 1 ;
		if( Sys->cnt_0 -- == 0 ){
			Sys->r_no_6 = 6 ;
			fade_set( 0xff000000, 10, FADE_OUT ) ;
		}
		break ;
	case 5 :
		if( !decide_cancel_ck() ) break ;
		vms_work.file_flag = 0 ;
		Sys->r_no_6 = 6 ;
		fade_set( 0xff000000, 10, FADE_OUT ) ;
		break ;
	case 6 :
		if( !fade_cnt() ){
			Sys->r_no_4 = 4 ;
			Sys->r_no_5 = Sys->r_no_6 = Sys->r_no_7 = 0 ;
		}
		break ;
	}
#endif
}

/****************************************************************/
/*			GAME OPTION's lines									*/
/****************************************************************/
void opt_difficulty( OPTION_WORK *ow )
{
	conf_difficulty = lr_select( menu_sw_get( 3 ), conf_difficulty, 7, 2 ) ;
	ow->difficulty = conf_difficulty ;
}

void opt_time( OPTION_WORK *ow )
{
	conf_round_time = lr_select( menu_sw_get( 3 ), conf_round_time, 3, 2 ) ;
	ow->round_time = conf_round_time ;
}

void opt_damage( OPTION_WORK *ow )
{
	conf_damage_level = lr_select( menu_sw_get( 3 ), conf_damage_level, 3, 2 ) ;
	ow->damage_level = conf_damage_level ;
}

void opt_speed( OPTION_WORK *ow )
{
	conf_speed_fix = lr_select( menu_sw_get( 3 ), conf_speed_fix, 2, 2 ) ;
	ow->speed_fix = conf_speed_fix ;
}

void opt_sound( OPTION_WORK *ow )
{
	conf_stereo = lr_select( menu_sw_get( 3 ), conf_stereo, 1, 2 ) ;
	if( ow->stereo != conf_stereo ){
		if( conf_stereo ) stereo_set() ;
		else mono_set() ;
		ow->stereo = conf_stereo ;
	}
}

void opt_default( OPTION_WORK *ow )
{
	if( decide_ck() ) sys_set_init( 1 ) ;
}

void opt_exit( OPTION_WORK *ow )
{
	if( decide_ck() ) option_return() ;
}

#ifdef HOST_PORT
/* UNLOCK ALL, which the host keeps: either way along, or the decide button, turns it over */
void opt_unlock( OPTION_WORK *ow )
{
	if( menu_sw_get( 3 ) & ( KEY_LEFT | KEY_RIGHT ) ){
		host_opt_unlock_toggle() ;
		na_req( 4 ) ;
	} else if( decide_ck() ) host_opt_unlock_toggle() ;
}
#endif

/****************************************************************/
/*			GAME OPTION											*/
/****************************************************************/
void option_game( OPTION_WORK *ow )
{
	static void ( *option_game_jmp[] )( OPTION_WORK *ow ) = {
		opt_difficulty, opt_time, opt_damage, opt_speed, opt_sound,
#ifdef HOST_PORT
		opt_unlock,
#endif
		opt_default, opt_exit
	} ;
	Uint16 sw ;

	if( !Sys->r_no_5 ){
		Work_chain_init( CHAIN_PIT ) ;
		Work_chain_init( CHAIN_FRONT ) ;
		Sys->r_no_5 ++ ;
		Sys->cnt_0 = 0 ;
		dm0c_wall_paper( 1 ) ;
		headline_set( 0 ) ;
		headline_sub_set( 0 ) ;
		option_game_set() ;
		fade_set( 0xff000000, 10, FADE_IN ) ;
	} else if( Sys->r_no_5 == 1 ){
		if( !fade_cnt() ) Sys->r_no_5 ++ ;
	} else if( cancel_ck() ){
		option_return() ;
	} else {
		sw = menu_sw_get( 3 ) & KEY_LEVER ;
		if( sw == KEY_UP || sw == KEY_DOWN ){
			Sys->cnt_0 = ud_select_loop( menu_sw_get( 3 ), Sys->cnt_0, sizeof option_game_jmp / sizeof option_game_jmp[0] - 1 ) ;
		} else {
			option_game_jmp[Sys->cnt_0]( ow ) ;
		}
	}
}

/****************************************************************/
/*			BUTTON CONFIG, both sides at once					*/
/****************************************************************/
void option_key( OPTION_WORK *ow )
{
	if( !Sys->r_no_5 ){
		Work_chain_init( CHAIN_PIT ) ;
		Work_chain_init( CHAIN_FRONT ) ;
		Sys->r_no_5 ++ ;
		Sys->option_cursor[0] = 0 ;
		Sys->option_cursor[1] = 0 ;
		Sys->cnt_3 = 0 ;
		Sys->cnt_0 = 0 ;
		dm0c_wall_paper( 1 ) ;
		headline_set( 2 ) ;
		headline_sub_set( 2 ) ;
		option_key_set() ;
		fade_set( 0xff000000, 10, FADE_IN ) ;
	} else if( Sys->r_no_5 == 1 ){
		if( !fade_cnt() ) Sys->r_no_5 ++ ;
	} else {
		if( ++ Sys->cnt_3 < 8 ) return ;
		else Sys->cnt_3 = 8 ;
		if( Sys->r_no_5 == 2 ){
			option_key_move( ow, 0 ) ;
			option_key_move( ow, 1 ) ;
		} else {
			option_return() ;
		}
	}
}

/****************************************************************/
/*			One side's button config							*/
/****************************************************************/
void option_key_move( OPTION_WORK *ow, Uint16 side )
{
	static Uint8 key_line_tbl[6] = { 0, 1, 2, 3, 4, 5 } ;
	Uint16 sw ;
	Uint16 key, new ;
	Uint16 i ;

	sw = menu_sw_get( 1 << side ) ;
	if( sw == KEY_UP || sw == KEY_DOWN ){
		Sys->option_cursor[side] = ud_select_loop( sw, Sys->option_cursor[side], 9 ) ;
		if( Sys->option_cursor[side] == 6 ) Sys->unk_72 = 0 ;
	} else if( sw == KEY_LEFT || sw == KEY_RIGHT ){
		if( Sys->option_cursor[side] < 6 ){
			i = key_line_tbl[Sys->option_cursor[side]] ;
			key = ow->key_config[side][i] ;
			new = lr_select( sw, ow->key_config[side][i], 11, 2 ) ;
			if( key != new ) ow->key_config[side][i] = new ;
		} else if( Sys->option_cursor[side] == 6 ){
			ow->vib_bit ^= ( 1 << side ) ;
			if( ow->vib_bit & ( 1 << side ) ) Vib_req( side, 8 ) ;
			na_req( 4 ) ;
		} else if( Sys->option_cursor[side] == 7 ){
			ow->com_time[side] ^= 1 ;
			na_req( 4 ) ;
		}
	} else if( home_menu_sw_ck( side ) ){
		if( Sys->option_cursor[side] == 8 ){
			for( i = 0 ; i < 6 ; i ++ ) ow->key_config[side][i] = i ;
			ow->com_time[side] = 0 ;
			ow->vib_bit &= ~( 1 << side ) ;
			na_req( 2 ) ;
		} else if( Sys->option_cursor[side] == 9 ){
			Sys->r_no_5 ++ ;
			na_req( 2 ) ;
		}
	} else if( sw_work[side].on & KEY_HK ){
		Sys->r_no_5 ++ ;
		na_req( 3 ) ;
	}
}

/****************************************************************/
/*			The screen moved, a dot at a time					*/
/****************************************************************/
void option_adjust_move( OPTION_WORK *ow )
{
	Uint16 sw ;

	sw = menu_sw_get( 3 ) ;
	if( sw & KEY_LEFT ){
		ow->adjust_x -- ;
		if( ow->adjust_x < -10.0f ) ow->adjust_x = -10.0f ;
		else na_req( 4 ) ;
	} else if( sw & KEY_RIGHT ){
		ow->adjust_x ++ ;
		if( ow->adjust_x > 10.0f ) ow->adjust_x = 10.0f ;
		else na_req( 4 ) ;
	}
	if( sw & KEY_UP ){
		ow->adjust_y -- ;
		if( ow->adjust_y < -10.0f ) ow->adjust_y = -10.0f ;
		else na_req( 4 ) ;
	} else if( sw & KEY_DOWN ){
		ow->adjust_y ++ ;
		if( ow->adjust_y > 10.0f ) ow->adjust_y = 10.0f ;
		else na_req( 4 ) ;
	}
}

/****************************************************************/
/*			SCREEN ADJUST										*/
/****************************************************************/
void option_adjust( OPTION_WORK *ow )
{
	Uint16 sw ;

	sw = menu_sw_get( 3 ) ;
	switch( Sys->r_no_5 ){
	case 0 :
		Work_chain_init( CHAIN_PIT ) ;
		Work_chain_init( CHAIN_FRONT ) ;
		Sys->r_no_5 ++ ;
		Sys->cnt_3 = 0 ;
		Sys->option_cursor[0] = 0 ;
		Sys->cnt_0 = 0 ;
		adjust_x_keep = ow->adjust_x ;
		adjust_y_keep = ow->adjust_y ;
		screen_keep = ow->adjust_size ;
		option_adjust_set() ;
		disp_adjust_clear() ;
		fade_set( 0xff000000, 10, FADE_IN ) ;
		break ;
	case 1 :
		if( fade_cnt() ) return ;
		if( ++ Sys->cnt_3 >= 8 ){
			Sys->r_no_5 ++ ;
			Sys->cnt_3 = 8 ;
		}
		break ;
	case 2 :
		Sys->cnt_0 = ud_select_loop( sw, Sys->cnt_0, 2 ) ;
		if( decide_ck() ) Sys->r_no_5 = 3 ;
		else if( cancel_ck() ) Sys->r_no_5 = 4 ;
		break ;
	case 3 :
		if( Sys->cnt_0 == 2 ) Sys->r_no_5 = 4 ;
		else if( Sys->cnt_0 == 1 ){
			Sys->r_no_5 = 2 ;
			sys_set_init( 4 ) ;
		} else if( cancel_ck() ) Sys->r_no_5 = 2 ;
		else if( Sys->cnt_0 == 0 ) option_adjust_move( ow ) ;
		break ;
	case 4 :
		option_return() ;
		break ;
	}
}

/****************************************************************/
/*			Leaving OPTION: the sound output to the console		*/
/****************************************************************/
void option_end( OPTION_WORK *ow )
{
	Sint32 mode ;

	if( fade_cnt() ) return ;
	fade_set( 0xff000000, 10, FADE_IN ) ;
	if( conf_stereo ) mode = SYD_CFG_STEREO ;
	else mode = SYD_CFG_MONO ;
	syCfgSetSoundMode( mode ) ;
#ifdef HOST_PORT
	host_font_stop() ;
#endif
	Work_chain_init( CHAIN_PIT ) ;
	Work_chain_init( CHAIN_FRONT ) ;
	Sys->r_no_1 = 1 ;
	Sys->r_no_2 = 0 ;
	Sys->r_no_3 = 0 ;
	Sys->r_no_4 = 0 ;
	Sys->r_no_5 = 0 ;
	Sys->r_no_6 = 0 ;
	Sys->r_no_7 = 0 ;
	home_menu_set() ;
	dm0c_wall_paper( 0 ) ;
}

/****************************************************************/
/*			A value moved by left and right: mode 1 stops it at	*/
/*			the ends, where it would go round; mode 2 sounds it	*/
/****************************************************************/
int lr_select( Uint16 sw, int no, int max, int mode )
{
	int stop, se, lever ;

	lever = sw & KEY_LEVER ;
	stop = mode & 1 ;
	se = mode & 2 ;
	if( lever == KEY_LEFT ){
		no -- ;
		if( stop ){
			if( no < 0 ) no = 0 ;
			else na_req( se ? 4 : 1 ) ;
		} else {
			if( no < 0 ) no = max ;
			na_req( se ? 4 : 1 ) ;
		}
	}
	if( lever == KEY_RIGHT ){
		no ++ ;
		if( stop ){
			if( no > max ) no = max ;
			else na_req( se ? 4 : 1 ) ;
		} else {
			if( no > max ) no = 0 ;
			na_req( se ? 4 : 1 ) ;
		}
	}
	if( 0 ){ na_req( 1 ) ; na_req( 4 ) ; }	/* left out of the build */
	return no ;
}

int lr_select_loop( Uint16 sw, int no, int max )
{
	return lr_select( sw, no, max, 0 ) ;
}

int lr_select_stop( Uint16 sw, int no, int max )
{
	return lr_select( sw, no, max, 1 ) ;
}

/****************************************************************/
/*			And by up and down									*/
/****************************************************************/
int ud_select( Uint16 sw, int no, int max, int mode )
{
	int stop, se, lever ;

	lever = sw & KEY_LEVER ;
	stop = mode & 1 ;
	se = mode & 2 ;
	if( lever == KEY_UP ){
		no -- ;
		if( stop ){
			if( no < 0 ) no = 0 ;
			else na_req( se ? 4 : 1 ) ;
		} else {
			if( no < 0 ) no = max ;
			na_req( se ? 4 : 1 ) ;
		}
	}
	if( lever == KEY_DOWN ){
		no ++ ;
		if( stop ){
			if( no > max ) no = max ;
			else na_req( se ? 4 : 1 ) ;
		} else {
			if( no > max ) no = 0 ;
			na_req( se ? 4 : 1 ) ;
		}
	}
	if( 0 ){ na_req( 1 ) ; na_req( 4 ) ; }	/* left out of the build */
	return no ;
}

int ud_select_loop( Uint16 sw, int no, int max )
{
	return ud_select( sw, no, max, 0 ) ;
}

int ud_select_stop( Uint16 sw, int no, int max )
{
	return ud_select( sw, no, max, 1 ) ;
}

/****************************************************************/
/*			The keys of the sides in side_bit: newly pressed,	*/
/*			and the lever's repeats								*/
/****************************************************************/
Uint16 menu_sw_get( Uint8 side_bit )
{
	Uint16 sw = 0 ;

	if( side_bit & 1 ) sw |= sw_work[0].on | ( sw_work[0].rep & KEY_LEVER ) ;
	if( side_bit & 2 ) sw |= sw_work[1].on | ( sw_work[1].rep & KEY_LEVER ) ;
	return sw ;
}

/****************************************************************/
/*			The same with the keyboard's						*/
/****************************************************************/
Uint16 menu_sw_kbd_get( Uint8 side_bit )
{
	Uint16 sw = 0 ;

	if( side_bit & 1 ) sw |= sw_work[0].on | ( sw_work[0].rep & KEY_LEVER ) ;
	if( side_bit & 2 ) sw |= sw_work[1].on | ( sw_work[1].rep & KEY_LEVER ) ;
	sw |= kbd_on | ( kbd_rep & KEY_LEVER ) ;
	return sw ;
}
