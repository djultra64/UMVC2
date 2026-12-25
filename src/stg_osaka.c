/* The Osaka arena of Capcom vs. SNK 2 (Japan), from the player's own disc image (ports/port/sdl/stage_mods.c): a port of
   that game's stage 7 table of 59 models and its 16 kinds of movement, as stg_aomori.c does for the first stage. A ring in
   an open-air stadium: its big screen shows the round and its pictures in turn, its lights dim as the fight goes on, and
   in its other look (that game's third round and on) towers with lit boards slide in from the sides, the fighters' faces
   and vitality marks show on the screen, flashes go off at the ring's corners, two cameras turn to the fighters and a rig
   of twelve lights switches on. This game has no rounds, so the look is chosen once, as the stage is set, and the two take
   turns a fight each: the stage never starts over or changes its look in a fight.
   That game draws one side rope and one side's flashes, the camera's side; this one's view holds both sides, so both are
   always there (nine works more). Only the models are the disc's; nothing here changes a fighter or the
   game: every state of the fight is only read.
   Fields of the work: id its first model, type its kind, dir and timer0 its own, spd where it began and acc where it is,
   both in that game's units (a tenth of this one's, so pos is acc times 10), sub_type its row of the table (osa_ang and
   osa_u are kept by it), work1 how it is drawn (OBJ_...), scale how much it is scaled.
   What that game reads, and what is read here instead (all read-only, all of the fight's own state):
     Sys->round              only on the screen's boards: the knock-outs of both sides together (ko_cnt[0] + ko_cnt[1]),
                             which change the board shown and nothing else
     Sys->final_round_flag   a side with two or more players that has only one left (team_size - ko_cnt <= 1)
     Sys->round_clr_flag     the fight is over (vs_st is VS_END_WAIT or VS_WIN), Sys->win_player the winner_id
     Sys->stage_clr_flag     the side that won a match-ending fight (vs_end_flag, winner_id)
     player_work[side]       vs_sys_work.team_w[side][0], the player on point
     damage_new, damage_max  its vital_new, and 144 (a full vital)
     vs_player->dm_dm_cnt    the other side's point player's dm_hit_cnt: the hits it is taking from this side's combo
     team_no of the other    the other side's ko_cnt (its players beaten: how far it has gone through the team)
     pl_damage_flag          routine_1 == PL_DAMAGE (hit)
     jump_flag, kabe_flag    on the ground (pos.y <= ground_y + 1) and wall_flag (the screen's edge)
     xyz.x.w.h of a player   its pos.x times 312 / 960 (that game's camera goes to +-312, this one's to +-960), so that where
                             "near a side" is stays where it was */
#if defined(HOST_PORT) && defined(TARGET_DC)
#include "player.h"
#include "stage_mods.h"
#include "stage_audio.h"
#include "team_match.h"

/* four turns are added so that a negative angle rounds as a positive one */
#define DEG_ANG( n )	( ( Sint32 )( ( n ) * 65536.0f / 360.0f + 0.5f + 262144.0f ) & 0xffff )
#define OSA_KIND		8		/* host_stage_kind() of this stage: that game's index 7, plus one */
#define OSA_ROWS		68		/* that game's 59 models, and the other side's 3 ropes and 6 flashes */
#define OSA_CLOCK		OSA_ROWS	/* the stage's own work (that game's frame of the stage, st07_move), after the rows */
#define OSA_PARTS		4		/* the two cameras' parts, two each */
#define OSA_WORKS		( OSA_ROWS + 1 + OSA_PARTS )
#define OSA_KINDS		17
#define OSA_XS			( 960.0f / 312.0f )
/* this game's fighters go to about +-1250 and the ring's ropes stand at +-640: its corners move out by this much (the ring's
   models are drawn so by ports/port/game/stage_fill_osaka.c, which has the same number; the side ropes are moved here) */
#define OSA_RING_OUT	640.0f
/* the two cameras (kind 12) stand further out, more the further they are from the middle, their parts with them */
#define OSA_CAM_OUT		300.0f
/* 1: the first row, the hall's model 0, is drawn by its own work (tinted as that game's is) and the stage must not draw it;
   0: the stage draws it alone, which never dims while every other model does */
#define OSA_OWN_MODEL0	1

typedef struct OSA_EF {
	Uint8	no ;	/* its first model */
	Uint8	pos ;	/* its place in osa_pos, 0 none */
	Uint8	rot ;	/* its turn in osa_rot, 0 none */
	Uint8	kind ;
	Uint8	dir ;
	Uint8	wide ;	/* 1: the ring, drawn wider by the port; 2: a rope at its left side, moved out; 3: the same at the right */
	Sint16	timer ;
} OSA_EF ;

