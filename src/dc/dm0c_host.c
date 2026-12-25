#ifdef HOST_PORT
/* DM0C, the port's part of OPTION MODE, THE LOGIC: the state machine of a page of rows (the menu's own buttons and sounds
   move it), and where each pill goes. What the rows are is options_host.c (host_opt_*), the look is dm0c_host_draw.c.
   None of this is in the original game. */
#include "player.h"
#include "nl.h"
#include "dm.h"
#include "port_actions.h"
#include "port_menu.h"
#include "music_menu.h"
#include "color_ui.h"
#include "color_game.h"
extern const Sint8 ef05_home_grid_tbl[8][8] ;
extern const Sint8 col_cnt_tbl[] ;

extern int host_opt_rows( int page ) ;
extern int host_opt_press( int page, int row, int way ) ;
extern int host_opt_off( int page, int row ) ;
extern void host_opt_cursor( int page, int row ) ;
extern int host_opt_capture( void ) ;
extern PLAYER_WORK *host_draw_set( int type, int page ) ;
extern void host_header_set( int stock ) ;
extern void option_return( void ) ;
extern int decide_ck( void ) ;
extern int cancel_ck( void ) ;
extern int ud_select_loop( Uint16 sw, int no, int max ) ;
extern Uint16 menu_sw_get( Uint8 side_bit ) ;
extern void host_font_start( void ) ;
extern void home_menu_decide( void ) ;
extern void host_team_letters( void ) ;
extern void soft_reset( int trans ) ;
extern void host_opt_exit_game( void ) ;

static MenuNav navigation ;
static int returning_rule ;	/* RULE_* of the game team selection was left from, once it was left */
static int returning ;
static int network_open ;	/* the network page was opened from the main menu: leaving it goes back there, on NETWORK */
static int network_return ;

const MenuNav *host_navigation( void )
{
	return &navigation ;
}

/* the menu opens next on the mode's page, on that rule set's choice */
void host_menu_return_rules( int rules )
{
	returning_rule = rules ;
	returning = 1 ;
}

void host_return_rules( void )
{
	int mode = session_mode() ;

	host_menu_return_rules( session_rules() ) ;
	soft_reset( 1 ) ;
	sys_set_load() ;
	Sys->play_side = Sys->new_side = Sys->join_side = 0 ;
	Sys->home_mode = Sys->ended_mode = mode ;
	Sys->game_status = 96 ;
	Sys->attract_step = 0 ;
	Sys->r_no_0 = 3 ;
	host_home_controls( 1, 1 ) ;
}

/* what Sys->home_mode holds while the main menu has the entry: the home mode NETWORK changes how the menu's own buttons
   work (decide_ck, cancel_ck), and EXIT GAME has none, so the cursor on either leaves ARCADE there. The drawing reads
   the entry itself (host_menu_entry). */
static int menu_home_mode( int entry )
{
	return entry == HOME_NETWORK || entry == HOME_EXIT_GAME ? HOME_ARCADE : entry ;
}

/* the main menu's entry the cursor is on */
int host_menu_entry( void )
{
	return navigation.mode ;
}

void host_navigation_set( void )
{
	if( host_editor_active() ) host_editor_close() ;
	nav_init( &navigation, network_return ? HOME_NETWORK : Sys->home_mode ) ;
	network_return = network_open = 0 ;
	if( returning ){	/* the mode's page again, on the rule set that was chosen */
		nav_return( &navigation, returning_rule ) ;
		returning = 0 ;
		returning_rule = RULE_ORIGINAL ;
	}
	Sys->home_mode = menu_home_mode( navigation.mode ) ;
	host_font_start() ;
	host_draw_set( 2, 0 ) ;
}

