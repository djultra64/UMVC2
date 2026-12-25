/* Vega / Claw. Native Ultimate player work and team actions, with the
   animation events, charge motions and equipment from the local PL08. */
#if defined(HOST_PORT) && defined(TARGET_DC)
#include "player.h"
#include "pl_char.h"
#include "vega_def.h"
#include "kyosuke_moves.h"
#include "maki_moves.h"
#include "fighter_audio.h"
#include "fighter_cpu.h"
#include "fighter_throw.h"
#include "training_boxes.h"

_Static_assert( sizeof( VEGA_LOCAL_W ) <= sizeof( ( ( PLAYER_WORK * )0 )->tlocal ), "Vega work exceeds tlocal" );
_Static_assert( VG_AT_LAUNCH == ATCK_CROUCH_HP, "Vega launches with crouching HP" );
extern int host_fighter_cry( PLAYER_WORK *w, int what );

enum { VG_NORMAL = 25, VG_WALL_POSE = 35, VG_SNAP_POSE = 36 };
enum { VG_GROUND_P, VG_GROUND_K, VG_AIR_P, VG_AIR_K };

static int vg_hyper_ok( PLAYER_WORK *w, int move ) ;

static Float vg_fwd( PLAYER_WORK *w, Float distance )
{
	return w->pl_dir ? distance : -distance ;
}

static void vg_arc( PLAYER_WORK *w )
{
	w->pos.x += w->spd.x ;
	w->spd.x += w->acc.x ;
	w->pos.y += w->spd.y ;
	w->spd.y += w->acc.y ;
}

static void vg_stop( PLAYER_WORK *w )
{
	w->spd.x = w->spd.y = w->acc.x = w->acc.y = 0.0f ;
}

static void vg_jump( PLAYER_WORK *w, Float x, Float y, Float ax, Float ay )
{
	pl_air_set( w ) ;
	w->spd.x = vg_fwd( w, DOT_X( x ) ) ;
	w->spd.y = DOT_Y( y ) ;
	w->acc.x = vg_fwd( w, DOT_X( ax ) ) ;
	w->acc.y = DOT_Y( ay ) ;
}

static int vg_landed( PLAYER_WORK *w )
{
	return w->pos.y <= w->ground_y && w->spd.y <= 0.0f ;
}

static void vg_touch_down( PLAYER_WORK *w )
{
	w->pos.y = w->ground_y ;
	vg_stop( w ) ;
	w->pl_stance = STANCE_STAND ;
	pl_land_ef_set( w ) ;
}

static void vg_end( PLAYER_WORK *w )
{
	w->delay_flag = w->delay_timer = 0 ;
	w->hyper_bg = w->hyper_bg_tm = 0 ;
	w->cancel_timer = 0 ;
	w->atck_no = 0 ;
	if( w->pl_stance == STANCE_AIR ) pl_jump_ret( w ) ;
	else pl_stop_stand_ret( w ) ;
}

static void vg_start( PLAYER_WORK *w, int gauge )
{
	VEGA_LOCAL_W *v = VG_LW( w ) ;
	v->flash = v->stage = v->contact = v->count = 0 ;
	v->turn = 0 ;
	v->timer = 0 ;
	w->atck_no = 0 ;
	pl_dir_set( w ) ;
	w->pos.y = w->ground_y ;
	w->pl_stance = STANCE_STAND ;
	w->sjump_flag = 0 ;
	vg_stop( w ) ;
	HIT_RESET( w ) ;
	pl_sp_ef_set( w ) ;
	pl_gauge_add( w, gauge ) ;
	if( w->team_type == 6 ){
		w->stop_move_flag = 0xff ;
		w->stop_move_timer = 16 ;
	}
}

static void vg_hyper_tick( PLAYER_WORK *w )
{
	w->delay_timer = 2 ;
	w->hyper_bg_tm = 5 ;
}

/* PL08 marks the long freeze with type 1. The engine holds time itself. */
static int vg_flash( PLAYER_WORK *w )
{
	VEGA_LOCAL_W *v = VG_LW( w ) ;
	VEC3 ofs = { DOT_X( 20.0f ), DOT_Y( 60.0f ), 0.0f } ;
	vg_hyper_tick( w ) ;
	w->stop_move_timer = w->team_type == 6 ? 2 : 0 ;
	pl_char_move( w ) ;
	if( !v->flash && w->cg_type ){
		v->flash = 1 ;
		w->stop_move_flag = w->stop_move_timer = 0 ;
		pl_hyper_start( w, &ofs, vega_hyper_cost( w->pl_sp_type ) ) ;
		w->cg_ctr = 6 ;
	}
	return v->flash && !w->cg_type ;
}

/* No new strike when the base of the last slash replaces its tip, or
   when Sky High changes from travel to the extended arm after contact. */
static void vg_contact( PLAYER_WORK *w )
{
	VEGA_LOCAL_W *v = VG_LW( w ) ;
	int source = ( v->lost & VEGA_NO_CLAW ) ? ( Uint16 )w->cg_rival >> 8 : ( Uint8 )w->cg_rival ;
	if( !w->cg_flag2 ) w->atck_no = 0 ;
	else {
		if( !w->atck_no || source != v->contact ){ HIT_RESET( w ) ; }
		w->atck_no = w->cg_flag2 ;
	}
	v->contact = source ;
}

/* Common Marvel chains with per-animation PL08 alternatives. */
static Sint8 normal_chain[3][4] = {
	{ 1, 2, 1, 2 }, { -1, 2, -1, 2 }, { -1, -1, -1, -1 }
} ;
static Sint8 sj_punch_chain[3][4] = {
	{ 1, 2, 0, 2 }, { -1, 2, 1, 2 }, { -1, -1, -1, 2 }
} ;

/* CvS2 measures from Vega to the near side of the rival's push box
   (target_dist) and picks the near heavy punch under 58 units
   (pl08_nml_p00). Place the box as pl_push does. Negative: behind him. */
static Float vg_rival_gap( PLAYER_WORK *w )
{
	PLAYER_WORK *e = w->target_w ;
	HIT_BOX *b ;
	Float x, gap ;
	if( !e || !e->hit_box_tbl ) return DOT_X( 999.0f ) ;
	b = e->hit_box_tbl + e->pl_stance + PUSH_BOX ;
	x = b->x * e->scale.x * 1.6666666f ;
	if( e->pl_dir ) x = -x ;
	gap = vg_fwd( w, e->pos.x + x - w->pos.x ) ;
	return gap < 0.0f ? gap + DOT_X( b->w ) : gap - DOT_X( b->w ) ;
}

/* Each tick of the near launcher's wind-up closes an even share of the
   gap between the push boxes, so the stroke (type 1) lands even on a rival
   still knocked back by a chained hit. Stage counts the wind-up ticks. */
static void vg_launch_step( PLAYER_WORK *w )
{
	VEGA_LOCAL_W *v = VG_LW( w ) ;
	HIT_BOX *own = w->hit_box_tbl + w->pl_stance + PUSH_BOX ;
	Float step ;
	if( w->cg_type ){
		v->stage = VG_LAUNCH_WINDUP ;
		return ;
	}
	step = ( vg_rival_gap( w ) - DOT_X( own->w ) ) / ( VG_LAUNCH_WINDUP - v->stage++ ) ;
	if( step > DOT_X( VG_LAUNCH_STEP ) ) step = DOT_X( VG_LAUNCH_STEP ) ;
	if( step > 0.0f ) w->pos.x += vg_fwd( w, step ) ;
}

static void vg_normal_set( PLAYER_WORK *w )
{
	VEGA_LOCAL_W *v = VG_LW( w ) ;
	int level = w->nml_no, kick = w->atck_pk != 0 ;
	int air = w->atck_type == 1 || w->atck_type == 2 ;
	int sj = w->atck_type == 2 ;
	int crouch = w->pl_stance == STANCE_CROUCH ;
	int base = ( air ? ATCK_JUMP_LP : crouch ? ATCK_CROUCH_LP : ATCK_STAND_LP ) + ( kick ? 3 : 0 ) ;
	int group = Char_Stand_P + base / 3, no ;

	if( ( unsigned )level > 2 ) level = 0 ;
	if( air ){
		int mask = kick ? JATK_K_MASK : JATK_P_MASK ;
		if( !( w->jump_atk_cnt & mask ) && !sj ) return ;
		if( w->jump_atk_cnt & mask ) w->jump_atk_cnt -= kick ? 0x10 : 1 ;
	} else {
		pl_brake_set( w ) ;
		w->routine_2 = 0 ;
	}
	v->normal = v->stage = 0 ;
	w->atck_no = base + level ;
	no = level + ( sj ? 3 : 0 ) ;
	if( !air && !kick && !level && ( v->lost & VEGA_NO_CLAW ) ){
		group = VG_NORMAL ;
		no = crouch ? 34 : 33 ;
	} else if( air && !sj && w->jump_dir >= 0 && kick && !level ){
		group = VG_NORMAL ;
		no = 27 ;
		w->atck_no = VG_AT_JUMP_LK ;
	} else if( !air && kick ){
		if( crouch && level == 2 ){
			/* Like Jill's, the slide slows to rest within its sliding
			   frames (type 1, 12 ticks): 156 units against Jill's 144
			   and M. Bison's 145. */
			v->normal = 17 ;
			w->spd.x = vg_fwd( w, DOT_X( 14.4f ) ) ;
			w->acc.x = vg_fwd( w, -DOT_X( 1.2f ) ) ;
		} else if( !crouch && level && ( w->atck_lever & KEY_FORWARD ) ){
			group = VG_NORMAL ;
			no = v->normal = level == 1 ? 31 : 30 ;
			w->atck_no = level == 1 ? VG_AT_FORWARD_MK : VG_AT_FORWARD_HK ;
		}
	} else if( crouch && level == 2 ){
		Float gap = vg_rival_gap( w ) ;
		if( gap < DOT_X( VG_LAUNCH_NEAR ) && gap > -DOT_X( VG_LAUNCH_NEAR ) ){
			/* The launcher keeps its attack row. vg_launch_step closes in. */
			group = VG_NORMAL ;
			no = v->normal = VG_LAUNCH_POSE ;
			w->spd.x = w->acc.x = 0.0f ;
		}
	}
	w->chain_tbl = sj && !kick ? sj_punch_chain[level] : normal_chain[level] ;
	w->nml_level = level ;
	HIT_RESET( w ) ;
	pl_char_set( w, group, no ) ;
}

