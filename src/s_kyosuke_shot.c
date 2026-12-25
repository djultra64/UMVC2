/* Kyosuke Kagami's shots, a step-by-step port of CvS2's pshl25.c. Each kind keeps CvS2's routines (init, mov, die) and its
   tables; the engine's own work for a CvS2 shot (hit stop, vitality, what a hit does) is done in shot_hit below. The
   animations are in group 23 of his image, and the attack rows come with each frame (cg_flag2), so a shot that changes
   its hit as it goes does so as CvS2's data says. Electricity is additive. The two partners use the normal fighter blend.

   kind 0 pair of Cross Cutters (a pair: no 0 goes up and no 1 down)   kind 1 the Lightning Upper's column
   kind 2 the cutter thrown from the air                               kind 3 and 4 the two figures of the level 3 hyper
   kind 5 the Super Lightning Upper's pillar                           kind 6 the Double Genei Kick's air shot
   kind 7 one crescent of the Super Cross Cutter's fan (no 0 to 5) */
#if defined(HOST_PORT) && defined(TARGET_DC)
#include "player.h"
#include "pl_char.h"
#include "hit_work.h"
#include "kyosuke_def.h"

/* the shot's own work, in obj_flag and after (tlocal is cleared by the hit code) */
typedef struct KYO_SHOT_W {
	Uint8	no;			/* CvS2's type0: which one of the pair or of the fan */
	Uint8	dir;		/* CvS2's dir: the picture of the turn it shows now */
	Uint8	utimer;		/* the pause between the hits of a pillar */
	Uint8	pad;		/* 1 once it is no longer counted among his shots */
	Sint8	hits;		/* the blows a pillar or the kick shot still gives (CvS2's damage_new) */
	Uint8	finished;	/* partner landed the joint strike and can leave independently */
} KYO_SHOT_W;
#define	SH_LW( w )	( ( KYO_SHOT_W * )&( w )->obj_flag )

static void shot_main( PLAYER_WORK *ew );
static void shot_ers( PLAYER_WORK *ew );
static void shot_die( PLAYER_WORK *ew );

/* by strength: the cutter in the air, and the Double Genei Kick's shot, as CvS2's air_spd_tbl and kick_spd_tbl */
static const Sint32 air_spd_tbl[3][2] = { { 0x10000, -0x10000 }, { 0x14000, -0x14000 }, { 0x18000, -0x18000 } } ;

/* CvS2's frame turns of the Cross Cutter's arc, 48 steps (up one, down the other) */
static const Uint8 up_tbl[48] = {
	32, 32, 32, 32, 32, 32, 32, 32, 33, 33, 33, 33, 34, 34, 34, 34,
	35, 35, 35, 35, 36, 36, 36, 36, 36, 36, 36, 36, 37, 37, 37, 37,
	38, 38, 38, 38, 39, 39, 39, 39, 40, 40, 40, 40, 40, 40, 40, 40
} ;
static const Uint8 down_tbl[48] = {
	40, 40, 40, 40, 40, 40, 40, 40, 39, 39, 39, 39, 38, 38, 38, 38,
	37, 37, 37, 37, 36, 36, 36, 36, 36, 36, 36, 36, 35, 35, 35, 35,
	34, 34, 34, 34, 33, 33, 33, 33, 32, 32, 32, 32, 32, 32, 32, 32
} ;

/* the fan's turns: the six tables CvS2 uses (ang0 = 3 = 2 = 1, ang4, ang5 = 6 = 7 = 8), 32 steps */
static const Uint8 ang_up[32] = {
	32, 32, 32, 32, 33, 33, 33, 33, 34, 34, 34, 35, 35, 36, 36, 36,
	36, 36, 36, 36, 37, 37, 38, 38, 39, 39, 39, 39, 38, 38, 37, 36
} ;
static const Uint8 ang_mid[32] = {
	36, 36, 36, 36, 36, 36, 36, 36, 36, 36, 36, 36, 36, 36, 36, 36,
	36, 36, 36, 36, 36, 36, 36, 36, 36, 36, 36, 36, 36, 36, 36, 36
} ;
static const Uint8 ang_down[32] = {
	40, 40, 40, 40, 39, 39, 39, 39, 38, 38, 38, 37, 37, 36, 36, 36,
	36, 36, 36, 36, 35, 35, 34, 34, 33, 33, 33, 33, 34, 34, 35, 36
} ;
/* which table the fan's piece no uses, by strength (CvS2's switch of pshl25_07_mov0) */
static const Uint8 *const fan_ang[3][6] = {
	{ ang_up, ang_up, ang_down, ang_down, 0, 0 },
	{ ang_up, ang_up, ang_mid, ang_down, ang_down, 0 },
	{ ang_up, ang_up, ang_up, ang_down, ang_down, ang_down }
} ;
/* the fan's speeds across and up, and its gravity (CvS2 spd0, spd1 and spd2 tables) */
static const Sint32 fan_y[3][6][2] = {
	{ { 0x60000, -0x6000 }, { 0x20000, -0x2000 }, { -0x20000, 0x2000 }, { -0x60000, 0x6000 }, { 0, 0 }, { 0, 0 } },
	{ { 0x60000, -0x6000 }, { 0x30000, -0x3000 }, { 0, 0 }, { -0x30000, 0x3000 }, { -0x60000, 0x6000 }, { 0, 0 } },
	{ { 0x60000, -0x6000 }, { 0x40000, -0x4000 }, { 0x20000, -0x2000 }, { -0x20000, 0x2000 }, { -0x40000, 0x4000 }, { -0x60000, 0x6000 } }
} ;
static const Sint32 fan_x[3] = { 0x20000, 0x30000, 0x40000 } ;
/* CvS2's step in x of the second figure's blows, by cg_prm (pos_tbl of pshl25_04_01) */
static const Sint16 fig_pos[13] = { 0, 3, 4, 15, -15, -22, -19, -2, -11, -5, 26, 8, 16 } ;

