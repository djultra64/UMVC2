/* The animated New York stage of Capcom vs. SNK 2 (Japan), from the player's own disc image (ports/port/sdl/stage_mods.c):
   a port of that game's stage 6 table of 6 models and its 10 kinds of movement. A giant reclining figure turns slowly on
   the roof across the way, its mug arm, hat and head each moving along keys of their own; a sign blinks every 300 frames;
   a helicopter flies a long line through the sky behind the roofs, shrinking and growing with its distance, its rotors
   turning, its sound louder the nearer it is. Only the models are the disc's; nothing here changes a fighter. The work's
   fields hold what the game's work does, but this game's work draws its place in a tenth of that game's units and keeps its
   turns as angles, so the state of each work that is in that game's units (pos, spd where it began, rot in degrees,
   scale) is in a table of its own, nyc_st, by the work's sub_type, and is written to the work at the end of each frame
   (as stg_barentsburg.c does). The fields it keeps: id its first model, type its kind, dir its own, timer0 and timer1 its
   timers, routine_0 its step, master_w the work it rides on (its matrix is base_mtx).
   One thing differs from that game: there a work's matrix (obj_mtx) is kept before its scale is put on it, so the parts
   that ride on the helicopter scale their own place and size by hand. Here obj_mtx has the scale in it, so the parts only
   keep their place (in the tenths of units, as it is in the table) and take the scale from the matrix they ride on: the
   same drawing. */
#if defined(HOST_PORT) && defined(TARGET_DC)
#include "player.h"
#include "scr.h"
#include "stage_mods.h"
#include "stage_audio.h"

/* four turns are added so that a negative angle rounds as a positive one */
#define DEG_ANG( n )	( ( Sint32 )( ( n ) * 65536.0f / 360.0f + 0.5f + 262144.0f ) & 0xffff )
#define NYC_SLOTS		16	/* that game's 6 models and what they set (12 at most), with room over */
#define NYC_UNIT		10.0f	/* this game's units in that game's */
#define NYC_STAGE_ROW	2	/* the row that is the stage's own model, which the stage draws itself */

typedef struct NYC_EF {
	Uint8	no ;	/* its first model */
	Uint8	pos ;	/* its place in nyc_pos, 0 none */
	Uint8	rot ;	/* its turn in nyc_rot, 0 none */
	Uint8	kind ;
} NYC_EF ;

/* what the game's work holds in that game's units */
typedef struct NYC_ST {
	VEC3	pos ;
	VEC3	spd ;
	VEC3	rot ;	/* degrees */
	VEC3	scale ;
	Uint8	sounded ;	/* kind 3: its sound is asked for (that game's rate_x against the round) */
} NYC_ST ;

/* that game's six rows, in its order: the sky, the roofs at the right, the stage itself, the figure (turning), the sign
   (blinking) and the helicopter */
static const NYC_EF nyc_ef[6] = {
	{ 11, 0, 0, 0 }, { 12, 0, 0, 0 }, { 0, 0, 0, 0 }, { 1, 1, 1, 1 }, { 3, 0, 0, 2 }, { 5, 0, 0, 3 },
} ;
/* the sky; the building at the right; the stage; the figure and the sign, with the billboard; the helicopter */
static const Float nyc_anchor[6] = { 0.0f, 850.0f, 0.0f, 350.0f, 350.0f, 0.0f, } ;
static const VEC3 nyc_pos[2] = {
	{ 0.0f, 0.0f, 0.0f }, { 24.38f, 16.52f, -28.53f },
} ;
static const VEC3 nyc_rot[2] = {
	{ 0.0f, 0.0f, 0.0f }, { 0.0f, -45.0f, 0.0f },
} ;

/* kind 1's turn on y, over 2688 frames */
static const Float nyc_s001_ang[64] = {
	-45.0f, -45.0f, -45.0f, -45.0f, -30.0f, -32.0f, -29.0f, -30.0f,
	-60.0f, -61.0f, -60.0f, -60.0f, -60.0f, -60.0f, -60.0f, -60.0f,
	-49.8f, -50.5f, -50.2f, -50.0f, -50.0f, -50.0f, -50.0f, -50.0f,
	-45.0f, -45.0f, -30.0f, -30.0f, -45.0f, -45.0f, -30.0f, -30.0f,
	-30.0f, -45.0f, -45.0f, -45.0f, -30.0f, -20.0f, -40.0f, -50.0f,
	-45.0f, -45.0f, -45.0f, -45.0f, -45.0f, -20.0f, -22.0f, -20.0f,
	-20.0f, -20.0f, -20.0f, -20.0f, -20.0f, -10.0f, -10.0f, -10.0f,
	-10.0f, -45.0f, -46.0f, -44.0f, -45.0f, -45.0f, -45.0f, -45.0f,
} ;

