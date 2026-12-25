/* Kyosuke Kagami. The whole action table is installed by the Ultimate
   roster. His animations, attacks, throws and CPU share the same IDs. */
#if defined(HOST_PORT) && defined(TARGET_DC)
#include "player.h"
#include "pl_char.h"
#include "kyosuke_def.h"
#include "training_boxes.h"
#include "fighter_audio.h"
#include "fighter_cpu.h"
#include "fighter_throw.h"

_Static_assert( sizeof( KYO_LOCAL_W ) <= sizeof( ( ( PLAYER_WORK * )0 )->tlocal ), "Kyosuke work exceeds tlocal" );
_Static_assert( KY_AT_LAUNCH == ATCK_CROUCH_HP, "Kyosuke launches from crouching HP" );
extern int host_fighter_cry( PLAYER_WORK *pl_w, int what );

void kyosuke_tbl_set( PLAYER_WORK *pl_w );
void kyosuke_com_ck( PLAYER_WORK *pl_w );
void kyosuke_atck_set( PLAYER_WORK *pl_w );
void kyosuke_atck( PLAYER_WORK *pl_w );
void kyosuke_sp_atck( PLAYER_WORK *pl_w );
void kyosuke_hold( PLAYER_WORK *em_w );
int kyosuke_delay_ck( PLAYER_WORK *pl_w );
void kyosuke_sp_unison( PLAYER_WORK *pl_w );
void kyosuke_sp_assist( PLAYER_WORK *pl_w );

/* Next strength by current strength and logical attack button. */
static Sint8 normal_chain[3][4] = {
	{  1,  2,  1,  2 }, { -1,  2, -1,  2 }, { -1, -1, -1, -1 }
} ;
/* In a super jump only punches link to kicks at the same strength.
   Kicks use the regular progression, so LP LK LP LK gives LP LK MP MK. */
static Sint8 sj_punch_chain[3][4] = {
	{  1,  2,  0,  2 }, { -1,  2,  1,  2 }, { -1, -1, -1,  2 }
} ;

/* Human inputs and computer commands dispatch through the same Kyosuke move IDs. */
static Uint16 com_cutter[] = { 3, COM_GROUND, KY_SP_CUTTER, 0, KEY_DOWN, KEY_DOWN | KEY_FORWARD, KEY_FORWARD, KEY_PUNCH } ;
static Uint16 com_jcutter[] = { 3, COM_AIR, KY_SP_JCUTTER, 0, KEY_DOWN, KEY_DOWN | KEY_FORWARD, KEY_FORWARD, KEY_PUNCH } ;
static Uint16 com_upper[] = { 3, COM_GROUND, KY_SP_UPPER, 0, KEY_FORWARD, KEY_DOWN, KEY_DOWN | KEY_FORWARD, KEY_PUNCH } ;
static Uint16 com_genei[] = { 3, COM_GROUND, KY_SP_GENEI, 0, KEY_DOWN, KEY_DOWN | KEY_FORWARD, KEY_FORWARD, KEY_KICK } ;
static Uint16 com_jgenei[] = { 3, COM_AIR, KY_SP_JGENEI, 0, KEY_DOWN, KEY_DOWN | KEY_FORWARD, KEY_FORWARD, KEY_KICK } ;
static Uint16 com_hop[] = { 3, COM_GROUND, KY_SP_HOP, 0, KEY_DOWN, KEY_DOWN | KEY_BACK, KEY_BACK, KEY_PUNCH } ;
static Uint16 com_scutter[] = { 3, COM_GROUND | COM_HYPER | COM_ALL_SW, KY_SP_SCUTTER, 0, KEY_DOWN, KEY_DOWN | KEY_FORWARD, KEY_FORWARD, KEY_PUNCH } ;
static Uint16 com_supper[] = { 3, COM_GROUND | COM_HYPER | COM_ALL_SW, KY_SP_SUPPER, 0, KEY_DOWN, KEY_DOWN | KEY_BACK, KEY_BACK, KEY_PUNCH } ;
static Uint16 com_dgenei[] = { 3, COM_HYPER | COM_ALL_SW, KY_SP_DGENEI, 0, KEY_DOWN, KEY_DOWN | KEY_FORWARD, KEY_FORWARD, KEY_KICK } ;
static Uint16 com_grab[] = { 5, COM_GROUND | COM_HYPER | COM_ALL_SW, KY_SP_GRAB, 0, KEY_FORWARD, KEY_DOWN | KEY_FORWARD, KEY_DOWN, KEY_DOWN | KEY_BACK, KEY_BACK, KEY_KICK } ;
static Uint16 com_genei_follow[] = { 3, COM_FREE, KY_SP_GENEI, 0, KEY_DOWN, KEY_DOWN | KEY_FORWARD, KEY_FORWARD, KEY_KICK } ;


/****************************************************************/
/*			Normal attacks: group, button and strength pick the	*/
/*			animation, and its common normal attack row				*/
/****************************************************************/
static void normal_set( PLAYER_WORK *pl_w, int grp, int base )
{
	int level = pl_w->nml_no ;
	int super_jump = pl_w->atck_type == 2 ;

	if( level < 0 || level > 2 ) level = 0 ;
	pl_w->atck_no = base + level ;
	pl_w->chain_tbl = super_jump && !pl_w->atck_pk ? sj_punch_chain[level] : normal_chain[level] ;
	pl_w->nml_level = level ;
	HIT_RESET( pl_w ) ;
	pl_char_set( pl_w, grp, level + ( super_jump ? 3 : 0 ) ) ;
}

static void ground_set( PLAYER_WORK *pl_w )
{
	int crouch = pl_w->pl_stance == STANCE_CROUCH ;

	pl_brake_set( pl_w ) ;
	pl_w->routine_2 = 0 ;
	if( pl_w->atck_pk == 1 ) normal_set( pl_w, crouch ? Char_Crouch_K : Char_Stand_K, crouch ? ATCK_CROUCH_LK : ATCK_STAND_LK ) ;
	else normal_set( pl_w, crouch ? Char_Crouch_P : Char_Stand_P, crouch ? ATCK_CROUCH_LP : ATCK_STAND_LP ) ;
}

static void air_set( PLAYER_WORK *pl_w )
{
	if( pl_w->atck_pk == 1 ){
		normal_set( pl_w, Char_Jump_K, ATCK_JUMP_LK ) ;
		if( pl_w->jump_atk_cnt & JATK_K_MASK ) pl_w->jump_atk_cnt -= 0x10 ;
	} else {
		normal_set( pl_w, Char_Jump_P, ATCK_JUMP_LP ) ;
		if( pl_w->jump_atk_cnt & JATK_P_MASK ) pl_w->jump_atk_cnt -= 0x01 ;
	}
}

/* in the air, only while that button's jump attacks are left */
static void air_ck( PLAYER_WORK *pl_w )
{
	if( ( pl_w->atck_pk == 0 && ( pl_w->jump_atk_cnt & JATK_P_MASK ) ) || ( pl_w->atck_pk != 0 && ( pl_w->jump_atk_cnt & JATK_K_MASK ) ) ) air_set( pl_w ) ;
}

void kyosuke_atck_set( PLAYER_WORK *pl_w )
{
	static void ( *atck_set_jmp[] )( PLAYER_WORK *pl_w ) = {
		ground_set, air_ck, air_set, ground_set,
	} ;

	atck_set_jmp[pl_w->atck_type & 3]( pl_w ) ;
}

/*==============================================================*/
static void ground_move( PLAYER_WORK *pl_w )
{
	pl_w->pos.x += pl_w->spd.x ;
	pl_w->spd.x += pl_w->acc.x ;
	pl_w->pos.y += pl_w->spd.y ;
	pl_w->spd.y += pl_w->acc.y ;
	pl_brake_stop( pl_w ) ;
	if( pl_char_move( pl_w ) < 0 ) pl_stand_ret( pl_w ) ;
}

static void dash_move( PLAYER_WORK *pl_w )
{
	pl_smoke_set( pl_w ) ;
	ground_move( pl_w ) ;
}

static void air_move( PLAYER_WORK *pl_w )
{
	pl_jump_move( pl_w ) ;
	pl_sjump_top_ck( pl_w ) ;
	if( pl_char_move( pl_w ) < 0 ) pl_jump_ret( pl_w ) ;
	if( pl_land_ck( pl_w ) ) pl_land_set( pl_w ) ;
}

static void sjump_move( PLAYER_WORK *pl_w )
{
	pl_sjump_ctrl( pl_w ) ;
	air_move( pl_w ) ;
}

void kyosuke_atck( PLAYER_WORK *pl_w )
{
	static void ( *atck_jmp[] )( PLAYER_WORK *pl_w ) = {
		ground_move, air_move, sjump_move, dash_move,
	} ;

	atck_jmp[pl_w->atck_type & 3]( pl_w ) ;
}


/****************************************************************/
/*			His moves, ported from CvS2's pl25.c				*/
/*															*/
/*			The step each move is at is routine_2 (CvS2's		*/
/*			routine_3). The animations are CvS2's own in group	*/
/*			21 (Char_Special), numbered as CvS2 numbers them;	*/
/*			their events come as CvS2's data has them: cg_type	*/
/*			and cg_prm. The attack of a frame comes with it,	*/
/*			in cg_flag2 (the converter makes the rows).			*/
/*			CvS2's three strengths are 0, 1 and 2: the light	*/
/*			button is 0, the heavy 2, and an assist's is 1.		*/
/****************************************************************/
#define LVL( w )	( KY_LW( w )->lvl )

/* where the weight of the jump is: his own arc, CvS2's pl_jump_sub */
static void ky_arc( PLAYER_WORK *pl_w )
{
	pl_w->pos.x += pl_w->spd.x ;
	pl_w->spd.x += pl_w->acc.x ;
	pl_w->pos.y += pl_w->spd.y ;
	pl_w->spd.y += pl_w->acc.y ;
}

static Float ky_fwd( PLAYER_WORK *pl_w, Float v )
{
	return pl_w->pl_dir ? v : -v ;
}

/* a speed of CvS2's, across (toward him facing) and up, as he starts a jump */
static void ky_jump( PLAYER_WORK *pl_w, Sint32 rx, Sint32 ry, Sint32 rgy )
{
	pl_air_set( pl_w ) ;
	pl_w->spd.x = ky_fwd( pl_w, KY_X( rx ) ) ;
	pl_w->acc.x = 0.0f ;
	pl_w->spd.y = KY_Y( ry ) ;
	pl_w->acc.y = KY_Y( rgy ) ;
}