static void vg_normal( PLAYER_WORK *w )
{
	VEGA_LOCAL_W *v = VG_LW( w ) ;
	if( w->atck_type == 1 || w->atck_type == 2 ){
		if( w->atck_type == 2 ) pl_sjump_ctrl( w ) ;
		pl_jump_move( w ) ;
		pl_sjump_top_ck( w ) ;
		if( pl_char_move( w ) < 0 ) pl_jump_ret( w ) ;
		if( pl_land_ck( w ) ) pl_land_set( w ) ;
		return ;
	}
	if( w->atck_type == 3 ) pl_smoke_set( w ) ;
	if( v->normal == 17 ){
		if( w->cg_type && v->stage < 2 && vg_fwd( w, w->spd.x ) > 0.0f ){
			v->stage = 1 ;
			pl_smoke_set( w ) ;
			vg_arc( w ) ;
		} else if( v->stage ){
			v->stage = 2 ;
			vg_stop( w ) ;
			if( w->cg_ctr > VG_SLIDE_RECOVERY ) w->cg_ctr = VG_SLIDE_RECOVERY ;
		}
	} else if( v->normal == 30 || v->normal == 31 ){
		if( !v->stage && w->cg_type ){
			v->stage = 1 ;
			w->cg_type = 0 ;
			if( v->normal == 30 ){
				w->pos.x += vg_fwd( w, DOT_X( 24.0f ) ) ;
				vg_jump( w, 5, 2.875f, -0.0625f, -0.328125f ) ;
			} else vg_jump( w, 2, 6, 0, -0.65625f ) ;
		}
		if( v->stage == 1 ){
			vg_arc( w ) ;
			if( vg_landed( w ) ){
				v->stage = 2 ;
				vg_touch_down( w ) ;
				w->cg_ctr = 1 ;
			} else if( w->cg_type ) return ;
		}
	} else {
		if( v->normal == VG_LAUNCH_POSE && v->stage < VG_LAUNCH_WINDUP ) vg_launch_step( w ) ;
		vg_arc( w ) ;
		pl_brake_stop( w ) ;
	}
	if( pl_char_move( w ) < 0 ) pl_stop_stand_ret( w ) ;
}

/* Rolling Crystal Flash. The data marks the beginning and end of each
   airborne turn, then returns to the floor for the finishing slash. */
static void vg_roll( PLAYER_WORK *w )
{
	VEGA_LOCAL_W *v = VG_LW( w ) ;
	int super = w->pl_sp_type == VG_SP_TEAM_ROLL ;
	if( !w->routine_2 ){
		vg_start( w, super ? 0 : 4 ) ;
		w->routine_2 = super ? 4 : 1 ;
		pl_char_set( w, Char_Special, ( super ? 40 : 1 ) + v->lvl ) ;
		return ;
	}
	if( w->routine_2 == 4 ){
		if( vg_flash( w ) ) w->routine_2 = 1 ;
		return ;
	}
	if( super ) vg_hyper_tick( w ) ;
	if( w->routine_2 == 1 && !w->cg_type ){
		w->routine_2 = 2 ;
		vg_jump( w, 5, 8, 0, -1 ) ;
	}
	if( w->routine_2 == 2 ){
		if( !w->cg_type ) vg_arc( w ) ;
		if( w->cg_type || vg_landed( w ) ){
			vg_touch_down( w ) ;
			w->routine_2 = ++v->count > v->lvl + super ? 3 : 1 ;
		}
	}
	if( pl_char_move( w ) < 0 ) vg_end( w ) ;
	else {
		vg_contact( w ) ;
		w->cancel_timer = !super && w->atck_no ? 2 : 0 ;
	}
}

/* Stay in reach between Scarlet Mirage's kicks once one has landed clean, so
   the airborne series takes the rival up and the last kick finds him, even
   one as wide as Sentinel. Count remembers the hit through the resets between
   contacts. A block or a whiff moves as before. */
static void vg_mirage_follow( PLAYER_WORK *w )
{
	VEGA_LOCAL_W *v = VG_LW( w ) ;
	PLAYER_WORK *e = w->target_w ;
	HIT_BOX *own = w->hit_box_tbl + w->pl_stance + PUSH_BOX ;
	Float step ;
	if( !e || e->dm_at_w != w || e->routine_1 != PL_DAMAGE ) return ;
	if( ( w->hit_flag & ( HR_HIT | HR_GUARD | HR_ARMOR ) ) == HR_HIT ) v->count = 1 ;
	if( !v->count ) return ;
	step = vg_rival_gap( w ) - DOT_X( own->w + VG_MIRAGE_NEAR ) ;
	if( step > DOT_X( VG_MIRAGE_STEP ) ) step = DOT_X( VG_MIRAGE_STEP ) ;
	if( step > 0.0f ) w->pos.x += vg_fwd( w, step ) ;
}

static void vg_scarlet( PLAYER_WORK *w )
{
	VEGA_LOCAL_W *v = VG_LW( w ) ;
	int super = w->pl_sp_type == VG_SP_MIRAGE ;
	int counter = w->pl_sp_type == VG_SP_COUNTER ;
	Float drag = v->lvl == 0 ? 0.03125f : v->lvl == 1 ? ( super ? 0.046875f : 0.0546875f ) : 0.078125f ;
	if( super && w->routine_2 >= 2 ) vg_hyper_tick( w ) ;
	switch( w->routine_2 ){
	case 0:
		vg_start( w, super || counter ? 0 : 5 ) ;
		pl_char_set( w, Char_Special, counter ? 52 : ( super ? 32 : 20 ) + v->lvl ) ;
		w->routine_2 = super ? 1 : 2 ;
		return ;
	case 1:
		if( vg_flash( w ) ){
			w->routine_2 = 2 ;
			w->spd.x = vg_fwd( w, DOT_X( 2 + v->lvl ) ) ;
			w->acc.x = vg_fwd( w, -DOT_X( drag ) ) ;
		}
		return ;
	case 2:
		if( super ){
			vg_arc( w ) ;
			vg_mirage_follow( w ) ;
		}
		pl_char_move( w ) ;
		if( super ? w->cg_type != 0 : !w->cg_type ){
			w->routine_2 = 3 ;
			vg_jump( w, 2 + v->lvl, 6 + v->lvl, -drag, -( 6 + v->lvl ) / 16.0f ) ;
		}
		break ;
	case 3:
		vg_arc( w ) ;
		if( super && w->atck_no == VG_AT_MIRAGE_LIFT ) vg_mirage_follow( w ) ;
		if( vg_landed( w ) ){
			vg_touch_down( w ) ;
			w->routine_2 = 4 ;
			pl_char_set( w, Char_Special, counter ? 53 : ( super ? 35 : 23 ) + v->lvl ) ;
		} else pl_char_move( w ) ;
		break ;
	default:
		if( pl_char_move( w ) < 0 ) vg_end( w ) ;
		return ;
	}
	vg_contact( w ) ;
}

/* Back Slash holds its landing picture until the first arc ends. In
   particular the second jump marker must not pass while still in the air. */
static void vg_evade( PLAYER_WORK *w )
{
	int short_move = w->pl_sp_type == VG_SP_SHORT ;
	switch( w->routine_2 ){
	case 0:
		vg_start( w, 0 ) ;
		w->routine_2 = 1 ;
		pl_char_set( w, Char_Special, short_move ? 46 : 45 ) ;
		break ;
	case 1:
		pl_char_move( w ) ;
		if( !w->cg_type ){
			w->routine_2 = 2 ;
			vg_jump( w, short_move ? -1.75f : -3.0f, short_move ? 8.75f : 10.0f, 0, -0.625f ) ;
			pl_se_req( w, 50 ) ;
		}
		break ;
	case 2:
		if( !w->cg_type && !( w->cg_end_flag & CG_END ) ) pl_char_move( w ) ;
		vg_arc( w ) ;
		if( vg_landed( w ) ){
			vg_touch_down( w ) ;
			w->routine_2 = short_move ? 5 : 3 ;
			if( short_move ) pl_char_set( w, Char_Special, 47 ) ;
		}
		break ;
	case 3:
		pl_char_move( w ) ;
		if( w->cg_type == 2 ){
			w->routine_2 = 4 ;
			w->cg_type = 0 ;
			vg_jump( w, -3, 5, 0, -0.625f ) ;
			pl_se_req( w, 50 ) ;
		}
		break ;
	case 4:
		vg_arc( w ) ;
		if( vg_landed( w ) ){
			vg_touch_down( w ) ;
			w->routine_2 = 5 ;
			w->cg_ctr = 1 ;
			pl_char_move( w ) ;
		} else if( !w->cg_type ) pl_char_move( w ) ;
		break ;
	default:
		if( pl_char_move( w ) < 0 ) vg_end( w ) ;
		return ;
	}
	w->catch_ng_timer = 2 ;
}

static int vg_pair( PLAYER_WORK *w )
{
	PLAYER_WORK *e = w->catch_w ;
	if( !e || e->catch_w != w || e->routine_1 != PL_CAUGHT || e->catch_type ) return 0 ;
	w->catch_flag = 1 ;
	/* As the native cast's command throws: nothing strikes Vega while he holds
	   a rival, so an assist can't make him drop one. */
	w->catch_ng_timer = 2 ;
	e->renda_cnt = 0 ;
	e->ukemi_flag = 120 ;
	e->catch_no |= CATCH_ESC_NG ;
	return 1 ;
}

static void vg_release( PLAYER_WORK *w, int attack )
{
	PLAYER_WORK *e = w->catch_w ;
	scr_excep_set( w, 0, 0 ) ;
	if( !e || e->catch_w != w || e->routine_1 != PL_CAUGHT || e->catch_type ) return ;
	e->dm_hit_w = w ;
	e->pl_stance = STANCE_AIR ;
	e->atck_no = attack ;
	/* Vega turns his back for the shoulder throw and sets the rival down behind
	   him. The launch follows pl_dir, so point it to that side. The picture
	   keeps disp_dir. */
	if( attack == VG_AT_THROW_P ) w->pl_dir ^= 1 ;
	e->pl_dir = w->pl_dir ;
	e->catch_type = attack == VG_AT_AIR_K ? 17 : 1 ;
}

