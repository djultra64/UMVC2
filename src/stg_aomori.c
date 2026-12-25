/* The animated Aomori stage of Capcom vs. SNK 2 (Japan), from the player's own disc image (ports/port/sdl/stage_mods.c):
   a port of that game's stage 0 table of 29 models and its 15 kinds of movement. Its warriors float and rock, its crowd
   and drummers step through their models, its lanterns bob, its smoke and light drift and a light blinks; two props hop
   when a knocked-down fighter lands and the top barrel can break at either end. Only the models are the disc's; nothing here changes
   a fighter. Fields of the work: id its first model, type its kind, dir and timer0 its own, spd where it began and acc
   where it is, both in that game's units (a tenth of this one's, so pos is acc times 10), scale how far it is turned,
   in degrees, master_w the work it rides on. */
#if defined(HOST_PORT) && defined(TARGET_DC)
#include "player.h"
#include "stage_mods.h"
#include "stage_audio.h"

/* four turns are added so that a negative angle rounds as a positive one */
#define DEG_ANG( n )	( ( Sint32 )( ( n ) * 65536.0f / 360.0f + 0.5f + 262144.0f ) & 0xffff )
#define AOM_WORKS		44	/* the original 29, thirteen crowd rows and the right barrel stack */
#define AOM_PIECES		3	/* what a crate leaves when it breaks */

typedef struct AOM_EF {
	Uint8	no ;	/* its first model */
	Uint8	pos ;	/* its place in aom_pos, 0 none */
	Uint8	kind ;
	Uint8	dir ;
	Sint16	timer ;
} AOM_EF ;

static const AOM_EF aom_ef[AOM_WORKS] = {
	{ 0, 0, 0, 0, 0 }, { 1, 1, 1, 0, 0 }, { 2, 2, 2, 0, 0 }, { 5, 7, 3, 0, 0 }, { 6, 8, 4, 0, 0 },
	{ 6, 9, 4, 0, 8 }, { 6, 10, 4, 0, 16 }, { 6, 11, 4, 0, 24 }, { 6, 12, 4, 0, 40 }, { 6, 13, 4, 0, 12 },
	{ 11, 14, 5, 0, 0 }, { 11, 15, 5, 0, 10 }, { 11, 16, 5, 0, 20 }, { 12, 17, 5, 0, 30 }, { 12, 18, 5, 0, 40 },
	{ 12, 19, 5, 0, 50 }, { 13, 0, 6, 0, 0 }, { 39, 20, 1, 0, 0 }, { 40, 21, 1, 0, 0 }, { 30, 22, 7, 0, 0 },
	{ 31, 23, 7, 0, 0 }, { 19, 24, 9, 0, 0 }, { 25, 25, 9, 1, 0 }, { 3, 0, 13, 0, 0 }, { 4, 0, 14, 0, 0 },
	{ 41, 3, 2, 1, 0 }, { 41, 4, 2, 1, 0 }, { 41, 5, 2, 1, 0 }, { 41, 6, 2, 1, 0 },
	{ 6, 26, 4, 0, 20 }, { 6, 27, 4, 0, 4 }, { 6, 28, 4, 0, 32 }, { 6, 29, 4, 0, 10 },
	{ 6, 30, 4, 0, 28 }, { 6, 31, 4, 0, 6 }, { 6, 32, 4, 0, 36 }, { 6, 33, 4, 0, 18 },
	{ 6, 34, 4, 0, 14 }, { 6, 35, 4, 0, 40 }, { 6, 36, 4, 0, 24 }, { 6, 37, 4, 0, 2 }, { 6, 38, 4, 0, 30 },
	{ 30, 39, 7, 0, 0 }, { 31, 40, 7, 0, 0 },
} ;
static const VEC3 aom_pos[] = {
	{ 0.0f, 0.0f, 0.0f }, { 0.0f, -45.0f, -788.0f }, { -254.0f, -120.0f, -897.0f }, { 0.0f, 0.0f, 154.0f },
	{ 0.0f, 0.0f, -546.0f }, { 0.0f, 0.0f, -1246.0f }, { 0.0f, 0.0f, -1946.0f }, { -27.27f, -57.3f, -426.1f },
	{ -45.12f, -71.37f, -462.6f }, { 99.771f, -64.6f, -544.5f }, { -128.9f, -58.38f, -583.1f },
	{ -10.237f, -59.19f, -639.9f }, { -224.1f, -54.91f, -639.7f }, { 275.08f, -67.08f, -448.2f },
	{ -2.844f, -59.0f, -290.8f }, { -75.0f, -36.0f, -433.0f }, { -195.4f, -36.75f, -713.1f },
	{ 185.4f, -36.75f, -833.1f }, { -284.4f, -36.75f, -1083.0f }, { 224.4f, -36.75f, -1333.0f },
	{ 466.95f, -15.62f, -1494.0f }, { -466.9f, -15.62f, -1494.0f }, { -74.4f, -1.64f, -31.1f },
	{ -74.92f, 12.311f, -33.49f },
	/* Move the entire left float 40 units back for the wide camera, including its turning parts. */
	{ -67.68f, -48.56f, -197.4f }, { 80.488f, -48.16f, -156.3f },
	{ 150.0f, -66.0f, -400.0f }, { 225.0f, -68.0f, -350.0f }, { 190.0f, -62.0f, -500.0f }, { 340.0f, -64.0f, -540.0f },
	{ -190.0f, -68.0f, -360.0f }, { -310.0f, -66.0f, -420.0f }, { -205.0f, -62.0f, -500.0f }, { -330.0f, -64.0f, -540.0f },
	{ 130.0f, -62.0f, -620.0f }, { 265.0f, -62.0f, -640.0f }, { 430.0f, -62.0f, -680.0f }, { 200.0f, -60.0f, -760.0f },
	{ 340.0f, -60.0f, -800.0f },
	/* Same models and impact response as the left stack, facing forward so the lettering reads correctly. */
	{ 74.4f, -1.64f, -31.1f }, { 73.88f, 12.311f, -33.49f },
} ;