/* the parts kinds 1 and 6 set: each one's model and kind */
static const Uint8 nyc_part[4][2] = {
	{ 2, 6 }, { 9, 7 }, { 10, 8 }, { 8, 9 },
} ;

/* kind 3's lines, each of (value, key) points: its turns on x, y and z in 1440/65536ths of a degree, its place in 16ths of
   a unit, and its size in 16ths */
typedef struct NYC_PT {
	Sint16	val ;
	Sint16	key ;
} NYC_PT ;
static const NYC_PT nyc_rx3[13] = {
	{ 0, 4 }, { 0, 200 }, { -641, 320 }, { -306, 400 }, { -306, 480 }, { -389, 520 },
	{ -320, 600 }, { -320, 680 }, { -248, 760 }, { 248, 920 }, { -317, 1000 }, { -337, 1200 },
	{ -337, 1600 },
} ;
static const NYC_PT nyc_ry3[13] = {
	{ -5642, 4 }, { -5455, 200 }, { -5495, 320 }, { -5465, 400 }, { -5465, 480 }, { -6314, 520 },
	{ -6304, 600 }, { -6304, 680 }, { -7512, 760 }, { -9837, 920 }, { -10511, 1000 }, { -10636, 1200 },
	{ -10636, 1600 },
} ;
static const NYC_PT nyc_rz3[13] = {
	{ 0, 4 }, { 0, 200 }, { 742, 320 }, { 354, 400 }, { 354, 480 }, { 503, 520 },
	{ 399, 600 }, { 399, 680 }, { 250, 760 }, { -111, 920 }, { -212, 1000 }, { -238, 1200 },
	{ -238, 1600 },
} ;
static const NYC_PT nyc_x3[14] = {
	{ 48, 4 }, { -165, 200 }, { -357, 280 }, { -412, 320 }, { -407, 360 }, { -440, 520 },
	{ -445, 600 }, { -461, 682 }, { -762, 760 }, { -730, 800 }, { -939, 920 }, { -1401, 1000 },
	{ -1846, 1200 }, { -2477, 1600 },
} ;
static const NYC_PT nyc_y3[14] = {
	{ 176, 4 }, { 1288, 198 }, { 1288, 276 }, { 1078, 324 }, { 1364, 420 }, { 773, 532 },
	{ 858, 600 }, { 705, 680 }, { 799, 760 }, { 601, 800 }, { 1311, 920 }, { 1016, 1000 },
	{ 1489, 1196 }, { 1422, 1602 },
} ;
static const NYC_PT nyc_z3[14] = {
	{ -4031, 4 }, { -3168, 200 }, { -2634, 280 }, { -2656, 320 }, { -2657, 360 }, { -2238, 520 },
	{ -2215, 600 }, { -2219, 680 }, { -2153, 756 }, { -2195, 800 }, { -2479, 920 }, { -3096, 1000 },
	{ -3721, 1200 }, { -4512, 1600 },
} ;
static const NYC_PT nyc_s3[6] = {
	{ 6, 2 }, { 8, 288 }, { 16, 480 }, { 12, 976 }, { 7, 1212 }, { 5, 1600 },
} ;
static const NYC_PT *const nyc_line[7] = {
	nyc_rx3, nyc_ry3, nyc_rz3, nyc_x3, nyc_y3, nyc_z3, nyc_s3,
} ;
static const Sint8 nyc_line_n[7] = { 13, 13, 13, 14, 14, 14, 6, } ;

/* kind 3's second part's place */
static const VEC3 nyc_tail = { -45.0872f, -2.0139f, -0.8941f } ;

/* the keys of kinds 6 to 9: kind 7's over 256 frames, the others' over 2688; that game reads the first 64 of kind 6's and
   kind 9's tables, and its tables are longer */