static const OSA_EF osa_ef[OSA_ROWS] = {
	{ 4, 1, 1, 3, 1, 0, 0 }, { 25, 1, 1, 3, 0, 0, 0 }, { 26, 0, 0, 1, 2, 0, 0 }, { 0, 0, 0, 1, 0, 0, 0 },
	{ 57, 0, 0, 1, 1, 0, 0 }, { 55, 0, 0, 1, 0, 0, 0 }, { 56, 0, 0, 1, 1, 0, 0 }, { 3, 0, 0, 2, 0, 0, 0 },
	{ 32, 29, 0, 4, 0, 0, 0 }, { 52, 30, 0, 15, 0, 0, 0 }, { 59, 0, 0, 6, 0, 0, 0 }, { 60, 0, 0, 6, 0, 0, 0 },
	{ 20, 0, 0, 1, 3, 1, 0 }, { 21, 0, 0, 2, 0, 1, 0 }, { 61, 2, 2, 1, 4, 2, 0 }, { 62, 2, 3, 1, 4, 2, 0 },
	{ 63, 2, 4, 1, 4, 2, 0 },
	{ 61, 2, 2, 1, 4, 3, 0 }, { 62, 2, 3, 1, 4, 3, 0 }, { 63, 2, 4, 1, 4, 3, 0 },	/* the other side's ropes */
	{ 1, 0, 0, 7, 1, 0, 0 }, { 2, 0, 0, 7, 0, 0, 0 }, { 23, 0, 0, 8, 1, 0, 0 },
	{ 24, 0, 0, 8, 0, 0, 0 },
	{ 5, 15, 0, 9, 0, 0, 0 }, { 12, 15, 0, 9, 0, 0, 1 }, { 5, 16, 0, 9, 0, 0, 2 }, { 12, 16, 0, 9, 0, 0, 3 },
	{ 5, 17, 0, 9, 0, 0, 4 }, { 12, 17, 0, 9, 0, 0, 5 }, { 5, 20, 0, 9, 1, 0, 6 }, { 12, 20, 0, 9, 1, 0, 7 },
	{ 5, 19, 0, 9, 1, 0, 8 }, { 12, 19, 0, 9, 1, 0, 9 }, { 5, 18, 0, 9, 1, 0, 10 }, { 12, 18, 0, 9, 1, 0, 11 },
	{ 36, 0, 0, 10, 0, 0, 0 }, { 36, 0, 0, 10, 1, 0, 4 }, { 36, 0, 0, 10, 2, 0, 8 }, { 36, 0, 0, 10, 3, 0, 16 },
	{ 36, 0, 0, 10, 4, 0, 20 }, { 36, 0, 0, 10, 5, 0, 24 },
	{ 36, 0, 0, 10, 6, 0, 12 }, { 36, 0, 0, 10, 7, 0, 28 }, { 36, 0, 0, 10, 8, 0, 4 },	/* the other side's flashes */
	{ 36, 0, 0, 10, 9, 0, 20 }, { 36, 0, 0, 10, 10, 0, 8 }, { 36, 0, 0, 10, 11, 0, 16 },
	{ 30, 27, 5, 12, 0, 0, 0 }, { 28, 28, 6, 12, 1, 0, 0 },
	{ 53, 21, 0, 11, 2, 0, 0 }, { 53, 22, 0, 11, 1, 0, 0 }, { 53, 23, 0, 11, 0, 0, 0 },
	{ 53, 24, 0, 11, 3, 0, 0 }, { 53, 25, 0, 11, 4, 0, 0 }, { 53, 26, 0, 11, 5, 0, 0 },
	{ 31, 3, 0, 5, 0, 0, 20 }, { 31, 4, 0, 5, 0, 0, 28 }, { 31, 5, 0, 5, 0, 0, 48 }, { 31, 6, 0, 5, 0, 0, 12 },
	{ 31, 7, 0, 5, 0, 0, 8 }, { 31, 8, 0, 5, 0, 0, 16 }, { 31, 9, 0, 5, 0, 0, 36 }, { 31, 10, 0, 5, 0, 0, 44 },
	{ 31, 11, 0, 5, 0, 0, 40 }, { 31, 12, 0, 5, 0, 0, 4 }, { 31, 13, 0, 5, 0, 0, 24 }, { 31, 14, 0, 5, 0, 0, 32 },
} ;
static const VEC3 osa_pos[31] = {
	{ 0.0f, 0.0f, 0.0f }, { 1500.0f, 600.0f, -1000.0f }, { 64.0f, 8.625f, -46.475f },
	{ -17.5f, 44.3f, -23.6f }, { -8.5f, 44.3f, -23.5f }, { 8.5f, 44.3f, -23.6f }, { 17.5f, 44.3f, -23.5f },
	{ -17.5f, 44.3f, -15.6f }, { -8.5f, 44.3f, -15.5f }, { 8.5f, 44.3f, -15.6f }, { 17.5f, 44.3f, -15.5f },
	{ -17.5f, 44.3f, -7.6f }, { -8.5f, 44.3f, -7.5f }, { 8.5f, 44.3f, -7.6f }, { 17.5f, 44.3f, -7.5f },
	{ -40.125f, 41.5f, -73.0f }, { -27.975f, 41.5f, -73.0f }, { -15.825f, 41.5f, -73.0f },
	{ 15.825f, 41.5f, -73.0f }, { 27.975f, 41.5f, -73.0f }, { 40.125f, 41.5f, -73.0f },
	{ -19.5f, 35.003f, -73.0f }, { -16.0f, 35.003f, -73.0f }, { -12.5f, 35.003f, -73.0f },
	{ 12.5f, 35.003f, -73.0f }, { 16.0f, 35.003f, -73.0f }, { 19.5f, 35.003f, -73.0f },
	{ -90.0f, 21.0f, -95.0f }, { 40.0f, 21.0f, -110.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f },
} ;
static const VEC3 osa_rot[7] = {
	{ 0.0f, 0.0f, 0.0f }, { 90.0f, 0.0f, -5.0f }, { 0.0f, 5.0f, 0.0f }, { 0.0f, 3.0f, 0.0f }, { 0.0f, 1.0f, 0.0f },
	{ 0.0f, 220.0f, 0.0f }, { 10.0f, 150.0f, 0.0f },
} ;

/* kind 1's colour once the round is on, by dir */
static const Float osa_col1[5] = { 0.4f, 0.5f, 0.5f, 0.7f, 0.7f } ;

/* kind 4's pictures in turn: the model (78 the stage's look's), its frames, its shake and the times the frames are shown */
static const Sint8 osa_pic[16][4] = {
	{ 32, 12, 0, 1 }, { 33, 4, 0, 1 }, { 34, 60, 0, 3 }, { 88, 60, 8, 2 },
	{ 87, 60, 0, 5 }, { 35, 60, 0, 5 }, { 86, 60, 0, 5 }, { 78, 60, 8, 10 },
	{ 32, 12, 0, 1 }, { 33, 4, 0, 1 }, { 34, 60, 0, 3 }, { 78, 60, 8, 10 },
	{ 32, 12, 0, 1 }, { 33, 4, 0, 1 }, { 34, 60, 0, 3 }, { 78, 60, 8, 10 },
} ;

