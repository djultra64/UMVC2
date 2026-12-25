/* Exercise the native opponent installation on either Arcade side. */
#include <stdio.h>
#include "player.h"
#include "select.h"
#include "team_cpu.h"
#include "team_match.h"
#include "team_rules.h"
#include "team_roster.h"
#include "stage_mods.h"

#define CHECK(e) do { if (!(e)) { fprintf(stderr, "%d: %s\n", __LINE__, #e); return 1; } } while (0)

SYSTEM_WORK SystemWork;
SYSTEM_WORK *Sys = &SystemWork;
PLAYER_WORK pl_work[6];
SEL_WORK sel_w;
Uint8 stage_no;
Sint16 net_win_cnt, net_vs_win_cnt, net_win_add, net_vs_win_add;
extern void sel_cpu_team_set(Sint8 side);
extern void stage_decide(void);
static uint32_t seed;
static int uses;

void host_return_rules(void) { ++uses; } /* Unexpected abort. */
/* Three imported stages, of which the second is the training room. */
static int imported;
int host_stage_count(void) { return imported; }
int host_stage_draw_count(void) { return imported ? imported - 1 : 0; }
int host_stage_draw(int n) { return n ? n + 2 : 1; }
int host_stage_force(void) { return -1; }

Sint32 nlRand(void) {
    seed = seed * UINT32_C(1103515245) + UINT32_C(12345);
    return (Sint32)(seed >> 1);
}

void pl_cnt_up(Uint8 fighter) {
    (void)fighter;
    ++uses;
}

static int ladder(int rule, int cpu, unsigned first) {
    const int human = cpu ^ 1;
    PLAYER_WORK *player = &pl_work[human];
    memset(pl_work, 0, sizeof pl_work);
    memset(&sel_w, 0, sizeof sel_w);
    player->pl_index = human;
    sel_w.char_open[human][0] = 0x00ffff77;
    sel_w.char_open[human][1] = 0x02000004;
    Sys->home_mode = HOME_ARCADE;
    Sys->new_side = 1 << human;
    Sys->play_side = 0;
    session_begin(HOME_ARCADE, rule);
    TeamLineup *lineup = session_lineup(cpu);
    TeamLineup *kept = session_lineup(human);
    kept->count = 3;
    kept->calls = 7;
    for (int encounter = 0; encounter < 7; ++encounter) {
        Sys->stage_cnt = encounter;
        stage_decide();
        CHECK(stage_no != 8 && !Sys->boss_flag);
        seed = first + encounter;
        sel_cpu_team_set(cpu);
        CHECK(lineup->count == 3 && team_size(cpu) == 3);
        CHECK(kept->count == 3 && kept->calls == 7);
        CHECK(!uses);
        TeamLineup before = *lineup;
        *lineup = (TeamLineup){ .count = 1 };  /* Stale lineup before retry on the same side. */
        seed = first + encounter;
        sel_cpu_team_set(cpu);
        CHECK(!__builtin_memcmp(lineup, &before, sizeof before));
        TeamDraft draft = { .count = 3 };
        for (int i = 0; i < 3; ++i) {
            PLAYER_WORK *p = &pl_work[cpu + 2*i];
            TeamPick pick = lineup->member[i];
            CHECK(team_fighter(pick.id));
            CHECK(p->team_order == i && p->load_type == pick.id && p->pl_type == pick.id);
            CHECK(p->pl_personal == pick.type && p->load_color == pick.color);
            draft.picks[i] = pick;
            uint32_t bit = 1u << (pick.id & 31);
            CHECK(!(player->beat_flag[pick.id >> 5] & bit));
            player->beat_flag[pick.id >> 5] |= bit;
        }
        TeamVerdict v = team_evaluate(rule, &draft);
        CHECK(v.can_finish && v.calls == lineup->calls);
    }
    for (int retry = 0; retry < 2; ++retry) {
        Sys->stage_cnt = 7;
        stage_decide();
        CHECK(stage_no == 8 && Sys->boss_flag);
        sel_cpu_team_set(cpu);
        CHECK(lineup->count == 0 && !lineup->calls && team_size(cpu) == 3);
        CHECK(kept->count == 3 && kept->calls == 7);
        for (int slot = 0; slot < 3; ++slot) {
            PLAYER_WORK *p = &pl_work[cpu + 2*slot];
            CHECK(team_has_slot(cpu, slot) && p->load_type == PL_ABYSS1 + slot && p->pl_type == p->load_type);
            CHECK(!team_fighter(p->load_type));
        }
    }
    return 0;
}

