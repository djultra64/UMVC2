/* Native combat functions share these game globals. Rendering and audio are
   replaced with inert calls, and the test chooses each animation event. */
#include <stdio.h>
#include <stdlib.h>

#include "fixture.h"
#include "pl_color.h"
#include "ultimate_landing.h"

PLAYER_WORK pl_work[6];
WORK_BUFF Global_work[WORK_MAX];
const UltimateLandingMove pl10_landing_move = {0};
const UltimateLandingMove pl2d_landing_move = {0};
VS_SYS_WORK vs_sys_work;
VS_SYS_WORK *vs_sys_w = &vs_sys_work;
SYSTEM_WORK SystemWork;
SYSTEM_WORK *Sys = &SystemWork;
OPTION_WORK option_w;
SCR_WORK scr_work;

Sint8 fixture_meter[2];
int fixture_animation_end;
int fixture_flash_cost;

void fixture_fail(const char *function, int line, const char *condition)
{
    fprintf(stderr, "%s:%d: %s\n", function, line, condition);
    exit(EXIT_FAILURE);
}

void fixture_reset(int rules, int abyss_form)
{
    int slot;

    memset(pl_work, 0, sizeof pl_work);
    memset(&vs_sys_work, 0, sizeof vs_sys_work);
    vs_sys_work.vs_st = VS_FIGHT;
    fixture_animation_end = 0;
    fixture_flash_cost = -1;
    fixture_meter[0] = fixture_meter[1] = 1;

    for (slot = 0; slot < 6; ++slot) {
        PLAYER_WORK *fighter = &pl_work[slot];
        fighter->pl_no = slot % 2;
        fighter->team_no = slot / 2;
        fighter->work_no = slot;
        fighter->target_w = &pl_work[fighter->pl_no ^ 1];
        fighter->be_flag = fighter->team_no == 0;
        fighter->routine_0 = PL_FIGHT;
        fighter->act_st = N_STAND;
        fighter->chain_no = CHAIN_PL;
        fighter->vital_new = 144;
        fighter->gauge_level = &fixture_meter[fighter->pl_no];
        vs_sys_work.team_w[fighter->pl_no][fighter->team_no] = fighter;
    }
    session_begin(abyss_form ? HOME_ARCADE : HOME_VERSUS, rules);
    pl_work[1].load_type = abyss_form;
    ultimate_round();
    CHECK(session_rules() == rules);
    CHECK(ultimate_active() == (rules == RULE_ULTIMATE && !abyss_form));
}

void fixture_input(PLAYER_WORK *fighter, Uint16 switches)
{
    fighter->pl_old2_lvbt = fighter->pl_old_lvbt;
    fighter->pl_old_lvbt = fighter->pl_last_lvbt;
    fighter->pl_last_lvbt = fighter->pl_sw_old = fighter->pl_new_lvbt;
    fighter->pl_new_lvbt = fighter->pl_sw_new = switches;
    fighter->pl_now_lvbt = fighter->pl_sw_now = switches & ~fighter->pl_last_lvbt;
}

void fixture_steps(int count)
{
    while (count--) ultimate_powers_step();
}

int team_has_slot(int side, int slot)
{
    return side >= 0 && side < 2 && slot >= 0 && slot < 3;
}

Uint32 Rnd(void) { return 0; }
void act_st_set(PLAYER_WORK *p, Uint8 act) { p->act_st = act; }
void pl_stand_ret(PLAYER_WORK *p) { p->act_st = N_STAND; }
void pl_stop_stand_ret(PLAYER_WORK *p) { pl_stand_ret(p); }
void pl_jump_ret(PLAYER_WORK *p) { p->act_st = N_JUMP_AIR; }
void pl_jump_ret2(PLAYER_WORK *p) { pl_jump_ret(p); }
void pl_gauge_sub(PLAYER_WORK *p, int cost) { *p->gauge_level -= cost; }
void pl_gauge_add(PLAYER_WORK *p, Sint16 units) { (void)p; (void)units; }
void pl_hyper_start(PLAYER_WORK *p, VEC3 *offset, int cost)
{
    (void)offset;
    fixture_flash_cost = cost;
    pl_gauge_sub(p, cost);
}

void pl_char_set(PLAYER_WORK *p, Uint8 group, Uint8 animation)
{
    p->char_no.b.grp = group;
    p->char_no.b.no = animation;
}

Sint8 pl_char_move(PLAYER_WORK *p)
{
    p->cg_type = 1;
    return fixture_animation_end ? CG_END : 0;
}

void pl_catch_dir_set(PLAYER_WORK *p)
{
    p->pl_dir = p->disp_dir = p->pos.x <= p->catch_w->pos.x;
}

void catch_ko_ck(PLAYER_WORK *p) { (void)p; }
void catch_gauge_add(PLAYER_WORK *p) { (void)p; }
void catch_se_req(PLAYER_WORK *p) { (void)p; }
void scr_excep_clr(void) {}
void scr_excep_set(PLAYER_WORK *p, Sint8 x, Sint8 y) { (void)p; (void)x; (void)y; }
void combo_reset(PLAYER_WORK *p) { (void)p; }
void combo_dm_clr(PLAYER_WORK *p) { (void)p; }
void pl_dir_set(PLAYER_WORK *p) { (void)p; }
void pl_change_in_set2(PLAYER_WORK *p) { (void)p; }
void pl_change_set(PLAYER_WORK *p, PLAYER_WORK *in) { (void)p; (void)in; }
void pl_hyper_lvup_flash(PLAYER_WORK *p) { (void)p; }
void pl_color_set(PLAYER_WORK *p, Uint16 color) { (void)p; (void)color; }
void pl_color_trans(PLAYER_WORK *p, int i, Uint16 c, int t) { (void)p; (void)i; (void)c; (void)t; }
void ef_color_set(PLAYER_WORK *p, Uint16 n, int c, int t) { (void)p; (void)n; (void)c; (void)t; }
void pl_sp_ef_set(PLAYER_WORK *p) { (void)p; }
void pl_se_req(PLAYER_WORK *p, Uint8 sound) { (void)p; (void)sound; }
void nage_hit_set(PLAYER_WORK *p, VEC3 *offset) { (void)p; (void)offset; }
void hit_mark_set(PLAYER_WORK *p, VEC3 *offset, Uint32 mark) { (void)p; (void)offset; (void)mark; }
PLAYER_WORK *pls36_03_set(PLAYER_WORK *p, Uint16 type) { (void)p; (void)type; return NULL; }

int main(void)
{
    static const int abyss_forms[] = { 0, PL_ABYSS1, PL_ABYSS2, PL_ABYSS3 };
    unsigned form;
    int side;

    for (side = 0; side < 2; ++side) {
        test_rogue(side, RULE_ORIGINAL, 0);
        test_sakura(side, RULE_ORIGINAL, 0);
        test_hayato(side, RULE_ORIGINAL, 0);
        test_thanos(side, RULE_ORIGINAL, 0);
        for (form = 0; form < sizeof abyss_forms / sizeof abyss_forms[0]; ++form) {
            test_rogue(side, RULE_ULTIMATE, abyss_forms[form]);
            test_sakura(side, RULE_ULTIMATE, abyss_forms[form]);
            test_hayato(side, RULE_ULTIMATE, abyss_forms[form]);
            test_thanos(side, RULE_ULTIMATE, abyss_forms[form]);
        }
    }
    puts("Ultimate character powers passed");
    return EXIT_SUCCESS;
}