/* the kinds' curves, each of keys spread evenly over its time */
static const Float aom_s001_pos[8] = { 0.0f, 1.0f, 0.0f, -1.0f, 0.0f, 0.0f, 0.0f, 0.0f } ;
static const Float aom_rx3[25] = {
	0.0f, 1.5f, 3.0f, 5.0f, 5.0f, 3.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
	-1.5f, -3.0f, -5.0f, -5.0f, -3.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
} ;
static const Float aom_y3[25] = {
	-57.3f, -57.3f, -52.3f, -50.3f, -54.3f, -57.3f, -59.3f, -62.3f, -59.3f, -57.3f, -50.3f, -44.3f, -50.3f,
	-57.3f, -52.3f, -50.3f, -54.3f, -57.3f, -59.3f, -62.3f, -59.3f, -57.3f, -50.3f, -44.3f, -50.3f,
} ;
static const Sint16 aom_no4[8] = { 0, 1, 2, 3, 4, 3, 2, 1 } ;
static const Float aom_rx5[22] = {
	0.0f, -1.5f, -3.0f, -3.0f, -4.5f, -3.0f, -1.5f, -0.5f, 0.0f, 0.0f, 0.0f,
	0.0f, 0.0f, 0.0f, 1.5f, 3.0f, 3.0f, 4.5f, 3.0f, 1.5f, 3.0f, 1.0f,
} ;
static const Float aom_y5[22] = {
	-59.0f, -58.0f, -55.0f, -49.0f, -45.0f, -51.0f, -55.0f, -58.0f, -59.0f, -63.0f, -58.0f,
	-51.0f, -55.0f, -59.0f, -58.0f, -55.0f, -49.0f, -45.0f, -51.0f, -55.0f, -58.0f, -59.0f,
} ;
static const Sint16 aom_no6[14] = { 0, 0, 0, 1, 2, 3, 4, 5, 5, 5, 4, 3, 2, 1 } ;
/* that game's table has eight and is read for fourteen frames, on into aom_y9: the six it finds there are written out */
static const Float aom_hop[14] = {
	0.0f, 0.8f, 0.8f, 0.7f, 0.0f, 0.7f, -0.0f, 0.0f, 0.0f, 0.0f, -1.0f, -2.0f, -1.0f, 0.0f,
} ;
static const Float aom_y9[16] = {
	0.0f, 0.0f, -1.0f, -2.0f, -1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -0.5f, -1.0f, -0.5f, 0.0f, 0.0f, 0.0f,
} ;
static const Float aom_rx9[16] = {
	0.0f, 0.0f, 0.0f, 0.4f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.2f, 0.0f, 0.0f, 0.0f, 0.0f,
} ;
static const Float aom_rx9b[18] = {
	0.0f, 0.0f, -1.5f, -0.7f, -1.5f, -0.7f, -1.5f, -1.0f, -1.5f,
	-0.7f, -1.5f, -1.0f, -0.8f, -0.5f, -0.3f, -0.5f, -0.3f, 0.0f,
} ;
static const Float aom_ry9b[18] = {
	0.0f, 0.0f, -2.5f, -6.0f, -8.5f, -11.0f, -13.5f, -16.0f, -19.5f,
	-22.0f, -24.5f, -27.0f, -30.0f, -32.5f, -35.5f, -38.0f, -40.0f, -40.0f,
} ;
/* a boat's parts: each one's model and its kind (64 added: the left one) */
static const Uint8 aom_part[9][2] = {
	{ 20, 10 }, { 21, 11 }, { 22, 12 }, { 23, 75 }, { 24, 76 }, { 26, 10 }, { 27, 11 }, { 28, 12 }, { 29, 75 },
} ;
static const VEC3 aom_part_pos[9] = {
	{ 0.4300003f, 53.418f, 15.099991f }, { -2.58f, 44.158f, 40.37f }, { 15.54f, -4.256f, 33.782f },
	{ 15.633f, 51.492f, -67.55f }, { 19.625f, 16.809f, -25.21f }, { -20.754997f, 119.065994f, 34.5f },
	{ -9.23f, -26.94f, 33.183f }, { -10.89f, -9.682f, 17.078f }, { -8.225f, 17.657f, -65.88f },
} ;
static const Float aom_s021_ang[32] = {
	0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.5f, 3.0f, 2.0f, 0.0f, 0.5f, 1.0f, 0.7f, 0.0f, 1.5f, 3.0f, 2.0f,
	0.0f, 0.5f, 1.0f, 0.7f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
} ;
static const Float aom_s022_ang[32] = {
	0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 3.0f, 2.5f, 0.0f, 0.5f, 1.0f, 0.7f, 0.0f, 1.0f, 3.0f, 2.5f,
	0.0f, 0.5f, 1.0f, 0.7f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
} ;

