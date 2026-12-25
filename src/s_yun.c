/* Yun Lee. PL2C motion events with Marvel's team actions, launcher and
   air series. Group 21 retains the original special and super indices. */
#if defined(HOST_PORT) && defined(TARGET_DC)
#include "player.h"
#include "pl_char.h"
#include "yun_def.h"
#include "fighter_audio.h"
#include "fighter_cpu.h"
#include "fighter_throw.h"
#include "scr.h"

_Static_assert( sizeof( YUN_LOCAL_W ) <= sizeof( ( ( PLAYER_WORK * )0 )->tlocal ), "Yun work exceeds tlocal" );
_Static_assert( YN_AT_LAUNCH == ATCK_CROUCH_HP, "Yun launches with crouching HP" );
extern int host_fighter_cry( PLAYER_WORK *w, int what );
extern Uint8 pl_nml_atck_ck( PLAYER_WORK *w );

enum { YN_GROUND_P, YN_GROUND_K, YN_AIR_P };

static void yn_arc( PLAYER_WORK *w )
{
	w->pos.x += w->spd.x ;
	w->spd.x += w->acc.x ;
	w->pos.y += w->spd.y ;
	w->spd.y += w->acc.y ;
}

static void yn_stop( PLAYER_WORK *w )
{
	w->spd.x = w->spd.y = w->acc.x = w->acc.y = 0.0f ;
}

static void yn_jump( PLAYER_WORK *w, Float x, Float y, Float ax, Float ay )
{
	pl_air_set( w ) ;
	w->spd.x = yn_fwd( w, DOT_X( x ) ) ;
	w->spd.y = DOT_Y( y ) ;
	w->acc.x = yn_fwd( w, DOT_X( ax ) ) ;
	w->acc.y = DOT_Y( ay ) ;
}

static int yn_landed( PLAYER_WORK *w )
{
	return w->pos.y <= w->ground_y && w->spd.y <= 0.0f ;
}

static void yn_touch_down( PLAYER_WORK *w )
{
	w->pos.y = w->ground_y ;
	yn_stop( w ) ;
	w->pl_stance = STANCE_STAND ;
	pl_land_ef_set( w ) ;
}

static void yn_end( PLAYER_WORK *w )
{
	w->delay_flag = w->delay_timer = 0 ;
	w->hyper_bg = w->hyper_bg_tm = 0 ;
	w->cancel_timer = 0 ;
	w->atck_no = 0 ;
	if( w->pl_stance == STANCE_AIR ) pl_jump_ret( w ) ;
	else pl_stop_stand_ret( w ) ;
}

static void yn_start( PLAYER_WORK *w, int gauge )
{
	YUN_LOCAL_W *y = YN_LW( w ) ;
	y->flash = y->stage = y->contact = y->count = 0 ;
	y->landed = y->partner_row = y->partner_done = y->cancel = 0 ;
	y->timer = 0 ;
	w->atck_no = 0 ;
	pl_dir_set( w ) ;
	if( w->pl_sp_type != YN_SOURYUJIN ){
		w->pos.y = w->ground_y ;
		w->pl_stance = STANCE_STAND ;
	}
	w->sjump_flag = 0 ;
	yn_stop( w ) ;
	HIT_RESET( w ) ;
	pl_sp_ef_set( w ) ;
	pl_gauge_add( w, gauge ) ;
	if( w->team_type == 6 ){
		w->stop_move_flag = 0xff ;
		w->stop_move_timer = 16 ;
	}
}

static void yn_hyper_tick( PLAYER_WORK *w )
{
	w->delay_timer = 2 ;
	w->hyper_bg_tm = 5 ;
}

/* PL2C marks the long freeze with type 1. The engine holds time itself. */
static int yn_flash( PLAYER_WORK *w )
{
	YUN_LOCAL_W *y = YN_LW( w ) ;
	VEC3 ofs = { DOT_X( 20.0f ), DOT_Y( 60.0f ), 0.0f } ;
	yn_hyper_tick( w ) ;
	w->stop_move_timer = w->team_type == 6 ? 2 : 0 ;
	pl_char_move( w ) ;
	if( !y->flash && w->cg_type ){
		y->flash = 1 ;
		if( w->pl_sp_type == YN_MAHA || w->pl_sp_type == YN_MAHA2 || w->pl_sp_type == YN_MAHA3 ) yn_voice( w, 32 ) ;
		w->stop_move_flag = w->stop_move_timer = 0 ;
		pl_hyper_start( w, &ofs, yun_hyper_cost( w->pl_sp_type ) ) ;
		w->cg_ctr = 6 ;
	}
	return y->flash && !w->cg_type ;
}

/* Adjacent attack rows need not be new hits. The final weak box of
   medium Kobokushi, for example, is still the same outstretched hand. */
static void yn_contact( PLAYER_WORK *w )
{
	YUN_LOCAL_W *y = YN_LW( w ) ;
	int row = ( Uint16 )w->cg_rival >> 8 ;
	if( row && ( !y->contact || ( row != y->contact && w->pl_sp_type != YN_PALM ) ) ){
		HIT_RESET( w ) ;
	}
	w->atck_no = w->cg_flag2 ;
	y->contact = row ;
	if( row && w->act_st == N_SPECIAL && w->pl_sp_type != YN_COUNTER ) w->cancel_timer = 6 ;
}

static void yn_advance( PLAYER_WORK *w, int distance )
{
	w->pos.x += yn_fwd( w, DOT_X( distance ) ) ;
	w->cg_prm = 0 ;
}

/* The common input reader selects a medium on a second light button.
   Keep the two standing target chains and the aerial follow-up distinct
   from the super-jump series. A throw never replaces a chain finisher. */
static Sint8 yn_chain[3][4] = {
	{ 1, 2, 1, 2 }, { -1, 2, -1, 2 }, { -1, -1, -1, -1 }
} ;
static Sint8 yn_sj_punch[3][4] = {
	{ 1, 2, 0, 2 }, { -1, 2, 1, 2 }, { -1, -1, -1, 2 }
} ;
static Sint8 yn_back_finish[4] = { -1, 2, -1, -1 } ;