void host_navigation_move( int action )
{
	int page = navigation.page ;
	int result = nav_step( &navigation, action, host_two_controllers() ) ;

	switch( result ){
	case NAV_CHANGED:
		Sys->cnt_0 = Sys->home_mode = menu_home_mode( navigation.mode ) ;
		if( page != navigation.page ) host_home_controls( 1, 1 ) ;
		na_req( action == NAV_ACCEPT ? 2 : action == NAV_BACK ? 3 : 1 ) ;
		break ;
	case NAV_NEED_PADS:
		na_req( 4 ) ;
		break ;
	case NAV_QUIT:	/* EXIT THE GAME? answered YES */
		na_req( 2 ) ;
		host_opt_exit_game() ;
		break ;
	case NAV_OPEN:
		host_team_letters() ;
		if( navigation.target == HOME_NETWORK ){	/* OPTION MODE's machinery, straight to its network page */
			network_open = 1 ;
			Sys->home_mode = HOME_OPTION ;
		} else Sys->home_mode = navigation.target ;
		home_menu_decide() ;
		break ;
	case NAV_TITLE:
		home_menu_decide() ;
		break ;
	default:
		return ;
	}
	if( Sys->r_no_1 == 1 ) Sys->cnt_1 = 4 ;
}

#define PILLS	HOST_OPTION_PILLS

/****************************************************************/
/*			Where each pill goes, and back						*/
/****************************************************************/
Sint8 host_pill_handler[PILLS] = { 0, HOST_PAGE_FIRST, HOST_PAGE_FIRST + 1, HOST_PAGE_FIRST + 2, HOST_COLOR_PAGE, 3 } ;

int host_handler_pill( int h )
{
	int i ;

	for( i = 0 ; i < PILLS ; i ++ ) if( host_pill_handler[i] == h ) return i ;
	return 1 ;	/* the console's BUTTON CONFIG. and the players' keys: CONTROLS */
}

/* the pills' cursor: left and right along a row, up and down between the rows, both round */
int host_pill_move( Uint16 sw, int pill )
{
	int next = pill ;

	switch( sw & KEY_LEVER ){
	case KEY_LEFT : next = nav_pill( pill, NAV_LEFT ) ; break ;
	case KEY_RIGHT : next = nav_pill( pill, NAV_RIGHT ) ; break ;
	case KEY_UP : next = nav_pill( pill, NAV_UP ) ; break ;
	case KEY_DOWN : next = nav_pill( pill, NAV_DOWN ) ; break ;
	}
	if( next != pill ) na_req( 1 ) ;
	return next ;
}

/* OPTION MODE was opened by the main menu's NETWORK: the page to show at once, or 0 */
int host_option_direct( void )
{
	return network_open ? HOST_PAGE_FIRST + HOST_PAGE_NETWORK : 0 ;
}

/* a page of the host is left: back to OPTION MODE's pills, or from the network page to the main menu */
static void host_page_leave( void )
{
	if( network_open ){
		network_open = 0 ;
		network_return = 1 ;
		fade_set( 0xff000000, 10, FADE_OUT ) ;
		Sys->r_no_4 = 4 ;	/* OPTION's end, to the main menu once the picture has faded */
		Sys->r_no_5 = Sys->r_no_6 = Sys->r_no_7 = 0 ;
	} else option_return() ;
}

/* a player's keys: back to CONTROLS, on that player */
static void host_bind_leave( int page )
{
	Sys->r_no_7 = page - HOST_PAGE_BIND1 + 1 ;
	Sys->r_no_4 = HOST_PAGE_FIRST ;
	Sys->r_no_5 = 0 ;
}

