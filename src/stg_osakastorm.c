/* The animated Osaka-in-a-storm stage of Capcom vs. SNK 2 (Japan), from the player's own disc image (ports/port/sdl/stage_mods.c):
   a port of that game's stage 8 table of 37 models and its 9 kinds of movement, as stg_aomori.c does for the first stage.
   Rain falls over a castle roof and runs through its five models, ripples step through their models on the tiles, a few
   lights blink, and every 360 frames the stage flashes for 15 frames: the sky and the roof's lit model take over, the
   roof and its sheen dim, and bolts of lightning strike at places taken in turn from a table, with a thunder sound. Only the
   models are the disc's; nothing here changes a fighter. Fields of the work: id its first model, type its kind, dir and
   timer0 its own, routine_0 and timer1 kind 5's steps, spd where it began and acc where it is, both in that game's units
   (a tenth of this one's, so pos is acc times 10), sub_type its row of the table, fade its colour while dimmed. The sky
   and roof past their ends, for the views only this game has, are drawn by ports/port/game/stage_fill_osakastorm.c. */
#if defined(HOST_PORT) && defined(TARGET_DC)
#include "player.h"
#include "stage_mods.h"
#include "stage_audio.h"

#define OST_KIND	9	/* host_stage_kind(): that game's stage index 8, plus 1 */
#define OST_ROWS	37	/* that game's table */
#define OST_WORKS	58	/* its 37 rows, the clock, and 20 more where only this one's view reaches: rain past its sides and above */

typedef struct OST_EF {
	Uint8	no ;	/* its first model */
	Uint8	pos ;	/* its place in ost_pos, 0 none */
	Uint8	kind ;
	Sint8	dir ;
	Sint16	timer ;
} OST_EF ;

/* the first 37 are that game's rows (its place 0 and its ripples at 16 to 22 as it has them), then this port's: the clock is
   kind 9 and has no model */
