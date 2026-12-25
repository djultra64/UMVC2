/* Kyosuke Kagami's effects, ported from CvS2 (pls25): a picture of his electricity that follows him (kind 0) or stays
   where it began (1), and a ground bolt at a confirmed contact (2). The animations are group 22 of his image; they are
   drawn added to the picture behind, as CvS2 asks (src_mode 4, dst_mode 1). */
#if defined(HOST_PORT) && defined(TARGET_DC)
#include "player.h"
#include "pl_char.h"
#include "hit_work.h"
#include "kyosuke_def.h"
#include "fighter_audio.h"

static void ef_main( PLAYER_WORK *ew );

/****************************************************************/
void *kyosuke_ef_set( PLAYER_WORK *pl_w, Uint8 kind, Uint8 no )
{
	PLAYER_WORK *ew ;

	if( !( ew = work_get( 0, CHAIN_PLS_ST, LIST_TOP ) ) ) return 0 ;
	ew->jmp_addr = ef_main ;
	ew->type = kind ;
	ew->work3 = no ;
	ew->master_w = pl_w ;
	ew->pl_type = pl_w->pl_type ;
	ew->ef_no = 0 ;
	ew->routine_0 = ew->routine_1 = ew->routine_2 = ew->routine_3 = 0 ;
	return ew ;
}

/* Both attacks share the same picture and sound. Snapshot the actual
   victim before knockback, even if another teammate is on point. */
void kyosuke_ground_flash( PLAYER_WORK *owner, PLAYER_WORK *victim )
{
	PLAYER_WORK *ew = kyosuke_ef_set( owner, KY_EF_IMPACT, KY_EF_GROUND ) ;

	if( ew ){
		ew->pos = victim->pos ;
		ew->pos.y = owner->ground_y ;
	}
	host_fighter_se( owner->work_no, 42, 0 ) ;
}

static void ef_free( PLAYER_WORK *ew )
{
	ew->disp_flag = 0 ;
	ew->unk_114[0] = 0 ;
	Push_work( ew ) ;
}

static void ef_init( PLAYER_WORK *ew )
{
	PLAYER_WORK *pl_w = ew->master_w ;

	ew->routine_0 ++ ;
	CHAR_PART_COPY( ew, pl_w ) ;
	ew->disp_flag = 1 ;
	ew->pl_no = pl_w->pl_no ;
	ew->work_no = pl_w->work_no ;
	ew->scale = pl_w->scale ;
	ew->col_cnt = pl_w->col_cnt ;
	ew->prio = pl_w->prio + 1 ;
	ew->disp_dir = pl_w->disp_dir ;
	ew->unk_114[0] = 1 ;
	if( ew->type != KY_EF_IMPACT ) ew->pos = pl_w->pos ;
	ew->atck_flag = 0 ;
	ew->dm_flag = 0 ;
	ew->atck_no = 0 ;
	pl_char_set( ew, 22, ew->work3 ) ;
}

static void ef_main( PLAYER_WORK *ew )
{
	PLAYER_WORK *pl_w = ew->master_w ;

	if( ew->routine_0 > 1 || !pl_w || !pl_w->be_flag || pl_w->pl_type != ew->pl_type ){
		ef_free( ew ) ;
		return ;
	}
	if( ew->routine_0 == 0 ){
		ef_init( ew ) ;
		if( ew->type != KY_EF_FOLLOW ) return ;	/* display the entire first frame */
	}
	ew->prio = pl_w->prio + 1 ;
	if( ew->type == KY_EF_FOLLOW ){
		ew->pos = pl_w->pos ;
		ew->disp_dir = pl_w->disp_dir ;
	}
	if( pl_char_move( ew ) < 0 ) ef_free( ew ) ;
}
#endif
