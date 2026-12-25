/* PL2C's two Yang routines and the stationary projectile clash on
   Kobokushi. Neither palette nor object state is shared across teams. */
#if defined(HOST_PORT) && defined(TARGET_DC)
#include "player.h"
#include "pl_char.h"
#include "hit_work.h"
#include "yun_def.h"

static void yn_actor_move( PLAYER_WORK *a ) ;

int yun_actor_active( PLAYER_WORK *w )
{
	PLAYER_WORK *a = YN_LW( w )->yang, *live ;
	/* The host can purge a chain directly on a tag or round transition.
	   Do not follow an old pointer into a recycled work. */
	if( !a ) return 0 ;
	for( live = Work_chain_top[CHAIN_SHL] ; live ; live = live->work_next ){
		if( a == live && a->jmp_addr == yn_actor_move && a->master_w == w && a->pl_type == PL_YUN ) return 1 ;
	}
	YN_LW( w )->yang = 0 ;
	return 0 ;
}

int yun_actor( PLAYER_WORK *w, int kind )
{
	PLAYER_WORK *a ;
	if( yun_actor_active( w ) ) return 0 ;
	a = work_get( 0, CHAIN_SHL, LIST_TOP ) ;
	if( !a ) return 0 ;
	a->master_w = w ;
	a->pl_type = PL_YUN ;
	a->jmp_addr = yn_actor_move ;
	a->type = kind ;
	a->ef_no = 0 ;
	a->atck_level = YN_LW( w )->lvl ;
	a->routine_0 = a->routine_1 = a->routine_2 = a->routine_3 = 0 ;
	YN_LW( w )->yang = a ;
	return 1 ;
}

static void yn_actor_end( PLAYER_WORK *a )
{
	PLAYER_WORK *w = a->master_w ;
	if( w && w->pl_type == PL_YUN && YN_LW( w )->yang == a ) YN_LW( w )->yang = 0 ;
	a->routine_0 = 2 ;
	a->atck_flag = a->dm_flag = a->disp_flag = 0 ;
	Push_work( a ) ;
}

static void yn_actor_set( PLAYER_WORK *a, int no )
{
	pl_char_set( a, Char_Effect, no ) ;
}

static void yn_actor_row( PLAYER_WORK *a )
{
	if( a->atck_no != a->cg_flag2 ){
		a->atck_no = a->cg_flag2 ;
		if( a->atck_no ){ HIT_RESET( a ) ; }
	}
	a->atck_flag = a->atck_no ? HIT_ON | HIT_SHOT : 0 ;
}

static void yn_actor_init( PLAYER_WORK *a, PLAYER_WORK *w )
{
	int twin = a->type == YN_TWIN_ACTOR ;
	CHAR_PART_COPY( a, w ) ;
	a->pl_no = w->pl_no ;
	a->work_no = w->work_no ;
	a->scale = w->scale ;
	a->col_cnt = w->col_cnt ;
	a->prio = 11 ;
	a->disp_dir = w->disp_dir ;
	a->disp_flag = 1 ;
	a->size_top = a->size_bottom = 48 ;
	a->size_front = a->size_back = 42 ;
	a->pos = w->pos ;
	a->atck_no = a->hit_flag = a->hit_box_no = a->hit_stop = a->atck_flag = a->dm_flag = 0 ;
	a->timer0 = a->timer1 = 0 ;
	a->routine_0 = 1 ;
	if( a->type == YN_PALM_SHIELD ){
		yn_actor_set( a, 11 ) ;
		a->disp_flag = 0 ;
		return ;
	}
	a->pos.y = w->ground_y + DOT_Y( 208.0f + w->scale.y ) ;
	a->pos.x += yn_fwd( w, DOT_X( twin ? 256 : -( 160 - 32 * a->atck_level ) ) * w->scale.x ) ;
	if( !twin && w->target_w ){
		/* Reach a little further. Start ahead only by what a distant opponent
		   needs, so that the kick still meets a short one standing close. */
		Float far = yn_fwd( w, w->target_w->pos.x - w->pos.x ) - DOT_X( 90 + 32 * a->atck_level ) ;
		if( far > DOT_X( 24.0f ) ) far = DOT_X( 24.0f ) ;
		if( far > 0.0f ) a->pos.x += yn_fwd( w, far ) ;
	}
	a->spd.x = yn_fwd( w, DOT_X( twin ? -4 : 8 ) ) ;
	a->spd.y = DOT_Y( twin ? -8 : -9 ) ;
	yn_actor_set( a, twin ? 5 : 0 ) ;
	if( !twin ) yn_actor_row( a ) ;
}