static const OST_EF ost_ef[OST_WORKS] = {
	{ 12, 0, 4, 0, 0 }, { 60, 0, 8, 0, 0 }, { 6, 0, 5, 0, 8 }, { 9, 0, 5, 1, 0 }, { 11, 0, 5, 2, 0 },
	{ 41, 0, 3, 0, 0 }, { 39, 0, 4, 0, 0 }, { 14, 0, 3, 0, 0 }, { 15, 0, 2, 0, 0 }, { 21, 0, 2, 0, 0 },
	{ 27, 0, 2, 0, 0 }, { 33, 0, 2, 0, 0 }, { 54, 0, 7, 3, 0 }, { 57, 0, 6, 2, 0 }, { 59, 0, 7, 1, 0 },
	{ 42, 16, 6, 6, 0 }, { 48, 17, 6, 6, 2 }, { 42, 18, 6, 6, 4 }, { 48, 19, 6, 6, 6 }, { 42, 20, 6, 6, 8 },
	{ 48, 21, 6, 6, 10 }, { 42, 22, 6, 6, 12 },
	{ 1, 1, 1, 0, 0 }, { 2, 2, 1, 0, 0 }, { 3, 3, 1, 0, 0 }, { 4, 4, 1, 0, 0 }, { 5, 5, 1, 0, 0 },
	{ 1, 6, 1, 0, 0 }, { 2, 7, 1, 0, 0 }, { 3, 8, 1, 0, 0 }, { 4, 9, 1, 0, 0 }, { 5, 10, 1, 0, 0 },
	{ 1, 11, 1, 0, 0 }, { 2, 12, 1, 0, 0 }, { 3, 13, 1, 0, 0 }, { 4, 14, 1, 0, 0 }, { 5, 15, 1, 0, 0 },
	/* the clock (that game's st08_move, which it runs in its frame of the stage) */
	{ 0, 0, 9, 0, 0 },
	/* rain past the sides (dir 0: the same band as that game's) */
	{ 1, 23, 1, 0, 0 }, { 3, 24, 1, 0, 0 }, { 5, 25, 1, 0, 0 }, { 2, 26, 1, 0, 0 }, { 4, 27, 1, 0, 0 }, { 1, 28, 1, 0, 0 },
	/* and rain in a band 70 units (700 here) higher, for the view of a super jump: dir is how far its band is raised */
	{ 1, 29, 1, 70, 0 }, { 2, 30, 1, 70, 0 }, { 3, 31, 1, 70, 0 }, { 4, 32, 1, 70, 0 }, { 5, 33, 1, 70, 0 },
	{ 1, 34, 1, 70, 0 }, { 2, 35, 1, 70, 0 }, { 3, 36, 1, 70, 0 }, { 4, 37, 1, 70, 0 }, { 5, 38, 1, 70, 0 },
	{ 1, 39, 1, 70, 0 }, { 2, 40, 1, 70, 0 }, { 3, 41, 1, 70, 0 }, { 4, 42, 1, 70, 0 },
} ;
static const VEC3 ost_pos[43] = {
	{ 0.0f, 0.0f, 0.0f },
	{ -70.0f, 50.0f, 0.0f }, { -60.0f, 30.0f, 0.0f }, { -50.0f, 10.0f, 0.0f }, { -40.0f, -10.0f, 0.0f }, { -30.0f, -30.0f, 0.0f },
	{ -20.0f, 50.0f, 0.0f }, { -10.0f, 30.0f, 0.0f }, { 0.0f, 10.0f, 0.0f }, { 10.0f, -10.0f, 0.0f }, { 20.0f, -30.0f, 0.0f },
	{ 30.0f, 50.0f, 0.0f }, { 40.0f, 30.0f, 0.0f }, { 50.0f, 10.0f, 0.0f }, { 60.0f, -10.0f, 0.0f }, { 70.0f, -30.0f, 0.0f },
	{ -45.0f, 0.0f, 0.0f }, { -30.0f, 0.0f, 0.0f }, { -15.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 15.0f, 0.0f, 0.0f },
	{ 30.0f, 0.0f, 0.0f }, { 45.0f, 0.0f, 0.0f },
	/* this port's rain, in that game's units */
	{ -130.0f, 50.0f, 0.0f }, { -110.0f, 10.0f, 0.0f }, { -90.0f, -30.0f, 0.0f }, { 90.0f, 30.0f, 0.0f }, { 110.0f, -10.0f, 0.0f }, { 130.0f, 50.0f, 0.0f },
	{ -130.0f, 120.0f, 0.0f }, { -110.0f, 100.0f, 0.0f }, { -90.0f, 80.0f, 0.0f }, { -70.0f, 60.0f, 0.0f }, { -50.0f, 40.0f, 0.0f },
	{ -30.0f, 120.0f, 0.0f }, { -10.0f, 100.0f, 0.0f }, { 10.0f, 80.0f, 0.0f }, { 30.0f, 60.0f, 0.0f }, { 50.0f, 40.0f, 0.0f },
	{ 70.0f, 120.0f, 0.0f }, { 90.0f, 100.0f, 0.0f }, { 110.0f, 80.0f, 0.0f }, { 130.0f, 60.0f, 0.0f },
} ;

/* kind 5's models over its 8 frames, by dir, 0 none */
static const Sint8 ost_no[24] = {
	6, 6, 6, 0, 0, 7, 7, 7,
	9, 9, 9, 0, 0, 10, 10, 10,
	11, 11, 11, 0, 0, 11, 11, 11,
} ;
/* and its places in turn, in 15ths from the middle less 5, also the pan of its sound */
static const Sint8 ost_x[16] = {
	1, 5, 0, 3, 10, 6, 0, 12, 9, 8, 2, 13, 11, 4, 0, 7,
} ;
/* kind 8's models, over 192 frames */
static const Sint16 ost_key[6] = { 0, 1, 2, 3, 2, 1, } ;

/* that game's fog for stage 8 is none (its fog table has -1 at 16), the light is the usual one */
static VEC3 ost_light = { 0.0f, 1.0f, 1.0f } ;

static void ost_main( PLAYER_WORK *ew ) ;

/* the stage's flash (that game's SCR_WORK st_r_no_1, timer0): 15 frames of each 360; it starts two frames after the stage is set */
static Sint32 ost_flash ;
static Sint32 ost_clock ;
static Sint32 ost_wait ;
static int ost_short ;
/* this stage's own random numbers, never the game's: the thunder's pick of two sounds */
static Uint32 ost_seed ;

static Uint32 ost_rnd( void )
{
	ost_seed ^= ost_seed << 13 ;
	ost_seed ^= ost_seed >> 17 ;
	ost_seed ^= ost_seed << 5 ;
	return ost_seed >> 8 ;
}

/* SOUND: every sound of this stage goes through here, to the audio work (stage_audio.h). no and pan are that game's own;
   play is CpSnd_sw_vo_Req (its pan is from the work's place, divided twice, so 0 as that game plays it), then pan moves it
   with CpSnd_st_pan_Req to the 0..15 place given */
