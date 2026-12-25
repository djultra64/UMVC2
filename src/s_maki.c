/* Maki Genryusai. PL24's motion events with Marvel's team actions, launcher
   and air series. Group 21 keeps the indices of her own CvS2 animations.
   Speeds are the source's, in pixels per tick. */
#if defined(HOST_PORT) && defined(TARGET_DC)
#include "player.h"
#include "pl_char.h"
#include "pl_act.h"
#include "effect.h"
#include "maki_def.h"
#include "training_boxes.h"
#include "maki_cpu.h"
#include "fighter_audio.h"
#include "fighter_throw.h"

_Static_assert( sizeof( MAKI_LOCAL_W ) <= sizeof( ( ( PLAYER_WORK * )0 )->tlocal ), "Maki work exceeds tlocal" ) ;
_Static_assert( MK_AT_LAUNCH == ATCK_CROUCH_HP, "Maki launches with crouching HP" ) ;
_Static_assert( sizeof( HIT_DATA ) > MK_CONTACT_BYTE, "HIT_DATA has no room for the contact number" ) ;

/* Steps inside the normal state that no command can ask for */
enum { MK_CHAIN_GRAB = MK_MOVES, MK_CHAIN_WHIFF } ;
/* Steps of the grabs that start from a slide, a hop or the wall dive */
enum { MK_SLIDE_GRAB = 10, MK_HOP_GRAB = 20 } ;
#define MK_ROW( n ) ( MK_AT_BODY + ( n ) )

static void mk_special( PLAYER_WORK *w ) ;

/* ---- movement ---- */
static void mk_slide( PLAYER_WORK *w )
{
	w->pos.x += w->spd.x ;
	w->spd.x += w->acc.x ;
}

static void mk_arc( PLAYER_WORK *w )
{
	mk_slide( w ) ;
	w->pos.y += w->spd.y ;
	w->spd.y += w->acc.y ;
}

static void mk_stop( PLAYER_WORK *w )
{
	w->spd.x = w->spd.y = w->acc.x = w->acc.y = 0.0f ;
}

static void mk_ground_speed( PLAYER_WORK *w, Float x, Float ax )
{
	w->spd.x = mk_fwd( w, DOT_X( x ) ) ;
	w->acc.x = mk_fwd( w, DOT_X( ax ) ) ;
}

static void mk_jump( PLAYER_WORK *w, Float x, Float y, Float ax, Float ay )
{
	pl_air_set( w ) ;
	mk_ground_speed( w, x, ax ) ;
	w->spd.y = DOT_Y( y ) ;
	w->acc.y = DOT_Y( ay ) ;
}

static void mk_advance( PLAYER_WORK *w, Float distance )
{
	w->pos.x += mk_fwd( w, DOT_X( distance ) ) ;
}

static int mk_landed( PLAYER_WORK *w )
{
	return w->pos.y <= w->ground_y && w->spd.y <= 0.0f ;
}

static void mk_touch_down( PLAYER_WORK *w )
{
	w->pos.y = w->ground_y ;
	w->sjump_flag = 0 ;
	mk_stop( w ) ;
	w->pl_stance = STANCE_STAND ;
	pl_land_ef_set( w ) ;
}

static void mk_camera( PLAYER_WORK *w, int x, int y )
{
	MK_LW( w )->camera = x | y ;
	scr_excep_set( w, x, y ) ;
}

static void mk_end( PLAYER_WORK *w )
{
	if( MK_LW( w )->camera ) mk_camera( w, 0, 0 ) ;
	w->delay_flag = w->delay_timer = 0 ;
	w->hyper_bg = w->hyper_bg_tm = 0 ;
	w->cancel_timer = 0 ;
	w->atck_no = 0 ;
	if( w->pl_stance == STANCE_AIR ) pl_jump_ret( w ) ;
	else pl_stop_stand_ret( w ) ;
}

/* Landing out of a missed air grab has the recovery of a jump. */
static void mk_land( PLAYER_WORK *w )
{
	w->delay_flag = w->delay_timer = 0 ;
	w->hyper_bg = w->hyper_bg_tm = 0 ;
	w->cancel_timer = 0 ;
	w->atck_no = 0 ;
	w->pos.y = w->ground_y ;
	w->sjump_flag = 0 ;
	w->pl_stance = STANCE_STAND ;
	pl_land_set( w ) ;
}

static void mk_quit( PLAYER_WORK *w )
{
	if( pl_char_move( w ) < 0 ) mk_end( w ) ;
}

/* ---- starts, flash, contacts ---- */
enum { MK_KEEP_AIR = 1, MK_KEEP_FACING = 2 } ;
static void mk_start( PLAYER_WORK *w, int gauge, int keep )
{
	MAKI_LOCAL_W *m = MK_LW( w ) ;
	m->flash = m->stage = m->contact = m->count = 0 ;
	m->air = m->released = m->spark = m->kick = 0 ;
	m->timer = 0 ;
	m->carry = 0.0f ;
	w->atck_no = 0 ;
	if( !( keep & MK_KEEP_FACING ) ) pl_dir_set( w ) ;
	if( !( keep & MK_KEEP_AIR ) ){
		w->pos.y = w->ground_y ;
		w->pl_stance = STANCE_STAND ;
		w->sjump_flag = 0 ;
	}
	if( !keep ) mk_stop( w ) ;
	HIT_RESET( w ) ;
	pl_sp_ef_set( w ) ;
	pl_gauge_add( w, gauge ) ;
	if( w->team_type == 6 ){
		w->stop_move_flag = 0xff ;
		w->stop_move_timer = 16 ;
	}
}

static void mk_hyper_tick( PLAYER_WORK *w )
{
	w->delay_timer = 2 ;
	w->hyper_bg_tm = 5 ;
}

/* PL24 marks the long freeze with type 1, or prm 1 in Tesshin Ryu. The
   engine holds time itself, so the marked picture only needs six ticks. */
static int mk_flash( PLAYER_WORK *w, int by_prm, Float x, Float y )
{
	MAKI_LOCAL_W *m = MK_LW( w ) ;
	VEC3 ofs = { DOT_X( x ), DOT_Y( y ), 0.0f } ;
	int mark ;
	mk_hyper_tick( w ) ;
	w->stop_move_timer = w->team_type == 6 ? 2 : 0 ;
	pl_char_move( w ) ;
	mark = by_prm ? w->cg_prm : w->cg_type ;
	if( !m->flash && mark ){
		m->flash = 1 ;
		w->stop_move_flag = w->stop_move_timer = 0 ;
		pl_hyper_start( w, &ofs, maki_hyper_cost( w->pl_sp_type ) ) ;
		w->cg_ctr = 6 ;
	}
	return m->flash && !mark ;
}

/* A new hit is a new contact number, or a strike after a gap. Two rows in
   succession with one number are the same outstretched limb. */
static void mk_contact( PLAYER_WORK *w )
{
	MAKI_LOCAL_W *m = MK_LW( w ) ;
	int no = 0 ;
	if( w->cg_flag2 ){
		no = 0x80 | ( ( const Uint8 * )&w->hit_data_tbl[w->cg_flag2] )[MK_CONTACT_BYTE] ;
		if( no != m->contact ){ HIT_RESET( w ) ; }
		if( w->act_st == N_SPECIAL && w->pl_sp_type != MK_COUNTER ) w->cancel_timer = 6 ;
	}
	w->atck_no = w->cg_flag2 ;
	/* A called partner strikes without the throw. Her slide then knocks
	   the rival away instead of leaving a short stagger with no follow-up. */
	if( w->team_no && w->cg_flag2 == MK_ROW( 37 ) ) w->atck_no = MK_AT_ASSIST_SLIDE ;
	m->contact = no ;
}

static Float mk_limit( Float value, Float step )
{
	return value > step ? step : value < -step ? -step : value ;
}

/* The supers hit at PL24's rhythm, with gaps longer than the host's stagger.
   Renew it only for a rival this fighter's last clean hit left in it, or
   the partner's hyper that she has just relieved. */
static void mk_series_target( PLAYER_WORK *w, Float ahead )
{
	PLAYER_WORK *e = w->target_w ;
	Float y ;
	if( !e || e->routine_1 != PL_DAMAGE || e->dm_no != 19 || !e->vital_new || !e->dm_at_w ) return ;
	if( ( e->dm_at_w != w || e->dm_hit_w != w ) && ( w->team_type != 6 || e->dm_at_w->pl_no != w->pl_no ) ) return ;
	/* After the first contact, pop a short rival into reach of the
	   high follow-ups. A block, whiff or interruption never lifts them. */
	y = e->ground_y ;
	if( e->size_top < 70 ) y += DOT_Y( mk_limit( 70 - e->size_top, 22 ) ) ;
	e->recover_timer = 8 ;
	e->pos.x += mk_limit( w->pos.x + mk_fwd( w, DOT_X( ahead ) * w->scale.x ) - e->pos.x, DOT_X( 10.0f ) ) ;
	e->pos.y += mk_limit( y - e->pos.y, DOT_Y( 15.0f ) ) ;
	e->pl_stance = e->pos.y > e->ground_y ? STANCE_AIR : STANCE_STAND ;
}

/* ---- holding a rival ---- */
static int mk_pair( PLAYER_WORK *w )
{
	PLAYER_WORK *e = w->catch_w ;
	if( !e || e->catch_w != w || e->routine_1 != PL_CAUGHT || e->catch_type ) return 0 ;
	w->catch_flag = 1 ;
	w->catch_ng_timer = w->push_ng_timer = 2 ;
	e->renda_cnt = 0 ;
	e->ukemi_flag = 120 ;
	e->catch_no |= CATCH_ESC_NG ;
	return 1 ;
}