static void yn_normal_set( PLAYER_WORK *w )
{
	YUN_LOCAL_W *y = YN_LW( w ) ;
	int level = w->nml_no, kick = w->atck_pk != 0 ;
	int air = w->atck_type == 1 || w->atck_type == 2, sj = w->atck_type == 2 ;
	int crouch = w->pl_stance == STANCE_CROUCH ;
	int base = ( air ? ATCK_JUMP_LP : crouch ? ATCK_CROUCH_LP : ATCK_STAND_LP ) + ( kick ? 3 : 0 ) ;
	int group = YN_NORMAL, no, prev = w->hit_flag ? y->normal : -1 ;
	Float dx = w->target_w->pos.x - w->pos.x ;
	if( dx < 0 ) dx = -dx ;
	if( ( unsigned )level > 2 ) level = 0 ;
	if( air ){
		int mask = kick ? JATK_K_MASK : JATK_P_MASK ;
		if( !( w->jump_atk_cnt & mask ) && !sj ) return ;
		if( w->jump_atk_cnt & mask ) w->jump_atk_cnt -= kick ? 0x10 : 1 ;
		/* Marvel uses -1 / 0 / 1 for neutral / forward / back. */
		no = ( w->jump_dir < 0 ? 18 : 24 ) + ( kick ? 3 : 0 ) + level ;
		if( kick && w->jump_dir <= 0 && w->atck_lever == ( KEY_DOWN | KEY_FORWARD ) &&
				w->pos.y > w->ground_y + DOT_Y( 64.0f ) ){
			no = 31 ;
			if( ( w->pl_sw_new & ( KEY_LK | KEY_HK ) ) == ( KEY_LK | KEY_HK ) ) level = 1 ;
			yn_jump( w, 2 + 2 * level, -2, 0, -0.25f ) ;
		} else if( ( prev == 18 || prev == 24 ) && w->cg_prm && w->atck_lever == KEY_FORWARD &&
				   !kick && level == 2 ) no = YN_CHAIN_AIR ;
		else if( sj ) group = Char_Jump_P + kick ;
	} else {
		pl_brake_set( w ) ;
		w->routine_2 = 0 ;
		if( crouch ){
			no = 12 + ( kick ? 3 : 0 ) + level ;
			if( !kick && level == 2 ) group = Char_Crouch_P ;
		} else if( kick ){
			if( prev == 0 && !w->atck_lever && level == 1 && !w->cpu_flag ) level = 0 ;
			no = level == 2 ? ( dx < DOT_X( 48 ) ? 10 : 11 ) :
					level ? ( w->atck_lever & KEY_FORWARD ? 30 : 8 ) : 6 ;
		} else {
			no = level == 2 ? ( dx < DOT_X( 58 ) ? 4 : 5 ) : level ? ( dx < DOT_X( 44 ) ? 2 : 3 ) : 0 ;
			if( !w->cpu_flag ){
				if( prev == 6 && y->chain && !w->atck_lever && level == 1 ) no = YN_CHAIN_MP ;
				if( ( prev == 2 || prev == 3 ) && !w->atck_lever && level == 2 ) no = YN_CHAIN_HP ;
				if( prev == YN_CHAIN_HP && w->atck_lever == KEY_BACK && level == 2 ) no = YN_CHAIN_BACK ;
			}
		}
	}
	y->chain = prev == 0 && no == 6 ;
	y->normal = no ;
	y->stage = y->contact = y->cancel = 0 ;
	y->lvl = level ;
	w->nml_level = level ;
	w->atck_no = base + level ;
	if( no == 30 || no == 31 || ( no >= YN_CHAIN_HP && no <= YN_CHAIN_AIR ) ){
		static const Uint8 special_rows[] = { 45, 71, 0, 72, 73, 86, 85 } ;
		w->atck_no = YN_AT_BODY + special_rows[no - 30] ;
	}
	w->chain_tbl = sj && !kick ? yn_sj_punch[level] : yn_chain[level] ;
	if( no == 31 ) w->chain_tbl = 0 ;
	if( no == YN_CHAIN_BACK ){
		/* pl_rate_dir_x adds 28 once on entry. The repeated 17s in the
		   animation keep the palm effect alive. */
		yn_advance( w, 28 ) ;
		yun_effect( w, 2 ) ;
	}
	HIT_RESET( w ) ;
	pl_char_set( w, group, group == YN_NORMAL ? no : level + ( sj ? 3 : 0 ) ) ;
}

static void yn_normal( PLAYER_WORK *w )
{
	static const int hop[] = { 0, 10, 6, 8 }, slide[] = { 0, 10, 2 } ;
	YUN_LOCAL_W *y = YN_LW( w ) ;
	int no = y->normal, row ;
	if( no == 31 ){
		if( y->stage ){
			if( pl_char_move( w ) < 0 ) pl_stop_stand_ret( w ) ;
		} else {
			pl_char_move( w ) ;
			if( !w->cg_prm ) yn_arc( w ) ;
			if( yn_landed( w ) ){
				yn_touch_down( w ) ;
				w->sjump_flag = 0 ;
				y->stage = 1 ;
				yn_advance( w, 16 ) ;
				pl_char_set( w, YN_NORMAL, 32 ) ;
			}
		}
		return ;
	}
	if( w->atck_type == 1 || w->atck_type == 2 ){
		if( w->atck_type == 2 ) pl_sjump_ctrl( w ) ;
		pl_jump_move( w ) ;
		pl_sjump_top_ck( w ) ;
		if( pl_char_move( w ) < 0 ) pl_jump_ret( w ) ;
		if( pl_land_ck( w ) ) pl_land_set( w ) ;
		return ;
	}
	if( w->atck_type == 3 ) pl_smoke_set( w ) ;
	if( no == 10 || no == 30 ){
		if( !y->stage && !w->cg_type ){
			y->stage = 1 ;
			if( no == 10 ) yn_jump( w, 1, 3.5f, 0, -0.375f ) ;
			else yn_jump( w, 0, 4, 0, -0.5f ) ;
		}
		if( y->stage == 1 ){
			yn_arc( w ) ;
			if( yn_landed( w ) ){
				y->stage = 2 ;
				yn_touch_down( w ) ;
				w->cg_ctr = 1 ;
			} else if( w->cg_type ) return ;
		}
	} else {
		yn_arc( w ) ;
		pl_brake_stop( w ) ;
	}
	if( pl_char_move( w ) < 0 ){
		pl_stop_stand_ret( w ) ;
		return ;
	}
	row = ( Uint16 )w->cg_rival >> 8 ;
	if( ( no == 4 && row == 31 ) || ( no == 10 && row == 46 ) ){
		if( row != y->contact ){ HIT_RESET( w ) ; }
		w->atck_no = YN_AT_BODY + row ;
	}
	y->contact = row ;
	if( !w->cg_prm ) return ;
	if( no == 30 ) yn_advance( w, hop[w->cg_prm & 3] ) ;
	if( no == 17 && ( unsigned )w->cg_prm <= 2 ) yn_advance( w, slide[w->cg_prm] ) ;
	if( no == 11 ) yn_advance( w, 16 ) ;
}

static void yn_ground( PLAYER_WORK *w )
{
	static const int shoulder[] = { 0, 16, 43, 12, 11, 24, 0, 0 }, stride[] = { 16, 43, 36 } ;
	YUN_LOCAL_W *y = YN_LW( w ) ;
	int move = w->pl_sp_type ;
	if( !w->routine_2 ){
		yn_start( w, move == YN_FEINT ? 0 : 4 ) ;
		w->routine_2 = 1 ;
		if( move == YN_SHOULDER ) pl_char_set( w, Char_Special, 15 + y->lvl ) ;
		else {
			pl_char_set( w, Char_Special, move == YN_FEINT ? 21 : 18 + y->lvl ) ;
			yun_effect( w, 2 ) ;
			if( move == YN_PALM ) yun_actor( w, YN_PALM_SHIELD ) ;
		}
		return ;
	}
	if( pl_char_move( w ) < 0 ){
		yn_end( w ) ;
		return ;
	}
	if( move == YN_SHOULDER && w->cg_prm )
		yn_advance( w, w->cg_prm == 2 ? stride[y->lvl] : shoulder[w->cg_prm & 7] ) ;
	if( move == YN_PALM && w->cg_type == 1 && !y->stage ){
		y->stage = 1 ;
		scr_work.quake_level = scr_work.quake_flag = 1 ;
	}
	yn_contact( w ) ;
}

