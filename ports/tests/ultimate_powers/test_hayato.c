#include "fixture.h"

#include "pl00_def.h"
#include "pl12_def.h"
#include "kyosuke_moves.h"

/* Use the same cost rule that the profile supplies to the real loader. */
const FighterDef *host_fighter_def(int id)
{
    static const FighterDef extra = {.id = PL_KYOSUKE, .hyper_cost = kyosuke_hyper_cost};
    return id == extra.id ? &extra : NULL;
}

/* Drive the dispatch that owns the transition and its atomic payment. */
#include "pl_team.c"

static void check_dhc(int side, int rules, int abyss_form, int move, int cost, int fighter)
{
    PLAYER_WORK *out = &pl_work[side];
    PLAYER_WORK *in = &pl_work[side + 2];
    const int enabled = rules == RULE_ULTIMATE && !abyss_form;
    const Uint8 super = fighter == PL_KYOSUKE ? (cost == 3 ? KY_SP_GRAB : KY_SP_DGENEI)
                                             : (cost == 3 ? pl00_sp_shin_shouryu : pl00_sp_shinkuu);

    fixture_reset(rules, abyss_form);
    out->pl_type = PL_HAYATO;
    out->act_st = N_SUPER;
    out->pl_sp_type = move;
    out->partner_no = 1;
    out->delay_flag = 1;
    ((PL12_LOCAL_W *)out->tlocal)->hyper_timer = 200;
    in->pl_type = fighter;
    in->delay_sp_type = super;
    CHECK(ultimate_hayato_dhc_cost(out, in) == (enabled ? cost : 0));
    if (!enabled) return;

    *out->gauge_level = cost - 1;
    change_hyper(out);
    CHECK(*out->gauge_level == cost - 1);
    CHECK(pl12_free_ck(out) && !in->be_flag && out->act_st == N_SUPER);

    *out->gauge_level = cost;
    in->be_flag = 1;
    change_hyper(out);
    CHECK(*out->gauge_level == cost);
    CHECK(pl12_free_ck(out) && out->act_st == N_SUPER);

    in->be_flag = 0;
    change_hyper(out);
    CHECK(*out->gauge_level == 0);
    CHECK(!pl12_free_ck(out) && out->act_st == N_CHANGE);
    CHECK(in->act_st == N_CHANGE && in->team_type == 6);
    fixture_steps(2);
    in->act_st = N_SUPER;
    in->pl_sp_type = super;
    CHECK(ultimate_dhc_charge(in, cost) == 0);
    CHECK(ultimate_dhc_charge(in, cost) == cost);

    ultimate_dhc_prepay(in, cost);
    in->act_st = N_DAMAGE;
    fixture_steps(1);
    in->act_st = N_SUPER;
    CHECK(ultimate_dhc_charge(in, cost) == cost);
}

void test_hayato(int side, int rules, int abyss_form)
{
    check_dhc(side, rules, abyss_form, pl12_sp_engetsu, 1, PL_RYU);
    check_dhc(side, rules, abyss_form, pl12_sp_rasetsu, 3, PL_RYU);
    check_dhc(side, rules, abyss_form, pl12_sp_engetsu, 1, PL_KYOSUKE);
    check_dhc(side, rules, abyss_form, pl12_sp_rasetsu, 3, PL_KYOSUKE);
}