static const Float nyc_s002_ang[64] = {
	0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 20.0f,
	24.0f, 18.0f, 21.0f, 20.0f, 0.0f, 0.0f, 0.0f, 0.0f,
	0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
	0.0f, 19.0f, 20.0f, 19.5f, 20.0f, 20.5f, 20.0f, 20.0f,
	5.0f, 20.0f, 15.0f, 15.5f, 15.0f, 15.5f, 20.0f, 20.0f,
	20.0f, 0.0f, 20.0f, 10.0f, 12.0f, 10.0f, 10.0f, 10.0f,
	10.0f, 10.0f, 10.0f, 0.0f, 2.0f, 0.0f, 0.0f, 5.0f,
	5.0f, 5.0f, 5.0f, 20.0f, 20.5f, 20.0f, 20.5f, 0.0f,
} ;
static const Float nyc_s009_ang[16] = {
	0.0f, 0.0f, 0.0f, 0.0f, -5.0f, -5.0f, -5.0f, -5.0f,
	-5.0f, -5.0f, -5.0f, -5.0f, 0.0f, 0.0f, 0.0f, 0.0f,
} ;
static const Float nyc_ry8[64] = {
	0.0f, 0.0f, 0.0f, 0.0f, -5.0f, -5.0f, -5.0f, -5.0f,
	0.0f, 0.0f, 0.0f, 0.0f, -5.0f, -10.0f, -5.0f, -20.0f,
	30.0f, 30.0f, 30.0f, 30.0f, 30.0f, 30.0f, 30.0f, 0.0f,
	0.0f, -5.0f, 0.0f, -10.0f, 10.0f, 5.0f, -5.0f, -5.0f,
	10.0f, 0.0f, 0.0f, 0.0f, 5.0f, 5.0f, -5.0f, 5.0f,
	0.0f, 0.0f, 0.0f, 0.0f, 5.0f, 5.0f, 5.0f, 5.0f,
	0.0f, 0.0f, 0.0f, 0.0f, -5.0f, -5.0f, -5.0f, -5.0f,
	0.0f, 0.0f, 0.0f, 0.0f, 5.0f, 5.0f, 5.0f, 5.0f,
} ;
static const Float nyc_rx8[64] = {
	0.0f, 0.0f, 0.0f, 0.0f, 4.0f, 0.0f, 0.0f, 0.0f,
	0.0f, 0.0f, 0.0f, 0.0f, 4.0f, -2.0f, 0.0f, 0.0f,
	0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
	0.0f, 0.0f, 5.0f, -8.0f, 10.0f, -4.0f, 1.0f, -8.0f,
	0.0f, 4.0f, -4.0f, 8.0f, -8.0f, 0.0f, 2.0f, 0.0f,
	0.0f, 0.0f, -8.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
	0.0f, 0.0f, 0.0f, 0.0f, 8.0f, 0.0f, 0.0f, 0.0f,
	0.0f, 0.0f, -4.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
} ;
static const Float nyc_rx9[64] = {
	0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 20.0f,
	24.0f, 18.0f, 21.0f, 20.0f, 0.0f, 0.0f, 0.0f, 0.0f,
	0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
	0.0f, 5.0f, 5.0f, -5.0f, -5.0f, 5.0f, 5.0f, 0.0f,
	-10.0f, -5.0f, 0.0f, 0.0f, 0.0f, 5.0f, 10.0f, 5.0f,
	0.0f, 10.0f, 12.0f, 10.0f, 10.0f, 10.0f, 10.0f, 10.0f,
	10.0f, 0.0f, 2.0f, 0.0f, 0.0f, 5.0f, 5.0f, 5.0f,
	5.0f, 20.0f, 20.5f, 20.0f, 20.5f, 0.0f, 4.0f, 2.0f,
} ;
static const Float nyc_rz9[64] = {
	0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
	0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
	0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
	0.0f, -4.0f, 0.0f, 20.0f, 20.0f, 30.0f, 20.0f, 0.0f,
	0.0f, 20.0f, 0.0f, -8.0f, 10.0f, 0.0f, 4.0f, 0.0f,
	0.0f, 10.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
	0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -5.0f, 0.0f, 0.0f,
	1.0f, -1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
} ;