static void vg_slam( PLAYER_WORK *w, int row, int count )
{
	PLAYER_WORK *e = w->catch_w ;
	HIT_DATA *hit = &w->hit_data_tbl[row] ;
	VEC3 ofs = { 0.0f, DOT_Y( 12.0f ), 0.0f } ;
	if( count ) combo_hit2( e, w, hit ) ;
	e->dm_hit_w = w ;
	e->atck_no = row ;
	catch_damage( w ) ;
	hit_mark_set( w, &ofs, hit->hit_mark ) ;
	hit_se_req( e, 3 ) ;
	pl_land_ef_set( w ) ;
}

/* Holds are set up by the same engine routine as native command throws.
   Revalidate both sides before each step, including after a partner hit. */
static void vg_izuna_begin( PLAYER_WORK *w, PLAYER_WORK *e, int super )
{
	VEGA_LOCAL_W *v = VG_LW( w ) ;
	int dir = w->cpu_flag ? 0 : fighter_physical_x( w ) ;
	w->routine_2 = 10 ;
	w->catch_no = CATCH_ESC_NG ;
	w->atck_no = 0 ;
	pl_sp_catch_set( w, e ) ;
	if( w->pl_sp_type != VG_SP_DROP ){ scr_excep_set( w, 1, 7 ) ; }
	w->pl_dir = w->disp_dir = dir ? dir > 0 : w->pos.x < scr_work.eye[0].x ;
	v->stage = 2 ;
	v->count = 0 ;
	v->timer = 0 ;
	vg_stop( w ) ;
	if( w->pos.y <= w->ground_y + DOT_Y( 24.0f ) ){
		vg_touch_down( w ) ;
		v->stage = 0 ;
		v->timer = 8 ;
	}
	pl_char_set( w, Char_Special, super ? 27 : 12 ) ;
	vega_sound_row( w, super ? 19 : 12 ) ;
}

/* The air Izuna Drop's landing: one heavy blow that shakes the screen. */
static void vg_drop_slam( PLAYER_WORK *w )
{
	VEC3 ofs = { 0.0f, DOT_Y( 12.0f ), 0.0f } ;
	hit_mark_set( w, &ofs, w->hit_data_tbl[VG_AT_DROP].hit_mark ) ;
	hit_se_req( w->catch_w, 6 ) ;
	vg_release( w, VG_AT_DROP ) ;
	w->hit_stop = 8 ;
	scr_work.quake_level = 3 ;
	scr_work.quake_flag = 1 ;
}

static void vg_izuna( PLAYER_WORK *w, int super )
{
	VEGA_LOCAL_W *v = VG_LW( w ) ;
	int first = VG_AT_ROLL_FIRST + 2 * v->lvl ;
	if( v->stage < 7 && !vg_pair( w ) ){
		scr_excep_set( w, 0, 0 ) ;
		vg_end( w ) ;
		return ;
	}
	switch( v->stage ){
	case 0:
		if( !--v->timer ){
			vg_jump( w, 0.0625f, 6, 0, -0.5f ) ;
			v->stage = 1 ;
		}
		break ;
	case 1:
		vg_arc( w ) ;
		pl_char_move( w ) ;
		if( w->spd.y < 0 ) v->stage = 2 ;
		break ;
	case 2:
		pl_char_move( w ) ;
		if( w->cg_type ){
			v->stage = 3 ;
			w->pos.y += DOT_Y( 72.0f ) ;
			vg_jump( w, 0, 0, 0, -0.5f ) ;
		}
		break ;
	case 3:
		vg_arc( w ) ;
		if( !vg_landed( w ) ) break ;
		vg_touch_down( w ) ;
		if( super ){
			vg_slam( w, first, 0 ) ;
			v->stage = 4 ;
		} else {
			if( w->pl_sp_type == VG_SP_DROP ) vg_drop_slam( w ) ;
			else vg_release( w, VG_AT_IZUNA ) ;
			v->stage = 7 ;
		}
		break ;
	case 4:
		if( pl_char_move( w ) < 0 ){
			if( ++v->count <= v->lvl ) pl_char_set( w, Char_Special, 27 ) ;
			else {
				pl_char_set( w, Char_Special, 28 ) ;
				vg_jump( w, -1, 10, 0, -0.40625f ) ;
				pl_se_req( w, 50 ) ;
				v->stage = 5 ;
			}
		} else if( v->count && w->cg_type < 0 ){
			w->cg_type = 0 ;
			vg_slam( w, first, 1 ) ;
		}
		break ;
	case 5:
		if( !w->cg_type ) pl_char_move( w ) ;
		vg_arc( w ) ;
		if( vg_landed( w ) ){
			vg_touch_down( w ) ;
			v->stage = 6 ;
		}
		break ;
	case 6:
		pl_char_move( w ) ;
		if( w->cg_type ){
			combo_hit2( w->catch_w, w, &w->hit_data_tbl[first + 1] ) ;
			vg_release( w, first + 1 ) ;
			v->stage = 7 ;
		}
		break ;
	default:
		if( pl_char_move( w ) < 0 ) vg_end( w ) ;
		break ;
	}
}

/* What both air Izuna Drops ask for. One hold per combo. */
static int vg_drop_ready( PLAYER_WORK *w )
{
	PLAYER_WORK *e = w->target_w ;
	if( vs_sys_work.vs_st != VS_FIGHT || ( vs_sys_work.ctrl_flag & CTRL_NO_THROW ) ) return 0 ;
	if( !e || w->team_no || VG_LW( w )->dropped || w->pl_stance != STANCE_AIR ) return 0 ;
	return e->be_flag && e->vital_new && !ABYSS_CK( e ) ;
}

/* In a combo it holds only a rival whom Vega's own blows keep reeling in the
   air, which pl_catch_ck refuses. */
static int vg_drop_target( PLAYER_WORK *w )
{
	PLAYER_WORK *e = w->target_w ;
	if( !vg_drop_ready( w ) ) return 0 ;
	if( e->team_no || e->change_req || e->nml_catch_ng_timer || e->catch_cnt ) return 0 ;
	if( e->routine_1 != PL_DAMAGE || e->pl_stance != STANCE_AIR || !( e->pos.y > e->ground_y ) ) return 0 ;
	return e->dm_at_w == w && e->dm_hit_w == w && !ultimate_routes_protected( e ) ;
}

/* Outside a combo it is a command grab that may miss, so the rival's place,
   guard and immunity don't matter here. A rival already hit or held does: the
   combo's own rules decide then, and a refusal spends nothing. */
static int vg_drop_open( PLAYER_WORK *w )
{
	return vg_drop_ready( w ) && w->target_w->routine_1 == PL_NORM ;
}

/* The combo's version starts only after a clean air normal. The launcher alone
   is not enough. */
static int vg_drop_ok( PLAYER_WORK *w )
{
	int hit ;
	if( !vg_drop_target( w ) ) return 0 ;
	hit = w->target_w->dm_atck_no & ATCK_NO_MASK ;
	return ( hit >= ATCK_JUMP_LP && hit <= ATCK_JUMP_HK ) || hit == VG_AT_JUMP_LK ;
}

static Float vg_box_x( PLAYER_WORK *w, int no )
{
	Float x = w->hit_box_tbl[no].x * w->scale.x * 1.6666666f ;
	return w->pos.x + ( w->disp_dir ? -x : x ) ;
}

static Float vg_box_y( PLAYER_WORK *w, int no )
{
	return w->pos.y - w->hit_box_tbl[no].y * w->scale.y * 2.142857f ;
}

static Float vg_drop_step( Float gap, Float step )
{
	return gap > step ? step : gap < -step ? -step : gap ;
}

/* A reeling body has no throw box, and its body box may be any of the four:
   Psylocke, Magneto, Shuma-Gorath, Blackheart, Thanos and the bone Wolverine
   use the second. */
static int vg_drop_body( PLAYER_WORK *e )
{
	FRAME_BOX *box = e->frame_box ;
	int no = box->body_box0 & BOX_MASK ;
	if( !no ) no = box->body_box1 & BOX_MASK ;
	if( !no ) no = box->body_box2 & BOX_MASK ;
	if( !no ) no = box->body_box3 & BOX_MASK ;
	return no ;
}

/* Close on the rival's body and hold it once the grab's box reaches it. */
static int vg_drop_grab( PLAYER_WORK *w, PLAYER_WORK *e )
{
	int no = w->frame_box->atck_box2, body = vg_drop_body( e ) ;
	if( no >= 0 || !body ) return 0 ;
	no &= BOX_MASK ;
	training_boxes_throw( w, no ) ;
	training_boxes_check( e, body, TRAINING_BOX_HELD ) ;
	if( e->dm_flag && box_ck( w, e, no, body ) ) return 1 ;
	w->pos.x += vg_drop_step( vg_box_x( e, body ) - vg_box_x( w, no ), DOT_X( VG_DROP_STEP ) ) ;
	w->pos.y += vg_drop_step( vg_box_y( e, body ) - vg_box_y( w, no ), DOT_Y( VG_DROP_STEP ) ) ;
	if( w->pos.y < w->ground_y + 1.0f ) w->pos.y = w->ground_y + 1.0f ;
	return 0 ;
}

/* The host's own rules for a throw (catch_ck), but for the rival's place. */
static int vg_drop_free( PLAYER_WORK *e )
{
	if( !e->be_flag || !e->vital_new || !e->dm_flag || e->team_no || e->change_req || ABYSS_CK( e ) ) return 0 ;
	if( e->nml_catch_ng_timer || e->catch_cnt >= 2 || ultimate_routes_protected( e ) ) return 0 ;
	return e->routine_1 == PL_NORM && e->pl_stance != STANCE_DOWN && e->act_st != N_GUARD && e->act_st != N_AIR_GUARD ;
}

/* The grab outside a combo. It takes a rival who can be thrown, standing or in
   the air: no guard, no recovery, no invulnerability, not on his back. The box
   is the picture's own, larger on every side and mostly below, where Vega's
   legs hang: low enough, he takes a rival on his feet. Vega only glides ahead,
   and down when the rival is on the floor.
   Neither fighter is pulled to the other. */