static void yn_retreat( PLAYER_WORK *a, PLAYER_WORK *w )
{
	a->routine_1 = 4 ;
	a->atck_flag = a->atck_no = 0 ;
	a->spd.x = yn_fwd( w, DOT_X( -6 ) ) ;
	a->spd.y = DOT_Y( 8 ) ;
	a->acc.y = DOT_Y( -0.375f ) ;
	yn_actor_set( a, 3 ) ;
}

/* The first dive must hit cleanly for Yang to stay. The second check
   belongs to the punch before the repeated kicks. */
static void yn_maha_actor( PLAYER_WORK *a, PLAYER_WORK *w )
{
	int clean = ( a->hit_flag & ( HR_HIT | HR_GUARD | HR_KIND_MASK ) ) == HR_HIT ;
	if( a->routine_1 < 2 && !a->routine_3 && ( w->routine_1 != PL_NORM || w->act_st != N_SUPER ||
			( w->pl_sp_type != YN_MAHA && w->pl_sp_type != YN_MAHA2 && w->pl_sp_type != YN_MAHA3 ) ) )
		yn_retreat( a, w ) ;
	/* The last blow has connected. Yun need not stay for the pose after it. */
	if( a->routine_1 == 1 && clean && ( a->atck_no == YN_AT_YANG + 5 || a->atck_no == YN_AT_YANG + 15 ||
			a->atck_no == YN_AT_YANG + 18 ) ) a->routine_3 = 1 ;
	if( a->hit_stop > 0 ){
		a->hit_stop -- ;
		return ;
	}
	switch( a->routine_1 ){
	case 0:
		pl_char_move( a ) ;
		if( !a->hit_flag ) a->pos.x += a->spd.x ;
		a->pos.y += a->spd.y ;
		if( a->pos.y <= w->ground_y ){
			a->pos.y = w->ground_y ;
			a->routine_1 = clean ? 1 : 2 ;
			a->hit_flag = 0 ;
			yn_actor_set( a, clean ? 8 + a->atck_level : 2 ) ;
		}
		break ;
	case 1:
		if( a->hit_flag && a->cg_prm && !( a->hit_flag & HR_ONCE ) ){
			if( !( a->timer1 ++ & 1 ) ) yn_voice( a, 41 ) ;
			a->hit_flag |= HR_ONCE ;
		}
		pl_char_move( a ) ;
		/* Hold his ground in front of an opponent against the wall. */
		if( a->cg_prm && ( !w->target_w || !w->target_w->wall_flag ||
				yn_fwd( w, w->target_w->pos.x - a->pos.x ) > DOT_X( 32.0f ) ) ) a->pos.x += a->spd.x * 0.5f ;
		if( a->cg_type == 2 ){
			a->cg_type = 0 ;
			if( !clean ){
				a->routine_1 = 2 ;
				yn_actor_set( a, 2 ) ;
			}
		} else if( a->cg_type ){
			a->routine_1 = 3 ;
			a->spd.y = -a->spd.y ;
			a->timer0 = 30 ;
			yn_voice( a, 22 ) ;
		}
		break ;
	case 2:
		pl_char_move( a ) ;
		if( a->cg_type ){
			a->routine_1 = 3 ;
			a->spd.x = -a->spd.x ;
			a->spd.y = -a->spd.y ;
			a->timer0 = 30 ;
		}
		break ;
	case 3:
		pl_char_move( a ) ;
		a->pos.x += a->spd.x ;
		a->pos.y += a->spd.y ;
		if( --a->timer0 <= 0 ) yn_actor_end( a ) ;
		return ;
	case 4:
		pl_char_move( a ) ;
		a->pos.x += a->spd.x ;
		a->pos.y += a->spd.y ;
		a->spd.y += a->acc.y ;
		if( a->pos.y <= w->ground_y ){
			a->pos.y = w->ground_y ;
			a->routine_1 = 5 ;
			yn_actor_set( a, 4 ) ;
		}
		return ;
	default:
		if( pl_char_move( a ) < 0 ) yn_actor_end( a ) ;
		return ;
	}
	yn_actor_row( a ) ;
}

