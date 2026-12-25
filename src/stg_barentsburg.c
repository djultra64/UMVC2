/* The animated Barentsburg stage of Capcom vs. SNK 2 (Japan), from the player's own disc image (ports/port/sdl/stage_mods.c):
   a port of that game's stage 5 table of 3 models and its 19 kinds of movement. After 1200 frames an icebreaker comes in from
   afar over 1020 frames along the water on the right. Ice floes drift clear of its path.
   Once it is in, a catwalk crosses from it to the iceberg and two rows of spectators walk out on it, the camera
   crew's cage comes down from its crane and rocks, the hull's door turns down into a gangway with its chains, and two lines
   of national flags are strung from the ship to the ice. The polar bears and the seal are one still model on the ice. The ship is not
   scaled while it comes, as it is in that game: its view hid that the growing hull crosses the ground, this one's does not.
   Only the models are the disc's; nothing here changes a fighter. The work's fields hold what the game's work does, but this game's work draws its place in a
   tenth of that game's units and keeps its turns as angles, so the state of each work that is in that game's units (pos,
   spd where it moves to, acc, rot in degrees, scale, in_screen) is in a table of its own, bar_st, by the work's sub_type,
   and is written to the work at the end of each frame. The fields it keeps: id the swing's number, type its kind, dir its own,
   timer0 and timer1 its timers, routine_0 to routine_2 its steps, master_w the work it follows, ef_w a second one, fade its
   own colour (OBJ_FADE). */
#if defined(HOST_PORT) && defined(TARGET_DC)
#include "player.h"
#include "scr.h"
#include "stage_mods.h"
#include "stage_audio.h"

/* four turns are added so that a negative angle rounds as a positive one */
#define DEG_ANG( n )	( ( Sint32 )( ( n ) * 65536.0f / 360.0f + 0.5f + 262144.0f ) & 0xffff )
#define BAR_SLOTS		160	/* the game's 3 models and what they set (85 at most) with room for the extra ones below */
#define BAR_UNIT		10.0f	/* this game's units in that game's */
#define BAR_KIND		6	/* host_stage_kind() of this stage: its index and one */
#define BAR_WAIT		1200	/* the frames before the ship comes */

typedef struct BAR_EF {
	Uint8	no ;	/* its first model */
	Uint8	pos ;	/* its place in bar_pos, 0 none */
	Uint8	kind ;
} BAR_EF ;

/* what the game's work holds in that game's units */
typedef struct BAR_ST {
	VEC3	pos ;
	VEC3	spd ;
	VEC3	acc ;
	VEC3	rot ;	/* degrees */
	VEC3	scale ;
	Sint16	model ;	/* its first model, which the ones it runs through are counted from (that game's rate_x) */
	Sint16	utimer ;
	Sint16	round ;	/* the round its sound last asked for (that game's rate_y) */
	Sint8	type0 ;
	Uint8	in_screen ;
} BAR_ST ;

/* a place and where it moves to (spd) */
typedef struct BAR_MOVE {
	VEC3	pos ;
	VEC3	to ;
} BAR_MOVE ;

/* kind 7's: whether it goes once in, its place, where it moves to, and the z of kind 1's at which it dims */
typedef struct BAR_EF7 {
	Sint8	flag ;
	VEC3	pos ;
	VEC3	to ;
	Float	z ;
} BAR_EF7 ;

/* kind 8's: its place, where it moves to, and the z of kind 1's at which it dims */
typedef struct BAR_EF8 {
	VEC3	pos ;
	VEC3	to ;
	Float	z ;
} BAR_EF8 ;

/* kind 10's: the x of its parent's at which it starts, its place and where it moves to */
typedef struct BAR_EF10 {
	VEC3	at ;
	VEC3	pos ;
	VEC3	to ;
} BAR_EF10 ;

/* kind 11's: its model, its place and where it moves to */
typedef struct BAR_EF11 {
	Sint16	no ;
	VEC3	pos ;
	VEC3	to ;
} BAR_EF11 ;

/* kind 12's: its model and where it moves to */
typedef struct BAR_EF12 {
	Sint16	no ;
	VEC3	to ;
} BAR_EF12 ;

static const BAR_EF bar_ef[3] = {
	{ 0, 0, 0 }, { 1, 1, 1 }, { 106, 0, 0 },
} ;
static const VEC3 bar_pos[2] = {
	{ 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, -701.0f },
} ;

/* turns and places: none, kind 14's three, and kind 17's place */
static const VEC3 bar_vec[5] = {
	{ 0.0f, 0.0f, 0.0f },
	{ 0.0f, 50.0f, 0.0f },
	{ 7.0f, -28.0f, -15.0f },
	{ -3.0f, -15.0f, 14.0f },
	{ -10.2667f, 50.6226f, -0.3427f },
} ;

/* colours, as red, green and blue: white, kind 12's three, and kind 13's second model's */
static const VEC3 bar_col[5] = {
	{ 1.0f, 1.0f, 1.0f },
	{ 0.45f, 0.45f, 0.42f },
	{ 0.47f, 0.47f, 0.45f },
	{ 0.4f, 0.4f, 0.3f },
	{ 0.4f, 0.6f, 1.0f },
} ;

/* kind 8's bob, over 192 frames */
static const Float bar_bob[8] = {
	0.0f, 1.0f, -1.0f, 0.5f, 0.0f, -0.5f, 0.0f, 0.0f,
} ;

/* the models run through by bar_mdlmove */
static const Sint16 bar_key4[4] = { 0, 1, 2, 3, } ;

/* kind 14's three swings, by id, and their lengths */
static const Float bar_swing0[16] = {
	0.0f, -4.0f, -7.0f, 0.0f, 4.0f, 7.0f, 4.0f, -1.0f,
	7.0f, 3.0f, -2.0f, -6.0f, 1.0f, -3.0f, 1.0f, -1.0f,
} ;
static const Float bar_swing1[16] = {
	7.0f, -3.0f, 8.0f, 11.0f, 10.0f, 8.0f, 0.0f, -1.0f,
	10.0f, 7.0f, 8.0f, 0.0f, -3.0f, 9.0f, 7.0f, 11.0f,
} ;
static const Float bar_swing2[16] = {
	-3.0f, 1.0f, -6.0f, -2.0f, -6.0f, -1.0f, 1.0f, 0.0f,
	-6.0f, -4.0f, 0.0f, 1.0f, -1.0f, -6.0f, 0.0f, -4.0f,
} ;
static const Float *const bar_swing[3] = { bar_swing0, bar_swing1, bar_swing2, } ;
static const Sint32 bar_swing_time[3] = { 320, 448, 576, } ;

/* kind 16's bob, over 16 frames, and kind 17's rock, over 168 */
static const Float bar_s215_pos[4] = {
	0.0f, 0.5f, 0.0f, -0.5f,
} ;
static const Float bar_s216_ang[7] = {
	0.0f, 1.0f, 2.0f, 1.0f, 0.0f, -1.0f, -2.0f,
} ;

/* Keep the starboard hull and fittings (3, 10, 11) when the ship docks.
   The original camera could no longer see them. The wide camera can. */
static const Sint8 bar_part[10] = { 1, 2, 3, 4, 6, 7, 8, 9, 10, 11 } ;

