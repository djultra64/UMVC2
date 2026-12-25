/* The guide's reference series, using the real Dreamcast damage calculator and
   tables. No fixture ever modifies the shared defense, box or attack tables. */
#include <stdio.h>
#include <stdlib.h>
#include "pl_dmg.c"
#include "hit_dt17.c"
#include "hit_dt38.c"
#include "pl28_def.h"
#include "maki_moves.h"

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __func__, __LINE__, #x); exit(1); } } while (0)

PLAYER_WORK pl_work[6];
VS_SYS_WORK vs_sys_work;
VS_SYS_WORK *vs_sys_w = &vs_sys_work;
SYSTEM_WORK SystemWork;
SYSTEM_WORK *Sys = &SystemWork;
SCR_WORK scr_work;
WORK_BUFF Global_work[WORK_MAX];
static Sint16 meter[2];
static Sint8 levels[2];
/* Landing commands have a separate native fixture. */
const UltimateLandingMove pl10_landing_move = {0}, pl2d_landing_move = {0};
void pl_se_req(PLAYER_WORK *p, Uint8 sound) { (void)p; (void)sound; }
void scr_excep_x_clr(void) { scr_work.x_mode = 0; }

static void reset(int rule)
{
    memset(pl_work, 0, sizeof pl_work);
    memset(&vs_sys_work, 0, sizeof vs_sys_work);
    memset(&scr_work, 0, sizeof scr_work);
    memset(Global_work, 0, sizeof Global_work);
    vs_sys_work.vs_st = VS_FIGHT;
    Sys->play_side = 3;
    Sys->damage_level = 1;
    meter[0] = meter[1] = 0;
    levels[0] = levels[1] = 1;
    for (int i = 0; i < 6; ++i) {
        PLAYER_WORK *w = &pl_work[i];
        w->be_flag = 1;
        w->team_no = i / 2;
        w->pl_no = i & 1;
        w->work_no = i;
        w->target_w = &pl_work[w->pl_no ^ 1];
        w->vital_new = w->vital_red = 144;
        w->handicap = 2;
        w->gauge = &meter[w->pl_no];
        w->gauge_level = &levels[w->pl_no];
        w->routine_0 = PL_FIGHT;
        w->act_st = N_STAND;
        vs_sys_work.team_w[w->pl_no][w->team_no] = w;
    }
    session_begin(HOME_VERSUS, rule);
    ultimate_round();
    CHECK(ultimate_active() == (rule == RULE_ULTIMATE));
}

static void move(PLAYER_WORK *p, Uint8 act)
{
    p->old_act_st = p->act_st;
    p->act_st = act;
    if (ultimate_active()) ultimate_action(p, act);
}

