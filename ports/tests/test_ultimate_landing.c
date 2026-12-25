/* Ultimate landing buffers: Tron Bonne's and Shuma-Gorath's grounded commands finished in the
   last steps of a descent, and the note a confirmed air cancel leaves for Omega Red and SonSon.
   Uses the native command reader, eligibility checks and fighter descriptors. The descent
   and the combat layer are simulated. */
#include <stdio.h>
#include "player.h"
#define memcpy __builtin_memcpy
#define memcmp __builtin_memcmp
#define strcmp __builtin_strcmp
#include "pl10_def.h"
#include "pl2d_def.h"
#include "pl14_def.h"
#include "ultimate_landing.h"

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "%d: %s\n", __LINE__, #test); return 1; } } while (0)

/* ---- combat layer and deterministic input clock ---- */
static int rules_active = 1;
static unsigned activation[6], sequence[6];
static int air_confirm;
static int legal_after;              /* grounded steps until sp_ok_ck allows a move; -1 never */
static int grounded_steps;
static int started_in_air;           /* a move started while the fighter was off the ground */
static int starts;                   /* acts set by a buffered move */
static Sint8 meter;
static int now;                      /* the frames run since place() */

VS_SYS_WORK vs_sys_work;
static PLAYER_WORK fighters[6];
#ifdef TARGET_DC      /* the COMMAND option's extra frames, off */
static SYSTEM_WORK system_work;
SYSTEM_WORK *Sys = &system_work;
OPTION_WORK option_w;
#endif

int ultimate_active(void) { return rules_active; }
int ultimate_slot(const PLAYER_WORK *p) {
    return p >= fighters && p < fighters + 6 ? (int)(p - fighters) : -1;
}
unsigned ultimate_activation(const PLAYER_WORK *p) { return activation[ultimate_slot(p)]; }
unsigned ultimate_sequence(const PLAYER_WORK *p) { return sequence[ultimate_slot(p)]; }
int ultimate_air_confirm(const PLAYER_WORK *p) { (void)p; return air_confirm; }
SCR_WORK scr_work;
static unsigned random_draws, lever_seed;
Uint32 Rnd(void) { ++random_draws; return lever_seed; }
void pl_gauge_sub(PLAYER_WORK *p, int bars) { *p->gauge_level -= bars; }
void act_st_set(PLAYER_WORK *p, Uint8 act) {
    if (p->pl_stance == STANCE_AIR || p->pos.y > p->ground_y) started_in_air = 1;
    p->act_st = act;
    ++starts;
}

/* ---- a fighter and its descent ---- */
enum { A = 0, B = 1 };    /* attacker slot, victim slot (the other side) */

static PLAYER_WORK *me(void) { return &fighters[A]; }
static PLAYER_WORK *foe(void) { return &fighters[B]; }

static void place(Uint8 type, float height)
{
    PLAYER_WORK *p = me(), *v = foe();

    memset(fighters, 0, sizeof fighters);
    memset(activation, 0, sizeof activation);
    memset(sequence, 0, sizeof sequence);
    memset(&vs_sys_work, 0, sizeof vs_sys_work);
    random_draws = lever_seed = 0;
    air_confirm = 0;
    legal_after = 0;
    grounded_steps = 0;
    started_in_air = 0;
    starts = 0;
    meter = 1;
    rules_active = 1;
    now = 0;
    ultimate_landing_reset();
    for (int i = 0; i < 6; ++i) {
        fighters[i].chain_no = CHAIN_PL;
        fighters[i].be_flag = 1;
        fighters[i].vital_new = 100;
        fighters[i].routine_1 = PL_NORM;
        fighters[i].pl_no = i & 1;
        fighters[i].work_no = i;
    }
    p->pl_type = type;
    p->target_w = v;
    v->target_w = p;
    p->pl_stance = STANCE_AIR;
    p->act_st = N_JUMP_AIR;
    p->pos.y = height;
    p->acc.y = -1.0f;
    p->gauge_level = &meter;
}