/* kind 3's, and kind 4's pair */
static const BAR_MOVE bar_ef3[1] = {
	{ { 44.293f, 55.77f, -189.359f }, { -46.068f, 55.77f, -178.264f } },
} ;
static const BAR_MOVE bar_ef4[2] = {
	{ { 0.0f, 0.0f, 0.0f }, { -11.787f, 55.77f, -182.359f } },
	{ { 0.0f, 0.0f, 0.0f }, { -39.707f, 55.77f, -179.379f } },
} ;

/* kind 6's: the z of kind 1's at which each dims, and the height at which the first five light again */
static const Float bar_z6[10] = {
	-700.0f, -677.0f, -640.0f, -581.0f, -528.0f, -480.0f, -425.0f, -360.0f,
	-310.0f, -250.0f,
} ;
static const Float bar_y6[5] = {
	-564.0f, -500.0f, -380.0f, -260.0f, -145.0f,
} ;

/* The floes (kinds 7 and 8). That game's ship broke through a field of them on its own narrow water; here the hull,
   seen whole, would swallow them or run through them. They are placed clear of its way instead: most along the ice's
   edge (stage_fill_barentsburg.c), where their broken outlines are its shore, the bow wave nudging them in; a few, and
   the third big one, in the open water right of the ship, drifting off. None goes once the ship is in (kind 7's flag),
   and neither they nor kind 6's pieces of the ice path are drawn dimmed: on the white ice that shows as grey slabs. */
static const BAR_EF7 bar_ef7[24] = {
	{ 0, { 22.262f, 0.0f, -171.579f }, { 19.262f, 0.0f, -171.579f }, -210.0f },
	{ 0, { 152.548f, 0.0f, -177.704f }, { 160.548f, -10.0f, -176.704f }, -210.0f },
	{ 0, { -0.342f, 0.0f, -144.539f }, { -3.342f, 0.0f, -144.539f }, -170.0f },
	{ 0, { 26.296f, 0.0f, -148.184f }, { 23.296f, 0.0f, -147.884f }, -170.0f },
	{ 0, { 26.34f, 0.0f, -125.482f }, { 23.34f, 0.0f, -125.182f }, -170.0f },
	{ 0, { 42.935f, 0.0f, -150.304f }, { 39.935f, 0.0f, -149.104f }, -170.0f },
	{ 0, { 169.564f, 0.0f, -124.774f }, { 177.564f, -6.0f, -123.774f }, -170.0f },
	{ 0, { 30.004f, 0.0f, -94.628f }, { 27.004f, 0.0f, -94.628f }, -130.0f },
	{ 0, { 54.386f, 0.0f, -99.252f }, { 51.386f, 0.0f, -98.952f }, -130.0f },
	{ 0, { 60.673f, 0.0f, -81.139f }, { 57.673f, 0.0f, -80.539f }, -110.0f },
	{ 0, { 157.803f, 0.0f, -105.15f }, { 165.803f, 0.0f, -104.15f }, -130.0f },
	{ 0, { 160.413f, 0.0f, -85.519f }, { 168.413f, -5.0f, -84.519f }, -130.0f },
	{ 0, { 28.619f, 0.0f, -67.004f }, { 25.619f, 0.0f, -66.704f }, -95.0f },
	{ 0, { 33.444f, 0.0f, -48.922f }, { 30.444f, 0.0f, -48.322f }, -95.0f },
	{ 0, { 48.004f, 0.0f, -38.853f }, { 45.004f, 0.0f, -38.253f }, -95.0f },
	{ 0, { 62.999f, 0.0f, -49.179f }, { 59.999f, 0.0f, -48.279f }, -95.0f },
	{ 0, { 69.064f, 0.0f, -26.018f }, { 66.064f, 0.0f, -24.817f }, -95.0f },
	{ 0, { 152.554f, 0.0f, -38.296f }, { 160.554f, 0.0f, -37.296f }, -95.0f },
	{ 0, { 145.485f, 0.0f, -67.571f }, { 153.485f, -7.0f, -66.571f }, -50.0f },
	{ 0, { -5.224f, 0.0f, 19.609f }, { -8.224f, 0.0f, 20.209f }, 50.0f },
	{ 0, { 12.336f, 0.0f, 49.844f }, { 9.336f, 0.0f, 50.744f }, 50.0f },
	{ 0, { 59.77f, 0.0f, 20.68f }, { 56.77f, 0.0f, 21.58f }, -50.0f },
	{ 0, { 39.47f, 0.0f, -10.634f }, { 36.47f, 0.0f, -9.734f }, -50.0f },
	{ 0, { 63.157f, 0.0f, -9.642f }, { 60.157f, 0.0f, -7.842f }, -50.0f },
} ;

static const BAR_EF8 bar_ef8[3] = {
	/* Keep the two long, square ends behind the broken shoreline even from the high right camera. */
	{ { -18.775f, -0.2f, -539.222f }, { -21.775f, -0.2f, -539.222f }, 1.0f },
	{ { 14.364f, 0.0f, -303.659f }, { 11.364f, 0.0f, -303.659f }, 1.0f },
	{ { 200.4f, 0.0f, -128.794f }, { 210.4f, 0.0f, -128.794f }, 1.0f },
} ;

/* kind 9's two, its two more, and the two kind 10's on each of those */
static const BAR_MOVE bar_ef9a[2] = {
	{ { 59.3f, 54.689f, -45.76f }, { 29.229f, 7.825f, -39.526f } },
	{ { 60.58f, 56.324f, -45.98f }, { 30.506f, 9.457f, -39.746f } },
} ;
static const BAR_MOVE bar_ef9b[2] = {
	{ { 50.176f, 47.119f, -167.42f }, { 17.087f, 2.988f, -162.595f } },
	{ { 51.47f, 48.76f, -167.604f }, { 18.368f, 4.637f, -162.779f } },
} ;
static const BAR_EF10 bar_ef10[4] = {
	{ { 42.534f, 36.926f, -166.306f }, { 55.272f, 53.915f, -168.163f }, { 29.825f, 19.976f, -164.452f } },
	{ { 29.825f, 19.976f, -164.452f }, { 56.568f, 55.556f, -168.347f }, { 42.534f, 36.926f, -166.306f } },
	{ { 43.826f, 38.571f, -166.49f }, { 56.568f, 55.556f, -168.347f }, { 31.11f, 21.622f, -164.636f } },
	{ { 31.11f, 21.622f, -164.636f }, { 56.568f, 55.556f, -168.347f }, { 43.826f, 38.571f, -166.49f } },
} ;

/* kind 11's three, and the second ones on the first two */
static const BAR_EF11 bar_ef11[5] = {
	{ 62, { 68.051f, 21.152f, -175.074f }, { -83.713f, 29.78f, 14.417f } },
	{ 77, { 93.006f, 23.204f, -94.368f }, { -34.599f, 58.515f, -159.58f } },
	{ 92, { 85.155f, 84.931f, -68.739f }, { -51.449f, 48.913f, -111.47f } },
	{ 98, { 68.051f, 21.152f, -175.074f }, { 20.725f, 23.948f, -115.958f } },
	{ 101, { 93.006f, 23.204f, 94.368f }, { 27.11f, 41.411f, -127.893f } },
} ;

