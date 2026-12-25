/* The animated burning-city stage of Capcom vs. SNK 2 (Japan), from the player's own disc image (ports/port/sdl/stage_mods.c):
   a port of that game's stage 9 table of 27 models and its 6 kinds of movement. The sky light pulses, the walls of fire
   run through their models, the embers drift, the buildings and the city pulse and bob; every 360 frames the stage
   flashes for 16 frames, the bobbing four times as high, with a sound. Only the models are the disc's; nothing here
   changes a fighter. Fields of the work: id its first model, type its kind, dir and timer0 its own, spd where it began
   and acc where it is, both in that game's units (a tenth of this one's, so pos is acc times 10), sub_type its row of
   the table, routine_3 its bob step, work1 its sound timer. This game's camera goes three times as far out as that game's and the picture
   is 16:9, so the buildings and fires are spread out from the middle (fir_shift; the city and the picture behind it in
   ports/port/game/stage_fill_fire.c) with one continuous sky behind them. That
   game's field of view for this stage is 45 degrees (stg_fov_tbl), not this game's 43: see the notes. */
#if defined(HOST_PORT) && defined(TARGET_DC)
#include "player.h"
#include "scr.h"
#include "stage_mods.h"
#include "stage_audio.h"

/* four turns are added so that a negative angle rounds as a positive one */
#define DEG_ANG( n )	( ( Sint32 )( ( n ) * 65536.0f / 360.0f + 0.5f + 262144.0f ) & 0xffff )
#define FIR_KIND		10	/* host_stage_kind() of this stage: its CvS2 index (9) plus one, which the sound calls take */
#define FIR_WORKS		30	/* 27 models, the clock and two fires of this port's */
#define FIR_KINDS		7
#define FIR_FLASH		16	/* the frames of the flash */
#define FIR_WAIT		360	/* the frames between flashes */

typedef struct FIR_EF {
	Uint8	no ;	/* its first model */
	Uint8	pos ;	/* its place in fir_pos, 0 none */
	Uint8	kind ;
	Uint8	dir ;
	Sint16	timer ;
	Uint8	wide ;	/* this port's: the width, in tenths of the model's own, 0 for its own */
} FIR_EF ;

/* kind 6 is this port's: the clock of the flash, which that game keeps in its frame of the stage (st09_move) */
static const FIR_EF fir_ef[FIR_WORKS] = {
	{ 0, 0, 6, 0, 0, 0 },
	{ 1, 0, 1, 0, 0, 30 }, { 37, 0, 5, 0, 0, 0 }, { 36, 0, 2, 1, 0, 0 },
	{ 30, 0, 2, 4, 0, 0 }, { 31, 0, 2, 4, 0, 0 }, { 32, 0, 2, 4, 0, 0 }, { 33, 0, 2, 4, 0, 0 }, { 34, 0, 2, 4, 0, 0 },
	{ 35, 0, 2, 4, 0, 0 },
	{ 0, 0, 0, 0, 0, 0 },
	{ 2, 1, 3, 4, 0, 0 }, { 2, 2, 3, 5, 4, 0 }, { 2, 3, 3, 5, 8, 0 }, { 2, 4, 3, 6, 12, 0 }, { 2, 5, 3, 6, 16, 0 },
	{ 2, 6, 3, 9, 28, 0 }, { 2, 7, 3, 9, 4, 0 }, { 2, 8, 3, 10, 8, 0 }, { 2, 9, 3, 10, 12, 0 }, { 2, 10, 3, 10, 16, 0 },
	{ 2, 11, 3, 10, 28, 0 }, { 2, 12, 3, 10, 0, 0 },
	{ 18, 13, 4, 6, 0, 0 }, { 18, 14, 4, 4, 3, 0 }, { 18, 15, 4, 6, 6, 0 }, { 18, 16, 4, 4, 9, 0 }, { 18, 17, 4, 6, 5, 0 },
	/* this port's: in the chasm of the street it widens to the right (stage_fill_fire.c), and further up it */
	{ 2, 18, 3, 5, 22, 0 }, { 2, 19, 3, 6, 50, 0 },
} ;
static const VEC3 fir_pos[20] = {
	{ 0.0f, 0.0f, 0.0f }, { -86.0f, 27.0f, -86.0f }, { -120.0f, 78.0f, -750.0f }, { 64.0f, -48.0f, -730.0f },
	{ -18.0f, 0.0f, -950.0f }, { 45.0f, 70.0f, -1310.0f }, { 77.0f, 176.0f, -1625.0f }, { -63.0f, 180.0f, -1660.0f },
	{ -40.0f, 272.0f, -1710.0f }, { 82.0f, 343.0f, -1870.0f }, { 228.0f, 308.0f, -2310.0f }, { -188.0f, 325.0f, -2450.0f },
	{ 216.0f, 495.0f, -3130.0f }, { 10.0f, 16.0f, -150.0f }, { -24.0f, 10.0f, -210.0f }, { -60.0f, 24.0f, -190.0f },
	{ -78.0f, 33.0f, -127.0f }, { 14.0f, 4.0f, -270.0f },
	{ 132.0f, -10.0f, -1055.0f }, { 128.0f, 43.0f, -1270.0f },
} ;
/* kinds 3 and 4's sizes, by their place: that game has 16 and reads 18, and the two it finds past the end are the
   addresses of its routines, as tiny numbers (-1.1e-31 and its like): the works of those places are not drawn */
