/* DM0C, the home game's main menu: the ring of mode lines, the cursor and the mode's title, and
   the wall paper behind the menus, its texture scrolled. */
#include "player.h"
#include "shinobi.h"
#include "dm.h"

/* the uv scroll of a model */

void dm0c_menu_move( PLAYER_WORK *w ) ;
void dm0c_line_move( PLAYER_WORK *w ) ;
void dm0c_line_sub_move( PLAYER_WORK *w ) ;
void dm0c_cursor_move( PLAYER_WORK *w ) ;
void dm0c_title_move( PLAYER_WORK *w ) ;
void wall_paper_move( PLAYER_WORK *w ) ;
void dm0c_mark_move( PLAYER_WORK *w ) ;

#ifndef HOST_PORT
#define SLOT( type )	( type )
#endif
static VEC3 dm0c_zero = { 0.0f, 0.0f, 0.0f } ;
static VEC3 dm0c_one = { 1.0f, 1.0f, 1.0f } ;
static FADE_COL dm0c_fade = { 1.0f, 1.0f, 1.0f, 1.0f } ;
static VEC3 menu_pos_tbl[9] = {	/* the mode lines on their ring */
	{ -9.2f, 5.3f, -12.9f }, { -3.4f, 6.0f, -12.9f }, { 2.0f, 5.8f, -12.9f },
	{ 6.6f, 4.8f, -12.9f }, { 10.5f, 3.0f, -12.9f }, { 8.7f, -5.5f, -12.9f },
	{ 2.0f, -6.0f, -12.9f }, { -4.0f, -5.3f, -12.9f }, { -9.2f, -3.8f, -12.9f }
} ;
static VEC3 menu_scale_tbl[18] = {	/* a line's scale, and then its two highlights' */
	{ 1.0f, 1.0f, 1.0f }, { 0.9f, 0.9f, 1.0f }, { 0.9f, 0.9f, 1.0f },
	{ 0.9f, 0.9f, 1.0f }, { 0.9f, 0.9f, 1.0f }, { 1.0f, 1.0f, 1.0f },
	{ 0.9f, 0.9f, 1.0f }, { 0.9f, 0.9f, 1.0f }, { 0.9f, 0.9f, 1.0f },
	{ 1.0f, 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f }, { 0.90000004f, 0.8888889f, 1.0f },
	{ 0.81111115f, 0.7777778f, 1.0f }, { 0.73333335f, 0.7777778f, 1.0f }, { 1.0f, 1.0f, 1.0f },
	{ 1.0f, 1.0f, 1.0f }, { 0.90000004f, 0.8888889f, 1.0f }, { 0.81111115f, 0.7777778f, 1.0f }
} ;
static VEC3 menu_cursor_tbl[2][9] = {	/* the cursor's scale on each line */
	{	{ 1.0f, 1.0f, 1.0f }, { 0.9f, 0.9f, 1.0f }, { 0.81f, 0.8f, 1.0f },
		{ 0.73f, 0.7f, 1.0f }, { 0.66f, 0.7f, 1.0f }, { 1.0f, 1.0f, 1.0f },
		{ 0.9f, 0.9f, 1.0f }, { 0.81f, 0.8f, 1.0f }, { 0.73f, 0.7f, 1.0f } },
	{	{ 1.25f, -0.5f, -13.0f }, { 5.5f, 0.0f, -13.0f }, { 3.5f, 0.0f, -13.0f },
		{ 2.5f, 0.0f, -13.0f }, { 4.0f, 0.0f, -13.0f }, { 1.25f, 0.0f, -13.0f },
		{ 1.75f, 0.0f, -13.0f }, { 4.0f, 0.0f, -13.0f }, { 1.75f, 0.0f, -13.0f } }
} ;
static VEC3 menu_title_pos[3] = { { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, -13.0f }, { 0.0f, 0.0f, -13.2f } } ;
static VEC3 wall_col_tbl[10] = {	/* the wall paper's colour, by its number */
	{ 1.0f, 1.0f, 1.0f }, { 0.97f, 0.57f, 0.67f }, { 0.97f, 0.57f, 0.67f }, { 0.37f, 0.13f, 1.0f },
	{ 1.0f, 0.6f, 0.0f }, { 1.0f, 0.6f, 0.0f }, { 1.0f, 0.6f, 0.0f }, { 1.0f, 0.2f, 0.2f },
	{ 1.0f, 1.0f, 1.0f }, { 0.95f, 0.55f, 0.65f }
} ;
static Sint8 menu_title_tbl[9] = { 23, 24, 25, 26, 27, 28, 31, 29, 30 } ;	/* the mode's title model */
static Float wall_uv_tbl[4] = { 0.001f, 0.001f, 0.0005f, 0.0005f } ;	/* the scroll each frame, u and v, of each layer */
static Sint32 wall_time_tbl[4] = { 1000, 1000, 2000, 2000 } ;	/* and the frames it takes */
static void ( *dm0c_menu_jmp[10] )( PLAYER_WORK *w ) = {
	dm0c_line_move, dm0c_line_sub_move, dm0c_line_sub_move, dm0c_cursor_move,
	dm0c_title_move, wall_paper_move, dm0c_mark_move
} ;