/* kind 12's, by kind 11's: four, four and one */
static const BAR_EF12 bar_ef12[9] = {
	{ 65, { -70.671f, 27.889f, -1.867f } },
	{ 68, { -42.215f, 24.921f, -37.397f } },
	{ 71, { -13.759f, 22.6531f, -72.927f } },
	{ 74, { 28.924f, 20.876f, -126.221f } },
	{ 80, { -25.648f, 55.421f, -154.995f } },
	{ 83, { 22.204f, 39.979f, -130.54f } },
	{ 86, { 34.167f, 36.669f, -124.426f } },
	{ 89, { 70.056f, 28.438f, -106.085f } },
	{ 95, { 9.91f, 62.54f, -92.278f } },
} ;
static const VEC3 bar_pos12[3] = {
	{ 64.48f, 20.208f, -170.61f },
	{ 87.999f, 24.097f, -96.892f },
	{ 121.041f, 93.443f, -57.513f },
} ;
static const VEC3 bar_to12[3] = {
	{ 28.924f, 20.876f, -126.221f },
	{ 34.167f, 36.669f, -124.426f },
	{ 67.449f, 78.713f, -70.559f },
} ;
static const Uint8 bar_n12[3] = { 4, 4, 1, } ;

/* kind 16's two */
static const BAR_MOVE bar_ef16[2] = {
	{ { 84.08f, 56.5f, -204.66f }, { -1.8f, 56.5f, -190.44f } },
	{ { 84.08f, 56.5f, -266.28f }, { -8.6f, 56.5f, -251.0f } },
} ;

static BAR_ST bar_st[BAR_SLOTS] ;
static int bar_n ;			/* the slots taken */
static int bar_short ;		/* a work was wanted and there was none */
static int bar_gone ;		/* the work that is running gave itself back */
static Sint16 bar_wait ;	/* that game's stage frame: the frames to go before the ship, below 0 once it comes */
static Uint8 bar_clock ;	/* the stage frame's step */

#define ST( w )		( &bar_st[( w )->sub_type] )

static void bar_main( PLAYER_WORK *ew ) ;

/*==============================================================*/
/*			A value between the keys of a curve					*/
/*==============================================================*/
static Float bar_tblmove( const Float *key, Sint32 time, Sint32 now, Sint32 keys )
{
	Sint32 len = time / keys ;
	Sint32 no = now / len ;

	return key[no] + ( key[( no + 1 ) % keys] - key[no] ) / len * ( now % len ) ;
}

/*==============================================================*/
/*			The model a curve of numbers gives					*/
/*==============================================================*/
static Sint16 bar_mdlmove( const Sint16 *key, Sint32 time, Sint32 now, Sint32 keys )
{
	return key[now / ( time / keys ) % keys] ;
}

/*==============================================================*/
/*			A work of the stage, or none						*/
/*==============================================================*/
static PLAYER_WORK *bar_get( PLAYER_WORK *master, Uint8 flag, int no, int kind, Sint32 draw )
{
	PLAYER_WORK *ew ;

	if( bar_n >= BAR_SLOTS || !( ew = work_get( master, CHAIN_SET, flag ) ) ){
		if( !bar_short ++ ) host_stage_warn( "no free work for the stage's models" ) ;
		return 0 ;
	}
	memset( &bar_st[bar_n], 0, sizeof( BAR_ST ) ) ;
	ew->sub_type = bar_n ++ ;
	ew->jmp_addr = bar_main ;
	ew->id = no ;
	ew->obj = obj_stg->obj[no] ;
	ew->type = kind ;
	ew->obj_flag = draw | OBJ_BRIGHT ;
	ew->fade.trnsl = 1.0f ;
	ew->fade.r = ew->fade.g = ew->fade.b = 1.0f ;
	ST( ew )->model = no ;
	return ew ;
}

/*==============================================================*/
/*			A work's model by its number						*/
/*==============================================================*/
static void bar_model( PLAYER_WORK *ew, int no )
{
	ew->obj = obj_stg->obj[no] ;
}

/*==============================================================*/
/*			The same, and the one it runs through from			*/
/*==============================================================*/
static void bar_rebase( PLAYER_WORK *ew, int no )
{
	ST( ew )->model = no ;
	bar_model( ew, no ) ;
}

/*==============================================================*/
/*			A work's colour										*/
/*==============================================================*/
static void bar_color( PLAYER_WORK *ew, const VEC3 *c )
{
	ew->fade.r = c->x ;
	ew->fade.g = c->y ;
	ew->fade.b = c->z ;
}

/*==============================================================*/
/*			A model's colour up to white in time frames, once	*/
/*			now is no longer past at; 1 when it is done			*/
/*==============================================================*/
static Sint8 bar_color_add( PLAYER_WORK *ew, Sint16 time, Float at, Float now )
{
	BAR_ST *s = ST( ew ) ;
	Sint8 done = 0 ;

	switch( ew->routine_1 ){
	case 0 :
		if( now > at ) break ;
		ew->routine_1 ++ ;
		ew->timer1 = time ;
		s->acc.x = ( 1.0f - ew->fade.g ) / ew->timer1 ;	/* g's for r too */
		s->acc.y = ( 1.0f - ew->fade.g ) / ew->timer1 ;
		s->acc.z = ( 1.0f - ew->fade.b ) / ew->timer1 ;
		break ;
	case 1 :
		ew->timer1 -- ;
		if( ew->timer1 < 0 ) ew->routine_1 ++ ;
		else {
			ew->fade.r = ew->fade.r + s->acc.x ;
			ew->fade.g = ew->fade.g + s->acc.y ;
			ew->fade.b = ew->fade.b + s->acc.z ;
		}
		break ;
	case 2 :
		done = 1 ;
		break ;
	}
	return done ;
}

/*==============================================================*/
/*			A model's colour down from white to the one in its	*/
/*			acc, the same										*/
/*==============================================================*/
static Sint8 bar_color_sub( PLAYER_WORK *ew, Sint16 time, Float at, Float now )
{
	BAR_ST *s = ST( ew ) ;
	Sint8 done = 0 ;

	switch( ew->routine_1 ){
	case 0 :
		if( now > at ) break ;
		ew->routine_1 ++ ;
		ew->timer1 = time ;
		s->acc.x = ( 1.0f - s->acc.x ) / ew->timer1 ;
		s->acc.y = ( 1.0f - s->acc.y ) / ew->timer1 ;
		s->acc.z = ( 1.0f - s->acc.z ) / ew->timer1 ;
		break ;
	case 1 :
		ew->timer1 -- ;
		if( ew->timer1 < 0 ) ew->routine_1 ++ ;
		else {
			ew->fade.r = ew->fade.r - s->acc.x ;
			ew->fade.g = ew->fade.g - s->acc.y ;
			ew->fade.b = ew->fade.b - s->acc.z ;
		}
		break ;
	case 2 :
		done = 1 ;
		break ;
	}
	return done ;
}

/*==============================================================*/
/*			A work given back, which then runs no more			*/
/*==============================================================*/
static void bar_free( PLAYER_WORK *ew )
{
	ew->disp_flag = 0 ;
	Push_work( ew ) ;
	bar_gone = 1 ;
}

/*==============================================================*/
/*			Kind 1's parts (kinds 2 and 5)						*/
/*==============================================================*/
static void bar_pull_parts( PLAYER_WORK *ew )
{
	PLAYER_WORK *nw ;
	int i ;

	for( i = 0 ; i < 10 ; i ++ ){
		Sint32 draw = OBJ_POS | OBJ_SCALE ;

		if( i == 1 ) draw |= OBJ_ROT_X | OBJ_ROT_Y | OBJ_ROT_Z ;
		if( !( nw = bar_get( ew, LIST_BEHIND, bar_part[i], i == 1 ? 5 : 2, draw ) ) ) return ;
		nw->master_w = ew ;
		ST( nw )->pos = ST( ew )->pos ;
	}
}