static int vg_drop_reach( PLAYER_WORK *w )
{
	PLAYER_WORK *e = w->target_w ;
	int no = w->frame_box->atck_box2, i ;
	Float x, y, dx, dy ;
	HIT_BOX box ;
	if( !e ) return 0 ;
	if( no < 0 && !w->catch_atck_ng_timer ){
		Sint16 bodies[2] = { e->frame_box->catch_box, e->frame_box->unk_0e } ;
		box = w->hit_box_tbl[no & BOX_MASK] ;
		box.w += VG_DROP_WIDER ;
		box.h += ( VG_DROP_HIGHER + VG_DROP_LOWER ) / 2 ;
		box.y -= ( VG_DROP_HIGHER - VG_DROP_LOWER ) / 2 ;
		training_boxes_throw_box( w, &box ) ;
		x = w->pos.x + ( w->disp_dir ? -1.0f : 1.0f ) * DOT_X( box.x * w->scale.x ) ;
		y = w->pos.y - DOT_Y( box.y * w->scale.y ) ;
		for( i = 0 ; i < 2 ; i++ ){
			HIT_BOX *b ;
			if( bodies[i] <= 0 || !vg_drop_free( e ) ) continue ;
			training_boxes_check( e, bodies[i], TRAINING_BOX_HELD ) ;
			b = &e->hit_box_tbl[bodies[i]] ;
			dx = vg_box_x( e, bodies[i] ) - x ;
			dy = vg_box_y( e, bodies[i] ) - y ;
			if( ( dx < 0.0f ? -dx : dx ) <= DOT_X( box.w * w->scale.x + b->w * e->scale.x ) &&
					( dy < 0.0f ? -dy : dy ) <= DOT_Y( box.h * w->scale.y + b->h * e->scale.y ) ) return 1 ;
		}
	}
	w->pos.x += vg_fwd( w, DOT_X( VG_DROP_GLIDE ) ) ;
	if( e->pl_stance != STANCE_AIR ){
		w->pos.y -= DOT_Y( VG_DROP_DIVE ) ;
		if( w->pos.y < w->ground_y + 1.0f ) w->pos.y = w->ground_y + 1.0f ;
	}
	return 0 ;
}

/* Air Izuna Drop, one bar. The bar is spent once, with the flash. Missing the
   rival, or losing him after that to an assist or to the floor, leaves Vega
   falling into his landing pose. Nothing is refunded and the grab is not tried
   again. Turn tells the grab outside a combo from the combo's. */
static void vg_drop( PLAYER_WORK *w )
{
	VEGA_LOCAL_W *v = VG_LW( w ) ;
	PLAYER_WORK *e = w->target_w ;
	VEC3 ofs = { DOT_X( 20.0f ), DOT_Y( 60.0f ), 0.0f } ;
	if( w->routine_2 ) vg_hyper_tick( w ) ;
	switch( w->routine_2 ){
	case 0:
		v->turn = !vg_drop_target( w ) ;
		if( ( v->turn && !vg_drop_open( w ) ) || !vg_hyper_ok( w, VG_SP_DROP ) ){
			vg_end( w ) ;
			return ;
		}
		v->flash = 1 ;
		v->stage = v->contact = v->count = 0 ;
		v->timer = 0 ;
		w->atck_no = 0 ;
		w->pl_dir = w->disp_dir = e->pos.x > w->pos.x ;
		vg_stop( w ) ;
		HIT_RESET( w ) ;
		w->routine_2 = 1 ;
		pl_char_set( w, Char_Special, 5 ) ;
		pl_hyper_start( w, &ofs, vega_hyper_cost( VG_SP_DROP ) ) ;
		break ;
	case 1:
		pl_char_move( w ) ;
		if( v->timer < VG_DROP_TICKS && ( v->turn || vg_drop_target( w ) ) ){
			v->timer ++ ;
			if( v->turn ? vg_drop_reach( w ) : vg_drop_grab( w, e ) ){
				w->sjump_flag = 0 ;
				v->dropped = 1 ;
				vg_izuna_begin( w, e, 0 ) ;
			}
			break ;
		}
		w->routine_2 = 2 ;
		vg_jump( w, 1, 0, 0, -0.5f ) ;
		break ;
	case 2:
		pl_char_move( w ) ;
		vg_arc( w ) ;
		if( vg_landed( w ) ){
			vg_touch_down( w ) ;
			w->sjump_flag = 0 ;
			w->routine_2 = 3 ;
			pl_char_set( w, Char_Special, 19 ) ;
		}
		break ;
	case 10: vg_izuna( w, 0 ) ; break ;
	default:
		if( pl_char_move( w ) < 0 ) vg_end( w ) ;
		break ;
	}
}

/* Aim for a point just beyond the visible wall, then pin to the real
   camera edge. Both the physical direction and the camera may change. */
static void vg_run_to_wall( PLAYER_WORK *w )
{
	VEGA_LOCAL_W *v = VG_LW( w ) ;
	Float mid = scr_work.eye[0].x ;
	int dir = w->cpu_flag || w->team_no ? 0 : fighter_physical_x( w ) ;
	if( !dir ) dir = w->pos.x > mid ? 1 : -1 ;
	v->turn = dir > 0 ;
	w->pl_dir = w->disp_dir = v->turn ;
	vg_jump( w, 0, 4.89999f, 0, -0.1875f ) ;
	w->spd.x = ( mid + dir * ( 285.0f + DOT_X( 20.0f ) ) - w->pos.x ) * ( 12.0f / 256.0f ) ;
	pl_se_req( w, 50 ) ;
	w->routine_2 = 2 ;
}

static void vg_off_wall( PLAYER_WORK *w, int sky )
{
	VEGA_LOCAL_W *v = VG_LW( w ) ;
	PLAYER_WORK *e = w->target_w ;
	w->pl_dir = w->disp_dir = !v->turn ;
	w->routine_2 = 4 ;
	pl_se_req( w, 50 ) ;
	if( sky ){
		static Float gravity[3] = { 0.0625f, 0.12890625f, 0.1953125f } ;
		vg_jump( w, 16, -2 - 2 * v->lvl, -0.34375f, gravity[v->lvl] ) ;
		pl_char_set( w, Char_Special, 13 ) ;
	} else {
		Float dx = e->pos.x - w->pos.x, dy = e->pos.y - w->pos.y ;
		vg_jump( w, 0, 8.75f, 0, -0.4375f ) ;
		w->spd.x = dx / 64.0f ;
		w->spd.y += dy * ( 6.0f / 256.0f ) ;
		w->pos.y += DOT_Y( 19.0f ) ;
		pl_char_set( w, Char_Special, 5 ) ;
	}
}

static void vg_sky( PLAYER_WORK *w )
{
	VEGA_LOCAL_W *v = VG_LW( w ) ;
	static int altitude[] = { 56, 24, 8 } ;
	if( w->routine_2 == 4 ){
		int hit = w->hit_flag & ( HR_HIT | HR_GUARD ) ;
		int wall = w->wall_flag & ( w->pl_dir ? WALL_RIGHT : WALL_LEFT ) ;
		if( hit || wall || vg_fwd( w, w->spd.x ) < DOT_X( 5.0f ) ){
			w->routine_2 = 5 ;
			vg_jump( w, hit ? -1 : wall ? 0 : -3, hit ? 6 : 0, 0, -0.28125f ) ;
			pl_char_set( w, Char_Special, !hit && wall ? 18 : 17 ) ;
			w->atck_no = 0 ;
			return ;
		}
		if( !v->stage && ( w->cpu_flag || w->team_no || ( w->pl_now_lvbt & KEY_PUNCH ) ) ){
			v->stage = 1 ;
			pl_char_set( w, Char_Special, 14 + v->lvl ) ;
		} else pl_char_move( w ) ;
		vg_contact( w ) ;
		vg_arc( w ) ;
		if( w->pos.y < w->ground_y + DOT_Y( altitude[v->lvl] ) ){
			w->pos.y = w->ground_y + DOT_Y( altitude[v->lvl] ) ;
			w->spd.y = w->acc.y = 0.0f ;
		}
	} else if( w->routine_2 == 5 ){
		vg_arc( w ) ;
		pl_char_move( w ) ;
		if( vg_landed( w ) ){
			vg_touch_down( w ) ;
			w->routine_2 = 6 ;
			pl_char_set( w, Char_Special, 19 ) ;
		}
	} else if( pl_char_move( w ) < 0 ) vg_end( w ) ;
}

static void vg_barcelona( PLAYER_WORK *w, int super )
{
	VEGA_LOCAL_W *v = VG_LW( w ) ;
	PLAYER_WORK *e = w->target_w ;
	int auto_play = w->cpu_flag || w->team_no ;
	int dir = fighter_physical_x( w ) ;
	if( w->routine_2 == 10 ){
		vg_izuna( w, super ) ;
		return ;
	}
	if( w->routine_2 == 4 || w->routine_2 == 5 ){
		int swing = 0 ;
		if( w->routine_2 == 4 && w->spd.y < 0.0f && ( auto_play || ( w->pl_now_lvbt & KEY_PUNCH ) ) ){
			if( ( auto_play || dir || ( w->pl_sw_new & KEY_DOWN ) ) && !w->team_no && pl_catch_ck2( w ) ){
				vg_izuna_begin( w, e, super ) ;
				return ;
			}
			swing = !auto_play || w->pos.y <= w->ground_y + DOT_Y( w->team_no ? 80.0f : 40.0f ) ;
		}
		if( swing ){
			w->routine_2 = 5 ;
			pl_char_set( w, Char_Special, ( super ? 29 : 8 ) + v->lvl ) ;
		} else if( w->routine_2 == 4 || !( w->cg_end_flag & CG_END ) ) pl_char_move( w ) ;
		if( auto_play ){
			Float dx = e->pos.x - w->pos.x ;
			dir = dx > DOT_X( 8.0f ) ? 1 : dx < -DOT_X( 8.0f ) ? -1 : 0 ;
		}
		w->pos.x += DOT_X( dir * 4.0f ) ;
		vg_arc( w ) ;
		vg_contact( w ) ;
		/* land_pos_ck2 adds its offset to the feet. The attack
		   poses have another 16 units below the body's origin. */
		if( w->spd.y < 0.0f && w->pos.y + DOT_Y( w->routine_2 == 5 ? 48.0f : 32.0f ) < w->ground_y ){
			vg_touch_down( w ) ;
			w->atck_no = 0 ;
			pl_char_set( w, Char_Special, 11 ) ;
			w->routine_2 = 6 ;
		}
	} else if( w->routine_2 == 6 ){
		pl_char_move( w ) ;
		if( !w->cg_type ){
			w->routine_2 = 7 ;
			vg_jump( w, -3, 12, 0, -1.75f ) ;
		}
	} else if( w->routine_2 == 7 ){
		vg_arc( w ) ;
		pl_char_move( w ) ;
		if( vg_landed( w ) ){
			vg_touch_down( w ) ;
			w->routine_2 = 8 ;
			pl_char_set( w, Char_Special, 61 ) ;
		}
	} else if( !w->cg_type || pl_char_move( w ) < 0 ) vg_end( w ) ;
}

