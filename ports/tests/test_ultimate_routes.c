/* Exercise all eight repetition rules with the port's fighter action and hit events. */
#include <stdio.h>

#include "ultimate_routes.h"
#include "ultimate_combat.h"
#include "pl01_def.h"
#include "pl15_def.h"
#include "pl1b_def.h"
#include "pl2b_def.h"
#include "pl2c_def.h"
#include "pl2e_def.h"
#include "pl33_def.h"

PLAYER_WORK pl_work[6];
SCR_WORK scr_work;

static unsigned activation[6];
static int defense[6];
static int enabled;
static int failures;

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: %s\n", __func__, __LINE__, #condition); \
        failures++; \
    } \
} while (0)

int ultimate_active(void)
{
    return enabled;
}

int ultimate_slot(const PLAYER_WORK *fighter)
{
    for (int slot = 0; slot < 6; slot++) {
        if (fighter == &pl_work[slot]) return slot;
    }
    return -1;
}

unsigned ultimate_activation(const PLAYER_WORK *fighter)
{
    int slot = ultimate_slot(fighter);

    return slot < 0 ? 0 : activation[slot];
}

int ultimate_can_defend(const PLAYER_WORK *fighter)
{
    return defense[ultimate_slot(fighter)];
}

unsigned ultimate_demon_volley(const PLAYER_WORK *shell)
{
    return (unsigned)shell->work3;
}

void act_st_set(PLAYER_WORK *fighter, Uint8 action)
{
    fighter->act_st = action;
    activation[ultimate_slot(fighter)]++;
    ultimate_routes_action(fighter, action);
}

void pl_char_set(PLAYER_WORK *fighter, Uint8 group, Uint8 animation)
{
    fighter->char_no.b.grp = group;
    fighter->char_no.b.no = animation;
}

void pl_color_set(PLAYER_WORK *fighter, Uint16 color)
{
    (void)fighter;
    (void)color;
}

static void fighter_init(PLAYER_WORK *fighter, int character)
{
    fighter->be_flag = 1;
    fighter->vital_new = fighter->vital_red = 144;
    fighter->pl_no = ultimate_slot(fighter) % 2;
    fighter->pl_type = character;
}

static void reset(int side, int attacker)
{
    ultimate_routes_reset();
    memset(pl_work, 0, sizeof(pl_work));
    memset(defense, 0, sizeof(defense));
    memset(activation, 0, sizeof(activation));
    fighter_init(&pl_work[side], attacker);
    fighter_init(&pl_work[side ^ 1], PL_RYU);
    scr_work.stage_left = -1000.0f;
    scr_work.stage_right = 1000.0f;
    enabled = 1;
}

static void begin_jump(PLAYER_WORK *fighter, Uint8 action)
{
    act_st_set(fighter, action);
    fighter->pl_stance = STANCE_AIR;
}

static void land(PLAYER_WORK *fighter)
{
    fighter->pl_stance = STANCE_STAND;
    act_st_set(fighter, N_LAND);
}

static void normal(PLAYER_WORK *fighter, unsigned no)
{
    act_st_set(fighter, N_NML_ATCK);
    fighter->atck_no = no;
}

static void clean_hit(PLAYER_WORK *victim, PLAYER_WORK *attacker)
{
    CHECK(!ultimate_routes_intercept(victim, attacker));
    ultimate_routes_hit(victim, attacker);
}

static void magneto_cycle(PLAYER_WORK *owner, PLAYER_WORK *victim, unsigned opener,
                          int super_jump, int diagonal)
{
    begin_jump(owner, super_jump ? N_SJUMP : N_JUMP);
    normal(owner, opener);
    clean_hit(victim, owner);
    owner->dir = (KEY_DOWN >> 10) | (diagonal ? 1 + owner->pl_no : 0);
    act_st_set(owner, N_AIR_DASH);
    normal(owner, ATCK_JUMP_MK);
    clean_hit(victim, owner);
    land(owner);
}