#ifdef HOST_PORT
#include "port_menu.h"
#define SLOT( type )	grid_slot( type )
#define BLANK_OVAL	13	/* the disc's empty oval, which its NETWORK line is: also under SINGLE PLAYER and EXIT GAME */
extern int host_opt_on( void ) ;
extern int host_menu_entry( void ) ;

/* The local menu has two rows of four, placed by nav_entry, in two gentle arcs (the top one an arch, the bottom one a
   bowl). Both rows share their columns. The disc's ovals (5.59 units wide) and cursor (6.14) are centered on their
   origins, so columns 7.2 units apart keep them clear, and the outer ones stay in the 854 wide picture. */
#ifdef MVC2_PICTURE_43	/* closer together: the cursor's edge stays inside the 640 (12.9 units from the middle) */
#define COL_OUT	9.45f
#define COL_IN	3.15f
#else
#define COL_OUT	10.8f
#define COL_IN	3.6f
#endif
static VEC3 grid_pos_tbl[2][4] = {
	{ { -COL_OUT, 4.4f, -12.9f }, { -COL_IN, 5.7f, -12.9f }, { COL_IN, 5.7f, -12.9f }, { COL_OUT, 4.4f, -12.9f } },
	{ { -COL_OUT, -4.4f, -12.9f }, { -COL_IN, -5.7f, -12.9f }, { COL_IN, -5.7f, -12.9f }, { COL_OUT, -4.4f, -12.9f } }
} ;

/* a mode's place in the rows, NULL when the local menu doesn't list it */
static VEC3 *grid_pos( int mode )
{
	int row, column ;

	for( row = 0 ; row < 2 ; row ++ ){
		for( column = 0 ; column < 4 ; column ++ ){
			if( nav_entry( row, column ) == mode ) return &grid_pos_tbl[row][column] ;
		}
	}
	return NULL ;
}

/* where an entry's oval is on the 854 by 480 picture: the host puts its lettering in the empty ones */
void host_oval_at( int entry, Float *x, Float *y )
{
	VEC3 *pos = grid_pos( entry ) ;

	*x = PICTURE_MID + pos->x * 320.0f / -pos->z ;
	*y = 240.0f - pos->y * 320.0f / -pos->z ;
}

/* the entry the cursor is on: not Sys->home_mode, which has no value for EXIT GAME and must not be NETWORK's */
static int grid_entry( void )
{
	return host_opt_on() ? host_menu_entry() : Sys->home_mode ;
}

/* the disc's tables are of its nine modes */
static int grid_slot( int type )
{
	return type == HOME_EXIT_GAME ? HOME_OPTION : type ;
}

/* EXIT THE GAME? is asked over the rows, which stay, dim */
static int grid_asking( void )
{
	return host_navigation()->page == NAV_EXIT ;
}