/*==============================================================*/
/*			Kind 4's pair, on kind 3's							*/
/*==============================================================*/
static void bar_pull_pair( PLAYER_WORK *ew )
{
	PLAYER_WORK *nw ;
	int i ;

	for( i = 0 ; i < 2 ; i ++ ){
		if( !( nw = bar_get( ew, LIST_BEHIND, 13 + i, 4, OBJ_POS | OBJ_FADE ) ) ) return ;
		ST( nw )->pos = bar_ef4[i].pos ;
		ST( nw )->spd = bar_ef4[i].to ;
		nw->master_w = ew ;
		bar_color( nw, &bar_col[0] ) ;
	}
}

/*==============================================================*/
/*			Kind 3's, with its kind 4's							*/
/*==============================================================*/
static void bar_pull_crane( PLAYER_WORK *ew )
{
	PLAYER_WORK *nw ;

	if( !( nw = bar_get( ew, LIST_BEHIND, 12, 3, OBJ_POS ) ) ) return ;
	ST( nw )->pos = bar_ef3[0].pos ;
	ST( nw )->spd = bar_ef3[0].to ;
	nw->master_w = ew ;
	bar_pull_pair( nw ) ;
}

/*==============================================================*/
/*			Kind 6's ten, kind 7's 24, kind 8's three, and		*/
/*			kind 13's two										*/
/*==============================================================*/
static void bar_pull_ice( PLAYER_WORK *ew )
{
	PLAYER_WORK *nw ;
	int i ;

	for( i = 0 ; i < 10 ; i ++ ){
		if( !( nw = bar_get( ew, LIST_BEHIND, i + 15, 6, OBJ_POS ) ) ) return ;
		ST( nw )->pos = bar_vec[0] ;
		ST( nw )->spd.z = bar_z6[i] ;
		if( nw->id >= 20 ) ST( nw )->type0 = 0 ;
		else {
			ST( nw )->spd.y = bar_y6[i] ;
			ST( nw )->type0 = 1 ;
		}
		nw->master_w = ew ;
		bar_color( nw, &bar_col[0] ) ;
	}
	for( i = 0 ; i < 24 ; i ++ ){
		if( !( nw = bar_get( ew, LIST_BEHIND, i + 25, 7, OBJ_POS ) ) ) return ;
		ST( nw )->type0 = bar_ef7[i].flag ;
		ST( nw )->pos = bar_ef7[i].pos ;
		ST( nw )->spd = bar_ef7[i].to ;
		ST( nw )->scale.z = bar_ef7[i].z ;
		nw->master_w = ew ;
		bar_color( nw, &bar_col[0] ) ;
	}
	for( i = 0 ; i < 3 ; i ++ ){
		if( !( nw = bar_get( ew, LIST_BEHIND, i + 49, 8, OBJ_POS ) ) ) return ;
		ST( nw )->pos = bar_ef8[i].pos ;
		ST( nw )->spd = bar_ef8[i].to ;
		ST( nw )->scale.z = bar_ef8[i].z ;
		nw->master_w = ew ;
		bar_color( nw, &bar_col[0] ) ;
	}
	for( i = 0 ; i < 2 ; i ++ ){
		if( !( nw = bar_get( ew, LIST_BEHIND, i + 104, 13, i ? OBJ_POS | OBJ_FADE : OBJ_POS ) ) ) return ;
		ST( nw )->type0 = i ;
		ST( nw )->pos = bar_vec[0] ;
		nw->master_w = ew ;
		if( i ) bar_color( nw, &bar_col[4] ) ;
	}
}

/*==============================================================*/
/*			Kind 9's four chains, and the two kind 10's on each	*/
/*			of the last two										*/
/*==============================================================*/
static void bar_pull_gangway( PLAYER_WORK *mw )
{
	PLAYER_WORK *w, *nw ;
	BAR_ST *s ;
	const BAR_EF10 *d = bar_ef10 ;
	int i, j ;

	for( i = 0 ; i < 2 ; i ++ ){
		if( !( nw = bar_get( mw, LIST_BEHIND, 52 + i, 9, OBJ_POS ) ) ) return ;
		s = ST( nw ) ;
		s->pos = bar_ef9a[i].pos ;
		s->spd = bar_ef9a[i].to ;
		nw->master_w = mw ;
		s->spd.x = ( s->spd.x - s->pos.x ) / 360.0f ;
		s->spd.y = ( s->spd.y - s->pos.y ) / 360.0f ;
		s->spd.z = ( s->spd.z - s->pos.z ) / 360.0f ;
	}
	for( i = 0 ; i < 2 ; i ++ ){
		if( !( w = bar_get( mw, LIST_BEHIND, 56 + i, 9, OBJ_POS ) ) ) return ;
		s = ST( w ) ;
		s->pos = bar_ef9b[i].pos ;
		s->spd = bar_ef9b[i].to ;
		w->master_w = mw ;
		s->spd.x = ( s->spd.x - s->pos.x ) / 359.0f ;
		s->spd.y = ( s->spd.y - s->pos.y ) / 359.0f ;
		s->spd.z = ( s->spd.z - s->pos.z ) / 359.0f ;
		for( j = 0 ; j < 2 ; j ++ ){
			if( !( nw = bar_get( w, LIST_BEHIND, i + j * 2 + 58, 10, OBJ_POS ) ) ) return ;
			s = ST( nw ) ;
			s->acc = d->at ;
			s->pos = d->pos ;
			s->spd = d->to ;
			nw->master_w = w ;
			d ++ ;
		}
	}
}

/*==============================================================*/
/*			Keep the original indices for the two national		*/
/*			flag lines. Skip the low red line (0) before		*/
/*			creating either length, its swing or its flags.		*/
/*==============================================================*/
static void bar_pull_sheets( void )
{
	PLAYER_WORK *w, *w2 = 0, *sw, *nw ;
	BAR_ST *s ;
	int i, j ;

	for( i = 1 ; i < 3 ; i ++ ){
		if( !( w = bar_get( 0, LIST_END, bar_ef11[i].no, 11, OBJ_POS ) ) ) return ;
		s = ST( w ) ;
		s->type0 = i ;
		s->pos = bar_ef11[i].pos ;
		s->spd = bar_ef11[i].to ;
		w->dir = 0 ;
		if( i != 2 ){
			if( !( w2 = bar_get( w, LIST_BEHIND, bar_ef11[i + 3].no, 11, OBJ_POS ) ) ) return ;
			s = ST( w2 ) ;
			s->type0 = i ;
			s->pos = bar_ef11[i + 3].pos ;
			s->spd = bar_ef11[i + 3].to ;
			w2->dir = 1 ;
			w2->master_w = w ;
		}
		if( !( sw = bar_get( w, LIST_BEHIND, 0, 14, 0 ) ) ) return ;
		sw->obj = 0 ;
		sw->id = i ;
		ST( sw )->rot = bar_vec[i + 1] ;
		sw->master_w = w ;
		if( i != 2 ) sw->ef_w = w2 ;
		for( j = 0 ; j < bar_n12[i] ; j ++ ){
			if( !( nw = bar_get( sw, LIST_BEHIND, bar_ef12[i * 4 + j].no, 12, OBJ_POS | OBJ_ROT_X | OBJ_ROT_Y | OBJ_ROT_Z | OBJ_FADE ) ) ) return ;
			s = ST( nw ) ;
			s->spd = bar_ef12[i * 4 + j].to ;
			s->type0 = j ;
			nw->id = i ;
			s->pos = bar_pos12[i] ;
			s->acc = bar_to12[i] ;
			s->rot = bar_vec[i + 1] ;
			bar_color( nw, &bar_col[i + 1] ) ;
			nw->master_w = sw ;
		}
	}
}