static void protect_through_first_defense(PLAYER_WORK *victim)
{
    CHECK(victim->vital_new == 144 && victim->vital_red == 144);
    CHECK(victim->routine_1 == PL_DAMAGE && victim->dm_no == 1);
    CHECK(victim->pl_stance == STANCE_AIR && !victim->recover_ng_flag);
    CHECK(ultimate_routes_protected(victim));
    ultimate_routes_step(victim);
    ultimate_routes_end_step();
    CHECK(ultimate_routes_protected(victim));
    defense[ultimate_slot(victim)] = 1;
    ultimate_routes_step(victim);
    CHECK(ultimate_routes_protected(victim));
    ultimate_routes_end_step();
    CHECK(!ultimate_routes_protected(victim));
}

static void magneto(int side)
{
    PLAYER_WORK *owner = &pl_work[side], *victim = &pl_work[side ^ 1];

    reset(side, PL_MAGNETO);
    magneto_cycle(owner, victim, ATCK_JUMP_LK, 0, 1);
    magneto_cycle(owner, victim, ATCK_JUMP_MK, 1, 1);
    magneto_cycle(owner, victim, ATCK_JUMP_LK, 1, 0);
    magneto_cycle(owner, victim, ATCK_JUMP_LK, 1, 1);
    magneto_cycle(owner, victim, pl2c_at_jdown_lk, 1, 1);
    magneto_cycle(owner, victim, ATCK_JUMP_LK, 1, 1);

    act_st_set(owner, N_CHANGE);
    act_st_set(owner, N_SUPER);
    CHECK(!ultimate_routes_intercept(victim, owner));
    begin_jump(owner, N_SJUMP);
    normal(owner, ATCK_JUMP_HP);
    CHECK(!ultimate_routes_intercept(victim, owner));
    normal(owner, ATCK_JUMP_HK);
    owner->disp_dir = side;
    CHECK(ultimate_routes_intercept(victim, owner));
    CHECK((victim->back_spd_x > 0.0f) == side);
    protect_through_first_defense(victim);

    defense[side ^ 1] = 0;
    land(owner);
    magneto_cycle(owner, victim, ATCK_JUMP_LK, 1, 1);
}

static void iron_cycle(PLAYER_WORK *owner, PLAYER_WORK *victim, Uint8 upper, int jump)
{
    begin_jump(owner, jump);
    normal(owner, ATCK_JUMP_LP);
    clean_hit(victim, owner);
    normal(owner, upper);
    clean_hit(victim, owner);
    land(owner);
}

static void iron_and_war(int side)
{
    PLAYER_WORK *iron = &pl_work[side], *war = &pl_work[side + 2];
    PLAYER_WORK *victim = &pl_work[side ^ 1];

    reset(side, PL_IRON_MAN);
    fighter_init(war, PL_WAR_MACHINE);
    war->team_no = 1;
    for (int i = 0; i < 3; i++) {
        iron_cycle(iron, victim, pl33_at_jup_hp, N_JUMP);
    }

    iron->team_no = 1;
    ultimate_routes_end_step();
    war->team_no = 0;
    iron_cycle(war, victim, pl2e_at_jup_hp, N_SJUMP);
    for (int i = 0; i < 3; i++) {
        iron_cycle(war, victim, pl2e_at_jup_hp, N_JUMP);
    }
    begin_jump(war, N_JUMP);
    normal(war, ATCK_JUMP_LK);
    CHECK(ultimate_routes_intercept(victim, war));

    /* Starting with a different victim must not inherit either fighter's count. */
    PLAYER_WORK *reserve = &pl_work[(side ^ 1) + 2];
    fighter_init(reserve, PL_KEN);
    reserve->team_no = 1;
    clean_hit(reserve, war);
    CHECK(!ultimate_routes_protected(reserve));
    war->team_no = 1;
    iron->team_no = 0;
    begin_jump(iron, N_JUMP);
    normal(iron, ATCK_JUMP_HP);
    CHECK(!ultimate_routes_intercept(reserve, iron));
    CHECK(ultimate_routes_intercept(victim, iron));
}