/* kind 9's faces: 15 for each side, 3 frames for each of the fighter's 5 states */
static const Sint8 osa_face[30] = {
	5, 5, 5, 6, 7, 5, 9, 10, 11, 15, 16, 5, 17, 18, 19,
	5, 5, 5, 7, 6, 5, 11, 10, 9, 16, 15, 5, 19, 18, 17,
} ;

/* kind 10's places, by dir: dir 0 to 5 the right side's, 6 to 11 the left side's */
static const VEC3 osa_pos_r[6] = {
	{ 71.417f, 51.874f, -33.358f }, { 71.417f, 51.874f, -45.158f }, { 65.559f, 51.874f, -60.659f },
	{ 65.559f, 66.282f, -60.659f }, { 58.559f, 51.874f, -67.559f }, { 58.559f, 66.282f, -67.559f },
} ;
static const VEC3 osa_pos_l[6] = {
	{ -58.559f, 51.874f, -67.559f }, { -58.559f, 66.282f, -67.559f }, { -65.559f, 51.874f, -60.659f },
	{ -65.559f, 66.282f, -60.659f }, { -71.417f, 51.874f, -33.358f }, { -71.417f, 51.874f, -45.158f },
} ;
/* and its turns */
static const VEC3 osa_turn[4] = {
	{ 0.0f, -90.0f, 20.0f }, { 20.0f, -45.0f, 0.0f }, { 20.0f, 45.0f, 0.0f }, { 0.0f, 90.0f, -20.0f },
} ;
/* kind 10's turns, by dir: on the right side and on the left */
static const Sint8 osa_mark[6][2] = {
	{ 0, 2 }, { 0, 2 }, { 1, 2 }, { 1, 2 }, { 1, 3 }, { 1, 3 },
} ;

/* kind 12's keys as the fighters come near its side: the left one's turns and place, then the right one's */
static const Float osa_rx12a[3] = { 5.0f, 0.0f, 0.0f } ;
static const Float osa_ry12a[3] = { 210.0f, 210.0f, 220.0f } ;
static const Float osa_x12a[3] = { -40.0f, -70.0f, -85.0f } ;
static const Float osa_z12a[3] = { -110.0f, -110.0f, -100.0f } ;
static const Float osa_rx12b[3] = { 5.0f, 0.0f, 0.0f } ;
static const Float osa_ry12b[3] = { 150.0f, 150.0f, 140.0f } ;
static const Float osa_x12b[3] = { 40.0f, 70.0f, 85.0f } ;
static const Float osa_z12b[3] = { -110.0f, -110.0f, -100.0f } ;
/* the parts a camera sets: each one's model and kind */
static const Sint8 osa_part[8] = { 29, 13, 73, 14, 27, 13, 44, 14 } ;
/* kind 14's models, over 128 frames */
static const Sint16 osa_key14[16] = { 0, 0, 0, 0, 0, 1, 2, 3, 4, 4, 4, 4, 4, 3, 2, 1 } ;

/* that game's light for this stage, in its first look and its other look, is the same; it has no fog */
static VEC3 osa_light = { 0.0f, 1.0f, 1.0f } ;

static void osa_main( PLAYER_WORK *ew ) ;

/* the stage's frame (that game's SCR_WORK st_r_no_1, st_r_no_2, timer0, timer1) and what is read of the fight this frame */
static Sint8 osa_no1, osa_no2 ;
static Sint16 osa_t0, osa_t1 ;
static Sint32 osa_wait ;
static Sint32 osa_round ;			/* Sys->round, for the screen's boards */
static int osa_look2 ;				/* the other look: set with the stage, fixed for the fight */
static int osa_final ;				/* Sys->final_round_flag */
static int osa_over[2] ;			/* the round is over and that side won it (round_clr_flag && win_player == pl_id) */
static int osa_clr[2] ;				/* Sys->stage_clr_flag, by side */
static Sint32 osa_px[2] ;			/* each point player's x, in that game's units */
static int osa_short ;
static int osa_parts ;
static VEC3 osa_ang[OSA_WORKS] ;	/* each work's turns, in degrees */
static Float osa_u[OSA_WORKS] ;		/* kind 1's own colour */

/* SOUND: CvS2 stage sound no, wired through the audio work. That game's CpSnd_st_vo_Req and CpSnd_sw_vo_Req send it from
   the middle or from where a model is; the second's pan is a number 0 to 15 divided by 24 again, so both are 0 here too. */
static void osa_se( int no, int vol, int pan )
{
	( void )vol ;
	host_stage_se( OSA_KIND, no, pan ) ;
}

/*==============================================================*/
/*			A value between the keys of a curve					*/
/*==============================================================*/
static Float osa_tblmove( const Float *key, Sint32 time, Sint32 now, Sint32 keys )
{
	Sint32 len = time / keys ;
	Sint32 no = now / len ;

	return key[no] + ( key[( no + 1 ) % keys] - key[no] ) / len * ( now % len ) ;
}

/*==============================================================*/
/*			The model a curve of numbers gives					*/
/*==============================================================*/
static Sint16 osa_mdlmove( const Sint16 *key, Sint32 time, Sint32 now, Sint32 keys )
{
	return key[now / ( time / keys ) % keys] ;
}

/*==============================================================*/
/*			A work's row set from the table						*/
/*==============================================================*/
static void osa_row_init( PLAYER_WORK *ew )
{
	const OSA_EF *ef ;
	int i = ew->sub_type ;

	ew->timer1 = 0 ;
	ew->routine_0 = ew->routine_1 = ew->routine_2 = ew->routine_3 = 0 ;
	osa_u[i] = 0.0f ;
	if( i >= OSA_ROWS ){
		ew->timer0 = 0 ;
		return ;
	}
	ef = &osa_ef[i] ;
	ew->id = ef->no ;
	ew->obj = obj_stg->obj[ef->no] ;
	ew->type = ef->kind ;
	ew->dir = ef->dir ;
	ew->timer0 = ef->timer ;
	ew->spd = ew->acc = osa_pos[ef->pos] ;
	osa_ang[i] = osa_rot[ef->rot] ;
	ew->scale.x = ew->scale.y = ew->scale.z = 1.0f ;
	ew->fade.trnsl = ew->fade.r = ew->fade.g = ew->fade.b = 1.0f ;
	ew->work1 = 0 ;
	if( ef->pos ) ew->work1 |= OBJ_POS ;
	if( ef->rot ) ew->work1 |= OBJ_ROT_X | OBJ_ROT_Y | OBJ_ROT_Z ;
	if( i == 3 && !OSA_OWN_MODEL0 ) ew->obj = 0 ;
}