/* The light and medium Zesshou Hohou use the standard recoil, shorter than
   Yun's way down. After a clean hit on the ground it plays at half speed
   during the hop and ends this many ticks after Yun can act. */
#define YN_PUNCH_LEAD 2

/* Count only the current recoil or landing animation. Never follow the
   loop offset after CG_END. Both sequences fit inside the 60-tick hit. */
static int yn_recoil_left( const PLAYER_WORK *w )
{
	const Uint8 *frame = ( const Uint8 * )w->cg_adrs ;
	int ticks = w->cg_ctr, frames = 60 ;
	while( frame && --frames && ticks < 60 && !( frame[3] & CG_END ) ){
		frame += sizeof( CHAR_DATA ) ;
		ticks += frame[2] ;
	}
	return ticks ;
}

static void yn_punch_recoil( PLAYER_WORK *w )
{
	YUN_LOCAL_W *y = YN_LW( w ) ;
	PLAYER_WORK *e = w->target_w ;
	int row, hop = w->routine_2 < 3 ;
	if( !e || !e->vital_new || !e->cg_adrs || e->routine_1 != PL_DAMAGE || e->dm_no || e->dm_at_w != w || e->hit_stop ) return ;
	row = ( e->dm_atck_no & ATCK_NO_MASK ) - YN_AT_BODY ;
	if( row != 33 && row != 34 ) return ;
	if( hop ) y->timer ^= 1 ;
	if( ( hop && y->timer ) || yn_recoil_left( e ) < ( hop ? 0 : yn_recoil_left( w ) ) + YN_PUNCH_LEAD ) e->cg_ctr ++ ;
}

/* Zesshou Hohou holds its last active picture until the hop lands.
   Senkyuutai uses a separate descent for its two higher versions. */
static void yn_rising( PLAYER_WORK *w )
{
	static const Float gravity[] = { -0.1875f, -0.15625f, -0.140625f } ;
	YUN_LOCAL_W *y = YN_LW( w ) ;
	int punch = w->pl_sp_type == YN_DASH_PUNCH, counter = w->pl_sp_type == YN_COUNTER ;
	int lv = counter ? 1 : y->lvl ;
	switch( w->routine_2 ){
	case 0:
		yn_start( w, counter ? 0 : 4 ) ;
		w->routine_2 = 1 ;
		pl_char_set( w, Char_Special, counter ? 36 : ( punch ? 3 : 6 ) + lv ) ;
		break ;
	case 1:
		pl_char_move( w ) ;
		if( punch && w->cg_prm ) yn_advance( w, w->cg_prm == 1 ? 6 : 26 ) ;
		if( w->cg_type ) break ;
		w->routine_2 = 2 ;
		if( punch ) yn_jump( w, 5 + 2 * lv, 2, 0, gravity[lv] ) ;
		else {
			yn_advance( w, 32 ) ;
			yn_jump( w, lv, 5 + 2 * lv, 0, lv ? -0.375f : -0.5f ) ;
		}
		break ;
	case 2:
		/* Land where the punch connected after a clean hit. */
		if( punch && ( w->hit_flag & ( HR_HIT | HR_GUARD | HR_ARMOR | HR_KIND_MASK ) ) == HR_HIT )
			w->spd.x = 0.0f ;
		yn_arc( w ) ;
		if( yn_landed( w ) ){
			yn_touch_down( w ) ;
			w->routine_2 = 3 ;
			if( punch ){
				w->cg_ctr = 1 ;
				pl_char_move( w ) ;
			} else pl_char_set( w, Char_Special, counter ? 38 : lv ? 12 + lv : 9 ) ;
		} else if( !punch && lv && w->spd.y < 0 && !y->stage ){
			y->stage = 1 ;
			pl_char_set( w, Char_Special, counter ? 37 : 9 + lv ) ;
		} else if( !punch || !w->cg_type ) pl_char_move( w ) ;
		break ;
	default:
		if( pl_char_move( w ) < 0 ) yn_end( w ) ;
		else if( punch ) yn_punch_recoil( w ) ;
		return ;
	}
	if( punch ) yn_punch_recoil( w ) ;
	yn_contact( w ) ;
}

static Float yn_limit( Float value, Float step )
{
	return value > step ? step : value < -step ? -step : value ;
}

/* A strike by the twins starts its own recoil. The host's stagger holds the
   first picture, so advance it here, then sway until the next strike lands.
   pl_damage clears routine_3 on every contact and the stagger does not use it. */
enum { YN_REACT_HIT = 1, YN_REACT_LIFT } ;
#define YN_HEAD_BACK 2
#define YN_DOUBLED_OVER 5
#define YN_KNOCKED_UP 10

static void yn_react( PLAYER_WORK *w, PLAYER_WORK *e, int lift )
{
	int row = e->dm_atck_no & ATCK_NO_MASK ;
	if( lift ){
		if( e->routine_3 != YN_REACT_LIFT ){
			e->routine_3 = YN_REACT_LIFT ;
			pl_char_set( e, Char_Damage, YN_KNOCKED_UP ) ;
		} else if( !e->hit_stop && !( e->cg_end_flag & CG_END ) ) pl_char_move( e ) ;
		return ;
	}
	if( !e->routine_3 ){
		/* Paired strikes share a parity, so both brothers cause one recoil.
		   The quick kicks use the shorter pictures. */
		int pose ;
		row -= row > YN_AT_YANG ? YN_AT_YANG : YN_AT_BODY + 70 ;
		pose = row & 1 ? YN_HEAD_BACK : YN_DOUBLED_OVER ;
		if( w->pl_sp_type != YN_SOURYUJIN && row > 2 ) pose -- ;
		e->routine_3 = YN_REACT_HIT ;
		pl_char_set( e, Char_Damage, pose ) ;
	} else if( !e->hit_stop && pl_char_move( e ) < 0 && e->char_no.b.grp != Char_Dizzy )
		pl_char_set( e, Char_Dizzy, 0 ) ;
}

/* Renew the host's eight-tick stagger only after the corresponding
   fighter or Yang has connected. Guarding, a trade, an interrupt or
   another player's blow breaks the link. The finisher uses normal launch. */
static void yn_series_target( PLAYER_WORK *w )
{
	PLAYER_WORK *e = w->target_w, *a = YN_LW( w )->yang ;
	int move = w->pl_sp_type, dive = move == YN_SOURYUJIN ;
	int maha = move == YN_MAHA || move == YN_MAHA2 || move == YN_MAHA3 ;
	Float x, y ;
	if( !e || e->routine_1 != PL_DAMAGE || e->dm_no != 19 || !e->vital_new || e->dm_at_w != w ) return ;
	if( e->dm_hit_w != w && ( !a || e->dm_hit_w != a || !yun_actor_active( w ) ) ) return ;
	if( maha ){
		if( w->routine_2 != 2 || !yun_actor_active( w ) || a->routine_1 > 1 ) return ;
		x = a->pos.x + yn_fwd( w, DOT_X( 44.0f ) ) ;
		y = e->ground_y ;
	} else if( dive ){
		if( w->routine_2 < 5 || w->routine_2 > 8 ) return ;
		if( w->routine_2 <= 5 ) YN_LW( w )->start_x = e->pos.x ;
		x = YN_LW( w )->start_x ;
		y = e->ground_y ;
		if( w->routine_2 == 8 ) y = w->pos.y + DOT_Y( 12.0f ) ;
	} else {
		if( w->routine_2 < 2 || w->routine_2 > 3 || YN_LW( w )->stage ) return ;
		x = w->pos.x + yn_fwd( w, DOT_X( 52.0f ) * w->scale.x ) ;
		y = w->pos.y + ( w->routine_2 == 3 ? DOT_Y( 18.0f ) : 0.0f ) ;
	}
	/* A confirmed hit pops short bodies up to the twins' waist. */
	if( e->size_top < 60 && y < e->ground_y + DOT_Y( 60 - e->size_top ) )
		y = e->ground_y + DOT_Y( 60 - e->size_top ) ;
	e->recover_timer = 8 ;
	e->pos.x += yn_limit( x - e->pos.x, DOT_X( 10.0f ) ) ;
	e->pos.y += yn_limit( y - e->pos.y, DOT_Y( 15.0f ) ) ;
	e->pl_stance = e->pos.y > e->ground_y ? STANCE_AIR : STANCE_STAND ;
	if( maha || dive ) yn_react( w, e, dive && w->routine_2 == 8 ) ;
}