/* a submenu takes the rows' place */
static int grid_hidden( void )
{
	return host_navigation()->page != NAV_ROOT && !grid_asking() ;
}

/* VERSUS is dim without two pads; everything is while a question is up over the menu */
static void grid_versus_dim( PLAYER_WORK *w )
{
	Float shade = w->type == HOME_VERSUS && !host_two_controllers() ? 0.6f : 1.0f ;

	if( grid_asking() ) shade *= 0.35f ;
	w->fade.r = w->fade.g = w->fade.b = shade ;
}
#endif

/****************************************************************/
/*			A piece of the menu: its kind, number and colour	*/
/****************************************************************/
PLAYER_WORK *dm0c_menu_set( Uint8 kind, Uint8 no, Uint8 n )
{
	PLAYER_WORK *w ;

	if( ( w = work_get( 0, CHAIN_PIT, LIST_TOP ) ) ){
		w->disp_flag = 0 ;
		w->jmp_addr = dm0c_menu_move ;
		w->id = kind ;
		w->type = no ;
		w->sub_type = n ;
		w->scale = dm0c_one ;
		w->fade = dm0c_fade ;
		w->obj_flag = OBJ_POS | OBJ_SCALE | OBJ_TRNSL | OBJ_FADE ;
	}
	return w ;
}

/****************************************************************/
/*			A piece that rides on another, drawn with its		*/
/*			matrix												*/
/****************************************************************/
PLAYER_WORK *dm0c_menu_sub_set( PLAYER_WORK *mw, Sint8 kind, int no )
{
	PLAYER_WORK *w ;

	if( ( w = work_get( 0, CHAIN_PIT, LIST_TOP ) ) ){
		w->disp_flag = 1 ;
		w->jmp_addr = dm0c_menu_move ;
		w->id = kind ;
		w->type = mw->type ;
		w->base_mtx = &mw->obj_mtx ;
		w->obj = obj_dm0c->obj[no] ;
		w->fade = dm0c_fade ;
		w->obj_flag = OBJ_POS | OBJ_SCALE | OBJ_TRNSL | OBJ_FADE ;
	}
	return w ;
}

