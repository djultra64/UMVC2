/* Exercise the native command readers against committed PC-port lineups. */
#include <stdio.h>
#include "pl_com.c"
#include "team_player.h"
#include "kyosuke_moves.h"
#include "vega_moves.h"

extern void pl_delay_hyper_ck(PLAYER_WORK *player);

static int failures;
#define CHECK(expr) do { \
    if (!(expr)) { \
        fprintf(stderr, "%s:%d P%d: %s\n", __func__, __LINE__, side + 1, #expr); \
        ++failures; \
    } \
} while (0)

SYSTEM_WORK SystemWork;
SYSTEM_WORK *Sys = &SystemWork;
VS_SYS_WORK vs_sys_work;
VS_SYS_WORK *vs_sys_w = &vs_sys_work;
CPU_LEVEL_WORK cpu_level_work;
OPTION_WORK option_w;
TRAINING_WORK training_work;
SCR_WORK scr_work;

static PLAYER_WORK fighters[2][3];
static Sint8 gauge[2];
static Uint32 random_value;
static int replay;

int host_training_replay_active(void)
{
    return replay;
}

Uint32 Rnd(void)
{
    return random_value;
}

/* Keep the native reader from pulling in animation and sound dependencies. */
void act_st_set(PLAYER_WORK *player, Uint8 act)
{
    player->act_st = act;
}

void score_add(PLAYER_WORK *player, Uint32 hi, Uint32 lo)
{
    (void)player;
    (void)hi;
    (void)lo;
}

static const TeamDraft shotos = {
    .picks = {{PL_RYU, 0, 0}, {PL_KEN, 0, 1}, {PL_ROGUE, 0, 2}},
    .count = 3
};
static const TeamDraft specials = {
    .picks = {{PL_RYU, 0, 0}, {PL_PSYLOCKE, 0, 0}, {PL_TRON, 0, 2}},
    .count = 3
};

static void reset_match(int side, const TeamDraft *own, const TeamDraft *opponent)
{
    const TeamDraft *drafts[2];
    drafts[side] = own;
    drafts[side ^ 1] = opponent;
    session_begin(HOME_VERSUS, RULE_ULTIMATE);
    memset(fighters, 0, sizeof fighters);
    memset(&vs_sys_work, 0, sizeof vs_sys_work);
    vs_sys_work.vs_st = VS_FIGHT;
    SystemWork.home_mode = HOME_VERSUS;
    random_value = 0;

    for (int player = 0; player < 2; ++player) {
        const TeamDraft *draft = drafts[player];
        CHECK(team_set_lineup(player, draft));
        gauge[player] = 3;
        vs_sys_work.be_cnt[player] = 1;
        for (int slot = 0; slot < 3; ++slot) {
            PLAYER_WORK *work = &fighters[player][slot];
            const TeamPick *pick = &draft->picks[slot];
            vs_sys_work.team_w[player][slot] = work;
            work->work_no = slot * 2 + player;
            work->pl_no = player;
            work->team_no = slot;
            work->target_w = &fighters[player ^ 1][0];
            work->gauge_level = &gauge[player];
            work->vital_new = work->vital_red = 144;
            work->pl_type = pick->id;
            work->pl_personal = pick->type;
            work->be_flag = slot == 0;
        }
    }
}

static PLAYER_WORK *team_member(int side, int order)
{
    return vs_sys_work.team_w[side][order];
}

static void swap_order(int side, int first, int second)
{
    PLAYER_WORK *a = team_member(side, first);
    PLAYER_WORK *b = team_member(side, second);
    a->team_no = second;
    b->team_no = first;
    a->be_flag = second == 0;
    b->be_flag = first == 0;
    vs_sys_work.team_w[side][first] = b;
    vs_sys_work.team_w[side][second] = a;
}

static void check_assist_result(int side, int line, int actual, int recipient)
{
    const PLAYER_WORK *point = team_member(side, 0);
    const int delay = recipient ? -1 : 0;
    if (actual != (recipient != 0) || point->partner_no != recipient ||
        point->delay_change_flag != delay) {
        fprintf(stderr, "Line %d P%d: assist returned %d, selected %d, delay %d; expected recipient %d\n",
                line, side + 1, actual, point->partner_no, point->delay_change_flag, recipient);
        ++failures;
    }
}