/* The rival by the grip of her current frame. PL24 turns a held body
   about its feet, Marvel about its middle, so a half turn would leave it
   a body's height above her hands. Lower it by that height. */
static void mk_place( PLAYER_WORK *w, PLAYER_WORK *e )
{
	catch_pos_set( w, e ) ;
	if( ( *w->catch_pos_tbl )[maki_grip( w->cg_rival ) & 127].rot & 0x80 )
		e->pos.y += DOT_Y( 2.0f * e->rot_ofs_y ) ;
}

static void mk_grab( PLAYER_WORK *w, PLAYER_WORK *e, int gauge )
{
	MAKI_LOCAL_W *m = MK_LW( w ) ;
	w->catch_no = CATCH_ESC_NG ;
	w->atck_no = 0 ;
	w->cancel_timer = 0 ;
	m->start_x = e->pos.x ;
	m->start_y = e->pos.y ;
	m->released = m->contact = 0 ;
	m->timer = 0 ;
	mk_stop( w ) ;
	pl_sp_catch_set( w, e ) ;
	/* A returning enemy assist can call combo_reset while Maki still
	   holds the point fighter. Keep this combo live until release. */
	e->combo_reset_flag = 0xff ;
	pl_gauge_add( w, gauge ) ;
	nage_se_req( w ) ;
}

/* PL24 plants the rival and moves her while a grab takes hold. The grip
   is the same one the hold callback applies the other way round. */
static void mk_anchor( PLAYER_WORK *w )
{
	MAKI_LOCAL_W *m = MK_LW( w ) ;
	PLAYER_WORK *e = w->catch_w ;
	CATCH_POS *grip = &( *w->catch_pos_tbl )[maki_grip( w->cg_rival ) & 127] ;
	Float y = grip->y ;
	if( y > 0 ) y += ( w->size_top - e->size_top ) / 4 ;
	w->pos.x = m->start_x + ( w->disp_dir ? DOT_X( grip->x ) : -DOT_X( grip->x ) ) ;
	w->pos.y = m->start_y - DOT_Y( y ) ;
	if( w->pos.y < w->ground_y ) w->pos.y = w->ground_y ;
}

static void mk_release( PLAYER_WORK *w, int row )
{
	PLAYER_WORK *e = w->catch_w ;
	int held = mk_pair( w ) ;
	MK_LW( w )->released = 1 ;
	mk_camera( w, 0, 0 ) ;
	w->catch_flag = 0 ;
	if( !held ) return ;
	e->dm_hit_w = w ;
	e->pl_stance = STANCE_AIR ;
	e->atck_no = row ;
	e->pl_dir = w->pl_dir ;
	e->catch_type = row == MK_AT_AIR ? 17 : 1 ;
}

/* One of the holds' blows. The rival stays in her hands. */
static void mk_blow( PLAYER_WORK *w, int row, Float x, Float y )
{
	PLAYER_WORK *e = w->catch_w ;
	HIT_DATA *hit = &w->hit_data_tbl[MK_ROW( row )] ;
	VEC3 ofs = { DOT_X( x ), DOT_Y( y ), 0.0f } ;
	if( !mk_pair( w ) ) return ;
	combo_hit2( e, w, hit ) ;
	e->dm_hit_w = w ;
	e->atck_no = MK_ROW( row ) ;
	catch_damage( w ) ;
	hit_mark_set( w, &ofs, hit->hit_mark ) ;
}

/* A body against the wall or the floor, with PL24's two sounds */
static void mk_quake( PLAYER_WORK *w )
{
	mk_common( w, 52 ) ;
	mk_common( w, 6 ) ;
	scr_work.quake_level = scr_work.quake_flag = 1 ;
}

/* Against the edge of the screen, hers or the one she carries. The time
   limit only matters if the camera mode keeps the edge out of reach. */
static int mk_wall( PLAYER_WORK *w, int right )
{
	int flag = w->wall_flag | ( w->catch_w ? w->catch_w->wall_flag : 0 ) ;
	return ( flag & ( right ? WALL_RIGHT : WALL_LEFT ) ) || ++MK_LW( w )->timer > 90 ;
}

/* Reach the edge she faces in about 21 ticks from anywhere on screen. */
static void mk_leap( PLAYER_WORK *w, Float y, Float ay )
{
	mk_jump( w, 0, y, 0, ay ) ;
	w->spd.x = ( scr_work.eye[0].x + ( w->disp_dir ? 1.0f : -1.0f ) * DOT_X( 192.0f ) - w->pos.x ) * ( 12.0f / 256.0f ) ;
	MK_LW( w )->timer = 0 ;
}

static void mk_fly( PLAYER_WORK *w )
{
	mk_arc( w ) ;
	if( w->pos.y < w->ground_y ) w->pos.y = w->ground_y ;
}

/* A clean hit on the rival on point, still fresh enough to be grabbed.
   Partners called in for an assist only strike. */
static int mk_grabbable( PLAYER_WORK *w )
{
	PLAYER_WORK *e = w->target_w ;
	return !w->team_no && e && e->be_flag && e->vital_new && !e->team_no && e->routine_1 == PL_DAMAGE &&
		e->pl_stance != STANCE_DOWN &&
		e->dm_at_w == w && e->dm_hit_w == w && ( w->hit_flag & HR_HIT ) && !( w->hit_flag & HR_GUARD ) &&
		!ABYSS_CK( e ) && !ultimate_routes_protected( e ) ;
}

static int mk_connected( PLAYER_WORK *w, int row )
{
	return mk_grabbable( w ) && ( w->target_w->dm_atck_no & ATCK_NO_MASK ) == MK_ROW( row ) ;
}

/* ---- orders ---- */
static void mk_request( PLAYER_WORK *w, int move, int level, int turn )
{
	MAKI_LOCAL_W *m = MK_LW( w ) ;
	m->lvl = level ;
	m->turn = turn ;
	memset( &m->input, 0, sizeof( m->input ) ) ;
	w->pl_sp_type = move ;
	/* pl_snapback_ck stores the requested reserve in atck_level. */
	if( move != MK_SNAP ) w->atck_level = level != 0 ;
	w->atck_pk = maki_is_kick( move ) ;
	w->routine_1 = PL_NORM ;
	act_st_set( w, maki_is_hyper( move ) || move == MK_SNAP ? N_SUPER : N_SPECIAL ) ;
	w->routine_2 = w->routine_3 = 0 ;
}

/* ---- normals ---- */
static int mk_distance( PLAYER_WORK *w )
{
	Float dx = w->target_w->pos.x - w->pos.x ;
	return ( int )( ( dx < 0 ? -dx : dx ) / DOT_X( 1.0f ) ) ;
}

static void mk_normal_set( PLAYER_WORK *w )
{
	/* Elbow, then the target chain's three steps */
	static const Uint8 chain_rows[] = { 55, 31, 99, 100 } ;
	MAKI_LOCAL_W *m = MK_LW( w ) ;
	int air = w->atck_type == 1 || w->atck_type == 2, kick = w->atck_pk != 0, base ;
	MakiNormalAsk ask = { 0 } ;
	MakiNormal normal ;
	if( air ){
		int mask = kick ? JATK_K_MASK : JATK_P_MASK ;
		if( !( w->jump_atk_cnt & mask ) && w->atck_type != 2 ) return ;
		if( w->jump_atk_cnt & mask ) w->jump_atk_cnt -= kick ? 0x10 : 1 ;
	}
	ask.prev = w->act_st == N_NML_ATCK && w->hit_flag ? m->normal : MK_NO_NORMAL ;
	ask.air = air ;
	ask.crouch = w->pl_stance == STANCE_CROUCH ;
	ask.diagonal = w->jump_dir >= 0 ;	/* Marvel: -1 neutral, 0 forward, 1 back */
	ask.kick = kick ;
	ask.level = ( unsigned )w->nml_no > 2 ? 0 : w->nml_no ;
	ask.lever = maki_lever( w->atck_lever ) ;
	ask.both = ( w->pl_sw_new & KEY_PUNCH ) == KEY_PUNCH ;
	ask.cpu = w->cpu_flag != 0 ;
	ask.distance = mk_distance( w ) ;
	normal = maki_normal( &ask ) ;

	if( !air ){
		pl_brake_set( w ) ;
		w->routine_2 = 0 ;
	}
	if( normal.no == MK_CHAIN_THROW ){
		/* Judge the hit now. The grab itself starts on her next move. */
		m->stage = mk_grabbable( w ) && w->target_w->pos.y < w->target_w->ground_y + DOT_Y( 40.0f ) &&
			ask.distance <= 100 ;
		m->normal = MK_CHAIN_THROW ;
		w->chain_tbl = 0 ;
		w->atck_no = 0 ;
		return ;	/* hit_flag stays set, so the punch cannot hit again */
	}
	base = ( air ? ATCK_JUMP_LP : ask.crouch ? ATCK_CROUCH_LP : ATCK_STAND_LP ) + ( kick ? 3 : 0 ) ;
	m->normal = normal.no ;
	m->lvl = normal.level ;
	m->stage = m->contact = 0 ;
	w->nml_level = normal.level ;
	w->atck_no = normal.no >= MK_ELBOW ? MK_ROW( chain_rows[normal.no - MK_ELBOW] ) : base + normal.level ;
	w->chain_tbl = ( Sint8 * )maki_chain( normal.no, normal.level, w->atck_type == 2, kick, ask.lever ) ;
	if( normal.half_x ) w->spd.x *= 0.5f ;
	if( normal.advance ){
		mk_stop( w ) ;
		w->pl_stance = STANCE_STAND ;
		mk_advance( w, normal.advance ) ;
	}
	HIT_RESET( w ) ;
	/* A14 and the jumping buttons also have Marvel variants. Only those
	   variants include the low start of the tonfa swing and the shorter
	   startup needed to catch a rising target. Keep the elbow separate. */
	if( w->atck_no == MK_AT_LAUNCH ) pl_char_set( w, Char_Crouch_P, 2 ) ;
	else if( w->atck_type == 2 && normal.no != MK_ELBOW )
		pl_char_set( w, Char_Jump_P + kick, 3 + normal.level ) ;
	else pl_char_set( w, MK_NORMAL, normal.no ) ;
}

