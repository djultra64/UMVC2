/* Expose the internal eligibility checks to the fixture without changing the game. */
#include "pl_act.c"

int fixture_air_guard(PLAYER_WORK *p)
{
    return pl_air_guard_req_ck(p);
}

int fixture_jump_attack(PLAYER_WORK *p)
{
    return jump_atck_ck(p);
}

int fixture_threat(int defender_side)
{
    return em_atck_out_ck(defender_side);
}
