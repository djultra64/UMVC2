/* Exercise the actual DC counters, rankings and per-fight awards against a private profile. */
#include <stdio.h>
#include "player.h"
#include "vms.h"
#include "port_session.h"
#include "port_secret.h"
#include "port_profile.h"

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "%d: %s\n", __LINE__, #expr); return 1; } } while (0)

SYSTEM_WORK SystemWork, *Sys = &SystemWork;
SECRET_WORK CS_Secret_Work;
VMS_WORK vms_work;
PLAYER_WORK pl_work[6];
RANK_DATA rank_score[21], rank_win[21], rank_sa[21];
extern PLAY_CNT play_cnt;
extern void soft_reset_point(int trans);
extern void d_point_get(void);
extern void v_point_get(void);

/* Exercise the actual settlement code with a retryable, private save target. */
static unsigned saves;
int __wrap_vms_profile_save(int deferred) {
    if (!deferred) ++saves;
    return 0; /* fail the write, then make sure retries cannot pay twice */
}

static int awards(void) {
    int mode, rule, i;
    for (mode = HOME_ARCADE; mode <= HOME_RECORDS; ++mode) {
        for (rule = RULE_ORIGINAL; rule <= RULE_ULTIMATE; ++rule) {
            int earns = (mode == HOME_ARCADE || mode == HOME_VERSUS) && rule != RULE_JWONG;
            Sys->home_mode = mode;
            Sys->play_side = 3;
            session_begin(mode, rule);
            CS_Secret_Work.d_pts = 9990;
            CS_Secret_Work.vm_exp = 99;
            CS_Secret_Work.vm_level = 1;
            CS_Secret_Work.v_pts = 0;
            secret_bank = secret_read(0, 0, 0);
            saves = 0;
            d_point_add(200); /* two players starting */
            session_resume(mode);
            d_point_add(100); /* continue */
            soft_reset_point(0);
            CHECK(!vms_work.d_point);
            for (i = 0; i < 60; ++i) session_fight_tick();
            vms_profile_fight(0); /* defeat or draw */
            CHECK(secret_total(&CS_Secret_Work, secret_bank) == (earns ? 10004 : 9990));
            CHECK(saves == (unsigned)earns);
            session_resume(mode);
            for (i = 0; i < 60; ++i) session_fight_tick();
            vms_profile_fight(1);
            vms_profile_fight(1);
            CHECK(saves == 2u * earns);
            CHECK(session_points() == (earns ? 328 : 0));
            session_finish();
            session_finish();
            d_point_add(100);
            vms_work.d_point = 73;
            d_point_get();
            v_point_get();
            d_point_get();
            v_point_get();
            CHECK(!vms_work.d_point && !vms_work.v_point);
            CHECK(secret_total(&CS_Secret_Work, secret_bank) == (earns ? 10318 : 9990));
            CHECK(!CS_Secret_Work.v_pts);
            CHECK(CS_Secret_Work.vm_level == (earns ? 2 : 1));
            CHECK(CS_Secret_Work.vm_exp == (earns ? 31 : 99));
            CHECK(!secret_bank.fighters);
        }
    }
    return 0;
}

static int records(void) {
    int mode, rule, side;
    for (mode = HOME_ARCADE; mode <= HOME_TRAINING; ++mode) {
        for (rule = RULE_ORIGINAL; rule <= RULE_ULTIMATE; ++rule) {
            PLAY_CNT before = play_cnt;
            int original = rule == RULE_ORIGINAL;
            Sys->home_mode = mode;
            session_begin(mode, rule);
            mode_cnt_up();
            for (side = 0; side < 2; ++side) {
                PLAYER_WORK *p = &pl_work[side];
                p->pl_index = side;
                p->score_rank = p->win_rank = 20;
                p->old_score = 100001 + side;
                p->win_max = 7 + side;
                pl_cnt_up(side);
                memset(rank_score, 0, sizeof rank_score);
                memset(rank_win, 0, sizeof rank_win);
                rank_entry(p);
                vs_rank_entry(p);
                CHECK(p->score_rank == (original ? 0 : 20) && p->win_rank == (original ? 0 : 20));
                CHECK(rank_score[0].score == (original ? p->old_score : 0));
                CHECK(rank_win[0].win_max == (original ? p->win_max : 0));
            }
            if (!original) CHECK(!__builtin_memcmp(&before, &play_cnt, sizeof before));
        }
    }
    CHECK(play_cnt.ac_mode_cnt == 1 && play_cnt.vs_mode_cnt == 1 && play_cnt.tr_mode_cnt == 1);
    CHECK(play_cnt.ac_pl[0] == 1 && play_cnt.vs_pl[1] == 1 && play_cnt.tr_pl[0] == 1);
    Sys->home_mode = HOME_SCORE;
    session_begin(HOME_SCORE, RULE_ORIGINAL);
    mode_cnt_up();
    pl_work[0].score_rank = 20;
    rank_entry(&pl_work[0]);
    CHECK(play_cnt.sa_mode_cnt == 1 && rank_sa[0].score == 100001);
    return 0;
}

int main(void) {
    return awards() || records();
}
