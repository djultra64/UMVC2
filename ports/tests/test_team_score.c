/* Exercise the game's KO, timeout and PERFECT branches, including the CPU bonus.
   No renderer or disc assets are needed. */
#include <stdio.h>
#include "vs_sys.c"

SYSTEM_WORK SystemWork;
SYSTEM_WORK *Sys = &SystemWork;
VS_SYS_WORK vs_sys_work;
VS_SYS_WORK *vs_sys_w = &vs_sys_work;
PLAYER_WORK pl_work[6];

static int message, failures;
#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "L%d: %s, sizes %d vs %d, winner %d\n", __LINE__, #expr, \
            team_size(0), team_size(1), vs_sys_work.winner_id); ++failures; } } while (0)

void vs_res_set(int no) { message = no; }
void s3l_fade_out_set(Uint8 speed) { (void)speed; }
void combo_reset(PLAYER_WORK *w) { (void)w; }

static void setup(int rule)
{
    memset(&SystemWork, 0, sizeof SystemWork);
    memset(&vs_sys_work, 0, sizeof vs_sys_work);
    memset(pl_work, 0, sizeof pl_work);
    session_begin(HOME_VERSUS, rule);
    vs_sys_work.winner_id = -2;
    for (int i = 0; i < 6; ++i) {
        PLAYER_WORK *p = &pl_work[i];
        p->pl_no = i & 1;
        p->work_no = i;
        p->team_no = i / 2;
        p->vital_new = 72;
        vs_sys_work.team_w[p->pl_no][p->team_no] = p;
    }
}

static void timeout(int winner)
{
    vs_sys_work.time_over = 0;
    time_over_ck(vs_sys_w);
    CHECK(vs_sys_work.time_over == 1 && vs_sys_work.winner_id == winner);
}

static void check_winner(int side, int perfect)
{
    PLAYER_WORK *point = &pl_work[side];
    vs_sys_work.winner_id = side;
    vs_sys_work.vs_timer = 1;
    message = -1;
    vs_move_win(vs_sys_w);
    CHECK(message == (perfect ? 3 : 0x83));
    point->cpu_flag = 1;
    point->cpu_level_pts = 0;
    cpu_level_perfect();
    CHECK(point->cpu_level_pts == (perfect ? 80 : 0));
    point->cpu_flag = 0;
}

static void trio_result(void)
{
    setup(RULE_ULTIMATE);
    CHECK(!ko_ck(vs_sys_w));
    timeout(-1);
    for (int side = 0; side < 2; ++side) {
        pl_work[side].vital_new++;
        timeout(side);
        pl_work[side].vital_new -= 2;
        timeout(side ^ 1);
        pl_work[side].vital_new++;
    }
    for (int side = 0; side < 2; ++side) {
        for (int slot = 0; slot < team_size(side); ++slot)
            pl_work[slot * 2 + side].vital_new = 144;
        check_winner(side, 1);
        --pl_work[side].vital_new;
        check_winner(side, 0);
        ++pl_work[side].vital_new;
        pl_work[side].ko_flag = 255;
        check_winner(side, 0);
        pl_work[side].ko_flag = 0;
    }
    for (int side = 0; side < 2; ++side) {
        for (int slot = 0; slot < team_size(side); ++slot) {
            PLAYER_WORK *p = &pl_work[slot * 2 + side];
            p->vital_new = 0;
            if (slot + 1 < team_size(side)) CHECK(!ko_ck(vs_sys_w));
        }
        CHECK(ko_ck(vs_sys_w) && vs_sys_work.winner_id == (side ^ 1));
        for (int slot = 0; slot < team_size(side); ++slot)
            pl_work[slot * 2 + side].vital_new = 144;
    }
    for (int i = 0; i < 6; ++i)
        if (team_has_slot(i & 1, i / 2)) pl_work[i].ko_flag = 255;
    CHECK(ko_ck(vs_sys_w) && vs_sys_work.winner_id == -1);
}

int main(void)
{
    trio_result();
    for (int rule = RULE_ORIGINAL; rule <= RULE_JWONG; ++rule) {
        setup(rule);
        ++pl_work[4].vital_new;
        timeout(0);
        Sys->one_char = 1;
        vs_sys_work.one_char_no[0] = 2;
        vs_sys_work.one_char_no[1] = 1;
        ++pl_work[1].vital_new;
        timeout(1);
    }
    setup(RULE_ULTIMATE);
    session_set_boss(1);
    pl_work[4].vital_new = 0;
    Sys->boss_flag = 1;
    vs_sys_work.game_mode = 8;
    pl_work[1].cpu_flag = 1;
    pl_work[1].pl_type = PL_ABYSS1;
    timeout(1); /* Native totals and phase-two exception. */
    pl_work[1].pl_type = PL_ABYSS2;
    timeout(0);
    return failures != 0;
}