static void reference_damage(void)
{
    static const int base[] = {4, 8, 12, 16, 18, 22, 24, 32};
    /* First column is incoming factor, then hits to KO for each base in order. */
    static const int rows[][9] = {
        {24, 63,29,19,14,13,10,9,7}, {26, 54,27,18,13,12,10,9,6},
        {28, 54,24,17,12,11,9,8,6},  {30, 54,24,15,11,10,8,8,6},
        {32, 42,20,14,10,9,8,7,5},   {34, 42,20,14,10,9,7,7,5},
        {36, 42,19,13,9,8,7,6,5},    {38, 42,18,12,9,8,6,6,5},
        {40, 34,17,11,8,8,6,6,4},    {44, 32,15,10,8,7,6,5,4}
    };
    int series = 0, changed = 0, parity = 0;
    for (int id = 0; id <= PL_SERVBOT; ++id) {
        if (id >= PL_ABYSS1 && id <= PL_ABYSS3) continue;
        int original = def_rate_tbl[id];
        int expected = id == PL_SENTINEL ? 26 : original > 38 ? 38 : original;
        CHECK(ultimate_defense(id, original) == expected);
        changed += expected != original;
        for (int u = 0; u <= 1; ++u) {
            reset(u ? RULE_ULTIMATE : RULE_ORIGINAL);
            PLAYER_WORK *a = &pl_work[0], *v = &pl_work[1];
            v->pl_type = id;
            int row = 0;
            while (row < 10 && rows[row][0] != (u ? expected : original)) ++row;
            CHECK(row < 10);
            for (int b = 0; b < 8; ++b) {
                int hits = 0;
                HIT_DATA hd = {0};
                if (b == 4 || b == 5) hd = hit_dt_38[0x4e];
                hd.damage = base[b];
                v->vital_new = 144;
                while (v->vital_new > 0 && hits < 145) {
                    v->dm_hit_cnt = 0;
                    combo_hit2(v, a, &hd);
                    CHECK(v->dm_hit_cnt == 1);
                    v->vital_new -= dm_calc(v, a, &hd, hd.damage);
                    ++hits;
                }
                CHECK(hits == rows[row][b + 1]);
                ++series;
            }
            CHECK(def_rate_tbl[id] == original);
        }
        for (int side = 0; side < 2; ++side) {
            reset(RULE_ULTIMATE);
            PLAYER_WORK *a = &pl_work[side], *v = a->target_w;
            HIT_DATA hd = {0};
            hd.damage = 16;
            v->pl_type = id;
            v->dm_hit_cnt = 1;
            for (int cpu = 0; cpu < 4; ++cpu) {
                a->cpu_flag = cpu & 1;
                v->cpu_flag = cpu >> 1;
                for (int i = 0; i < 32; ++i) {
                    vs_sys_w->cpu_level = i;
                    CHECK(dm_calc(v, a, &hd, hd.damage) == expected / 2);
                    ++parity;
                }
            }
        }
    }
    CHECK(changed == 9 && series == 896 && parity == 14336);
    printf("%d KO series, %d human/CPU comparisons, %d defense changes\n", series, parity, changed);
    for (int boss = 0; boss <= 3; ++boss) {
        reset(boss ? RULE_ULTIMATE : RULE_ORIGINAL);
        PLAYER_WORK *a = &pl_work[0], *v = &pl_work[1];
        HIT_DATA hd = {0};
        if (boss) pl_work[5].load_type = PL_ABYSS1 + boss - 1;
        ultimate_round();
        CHECK(!ultimate_active());
        v->dm_hit_cnt = 1;
        for (int i = 0; i < 32; ++i) {
            vs_sys_w->cpu_level = i;
            a->cpu_flag = 1;
            v->cpu_flag = 0;
            CHECK(dm_calc(v, a, &hd, 16) == cpu_atck_rate_tbl[i] / 2);
            a->cpu_flag = 0;
            v->cpu_flag = 1;
            CHECK(dm_calc(v, a, &hd, 16) == cpu_def_rate_tbl[i] / 2);
        }
    }
}

static void startup(int side)
{
    for (int fighter = 0; fighter <= PL_SERVBOT; ++fighter) {
        if (fighter >= PL_ABYSS1 && fighter <= PL_ABYSS3) continue;
        for (int u = 0; u <= 1; ++u) {
            reset(u ? RULE_ULTIMATE : RULE_ORIGINAL);
            PLAYER_WORK *a = &pl_work[side], *v = a->target_w;
            int eligible = u && (fighter == PL_STORM || fighter == PL_RUBY_HEART);
            a->pl_type = fighter;
            move(a, N_SJUMP);
            a->pl_stance = STANCE_AIR;
            a->nml_level = 2;
            for (int n = 0; n < 3; ++n) {
                move(a, N_NML_ATCK);
                pl_atck_gauge_add(a);
                CHECK(a->gauge_no == 8);
                if (!n) CHECK(meter[side] == 8);
            }
            CHECK(meter[side] == (eligible ? 16 : 24));
            if (!eligible) continue;
            ultimate_contact(&pl_work[(side ^ 1) + 2], a);
            ultimate_contact(v, a);
            CHECK(meter[side] == 20);
            /* Flight is still part of this jump. Projectiles cannot release a reserve. */
            move(a, N_FLY);
            move(a, N_NML_ATCK);
            pl_atck_gauge_add(a);
            PLAYER_WORK *shot = (PLAYER_WORK *)Global_work;
            shot->chain_no = CHAIN_SHL;
            shot->work_no = a->work_no;
            shot->pl_no = side;
            ultimate_contact(v, shot);
            CHECK(meter[side] == 24);
            ultimate_contact(v, a);
            CHECK(meter[side] == 28);
            /* Both normal startup awards and both remainders cap at five bars. */
            meter[side] = 142;
            levels[side] = 4;
            move(a, N_NML_ATCK);
            pl_atck_gauge_add(a);
            ultimate_contact(v, a);
            CHECK(levels[side] == 5 && !meter[side]);
            levels[side] = 1;
            move(a, N_LAND);
            move(a, N_SJUMP);
            for (int k = 0; k < 3; ++k) {
                move(a, N_NML_ATCK);
                pl_atck_gauge_add(a);
                if (k) ultimate_contact(v, a);
            }
            CHECK(meter[side] == 24);
            move(a, N_DAMAGE);
            move(a, N_NML_ATCK);
            pl_atck_gauge_add(a);
            CHECK(meter[side] == 32);
        }
    }
}