/****************************************************************/
/*			A page of the host's, each frame					*/
/****************************************************************/
void option_host( OPTION_WORK *ow )
{
	int page = Sys->r_no_4 - HOST_PAGE_FIRST ;
	int res, n ;
	Uint16 sw ;

	if( Sys->r_no_4 == HOST_COLOR_PAGE ){
		if( Sys->r_no_5 == 0 ){
			Work_chain_init( CHAIN_PIT ) ;
			Work_chain_init( CHAIN_FRONT ) ;
			dm0c_wall_paper( 1 ) ;
			host_team_letters() ;
			host_editor_open( ef05_home_grid_tbl, col_cnt_tbl, color_owned( 0 ), color_owned( 1 ) ) ;
			Sys->r_no_5 = 1 ;
			fade_set( 0xff000000, 10, FADE_IN ) ;
		} else if( !fade_cnt() ){
			res = host_editor_move() ;
			if( res ) na_req( res ) ;
			if( !host_editor_active() ) option_return() ;
		}
		return ;
	}
	if( !Sys->r_no_5 ){
		Work_chain_init( CHAIN_PIT ) ;
		Work_chain_init( CHAIN_FRONT ) ;
		Sys->r_no_5 ++ ;
		Sys->cnt_0 = Sys->r_no_7 ;
		Sys->r_no_7 = 0 ;
		dm0c_wall_paper( 1 ) ;
		host_header_set( page >= HOST_PAGE_BIND1 ) ;
		host_draw_set( 1, page ) ;
		fade_set( 0xff000000, 10, FADE_IN ) ;
	} else if( Sys->r_no_5 == 1 ){
		if( !fade_cnt() ) Sys->r_no_5 ++ ;
	} else {
		host_opt_cursor( page, Sys->cnt_0 ) ;
		if( host_opt_capture() ) return ;
		n = host_opt_rows( page ) ;	/* the rows, and EXIT after them as one more */
		sw = menu_sw_get( 3 ) ;
#ifdef __linux__
		if( page == HOST_PAGE_SOUND && Sys->r_no_5 == MUSIC_BROWSE ){
			int lever = sw & KEY_LEVER ;
			if( cancel_ck() ){
				Sys->r_no_5 = 2 ;
				Sys->r_no_6 = Sys->r_no_7 = 0 ;
			} else if( lever == KEY_LEFT || lever == KEY_RIGHT ){
				Sys->r_no_6 = ( Sys->r_no_6 + MUSIC_PAGES + ( lever == KEY_LEFT ? -1 : 1 ) ) % MUSIC_PAGES ;
				na_req( 1 ) ;
			} else if( decide_ck() ){
				Sys->r_no_7 = ( Sys->r_no_7 + 1 ) % host_music_formats() ;
			}
			return ;
		}
#endif
		if( cancel_ck() ){
			if( page >= HOST_PAGE_BIND1 ) host_bind_leave( page ) ;
			else host_page_leave() ;
			return ;
		}
		if( ( sw & KEY_LEVER ) == KEY_UP || ( sw & KEY_LEVER ) == KEY_DOWN ){
			int k = Sys->cnt_0, t ;

			for( t = 0 ; t <= n ; t ++ ){	/* past the rows that can't be chosen now */
				k = ud_select_loop( sw, k, n ) ;
				if( k >= n || !host_opt_off( page, k ) ) break ;
			}
			Sys->cnt_0 = k ;
			host_opt_cursor( page, Sys->cnt_0 ) ;
			return ;
		}
		if( Sys->cnt_0 >= n ){	/* EXIT: the same as cancel */
			if( decide_ck() ){
				na_req( 3 ) ;
				if( page >= HOST_PAGE_BIND1 ) host_bind_leave( page ) ;
				else host_page_leave() ;
			}
			return ;
		}
		if( page == HOST_PAGE_NETWORK && Sys->cnt_0 < 3 && ( sw & KEY_LEVER ) == KEY_RIGHT ){	/* from the pills to the settings beside them */
			Sys->cnt_0 = 3 ;
			host_opt_cursor( page, 3 ) ;
			na_req( 1 ) ;
			return ;
		}
		if( ( sw & KEY_LEVER ) == KEY_LEFT || ( sw & KEY_LEVER ) == KEY_RIGHT ) res = host_opt_press( page, Sys->cnt_0, ( sw & KEY_LEVER ) == KEY_LEFT ? -1 : 1 ) ;
		else if( decide_ck() ) res = host_opt_press( page, Sys->cnt_0, 0 ) ;
		else return ;
#ifdef __linux__
		if( res & OPT_GO_MUSIC ){
			Sys->r_no_5 = MUSIC_BROWSE ;
			Sys->r_no_6 = Sys->r_no_7 = 0 ;
			return ;
		}
#endif
		if( res & 0xff ) na_req( res & 0xff ) ;
		if( res & 0x100 ){	/* the console's own BUTTON CONFIG. */
			Sys->r_no_4 = 1 ;
			Sys->r_no_5 = 0 ;
			Sys->r_no_6 = 0 ;
		} else if( res & 0x200 ){
			Sys->r_no_4 = HOST_PAGE_FIRST + ( ( res >> 16 ) & 0xff ) ;
			Sys->r_no_5 = 0 ;
			Sys->r_no_7 = 0 ;
		}
	}
}
#endif