static void yn_series( PLAYER_WORK *w )
{
	YUN_LOCAL_W *y = YN_LW( w ) ;
	int palm = w->pl_sp_type == YN_YOUHOU ;
	if( w->routine_2 >= 2 ){
		yn_hyper_tick( w ) ;
		yn_series_target( w ) ;
	}
	switch( w->routine_2 ){
	case 0:
		yn_start( w, 0 ) ;
		/* The rush always plays its longest version. Only the team hyper, which
		   asks for level 0, keeps the short one: it has to fit with the others. */
		y->lvl = palm || y->lvl ? 2 : 0 ;
		w->routine_2 = 1 ;
		pl_char_set( w, Char_Special, palm ? 28 : 22 + y->lvl ) ;
		return ;
	case 1:
		if( !yn_flash( w ) ) return ;
		w->routine_2 = 2 ;
		break ;
	case 2:
		if( pl_char_move( w ) < 0 ){
			yn_end( w ) ;
			return ;
		}
		break ;
	case 3:
		yn_arc( w ) ;
		if( yn_landed( w ) ){
			w->routine_2 = 4 ;
			yn_touch_down( w ) ;
			pl_char_set( w, Char_Special, 25 + y->lvl ) ;
		} else if( !y->stage && pl_char_move( w ) < 0 ){
			y->stage = 1 ;
			w->spd.x = yn_fwd( w, DOT_X( 4.0f ) ) ;
			w->atck_no = 0 ;
		}
		if( y->stage ) return ;
		break ;
	default:
		if( pl_char_move( w ) < 0 ) yn_end( w ) ;
		return ;
	}
	if( w->routine_2 == 2 ){
		if( w->cg_prm ) yn_advance( w, w->cg_prm == 1 ? 20 : -41 ) ;
		if( w->cg_type ){
			w->cg_type = 0 ;
			if( palm ) yn_advance( w, 20 ) ;
			else {
				w->routine_2 = 3 ;
				yn_jump( w, 6, 6, 0, -0.25f ) ;
			}
		}
	}
	yn_contact( w ) ;
}

static void yn_maha( PLAYER_WORK *w )
{
	YUN_LOCAL_W *y = YN_LW( w ) ;
	if( w->routine_2 >= 2 ){
		yn_hyper_tick( w ) ;
		yn_series_target( w ) ;
	}
	switch( w->routine_2 ){
	case 0:
		yn_start( w, 0 ) ;
		y->lvl = yun_hyper_cost( w->pl_sp_type ) - 1 ;
		w->routine_2 = 1 ;
		pl_char_set( w, Char_Special, 31 ) ;
		break ;
	case 1:
		if( yn_flash( w ) ){
			w->routine_2 = 2 ;
			yun_actor( w, YN_MAHA_ACTOR ) ;
		}
		break ;
	case 2:
		/* Once Yang's last blow lands, Yun recovers during the opponent's
		   fall. A guard, a miss or an interruption still waits for him. */
		if( !yun_actor_active( w ) || y->yang->routine_3 || ++y->timer > 360 ) w->routine_2 = 3 ;
		break ;
	default:
		if( pl_char_move( w ) < 0 ) yn_end( w ) ;
	}
}

static int yn_pair( PLAYER_WORK *w )
{
	PLAYER_WORK *e = w->catch_w ;
	if( !e || e->catch_w != w || e->routine_1 != PL_CAUGHT || e->catch_type ) return 0 ;
	w->catch_flag = 1 ;
	e->renda_cnt = 0 ;
	e->ukemi_flag = 120 ;
	e->catch_no |= CATCH_ESC_NG ;
	return 1 ;
}

static void yn_release( PLAYER_WORK *w, int attack )
{
	PLAYER_WORK *e = w->catch_w ;
	scr_excep_set( w, 0, 0 ) ;
	if( !e || e->catch_w != w || e->routine_1 != PL_CAUGHT || e->catch_type ) return ;
	e->dm_hit_w = w ;
	e->pl_stance = STANCE_AIR ;
	e->atck_no = attack ;
	e->pl_dir = w->pl_dir ;
	e->catch_type = attack == YN_AT_AIR ? 17 : 1 ;
}

/* A damage-free release into the existing vulnerable wait state. Both
   timers count together in caught_wait. A new blow interrupts it normally. */
static void yn_let_go( PLAYER_WORK *w, int ticks )
{
	PLAYER_WORK *e = w->catch_w ;
	scr_excep_set( w, 0, 0 ) ;
	if( !yn_pair( w ) ) return ;
	w->catch_flag = 0 ;
	e->catch_type = 12 ;
	e->routine_2 = 1 ;
	e->timer0 = e->recover_timer = ticks ;
	e->pos.y = e->ground_y ;
	e->pl_stance = STANCE_STAND ;
	e->pl_dir = e->disp_dir = !w->disp_dir ;
	e->rot[2] = e->rot_ofs_y = 0 ;
	e->dm_flag = -128 ;
	e->catch_ng_timer = 0 ;
	e->nml_catch_ng_timer = ticks + 5 ;
	yn_stop( e ) ;
	pl_char_set( e, Char_Damage, 2 ) ;
}

static PLAYER_WORK *yn_throw_check( PLAYER_WORK *w )
{
	PLAYER_WORK *e ;
	int air = w->pl_stance == STANCE_AIR ;
	if( w->act_st == N_NML_ATCK || !w->atck_level || w->pl_stance == STANCE_CROUCH ) return 0 ;
	if( w->atck_lever != KEY_FORWARD && w->atck_lever != KEY_BACK && !( air && ( w->atck_lever & KEY_DOWN ) ) ) return 0 ;
	e = pl_catch_ck( w ) ;
	if( e ) w->catch_no = air ? YN_AIR_P : w->atck_pk ? YN_GROUND_K : YN_GROUND_P ;
	return e ;
}

/* The kick throw plants a foot and sends the rival over to Yun's back, so there
   he faces away from the side the rival goes to. */
static void yn_throw_face( PLAYER_WORK *w, int right )
{
	w->pl_dir = w->disp_dir = right ^ ( ( w->catch_no & CATCH_NO_MASK ) == YN_GROUND_K ) ;
}

