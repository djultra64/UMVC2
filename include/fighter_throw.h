#ifndef FIGHTER_THROW_H
#define FIGHTER_THROW_H

/* Steering the normal throws of the added fighters. As with the host's own
   throws, the lever picks the side the rival is sent to. The host reads it once,
   at the press. These read it through the 8 ticks of freeze and 6 more, so
   forward and then back at once still turns the throw. Each fighter keeps the
   ticks left in his own work and knows which way to face for each side. */
enum { FIGHTER_THROW_STEER = 14 } ;

static inline int fighter_physical_x( PLAYER_WORK *w )
{
	return !!( w->pl_new_lvbt & KEY_RIGHT ) - !!( w->pl_new_lvbt & KEY_LEFT ) ;
}

/* The side at the press: 1 for the right. The computer, and a lever that points
   to neither side, take the throw's usual one. */
static inline int fighter_throw_begin( PLAYER_WORK *w, Uint8 *steer, int usual )
{
	int dir = w->cpu_flag ? 0 : fighter_physical_x( w ) ;
	*steer = FIGHTER_THROW_STEER ;
	return dir ? dir > 0 : usual ;
}

/* Once a tick, before the hit stop is counted. True while the rival is still held
   and the lever points to a side, which goes to right. */
static inline int fighter_throw_turn( PLAYER_WORK *w, Uint8 *steer, int *right )
{
	PLAYER_WORK *e = w->catch_w ;
	int dir ;
	if( w->routine_1 != PL_CATCH || w->cpu_flag || !*steer ) return 0 ;
	--*steer ;
	if( !e || e->catch_w != w || e->routine_1 != PL_CAUGHT || e->catch_type ) return 0 ;
	dir = fighter_physical_x( w ) ;
	*right = dir > 0 ;
	return dir != 0 ;
}
#endif