/* the fog and light of that game's first stage */
static VEC3 aom_light = { 0.0f, 1.0f, 1.0f } ;
#define AOM_FOG_LEN		3
#define AOM_FOG_DENSITY	25000.0f

static void aom_main( PLAYER_WORK *ew ) ;

/* what the fighters did this frame, read from them, never changed: a damaged one in the air that came down, and where */
static Uint8 aom_air[2] ;
static Uint8 aom_landed ;
static Float aom_land_x ;

/*==============================================================*/
/*			A value between the keys of a curve					*/
/*==============================================================*/
static Float aom_tblmove( const Float *key, Sint32 time, Sint32 now, Sint32 keys )
{
	Sint32 len = time / keys ;
	Sint32 no = now / len ;

	return key[no] + ( key[( no + 1 ) % keys] - key[no] ) / len * ( now % len ) ;
}

/*==============================================================*/
/*			The same, the keys taken from the last				*/
/*==============================================================*/
static Float aom_tblrevs( const Float *key, Sint32 time, Sint32 now, Sint32 keys )
{
	Sint32 len = time / keys ;
	Sint32 no = keys - now / len - 1 ;

	keys = ( no - 1 ) % keys ;
	if( no == 0 ) keys = 0 ;
	return key[no] + ( key[keys] - key[no] ) / len * ( now % len ) ;
}

/*==============================================================*/
/*			The model a curve of numbers gives					*/
/*==============================================================*/
static Sint16 aom_mdlmove( const Sint16 *key, Sint32 time, Sint32 now, Sint32 keys )
{
	return key[now / ( time / keys ) % keys] ;
}

/*==============================================================*/
/*			A work of the stage									*/
/*==============================================================*/
static int aom_short ;

