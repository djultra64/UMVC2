/* The animated Shanghai stage of Capcom vs. SNK 2 (Japan), from the player's own disc image (ports/port/sdl/stage_mods.c):
   a port of that game's stage 1 table of 20 models and its 6 kinds of movement. The tent turns slowly about the arena,
   the crowd round it steps through its models as it turns, the lanterns spin and two lamps slide a little with the
   screen. Its two dancers (kind 3, carried round the middle) are left out: seen by this game's camera they stood as
   giants over the people in the stands, and made as small as those, the floor hid all but the tops of their heads, their
   feet being below it. Only the models are the disc's; nothing here changes a fighter. Fields of the
   work: id its first model, type its kind, dir and timer0 its own, spd where it began and acc where it is, both in that
   game's units (a tenth of this one's, so pos is acc times 10), sub_type its row of the table. The turn of a model, in
   degrees, is in sha_yaw by row.
   That game looks from inside the ring of gates and fences (its eye at z 554, x within 312 of the middle, a field of
   view of 60 degrees); this one's eye is at z 811 and goes to x 960, outside that ring, so its turning gates would
   pass in front of the fighters. So the whole stage is built STAGE_SHANGHAI_WIDE times as large about the middle of
   the arena (stage_fill_shanghai.c widens the floor, the stage's own model, to match), which puts the ring past the
   widest view of the fighting plane. The camera is this game's, unchanged. The tent so built also closes every view
   of this game's camera: no model is added for 16:9. */
#if defined(HOST_PORT) && defined(TARGET_DC)
#include "player.h"
#include "scr.h"
#include "stage_mods.h"

/* four turns are added so that a negative angle rounds as a positive one */
#define DEG_ANG( n )	( ( Sint32 )( ( n ) * 65536.0f / 360.0f + 0.5f + 262144.0f ) & 0xffff )
#define SHA_WORKS		19	/* that game's 20 models, less its two dancers, and the stage's clock */
#define SHA_KINDS		7
#define SHA_STEP		0.1318359375f	/* the stage's turn each frame, in degrees (that game's st01_move) */
#define SHA_WIDE		STAGE_SHANGHAI_WIDE
/* the things that stand or hang on their own are smaller than the tent's places for them, so that it is not all so large:
   the lanterns and their glows here, the banners and gates in stage_fill_shanghai.c, which has the same number */
#define SHA_THING		STAGE_SHA_PROP_SCALE

typedef struct SHA_EF {
	Uint8	no ;	/* its first model */
	Uint8	pos ;	/* its place in sha_pos, 0 none */
	Uint8	kind ;
	Uint8	dir ;
} SHA_EF ;

/* kind 6 is this port's: the clock of the stage's turn, which that game keeps in its frame of the stage (st01_move) */
static const SHA_EF sha_ef[SHA_WORKS] = {
	{ 0, 0, 6, 0 },
	{ 0, 0, 0, 0 }, { 5, 0, 1, 0 },
	{ 6, 1, 2, 1 }, { 7, 1, 2, 2 }, { 8, 1, 2, 3 }, { 6, 2, 2, 1 }, { 7, 2, 2, 2 }, { 8, 2, 2, 3 },
	{ 24, 0, 4, 0 }, { 30, 0, 4, 0 }, { 36, 0, 4, 0 }, { 42, 0, 4, 0 }, { 48, 0, 4, 0 }, { 54, 0, 4, 0 },
	{ 9, 5, 5, 0 }, { 9, 6, 5, 0 }, { 10, 7, 5, 1 }, { 10, 8, 5, 1 },
} ;
static const VEC3 sha_pos[9] = {
	{ 0.0f, 0.0f, 0.0f }, { -35.2f, 54.4f, -42.0f }, { 35.2f, 54.4f, -42.0f }, { -63.0f, -2.6f, -30.0f },
	{ 63.0f, -0.8f, -32.0f }, { -31.5f, 45.9f, -26.6f }, { 31.5f, 45.9f, -26.6f }, { -26.5f, 0.46f, -0.2f },
	{ 26.5f, 0.46f, -0.2f },
} ;
/* kind 5's slide across the stage, by dir (sha_pos 3 and 4 were the dancers') */
static const Float sha_slide[2] = { 3.4f, 6.9f } ;