/* which way he faces as a sign: the master's, not the shot's (the two figures face him) */
static Float mside( PLAYER_WORK *pl_w, Float v )
{
	return pl_w->disp_dir ? v : -v ;
}

/* the way across the shot faces */
static Float side( PLAYER_WORK *ew, Float v )
{
	return ew->disp_dir ? v : -v ;
}

/****************************************************************/
/*			CvS2's pshl25_set: a shot, and the count of his		*/
/*			shots; the Cross Cutter's pair is two of them		*/
/****************************************************************/
static PLAYER_WORK *shot_new( PLAYER_WORK *pl_w, Uint8 kind, Uint8 no )
{
	PLAYER_WORK *ew ;

	if( !( ew = work_get( 0, CHAIN_SHL, LIST_TOP ) ) ) return 0 ;
	SH_LW( ew )->no = no ;
	SH_LW( ew )->dir = 0 ;
	SH_LW( ew )->utimer = 0 ;
	SH_LW( ew )->pad = 0 ;
	SH_LW( ew )->finished = 0 ;
	ew->jmp_addr = shot_main ;
	ew->type = kind ;
	ew->master_w = pl_w ;
	ew->pl_type = pl_w->pl_type ;
	ew->ef_no = 0 ;
	ew->routine_0 = ew->routine_1 = ew->routine_2 = ew->routine_3 = 0 ;
	ew->atck_level = KY_LW( pl_w )->lvl ;
	KY_LW( pl_w )->shl_cnt ++ ;
	return ew ;
}

void *kyosuke_shot_set( PLAYER_WORK *pl_w, Uint8 kind, Uint8 no )
{
	PLAYER_WORK *ew ;

	if( kind == KY_SHOT_CUTTER ){
		/* the pair: the second one is the one that goes down */
		ew = shot_new( pl_w, kind, 0 ) ;
		if( ew ){
			KY_LW( pl_w )->upper_flag = 1 ;
			shot_new( pl_w, kind, 1 ) ;
		}
		return ew ;
	}
	return shot_new( pl_w, kind, no ) ;
}

/* his shots out, counted from the works themselves: the counter of a purged work can't block him for good */
int kyosuke_shot_count( PLAYER_WORK *pl_w )
{
	PLAYER_WORK *ew ;
	int n = 0 ;

	if( !KY_LW( pl_w )->shl_cnt ) return 0 ;
	for( ew = Work_chain_top[CHAIN_SHL] ; ew ; ew = ew->work_next ){
		if( ew->jmp_addr == shot_main && ew->master_w == pl_w && ew->routine_0 < 3 && !SH_LW( ew )->pad ) n ++ ;
	}
	KY_LW( pl_w )->shl_cnt = ( Uint8 )n ;
	if( !n ) KY_LW( pl_w )->upper_flag = 0 ;
	return n ;
}

/* a shot is no longer out (CvS2's w->pl_shl_cnt-- of each die0), once */
static void shot_gone( PLAYER_WORK *ew )
{
	PLAYER_WORK *pl_w = ew->master_w ;

	if( SH_LW( ew )->pad ) return ;
	SH_LW( ew )->pad = 1 ;
	if( pl_w && KY_LW( pl_w )->shl_cnt ) KY_LW( pl_w )->shl_cnt -- ;
}

/*==============================================================*/
/*			What the engine does for a CvS2 shot				*/
/*==============================================================*/
/* the attack row of the animation's frame, re-armed whenever it changes (a frame with none is the gap between hits) */
static void shot_row( PLAYER_WORK *ew )
{
	if( ew->cg_flag2 != ew->atck_no ){
		ew->atck_no = ew->cg_flag2 ;
		HIT_RESET( ew ) ;
	}
}

/* CvS2's pshl_hit_stop_ck: 1 while the shot waits out the hit stop of its blow */
static int shot_hit_stop( PLAYER_WORK *ew )
{
	if( ew->hit_stop ){
		ew->hit_stop -- ;
		return 1 ;
	}
	return 0 ;
}

/* the picture and the animation CvS2's shell_char_set starts */
static void shell_set( PLAYER_WORK *ew, Uint8 no )
{
	pl_char_set( ew, 23, no ) ;
}