static PLAYER_WORK *aom_get( PLAYER_WORK *master, Uint8 flag, int no, int kind, int dir, int timer, const VEC3 *pos )
{
	PLAYER_WORK *ew = work_get( master, CHAIN_SET, flag ) ;

	if( !ew ){
		if( !aom_short ++ ) host_stage_warn( "no free work for the stage's models" ) ;
		return 0 ;
	}
	ew->disp_flag = 1 ;
	ew->jmp_addr = aom_main ;
	ew->id = no ;
	ew->obj = obj_stg->obj[no] ;
	ew->type = kind ;
	ew->dir = dir ;
	ew->timer0 = timer ;
	ew->master_w = master ;
	ew->obj_flag = OBJ_BRIGHT ;
	if( pos ){
		ew->spd = ew->acc = *pos ;
		ew->pos.x = pos->x * 10.0f ;
		ew->pos.y = pos->y * 10.0f ;
		ew->pos.z = pos->z * 10.0f ;
	}
	return ew ;
}

/*==============================================================*/
/*			Part of a boat, on the one before it				*/
/*==============================================================*/
static PLAYER_WORK *aom_part_set( PLAYER_WORK *master, int no )
{
	const Uint8 *p = aom_part[no] ;
	PLAYER_WORK *nw = aom_get( master, LIST_BEHIND, p[0], p[1] & 63, p[1] & 64, 0, &aom_part_pos[no] ) ;

	if( nw ){
		nw->obj_flag |= OBJ_POS ;
		nw->base_mtx = &master->obj_mtx ;
	}
	return nw ;
}

/*==============================================================*/
/*			The stage's models set, its fog and its light		*/
/*==============================================================*/
void stage_aomori_set( void )
{
	PLAYER_WORK *ew, *w, *p ;
	int i ;

	aom_short = 0 ;
	aom_air[0] = aom_air[1] = 0 ;
	aom_landed = 0 ;
	for( i = 0 ; i < AOM_WORKS ; i ++ ){
		const AOM_EF *ef = &aom_ef[i] ;

		/* the first is the stage's own model, which the stage draws itself: this one only watches the fighters */
		if( !( ew = aom_get( 0, LIST_END, ef->no, ef->kind, ef->dir, ef->timer, &aom_pos[ef->pos] ) ) ) continue ;
		ew->sub_type = i ;
		if( i == 0 ){
			ew->obj = 0 ;
			ew->disp_flag = 0 ;
		}
		/* Apply a single offset to each assembly before animation. The two
		   barrels share the same pivot, as do each float and its children. */
		if( ef->kind == 9 || ef->kind == 7 || ef->kind == 5 || ef->kind == 3 ){
			Float x = ew->spd.x ;

			if( ef->kind == 9 ) x = stage_layout_x( x, 80.0f, 51.0f ) * host_stage_spread() ;
			else if( ef->kind == 7 ) x += ( x < 0.0f ? -0.1f : 0.1f ) * STAGE_AOMORI_BARREL_OFFSET ;
			else x = stage_layout_x( x, 200.0f, 44.0f ) ;
			ew->acc.x = ew->spd.x = x ;
			ew->pos.x = x * 10.0f ;
		}
		if( ef->pos ) ew->obj_flag |= OBJ_POS ;
		if( ef->kind != 9 ) continue ;
		if( !ef->dir ){
			w = aom_part_set( ew, 0 ) ;
			if( w ){
				p = aom_part_set( w, 1 ) ;
				if( p ) aom_part_set( p, 2 ) ;
				p = aom_part_set( w, 3 ) ;
				if( p ) aom_part_set( p, 4 ) ;
			}
		} else {
			w = aom_part_set( ew, 5 ) ;
			if( w ){
				p = aom_part_set( w, 6 ) ;
				if( p ) aom_part_set( p, 7 ) ;
				aom_part_set( w, 8 ) ;
			}
		}
	}
	light_dir_set( &aom_light ) ;
	fog_work.on = 1 ;
	fog_work.len = AOM_FOG_LEN ;
	fog_work.density = AOM_FOG_DENSITY ;
	fog_work.r = bright_work.rate[1] * 32 ;
	fog_work.g = bright_work.rate[2] * 26 ;
	fog_work.b = bright_work.rate[3] * 34 ;
}

