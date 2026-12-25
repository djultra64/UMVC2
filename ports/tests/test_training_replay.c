/* The Training's recording of the dummy and its input delay, frame by frame: what each side's pad_sw holds when the fight
   runs, against what the player's pad held. frame() keeps the game's order: the pads are read on every frame, and the
   pause may then hold the fight. */
#include <stdio.h>
#include <stdlib.h>

#include "player.h"     /* has its own memset, so no string.h */
#include "training_replay.h"

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

enum { L = KEY_LEFT, R = KEY_RIGHT, D = KEY_DOWN, U = KEY_UP, LP = KEY_LP, HP = KEY_HP, LK = KEY_LK, START = KEY_START };
enum { OFF = TRAINING_REPLAY_OFF, RECORD = TRAINING_REPLAY_RECORD, PLAY = TRAINING_REPLAY_PLAY, LOOP = TRAINING_REPLAY_LOOP };
#define COUNT(a) ((int)(sizeof(a) / sizeof *(a)))

/* the game's side */
PLAYER_WORK pl_work[6];
VS_SYS_WORK vs_sys_work;
SYSTEM_WORK system_work;
SYSTEM_WORK *Sys = &system_work;
PAUSE_WORK pause_work;
TRAINING_WORK training_work;
SW_WORK sw_work[4];
Uint8 pl_taunt_sw[2];

static int slots[2] = { 3, 3 };
int team_has_slot(int side, int slot) { return slot < slots[side]; }

static Uint16 raw[2];
static int taunt[2];

/* pl_sw_copy's start; 1 when the dummy's stance is not to be written */
static int copy(void) {
    for (int s = 0; s < 2; ++s) {
        SW_WORK *pad = &pl_work[s].pad_sw;
        sw_work[s].now = raw[s];
        pl_taunt_sw[s] = taunt[s];
        pad->old = pad->now;
        pad->now = raw[s] | (taunt[s] ? START : 0);
        pad->on = pad->now & ~pad->old;
        pad->off = pad->old & ~pad->now;
        pl_work[s + 2].pad_sw = pl_work[s + 4].pad_sw = *pad;
    }
    return host_training_input_step();
}

static int frame(unsigned left, unsigned right) {
    int driven;
    raw[0] = left;
    raw[1] = right;
    driven = copy();
    if (pause_work.pause_flag) return driven;
    if (vs_sys_work.speed_rate && !--vs_sys_work.speed_cnt) vs_sys_work.speed_cnt = vs_sys_work.speed_rate;
    if (vs_sys_work.vs_st == VS_FIGHT) ++vs_sys_work.fight_frame;
    return driven;
}

/* start is pressed: the pads were read before the pause holds that same frame */
static void pause_open(unsigned held) {
    raw[0] = held | START;
    raw[1] = 0;
    copy();
    pause_work.pause_flag = 1;
    frame(held, 0);
    frame(0, 0);
}

static void pause_close(unsigned held) {
    frame(held, 0);
    pause_work.pause_flag = 0;
}

static Uint16 pad(int side) { return pl_work[side].pad_sw.now; }

static void choose(int mode) {
    pause_open(0);
    host_training_replay_set(mode);
    pause_close(0);
}

static void begin(int side) {
    memset(pl_work, 0, sizeof pl_work);
    memset(&vs_sys_work, 0, sizeof vs_sys_work);
    memset(&training_work, 0, sizeof training_work);
    memset(&pause_work, 0, sizeof pause_work);
    memset(raw, 0, sizeof raw);
    memset(taunt, 0, sizeof taunt);
    host_training_replay_reset();
    Sys->home_mode = HOME_TRAINING;
    Sys->game_status = 96;
    Sys->entry_side = training_work.side = side;
    vs_sys_work.vs_st = VS_FIGHT;
    for (int i = 0; i < 6; ++i) {
        vs_sys_work.team_w[i & 1][i / 2] = &pl_work[i];
        pl_work[i].pl_no = i & 1;
    }
    pl_work[0].pl_dir = 1;
    slots[0] = slots[1] = 3;
    frame(0, 0);
}

static const Uint16 move[] = { D, D | R, R | HP, R | HP, 0, 0, L, U | L, U | L | LK, 0 };

static void record_move(void) {
    choose(RECORD);
    for (int i = 0; i < COUNT(move); ++i) frame(move[i], 0);
    pause_open(0);
    CHECK(host_training_replay_mode() == OFF && host_training_replay_length() == COUNT(move));
    pause_close(0);
}

static Uint16 other_way(Uint16 sw) { return sw & (L | R) ? sw ^ (L | R) : sw; }