/****************************************************************/
/*			A mode's line on the ring, with its two highlights	*/
/****************************************************************/
void dm0c_line_move( PLAYER_WORK *w )
{
	PLAYER_WORK *sw ;

	if( !w->routine_0 ){
#ifdef HOST_PORT
		if( w->type == HOME_NETWORK && !host_opt_on() ){
#else
		if( w->type == HOME_NETWORK ){
#endif
			Push_work( w ) ;
			return ;
		}
		w->routine_0 ++ ;
		w->disp_flag = 1 ;
#ifdef HOST_PORT
		w->obj = obj_dm0c->obj[w->type == HOME_EXIT_GAME || ( w->type == HOME_ARCADE && host_opt_on() ) ? BLANK_OVAL : w->type + 8] ;
#else
		w->obj = obj_dm0c->obj[w->type + 8] ;
#endif
		w->pos = menu_pos_tbl[SLOT( w->type )] ;
		w->scale = menu_scale_tbl[SLOT( w->type )] ;
		sw = dm0c_menu_sub_set( w, 1, 6 ) ;
		sw->scale = menu_scale_tbl[SLOT( w->type ) + 9] ;
		sw->pos.z = -0.1f ;
		sw = dm0c_menu_sub_set( w, 1, 7 ) ;
		sw->scale = menu_scale_tbl[SLOT( w->type ) + 9] ;
		sw->sub_type = 1 ;
		sw->pos.z = -0.12f ;
	}
	if( w->type == HOME_VERSUS ){	/* dim without two pads */
		if( !( port_peri[0]->info->type & PDD_DEVTYPE_CONTROLLER )
			|| !( port_peri[1]->info->type & PDD_DEVTYPE_CONTROLLER ) ) w->fade.r = w->fade.g = w->fade.b = 0.6f ;
		else w->fade.r = w->fade.g = w->fade.b = 1.0f ;
	}
#ifdef HOST_PORT
	if( host_opt_on() ){
		VEC3 *pos = grid_pos( w->type ) ;
		if( !pos ){
			w->disp_flag = 0 ;
			return ;
		}
		w->pos = *pos ;
		w->scale = dm0c_one ;	/* every oval the same size */
		w->disp_flag = !grid_hidden() ;
		grid_versus_dim( w ) ;
	}
#endif
}

/****************************************************************/
/*			A line's highlight: the second is shown on all		*/
/*			lines but the chosen one							*/
/****************************************************************/
void dm0c_line_sub_move( PLAYER_WORK *w )
{
	if( w->sub_type ){
		if( w->type == Sys->home_mode ) w->disp_flag = 0 ;
		else w->disp_flag = 1 ;
	}
	if( w->type == HOME_VERSUS ){
		if( !( port_peri[0]->info->type & PDD_DEVTYPE_CONTROLLER )
			|| !( port_peri[1]->info->type & PDD_DEVTYPE_CONTROLLER ) ) w->fade.r = w->fade.g = w->fade.b = 0.6f ;
		else w->fade.r = w->fade.g = w->fade.b = 1.0f ;
	}
#ifdef HOST_PORT
	if( host_opt_on() ){
		w->scale = dm0c_one ;
		w->disp_flag = !grid_hidden() && !( w->sub_type && w->type == grid_entry() && !grid_asking() ) ;
		grid_versus_dim( w ) ;
	}
#endif
}

/****************************************************************/
/*			The cursor on the chosen line, six frames each		*/
/****************************************************************/
void dm0c_cursor_move( PLAYER_WORK *w )
{
	if( !w->routine_0 ){
		w->routine_0 ++ ;
		w->disp_flag = 1 ;
		w->timer0 = 6 ;
		w->timer1 = 0 ;
	}
	if( -- w->timer0 < 0 ){
		w->timer0 = 6 ;
		w->timer1 = ( w->timer1 + 1 ) % 6 ;
	}
	w->obj = obj_dm0c->obj[w->timer1 + 17] ;
	w->pos = menu_pos_tbl[Sys->home_mode] ;
	w->pos.z = -13.01f ;
	w->scale = menu_cursor_tbl[0][Sys->home_mode] ;
#ifdef HOST_PORT
	if( host_opt_on() ){
		VEC3 *pos = grid_pos( grid_entry() ) ;

		w->disp_flag = !grid_hidden() && pos && !grid_asking() ;
		if( pos ){	/* a little deeper than the oval, centered on it on the screen */
			w->pos.x = pos->x * ( 13.01f / 12.9f ) ;
			w->pos.y = pos->y * ( 13.01f / 12.9f ) ;
		}
		w->scale = dm0c_one ;
	}
#endif
}

/****************************************************************/
/*			The chosen mode's title, and the menu's two			*/
/*			headings											*/
/****************************************************************/
void dm0c_title_move( PLAYER_WORK *w )
{
	if( !w->type ){
		if( !w->routine_0 ){
			w->routine_0 ++ ;
			w->disp_flag = 1 ;
		}
		w->obj = obj_dm0c->obj[menu_title_tbl[Sys->home_mode]] ;
		w->pos = dm0c_zero ;
	} else if( !w->routine_0 ){
		w->routine_0 ++ ;
		w->disp_flag = 1 ;
		w->obj = obj_dm0c->obj[4 + ( w->type - 1 )] ;
		w->pos = menu_title_pos[w->type] ;
	}
#ifdef HOST_PORT
	if( host_opt_on() ){
		if( !w->type ){	/* the host describes ONLINE MODE and EXIT GAME */
			w->obj = obj_dm0c->obj[menu_title_tbl[SLOT( grid_entry() )]] ;
			w->disp_flag = !grid_hidden() && grid_entry() != HOME_EXIT_GAME && grid_entry() != HOME_NETWORK && !grid_asking() ;
		}
		else {	/* in a submenu the center oval moves under the choices and frames their description */
			w->pos = menu_title_pos[w->type] ;
			if( grid_hidden() ) w->pos.y -= 3.25f ;
			w->disp_flag = !grid_asking() ;	/* a question over the menu takes the oval's place */
		}
	}
#endif
}

/****************************************************************/
/*			The wall paper's start: its layer's model and		*/
/*			colour												*/
/****************************************************************/
void wall_paper_init( PLAYER_WORK *w, OBJ_FILE *file, int no )
{
	w->routine_0 ++ ;
	w->disp_flag = 1 ;
	w->obj = file->obj[no] ;
#ifdef HOST_PORT
	/* The blue overlay has a wavy edge inside the wide canvas. Extend only this
	   layer, leaving the scrolling relief and the foreground at their native scale. */
	if( !w->sub_type && w->type == 1 && host_opt_on() ) w->scale.x = 1.2f ;
#endif
	w->timer0 = 0 ;
	w->timer1 = 0 ;
	w->obj_flag = w->obj_flag | OBJ_FADE ;
	obj_uv_clear( w->obj ) ;
	w->work1 = 0 ;
	w->fade.r = wall_col_tbl[w->sub_type].x ;
	w->fade.g = wall_col_tbl[w->sub_type].y ;
	w->fade.b = wall_col_tbl[w->sub_type].z ;
#ifdef HOST_PORT
	if( !w->sub_type && !w->type ){	/* the relief under the red water is dark red, not the blue-green's white */
		w->fade.r = 0.8f ;
		w->fade.g = 0.12f ;
		w->fade.b = 0.16f ;
	}
#endif
}

/****************************************************************/
/*			The wall paper's texture scrolled, the two layers	*/
/*			opposite ways; the colour changes on the secret		*/
/*			factor's shop											*/
/****************************************************************/
void wall_paper_scroll( PLAYER_WORK *w, OBJ_FILE *file, Uint32 no )
{
	Float u, v ;

#ifdef HOST_PORT
	if( !w->sub_type && w->type == 1 ){	/* the mode menu's blue water overlay is drawn red */
		extern void host_red_obj( const void *obj ) ;
		host_red_obj( w->obj ) ;
	}
#endif
	w->timer0 ++ ;
	if( w->timer0 >= wall_time_tbl[no] ) w->timer0 = 0 ;
	w->timer1 ++ ;
	if( w->timer1 >= wall_time_tbl[no + 1] ) w->timer1 = 0 ;
	obj_uv_begin( file->obj[no + 1], w->obj ) ;
	while( !obj_uv_next() ){
		obj_uv_get( &u, &v ) ;
		if( !w->type ){
			u -= 1.0f - wall_uv_tbl[no] * w->timer0 ;
			v -= 1.0f - wall_uv_tbl[no + 1] * w->timer1 ;
		} else {
			u += 1.0f - wall_uv_tbl[no] * w->timer0 ;
			v += 1.0f - wall_uv_tbl[no + 1] * w->timer1 ;
		}
		obj_uv_put( &u, &v ) ;
	}
	if( w->type ) return ;
	if( w->sub_type != 1 ) return ;
	switch( w->routine_1 ){
	case 0 :
		if( 0 ) if( Sys->r_no_3 ) break ;	/* left out of the build */
		if( Sys->r_no_3 == 3 && Sys->r_no_4 == 1 ){
			w->routine_1 ++ ;
			w->work2 = 30 ;
			w->spd.x = ( wall_col_tbl[2].x - w->fade.r ) / 30.0f ;
			w->spd.y = ( wall_col_tbl[2].y - w->fade.g ) / 30.0f ;
			w->spd.z = ( wall_col_tbl[2].z - w->fade.b ) / 30.0f ;
		}
		break ;
	case 1 :
	case 3 :
		if( ( w->work2 = w->work2 - 1 ) < 0 ){
			if( w->routine_1 == 3 ) w->routine_1 = 0 ;
			else w->routine_1 ++ ;
		} else {
			w->fade.r += w->spd.x ;
			w->fade.g += w->spd.y ;
			w->fade.b += w->spd.z ;
		}
		break ;
	case 2 :
		if( Sys->r_no_3 != 3 && Sys->r_no_4 != 1 ){
			w->routine_1 ++ ;
			w->work2 = 30 ;
			w->spd.x = ( wall_col_tbl[1].x - w->fade.r ) / 30.0f ;
			w->spd.y = ( wall_col_tbl[1].y - w->fade.g ) / 30.0f ;
			w->spd.z = ( wall_col_tbl[1].z - w->fade.b ) / 30.0f ;
		}
		break ;
	}
}

/****************************************************************/
/*			The wall paper: its models from dm0c, dm10 or dm0f	*/
/****************************************************************/
void wall_paper_move( PLAYER_WORK *w )
{
	OBJ_FILE *file ;
	int no ;

	if( w->sub_type < 4 ) file = obj_dm0c ;
	else if( w->sub_type == 8 ) file = obj_dm10 ;
	else if( w->sub_type == 9 ) file = obj_dm0c ;
	else file = obj_dm0f ;
	no = w->type * 2 ;
	if( !w->routine_0 ) wall_paper_init( w, file, no ) ;
	else if( w->routine_0 == 1 ) wall_paper_scroll( w, file, no ) ;
	else Push_work( w ) ;
}

/****************************************************************/
/*			The menu's mark										*/
/****************************************************************/
void dm0c_mark_move( PLAYER_WORK *w )
{
	if( !w->routine_0 ){
		w->routine_0 ++ ;
		w->disp_flag = 1 ;
		w->pos.x = -1.052f ;
		w->pos.y = 2.172f ;
		w->obj = obj_dm0c->obj[83] ;
#ifdef HOST_PORT
		if( host_opt_on() ){
			extern void obj_ultimate_menu( PLAYER_WORK *w ) ;
			w->disp_func = obj_ultimate_menu ;
		}
#endif
	}
#ifdef HOST_PORT
	if( host_opt_on() ){	/* the game's logo, smaller, in the corner below the last oval of the bottom row */
		w->scale.x = w->scale.y = 0.7f ;
#ifdef MVC2_PICTURE_43
		w->pos.x = 3.2f ;	/* the corner of the 640 */
#else
		w->pos.x = 7.6f ;
#endif
		w->pos.y = -2.8f ;
	}
#endif
}

/****************************************************************/
/*			A piece of the menu, each frame, by its kind		*/
/****************************************************************/
void dm0c_menu_move( PLAYER_WORK *w )
{
	dm0c_menu_jmp[w->id]( w ) ;
}

/****************************************************************/
/*			The main menu's pieces								*/
/****************************************************************/
void home_menu_set( void )
{
	int i ;

#ifdef HOST_PORT
	if( host_opt_on() ){
		for( i = 0 ; i < 8 ; i ++ ) dm0c_menu_set( 0, nav_entry( i / 4, i % 4 ), 0 ) ;
	} else
#endif
	for( i = 0 ; i < 9 ; i ++ ) dm0c_menu_set( 0, i, 0 ) ;
	dm0c_menu_set( 3, 0, 0 ) ;
	dm0c_menu_set( 4, 0, 0 ) ;
	dm0c_menu_set( 4, 1, 0 ) ;
	dm0c_menu_set( 4, 2, 0 ) ;
	dm0c_menu_set( 6, 0, 0 ) ;
#ifdef HOST_PORT
	if( host_opt_on() ) host_navigation_set() ;
#endif
}

/****************************************************************/
/*			The wall paper, by its number: the first has two	*/
/*			layers												*/
/****************************************************************/
void dm0c_wall_paper( int n )
{
	dm0c_menu_set( 5, 0, n ) ;
	if( !n ) dm0c_menu_set( 5, 1, n ) ;
}