/*==============================================================*/
/*			Kind 0: the first work sees whether a damaged		*/
/*			fighter has come down								*/
/*==============================================================*/
static void aom_00_move( PLAYER_WORK *ew )
{
	int i ;

	ew->disp_flag = 0 ;
	aom_landed = 0 ;
	for( i = 0 ; i < 2 ; i ++ ){
		PLAYER_WORK *pl_w = vs_sys_work.team_w[i][0] ;
		Uint8 now ;

		if( !pl_w ) continue ;
		now = pl_w->routine_1 == PL_DAMAGE && pl_w->pos.y > pl_w->ground_y + 1.0f ;
		if( aom_air[i] && pl_w->pos.y <= pl_w->ground_y + 1.0f ){
			aom_landed = 1 ;
			aom_land_x = pl_w->pos.x ;
		}
		aom_air[i] = now ;
	}
}

/*==============================================================*/
/*			Kind 1: a bob up and down							*/
/*==============================================================*/
static void aom_01_move( PLAYER_WORK *ew )
{
	if( ++ ew->timer0 >= 64 ) ew->timer0 = 0 ;
	ew->acc.y = aom_tblmove( aom_s001_pos, 64, ew->timer0, 8 ) + ew->spd.y ;
}

/*==============================================================*/
/*			Kind 2: a drift back, from its far end again		*/
/*==============================================================*/
static void aom_02_move( PLAYER_WORK *ew )
{
	ew->obj_flag = OBJ_POS ;
	ew->acc.z = ew->acc.z + -0.4f ;
	if( ew->acc.z <= -2600.0f ) ew->acc.z = 154.0f ;
}

/*==============================================================*/
/*			Kind 3: a rock and a bob							*/
/*==============================================================*/
static void aom_03_move( PLAYER_WORK *ew )
{
	ew->obj_flag = OBJ_POS | OBJ_ROT_X | OBJ_ROT_Y ;
	ew->scale.y = -90.0f ;
	if( ++ ew->timer0 >= 150 ) ew->timer0 = 0 ;
	ew->acc.y = aom_tblmove( aom_y3, 150, ew->timer0, 25 ) ;
	ew->scale.x = aom_tblmove( aom_rx3, 150, ew->timer0, 25 ) ;
}

/*==============================================================*/
/*			Kinds 4 and 6: its models in turn					*/
/*==============================================================*/
static void aom_04_move( PLAYER_WORK *ew )
{
	if( ++ ew->timer0 >= 96 ) ew->timer0 = 0 ;
	ew->obj = obj_stg->obj[aom_mdlmove( aom_no4, 96, ew->timer0, 8 ) + ew->id] ;
}

static void aom_06_move( PLAYER_WORK *ew )
{
	if( ++ ew->timer0 >= 56 ) ew->timer0 = 0 ;
	ew->obj = obj_stg->obj[aom_mdlmove( aom_no6, 56, ew->timer0, 14 ) + ew->id] ;
}

/*==============================================================*/
/*			Kind 5: another rock and bob						*/
/*==============================================================*/
static void aom_05_move( PLAYER_WORK *ew )
{
	ew->obj_flag = OBJ_POS | OBJ_ROT_X | OBJ_ROT_Y ;
	ew->scale.y = -90.0f ;
	if( ++ ew->timer0 >= 176 ) ew->timer0 = 0 ;
	ew->acc.y = aom_tblmove( aom_y5, 176, ew->timer0, 22 ) + ew->spd.y + 54.0f ;
	ew->scale.x = aom_tblmove( aom_rx5, 176, ew->timer0, 22 ) ;
}

/*==============================================================*/
/*			Its three pieces as the crate breaks				*/
/*==============================================================*/
static void aom_08_move( PLAYER_WORK *ew ) ;

static void aom_07_pull_sub( PLAYER_WORK *ew )
{
	int i ;

	for( i = 0 ; i < AOM_PIECES ; i ++ ){
		PLAYER_WORK *nw = aom_get( ew, LIST_BEHIND, 36 + i, 8, i, 0, &ew->acc ) ;

		if( !nw ) return ;
		nw->base_mtx = 0 ;
		nw->master_w = 0 ;
		nw->obj_flag |= OBJ_POS ;
	}
}