static const VEC3 fir_scl[20] = {
	{ 1.0f, 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f }, { 2.2f, 1.4f, 1.0f }, { 2.4f, 1.4f, 1.0f },
	{ 2.6f, 1.3f, 1.0f }, { 3.2f, 1.3f, 1.0f }, { 3.2f, 1.3f, 1.0f }, { 3.2f, 1.3f, 1.0f },
	{ 2.0f, 1.3f, 1.0f }, { 2.0f, 1.2f, 1.0f }, { 4.0f, 1.6f, 1.0f }, { 3.2f, 1.8f, 1.0f },
	{ 3.2f, 2.0f, 1.0f }, { 1.0f, 1.0f, 1.0f }, { 2.2f, 2.2f, 1.0f }, { 1.6f, 2.0f, 1.0f },
	{ 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f },
	{ 1.5f, 1.3f, 1.0f }, { 1.3f, 1.1f, 1.0f },
} ;
/* the bob of kinds 2 and 5, over 16 frames */
static const Float fir_bob[4] = { -0.18f, 0.0f, -0.18f, 0.0f } ;

/* that game's light and fog for the stage (light 0; fog 7: dense and red) */
static VEC3 fir_light = { 0.0f, 1.0f, 1.0f } ;
#define FIR_FOG_LEN		127
#define FIR_FOG_DENSITY	1360000.0f

static void fir_main( PLAYER_WORK *ew ) ;

/* the flash (that game's st_r_no_1), the clock (timer0), the frames it waits, and the texture's slide of kind 1 (that game's
   scroll_u, the same for each work of the kind: the stage's drawing reads it with stage_fire_scroll_u) */
static Sint32 fir_flash ;
static Sint32 fir_clock ;
static Sint32 fir_wait ;
static Float fir_scroll_u ;
static int fir_short ;
/* which of the two thunders: a generator of this stage's own, so that the fight's random numbers (Rnd) stay as they are */
static Uint32 fir_seed ;

/* the port's drawing (stage_fill_fire.c): the slide of kind 1's texture, which the game's objects have no flag for */
extern void host_stage_fire_scroll( float u ) ;

static int fir_thunder( void )
{
	fir_seed = fir_seed * 1103515245u + 12345u ;
	return ( fir_seed >> 16 ) & 1 ;
}

/*==============================================================*/
/*			The stage's sounds, by that game's calls			*/
/*==============================================================*/
/* CpSnd_st_vo_Req( no ): the stage's sound no, from the middle */
static void fir_se( int no )
{
	host_stage_se( FIR_KIND, no, 0 ) ;
}

/* CpSnd_st_vol_Req( w, no, vol ): its volume */
static void fir_se_vol( int no, int vol )
{
	host_stage_se_vol( FIR_KIND, no, vol ) ;
}

