/* The animated London stage of Capcom vs. SNK 2 (Japan), from the player's own disc image (ports/port/sdl/stage_mods.c):
   a port of that game's stage 4 table of 15 models and its 10 kinds of movement. A double-decker bus waits 240 frames out
   of sight at the right, then drives in along the street, bends away at the corner and turns into the cross street up the
   avenue, over 1500 frames, and starts again (its way is this port's own, see lon_way); its two wheel pairs turn on it. Models beside it light up as it passes the second time, and some
   others appear once it has passed the first. The stage has two looks, which that game picks by the round (Sys->round):
   the first is a pale dusk with the street's lights off; from the second it is night, with the lit models, another bus
   (model 12), a darker fog and a lower light. This game has no rounds in a match, so the look is taken from what it does
   have, see lon_look. Only the models are the disc's; nothing here changes a fighter. Fields of the work: id its first
   model, type its kind, dir and timer0/timer1 its own, spd and acc where it began and where it is (a light's fade step
   in spd.x), both in that game's units (a tenth of this one's, so pos is acc times 10), scale how far it is turned, in
   degrees, work1 its sound timer (that game's utimer, a byte), work2 the look its sound was last set for (rate_x),
   master_w the work it rides on or follows, disp_flag whether it is shown (that game's in_screen). */
#if defined(HOST_PORT) && defined(TARGET_DC)
#include <math.h>
#include "player.h"
#include "vs_sys.h"
#include "stage_mods.h"
#include "stage_audio.h"

/* four turns are added so that a negative angle rounds as a positive one */
#define DEG_ANG( n )	( ( Sint32 )( ( n ) * 65536.0f / 360.0f + 0.5f + 262144.0f ) & 0xffff )
#define LON_ROWS		15	/* that game's 15 models; the fill past the edges is drawn by the stage (ports/port/game), no works */
#define LON_WORKS		24	/* the rows, the bus's two wheel pairs and four lights, with room */
#define LON_KIND		5	/* the stage's sound kind: that game's stage index (4) plus 1 */
#define LON_SND			8	/* that game's stage sound of the bus */

/* the stage's lights and fog by look: that game's light 3 and 4, fog 4 and 8 (len, density, colour) */
typedef struct LON_LOOK {
	VEC3	light ;
	Float	density ;
	Sint8	len ;
	Uint8	r, g, b ;
} LON_LOOK ;

static const LON_LOOK lon_looks[2] = {
	{ { -0.5f, 6.0f, 3.0f }, 30000.0f, 70, 192, 204, 230 },
	{ { -0.5f, 2.5f, 2.0f }, 30000.0f, 70, 12, 25, 51 },
} ;

typedef struct LON_EF {
	Uint8	no ;	/* its first model */
	Uint8	kind ;
	Uint8	dir ;
	Sint16	timer ;
} LON_EF ;

/* that game's table of models, in its order: none of them has a place or turn of its own (all at the origin) */
static const LON_EF lon_ef[LON_ROWS] = {
	{ 0, 0, 0, 0 }, { 2, 0, 0, 0 }, { 0, 8, 0, 0 }, { 4, 7, 0, 0 }, { 3, 7, 0, 0 },
	{ 10, 9, 0, 0 }, { 28, 7, 0, 1 }, { 29, 6, 0, 181 }, { 9, 9, 0, 0 }, { 11, 3, 0, 0 },
	{ 17, 4, 0, 0 }, { 20, 4, 1, 0 }, { 23, 4, 1, 0 }, { 16, 3, 0, 0 }, { 1, 1, 0, 0 },
} ;

/* The bus's way: where it is and how fast (x, z, and each a frame's change, in that game's units) every LON_STEP frames
   of its drive, curved between them so that its speed never jumps. It comes in from past the right end, out of every
   eye's sight and already at speed, slows for the corner, goes up the avenue, and turns into the cross street, where the
   near block hides it (ports/port/game/stage_fill_london.c) before LON_GONE; it is not shown again until it has started
   over. Not that game's 16 straight legs: its bus stood in view at the right and drove through a car in 16:9. */