static void yn_throw_start( PLAYER_WORK *w, PLAYER_WORK *e )
{
	VEC3 ofs = { DOT_X( 35.0f ), DOT_Y( 54.0f ), 0.0f } ;
	int no = w->catch_no & CATCH_NO_MASK ;
	yn_throw_face( w, fighter_throw_begin( w, &YN_LW( w )->steer, ( e->pos.x > w->pos.x ) ^ ( no == YN_GROUND_K ) ) ) ;
	scr_excep_set( w, 5, 5 ) ;
	nage_hit_set( w, &ofs ) ;
	w->hit_stop = 8 ;
	catch_gauge_add( w ) ;
	yn_stop( w ) ;
	HIT_RESET( w ) ;
	/* O2 lets go first. Use its real late punch instead of dealing the
	   punch's damage from the grip. */
	if( no == YN_GROUND_P ) pl_char_set( w, Char_Special, 2 ) ;
	else pl_char_set( w, Char_Catch, no ) ;
}

static void yn_throw( PLAYER_WORK *w )
{
	int no = w->catch_no & CATCH_NO_MASK ;
	int ended = pl_char_move( w ) < 0 ;
	if( !w->routine_2 ){
		w->catch_flag = 1 ;
		if( w->cg_type || ended ){
			w->routine_2 = 1 ;
			if( no == YN_GROUND_P ) yn_let_go( w, 18 ) ;
			else if( no == YN_GROUND_K ){
				w->pl_dir ^= 1 ;
				yn_release( w, YN_AT_THROW_K ) ;
			} else {
				yn_release( w, YN_AT_AIR ) ;
				yn_jump( w, -2, 3, 0, -0.5f ) ;
			}
		}
	}
	if( no == YN_GROUND_P ) w->atck_no = w->cg_flag2 ;
	if( no == YN_AIR_P && w->routine_2 ){
		yn_arc( w ) ;
		if( yn_landed( w ) ){
			pl_land_set( w ) ;
			return ;
		}
	}
	if( ended ){
		pl_dir_set( w ) ;
		if( no == YN_AIR_P ) pl_jump_ret( w ) ;
		else pl_stop_stand_ret( w ) ;
	}
}

/* The dive carries the opponent to the floor, where they sway on their feet
   until Yang arrives. start_x keeps the centre of the pair. */
#define YN_DIVE_FALL DOT_Y( 14.0f )
#define YN_DIVE_STEP DOT_X( 8.0f )

static void yn_dive_hold( PLAYER_WORK *w, PLAYER_WORK *e )
{
	int air = e->pos.y > e->ground_y ;
	int pose = air ? YN_KNOCKED_UP : YN_HEAD_BACK ;
	e->pos.x += yn_limit( YN_LW( w )->start_x - e->pos.x, YN_DIVE_STEP ) ;
	e->pos.y += yn_limit( e->ground_y - e->pos.y, YN_DIVE_FALL ) ;
	e->pl_stance = e->pos.y > e->ground_y ? STANCE_AIR : STANCE_STAND ;
	e->pl_dir = e->disp_dir = !w->disp_dir ;
	e->rot[2] = e->rot_ofs_y = 0 ;
	if( w->prio < e->prio ){
		Sint8 prio = e->prio ;
		e->prio = w->prio ;
		w->prio = prio ;
	}
	if( e->catch_grip_old != pose ){
		e->catch_grip_old = pose ;
		pl_char_set( e, Char_Damage, pose ) ;
	} else if( air ){
		if( !( e->cg_end_flag & CG_END ) ) pl_char_move( e ) ;
	} else if( pl_char_move( e ) < 0 && e->char_no.b.grp != Char_Dizzy ) pl_char_set( e, Char_Dizzy, 0 ) ;
}

static void yn_hold( PLAYER_WORK *e )
{
	PLAYER_WORK *w = e->catch_w ;
	if( !w ) return ;
	if( w->act_st == N_SUPER && w->pl_sp_type == YN_SOURYUJIN ) yn_dive_hold( w, e ) ;
	else catch_pos_set( w, e ) ;
}

/* Tenshin moves the thrower around a planted victim. Grip positions
   6..14 describe the victim relative to Yun, including negative heights. */
static void yn_tenshin( PLAYER_WORK *w )
{
	YUN_LOCAL_W *y = YN_LW( w ) ;
	PLAYER_WORK *e ;
	int grip ;
	switch( w->routine_2 ){
	case 0:
		yn_start( w, 0 ) ;
		w->routine_2 = 1 ;
		pl_char_set( w, Char_Special, 29 ) ;
		break ;
	case 1:
		pl_char_move( w ) ;
		if( !w->cg_type ) break ;
		w->cg_type = 0 ;
		e = pl_catch_ck( w ) ;
		if( !e ){
			w->routine_2 = 3 ;
			pl_char_set( w, Char_Special, 30 ) ;
			break ;
		}
		w->routine_2 = 2 ;
		w->catch_no = CATCH_ESC_NG ;
		y->start_x = e->pos.x ;
		pl_sp_catch_set( w, e ) ;
		pl_gauge_add( w, 4 ) ;
		yn_voice( w, 8 ) ;
		break ;
	case 2:
		if( !yn_pair( w ) ){
			yn_touch_down( w ) ;
			yn_end( w ) ;
			return ;
		}
		pl_char_move( w ) ;
		grip = ( Uint8 )w->cg_rival ;
		if( grip >= 6 && grip <= 14 ){
			CATCH_POS *pos = &( *w->catch_pos_tbl )[grip] ;
			w->pos.x = y->start_x + yn_fwd( w, DOT_X( pos->x ) ) ;
			w->pos.y = w->ground_y - DOT_Y( pos->y ) ;
			pl_wall_ck( w ) ;
		}
		w->push_ng_timer = w->catch_ng_timer = 2 ;
		if( w->cg_type ){
			w->routine_2 = 3 ;
			w->pl_dir ^= 1 ;
			w->disp_dir = w->pl_dir ;
			w->pos.y = w->ground_y ;
			yn_let_go( w, 22 ) ;
		}
		break ;
	default:
		if( pl_char_move( w ) < 0 ) yn_end( w ) ;
	}
}

/* A dive that joins a combo keeps every hit for this share of the damage,
   in 32nds. Yang's blows read the rate of his owner. */
#define YN_DIVE_COMBO 18

/* Hiten Souryujin: a guarded dive bounces. A clean hit on the opposing
   point holds them only until Yang lands. After the release both actors
   strike with their own boxes. A stale or purged actor cannot block Yun. */
static int yn_dive_confirm( PLAYER_WORK *w, PLAYER_WORK *e )
{
	YUN_LOCAL_W *y = YN_LW( w ) ;
	Float room = DOT_X( 108.0f ) ;
	if( !e || ( w->hit_flag & ( HR_HIT | HR_GUARD | HR_ARMOR | HR_KIND_MASK ) ) != HR_HIT ||
			e->dm_at_w != w || e->dm_atck_no != YN_AT_BODY + 82 || !e->vital_new ||
			e->routine_1 != PL_DAMAGE || e->dm_no != 19 ) return 0 ;
	yn_stop( w ) ;
	pl_dir_set( w ) ;
	w->atck_no = 0 ;
	w->atck_pow = e->combo_dm_cnt > 1 ? ( w->atck_plus ? w->atck_plus : 32 ) * YN_DIVE_COMBO / 32 : 0 ;
	w->routine_2 = 4 ;
	w->catch_no = CATCH_ESC_NG ;
	/* Leave room for a brother on either side, even in a corner. */
	y->start_x = e->pos.x ;
	if( y->start_x < scr_work.stage_left + room ) y->start_x = scr_work.stage_left + room ;
	if( y->start_x > scr_work.stage_right - room ) y->start_x = scr_work.stage_right - room ;
	y->timer = 0 ;
	pl_sp_catch_set( w, e ) ;
	yn_voice( w, 31 ) ;
	/* Keep vertical tracking while the pair descends from a super jump. */
	scr_excep_set( w, 1, 0 ) ;
	if( !yun_actor( w, YN_TWIN_ACTOR ) ) y->landed = 1 ;
	return 1 ;
}