/* that game's screen centre, in its units: the eye's x over this game's end of the camera's range, times its 192 */
static int fir_center( void )
{
	Float k = scr_work.eye[0].x / 960.0f ;

	if( k > 1.0f ) k = 1.0f ;
	if( k < -1.0f ) k = -1.0f ;
	return ( int )( k * 192.0f ) ;
}

/* the volume that grows toward the left (kinds 1 and 3 of that game: 64 to 127), and toward the right (the flash) */
static Uint8 fir_vol_left( void )
{
	Uint8 vol = ( 192 - fir_center() ) / 48 * 8 + 64 ;

	if( vol & 0x80 ) vol = 127 ;
	return vol ;
}

static Uint8 fir_vol_right( void )
{
	Uint8 vol = ( fir_center() + 192 ) / 48 * 8 + 64 ;

	if( vol & 0x80 ) vol = 127 ;
	return vol ;
}

/*==============================================================*/
/*			A value between the keys of a curve					*/
/*==============================================================*/
static Float fir_tblmove( const Float *key, Sint32 time, Sint32 now, Sint32 keys )
{
	Sint32 len = time / keys ;
	Sint32 no = now / len ;

	return key[no] + ( key[( no + 1 ) % keys] - key[no] ) / len * ( now % len ) ;
}

/*==============================================================*/
/*			This port's 16:9 layout: how far a row's work moves	*/
/*			on x, in this game's units. A building and what		*/
/*			burns on it move rigidly by the distance of their	*/
/*			one anchor (the anchors of stage_fill_fire.c)		*/
/*==============================================================*/
static Float fir_shift[FIR_WORKS] ;

/* Shared anchors for each building, its signs and its flames. */
extern float host_stage_fire_offset( int model, float depth, int flame ) ;

static Float fir_layout( int row )
{
	const FIR_EF *ef = &fir_ef[row] ;

	Float z = fir_pos[ef->pos].z * 10.0f ;
	if( row >= 4 && row <= 9 ) return host_stage_fire_offset( ef->no, z, 0 ) ;
	switch( row ){
	case 11 : return host_stage_fire_offset( 30, z, 1 ) ;
	case 12 : return host_stage_fire_offset( 33, z, 1 ) ;
	case 13 : return host_stage_fire_offset( 35, z, 1 ) ;
	case 15 : case 16 : case 17 : case 18 : case 19 :
		return host_stage_fire_offset( 37, z, 1 ) ;
	}
	if( ( ef->kind == 3 || ef->kind == 4 ) && ef->pos ){
		Float x = fir_pos[ef->pos].x * 10.0f ;
		Float d = 772.0f - z ;
		return stage_layout_x( x, 0.5f * d, 0.2f * d ) - x ;
	}
	return 0.0f ;
}

/*==============================================================*/
/*			A work of the stage									*/
/*==============================================================*/
static PLAYER_WORK *fir_get( int row )
{
	const FIR_EF *ef = &fir_ef[row] ;
	PLAYER_WORK *ew = work_get( 0, CHAIN_SET, LIST_END ) ;

	if( !ew ){
		if( !fir_short ++ ) host_stage_warn( "no free work for the stage's models" ) ;
		return 0 ;
	}
	ew->disp_flag = 1 ;
	ew->jmp_addr = fir_main ;
	ew->id = ef->no ;
	ew->obj = obj_stg->obj[ef->no] ;
	ew->type = ef->kind ;
	ew->sub_type = row ;
	ew->dir = ef->dir ;
	ew->timer0 = ef->timer ;
	ew->timer1 = 0 ;
	ew->routine_3 = 0 ;
	ew->work1 = 0 ;
	ew->routine_0 = 0 ;
	ew->obj_flag = OBJ_BRIGHT ;
	ew->spd = ew->acc = fir_pos[ef->pos] ;
	fir_shift[row] = fir_layout( row ) ;
	ew->pos.x = ew->acc.x * 10.0f + fir_shift[row] ;
	ew->pos.y = ew->acc.y * 10.0f ;
	ew->pos.z = ew->acc.z * 10.0f ;
	ew->scale.x = ew->scale.y = ew->scale.z = 1.0f ;
	if( ef->wide ){
		ew->scale.x = ef->wide * 0.1f ;
		ew->obj_flag |= OBJ_SCALE ;
	}
	ew->rot[0] = ew->rot[1] = ew->rot[2] = 0 ;
	if( ef->pos || fir_shift[row] != 0.0f ) ew->obj_flag |= OBJ_POS ;
	return ew ;
}