/* one frame: input, the buffer, then the jump's own move and landing, as pl_main.c does them */
static void frame(Uint16 sw)
{
    PLAYER_WORK *p = me();

    p->pl_sw_old = p->pl_sw_new;
    p->pl_sw_new = sw;
    p->pl_old_lvbt = p->pl_new_lvbt;
    p->pl_new_lvbt = sw;
    if (p->pl_stance != STANCE_AIR) ++grounded_steps;
    p->sp_ng_timer = legal_after < 0 || grounded_steps < legal_after;
    ultimate_landing_step(p);
    if (p->pl_stance == STANCE_AIR && !p->team_no) {
        if (p->pl_type == PL_TRON) com_nml_ck(p, pl10_landing_move.com, &p->com_w0);
        if (p->pl_type == PL_SHUMA_GORATH) com_nml_ck(p, pl2d_landing_move.com, &p->com_w4);
    }
    if (p->hit_stop) {
        --p->hit_stop;
        return;
    }
    if (p->act_st == N_SPECIAL || p->act_st == N_SUPER) return;
    if (p->pl_stance == STANCE_AIR && p->act_st != N_AIR_DASH) {
        p->pos.y += p->spd.y;
        p->spd.y += p->acc.y;
        if (p->pos.y <= p->ground_y) {
            p->pos.y = p->ground_y;
            p->spd.y = p->acc.y = 0.0f;
            p->pl_stance = STANCE_STAND;
            p->act_st = N_LAND;
            ++activation[A];
            ultimate_landing_action(p, N_LAND);
        }
    }
}

/* the frame, counted from 1, in which a fall from this height lands */
static int landing_frame(Uint8 type, float height)
{
    int n = 0;

    place(type, height);
    while (me()->pl_stance == STANCE_AIR) {
        ++n;
        frame(0);
    }
    return n;
}

/* each frame's input of a run, by frame number from 1; zero where nothing is pressed */
static Uint16 inputs[64];

static void script_motion(int last, Uint16 button)
{
    /* D, DF, F on the three frames before last, the button on last */
    inputs[last - 3] = KEY_DOWN;
    inputs[last - 2] = KEY_DOWN | KEY_FORWARD;
    inputs[last - 1] = KEY_FORWARD;
    inputs[last] = button;
}

static void run(int frames)
{
    for (int f = 0; f < frames; ++f) {
        ++now;
        frame(now < 64 ? inputs[now] : 0);
    }
}

static void tron_arm(void)
{
    me()->atck_no = pl10_at_strike_air_last;
    activation[A] = 7;
    sequence[B] = 3;
    ultimate_landing_hit(foe(), me());
}

static void shuma_arm(void)
{
    me()->act_st = N_NML_ATCK;
    activation[A] = 7;
    sequence[B] = 3;
    ultimate_landing_hit(foe(), me());
    me()->act_st = N_JUMP_AIR;
}

/* ---- the three steps before landing ---- */
static int window(void)
{
    int land = landing_frame(PL_TRON, 120);

    CHECK(land > 12);
    for (int k = 0; k <= 4; ++k) {
        place(PL_TRON, 120);
        memset(inputs, 0, sizeof inputs);
        script_motion(land - k, KEY_LP);
        tron_arm();
        run(land + 1);
        CHECK(me()->pl_stance == STANCE_STAND);
        /* finished in the landing step or the two before it: it starts on the first grounded step */
        CHECK(starts == (k <= 2 ? 1 : 0));
        CHECK(!started_in_air);
        if (k <= 2) {
            CHECK(me()->act_st == N_SPECIAL && me()->pl_sp_type == pl10_sp_beacon);
            CHECK(me()->routine_2 == 0 && me()->routine_3 == 0 && me()->atck_pk == 0 && me()->atck_level == 0);
        }
        run(0);
        for (int f = 0; f < 20; ++f) frame(0);
        CHECK(starts == (k <= 2 ? 1 : 0));    /* only once, and an early input is never revived */
    }
    return 0;
}