/*==============================================================*/
/*			A work of the stage									*/
/*==============================================================*/
static PLAYER_WORK *osa_new( PLAYER_WORK *master, Uint8 flag, int sub )
{
	PLAYER_WORK *ew = work_get( master, CHAIN_SET, flag ) ;

	if( !ew ){
		if( !osa_short ++ ) host_stage_warn( "no free work for the stage's models" ) ;
		return 0 ;
	}
	ew->disp_flag = 1 ;
	ew->jmp_addr = osa_main ;
	ew->master_w = master ;
	ew->base_mtx = 0 ;
	ew->sub_type = sub ;
	ew->obj_flag = OBJ_BRIGHT ;
	ew->work1 = ew->work2 = 0 ;
	ew->spd.x = ew->spd.y = ew->spd.z = ew->acc.x = ew->acc.y = ew->acc.z = 0.0f ;
	ew->pos.x = ew->pos.y = ew->pos.z = 0.0f ;
	ew->rot[0] = ew->rot[1] = ew->rot[2] = 0 ;
	osa_ang[sub].x = osa_ang[sub].y = osa_ang[sub].z = 0.0f ;
	osa_row_init( ew ) ;
	return ew ;
}

/*==============================================================*/
/*			The stage's models set, and its light				*/
/*==============================================================*/
void stage_osaka_set( void )
{
	PLAYER_WORK *ew ;
	int i ;

	osa_short = 0 ;
	osa_parts = 0 ;
	osa_no1 = osa_no2 = 0 ;
	osa_t0 = osa_t1 = 0 ;
	osa_wait = 2 ;
	osa_round = 0 ;
	osa_final = 0 ;
	/* as stg_london.c: a later form's fight has the other look, else the two take turns (a count kept by the port, outside
	   the game's state) */
	osa_look2 = vs_sys_work.round_cnt > 0 ? 1 : host_stage_osaka_look() ;
	osa_over[0] = osa_over[1] = osa_clr[0] = osa_clr[1] = 0 ;
	osa_px[0] = osa_px[1] = 0 ;
	/* the stage's own work: that game keeps this in its frame of the stage; it is first in the list so it moves first */
	if( ( ew = osa_new( 0, LIST_END, OSA_CLOCK ) ) ){
		ew->type = 16 ;
		ew->obj = 0 ;
		ew->disp_flag = 0 ;
	}
	for( i = 0 ; i < OSA_ROWS ; i ++ ) osa_new( 0, LIST_END, i ) ;
	light_dir_set( &osa_light ) ;
	fog_work.on = 0 ;
}

/*==============================================================*/
/*			Reads what the fight is now							*/
/*==============================================================*/
static void osa_read( void )
{
	const VS_SYS_WORK *v = &vs_sys_work ;
	int i ;

	osa_round = v->ko_cnt[0] + v->ko_cnt[1] ;
	if( osa_round < 0 ) osa_round = 0 ;
	osa_final = 0 ;
	for( i = 0 ; i < 2 ; i ++ ){
		PLAYER_WORK *pl_w = v->team_w[i][0] ;
		int over = v->vs_st == VS_END_WAIT || v->vs_st == VS_WIN ;

		if( team_size( i ) >= 2 && team_size( i ) - v->ko_cnt[i] <= 1 ) osa_final = 1 ;
		osa_over[i] = over && v->winner_id == i ;
		osa_clr[i] = v->vs_end_flag && v->winner_id == i ;
		osa_px[i] = pl_w ? ( Sint32 )( pl_w->pos.x / OSA_XS ) : 0 ;
	}
}

/*==============================================================*/
/*			Kind 16: the stage's frame: its steps counted down;	*/
/*			in its other look, a wait, then a sound each fourth	*/
/*			of 12 steps											*/
/*==============================================================*/
static void osa_10_move( PLAYER_WORK *ew )
{
	ew->disp_flag = 0 ;
	osa_read() ;
	if( osa_wait ){
		osa_wait -- ;
		return ;
	}
	if( !osa_look2 ){
		switch( osa_no1 ){
		case 0:
			if( -- osa_t0 != -600 ) break ;
			osa_no1 ++ ;
		case 1:
			if( -- osa_t0 != -800 ) break ;
			osa_no1 ++ ;
			break ;
		case 2:
			if( -- osa_t0 != -1800 ) break ;
			osa_no1 ++ ;
			break ;
		case 3:
			break ;
		}
	} else {
		switch( osa_no2 ){
		case 0:
			osa_no2 ++ ;
			osa_no1 = 3 ;
			osa_t0 = 0 ;
		case 1:
			if( ++ osa_t0 < 50 ) break ;
			osa_no2 ++ ;
		case 2:
			if( ++ osa_t0 < 90 ) break ;
			osa_no2 ++ ;
			osa_t0 = 0 ;
			osa_t1 = 0 ;
			break ;
		case 3:
			if( ++ osa_t0 >= 4 ){
				osa_t0 = 0 ;
				if( ++ osa_t1 >= 12 ) osa_no2 ++ ;
				if( ( osa_t1 & 3 ) == 0 ) osa_se( 10, -1, 0 ) ;
			}
			break ;
		case 4:
			break ;
		}
	}
}

/*==============================================================*/
/*			Kind 0 and 13: still								*/
/*==============================================================*/
static void osa_00_move( PLAYER_WORK *ew )
{
}