static void yn_twin_actor( PLAYER_WORK *a, PLAYER_WORK *w )
{
	PLAYER_WORK *e = w->target_w ;
	int no = w->cg_prm ;
	if( a->routine_1 < 2 ){
		if( w->routine_1 != PL_NORM || w->act_st != N_SUPER || w->pl_sp_type != YN_SOURYUJIN ||
				w->routine_2 < 4 || !e ){
			yn_actor_end( a ) ;
			return ;
		}
	}
	if( !a->routine_1 ){
		Float steps = ( w->ground_y - a->pos.y ) / a->spd.y ;
		pl_char_move( a ) ;
		/* Come down on the far side of the opponent. */
		a->pos.x += ( 2.0f * e->pos.x - w->pos.x - a->pos.x ) / ( steps > 1.0f ? steps : 1.0f ) ;
		a->pos.y += a->spd.y ;
		if( a->pos.y > w->ground_y ) return ;
		YN_LW( w )->landed = 1 ;
		a->routine_1 = 1 ;
	}
	if( a->routine_1 == 1 ){
		if( no < YN_YANG_FIRST || no >= YN_SHOT_COUNT ){
			a->routine_1 = 2 ;
			a->atck_flag = 0 ;
			a->timer0 = 30 ;
			a->spd.y = DOT_Y( 8 ) ;
			yn_actor_set( a, 80 ) ;
			yn_voice( a, 21 ) ;
			return ;
		}
		a->pos.x = 2.0f * e->pos.x - w->pos.x ;
		a->pos.y = w->pos.y ;
		if( a->timer1 != no ){
			a->timer1 = no ;
			yn_actor_set( a, no ) ;
			yn_actor_row( a ) ;
		}
		return ;
	}
	pl_char_move( a ) ;
	if( !a->cg_type ){
		a->pos.x += a->spd.x ;
		a->pos.y += a->spd.y ;
	}
	if( --a->timer0 <= 0 ) yn_actor_end( a ) ;
}

static void yn_actor_move( PLAYER_WORK *a )
{
	PLAYER_WORK *w = a->master_w ;
	if( !w || !w->be_flag || w->pl_type != PL_YUN || YN_LW( w )->yang != a ){
		yn_actor_end( a ) ;
		return ;
	}
	if( !a->routine_0 ){
		yn_actor_init( a, w ) ;
		return ;
	}
	if( a->type == YN_PALM_SHIELD ){
		if( w->act_st != N_SPECIAL || w->routine_1 != PL_NORM || w->pl_sp_type != YN_PALM ||
				!w->cg_type || a->hit_box_no ) yn_actor_end( a ) ;
		else {
			a->pos = w->pos ;
			a->dm_flag = w->cg_type == 1 ? HIT_ON | HIT_SHOT : 0 ;
		}
	} else if( a->type == YN_MAHA_ACTOR ) yn_maha_actor( a, w ) ;
	else yn_twin_actor( a, w ) ;
	if( a->routine_0 == 1 && ( a->atck_flag || a->dm_flag ) ) hit_work_set( a ) ;
}
#endif