/* the work, as CvS2's _int functions set it up: his drawing, his colour, added to the picture behind */
static void shot_work_set( PLAYER_WORK *ew, int clash )
{
	PLAYER_WORK *pl_w = ew->master_w ;

	CHAR_PART_COPY( ew, pl_w ) ;
	ew->disp_flag = 1 ;
	ew->pl_no = pl_w->pl_no ;
	ew->pl_type = pl_w->pl_type ;
	ew->scale = pl_w->scale ;
	ew->work_no = pl_w->work_no ;
	ew->col_cnt = pl_w->col_cnt ;
	ew->prio = 11 ;
	ew->size_top = ew->size_bottom = 32 ;
	ew->size_front = ew->size_back = 36 ;
	ew->unk_114[0] = ew->type != KY_SHOT_FIG3 && ew->type != KY_SHOT_FIG4 ;
	ew->disp_dir = pl_w->disp_dir ;
	ew->acc.x = ew->acc.y = ew->spd.x = ew->spd.y = 0.0f ;
	ew->atck_flag = HIT_ON | HIT_SHOT ;
	/* only the shots CvS2 lets other shots meet (shell_vs_refrect) are struck */
	ew->dm_flag = clash ? ( HIT_ON | HIT_SHOT ) : 0 ;
	ew->atck_no = 0 ;
	ew->hit_stop = 0 ;
}

static void shot_restart( PLAYER_WORK *ew )
{
	ew->routine_1 = ew->routine_2 = ew->routine_3 = 0 ;
}

/* CvS2's "routine_0 ++ ; routine_1 = 0..." : on to its end */
static void shot_to_die( PLAYER_WORK *ew )
{
	ew->routine_0 = 2 ;
	shot_restart( ew ) ;
}

/* a shot has hit, been guarded or struck: 1 when it has (the hit's flags are taken) */
static int shot_hit( PLAYER_WORK *ew )
{
	if( ew->hit_flag || ew->hit_box_no ){
		/* he knows his shot landed (CvS2's shl_hit_flag): the follow-ups wait for it */
		if( ( ew->hit_flag & HR_HIT ) && !( ew->hit_flag & HR_GUARD ) ) KY_LW( ew->master_w )->hit_seen = 1 ;
		ew->hit_box_no = 0 ;
		return 1 ;
	}
	return 0 ;
}

/* a work that was thrown by another fighter's work, or whose master is gone, is gone itself (the head of every _move) */
static int shot_orphan( PLAYER_WORK *ew )
{
	PLAYER_WORK *w = ew->master_w ;

	return !w || !w->be_flag || w->pl_type != PL_KYOSUKE || w->pl_type != ew->pl_type ;
}

static void shot_free( PLAYER_WORK *ew )
{
	shot_gone( ew ) ;
	ew->disp_flag = 0 ;
	ew->unk_114[0] = 0 ;
	Push_work( ew ) ;
}

/* the shot is placed on the floor under its master, y of a piece that slides along it */
static Float floor_y( PLAYER_WORK *w )
{
	return w->ground_y + DOT_Y( 64.0f ) * w->scale.y ;
}

/*==============================================================*/
/*			Kind 0: the Cross Cutter, by step					*/
/*==============================================================*/
static void k0_int( PLAYER_WORK *ew )
{
	PLAYER_WORK *w = ew->master_w ;
	static const Sint32 rx[3] = { 0x18000, 0x28000, 0x38000 }, ry[3] = { 0x5a000, 0x54000, 0x48000 }, rg[3] = { -0x5600, -0x5700, -0x5800 } ;
	static const Uint8 t0[3] = { 2, 4, 6 }, t1[3] = { 8, 12, 14 } ;
	int lv = ew->atck_level > 2 ? 2 : ew->atck_level ;

	ew->routine_0 ++ ;
	shot_work_set( ew, 1 ) ;
	ew->pos.x = w->pos.x + mside( w, DOT_X( 72.0f ) * w->scale.x ) ;
	ew->pos.y = w->pos.y + DOT_Y( 64.0f ) * w->scale.y ;
	ew->scale.x *= 0.6f ;
	ew->scale.y *= 0.6f ;
	ew->dir = 32 ;
	shell_set( ew, ew->dir ) ;
	if( SH_LW( ew )->no ) shell_set( ew, 40 ) ;
	ew->timer0 = t0[lv] ;
	ew->timer1 = t1[lv] ;
	ew->spd.x = side( ew, KY_X( rx[lv] ) ) ;
	ew->spd.y = KY_Y( ry[lv] ) ;
	ew->acc.y = KY_Y( rg[lv] ) ;
	if( SH_LW( ew )->no ){
		ew->spd.y = -ew->spd.y ;
		ew->acc.y = -ew->acc.y ;
	}
	SH_LW( ew )->dir = SH_LW( ew )->no ? 40 : 32 ;
	shot_row( ew ) ;
}