/* one pass: a neutral frame, then the move */
static void expect_pass(int mirrored) {
    Uint16 before = 0;
    CHECK(frame(LP, 0) && !pad(1) && pad(0) == LP);
    for (int i = 0; i < COUNT(move); ++i) {
        Uint16 want = mirrored ? other_way(move[i]) : move[i];
        CHECK(host_training_replay_position() == (i ? i - 1 : 0));
        CHECK(frame(LP, 0) && pad(1) == want && pad(0) == LP);
        CHECK(pl_work[1].pad_sw.old == before && pl_work[1].pad_sw.on == (want & ~before));
        CHECK(pl_work[1].pad_sw.off == (before & ~want));
        CHECK(pl_work[3].pad_sw.now == want && pl_work[5].pad_sw.now == want);
        before = want;
    }
}

static void off_test(void) {
    begin(1);
    CHECK(!frame(R | LP, D) && pad(0) == (R | LP) && pad(1) == D && !host_training_replay_active());
    CHECK(host_training_pad(0) == (R | LP));
    host_training_replay_set(PLAY);
    CHECK(host_training_replay_mode() == OFF);
    host_training_replay_set(LOOP);
    CHECK(host_training_replay_mode() == OFF);
    host_training_replay_set(9);
    host_training_replay_set(-1);
    CHECK(host_training_replay_mode() == OFF);
}

static void record_test(void) {
    begin(1);
    pause_open(0);
    host_training_replay_set(RECORD);
    frame(LP, 0);
    CHECK(!pad(0) && !pad(1));
    pause_close(LP);                /* the button that closed the menu is still held */
    CHECK(frame(LP | R, 0) && pad(1) == R && !pad(0));
    CHECK(frame(LP, 0) && !pad(1));
    CHECK(frame(0, 0) && frame(LP, 0) && pad(1) == LP && !pad(0) && pl_work[3].pad_sw.now == LP);
    CHECK(host_training_replay_active());
    pause_open(HP);                 /* its frame was not fought: neither start nor heavy punch is recorded */
    CHECK(host_training_replay_mode() == OFF && host_training_replay_length() == 4);
    CHECK(!host_training_replay_active());
    pause_close(0);
    CHECK(!frame(R, 0) && pad(0) == R);

    /* the wait before the first input is not kept, and nothing is lost by a recording with none */
    begin(1);
    record_move();
    choose(RECORD);
    for (int i = 0; i < 90; ++i) CHECK(frame(0, 0) && !host_training_replay_position());
    choose(PLAY);
    CHECK(host_training_replay_length() == COUNT(move));
    expect_pass(0);

    /* nor by going past RECORD on the menu's line */
    pause_open(0);
    host_training_replay_set(OFF);
    host_training_replay_set(RECORD);
    frame(0, 0);
    host_training_replay_set(LOOP);
    pause_close(0);
    CHECK(host_training_replay_length() == COUNT(move));
    expect_pass(0);

    /* start itself, where no pause can be opened */
    begin(1);
    choose(RECORD);
    CHECK(frame(R, 0) && frame(R | START, 0) && pad(1) == R && !pad(0));

    /* the taunt's own button */
    begin(1);
    choose(RECORD);
    frame(R, 0);
    taunt[0] = 1;
    CHECK(frame(0, 0) && pad(1) == START && pl_taunt_sw[1] && !pad(0) && !pl_taunt_sw[0]);
    taunt[0] = 0;
    choose(PLAY);
    frame(0, 0);
    CHECK(frame(0, 0) && pad(1) == R && !pl_taunt_sw[1]);
    CHECK(frame(0, 0) && pad(1) == START && pl_taunt_sw[1]);

    /* a minute, and no more */
    begin(1);
    choose(RECORD);
    for (int i = 0; i < TRAINING_REPLAY_FRAMES; ++i) CHECK(frame(R, 0) && host_training_replay_mode() == RECORD);
    CHECK(!frame(R, 0) && pad(0) == R);
    CHECK(host_training_replay_mode() == OFF && host_training_replay_length() == TRAINING_REPLAY_FRAMES);
}