static void vg_wall_attack( PLAYER_WORK *w )
{
	VEGA_LOCAL_W *v = VG_LW( w ) ;
	int sky = w->pl_sp_type == VG_SP_SKY, super = w->pl_sp_type == VG_SP_IZUNA ;
	if( super && v->flash && w->routine_2 > 3 ) vg_hyper_tick( w ) ;
	switch( w->routine_2 ){
	case 0:
		vg_start( w, super ? 0 : 4 ) ;
		pl_char_set( w, Char_Special, sky ? 6 : 4 ) ;
		w->routine_2 = 1 ;
		break ;
	case 1:
		pl_char_move( w ) ;
		if( !w->cg_type ) vg_run_to_wall( w ) ;
		break ;
	case 2:
		/* Assist and team-hyper cameras follow the point fighter. Aim
		   at the moving edge over the normal twenty-tick approach. */
		if( w->team_no && v->timer < 20 ){
			Float edge = scr_work.eye[0].x + ( v->turn ? 285.0f : -285.0f ) ;
			w->spd.x = ( edge - w->pos.x ) / ( 20 - v->timer ) ;
			v->timer ++ ;
		}
		vg_arc( w ) ;
		pl_char_move( w ) ;
		if( vg_landed( w ) ){
			vg_touch_down( w ) ;
			vg_end( w ) ;
		} else if( w->pos.y > w->ground_y + DOT_Y( 24.0f ) &&
				   ( v->turn ? w->pos.x >= scr_work.eye[0].x + 285.0f : w->pos.x <= scr_work.eye[0].x - 285.0f ) ){
			w->routine_2 = 3 ;
			vg_stop( w ) ;
			pl_char_set( w, Char_Special, super ? 26 : 7 ) ;
		}
		break ;
	case 3:
		w->pos.x = scr_work.eye[0].x + ( v->turn ? 285.0f : -285.0f ) ;
		if( super && v->stage == 0 ){
			if( vg_flash( w ) ) v->stage = 1 ;
			else if( v->flash && !v->count ){
				v->count = 1 ;
				vega_sound_row( w, 18 ) ;
			}
		} else if( pl_char_move( w ) < 0 || w->cg_ctr < 0 ) vg_off_wall( w, sky ) ;
		break ;
	default:
		if( sky ) vg_sky( w ) ;
		else vg_barcelona( w, super ) ;
		break ;
	}
}

/* From Bloody High Claw's toss (frame 4) to its upward claw (frame 15). The
   rival turns over at the top. The claw's middle is 17 dots behind Vega and 150
   up. */
enum { VG_TOSS_TICKS = 44, VG_TOSS_TURN = 22, VG_CLAW_BACK = 17, VG_CLAW_UP = 150 } ;

/* Put the middle of the rival's body, whatever his size, on the claw. */
static void vg_claw_place( PLAYER_WORK *w, PLAYER_WORK *e, Float *x, Float *y )
{
	int body = vg_drop_body( e ) ;
	*x = w->pos.x - vg_fwd( w, DOT_X( VG_CLAW_BACK ) ) ;
	*y = w->pos.y + DOT_Y( VG_CLAW_UP ) ;
	if( body ){
		*x -= vg_box_x( e, body ) - e->pos.x ;
		*y -= vg_box_y( e, body ) - e->pos.y ;
	} else *y -= DOT_Y( 45.0f ) ;
}

/* The claw keeps the rival run through while Vega's own stop lasts: shaking at
   first, sinking a little, then let go. A blow to Vega ends both stops. */
static void vg_bloody_pin( PLAYER_WORK *w )
{
	VEGA_LOCAL_W *v = VG_LW( w ) ;
	PLAYER_WORK *e = w->catch_w ;
	int n ;
	if( w->pl_sp_type != VG_SP_BLOODY || w->routine_2 != 4 || ( w->act_st != N_SPECIAL && w->act_st != N_SUPER ) ) return ;
	w->catch_ng_timer = 2 ;
	if( !e || e->catch_w != w || e->routine_1 != PL_CAUGHT || !e->routine_2 ) return ;
	n = VG_PIERCE_TICKS - w->hit_stop ;
	e->hit_stop = 2 ;
	vg_claw_place( w, e, &e->pos.x, &e->pos.y ) ;
	if( n < VG_PIERCE_SHAKE ) e->pos.x += DOT_X( n & 2 ? 2.0f : -2.0f ) ;
	e->pos.y -= DOT_Y( n * 0.25f ) ;
	if( n == VG_PIERCE_SHAKE && !v->count ){
		v->count = 1 ;
		hit_se_req( e, 3 ) ;
	}
}

/* Bloody High Claw starts as a guardable strike. Only a confirmed hit on
   the point character can enter the paired sequence. */
static void vg_bloody( PLAYER_WORK *w )
{
	VEGA_LOCAL_W *v = VG_LW( w ) ;
	PLAYER_WORK *e = w->target_w ;
	if( w->routine_2 >= 2 ) vg_hyper_tick( w ) ;
	switch( w->routine_2 ){
	case 0:
		if( v->lost & VEGA_NO_CLAW ){
			vg_end( w ) ;
			return ;
		}
		vg_start( w, 0 ) ;
		w->routine_2 = 1 ;
		pl_char_set( w, Char_Special, 38 ) ;
		break ;
	case 1:
		if( vg_flash( w ) ) w->routine_2 = 2 ;
		break ;
	case 2:
		if( ( w->hit_flag & ( HR_HIT | HR_GUARD ) ) == HR_HIT && e->dm_at_w == w &&
				e->dm_atck_no == VG_AT_BLOODY && e->vital_new && e->routine_1 == PL_DAMAGE ){
			w->routine_2 = 3 ;
			w->catch_no = CATCH_ESC_NG ;
			w->atck_no = 0 ;
			pl_sp_catch_set( w, e ) ;
			scr_excep_set( w, 1, 7 ) ;
			pl_char_set( w, Char_Special, 39 ) ;
		} else if( pl_char_move( w ) < 0 ) vg_end( w ) ;
		else vg_contact( w ) ;
		break ;
	case 3:
		if( !vg_pair( w ) ){
			scr_excep_set( w, 0, 0 ) ;
			vg_end( w ) ;
			return ;
		}
		pl_char_move( w ) ;
		if( w->cg_type && !v->stage ){
			v->stage = 1 ;
			v->timer = 0 ;
			v->start_x = w->catch_w->pos.x ;
			v->start_y = w->catch_w->pos.y ;
		}
		if( v->stage ) v->timer ++ ;
		if( w->cg_flag2 == VG_AT_BLOODY_END ){
			/* The centre of row 98's box: above Vega, 17 dots behind. */
			VEC3 ofs = { DOT_X( 17.0f ), DOT_Y( 120.0f ), 0 } ;
			hit_mark_set( w, &ofs, w->hit_data_tbl[VG_AT_BLOODY_END].hit_mark ) ;
			hit_se_req( w->catch_w, 6 ) ;
			vg_release( w, VG_AT_BLOODY_END ) ;
			w->hit_stop = VG_PIERCE_TICKS ;
			v->count = 0 ;
			scr_work.quake_level = 3 ;
			scr_work.quake_flag = 1 ;
			w->routine_2 = 4 ;
		}
		break ;
	default:
		if( pl_char_move( w ) < 0 ) vg_end( w ) ;
		else if( w->cg_type && w->routine_2 == 4 ){
			/* The back flip lands 28 dots behind, as pl08_sp95 does. */
			w->routine_2 = 5 ;
			w->pos.x -= vg_fwd( w, DOT_X( 28.0f ) ) ;
		}
		break ;
	}
}

/* Bloody High Claw's capture needs the victim still in its damage on Vega's
   first tick after the hit stop. As P2, Vega runs after the victim, whose own
   stop has already ended, so hold the victim one tick longer. */
static void vg_bloody_stop( PLAYER_WORK *w )
{
	PLAYER_WORK *e = w->target_w ;
	if( w->pl_sp_type != VG_SP_BLOODY || w->routine_2 != 2 ) return ;
	if( w->act_st != N_SPECIAL && w->act_st != N_SUPER ) return ;
	if( e->dm_at_w == w && e->dm_atck_no == VG_AT_BLOODY && e->routine_1 == PL_DAMAGE && !e->hit_stop )
		e->hit_stop = 1 ;
}

/* Scarlet Mirage's last kick holds and shakes the screen when it lands clean.
   A block keeps the short stop, and a KO keeps its own. */
static void vg_mirage_stop( PLAYER_WORK *w )
{
	VEGA_LOCAL_W *v = VG_LW( w ) ;
	PLAYER_WORK *e = w->target_w ;
	if( w->pl_sp_type != VG_SP_MIRAGE || w->routine_2 != 3 || v->stage ) return ;
	if( w->act_st != N_SPECIAL && w->act_st != N_SUPER ) return ;
	if( ( w->hit_flag & ( HR_HIT | HR_GUARD | HR_ARMOR ) ) != HR_HIT ) return ;
	if( !e || e->dm_at_w != w || e->dm_atck_no != VG_AT_MIRAGE_END || e->routine_1 != PL_DAMAGE || !e->vital_new ) return ;
	v->stage = 1 ;
	/* Add to both: as P2, the rival has already spent this tick's. */
	w->hit_stop += VG_MIRAGE_PAUSE ;
	e->hit_stop += VG_MIRAGE_PAUSE ;
	scr_work.quake_level = 3 ;
	scr_work.quake_flag = 1 ;
}

static PLAYER_WORK *vg_throw_check( PLAYER_WORK *w )
{
	PLAYER_WORK *e ;
	int air = w->pl_stance == STANCE_AIR ;
	if( w->atck_level != 1 || w->pl_stance == STANCE_CROUCH ) return 0 ;
	if( !( w->atck_lever & ( KEY_FORWARD | KEY_BACK ) ) && !( air && ( w->atck_lever & KEY_DOWN ) ) ) return 0 ;
	if( !air && ( w->atck_lever & ( KEY_UP | KEY_DOWN ) ) ) return 0 ;
	e = pl_catch_ck( w ) ;
	if( e ) w->catch_no = ( air ? VG_AIR_P : VG_GROUND_P ) + ( w->atck_pk != 0 ) ;
	return e ;
}

/* Which way the rival goes. The shoulder throw sets him down behind Vega, who
   turns his back to that side first. The victim's grip follows disp_dir. */