/* CvS2: the picture follows its table by time; it changes when the table's next entry is not the one shown */
static void turn_set( PLAYER_WORK *ew, const Uint8 *tbl, int n, Uint8 base )
{
	if( ew->timer1 >= n ) ew->timer1 = n - 1 ;
	if( tbl[ew->timer1 ++] != SH_LW( ew )->dir ){
		SH_LW( ew )->dir = tbl[ew->timer1] ;
		shell_set( ew, ( Uint8 )( SH_LW( ew )->dir - 32 + base ) ) ;
	}
}

/* to the flat piece along the floor: the piece's picture is the animation of its strength */
static void k0_floor( PLAYER_WORK *ew )
{
	PLAYER_WORK *w = ew->master_w ;

	ew->routine_3 ++ ;
	ew->scale = w->scale ;
	ew->pos.y = floor_y( w ) ;
	ew->spd.x = side( ew, KY_X( 0x70000 ) ) ;
	ew->spd.y = ew->acc.y = 0.0f ;
	shell_set( ew, ew->atck_level > 2 ? 2 : ew->atck_level ) ;
}

static void k0_mov0( PLAYER_WORK *ew )
{
	PLAYER_WORK *w = ew->master_w ;

	ew->pos.x += ew->spd.x ;
	ew->pos.y += ew->spd.y ;
	ew->spd.y += ew->acc.y ;
	if( !SH_LW( ew )->no ) turn_set( ew, up_tbl, 48, 32 ) ;
	else turn_set( ew, down_tbl, 48, 32 ) ;
	if( !SH_LW( ew )->no ){
		if( ew->pos.y > floor_y( w ) ) return ;
		k0_floor( ew ) ;
	} else {
		if( ew->pos.y < floor_y( w ) ) return ;
		/* the one that went down: if the one that went up is still out it ends here, else it slides on */
		if( !KY_LW( w )->upper_flag ) k0_floor( ew ) ;
		else {
			shot_to_die( ew ) ;
		}
	}
}

static void k0_mov1( PLAYER_WORK *ew )
{
	ew->pos.x += ew->spd.x ;
	if( -- ew->timer0 == 0 ){
		ew->routine_3 ++ ;
		ew->timer0 = 6 ;
	}
}

static void k0_mov2( PLAYER_WORK *ew )
{
	ew->pos.x += ew->spd.x ;
	ew->scale.x -= 0.1f ;
	ew->scale.y -= 0.1f ;
	if( -- ew->timer0 == 0 ) shot_to_die( ew ) ;
}

static void k0_mov( PLAYER_WORK *ew )
{
	static void ( *tbl[] )( PLAYER_WORK *ew ) = { k0_mov0, k0_mov1, k0_mov2 } ;

	if( shot_hit_stop( ew ) ) return ;
	tbl[ew->routine_3]( ew ) ;
	if( ew->routine_0 != 1 ) return ;
	if( !scr_in_x_ck( ew ) ){
		shot_to_die( ew ) ;
		return ;
	}
	pl_char_move( ew ) ;
}

/* the hit of a cutter (CvS2's die0 to die2): its burst where it hit, or it shrinks on when it left the screen */
static void k0_die( PLAYER_WORK *ew )
{
	PLAYER_WORK *w = ew->master_w ;

	switch( ew->routine_1 ){
	case 0 :
		ew->routine_1 ++ ;
		if( !SH_LW( ew )->no ) KY_LW( w )->upper_flag = 0 ;
		shot_gone( ew ) ;
		if( ew->hit_flag ){
			ew->routine_1 = 2 ;
			ew->atck_flag = 0 ;
			ew->spd.x = ew->spd.y = ew->acc.y = 0.0f ;
			ew->scale = w->scale ;
			shell_set( ew, KY_SHOT_BURST ) ;
		} else {
			ew->timer0 = 4 ;
			ew->pos.x += ew->spd.x ;
		}
		break ;
	case 1 :	/* shrinking for its time */
		pl_char_move( ew ) ;
		ew->scale.x -= 0.1f ;
		ew->scale.y -= 0.1f ;
		if( -- ew->timer0 == 0 ){
			ew->routine_0 ++ ;
			ew->routine_1 = 0 ;
		}
		ew->pos.x += ew->spd.x ;
		break ;
	default :	/* the burst, to its end */
		if( pl_char_move( ew ) < 0 ){
			ew->routine_0 ++ ;
			ew->routine_1 = 0 ;
		}
		break ;
	}
}

/*==============================================================*/
/*			Kind 1: the rising column							*/
/*==============================================================*/
static void k1_int( PLAYER_WORK *ew )
{
	PLAYER_WORK *w = ew->master_w ;
	int lv = ew->atck_level > 2 ? 2 : ew->atck_level ;

	ew->routine_0 ++ ;
	shot_work_set( ew, 0 ) ;
	ew->pos.x = w->pos.x + mside( w, DOT_X( 64.0f + 16.0f * lv ) * w->scale.x ) ;
	ew->pos.y = w->pos.y ;
	shell_set( ew, ( Uint8 )( KY_SHOT_UPPER + lv ) ) ;
	shot_row( ew ) ;
}