static void check_human_assist(int side, Uint16 button, int recipient, int line)
{
    PLAYER_WORK *point = team_member(side, 0);
    point->cpu_flag = 0;
    point->partner_no = 0;
    point->delay_change_flag = 0;
    memset(point->assist_timer, 0, sizeof point->assist_timer);

    point->pl_now_lvbt = point->pl_new_lvbt = button;
    CHECK(!pl_assist_ck(point));
    point->pl_now_lvbt = 0;
    CHECK(!pl_assist_ck(point));
    point->pl_new_lvbt = 0;
    check_assist_result(side, line, pl_assist_ck(point), recipient);
    CHECK(!pl_assist_ck(point));
}

static void check_cpu_assist(int side, int recipient, int line)
{
    PLAYER_WORK *point = team_member(side, 0);
    point->cpu_flag = 1;
    point->cpu_sp_flag = 1;
    point->cpu_sp_no = 123;
    point->partner_no = 0;
    point->delay_change_flag = 0;
    check_assist_result(side, line, pl_assist_ck(point), recipient);
}

#define HUMAN_ASSIST(button, recipient) check_human_assist(side, button, recipient, __LINE__)
#define CPU_ASSIST(recipient) check_cpu_assist(side, recipient, __LINE__)

static void unrestricted_calls(int side)
{
    reset_match(side, &shotos, &shotos);
    HUMAN_ASSIST(KEY_A1, 1);
    HUMAN_ASSIST(KEY_A2, 2);
    CPU_ASSIST(1);
    random_value = 31;
    CPU_ASSIST(2);
}

static void reordered_calls(int side)
{
    reset_match(side, &specials, &shotos);
    swap_order(side, 1, 2);
    HUMAN_ASSIST(KEY_A1, 1);
    HUMAN_ASSIST(KEY_A2, 2);
    CHECK(team_member(side, 1)->pl_type == PL_TRON && team_member(side, 1)->pl_personal == 2);
    CHECK(team_member(side, 2)->pl_type == PL_PSYLOCKE && team_member(side, 2)->pl_personal == 0);
    swap_order(side, 0, 1);
    HUMAN_ASSIST(KEY_A1, 1);
    HUMAN_ASSIST(KEY_A2, 2);
}

static void unavailable_reserve(int side)
{
    reset_match(side, &shotos, &shotos);
    PLAYER_WORK *reserve = team_member(side, 1);
    reserve->vital_new = 0;
    HUMAN_ASSIST(KEY_A1, 0);
    HUMAN_ASSIST(KEY_A2, 2);
    reserve->vital_new = 144;
    reserve->ko_flag = 1;
    HUMAN_ASSIST(KEY_A1, 0);
    reserve->ko_flag = 0;
    reserve->be_flag = 1;
    HUMAN_ASSIST(KEY_A1, 0);
    reserve->be_flag = 0;
    reserve->vital_red_wait = 1;
    CPU_ASSIST(2);
    HUMAN_ASSIST(KEY_A1, 0);
    HUMAN_ASSIST(KEY_A2, 2);
}

static void original_calls(int side)
{
    reset_match(side, &specials, &specials);
    session_begin(HOME_VERSUS, RULE_ORIGINAL);
    HUMAN_ASSIST(KEY_A1, 1);
    HUMAN_ASSIST(KEY_A2, 2);
    team_member(side, 1)->vital_new = 0;
    HUMAN_ASSIST(KEY_A1, 2);
}