static void play_test(void) {
    begin(1);
    record_move();
    choose(PLAY);
    expect_pass(0);
    CHECK(!frame(LP, D) && pad(1) == D && host_training_replay_mode() == OFF);
    CHECK(host_training_replay_length() == COUNT(move) && !host_training_replay_position());

    /* facing the other way, and settled for each pass */
    pl_work[1].pl_dir = 1;
    choose(LOOP);
    expect_pass(1);
    pl_work[1].pl_dir = 0;
    expect_pass(0);
    CHECK(frame(0, 0) && frame(0, 0) && pad(1) == move[0]);
    pl_work[1].pl_dir = 1;          /* in the middle of one: the stick stays where it was */
    CHECK(frame(0, 0) && pad(1) == move[1] && frame(0, 0) && pad(1) == move[2]);

    /* the pause holds it, closed by start on a frame that is fought or by the menu on one that is not */
    pause_open(0);
    CHECK(host_training_replay_mode() == LOOP && host_training_replay_position() == 3);
    raw[0] = START;
    CHECK(copy() && pad(1) == move[3] && pl_work[1].pad_sw.old == move[2]);
    pause_work.pause_flag = 0;
    ++vs_sys_work.fight_frame;
    CHECK(frame(0, 0) && pad(1) == move[4] && pl_work[1].pad_sw.old == move[3]);
    pause_open(0);
    pause_close(0);
    CHECK(frame(0, 0) && pad(1) == move[5]);

    /* the fight again: from the first frame, once it has begun */
    vs_sys_work.vs_st = VS_READY;
    CHECK(!frame(0, 0) && !frame(0, 0) && host_training_replay_mode() == LOOP);
    vs_sys_work.fight_frame = 0;
    vs_sys_work.vs_st = VS_FIGHT;
    pl_work[1].pl_dir = 0;
    expect_pass(0);

    /* the count of the fight's frames goes round */
    begin(1);
    record_move();
    choose(LOOP);
    vs_sys_work.fight_frame = 32764;
    expect_pass(0);
    expect_pass(0);
    CHECK(vs_sys_work.fight_frame < 0);

    /* a fighter alone */
    slots[1] = 1;
    frame(0, 0);
    frame(0, 0);
    CHECK(pad(1) == D && !pl_work[3].pad_sw.now && !pl_work[5].pad_sw.now);

    /* the second player trains */
    begin(2);
    pause_work.pause_flag = 2;
    host_training_replay_set(RECORD);
    pause_close(0);
    CHECK(frame(0, R | LP) && pad(0) == (R | LP) && !pad(1));
    pause_work.pause_flag = 2;
    frame(0, 0);
    host_training_replay_set(PLAY);
    pause_close(0);
    pl_work[0].pl_dir = 0;
    CHECK(frame(0, D) && !pad(0) && pad(1) == D);
    CHECK(frame(0, D) && pad(0) == (L | LP) && pad(1) == D);
}

/* The recording begins again where the turbo's extra frame falls in the same places. */
static void turbo_test(void) {
    for (int rate = 2; rate <= 6; rate += 2) {
        for (int wait = 0; wait < rate; ++wait) {
            int phase[COUNT(move)], waited = 0;
            begin(1);
            vs_sys_work.speed_rate = rate;
            vs_sys_work.speed_cnt = 1;
            choose(RECORD);
            for (int i = 0; i < COUNT(move); ++i) {
                phase[i] = vs_sys_work.speed_cnt;
                frame(move[i], 0);
            }
            choose(LOOP);
            for (int i = 0; i < wait; ++i) frame(0, 0);
            for (int pass = 0; pass < 3; ++pass) {
                while (host_training_replay_position() || pad(1) != move[0]) {
                    CHECK(++waited < 60);
                    frame(0, 0);
                }
                for (int i = 1; i < COUNT(move); ++i) {
                    CHECK(vs_sys_work.speed_cnt == phase[i]);
                    CHECK(frame(0, 0) && pad(1) == move[i]);
                }
            }
        }
    }
    /* another speed: no wait for a point that never comes */
    begin(1);
    vs_sys_work.speed_rate = vs_sys_work.speed_cnt = 6;
    record_move();
    vs_sys_work.speed_rate = vs_sys_work.speed_cnt = 2;
    choose(PLAY);
    expect_pass(0);
}

static void sides_test(void) {
    begin(1);
    record_move();
    choose(LOOP);
    frame(0, 0);
    training_work.dummy_mode = 1;
    training_work.side = -1;
    CHECK(!host_training_replay_ready() && !frame(R, 0) && pad(0) == R && host_training_replay_mode() == OFF);
    host_training_replay_set(RECORD);
    CHECK(host_training_replay_mode() == OFF);
    training_work.dummy_mode = 2;
    training_work.side = 0;
    host_training_replay_set(LOOP);
    CHECK(host_training_replay_mode() == OFF && host_training_replay_length() == COUNT(move));
    training_work.dummy_mode = 0;
    training_work.side = 1;
    host_training_replay_set(LOOP);
    CHECK(host_training_replay_mode() == LOOP && frame(0, 0));

    /* out of the training mode nothing is touched */
    for (int mode = 0; mode < 9; ++mode) {
        if (mode == HOME_TRAINING) continue;
        Sys->home_mode = mode;
        host_training_delay_set(4);
        CHECK(!frame(R | LP, D) && pad(0) == (R | LP) && pad(1) == D && host_training_pad(0) == (R | LP));
    }
    Sys->home_mode = HOME_TRAINING;
    Sys->game_status = 64;          /* the demo */
    CHECK(!frame(R | LP, D) && pad(0) == (R | LP) && pad(1) == D);
    Sys->game_status = 96;
    host_training_replay_reset();
    CHECK(!host_training_replay_length() && !host_training_replay_mode() && !host_training_delay());
}