/* Fall with the opponent, then keep the source's distance from the centre. */
static int yn_dive_ready( PLAYER_WORK *w, PLAYER_WORK *e )
{
	YUN_LOCAL_W *y = YN_LW( w ) ;
	CATCH_POS *pos ;
	if( !y->stage ){
		w->pos.y -= YN_DIVE_FALL ;
		if( w->pos.y <= w->ground_y ){
			y->stage = 1 ;
			yn_touch_down( w ) ;
			pl_char_set( w, Char_Special, 35 ) ;
			yun_effect( w, 5 ) ;
		}
	}
	pos = &( *w->catch_pos_tbl )[y->stage ? ( w->cg_rival & 127 ) : 0] ;
	w->pos.x += yn_limit( y->start_x + yn_fwd( w, y->stage ? DOT_X( pos->x ) : DOT_X( -64.0f ) ) - w->pos.x, YN_DIVE_STEP ) ;
	return y->stage && e->pos.y <= e->ground_y ;
}

/* The joint kick cannot be recovered from in the air. The opponent reaches
   the floor after both brothers. */
static void yn_dive_finish( PLAYER_WORK *w )
{
	PLAYER_WORK *e = w->target_w ;
	int row ;
	if( w->routine_2 != 8 || YN_LW( w )->partner_done || !e || e->routine_1 != PL_DAMAGE ||
			e->dm_at_w != w || !e->vital_new || e->dm_no == 19 ) return ;
	row = e->dm_atck_no & ATCK_NO_MASK ;
	if( row != YN_AT_BODY + 81 && row != YN_AT_YANG + 11 ) return ;
	YN_LW( w )->partner_done = 1 ;
	e->recover_ng_flag = 1 ;
	scr_work.quake_level = scr_work.quake_flag = 1 ;
}

static void yn_dive( PLAYER_WORK *w )
{
	YUN_LOCAL_W *y = YN_LW( w ) ;
	PLAYER_WORK *e = w->target_w ;
	if( w->routine_2 >= 2 ){
		yn_hyper_tick( w ) ;
		yn_series_target( w ) ;
		yn_dive_finish( w ) ;
	}
	switch( w->routine_2 ){
	case 0:
		yn_start( w, 0 ) ;
		y->lvl = 2 ;
		w->routine_2 = 1 ;
		pl_char_set( w, Char_Special, 32 ) ;
		return ;
	case 1:
		if( yn_flash( w ) ){
			w->routine_2 = 2 ;
			yn_jump( w, 4, 0, 0, -0.5f ) ;
			yn_voice( w, 11 ) ;
		}
		return ;
	case 2:
		if( w->hit_flag & HR_GUARD ){
			w->routine_2 = 3 ;
			yn_jump( w, -3, 6, 0, -0.375f ) ;
			pl_char_set( w, Char_Special, 33 ) ;
			break ;
		}
		if( yn_dive_confirm( w, e ) ) return ;
		/* fall through */
	case 3:
		pl_char_move( w ) ;
		yn_arc( w ) ;
		if( yn_landed( w ) ){
			yn_touch_down( w ) ;
			pl_char_set( w, Char_Special, 34 ) ;
			/* The host resolves the last contact after this step. */
			y->stage = w->routine_2 == 2 ;
			w->routine_2 = 9 ;
		}
		break ;
	case 4:
		if( !yn_pair( w ) || w->catch_w != e ){
			scr_excep_set( w, 0, 0 ) ;
			yn_end( w ) ;
			return ;
		}
		if( !yn_dive_ready( w, e ) ) return ;
		if( !y->landed && yun_actor_active( w ) && ++y->timer < 60 ) return ;
		pl_char_move( w ) ;
		if( w->cg_flag2 == YN_AT_BODY + 76 ){
			yn_let_go( w, 12 ) ;
			pl_char_set( e, Char_Dizzy, 0 ) ;
			w->routine_2 = 5 ;
		}
		break ;
	case 5:
	case 6:
	case 7:
		if( pl_char_move( w ) < 0 ){
			yn_end( w ) ;
			return ;
		}
		if( w->routine_2 == 5 && w->cg_type ) w->routine_2 = 6 ;
		else if( w->routine_2 == 6 ){
			if( w->cg_type ) w->pos.x -= yn_fwd( w, DOT_X( 3.0f ) ) ;
			else w->routine_2 = 7 ;
		} else if( w->routine_2 == 7 && w->cg_type ){
			w->routine_2 = 8 ;
			yn_jump( w, 8, 8, 0, -0.375f ) ;
		}
		break ;
	case 8:
		if( w->cg_type ) pl_char_move( w ) ;
		yn_arc( w ) ;
		if( yn_landed( w ) ){
			w->routine_2 = 9 ;
			yn_touch_down( w ) ;
			y->stage = 0 ;
		}
		break ;
	default:
		if( y->stage ){
			y->stage = 0 ;
			if( yn_dive_confirm( w, e ) ) return ;
		}
		if( pl_char_move( w ) < 0 ) yn_end( w ) ;
		return ;
	}
	yn_contact( w ) ;
}

static void yn_snap( PLAYER_WORK *w )
{
	YUN_LOCAL_W *y = YN_LW( w ) ;
	if( !w->routine_2 ){
		yn_start( w, 0 ) ;
		w->routine_2 = 1 ;
		pl_color_set( w, 0 ) ;
		w->atck_no = YN_AT_SNAP ;
		pl_char_set( w, YN_NORMAL, YN_SNAP_POSE ) ;
		return ;
	}
	if( ++y->timer == 3 ){
		VEC3 ofs = { 25.0f, 165.0f, 0 } ;
		pl_snap_flash( w, &ofs ) ;
	}
	if( pl_char_move( w ) < 0 ) yn_end( w ) ;
}

static void yn_special( PLAYER_WORK *w )
{
	switch( w->pl_sp_type ){
	case YN_SHOULDER: case YN_PALM: case YN_FEINT: yn_ground( w ) ; break ;
	case YN_DASH_PUNCH: case YN_UPKICKS: case YN_COUNTER: yn_rising( w ) ; break ;
	case YN_TENSHIN: yn_tenshin( w ) ; break ;
	case YN_RENGEKI: case YN_YOUHOU: yn_series( w ) ; break ;
	case YN_MAHA: case YN_MAHA2: case YN_MAHA3: yn_maha( w ) ; break ;
	case YN_SOURYUJIN: yn_dive( w ) ; break ;
	case YN_SNAP: yn_snap( w ) ; break ;
	case YN_TAUNT:
		if( !w->routine_2 ){
			yn_stop( w ) ;
			pl_dir_set( w ) ;
			w->routine_2 = 1 ;
			w->pl_stance = STANCE_STAND ;
			w->pos.y = w->ground_y ;
			w->atck_no = 0 ;
			/* CvS2 grants gauge to the opponent, once per taunt.
			   Use the C-groove value in the same units as the specials. */
			if( w->target_w ) pl_gauge_add( w->target_w, 21 ) ;
			pl_char_set( w, Char_Extra, 6 ) ;
		} else if( pl_char_move( w ) < 0 ) yn_end( w ) ;
		break ;
	default: yn_end( w ) ; break ;
	}
}