#define LON_STEP	50
#define LON_KEYS	28
#define LON_GONE	1300	/* the drive's last frame in sight, of its 1500 */

static const Float lon_way[LON_KEYS][4] = {
	{ 230.00f, -17.00f, -0.8000f, -0.0000f },
	{ 190.00f, -17.00f, -0.8000f, -0.0000f },
	{ 150.00f, -17.00f, -0.8000f, -0.0000f },
	{ 110.00f, -17.00f, -0.8000f, -0.0000f },
	{ 70.00f, -17.00f, -0.8000f, -0.0000f },
	{ 30.89f, -17.00f, -0.7316f, -0.0000f },
	{ -1.66f, -17.00f, -0.5760f, -0.0000f },
	{ -28.12f, -17.00f, -0.5011f, -0.0000f },
	{ -52.85f, -19.97f, -0.4814f, -0.1350f },
	{ -75.49f, -30.34f, -0.4166f, -0.2765f },
	{ -93.84f, -47.17f, -0.3114f, -0.3912f },
	{ -106.13f, -68.82f, -0.1761f, -0.4680f },
	{ -114.95f, -93.05f, -0.1870f, -0.5139f },
	{ -125.26f, -121.37f, -0.2279f, -0.6260f },
	{ -137.57f, -155.18f, -0.2565f, -0.7048f },
	{ -150.39f, -190.42f, -0.2565f, -0.7048f },
	{ -163.22f, -225.66f, -0.2565f, -0.7048f },
	{ -175.47f, -259.32f, -0.2216f, -0.6088f },
	{ -185.27f, -286.24f, -0.1763f, -0.4845f },
	{ -195.74f, -308.94f, -0.2980f, -0.4015f },
	{ -214.94f, -324.54f, -0.4540f, -0.2095f },
	{ -239.28f, -329.02f, -0.4989f, 0.0338f },
	{ -263.29f, -322.37f, -0.4727f, 0.1720f },
	{ -287.44f, -313.58f, -0.4972f, 0.1809f },
	{ -313.29f, -304.17f, -0.5390f, 0.1962f },
	{ -341.40f, -293.94f, -0.5845f, 0.2127f },
	{ -371.42f, -283.02f, -0.6104f, 0.2222f },
	{ -401.42f, -272.10f, -0.6108f, 0.2223f },
} ;

/* where the bus's two wheel pairs sit on it (that game's units), and their turn */
static const VEC3 lon_part_pos[2] = {
	{ 44.0f, 3.5f, 0.0f },
	{ -25.6f, 3.5f, 0.0f },
} ;
static const VEC3 lon_part_rot = { 0.0f, 90.0f, 0.0f } ;

static void lon_main( PLAYER_WORK *ew ) ;

static int lon_short ;			/* a work was wanted and there was none */
static int lon_gone ;			/* the work that is running gave itself back */
static int lon_look_no ;		/* 0 the first look, 1 the other: set with the stage */
static int lon_toggle ;			/* the look of the next fight, when the match has no rounds to say */
static PLAYER_WORK *lon_bus ;	/* the bus's work (that game's bus_wp) */

/*==============================================================*/
/*			The stage's sounds: one place, wired to the audio	*/
/*			work (ports/port/include/stage_audio.h). The numbers	*/
/*			are that game's, as it passes them					*/
/*==============================================================*/
/* CpSnd_sw_vo_Req( ew, no ): the sound started; its pan is get_2d_pan2() / 24 &15, which divides twice, so 0 */
static void lon_se( int no, int pan )
{
	host_stage_se( LON_KIND, no, pan ) ;
}

/* CpSnd_st_pan_Req( ew, no, pan ) */
static void lon_se_pan( int no, int pan )
{
	host_stage_se_pan( LON_KIND, no, pan ) ;
}

/* CpSnd_st_vol_Req( ew, no, vol ): a byte, as that game's */
static void lon_se_vol( int no, int vol )
{
	host_stage_se_vol( LON_KIND, no, vol & 0xff ) ;
}