static void mk_normal( PLAYER_WORK *w )
{
	MAKI_LOCAL_W *m = MK_LW( w ) ;
	if( m->normal == MK_CHAIN_THROW ){
		mk_request( w, m->stage ? MK_CHAIN_GRAB : MK_CHAIN_WHIFF, 0, 0 ) ;
		mk_special( w ) ;
		return ;
	}
	if( w->atck_type == 1 || w->atck_type == 2 ){
		if( w->atck_type == 2 ) pl_sjump_ctrl( w ) ;
		pl_jump_move( w ) ;
		pl_sjump_top_ck( w ) ;
		if( pl_char_move( w ) < 0 && m->normal != MK_ELBOW ) pl_jump_ret( w ) ;
		if( pl_land_ck( w ) ) pl_land_set( w ) ;
		return ;
	}
	if( w->atck_type == 3 ) pl_smoke_set( w ) ;
	mk_arc( w ) ;
	pl_brake_stop( w ) ;
	if( pl_char_move( w ) < 0 ){
		pl_stop_stand_ret( w ) ;
		return ;
	}
	/* Marvel pushes back further than PL24. The heavy punch of the chain
	   keeps a rival it hit within reach of the kick and the throw. */
	if( m->normal == MK_CHAIN_HP && mk_connected( w, 99 ) && mk_distance( w ) > 62 )
		w->target_w->pos.x -= mk_fwd( w, DOT_X( 6.0f ) ) ;
	/* The far heavy kick steps in on each of its marked pictures. */
	if( w->cg_prm && ( m->normal == 11 || m->normal == MK_CHAIN_HK ) ){
		w->cg_prm = 0 ;
		mk_advance( w, 8 ) ;
	}
}

static void mk_chain_grab( PLAYER_WORK *w )
{
	MAKI_LOCAL_W *m = MK_LW( w ) ;
	if( !w->routine_2 ){
		mk_start( w, 0, MK_KEEP_FACING ) ;
		mk_stop( w ) ;
		w->routine_2 = 1 ;
		if( !w->target_w->vital_new || w->target_w->routine_1 != PL_DAMAGE ) w->pl_sp_type = MK_CHAIN_WHIFF ;
		if( w->pl_sp_type == MK_CHAIN_WHIFF ){
			pl_char_set( w, MK_NORMAL, MK_CHAIN_MISS ) ;
			return ;
		}
		mk_grab( w, w->target_w, 0 ) ;
		pl_char_set( w, Char_Special, 1 ) ;
		mk_anchor( w ) ;
		w->pos.y = w->ground_y ;
		return ;
	}
	if( w->pl_sp_type == MK_CHAIN_GRAB && !m->released ){
		if( !mk_pair( w ) ){
			mk_end( w ) ;
			return ;
		}
		pl_char_move( w ) ;
		if( w->cg_type ) mk_release( w, MK_ROW( 40 ) ) ;
		return ;
	}
	mk_quit( w ) ;
}

/* ---- specials ---- */
static void mk_genko( PLAYER_WORK *w )
{
	MAKI_LOCAL_W *m = MK_LW( w ) ;
	if( !w->routine_2 ){
		mk_start( w, 4, 0 ) ;
		w->routine_2 = 1 ;
		mk_ground_speed( w, 4 + 2 * m->lvl, -0.25f - 0.125f * m->lvl ) ;
		pl_char_set( w, Char_Special, 5 + m->lvl ) ;
		return ;
	}
	if( pl_char_move( w ) < 0 ){
		mk_end( w ) ;
		return ;
	}
	if( w->cg_type ){
		if( !m->stage ){
			m->stage = 1 ;
			pl_smoke_set( w ) ;
		}
		if( mk_fwd( w, w->spd.x ) > 0.0f ) mk_slide( w ) ;
	}
	mk_contact( w ) ;
}

/* The rival stands at the end of the stage, not just at the screen's edge.
   Everybody stops 21 source pixels short of it. */
static int mk_cornered( PLAYER_WORK *w, PLAYER_WORK *e )
{
	Float room = w->disp_dir ? scr_work.stage_right - e->pos.x : e->pos.x - scr_work.stage_left ;
	return room < DOT_X( 40.0f ) ;
}

/* The two throws out of the run, and out of the dive from the wall. They
   differ in the first leap and in where the damage falls. The hop throw
   drops a cornered rival at her feet, once per combo: neither a second
   hold nor a rival already struck on the floor gets that release. */
static void mk_run_throw( PLAYER_WORK *w )
{
	MAKI_LOCAL_W *m = MK_LW( w ) ;
	int hop = w->routine_2 >= MK_HOP_GRAB ;
	int step = w->routine_2 - ( hop ? MK_HOP_GRAB : MK_SLIDE_GRAB ) ;
	if( !m->released && !mk_pair( w ) ){
		mk_end( w ) ;
		return ;
	}
	if( step != 1 && step != 3 && pl_char_move( w ) < 0 && step == 2 && m->released ){
		mk_end( w ) ;
		return ;
	}
	switch( step ){
	case 0:
		if( w->cg_prm ) mk_anchor( w ) ;
		else {
			w->routine_2++ ;
			mk_jump( w, 3, hop ? 4 : 6, 0, -0.375f ) ;
		}
		break ;
	case 1:
		if( !( w->cg_end_flag & CG_END ) ) pl_char_move( w ) ;
		mk_arc( w ) ;
		if( !mk_landed( w ) ) break ;
		w->routine_2++ ;
		mk_touch_down( w ) ;
		pl_char_set( w, Char_Special, hop ? 17 : 20 ) ;
		if( hop ) mk_blow( w, 41, -46, 0 ) ;
		mk_quake( w ) ;
		break ;
	case 2: {
		int row ;
		/* Unreleased, mk_pair has just vouched for the rival. */
		if( !m->released ){
			PLAYER_WORK *e = w->catch_w ;
			m->corner = hop && mk_cornered( w, e ) && !e->catch_cnt && !e->down_hit_flag ;
		}
		row = m->corner ? MK_AT_CORNER : MK_ROW( hop ? 83 : 42 ) ;
		if( w->cg_type ){
			w->cg_type = 0 ;
			mk_release( w, row ) ;
		}
		if( w->cg_prm ){
			w->routine_2++ ;
			if( !m->released ) mk_release( w, row ) ;
			mk_jump( w, m->corner ? 0 : -3, m->corner ? 3 : 4, 0, -0.375f ) ;
		}
		break ;
	}
	default:
		if( !( w->cg_end_flag & CG_END ) ) pl_char_move( w ) ;
		mk_arc( w ) ;
		if( !mk_landed( w ) ) break ;
		mk_touch_down( w ) ;
		w->pl_sp_type = MK_HAYAGAKE ;
		w->routine_2 = 6 ;
		pl_char_set( w, Char_Special, hop ? 18 : 21 ) ;
	}
}

static void mk_run_start( PLAYER_WORK *w, int speed )
{
	MAKI_LOCAL_W *m = MK_LW( w ) ;
	w->routine_2 = 1 ;
	m->timer = 60 ;
	m->roll = w->cpu_flag || w->team_no ? Rnd() & 15 : 0 ;
	m->kick = 0 ;
	mk_ground_speed( w, speed, 0 ) ;
}

/* The kick picked during a run: 0 to 2, -1 none, 3 the other run. */
static int mk_run_choice( PLAYER_WORK *w, int run )
{
	MAKI_LOCAL_W *m = MK_LW( w ) ;
	int kick = m->kick ;
	m->kick = 0 ;
	if( w->team_no ) return mk_distance( w ) < 112 || m->timer < 36 ? 1 : -1 ;
	if( w->cpu_flag ){
		if( run == MK_RUN_FORWARD && w->target_w->pl_dir == w->pl_dir && mk_distance( w ) >= 128 ) return 0 ;
		return maki_cpu_follow( run, m->roll, mk_distance( w ), m->timer ) ;
	}
	return kick ? kick - 1 : -1 ;
}