static int arming(void)
{
    int land = landing_frame(PL_TRON, 120);

    /* no clean hit: nothing starts, however well timed */
    place(PL_TRON, 120);
    memset(inputs, 0, sizeof inputs);
    script_motion(land, KEY_LP);
    run(land + 3);
    CHECK(starts == 0);
    /* a hit that is not the last drill hit */
    place(PL_TRON, 120);
    me()->atck_no = pl10_at_strike_air;
    ultimate_landing_hit(foe(), me());
    run(land + 3);
    CHECK(starts == 0);
    /* the last hit, but on an assist or on nobody the attacker faces */
    place(PL_TRON, 120);
    me()->atck_no = pl10_at_strike_air_last;
    me()->target_w = &fighters[3];
    ultimate_landing_hit(foe(), me());
    run(land + 3);
    CHECK(starts == 0);
    /* a reserve fighter and a fighter outside the buffer */
    place(PL_TRON, 120);
    me()->team_no = 1;
    tron_arm();
    run(land + 3);
    CHECK(starts == 0);
    place(PL_KEN, 120);
    me()->atck_no = pl10_at_strike_air_last;
    ultimate_landing_hit(foe(), me());
    run(land + 3);
    CHECK(starts == 0);
    /* the rules are Original */
    place(PL_TRON, 120);
    memset(inputs, 0, sizeof inputs);
    script_motion(land, KEY_LP);
    tron_arm();
    rules_active = 0;
    run(land + 3);
    CHECK(starts == 0);
    return 0;
}

/* the other punch buttons, and a wrong motion */
static int command(void)
{
    int land = landing_frame(PL_TRON, 120);

    place(PL_TRON, 120);
    memset(inputs, 0, sizeof inputs);
    script_motion(land - 1, KEY_HP);
    tron_arm();
    run(land + 1);
    CHECK(starts == 1 && me()->atck_pk == 0 && me()->atck_level == 1);
    /* a kick is Bonne Strike's, not Beacon Bomb's */
    place(PL_TRON, 120);
    memset(inputs, 0, sizeof inputs);
    script_motion(land - 1, KEY_LK);
    tron_arm();
    run(land + 3);
    CHECK(starts == 0);
    /* back instead of forward */
    place(PL_TRON, 120);
    memset(inputs, 0, sizeof inputs);
    script_motion(land - 1, KEY_LP);
    inputs[land - 2] = KEY_BACK;
    tron_arm();
    run(land + 3);
    CHECK(starts == 0);
    /* Stretch the first lever interval to 14 steps. Only the long native input
       window accepts it. The buffer draws no random numbers of its own. */
    for (int wide = 0; wide <= 1; ++wide) {
        int end = landing_frame(PL_TRON, 210);
        place(PL_TRON, 210);
        lever_seed = wide ? 31 : 0;
        memset(inputs, 0, sizeof inputs);
        script_motion(end, KEY_LP);
        inputs[end - 3] = 0;
        inputs[end - 16] = KEY_DOWN;
        tron_arm();
        run(end + 2);
        CHECK(starts == wide && random_draws == (wide ? 3u : 1u));
    }
    /* the motion alone, or the button with no motion */
    place(PL_TRON, 120);
    memset(inputs, 0, sizeof inputs);
    inputs[land - 1] = KEY_LP;
    tron_arm();
    run(land + 3);
    CHECK(starts == 0);
    /* finish the motion after a hit partway down */
    place(PL_TRON, 120);
    memset(inputs, 0, sizeof inputs);
    script_motion(land, KEY_LP);
    run(5);
    tron_arm();
    run(land + 1 - 5);
    CHECK(starts == 1);
    return 0;
}