static int ky_landed( PLAYER_WORK *pl_w )
{
	return pl_w->pos.y <= pl_w->ground_y && pl_w->spd.y <= 0.0f ;
}

static void ky_touch_down( PLAYER_WORK *pl_w )
{
	pl_w->pos.y = pl_w->ground_y ;
	pl_w->spd.x = pl_w->spd.y = pl_w->acc.x = pl_w->acc.y = 0.0f ;
	pl_w->pl_stance = STANCE_STAND ;
	pl_land_ef_set( pl_w ) ;
}

/* the attack the animation's frame asks for (the converter's row number), once it changes;
   a frame with no row ends the blow, so the same row after a gap is a new blow (the pillar's) */
static void ky_row( PLAYER_WORK *pl_w )
{
	KYO_LOCAL_W *lw = KY_LW( pl_w ) ;

	if( !pl_w->cg_flag2 ){
		pl_w->atck_no = 0 ;
	}else if( pl_w->cg_flag2 != pl_w->atck_no || pl_w->cg_rival != lw->contact ){
		pl_w->atck_no = pl_w->cg_flag2 ;
		HIT_RESET( pl_w ) ;
	}
	lw->contact = ( Uint8 )pl_w->cg_rival ;
}

/* each move starts so: facing, its glow, a little meter, off the ground or not */
static void ky_start( PLAYER_WORK *pl_w, int gauge, int ground )
{
	KYO_LOCAL_W *lw = KY_LW( pl_w ) ;

	lw->stage = 0 ;
	lw->contact = 0 ;
	lw->hit_seen = 0 ;
	lw->flash = 0 ;
	lw->hit_ef = 0 ;
	lw->follow = 0 ;
	pl_w->atck_no = 0 ;
	if( ground ){
		pl_dir_set( pl_w ) ;
		pl_w->pos.y = pl_w->ground_y ;
		pl_w->pl_stance = STANCE_STAND ;
		pl_w->sjump_flag = 0 ;
		pl_w->spd.x = pl_w->spd.y = pl_w->acc.x = pl_w->acc.y = 0.0f ;
	}
	pl_sp_ef_set( pl_w ) ;
	pl_gauge_add( pl_w, gauge ) ;
}

static void ky_end( PLAYER_WORK *pl_w )
{
	pl_w->delay_flag = 0 ;
	pl_w->delay_timer = 0 ;
	pl_w->hyper_bg = 0 ;
	pl_w->hyper_bg_tm = 0 ;
	if( pl_w->pl_stance == STANCE_AIR ) pl_jump_ret( pl_w ) ;
	else pl_stand_ret( pl_w ) ;
}

/* the recovery: the animation to its end */
static void ky_suki( PLAYER_WORK *pl_w )
{
	if( pl_char_move( pl_w ) < 0 ) ky_end( pl_w ) ;
}

/*==============================================================*/
/*			Cross Cutter: a pair of cuts thrown at an event		*/
/*==============================================================*/
static void sp_cutter( PLAYER_WORK *pl_w )
{
	KYO_LOCAL_W *lw = KY_LW( pl_w ) ;

	switch( pl_w->routine_2 ){
	case 0 :
		pl_w->routine_2 ++ ;
		ky_start( pl_w, 5, 1 ) ;
		pl_char_set( pl_w, Char_Special, KY_OWN_CUTTER + lw->lvl ) ;
		break ;
	default :
		if( pl_char_move( pl_w ) < 0 ){
			ky_end( pl_w ) ;
			return ;
		}
		if( pl_w->cg_type ){
			pl_w->cg_type = 0 ;
			kyosuke_shot_set( pl_w, KY_SHOT_CUTTER, 0 ) ;
		}
		break ;
	}
}

/*==============================================================*/
/*			Cross Cutter in the air								*/
/*==============================================================*/
static void sp_jcutter( PLAYER_WORK *pl_w )
{
	KYO_LOCAL_W *lw = KY_LW( pl_w ) ;

	switch( pl_w->routine_2 ){
	case 0 :
		pl_w->routine_2 ++ ;
		ky_start( pl_w, 4, 0 ) ;
		pl_dir_set( pl_w ) ;
		pl_char_set( pl_w, Char_Special, KY_OWN_JCUTTER + lw->lvl ) ;
		break ;
	case 1 :
		ky_arc( pl_w ) ;
		if( ky_landed( pl_w ) ){
			ky_touch_down( pl_w ) ;
			pl_w->routine_2 = 3 ;
			pl_char_set( pl_w, Char_Special, KY_OWN_JCUTTER_LAND + lw->lvl ) ;
			return ;
		}
		pl_char_move( pl_w ) ;
		if( pl_w->cg_type ){
			pl_w->cg_type = 0 ;
			pl_w->routine_2 ++ ;
			kyosuke_shot_set( pl_w, KY_SHOT_JCUTTER, 0 ) ;
			pl_w->spd.x = 0.0f ;
			pl_w->acc.x = 0.0f ;
			pl_w->spd.y = KY_Y( 0x50000 ) ;
			pl_w->acc.y = -KY_Y( 0x5000 ) ;
		}
		break ;
	case 2 :
		pl_char_move( pl_w ) ;
		ky_arc( pl_w ) ;
		if( ky_landed( pl_w ) ){
			ky_touch_down( pl_w ) ;
			pl_w->routine_2 ++ ;
			pl_char_set( pl_w, Char_Special, KY_OWN_JCUTTER_LAND + lw->lvl ) ;
		}
		break ;
	default :
		ky_suki( pl_w ) ;
		break ;
	}
}

/*==============================================================*/
/*			Lightning Upper: the column comes up before him.	*/
/*			With a hit, the Genei Kick may follow it			*/
/*==============================================================*/
static void sp_upper( PLAYER_WORK *pl_w )
{
	KYO_LOCAL_W *lw = KY_LW( pl_w ) ;

	switch( pl_w->routine_2 ){
	case 0 :
		pl_w->routine_2 ++ ;
		ky_start( pl_w, 4, 1 ) ;
		pl_char_set( pl_w, Char_Special, KY_OWN_UPPER + lw->lvl ) ;
		break ;
	default :
		if( pl_char_move( pl_w ) < 0 ){
			ky_end( pl_w ) ;
			return ;
		}
		if( pl_w->routine_2 == 1 && pl_w->cg_type ){
			pl_w->cg_type = 0 ;
			pl_w->routine_2 ++ ;
			kyosuke_shot_set( pl_w, KY_SHOT_RISE, 0 ) ;
		}
		break ;
	}
}

/* the move he is in has hit (his own body, or a shot of his that landed) and was not guarded */
int kyosuke_landed( PLAYER_WORK *pl_w )
{
	if( ( pl_w->hit_flag & HR_HIT ) && !( pl_w->hit_flag & HR_GUARD ) ) return 1 ;
	return KY_LW( pl_w )->hit_seen ;
}

/* The same requests as the CPU interpreter's command 17. The move still
   checks stance, meter and cancel timing in kyosuke_com_ck. */
static int ky_cpu_kick( PLAYER_WORK *w, int move )
{
	w->cpu_sp_flag = 1 ;
	w->cpu_sp_no = move ;
	w->cpu_atck_pk = 1 ;
	w->cpu_atck_level = 2 ;
	w->cpu_atck_lever = 0 ;
	return 1 ;
}

static int ky_cpu_confirm( PLAYER_WORK *w, int skill )
{
	PLAYER_WORK *e = w->target_w ;
	int key ;

	if( !e->vital_new || e->routine_1 != PL_DAMAGE || e->dm_at_w != w ) return 0 ;
	if( w->act_st == N_SPECIAL && w->pl_sp_type == KY_SP_UPPER && kyosuke_landed( w ) )
		return ky_cpu_kick( w, KY_SP_GENEI ) ;
	if( w->act_st == N_SJUMP_AIR && w->sjump_flag && w->spd.y > 0.0f &&
			( e->dm_atck_no & ATCK_NO_MASK ) == KY_AT_LAUNCH ){
		if( w->pos.y - w->ground_y > DOT_Y( 44.0f ) ) w->pad_sw.now = KEY_LP ;
		return 1 ;
	}
	if( w->act_st != N_NML_ATCK || !( w->hit_flag & HR_HIT ) || w->hit_flag & HR_GUARD ) return 0 ;
	switch( w->atck_no & ATCK_NO_MASK ){
	case ATCK_STAND_LP :
	case ATCK_CROUCH_LK : key = KEY_DOWN | KEY_HP ; break ;
	case KY_AT_LAUNCH :
		w->jump_dir = -1 ;
		key = KEY_UP ;
		break ;
	case ATCK_JUMP_LP : key = KEY_LK ; break ;
	case ATCK_JUMP_LK : key = skill < 2 ? KEY_HP : KEY_LP ; break ;
	case ATCK_JUMP_MP : key = KEY_LK ; break ;
	case ATCK_JUMP_MK :
		if( skill >= 5 && *w->gauge_level ) return ky_cpu_kick( w, KY_SP_DGENEI ) ;
		if( skill >= 3 ) return ky_cpu_kick( w, KY_SP_JGENEI ) ;
		key = KEY_HK ;
		break ;
	default : return 0 ;
	}
	w->pad_sw.now = key ;
	return 1 ;
}

const FighterCpu kyosuke_cpu = {
	.close = 127, .reach = 238, .grab = 140,
	.finisher_cost = KY_SYMPHONY_COST, .confirm = ky_cpu_confirm
} ;

/* a Genei Kick started from a hit of the Upper or of the Double Genei Kick (own 43 and 44) */
static int ky_follow_ck( PLAYER_WORK *pl_w, int from )
{
	KYO_LOCAL_W *lw = KY_LW( pl_w ) ;

	if( !kyosuke_landed( pl_w ) ) return 0 ;
	if( !com_nml_ck( pl_w, com_genei_follow, &pl_w->com_w10 ) ) return 0 ;
	com_sw_set( pl_w, &pl_w->com_w10 ) ;
	lw->lvl = pl_w->atck_level ? 2 : 0 ;
	lw->from = from ;
	pl_w->pl_sp_type = KY_SP_GENEI ;
	pl_w->routine_2 = 0 ;
	return 1 ;
}