static Uint16 noise(int i) {
    static const Uint16 keys[] = { 0, R, R | LP, D, D | L, LK, 0, U | HP, LP | LK };
    return keys[(i * 7 + i / 5) % COUNT(keys)];
}

static void delay_test(void) {
    host_training_delay_set(-3);
    CHECK(!host_training_delay());
    host_training_delay_set(40);
    CHECK(host_training_delay() == TRAINING_DELAY_MAX);
    for (int n = 1; n <= TRAINING_DELAY_MAX; ++n) {
        begin(1);
        host_training_delay_set(n);
        for (int i = 0, fought = 0; fought < 60; ++i) {
            Uint16 want = fought < n ? 0 : noise(fought - n), before = fought <= n ? 0 : noise(fought - n - 1);
            if (i % 17 == 16) {     /* a pause: nothing is lost or goes on */
                pause_open(0);
                pause_close(0);
            }
            CHECK(!frame(noise(fought), D) && pad(0) == want && pad(1) == D);
            CHECK(host_training_pad(0) == noise(fought));
            if (fought) CHECK(pl_work[0].pad_sw.old == before && pl_work[0].pad_sw.on == (want & ~before));
            CHECK(pl_work[2].pad_sw.now == want && pl_work[4].pad_sw.now == want);
            ++fought;
        }
    }

    /* light kick let go: start is the pause at once, though the fighter still has the kick */
    begin(1);
    host_training_delay_set(5);
    for (int i = 0; i < 8; ++i) frame(LK, 0);
    raw[0] = START;
    copy();
    CHECK(pad(0) == LK && !(host_training_pad(0) & LK));
    raw[0] = START | LK;
    copy();
    CHECK(host_training_pad(0) & LK);

    /* two players, then the computer on the second side */
    begin(1);
    Sys->entry_side = 3;
    training_work.dummy_mode = 2;
    training_work.side = 0;
    host_training_delay_set(2);
    frame(R, D);
    frame(R, D);
    CHECK(!pad(0) && !pad(1));
    frame(0, 0);
    CHECK(pad(0) == R && pad(1) == D);
    begin(1);
    training_work.dummy_mode = 1;
    training_work.side = -1;
    pl_work[1].cpu_flag = pl_work[3].cpu_flag = pl_work[5].cpu_flag = 1;
    host_training_delay_set(2);
    CHECK(!frame(R, D) && !pad(0) && pad(1) == D);

    /* a new fight does not start with the last one's buttons */
    frame(R, 0);
    frame(R, 0);
    vs_sys_work.vs_st = VS_READY;
    CHECK(!frame(R, 0) && pad(0) == R);
    vs_sys_work.vs_st = VS_FIGHT;
    CHECK(!frame(LP, 0) && !pad(0) && !frame(0, 0) && !pad(0) && !frame(0, 0) && pad(0) == LP);

    /* what is recorded is what the dummy did, and it is not delayed again */
    begin(1);
    host_training_delay_set(3);
    for (int i = 0; i < 6; ++i) frame(HP, 0);
    choose(RECORD);
    for (int i = 0; i < 3; ++i) CHECK(frame(move[i], 0) && !pad(1) && !pad(0));
    for (int i = 3; i < COUNT(move); ++i) CHECK(frame(move[i], 0) && pad(1) == move[i - 3] && !pad(0));
    for (int i = 0; i < 3; ++i) CHECK(frame(0, 0) && pad(1) == move[COUNT(move) - 3 + i]);
    choose(PLAY);
    CHECK(host_training_replay_length() == COUNT(move));
    CHECK(frame(LP, 0) && !pad(0) && !pad(1));
    for (int i = 0; i < COUNT(move); ++i) CHECK(frame(LP, 0) && pad(1) == move[i] && pad(0) == (i < 2 ? 0 : LP));
}

int main(void) {
    off_test();
    record_test();
    play_test();
    turbo_test();
    sides_test();
    delay_test();
    puts("training replay: recording, playing, both facings, pauses, turbo, new fights and the input delay");
    return 0;
}