/* the fog and light of that game's stage 6: a short, dense, brown-red fog (its fog number 14, number 6 of the fog table)
   and the usual light */
static VEC3 nyc_light = { 0.0f, 1.0f, 1.0f } ;
#define NYC_FOG_LEN		23
#define NYC_FOG_DENSITY	6000.0f

static void nyc_main( PLAYER_WORK *ew ) ;

static NYC_ST nyc_st[NYC_SLOTS] ;
static int nyc_n ;
static int nyc_short ;
#define ST( w )		( &nyc_st[( w )->sub_type] )

/*==============================================================*/
/*			The sounds of that game's stage 6					*/
/*==============================================================*/
enum { NYC_SE_START, NYC_SE_VOL, NYC_SE_PAN } ;

/* SOUND: the one place the stage's sounds are asked for, called where that game calls its CpSnd_* functions (all of them
   its stage group 0x22, sound 8, the helicopter's):
   NYC_SE_START  CpSnd_sw_vo_Req( ew, 8 ): starts sound 8 (pan always 0: that game divides get_2d_pan2's 0 to 15 by 24 again)
   NYC_SE_VOL    CpSnd_st_vol_Req( ew, 8, vol ): vol 0 to 123
   NYC_SE_PAN    CpSnd_st_pan_Req( ew, 8, pan ): pan 0 to 15 (0 left, 15 right), from the helicopter's x against the screen's
   Wired to host_stage_se, host_stage_se_vol and host_stage_se_pan (kind 7). */
static void nyc_se( int op, int no, int vol, int pan )
{
	/* kind 7: CvS2 stage 6 + 1 */
	switch( op ){
	case NYC_SE_START : host_stage_se( 7, no, pan ) ; break ;
	case NYC_SE_VOL : host_stage_se_vol( 7, no, vol ) ; break ;
	case NYC_SE_PAN : host_stage_se_pan( 7, no, pan ) ; break ;
	}
}

/*==============================================================*/
/*			That game's get_2d_pan2: a work's pan, 0 to 15		*/
/*			(its camera's x is about a third of this one's)		*/
/*==============================================================*/
static int nyc_pan( PLAYER_WORK *ew )
{
	Sint16 pan = ST( ew )->pos.x - scr_work.eye[1].x * ( 312.0f / 960.0f ) * 384.0f / 640.0f + 192.0f ;

	if( pan < 0 ) pan = 0 ;
	if( pan > 383 ) pan = 383 ;
	return pan / 24 & 15 ;
}

/*==============================================================*/
/*			A value between the keys of a curve					*/
/*==============================================================*/
static Float nyc_tblmove( const Float *key, Sint32 time, Sint32 now, Sint32 keys )
{
	Sint32 len = time / keys ;
	Sint32 no = now / len ;

	return key[no] + ( key[( no + 1 ) % keys] - key[no] ) / len * ( now % len ) ;
}

/*==============================================================*/
/*			The value at x along the straight lines between		*/
/*			a line's n points									*/
/*==============================================================*/
static Float nyc_linemove( const NYC_PT *tbl, int x, int n )
{
	Float a ;
	int i ;

	for( i = 0 ; i < n ; i ++ ) if( tbl[i].key > x ) break ;
	if( i == n ) return tbl[i - 1].val ;
	if( i == 0 ) return tbl[0].val ;
	a = ( Float )( x - tbl[i - 1].key ) / ( Float )( tbl[i].key - tbl[i - 1].key ) ;
	return tbl[i - 1].val + ( ( Float )tbl[i].val - ( Float )tbl[i - 1].val ) * a ;
}

/*==============================================================*/
/*			A work of the stage, or none						*/
/*==============================================================*/
static PLAYER_WORK *nyc_get( PLAYER_WORK *master, Uint8 flag, int no, int kind, Sint32 draw )
{
	PLAYER_WORK *ew ;

	if( nyc_n >= NYC_SLOTS || !( ew = work_get( master, CHAIN_SET, flag ) ) ){
		if( !nyc_short ++ ) host_stage_warn( "no free work for the stage's models" ) ;
		return 0 ;
	}
	memset( &nyc_st[nyc_n], 0, sizeof( NYC_ST ) ) ;
	ew->sub_type = nyc_n ++ ;
	ew->jmp_addr = nyc_main ;
	ew->id = no ;
	ew->obj = obj_stg->obj[no] ;
	ew->type = kind ;
	ew->dir = 0 ;
	ew->timer0 = 0 ;
	ew->timer1 = 0 ;
	ew->routine_0 = 0 ;
	ew->disp_flag = 1 ;
	ew->obj_flag = draw | OBJ_BRIGHT ;
	ew->base_mtx = 0 ;
	ew->master_w = master ;
	return ew ;
}