/*==============================================================*/
/*			Genei Kick: a hop and a rain of kicks				*/
/*==============================================================*/
static void genei_land( PLAYER_WORK *pl_w )
{
	KYO_LOCAL_W *lw = KY_LW( pl_w ) ;

	ky_touch_down( pl_w ) ;
	pl_w->routine_2 = 3 ;
	pl_char_set( pl_w, Char_Special, KY_OWN_GENEI_LAND + lw->lvl ) ;
}

/* The engine's timed stagger belongs to this kick only after an actual body hit.
   A guard, a trade that interrupted us, a shot or another player's hit breaks the link. */
static PLAYER_WORK *kick_target( PLAYER_WORK *pl_w )
{
	PLAYER_WORK *em = pl_w->target_w ;

	if( em && em->routine_1 == PL_DAMAGE && em->dm_no == 19 && em->vital_new &&
		em->dm_hit_w == pl_w && em->dm_at_w == pl_w ) return em ;
	return 0 ;
}

static void genei_trail( PLAYER_WORK *pl_w )
{
	if( pl_w->cg_prm ){
		PLAYER_WORK *em = kick_target( pl_w ) ;

		/* Carry the opponent over the first tick of the rising leg. */
		if( em ){
			em->pos.y += pl_w->spd.y - pl_w->acc.y ;
			em->pl_stance = STANCE_AIR ;
		}
		pl_w->cg_prm = 0 ;
		kyosuke_ef_set( pl_w, KY_EF_STILL, KY_EF_GENEI ) ;
	}
}

static void sp_genei( PLAYER_WORK *pl_w )
{
	KYO_LOCAL_W *lw = KY_LW( pl_w ) ;
	int no ;

	switch( pl_w->routine_2 ){
	case 0 :
		pl_w->routine_2 ++ ;
		ky_start( pl_w, 10, 1 ) ;
		no = lw->from == 1 ? KY_OWN_GENEI_UP : lw->from == 2 ? KY_OWN_GENEI_DK : KY_OWN_GENEI + lw->lvl ;
		pl_char_set( pl_w, Char_Special, no ) ;
		lw->follow = 0 ;
		break ;
	case 1 :	/* the start: until its first frames pass */
		pl_char_move( pl_w ) ;
		ky_row( pl_w ) ;
		if( pl_w->cg_prm ){
			/* At point blank the full 40-dot step can cross the opposing
			   centre before pl_push gets to resolve the overlap. */
			PLAYER_WORK *target = pl_w->target_w ;
			Float step = DOT_X( 40.0f ) ;
			if( target && target->be_flag && target->pl_stance != STANCE_AIR ){
				Float room = ky_fwd( pl_w, target->pos.x - pl_w->pos.x ) - DOT_X( 20.0f ) ;
				if( room < step ) step = room > 0.0f ? room : 0.0f ;
			}
			pl_w->cg_prm = 0 ;
			pl_w->pos.x += ky_fwd( pl_w, step ) ;
		}
		if( pl_w->cg_type ) return ;
		pl_w->routine_2 ++ ;
		if( lw->from == 0 ){
			static const Sint32 gx[3] = { 0, 0x8000, 0x10000 }, gy[3] = { 0x60000, 0x70000, 0x80000 } ;
			ky_jump( pl_w, gx[lw->lvl], gy[lw->lvl], -0x6000 ) ;
		} else if( lw->from == 1 ) ky_jump( pl_w, 0x8000, 0x70000, -0x6000 ) ;
		else ky_jump( pl_w, 0x8000, 0x20000, -0x6000 ) ;
		break ;
	case 2 :	/* up, kicking, and down */
		pl_char_move( pl_w ) ;
		ky_row( pl_w ) ;
		ky_arc( pl_w ) ;
		if( pl_w->spd.y < 0.0f ) pl_w->spd.x = 0.0f ;
		genei_trail( pl_w ) ;
		if( ky_landed( pl_w ) ) genei_land( pl_w ) ;
		break ;
	default :
		ky_suki( pl_w ) ;
		break ;
	}
}

/*==============================================================*/
/*			Genei Kick in the air: it climbs, then falls		*/
/*==============================================================*/
static void sp_jgenei( PLAYER_WORK *pl_w )
{
	KYO_LOCAL_W *lw = KY_LW( pl_w ) ;

	switch( pl_w->routine_2 ){
	case 0 :
		pl_w->routine_2 ++ ;
		ky_start( pl_w, 5, 0 ) ;
		pl_dir_set( pl_w ) ;
		lw->from = 3 ;
		/* Let the kick take over the vertical motion during a super jump. */
		if( pl_w->sjump_flag ) pl_w->spd.y = 0.0f ;
		pl_char_set( pl_w, Char_Special, KY_OWN_JGENEI + lw->lvl ) ;
		break ;
	case 1 :
		pl_char_move( pl_w ) ;
		ky_row( pl_w ) ;
		ky_arc( pl_w ) ;
		if( ky_landed( pl_w ) ){
			genei_land( pl_w ) ;
			return ;
		}
		if( pl_w->cg_type ) return ;
		pl_w->routine_2 = 2 ;
		{
			static const Sint32 gy[3] = { 0x40000, 0x58000, 0x70000 } ;
			ky_jump( pl_w, 0, gy[lw->lvl], -0x6000 ) ;
		}
		break ;
	case 2 :
		pl_char_move( pl_w ) ;
		ky_row( pl_w ) ;
		ky_arc( pl_w ) ;
		if( pl_w->spd.y < 0.0f ) pl_w->spd.x = 0.0f ;
		genei_trail( pl_w ) ;
		if( ky_landed( pl_w ) ) genei_land( pl_w ) ;
		break ;
	default :
		ky_suki( pl_w ) ;
		break ;
	}
}

/*==============================================================*/
/*			Shadow Breaker: a hop forward that hits as it falls	*/
/*==============================================================*/
static void sp_hop( PLAYER_WORK *pl_w )
{
	KYO_LOCAL_W *lw = KY_LW( pl_w ) ;

	switch( pl_w->routine_2 ){
	case 0 :
		pl_w->routine_2 ++ ;
		ky_start( pl_w, 4, 1 ) ;
		pl_w->hit_flag = 0 ;
		pl_char_set( pl_w, Char_Special, KY_OWN_HOP + lw->lvl ) ;
		break ;
	case 1 :
		pl_char_move( pl_w ) ;
		ky_row( pl_w ) ;
		if( !pl_w->cg_type ){
			pl_w->routine_2 ++ ;
			pl_w->hit_flag = 0 ;
			ky_jump( pl_w, 0x20000 + 0x10000 * lw->lvl, 0x60000, -0x5800 ) ;
		}
		break ;
	case 2 :
		pl_char_move( pl_w ) ;
		ky_row( pl_w ) ;
		ky_arc( pl_w ) ;
		if( ky_landed( pl_w ) ){
			ky_touch_down( pl_w ) ;
			pl_w->routine_2 ++ ;
			pl_char_set( pl_w, Char_Special, KY_OWN_HOP_LAND + lw->lvl ) ;
		}
		break ;
	default :
		ky_suki( pl_w ) ;
		break ;
	}
}

/*==============================================================*/
/*			The hyper's flash, once, as the pose reaches it:	*/
/*			CvS2's pl_special_req, and MvC2's own start			*/
/*==============================================================*/
static void ky_flash_wait( PLAYER_WORK *pl_w, Float ofs_x )
{
	KYO_LOCAL_W *lw = KY_LW( pl_w ) ;
	VEC3 ofs ;

	pl_w->delay_timer = 2 ;
	pl_w->hyper_bg_tm = 5 ;
	pl_w->stop_move_timer = ( pl_w->team_type == 6 ) ? 2 : 0 ;
	pl_char_move( pl_w ) ;
	if( !lw->flash && pl_w->cg_prm ){
		lw->flash = 1 ;
		pl_w->stop_move_flag = 0 ;
		pl_w->stop_move_timer = 0 ;
		ofs.x = ofs_x ;
		ofs.y = DOT_Y( 58.0f ) ;
		ofs.z = 0.0f ;
		pl_hyper_start( pl_w, &ofs, kyosuke_hyper_cost( pl_w->pl_sp_type ) ) ;
		pl_w->cg_ctr = 6 ;		/* the pose's hold of CvS2 stands for its freeze; MvC2 freezes by itself */
	}
	if( lw->flash && !pl_w->cg_prm ) pl_w->routine_2 ++ ;
}

static void ky_hyper_start( PLAYER_WORK *pl_w )
{
	if( pl_w->team_type == 6 ){
		pl_w->stop_move_flag = 0xff ;
		pl_w->stop_move_timer = 16 ;
	}
}

/*==============================================================*/
/*			Super Cross Cutter: a fan of cutters				*/
/*==============================================================*/
static void sp_scutter( PLAYER_WORK *pl_w )
{
	KYO_LOCAL_W *lw = KY_LW( pl_w ) ;
	int i ;

	switch( pl_w->routine_2 ){
	case 0 :
		pl_w->routine_2 ++ ;
		ky_hyper_start( pl_w ) ;
		ky_start( pl_w, 0, pl_w->pl_stance != STANCE_AIR ) ;
		pl_char_set( pl_w, Char_Special, KY_OWN_SCUTTER ) ;
		break ;
	case 1 :
		ky_flash_wait( pl_w, 40.0f ) ;
		break ;
	case 2 :
		pl_w->delay_timer = 2 ;
		pl_w->hyper_bg_tm = 5 ;
		pl_char_move( pl_w ) ;
		if( pl_w->cg_type ){
			pl_w->cg_type = 0 ;
			pl_w->routine_2 ++ ;
			for( i = 0 ; i < 4 + lw->lvl ; i++ ) kyosuke_shot_set( pl_w, KY_SHOT_SCUT, ( Uint8 )i ) ;
		}
		break ;
	default :
		pl_w->delay_timer = 2 ;
		pl_w->hyper_bg_tm = 5 ;
		if( pl_char_move( pl_w ) < 0 ) ky_end( pl_w ) ;
		break ;
	}
}

