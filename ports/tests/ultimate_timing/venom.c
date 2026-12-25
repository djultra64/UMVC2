#include <stdio.h>
#include <stdlib.h>

#include "timing.h"
#include "s_pl0e.c"

typedef struct {
    int release;
    int end;
} ThrowTiming;

/* Keep the native throw checks, dispatch and animation. The opponent's
   damage reaction and visual effects are outside this recovery measurement. */
static PLAYER_WORK *start_ground_throw(const PlayerData *data, int side, int rules, int kick)
{
    static void (*throw_dispatch[TBL_CATCH_SET + 1])(PLAYER_WORK *) = {
        [TBL_CATCH_SET] = pl0e_catch_set,
    };
    PLAYER_WORK *venom = timing_fighter(data, rules, side, PL_VENOM);
    PLAYER_WORK *victim = venom->target_w;
    const HIT_BOX *attack, *body;

    venom->disp_dir = venom->pl_dir = side == 0;
    victim->disp_dir = victim->pl_dir = venom->pl_dir ^ 1;
    victim->pl_type = PL_VENOM;
    victim->char_adrs = venom->char_adrs;
    victim->char_ofs = venom->char_ofs;
    victim->frame_box_tbl = venom->frame_box_tbl;
    victim->hit_box_tbl = venom->hit_box_tbl;
    victim->col_adrs = timing_part(data, 2);
    victim->col_cnt = col_cnt_tbl[PL_VENOM];
    victim->dm_flag = HIT_PL;
    venom->col_adrs = victim->col_adrs;
    venom->col_cnt = victim->col_cnt;
    venom->scale.x = venom->scale.y = victim->scale.x = victim->scale.y = 1.0f;
    pl_char_set(venom, Char_Stand, 0);
    pl_char_set(victim, Char_Stand, 0);
    CHECK(venom->frame_box->atck_box2 < 0);
    CHECK(victim->frame_box->catch_box > 0);
    attack = &venom->hit_box_tbl[venom->frame_box->atck_box2 & BOX_MASK];
    body = &victim->hit_box_tbl[victim->frame_box->catch_box];
    victim->pos.x = DOT_X(attack->x + body->x) * (venom->disp_dir ? -1.0f : 1.0f);

    venom->atck_lever = KEY_FORWARD;
    venom->atck_pk = kick;
    venom->atck_level = 1;
    CHECK(pl0e_catch_ck(venom) == victim);
    CHECK(venom->catch_no == kick);
    venom->pl_tbl = throw_dispatch;
    pl_catch_set(venom, victim);
    CHECK(venom->act_st == N_CATCH && victim->act_st == N_CAUGHT);
    venom->hit_stop = 0; /* the fixture counts only active updates */
    return venom;
}

static ThrowTiming ground_throw(const PlayerData *data, int side, int rules, int kick)
{
    PLAYER_WORK *venom = start_ground_throw(data, side, rules, kick);
    PLAYER_WORK *victim = venom->catch_w;
    void (*tick)(PLAYER_WORK *) = kick ? nml_k_catch : nml_p_catch;
    ThrowTiming timing = {0};
    int step;

    for (step = 1; step <= 100; ++step) {
        tick(venom);
        if (!timing.release && venom->routine_2 == 2) {
            timing.release = step;
            CHECK(victim->dm_hit_w == venom);
            CHECK(victim->atck_no == (kick ? pl0e_at_throw_k : pl0e_at_throw_p));
            if (kick) CHECK(victim->catch_type == 11 && victim->pl_stance == STANCE_AIR);
        }
        if (venom->act_st == N_STAND) {
            timing.end = step;
            break;
        }
    }
    CHECK(timing.release > 0 && timing.end > timing.release);
    return timing;
}

static int early_break(const PlayerData *data, int side, int rules)
{
    PLAYER_WORK *venom = start_ground_throw(data, side, rules, 1);
    PLAYER_WORK *victim = venom->catch_w;
    int step;

    timing_input(victim, KEY_FORWARD | KEY_HP);
    for (step = 1; step < 31; ++step) {
        if (pl_catch_escape(victim)) {
            CHECK(venom->act_st == N_JUMP_AIR && victim->act_st == N_ESCAPE);
            CHECK(venom->routine_1 == PL_NORM && victim->catch_type == 0);
            return step;
        }
        nml_k_catch(venom);
        timing_input(victim, 0);
    }
    return -1;
}

void test_venom(const char *disc)
{
    PlayerData data = timing_load(disc, "PL0E_DAT.BIN");
    int side;

    for (side = 0; side < 2; ++side) {
        ThrowTiming original = ground_throw(&data, side, RULE_ORIGINAL, 1);
        ThrowTiming ultimate = ground_throw(&data, side, RULE_ULTIMATE, 1);
        ThrowTiming original_punch = ground_throw(&data, side, RULE_ORIGINAL, 0);
        ThrowTiming ultimate_punch = ground_throw(&data, side, RULE_ULTIMATE, 0);

        printf("P%d Venom kick throw: release %d -> %d, recovery %d -> %d\n",
               side + 1, original.release, ultimate.release,
               original.end - original.release, ultimate.end - ultimate.release);
        CHECK(original.release == 31 && original.end == 53);
        CHECK(ultimate.release == original.release && ultimate.end == original.end - 2);
        CHECK(original_punch.release == 30 && original_punch.end == 59);
        CHECK(ultimate_punch.release == original_punch.release);
        CHECK(ultimate_punch.end == original_punch.end);
        CHECK(early_break(&data, side, RULE_ORIGINAL) == 13);
        CHECK(early_break(&data, side, RULE_ULTIMATE) == 13);
    }
    free(data.data);
}

void scr_excep_set(PLAYER_WORK *p, Sint8 x, Sint8 y) { (void)p; (void)x; (void)y; }
void scr_excep_clr(void) {}
void nage_hit_set(PLAYER_WORK *p, VEC3 *pos) { (void)p; (void)pos; }
void land_dust_set(VEC3 *pos, int side) { (void)pos; (void)side; }
void catch_se_req(PLAYER_WORK *p) { (void)p; }
void catch_gauge_add(PLAYER_WORK *p) { (void)p; }
void catch_damage(PLAYER_WORK *p) { (void)p; }
void combo_hit(PLAYER_WORK *victim, PLAYER_WORK *attacker) { (void)victim; (void)attacker; }
void combo_reset(PLAYER_WORK *p) { (void)p; }
void nage_nuke(VEC3 *pos) { (void)pos; }
void score_add(PLAYER_WORK *p, Uint32 high, Uint32 low) { (void)p; (void)high; (void)low; }

/* The escape dispatcher links these handlers for actions outside this test. */
int em_rate_ck(PLAYER_WORK *p, int table, int mode) { (void)p; (void)table; (void)mode; return 0; }
void pl_jump_spd_set(PLAYER_WORK *p) { (void)p; }
void dash_ef_set(PLAYER_WORK *p) { (void)p; }
void pl_tlocal_init(PLAYER_WORK *p) { (void)p; }
void pl_land_ef_set(PLAYER_WORK *p) { (void)p; }

PLAYER_WORK *pls0e_04_set(PLAYER_WORK *p, PLAYER_WORK *victim, int type)
{
    (void)p; (void)victim; (void)type;
    return NULL;
}