/*==============================================================*/
/*			Kind 1's shake, once the fighter on point of a side	*/
/*			lands hit against the screen's edge					*/
/*==============================================================*/
static void osa_01_check_sub( PLAYER_WORK *ew, int side, int right )
{
	PLAYER_WORK *w = vs_sys_work.team_w[side][0] ;

	if( w && w->routine_1 == PL_DAMAGE && w->pos.y <= w->ground_y + 1.0f && w->wall_flag && ( w->pos.x > 0.0f ) == right )
		ew->timer1 = 10 ;
}

/*==============================================================*/
/*			Kind 1: lit by the stage's steps, and shaken as a	*/
/*			fighter lands										*/
/*==============================================================*/
static void osa_01_move( PLAYER_WORK *ew )
{
	Float c, u ;
	int s = ew->sub_type ;

	c = 1.0f ;
	ew->work1 = OBJ_FADE ;
	if( ew->routine_1 == 0 ){
		ew->routine_1 ++ ;
		osa_u[s] = osa_col1[ew->dir] ;
	}
	u = osa_u[s] ;
	if( !osa_look2 ){
		switch( ew->routine_0 ){
		case 0:
			if( ew->dir == 2 ){
				if( osa_no1 < 1 ) break ;
			} else {
				if( osa_no1 < 2 ) break ;
			}
			ew->routine_0 ++ ;
			ew->timer0 = 1000 ;
		case 1:
			if( -- ew->timer0 < 0 ) ew->timer0 = 0 ;
			c = u + ( 1.0f - u ) * ew->timer0 / 1000.0f ;
			if( osa_no1 < 3 ) break ;
			ew->routine_0 ++ ;
		case 2:
			c = u ;
			break ;
		}
	} else if( ew->dir >= 3 ){
		switch( ew->routine_2 ){
		case 0:
			ew->routine_2 ++ ;
			if( ew->dir == 3 ) ew->obj = obj_stg->obj[22] ;
			if( ew->dir >= 4 ){
				ew->id += 6 ;
				ew->obj = obj_stg->obj[ew->id] ;
			}
		case 1:
			c = 0.5f ;
			if( osa_no2 < 3 ) break ;
			ew->routine_2 ++ ;
		case 2:
			c = u + ( 1.0f - u ) * osa_t1 / 12.0f ;
			if( osa_no2 < 4 ) break ;
			ew->routine_2 ++ ;
			break ;
		case 3:
			break ;
		}
	} else {
		switch( ew->routine_2 ){
		case 0:
			ew->routine_2 ++ ;
		case 1:
			c = u ;
			if( osa_no2 < 3 ) break ;
			ew->routine_2 ++ ;
		case 2:
			c = u - osa_t1 / 12.0f * 0.1f ;
			if( osa_no2 < 4 ) break ;
			ew->routine_2 ++ ;
		case 3:
			c = u + -0.1f ;
			break ;
		}
	}
	ew->fade.r = ew->fade.g = ew->fade.b = c ;
	if( ew->dir == 4 ){
		/* a side rope, turned by the angle of its row (on z, which that game does not draw) */
		Float rz = osa_rot[osa_ef[s].rot].y ;
		int right = osa_ef[s].wide == 3 ;

		if( !right ){
			ew->acc.x = -ew->spd.x ;
			rz = -rz ;
			ew->obj = obj_stg->obj[ew->id] ;
		} else {
			ew->acc.x = ew->spd.x ;
			ew->obj = obj_stg->obj[ew->id + 3] ;
		}
		ew->work1 |= OBJ_POS ;
		if( ew->timer1 ){
			ew->work1 |= OBJ_ROT_Y ;
			ew->timer1 -- ;
			osa_ang[s].y = rz * nlSin( DEG_ANG( ew->timer1 * 9.0f ) ) ;
		} else {
			osa_01_check_sub( ew, 0, right ) ;
			osa_01_check_sub( ew, 1, right ) ;
		}
	}
}

/*==============================================================*/
/*			Kind 2: fades to a glow as the round starts, gone	*/
/*			with the other look									*/
/*==============================================================*/
static void osa_02_move( PLAYER_WORK *ew )
{
	if( !osa_look2 ){
		switch( ew->routine_0 ){
		case 0:
			if( osa_no1 < 2 ) break ;
			ew->routine_0 ++ ;
			ew->work1 = OBJ_TRNSL ;
			ew->timer0 = 1000 ;
		case 1:
			if( -- ew->timer0 < 0 ) ew->timer0 = 0 ;
			ew->fade.trnsl = ew->timer0 * 0.7f / 1000.0f + 0.3f ;
			if( osa_no1 < 3 ) break ;
			ew->routine_0 ++ ;
		case 2:
			ew->fade.trnsl = 0.3f ;
			break ;
		}
	} else ew->disp_flag = 0 ;
}

/*==============================================================*/
/*			Kind 3: turns on y, hidden by the stage's look		*/
/*==============================================================*/
static void osa_03_move( PLAYER_WORK *ew )
{
	if( ew->dir ){
		if( osa_look2 || osa_no1 == 3 ){
			ew->disp_flag = 0 ;
			return ;
		}
	} else {
		if( !osa_look2 && osa_no1 != 3 ) ew->disp_flag = 0 ;
	}
	ew->timer0 -- ;
	osa_ang[ew->sub_type].y = ew->timer0 / 10.0f ;
}