/*==============================================================*/
/*			Super Lightning Upper: the pillar, and a jump		*/
/*			after it once it hits								*/
/*==============================================================*/
static void sp_supper( PLAYER_WORK *pl_w )
{
	KYO_LOCAL_W *lw = KY_LW( pl_w ) ;

	switch( pl_w->routine_2 ){
	case 0 :
		pl_w->routine_2 ++ ;
		ky_hyper_start( pl_w ) ;
		ky_start( pl_w, 0, 1 ) ;
		pl_char_set( pl_w, Char_Special, KY_OWN_SUPPER ) ;
		break ;
	case 1 :
		ky_flash_wait( pl_w, -10.0f ) ;
		break ;
	case 2 :
		pl_w->delay_timer = 2 ;
		pl_w->hyper_bg_tm = 5 ;
		pl_char_move( pl_w ) ;
		if( pl_w->cg_type ){
			pl_w->routine_2 ++ ;
			pl_w->cg_type = 0 ;
			kyosuke_shot_set( pl_w, KY_SHOT_SPILLAR, 0 ) ;
		}
		break ;
	default :
		pl_w->delay_timer = 2 ;
		pl_w->hyper_bg_tm = 5 ;
		if( pl_char_move( pl_w ) < 0 ){
			ky_end( pl_w ) ;
			return ;
		}
		/* with the pillar on him, up after it: a super jump from the stick up */
		if( kyosuke_landed( pl_w ) && ( pl_w->atck_lever & KEY_UP ) ){
			ky_end( pl_w ) ;
			pl_act_set( pl_w, N_SJUMP ) ;
		}
		break ;
	}
}

/*==============================================================*/
/*			Double Genei Kick: three kicks and a last,			*/
/*			on the ground or in the air							*/
/*==============================================================*/
/* A confirmed body hit starts a short stagger (dm_sandbag). Renew it only while
   the next kick is coming. The wave takes over with its own hit stop and launch.
   Follow the rising leg in a juggle, leaving the first grounded recoil low. */
static Float kick_step( Float d, Float step )
{
	return d > step ? step : d < -step ? -step : d ;
}

static void kick_juggle( PLAYER_WORK *pl_w )
{
	PLAYER_WORK *em = kick_target( pl_w ) ;
	int step = pl_w->routine_2 ;
	Float x, y ;

	if( step < 3 || step > 5 || !em ) return ;
	em->recover_timer = 8 ;
	x = pl_w->pos.x + ky_fwd( pl_w, DOT_X( step == 3 ? 64.0f : 52.0f ) * pl_w->scale.x ) ;
	em->pos.x += kick_step( x - em->pos.x, DOT_X( 6.0f ) ) ;
	/* The first upward sweep must lift a short opponent into the next two contacts.
	   Both come back down before the second jump on the ground version. */
	y = step == 4 ? em->ground_y : pl_w->pos.y + DOT_Y( step == 3 ? 20.0f : 12.0f ) * pl_w->scale.y ;
	em->pos.y += kick_step( y - em->pos.y, DOT_Y( 16.0f ) ) ;
	em->pl_stance = em->pos.y > em->ground_y ? STANCE_AIR : STANCE_STAND ;
}

static void sp_dgenei( PLAYER_WORK *pl_w )
{
	KYO_LOCAL_W *lw = KY_LW( pl_w ) ;
	int air = lw->from == 3 ;

	switch( pl_w->routine_2 ){
	case 0 :
		pl_w->routine_2 ++ ;
		ky_hyper_start( pl_w ) ;
		air = pl_w->pl_stance == STANCE_AIR ;
		ky_start( pl_w, 0, !air ) ;
		lw->from = air ? 3 : 0 ;
		if( air ){
			pl_w->spd.x = pl_w->spd.y = pl_w->acc.x = pl_w->acc.y = 0.0f ;
			pl_char_set( pl_w, Char_Special, KY_OWN_JDGENEI + lw->lvl ) ;
		} else pl_char_set( pl_w, Char_Special, KY_OWN_DGENEI + lw->lvl ) ;
		break ;
	case 1 :
		ky_flash_wait( pl_w, air ? -24.0f : 24.0f ) ;
		break ;
	case 2 :	/* up and forward */
		pl_w->delay_timer = 2 ;
		pl_w->hyper_bg_tm = 5 ;
		pl_char_move( pl_w ) ;
		ky_row( pl_w ) ;
		if( pl_w->cg_type ){
			pl_w->cg_type = 0 ;
			pl_w->routine_2 ++ ;
			if( air ) ky_jump( pl_w, 0x10000, 0x30000, -0x3000 ) ;
			else ky_jump( pl_w, 0x20000, 0x40000, -0x8000 ) ;
			kyosuke_ef_set( pl_w, KY_EF_STILL, KY_EF_DOUBLE_FIRST ) ;
		}
		break ;
	case 3 :	/* the first kicks, till the next event; on the ground, till he lands */
		pl_w->delay_timer = 2 ;
		pl_w->hyper_bg_tm = 5 ;
		if( !pl_w->cg_type || air ) pl_char_move( pl_w ) ;
		ky_row( pl_w ) ;
		ky_arc( pl_w ) ;
		if( air ){
			if( pl_w->cg_type ){
				pl_w->cg_type = 0 ;
				pl_w->routine_2 = 5 ;
				ky_jump( pl_w, 0x10000, 0x50000 + 0x8000 * lw->lvl, -0x3000 ) ;
				kyosuke_ef_set( pl_w, KY_EF_STILL, KY_EF_DOUBLE_RISE ) ;
			}
		} else if( ky_landed( pl_w ) ){
			ky_touch_down( pl_w ) ;
			pl_w->cg_type = 0 ;
			pl_w->routine_2 ++ ;
			pl_char_move( pl_w ) ;
		}
		if( air && ky_landed( pl_w ) ){
			ky_touch_down( pl_w ) ;
			pl_w->routine_2 = 7 ;
			pl_char_set( pl_w, Char_Special, KY_OWN_DGENEI_LAND + lw->lvl ) ;
		}
		break ;
	case 4 :	/* on the ground: the second jump */
		pl_w->delay_timer = 2 ;
		pl_w->hyper_bg_tm = 5 ;
		pl_char_move( pl_w ) ;
		ky_row( pl_w ) ;
		if( pl_w->cg_type ){
			pl_w->cg_type = 0 ;
			pl_w->routine_2 ++ ;
			ky_jump( pl_w, 0x30000, 0x60000, -0x4000 ) ;
			kyosuke_ef_set( pl_w, KY_EF_STILL, KY_EF_DOUBLE_RISE ) ;
		}
		break ;
	case 5 :	/* the last kick throws the shot, and he is back down */
		pl_w->delay_timer = 2 ;
		pl_w->hyper_bg_tm = 5 ;
		pl_char_move( pl_w ) ;
		ky_row( pl_w ) ;
		if( pl_w->cg_type ){
			pl_w->cg_type = 0 ;
			kyosuke_shot_set( pl_w, KY_SHOT_KICKS, 0 ) ;
			pl_w->spd.x = 0.0f ;
			pl_w->spd.y = KY_Y( 0x50000 ) ;
			pl_w->acc.y = -KY_Y( 0x5000 ) ;
			pl_w->routine_2 = 6 ;
		}
		ky_arc( pl_w ) ;
		if( ky_landed( pl_w ) ){
			ky_touch_down( pl_w ) ;
			pl_w->routine_2 = 7 ;
			pl_char_set( pl_w, Char_Special, KY_OWN_DGENEI_LAND + lw->lvl ) ;
		}
		break ;
	case 6 :
		pl_w->delay_timer = 2 ;
		pl_w->hyper_bg_tm = 5 ;
		pl_char_move( pl_w ) ;
		ky_row( pl_w ) ;
		ky_arc( pl_w ) ;
		if( ky_landed( pl_w ) ){
			ky_touch_down( pl_w ) ;
			pl_w->routine_2 = 7 ;
			pl_char_set( pl_w, Char_Special, KY_OWN_DGENEI_LAND + lw->lvl ) ;
		}
		break ;
	default :
		if( ky_follow_ck( pl_w, 2 ) ) return ;
		ky_suki( pl_w ) ;
		break ;
	}
	kick_juggle( pl_w ) ;
}

/*==============================================================*/
/* Final Symphony. The engine's catch keeps the two fighters paired. Every blow
   belongs to the active picture of the fighter that strikes, including the
   three simultaneous finishers. A frame holds no pending damage for another. */
#define KY_GRAB_DIR 6	/* away and up, from the floor at the triple strike */
#define KY_SHOULDER_DIR 10	/* away and down, from over his feet */
/* The target's poses while held, in its own animations: Char_Damage by number,
   or Char_Caught from POSE_CAUGHT. */
#define KY_HEAD_BACK 2
#define KY_DOUBLED_OVER 5
#define KY_TUMBLE_UP 17
#define KY_TUMBLE 18
#define KY_LAUNCH 32	/* added to a blow that sends the target up, into a tumble */
#define POSE_CAUGHT 64
enum { GR_REACH, GR_HELD, GR_THROWN, GR_PARTNERS, GR_DOWN } ;

/* A caught player is outside the ordinary hit list. Intersect the striking box
   with the damage pose's actual body boxes and place the spark in the overlap. */
static int symphony_contact( PLAYER_WORK *at, PLAYER_WORK *em, int box, VEC3 *ofs )
{
	HIT_BOX *a ;
	FRAME_BOX *fb = em->frame_box ;
	Uint16 body[4] ;
	Float ax, ay, aw, ah ;
	int i ;

	if( !box || !fb ) return 0 ;
	training_boxes_check( at, box, TRAINING_BOX_THROW ) ;
	a = &at->hit_box_tbl[box & BOX_MASK] ;
	ax = at->pos.x + DOT_X( at->disp_dir ? -a->x : a->x ) * at->scale.x ;
	ay = at->pos.y - DOT_Y( a->y ) * at->scale.y ;
	aw = DOT_X( a->w ) * at->scale.x ;
	ah = DOT_Y( a->h ) * at->scale.y ;
	body[0] = fb->body_box1 ;
	body[1] = fb->body_box0 ;
	body[2] = fb->body_box2 ;
	body[3] = fb->body_box3 ;
	for( i = 0 ; i < 4 ; i ++ ){
		HIT_BOX *d = &em->hit_box_tbl[body[i] & BOX_MASK] ;
		Float dx, dy, dw, dh, l, r, b, t ;

		if( !d->w || !d->h ) continue ;
		training_boxes_check( em, body[i], TRAINING_BOX_HELD ) ;
		dx = em->pos.x + DOT_X( em->disp_dir ? -d->x : d->x ) * em->scale.x ;
		dy = em->pos.y - DOT_Y( d->y ) * em->scale.y ;
		dw = DOT_X( d->w ) * em->scale.x ;
		dh = DOT_Y( d->h ) * em->scale.y ;
		l = ax - aw > dx - dw ? ax - aw : dx - dw ;
		r = ax + aw < dx + dw ? ax + aw : dx + dw ;
		b = ay - ah > dy - dh ? ay - ah : dy - dh ;
		t = ay + ah < dy + dh ? ay + ah : dy + dh ;
		if( l >= r || b >= t ) continue ;
		ofs->x = ( ( l + r ) * 0.5f - at->pos.x ) * ( at->disp_dir ? -1.0f : 1.0f ) ;
		ofs->y = ( b + t ) * 0.5f - at->pos.y ;
		ofs->z = 0.0f ;
		return 1 ;
	}
	return 0 ;
}

