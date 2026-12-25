/* Maki's engine bridge, with the real switch words and cancel rules. */
#include <stdio.h>
#include <stdlib.h>
#include "pl_com.c"
#include "maki_cpu.h"
#include "maki_input.h"

extern const FighterCpu maki_cpu;
SYSTEM_WORK SystemWork;
SYSTEM_WORK *Sys = &SystemWork;
VS_SYS_WORK vs_sys_work;
SCR_WORK scr_work;
OPTION_WORK option_w;

/* The command and confirm checks must never draw random numbers. */
Uint32 Rnd(void) { abort(); }

static PLAYER_WORK me, foe;
static Sint8 gauge;
static MakiInput in;

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d facing %d: %s\n", __func__, __LINE__, me.pl_dir, #x); exit(1); } } while (0)

/* As pl_sw_set: the stick arrives in screen terms. */
static void frame(int keys) {
    const int turn = KEY_LEFT | KEY_RIGHT;
    me.pl_sw_old = me.pl_new_lvbt;
    me.pl_new_lvbt = me.pl_sw_new = (Uint16)keys;
    me.pl_now_lvbt = me.pl_sw_now = (Uint16)(keys & ~me.pl_sw_old);
    if (me.pl_dir) {
        if (me.pl_sw_new & turn) me.pl_sw_new ^= turn;
        if (me.pl_sw_now & turn) me.pl_sw_now ^= turn;
        if (me.pl_sw_old & turn) me.pl_sw_old ^= turn;
    }
    maki_sample(&me, &in);
}
static int screen(int dir) {     /* numpad, relative to the rival */
    int x = (dir - 1) % 3 - 1, y = (dir - 1) / 3 - 1;
    int ahead = me.pl_dir ? KEY_RIGHT : KEY_LEFT, behind = me.pl_dir ? KEY_LEFT : KEY_RIGHT;
    return (x > 0 ? ahead : x < 0 ? behind : 0) | (y > 0 ? KEY_UP : y < 0 ? KEY_DOWN : 0);
}
static void reset(int dir) {
    memset(&me, 0, sizeof me);
    memset(&foe, 0, sizeof foe);
    memset(&in, 0, sizeof in);
    me.pl_type = PL_MAKI;
    me.pl_dir = (Sint8)dir;
    me.target_w = &foe;
    me.gauge_level = &gauge;
    me.vital_new = foe.vital_new = 144;
    me.routine_1 = foe.routine_1 = PL_NORM;
    me.pl_stance = foe.pl_stance = STANCE_STAND;
    me.act_st = N_STAND;
    gauge = 3;
    scr_work.stage_top = 2000.0f;
}
static void airborne(PLAYER_WORK *w, Float y) {
    w->pl_stance = STANCE_AIR;
    w->act_st = N_JUMP_AIR;
    w->pos.y = y;
    w->spd.y = -1.0f;
}
static MakiCommand play(const char *seq, int buttons) {
    for (; *seq; ++seq) frame(screen(*seq - '0') | (seq[1] ? 0 : buttons));
    return maki_read(&me, &in, 0, 0);
}