static int yn_hyper( int m )
{
	return m == YN_RENGEKI || m == YN_YOUHOU || m == YN_MAHA || m == YN_SOURYUJIN ||
		m == YN_MAHA2 || m == YN_MAHA3 ;
}

static void yn_request( PLAYER_WORK *w, int move, int level )
{
	YUN_LOCAL_W *y = YN_LW( w ) ;
	y->lvl = level ;
	memset( &y->input, 0, sizeof( y->input ) ) ;
	w->pl_sp_type = move ;
	if( move != YN_SNAP ) w->atck_level = level != 0 ;
	w->atck_pk = move == YN_UPKICKS || move == YN_COUNTER || move == YN_TENSHIN ||
			move == YN_MAHA || move == YN_MAHA2 || move == YN_MAHA3 || move == YN_SOURYUJIN ;
	w->routine_1 = PL_NORM ;
	act_st_set( w, yn_hyper( move ) || move == YN_SNAP ? N_SUPER : N_SPECIAL ) ;
	w->routine_2 = w->routine_3 = 0 ;
}

static unsigned yn_buttons( int keys )
{
	return ( keys & KEY_LP ? YN_LP : 0 ) | ( keys & KEY_HP ? YN_HP : 0 ) |
		( keys & KEY_LK ? YN_LK : 0 ) | ( keys & KEY_HK ? YN_HK : 0 ) ;
}

static void yn_sample( PLAYER_WORK *w )
{
	int s = w->pl_sw_new ;
	int dir = 5 + ( s & KEY_FORWARD ? 1 : 0 ) - ( s & KEY_BACK ? 1 : 0 ) +
		( s & KEY_UP ? 3 : 0 ) - ( s & KEY_DOWN ? 3 : 0 ) ;
	yun_input_step( &YN_LW( w )->input, dir, yun_edges( yn_buttons( s ), yn_buttons( w->pl_sw_old ) ) ) ;
}

static YunCommand yn_command( PLAYER_WORK *w, int delay )
{
	int ground = delay || w->pl_stance != STANCE_AIR ;
	int special = !delay && sp_ok_ck( w ) ;
	int hyper = delay || sp_ok_hyper_ck( w ) ;
	int free = !yun_actor_active( w ) ;
	if( !delay && w->act_st == N_NML_ATCK && YN_LW( w )->normal == YN_CHAIN_BACK &&
			( !YN_LW( w )->cancel || w->cancel_timer <= 0 ) ) special = hyper = 0 ;
	if( !delay && w->act_st == N_SPECIAL && !( w->hit_flag & ( HR_HIT | HR_GUARD ) ) ) hyper = 0 ;
	if( w->cpu_flag ){
		int move = w->cpu_sp_no ;
		if( w->cpu_sp_flag && ground ){
			if( special && ( unsigned )move <= YN_TENSHIN )
				return ( YunCommand ){ move, w->cpu_atck_level > 2 ? 2 : w->cpu_atck_level } ;
			if( hyper && yn_hyper( move ) && move != YN_SOURYUJIN && *w->gauge_level >= yun_hyper_cost( move ) &&
					( free || ( move != YN_MAHA && move != YN_MAHA2 && move != YN_MAHA3 ) ) )
				return ( YunCommand ){ move, move == YN_RENGEKI ? 2 : yun_hyper_cost( move ) - 1 } ;
		}
		return ( YunCommand ){ -1, 0 } ;
	}
	return yun_command( &YN_LW( w )->input, ground, special, hyper, *w->gauge_level, free ) ;
}

static void yn_commands( PLAYER_WORK *w )
{
	YunCommand cmd ;
	if( !w->cpu_flag ) yn_sample( w ) ;
	if( yun_step_locked( w ) ) return ;
	if( pl_v_combi_ck( w ) || pl_assist_ck( w ) || pl_change_ck( w ) || pl_vcounter_ck( w ) ) return ;
	cmd = yn_command( w, 0 ) ;
	if( cmd.move >= 0 ){
		yn_request( w, cmd.move, cmd.level ) ;
		return ;
	}
	if( pl_snapback_ck( w ) && *w->gauge_level ){
		yn_request( w, YN_SNAP, 2 ) ;
		return ;
	}
	if( pl_chouhatsu_ck( w, YN_TAUNT ) ){
		yn_request( w, YN_TAUNT, 0 ) ;
		return ;
	}
	pl_dash_ck( w ) ;
	pl_sjump_ck( w ) ;
}

static void yn_delay_init( PLAYER_WORK *w )
{
	memset( &YN_LW( w )->input, 0, sizeof( YN_LW( w )->input ) ) ;
}

static int yn_delay( PLAYER_WORK *w )
{
	YUN_LOCAL_W *y = YN_LW( w ) ;
	YunCommand cmd ;
	if( !w->cpu_flag ) yn_sample( w ) ;
	cmd = yn_command( w, 1 ) ;
	if( cmd.move < 0 ) return 0 ;
	w->delay_sp_type = cmd.move ;
	y->lvl = cmd.level ;
	memset( &y->input, 0, sizeof( y->input ) ) ;
	return 1 ;
}

static void yn_assist( PLAYER_WORK *w )
{
	int move = w->pl_personal == 0 ? YN_UPKICKS : w->pl_personal == 1 ? YN_DASH_PUNCH : YN_PALM ;
	yn_request( w, w->team_type == 3 ? YN_COUNTER : move, 1 ) ;
}

static void yn_unison( PLAYER_WORK *w )
{
	/* Each team member supplies one bar. Keep the fixed level 3 moves
	   for individual commands and three-bar delayed entries. */
	yn_request( w, w->pl_personal == 1 && !yun_actor_active( w ) ? YN_MAHA : YN_RENGEKI, 0 ) ;
}