static void mk_hayagake( PLAYER_WORK *w )
{
	MAKI_LOCAL_W *m = MK_LW( w ) ;
	if( w->routine_2 >= MK_SLIDE_GRAB ){
		mk_run_throw( w ) ;
		return ;
	}
	switch( w->routine_2 ){
	case 0:
		if( m->turn ){
			/* From the run back: brake the old speed and come forward. */
			mk_start( w, 0, MK_KEEP_FACING ) ;
			w->routine_2 = 7 ;
			w->acc.x = mk_fwd( w, DOT_X( 0.5f ) ) ;
			pl_char_set( w, Char_Special, 62 ) ;
			break ;
		}
		mk_start( w, 4, 0 ) ;
		mk_run_start( w, 8 ) ;
		mk_common( w, 62 ) ;
		pl_char_set( w, Char_Special, 11 ) ;
		break ;
	case 1: {
		int kick = mk_run_choice( w, MK_RUN_FORWARD ) ;
		if( kick == 3 ){
			mk_request( w, MK_SAKA, m->lvl, 1 ) ;
			mk_special( w ) ;
			return ;
		}
		if( kick < 0 && --m->timer <= 0 ) kick = 0 ;
		if( kick < 0 ){
			mk_slide( w ) ;
			pl_char_move( w ) ;
			break ;
		}
		w->routine_2 = 2 + kick ;
		HIT_RESET( w ) ;
		if( !kick ){
			w->acc.x = mk_fwd( w, DOT_X( -0.5f ) ) ;
			mk_common( w, 75 ) ;
		}
		else if( kick == 1 ) mk_ground_speed( w, 8, -0.25f ) ;
		else mk_jump( w, 4, 7.5f, -0.0625f, -0.5f ) ;
		pl_char_set( w, Char_Special, 12 + kick ) ;
		pl_smoke_set( w ) ;
		break ;
	}
	case 3:
		if( mk_connected( w, 37 ) ){
			w->routine_2 = MK_SLIDE_GRAB ;
			mk_grab( w, w->target_w, 0 ) ;
			pl_char_set( w, Char_Special, 19 ) ;
			mk_anchor( w ) ;
			return ;
		}
		/* fall through */
	case 2:
		if( w->cg_type ) mk_slide( w ) ;
		if( pl_char_move( w ) < 0 ){
			mk_end( w ) ;
			return ;
		}
		mk_contact( w ) ;
		break ;
	case 4:
		if( mk_connected( w, 38 ) ){
			w->routine_2 = MK_HOP_GRAB ;
			mk_grab( w, w->target_w, 0 ) ;
			pl_char_set( w, Char_Special, 16 ) ;
			mk_anchor( w ) ;
			return ;
		}
		pl_char_move( w ) ;
		mk_arc( w ) ;
		if( mk_landed( w ) ){
			mk_touch_down( w ) ;
			w->routine_2 = 6 ;
			w->atck_no = 0 ;
			pl_char_set( w, Char_Special, 15 ) ;
		} else mk_contact( w ) ;
		break ;
	case 7:
		pl_char_move( w ) ;
		mk_slide( w ) ;
		if( !w->cg_type ){
			mk_run_start( w, 8 ) ;
			pl_gauge_add( w, 4 ) ;
		}
		break ;
	default:
		mk_quit( w ) ;
	}
}

/* Into a super jump without the crouch: the run back already spent it. */
static void mk_super_jump( PLAYER_WORK *w, int dir )
{
	int i = 0 ;
	w->cancel_timer = 0 ;
	w->atck_no = 0 ;
	pl_dir_set( w ) ;
	pl_air_set( w ) ;
	w->jump_dir = dir ;
	w->sjump_flag = 1 ;
	mk_stop( w ) ;
	pl_jump_spd_set( w ) ;
	w->routine_1 = PL_NORM ;
	act_st_set( w, N_SJUMP_AIR ) ;
	w->routine_2 = w->routine_3 = 0 ;
	do pl_char_set2( w, Char_Jump, 7 + dir, i ) ; while( ( w->cg_type & 15 ) && ++i < 8 ) ;
	sjump_se_req( w ) ;
	shock_set( &w->pos, 0 ) ;
}

static void mk_saka( PLAYER_WORK *w )
{
	static const Uint8 stops[] = { 60, 63, 64 } ;
	MAKI_LOCAL_W *m = MK_LW( w ) ;
	switch( w->routine_2 ){
	case 0: {
		int turn = m->turn ;
		mk_start( w, 0, turn ? MK_KEEP_FACING : 0 ) ;
		if( turn ){
			w->routine_2 = 6 ;
			w->acc.x = mk_fwd( w, DOT_X( -0.5f ) ) ;
		} else mk_run_start( w, -8 ) ;
		pl_char_set( w, Char_Special, 61 ) ;
		break ;
	}
	case 1: {
		int kick = mk_run_choice( w, MK_RUN_BACK ) ;
		if( kick < 0 && --m->timer <= 0 ) kick = 0 ;
		if( kick >= 0 ){
			w->routine_2 = 2 + kick ;
			w->acc.x = mk_fwd( w, DOT_X( 0.5f ) ) ;
			mk_common( w, 75 ) ;
			pl_char_set( w, Char_Special, stops[kick] ) ;
			pl_smoke_set( w ) ;
			break ;
		}
		pl_char_move( w ) ;
		if( !w->cg_type ) mk_slide( w ) ;
		break ;
	}
	case 6:
		pl_char_move( w ) ;
		mk_slide( w ) ;
		if( !w->cg_type ){
			mk_run_start( w, -8 ) ;
			mk_common( w, 62 ) ;
		}
		break ;
	default:
		if( w->cg_type ) mk_slide( w ) ;
		if( pl_char_move( w ) < 0 ){
			if( w->routine_2 == 2 ) mk_end( w ) ;
			else mk_super_jump( w, w->routine_2 - 3 ) ;
		}
	}
}

/* The grab against one of the rival's boxes. An empty box is never touched. */
static int mk_reaches( PLAYER_WORK *w, PLAYER_WORK *e, Sint16 no, Uint16 body )
{
	HIT_BOX *box = &e->hit_box_tbl[body &= BOX_MASK] ;
	return body && box->w && box->h && box_ck( w, e, no, body ) ;
}

/* Her air series leaves the rival reeling in the air, which pl_catch_ck
   refuses. Tengu Daoshi alone may catch a body that her own blows keep
   there. The throw count still ends it: two holds per combo at most.
   Struck bodies have no throw box, and many of the cast use only the
   second of their four body boxes, so look at them all like a strike. */
static PLAYER_WORK *mk_catch_juggled( PLAYER_WORK *w )
{
	PLAYER_WORK *e = w->target_w ;
	FRAME_BOX *box ;
	Sint16 no = w->frame_box->atck_box2 ;
	if( no >= 0 || vs_sys_work.vs_st != VS_FIGHT || ( vs_sys_work.ctrl_flag & CTRL_NO_THROW ) ||
			w->catch_atck_ng_timer || w->team_no || !e ) return 0 ;
	if( !e->be_flag || !e->vital_new || e->nml_catch_ng_timer || !e->dm_flag || e->team_no || e->change_req ||
			e->routine_1 != PL_DAMAGE || e->pl_stance != STANCE_AIR || !( e->pos.y > e->ground_y ) ||
			e->dm_at_w != w || e->dm_hit_w != w || e->catch_cnt >= 2 ||
			ABYSS_CK( e ) || ultimate_routes_protected( e ) ) return 0 ;
	no &= BOX_MASK ;
	box = e->frame_box ;
	training_boxes_check( e, box->catch_box, TRAINING_BOX_HELD ) ;
	if( box->unk_0e > 0 ) training_boxes_check( e, box->unk_0e, TRAINING_BOX_HELD ) ;
	if( box->catch_box && box_ck( w, e, no, box->catch_box ) ) return e ;
	if( box->unk_0e > 0 && box_ck( w, e, no, box->unk_0e ) ) return e ;
	if( mk_reaches( w, e, no, box->body_box0 ) || mk_reaches( w, e, no, box->body_box1 ) ||
			mk_reaches( w, e, no, box->body_box2 ) || mk_reaches( w, e, no, box->body_box3 ) ) return e ;
	return 0 ;
}

/* Tengu Daoshi: caught in the air, carried to the edge she faces, kicked
   off it and driven into the floor. */
static void mk_tengu( PLAYER_WORK *w )
{
	MAKI_LOCAL_W *m = MK_LW( w ) ;
	PLAYER_WORK *e ;
	int juggled = 0 ;
	if( w->routine_2 >= 2 && w->routine_2 <= 6 && !m->released && !mk_pair( w ) ){
		mk_end( w ) ;
		return ;
	}
	switch( w->routine_2 ){
	case 0:
		mk_start( w, 0, MK_KEEP_AIR ) ;
		w->routine_2 = 1 ;
		if( m->lvl ) pl_char_set( w, MK_NORMAL, MK_TENGU_M + m->lvl - 1 ) ;
		else pl_char_set( w, Char_Special, 4 ) ;
		break ;
	case 1:
		pl_char_move( w ) ;
		mk_arc( w ) ;
		if( mk_landed( w ) ){
			mk_land( w ) ;
			break ;
		}
		if( !w->cg_type ) break ;
		w->cg_type = 0 ;
		mk_advance( w, 4 + 4 * m->lvl ) ;
		if( !( e = pl_catch_ck( w ) ) ) juggled = ( e = mk_catch_juggled( w ) ) != 0 ;
		if( e ){
			w->routine_2 = 2 ;
			if( juggled ) w->atck_pow = ( w->atck_plus ? w->atck_plus : 32 ) * MK_TENGU_COMBO / 32 ;
			w->sjump_flag = 0 ;
			mk_grab( w, e, 4 ) ;
			mk_camera( w, 1, 5 ) ;
			pl_char_set( w, Char_Special, 22 ) ;
		}
		break ;
	case 2:
		pl_char_move( w ) ;
		if( w->cg_prm ) break ;
		w->routine_2 = 3 ;
		mk_leap( w, 3, -0.125f ) ;
		mk_voice( w, 8 ) ;
		mk_common( w, 84 ) ;
		break ;
	case 3:
		if( !w->cg_type ) pl_char_move( w ) ;
		mk_fly( w ) ;
		if( mk_wall( w, w->disp_dir ) ){
			w->routine_2 = 4 ;
			mk_stop( w ) ;
			mk_blow( w, 71 + m->lvl, -32, 62 ) ;
			mk_quake( w ) ;
		}
		break ;
	case 4:
		pl_char_move( w ) ;
		if( w->cg_prm ) break ;
		w->routine_2 = 5 ;
		mk_jump( w, -4, 4, 0, -0.5f ) ;
		mk_common( w, 49 ) ;
		mk_voice( w, 25 ) ;
		break ;
	case 5:
		if( !( w->cg_end_flag & CG_END ) ) pl_char_move( w ) ;
		mk_arc( w ) ;
		if( mk_landed( w ) ){
			w->routine_2 = 6 ;
			mk_touch_down( w ) ;
			pl_char_set( w, Char_Special, 23 ) ;
			mk_blow( w, 77 + m->lvl, -24, 0 ) ;
			mk_quake( w ) ;
		}
		break ;
	case 6:
		pl_char_move( w ) ;
		if( w->cg_type == 1 ){
			w->cg_type = 0 ;
			mk_release( w, MK_ROW( 45 ) ) ;
		}
		if( !w->cg_prm ){
			w->routine_2 = 7 ;
			if( !m->released ) mk_release( w, MK_ROW( 45 ) ) ;
			mk_jump( w, 3, 4, 0, -0.375f ) ;
		}
		break ;
	case 7:
		if( !( w->cg_end_flag & CG_END ) ) pl_char_move( w ) ;
		mk_arc( w ) ;
		if( mk_landed( w ) ){
			w->routine_2 = 8 ;
			mk_touch_down( w ) ;
			pl_char_set( w, Char_Special, 24 ) ;
		}
		break ;
	default:
		mk_quit( w ) ;
	}
}