/*==============================================================*/
/*			The look: that game's Sys->round, 0 or 1 (it only	*/
/*			asks whether it is above 0). This game's fights	*/
/*			have no rounds (a match is its fights, and the	*/
/*			count of those is vs_sys_work.round_cnt, which is	*/
/*			only above 0 for the boss's forms), so: a count	*/
/*			above 0 is the other look, and otherwise the two	*/
/*			looks take turns, a fight each (lon_toggle, kept	*/
/*			outside the game's state, so it is never part of	*/
/*			a replay). Set once with the stage, so no look	*/
/*			changes in a fight.								*/
/*==============================================================*/
static int lon_look( void )
{
	return lon_look_no ;
}

/*==============================================================*/
/*			The bus on its way at frame t of its drive: its	*/
/*			place, and its turn by the way it is heading		*/
/*==============================================================*/
static void lon_on_way( PLAYER_WORK *ew, Sint32 t )
{
	const Float *a, *b ;
	Float u, u2, u3, h0, h1, h2, h3, vx, vz ;
	Sint32 no ;

	if( t > LON_GONE ) t = LON_GONE ;
	no = t / LON_STEP ;
	a = lon_way[no] ;
	b = lon_way[no + 1] ;
	u = ( Float )( t - no * LON_STEP ) / LON_STEP ;
	u2 = u * u ;
	u3 = u2 * u ;
	h0 = 2.0f * u3 - 3.0f * u2 + 1.0f ;
	h1 = ( u3 - 2.0f * u2 + u ) * LON_STEP ;
	h2 = -2.0f * u3 + 3.0f * u2 ;
	h3 = ( u3 - u2 ) * LON_STEP ;
	ew->acc.x = h0 * a[0] + h1 * a[2] + h2 * b[0] + h3 * b[2] ;
	ew->acc.z = h0 * a[1] + h1 * a[3] + h2 * b[1] + h3 * b[3] ;
	h0 = ( 6.0f * u2 - 6.0f * u ) / LON_STEP ;
	h1 = 3.0f * u2 - 4.0f * u + 1.0f ;
	h3 = 3.0f * u2 - 2.0f * u ;
	vx = h0 * ( a[0] - b[0] ) + h1 * a[2] + h3 * b[2] ;
	vz = h0 * ( a[1] - b[1] ) + h1 * a[3] + h3 * b[3] ;
	/* the bus's front is its own +x: turned by ry it points at (cos, -sin) */
	ew->scale.y = atan2f( -vz, vx ) * ( 180.0f / 3.14159265f ) ;
}

/*==============================================================*/
/*			A work of the stage								*/
/*==============================================================*/
static PLAYER_WORK *lon_get( PLAYER_WORK *master, Uint8 flag, int no, int kind, int dir, int timer )
{
	PLAYER_WORK *ew = work_get( master, CHAIN_SET, flag ) ;

	if( !ew ){
		if( !lon_short ++ ) host_stage_warn( "no free work for the stage's models" ) ;
		return 0 ;
	}
	ew->disp_flag = 1 ;
	ew->jmp_addr = lon_main ;
	ew->id = no ;
	ew->sub_type = no ;
	ew->obj = obj_stg->obj[no] ;
	ew->type = kind ;
	ew->dir = dir ;
	ew->timer0 = timer ;
	ew->master_w = master ;
	ew->obj_flag = OBJ_BRIGHT ;
	ew->fade.trnsl = 1.0f ;
	return ew ;
}

/*==============================================================*/
/*			A work's model by its number						*/
/*==============================================================*/
static void lon_model( PLAYER_WORK *ew, int no )
{
	ew->id = no ;
	ew->obj = obj_stg->obj[no] ;
}

/*==============================================================*/
/*			A work given back, which then runs no more		*/
/*==============================================================*/
static void lon_free( PLAYER_WORK *ew )
{
	ew->disp_flag = 0 ;
	Push_work( ew ) ;
	lon_gone = 1 ;
}

/*==============================================================*/
/*			A wheel pair of the bus, on it					*/
/*==============================================================*/
static void lon_pull_wheel( PLAYER_WORK *ew, int no )
{
	PLAYER_WORK *nw = lon_get( ew, LIST_BEHIND, no + 26, 5, 0, 0 ) ;

	if( !nw ) return ;
	nw->obj_flag |= OBJ_POS | OBJ_ROT_X | OBJ_ROT_Y ;
	nw->base_mtx = &ew->obj_mtx ;
	nw->spd = nw->acc = lon_part_pos[no] ;
	nw->scale = lon_part_rot ;
}