/*==============================================================*/
/*			Kind 4: a screen that shows its pictures in turn,	*/
/*			shaking for some									*/
/*==============================================================*/
static void osa_04_move( PLAYER_WORK *ew )
{
	const Sint8 *p ;
	Sint16 no ;
	int rd = osa_round > 3 ? 3 : osa_round ;	/* that game's rounds go to 3, and so do the screen's models */

	switch( ew->routine_0 ){
	case 0:
		ew->routine_0 ++ ;
		ew->work2 = osa_round ;
		ew->timer1 = 8 ;
		ew->obj = obj_stg->obj[osa_final ? 82 : rd + 78] ;
	case 1:
		if( ++ ew->timer0 < 120 ) break ;
		ew->routine_0 ++ ;
		ew->timer0 = 0 ;
		ew->obj = obj_stg->obj[83] ;
	case 2:
		if( ++ ew->timer0 < 6 ) break ;
		ew->routine_0 ++ ;
		ew->timer0 = 0 ;
		ew->obj = obj_stg->obj[84] ;
	case 3:
		if( ++ ew->timer0 < 6 ) break ;
		ew->routine_0 ++ ;
		ew->timer0 = 0 ;
		ew->timer1 = 8 ;
		ew->obj = obj_stg->obj[85] ;
	case 4:
		if( ++ ew->timer0 < 120 ) break ;
		ew->routine_0 ++ ;
		ew->timer0 = 12 ;
		ew->obj = obj_stg->obj[32] ;
	case 5:
		if( -- ew->timer0 ) break ;
		if( ++ ew->routine_3 >= 16 ) ew->routine_3 = 0 ;
		p = osa_pic[ew->routine_3] ;
		no = p[0] ;
		if( no == 78 ){
			if( osa_final ) no = 82 ;
			else no += rd ;
		}
		ew->obj = obj_stg->obj[no] ;
		ew->timer0 = p[1] * p[3] ;
		ew->timer1 = p[2] ;
		break ;
	}
	if( osa_round != ew->work2 ){
		ew->routine_0 = 0 ;
		ew->timer0 = 0 ;
	}
	if( ew->timer1 ){
		ew->acc.y = ( ( ew->timer1 & 1 ) * 2 - 1 ) * 10.0f + ew->spd.y ;
		ew->timer1 -- ;
	} else {
		ew->acc.y = ew->spd.y ;
	}
}

/*==============================================================*/
/*			Kind 5: a light of the rig, shown once the other	*/
/*			look's third step's time is up						*/
/*==============================================================*/
static void osa_05_move( PLAYER_WORK *ew )
{
	switch( ew->routine_0 ){
	case 0:
		if( !osa_look2 ){
			ew->disp_flag = 0 ;
			return ;
		}
		ew->routine_0 ++ ;
	case 1:
		ew->disp_flag = 0 ;
		if( osa_no2 < 3 ) break ;
		if( -- ew->timer0 ) break ;
		ew->routine_0 ++ ;
		ew->work1 = OBJ_POS | OBJ_ROT_X ;
		osa_ang[ew->sub_type].x = 160.0f ;
		if( ew->dir ) ew->work1 = 0 ;
	case 2:
		if( osa_no2 < 4 || ew->dir == 0 ) break ;
		ew->routine_0 ++ ;
	case 3:
		break ;
	}
}

/*==============================================================*/
/*			Kind 6: a light that dims as the round starts, its	*/
/*			own model again with the other look					*/
/*==============================================================*/
static void osa_06_move( PLAYER_WORK *ew )
{
	Float c ;

	if( !osa_look2 ){
		switch( ew->routine_0 ){
		case 0:
			ew->routine_0 ++ ;
			ew->timer0 = 1000 ;
			ew->obj = obj_stg->obj[ew->id - 10] ;
		case 1:
			if( osa_no1 < 2 ) break ;
			if( -- ew->timer0 < 0 ) ew->timer0 = 0 ;
			ew->work1 = OBJ_FADE ;
			c = ew->timer0 * 0.5f / 1000.0f + 0.5f ;
			ew->fade.r = ew->fade.g = ew->fade.b = c ;
			if( osa_no1 < 3 ) break ;
			ew->routine_0 ++ ;
			ew->work1 = 0 ;
			ew->obj = obj_stg->obj[ew->id] ;
			break ;
		case 2:
			break ;
		}
	} else {
		ew->work1 = 0 ;
		ew->obj = obj_stg->obj[ew->id] ;
	}
}

/*==============================================================*/
/*			Kind 7: a tower that slides in from its side with	*/
/*			the other look, with its sounds						*/
/*==============================================================*/
static void osa_07_move( PLAYER_WORK *ew )
{
	if( ew->routine_0 ) return ;
	if( !osa_look2 ){
		ew->disp_flag = 0 ;
		return ;
	}
	if( ew->routine_1 == 0 ){
		ew->routine_1 ++ ;
		osa_se( 8, -1, 0 ) ;
	}
	ew->work1 = OBJ_POS ;
	if( osa_no2 < 2 ){
		ew->acc.x = ( ( ew->dir & 1 ) * 2 - 1 ) * ( 50 - osa_t0 ) * 2 + ew->spd.x ;
	} else {
		osa_se( 9, -1, 0 ) ;
		ew->routine_0 ++ ;
		ew->acc.x = ew->spd.x ;
		ew->work1 = 0 ;
	}
}

/*==============================================================*/
/*			Kind 8: the same, then lit by the next steps		*/
/*==============================================================*/
static void osa_08_move( PLAYER_WORK *ew )
{
	Float c ;

	if( !ew->routine_0 ){
		if( !osa_look2 ){
			ew->disp_flag = 0 ;
			return ;
		}
		ew->work1 = OBJ_POS | OBJ_FADE ;
		c = 0.5f ;
		if( osa_no2 < 2 ){
			ew->acc.x = ( ( ew->dir & 1 ) * 2 - 1 ) * ( 50 - osa_t0 ) * 2 + ew->spd.x ;
		} else {
			ew->routine_0 ++ ;
			ew->acc.x = ew->spd.x ;
			ew->work1 = OBJ_FADE ;
		}
	} else {
		switch( ew->routine_1 ){
		case 0:
			c = 0.5f ;
			if( osa_no2 < 3 ) break ;
			ew->routine_1 ++ ;
		case 1:
			c = osa_t1 * 0.5f / 12.0f + 0.5f ;
			if( osa_no2 < 4 ) break ;
			ew->routine_1 ++ ;
		case 2:
		default:
			c = 1.0f ;
			ew->work1 = 0 ;
			break ;
		}
	}
	ew->fade.r = ew->fade.g = ew->fade.b = c ;
}