/* that game's light and fog for the stage (light 0; fog 1: the fog table's second) */
static VEC3 sha_light = { 0.0f, 1.0f, 1.0f } ;
#define SHA_FOG_LEN		98
#define SHA_FOG_DENSITY	( 61000.0f * SHA_WIDE )	/* the fog by the distances, which are that much longer */

static void sha_main( PLAYER_WORK *ew ) ;

/* the stage's turn (that game's SCR_WORK ang_timer0), in degrees, and the frames the clock waits (that game's first two) */
static Float sha_ang ;
static Sint32 sha_wait ;
static Float sha_yaw[SHA_WORKS] ;
static int sha_short ;

/* this stage plays no sound: kinds 0 to 5 of that game's st01 have none */

/*==============================================================*/
/*			A work of the stage									*/
/*==============================================================*/
static PLAYER_WORK *sha_get( int row )
{
	const SHA_EF *ef = &sha_ef[row] ;
	PLAYER_WORK *ew = work_get( 0, CHAIN_SET, LIST_END ) ;

	if( !ew ){
		if( !sha_short ++ ) host_stage_warn( "no free work for the stage's models" ) ;
		return 0 ;
	}
	ew->disp_flag = 1 ;
	ew->jmp_addr = sha_main ;
	ew->id = ef->no ;
	ew->obj = obj_stg->obj[ef->no] ;
	ew->type = ef->kind ;
	ew->sub_type = row ;
	ew->dir = ef->dir ;
	ew->timer0 = 0 ;
	ew->timer1 = 0 ;
	ew->obj_flag = OBJ_BRIGHT ;
	ew->spd.x = ew->acc.x = sha_pos[ef->pos].x * SHA_WIDE ;
	ew->spd.y = ew->acc.y = sha_pos[ef->pos].y * SHA_WIDE ;
	ew->spd.z = ew->acc.z = sha_pos[ef->pos].z * SHA_WIDE ;
	ew->pos.x = ew->acc.x * 10.0f ;
	ew->pos.y = ew->acc.y * 10.0f ;
	ew->pos.z = ew->acc.z * 10.0f ;
	/* lanterns (kind 2) and the two lamp glows high up (5, places 5 and 6): the same place, smaller */
	ew->scale.x = ew->scale.y = ew->scale.z =
		ef->kind == 2 || ef->pos == 5 || ef->pos == 6 ? SHA_WIDE * SHA_THING : SHA_WIDE ;
	ew->obj_flag |= OBJ_SCALE ;
	if( ef->pos ) ew->obj_flag |= OBJ_POS ;
	sha_yaw[row] = 0.0f ;
	return ew ;
}

/*==============================================================*/
/*			The stage's models set, its fog and its light		*/
/*==============================================================*/
void stage_shanghai_set( void )
{
	int i ;

	sha_short = 0 ;
	sha_ang = 0.0f ;
	sha_wait = 2 ;
	for( i = 0 ; i < SHA_WORKS ; i ++ ){
		PLAYER_WORK *ew = sha_get( i ) ;

		/* the first row's model is the stage's own, which the stage draws itself: that one only keeps the clock, and the
		   second (that game's first) is the still model of the stage: this port draws it as the stage does */
		if( ew && ( sha_ef[i].kind == 6 || i == 1 ) ){
			ew->obj = 0 ;
			ew->disp_flag = 0 ;
		}
	}
	light_dir_set( &sha_light ) ;
	fog_work.on = 1 ;
	fog_work.len = SHA_FOG_LEN ;
	fog_work.density = SHA_FOG_DENSITY ;
	fog_work.r = bright_work.rate[1] * 134 ;
	fog_work.g = bright_work.rate[2] * 216 ;
	fog_work.b = bright_work.rate[3] * 59 ;
}