/* Light punch off the wall: a forward jump, half as high. The common jump
   caps the speed below hers. maki_tick adds what is missing. */
static void mk_wall_jump( PLAYER_WORK *w )
{
	MAKI_LOCAL_W *m = MK_LW( w ) ;
	int i = 0 ;
	w->cancel_timer = 0 ;
	w->atck_no = 0 ;
	w->sjump_flag = 0 ;
	w->jump_dir = 0 ;
	pl_jump_spd_set( w ) ;
	w->spd.y *= 0.5f ;
	w->spd.x = mk_fwd( w, DOT_X( 5.0f ) ) ;
	m->carry = mk_fwd( w, DOT_X( 2.5f ) ) ;
	w->jump_atk_cnt = JATK_ONE ;
	w->routine_1 = PL_NORM ;
	act_st_set( w, N_JUMP_AIR ) ;
	w->routine_2 = 1 ;
	do pl_char_set2( w, Char_Jump, 1, i ) ; while( ( w->cg_type & 15 ) && ++i < 8 ) ;
	mk_common( w, 49 ) ;
}

static void mk_hassou( PLAYER_WORK *w )
{
	MAKI_LOCAL_W *m = MK_LW( w ) ;
	int punch = w->pl_sp_type == MK_HASSOU_P ;
	PLAYER_WORK *e ;
	switch( w->routine_2 ){
	case 0: {
		int away = ( w->wall_flag & WALL_LEFT ) != 0 ;
		mk_start( w, m->lvl ? 4 : 0, MK_KEEP_AIR ) ;
		mk_stop( w ) ;
		w->sjump_flag = 0 ;
		w->pl_dir = w->disp_dir = away ;
		w->routine_2 = !m->lvl ? 1 : punch ? 6 : 4 ;
		pl_char_set( w, Char_Special, !m->lvl ? 29 : punch ? 27 : 25 ) ;
		break ;
	}
	case 1:
		pl_char_move( w ) ;
		if( punch && w->cg_prm ) mk_wall_jump( w ) ;
		else if( !w->cg_type ){
			w->routine_2 = 2 ;
			mk_jump( w, 0, 0, 0, -0.375f ) ;
		}
		break ;
	case 4:
		pl_char_move( w ) ;
		if( !w->cg_type ){
			w->routine_2 = 5 ;
			if( m->lvl == 1 ) mk_jump( w, 2, -2, 0, -0.5f ) ;
			else mk_jump( w, 8, -1, 0, -0.5f ) ;
		}
		break ;
	case 2:
	case 5:
		pl_char_move( w ) ;
		mk_arc( w ) ;
		if( mk_landed( w ) ){
			mk_touch_down( w ) ;
			w->atck_no = 0 ;
			pl_char_set( w, Char_Special, w->routine_2 == 2 ? 30 : 26 ) ;
			w->routine_2 = 3 ;
		} else mk_contact( w ) ;
		break ;
	case 6:
		pl_char_move( w ) ;
		if( !w->cg_type ){
			w->routine_2 = 7 ;
			mk_jump( w, m->lvl == 1 ? 4 : 8, 0, 0, -0.375f ) ;
		}
		break ;
	case 7:
		pl_char_move( w ) ;
		mk_arc( w ) ;
		if( mk_landed( w ) ){
			mk_touch_down( w ) ;
			w->routine_2 = 8 ;
			mk_ground_speed( w, 6, -0.375f ) ;
			pl_char_set( w, Char_Special, 28 ) ;
		} else if( w->cg_prm && !w->team_no && w->target_w->pl_stance != STANCE_AIR && ( e = pl_catch_ck2( w ) ) ){
			w->pl_sp_type = MK_HAYAGAKE ;
			w->routine_2 = MK_HOP_GRAB ;
			mk_grab( w, e, 0 ) ;
			mk_voice( w, 38 ) ;
			pl_char_set( w, Char_Special, 16 ) ;
			mk_anchor( w ) ;
		}
		break ;
	case 8:
		if( pl_char_move( w ) < 0 ) mk_end( w ) ;
		else if( w->cg_type && mk_fwd( w, w->spd.x ) > 0.0f ) mk_slide( w ) ;
		break ;
	default:
		mk_quit( w ) ;
	}
}

/* Reppu Kyaku, and the same whirl as the team's counter. Only the first
   costs vitality, and never for a partner's call. */
static void mk_reppu( PLAYER_WORK *w )
{
	MAKI_LOCAL_W *m = MK_LW( w ) ;
	int counter = w->pl_sp_type == MK_COUNTER ;
	switch( w->routine_2 ){
	case 0:
		mk_start( w, 0, 0 ) ;
		w->routine_2 = 1 ;
		m->count = 3 ;
		if( !counter && !w->team_no ) vital_add_dmg2( w, -MK_REPPU_LIFE ) ;
		pl_char_set( w, Char_Special, counter ? 55 : 8 ) ;
		break ;
	case 1:
		pl_char_move( w ) ;
		if( w->cg_type ){
			w->cg_type = 0 ;
			if( !m->spark ){
				m->spark = 1 ;
				maki_effect( w, MK_EF_WHIRL ) ;
			}
			if( !--m->count ){
				w->routine_2 = 2 ;
				w->atck_no = 0 ;
				w->pl_dir = w->disp_dir ;
				pl_char_set( w, Char_Special, counter ? 56 : 9 ) ;
				break ;
			}
		}
		/* The tonfas sweep behind her too, and push that way. */
		w->pl_dir = w->disp_dir ;
		if( w->cg_flag2 == MK_ROW( 36 ) && ( w->target_w->pos.x > w->pos.x ) != ( w->disp_dir != 0 ) ) w->pl_dir ^= 1 ;
		mk_contact( w ) ;
		break ;
	case 2:
		pl_char_move( w ) ;
		if( !w->cg_type ){
			w->routine_2 = 3 ;
			mk_jump( w, -4, 4, 0, -0.375f ) ;
		}
		break ;
	case 3:
		if( !( w->cg_end_flag & CG_END ) ) pl_char_move( w ) ;
		mk_arc( w ) ;
		if( mk_landed( w ) ){
			w->routine_2 = 4 ;
			mk_touch_down( w ) ;
			pl_char_set( w, Char_Special, counter ? 57 : 10 ) ;
		}
		break ;
	default:
		mk_quit( w ) ;
	}
}

/* ---- supers ---- */
static void mk_ajisai( PLAYER_WORK *w )
{
	MAKI_LOCAL_W *m = MK_LW( w ) ;
	if( w->routine_2 >= 2 ){
		mk_hyper_tick( w ) ;
		if( w->routine_2 < 4 ) mk_series_target( w, 46 ) ;
	} else if( w->team_type == 6 && w->routine_2 ) mk_series_target( w, 46 ) ;
	switch( w->routine_2 ){
	case 0:
		mk_start( w, 0, 0 ) ;
		m->lvl = maki_hyper_cost( w->pl_sp_type ) - 1 ;
		w->routine_2 = 1 ;
		pl_char_set( w, Char_Special, 49 + m->lvl ) ;
		return ;
	case 1:
		if( !mk_flash( w, 0, 32, 80 ) ) return ;
		w->routine_2 = 2 ;
		break ;
	case 2:
		if( pl_char_move( w ) < 0 ){
			mk_end( w ) ;
			return ;
		}
		if( w->cg_type == 1 ) mk_advance( w, 16 ) ;
		else if( w->cg_type == 2 ){
			w->routine_2 = 3 ;
			mk_jump( w, 0, 4 + 2 * m->lvl, 0, -0.375f ) ;
		}
		w->cg_type = 0 ;
		break ;
	case 3:
		if( !( w->cg_end_flag & CG_END ) ) pl_char_move( w ) ;
		mk_arc( w ) ;
		if( mk_landed( w ) ){
			w->routine_2 = 4 ;
			mk_touch_down( w ) ;
			w->atck_no = 0 ;
			pl_char_set( w, Char_Special, 52 ) ;
			return ;
		}
		break ;
	default:
		mk_quit( w ) ;
		return ;
	}
	mk_contact( w ) ;
}

/* Tesshin Ryu waits in the run for a kick. Without one it only stops.
   The computer and a called partner press it themselves. */
