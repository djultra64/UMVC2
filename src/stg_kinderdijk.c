/* The animated Kinderdijk stage of Capcom vs. SNK 2 (Japan), from the player's own disc image (ports/port/sdl/stage_mods.c):
   a port of that game's stage 3 table of 32 models and its kinds of movement, as stg_aomori.c does for the first stage. Its
   four windmills turn their sails, and a light glows on each as the sails come round; the sky turns slowly; the grass
   tufts in front step through their models. The speed of all of it rises and falls, a step each 90 frames. Only the
   models are the disc's; nothing here changes a fighter. Fields of the work: id its first model, type its kind, dir and
   timer0 its own, spd where it began and acc where it is, both in that game's units (a tenth of this one's, so pos is acc
   times 10), scale how far it is turned, in degrees, sub_type its row of the table. */
#if defined(HOST_PORT) && defined(TARGET_DC)
#include "player.h"
#include "stage_mods.h"

/* four turns are added so that a negative angle rounds as a positive one */
#define DEG_ANG( n )	( ( Sint32 )( ( n ) * 65536.0f / 360.0f + 0.5f + 262144.0f ) & 0xffff )
#define KIN_WORKS		35	/* that game's 32 models, then two more of the backdrop where only this one's camera looks,
								   and the sails of one more far windmill */
#define KIN_KINDS		8

typedef struct KIN_EF {
	Uint8	no ;	/* its first model */
	Uint8	pos ;	/* its place in kin_pos, 0 none */
	Uint8	rot ;	/* its turn in kin_rot, 0 none */
	Uint8	kind ;
	Sint8	dir ;
	Sint16	timer ;
} KIN_EF ;

/* kind 7 is this port's: the first of that game's rows, the stage's own model (drawn by the stage here), runs the stage's
   clock, which that game runs in its frame of the stage (st03_move) */
static const KIN_EF kin_ef[KIN_WORKS] = {
	{ 1, 6, 0, 0, 0, 0 }, { 9, 5, 0, 3, 0, 0 }, { 0, 0, 0, 7, 0, 0 },
	{ 5, 1, 1, 2, 0, 0 }, { 4, 1, 1, 2, 1, 0 }, { 3, 1, 1, 2, 2, 0 }, { 2, 1, 1, 2, 3, 0 }, { 56, 1, 1, 1, 0, 0 },
	{ 94, 2, 2, 2, 4, 0 }, { 95, 2, 2, 2, 5, 0 }, { 96, 2, 2, 2, 6, 0 }, { 93, 2, 2, 2, 7, 0 }, { 6, 2, 2, 1, 0, 0 },
	{ 53, 3, 3, 2, 8, 0 }, { 54, 3, 3, 2, 9, 0 }, { 55, 3, 3, 2, 10, 0 }, { 52, 3, 3, 2, 11, 0 }, { 7, 3, 3, 1, 0, 0 },
	{ 8, 4, 4, 1, 0, 0 },
	{ 69, 0, 0, 4, 6, 5 }, { 81, 0, 0, 4, 6, 5 }, { 75, 0, 0, 4, 6, 5 }, { 87, 0, 0, 4, 6, 5 }, { 63, 0, 0, 4, 6, 5 },
	{ 34, 0, 0, 4, 3, 4 }, { 37, 0, 0, 4, 4, 7 }, { 41, 0, 0, 4, 5, 2 }, { 46, 0, 0, 4, 6, 5 }, { 57, 0, 0, 4, 6, 5 },
	{ 16, 0, 0, 4, 3, 3 }, { 23, 0, 0, 4, 3, 6 }, { 10, 0, 0, 4, 6, 0 },
	/* the flat backdrop (that game's first row), again below it: where the view is raised, its lower edge is in sight */
	{ 1, 7, 0, 0, 0, 0 },
	{ 1, 8, 0, 0, 0, 0 },
	/* the farthest windmill's hub and sails again, out on the right, whose tower the stage's fill adds */
	{ 8, 9, 4, 1, 0, 0 },
} ;
static const VEC3 kin_pos[10] = {
	{ 0.0f, 0.0f, 0.0f }, { 6.0f, 98.0f, -180.0f }, { 110.0f, 62.0f, -240.0f }, { -126.0f, 44.0f, -227.0f },
	{ STAGE_KIN_FAR_X / 10.0f, 18.0f, STAGE_KIN_FAR_Z / 10.0f }, { 2500.0f, -503.0f, -2500.0f }, { 0.0f, 0.0f, -8000.0f },
	/* the backdrop is 45000 high in the model's own units (5 tenths): one and two heights lower */
	{ 0.0f, -4500.0f, -8000.0f }, { 0.0f, -9000.0f, -8000.0f },
	/* The extra tower is a translation of place 4. This table is in tenths of world units. */
	{ ( STAGE_KIN_FAR_X + STAGE_KIN_MILL_SHIFT ) / 10.0f, 18.0f, STAGE_KIN_FAR_Z / 10.0f },
} ;
/* the turns the sails start at, on x, y and z, in degrees */
static const VEC3 kin_rot[5] = {
	{ 0.0f, 0.0f, 0.0f }, { 0.0f, -136.0f, -25.0f }, { 20.0f, -136.0f, -25.0f }, { 40.0f, -136.0f, -25.0f },
	{ 60.0f, -136.0f, -25.0f },
} ;

