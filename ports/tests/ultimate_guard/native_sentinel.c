#include "s_pl34.c"

void fixture_move_crouch_hp(PLAYER_WORK *p)
{
    crouch_punch_move(p);
}

void fixture_sentinel_jump_punch(PLAYER_WORK *p)
{
    jump_punch(p);
}