static int interrupted(void)
{
    int land = landing_frame(PL_TRON, 120);

    for (int what = 0; what < 8; ++what) {
        place(PL_TRON, 120);
        memset(inputs, 0, sizeof inputs);
        script_motion(land - 1, KEY_LP);
        tron_arm();
        run(land - 3);
        switch (what) {
        case 0: ++activation[A]; break;                          /* another attack began */
        case 1: me()->routine_1 = PL_DAMAGE; break;               /* hit */
        case 2: ++sequence[B]; break;                            /* the victim defended or left */
        case 3: me()->act_st = N_AIR_DASH; break;                 /* another action */
        case 4: me()->spd.y = 4.0f; break;                        /* rising again */
        case 5: ultimate_landing_hit(me(), foe()); break;         /* hit as it hit */
        case 6: me()->target_w = &fighters[2]; break;             /* the point fighter changed */
        case 7: me()->team_no = 1; break;                         /* tagged out */
        }
        run(8);
        CHECK(starts == 0 && !started_in_air);
    }
    /* the same set, with the end of the interruption not mattering: the buffer does not come back */
    place(PL_TRON, 120);
    memset(inputs, 0, sizeof inputs);
    script_motion(land - 1, KEY_LP);
    tron_arm();
    run(land - 3);
    ++activation[A];
    run(1);
    --activation[A];
    run(land);
    CHECK(starts == 0);
    return 0;
}

static int recovery(void)
{
    int land = landing_frame(PL_TRON, 120);

    /* mandatory recovery: it waits for the first legal grounded step */
    for (int wait = 1; wait <= 14; ++wait) {
        place(PL_TRON, 120);
        legal_after = wait;
        memset(inputs, 0, sizeof inputs);
        script_motion(land - 1, KEY_LP);
        tron_arm();
        run(land);
        CHECK(starts == 0);
        run(0);
        for (int f = 0; f < 20; ++f) {
            frame(0);
            if (starts) break;
        }
        CHECK(starts == 1);
        CHECK(!started_in_air);
    }
    /* Mandatory recovery never grants a free start. */
    place(PL_TRON, 120);
    legal_after = -1;
    memset(inputs, 0, sizeof inputs);
    script_motion(land - 1, KEY_LP);
    tron_arm();
    run(land);
    for (int f = 0; f < 40; ++f) frame(0);
    CHECK(starts == 0);
    legal_after = 0;
    for (int f = 0; f < 5; ++f) frame(0);
    CHECK(starts == 1);
    /* it waits, then another action replaces it */
    place(PL_TRON, 120);
    legal_after = 5;
    memset(inputs, 0, sizeof inputs);
    script_motion(land - 1, KEY_LP);
    tron_arm();
    run(land + 2);
    me()->act_st = N_WALK;
    for (int f = 0; f < 10; ++f) frame(0);
    CHECK(starts == 0);
    /* another attack begins while it waits */
    place(PL_TRON, 120);
    legal_after = 5;
    memset(inputs, 0, sizeof inputs);
    script_motion(land - 1, KEY_LP);
    tron_arm();
    run(land + 2);
    ++activation[A];
    for (int f = 0; f < 10; ++f) frame(0);
    CHECK(starts == 0);
    /* the input is disabled at the end of a round */
    place(PL_TRON, 120);
    memset(inputs, 0, sizeof inputs);
    script_motion(land - 1, KEY_LP);
    tron_arm();
    run(land - 1);
    vs_sys_work.ctrl_flag = CTRL_NO_INPUT;
    run(0);
    for (int f = 0; f < 5; ++f) frame(0);
    CHECK(starts == 0);
    return 0;
}

static int hit_stop(void)
{
    /* the stick is read in every frame of a hit stop, the timers move only in frames of play */
    place(PL_TRON, 1);
    memset(inputs, 0, sizeof inputs);
    tron_arm();
    me()->hit_stop = 6;
    /* frames 1 to 6 are frozen: the motion and the button are inside it, and two frozen
       frames follow the button without using up its three steps */
    script_motion(4, KEY_LP);
    run(12);
    CHECK(starts == 1 && !started_in_air);
    /* the same input far above the ground expires: three steps of play pass before it lands */
    place(PL_TRON, 60);
    memset(inputs, 0, sizeof inputs);
    tron_arm();
    me()->hit_stop = 6;
    script_motion(6, KEY_LP);
    run(40);
    CHECK(starts == 0);
    return 0;
}

