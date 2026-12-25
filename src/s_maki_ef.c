/* Maki's PL24 light animations, entrances and wins. The two parts of a
   swing share her projection and palette, each with its own frame timer. */
#if defined(HOST_PORT) && defined(TARGET_DC)
#include "player.h"
#include "pl_char.h"
#include "maki_def.h"
#include "vega_moves.h"

enum { MK_LAYER = MK_EF_WHIRL + 1, MK_IMPACT = 28, MK_WHIRL, MK_FADE } ;

static void mk_effect_end( PLAYER_WORK *a )
{
	PLAYER_WORK *w = a->master_w ;
	if( w && w->pl_type == PL_MAKI && a == MK_LW( w )->light ) MK_LW( w )->light = 0 ;
	a->unk_114[0] = 0 ;
	a->master_w = 0 ;
	Push_work( a ) ;
}

/* CHAIN_PLS runs after both teams move and stops with a hyper flash.
   Stay in the owner's draw bucket. The lower sub-priority is nearer the
   camera and keeps the light between her and the next fighter. */
static void mk_effect_move( PLAYER_WORK *a )
{
	PLAYER_WORK *w = a->master_w ;
	int mark, slot ;
	if( !w || !w->be_flag || w->pl_type != PL_MAKI || a->routine_0 > 1 ){
		mk_effect_end( a ) ;
		return ;
	}
	mark = w->cg_flag1 ;
	slot = maki_light( mark ) ;
	if( a->type == MK_LAYER && ( MK_LW( w )->light != a || !mark || !maki_light_valid( mark ) ) ){
		mk_effect_end( a ) ;
		return ;
	}
	if( a->type == MK_EF_WHIRL && ( w->routine_1 != PL_NORM || w->act_st != N_SPECIAL ||
			( w->pl_sp_type != MK_REPPU && w->pl_sp_type != MK_COUNTER ) ) ){
		mk_effect_end( a ) ;
		return ;
	}
	if( !a->routine_0 ){
		CHAR_PART_COPY( a, w ) ;
		a->routine_0 = 1 ;
		a->work_no = w->work_no ;
		a->pl_no = w->pl_no ;
		a->col_cnt = w->col_cnt ;
		a->unk_114[0] = 1 ;
		a->pos = w->pos ;
		a->disp_dir = w->disp_dir ;
		a->disp_flag = 1 ;
		a->alpha = 1.0f ;
		if( a->type == MK_EF_IMPACT ) a->pos.y = w->ground_y + DOT_Y( 88.0f ) ;
	}
	a->scale = w->scale ;
	a->prio = w->prio ;
	a->sub_prio = w->sub_prio + ( a->type == MK_LAYER && maki_light_behind( mark ) ? 1 : -1 ) ;
	if( a->type != MK_EF_IMPACT ){
		a->pos = w->pos ;
		a->disp_dir = w->disp_dir ;
		a->disp_flag = w->disp_flag ;
		a->rot[2] = w->rot[2] ;
		a->rot_ofs_x = w->rot_ofs_x ;
		a->rot_ofs_y = w->rot_ofs_y ;
		a->alpha = w->alpha ;
	}
	if( a->type == MK_LAYER ){
		/* No frame in this bank asks for both parts at once. A held
		   number continues its animation, including a source loop. */
		if( a->dir != mark ){
			a->dir = mark ;
			pl_char_set( a, 22, slot ) ;
		} else pl_char_move( a ) ;
	} else if( !a->routine_1 ){
		a->routine_1 = 1 ;
		pl_char_set( a, 22, a->type == MK_EF_IMPACT ? MK_IMPACT : MK_WHIRL ) ;
	} else if( a->type == MK_EF_WHIRL && a->routine_1 == 1 ){
		if( mark >= 21 && mark <= 26 ) pl_char_move( a ) ;
		else {
			a->routine_1 = 2 ;
			pl_char_set( a, 22, MK_FADE ) ;
		}
	} else if( pl_char_move( a ) < 0 ) mk_effect_end( a ) ;
}

void maki_effect( PLAYER_WORK *w, int kind )
{
	PLAYER_WORK *a = work_get( 0, CHAIN_PLS, LIST_TOP ) ;
	if( !a ) return ;
	a->master_w = w ;
	a->jmp_addr = mk_effect_move ;
	a->pl_type = PL_MAKI ;
	a->type = kind ;
	if( kind == MK_LAYER ) MK_LW( w )->light = a ;
}

void maki_light_step( PLAYER_WORK *w )
{
	PLAYER_WORK *a = MK_LW( w )->light ;
	if( a && a->master_w == w && a->jmp_addr == mk_effect_move && a->type == MK_LAYER ) return ;
	maki_effect( w, MK_LAYER ) ;
}

/* Match the two guest entrances to opponents on this roster. Dan gets
   the reply with the long pause, Claw gets the short confrontation. */
void maki_appear( PLAYER_WORK *w )
{
	MAKI_LOCAL_W *m = MK_LW( w ) ;
	if( !w->routine_2 ){
		PLAYER_WORK *other = vs_sys_work.team_w[w->pl_no ^ 1][0] ;
		m->scene = other && other->pl_type == PL_DAN ? 1 : other && other->pl_type == PL_VEGA ? 3 : 0 ;
		w->disp_flag = 1 ;
		w->routine_2 = 1 ;
		pl_char_set( w, Char_Appear, m->scene ) ;
		return ;
	}
	if( m->scene == 1 && w->routine_2 < 3 ){
		pl_char_move( w ) ;
		if( w->routine_2 == 1 ){
			if( w->cg_type ){
				w->routine_2 = 2 ;
				mk_speech( w, 1 ) ;
				m->timer = 102 ;
			}
		} else if( !--m->timer ){
			w->routine_2 = 3 ;
			pl_char_set( w, Char_Appear, 2 ) ;
		}
		return ;
	}
	if( !m->scene && w->routine_2 == 1 ){
		w->routine_2 = 2 ;
		mk_speech( w, 2 ) ;
	}
	if( pl_char_move( w ) < 0 ) w->routine_1 = 1 ;
}

void maki_win( PLAYER_WORK *w )
{
	MAKI_LOCAL_W *m = MK_LW( w ) ;
	if( !w->routine_2 ){
		m->scene = Rnd() % 6 ;
		w->disp_dir = w->pl_dir ;
		w->routine_2 = 1 ;
		pl_char_set( w, Char_Win, m->scene ) ;
		return ;
	}
	if( pl_win_end_ck( w ) ){
		pl_stand_ret( w ) ;
		return ;
	}
	if( w->routine_2 == 1 ){
		int voice = m->scene & 1 ? ( Rnd() & 1 ? 5 : 4 ) : ( Rnd() & 1 ? 6 : 3 ) ;
		w->routine_2 = 2 ;
		mk_speech( w, voice ) ;
		m->timer = voice == 5 ? 60 : 78 ;
	}
	if( m->timer ){
		--m->timer ;
		if( !( w->cg_end_flag & CG_END ) ) pl_char_move( w ) ;
	}
}
#endif