/*==============================================================*/
/*			Kind 7: a crate that hops when a fighter comes down	*/
/*			from a hit, and breaks if that was by its end		*/
/*==============================================================*/
static void aom_07_move( PLAYER_WORK *ew )
{
	switch( ew->routine_0 ){
	case 0:
		if( !aom_landed ) break ;
		ew->routine_0 = 3 ;
		ew->timer0 = 0 ;
		if( ew->id != 31 || aom_land_x - ew->spd.x * 10.0f >= 250.0f || ew->spd.x * 10.0f - aom_land_x >= 250.0f ) break ;
		ew->routine_0 = 4 ;
		aom_07_pull_sub( ew ) ;
		host_stage_se( STAGE_KIND_AOMORI, 8, 0 ) ;
		host_stage_se_pan( STAGE_KIND_AOMORI, 8, 2 ) ;
		break ;
	case 3:
		ew->acc.y = aom_hop[ew->timer0] + ew->spd.y ;
		if( ++ ew->timer0 >= 14 ){
			ew->routine_0 = 0 ;
			ew->timer0 = 0 ;
			ew->acc.y = ew->spd.y ;
		}
		break ;
	case 4:
		ew->obj = obj_stg->obj[ew->id + ew->timer0 / 8 + 1] ;
		ew->acc.y = nlSin( DEG_ANG( ew->timer0 * 5.625f ) ) * 4.0f + ew->spd.y ;
		if( ++ ew->timer0 < 32 ) break ;
		ew->routine_0 ++ ;
		ew->timer0 = 0 ;
		ew->disp_flag = 0 ;
		ew->obj = obj_stg->obj[ew->id] ;
		break ;
	case 5:
		ew->disp_flag = 0 ;	/* broken until the fight ends: any test on the view would let it reappear on screen */
		break ;
	}
}

/*==============================================================*/
/*			Kind 8: a piece of it, thrown out and freed			*/
/*==============================================================*/
static void aom_08_move( PLAYER_WORK *ew )
{
	Float s = nlSin( DEG_ANG( ew->timer0 * 6.5625f ) ) ;

	ew->acc.x = ew->spd.x + ew->dir * ew->timer0 * 0.3f ;
	ew->acc.y = ew->spd.y + ( ew->dir * 3.0f + 10.0f ) * s ;
	ew->acc.z = -( ew->dir * ew->timer0 * 0.4f ) + ew->spd.z ;
	if( ++ ew->timer0 < 32 ) return ;
	ew->disp_flag = 0 ;
	Push_work( ew ) ;
}

/*==============================================================*/
/*			Kind 9: a boat that bobs, rocks and drifts to and	*/
/*			fro, with its parts									*/
/*==============================================================*/
static void aom_09_move( PLAYER_WORK *ew )
{
	ew->obj_flag = OBJ_POS | OBJ_ROT_X | OBJ_ROT_Y ;
	if( ++ ew->timer0 >= 160 ) ew->timer0 = 0 ;
	ew->acc.y = aom_tblmove( aom_y9, 160, ew->timer0, 16 ) + ew->spd.y ;
	ew->scale.x = aom_tblmove( aom_rx9, 160, ew->timer0, 16 ) ;
	switch( ew->routine_1 ){
	case 0:
		ew->routine_1 ++ ;
		ew->routine_2 = 1 - ew->dir ;
		ew->timer1 = 300 ;
	case 1:
		if( -- ew->timer1 != 0 ) break ;
		ew->routine_1 = ( ew->routine_2 & 1 ) == 0 ? 2 : 5 ;
		ew->routine_2 = 1 - ew->routine_2 ;
		break ;
	case 2:
		ew->scale.x = aom_tblmove( aom_rx9b, 360, ew->timer1, 18 ) ;
		ew->scale.y = aom_tblmove( aom_ry9b, 360, ew->timer1, 18 ) ;
		if( ew->dir & 1 ){
			ew->scale.x = -ew->scale.x ;
			ew->scale.y = -ew->scale.y ;
		}
		if( ++ ew->timer1 >= 340 ){
			ew->routine_1 ++ ;
			ew->timer1 = 300 ;
		}
		break ;
	case 3:
		ew->scale.x = 0.0f ;
		if( -- ew->timer1 != 0 ) break ;
		ew->routine_1 ++ ;
	case 4:
		ew->scale.x = aom_tblrevs( aom_rx9b, 360, ew->timer1, 18 ) ;
		ew->scale.y = aom_tblrevs( aom_ry9b, 360, ew->timer1, 18 ) ;
		if( ew->dir & 1 ){
			ew->scale.x = -ew->scale.x ;
			ew->scale.y = -ew->scale.y ;
		}
		if( ++ ew->timer1 >= 340 ){
			ew->routine_1 = 1 ;
			ew->timer1 = 300 ;
		}
		break ;
	case 5:
		if( ew->dir & 1 ) ew->acc.x += 0.1f ;
		else ew->acc.x -= 0.1f ;
		if( ++ ew->timer1 >= 340 ){
			ew->routine_1 ++ ;
			ew->timer1 = 300 ;
		}
		break ;
	case 6:
		ew->scale.x = 0.0f ;
		if( -- ew->timer1 != 0 ) break ;
		ew->routine_1 ++ ;
	case 7:
		if( ew->dir & 1 ) ew->acc.x -= 0.1f ;
		else ew->acc.x += 0.1f ;
		if( ++ ew->timer1 >= 340 ){
			ew->routine_1 = 1 ;
			ew->timer1 = 300 ;
			ew->acc.x = ew->spd.x ;
		}
		break ;
	}
}