/*==============================================================*/
/*			The four lights by the bus's way				*/
/*==============================================================*/
static void lon_pull_lights( PLAYER_WORK *ew )
{
	PLAYER_WORK *nw ;
	int i ;

	for( i = 0 ; i < 4 ; i ++ ){
		if( !( nw = lon_get( ew, LIST_BEHIND, i + 5, 2, 0, 0 ) ) ) return ;
		nw->obj_flag |= OBJ_POS | OBJ_TRNSL ;
		nw->sub_type = i ;		/* that game's type0 */
		nw->master_w = lon_bus ;
		nw->fade.trnsl = 1.0f ;
		nw->acc.x = nw->acc.y = nw->acc.z = 0.0f ;
	}
}

/*==============================================================*/
/*			The stage's models set, its fog and its light	*/
/*==============================================================*/
void stage_london_set( void )
{
	const LON_LOOK *lk ;
	PLAYER_WORK *ew ;
	int i ;

	lon_short = 0 ;
	lon_bus = 0 ;
	/* the host keeps the look too, for the sky it draws past the model (ports/port/game/stage_fill_london.c) */
	lon_look_no = host_stage_london_look( vs_sys_work.round_cnt > 0 ? 1 : lon_toggle ) ;
	lon_toggle ^= 1 ;
	for( i = 0 ; i < LON_ROWS ; i ++ ){
		const LON_EF *ef = &lon_ef[i] ;

		if( !( ew = lon_get( 0, LIST_END, ef->no, ef->kind, ef->dir, ef->timer ) ) ) continue ;
		/* the first is the stage's own model, which the stage draws itself; the third only sets the lights (that game's
		   work for it has no model to show: its in_screen is always 0) */
		if( i == 0 || ef->kind == 8 ){
			ew->obj = 0 ;
			ew->disp_flag = 0 ;
		}
	}
	lk = &lon_looks[lon_look()] ;
	light_dir_set( ( VEC3 * )&lk->light ) ;
	fog_work.on = 1 ;
	fog_work.len = lk->len ;
	fog_work.density = lk->density ;
	fog_work.r = bright_work.rate[1] * lk->r ;
	fog_work.g = bright_work.rate[2] * lk->g ;
	fog_work.b = bright_work.rate[3] * lk->b ;
}

/*==============================================================*/
/*			Kind 0: still									*/
/*==============================================================*/
static void lon_00_move( PLAYER_WORK *ew )
{
	ew->disp_flag = 1 ;
}