static void symphony_blow( PLAYER_WORK *w, PLAYER_WORK *at, VEC3 *ofs, int count )
{
	PLAYER_WORK *em = w->catch_w ;
	HIT_DATA *hit = &w->hit_data_tbl[at->cg_flag2] ;

	/* pl_sp_catch_set counted the opening grab. The lift gives it its damage. */
	if( count ) combo_hit2( em, at, hit ) ;
	em->dm_hit_w = w ;
	em->atck_no = at->cg_flag2 ;
	catch_damage( w ) ;
	hit_mark_set( at, ofs, hit->hit_mark ) ;
	hit_se_req( em, hit->hit_se == 12 ? 3 : 1 ) ;
}

/* A knock-back angle toward the side he faces. The engine reads w->dir on the
   screen, 0 up and 8 to the right, whichever way the thrower is turned. */
static Uint8 ky_away( PLAYER_WORK *w, int dir )
{
	return ( Uint8 )( w->pl_dir ? dir : ( 32 - dir ) & 31 ) ;
}

/* The first partner strikes from beyond the victim, the second from behind
   Kyosuke. The uppercut sends the opponent back down for the joint finish. */
int kyosuke_figure_hit( PLAYER_WORK *ew )
{
	PLAYER_WORK *w = ew->master_w ;
	PLAYER_WORK *em = w->catch_w ;
	KYO_LOCAL_W *lw = KY_LW( w ) ;
	int row = ew->cg_rival ;
	VEC3 ofs ;

	if( !em || em->routine_1 != PL_CAUGHT || em->catch_w != w || em->catch_type || lw->grab != GR_PARTNERS ) return 0 ;
	if( !symphony_contact( ew, em, ew->frame_box->atck_box, &ofs ) ) return 0 ;
	symphony_blow( w, ew, &ofs, 1 ) ;
	if( row == 12 || row == 15 ){
		lw->finish_wait &= ~( row == 12 ? KY_FINISH_FAR : KY_FINISH_NEAR ) ;
		return 1 ;
	}
	lw->turn = ew->type == KY_SHOT_FIG3 ;
	/* Head back and doubled over in turn. */
	lw->reaction = ( row & 1 ) ? KY_HEAD_BACK : KY_DOUBLED_OVER ;
	lw->lift = DOT_Y( 1.5f ) ;
	lw->gravity = -DOT_Y( 0.375f ) ;
	if( row == 11 ){
		/* Back at the same height for her next kick 24 steps later. Once the
		   second partner is on the way, up until the first blow of theirs, 32. */
		lw->gravity = -DOT_Y( 0.25f ) ;
		lw->lift = lw->finish_wait & KY_FINISH_NEAR ? DOT_Y( 4.125f ) : DOT_Y( 3.125f ) ;
		lw->reaction = KY_LAUNCH + KY_HEAD_BACK ;
	} else if( row == 14 ){
		/* 103 steps back to the floor. The hold adds gravity before speed. */
		lw->gravity = -2.0f * lw->apex / ( 51.0f * 52.0f ) ;
		lw->lift = -52.0f * lw->gravity ;
		lw->reaction = KY_LAUNCH + KY_DOUBLED_OVER ;
	}
	em->catch_grip_old = -1 ;
	return 1 ;
}

/* The final damage is applied by caught_blow_init, exactly once. */
static void symphony_finish( PLAYER_WORK *w, VEC3 *ofs )
{
	PLAYER_WORK *em = w->catch_w ;

	combo_hit2( em, w, &w->hit_data_tbl[w->cg_flag2] ) ;
	hit_mark_set( w, ofs, 3 ) ;
	hit_se_req( em, 3 ) ;
	kyosuke_ground_flash( w, em ) ;
	em->dm_hit_w = w ;
	em->catch_type = 1 ;
	em->pl_stance = STANCE_AIR ;
	/* Let the three striking poses read together before the victim flies. */
	em->hit_stop = w->hit_stop = 8 ;
	w->hyper_bg_tm = w->hit_stop + 5 ;
	/* The impact shows during the stop. They leave still facing him, back first. */
	pl_char_set( em, Char_Damage, KY_HEAD_BACK ) ;
	w->dir = ky_away( w, KY_GRAB_DIR ) ;
	em->ukemi_flag = 0 ;
	em->atck_no = w->cg_flag2 | ATCK_DIR ;
	em->pl_dir = w->pl_dir ^ 1 ;
	w->catch_flag = 0 ;
	KY_LW( w )->grab = GR_DOWN ;
}

/* pl_catch_ck2 refuses a target that is reeling from a hit. The Symphony ends a
   combo, so it also takes one that his side has just struck, on its feet or in the
   air, but not one lying down. Struck poses often have no throw box: any body box
   will do. The throw count still ends the combo, two holds at most.
   Two reactions are left alone: a snapback on its way out, and Anakaris's curse, in
   which the target walks about for seconds and is not drawn. */
enum { DM_SNAPPED = 12, DM_CURSED = 20 } ;

static PLAYER_WORK *symphony_struck( PLAYER_WORK *w )
{
	PLAYER_WORK *em = w->target_w ;
	FRAME_BOX *box ;
	Sint16 no = w->frame_box->atck_box2 ;
	int i ;

	if( no >= 0 || vs_sys_work.vs_st != VS_FIGHT || ( vs_sys_work.ctrl_flag & CTRL_NO_THROW ) ||
			w->catch_atck_ng_timer || w->team_no || !em ) return 0 ;
	if( !em->be_flag || !em->vital_new || em->nml_catch_ng_timer || !em->dm_flag || em->team_no || em->change_req ||
			em->routine_1 != PL_DAMAGE || em->dm_no == DM_SNAPPED || em->dm_no == DM_CURSED ||
			em->pl_stance == STANCE_DOWN || em->catch_cnt >= 2 ||
			!em->dm_at_w || em->dm_at_w->pl_no != w->pl_no || ABYSS_CK( em ) || ultimate_routes_protected( em ) ) return 0 ;
	no &= BOX_MASK ;
	box = em->frame_box ;
	{
		Sint16 body[6] = { box->catch_box, box->unk_0e, box->body_box0, box->body_box1, box->body_box2, box->body_box3 } ;

		for( i = 0 ; i < 6 ; i ++ ){
			HIT_BOX *b ;

			if( body[i] <= 0 ) continue ;
			b = &em->hit_box_tbl[body[i] & BOX_MASK] ;
			if( b->w && b->h && box_ck( w, em, no, body[i] & BOX_MASK ) ) return em ;
		}
	}
	return 0 ;
}