static void beams(int side)
{
    static const int totals[3][2] = {{31,21}, {14,11}, {10,10}};
    for (int h = 0; h < 3; ++h) {
        reset(RULE_ULTIMATE);
        PLAYER_WORK *a = &pl_work[side], *v = a->target_w;
        a->pl_type = PL_CABLE;
        a->pl_stance = STANCE_AIR;
        v->dm_at_w = a;
        for (int k = 0; k < 4; ++k) {
            move(a, N_SUPER);
            v->vital_new = 144;
            int total = 0;
            for (int i = 0; i < 16; ++i) {
                PLAYER_WORK *s = (PLAYER_WORK *)&Global_work[i];
                s->chain_no = CHAIN_SHL;
                s->ef_no = 0x1703;
                s->master_w = a;
                s->pl_no = a->pl_no;
                s->work_no = a->work_no;
                ultimate_spawn(s);
                ultimate_beam(s, a);
                if (i >= 10) continue;
                v->dm_atck_no = i % 5 == 4 ? 0x3a : 0x39;
                HIT_DATA *hd = &hit_dt_17[v->dm_atck_no];
                v->dm_hit_cnt = 1 + h * 10 + i;
                int dmg = ultimate_base_damage(v, s, hd->damage);
                CHECK(dmg == hd->damage - (k >= 2));
                dmg = dm_calc(v, a, hd, dmg);
                total += dmg;
                v->vital_new -= dmg;
            }
            CHECK(total == totals[h][k >= 2]);
        }
        PLAYER_WORK *s = (PLAYER_WORK *)Global_work;
        PLAYER_WORK *partner = &pl_work[(side ^ 1) + 2];
        partner->dm_at_w = a;
        partner->dm_atck_no = 0x39;
        CHECK(ultimate_base_damage(partner, s, 5) == 5);
        /* A pause cannot reset a forced sequence. A live defensive step does. */
        vs_sys_work.game_stop = 1;
        ultimate_tick(); ultimate_step(v);
        CHECK(ultimate_base_damage(v, s, 5) == 4);
        vs_sys_work.game_stop = 0;
        ultimate_tick(); ultimate_step(v);
        CHECK(ultimate_base_damage(v, s, 5) == 5);
        ultimate_spawn(s); /* slot reused for a grounded beam */
        a->pl_stance = STANCE_STAND;
        ultimate_beam(s, a);
        CHECK(ultimate_base_damage(v, s, 5) == 5);
    }
}

static void charge(int side)
{
    reset(RULE_ULTIMATE);
    PLAYER_WORK *a = &pl_work[side], *v = a->target_w;
    PLAYER_WORK *partner = &pl_work[(side ^ 1) + 2], *last = &pl_work[(side ^ 1) + 4];
    HIT_DATA hd = {0};
    a->pl_type = PL_JUGGERNAUT;
    ultimate_power_up(a);
    ultimate_power_up(a);
    ultimate_depart(a);
    CHECK(ultimate_charged(a));
    v->hit_box_no = partner->hit_box_no = last->hit_box_no = 1;
    v->dm_hit_w = partner->dm_hit_w = last->dm_hit_w = a;
    v->team_no = 2;
    partner->team_no = 1;
    last->team_no = 0;
    ultimate_prioritize();
    CHECK(!ultimate_hit_power(a, v) && !ultimate_hit_power(a, partner));
    CHECK(dm_calc(last, a, &hd, 16) == 24);
    CHECK(!ultimate_charged(a) && dm_calc(last, a, &hd, 16) == 16);
    ultimate_power_up(a);
    last->hit_box_no = 0;
    ultimate_prioritize();
    CHECK(!ultimate_hit_power(a, v) && ultimate_hit_power(a, partner) == 48);
    CHECK(!ultimate_charged(a));
    ultimate_power_up(a);
    ultimate_capture(a, last);
    last->catch_w = a;
    last->routine_1 = PL_CAUGHT;
    CHECK(!ultimate_charged(a));
    CHECK(dm_calc(last, a, &hd, 16) == 24 && dm_calc(last, a, &hd, 16) == 16);
    ultimate_power_up(a);
    a->ko_flag = 1;
    ultimate_tick();
    CHECK(!ultimate_charged(a));
}