static void yn_step( PLAYER_WORK *w )
{
	YUN_LOCAL_W *y = YN_LW( w ) ;
	int back = w->act_st == N_BACK_DASH ;

	/* Read attacks from the forward hop as grounded inputs. Motion
	   commands take priority before the normal entry brakes the dash. */
	if( !back && w->routine_2 < YN_STEP_RECOVERY && ( w->pl_now_lvbt & KEY_ATCK ) ){
		Uint8 stance = w->pl_stance ;
		YunCommand cmd ;
		w->pl_stance = STANCE_STAND ;
		cmd = yn_command( w, 0 ) ;
		if( cmd.move < 0 && pl_nml_atck_ck( w ) ) return ;
		w->pl_stance = stance ;
		if( cmd.move >= 0 ){
			yn_request( w, cmd.move, cmd.level ) ;
			yn_special( w ) ;
			return ;
		}
	}
	switch( w->routine_2 ){
	case 0:
		w->routine_2 = YN_STEP_START ;
		y->timer = back ? 3 : 2 ;
		yn_stop( w ) ;
		pl_smoke_set( w ) ;
		break ;
	case YN_STEP_START:
		pl_char_move( w ) ;
		if( --y->timer > 0 ) break ;
		w->routine_2 = YN_STEP_MOVE ;
		if( back ){
			w->spd.x = yn_fwd( w, DOT_X( -4.5f ) ) ;
			w->acc.x = yn_fwd( w, DOT_X( 0.0625f ) ) ;
			y->timer = 28 ;
		} else {
			yn_jump( w, 6.5f, 4.5f, -0.0625f, -0.5f ) ;
			pl_se_req( w, 50 ) ;
		}
		break ;
	case YN_STEP_MOVE:
		if( w->cg_ctr > 0 ) pl_char_move( w ) ;
		yn_arc( w ) ;
		if( back ? --y->timer > 0 : !yn_landed( w ) ) break ;
		if( back ) yn_stop( w ) ;
		else yn_touch_down( w ) ;
		pl_char_set( w, Char_Dash, back ? 3 : 2 ) ;
		w->routine_2 = YN_STEP_RECOVERY ;
		break ;
	default:
		if( pl_char_move( w ) < 0 ) pl_stop_stand_ret( w ) ;
	}
}

static void yn_tag( PLAYER_WORK *w )
{
	if( !w->routine_2 ){
		w->routine_2 = 1 ;
		pl_color_set( w, 0 ) ;
		w->pl_stance = STANCE_AIR ;
		w->spd.x = yn_fwd( w, DOT_X( 18.0f ) ) ;
		w->acc.x = 0.0f ;
		w->spd.y = DOT_Y( 2.0f ) ;
		w->acc.y = -DOT_Y( 0.375f ) ;
		w->atck_no = YN_AT_TAG ;
		HIT_RESET( w ) ;
		pl_char_set( w, Char_Extra, 8 ) ;
		host_fighter_cry( w, FIGHTER_VOICE_TAG_IN ) ;
	} else if( w->routine_2 == 1 ){
		pl_char_move( w ) ;
		yn_arc( w ) ;
		if( pl_land_ck( w ) ){
			w->routine_2 = 2 ;
			yn_touch_down( w ) ;
			pl_char_set( w, Char_Extra, 9 ) ;
		}
	} else if( pl_char_move( w ) < 0 ){
		pl_color_set( w, 0 ) ;
		pl_stop_stand_ret( w ) ;
	}
}

static int yn_cpu_confirm( PLAYER_WORK *w, int skill )
{
	PLAYER_WORK *e = w->target_w ;
	int key ;

	if( !e->vital_new || e->routine_1 != PL_DAMAGE || e->dm_at_w != w ) return 0 ;
	if( w->act_st == N_SPECIAL && w->pl_sp_type == YN_SHOULDER && w->cancel_timer &&
			skill >= 4 && *w->gauge_level && w->pl_stance != STANCE_AIR ){
		w->cpu_sp_flag = 1 ;
		w->cpu_sp_no = YN_RENGEKI ;
		w->cpu_atck_level = 2 ;
		return 1 ;
	}
	if( w->act_st == N_SJUMP_AIR && w->sjump_flag && w->spd.y > 0.0f &&
			( e->dm_atck_no & ATCK_NO_MASK ) == YN_AT_LAUNCH ){
		if( w->pos.y - w->ground_y > DOT_Y( 44.0f ) ) w->pad_sw.now = KEY_LP ;
		return 1 ;
	}
	if( w->act_st != N_NML_ATCK || !( w->hit_flag & HR_HIT ) || w->hit_flag & HR_GUARD ) return 0 ;
	switch( w->atck_no & ATCK_NO_MASK ){
	case ATCK_STAND_LP :
	case ATCK_CROUCH_LK : key = KEY_DOWN | KEY_HP ; break ;
	case YN_AT_LAUNCH :
		w->jump_dir = -1 ;
		key = KEY_UP ;
		break ;
	case ATCK_JUMP_LP : key = KEY_LK ; break ;
	case ATCK_JUMP_LK : key = skill < 2 ? KEY_HP : KEY_LP ; break ;
	case ATCK_JUMP_MP : key = KEY_LK ; break ;
	case ATCK_JUMP_MK :
		key = KEY_HK ;
		break ;
	default : return 0 ;
	}
	w->pad_sw.now = key ;
	return 1 ;
}

const FighterCpu yun_cpu = {
	.close = 114, .reach = 232, .grab = 98,
	.finisher_cost = 3, .confirm = yn_cpu_confirm
} ;
static void yn_tick( PLAYER_WORK *w )
{
	YUN_LOCAL_W *y = YN_LW( w ) ;
	int right ;
	if( fighter_throw_turn( w, &y->steer, &right ) ) yn_throw_face( w, right ) ;
	if( w->cg_flag1 && w->cg_flag1 <= 17 ){
		yun_effect( w, 4 ) ;
		w->cg_flag1 = 0 ;
	}
	if( w->routine_1 != PL_NORM || w->act_st != N_SUPER || w->pl_sp_type != YN_SOURYUJIN ) w->atck_pow = 0 ;
	if( w->routine_1 != PL_NORM || w->act_st != N_NML_ATCK ){
		y->normal = 0xff ;
		y->chain = y->cancel = 0 ;
		return ;
	}
	if( w->atck_type == 2 ) pl_jump_hit_ck( w ) ;
	if( y->normal == YN_CHAIN_HP )
		w->chain_tbl = w->pl_sw_new & KEY_BACK ? yn_back_finish : yn_chain[2] ;
	if( y->normal == 8 && ( w->hit_flag & HR_HIT ) && ( w->pl_sw_new & KEY_UP ) ) w->sjump_w.ok_flag = 2 ;
	if( y->normal == YN_CHAIN_BACK && w->hit_flag && !y->cancel ){
		y->cancel = 1 ;
		w->cancel_timer = 6 ;
	}
}

static void yn_reset( PLAYER_WORK *w )
{
	YUN_LOCAL_W *y = YN_LW( w ) ;
	if( !w->be_flag || w->team_no ) yn_delay_init( w ) ;
	y->normal = 0xff ;
	y->cancel = y->chain = 0 ;
}

typedef void ( *YN_ACTION )( PLAYER_WORK * ) ;
static YN_ACTION const yun_actions[28] = {
	yn_tick, yn_commands, yn_normal_set, yn_normal, yn_step, yn_step,
	yun_appear, yun_win, yn_special, ( YN_ACTION )yn_throw_check,
	( YN_ACTION )yn_throw_start, yn_throw, yn_hold, ( YN_ACTION )yn_delay,
	yn_tag, 0, yn_unison, yn_unison, yn_assist, yn_assist,
	[TBL_TLOCAL_INIT] = yn_reset, [TBL_DELAY_INIT] = yn_delay_init
} ;

void yun_tbl_set( PLAYER_WORK *w )
{
	int i ;
	for( i = 0 ; i < 28 ; ++i ) w->pl_tbl[i] = yun_actions[i] ;
	memset( YN_LW( w ), 0, sizeof( YUN_LOCAL_W ) ) ;
	YN_LW( w )->normal = 0xff ;
}
#endif
