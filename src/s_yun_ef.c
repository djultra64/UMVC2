/* Yun's entrances, victories and frame-timed pictures from PL2C.
   Scene pictures never enter the hit list. */
#if defined(HOST_PORT) && defined(TARGET_DC)
#include "player.h"
#include "pl_char.h"
#include "yun_def.h"

static void yn_speech( PLAYER_WORK *w, int no )
{
	host_fighter_frame_se_req( w, 0xf000 | no ) ;
}

static void yn_effect_end( PLAYER_WORK *a )
{
	a->disp_flag = a->unk_114[0] = 0 ;
	Push_work( a ) ;
}

static void yn_effect_move( PLAYER_WORK *a )
{
	static const Sint8 dx[] = { 0, -48, -76, -64, -42, -16, -64, -48, -44, -58, -36, -32, -68, -64, -86, -50, -24, -36 } ;
	static const Sint8 dy[] = { 0, 0, 0, -2, -1, 0, 0, -3, -2, -2, -1, -1, -3, -2, -1, -1, -1, -1 } ;
	static const Uint8 dust[] = { 8, 8, 8, 9, 9, 9, 9, 10, 8, 8, 8, 8, 10, 9, 9, 8, 8, 8 } ;
	static const Sint8 twin[][2] = { { 0, 0 }, { -44, -2 }, { -54, -1 }, { -36, -1 }, { -32, 1 }, { -43, -3 } } ;
	PLAYER_WORK *w = a->master_w ;
	int kind = a->type ;
	if( !w || w->pl_type != PL_YUN || !w->be_flag || a->routine_0 > 1 ||
			( ( kind == 0 || kind == 3 ) && w->routine_0 != PL_APPEAR && vs_sys_work.vs_st != VS_READY ) ||
			( kind == 1 && w->act_st != N_WIN ) ){
		yn_effect_end( a ) ;
		return ;
	}
	if( vs_sys_work.game_stop ) return ;
	if( !a->routine_0 ){
		int mark = a->timer0 ;
		CHAR_PART_COPY( a, w ) ;
		a->routine_0 = 1 ;
		a->pl_no = w->pl_no ;
		a->work_no = w->work_no ;
		a->scale = w->pl_scale ;
		a->col_cnt = w->col_cnt ;
		a->disp_dir = w->disp_dir ;
		a->pos = w->pos ;
		a->prio = w->prio + ( kind == 0 ? -1 : 1 ) ;
		a->alpha = 1.0f ;
		a->disp_flag = 1 ;
		a->unk_114[0] = kind == 2 || kind >= 4 ;
		a->timer0 = 0 ;
		if( kind == 0 ){
			pl_char_set( a, 22, 5 ) ;
			yn_speech( w, 4 ) ;
		} else if( kind == 1 ){
			a->pos.x -= yn_fwd( w, DOT_X( 104.0f ) * w->scale.x ) ;
			a->pos.y += DOT_Y( 208.0f + w->scale.y ) ;
			a->spd.x = yn_fwd( w, DOT_X( 4.0f ) ) ;
			a->spd.y = DOT_Y( -8.0f ) ;
			pl_char_set( a, 22, 6 ) ;
		} else if( kind == 2 ){
			pl_char_set( a, 22, 0 ) ;
			a->disp_flag = 0 ;
		} else if( kind == 3 ){
			a->pos.x += yn_fwd( w, DOT_X( -40.0f ) ) ;
			a->pos.y -= DOT_Y( 39.0f ) ;
			a->spd = w->spd ;
			a->acc = w->acc ;
			pl_char_set( a, 22, 4 ) ;
		} else if( kind == 4 && ( unsigned )mark < 18 ){
			a->pos.x -= yn_fwd( w, DOT_X( dx[mark] ) ) ;
			a->pos.y += DOT_Y( dy[mark] ) ;
			pl_char_set( a, 22, dust[mark] ) ;
		} else {
			a->disp_flag = 0 ;
			pl_char_set( a, 22, 8 ) ;
		}
		return ;
	}
	if( kind == 1 ){
		if( !a->routine_1 ){
			a->pos.x += a->spd.x ;
			a->pos.y += a->spd.y ;
			if( a->pos.y <= w->ground_y ){
				a->pos.y = w->ground_y ;
				a->routine_1 = 1 ;
				pl_char_set( a, 22, 7 ) ;
			} else pl_char_move( a ) ;
		} else if( !( a->cg_end_flag & CG_END ) ) pl_char_move( a ) ;
	} else if( kind == 3 ){
		a->pos.x += a->spd.x ;
		if( !a->routine_1 ){
			a->spd.x += a->acc.x ;
			a->pos.y += a->spd.y ;
			a->spd.y += a->acc.y ;
			if( a->pos.y <= w->ground_y ){
				a->pos.y = w->ground_y ;
				a->routine_1 = 1 ;
				a->cg_ctr = 1 ;
			}
		}
		pl_char_move( a ) ;
		if( ++a->timer0 > 96 ) yn_effect_end( a ) ;
	} else if( kind == 2 && !a->disp_flag ){
		if( w->hit_flag && ( w->pl_sp_type == YN_PALM || w->act_st == N_NML_ATCK ) ) a->disp_flag = 1 ;
		else if( w->cg_prm != 17 || w->routine_1 != PL_NORM ) yn_effect_end( a ) ;
	} else if( kind == 5 ){
		PLAYER_WORK *sh ;
		int mark ;
		if( !yun_actor_active( w ) || ( sh = YN_LW( w )->yang )->type != YN_TWIN_ACTOR ){
			yn_effect_end( a ) ;
			return ;
		}
		mark = sh->cg_flag1 ;
		if( a->disp_flag ){
			if( pl_char_move( a ) < 0 ) a->disp_flag = 0 ;
		} else if( mark > 0 && mark < 6 ){
			a->disp_flag = 1 ;
			a->pos = sh->pos ;
			a->pos.x += yn_fwd( w, DOT_X( twin[mark][0] ) ) ;
			a->pos.y += DOT_Y( twin[mark][1] ) ;
			pl_char_set( a, 22, 8 ) ;
		}
	} else if( pl_char_move( a ) < 0 ) yn_effect_end( a ) ;
}