static void boxes(int side)
{
    static FRAME_BOX frames[128];
    reset(RULE_ULTIMATE);
    PLAYER_WORK *a = &pl_work[side], *v = a->target_w;
    a->frame_box_tbl = frames;
    a->pl_type = PL_CAPTAIN_COMMANDO;
    a->team_no = 1;
    a->team_type = 8;
    a->pl_personal = 1;
    v->dm_at_w = a;
    v->dm_atck_no = 0x4e;
    CHECK(ultimate_base_damage(v, a, 22) == 18);
    a->team_type = 3;
    CHECK(ultimate_base_damage(v, a, 22) == 22);
    a->team_type = 8;
    a->pl_type = PL_CHARLIE;
    a->atck_no = 0x35;
    a->frame_box = frames + 70;
    HIT_BOX b = {2, 15, -102, 25};
    ultimate_box(a, v, 92, &b);
    CHECK(b.y == -96 && b.h == 31 && b.x == 2 && b.w == 15);
    a->pl_type = PL_MARROW;
    a->atck_no = 0x31;
    a->frame_box = frames + 63;
    ultimate_box(a, v, 85, &b);
    CHECK(b.x == 0 && b.w == 17);
    a->team_no = a->team_type = 0;
    a->pl_type = PL_MAKI;
    for (int i = 0; i < 3; ++i) {
        a->atck_no = MK_AT_BODY + (i == 0 ? 56 : i == 1 ? 57 : 88);
        b = (HIT_BOX){-33, 29, -70, 10};
        ultimate_box(a, v, 1, &b);
        CHECK(b.y == -63 && b.h == 17 && b.x == -33 && b.w == 29);
    }
    a->atck_no = MK_AT_SNAP;
    b = (HIT_BOX){-72, 42, -62, 6};
    ultimate_box(a, v, 1, &b);
    CHECK(b.y == -57 && b.h == 11 && b.x == -72 && b.w == 42);
    a->atck_no = ATCK_STAND_HP;
    b = (HIT_BOX){-72, 42, -62, 6};
    ultimate_box(a, v, 1, &b);
    CHECK(b.y == -62 && b.h == 6);
    a->pl_type = PL_BB_HOOD;
    a->atck_no = ATCK_CROUCH_LP;
    a->frame_box = frames + 31;
    b = (HIT_BOX){-40,31,8,8};
    ultimate_box(a, v, 26, &b);
    CHECK(b.x == -42 && b.w == 33 && b.y == 8 && b.h == 8);
    a->pl_type = PL_ROLL;
    b = (HIT_BOX){-35,14,8,8};
    ultimate_box(a, v, 26, &b);
    CHECK(b.x == -38 && b.w == 17 && b.y == 8 && b.h == 8);
    a->pl_type = PL_RYU;
    move(a, N_NML_ATCK);
    ultimate_contact(v, a);
    ultimate_hit(v, a);
    move(a, N_SUPER);
    a->pl_sp_type = 11;
    a->atck_no = 0x59;
    a->frame_box = frames + 69;
    b = (HIT_BOX){-43,18,8,8};
    ultimate_box(a, &pl_work[v->work_no+2], 58, &b);
    CHECK(b.x == -43 && b.w == 18);
    ultimate_box(a, v, 58, &b);
    CHECK(b.x == -46 && b.w == 21);
    a->pl_type = PL_MORRIGAN;
    a->pl_stance = STANCE_AIR;
    a->nml_level = 1;
    move(a, N_NML_ATCK);
    ultimate_contact(v, a);
    ultimate_hit(v, a);
    move(a, N_SUPER);
    a->char_no.b.grp = Char_Super;
    a->char_no.b.no = 7;
    a->atck_no = 0x3b;
    a->frame_box = frames + 59;
    ultimate_box(a, v, 73, &b);
    CHECK(b.h == 12 && b.y == 8);
    a->pl_type = PL_KEN;
    a->pl_stance = STANCE_CROUCH;
    for (int medium = 0; medium < 2; ++medium) {
        move(a, N_DASH);
        move(a, N_NML_ATCK);
        a->atck_no = ATCK_CROUCH_LK;
        pl_atck_gauge_add(a);
        ultimate_contact(v, a);
        ultimate_hit(v, a);
        if (medium) {
            move(a, N_NML_ATCK);
            a->atck_no = ATCK_CROUCH_MK;
            pl_atck_gauge_add(a);
            ultimate_contact(v, a);
            ultimate_hit(v, a);
        }
        move(a, N_NML_ATCK);
        a->atck_no = ATCK_CROUCH_HP;
        pl_atck_gauge_add(a);
        a->frame_box = frames + 47;
        b = (HIT_BOX){-38,16,44,13};
        ultimate_box(a, v, 20, &b);
        CHECK(b.x == -41 && b.w == 19 && b.y == 44 && b.h == 13);
    }
}

