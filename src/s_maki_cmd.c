/* Maki Genryusai. Reads the engine's switch words for maki_command.h and
   plays her for the computer. The moves themselves are in s_maki.c. */
#if defined(HOST_PORT) && defined(TARGET_DC)
#include "player.h"
#include "maki_cpu.h"
#include "maki_input.h"

static unsigned mk_buttons( int keys )
{
	return ( keys & KEY_LP ? MK_LP : 0 ) | ( keys & KEY_HP ? MK_HP : 0 ) |
		( keys & KEY_LK ? MK_LK : 0 ) | ( keys & KEY_HK ? MK_HK : 0 ) ;
}

void maki_sample( PLAYER_WORK *w, MakiInput *in )
{
	int s = w->pl_sw_new ;
	int dir = 5 + ( s & KEY_FORWARD ? 1 : 0 ) - ( s & KEY_BACK ? 1 : 0 ) +
		( s & KEY_UP ? 3 : 0 ) - ( s & KEY_DOWN ? 3 : 0 ) ;
	if( w->cpu_flag ) return ;
	maki_input_step( in, dir, maki_edges( mk_buttons( s ), mk_buttons( w->pl_sw_old ) ) ) ;
}

unsigned maki_presses_w( PLAYER_WORK *w )
{
	return maki_presses( mk_buttons( w->pl_sw_new ), mk_buttons( w->pl_sw_old ) ) ;
}

int maki_lever( int keys )
{
	return ( keys & KEY_FORWARD ? MK_LEVER_FORWARD : 0 ) | ( keys & KEY_BACK ? MK_LEVER_BACK : 0 ) |
		( keys & KEY_DOWN ? MK_LEVER_DOWN : 0 ) | ( keys & KEY_UP ? MK_LEVER_UP : 0 ) ;
}

MakiCommand maki_read( PLAYER_WORK *w, const MakiInput *in, int delay, int run )
{
	MakiContext c = { 0 } ;
	int bars = *w->gauge_level ;
	c.run = delay ? MK_RUN_NONE : run ;
	c.ground = delay || w->pl_stance != STANCE_AIR ;
	c.special = !delay && !run && sp_ok_ck( w ) ;
	c.hyper = delay || ( !run && sp_ok_hyper_ck( w ) ) ;
	/* A special cancels into a hyper on contact, never on a miss. */
	if( !delay && w->act_st == N_SPECIAL && !( w->hit_flag & ( HR_HIT | HR_GUARD ) ) ) c.hyper = 0 ;
	c.bars = bars > 0 ? bars : 0 ;
	c.wall = !c.ground && w->wall_flag != 0 ;
	c.vital = w->vital_new > MK_REPPU_LIFE ;
	if( !w->cpu_flag ) return maki_command( in, &c ) ;
	if( !w->cpu_sp_flag ) return ( MakiCommand ){ -1, 0 } ;
	return maki_cpu_command( w->cpu_sp_no, w->cpu_atck_level, &c ) ;
}

static int mk_cpu_order( PLAYER_WORK *w, int move, int level )
{
	w->cpu_sp_flag = 1 ;
	w->cpu_sp_no = move ;
	w->cpu_atck_level = level ;
	return 1 ;
}

/* In the air: catch a rival who is airborne too, or come off the edge
   of the screen with the dive. Both must pass maki_read's checks. */
static int mk_cpu_air( PLAYER_WORK *w, PLAYER_WORK *e, int skill )
{
	Float dy = e->pos.y - w->pos.y ;
	if( skill < 3 || w->act_st != N_JUMP_AIR || w->sjump_flag || w->spd.y > 0.0f || !sp_ok_ck( w ) ) return 0 ;
	if( dy < 0.0f ) dy = -dy ;
	if( e->pl_stance == STANCE_AIR && e->routine_1 == PL_NORM &&
			w->em_len_x <= DOT_X( 48.0f ) && dy <= DOT_Y( 40.0f ) )
		return mk_cpu_order( w, MK_TENGU, skill > 5 ? 2 : 1 ) ;
	if( w->wall_flag && w->pos.y > w->ground_y + DOT_Y( 48.0f ) && e->pl_stance != STANCE_AIR )
		return mk_cpu_order( w, MK_HASSOU, w->em_len_x > DOT_X( 96.0f ) ? 2 : 1 ) ;
	return 0 ;
}

static int mk_cpu_confirm( PLAYER_WORK *w, int skill )
{
	PLAYER_WORK *e = w->target_w ;
	int key ;

	if( !e->vital_new ) return 0 ;
	if( e->routine_1 != PL_DAMAGE || e->dm_at_w != w ) return mk_cpu_air( w, e, skill ) ;
	if( w->act_st == N_SPECIAL && w->pl_sp_type == MK_GENKO && w->cancel_timer &&
			skill >= 4 && *w->gauge_level && w->pl_stance != STANCE_AIR )
		return mk_cpu_order( w, MK_AJISAI, skill > 5 ) ;
	if( w->act_st == N_SJUMP_AIR && w->sjump_flag && w->spd.y > 0.0f &&
			( e->dm_atck_no & ATCK_NO_MASK ) == MK_AT_LAUNCH ){
		if( w->pos.y - w->ground_y > DOT_Y( 44.0f ) ) w->pad_sw.now = KEY_LP ;
		return 1 ;
	}
	if( w->act_st != N_NML_ATCK || !( w->hit_flag & HR_HIT ) || w->hit_flag & HR_GUARD ) return 0 ;
	switch( w->atck_no & ATCK_NO_MASK ){
	case ATCK_STAND_LP :
	case ATCK_CROUCH_LK : key = KEY_DOWN | KEY_HP ; break ;
	case ATCK_STAND_HP : return skill >= 2 ? mk_cpu_order( w, MK_GENKO, 2 ) : 0 ;
	case MK_AT_LAUNCH :
		w->jump_dir = -1 ;
		key = KEY_UP ;
		break ;
	case ATCK_JUMP_LP : key = KEY_LK ; break ;
	case ATCK_JUMP_LK : key = skill < 2 ? KEY_HP : KEY_LP ; break ;
	case ATCK_JUMP_MP : key = KEY_LK ; break ;
	case ATCK_JUMP_MK :
		/* A skilled hand ends the series with the air grab. */
		if( skill >= 4 && e->pl_stance == STANCE_AIR ) return mk_cpu_order( w, MK_TENGU, skill > 5 ? 2 : 1 ) ;
		key = KEY_HK ;
		break ;
	default : return 0 ;
	}
	w->pad_sw.now = key ;
	return 1 ;
}

const FighterCpu maki_cpu = {
	.close = 110, .reach = 236, .grab = 92,
	.finisher_cost = 3, .rise_min_health = MK_CPU_LIFE + 1, .confirm = mk_cpu_confirm
} ;
#endif