/*==============================================================*/
/*			Kind 16's two, each after its wait					*/
/*==============================================================*/
static void bar_pull_banners( PLAYER_WORK *ew )
{
	PLAYER_WORK *nw ;
	int i ;

	for( i = 0 ; i < 2 ; i ++ ){
		if( !( nw = bar_get( 0, LIST_END, i + 107, 16, OBJ_POS ) ) ) return ;
		ST( nw )->type0 = i ;
		ST( nw )->pos = bar_ef16[i].pos ;
		ST( nw )->spd = bar_ef16[i].to ;
		nw->master_w = ew ;
		nw->timer0 = i * 40 + 300 ;
		nw->routine_2 = i * 40 + 60 ;
	}
}

/*==============================================================*/
/*			Kind 17's cage, 30 over its place, and its two		*/
/*			kind 18's, the camera crew							*/
/*==============================================================*/
static void bar_pull_bear( void )
{
	PLAYER_WORK *w, *nw ;
	BAR_ST *s ;
	int i ;

	if( !( w = bar_get( 0, LIST_END, 109, 17, OBJ_POS | OBJ_ROT_X ) ) ) return ;
	s = ST( w ) ;
	s->pos = bar_vec[4] ;
	s->spd = s->pos ;
	s->pos.y += 30.0f ;
	s->rot.x = 1.0f ;
	for( i = 0 ; i < 2 ; i ++ ){
		if( !( nw = bar_get( 0, LIST_END, i * 4 + 110, 18, OBJ_POS | OBJ_ROT_X ) ) ) return ;
		ST( nw )->type0 = i ;
		ST( nw )->pos = bar_vec[0] ;
		nw->master_w = w ;
		nw->base_mtx = &w->obj_mtx ;
		nw->timer0 = i * 40 + 300 ;
		nw->dir = i ;
	}
}

/*==============================================================*/
/*			The stage's models set, its fog and its light		*/
/*==============================================================*/
void stage_barentsburg_set( void )
{
	static VEC3 light = { 0.0f, 1.0f, 1.0f } ;
	PLAYER_WORK *ew ;
	int i ;

	bar_n = 0 ;
	bar_short = 0 ;
	bar_wait = 0 ;
	bar_clock = 0 ;
	for( i = 0 ; i < 3 ; i ++ ){
		const BAR_EF *ef = &bar_ef[i] ;

		/* every model takes its place, the still one of the bears and the seal too: that is where the dock's move to the
		   back reaches them, with the ice they sit on */
		if( !( ew = bar_get( 0, LIST_END, ef->no, ef->kind, OBJ_POS ) ) ) continue ;
		ST( ew )->pos = bar_pos[ef->pos] ;
		ST( ew )->spd = bar_pos[ef->pos] ;
		/* the first is the stage's own model, which the stage draws itself: this one only keeps the stage's frame */
		if( i == 0 ) ew->obj = 0 ;
		if( ef->kind != 1 ) continue ;
		bar_pull_parts( ew ) ;
		bar_pull_crane( ew ) ;
		bar_pull_ice( ew ) ;
	}
	/* that game's frame of the stage, which is no model */
	if( ( ew = bar_get( 0, LIST_END, 0, 19, 0 ) ) ) ew->obj = 0 ;
	light_dir_set( &light ) ;
	fog_work.on = 1 ;
	fog_work.len = 75 ;
	fog_work.density = 70000.0f ;
	fog_work.r = bright_work.rate[1] * 112 ;
	fog_work.g = bright_work.rate[2] * 168 ;
	fog_work.b = bright_work.rate[3] * 255 ;
}

/*==============================================================*/
/*			Kind 0: still										*/
/*==============================================================*/
static void bar_00_move( PLAYER_WORK *ew )
{
	ST( ew )->in_screen = 1 ;
}

/*==============================================================*/
/*			Kind 1: move the ship at full size over 1020 frames.	*/
/*			Its parts are drawn by the attached works.			*/
/*==============================================================*/
static void bar_ship_se( PLAYER_WORK *ew )
{
	BAR_ST *s = ST( ew ) ;

	if( s->round != vs_sys_work.round_cnt ){
		s->round = vs_sys_work.round_cnt ;
		host_stage_se( BAR_KIND, 8, 0 ) ;
		host_stage_se_pan( BAR_KIND, 8, 8 ) ;
	}
}

static void bar_01_move( PLAYER_WORK *ew )
{
	BAR_ST *s = ST( ew ) ;

	switch( ew->routine_0 ){
	case 0 :
		ew->routine_0 ++ ;
		s->scale.x = s->scale.y = s->scale.z = 1.0f ;
		s->spd.z = -s->pos.z / 1020.0f ;
		ew->timer1 = 1020 ;
		ew->timer0 = 127 ;
		s->utimer = 0 ;
		s->round = -1 ;
		break ;
	case 1 :
		if( bar_wait < 0 ){
			ew->routine_0 ++ ;
			bar_ship_se( ew ) ;
		}
		break ;
	case 2 :
		bar_ship_se( ew ) ;
		ew->timer1 -- ;
		s->pos.z = s->pos.z + s->spd.z ;
		if( ew->timer1 <= 654 ){
			ew->routine_0 ++ ;
			host_stage_se( BAR_KIND, 12, 0 ) ;
		}
		if( -- ew->timer0 < 0 ){
			ew->timer0 = 145 ;
			s->utimer ++ ;
			host_stage_se_pan( BAR_KIND, 8, s->utimer + 8 ) ;
		}
		break ;
	case 3 :
		bar_ship_se( ew ) ;
		ew->timer1 -- ;
		if( ew->timer1 <= 0 ){
			ew->routine_0 ++ ;
			s->pos.z = 0.0f ;
		} else {
			s->pos.z = s->pos.z + s->spd.z ;
		}
		if( -- ew->timer0 < 0 ){
			ew->timer0 = 145 ;
			s->utimer ++ ;
			host_stage_se_pan( BAR_KIND, 8, s->utimer + 8 ) ;
		}
		break ;
	case 4 :
		break ;
	}
	/* its engine louder as it nears */
	if( ( ew->timer1 & 7 ) == 0 ){
		Float vol ;

		if( s->pos.z > -1024.0f ){
			vol = -s->pos.z ;
			vol = ( 1023.0f - vol ) / 8.0f ;
		} else vol = 0.0f ;
		host_stage_se_vol( BAR_KIND, 8, ( int )vol ) ;
	}
}

/*==============================================================*/
/*          Kind 2: a part of kind 1, including at the dock     */
/*==============================================================*/
static void bar_02_move( PLAYER_WORK *ew )
{
	BAR_ST *s = ST( ew ), *m = ST( ew->master_w ) ;

	s->pos = m->pos ;
	s->scale = m->scale ;
	s->in_screen = 1 ;
}