static PLAYER_WORK demon(PLAYER_WORK *owner, unsigned volley)
{
    PLAYER_WORK shell = {0};

    shell.chain_no = CHAIN_SHL;
    shell.ef_no = 0x3504;
    shell.master_w = owner;
    shell.work3 = volley;
    return shell;
}

static void blackheart(int side)
{
    PLAYER_WORK *owner = &pl_work[side], *victim = &pl_work[side ^ 1];
    Uint8 generation;
    PLAYER_WORK shell, sibling;

    reset(side, PL_BLACKHEART);
    shell = demon(owner, 1);
    sibling = demon(owner, 1);
    generation = ultimate_routes_demon_capture(victim, 1);
    CHECK(generation != 0);
    CHECK(ultimate_routes_demon_capture(victim, 1) == generation);
    ultimate_routes_demon_release(victim, 1, generation);

    /* The incomplete first volley and two fully released volleys total two. */
    for (unsigned volley = 2; volley <= 3; volley++) {
        generation = ultimate_routes_demon_capture(victim, volley);
        CHECK(generation != 0);
        ultimate_routes_demon_release(victim, volley, generation);
    }
    PLAYER_WORK fourth = demon(owner, 4);
    CHECK(!ultimate_routes_intercept(victim, &fourth));
    ultimate_routes_demon_release(victim, 1, generation);
    CHECK(!ultimate_routes_intercept(victim, &shell));
    CHECK(!ultimate_routes_intercept(victim, &sibling));
    CHECK(ultimate_routes_intercept(victim, &fourth));
    CHECK(fourth.hit_flag & HR_ONCE);
    protect_through_first_defense(victim);

    defense[side ^ 1] = 0;
    generation = ultimate_routes_demon_capture(victim, 5);
    CHECK(generation);
    defense[side ^ 1] = 1;
    ultimate_routes_step(victim);
    defense[side ^ 1] = 0;
    Uint8 current = ultimate_routes_demon_capture(victim, 5);
    CHECK(current != 0 && current != generation);
    ultimate_routes_demon_release(victim, 5, generation);
    for (unsigned volley = 6; volley <= 7; volley++) {
        current = ultimate_routes_demon_capture(victim, volley);
        ultimate_routes_demon_release(victim, volley, current);
    }
    CHECK(!ultimate_routes_intercept(victim, &fourth));
    ultimate_routes_demon_release(victim, 5, current);
    CHECK(ultimate_routes_intercept(victim, &fourth));
}

static void sabretooth_chain(PLAYER_WORK *owner, PLAYER_WORK *victim, int release)
{
    owner->pl_stance = STANCE_CROUCH;
    normal(owner, ATCK_CROUCH_LK);
    clean_hit(victim, owner);
    normal(owner, ATCK_STAND_LP);
    clean_hit(victim, owner);
    normal(owner, ATCK_CROUCH_MK);
    clean_hit(victim, owner);
    act_st_set(owner, N_SPECIAL);
    owner->pl_sp_type = pl2b_sp_fang;
    owner->atck_no = pl2b_at_fang;
    clean_hit(victim, owner);
    victim->routine_1 = PL_CAUGHT;
    victim->catch_w = owner;
    ultimate_routes_fang_capture(owner, victim);
    if (release) ultimate_routes_fang_release(owner, victim);
}

static void sabretooth(int side)
{
    PLAYER_WORK *owner = &pl_work[side], *victim = &pl_work[side ^ 1];

    reset(side, PL_SABRETOOTH);
    victim->pos.x = side ? 965.0f : -965.0f;
    sabretooth_chain(owner, victim, 0);
    for (int i = 0; i < 3; i++) sabretooth_chain(owner, victim, 1);

    owner->pl_stance = STANCE_CROUCH;
    normal(owner, ATCK_CROUCH_LK);
    victim->pos.x = side ? 964.0f : -964.0f;
    CHECK(!ultimate_routes_intercept(victim, owner));
    victim->pos.x = side ? 965.0f : -965.0f;
    CHECK(ultimate_routes_intercept(victim, owner));
}