static void ost_se( int no, int pan )
{
	host_stage_se( OST_KIND, no, 0 ) ;
	host_stage_se_pan( OST_KIND, no, pan ) ;
}

/*==============================================================*/
/*			A work of the stage									*/
/*==============================================================*/
static PLAYER_WORK *ost_get( int row )
{
	const OST_EF *ef = &ost_ef[row] ;
	PLAYER_WORK *ew = work_get( 0, CHAIN_SET, LIST_END ) ;

	if( !ew ){
		if( !ost_short ++ ) host_stage_warn( "no free work for the stage's models" ) ;
		return 0 ;
	}
	ew->disp_flag = 1 ;
	ew->jmp_addr = ost_main ;
	ew->id = ef->no ;
	ew->obj = obj_stg->obj[ef->no] ;
	ew->type = ef->kind ;
	ew->sub_type = row ;
	ew->dir = ef->dir ;
	ew->timer0 = ef->timer ;
	ew->timer1 = 0 ;
	ew->routine_0 = 0 ;
	ew->obj_flag = OBJ_BRIGHT ;
	/* a row with no place takes the zero of the table, so nothing stays from the work's last use */
	ew->spd = ew->acc = ost_pos[ef->pos] ;
	ew->pos.x = ew->acc.x * 10.0f ;
	ew->pos.y = ew->acc.y * 10.0f ;
	ew->pos.z = ew->acc.z * 10.0f ;
	ew->scale.x = ew->scale.y = ew->scale.z = 1.0f ;
	if( ef->pos ) ew->obj_flag |= OBJ_POS ;
	return ew ;
}

/*==============================================================*/
/*			The stage's models set, its light (and no fog)		*/
/*==============================================================*/
void stage_osakastorm_set( void )
{
	int i ;

	ost_short = 0 ;
	ost_flash = 0 ;
	ost_clock = 0 ;
	ost_wait = 2 ;
	ost_seed = 0x2545f491u ;
	for( i = 0 ; i < OST_WORKS ; i ++ ){
		PLAYER_WORK *ew = ost_get( i ) ;

		if( ew && ost_ef[i].kind == 9 ){
			ew->obj = 0 ;
			ew->disp_flag = 0 ;
		}
	}
	light_dir_set( &ost_light ) ;
	fog_work.on = 0 ;
}

/*==============================================================*/
/*			Kind 0: still										*/
/*==============================================================*/
static void ost_00_move( PLAYER_WORK *ew )
{
}

/*==============================================================*/
/*			Kind 1: falls, and runs through its five models;	*/
/*			dir raises its band (this port's rows)				*/
/*==============================================================*/
static void ost_01_move( PLAYER_WORK *ew )
{
	if( ew->acc.y <= -40.0f + ew->dir ){
		ew->acc.x = ew->spd.x ;
		ew->acc.y = 40.0f + ew->dir ;
	}
	ew->acc.x = ew->acc.x + 0.1f ;
	ew->acc.y = ew->acc.y + -2.0f ;
	ew->obj = obj_stg->obj[( ew->id + ew->timer0 ) % 5 + 1] ;
	if( ++ ew->timer0 >= 5 ) ew->timer0 = 0 ;
}

/*==============================================================*/
/*			Kind 2: runs through its models, dimmed during the	*/
/*			flash												*/
/*==============================================================*/
static void ost_02_move( PLAYER_WORK *ew )
{
	ew->obj_flag = OBJ_BRIGHT ;
	if( ost_flash ){
		ew->obj_flag |= OBJ_FADE ;
		ew->fade.r = ew->fade.g = ew->fade.b = 0.1f ;
	}
	if( ++ ew->timer0 >= 24 ) ew->timer0 = 0 ;
	ew->obj = obj_stg->obj[ew->id + ew->timer0 / 4] ;
}

/*==============================================================*/
/*			Kind 3: dimmed during the flash						*/
/*==============================================================*/
static void ost_03_move( PLAYER_WORK *ew )
{
	ew->obj_flag = OBJ_BRIGHT ;
	if( ost_flash ){
		ew->obj_flag |= OBJ_FADE ;
		ew->fade.r = ew->fade.g = ew->fade.b = 0.1f ;
	}
}

/*==============================================================*/
/*			Kind 4: its next model during the flash				*/
/*==============================================================*/
static void ost_04_move( PLAYER_WORK *ew )
{
	ew->obj = obj_stg->obj[ew->id] ;
	if( ost_flash ) ew->obj = obj_stg->obj[ew->id + 1] ;
}