static int normal_buttons(void)
{
    const Uint16 kicks = KEY_LK | KEY_HK;
    /* From rest with -1 acceleration, a fall of three units takes exactly
       three active steps. Presses during the freeze count on step one. */
    for (int height = 3; height <= 4; ++height) {
        place(PL_SHUMA_GORATH, height);
        shuma_arm();
        me()->hit_stop = 2;
        CHECK(ultimate_landing_input(me(), pl2d_landing_move.com, kicks));
        frame(0);
        frame(0);
        CHECK(ultimate_landing_buttons(me()) == (height == 3 ? kicks : 0));
        frame(0);
        frame(0);
        if (height == 3) {
            me()->pl_now_lvbt = KEY_HK;
            CHECK(ultimate_landing_buttons(me()) == KEY_LK);
            me()->pl_now_lvbt = 0;
        }
        frame(0);
        frame(0);
        frame(0);
        CHECK(starts == (height == 3));
        CHECK(!ultimate_landing_buttons(me()));
    }
    return 0;
}

static int shuma(void)
{
    int land = landing_frame(PL_SHUMA_GORATH, 120);
    Uint16 both = KEY_LK | KEY_HK;

    for (int k = 0; k <= 3; ++k) {
        place(PL_SHUMA_GORATH, 120);
        memset(inputs, 0, sizeof inputs);
        script_motion(land - k, both);
        shuma_arm();
        run(land + 1);
        CHECK(starts == (k <= 2 ? 1 : 0));
        if (k <= 2) {
            CHECK(me()->act_st == N_SUPER && me()->pl_sp_type == pl2d_sp_hsmash);
            CHECK(me()->atck_pk == 1 && me()->atck_level == 1);
            CHECK(!meter && ultimate_hsmash_paid(me()));
            ++activation[A];
            CHECK(!ultimate_hsmash_paid(me()));
        } else {
            CHECK(meter == 1 && !ultimate_hsmash_paid(me()));
        }
        CHECK(!started_in_air);
    }
    /* one kick is not the hyper; the two kicks may be a frame apart */
    place(PL_SHUMA_GORATH, 120);
    memset(inputs, 0, sizeof inputs);
    script_motion(land - 1, KEY_LK);
    inputs[land] = 0;
    shuma_arm();
    run(land + 3);
    CHECK(starts == 0);
    place(PL_SHUMA_GORATH, 120);
    memset(inputs, 0, sizeof inputs);
    script_motion(land - 1, KEY_LK);
    inputs[land] = KEY_LK | KEY_HK;
    shuma_arm();
    run(land + 1);
    CHECK(starts == 1);
    /* the meter is checked on landing, never in the air */
    place(PL_SHUMA_GORATH, 120);
    meter = 0;
    memset(inputs, 0, sizeof inputs);
    script_motion(land - 1, both);
    shuma_arm();
    run(land + 8);
    CHECK(starts == 0 && !started_in_air);
    place(PL_SHUMA_GORATH, 120);
    meter = 1;
    memset(inputs, 0, sizeof inputs);
    script_motion(land - 1, both);
    shuma_arm();
    run(land - 2);
    meter = 0;                       /* spent in the air by something else */
    run(5);
    CHECK(starts == 0);
    /* a power-up is on */
    place(PL_SHUMA_GORATH, 120);
    PL2D_LW(me())->power_step = 1;
    memset(inputs, 0, sizeof inputs);
    script_motion(land - 1, both);
    shuma_arm();
    run(land + 3);
    CHECK(starts == 0);
    /* Chaos Dimension's punch is not buffered */
    place(PL_SHUMA_GORATH, 120);
    meter = 3;
    memset(inputs, 0, sizeof inputs);
    script_motion(land - 1, KEY_LP | KEY_HP);
    shuma_arm();
    run(land + 3);
    CHECK(starts == 0);
    /* a whiffed normal, or a normal that was not a normal, gives nothing */
    place(PL_SHUMA_GORATH, 120);
    memset(inputs, 0, sizeof inputs);
    script_motion(land - 1, both);
    me()->act_st = N_SPECIAL;
    ultimate_landing_hit(foe(), me());
    me()->act_st = N_JUMP_AIR;
    run(land + 3);
    CHECK(starts == 0);
    place(PL_SHUMA_GORATH, 120);
    memset(inputs, 0, sizeof inputs);
    script_motion(land - 1, both);
    shuma_arm();
    run(land - 4);
    ++activation[A];                 /* a second air normal that whiffed */
    run(8);
    CHECK(starts == 0);
    /* the second air normal hit as well: the buffer follows the latest one */
    place(PL_SHUMA_GORATH, 120);
    memset(inputs, 0, sizeof inputs);
    script_motion(land - 1, both);
    shuma_arm();
    run(land - 6);
    ++activation[A];
    me()->act_st = N_NML_ATCK;
    ultimate_landing_hit(foe(), me());
    me()->act_st = N_JUMP_AIR;
    run(7);
    CHECK(starts == 1);
    /* Shuma takes a hit on the way down */
    place(PL_SHUMA_GORATH, 120);
    memset(inputs, 0, sizeof inputs);
    script_motion(land - 1, both);
    shuma_arm();
    run(land - 3);
    ultimate_landing_hit(me(), foe());
    run(8);
    CHECK(starts == 0 && !started_in_air);
    return 0;
}