static void sp_grab( PLAYER_WORK *pl_w )
{
	KYO_LOCAL_W *lw = KY_LW( pl_w ) ;
	PLAYER_WORK *em = pl_w->catch_w ;

	if( pl_w->routine_2 >= 2 && lw->grab != GR_DOWN ){
		pl_w->delay_timer = 2 ;
		pl_w->hyper_bg_tm = 5 ;
	}
	if( pl_w->routine_2 >= 3 && lw->grab != GR_DOWN ){
		if( !em || em->catch_w != pl_w || em->routine_1 != PL_CAUGHT || em->catch_type ){
			pl_w->catch_flag = 0 ;
			scr_excep_set( pl_w, 0, 0 ) ;
			ky_end( pl_w ) ;
			return ;
		}
		pl_w->catch_flag = 1 ;
		em->ukemi_flag = 120 ;
		em->renda_cnt = 0 ;
		em->catch_no |= CATCH_ESC_NG ;
		em->hit_stop = 0 ;
		lw->timer ++ ;
	}

	switch( pl_w->routine_2 ){
	case 0 :
		pl_w->routine_2 ++ ;
		ky_hyper_start( pl_w ) ;
		ky_start( pl_w, 0, 1 ) ;
		lw->lvl = 2 ;
		lw->grab = GR_REACH ;
		lw->turn = lw->finish_wait = 0 ;
		lw->reaction = POSE_CAUGHT + 1 ;
		pl_char_set( pl_w, Char_Special, KY_OWN_GRAB_A ) ;
		break ;
	case 1 :
		ky_flash_wait( pl_w, 32.0f ) ;
		break ;
	case 2 :
		if( pl_char_move( pl_w ) < 0 ){
			ky_end( pl_w ) ;
			return ;
		}
		if( pl_w->cg_type ){
			pl_w->cg_type = 0 ;
			if( ( em = pl_catch_ck2( pl_w ) ) || ( em = symphony_struck( pl_w ) ) ){
				pl_w->routine_2 ++ ;
				pl_w->catch_no |= CATCH_ESC_NG ;
				pl_sp_catch_set( pl_w, em ) ;
				lw->grab = GR_HELD ;
				lw->timer = 0 ;
				if( em->pos.y > em->ground_y ) lw->reaction = KY_LAUNCH + KY_DOUBLED_OVER ;
				/* Keep both entrances and the floor in shot, even in a corner.
				   Allow room above the airborne fighter for their own sprite. */
				scr_excep_set( pl_w, 1, 7 ) ;
				lw->mid = scr_work.target[0].x ;
				lw->apex = DOT_Y( 192.0f - em->size_top * em->scale.y ) ;
				if( lw->apex < DOT_Y( 38.0f ) ) lw->apex = DOT_Y( 38.0f ) ;
				if( lw->apex > DOT_Y( 90.0f ) ) lw->apex = DOT_Y( 90.0f ) ;
				pl_char_set( pl_w, Char_Special, KY_OWN_GRAB_B ) ;
			}
		}
		break ;
	case 3 :	/* opening kick */
		pl_char_move( pl_w ) ;
		if( pl_w->cg_type ){
			/* Row 31 is the release of an existing grip, without an attack box. */
			VEC3 ofs = { ( em->pos.x - pl_w->pos.x ) * ( pl_w->disp_dir ? -1.0f : 1.0f ),
				DOT_Y( em->size_top * 0.7f ) * em->scale.y, 0.0f } ;
			Float dx = lw->mid - pl_w->pos.x - ky_fwd( pl_w, DOT_X( 128.0f ) ) ;

			if( pl_w->cg_flag2 ) symphony_blow( pl_w, pl_w, &ofs, 0 ) ;
			pl_w->routine_2 ++ ;
			ky_jump( pl_w, 0, 0x78000, -0x7800 ) ;
			pl_w->spd.x = dx / 32.0f ;
			lw->reaction = KY_LAUNCH + KY_DOUBLED_OVER ;
		}
		break ;
	case 4 :	/* up and down, letting the opponent go higher */
		pl_char_move( pl_w ) ;
		ky_arc( pl_w ) ;
		if( pl_w->cg_prm && lw->grab == GR_HELD ){
			pl_w->cg_prm = 0 ;
			lw->grab = GR_THROWN ;
			lw->timer = 0 ;
			lw->x0 = em->pos.x ;
			lw->y0 = em->pos.y ;
			pl_se_req( pl_w, 31 ) ;
		}
		if( !pl_w->cg_type ){
			ky_touch_down( pl_w ) ;
			lw->grab = GR_PARTNERS ;
			lw->timer = 0 ;
			lw->x0 = lw->mid + ky_fwd( pl_w, DOT_X( 80.0f ) ) ;
			lw->y0 = pl_w->ground_y + lw->apex ;
			lw->lift = 0.0f ;
			/* The far partner's first active pose arrives in 31 ticks. */
			lw->gravity = ( DOT_Y( 22.0f ) - lw->apex ) / ( 31.0f * 32.0f / 2.0f ) ;
			if( kyosuke_shot_set( pl_w, KY_SHOT_FIG3, 0 ) ) lw->finish_wait |= KY_FINISH_FAR ;
			pl_w->routine_2 ++ ;
		}
		break ;
	case 5 :	/* the second partner enters on Kyosuke's next signal */
	case 6 :
		pl_char_move( pl_w ) ;
		if( !pl_w->cg_type ) break ;
		pl_w->cg_type = 0 ;
		if( pl_w->routine_2 ++ == 5 ){
			if( kyosuke_shot_set( pl_w, KY_SHOT_FIG4, 0 ) ) lw->finish_wait |= KY_FINISH_NEAR ;
		} else {
			Float dx = lw->mid - pl_w->pos.x - ky_fwd( pl_w, DOT_X( 64.0f ) ) ;

			/* The upright kick extends well above his normal standing height. */
			ky_jump( pl_w, 0, 0x40000, -0x3000 ) ;
			pl_w->spd.x = dx / 34.0f ;
		}
		break ;
	case 7 :	/* his jump advances through the kick poses while both partners wind up */
		if( !pl_w->cg_type ) pl_char_move( pl_w ) ;
		ky_arc( pl_w ) ;
		if( lw->grab != GR_DOWN && pl_w->cg_flag2 && ( !lw->finish_wait || pl_w->cg_ctr <= 1 ) ){
			VEC3 ofs ;

			if( symphony_contact( pl_w, em, pl_w->cg_rival, &ofs ) ) symphony_finish( pl_w, &ofs ) ;
		}
		if( ky_landed( pl_w ) ){
			ky_touch_down( pl_w ) ;
			scr_excep_set( pl_w, 0, 0 ) ;
			pl_w->routine_2 ++ ;
			pl_w->catch_flag = 0 ;
			lw->grab = GR_DOWN ;
		}
		break ;
	default :
		ky_suki( pl_w ) ;
		break ;
	}
}

enum { KY_SHOULDER, KY_LEG, KY_AIR_THROW };

/* The shoulder throw, by the source's grip number: where the target is at the
   end of that picture, in dots behind him and up, and the pose. The target
   leans over his back, goes up with his hands as he turns over, and leaves over
   his feet. */
static const struct { Sint8 x, y ; Uint8 pose, turn ; } shoulder_path[12] = {
	{ 48, 0, 2, 0 }, { 48, 0, 2, 0 }, { 46, 0, POSE_CAUGHT + 1, 0 }, { 43, 0, POSE_CAUGHT + 1, 0 },
	{ 42, 0, POSE_CAUGHT + 1, 0 }, { 44, 0, POSE_CAUGHT + 1, 0 },
	{ 50, 0, POSE_CAUGHT + 4, 0 }, { 58, 8, POSE_CAUGHT + 5, 0 }, { 60, 28, POSE_CAUGHT + 5, 0 },
	{ 50, 52, POSE_CAUGHT + 14, 1 }, { 19, 70, POSE_CAUGHT + 15, 1 }, { 0, 76, POSE_CAUGHT + 15, 1 },
} ;

/* The first picture of a reaction is the impact, and the later ones go back to
   the fighter's guard. A held target stays on the first. */
static void held_pose_set( PLAYER_WORK *em, int pose )
{
	if( pose < POSE_CAUGHT ) pl_char_set( em, Char_Damage, pose & ( KY_LAUNCH - 1 ) ) ;
	else pl_char_set( em, Char_Caught, pose - POSE_CAUGHT ) ;
	em->catch_grip_old = pose ;
}

/* A picture of his lasts several steps. The target covers the way to its grip
   during them. At the edge of the screen he gives up the room instead. */
static void shoulder_hold( PLAYER_WORK *w, PLAYER_WORK *em )
{
	int no = w->cg_rival & 15 ;
	int steps = w->cg_ctr > 1 ? w->cg_ctr : 1 ;
	Float x, y ;

	if( no > 11 ) no = 11 ;
	em->disp_dir = w->disp_dir ^ shoulder_path[no].turn ;
	em->rot[2] = w->rot[2] ;
	if( w->prio < em->prio ){
		Sint8 prio = em->prio ;
		em->prio = w->prio ;
		w->prio = prio ;
	}
	if( em->catch_grip_old != shoulder_path[no].pose ) held_pose_set( em, shoulder_path[no].pose ) ;
	pl_rot_ofs_set( em ) ;
	if( w->hit_stop ) return ;
	x = w->pos.x - ky_fwd( w, DOT_X( shoulder_path[no].x ) ) ;
	/* Some fighters' floor is a little under his. */
	y = em->ground_y ;
	if( shoulder_path[no].y ){
		Float up = shoulder_path[no].y + ( w->size_top - em->size_top ) / 4 ;

		y = w->pos.y + DOT_Y( up > 0.0f ? up : 0.0f ) ;
	}
	em->pos.x += ( x - em->pos.x ) / steps ;
	em->pos.y += ( y - em->pos.y ) / steps ;
	x = em->pos.x ;
	pl_wall_ck( em ) ;
	if( em->wall_flag ) w->pos.x += em->pos.x - x ;
}

/* Off the floor the target tumbles onto its back once a launching blow has been
   read. The lighter blows follow each other before that. */
static void symphony_pose( PLAYER_WORK *em, KYO_LOCAL_W *lw )
{
	if( em->pl_stance == STANCE_AIR && lw->reaction < POSE_CAUGHT && em->catch_grip_old == lw->reaction ){
		if( em->timer0 > 0 ) em->timer0 -- ;
		else lw->reaction = lw->grab == GR_PARTNERS && lw->lift < 0.0f ? KY_TUMBLE : KY_TUMBLE_UP ;
	}
	if( em->catch_grip_old != lw->reaction ){
		held_pose_set( em, lw->reaction ) ;
		em->timer0 = lw->reaction < KY_TUMBLE_UP ? 14 : lw->reaction >= KY_LAUNCH ? 8 : 0 ;
	} else if( lw->reaction >= KY_TUMBLE_UP && lw->reaction < KY_LAUNCH && !( em->cg_end_flag & CG_END ) ) pl_char_move( em ) ;
}

/* The paired player uses its own standing and airborne damage poses. */
void kyosuke_hold( PLAYER_WORK *em )
{
	PLAYER_WORK *w = em->catch_w ;
	KYO_LOCAL_W *lw ;
	Float t ;

	if( !w ) return ;
	if( w->act_st == N_CATCH && ( w->catch_no & CATCH_NO_MASK ) == KY_SHOULDER ){
		shoulder_hold( w, em ) ;
		return ;
	}
	if( w->pl_sp_type != KY_SP_GRAB || w->routine_1 != PL_NORM || w->act_st != N_SUPER ){
		/* The converted grip already accounts for the turn. Keep the
		   grounded thrower planted while the target crosses his back. */
		catch_pos_set( w, em ) ;
		return ;
	}
	lw = KY_LW( w ) ;
	em->disp_dir = w->disp_dir ^ !lw->turn ;
	switch( lw->grab ){
	case GR_THROWN :
		t = ( Float )( lw->timer > 30 ? 30 : lw->timer ) / 30.0f ;
		em->pos.x = lw->x0 + ( lw->mid + ky_fwd( w, DOT_X( 80.0f ) ) - lw->x0 ) * t ;
		em->pos.y = lw->y0 + ( w->ground_y + lw->apex - lw->y0 ) * t * ( 2.0f - t ) ;
		break ;
	case GR_PARTNERS :
		if( !lw->timer ){
			em->pos.x = lw->x0 ;
			em->pos.y = lw->y0 ;
		} else {
			em->pos.x += kick_step( lw->x0 - em->pos.x, DOT_X( 3.0f ) ) ;
			lw->lift += lw->gravity ;
			em->pos.y += lw->lift ;
			if( em->pos.y <= em->ground_y ){
				em->pos.y = em->ground_y ;
				lw->lift = 0.0f ;
				if( lw->reaction >= KY_TUMBLE_UP ) lw->reaction = KY_HEAD_BACK ;
			}
		}
		break ;
	default :
		/* The catch reaches further than the hold and takes airborne targets too. */
		t = w->pos.x + ky_fwd( w, DOT_X( 52.0f + 2.0f * lw->timer ) ) ;
		em->pos.x += kick_step( t - em->pos.x, DOT_X( 8.0f ) ) ;
		em->pos.y += kick_step( w->pos.y - em->pos.y, DOT_Y( 8.0f ) ) ;
		if( em->pos.y <= em->ground_y && w->pos.y <= w->ground_y && lw->timer > 1 &&
			em->pl_stance == STANCE_AIR ) lw->reaction = POSE_CAUGHT + 1 ;
		break ;
	}
	em->pl_stance = em->pos.y > em->ground_y ? STANCE_AIR : STANCE_STAND ;
	symphony_pose( em, lw ) ;
}