/*==============================================================*/
/*			Kind 9: a side's face, by its fighter's state, and	*/
/*			its vitality's mark									*/
/*==============================================================*/
static void osa_09_move( PLAYER_WORK *ew )
{
	PLAYER_WORK *w, *em ;
	Sint32 side, k, n, hp, vital ;
	Sint16 no ;

	if( !ew->routine_0 ){
		if( !osa_look2 ){
			ew->disp_flag = 0 ;
			return ;
		}
		if( osa_no2 < 2 ){
			ew->acc.x = ( ( ew->dir & 1 ) * 2 - 1 ) * ( 50 - osa_t0 ) * 2 + ew->spd.x ;
		} else {
			ew->routine_0 ++ ;
			ew->acc.x = ew->spd.x ;
		}
		return ;
	}
	side = ew->timer0 / 6 ;
	k = ew->timer0 / 2 % 3 ;
	w = vs_sys_work.team_w[side][0] ;
	em = vs_sys_work.team_w[1 - side][0] ;
	vital = w ? w->vital_new : 144 ;
	n = 0 ;
	if( ++ ew->timer1 >= 360 ) ew->timer1 = 0 ;
	if( ew->timer1 > 180 ) n = 1 ;
	if( vital < 144 / 4 ) n = 2 ;
	if( em && em->dm_hit_cnt >= 2 ) n = 3 ;
	if( osa_over[side] ) n = 4 ;
	if( ew->timer0 & 1 ){
		no = 12 ;
		if( vital > 0 ){
			hp = ( vital - 1 ) * 9 / 144 ;
			if( hp <= 0 ) hp = 0 ;
			if( hp >= ( 3 - k ) * 3 - 2 ) no = 13 ;
			else if( hp >= ( 2 - k ) * 3 ) no = 14 ;
		}
		if( n == 4 ) ew->disp_flag = 0 ;
	} else {
		no = osa_face[side * 15 + n * 3 + k] ;
	}
	ew->obj = obj_stg->obj[no] ;
}

/*==============================================================*/
/*			Kind 10: a flash, placed and turned by its side,	*/
/*			slides in, then runs through its models				*/
/*==============================================================*/
static void osa_0a_move( PLAYER_WORK *ew )
{
	int d = ew->dir % 6 ;
	const Sint8 *p = osa_mark[d] ;
	int s = ew->sub_type ;
	Float prio ;

	if( ew->dir < 6 ){
		prio = 1.0f ;
		ew->spd = ew->acc = osa_pos_r[d] ;
		osa_ang[s] = osa_turn[p[0]] ;
	} else {
		prio = -1.0f ;
		ew->spd = ew->acc = osa_pos_l[d] ;
		osa_ang[s] = osa_turn[p[1]] ;
	}
	if( !ew->routine_0 ){
		if( !osa_look2 ){
			ew->disp_flag = 0 ;
			return ;
		}
		ew->work1 = OBJ_POS | OBJ_ROT_X | OBJ_ROT_Y | OBJ_ROT_Z ;
		if( osa_no2 < 2 ){
			ew->acc.x = prio * ( 50 - osa_t0 ) * 2 + ew->spd.x ;
		} else {
			ew->routine_0 ++ ;
			ew->work1 |= OBJ_SCALE ;
			ew->scale.x = ew->scale.y = ew->scale.z = 1.0f ;
			ew->routine_3 = s % 8 ;
		}
	} else {
		if( ++ ew->timer0 >= 32 ){
			ew->timer0 = 0 ;
			ew->timer1 = 8 ;
			if( ++ ew->routine_3 >= 8 ) ew->routine_3 = 0 ;
		}
		if( ew->timer1 ){
			if( ( ew->timer1 & 4 ) == 0 ) ew->scale.y = ( ew->timer1 & 1 ) * 0.15f + 0.85f ;
			ew->timer1 -- ;
		}
		ew->obj = obj_stg->obj[ew->id + ew->routine_3] ;
	}
}

/*==============================================================*/
/*			Kind 11: a member's mark, slid in, lit once the		*/
/*			member has fought									*/
/*==============================================================*/
static void osa_0b_move( PLAYER_WORK *ew )
{
	int side = ew->dir / 3 ;

	if( !ew->routine_0 ){
		if( !osa_look2 ){
			ew->disp_flag = 0 ;
			return ;
		}
		if( osa_no2 < 2 ){
			ew->acc.x = ( side * 2 - 1 ) * ( 50 - osa_t0 ) * 2 + ew->spd.x ;
		} else {
			ew->routine_0 ++ ;
			ew->acc.x = ew->spd.x ;
		}
	}
	if( ew->routine_1 == 0 ){
		if( vs_sys_work.ko_cnt[1 - side] > ew->dir % 3 || osa_clr[side] ){
			ew->routine_1 ++ ;
			ew->obj = obj_stg->obj[ew->id + 1] ;
		}
	}
}

/*==============================================================*/
/*			Part no of osa_part, on ew's matrix					*/
/*==============================================================*/
static void osa_0c_pull_sub( PLAYER_WORK *ew, int no )
{
	PLAYER_WORK *nw ;

	if( osa_parts >= OSA_PARTS ) return ;
	if( !( nw = osa_new( ew, LIST_BEHIND, OSA_ROWS + 1 + osa_parts ) ) ) return ;
	osa_parts ++ ;
	nw->id = osa_part[no * 2] ;
	nw->obj = obj_stg->obj[nw->id] ;
	nw->type = osa_part[no * 2 + 1] ;
	nw->timer0 = 0 ;
	nw->work1 = 0 ;
	nw->base_mtx = &ew->obj_mtx ;
}