static void player(int dir) {
    MakiCommand c;
    reset(dir);
    c = play("236", KEY_HP);
    CHECK(c.move == MK_GENKO && c.level == 2);
    reset(dir);
    CHECK(play("236236", KEY_HK).move == MK_HAYAGAKE);
    CHECK(maki_read(&me, &in, 1, 0).move == -1);
    reset(dir);
    c = play("236", KEY_KICK);
    CHECK(c.move == MK_TESSHIN && c.level == 0);
    c = maki_read(&me, &in, 1, 0);
    CHECK(c.move == MK_TESSHIN);
    reset(dir);
    c = play("214", KEY_HK);
    CHECK(c.move == MK_SAKA);
    CHECK(maki_read(&me, &in, 0, MK_RUN_FORWARD).move == MK_SAKA);
    CHECK(maki_read(&me, &in, 0, MK_RUN_BACK).move == -1);
    CHECK(maki_read(&me, &in, 1, 0).move == -1);
    airborne(&me, 200.0f);
    CHECK(maki_read(&me, &in, 0, 0).move == -1);
    me.wall_flag = WALL_LEFT;
    CHECK(maki_read(&me, &in, 0, 0).move == MK_HASSOU);
    reset(dir);
    airborne(&me, 200.0f);
    CHECK(play("41236", KEY_LP).move == MK_TENGU);

    /* Even across a side switch, a double rotation and a lone punch are no hyper. */
    reset(dir);
    airborne(&me, 200.0f);
    {
        static const int turn[] = {KEY_UP, KEY_RIGHT, KEY_DOWN, KEY_LEFT};
        int i;
        for (i = 0; i < 8; ++i) {
            if (i == 5) me.pl_dir ^= 1;
            frame(turn[i & 3] | (i == 7 ? KEY_HP : 0));
        }
        me.pl_dir = (Sint8)dir;
    }
    CHECK(maki_read(&me, &in, 0, 0).move == -1);

    /* Vitality, and a stale normal's cancel ban. */
    reset(dir);
    CHECK(play("5", KEY_LK | KEY_HK).move == MK_REPPU);
    me.vital_new = MK_REPPU_LIFE;
    CHECK(maki_read(&me, &in, 0, 0).move == -1);
    me.vital_new = MK_REPPU_LIFE + 1;
    CHECK(maki_read(&me, &in, 0, 0).move == MK_REPPU);
    me.cg_atck_flag = CG_ATCK_NG;
    CHECK(maki_read(&me, &in, 0, 0).move == -1);

    /* A special gives way to a super only after touching the rival. */
    reset(dir);
    play("236", KEY_PUNCH);
    me.act_st = N_SPECIAL;
    me.cancel_timer = 6;
    CHECK(maki_read(&me, &in, 0, 0).move == -1);
    me.hit_flag = HR_GUARD;
    CHECK(maki_read(&me, &in, 0, 0).move == MK_AJISAI);
    me.cancel_timer = 0;
    CHECK(maki_read(&me, &in, 0, 0).move == -1);
    me.cancel_timer = 6;
    gauge = 0;
    CHECK(maki_read(&me, &in, 0, 0).move == -1);
    CHECK(maki_lever(KEY_DOWN | KEY_FORWARD) == (MK_LEVER_DOWN | MK_LEVER_FORWARD));
    frame(KEY_HK);
    frame(KEY_HK | KEY_LK);
    CHECK(maki_followup(maki_presses_w(&me)) == 1);
    frame(0);
    CHECK(maki_presses_w(&me) == 0);
}

static MakiCommand think(int skill) {
    me.cpu_sp_flag = 0;
    me.pad_sw.now = 0;
    if (!maki_cpu.confirm(&me, skill)) return (MakiCommand){-9, 0};
    return maki_read(&me, &in, 0, 0);
}
static void hurt(int attack) {
    foe.routine_1 = PL_DAMAGE;
    foe.dm_at_w = &me;
    foe.dm_atck_no = (Uint8)attack;
}
static void press(int attack, int skill, int key) {
    reset(1);
    me.cpu_flag = 1;
    hurt(attack);
    me.act_st = N_NML_ATCK;
    me.atck_no = (Uint8)attack;
    me.hit_flag = HR_HIT;
    CHECK(maki_cpu.confirm(&me, skill) == 1 && me.pad_sw.now == key && !me.cpu_sp_flag);
    me.hit_flag = HR_HIT | HR_GUARD;
    CHECK(maki_cpu.confirm(&me, skill) == 0);
    me.hit_flag = 0;
    CHECK(maki_cpu.confirm(&me, skill) == 0);
}