/* it ends with its animation, or at the screen's edge: no hit stops it */
static void k1_mov( PLAYER_WORK *ew )
{
	if( shot_hit_stop( ew ) ) return ;
	if( !scr_in_x_ck( ew ) || pl_char_move( ew ) < 0 ) shot_to_die( ew ) ;
	else if( !ew->atck_no ){
		/* Guard checks use the previous tick's attack list. Signal the wind-up
		   without a hit box, then keep the first active row for the single hit. */
		if( ew->cg_flag2 ) shot_row( ew ) ;
		else ew->cg_atck_flag |= CG_ATCK_ON ;
	}
}

/* every single-hit shot's die: the hit sets this, and it plays its animation to the end */
static void k1_die( PLAYER_WORK *ew )
{
	if( !ew->routine_1 ){
		ew->routine_1 ++ ;
		shot_gone( ew ) ;
		pl_char_move( ew ) ;
	} else if( pl_char_move( ew ) < 0 ){
		ew->routine_0 ++ ;
		ew->routine_1 = 0 ;
	}
}

/*==============================================================*/
/*			Kind 2: the cutter thrown from the air				*/
/*==============================================================*/
static void k2_int( PLAYER_WORK *ew )
{
	PLAYER_WORK *w = ew->master_w ;
	int lv = ew->atck_level > 2 ? 2 : ew->atck_level ;

	ew->routine_0 ++ ;
	shot_work_set( ew, 0 ) ;
	shell_set( ew, ( Uint8 )( KY_SHOT_CUTTER_AIR + lv ) ) ;
	ew->pos = w->pos ;
	ew->spd.x = side( ew, KY_X( air_spd_tbl[lv][0] ) ) ;
	ew->spd.y = KY_Y( air_spd_tbl[lv][1] ) ;
	shot_row( ew ) ;
}

static void k2_mov( PLAYER_WORK *ew )
{
	PLAYER_WORK *w = ew->master_w ;

	if( shot_hit_stop( ew ) ) return ;
	ew->pos.x += ew->spd.x ;
	ew->pos.y += ew->spd.y ;
	/* till the floor, the screen's edge or its animation's end */
	if( ew->pos.y >= w->ground_y && scr_in_x_ck( ew ) && pl_char_move( ew ) >= 0 ) return ;
	shot_to_die( ew ) ;
}

/*==============================================================*/
/* The partners play their own frame streams. Test an active attack until it
   connects, once per contact, even when both partners hit on the same tick.
   They cannot hit the other team members or collide with a projectile. */
static void fig_blow( PLAYER_WORK *ew )
{
	if( !ew->cg_flag2 ){
		ew->atck_no = 0 ;
		return ;
	}
	if( ew->atck_no || SH_LW( ew )->finished ) return ;
	if( !kyosuke_figure_hit( ew ) ) return ;
	ew->atck_no = ew->cg_flag2 ;
	if( ew->cg_rival == 12 || ew->cg_rival == 15 ) SH_LW( ew )->finished = 1 ;
}

/* Both approach the same fixed middle used by the throw, independently of the
   moving camera. The two sets of pictures face opposite ways in the source. */
static void figure_enter( PLAYER_WORK *ew )
{
	PLAYER_WORK *w = ew->master_w ;
	Float x = ew->type == KY_SHOT_FIG3 ? 144.0f + 16.0f * ew->timer0 : -64.0f - 10.0f * ew->timer0 ;

	ew->pos.x = KY_LW( w )->mid + mside( w, DOT_X( x ) * w->scale.x ) ;
}

static void figure_init( PLAYER_WORK *ew )
{
	PLAYER_WORK *w = ew->master_w ;
	int far_side = ew->type == KY_SHOT_FIG3 ;

	ew->routine_0 ++ ;
	shot_work_set( ew, 0 ) ;
	ew->atck_flag = 0 ;
	ew->pos.y = w->ground_y ;
	ew->disp_dir = w->disp_dir ^ 1 ;
	ew->timer0 = far_side ? 26 : 40 ;
	figure_enter( ew ) ;
	shell_set( ew, far_side ? 14 : 13 ) ;
}

static void figure_approach( PLAYER_WORK *ew )
{
	ew->timer0 -- ;
	figure_enter( ew ) ;
	if( !ew->timer0 ){
		ew->routine_3 ++ ;
		pl_char_move( ew ) ;
	}
}

static void k3_01( PLAYER_WORK *ew )
{
	pl_char_move( ew ) ;
	fig_blow( ew ) ;
	if( ew->cg_type ){
		ew->routine_3 ++ ;
		ew->spd.x = side( ew, KY_X( 0x10000 ) ) ;
		ew->timer0 = 3 ;
		ew->cg_type = 0 ;
	}
}