static void mk_tesshin( PLAYER_WORK *w )
{
	MAKI_LOCAL_W *m = MK_LW( w ) ;
	if( w->routine_2 >= 2 ){
		mk_hyper_tick( w ) ;
		if( w->routine_2 != 6 ) mk_series_target( w, w->routine_2 < 4 ? 72 : 48 ) ;
	} else if( w->team_type == 6 && w->routine_2 ) mk_series_target( w, 72 ) ;
	switch( w->routine_2 ){
	case 0:
		mk_start( w, 0, 0 ) ;
		m->lvl = maki_hyper_cost( w->pl_sp_type ) - 1 ;
		w->routine_2 = 1 ;
		pl_char_set( w, Char_Special, 40 + m->lvl ) ;
		return ;
	case 1:
		if( mk_flash( w, 1, 10, 53 ) ) w->routine_2 = 2 ;
		return ;
	case 2:
		pl_char_move( w ) ;
		if( w->cg_type ){
			w->routine_2 = 3 ;
			m->timer = 60 ;
			mk_ground_speed( w, 6, 0 ) ;
			pl_smoke_set( w ) ;
		}
		return ;
	case 3: {
		int own = w->cpu_flag || w->team_no || w->team_type == 4 ;
		if( --m->timer <= 0 ){
			w->routine_2 = 6 ;
			w->acc.x = mk_fwd( w, DOT_X( -0.25f ) ) ;
			pl_char_set( w, Char_Special, 65 ) ;
			return ;
		}
		pl_char_move( w ) ;
		mk_slide( w ) ;
		if( own ? mk_distance( w ) < 64 || m->timer < 18 : maki_presses_w( w ) & ( MK_KK | MK_MK ) ){
			w->routine_2 = 4 ;
			m->timer = 24 ;
			mk_ground_speed( w, 8, 0 ) ;
			HIT_RESET( w ) ;
			pl_char_set( w, Char_Special, 43 + m->lvl ) ;
		}
		return ;
	}
	case 4:
		if( !( w->cg_end_flag & CG_END ) || m->lvl < 2 ) pl_char_move( w ) ;
		if( !w->cg_type ){
			mk_slide( w ) ;
			if( !--m->timer ){
				w->routine_2 = 5 ;
				w->acc.x = mk_fwd( w, DOT_X( -0.25f ) ) ;
				pl_char_set( w, Char_Special, 46 + m->lvl ) ;
			}
		}
		break ;
	case 5:
		if( pl_char_move( w ) < 0 ){
			mk_end( w ) ;
			return ;
		}
		if( w->cg_prm ){
			w->cg_prm = 0 ;
			pl_smoke_set( w ) ;
		}
		if( w->cg_type && mk_fwd( w, w->spd.x ) > 0.0f ) mk_slide( w ) ;
		break ;
	default:
		if( pl_char_move( w ) < 0 ) mk_end( w ) ;
		else if( w->cg_type ) mk_slide( w ) ;
		return ;
	}
	mk_contact( w ) ;
}

/* Rakuyo: from the floor or the air, from wall to wall once per level, then
   up out of sight and down on the rival's head. */
static void mk_rakuyo( PLAYER_WORK *w )
{
	static const Uint8 last_voice[] = { 37, 37, 39 } ;
	MAKI_LOCAL_W *m = MK_LW( w ) ;
	PLAYER_WORK *e ;
	if( w->routine_2 >= 2 ) mk_hyper_tick( w ) ;
	if( w->routine_2 >= 3 && w->routine_2 <= 9 && !m->released && !mk_pair( w ) ){
		mk_end( w ) ;
		return ;
	}
	switch( w->routine_2 ){
	case 0: {
		int air = w->pl_stance == STANCE_AIR && w->pos.y > w->ground_y ;
		mk_start( w, 0, air ? MK_KEEP_AIR : 0 ) ;
		mk_stop( w ) ;
		m->air = air ;
		m->count = 1 ;
		m->lvl = maki_hyper_cost( w->pl_sp_type ) - 1 ;
		w->routine_2 = 1 ;
		if( !air ) pl_char_set( w, Char_Special, 3 ) ;
		else if( m->lvl ) pl_char_set( w, MK_NORMAL, MK_AIR_RAKUYO_2 + m->lvl - 1 ) ;
		else pl_char_set( w, Char_Special, 38 ) ;
		break ;
	}
	case 1:
		if( mk_flash( w, 0, m->air ? 30 : 32, m->air ? 64 : 48 ) ){
			w->routine_2 = 2 ;
			if( m->air ) w->acc.y = DOT_Y( -0.375f ) ;
		}
		break ;
	case 2: {
		int ended = pl_char_move( w ) < 0 ;
		if( m->air ){
			if( w->cg_type ) mk_arc( w ) ;
			if( mk_landed( w ) && w->cg_type ){
				mk_land( w ) ;
				break ;
			}
		} else if( ended ){
			mk_end( w ) ;
			break ;
		}
		if( !w->cg_prm ) break ;
		w->cg_prm = 0 ;
		if( m->air ) mk_advance( w, 4 + 4 * m->lvl ) ;
		if( !( e = pl_catch_ck( w ) ) ) break ;
		w->routine_2 = 3 ;
		w->sjump_flag = 0 ;
		mk_grab( w, e, 0 ) ;
		mk_camera( w, 1, m->air ? 5 : 7 ) ;
		pl_char_set( w, Char_Special, m->air ? 39 : 31 ) ;
		mk_anchor( w ) ;
		break ;
	}
	case 3:
		pl_char_move( w ) ;
		if( w->cg_prm ) mk_anchor( w ) ;
		if( w->cg_type ) break ;
		w->routine_2 = 4 ;
		if( m->stage ){
			/* The third crossing of level three */
			mk_jump( w, 12, 4, 0, -0.25f ) ;
			m->timer = 0 ;
			mk_voice( w, 35 ) ;
			mk_common( w, 84 ) ;
		} else mk_leap( w, 6, -0.375f ) ;
		break ;
	case 4:
		pl_char_move( w ) ;
		mk_fly( w ) ;
		if( mk_wall( w, w->disp_dir ) ){
			w->routine_2 = 5 ;
			mk_stop( w ) ;
			mk_blow( w, 80 + m->lvl, -32, 62 ) ;
			mk_quake( w ) ;
			pl_char_set( w, Char_Special, 32 ) ;
		}
		break ;
	case 5:
		pl_char_move( w ) ;
		if( w->cg_type ) break ;
		w->routine_2 = 6 ;
		mk_jump( w, -12, 4, 0, -0.25f ) ;
		m->timer = 0 ;
		mk_voice( w, m->lvl == 2 && m->stage ? 36 : 34 ) ;
		mk_common( w, 84 ) ;
		break ;
	case 6:
		pl_char_move( w ) ;
		mk_fly( w ) ;
		if( !mk_wall( w, !w->disp_dir ) ) break ;
		mk_stop( w ) ;
		mk_blow( w, 80 + m->lvl, 32, 62 ) ;
		mk_quake( w ) ;
		if( m->lvl == 2 && m->count ){
			m->count = 0 ;
			m->stage = 1 ;
			w->routine_2 = 3 ;
			pl_char_set( w, Char_Special, 37 ) ;
		} else {
			w->routine_2 = 7 ;
			pl_char_set( w, Char_Special, m->lvl ? 36 : 33 ) ;
		}
		break ;
	case 7:
		pl_char_move( w ) ;
		if( w->cg_type ) break ;
		w->routine_2 = 8 ;
		mk_jump( w, 6, 10, 0, 0 ) ;
		m->timer = 24 ;
		mk_common( w, 84 ) ;
		break ;
	case 8:
		pl_char_move( w ) ;
		mk_arc( w ) ;
		if( m->timer && !--m->timer ){
			mk_jump( w, 0, -1, 0, -0.5f ) ;
			mk_voice( w, last_voice[m->lvl] ) ;
			m->spark = m->lvl > 0 ;
		}
		if( m->spark && w->spd.y < 0.0f && w->pos.y < w->ground_y + DOT_Y( 96.0f ) ){
			m->spark = 0 ;
			maki_effect( w, MK_EF_IMPACT ) ;
		}
		if( mk_landed( w ) ){
			w->routine_2 = 9 ;
			mk_touch_down( w ) ;
			mk_quake( w ) ;
			pl_char_set( w, Char_Special, 34 ) ;
		}
		break ;
	case 9:
		pl_char_move( w ) ;
		if( w->cg_type ){
			w->cg_type = 0 ;
			mk_release( w, MK_ROW( ( m->air ? 48 : 74 ) + m->lvl ) ) ;
		}
		if( !w->cg_prm ){
			w->routine_2 = 10 ;
			if( !m->released ) mk_release( w, MK_ROW( ( m->air ? 48 : 74 ) + m->lvl ) ) ;
			mk_jump( w, -4, 4, 0, -0.375f ) ;
		}
		break ;
	case 10:
		if( !( w->cg_end_flag & CG_END ) ) pl_char_move( w ) ;
		mk_arc( w ) ;
		if( mk_landed( w ) ){
			w->routine_2 = 11 ;
			mk_touch_down( w ) ;
			pl_char_set( w, Char_Special, 35 ) ;
		}
		break ;
	default:
		mk_quit( w ) ;
	}
}

/* ---- taunt and snapback ---- */
static void mk_taunt( PLAYER_WORK *w )
{
	MAKI_LOCAL_W *m = MK_LW( w ) ;
	if( !w->routine_2 ){
		w->routine_2 = 1 ;
		mk_stop( w ) ;
		pl_dir_set( w ) ;
		w->pl_stance = STANCE_STAND ;
		w->pos.y = w->ground_y ;
		w->atck_no = 0 ;
		m->timer = 84 ;
		/* CvS2 grants gauge to the opponent, once per taunt. */
		if( w->target_w ) pl_gauge_add( w->target_w, 21 ) ;
		pl_char_set( w, Char_Extra, 6 ) ;
	} else if( w->routine_2 == 1 ){
		int ended = pl_char_move( w ) < 0 ;
		if( m->timer ) m->timer-- ;
		else if( ended ){
			w->routine_2 = 2 ;
			pl_char_set( w, Char_Special, 58 ) ;
		}
	} else mk_quit( w ) ;
}