/*==============================================================*/
/*			The stage's models set, its fog and its light		*/
/*==============================================================*/
void stage_newyork_set( void )
{
	PLAYER_WORK *ew ;
	int i ;

	nyc_n = 0 ;
	nyc_short = 0 ;
	for( i = 0 ; i < 6 ; i ++ ){
		const NYC_EF *ef = &nyc_ef[i] ;
		Sint32 draw = 0 ;

		if( ef->pos ) draw |= OBJ_POS ;
		if( ef->rot ) draw |= OBJ_ROT_X | OBJ_ROT_Y | OBJ_ROT_Z ;
		if( !( ew = nyc_get( 0, LIST_END, ef->no, ef->kind, draw ) ) ) continue ;
		ST( ew )->pos = nyc_pos[ef->pos] ;
		ST( ew )->spd = nyc_pos[ef->pos] ;
		ST( ew )->rot = nyc_rot[ef->rot] ;
		if( nyc_anchor[i] != 0.0f ){
			ST( ew )->pos.x += ( stage_layout_x( nyc_anchor[i], STAGE_NYC_SPAN, STAGE_NYC_EXTRA ) - nyc_anchor[i] ) / NYC_UNIT ;
			ST( ew )->spd.x = ST( ew )->pos.x ;
			ew->obj_flag |= OBJ_POS ;
		}
		/* the stage's own model, which the stage draws itself */
		if( i == NYC_STAGE_ROW ) ew->obj = 0 ;
	}
	light_dir_set( &nyc_light ) ;
	fog_work.on = 1 ;
	fog_work.len = NYC_FOG_LEN ;
	fog_work.density = NYC_FOG_DENSITY ;
	fog_work.r = bright_work.rate[1] * 153 ;
	fog_work.g = bright_work.rate[2] * 64 ;
	fog_work.b = bright_work.rate[3] * 38 ;
}

/*==============================================================*/
/*			Kind 0: still										*/
/*==============================================================*/
static void nyc_00_move( PLAYER_WORK *ew )
{
}

/*==============================================================*/
/*			Part no of nyc_part, on ew's matrix					*/
/*==============================================================*/
static void nyc_01_pull_sub( PLAYER_WORK *ew, int no )
{
	PLAYER_WORK *nw = nyc_get( ew, LIST_BEHIND, nyc_part[no][0], nyc_part[no][1], 0 ) ;

	if( nw ) nw->base_mtx = &ew->obj_mtx ;
}

/*==============================================================*/
/*			Kind 1: turned on y along its keys, with three		*/
/*			parts												*/
/*==============================================================*/
static void nyc_01_move( PLAYER_WORK *ew )
{
	NYC_ST *s = ST( ew ) ;

	if( ew->routine_0 == 0 ){
		ew->routine_0 ++ ;
		ew->obj_flag = OBJ_POS | OBJ_ROT_Y ;
		nyc_01_pull_sub( ew, 0 ) ;
		nyc_01_pull_sub( ew, 1 ) ;
		nyc_01_pull_sub( ew, 2 ) ;
	}
	if( ++ ew->timer0 >= 2688 ) ew->timer0 = 0 ;
	s->rot.y = nyc_tblmove( nyc_s001_ang, 2688, ew->timer0, 64 ) ;
}

/*==============================================================*/
/*			Kind 2: every 300 frames, blinks to its next model	*/
/*			for 32												*/
/*==============================================================*/
static void nyc_02_move( PLAYER_WORK *ew )
{
	if( ew->timer1 ){
		ew->timer1 -- ;
		ew->obj = obj_stg->obj[ew->id + ( ew->timer1 / 8 & 1 )] ;
	} else {
		if( ++ ew->timer0 >= 300 ){
			ew->timer0 = 0 ;
			ew->timer1 = 32 ;
		}
		ew->obj = obj_stg->obj[ew->id] ;
	}
}