static void vg_throw_face( PLAYER_WORK *w, int right )
{
	w->pl_dir = w->disp_dir = right ^ ( ( w->catch_no & CATCH_NO_MASK ) == VG_GROUND_P ) ;
}

static void vg_throw_start( PLAYER_WORK *w, PLAYER_WORK *e )
{
	VEC3 ofs = { 0, DOT_Y( 62.0f ), 0 } ;
	int no = w->catch_no & CATCH_NO_MASK ;
	vg_throw_face( w, fighter_throw_begin( w, &VG_LW( w )->steer, e->pos.x > w->pos.x ) ) ;
	scr_excep_set( w, 5, 5 ) ;
	ofs.x = DOT_X( no == VG_GROUND_P ? -40.0f : 40.0f ) ;
	nage_hit_set( w, &ofs ) ;
	w->hit_stop = 8 ;
	catch_gauge_add( w ) ;
	vg_stop( w ) ;
	pl_char_set( w, Char_Catch, no ) ;
}

static void vg_throw( PLAYER_WORK *w )
{
	static const int rows[] = { VG_AT_THROW_P, VG_AT_THROW_K, VG_AT_AIR_P, VG_AT_AIR_K } ;
	int no = w->catch_no & CATCH_NO_MASK ;
	int air = no >= VG_AIR_P ;
	int ended = pl_char_move( w ) < 0 || w->cg_ctr < 0 ;
	w->catch_flag = 1 ;
	if( !w->routine_2 && ( ( w->cg_type & 1 ) || ended ) ){
		w->routine_2 = 1 ;
		vg_release( w, rows[no & 3] ) ;
		if( air ) vg_jump( w, -2, 3, 0, -0.5f ) ;
	}
	if( air && w->routine_2 ){
		vg_arc( w ) ;
		if( vg_landed( w ) ){
			pl_land_set( w ) ;
			return ;
		}
	}
	if( ended ){
		pl_dir_set( w ) ;
		if( air ) pl_jump_ret( w ) ;
		else pl_stop_stand_ret( w ) ;
	}
}

static void vg_hold( PLAYER_WORK *e )
{
	PLAYER_WORK *w = e->catch_w ;
	VEGA_LOCAL_W *v ;
	if( !w ) return ;
	v = VG_LW( w ) ;
	if( w->routine_1 != PL_CATCH && w->pl_sp_type == VG_SP_BLOODY && v->stage ){
		/* The last grip tosses the fighter up and back over Vega. He leaves
		   the picture, turns over at the top and comes down on the upward claw,
		   row 98, at 44 ticks. PL08's row 97 rises 9 dots a tick and falls
		   0.375. The camera stays low here, so gravity is 0.28. */
		int n = v->timer < VG_TOSS_TICKS ? v->timer : VG_TOSS_TICKS ;
		Float x, y, part = ( Float )n / VG_TOSS_TICKS ;
		e->pl_stance = STANCE_AIR ;
		e->disp_dir = !w->disp_dir ;
		if( n < VG_TOSS_TURN ){
			if( e->catch_grip_old != 14 ){
				pl_char_set( e, Char_Caught, 14 ) ;
				e->catch_grip_old = 14 ;
			}
		} else if( e->catch_grip_old != 15 ){
			dm_fall_char_set( e ) ;
			e->catch_grip_old = 15 ;
		} else pl_char_move( e ) ;
		vg_claw_place( w, e, &x, &y ) ;
		e->pos.x = v->start_x + ( x - v->start_x ) * part ;
		e->pos.y = v->start_y + ( y - v->start_y ) * part + DOT_Y( 0.14f * n * ( VG_TOSS_TICKS - n ) ) ;
	} else catch_pos_set( w, e ) ;
}

static void vg_wall_jump( PLAYER_WORK *w )
{
	if( !w->routine_2 ){
		w->routine_2 = 1 ;
		vg_stop( w ) ;
		pl_char_set( w, VG_NORMAL, VG_WALL_POSE ) ;
		return ;
	}
	w->pos.x = scr_work.eye[0].x + ( VG_LW( w )->turn ? 285.0f : -285.0f ) ;
	if( pl_char_move( w ) < 0 ){
		w->disp_dir = w->pl_dir = !VG_LW( w )->turn ;
		w->sjump_flag = 0 ;
		/* jump_ret_set resets both direction and gravity to a fall.
		   Start the forward arc after it installs the airborne pose. */
		w->jump_dir = 0 ;
		pl_jump_ret( w ) ;
		w->jump_dir = 0 ;
		w->jump_atk_cnt = JATK_ONE ;
		vg_jump( w, 5, 12, -0.0625f, -0.65625f ) ;
		pl_se_req( w, 50 ) ;
	}
}

static void vg_snap( PLAYER_WORK *w )
{
	VEGA_LOCAL_W *v = VG_LW( w ) ;
	if( !w->routine_2 ){
		vg_start( w, 0 ) ;
		w->routine_2 = 1 ;
		pl_color_set( w, 0 ) ;
		w->atck_no = VG_AT_SNAP ;
		pl_char_set( w, VG_NORMAL, VG_SNAP_POSE ) ;
		return ;
	}
	if( ++v->timer == 3 ){
		VEC3 ofs = { 25.0f, 165.0f, 0 } ;
		pl_snap_flash( w, &ofs ) ;
	}
	if( pl_char_move( w ) < 0 ) vg_end( w ) ;
}

static void vg_special( PLAYER_WORK *w )
{
	switch( w->pl_sp_type ){
	case VG_SP_ROLL: case VG_SP_TEAM_ROLL: vg_roll( w ) ; break ;
	case VG_SP_SCARLET: case VG_SP_MIRAGE: case VG_SP_COUNTER: vg_scarlet( w ) ; break ;
	case VG_SP_SKY: case VG_SP_BARCELONA: case VG_SP_IZUNA: vg_wall_attack( w ) ; break ;
	case VG_SP_BLOODY: vg_bloody( w ) ; break ;
	case VG_SP_DROP: vg_drop( w ) ; break ;
	case VG_SP_BACK: case VG_SP_SHORT: vg_evade( w ) ; break ;
	case VG_SP_WALL: vg_wall_jump( w ) ; break ;
	case VG_SP_SNAP: vg_snap( w ) ; break ;
	case VG_SP_TAUNT:
		if( !w->routine_2 ){
			w->routine_2 = 1 ;
			pl_dir_set( w ) ;
			vg_stop( w ) ;
			w->pl_stance = STANCE_STAND ;
			w->pos.y = w->ground_y ;
			w->atck_no = 0 ;
			pl_char_set( w, Char_Special, 0 ) ;
		} else if( pl_char_move( w ) < 0 ) vg_end( w ) ;
		break ;
	default: vg_end( w ) ; break ;
	}
}

static void vg_request( PLAYER_WORK *w, int move, int level, int super )
{
	VEGA_LOCAL_W *v = VG_LW( w ) ;
	v->lvl = level ;
	vega_charge_clear( &v->charge ) ;
	v->up_window = v->jump_started = 0 ;
	w->pl_sp_type = move ;
	if( move != VG_SP_SNAP ) w->atck_level = level != 0 ;
	w->atck_pk = !( move == VG_SP_ROLL || move == VG_SP_SKY || move == VG_SP_BLOODY || move == VG_SP_DROP ) ;
	w->routine_1 = PL_NORM ;
	act_st_set( w, super ? N_SUPER : N_SPECIAL ) ;
	w->routine_2 = w->routine_3 = 0 ;
}

static int vg_is_hyper( int move )
{
	return move == VG_SP_IZUNA || move == VG_SP_MIRAGE || move == VG_SP_BLOODY || move == VG_SP_DROP ;
}

/* Every hyper needs its bar. Bloody High Claw also needs the claw. */
static int vg_hyper_ok( PLAYER_WORK *w, int move )
{
	if( *w->gauge_level < vega_hyper_cost( move ) ) return 0 ;
	return move != VG_SP_BLOODY || !( VG_LW( w )->lost & VEGA_NO_CLAW ) ;
}

/* The hypers are the host's motions with both buttons of one kind, read like
   the native cast's. Bloody High Claw comes first, as in PL08. */
static Uint16 com_bloody[] = { 3, COM_GROUND | COM_HYPER | COM_ALL_SW, VG_SP_BLOODY, 0, KEY_FORWARD, KEY_DOWN, KEY_DOWN | KEY_FORWARD, KEY_PUNCH } ;	/* Bloody High Claw */
static Uint16 com_izuna[] = { 5, COM_GROUND | COM_HYPER | COM_ALL_SW, VG_SP_IZUNA, 0, KEY_BACK, KEY_DOWN | KEY_BACK, KEY_DOWN, KEY_DOWN | KEY_FORWARD, KEY_FORWARD, KEY_KICK } ;	/* Rolling Izuna Drop */
static Uint16 com_mirage[] = { 5, COM_GROUND | COM_HYPER | COM_ALL_SW, VG_SP_MIRAGE, 0, KEY_FORWARD, KEY_DOWN | KEY_FORWARD, KEY_DOWN, KEY_DOWN | KEY_BACK, KEY_BACK, KEY_KICK } ;	/* Scarlet Mirage */

static Uint16 com_drop[] = { 3, COM_AIR | COM_HYPER | COM_ALL_SW, VG_SP_DROP, 0, KEY_DOWN, KEY_DOWN | KEY_FORWARD, KEY_FORWARD, KEY_PUNCH } ;	/* Air Izuna Drop */

/* The air Izuna Drop, read only for a person on the point who is in the air.
   com_nml_ck draws Rnd() for each step it matches, so on the floor the other
   motions keep their draws. A release counts as an edge there too. Ask for
   both punches down, so one punch never does it while the other comes up.
   Outside a combo Vega must be free, not in a move of his own. com_nml_ck lets
   the second punch come a tick after the first, whose normal has begun by then,
   so having been free on the tick before is enough. */
static int vg_drop_motion( PLAYER_WORK *w )
{
	VEGA_LOCAL_W *v = VG_LW( w ) ;
	if( w->cpu_flag ) return 0 ;
	if( w->pl_stance != STANCE_AIR ){
		w->com_w2.step = v->ready = 0 ;
		return 0 ;
	}
	if( w->routine_1 == PL_NORM && w->act_st != N_NML_ATCK && w->act_st != N_SPECIAL && w->act_st != N_SUPER ) v->ready = 2 ;
	else if( v->ready ) v->ready -- ;
	if( !com_nml_ck( w, com_drop, &w->com_w2 ) && !( v->quarter == 3 && ( w->pl_now_lvbt & KEY_PUNCH ) ) ) return 0 ;
	if( ( w->pl_new_lvbt & KEY_PUNCH ) != KEY_PUNCH || !vg_hyper_ok( w, VG_SP_DROP ) ) return 0 ;
	return vg_drop_ok( w ) || ( v->ready && w->act_st != N_SPECIAL && vg_drop_open( w ) ) ;
}