/* on a little, three times */
static void k3_02( PLAYER_WORK *ew )
{
	KYO_LOCAL_W *lw = KY_LW( ew->master_w ) ;

	pl_char_move( ew ) ;
	ew->pos.x += ew->spd.x ;
	lw->x0 = ew->pos.x + side( ew, DOT_X( 64.0f ) * ew->scale.x ) ;
	fig_blow( ew ) ;
	if( ew->cg_type ){
		ew->cg_type = 0 ;
		if( -- ew->timer0 == 0 ){
			ew->routine_3 ++ ;
			ew->spd.x = side( ew, -KY_X( 0x40000 ) ) ;
			lw->x0 = lw->mid ;
			shell_set( ew, 15 ) ;
		}
	}
}

/* The original holds its recovery poses for the cinematic. In this game
   control resumes on landing. Play every pose while clearing the fighters. */
static void figure_recover( PLAYER_WORK *ew, Sint8 end )
{
	int far_side = ew->type == KY_SHOT_FIG3 ;

	fig_blow( ew ) ;
	if( SH_LW( ew )->finished && !ew->cg_flag2 ){
		if( ew->cg_ctr > 4 ) ew->cg_ctr = 4 ;
		ew->pos.x += side( ew, DOT_X( far_side ? -4.0f : 4.0f ) ) ;
	}
	if( end < 0 ){
		ew->routine_3 ++ ;
		ew->timer0 = 30 ;
		ew->spd.x = side( ew, DOT_X( far_side ? -8.0f : 8.0f ) ) ;
	}
}

static void k3_03( PLAYER_WORK *ew )
{
	Sint8 end = pl_char_move( ew ) ;

	if( ew->cg_type ) ew->pos.x += ew->spd.x ;
	figure_recover( ew, end ) ;
}

/* its blows: moved at its frames by CvS2's table */
static void k4_01( PLAYER_WORK *ew )
{
	Sint8 end = pl_char_move( ew ) ;

	if( ew->cg_prm > 0 && ew->cg_prm < 13 ){
		ew->pos.x += side( ew, -DOT_X( ( Float )fig_pos[ew->cg_prm] ) ) ;
		ew->cg_prm = 0 ;
	}
	figure_recover( ew, end ) ;
}

static void figure_exit( PLAYER_WORK *ew )
{
	ew->pos.x += ew->spd.x ;
	if( -- ew->timer0 == 0 ) ew->routine_0 = 3 ;
}

/* Finish the retreat after the joint strike. Interrupting the throw earlier
   removes the partners immediately, including during a looping attack. */
static void kyosuke_figure_move( PLAYER_WORK *ew )
{
	static void ( *t3[] )( PLAYER_WORK *ew ) = { figure_approach, k3_01, k3_02, k3_03, figure_exit } ;
	static void ( *t4[] )( PLAYER_WORK *ew ) = { figure_approach, k4_01, figure_exit } ;
	PLAYER_WORK *w = ew->master_w ;

	if( SH_LW( ew )->finished && w->act_st == N_SUPER && w->hit_stop ) return ;
	if( !SH_LW( ew )->finished && ( w->pl_sp_type != KY_SP_GRAB || w->routine_1 != PL_NORM ||
		w->act_st != N_SUPER || !w->catch_w || w->catch_w->catch_w != w || w->catch_w->catch_type ) ){
		ew->routine_0 = 3 ;
	} else if( ew->type == KY_SHOT_FIG3 && ew->routine_3 < 5 ) t3[ew->routine_3]( ew ) ;
	else if( ew->type == KY_SHOT_FIG4 && ew->routine_3 < 3 ) t4[ew->routine_3]( ew ) ;
	if( ew->routine_0 != 1 ){
		ew->disp_flag = 0 ;
		ew->routine_0 = 3 ;
	}
}

/*==============================================================*/
/*			Kind 5: the Super Lightning Upper's pillar			*/
/*==============================================================*/
static void k5_int( PLAYER_WORK *ew )
{
	PLAYER_WORK *w = ew->master_w ;
	int lv = ew->atck_level > 2 ? 2 : ew->atck_level ;
	static const Uint8 t[3] = { 40, 60, 80 } ;

	ew->routine_0 ++ ;
	shot_work_set( ew, 0 ) ;
	SH_LW( ew )->hits = ( Sint8 )( lv * 2 + 3 ) ;		/* the blows it gives before it is spent */
	shell_set( ew, ( Uint8 )( KY_SHOT_PILLAR + lv ) ) ;
	ew->timer0 = t[lv] ;
	ew->pos.x = w->pos.x + mside( w, DOT_X( 80.0f ) * w->scale.x ) ;
	ew->pos.y = w->pos.y ;
	shot_row( ew ) ;
}

/* a blow of a shot of many (kinds 5 and 6): the shot is spent after its last (CvS2's damage_new counts them down to 0), else a pause and it hits again */
/* the knock-back steps of a column's blow: none, so the opponent stays in it for the next (CvS2's pillar holds him) */
static Sint8 pillar_step[1] = { -1 } ;