/*==============================================================*/
/*			Kind 1: the bus: a wait of 240 frames out of		*/
/*			sight as its sound rises, then along its way over	*/
/*			1500 frames, its sound fading with its distance,	*/
/*			and from the start again							*/
/*==============================================================*/
static void lon_01_move( PLAYER_WORK *ew )
{
	Float vol ;

	if( lon_look() ) lon_model( ew, 12 ) ;
	lon_bus = ew ;
	if( ( Sint32 )ew->work2 != lon_look() ){
		ew->work2 = lon_look() ;
		lon_se( LON_SND, 0 ) ;
		lon_se_vol( LON_SND, 0 ) ;
	}
	switch( ew->routine_0 ){
	case 0 :
		ew->routine_0 ++ ;
		ew->obj_flag |= OBJ_POS | OBJ_ROT_Y ;
		ew->acc.y = 2.5f ;
		lon_on_way( ew, 0 ) ;
		ew->work2 = -1 ;
		lon_pull_wheel( ew, 0 ) ;
		lon_pull_wheel( ew, 1 ) ;
		break ;
	case 1 :
		ew->routine_0 ++ ;
		ew->timer0 = 240 ;
		ew->dir = 0 ;
		lon_on_way( ew, 0 ) ;
		ew->work1 = 0 ;
		if( ( Sint32 )ew->work2 != lon_look() ){
			ew->work2 = lon_look() ;
			lon_se( LON_SND, 0 ) ;
			lon_se_vol( LON_SND, 0 ) ;
		}
	case 2 :
		ew->timer0 -- ;
		if( ew->timer0 == 0 ){
			ew->routine_0 ++ ;
			ew->work1 = 8 ;
			break ;
		}
		if( ( ew->timer0 & 3 ) == 0 ){
			ew->work1 = ( ew->work1 + 2 ) & 0xff ;
			lon_se_vol( LON_SND, ew->work1 ) ;
		}
		if( ( ew->timer0 & 31 ) == 0 ) lon_se_pan( LON_SND, 16 - ( ew->work1 >> 4 ) ) ;
		break ;
	case 3 :
		if( ++ ew->timer0 >= 360 ) ew->timer0 = 0 ;
		if( ++ ew->timer1 >= 1500 ){
			ew->timer1 = 0 ;
			ew->dir = 0 ;
			ew->routine_0 = 1 ;
		} else {
			ew->dir = 1 ;
			lon_on_way( ew, ew->timer1 ) ;
		}
		if( ( ew->timer1 & 7 ) == 0 ){
			if( ew->acc.z >= -512.0f ){
				vol = -ew->acc.z ;
				vol = ( 512.0f - vol ) / 4.0f ;
			}
			else vol = 0.0f ;
			/* going off behind the block, it dies away before it is taken back */
			if( ew->timer1 > LON_GONE - 200 )
				vol = ew->timer1 < LON_GONE ? vol * ( LON_GONE - ew->timer1 ) / 200.0f : 0.0f ;
			lon_se_vol( LON_SND, ( Uint8 )vol ) ;
		}
		if( ( ew->timer1 & 15 ) == 0 ){
			if( ew->timer1 >= 350 && ew->timer1 <= 862 ){
				ew->work1 = ( ew->work1 - 1 ) & 0xff ;
				if( ew->work1 & 0x80 ) ew->work1 = 0 ;
			}
			lon_se_pan( LON_SND, ew->work1 ) ;
		}
		break ;
	}
	/* out of sight while it waits and once it is gone */
	ew->disp_flag = ew->routine_0 == 3 && ew->timer1 > 0 && ew->timer1 <= LON_GONE ;
}

/*==============================================================*/
/*			Kind 2: a light by the bus's way, by its number	*/
/*			(sub_type): lit as the bus passes the second time,	*/
/*			the last one gone as it passes					*/
/*==============================================================*/
static void lon_02_move( PLAYER_WORK *ew )
{
	PLAYER_WORK *w ;

	if( lon_look() ){
		lon_free( ew ) ;
		return ;
	}
	w = ew->master_w ;
	switch( ew->routine_0 ){
	case 0 :
		if( w->dir && w->acc.x <= 0.77f ) ew->routine_0 ++ ;
		break ;
	case 1 :
		if( w->dir == 0 ) ew->routine_0 ++ ;
		break ;
	case 2 :
		if( ew->sub_type == 3 ){
			if( w->dir == 0 ) break ;
			if( w->acc.x > 25.0f ) break ;
			ew->routine_0 = 6 ;
		} else {
			if( w->dir == 0 ) break ;
			if( w->acc.x > -5.0f ) break ;
			ew->routine_0 ++ ;
			ew->obj_flag |= OBJ_TRNSL ;
			ew->timer0 = 10 ;
			ew->spd.x = 1.0f / ew->timer0 ;
		}
		break ;
	case 3 :
		ew->timer0 -- ;
		if( ew->timer0 <= 0 ){
			ew->fade.trnsl = 0.0f ;
			ew->routine_0 ++ ;
			ew->timer0 = 10 ;
			lon_model( ew, ew->sub_type + 13 ) ;
		} else {
			ew->fade.trnsl = ew->fade.trnsl - ew->spd.x ;
		}
		break ;
	case 4 :
		ew->timer0 -- ;
		if( ew->timer0 <= 0 ){
			ew->routine_0 ++ ;
			ew->fade.trnsl = 1.0f ;
			ew->obj_flag &= ~OBJ_TRNSL ;
		} else {
			ew->fade.trnsl = ew->fade.trnsl + ew->spd.x ;
		}
		break ;
	case 5 :
		break ;
	case 6 :
		ew->disp_flag = 0 ;
		break ;
	}
}