/* Ultimate leaves the opponent to the game: the same seed gives the same team as Original. */
static int native_teams(int cpu, unsigned first) {
    uint8_t teams[2][8][3][3];
    const int human = cpu ^ 1;
    for (int pass = 0; pass < 2; ++pass) {
        int rule = pass ? RULE_ULTIMATE : RULE_ORIGINAL;
        memset(pl_work, 0, sizeof pl_work);
        memset(&sel_w, 0, sizeof sel_w);
        pl_work[human].pl_index = human;
        sel_w.char_open[human][0] = 0xf8ffffff;
        sel_w.char_open[human][1] = 0x07ffffff;
        session_begin(HOME_ARCADE, rule);
        seed = first;
        for (int encounter = 0; encounter < 8; ++encounter) {
            Sys->stage_cnt = encounter;
            sel_cpu_team_set(cpu);
            CHECK(!session_lineup(cpu)->count && team_size(cpu) == 3 && sel_w.pick_flag[cpu] == 0x77);
            for (int slot = 0; slot < 3; ++slot) {
                PLAYER_WORK *p = &pl_work[cpu + 2*slot];
                teams[pass][encounter][slot][0] = p->load_type;
                teams[pass][encounter][slot][1] = p->pl_personal;
                teams[pass][encounter][slot][2] = p->load_color;
                for (int j = 0; j < slot; ++j) CHECK(teams[pass][encounter][j][0] != p->load_type);
                if (encounter < 7) pl_work[human].beat_flag[p->load_type >> 5] |= 1u << (p->load_type & 31);
            }
        }
    }
    CHECK(!__builtin_memcmp(teams[0], teams[1], sizeof teams[0]));
    return 0;
}

/* Arcade draws every imported stage but the training room; Training stays on the one chosen. */
static int stage_draw(void) {
    extern int stage_mod_id, training_stage_no, training_stage_mod;
    int seen[4] = {0};
    imported = 3;
    for (int rule = RULE_ORIGINAL; rule <= RULE_ULTIMATE; rule += RULE_ULTIMATE) {
        session_begin(HOME_ARCADE, rule);
        Sys->home_mode = HOME_ARCADE;
        for (int i = 0; i < 4000; ++i) {
            Sys->stage_cnt = i % 7;
            stage_decide();
            CHECK(stage_mod_id >= 0 && stage_mod_id <= 3 && (stage_no != 11 || stage_mod_id));
            ++seen[stage_mod_id];
        }
        Sys->stage_cnt = 7;
        stage_decide();
        CHECK(stage_no == 8 && !stage_mod_id);
    }
    CHECK(seen[0] && seen[1] && !seen[2] && seen[3]);
    Sys->home_mode = HOME_TRAINING;
    stage_decide();
    CHECK(stage_no == 11 && !stage_mod_id);
    training_stage_no = STAGE_MOD_BASE;
    training_stage_mod = 2;
    stage_decide();
    CHECK(stage_no == STAGE_MOD_BASE && stage_mod_id == 2);
    imported = 0;
    return 0;
}

int main(void) {
    for (int side = 0; side < 2; ++side) {
        for (unsigned i = 0; i < 64; ++i) {
            CHECK(!native_teams(side, i * 173u));
            CHECK(!ladder(RULE_JWONG, side, i * 173u));
        }
    }
    /* In a single session either player may become the new incumbent.
       Rebuild only the opponent now assigned to the CPU. */
    CHECK(!stage_draw());
    session_begin(HOME_ARCADE, RULE_JWONG);
    for (int step = 0; step < 6; ++step) {
        int side = step & 1;
        TeamLineup before = *session_lineup(side ^ 1);
        Sys->stage_cnt = step;
        sel_cpu_team_set(side);
        CHECK(session_lineup(side)->count == 3);
        CHECK(!__builtin_memcmp(&before, session_lineup(side ^ 1), sizeof before));
    }
    return 0;
}
