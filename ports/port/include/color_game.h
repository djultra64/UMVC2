/* Include after player.h in the host's Dreamcast program. */
#ifndef COLOR_GAME_H
#define COLOR_GAME_H

#include "color_display.h"

/* Temporary unlocks never count as ownership in the local editor. */
static Uint32 color_owned( int high )
{
	return ( high ? Sys->char_open_all1 : Sys->char_open_all0 ) | vms_work.card_ex[high] ;
}

static inline int color_available( int fighter, int index )
{
	return (unsigned)fighter < 59 && (unsigned)index < 6 &&
		( index < 4 || ( color_owned( fighter >= 32 ) & ( 1u << ( fighter & 31 ) ) ) ) ;
}

#endif