/*==============================================================*/
/*			Kind 5: a flash, struck at its next place with a	*/
/*			sound as the stage's flash starts					*/
/*==============================================================*/
static void ost_05_move( PLAYER_WORK *ew )
{
	int no ;
	int se ;

	if( ew->routine_0 == 0 ){
		ew->disp_flag = 0 ;
		if( ost_flash == 0 ) return ;
		ew->routine_0 ++ ;
		ew->timer0 = ( ew->timer0 + 1 ) & 15 ;
		ew->timer1 = 0 ;
		ew->obj_flag = OBJ_POS | OBJ_BRIGHT ;
		ew->acc.x = ( ost_x[ew->timer0] - 5 ) * 15.0f ;
		if( ew->dir == 0 ) se = ( ost_rnd() & 1 ) ? 9 : 8 ;
		else {
			if( ew->dir != 1 ) return ;
			se = ( ost_rnd() & 1 ) ? 11 : 10 ;
		}
		ost_se( se, ost_x[ew->timer0] ) ;
		return ;
	} else {	/* the frames after the first */
		if( ew->dir ){
			if( ew->timer0 & 1 ) ew->disp_flag = 0 ;
		} else {
			if( !( ew->timer0 & 1 ) ) ew->disp_flag = 0 ;
		}
		no = ost_no[ew->dir * 8 + ew->timer1] ;
		if( no == 0 ){
			ew->disp_flag = 0 ;
		} else {
			ew->obj = obj_stg->obj[no] ;
		}
		if( ++ ew->timer1 >= 8 ) ew->routine_0 = 0 ;
	}
}

/*==============================================================*/
/*			Kind 6: runs through its dir models, two frames		*/
/*			each												*/
/*==============================================================*/
static void ost_06_move( PLAYER_WORK *ew )
{
	if( ++ ew->timer0 >= ew->dir * 2 ) ew->timer0 = 0 ;
	ew->obj = obj_stg->obj[ew->id + ew->timer0 / 2] ;
}

/*==============================================================*/
/*			Kind 7: the same, blinking							*/
/*==============================================================*/
static void ost_07_move( PLAYER_WORK *ew )
{
	int n ;

	if( ++ ew->timer0 >= ew->dir * 4 ) ew->timer0 = 0 ;
	n = ew->timer0 / 2 ;
	if( n & 1 ){
		ew->disp_flag = 0 ;
	} else {
		ew->obj = obj_stg->obj[ew->id + n / 2] ;
	}
}

/*==============================================================*/
/*			Kind 8: runs through its models along its keys		*/
/*==============================================================*/
static void ost_08_move( PLAYER_WORK *ew )
{
	if( ++ ew->timer0 >= 192 ) ew->timer0 = 0 ;
	ew->obj = obj_stg->obj[ew->id + ost_key[ew->timer0 / 32 % 6]] ;
}

/*==============================================================*/
/*			Kind 9: the stage's own work: its flash each 360	*/
/*			frames, 16 long (15 seen), as that game's st08_move	*/
/*==============================================================*/
static void ost_09_move( PLAYER_WORK *ew )
{
	ew->disp_flag = 0 ;
	if( ost_wait ){
		ost_wait -- ;
		return ;
	}
	if( ++ ost_clock >= 360 ){
		ost_clock = 0 ;
		ost_flash = 16 ;
	}
	if( ost_flash ) ost_flash -- ;
}

/*==============================================================*/
/*			A model's frame, by its kind, then its place		*/
/*==============================================================*/
static void ost_main( PLAYER_WORK *ew )
{
	static void ( *kind_tbl[10] )( PLAYER_WORK *ew ) = {
		ost_00_move, ost_01_move, ost_02_move, ost_03_move, ost_04_move,
		ost_05_move, ost_06_move, ost_07_move, ost_08_move, ost_09_move,
	} ;

	if( ew->type != 9 ) ew->disp_flag = 1 ;
	kind_tbl[ew->type]( ew ) ;
	ew->obj_flag |= OBJ_BRIGHT ;
	ew->pos.x = ew->acc.x * 10.0f ;
	ew->pos.y = ew->acc.y * 10.0f ;
	ew->pos.z = ew->acc.z * 10.0f ;
}

/*==============================================================*/
/*	End of File.												*/
/*==============================================================*/
/* "stg_osakastorm.c" End of File	*/
#endif