static void mk_snap( PLAYER_WORK *w )
{
	MAKI_LOCAL_W *m = MK_LW( w ) ;
	if( !w->routine_2 ){
		mk_start( w, 0, 0 ) ;
		w->routine_2 = 1 ;
		pl_color_set( w, 0 ) ;
		w->atck_no = MK_AT_SNAP ;
		pl_char_set( w, MK_NORMAL, MK_SNAP_POSE ) ;
		return ;
	}
	if( ++m->timer == 3 ){
		VEC3 ofs = { 25.0f, 165.0f, 0 } ;
		pl_snap_flash( w, &ofs ) ;
	}
	mk_quit( w ) ;
}

static void mk_special( PLAYER_WORK *w )
{
	switch( w->pl_sp_type ){
	case MK_GENKO: mk_genko( w ) ; break ;
	case MK_HAYAGAKE: mk_hayagake( w ) ; break ;
	case MK_SAKA: mk_saka( w ) ; break ;
	case MK_TENGU: mk_tengu( w ) ; break ;
	case MK_HASSOU: case MK_HASSOU_P: mk_hassou( w ) ; break ;
	case MK_REPPU: case MK_COUNTER: mk_reppu( w ) ; break ;
	case MK_AJISAI: case MK_AJISAI2: case MK_AJISAI3: mk_ajisai( w ) ; break ;
	case MK_TESSHIN: case MK_TESSHIN2: case MK_TESSHIN3: mk_tesshin( w ) ; break ;
	case MK_RAKUYO: case MK_RAKUYO2: case MK_RAKUYO3: mk_rakuyo( w ) ; break ;
	case MK_CHAIN_GRAB: case MK_CHAIN_WHIFF: mk_chain_grab( w ) ; break ;
	case MK_TAUNT: mk_taunt( w ) ; break ;
	case MK_SNAP: mk_snap( w ) ; break ;
	default: mk_end( w ) ; break ;
	}
	/* Born here, a light joins the picture it belongs to. */
	if( w->cg_flag1 ) maki_light_step( w ) ;
}

/* ---- throws ---- */
static PLAYER_WORK *mk_throw_check( PLAYER_WORK *w )
{
	PLAYER_WORK *e ;
	int no ;
	if( w->act_st == N_NML_ATCK ) return 0 ;
	no = maki_throw( w->pl_stance == STANCE_AIR, w->pl_stance == STANCE_CROUCH, w->atck_level, w->atck_pk, maki_lever( w->atck_lever ) ) ;
	if( no < 0 ) return 0 ;
	e = pl_catch_ck( w ) ;
	if( e ) w->catch_no = no ;
	return e ;
}

static void mk_throw_start( PLAYER_WORK *w, PLAYER_WORK *e )
{
	VEC3 ofs = { DOT_X( -40.0f ), DOT_Y( 60.0f ), 0.0f } ;
	MAKI_LOCAL_W *m = MK_LW( w ) ;
	e->combo_reset_flag = 0xff ;
	w->disp_dir = w->pl_dir = fighter_throw_begin( w, &m->steer, e->pos.x > w->pos.x ) ;
	m->timer = 180 ;
	m->stage = m->released = m->count = 0 ;
	m->carry = 0.0f ;
	mk_camera( w, 5, 5 ) ;
	nage_hit_set( w, &ofs ) ;
	w->hit_stop = 8 ;
	catch_gauge_add( w ) ;
	mk_stop( w ) ;
	w->atck_no = 0 ;
	HIT_RESET( w ) ;
	pl_char_set( w, Char_Catch, w->catch_no & CATCH_NO_MASK ) ;
}

/* Shoulder toss: she lets go and the two kicks of the same animation catch
   the reeling rival. The second one carries the throw's damage. */
static void mk_toss( PLAYER_WORK *w )
{
	MAKI_LOCAL_W *m = MK_LW( w ) ;
	PLAYER_WORK *e = w->catch_w ;
	if( !m->stage ){
		if( !w->cg_type ) return ;
		m->stage = 1 ;
		e->catch_type = 12 ;
		e->routine_2 = 1 ;
		e->timer0 = e->recover_timer = 60 ;
		e->pos.y = e->ground_y ;
		e->pl_stance = STANCE_STAND ;
		e->pl_dir = e->disp_dir = !w->disp_dir ;
		e->rot[2] = e->rot_ofs_y = 0 ;
		e->spd.x = e->spd.y = e->acc.x = e->acc.y = 0.0f ;
		e->catch_no |= CATCH_ESC_NG ;
		w->catch_flag = 0 ;
		pl_char_set( e, Char_Damage, 2 ) ;
		return ;
	}
	if( !e || e->routine_1 != PL_CAUGHT || e->catch_w != w || e->catch_type != 12 ){
		m->released = 1 ;
		return ;
	}
	/* The ticks of O2 from the toss to its two marked pictures */
	if( ++m->count == 9 ){
		VEC3 ofs = { DOT_X( -44.0f ), DOT_Y( 54.0f ), 0.0f } ;
		hit_mark_set( w, &ofs, w->hit_data_tbl[MK_ROW( 43 )].hit_mark ) ;
		hit_se_req( e, 2 ) ;
		pl_char_set( e, Char_Damage, 2 ) ;
	} else if( m->count == 27 ){
		VEC3 ofs = { DOT_X( -64.0f ), DOT_Y( 84.0f ), 0.0f } ;
		hit_mark_set( w, &ofs, w->hit_data_tbl[MK_ROW( 44 )].hit_mark ) ;
		e->catch_type = e->routine_2 = 0 ;
		mk_release( w, MK_AT_THROW_P ) ;
	}
}

/* Knees: six ticks of work for the one held, who can shake them off after
   the first. Her own buttons make each one come sooner. */
static void mk_knees( PLAYER_WORK *w )
{
	static const int mash = KEY_LEVER | KEY_ATCK ;
	MAKI_LOCAL_W *m = MK_LW( w ) ;
	PLAYER_WORK *e = w->catch_w ;
	if( m->stage == 2 ){
		if( w->cg_type ){
			w->cg_type = 0 ;
			mk_blow( w, 70, -72, 80 ) ;
			mk_common( w, 6 ) ;
			mk_release( w, MK_AT_THROW_K ) ;
		}
		return ;
	}
	if( m->stage == 1 ){
		if( !w->cg_prm ){
			m->stage = 2 ;
			pl_char_set( w, Char_Special, 54 ) ;
		}
		return ;
	}
	if( w->cg_type ){
		w->cg_type = 0 ;
		mk_blow( w, m->count ? 70 : 69, -56, 68 ) ;
		mk_common( w, 6 ) ;
		if( m->count < 255 ) m->count++ ;
	}
	if( ( w->pl_now_lvbt & mash ) && w->cg_ctr > 2 ) w->cg_ctr-- ;
	m->timer -= e->pl_now_lvbt & mash ? 9 : 1 ;
	if( m->count && ( m->timer <= 0 || e->vital_new <= 1 ) ) m->stage = 1 ;
}

static void mk_throw( PLAYER_WORK *w )
{
	MAKI_LOCAL_W *m = MK_LW( w ) ;
	PLAYER_WORK *e = w->catch_w ;
	int no = w->catch_no & CATCH_NO_MASK, ended ;
	/* The toss lets go before it strikes, so only the others need the grip. */
	if( !m->released && !( no == MK_THROW_P && m->stage ) &&
			( !e || e->catch_w != w || e->routine_1 != PL_CAUGHT || e->catch_type ) ){
		m->released = 1 ;
		w->catch_flag = 0 ;
		pl_dir_set( w ) ;
		mk_camera( w, 0, 0 ) ;
		if( w->pl_stance == STANCE_AIR ) pl_jump_ret( w ) ;
		else pl_stop_stand_ret( w ) ;
		return ;
	}
	/* An accepted throw tech runs escape_delay before escape_first.
	   O22 and the first knee can deal damage inside that delay. */
	if( !m->released && e && e->catch_w == w && e->routine_1 == PL_CAUGHT &&
			e->routine_3 >= 4 && e->vital_new && vs_sys_work.vs_st == VS_FIGHT ){
		w->catch_flag = 1 ;
		return ;
	}
	ended = pl_char_move( w ) < 0 ;
	if( !m->released ){
		if( no != MK_THROW_P || !m->stage ) w->catch_flag = 1 ;
		if( no == MK_THROW_P ) mk_toss( w ) ;
		else if( no == MK_THROW_K ) mk_knees( w ) ;
		else if( !w->cg_prm || ended ){
			mk_release( w, MK_AT_AIR ) ;
			mk_jump( w, -2, 3, 0, -0.5f ) ;
			pl_jump_ret( w ) ;
			return ;
		}
	}
	if( ended && ( no == MK_THROW_P || m->released ) ){
		if( m->camera ) mk_camera( w, 0, 0 ) ;
		pl_dir_set( w ) ;
		pl_stop_stand_ret( w ) ;
	}
}

static void mk_hold( PLAYER_WORK *e )
{
	PLAYER_WORK *w = e->catch_w ;
	if( w ) mk_place( w, e ) ;
}

/* ---- commands ---- */
static int mk_running( PLAYER_WORK *w )
{
	if( w->routine_1 != PL_NORM || w->act_st != N_SPECIAL || w->routine_2 != 1 ) return MK_RUN_NONE ;
	return w->pl_sp_type == MK_HAYAGAKE ? MK_RUN_FORWARD : w->pl_sp_type == MK_SAKA ? MK_RUN_BACK : MK_RUN_NONE ;
}