static int computer(void)
{
    int land = landing_frame(PL_TRON, 120);

    for (int k = 0; k <= 3; ++k) {
        place(PL_TRON, 120);
        me()->cpu_flag = 1;
        memset(inputs, 0, sizeof inputs);
        tron_arm();
        run(land - k - 1);
        me()->cpu_sp_flag = 1;
        me()->cpu_sp_no = pl10_sp_beacon;
        frame(0);
        me()->cpu_sp_flag = 0;
        run(0);
        for (int f = 0; f < 6; ++f) frame(0);
        CHECK(starts == (k <= 2 ? 1 : 0));
        CHECK(!started_in_air);
    }
    place(PL_TRON, 120);
    me()->cpu_flag = 1;
    tron_arm();
    run(land - 2);
    me()->cpu_sp_flag = 1;
    me()->cpu_sp_no = pl10_sp_kobun;   /* another move's request */
    run(5);
    CHECK(starts == 0);
    return 0;
}

/* the state is one block that rolls back whole */
typedef struct { void *p; size_t n; char name[32]; int count; } Block;
static Block block;
static void add(void *p, size_t n, const char *name)
{
    block.p = p;
    block.n = n;
    snprintf(block.name, sizeof block.name, "%s", name);
    ++block.count;
}

static int rollback(void)
{
    int land = landing_frame(PL_TRON, 120);
    unsigned char snap[4096], final[4096];
    PLAYER_WORK saved[6];
    unsigned saved_activations[6];
    int starts_a;

    place(PL_TRON, 120);
    block.count = 0;
    ultimate_landing_state(add);
    CHECK(block.count == 1 && !strcmp(block.name, "ultimate_landing") && block.n > 0 && block.n < sizeof snap);
    memset(inputs, 0, sizeof inputs);
    script_motion(land - 1, KEY_LP);
    tron_arm();
    run(land - 3);                    /* the motion is half read, the hit is open */
    memcpy(snap, block.p, block.n);
    memcpy(saved, fighters, sizeof saved);
    memcpy(saved_activations, activation, sizeof saved_activations);
    {
        int sa = starts;
        for (int f = land - 2; f <= land + 2; ++f) frame(inputs[f]);
        starts_a = starts - sa;
    }
    memcpy(final, block.p, block.n);
    CHECK(starts_a == 1);
    /* restore and replay: the same result and the same bytes */
    memcpy(block.p, snap, block.n);
    memcpy(fighters, saved, sizeof saved);
    memcpy(activation, saved_activations, sizeof saved_activations);
    starts = 0;
    for (int f = land - 2; f <= land + 2; ++f) frame(inputs[f]);
    CHECK(starts == 1 && !memcmp(final, block.p, block.n));
    /* reset clears it */
    ultimate_landing_reset();
    {
        unsigned char zero[4096] = {0};
        CHECK(!memcmp(zero, block.p, block.n));
    }
    return 0;
}

