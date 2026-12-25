#include "pl_dmg.c"

int fixture_block_contact(PLAYER_WORK *victim, PLAYER_WORK *attack)
{
    victim->hit_data_adrs = &attack->hit_data_tbl[attack->atck_no & ATCK_NO_MASK];
    victim->dm_at_w = attack->chain_no == CHAIN_PL ? attack : attack->master_w;
    if (!pl_guard_ok(victim) || !guard_ck(victim, attack)) return 0;
    guard_char_set(victim, attack);
    return 1;
}