/* A person's hyper. com_ok has already required the floor and a moment where
   a hyper may start. The computer requests its hypers by number in vg_command,
   so com_nml_ck's own computer branch is never reached. */
static int vg_hyper_motion( PLAYER_WORK *w )
{
	if( w->cpu_flag ) return 0 ;
	if( com_nml_ck( w, com_bloody, &w->com_w ) && vg_hyper_ok( w, VG_SP_BLOODY ) ) return VG_SP_BLOODY ;
	if( com_nml_ck( w, com_izuna, &w->com_w0 ) && vg_hyper_ok( w, VG_SP_IZUNA ) ) return VG_SP_IZUNA ;
	if( com_nml_ck( w, com_mirage, &w->com_w1 ) && vg_hyper_ok( w, VG_SP_MIRAGE ) ) return VG_SP_MIRAGE ;
	return 0 ;
}

/* A jump already under way converts to an up special for CvS2's eleven ticks. */
enum { VG_LATE_TICKS = 11 } ;

/* The same quarter circle made on the floor, for the lowest grab: down, down
   forward, forward or up forward, then the jump and both punches. It is counted
   here, apart from com_nml_ck, which would draw Rnd(). */
static void vg_quarter_step( PLAYER_WORK *w )
{
	VEGA_LOCAL_W *v = VG_LW( w ) ;
	int s = w->pl_sw_new ;
	int down = ( s & KEY_DOWN ) != 0, forward = ( s & KEY_FORWARD ) != 0 ;
	if( v->quarter_time ) v->quarter_time -- ;
	else v->quarter = 0 ;
	if( w->pl_stance == STANCE_AIR ) return ;
	if( down && !forward && !( s & KEY_BACK ) ) v->quarter = 1 ;
	else if( down && forward && ( v->quarter == 1 || v->quarter == 2 ) ) v->quarter = 2 ;
	else if( !down && forward && v->quarter == 2 ){
		v->quarter = 3 ;
		v->quarter_time = VG_QUARTER_KEEP ;
		return ;
	} else return ;
	v->quarter_time = VG_QUARTER_GAP ;
}

/* Translate the engine's relative directions and logical attacks explicitly.
   CvS2 accepts either edge. An up motion may finish with a later button,
   provided the same input began the jump while Vega was on the floor. */
static void vg_sample( PLAYER_WORK *w )
{
	VEGA_LOCAL_W *v = VG_LW( w ) ;
	int s = w->pl_sw_new, changed = s ^ w->pl_sw_old ;
	int dir = ( s & KEY_UP ? VEGA_CHARGE_UP : 0 ) | ( s & KEY_DOWN ? VEGA_CHARGE_DOWN : 0 ) |
			  ( s & KEY_BACK ? VEGA_CHARGE_BACK : 0 ) | ( s & KEY_FORWARD ? VEGA_CHARGE_FORWARD : 0 ) ;
	int buttons = ( changed & KEY_LP ? VEGA_CHARGE_LP : 0 ) | ( changed & KEY_HP ? VEGA_CHARGE_HP : 0 ) |
				  ( changed & KEY_LK ? VEGA_CHARGE_LK : 0 ) | ( changed & KEY_HK ? VEGA_CHARGE_HK : 0 ) ;
	int up ;
	vega_charge_step( &v->charge, dir, buttons ) ;
	up = vega_charge_up_window( &v->charge ) != 0 ;
	if( !v->up_window && up ) v->jump_started = w->pl_stance != STANCE_AIR && w->routine_1 == PL_NORM ? VG_LATE_TICKS : 0 ;
	else if( v->jump_started ) v->jump_started -- ;
	if( !up || w->routine_1 != PL_NORM ) v->jump_started = 0 ;
	v->up_window = up ;
	vg_quarter_step( w ) ;
}

/* A person's charge special, or any move the computer requests. The computer
   keeps the hyper rules of the former charge reader. */
static VegaChargeCommand vg_command( PLAYER_WORK *w, int delay )
{
	static const Uint8 hypers[] = { VG_SP_BLOODY, VG_SP_IZUNA, VG_SP_MIRAGE } ;
	VEGA_LOCAL_W *v = VG_LW( w ) ;
	int late = v->jump_started && ( w->act_st == N_JUMP || w->act_st == N_JUMP_AIR ||
									 w->act_st == N_SJUMP || w->act_st == N_SJUMP_AIR ) ;
	int ground = w->pl_stance != STANCE_AIR ;
	int normal = !delay && ( ground || late ) && sp_ok_ck( w ) ;
	Uint16 allowed = 0 ;
	unsigned i ;
	for( i = 0 ; normal && i < VEGA_CHARGE_COUNT ; i++ ){
		int m = vega_charge_rules[i].move ;
		if( ground || m == VG_SP_SKY || m == VG_SP_BARCELONA ) allowed |= VEGA_CHARGE_BIT( m ) ;
	}
	if( !w->cpu_flag ) return vega_charge_peek( &v->charge, allowed ) ;
	if( delay || ( ( ground || late ) && sp_ok_hyper_ck( w ) ) ){
		for( i = 0 ; i < sizeof( hypers ) ; i++ ){
			if( !ground && !delay && hypers[i] != VG_SP_IZUNA ) continue ;
			if( vg_hyper_ok( w, hypers[i] ) ) allowed |= VEGA_CHARGE_BIT( hypers[i] ) ;
		}
	}
	if( w->cpu_sp_flag && ( unsigned )w->cpu_sp_no < 16 && ( allowed & VEGA_CHARGE_BIT( w->cpu_sp_no ) ) )
		return ( VegaChargeCommand ){ w->cpu_sp_no, w->cpu_atck_level > 2 ? 2 : w->cpu_atck_level } ;
	return ( VegaChargeCommand ){ 0, 0 } ;
}

/* Hypers before the charge specials and before the two-button evasions, so a
   half circle back with both kicks is Scarlet Mirage whenever a bar allows. A
   person's motion gives each hyper its strongest PL08 version. */
static void vg_commands( PLAYER_WORK *w )
{
	VEGA_LOCAL_W *v = VG_LW( w ) ;
	VegaChargeCommand cmd ;
	int hyper ;
	if( !w->cpu_flag ) vg_sample( w ) ;
	if( vega_step_locked( w ) ) return ;
	if( pl_v_combi_ck( w ) || pl_assist_ck( w ) || pl_change_ck( w ) || pl_vcounter_ck( w ) ) return ;
	if( ( hyper = vg_hyper_motion( w ) ) != 0 ){
		vg_request( w, hyper, 2, 1 ) ;
		return ;
	}
	if( vg_drop_motion( w ) ){
		vg_request( w, VG_SP_DROP, 2, 1 ) ;
		return ;
	}
	cmd = vg_command( w, 0 ) ;
	if( cmd.move ){
		vg_request( w, cmd.move, cmd.strength, vg_is_hyper( cmd.move ) ) ;
		return ;
	}
	if( pl_snapback_ck( w ) && *w->gauge_level ){
		vg_request( w, VG_SP_SNAP, 2, 1 ) ;
		return ;
	}
	if( pl_chouhatsu_ck( w, VG_SP_TAUNT ) ){
		vg_request( w, VG_SP_TAUNT, 0, 0 ) ;
		return ;
	}
	if( !w->cpu_flag && w->pl_stance != STANCE_AIR && w->act_st != N_GUARD &&
			!( w->pl_sw_new & ( KEY_FORWARD | KEY_DOWN | KEY_UP | KEY_ASSIST ) ) && sp_ok_ck( w ) ){
		int punches = ( w->pl_new_lvbt & KEY_PUNCH ) == KEY_PUNCH && ( w->pl_now_lvbt & KEY_PUNCH ) ;
		int kicks = ( w->pl_new_lvbt & KEY_KICK ) == KEY_KICK && ( w->pl_now_lvbt & KEY_KICK ) ;
		if( punches || kicks ){
			vg_request( w, punches ? VG_SP_BACK : VG_SP_SHORT, 0, 0 ) ;
			return ;
		}
	}
	if( w->act_st == N_JUMP_AIR && w->routine_1 == PL_NORM && w->jump_dir >= 0 && w->wall_flag &&
			w->pos.y > w->ground_y + DOT_Y( 32.0f ) && ( w->pl_sw_new & KEY_UP ) &&
			!( w->pl_now_lvbt & KEY_ATCK ) && sp_ok_ck( w ) ){
		int right = ( w->wall_flag & WALL_RIGHT ) != 0 ;
		if( ( right ? w->spd.x > 0.0f : w->spd.x < 0.0f ) && fighter_physical_x( w ) == ( right ? -1 : 1 ) ){
			v->turn = right ;
			vg_request( w, VG_SP_WALL, 0, 0 ) ;
			return ;
		}
	}
	pl_dash_ck( w ) ;
	pl_sjump_ck( w ) ;
}

static void vg_delay_init( PLAYER_WORK *w )
{
	vega_charge_clear( &VG_LW( w )->charge ) ;
}

/* The engine clears the partner's command works when the hyper starts. A
   person enters the same three motions as on the point. */
static int vg_delay( PLAYER_WORK *w )
{
	VegaChargeCommand cmd = { 0, 2 } ;
	if( w->cpu_flag ) cmd = vg_command( w, 1 ) ;
	else cmd.move = vg_hyper_motion( w ) ;
	if( !cmd.move ) return 0 ;
	w->delay_sp_type = cmd.move ;
	VG_LW( w )->lvl = cmd.strength ;
	vega_charge_clear( &VG_LW( w )->charge ) ;
	return 1 ;
}

static void vg_assist( PLAYER_WORK *w )
{
	int sp = w->pl_personal == 0 ? VG_SP_SCARLET : w->pl_personal == 1 ? VG_SP_ROLL : VG_SP_SKY ;
	vg_request( w, w->team_type == 3 ? VG_SP_COUNTER : sp, 1, 0 ) ;
}