static int multi_hit( PLAYER_WORK *ew )
{
	if( ew->routine_1 ) return 0 ;		/* in the pause the last blow's flags stay up: they are not a new blow */
	if( !shot_hit( ew ) ) return 0 ;
	if( ew->type == KY_SHOT_SPILLAR && ew->master_w->target_w && ew->master_w->target_w->act_st == N_DAMAGE )
		ew->master_w->target_w->step_adrs = pillar_step ;
	if( -- SH_LW( ew )->hits <= 0 ){
		shot_to_die( ew ) ;
		return 1 ;
	}
	ew->routine_1 = 1 ;
	ew->routine_2 = 0 ;
	ew->atck_flag = 0 ;
	return 1 ;
}

static void k5_mov( PLAYER_WORK *ew )
{
	PLAYER_WORK *w = ew->master_w ;

	if( shot_hit_stop( ew ) ) return ;
	if( ew->routine_1 ){	/* between two blows: it shows its picture, then is ready again */
		if( ew->routine_2 == 0 ){
			ew->routine_2 ++ ;
			SH_LW( ew )->utimer = 8 ;
			pl_char_move( ew ) ;
		} else if( -- SH_LW( ew )->utimer == 0 ){
			ew->atck_flag = HIT_ON | HIT_SHOT ;
			ew->routine_1 = ew->routine_2 = ew->routine_3 = 0 ;
			ew->atck_no = 0 ;
			shot_row( ew ) ;
		}
		return ;
	}
	if( !scr_in_x_ck( ew ) ){
		shot_to_die( ew ) ;
		return ;
	}
	pl_char_move( ew ) ;
	shot_row( ew ) ;		/* its first frames have no blow: the row is the frame's, once it shows one */
	/* it ends with its time, or when he is in the air (his super jump) */
	if( -- ew->timer0 != 0 && w->pl_stance != STANCE_AIR ) return ;
	shot_to_die( ew ) ;
}

static void k5_die( PLAYER_WORK *ew )
{
	if( !ew->routine_1 ){
		ew->routine_1 ++ ;
		shot_gone( ew ) ;
		ew->atck_flag = 0 ;
		shell_set( ew, KY_SHOT_PILLAR_END ) ;
	} else if( pl_char_move( ew ) < 0 ){
		ew->routine_0 ++ ;
		ew->routine_1 = 0 ;
	}
}

/*==============================================================*/
/*			Kind 6: the Double Genei Kick's shot				*/
/*==============================================================*/
static void k6_int( PLAYER_WORK *ew )
{
	PLAYER_WORK *w = ew->master_w ;
	int lv = ew->atck_level > 2 ? 2 : ew->atck_level ;

	ew->routine_0 ++ ;
	shot_work_set( ew, 0 ) ;
	SH_LW( ew )->hits = ( Sint8 )( lv + 3 ) ;
	shell_set( ew, ( Uint8 )( KY_SHOT_KICK + lv ) ) ;
	ew->pos = w->pos ;
	ew->spd.x = side( ew, KY_X( air_spd_tbl[lv][0] ) ) ;
	ew->spd.y = KY_Y( air_spd_tbl[lv][1] ) ;
	shot_row( ew ) ;
}

static void k6_mov( PLAYER_WORK *ew )
{
	PLAYER_WORK *w = ew->master_w ;

	if( shot_hit_stop( ew ) ) return ;
	if( ew->routine_1 ){
		if( ew->routine_2 == 0 ){
			ew->routine_2 ++ ;
			SH_LW( ew )->utimer = 2 ;
			pl_char_move( ew ) ;
		} else if( -- SH_LW( ew )->utimer == 0 ){
			ew->atck_flag = HIT_ON | HIT_SHOT ;
			ew->routine_1 = ew->routine_2 = ew->routine_3 = 0 ;
			ew->atck_no = SH_LW( ew )->hits == 1 ? ( Uint8 )ew->cg_rival : ew->cg_flag2 ;
			HIT_RESET( ew ) ;
		}
		return ;
	}
	ew->pos.x += ew->spd.x ;
	ew->pos.y += ew->spd.y ;
	/* till the floor, the screen's edge or its animation's end */
	if( ew->pos.y >= w->ground_y && scr_in_x_ck( ew ) && pl_char_move( ew ) >= 0 ) return ;
	shot_to_die( ew ) ;
}

/*==============================================================*/
/*			Kind 7: a crescent of the Super Cross Cutter's fan	*/
/*==============================================================*/
static void k7_int( PLAYER_WORK *ew )
{
	PLAYER_WORK *w = ew->master_w ;
	int lv = ew->atck_level > 2 ? 2 : ew->atck_level, no = SH_LW( ew )->no ;

	if( no > 5 ) no = 5 ;
	ew->routine_0 ++ ;
	shot_work_set( ew, 1 ) ;
	ew->scale.x *= 0.6f ;
	ew->scale.y *= 0.6f ;
	ew->spd.y = KY_Y( fan_y[lv][no][0] ) ;
	ew->acc.y = KY_Y( fan_y[lv][no][1] ) ;
	ew->spd.x = side( ew, KY_X( fan_x[lv] ) ) ;
	ew->pos.x = w->pos.x + mside( w, DOT_X( 72.0f ) * w->scale.x ) ;
	ew->pos.y = w->pos.y + DOT_Y( 64.0f ) * w->scale.y ;
	ew->timer0 = 31 ;
	ew->timer1 = 0 ;
	/* the picture of its first turn, from its own box set (the hyper level's) */
	SH_LW( ew )->dir = fan_ang[lv][no][0] ;
	shell_set( ew, ( Uint8 )( KY_SHOT_SPIN_LV + lv * 9 + SH_LW( ew )->dir - 32 ) ) ;
	shot_row( ew ) ;
}