/*==============================================================*/
/*			Kind 3's part no, kind 4 or 5, on ew's matrix		*/
/*==============================================================*/
static void nyc_03_pull_sub( PLAYER_WORK *ew, int no )
{
	PLAYER_WORK *nw ;
	NYC_ST *s ;

	/* it takes the scale from ew's matrix (see the top): no OBJ_SCALE */
	if( !( nw = nyc_get( ew, LIST_BEHIND, no + 6, no + 4, OBJ_ROT_Y ) ) ) return ;
	s = ST( nw ) ;
	if( no ){
		nw->obj_flag = OBJ_POS | OBJ_ROT_X | OBJ_ROT_Y ;
		s->rot.y = -90.0f ;
		s->pos = s->spd = nyc_tail ;
	}
	nw->base_mtx = &ew->obj_mtx ;
}

/*==============================================================*/
/*			Kind 3: along its lines, with its two parts, its	*/
/*			sound louder the nearer it is						*/
/*==============================================================*/
static void nyc_03_move( PLAYER_WORK *ew )
{
	NYC_ST *s = ST( ew ) ;
	Float vol ;

	if( ew->routine_0 == 0 ){
		ew->routine_0 ++ ;
		ew->obj_flag = OBJ_POS | OBJ_ROT_X | OBJ_ROT_Y | OBJ_ROT_Z | OBJ_SCALE ;
		nyc_03_pull_sub( ew, 0 ) ;
		nyc_03_pull_sub( ew, 1 ) ;
		s->sounded = 0 ;
	}
	/* that game asks once for each round (a stage's works are set again with each round here) */
	if( !s->sounded ){
		s->sounded = 1 ;
		nyc_se( NYC_SE_START, 8, 0, 0 ) ;
		nyc_se( NYC_SE_VOL, 8, 0, 0 ) ;
	}
	if( ++ ew->timer0 >= 1600 ) ew->timer0 = 0 ;
	s->rot.x = nyc_linemove( nyc_line[0], ew->timer0, nyc_line_n[0] ) * 1440.0f / 65536.0f ;
	s->rot.y = nyc_linemove( nyc_line[1], ew->timer0, nyc_line_n[1] ) * 1440.0f / 65536.0f ;
	s->rot.z = nyc_linemove( nyc_line[2], ew->timer0, nyc_line_n[2] ) * 1440.0f / 65536.0f ;
	s->pos.x = nyc_linemove( nyc_line[3], ew->timer0, nyc_line_n[3] ) / 16.0f ;
	s->pos.y = nyc_linemove( nyc_line[4], ew->timer0, nyc_line_n[4] ) / 16.0f ;
	s->pos.z = nyc_linemove( nyc_line[5], ew->timer0, nyc_line_n[5] ) / 16.0f ;
	s->scale.x = s->scale.y = s->scale.z = nyc_linemove( nyc_line[6], ew->timer0, nyc_line_n[6] ) / 16.0f ;
	if( ( ew->timer0 & 7 ) == 0 ){
		vol = s->pos.z + 130.0f ;
		vol = -vol ;
		vol = 128.0f - vol ;
		if( vol < 0.0f ) vol = 0.0f ;
		nyc_se( NYC_SE_VOL, 8, ( int )vol, 0 ) ;
		nyc_se( NYC_SE_PAN, 8, 0, nyc_pan( ew ) ) ;
	}
}

/*==============================================================*/
/*			Kinds 4 and 5: on the helicopter's matrix, turning	*/
/*			on y (the main rotor) and on x (the tail rotor);	*/
/*			that game sizes them with their parent here the		*/
/*			matrix does											*/
/*==============================================================*/
static void nyc_04_move( PLAYER_WORK *ew )
{
	if( ++ ew->timer0 >= 360 ) ew->timer0 -= 360 ;
	ST( ew )->rot.y = ew->timer0 * 50.0f ;
}

static void nyc_05_move( PLAYER_WORK *ew )
{
	if( ++ ew->timer0 >= 360 ) ew->timer0 -= 360 ;
	ST( ew )->rot.x = ew->timer0 * 50.0f ;
}