static void vg_unison( PLAYER_WORK *w )
{
	/* PL08 has a complete powered roll without an individual input.
	   Use it for the ground assist's team combo. */
	static const int moves[] = { VG_SP_MIRAGE, VG_SP_TEAM_ROLL, VG_SP_IZUNA } ;
	vg_request( w, moves[w->pl_personal < 3 ? w->pl_personal : 0], 2, 1 ) ;
}

/* Both PL08 steps are hops. N32 and N33 hold the last airborne pose
   until the feet land. N34 and N35 play at rest, with no residual speed. */
static void vg_step( PLAYER_WORK *w )
{
	VEGA_LOCAL_W *v = VG_LW( w ) ;
	int back = w->act_st == N_BACK_DASH ;

	switch( w->routine_2 ){
	case 0:
		w->routine_2 = VG_STEP_START ;
		v->timer = back ? 3 : 2 ;
		vg_stop( w ) ;
		pl_smoke_set( w ) ;
		break ;
	case VG_STEP_START:
		pl_char_move( w ) ;
		if( --v->timer > 0 ) break ;
		w->routine_2 = VG_STEP_AIR ;
		vg_jump( w, back ? -6.5f : 6.5f, 4.5f, back ? 0.0625f : -0.0625f, -0.5f ) ;
		pl_se_req( w, 50 ) ;
		break ;
	case VG_STEP_AIR:
		if( w->cg_ctr > 0 ) pl_char_move( w ) ;
		vg_arc( w ) ;
		if( !vg_landed( w ) ) break ;
		vg_touch_down( w ) ;
		pl_char_set( w, Char_Dash, back ? 3 : 2 ) ;
		w->routine_2 = back ? VG_STEP_BACK_LAND : VG_STEP_RECOVERY ;
		v->timer = 3 ;
		break ;
	default:
		if( w->routine_2 == VG_STEP_BACK_LAND && --v->timer <= 0 ) w->routine_2 = VG_STEP_RECOVERY ;
		if( pl_char_move( w ) < 0 ) pl_stop_stand_ret( w ) ;
	}
}

static void vg_tag( PLAYER_WORK *w )
{
	if( !w->routine_2 ){
		w->routine_2 = 1 ;
		pl_color_set( w, 0 ) ;
		w->pl_stance = STANCE_AIR ;
		w->spd.x = vg_fwd( w, DOT_X( 18.0f ) ) ;
		w->acc.x = 0.0f ;
		w->spd.y = DOT_Y( 2.0f ) ;
		w->acc.y = -DOT_Y( 0.375f ) ;
		w->atck_no = VG_AT_TAG ;
		HIT_RESET( w ) ;
		pl_char_set( w, Char_Extra, 8 ) ;
		host_fighter_cry( w, FIGHTER_VOICE_TAG_IN ) ;
	} else if( w->routine_2 == 1 ){
		pl_char_move( w ) ;
		vg_arc( w ) ;
		if( pl_land_ck( w ) ){
			w->routine_2 = 2 ;
			vg_touch_down( w ) ;
			pl_char_set( w, Char_Extra, 9 ) ;
		}
	} else if( pl_char_move( w ) < 0 ){
		pl_color_set( w, 0 ) ;
		pl_stop_stand_ret( w ) ;
	}
}

static int vg_cpu_confirm( PLAYER_WORK *w, int skill )
{
	PLAYER_WORK *e = w->target_w ;
	int key ;

	if( !e->vital_new || e->routine_1 != PL_DAMAGE || e->dm_at_w != w ) return 0 ;
	if( w->act_st == N_SPECIAL && w->pl_sp_type == VG_SP_ROLL && w->cancel_timer &&
			skill >= 4 && *w->gauge_level && w->pl_stance != STANCE_AIR ){
		w->cpu_sp_flag = 1 ;
		w->cpu_sp_no = VG_SP_MIRAGE ;
		w->cpu_atck_level = 2 ;
		return 1 ;
	}
	if( w->act_st == N_SJUMP_AIR && w->sjump_flag && w->spd.y > 0.0f &&
			( e->dm_atck_no & ATCK_NO_MASK ) == VG_AT_LAUNCH ){
		if( w->pos.y - w->ground_y > DOT_Y( 44.0f ) ) w->pad_sw.now = KEY_LP ;
		return 1 ;
	}
	if( w->act_st != N_NML_ATCK || !( w->hit_flag & HR_HIT ) || w->hit_flag & HR_GUARD ) return 0 ;
	switch( w->atck_no & ATCK_NO_MASK ){
	case ATCK_STAND_LP :
	case ATCK_CROUCH_LK : key = KEY_DOWN | KEY_HP ; break ;
	case VG_AT_LAUNCH :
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

const FighterCpu vega_cpu = {
	.close = 132, .reach = 254, .grab = 174,
	.finisher_cost = VG_BLOODY_COST, .confirm = vg_cpu_confirm
} ;
/* Use the source match-up intros only for fighters on this roster. The
   two hosts number both the claw and the dictator differently. */
enum { VG_ENTRANCE, VG_BOW, VG_TOSS, VG_TURN } ;
static int vg_entrance( PLAYER_WORK *w )
{
	PLAYER_WORK *rival = vega_scene_rival( w ) ;
	if( !rival ) return VG_ENTRANCE ;
	switch( rival->pl_type ){
	case PL_MORRIGAN: case PL_PSYLOCKE: case PL_ROGUE: case PL_TRON:
	case PL_JILL: case PL_RUBY_HEART: case PL_SONSON: case PL_MARROW:
	case PL_CHUN_LI: case PL_ROLL: case PL_BB_HOOD: case PL_FELICIA:
	case PL_SAKURA: case PL_CAMMY: case PL_STORM: case PL_SPIRAL: case PL_MAKI:
		return VG_BOW ;
	case PL_VEGA: case PL_BISON: case PL_KYOSUKE:
		return VG_TOSS ;
	case PL_ZANGIEF: case PL_DHALSIM:
		return VG_TURN ;
	default:
		return VG_ENTRANCE ;
	}
}

static void vg_win( PLAYER_WORK *w )
{
	if( !w->routine_2 ){
		int pose = vg_entrance( w ) == VG_BOW ? 4 : Rnd() & 3 ;
		if( pose == 2 && ( VG_LW( w )->lost & VEGA_NO_MASK ) ) pose = 1 ;
		w->routine_2 = 1 ;
		pl_char_set( w, Char_Win, pose ) ;
		if( pose == 1 ) vega_scene_effect( w, VG_SHINE ) ;
		return ;
	}
	if( pl_win_end_ck( w ) ){
		w->pos.y = w->ground_y ;
		vg_stop( w ) ;
		pl_stand_ret( w ) ;
		return ;
	}
	if( w->char_no.b.no == 3 && w->routine_2 == 2 ){
		vg_arc( w ) ;
		if( !w->cg_type ) pl_char_move( w ) ;
		if( vg_landed( w ) ){
			vg_touch_down( w ) ;
			w->routine_2 = 3 ;
		}
		return ;
	}
	if( w->cg_ctr > 0 && !( w->cg_end_flag & CG_END ) ) pl_char_move( w ) ;
	if( w->cg_type && w->routine_2 == 1 ){
		if( w->char_no.b.no == 3 && w->target_w ){
			w->routine_2 = 2 ;
			w->cg_type = 0 ;
			vg_stop( w ) ;
			w->spd.x = ( w->target_w->pos.x - w->pos.x ) / 100.0f ;
			w->spd.y = DOT_Y( 8.0f ) ;
			w->acc.y = -DOT_Y( 0.3125f ) ;
		} else if( w->char_no.b.no == 4 ){
			w->routine_2 = 2 ;
			vega_scene_effect( w, VG_ROSE ) ;
		}
	}
}

static void vg_appear( PLAYER_WORK *w )
{
	if( !w->routine_2 ){
		int pose = vg_entrance( w ) ;
		w->routine_2 = 1 ;
		w->disp_flag = 1 ;
		pl_char_set( w, Char_Appear, pose ) ;
		if( pose == VG_ENTRANCE ) vega_scene_effect( w, VG_FALLING ) ;
	} else if( pl_char_move( w ) < 0 ) w->routine_1 = 1 ;
	else if( w->routine_2 == 1 && w->char_no.b.no == VG_TOSS && w->cg_type ){
		w->routine_2 = 2 ;
		vega_scene_effect( w, VG_ROSE ) ;
	}
}

static void vg_tick( PLAYER_WORK *w )
{
	int right ;
	vega_gear_step( w ) ;
	if( !vs_sys_work.combo_total[w->pl_no] ) VG_LW( w )->dropped = 0 ;
	if( fighter_throw_turn( w, &VG_LW( w )->steer, &right ) ) vg_throw_face( w, right ) ;
	if( w->routine_1 != PL_NORM ) return ;
	if( w->hit_stop ) vg_bloody_pin( w ) ;
	if( w->act_st == N_NML_ATCK && w->atck_type == 2 ) pl_jump_hit_ck( w ) ;
	if( w->hit_stop == 1 ) vg_bloody_stop( w ) ;
	if( w->hit_stop ) vg_mirage_stop( w ) ;
}

static void vg_reset( PLAYER_WORK *w )
{
	VEGA_LOCAL_W *v = VG_LW( w ) ;
	/* Charge survives hit stun. Discard stale directions when a partner
	   comes in. A delayed hyper's selected strength belongs to that entry. */
	if( !w->be_flag || w->team_no ) vg_delay_init( w ) ;
	v->jump_started = v->up_window = 0 ;
	vega_gear_bank( w ) ;
}

typedef void ( *VG_ACTION )( PLAYER_WORK * ) ;
static VG_ACTION const vega_actions[28] = {
	vg_tick, vg_commands, vg_normal_set, vg_normal, vg_step, vg_step,
	vg_appear, vg_win, vg_special, ( VG_ACTION )vg_throw_check,
	( VG_ACTION )vg_throw_start, vg_throw, vg_hold, ( VG_ACTION )vg_delay,
	vg_tag, 0, vg_unison, vg_unison, vg_assist, vg_assist,
	[TBL_TLOCAL_INIT] = vg_reset, [TBL_DELAY_INIT] = vg_delay_init
} ;

void vega_tbl_set( PLAYER_WORK *w )
{
	int i ;
	for( i = 0 ; i < 28 ; ++i ) w->pl_tbl[i] = vega_actions[i] ;
	memset( VG_LW( w ), 0, sizeof( VEGA_LOCAL_W ) ) ;
	vega_gear_bank( w ) ;
}
#endif