static void tags(int side)
{
    /* An automatic change at low life must not suppress a recorded manual tag. */
    reset_match(side, &specials, &shotos);
    SystemWork.home_mode = HOME_TRAINING;
    SystemWork.no_ko_flag = SystemWork.dummy_change = 1;
    training_work.side = 1 << (side ^ 1);
    PLAYER_WORK *dummy = team_member(side, 0);
    dummy->pl_now_lvbt = KEY_HEAVY;
    CHECK(!pl_change_ck(dummy));
    replay = 1;
    CHECK(pl_change_ck(dummy) && dummy->partner_no == 2);
    replay = SystemWork.no_ko_flag = SystemWork.dummy_change = training_work.side = 0;

    reset_match(side, &specials, &shotos);
    PLAYER_WORK *point = team_member(side, 0);
    point->pl_now_lvbt = KEY_HEAVY;
    CHECK(pl_change_ck(point));
    CHECK(point->partner_no == 2 && point->act_st == N_CHANGE);

    reset_match(side, &specials, &shotos);
    point = team_member(side, 0);
    point->cpu_flag = 1;
    point->cpu_sp_flag = 1;
    point->cpu_sp_no = 122;
    CHECK(pl_change_ck(point));
    CHECK(point->partner_no == 1 && point->act_st == N_CHANGE);

    reset_match(side, &specials, &shotos);
    point = team_member(side, 0);
    point->pl_now_lvbt = KEY_LIGHT;
    team_member(side, 1)->vital_new = 0;
    team_member(side, 1)->ko_flag = 1;
    CHECK(pl_change_ck(point));
    CHECK(point->partner_no == 2 && point->act_st == N_CHANGE);

    reset_match(side, &specials, &shotos);
    point = team_member(side, 0);
    team_member(side, 1)->vital_new = 0;
    team_member(side, 2)->vital_new = 0;
    point->pl_now_lvbt = KEY_LIGHT;
    CHECK(!pl_change_ck(point));
    CHECK(!point->partner_no && !point->act_st);
}

static int motion_frame(PLAYER_WORK *point, Uint16 keys, Uint8 (*command)(PLAYER_WORK *))
{
    point->pl_sw_old = point->pl_sw_new;
    point->pl_sw_new = keys;
    return command(point);
}

/* Kyosuke and Vega share the disc motion reader. An XOR of both buttons
   can mean two presses, two releases or a swap between light and heavy. */
static void hyper_pair(int side)
{
    reset_match(side, &specials, &shotos);
    PLAYER_WORK *p = team_member(side, 0);
    for (int kick = 0; kick < 2; ++kick) {
        Uint16 pair = kick ? KEY_KICK : KEY_PUNCH, light = pair & KEY_LIGHT;
        Uint16 com[] = {3, COM_HYPER | COM_ALL_SW, 0, 0, KEY_DOWN, KEY_DOWN | KEY_FORWARD, KEY_FORWARD, pair};
        p->pl_type = kick ? PL_VEGA : PL_KYOSUKE;
        for (int before = 0; before < 4; ++before) {
            COM_WORK cw = {0};
            Uint16 old = (before & 1 ? light : 0) | (before & 2 ? pair ^ light : 0);
            p->pl_sw_new = KEY_DOWN | old;
            CHECK(!com_nml_ck(p, com, &cw));
            p->pl_sw_new |= KEY_FORWARD;
            CHECK(!com_nml_ck(p, com, &cw));
            p->pl_sw_old = p->pl_sw_new;
            p->pl_sw_new = KEY_FORWARD | (pair ^ old);
            CHECK(com_nml_ck(p, com, &cw) == (before == 0));
        }
    }
}

static void variable_counter(int side, const TeamDraft *draft, Uint16 button,
                             int defeated, int recipient)
{
    reset_match(side, draft, &shotos);
    PLAYER_WORK *point = team_member(side, 0);
    point->act_st = N_GUARD;
    point->guard_timer = 6;
    if (defeated) {
        team_member(side, defeated)->vital_new = 0;
        team_member(side, defeated)->ko_flag = 1;
    }
    CHECK(!motion_frame(point, KEY_BACK, pl_vcounter_ck));
    CHECK(!motion_frame(point, KEY_DOWN | KEY_BACK, pl_vcounter_ck));
    CHECK(motion_frame(point, KEY_DOWN | button, pl_vcounter_ck) == (recipient != 0));
    CHECK(point->partner_no == recipient);
    if (recipient)
        CHECK(point->act_st == N_CHANGE && point->change_type == 4);
}