/* the stage's turn each frame, in tenths of a degree, by the 32 steps of 90 frames */
static const Sint8 kin_step[32] = {
	2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 3, 4, 5, 6, 7, 8, 7, 6, 5, 4, 3, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
} ;

/* kind 2's light, by dir % 4: the angles of the stage's turn, in degrees from where it starts to brighten, at which it is
   lit, holds, starts to fade and is out */
static const Sint16 kin_time[4][4] = {
	{ -37, 9, 24, 80, },
	{ -127, -81, -66, -10, },
	{ -217, -171, -156, -100, },
	{ -307, -261, -246, -190, },
} ;
/* and its colour when lit, by dir / 4: r, g and b in a row of three */
static const Float kin_col[9] = {
	0.5f, 0.5f, 0.4f,
	0.6f, 0.6f, 0.5f,
	0.7f, 0.7f, 0.5f,
} ;
/* kind 5's models, there and back */
static const Sint8 kin_no5[10] = { 0, 1, 2, 3, 4, 5, 4, 3, 2, 1, } ;

/* the fog and light of that game's third stage: the fog is a short, dense yellow one, the light is the usual one */
static VEC3 kin_light = { 0.0f, 1.0f, 1.0f } ;
#define KIN_FOG_LEN		22
#define KIN_FOG_DENSITY	1327000.0f

/* The far sails (places 4 and 9) and their towers scale about the same foot.
   base_mtx is read afresh each frame, so the scale does not accumulate. */
static MATRIX kin_far_mtx[2] ;

/* The far sails are scaled in base_mtx. Supply that scale to the bounding sphere test too,
   so the blade tips enter the frame before the hub. The sails are unlit. */
static void kin_far_disp( PLAYER_WORK *ew )
{
	( void )ew ;
	nlSetScaleFactor( STAGE_KIN_FAR_SCALE ) ;
}

static void kin_main( PLAYER_WORK *ew ) ;

/* the stage's turn (that game's SCR_WORK ang_timer0, in tenths of a degree), its speed (timer1), and its clock */
static Float kin_ang ;
static Sint32 kin_speed ;
static Sint32 kin_step_no ;
static Sint32 kin_step_time ;
static Sint32 kin_wait ;
static int kin_short ;

