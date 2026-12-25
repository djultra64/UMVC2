/* Separate PL08 equipment objects. Simulation lives with the player even
   when there isn't a free effect work. Both players may use the same file. */
#if defined(HOST_PORT) && defined(TARGET_DC)
#include "player.h"
#include "pl_char.h"
#include "hit_work.h"
#include "vega_def.h"
#include "fighter_audio.h"

void vega_gear_bank( PLAYER_WORK *w )
{
	if( !w->pl_data_adrs ) return ;
	w->hit_data_tbl = ( HIT_DATA * )( ( Uint8 * )w->pl_data_adrs + w->pl_data_adrs[8] ) ;
	if( VG_LW( w )->lost & VEGA_NO_CLAW ) w->hit_data_tbl += ATCK_NO_MASK + 1 ;
}

static void release_picture( PLAYER_WORK *ew )
{
	ew->disp_flag = ew->unk_114[0] = 0 ;
	Push_work( ew ) ;
}

/* Group 22 uses the eight-byte effect table, independent of the worn
   gear. The hand-to-floor trajectory is visual and has no hit checks. */
static void scene_picture( PLAYER_WORK *ew )
{
	PLAYER_WORK *w = ew->master_w ;
	if( !w || w->pl_type != PL_VEGA || !w->be_flag || ew->routine_0 > 1 ||
		( w->routine_0 != PL_APPEAR && w->act_st != N_WIN && vs_sys_work.vs_st != VS_READY ) ){
		release_picture( ew ) ;
		return ;
	}
	if( vs_sys_work.game_stop ) return ;
	if( !ew->routine_0 ){
		ew->routine_0 = 1 ;
		CHAR_PART_COPY( ew, w ) ;
		ew->pl_no = w->pl_no ;
		ew->work_no = w->work_no ;
		ew->scale = w->pl_scale ;
		ew->col_cnt = w->col_cnt ;
		ew->disp_dir = w->disp_dir ;
		ew->pos = w->pos ;
		ew->alpha = 1.0f ;
		ew->prio = w->prio + ( ew->type == VG_SHINE ? -1 : 1 ) ;
		ew->disp_flag = 1 ;
		if( ew->type == VG_FALLING ){
			ew->pos.y += DOT_Y( 144.0f * w->scale.y ) ;
			pl_char_set( ew, 22, 0 ) ;
		} else if( ew->type == VG_ROSE ){
			pl_char_set( ew, 22, 5 ) ;
			return ;
		}
	}
	if( ew->type == VG_SHINE ){
		if( w->char_no.b.grp != Char_Win || w->char_no.b.no != 1 || w->cg_type < 7 || w->cg_type > 11 ){
			release_picture( ew ) ;
			return ;
		}
		ew->pos = w->pos ;
		if( ew->routine_1 != w->cg_type ){
			ew->routine_1 = w->cg_type ;
			pl_char_set( ew, 22, ew->routine_1 ) ;
		} else pl_char_move( ew ) ;
	} else if( ew->type == VG_FALLING ){
		if( !ew->routine_1 ){
			if( w->char_no.b.grp != Char_Appear ){
				release_picture( ew ) ;
				return ;
			}
			pl_char_move( ew ) ;
			ew->pos.y -= DOT_Y( 1.0f ) ;
			if( w->cg_type ){
				ew->routine_1 = 1 ;
				pl_char_set( ew, 22, 1 ) ;
			}
		} else if( pl_char_move( ew ) < 0 || ew->spr_no < 0 ) release_picture( ew ) ;
	} else if( !ew->routine_1 ){
		pl_char_move( ew ) ;
		if( ew->cg_type ){
			PLAYER_WORK *e = vega_scene_rival( w ) ;
			Float dx = e ? e->pos.x - ew->pos.x : 0.0f ;
			ew->routine_1 = 1 ;
			ew->spd.x = DOT_X( ( int )( dx / DOT_X( 32.0f ) ) * 0.375f ) ;
			ew->spd.y = DOT_Y( 6.0f ) ;
			ew->pos.x += DOT_X( ( ew->disp_dir ? 35.0f : -35.0f ) * w->scale.x ) ;
			ew->pos.y += DOT_Y( 127.0f * w->scale.y ) ;
		}
	} else if( ew->routine_1 == 1 ){
		ew->pos.x += ew->spd.x ;
		ew->pos.y += ew->spd.y ;
		ew->spd.y -= DOT_Y( 0.1875f ) ;
		if( ew->pos.y < w->ground_y ){
			ew->pos.y = w->ground_y ;
			ew->routine_1 = 2 ;
			ew->timer0 = 90 ;
			pl_char_set( ew, 22, 6 ) ;
		}
	} else {
		if( !( ew->cg_end_flag & CG_END ) ) pl_char_move( ew ) ;
		if( --ew->timer0 <= 0 ) release_picture( ew ) ;
		else if( ew->timer0 < 30 ) ew->alpha = ew->timer0 / 30.0f ;
	}
}

void vega_scene_effect( PLAYER_WORK *w, int kind )
{
	PLAYER_WORK *ew = work_get( 0, CHAIN_PLS_ST, LIST_TOP ) ;
	if( !ew ) return ;
	ew->jmp_addr = scene_picture ;
	ew->master_w = w ;
	ew->pl_type = PL_VEGA ;
	ew->type = kind ;
	ew->ef_no = 0 ;
	ew->atck_flag = ew->dm_flag = ew->atck_no = 0 ;
	ew->routine_0 = ew->routine_1 = ew->routine_2 = ew->routine_3 = 0 ;
}