static void timings(int side)
{
    for (int kind = 0; kind < 2; ++kind) for (int hits = 0; hits < 3; ++hits) {
        reset(RULE_ULTIMATE);
        PLAYER_WORK *a = &pl_work[side], *v = a->target_w;
        a->pl_type = kind ? PL_CHUN_LI : PL_CAPTAIN_AMERICA;
        for (int i = 0; i < 2; ++i) {
            move(a, N_NML_ATCK);
            a->nml_level = i;
            a->atck_level = 0;
            ultimate_contact(v, a);
            if (i < hits) ultimate_hit(v, a);
        }
        move(a, N_SUPER);
        a->cg_ctr = kind ? 2 : 3;
        ultimate_advance(a);
        ultimate_advance(a);
        CHECK(a->cg_ctr == (kind ? 2 : 3) - (hits == 2));
        a->cg_ctr = 4;
        ultimate_restore(a);
        ultimate_restore(a);
        CHECK(a->cg_ctr == 4 + (hits == 2));
    }
    reset(RULE_ULTIMATE);
    PLAYER_WORK *a = &pl_work[side], *v = a->target_w;
    v->dm_no = 20;
    ultimate_hit(v, a);
    CHECK(ultimate_curse_locked(v));
    v->routine_1 = PL_DAMAGE;
    ultimate_tick(); ultimate_step(v);
    CHECK(ultimate_curse_locked(v));
    v->routine_1 = PL_NORM;
    ultimate_tick(); ultimate_step(v);
    CHECK(!ultimate_curse_locked(v));
}

static void wall_exits(int side)
{
    static const int walls[] = {pl28_sp_strike, pl28_sp_escape, pl28_sp_explosion,
                                pl28_sp_explosion_f, pl28_sp_royal};
    static const int exits[] = {N_STAND, N_DAMAGE, N_CAUGHT};
    for (int i = 0; i < 5; ++i)
    for (int phase = 0; phase < 6; ++phase)
    for (int exit_id = 0; exit_id < 3; ++exit_id)
    for (int camera = 0; camera < 2; ++camera)
    for (int dir = -1; dir <= 1; dir += 2) {
        reset(RULE_ULTIMATE);
        PLAYER_WORK *a = &pl_work[side];
        a->pl_type = PL_GAMBIT;
        a->pl_sp_type = walls[i];
        move(a, i < 2 ? N_SPECIAL : N_SUPER);
        a->routine_2 = phase;
        scr_work.x_mode = 1;
        scr_work.excep_side = camera;
        a->wall_ng_timer = a->wall_wide_timer = 30;
        a->pos.x = dir * 1000;
        move(a, exits[exit_id]);
        if (walls[i] == pl28_sp_royal) {
            CHECK(scr_work.x_mode && a->wall_ng_timer == 30 && a->wall_wide_timer == 30);
            CHECK(a->pos.x == dir * 1000);
        } else {
            CHECK(scr_work.x_mode == (camera != side));
            CHECK(!a->wall_ng_timer && !a->wall_wide_timer);
            CHECK(a->pos.x == dir * 285);
        }
    }
}

int main(void)
{
    reference_damage();
    for (int side = 0; side < 2; ++side) {
        startup(side);
        beams(side);
        charge(side);
        boxes(side);
        timings(side);
        wall_exits(side);
    }
    ultimate_end();
    CHECK(!ultimate_active());
    puts("Ultimate combat and Original controls passed");
    return 0;
}