/*==============================================================*/
/*			Kind 0: still										*/
/*==============================================================*/
static void sha_00_move( PLAYER_WORK *ew )
{
}

/*==============================================================*/
/*			Kind 1: turned with the stage						*/
/*==============================================================*/
static void sha_01_move( PLAYER_WORK *ew )
{
	ew->obj_flag = ( ew->obj_flag & ( OBJ_POS | OBJ_SCALE ) ) | OBJ_ROT_Y ;
	sha_yaw[ew->sub_type] = sha_ang ;
}

/*==============================================================*/
/*			Kind 2: a turn of its own, a tenth of a degree a	*/
/*			frame, its way by dir								*/
/*==============================================================*/
static void sha_02_move( PLAYER_WORK *ew )
{
	ew->obj_flag = OBJ_POS | OBJ_ROT_Y ;
	if( ++ ew->timer0 >= 3600 ) ew->timer0 = 0 ;
	sha_yaw[ew->sub_type] = ew->timer0 * ew->dir * 0.1f ;
}

/*==============================================================*/
/*			Kind 4: turned with the stage, through its models	*/
/*==============================================================*/
static void sha_04_move( PLAYER_WORK *ew )
{
	ew->obj_flag = OBJ_POS | OBJ_ROT_Y ;
	sha_yaw[ew->sub_type] = sha_ang ;
	if( ++ ew->timer0 >= 48 ) ew->timer0 = 0 ;
	ew->obj = obj_stg->obj[ew->id + ew->timer0 / 8] ;
}

/*==============================================================*/
/*			Kind 5: slid across with the screen: that game's	*/
/*			centre over its limit, here the eye's x over its	*/
/*			end (that game's +-312 is this game's +-960)		*/
/*==============================================================*/
static void sha_05_move( PLAYER_WORK *ew )
{
	Float k = scr_work.eye[0].x / 960.0f ;

	if( k > 1.0f ) k = 1.0f ;
	if( k < -1.0f ) k = -1.0f ;
	ew->obj_flag |= OBJ_POS ;
	ew->acc.x = ew->spd.x + sha_slide[ew->dir] * SHA_WIDE * k ;
}

/*==============================================================*/
/*			Kind 6: the stage's own work: its turn, a little	*/
/*			each frame; that game starts it two frames after	*/
/*			the stage is set									*/
/*==============================================================*/
static void sha_06_move( PLAYER_WORK *ew )
{
	ew->disp_flag = 0 ;
	if( sha_wait ){
		sha_wait -- ;
		return ;
	}
	sha_ang = sha_ang + SHA_STEP ;
	if( sha_ang >= 360.0f ) sha_ang = sha_ang + -360.0f ;
}

/*==============================================================*/
/*			A model's frame, by its kind, then its place		*/
/*			and turns in this game's units						*/
/*==============================================================*/
static void sha_main( PLAYER_WORK *ew )
{
	static void ( *kind_tbl[SHA_KINDS] )( PLAYER_WORK *ew ) = {
		sha_00_move, sha_01_move, sha_02_move, sha_00_move /* 3: the dancers' */, sha_04_move, sha_05_move, sha_06_move,
	} ;

	if( ew->type != 6 && ew->obj ) ew->disp_flag = 1 ;
	kind_tbl[ew->type]( ew ) ;
	ew->obj_flag |= OBJ_BRIGHT | OBJ_SCALE ;	/* the kinds set their own flags: the size stays */
	ew->pos.x = ew->acc.x * 10.0f ;
	ew->pos.y = ew->acc.y * 10.0f ;
	ew->pos.z = ew->acc.z * 10.0f ;
	ew->rot[0] = 0 ;
	ew->rot[1] = DEG_ANG( sha_yaw[ew->sub_type] ) ;
	ew->rot[2] = 0 ;
}

/*==============================================================*/
/*	End of File.												*/
/*==============================================================*/
/* "stg_shanghai.c" End of File	*/
#endif