static void gear_picture( PLAYER_WORK *ew )
{
	PLAYER_WORK *w = ew->master_w ;
	int part = ew->type ;
	VG_DROP *d ;

	if( !w || w->pl_type != PL_VEGA || part > 1 ){
		release_picture( ew ) ;
		return ;
	}
	d = &VG_LW( w )->drop[part] ;
	if( ew->routine_0 > 1 || d->picture != ew || !( VG_LW( w )->lost & ( 1 << part ) ) || !w->vital_new ){
		if( d->picture == ew ) d->picture = 0 ;
		release_picture( ew ) ;
		return ;
	}
	if( !ew->routine_0 ){
		ew->routine_0 = 1 ;
		ew->routine_1 = 2 ;
		CHAR_PART_COPY( ew, w ) ;
		ew->pl_no = w->pl_no ;
		ew->work_no = w->work_no ;
		ew->scale = w->pl_scale ;
		ew->col_cnt = w->col_cnt ;
		ew->disp_dir = d->dir ;
		ew->atck_flag = ew->dm_flag = ew->atck_no = 0 ;
		ew->disp_flag = 1 ;
	}
	ew->prio = w->prio + 1 ;
	ew->pos.x = d->x ;
	ew->pos.y = d->y ;
	ew->pos.z = w->pos.z ;
	if( ew->routine_1 != d->landed ){
		ew->routine_1 = d->landed ;
		pl_char_set( ew, 23, ( part ? 0 : 2 ) + d->landed ) ;
	} else pl_char_move( ew ) ;
}

/* An equipped piece wears independently. The first roll is on reaction
   nine for the claw or seventeen for the mask. A failed roll stays due. */
static void lose_part( PLAYER_WORK *w, int part )
{
	VEGA_LOCAL_W *local = VG_LW( w ) ;
	VG_DROP *d = &local->drop[part] ;

	if( local->wear[part] < ( part ? 16 : 8 ) ){
		local->wear[part] ++ ;
		return ;
	}
	if( Rnd() & 3 ) return ;
	local->wear[part] = 0 ;
	local->lost |= 1 << part ;
	d->landed = 0 ;
	d->dir = w->disp_dir ;
	d->x = w->pos.x + ( d->dir ? 1.0f : -1.0f ) * DOT_X( 10.0f * w->scale.x ) ;
	d->y = w->pos.y + DOT_Y( 85.0f * w->scale.y ) ;
	d->vx = w->pos.x > 0.0f ? -DOT_X( 1.0f ) : DOT_X( 1.0f ) ;
	d->vy = DOT_Y( 4.0f ) ;
	vega_gear_bank( w ) ;
	vega_frame( w ) ;
	vega_sound_row( w, 2 ) ;
	if( !part ) vega_sound_row( w, 45 ) ;
}

static void dropped_part( PLAYER_WORK *w, int part )
{
	VG_DROP *d = &VG_LW( w )->drop[part] ;
	PLAYER_WORK *ew = d->picture ;

	if( !d->landed ){
		d->x += d->vx ;
		d->y += d->vy ;
		d->vy -= DOT_Y( 0.125f ) ;
		if( d->y < w->ground_y ){
			d->y = w->ground_y ;
			d->landed = 1 ;
		}
	} else if( w->routine_1 == PL_NORM && w->pl_stance == STANCE_STAND &&
				( w->act_st == N_STAND || w->act_st == N_WALK ) && w->pos.y == w->ground_y ){
		int dx = ( int )( w->pos.x / DOT_X( 1.0f ) ) - ( int )( d->x / DOT_X( 1.0f ) ) ;
		if( dx > -24 && dx < 24 ){
			VG_LW( w )->lost &= ~( 1 << part ) ;
			vega_gear_bank( w ) ;
			vega_frame( w ) ;
			if( !part ){
				vega_sound_row( w, 15 ) ;
				vega_sound_row( w, 45 ) ;
			}
			return ;
		}
	}
	if( ew && ew->be_flag && ew->jmp_addr == gear_picture && ew->master_w == w && ew->type == part ) return ;
	d->picture = ew = work_get( 0, CHAIN_PLS_ST, LIST_TOP ) ;
	if( !ew ) return ;
	ew->jmp_addr = gear_picture ;
	ew->master_w = w ;
	ew->pl_type = PL_VEGA ;
	ew->type = part ;
	ew->ef_no = 0 ;
	ew->routine_0 = ew->routine_1 = ew->routine_2 = ew->routine_3 = 0 ;
}

void vega_gear_step( PLAYER_WORK *w )
{
	VEGA_LOCAL_W *local = VG_LW( w ) ;
	int part ;

	if( vs_sys_work.game_stop ) return ;
	for( part = 0 ; part < 2 ; part++ ){
		if( local->reaction && !( local->lost & ( 1 << part ) ) ) lose_part( w, part ) ;
		if( local->lost & ( 1 << part ) ) dropped_part( w, part ) ;
	}
	local->reaction = 0 ;
}
#endif