static void stomp(int side)
{
    PLAYER_WORK *owner = &pl_work[side], *victim = &pl_work[side ^ 1];

    reset(side, PL_CHUN_LI);
    owner->pl_stance = STANCE_AIR;
    for (int i = 0; i < 4; i++) {
        normal(owner, pl1b_at_jdown_hk);
        clean_hit(victim, owner);
        if (i) {
            ultimate_routes_stomp_bounce(owner);
            ultimate_routes_stomp_bounce(owner);
        }
    }
    normal(owner, ATCK_JUMP_HK);
    CHECK(!ultimate_routes_intercept(victim, owner));
    normal(owner, pl1b_at_jdown_hk);
    CHECK(ultimate_routes_intercept(victim, owner));
}

static void lariat(int side)
{
    PLAYER_WORK *owner = &pl_work[side], *victim = &pl_work[side ^ 1];

    reset(side, PL_ZANGIEF);
    for (int i = 0; i < 4; i++) {
        act_st_set(owner, N_SPECIAL);
        owner->pl_sp_type = i % 2 ? pl01_sp_lariat : pl01_sp_qlariat;
        owner->atck_no = i % 2 ? pl01_at_lariat : pl01_at_qlariat;
        clean_hit(victim, owner);
        clean_hit(victim, owner);
        if (i) ultimate_routes_lariat_end(owner);
    }
    act_st_set(owner, N_SPECIAL);
    owner->pl_sp_type = pl01_sp_qlariat;
    owner->atck_no = pl01_at_jqlariat;
    CHECK(ultimate_routes_intercept(victim, owner));

    /* A legal defensive gap clears the previous route. */
    defense[side ^ 1] = 1;
    ultimate_routes_step(victim);
    ultimate_routes_end_step();
    defense[side ^ 1] = 0;
    act_st_set(owner, N_SPECIAL);
    CHECK(!ultimate_routes_intercept(victim, owner));
}

static void kaze_start(PLAYER_WORK *owner, int variant, Uint8 stance)
{
    act_st_set(owner, N_SPECIAL);
    owner->pl_sp_type = pl15_sp_kaze;
    owner->atck_no = 0x34 + variant;
    owner->pl_stance = stance;
}

static void amingo(int side)
{
    PLAYER_WORK *owner = &pl_work[side], *victim = &pl_work[side ^ 1];

    reset(side, PL_AMINGO);
    kaze_start(owner, 0, STANCE_AIR);
    clean_hit(victim, owner);
    land(owner);
    victim->pos.x = side ? -965.0f : 965.0f;
    kaze_start(owner, 0, STANCE_STAND);
    clean_hit(victim, owner);
    land(owner);
    for (int i = 0; i < 3; i++) {
        kaze_start(owner, i % 2, STANCE_AIR);
        clean_hit(victim, owner);
        clean_hit(victim, owner);
        land(owner);
    }

    kaze_start(owner, 0, STANCE_AIR);
    victim->pos.x = 0.0f;
    CHECK(!ultimate_routes_intercept(victim, owner));
    victim->pos.x = side ? -965.0f : 965.0f;
    enabled = 0;
    CHECK(!ultimate_routes_intercept(victim, owner));
    ultimate_routes_protect(victim);
    CHECK(!ultimate_routes_protected(victim));
    enabled = 1;
    CHECK(ultimate_routes_intercept(victim, owner));

    victim->vital_new = 0;
    ultimate_routes_end_step();
    victim->vital_new = 144;
    CHECK(!ultimate_routes_protected(victim));
    CHECK(!ultimate_routes_intercept(victim, owner));
}

int main(void)
{
    for (int side = 0; side < 2; side++) {
        magneto(side);
        iron_and_war(side);
        blackheart(side);
        sabretooth(side);
        stomp(side);
        lariat(side);
        amingo(side);
    }
    return failures != 0;
}
