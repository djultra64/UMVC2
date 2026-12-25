#ifndef MAKI_INPUT_H
#define MAKI_INPUT_H
#include "maki_command.h"

/* s_maki_cmd.c, for s_maki.c. Sample once per tick. Reading consumes
   nothing: clear the MakiInput when a move starts. */
void maki_sample( PLAYER_WORK *w, MakiInput *in );
MakiCommand maki_read( PLAYER_WORK *w, const MakiInput *in, int delay, int run );
unsigned maki_presses_w( PLAYER_WORK *w );
int maki_lever( int keys );
#endif