/*==============================================================*/
/*			Kind 6: turned on x along its keys, with a part		*/
/*==============================================================*/
static void nyc_06_move( PLAYER_WORK *ew )
{
	if( ew->routine_0 == 0 ){
		ew->routine_0 ++ ;
		ew->obj_flag |= OBJ_ROT_X ;
		nyc_01_pull_sub( ew, 3 ) ;
	}
	if( ++ ew->timer0 >= 2688 ) ew->timer0 = 0 ;
	ST( ew )->rot.x = nyc_tblmove( nyc_s002_ang, 2688, ew->timer0, 64 ) ;
}

/*==============================================================*/
/*			Kind 7: turned on y along its keys					*/
/*==============================================================*/
static void nyc_07_move( PLAYER_WORK *ew )
{
	NYC_ST *s = ST( ew ) ;

	if( ew->routine_0 == 0 ){
		ew->routine_0 ++ ;
		ew->obj_flag |= OBJ_POS | OBJ_ROT_X | OBJ_ROT_Y ;
		s->pos.x = 21.0f ;
		s->pos.y = 2.0f ;
		s->pos.z = 0.0f ;
		s->rot.x = 90.0f ;
	}
	if( ++ ew->timer0 >= 256 ) ew->timer0 = 0 ;
	s->rot.y = nyc_tblmove( nyc_s009_ang, 256, ew->timer0, 16 ) ;
}

/*==============================================================*/
/*			Kind 8: turned on y and x along its keys			*/
/*==============================================================*/
static void nyc_08_move( PLAYER_WORK *ew )
{
	NYC_ST *s = ST( ew ) ;

	if( ew->routine_0 == 0 ){
		ew->routine_0 ++ ;
		ew->obj_flag |= OBJ_ROT_X | OBJ_ROT_Y ;
	}
	if( ++ ew->timer0 >= 2688 ) ew->timer0 = 0 ;
	s->rot.y = nyc_tblmove( nyc_ry8, 2688, ew->timer0, 64 ) ;
	s->rot.x = nyc_tblmove( nyc_rx8, 2688, ew->timer0, 64 ) ;
}

/*==============================================================*/
/*			Kind 9: turned on x and z along its keys			*/
/*==============================================================*/
static void nyc_09_move( PLAYER_WORK *ew )
{
	NYC_ST *s = ST( ew ) ;

	if( ew->routine_0 == 0 ){
		ew->routine_0 ++ ;
		ew->obj_flag |= OBJ_POS | OBJ_ROT_X | OBJ_ROT_Z ;
		s->pos.x = -27.0f ;
		s->pos.y = 0.86f ;
		s->pos.z = 28.4f ;
		ew->dir = 0 ;
	}
	if( ++ ew->timer0 >= 2688 ) ew->timer0 = 0 ;
	s->rot.x = nyc_tblmove( nyc_rx9, 2688, ew->timer0, 64 ) ;
	s->rot.z = nyc_tblmove( nyc_rz9, 2688, ew->timer0, 64 ) ;
}

/*==============================================================*/
/*			A model's frame, by its kind, then its place		*/
/*			and turns in this game's units						*/
/*==============================================================*/
static void nyc_main( PLAYER_WORK *ew )
{
	static void ( *kind_tbl[10] )( PLAYER_WORK *ew ) = {
		nyc_00_move, nyc_01_move, nyc_02_move, nyc_03_move, nyc_04_move,
		nyc_05_move, nyc_06_move, nyc_07_move, nyc_08_move, nyc_09_move,
	} ;
	NYC_ST *s = ST( ew ) ;

	kind_tbl[ew->type]( ew ) ;
	ew->obj_flag |= OBJ_BRIGHT ;
	ew->disp_flag = ew->obj ? 1 : 0 ;
	ew->pos.x = s->pos.x * NYC_UNIT ;
	ew->pos.y = s->pos.y * NYC_UNIT ;
	ew->pos.z = s->pos.z * NYC_UNIT ;
	ew->rot[0] = DEG_ANG( s->rot.x ) ;
	ew->rot[1] = DEG_ANG( s->rot.y ) ;
	ew->rot[2] = DEG_ANG( s->rot.z ) ;
	ew->scale = s->scale ;
}

/*==============================================================*/
/*	End of File.												*/
/*==============================================================*/
/* "stg_newyork.c" End of File	*/
#endif