/*==============================================================*/
/*			Kinds 3 and 6: shown only in the other look		*/
/*==============================================================*/
static void lon_03_move( PLAYER_WORK *ew )
{
	ew->disp_flag = lon_look() ? 1 : 0 ;
}

/*==============================================================*/
/*			Kind 4: through its two models; with dir 0, gone	*/
/*			in the other look									*/
/*==============================================================*/
static void lon_04_move( PLAYER_WORK *ew )
{
	if( !ew->dir && lon_look() ){
		lon_free( ew ) ;
		return ;
	}
	if( ++ ew->timer0 >= 32 ) ew->timer0 = 0 ;
	lon_model( ew, ew->sub_type + ew->timer0 / 16 ) ;	/* sub_type keeps its first model */
}

/*==============================================================*/
/*			Kind 5: a wheel pair of the bus, turning			*/
/*==============================================================*/
static void lon_05_move( PLAYER_WORK *ew )
{
	ew->scale.x = ew->master_w->timer0 * 4.0f ;
	ew->disp_flag = ew->master_w->disp_flag ;
}

/*==============================================================*/
/*			Kind 7: gone in the other look					*/
/*==============================================================*/
static void lon_07_move( PLAYER_WORK *ew )
{
	if( lon_look() ) lon_free( ew ) ;
	else ew->disp_flag = 1 ;
}

/*==============================================================*/
/*			Kind 8: sets the lights once the bus is there		*/
/*==============================================================*/
static void lon_08_move( PLAYER_WORK *ew )
{
	ew->disp_flag = 0 ;
	switch( ew->routine_0 ){
	case 0 :
		ew->routine_0 ++ ;
		lon_bus = 0 ;
		break ;
	case 1 :
		if( lon_bus ){
			lon_pull_lights( ew ) ;
			lon_free( ew ) ;
		}
		break ;
	}
}

/*==============================================================*/
/*			Kind 9: hidden until the bus has come in (first	*/
/*			pass), or in the other look						*/
/*==============================================================*/
static void lon_09_move( PLAYER_WORK *ew )
{
	PLAYER_WORK *w ;

	switch( ew->routine_0 ){
	case 0 :
		ew->disp_flag = 0 ;
		if( !lon_look() ){
			w = lon_bus ;
			if( w == 0 || w->dir == 0 || w->acc.x > 0.77f ) break ;
		}
		ew->routine_0 ++ ;
		ew->disp_flag = 1 ;
		break ;
	case 1 :
		break ;
	}
}

/*==============================================================*/
/*			A model's frame, by its kind, then its place		*/
/*			and turns in this game's units					*/
/*==============================================================*/
static void lon_main( PLAYER_WORK *ew )
{
	static void ( *kind_tbl[10] )( PLAYER_WORK *ew ) = {
		lon_00_move, lon_01_move, lon_02_move, lon_03_move, lon_04_move,
		lon_05_move, lon_03_move, lon_07_move, lon_08_move, lon_09_move,
	} ;

	lon_gone = 0 ;
	ew->disp_flag = 1 ;
	kind_tbl[ew->type]( ew ) ;
	if( lon_gone ) return ;
	/* that game's in_screen starts each frame at 1; kinds 3, 6, 8 and 9 and a light's end say 0 */
	ew->obj_flag |= OBJ_BRIGHT ;
	if( !ew->obj ) ew->disp_flag = 0 ;
	ew->pos.x = ew->acc.x * 10.0f ;
	ew->pos.y = ew->acc.y * 10.0f ;
	ew->pos.z = ew->acc.z * 10.0f ;
	ew->rot[0] = DEG_ANG( ew->scale.x ) ;
	ew->rot[1] = DEG_ANG( ew->scale.y ) ;
	ew->rot[2] = DEG_ANG( ew->scale.z ) ;
}

/*==============================================================*/
/*	End of File.												*/
/*==============================================================*/
/* "stg_london.c" End of File	*/
#endif