/*==============================================================*/
/*			Kind 3: moves in x and z over 240 frames once kind	*/
/*			1's is in, and sets kind 16's						*/
/*==============================================================*/
static void bar_03_move( PLAYER_WORK *ew )
{
	BAR_ST *s = ST( ew ) ;

	switch( ew->routine_0 ){
	case 0 :
		if( ew->master_w->routine_0 >= 4 ){
			ew->routine_0 ++ ;
			s->in_screen = 1 ;
			ew->timer0 = 240 ;
			s->scale.x = ( s->spd.x - s->pos.x ) / ew->timer0 ;
			s->scale.z = ( s->spd.z - s->pos.z ) / ew->timer0 ;
		}
		break ;
	case 1 :
		ew->timer0 -- ;
		if( ew->timer0 < 0 ){
			ew->routine_0 ++ ;
			bar_pull_banners( ew ) ;
		} else {
			s->pos.x = s->pos.x + s->scale.x ;
			s->pos.z = s->pos.z + s->scale.z ;
		}
		break ;
	case 2 :
		break ;
	}
}

/*==============================================================*/
/*			Kind 4: dims to its colour once kind 1's comes in,	*/
/*			when its parent passes it							*/
/*==============================================================*/
static void bar_04_move( PLAYER_WORK *ew )
{
	BAR_ST *s = ST( ew ), *m = ST( ew->master_w ) ;

	switch( ew->routine_0 ){
	case 0 :
		ew->routine_0 ++ ;
		s->in_screen = 1 ;
		break ;
	case 1 :
		if( ew->master_w->routine_0 >= 1 ){
			ew->routine_0 ++ ;
			s->acc.x = 0.6f ;
			s->acc.y = 0.7f ;
			s->acc.z = 0.9f ;
		}
		break ;
	case 2 :
		if( bar_color_sub( ew, 10, s->spd.x, m->pos.x ) ) ew->routine_0 ++ ;
		break ;
	case 3 :
		break ;
	}
}

/* One light shake as the gangway lands. Preserve any stronger combat shake. */
static void bar_gate_shake( void )
{
	if( scr_work.quake_level <= 1 ){
		scr_work.quake_level = 1 ;
		scr_work.quake_flag = 1 ;
	}
}

/*==============================================================*/
/*			Kind 5: with kind 1's until it is in, then set in	*/
/*			its own place and turned over 360 frames, setting	*/
/*			kinds 9 to 12										*/
/*==============================================================*/
static void bar_05_move( PLAYER_WORK *ew )
{
	BAR_ST *s = ST( ew ), *m = ST( ew->master_w ) ;

	switch( ew->routine_0 ){
	case 0 :
		ew->routine_0 ++ ;
		s->in_screen = 1 ;
	case 1 :
		if( ew->master_w->routine_0 >= 4 ){
			ew->routine_0 ++ ;
			s->pos.x = 61.884f ;
			s->pos.y = 11.804f ;
			s->pos.z = -107.959f ;
			bar_rebase( ew, 5 ) ;
			ew->timer0 = 360 ;
			s->acc.x = 9.365f / 360.0f ;
			s->acc.y = -5.0f / 360.0f ;
			s->acc.z = 92.4f / 360.0f ;
			bar_pull_gangway( ew ) ;
			host_stage_se( BAR_KIND, 9, 0 ) ;
		} else {
			s->pos = m->pos ;
			s->scale = m->scale ;
		}
		break ;
	case 2 :
		ew->timer0 -- ;
		if( ew->timer0 < 0 ){
			ew->routine_0 ++ ;
			bar_pull_sheets() ;
			host_stage_se( BAR_KIND, 10, 0 ) ;
			bar_gate_shake() ;
		} else {
			s->rot.x = s->rot.x + s->acc.x ;
			s->rot.y = s->rot.y + s->acc.y ;
			s->rot.z = s->rot.z + s->acc.z ;
		}
		break ;
	case 3 :
		break ;
	}
}

/*==============================================================*/
/*			Kind 6: dims as kind 1's passes the z in its		*/
/*			spd, and those with type0 light again as it			*/
/*			passes the one in spd.y								*/
/*==============================================================*/
static void bar_06_move( PLAYER_WORK *ew )
{
	BAR_ST *s = ST( ew ), *m = ST( ew->master_w ) ;

	switch( ew->routine_0 ){
	case 0 :
		ew->routine_0 ++ ;
		s->in_screen = 1 ;
		s->acc.x = 0.4f ;
		s->acc.y = 0.55f ;
		s->acc.z = 0.75f ;
	case 1 :
		if( bar_color_sub( ew, 80, m->pos.z, s->spd.z ) ){
			if( s->type0 == 0 ) ew->routine_0 = 3 ;
			else {
				ew->routine_0 ++ ;
				ew->routine_1 = 0 ;
			}
		}
		break ;
	case 2 :
		if( bar_color_add( ew, 80, m->pos.z, s->spd.y ) ) ew->routine_0 ++ ;
		break ;
	case 3 :
		break ;
	}
}

/*==============================================================*/
/*			Kind 7: moves to its spd over 50 frames as kind		*/
/*			1's nears, and dims as it passes the z in its		*/
/*			scale.z; those with type0 go once it is in			*/
/*==============================================================*/
static void bar_07_move( PLAYER_WORK *ew )
{
	BAR_ST *s = ST( ew ), *m = ST( ew->master_w ) ;

	switch( ew->routine_0 ){
	case 0 :
		ew->routine_0 ++ ;
		s->in_screen = 1 ;
		s->acc.x = 0.4f ;
		s->acc.y = 0.55f ;
		s->acc.z = 0.75f ;
	case 1 :
		if( ew->master_w->routine_0 >= 3 ){
			ew->routine_0 ++ ;
			ew->timer0 = 50 ;
			s->spd.x = ( s->spd.x - s->pos.x ) / ew->timer0 ;
			s->spd.y = ( s->spd.y - s->pos.y ) / ew->timer0 ;
			s->spd.z = ( s->spd.z - s->pos.z ) / ew->timer0 ;
		}
		break ;
	case 2 :
		if( bar_color_sub( ew, 80, m->pos.z, s->scale.z ) ){
			ew->routine_0 ++ ;
		} else if( ew->timer0 ){
			ew->timer0 -- ;
			s->pos.x = s->pos.x + s->spd.x ;
			s->pos.y = s->pos.y + s->spd.y ;
			s->pos.z = s->pos.z + s->spd.z ;
		}
		break ;
	case 3 :
		if( s->type0 ){
			ew->routine_0 ++ ;
			s->in_screen = 0 ;
		}
		break ;
	case 4 :
		bar_free( ew ) ;
		break ;
	}
}

/*==============================================================*/
/*			Kind 8: moves to its spd over 340 frames as kind	*/
/*			1's comes, bobs, and goes as it passes the z in its	*/
/*			scale.z												*/
/*==============================================================*/
static void bar_08_move( PLAYER_WORK *ew )
{
	BAR_ST *s = ST( ew ), *m = ST( ew->master_w ) ;

	switch( ew->routine_0 ){
	case 0 :
		ew->routine_0 ++ ;
		s->in_screen = 1 ;
	case 1 :
		if( ew->master_w->routine_0 >= 2 ){
			ew->routine_0 ++ ;
			ew->timer0 = 340 ;
			s->spd.x = ( s->spd.x - s->pos.x ) / ew->timer0 ;
			s->spd.y = ( s->spd.y - s->pos.y ) / ew->timer0 ;
			s->spd.z = ( s->spd.z - s->pos.z ) / ew->timer0 ;
		}
		break ;
	case 2 :
		ew->timer0 -- ;
		if( ew->timer0 < 0 ){
			ew->routine_0 ++ ;
			s->spd = s->pos ;
			ew->timer0 = 0 ;
			ew->timer1 = 80 ;
		} else {
			s->pos.x = s->pos.x + s->spd.x ;
			s->pos.y = s->pos.y + s->spd.y ;
			s->pos.z = s->pos.z + s->spd.z ;
		}
		break ;
	case 3 :
		ew->timer1 -- ;
		if( ew->timer1 < 0 ){
			ew->routine_0 ++ ;
		} else {
			if( ++ ew->timer0 >= 192 ) ew->timer0 = 0 ;
			s->pos.y = bar_tblmove( bar_bob, 192, ew->timer0, 8 ) + s->spd.y ;
		}
		break ;
	case 4 :
		if( m->pos.z < s->scale.z ) break ;
		ew->routine_0 ++ ;
		s->in_screen = 0 ;
		break ;
	case 5 :
		break ;
	}
}