static void counter_cooldown(int side)
{
    reset_match(side, &specials, &shotos);
    PLAYER_WORK *point = team_member(side, 0);
    point->act_st = N_GUARD;
    point->guard_timer = 6;
    team_member(side, 1)->vital_red_wait = 10;
    CHECK(!motion_frame(point, KEY_BACK, pl_vcounter_ck));
    CHECK(!motion_frame(point, KEY_DOWN | KEY_BACK, pl_vcounter_ck));
    CHECK(!motion_frame(point, KEY_DOWN | KEY_A2, pl_vcounter_ck));
    CHECK(!point->partner_no && point->act_st == N_GUARD);
}

static void team_hyper(int side, const TeamDraft *draft, int recipient_count)
{
    reset_match(side, draft, &shotos);
    PLAYER_WORK *point = team_member(side, 0);
    for (int i = recipient_count; i < 3; ++i)
        team_member(side, i)->vital_new = 0;
    point->pl_new_lvbt = KEY_ASSIST;
    CHECK(pl_v_combi_ck(point));
    CHECK(point->change_req == 4 && point->v_combi_cnt == recipient_count);
    CHECK(point->hyper_team_bit == (1 << recipient_count) - 1);
}

static int delay_command(PLAYER_WORK *reserve)
{
    return reserve->pl_sw_new == (KEY_FORWARD | KEY_LIGHT);
}

static void delayed_hyper(int side, const TeamDraft *draft, int recipient)
{
    typedef void (*PlayerRoutine)(PLAYER_WORK *);
    PlayerRoutine routine[TBL_DELAY_CK + 1] = {0};
    routine[TBL_DELAY_CK] = (PlayerRoutine)delay_command;
    reset_match(side, draft, &shotos);
    PLAYER_WORK *point = team_member(side, 0);
    point->act_st = N_SUPER;
    point->pl_sw_new = KEY_FORWARD | KEY_LIGHT;
    team_member(side, 1)->pl_tbl = routine;
    if (!recipient)
        team_member(side, 1)->vital_new = 0;
    pl_delay_hyper_ck(point);
    CHECK(point->partner_no == recipient);
    CHECK(point->change_req == (recipient ? 6 : 0));
    team_member(side, 1)->pl_tbl = NULL;
}

static void snapback(int side, const TeamDraft *opponent, Uint16 button,
                     int preference, int recipient)
{
    reset_match(side, &shotos, opponent);
    PLAYER_WORK *point = team_member(side, 0);
    point->pl_sw_new = KEY_DOWN;
    CHECK(!pl_snapback_ck(point));
    point->pl_sw_old = point->pl_sw_new;
    point->pl_sw_new = KEY_DOWN | KEY_FORWARD;
    CHECK(!pl_snapback_ck(point));
    point->pl_sw_old = point->pl_sw_new;
    point->pl_sw_new = KEY_FORWARD | button;
    CHECK(pl_snapback_ck(point));
    CHECK(point->atck_level == preference);

    PLAYER_WORK **opponents = vs_sys_work.team_w[side ^ 1];
    CHECK(team_replacement(opponents, point->atck_level) == recipient);
    if (recipient) {
        /* State can change after command selection and before the hit. */
        opponents[recipient]->vital_new = 0;
        CHECK(team_replacement(opponents, point->atck_level) == (recipient ^ 3));
        opponents[recipient ^ 3]->vital_new = 0;
        CHECK(!team_replacement(opponents, point->atck_level));
    }
}

int main(void)
{
    for (int side = 0; side < 2; ++side) {
        unrestricted_calls(side);
        reordered_calls(side);
        unavailable_reserve(side);
        original_calls(side);
        tags(side);
        hyper_pair(side);
        variable_counter(side, &specials, KEY_A1, 0, 1);
        variable_counter(side, &specials, KEY_A2, 0, 2);
        variable_counter(side, &specials, KEY_A1, 1, 2);
        counter_cooldown(side);
        team_hyper(side, &specials, 3);
        team_hyper(side, &specials, 2);
        team_hyper(side, &shotos, 1);
        delayed_hyper(side, &specials, 1);
        delayed_hyper(side, &shotos, 0);
        snapback(side, &specials, KEY_A1, 1, 1);
        snapback(side, &specials, KEY_A2, 2, 2);

    }
    return failures != 0;
}