/*==============================================================*/
/*			The taunt											*/
/*==============================================================*/
static void sp_taunt( PLAYER_WORK *pl_w )
{
	if( !pl_w->routine_2 ){
		pl_w->routine_2 ++ ;
		pl_dir_set( pl_w ) ;
		pl_brake_set( pl_w ) ;
		pl_w->pl_stance = STANCE_STAND ;
		pl_w->pos.y = pl_w->ground_y ;
		pl_w->atck_no = 0 ;
		pl_char_set( pl_w, Char_Special, KY_OWN_TAUNT ) ;
		host_fighter_cry( pl_w, FIGHTER_VOICE_TAUNT ) ;
		return ;
	}
	pl_w->pos.x += pl_w->spd.x ;
	pl_w->spd.x += pl_w->acc.x ;
	if( pl_char_move( pl_w ) < 0 ) pl_stand_ret( pl_w ) ;
}

/*==============================================================*/
/*			The snapback: the Upper's pose and the flash		*/
/*==============================================================*/
static void sp_snapback( PLAYER_WORK *pl_w )
{
	VEC3 ofs ;

	if( !pl_w->routine_2 ){
		pl_w->routine_2 ++ ;
		pl_w->spd.x = pl_w->spd.y = pl_w->acc.x = pl_w->acc.y = 0.0f ;
		pl_w->pl_stance = STANCE_STAND ;
		pl_w->pos.y = pl_w->ground_y ;
		pl_color_set( pl_w, 0 ) ;
		pl_dir_set( pl_w ) ;
		pl_sp_ef_set( pl_w ) ;
		pl_w->atck_no = KY_AT_SNAP ;
		HIT_RESET( pl_w ) ;
		pl_char_set( pl_w, Char_Special, KY_OWN_SNAP ) ;
		return ;
	}
	if( pl_char_move( pl_w ) < 0 ){
		pl_stand_ret( pl_w ) ;
		return ;
	}
	/* Flash on the third frame, consuming the event without creating a shot. */
	if( pl_w->cg_type ){
		pl_w->cg_type = 0 ;
		ofs.x = 25.0f ;
		ofs.y = 165.0f ;
		pl_snap_flash( pl_w, &ofs ) ;
	}
}

/* The same IDs are emitted by the input reader and the CPU scripts. */
void kyosuke_sp_atck( PLAYER_WORK *pl_w )
{
	static void ( *const sp_tbl[] )( PLAYER_WORK * ) = {
		[KY_SP_CUTTER] = sp_cutter,
		[KY_SP_UPPER] = sp_upper,
		[KY_SP_GENEI] = sp_genei,
		[KY_SP_JGENEI] = sp_jgenei,
		[KY_SP_JCUTTER] = sp_jcutter,
		[KY_SP_SCUTTER] = sp_scutter,
		[KY_SP_DGENEI] = sp_dgenei,
		[KY_SP_HOP] = sp_hop,
		[KY_SP_TAUNT] = sp_taunt,
		[KY_SP_SUPPER] = sp_supper,
		[KY_SP_GRAB] = sp_grab,
		[KY_SP_SNAPBACK] = sp_snapback,
	} ;

	if( pl_w->pl_sp_type >= sizeof( sp_tbl ) / sizeof( sp_tbl[0] ) ){
		pl_stand_ret( pl_w ) ;
		return ;
	}
	if( pl_w->pl_sp_type == KY_SP_UPPER && pl_w->routine_2 >= 1 && ky_follow_ck( pl_w, 1 ) ) return ;
	sp_tbl[pl_w->pl_sp_type]( pl_w ) ;
}

/****************************************************************/
/*			Kyosuke's command checks		*/
/****************************************************************/
/* The player's two strengths map to the light and heavy source moves. */
static Uint8 ky_special( PLAYER_WORK *pl_w, COM_WORK *cw, int type, int super )
{
	KYO_LOCAL_W *lw = KY_LW( pl_w ) ;

	com_sw_set( pl_w, cw ) ;
	lw->lvl = pl_w->atck_level ? 2 : 0 ;
	lw->from = 0 ;
	pl_w->pl_sp_type = type ;
	pl_w->routine_1 = PL_NORM ;
	act_st_set( pl_w, super ? N_SUPER : N_SPECIAL ) ;
	pl_w->routine_2 = pl_w->routine_3 = 0 ;
	return 1 ;
}

static Uint8 ky_ground_ck( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw, int type )
{
	if( !com_nml_ck( pl_w, com, cw ) ) return 0 ;
	return ky_special( pl_w, cw, type, 0 ) ;
}

/* in the air, once a jump unless it is a super jump */
static Uint8 ky_air_ck( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw, int type )
{
	if( !com_nml_ck( pl_w, com, cw ) ) return 0 ;
	if( type == KY_SP_JGENEI && pl_w->spd.y < 0.0f && pl_w->pos.y - pl_w->ground_y < DOT_Y( 48.0f ) ) return 1 ;
	if( !pl_w->sjump_flag ){
		if( pl_w->jump_com_cnt ) return 0 ;
		pl_w->jump_com_cnt ++ ;
	}
	return ky_special( pl_w, cw, type, 0 ) ;
}

static Uint8 hyper_ck( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw, int type )
{
	if( !com_nml_ck( pl_w, com, cw ) ) return 0 ;
	if( *pl_w->gauge_level < kyosuke_hyper_cost( type ) ) return 0 ;
	if( pl_w->pl_stance == STANCE_AIR && !pl_w->sjump_flag ){
		if( pl_w->jump_com_cnt ) return 0 ;
		pl_w->jump_com_cnt ++ ;
	}
	pl_w->routine_1 = PL_NORM ;
	pl_w->routine_2 = pl_w->routine_3 = 0 ;
	pl_w->pl_sp_type = type ;
	KY_LW( pl_w )->lvl = 2 ;		/* CvS2's level 3 version of a 1-bar hyper: its most crescents, kicks and tallest pillar */
	KY_LW( pl_w )->from = 0 ;
	act_st_set( pl_w, N_SUPER ) ;
	return 1 ;
}

static int snapback_ck( PLAYER_WORK *pl_w )
{
	if( !pl_snapback_ck( pl_w ) ) return 0 ;
	if( !*pl_w->gauge_level ) return 0 ;
	pl_w->pl_sp_type = KY_SP_SNAPBACK ;
	pl_w->routine_1 = PL_NORM ;
	act_st_set( pl_w, N_SUPER ) ;
	pl_w->routine_2 = pl_w->routine_3 = 0 ;
	return 1 ;
}

/****************************************************************/
/*			Commands in priority order			*/
/****************************************************************/
void kyosuke_com_ck( PLAYER_WORK *pl_w )
{
	if( pl_v_combi_ck( pl_w ) ) return ;
	if( pl_assist_ck( pl_w ) ) return ;
	if( pl_change_ck( pl_w ) ) return ;
	if( pl_vcounter_ck( pl_w ) ) return ;
	if( hyper_ck( pl_w, com_grab, &pl_w->com_w6, KY_SP_GRAB ) ) return ;
	if( hyper_ck( pl_w, com_scutter, &pl_w->com_w4, KY_SP_SCUTTER ) ) return ;
	if( hyper_ck( pl_w, com_supper, &pl_w->com_w9, KY_SP_SUPPER ) ) return ;
	if( hyper_ck( pl_w, com_dgenei, &pl_w->com_w5, KY_SP_DGENEI ) ) return ;
	if( ky_ground_ck( pl_w, com_upper, &pl_w->com_w0, KY_SP_UPPER ) ) return ;
	if( !kyosuke_shot_count( pl_w ) && ky_ground_ck( pl_w, com_cutter, &pl_w->com_w, KY_SP_CUTTER ) ) return ;
	if( ky_ground_ck( pl_w, com_genei, &pl_w->com_w1, KY_SP_GENEI ) ) return ;
	if( ky_ground_ck( pl_w, com_hop, &pl_w->com_w7, KY_SP_HOP ) ) return ;
	if( ky_air_ck( pl_w, com_jcutter, &pl_w->com_w3, KY_SP_JCUTTER ) ) return ;
	if( ky_air_ck( pl_w, com_jgenei, &pl_w->com_w2, KY_SP_JGENEI ) ) return ;
	if( snapback_ck( pl_w ) ) return ;
	if( pl_chouhatsu_ck( pl_w, 8 ) ){
		pl_w->pl_sp_type = KY_SP_TAUNT ;
		pl_w->routine_1 = PL_NORM ;
		act_st_set( pl_w, N_SPECIAL ) ;
		pl_w->routine_2 = pl_w->routine_3 = 0 ;
		return ;
	}
	pl_dash_ck( pl_w ) ;
	pl_sjump_ck( pl_w ) ;
}

/****************************************************************/
/*			Hyper combos entered during another move, done		*/
/*			when it ends										*/
/****************************************************************/
int kyosuke_delay_ck( PLAYER_WORK *pl_w )
{
	if( com_nml_ck( pl_w, com_grab, &pl_w->com_w6 ) && *pl_w->gauge_level >= kyosuke_hyper_cost( KY_SP_GRAB ) ){
		pl_w->delay_sp_type = KY_SP_GRAB ;
		return 1 ;
	}
	if( com_nml_ck( pl_w, com_scutter, &pl_w->com_w4 ) && *pl_w->gauge_level >= kyosuke_hyper_cost( KY_SP_SCUTTER ) && pl_w->pl_stance != STANCE_AIR ){
		pl_w->delay_sp_type = KY_SP_SCUTTER ;
		return 1 ;
	}
	if( com_nml_ck( pl_w, com_supper, &pl_w->com_w9 ) && *pl_w->gauge_level >= kyosuke_hyper_cost( KY_SP_SUPPER ) && pl_w->pl_stance != STANCE_AIR ){
		pl_w->delay_sp_type = KY_SP_SUPPER ;
		return 1 ;
	}
	if( com_nml_ck( pl_w, com_dgenei, &pl_w->com_w5 ) && *pl_w->gauge_level >= kyosuke_hyper_cost( KY_SP_DGENEI ) ){
		pl_w->delay_sp_type = KY_SP_DGENEI ;
		return 1 ;
	}
	return 0 ;
}