/*==============================================================*/
/*			Kind 9: moves to its spd over 360 frames, and		*/
/*			takes its second model								*/
/*==============================================================*/
static void bar_09_move( PLAYER_WORK *ew )
{
	BAR_ST *s = ST( ew ) ;

	switch( ew->routine_0 ){
	case 0 :
		ew->routine_0 ++ ;
		s->in_screen = 1 ;
		ew->timer0 = 360 ;
	case 1 :
		ew->timer0 -- ;
		if( ew->timer0 < 0 ){
			ew->routine_0 ++ ;
			switch( s->model ){
			case 56 :
				bar_rebase( ew, 54 ) ;
				break ;
			case 57 :
				bar_rebase( ew, 55 ) ;
				break ;
			}
		} else {
			s->pos.x = s->pos.x + s->spd.x ;
			s->pos.y = s->pos.y + s->spd.y ;
			s->pos.z = s->pos.z + s->spd.z ;
		}
		break ;
	case 2 :
		break ;
	}
}

/*==============================================================*/
/*			Kind 10: on kind 9's; moves to its spd once its		*/
/*			parent passes the x in its acc, in the time its		*/
/*			parent has left										*/
/*==============================================================*/
static void bar_0a_move( PLAYER_WORK *ew )
{
	BAR_ST *s = ST( ew ), *m = ST( ew->master_w ) ;

	switch( ew->routine_0 ){
	case 0 :
		if( m->pos.x > s->acc.x ) break ;
		ew->routine_0 ++ ;
		s->in_screen = 1 ;
		ew->timer0 = ew->master_w->timer0 - 1 ;
		if( ew->timer0 <= 0 ) ew->timer0 = 1 ;	/* never divided by nothing */
		s->spd.x = ( s->spd.x - s->pos.x ) / ew->timer0 ;
		s->spd.y = ( s->spd.y - s->pos.y ) / ew->timer0 ;
		s->spd.z = ( s->spd.z - s->pos.z ) / ew->timer0 ;
		break ;
	case 1 :
		ew->timer0 -- ;
		if( ew->timer0 < 0 ) ew->routine_0 ++ ;
		else {
			s->pos.x = s->pos.x + s->spd.x ;
			s->pos.y = s->pos.y + s->spd.y ;
			s->pos.z = s->pos.z + s->spd.z ;
		}
		break ;
	case 2 :
		if( ew->master_w->routine_0 >= 2 ){
			ew->routine_0 ++ ;
			s->in_screen = 0 ;
		}
		break ;
	case 3 :
		bar_free( ew ) ;
		break ;
	}
}

/*==============================================================*/
/*			Kind 11: moves to its spd over 20 frames, then		*/
/*			runs through its models until kind 14's swing is	*/
/*			set; the second ones follow the first's				*/
/*==============================================================*/
static void bar_0b_move( PLAYER_WORK *ew )
{
	BAR_ST *s = ST( ew ) ;

	switch( ew->routine_0 ){
	case 0 :
		ew->routine_0 ++ ;
		s->in_screen = 1 ;
		ew->timer0 = 20 ;
		host_stage_se( BAR_KIND, 11, 0 ) ;
		s->spd.x = ( s->spd.x - s->pos.x ) / ew->timer0 ;
		s->spd.y = ( s->spd.y - s->pos.y ) / ew->timer0 ;
		s->spd.z = ( s->spd.z - s->pos.z ) / ew->timer0 ;
		break ;
	case 1 :
		ew->timer0 -- ;
		if( ew->timer0 < 0 ){
			ew->routine_0 ++ ;
			ew->timer1 = 0 ;
		} else {
			s->pos.x = s->pos.x + s->spd.x ;
			s->pos.y = s->pos.y + s->spd.y ;
			s->pos.z = s->pos.z + s->spd.z ;
		}
		break ;
	case 2 :
		if( ew->timer1 ){
			ew->routine_0 ++ ;
			ew->timer0 = 0 ;
			if( s->type0 == 1 ) host_stage_se( BAR_KIND, 13, 0 ) ;
		}
		break ;
	case 3 :
		if( ew->dir ){
			if( ew->master_w->routine_0 >= 4 ) ew->routine_0 ++ ;
			else bar_model( ew, ST( ew->master_w )->utimer + s->model ) ;
		} else {
			if( ++ ew->timer0 >= 24 ) ew->routine_0 ++ ;
			else {
				Sint16 no = bar_mdlmove( bar_key4, 24, ew->timer0, 3 ) ;

				s->utimer = no ;
				bar_model( ew, no + s->model ) ;
			}
		}
		break ;
	case 4 :
		break ;
	}
}

/*==============================================================*/
/*			Kind 12: on kind 14's; moves to its spd over 50		*/
/*			frames as kind 5's turns, lighting, runs through	*/
/*			its models and then swings with its parent			*/
/*==============================================================*/
static void bar_0c_move( PLAYER_WORK *ew )
{
	BAR_ST *s = ST( ew ) ;
	PLAYER_WORK *w = ew->master_w ;
	PLAYER_WORK *ww = w->master_w ;

	switch( ew->routine_0 ){
	case 0 :
		if( ww->routine_0 >= 2 ){
			ew->routine_0 ++ ;
			s->in_screen = 1 ;
			ew->timer0 = 50 ;
			s->spd.x = ( s->spd.x - s->pos.x ) / ew->timer0 ;
			s->spd.y = ( s->spd.y - s->pos.y ) / ew->timer0 ;
			s->spd.z = ( s->spd.z - s->pos.z ) / ew->timer0 ;
		}
		break ;
	case 1 :
		bar_color_add( ew, 10, s->acc.x, s->pos.x ) ;
		ew->timer0 -- ;
		if( ew->timer0 < 0 ){
			ew->routine_0 ++ ;
			break ;
		}
		s->pos.x = s->pos.x + s->spd.x ;
		s->pos.y = s->pos.y + s->spd.y ;
		s->pos.z = s->pos.z + s->spd.z ;
		break ;
	case 2 :
		if( ++ ew->timer0 >= 24 ) ew->routine_0 ++ ;
		else bar_model( ew, bar_mdlmove( bar_key4, 24, ew->timer0, 3 ) + s->model ) ;
		break ;
	case 3 :
		s->rot.x = ST( w )->rot.x ;
		break ;
	}
}

/*==============================================================*/
/*			Kind 13: with kind 1's, gone with those of type0	*/
/*			once it is in										*/
/*==============================================================*/
static void bar_0d_move( PLAYER_WORK *ew )
{
	BAR_ST *s = ST( ew ) ;

	switch( ew->routine_0 ){
	case 0 :
		ew->routine_0 ++ ;
		s->in_screen = 1 ;
	case 1 :
		if( ew->master_w->routine_0 >= 4 ){
			ew->routine_0 ++ ;
			if( s->type0 ){
				s->in_screen = 0 ;
				ew->routine_0 ++ ;
			}
		}
		break ;
	case 2 :
		break ;
	case 3 :
		bar_free( ew ) ;
		break ;
	}
}