/*==============================================================*/
/*			The stage's models set, its fog and its light		*/
/*==============================================================*/
void stage_fire_set( void )
{
	int i ;

	fir_short = 0 ;
	fir_flash = 0 ;
	fir_clock = 0 ;
	fir_wait = 2 ;
	fir_scroll_u = 0.0f ;
	host_stage_fire_scroll( 0.0f ) ;
	fir_seed = 1 ;
	for( i = 0 ; i < FIR_WORKS ; i ++ ){
		PLAYER_WORK *ew = fir_get( i ) ;

		if( !ew ) continue ;
		/* the clock, and that game's row of the stage's own model (the stage draws that itself), have none to show */
		if( fir_ef[i].kind == 6 || ( fir_ef[i].kind == 0 && fir_ef[i].no == 0 ) ){
			ew->obj = 0 ;
			ew->disp_flag = 0 ;
		}
		/* the places past the end of that game's table of sizes: nothing of them is drawn there */
		if( ( fir_ef[i].kind == 3 || fir_ef[i].kind == 4 ) && fir_scl[fir_ef[i].pos].x == 0.0f ){
			ew->obj = 0 ;
			ew->disp_flag = 0 ;
		}
	}
	light_dir_set( &fir_light ) ;
	fog_work.on = 1 ;
	fog_work.len = FIR_FOG_LEN ;
	fog_work.density = FIR_FOG_DENSITY ;
	fog_work.r = bright_work.rate[1] * 255 ;
	fog_work.g = bright_work.rate[2] * 30 ;
	fog_work.b = bright_work.rate[3] * 0 ;
}

/*==============================================================*/
/*			Kind 0: still										*/
/*==============================================================*/
static void fir_00_move( PLAYER_WORK *ew )
{
}

/*==============================================================*/
/*			Kind 1: a light that pulses, its texture scrolling,	*/
/*			with its sound each round							*/
/*==============================================================*/
static void fir_01_move( PLAYER_WORK *ew )
{
	Float c ;

	/* that game's rate_x is -1 at first and its round after: the sound once as the stage is set, which is each round here */
	if( ew->routine_0 == 0 ){
		ew->routine_0 ++ ;
		fir_se( 8 ) ;
	}
	if( ++ ew->timer0 >= 360 ) ew->timer0 = 0 ;
	c = nlSin( DEG_ANG( ew->timer0 * 4 ) ) * 0.25f + 0.75f ;
	ew->obj_flag = OBJ_FADE | ( ew->obj_flag & ( OBJ_POS | OBJ_SCALE ) ) ;
	ew->fade.r = ew->fade.g = ew->fade.b = c ;
	if( ew->sub_type == 1 ){
		fir_scroll_u = ew->timer1 * 0.0005f ;
		host_stage_fire_scroll( fir_scroll_u ) ;
	}
	if( ++ ew->timer1 >= 1000 ) ew->timer1 = 0 ;
	if( ++ ew->work1 >= 120 ){
		ew->work1 = 0 ;
		fir_se_vol( 8, 127 ) ;
	}
}

/*==============================================================*/
/*			Kind 2: pulses at its own speed, and bobs			*/
/*==============================================================*/
static void fir_02_move( PLAYER_WORK *ew )
{
	Float c ;

	ew->timer0 += ew->dir ;
	if( ew->timer0 >= 360 ) ew->timer0 = 0 ;
	c = nlSin( DEG_ANG( ew->timer0 * 4 ) ) * 0.1f + 0.9f ;
	ew->obj_flag = OBJ_FADE | OBJ_POS ;
	ew->fade.r = ew->fade.g = ew->fade.b = c ;
	if( ++ ew->routine_3 >= 16 ) ew->routine_3 = 0 ;
	ew->acc.y = fir_tblmove( fir_bob, 16, ew->routine_3, 4 ) ;
	if( fir_flash ) ew->acc.y = ew->acc.y * 4.0f ;
}