static void k7_mov0( PLAYER_WORK *ew )
{
	PLAYER_WORK *w = ew->master_w ;
	int lv = ew->atck_level > 2 ? 2 : ew->atck_level, no = SH_LW( ew )->no > 5 ? 5 : SH_LW( ew )->no ;
	const Uint8 *tbl = fan_ang[lv][no] ;

	ew->pos.x += ew->spd.x ;
	ew->pos.y += ew->spd.y ;
	ew->spd.y += ew->acc.y ;
	if( tbl ) turn_set( ew, tbl, 32, ( Uint8 )( KY_SHOT_SPIN_LV + lv * 9 ) ) ;
	if( -- ew->timer0 == 0 ){
		/* it comes down to the floor, and slides along it for ten frames */
		ew->routine_3 ++ ;
		ew->scale = w->scale ;
		ew->timer0 = 10 ;
		ew->pos.y = floor_y( w ) ;
		ew->spd.x = side( ew, KY_X( 0x70000 ) ) ;
		ew->spd.y = ew->acc.y = 0.0f ;
		shell_set( ew, ( Uint8 )( KY_SHOT_FLAT + lv ) ) ;
	}
}

static void k7_mov( PLAYER_WORK *ew )
{
	static void ( *tbl[] )( PLAYER_WORK *ew ) = { k7_mov0, k0_mov1, k0_mov2 } ;

	if( shot_hit_stop( ew ) ) return ;
	tbl[ew->routine_3]( ew ) ;
	if( ew->routine_0 != 1 ) return ;
	if( !scr_in_x_ck( ew ) ){
		shot_to_die( ew ) ;
		return ;
	}
	pl_char_move( ew ) ;
	shot_row( ew ) ;
}

/*==============================================================*/
/*			The step of each kind								*/
/*==============================================================*/
static void shot_mov( PLAYER_WORK *ew )
{
	switch( ew->type ){
	case KY_SHOT_CUTTER :
		if( shot_hit( ew ) ) shot_to_die( ew ) ;
		else {
			k0_mov( ew ) ;
			shot_row( ew ) ;
		}
		break ;
	case KY_SHOT_RISE :
		if( shot_hit( ew ) ) ew->atck_flag = 0 ;		/* the column goes on and hits once */
		k1_mov( ew ) ;
		break ;
	case KY_SHOT_JCUTTER :
		if( shot_hit( ew ) ) shot_to_die( ew ) ;
		else k2_mov( ew ) ;
		break ;
	case KY_SHOT_FIG3 :
	case KY_SHOT_FIG4 :
		kyosuke_figure_move( ew ) ;
		break ;
	case KY_SHOT_SPILLAR :
		if( !multi_hit( ew ) ) k5_mov( ew ) ;
		break ;
	case KY_SHOT_KICKS :
		if( !multi_hit( ew ) ) k6_mov( ew ) ;
		break ;
	case KY_SHOT_SCUT :
		if( shot_hit( ew ) ) shot_to_die( ew ) ;
		else k7_mov( ew ) ;
		break ;
	default :
		shot_to_die( ew ) ;
		break ;
	}
	if( ew->routine_0 == 1 && ew->atck_flag ) hit_work_set( ew ) ;
}

static void shot_die( PLAYER_WORK *ew )
{
	switch( ew->type ){
	case KY_SHOT_CUTTER :
	case KY_SHOT_SCUT :
		k0_die( ew ) ;
		break ;
	case KY_SHOT_SPILLAR :
		k5_die( ew ) ;
		break ;
	default :
		k1_die( ew ) ;
		break ;
	}
}

static void shot_ers( PLAYER_WORK *ew )
{
	shot_free( ew ) ;
}

static void shot_main( PLAYER_WORK *ew )
{
	static void ( *init_tbl[] )( PLAYER_WORK *ew ) = {
		k0_int, k1_int, k2_int, figure_init, figure_init, k5_int, k6_int, k7_int
	} ;

	if( shot_orphan( ew ) ){
		shot_free( ew ) ;
		return ;
	}
	switch( ew->routine_0 ){
	case 0 :
		if( ew->type > 7 ){
			shot_to_die( ew ) ;
			break ;
		}
		init_tbl[ew->type]( ew ) ;
		if( ew->type == KY_SHOT_SCUT ) k7_mov( ew ) ;	/* CvS2's int runs the first step at once */
		break ;
	case 1 :
		shot_mov( ew ) ;
		break ;
	case 2 :
		shot_die( ew ) ;
		break ;
	default :
		shot_ers( ew ) ;
		break ;
	}
}
#endif