/*==============================================================*/
/*			Kind 14: on kind 11's, unseen; once kind 11's has	*/
/*			moved it lets it and its second one run through		*/
/*			their models, then swings on x by its id			*/
/*==============================================================*/
static void bar_0e_move( PLAYER_WORK *ew )
{
	BAR_ST *s = ST( ew ) ;
	PLAYER_WORK *w = ew->master_w ;

	switch( ew->routine_0 ){
	case 0 :
		if( w->routine_0 >= 2 ){
			ew->routine_0 ++ ;
			s->in_screen = 0 ;
			ew->timer0 = 50 ;
		}
		break ;
	case 1 :
		ew->timer0 -- ;
		if( ew->timer0 < 0 ){
			ew->routine_0 ++ ;
			w->timer1 = 1 ;
			if( ew->id != 2 ) ew->ef_w->timer1 = 1 ;
			ew->timer0 = 24 ;
		}
		break ;
	case 2 :
		ew->timer0 -- ;
		if( ew->timer0 > 0 ) break ;
		ew->routine_0 ++ ;
	case 3 :
		ew->routine_0 ++ ;
		ew->timer0 = 0 ;
	case 4 :
		if( ++ ew->timer0 >= bar_swing_time[ew->id] ){
			ew->routine_0 -- ;
			break ;
		}
		s->rot.x = bar_tblmove( bar_swing[ew->id], bar_swing_time[ew->id], ew->timer0, 16 ) ;
		break ;
	}
}

/*==============================================================*/
/*			Kind 16: after its wait (routine_2), moves in x and	*/
/*			z in its time (timer0), bobbing; the first sets		*/
/*			kind 17's											*/
/*==============================================================*/
static void bar_10_move( PLAYER_WORK *ew )
{
	BAR_ST *s = ST( ew ) ;

	switch( ew->routine_0 ){
	case 0 :
		ew->routine_2 -- ;
		if( ( Sint8 )ew->routine_2 > 0 ) break ;
		ew->routine_0 ++ ;
		s->in_screen = 1 ;
		ew->timer1 = 0 ;
		s->spd.x = ( s->spd.x - s->pos.x ) / ew->timer0 ;
		s->spd.z = ( s->spd.z - s->pos.z ) / ew->timer0 ;
	case 1 :
		ew->timer0 -- ;
		if( ew->timer0 <= 0 ){
			ew->routine_0 ++ ;
			if( s->type0 == 0 ) bar_pull_bear() ;
			break ;
		}
		s->pos.x = s->pos.x + s->spd.x ;
		s->pos.z = s->pos.z + s->spd.z ;
		ew->timer1 ++ ;
		if( ew->timer1 >= 16 ) ew->timer1 = 0 ;
		s->pos.y = bar_tblmove( bar_s215_pos, 16, ew->timer1, 4 ) + s->spd.y ;
		break ;
	case 2 :
		break ;
	}
}

/*==============================================================*/
/*			Kind 17: the cage comes down to its spd.y over 120	*/
/*			frames, then rocks on x								*/
/*==============================================================*/
static void bar_11_move( PLAYER_WORK *ew )
{
	BAR_ST *s = ST( ew ) ;

	switch( ew->routine_0 ){
	case 0 :
		ew->routine_0 ++ ;
		s->in_screen = 1 ;
		ew->timer0 = 120 ;
		ew->timer1 = 0 ;
		s->spd.y = ( s->spd.y - s->pos.y ) / ew->timer0 ;
		break ;
	case 1 :
		ew->timer0 -- ;
		if( ew->timer0 <= 0 ) ew->routine_0 ++ ;
		else s->pos.y = s->pos.y + s->spd.y ;
		break ;
	case 2 :
		ew->timer1 ++ ;
		if( ew->timer1 >= 168 ) ew->timer1 = 0 ;
		s->rot.x = bar_tblmove( bar_s216_ang, 168, ew->timer1, 7 ) + s->spd.y ;
		break ;
	}
}

/*==============================================================*/
/*			Kind 18: in kind 17's cage, whose matrix carries it	*/
/*			and turns it, running through its models			*/
/*==============================================================*/
static void bar_12_move( PLAYER_WORK *ew )
{
	BAR_ST *s = ST( ew ) ;
	Sint16 no ;

	switch( ew->routine_0 ){
	case 0 :
		ew->routine_0 ++ ;
		s->in_screen = 1 ;
	case 1 :
		if( ew->dir ){
			if( ++ ew->timer0 >= 30 ) ew->timer0 = 0 ;
			no = bar_mdlmove( bar_key4, 30, ew->timer0, 3 ) ;
		} else {
			if( ++ ew->timer0 >= 40 ) ew->timer0 = 0 ;
			no = bar_mdlmove( bar_key4, 40, ew->timer0, 4 ) ;
		}
		bar_model( ew, no + s->model ) ;
		break ;
	}
}

/*==============================================================*/
/*			Kind 19: wait 1200 frames, then start the ship.		*/
/*==============================================================*/
static void bar_13_move( PLAYER_WORK *ew )
{
	switch( bar_clock ){
	case 0 :
		bar_clock ++ ;
		bar_wait = BAR_WAIT ;
		break ;
	case 1 :
		if( -- bar_wait < 0 ){
			bar_clock ++ ;
		}
		break ;
	case 2 :
		break ;
	}
}

/*==============================================================*/
/*			A model's frame, by its kind, then its place		*/
/*			and turns in this game's units						*/
/*==============================================================*/
static void bar_main( PLAYER_WORK *ew )
{
	static void ( *kind_tbl[20] )( PLAYER_WORK *ew ) = {
		bar_00_move, bar_01_move, bar_02_move, bar_03_move, bar_04_move, bar_05_move, bar_06_move, bar_07_move,
		bar_08_move, bar_09_move, bar_0a_move, bar_0b_move, bar_0c_move, bar_0d_move, bar_0e_move, bar_00_move,
		bar_10_move, bar_11_move, bar_12_move, bar_13_move,
	} ;
	BAR_ST *s = ST( ew ) ;

	bar_gone = 0 ;
	kind_tbl[ew->type]( ew ) ;
	if( bar_gone ) return ;
	ew->obj_flag |= OBJ_BRIGHT ;
	/* the first model is the stage's own, and some are only for the frame's sake: they have no model here */
	ew->disp_flag = s->in_screen && ew->obj ? 1 : 0 ;
	ew->pos.x = s->pos.x * BAR_UNIT ;
	ew->pos.y = s->pos.y * BAR_UNIT ;
	/* Leave room for the full fighting strip. The dock, gangways and hull
       move together, independently of the ship clock and engine volume.
       A model placed by another's matrix (the crew by the cage's) has that move from it already. */
	ew->pos.z = s->pos.z * BAR_UNIT + ( ew->base_mtx ? 0.0f : STAGE_BAR_DOCK_Z ) ;
	ew->rot[0] = DEG_ANG( s->rot.x ) ;
	ew->rot[1] = DEG_ANG( s->rot.y ) ;
	ew->rot[2] = DEG_ANG( s->rot.z ) ;
	ew->scale = s->scale ;
}

/*==============================================================*/
/*	End of File.												*/
/*==============================================================*/
/* "stg_barentsburg.c" End of File	*/
#endif