static void computer(void) {
    MakiCommand c;
    int lv;
    press(ATCK_STAND_LP, 3, KEY_DOWN | KEY_HP);
    press(ATCK_CROUCH_LK, 3, KEY_DOWN | KEY_HP);
    press(MK_AT_LAUNCH, 3, KEY_UP);
    press(ATCK_JUMP_LP, 3, KEY_LK);
    press(ATCK_JUMP_LK, 3, KEY_LP);
    press(ATCK_JUMP_LK, 1, KEY_HP);
    press(ATCK_JUMP_MP, 3, KEY_LK);
    press(ATCK_JUMP_MK, 3, KEY_HK);
    /* From skill 4 the medium kick of the series gives way to the air grab. */
    for (lv = 4; lv < 8; ++lv) {
        reset(1);
        me.cpu_flag = 1;
        airborne(&me, 200.0f);
        airborne(&foe, 220.0f);
        hurt(ATCK_JUMP_MK);
        me.act_st = N_NML_ATCK;
        me.atck_no = ATCK_JUMP_MK;
        me.hit_flag = HR_HIT;
        c = think(lv);
        CHECK(c.move == MK_TENGU && c.level == (lv > 5 ? 2 : 1));
        foe.pl_stance = STANCE_STAND;
        foe.pos.y = 0.0f;
        CHECK(think(lv).move == -1 && me.pad_sw.now == KEY_HK && !me.cpu_sp_flag);
    }

    for (lv = 0; lv < 8; ++lv) {
        reset(1);
        me.cpu_flag = 1;
        hurt(ATCK_STAND_HP);
        me.act_st = N_NML_ATCK;
        me.atck_no = ATCK_STAND_HP;
        me.hit_flag = HR_HIT;
        CHECK(think(lv).move == (lv < 2 ? -9 : MK_GENKO));
        me.act_st = N_SPECIAL;
        me.pl_sp_type = MK_GENKO;
        me.cancel_timer = 6;
        c = think(lv);
        CHECK(c.move == (lv < 4 ? -9 : lv < 6 ? MK_AJISAI : MK_AJISAI2));
        gauge = 1;
        CHECK(think(lv).move == (lv < 4 ? -9 : MK_AJISAI));
        gauge = 0;
        CHECK(think(lv).move == -9);
        gauge = 3;
        me.hit_flag = 0;
        CHECK(think(lv).move == (lv < 4 ? -9 : -1));
        foe.vital_new = 0;
        CHECK(think(lv).move == -9);
    }
    /* The super jump waits for its height, then starts the series. */
    reset(1);
    me.cpu_flag = 1;
    hurt(MK_AT_LAUNCH);
    airborne(&me, 10.0f);
    me.act_st = N_SJUMP_AIR;
    me.sjump_flag = 1;
    me.spd.y = 9.0f;
    CHECK(maki_cpu.confirm(&me, 3) && !me.pad_sw.now);
    me.pos.y = 200.0f;
    CHECK(maki_cpu.confirm(&me, 3) && me.pad_sw.now == KEY_LP);

    /* An airborne rival within reach, then the wall. */
    reset(1);
    me.cpu_flag = 1;
    airborne(&me, 200.0f);
    airborne(&foe, 220.0f);
    me.em_len_x = 60.0f;
    CHECK(think(3).move == MK_TENGU && think(2).move == -9);
    me.em_len_x = 120.0f;
    CHECK(think(7).move == -9);
    foe.pl_stance = STANCE_STAND;
    foe.pos.y = 0.0f;
    CHECK(think(7).move == -9);
    me.wall_flag = WALL_LEFT;
    c = think(7);
    CHECK(c.move == MK_HASSOU && c.level == 1);
    me.em_len_x = 300.0f;
    c = think(7);
    CHECK(c.move == MK_HASSOU && c.level == 2);
    me.pos.y = 20.0f;
    CHECK(think(7).move == -9);
    /* Nothing to say: the interpreter keeps the turn. Its orders still pass. */
    reset(1);
    me.cpu_flag = 1;
    CHECK(think(7).move == -9);
    CHECK(maki_read(&me, &in, 0, 0).move == -1);
    me.cpu_sp_flag = 1;
    me.cpu_sp_no = MK_RAKUYO3;
    me.cpu_atck_level = 2;
    CHECK(maki_read(&me, &in, 0, 0).move == MK_RAKUYO3 && maki_read(&me, &in, 1, 0).move == MK_RAKUYO3);
    me.cpu_sp_no = 124;                            /* the engine's own snapback order */
    CHECK(maki_read(&me, &in, 0, 0).move == -1);
}

int main(void) {
    player(0);
    player(1);
    computer();
    CHECK(maki_cpu.finisher_cost == maki_hyper_cost(MK_RAKUYO3));
    CHECK(maki_cpu.rise_min_health == MK_CPU_LIFE + 1);
    CHECK(maki_cpu.grab < maki_cpu.close && maki_cpu.close < maki_cpu.reach);
    puts("maki_cmd ok");
    return 0;
}