/*==============================================================*/
/*			A work of the stage									*/
/*==============================================================*/
static PLAYER_WORK *kin_get( int row )
{
	const KIN_EF *ef = &kin_ef[row] ;
	PLAYER_WORK *ew = work_get( 0, CHAIN_SET, LIST_END ) ;

	if( !ew ){
		if( !kin_short ++ ) host_stage_warn( "no free work for the stage's models" ) ;
		return 0 ;
	}
	ew->disp_flag = 1 ;
	ew->jmp_addr = kin_main ;
	ew->id = ef->no ;
	ew->obj = obj_stg->obj[ef->no] ;
	ew->type = ef->kind ;
	ew->sub_type = row ;
	ew->dir = ef->dir ;
	ew->timer0 = ef->timer ;
	ew->timer1 = 0 ;
	ew->obj_flag = OBJ_BRIGHT ;
	/* a row with no place or turn takes the zero of the table, so nothing stays from the work's last use */
	ew->spd = ew->acc = kin_pos[ef->pos] ;
	/* places 1 to 4 are the windmills' sails, which go with their towers */
	if( ef->pos >= 1 && ef->pos <= 4 ){
		ew->spd.x = ew->acc.x = stage_layout_x( ew->acc.x * 10.0f, STAGE_KIN_SPAN, STAGE_KIN_EXTRA ) / 10.0f ;
	}
	ew->pos.x = ew->acc.x * 10.0f ;
	ew->pos.y = ew->acc.y * 10.0f ;
	ew->pos.z = ew->acc.z * 10.0f ;
	ew->scale = kin_rot[ef->rot] ;
	if( ef->pos ) ew->obj_flag |= OBJ_POS ;
	if( ef->rot ) ew->obj_flag |= OBJ_ROT_X | OBJ_ROT_Y | OBJ_ROT_Z ;
	ew->base_mtx = 0 ;
	if( ef->pos == 4 || ef->pos == 9 ){
		MATRIX *m = &kin_far_mtx[ef->pos == 9] ;
		int i, j ;

		for( i = 0 ; i < 4 ; i ++ ){
			for( j = 0 ; j < 4 ; j ++ ) m->m[i][j] = i == j ? ( i < 3 ? STAGE_KIN_FAR_SCALE : 1.0f ) : 0.0f ;
		}
		m->m[3][0] = ew->pos.x * ( 1.0f - STAGE_KIN_FAR_SCALE ) ;
		m->m[3][1] = STAGE_KIN_FAR_Y * ( 1.0f - STAGE_KIN_FAR_SCALE ) ;
		m->m[3][2] = STAGE_KIN_FAR_Z * ( 1.0f - STAGE_KIN_FAR_SCALE ) ;
		ew->base_mtx = m ;
		ew->disp_func = kin_far_disp ;
	}
	return ew ;
}

/*==============================================================*/
/*			The stage's models set, its fog and its light		*/
/*==============================================================*/
void stage_kinderdijk_set( void )
{
	int i ;

	kin_short = 0 ;
	kin_ang = 0.0f ;
	kin_speed = kin_step[0] ;
	kin_step_no = 0 ;
	kin_step_time = 0 ;
	kin_wait = 2 ;
	for( i = 0 ; i < KIN_WORKS ; i ++ ){
		PLAYER_WORK *ew = kin_get( i ) ;

		/* the stage's own model, which the stage draws itself: this one only keeps the clock */
		if( ew && kin_ef[i].kind == 7 ){
			ew->obj = 0 ;
			ew->disp_flag = 0 ;
		}
	}
	light_dir_set( &kin_light ) ;
	fog_work.on = 1 ;
	fog_work.len = KIN_FOG_LEN ;
	fog_work.density = KIN_FOG_DENSITY ;
	fog_work.r = 255 ;
	fog_work.g = 253 ;
	fog_work.b = 0 ;
}

/*==============================================================*/
/*			Kind 0: still										*/
/*==============================================================*/
static void kin_00_move( PLAYER_WORK *ew )
{
}

/*==============================================================*/
/*			Kind 1: turned on x with the stage					*/
/*==============================================================*/
static void kin_01_move( PLAYER_WORK *ew )
{
	ew->obj_flag |= OBJ_POS | OBJ_ROT_X | OBJ_ROT_Y | OBJ_ROT_Z ;
	ew->scale.x = kin_rot[kin_ef[ew->sub_type].rot].x + kin_ang * 0.1f ;
}