/****************************************************************/
/*			The moves done with a partner: the team hyper		*/
/*			combos for each of the three, and each's assist		*/
/****************************************************************/
static void partner_set( PLAYER_WORK *pl_w, int sp, int super )
{
	KYO_LOCAL_W *lw = KY_LW( pl_w ) ;

	pl_w->routine_1 = PL_NORM ;
	pl_w->routine_2 = pl_w->routine_3 = 0 ;
	pl_w->pl_sp_type = sp ;
	pl_w->atck_level = 1 ;
	lw->lvl = 1 ;			/* the middle strength, which only a partner's move has */
	lw->from = 0 ;
	act_st_set( pl_w, super ? N_SUPER : N_SPECIAL ) ;
}

void kyosuke_sp_unison( PLAYER_WORK *pl_w )
{
	partner_set( pl_w, pl_w->pl_personal == 0 ? KY_SP_SUPPER : pl_w->pl_personal == 1 ? KY_SP_SCUTTER : KY_SP_DGENEI, 1 ) ;
}

void kyosuke_sp_assist( PLAYER_WORK *pl_w )
{
	partner_set( pl_w, pl_w->pl_personal == 0 ? KY_SP_UPPER : pl_w->pl_personal == 1 ? KY_SP_CUTTER : KY_SP_GENEI, 0 ) ;
}

/****************************************************************/
/* The team intro waits for routine_1 and then starts Char_Stand itself.
   Char_Appear starts the voice once. Its own end signal releases the team. */
/* The two step animations end in a held pose. Change to their own
   braking sequences on that pose, independently of display speed. */
static void ky_step( PLAYER_WORK *w )
{
	int back = w->act_st == N_BACK_DASH ;

	if( !w->routine_2 ){
		w->routine_2 = 1 ;
		w->spd.x = ky_fwd( w, KY_X( back ? -0x48000 : 0x68000 ) ) ;
		w->acc.x = ky_fwd( w, KY_X( back ? 0x1000 : -0x1000 ) ) ;
	}
	w->pos.x += w->spd.x ;
	w->spd.x += w->acc.x ;
	if( w->routine_2 == 1 ){
		pl_smoke_set( w ) ;
		if( pl_char_move( w ) < 0 || w->cg_ctr < 0 ){
			w->routine_2 = 2 ;
			w->acc.x = -w->spd.x / ( back ? 9.0f : 7.0f ) ;
			pl_char_set( w, Char_Dash, back ? 3 : 2 ) ;
		}
	} else if( pl_char_move( w ) < 0 ) pl_stop_stand_ret( w ) ;
}

static void ky_tag( PLAYER_WORK *w )
{
	if( !w->routine_2 ){
		w->routine_2 = 1 ;
		pl_color_set( w, 0 ) ;
		w->pl_stance = STANCE_AIR ;
		w->spd.x = ky_fwd( w, DOT_X( 18.0f ) ) ;
		w->acc.x = 0.0f ;
		w->spd.y = DOT_Y( 2.0f ) ;
		w->acc.y = -DOT_Y( 0.375f ) ;
		w->atck_no = KY_AT_TAG ;
		HIT_RESET( w ) ;
		pl_char_set( w, Char_Extra, 8 ) ;
		host_fighter_cry( w, FIGHTER_VOICE_TAG_IN ) ;
	} else if( w->routine_2 == 1 ){
		pl_char_move( w ) ;
		ky_arc( w ) ;
		if( pl_land_ck( w ) ){
			w->routine_2 = 2 ;
			ky_touch_down( w ) ;
			pl_char_set( w, Char_Extra, 9 ) ;
		}
	} else if( pl_char_move( w ) < 0 ){
		pl_color_set( w, 0 ) ;
		pl_stop_stand_ret( w ) ;
	}
}

static void ky_win( PLAYER_WORK *w )
{
	/* All six win entries in the source resolve to the same sequence. */
	if( !w->routine_2 ){
		w->routine_2 = 1 ;
		pl_char_set( w, Char_Win, 0 ) ;
	} else if( pl_win_end_ck( w ) ) pl_stand_ret( w ) ;
	else pl_char_move( w ) ;
}

static PLAYER_WORK *ky_throw_check( PLAYER_WORK *w )
{
	PLAYER_WORK *victim ;

	if( w->atck_level != 1 || !( w->atck_lever & ( KEY_FORWARD | KEY_BACK ) ) ) return 0 ;
	if( !w->atck_pk && ( w->atck_lever & KEY_DOWN ) ) return 0 ;
	if( w->pl_stance == STANCE_CROUCH ) return 0 ;
	if( w->pl_stance == STANCE_AIR && ( !w->atck_pk || w->pos.y < w->ground_y + DOT_Y( 30.0f ) ) ) return 0 ;
	victim = pl_catch_ck( w ) ;
	if( victim ) w->catch_no = w->pl_stance == STANCE_AIR ? KY_AIR_THROW : w->atck_pk ? KY_LEG : KY_SHOULDER ;
	return victim ;
}

static void ky_throw_start( PLAYER_WORK *w, PLAYER_WORK *victim )
{
	VEC3 ofs = { 0 } ;
	int no = w->catch_no & CATCH_NO_MASK ;

	/* The lever picks the side, except over the shoulder: that throw starts with
	   the target at his back and always sends it behind him. */
	w->pl_dir = victim->pos.x > w->pos.x ;
	if( no == KY_SHOULDER ){
		w->pl_dir ^= 1 ;
		KY_LW( w )->steer = 0 ;
	} else w->pl_dir = fighter_throw_begin( w, &KY_LW( w )->steer, w->pl_dir ) ;
	w->disp_dir = w->pl_dir ;
	scr_excep_set( w, 5, 5 ) ;
	ofs.x = DOT_X( no == KY_SHOULDER ? -40.0f : 40.0f ) ;
	ofs.y = DOT_Y( 62.0f ) ;
	nage_hit_set( w, &ofs ) ;
	w->hit_stop = 8 ;
	catch_gauge_add( w ) ;
	pl_char_set( w, Char_Catch, no ) ;
}

static void ky_throw( PLAYER_WORK *w )
{
	PLAYER_WORK *victim = w->catch_w ;
	int no = w->catch_no & CATCH_NO_MASK ;
	int ended = pl_char_move( w ) < 0 ;

	w->catch_flag = 1 ;
	/* Only the first release marker counts. Later type changes in the
	   same source stream are the follow-through and the return to idle. */
	if( !w->routine_2 && ( w->cg_type || ended ) ){
		w->routine_2 = 1 ;
		scr_excep_set( w, 0, 0 ) ;
		if( victim && victim->catch_w == w && victim->routine_1 == PL_CAUGHT && !victim->catch_type ){
			victim->dm_hit_w = w ;
			victim->pl_stance = STANCE_AIR ;
			victim->atck_no = no == KY_SHOULDER ? KY_AT_THROW_P : no == KY_LEG ? KY_AT_THROW_K : KY_AT_THROW_AIR ;
			victim->pl_dir = w->pl_dir ;
			if( no == KY_SHOULDER ){
				/* Down to the floor in front of him, head first as his feet let go. */
				victim->atck_no |= ATCK_DIR ;
				victim->pl_dir ^= 1 ;
				w->dir = ky_away( w, KY_SHOULDER_DIR ) ;
			}
			victim->catch_type = 1 ;
		}
	}
	if( no == KY_AIR_THROW && w->routine_2 ){
		ky_arc( w ) ;
		if( pl_land_ck( w ) ){
			pl_land_set( w ) ;
			return ;
		}
	}
	if( ended ){
		pl_dir_set( w ) ;
		if( no == KY_AIR_THROW ) pl_jump_ret( w ) ;
		else pl_stop_stand_ret( w ) ;
	}
}

/* Slot zero observes contact before hit stop. Do not inherit the hit
   of a cancelled normal, an assist or a projectile. */
static void ky_tick( PLAYER_WORK *w )
{
	PLAYER_WORK *victim ;
	int right ;

	if( fighter_throw_turn( w, &KY_LW( w )->steer, &right ) ) w->pl_dir = w->disp_dir = right ;
	if( w->routine_1 != PL_NORM ) return ;
	/* A buffered chain can start the next normal before sjump_move runs.
	   Apply the engine's one-time slowdown before that link resets hit_flag. */
	if( w->act_st == N_NML_ATCK && w->atck_type == 2 ){
		pl_jump_hit_ck( w ) ;
		return ;
	}
	if( w->act_st != N_SPECIAL || w->pl_sp_type != KY_SP_HOP ||
		w->routine_2 != 2 || !w->atck_no || KY_LW( w )->hit_ef ) return ;
	if( ( w->hit_flag & ( HR_HIT | HR_GUARD | HR_KIND_MASK ) ) != HR_HIT ) return ;
	victim = w->em_w ;
	if( !victim || victim->dm_hit_w != w || victim->dm_at_w != w || victim->dm_atck_no != w->atck_no ) return ;
	KY_LW( w )->hit_ef = 1 ;
	kyosuke_ground_flash( w, victim ) ;
}

static void kyosuke_appear( PLAYER_WORK *pl_w )
{
	if( !pl_w->routine_2 ){
		pl_w->routine_2 = 1 ;
		pl_w->disp_flag = 1 ;
		pl_char_set( pl_w, Char_Appear, 0 ) ;
	} else if( pl_char_move( pl_w ) < 0 ) pl_w->routine_1 = 1 ;
}

static void ( *kyosuke_tbl[28] )( PLAYER_WORK *pl_w ) = {
	ky_tick,
	kyosuke_com_ck,
	kyosuke_atck_set,
	kyosuke_atck,
	ky_step,
	ky_step,
	kyosuke_appear,
	ky_win,
	kyosuke_sp_atck,
	( void ( * )( PLAYER_WORK *pl_w ) )ky_throw_check,	/* returns a value */
	( void ( * )( PLAYER_WORK * ) )ky_throw_start,
	ky_throw,
	kyosuke_hold,
	( void ( * )( PLAYER_WORK *pl_w ) )kyosuke_delay_ck,
	ky_tag,
	0,  /* TBL_UPPER: crouching HP is already the launcher */
	kyosuke_sp_unison,
	kyosuke_sp_unison,
	kyosuke_sp_assist,
	kyosuke_sp_assist,
} ;

void kyosuke_tbl_set( PLAYER_WORK *pl_w )
{
	int i ;
	void ( **tbl )( PLAYER_WORK *pl_w ) = pl_w->pl_tbl ;

	for( i = 0 ; i < 28 ; i++ ) tbl[i] = kyosuke_tbl[i] ;
	memset( KY_LW( pl_w ), 0, sizeof( KYO_LOCAL_W ) ) ;
}
#endif