void yun_effect( PLAYER_WORK *w, int kind )
{
	PLAYER_WORK *a = work_get( 0, kind == 0 || kind == 1 || kind == 3 ? CHAIN_PLS_ST : CHAIN_PLS, LIST_TOP ) ;
	if( !a ) return ;
	a->master_w = w ;
	a->jmp_addr = yn_effect_move ;
	a->pl_type = PL_YUN ;
	a->type = kind ;
	a->timer0 = w->cg_flag1 ;
	a->ef_no = 0 ;
	a->atck_flag = a->dm_flag = a->atck_no = 0 ;
	a->routine_0 = a->routine_1 = a->routine_2 = a->routine_3 = 0 ;
}

enum { YN_INTRO, YN_SKATE, YN_TWINS, YN_CHUN } ;

static void yn_intro_end( PLAYER_WORK *w )
{
	w->pos.x = YN_LW( w )->start_x ;
	w->pos.y = w->ground_y ;
	w->spd.x = w->spd.y = w->acc.x = w->acc.y = 0.0f ;
	w->disp_dir = w->pl_dir ;
	w->routine_1 = 1 ;
}

void yun_appear( PLAYER_WORK *w )
{
	static const Uint8 first[] = { 0, 2, 3, 5 }, last[] = { 1, 2, 4, 6 } ;
	static const Uint8 duration[] = { 90, 102, 78 } ;
	YUN_LOCAL_W *y = YN_LW( w ) ;
	if( !w->routine_2 ){
		PLAYER_WORK *rival = vs_sys_work.team_w[w->pl_no ^ 1][0] ;
		y->scene = rival && rival->pl_type == PL_CHUN_LI ? YN_CHUN : Rnd() % 3 ;
		y->timer = 0 ;
		y->start_x = w->pos.x ;
		w->routine_2 = 1 ;
		w->disp_flag = 1 ;
		pl_char_set( w, Char_Appear, first[y->scene] ) ;
		if( y->scene == YN_TWINS ) yun_effect( w, 0 ) ;
		if( y->scene == YN_SKATE ){
			w->disp_dir ^= 1 ;
			w->pos.x += yn_fwd( w, DOT_X( 356.0f ) ) ;
			w->pos.y = w->ground_y + DOT_Y( 80.0f ) ;
			w->spd.x = yn_fwd( w, DOT_X( -10.25f ) ) ;
			w->acc.x = yn_fwd( w, DOT_X( 0.125f ) ) ;
			w->spd.y = DOT_Y( 5.5f ) ;
			w->acc.y = DOT_Y( -0.3125f ) ;
			y->timer = 16 ;
			host_fighter_frame_se_req( w, 0x1054 ) ;
		} else if( y->scene == YN_CHUN ) w->spd.y = DOT_Y( 4.0f ) ;
		return ;
	}
	if( w->routine_2 == 3 ){
		if( pl_char_move( w ) < 0 ) yn_intro_end( w ) ;
		return ;
	}
	if( y->scene == YN_SKATE ){
		if( y->timer && --y->timer ) return ;
		w->pos.x += w->spd.x ;
		w->spd.x += w->acc.x ;
		w->pos.y += w->spd.y ;
		w->spd.y += w->acc.y ;
		if( w->pos.y <= w->ground_y ){
			w->pos.x = y->start_x + yn_fwd( w, DOT_X( 24.0f ) ) ;
			w->pos.y = w->ground_y ;
			w->cg_ctr = 1 ;
			w->routine_2 = 3 ;
		}
		pl_char_move( w ) ;
		if( w->cg_type == 2 ){
			w->cg_type = 0 ;
			yun_effect( w, 3 ) ;
		}
		return ;
	}
	if( y->scene == YN_CHUN ){
		if( !w->cg_prm ){
			w->pos.y += w->spd.y ;
			w->spd.y -= DOT_Y( 0.25f ) ;
		} else w->pos.y = w->ground_y ;
	}
	if( w->routine_2 == 2 && --y->timer <= 0 ){
		w->routine_2 = 3 ;
		pl_char_set( w, Char_Appear, last[y->scene] ) ;
		return ;
	}
	if( !( w->cg_end_flag & CG_END ) ) pl_char_move( w ) ;
	if( w->routine_2 == 1 && ( w->cg_type || w->cg_end_flag & CG_END ) ){
		int no = y->scene == YN_TWINS ? 1 : y->scene == YN_CHUN ? 0 : Rnd() % 3 ;
		w->routine_2 = 2 ;
		yn_speech( w, no ) ;
		y->timer = duration[no] ;
	}
}

void yun_win( PLAYER_WORK *w )
{
	YUN_LOCAL_W *y = YN_LW( w ) ;
	if( !w->routine_2 ){
		y->scene = Rnd() % 6 ;
		y->timer = y->scene == 2 ? 35 : 0 ;
		w->routine_2 = 1 ;
		if( y->scene == 2 ) yun_effect( w, 1 ) ;
		else pl_char_set( w, Char_Win, y->scene ) ;
		return ;
	}
	if( pl_win_end_ck( w ) ){
		pl_stand_ret( w ) ;
		return ;
	}
	if( y->timer ){
		if( !--y->timer ) pl_char_set( w, Char_Win, 2 ) ;
		return ;
	}
	if( !( w->cg_end_flag & CG_END ) ) pl_char_move( w ) ;
	if( w->cg_type && w->routine_2 == 1 ){
		w->routine_2 = 2 ;
		yn_speech( w, y->scene == 0 || y->scene == 4 ? 6 : Rnd() & 1 ? 5 : 7 ) ;
	}
}
#endif