/*==============================================================*/
/*			Kind 2: turned on x with the stage, and lit as the	*/
/*			stage's turn passes it								*/
/*==============================================================*/
static void kin_02_move( PLAYER_WORK *ew )
{
	const Sint16 *t ;
	const Float *c ;
	Float r, g, b, turn, k ;
	Sint16 now ;

	ew->obj_flag = OBJ_POS | OBJ_ROT_X | OBJ_ROT_Y | OBJ_ROT_Z | OBJ_FADE ;
	turn = kin_ang * 0.1f ;
	ew->scale.x = kin_rot[kin_ef[ew->sub_type].rot].x + turn ;
	t = kin_time[ew->dir % 4] ;
	now = ( ( Sint16 )turn - t[0] + 360 ) % 360 ;
	c = &kin_col[ew->dir / 4 * 3] ;
	r = *c ++ ;
	g = *c ++ ;
	b = *c ;
	ew->fade.r = ew->fade.g = ew->fade.b = 1.0f ;
	if( now > 0 && now <= t[1] - t[0] ){
		k = nlSin( DEG_ANG( ( Float )now / ( t[1] - t[0] ) * 90.0f ) ) ;
		ew->fade.r = 1.0f - ( 1.0f - r ) * k ;
		ew->fade.g = 1.0f - ( 1.0f - g ) * k ;
		ew->fade.b = 1.0f - ( 1.0f - b ) * k ;
	}
	if( now > t[1] - t[0] && now <= t[2] - t[0] ){
		ew->fade.r = r ;
		ew->fade.g = g ;
		ew->fade.b = b ;
	}
	if( now > t[2] - t[0] && now <= t[3] - t[0] ){
		k = nlSin( DEG_ANG( ( Float )( now - ( t[2] - t[0] ) ) / ( t[3] - t[2] ) * 90.0f ) ) ;
		ew->fade.r = r + ( 1.0f - r ) * k ;
		ew->fade.g = g + ( 1.0f - g ) * k ;
		ew->fade.b = b + ( 1.0f - b ) * k ;
	}
}

/*==============================================================*/
/*			Kind 3: turned on y against the stage				*/
/*==============================================================*/
static void kin_03_move( PLAYER_WORK *ew )
{
	ew->obj_flag = OBJ_POS | OBJ_ROT_Y | OBJ_ROT_Z ;
	ew->scale.y = -( kin_ang * ( 1.0f / 60.0f ) ) ;
}

/*==============================================================*/
/*			Kind 4: through its dir models, the faster as		*/
/*			the stage speeds up									*/
/*==============================================================*/
static void kin_04_move( PLAYER_WORK *ew )
{
	int wait = 14 - kin_speed ;	/* the frames each model shows, fewer as the stage turns faster */

	if( ++ ew->timer0 >= wait ){
		ew->timer0 = 0 ;
		if( ++ ew->timer1 >= ew->dir ) ew->timer1 = 0 ;
		ew->obj = obj_stg->obj[ew->id + ew->timer1] ;
	}
}

/*==============================================================*/
/*			Kind 5: through its models and back, the same		*/
/*==============================================================*/
static void kin_05_move( PLAYER_WORK *ew )
{
	int wait = 14 - kin_speed ;

	if( ++ ew->timer0 >= wait ){
		ew->timer0 = 0 ;
		if( ++ ew->timer1 >= 6 ) ew->timer1 = 0 ;
		ew->obj = obj_stg->obj[ew->id + kin_no5[ew->timer1]] ;
	}
}

/*==============================================================*/
/*			Kind 7: the stage's own work: its turn, at a speed	*/
/*			that rises and falls, a step each 90 frames; that	*/
/*			game starts it two frames after the stage is set	*/
/*==============================================================*/
static void kin_07_move( PLAYER_WORK *ew )
{
	ew->disp_flag = 0 ;
	if( kin_wait ){
		kin_wait -- ;
		return ;
	}
	if( ++ kin_step_time >= 90 ){
		kin_step_time = 0 ;
		if( ++ kin_step_no >= 32 ) kin_step_no = 0 ;
	}
	kin_speed = kin_step[kin_step_no] ;
	kin_ang = kin_ang + kin_speed ;
	if( kin_ang >= 21600.0f ) kin_ang = kin_ang + -21600.0f ;
}

/*==============================================================*/
/*			A model's frame, by its kind, then its place		*/
/*			and turns in this game's units						*/
/*==============================================================*/
static void kin_main( PLAYER_WORK *ew )
{
	/* kind 6 of that game (the grass shown only while the teams are not, a card of its own) is in none of its rows */
	static void ( *kind_tbl[KIN_KINDS] )( PLAYER_WORK *ew ) = {
		kin_00_move, kin_01_move, kin_02_move, kin_03_move, kin_04_move, kin_05_move, kin_00_move, kin_07_move,
	} ;

	if( ew->type != 7 ) ew->disp_flag = 1 ;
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
/* "stg_kinderdijk.c" End of File	*/
#endif