/*==============================================================*/
/*			Kind 10: in step with the model it is on			*/
/*==============================================================*/
static void aom_0a_move( PLAYER_WORK *ew )
{
	ew->timer0 = ew->master_w->timer0 ;
}

/*==============================================================*/
/*			Kinds 11 and 12: in step with it, rocking			*/
/*==============================================================*/
static void aom_0b_move( PLAYER_WORK *ew )
{
	ew->timer0 = ew->master_w->timer0 ;
	ew->obj_flag = OBJ_POS | OBJ_ROT_X ;
	ew->scale.x = aom_tblmove( aom_s021_ang, 160, ew->timer0, 32 ) ;
	if( ew->dir ) ew->scale.x = -ew->scale.x ;
}

static void aom_0c_move( PLAYER_WORK *ew )
{
	ew->timer0 = ew->master_w->timer0 ;
	ew->obj_flag = OBJ_POS | OBJ_ROT_X ;
	ew->scale.x = aom_tblmove( aom_s022_ang, 160, ew->timer0, 32 ) ;
	if( ew->dir ) ew->scale.x = -ew->scale.x ;
}

/*==============================================================*/
/*			Kind 13: a drift back, from where it began again	*/
/*==============================================================*/
static void aom_0d_move( PLAYER_WORK *ew )
{
	ew->obj_flag = OBJ_POS ;
	ew->acc.z = ew->acc.z + -0.4f ;
	if( ew->acc.z <= -3832.0f ) ew->acc.z = ew->spd.z ;
}

/*==============================================================*/
/*			Kind 14: a blink each second						*/
/*==============================================================*/
static void aom_0e_move( PLAYER_WORK *ew )
{
	ew->disp_flag = ew->dir ;
	if( ++ ew->timer0 > 60 ){
		ew->timer0 = 0 ;
		ew->dir = 1 - ew->dir ;
	}
}

/*==============================================================*/
/*			A model's frame, by its kind, then its place		*/
/*			and turns in this game's units						*/
/*==============================================================*/
static void aom_main( PLAYER_WORK *ew )
{
	static void ( *kind_tbl[15] )( PLAYER_WORK *ew ) = {
		aom_00_move, aom_01_move, aom_02_move, aom_03_move, aom_04_move, aom_05_move, aom_06_move, aom_07_move,
		aom_08_move, aom_09_move, aom_0a_move, aom_0b_move, aom_0c_move, aom_0d_move, aom_0e_move,
	} ;

	ew->disp_flag = 1 ;
	kind_tbl[ew->type]( ew ) ;
	ew->obj_flag |= OBJ_BRIGHT ;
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
/* "stg_aomori.c" End of File	*/
#endif