/*==============================================================*/
/*			Kind 12: a camera, slid in with its parts, that		*/
/*			turns to the fighters as they come near its side	*/
/*==============================================================*/
static void osa_0c_move( PLAYER_WORK *ew )
{
	VEC3 *a = &osa_ang[ew->sub_type] ;

	switch( ew->routine_0 ){
	case 0:
		if( !osa_look2 ){
			ew->disp_flag = 0 ;
			break ;
		}
		ew->routine_0 ++ ;
		ew->work1 = OBJ_POS | OBJ_ROT_X | OBJ_ROT_Y ;
		if( !ew->work2 ){	/* its parts are set once, and stay (they follow it, hidden while it is) */
			ew->work2 = 1 ;
			osa_0c_pull_sub( ew, ew->dir * 2 ) ;
			osa_0c_pull_sub( ew, ew->dir * 2 + 1 ) ;
		}
	case 1:
		if( osa_no2 < 2 ){
			ew->acc.x = ( ( ew->dir & 1 ) * 2 - 1 ) * ( 50 - osa_t0 ) * 2 + ew->spd.x ;
		} else {
			ew->routine_0 ++ ;
			ew->acc.x = ew->spd.x ;
		}
		break ;
	case 2:
		if( !ew->dir ){
			if( osa_px[0] > -160 || osa_px[1] > -160 ){
				if( ew->timer0 != 239 ) ew->timer0 ++ ;
			} else {
				if( ew->timer0 ) ew->timer0 -- ;
			}
			ew->acc.x = osa_tblmove( osa_x12a, 360, ew->timer0, 3 ) ;
			ew->acc.z = osa_tblmove( osa_z12a, 360, ew->timer0, 3 ) ;
			a->x = osa_tblmove( osa_rx12a, 360, ew->timer0, 3 ) ;
			a->y = osa_tblmove( osa_ry12a, 360, ew->timer0, 3 ) ;
		} else {
			if( osa_px[0] < 160 || osa_px[1] < 160 ){
				if( ew->timer0 != 319 ) ew->timer0 ++ ;
			} else {
				if( ew->timer0 ) ew->timer0 -- ;
			}
			ew->acc.x = osa_tblmove( osa_x12b, 480, ew->timer0, 3 ) ;
			ew->acc.z = osa_tblmove( osa_z12b, 480, ew->timer0, 3 ) ;
			a->x = osa_tblmove( osa_rx12b, 480, ew->timer0, 3 ) ;
			a->y = osa_tblmove( osa_ry12b, 480, ew->timer0, 3 ) ;
		}
		break ;
	}
}

/*==============================================================*/
/*			Kind 14: runs through its models					*/
/*==============================================================*/
static void osa_0e_move( PLAYER_WORK *ew )
{
	if( ew->master_w && ew->master_w->routine_0 == 0 ){	/* its camera is not in yet */
		ew->disp_flag = 0 ;
		return ;
	}
	if( ++ ew->timer0 >= 128 ) ew->timer0 = 0 ;
	ew->obj = obj_stg->obj[osa_mdlmove( osa_key14, 128, ew->timer0, 16 ) + ew->id] ;
}

/*==============================================================*/
/*			Kind 13 (a camera's body) is still, while the		*/
/*			camera is not in it is hidden						*/
/*==============================================================*/
static void osa_0d_move( PLAYER_WORK *ew )
{
	if( ew->master_w && ew->master_w->routine_0 == 0 ) ew->disp_flag = 0 ;
}

/*==============================================================*/
/*			Kind 15: brightens as the round starts, lit plain	*/
/*			with the other look									*/
/*==============================================================*/
static void osa_0f_move( PLAYER_WORK *ew )
{
	Float c ;

	if( !osa_look2 ){
		c = 0.5f ;
		ew->work1 = OBJ_FADE ;
		switch( ew->routine_0 ){
		case 0:
			if( osa_no1 < 2 ) break ;
			ew->routine_0 ++ ;
			ew->timer0 = 1000 ;
		case 1:
			if( -- ew->timer0 < 0 ) ew->timer0 = 0 ;
			c = 1.0f - ew->timer0 * 0.5f / 1000.0f ;
			if( osa_no1 < 3 ) break ;
			ew->routine_0 ++ ;
		case 2:
			c = 1.0f ;
			ew->work1 = 0 ;
			break ;
		}
		ew->work1 |= OBJ_POS ;
		ew->fade.r = ew->fade.g = ew->fade.b = c ;
	} else {
		ew->work1 = OBJ_POS ;
	}
}

/*==============================================================*/
/*			A model's frame, by its kind, then its place		*/
/*			and turns in this game's units						*/
/*==============================================================*/
static void osa_main( PLAYER_WORK *ew )
{
	static void ( *kind_tbl[OSA_KINDS] )( PLAYER_WORK *ew ) = {
		osa_00_move, osa_01_move, osa_02_move, osa_03_move, osa_04_move, osa_05_move, osa_06_move, osa_07_move,
		osa_08_move, osa_09_move, osa_0a_move, osa_0b_move, osa_0c_move, osa_0d_move, osa_0e_move, osa_0f_move,
		osa_10_move,
	} ;
	int s = ew->sub_type ;
	Float out = 0.0f ;

	ew->disp_flag = 1 ;
	kind_tbl[ew->type]( ew ) ;
	ew->obj_flag = ew->work1 | OBJ_BRIGHT ;
	if( !ew->obj ) ew->disp_flag = 0 ;
	if( s < OSA_ROWS && osa_ef[s].wide >= 2 ) out = osa_ef[s].wide == 3 ? OSA_RING_OUT : -OSA_RING_OUT ;
	ew->pos.x = ew->acc.x * 10.0f + out ;
	if( ew->type == 12 ) ew->pos.x = stage_layout_x( ew->pos.x, 850.0f, OSA_CAM_OUT ) ;
	ew->pos.y = ew->acc.y * 10.0f ;
	ew->pos.z = ew->acc.z * 10.0f ;
	ew->rot[0] = DEG_ANG( osa_ang[s].x ) ;
	ew->rot[1] = DEG_ANG( osa_ang[s].y ) ;
	ew->rot[2] = DEG_ANG( osa_ang[s].z ) ;
}

/*==============================================================*/
/*	End of File.												*/
/*==============================================================*/
/* "stg_osaka.c" End of File	*/
#endif