/*==============================================================*/
/*			Kind 3: runs through its 16 models, dir frames		*/
/*			each; the one of 4 frames has a sound each round,	*/
/*			louder the lower the screen							*/
/*==============================================================*/
static void fir_03_move( PLAYER_WORK *ew )
{
	if( ew->routine_0 == 0 ){
		ew->routine_0 ++ ;
		if( ew->dir == 4 ){
			fir_se( 9 ) ;
			fir_se_vol( 9, fir_vol_left() ) ;
		}
	}
	ew->obj_flag = OBJ_POS | OBJ_SCALE ;
	ew->scale = fir_scl[fir_ef[ew->sub_type].pos] ;
	if( ++ ew->timer0 >= ew->dir * 16 ) ew->timer0 = 0 ;
	ew->obj = ew->scale.x == 0.0f ? 0 : obj_stg->obj[ew->id + ew->timer0 / ew->dir] ;
	if( ew->dir == 4 ){
		if( ++ ew->work1 >= 120 ){
			ew->work1 = 0 ;
			fir_se_vol( 9, fir_vol_left() ) ;
		}
	}
}

/*==============================================================*/
/*			Kind 4: the same over 12 models, silent				*/
/*==============================================================*/
static void fir_04_move( PLAYER_WORK *ew )
{
	ew->obj_flag = OBJ_POS | OBJ_SCALE ;
	ew->scale = fir_scl[fir_ef[ew->sub_type].pos] ;
	if( ++ ew->timer0 >= ew->dir * 12 ) ew->timer0 = 0 ;
	ew->obj = ew->scale.x == 0.0f ? 0 : obj_stg->obj[ew->id + ew->timer0 / ew->dir] ;
}

/*==============================================================*/
/*			Kind 5: bobs										*/
/*==============================================================*/
static void fir_05_move( PLAYER_WORK *ew )
{
	ew->obj_flag = OBJ_POS ;
	if( ++ ew->routine_3 >= 16 ) ew->routine_3 = 0 ;
	ew->acc.y = fir_tblmove( fir_bob, 16, ew->routine_3, 4 ) ;
	if( fir_flash ) ew->acc.y = ew->acc.y * 4.0f ;
}

/*==============================================================*/
/*			Kind 6: the stage's own work: a flash each 360		*/
/*			frames, 16 long, with a sound from where the screen	*/
/*			is; that game starts it two frames after the stage	*/
/*			is set												*/
/*==============================================================*/
static void fir_06_move( PLAYER_WORK *ew )
{
	ew->disp_flag = 0 ;
	if( fir_wait ){
		fir_wait -- ;
		return ;
	}
	if( ++ fir_clock >= FIR_WAIT ){
		fir_clock = 0 ;
		fir_flash = FIR_FLASH ;
		fir_se( fir_thunder() + 10 ) ;
		fir_se_vol( 10, fir_vol_right() ) ;	/* the number is 10 whichever was played, as that game has it */
	}
	if( fir_flash ) fir_flash -- ;
}

/*==============================================================*/
/*			A model's frame, by its kind, then its place		*/
/*			and turns in this game's units						*/
/*==============================================================*/
static void fir_main( PLAYER_WORK *ew )
{
	static void ( *kind_tbl[FIR_KINDS] )( PLAYER_WORK *ew ) = {
		fir_00_move, fir_01_move, fir_02_move, fir_03_move, fir_04_move, fir_05_move, fir_06_move,
	} ;

	if( ew->type != 6 && ew->obj ) ew->disp_flag = 1 ;
	kind_tbl[ew->type]( ew ) ;
	ew->obj_flag |= OBJ_BRIGHT ;
	ew->pos.x = ew->acc.x * 10.0f + fir_shift[ew->sub_type] ;
	ew->pos.y = ew->acc.y * 10.0f ;
	ew->pos.z = ew->acc.z * 10.0f ;
}

/*==============================================================*/
/*	End of File.												*/
/*==============================================================*/
/* "stg_fire.c" End of File	*/
#endif