static int cancels(void)
{
    PLAYER_WORK *p;

    /* Omega Red: the hyper began from a confirmed air normal */
    place(PL_OMEGA_RED, 120);
    p = me();
    p->pl_sp_type = 10;
    p->act_st = N_SUPER;
    air_confirm = 1;
    CHECK(!ultimate_landing_confirmed(p));            /* nothing noted yet */
    ultimate_landing_cancel(p);
    CHECK(ultimate_landing_confirmed(p));
    ultimate_landing_step(p);
    CHECK(ultimate_landing_confirmed(p));
    CHECK(!ultimate_landing_confirmed(foe()));
    p->act_st = N_JUMP_AIR;                           /* the hyper ended or was interrupted */
    CHECK(!ultimate_landing_confirmed(p));
    ultimate_landing_step(p);
    p->act_st = N_SUPER;
    CHECK(!ultimate_landing_confirmed(p));            /* not back with a later hyper */
    /* a raw hyper after a normal that was not confirmed */
    air_confirm = 0;
    ultimate_landing_cancel(p);
    CHECK(!ultimate_landing_confirmed(p));
    /* a confirmed one, then a raw one, then a raw one begun some other way */
    air_confirm = 1;
    ultimate_landing_cancel(p);
    air_confirm = 0;
    ultimate_landing_cancel(p);
    CHECK(!ultimate_landing_confirmed(p));
    /* on the ground */
    air_confirm = 1;
    p->pl_stance = STANCE_STAND;
    ultimate_landing_cancel(p);
    CHECK(!ultimate_landing_confirmed(p));
    /* another hyper of the same fighter */
    p->pl_stance = STANCE_AIR;
    ultimate_landing_cancel(p);
    p->pl_sp_type = 0;
    CHECK(!ultimate_landing_confirmed(p));
    p->pl_sp_type = 10;
    CHECK(ultimate_landing_confirmed(p));
    /* a hit during the startup */
    p->routine_1 = PL_DAMAGE;
    CHECK(!ultimate_landing_confirmed(p));
    ultimate_landing_step(p);
    p->routine_1 = PL_NORM;
    CHECK(!ultimate_landing_confirmed(p));
    /* SonSon, noted in his slot and read through the effect's master */
    place(PL_SONSON, 120);
    p = me();
    p->pl_sp_type = pl14_sp_tenchi;
    p->act_st = N_SUPER;
    air_confirm = 1;
    ultimate_landing_cancel(p);
    CHECK(ultimate_landing_confirmed(p));
    ultimate_landing_reset();
    CHECK(!ultimate_landing_confirmed(p));
    rules_active = 0;                                 /* Original: never noted, never read */
    ultimate_landing_cancel(p);
    CHECK(!ultimate_landing_confirmed(p));
    rules_active = 1;
    CHECK(!ultimate_landing_confirmed(p));
    ultimate_landing_cancel(p);
    rules_active = 0;
    CHECK(!ultimate_landing_confirmed(p));
    return 0;
}

int main(void)
{
    CHECK(!window());
    CHECK(!arming());
    CHECK(!command());
    CHECK(!interrupted());
    CHECK(!recovery());
    CHECK(!hit_stop());
    CHECK(!normal_buttons());
    CHECK(!shuma());
    CHECK(!computer());
    CHECK(!rollback());
    CHECK(!cancels());
    puts("ultimate landing: ok");
    return 0;
}