static void mk_commands( PLAYER_WORK *w )
{
	MAKI_LOCAL_W *m = MK_LW( w ) ;
	int run = mk_running( w ) ;
	MakiCommand cmd ;
	maki_sample( w, &m->input ) ;
	if( maki_step_locked( w ) ) return ;
	if( pl_v_combi_ck( w ) || pl_assist_ck( w ) || pl_change_ck( w ) || pl_vcounter_ck( w ) ) return ;
	cmd = maki_read( w, &m->input, 0, run ) ;
	if( cmd.move >= 0 ){
		mk_request( w, cmd.move, cmd.level, run != MK_RUN_NONE ) ;
		return ;
	}
	if( run ){
		if( !w->cpu_flag && !w->team_no ){
			int kick = maki_follow_step( &m->input, maki_presses_w( w ) ) ;
			if( kick >= 0 ) m->kick = kick + 1 ;
		}
		return ;
	}
	if( pl_snapback_ck( w ) && *w->gauge_level ){
		mk_request( w, MK_SNAP, 2, 0 ) ;
		return ;
	}
	if( pl_chouhatsu_ck( w, MK_TAUNT ) ){
		mk_request( w, MK_TAUNT, 0, 0 ) ;
		return ;
	}
	pl_dash_ck( w ) ;
	pl_sjump_ck( w ) ;
}

static void mk_delay_init( PLAYER_WORK *w )
{
	memset( &MK_LW( w )->input, 0, sizeof( MK_LW( w )->input ) ) ;
}

static int mk_delay( PLAYER_WORK *w )
{
	MAKI_LOCAL_W *m = MK_LW( w ) ;
	MakiCommand cmd ;
	maki_sample( w, &m->input ) ;
	cmd = maki_read( w, &m->input, 1, 0 ) ;
	if( cmd.move < 0 ) return 0 ;
	w->delay_sp_type = cmd.move ;
	m->lvl = cmd.level ;
	memset( &m->input, 0, sizeof( m->input ) ) ;
	return 1 ;
}

/* ---- team ---- */
static void mk_assist( PLAYER_WORK *w )
{
	int move = w->pl_personal == 0 ? MK_GENKO : w->pl_personal == 1 ? MK_REPPU : MK_HAYAGAKE ;
	mk_request( w, w->team_type == 3 ? MK_COUNTER : move, 1, 0 ) ;
}

/* Each member of a team hyper supplies one bar. */
static void mk_unison( PLAYER_WORK *w )
{
	mk_request( w, w->pl_personal == 1 ? MK_TESSHIN : MK_AJISAI, 0, 0 ) ;
}

static void mk_step( PLAYER_WORK *w )
{
	MAKI_LOCAL_W *m = MK_LW( w ) ;
	int back = w->act_st == N_BACK_DASH ;
	switch( w->routine_2 ){
	case 0:
		w->routine_2 = MK_STEP_START ;
		m->timer = back ? 3 : 2 ;
		mk_stop( w ) ;
		pl_smoke_set( w ) ;
		break ;
	case MK_STEP_START:
		pl_char_move( w ) ;
		if( --m->timer > 0 ) break ;
		w->routine_2 = MK_STEP_AIR ;
		mk_jump( w, back ? -6.5f : 6.5f, 4.5f, back ? 0.0625f : -0.0625f, -0.5f ) ;
		pl_se_req( w, 50 ) ;
		break ;
	case MK_STEP_AIR:
		if( w->cg_ctr > 0 ) pl_char_move( w ) ;
		mk_arc( w ) ;
		if( !mk_landed( w ) ) break ;
		mk_touch_down( w ) ;
		pl_char_set( w, Char_Dash, back ? 3 : 2 ) ;
		w->routine_2 = back ? MK_STEP_BACK_LAND : MK_STEP_RECOVERY ;
		m->timer = 3 ;
		break ;
	default:
		if( w->routine_2 == MK_STEP_BACK_LAND && --m->timer <= 0 ) w->routine_2 = MK_STEP_RECOVERY ;
		if( pl_char_move( w ) < 0 ) pl_stop_stand_ret( w ) ;
	}
}

/* The jump-in: A23's high kick with her kiai, then A22's flying kick with
   a shout, in turns. Her own count decides, the same on every machine. */
static void mk_tag( PLAYER_WORK *w )
{
	MAKI_LOCAL_W *m = MK_LW( w ) ;
	if( !w->routine_2 ){
		int other = m->tag_in++ & 1 ;
		w->routine_2 = 1 ;
		pl_color_set( w, 0 ) ;
		w->pl_stance = STANCE_AIR ;
		mk_ground_speed( w, 18, 0 ) ;
		w->spd.y = DOT_Y( 2.0f ) ;
		w->acc.y = -DOT_Y( 0.375f ) ;
		w->atck_no = MK_AT_TAG ;
		HIT_RESET( w ) ;
		if( other ) pl_char_set( w, MK_NORMAL, MK_TAG_KICK ) ;
		else pl_char_set( w, Char_Extra, 8 ) ;
		mk_voice( w, other ? 12 : 15 ) ;
	} else if( w->routine_2 == 1 ){
		pl_char_move( w ) ;
		mk_arc( w ) ;
		if( pl_land_ck( w ) ){
			w->routine_2 = 2 ;
			mk_touch_down( w ) ;
			pl_char_set( w, Char_Extra, 9 ) ;
		}
	} else if( pl_char_move( w ) < 0 ){
		pl_color_set( w, 0 ) ;
		pl_stop_stand_ret( w ) ;
	}
}

/* The tag out runs in MvC2's shared code, which starts Char_Change 0 one
   tick before this sees it. Every other gesture is N45 instead of N44, and
   the line takes turns between rows 9 and 10. The leap off the screen,
   after a tag or an assist, gets the super jump's whoosh and her hop's cry. */
static void mk_leave( PLAYER_WORK *w )
{
	MAKI_LOCAL_W *m = MK_LW( w ) ;
	if( w->routine_1 != PL_NORM || w->act_st != N_CHANGE ){
		m->leave = 0 ;
		return ;
	}
	if( !m->leave && !w->change_type && w->routine_2 == 1 ){
		int other = m->tag_out++ & 1 ;
		m->leave = 1 ;
		if( other ) pl_char_set( w, MK_NORMAL, MK_TAG_OUT ) ;
		mk_voice( w, other ? 10 : 9 ) ;
	} else if( m->leave < 2 && ( w->change_type == 2 || w->change_type == 6 ) && w->routine_2 == 3 ){
		m->leave = 2 ;
		mk_common( w, 0x3c ) ;
		mk_voice( w, 27 ) ;
	}
}

/* ---- every tick, and the slot's cleaning ---- */
static void mk_tick( PLAYER_WORK *w )
{
	MAKI_LOCAL_W *m = MK_LW( w ) ;
	int right ;
	mk_leave( w ) ;
	if( fighter_throw_turn( w, &m->steer, &right ) ) w->pl_dir = w->disp_dir = right ;
	if( w->cg_flag1 ) maki_light_step( w ) ;
	if( w->routine_1 != PL_NORM || w->act_st != N_SPECIAL || w->pl_sp_type != MK_TENGU ) w->atck_pow = 0 ;
	/* Struck out of a hold, or beaten: give the camera back. */
	if( m->camera && w->routine_1 != PL_CATCH &&
			( w->routine_1 != PL_NORM || ( w->act_st != N_SPECIAL && w->act_st != N_SUPER ) ) ) mk_camera( w, 0, 0 ) ;
	if( m->carry ){
		if( w->routine_1 != PL_NORM || w->pl_stance != STANCE_AIR || w->sjump_flag ||
				( w->act_st != N_JUMP_AIR && w->act_st != N_NML_ATCK ) ) m->carry = 0.0f ;
		else if( !w->hit_stop ) w->pos.x += m->carry ;
	}
	if( w->routine_1 != PL_NORM || w->act_st != N_NML_ATCK ){
		m->normal = MK_NO_NORMAL ;
		return ;
	}
	if( w->atck_type == 2 ) pl_jump_hit_ck( w ) ;
	if( m->normal == MK_CHAIN_HP )
		w->chain_tbl = ( Sint8 * )maki_chain( MK_CHAIN_HP, 2, 0, 0, maki_lever( w->pl_sw_new & KEY_LEVER ) ) ;
}

static void mk_reset( PLAYER_WORK *w )
{
	MAKI_LOCAL_W *m = MK_LW( w ) ;
	if( !w->be_flag || w->team_no ) mk_delay_init( w ) ;
	m->input.follow = m->input.follow_wait = 0 ;
	m->normal = MK_NO_NORMAL ;
	m->turn = m->kick = 0 ;
	m->carry = 0.0f ;
}

typedef void ( *MK_ACTION )( PLAYER_WORK * ) ;
static MK_ACTION const maki_actions[28] = {
	mk_tick, mk_commands, mk_normal_set, mk_normal, mk_step, mk_step,
	maki_appear, maki_win, mk_special, ( MK_ACTION )mk_throw_check,
	( MK_ACTION )mk_throw_start, mk_throw, mk_hold, ( MK_ACTION )mk_delay,
	mk_tag, 0, mk_unison, mk_unison, mk_assist, mk_assist,
	[TBL_TLOCAL_INIT] = mk_reset, [TBL_DELAY_INIT] = mk_delay_init
} ;

void maki_tbl_set( PLAYER_WORK *w )
{
	int i ;
	for( i = 0 ; i < 28 ; ++i ) w->pl_tbl[i] = maki_actions[i] ;
	memset( MK_LW( w ), 0, sizeof( MAKI_LOCAL_W ) ) ;
	MK_LW( w )->normal = MK_NO_NORMAL ;
}
#endif
