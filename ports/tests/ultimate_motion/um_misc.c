/* Jin's dash, Dan's heavy Gadouken, Amingo's pickups and Blackheart's dash request across the super. */
#include "um_common.h"
#include "s_pl35.c"

extern void pl37_dash(PLAYER_WORK *w);

/* what Blackheart's, Dan's and Amingo's effects reach and these steps do not use */
void pl_sp_ef_set(PLAYER_WORK *p) { (void)p; }
void ef_color_set(PLAYER_WORK *p, Uint16 no, int col, int cnt) { (void)p; (void)no; (void)col; (void)cnt; }
void catch_hitmark(PLAYER_WORK *p) { (void)p; }
void def_plus_set(PLAYER_WORK *p, int time, int pow) { (void)p; (void)time; (void)pow; }
void puff_ef_set(PLAYER_WORK *p, int no) { (void)p; (void)no; }
void Push_work(PLAYER_WORK *w) { (void)w; }
int scr_in_x_ck(PLAYER_WORK *p) { (void)p; return 1; }
void Timer_Gauge_Set(PLAYER_WORK *p, Sint16 *timer, int no) { (void)p; (void)timer; (void)no; }
void vital_add_dmg(PLAYER_WORK *p, Sint16 no) { (void)p; (void)no; }

static PLAYER_WORK me, other;
static const int one_frame[] = { 99 };

/* Jin: the dash's first speed, and the ground it covers in its 14 fast steps */
static void jin(int ultimate, int disp_dir, Float *first, Float *travel)
{
    int n;
    Float x;

    um_ultimate = ultimate;
    um_fighter(&me, &other);
    um_fighter(&other, &me);
    um_anim(&me, one_frame, 1);
    me.disp_dir = disp_dir;
    me.routine_2 = 0;
    pl37_dash(&me);                /* dash_init: cg_type is 0, so the speeds are set */
    CHECK(me.routine_2 == 1);
    *first = me.spd.x;
    x = me.pos.x;
    for (n = 0; n < 14; ++n)
        pl37_dash(&me);
    *travel = me.pos.x - x;
}

static int near_f(Float a, Float b) { return a - b < 0.001f && b - a < 0.001f; }

static void jin_tests(void)
{
    Float v, d, v1, d1;

    jin(0, 0, &v, &d);
    jin(1, 0, &v1, &d1);
    CHECK(near_f(v, -DOT_X(10.0f)));
    CHECK(near_f(v1, -DOT_X(10.5f)));
    CHECK(near_f(d1 - d, -14.0f * DOT_X(0.5f)));     /* a half unit more each of the 14 steps */
    jin(0, 1, &v, &d);
    jin(1, 1, &v1, &d1);
    CHECK(near_f(v, DOT_X(10.0f)));
    CHECK(near_f(v1, DOT_X(10.5f)));
    CHECK(near_f(d1 - d, 14.0f * DOT_X(0.5f)));
}

/* Dan: the Gadouken's speed, and its travel to the burst */
static void gadouken(int ultimate, int heavy, int disp_dir, Float *first, Float *travel)
{
    PLAYER_WORK *ew;
    int n;
    Float x;

    um_ultimate = ultimate;
    memset(um_pool, 0, sizeof um_pool);
    um_work_calls = 0;
    um_fighter(&me, &other);
    um_fighter(&other, &me);
    um_anim(&me, one_frame, 1);
    me.atck_level = heavy;
    me.disp_dir = disp_dir;
    ew = shl23_00_set(&me, 0, 0);
    ew->disp_dir = disp_dir;
    ew->jmp_addr(ew);                         /* start, then the first move */
    *first = ew->spd.x;
    x = ew->pos.x;
    for (n = 0; n < 40 && ew->routine_1 == 1; ++n)
        ew->jmp_addr(ew);
    *travel = ew->pos.x - x;
}

static void dan_tests(void)
{
    Float v, d, v1, d1;
    int dir;

    for (dir = 0; dir < 2; ++dir) {
        Float s = dir ? 1.0f : -1.0f;

        gadouken(0, 1, dir, &v, &d);
        gadouken(1, 1, dir, &v1, &d1);
        CHECK(near_f(v, s * DOT_X(0.5f)));
        CHECK(near_f(v1, s * DOT_X(1.5f)));
        CHECK(near_f(d1 - d, s * 16.0f * DOT_X(1.0f)));   /* up to 16 units more over the 16 steps */
        gadouken(0, 0, dir, &v, &d);
        gadouken(1, 0, dir, &v1, &d1);
        CHECK(near_f(v, s * DOT_X(0.5f)));                /* the light one is not touched */
        CHECK(near_f(v1, v));
        CHECK(near_f(d1, d));
    }
}

/* Amingo: how long the pickup waits */
static int amingo(int ultimate)
{
    PLAYER_WORK *ew;

    um_ultimate = ultimate;
    memset(um_pool, 0, sizeof um_pool);
    um_work_calls = 0;
    um_fighter(&me, &other);
    um_fighter(&other, &me);
    um_anim(&me, one_frame, 1);
    ew = shl15_00_set(&me, 0);
    um_anim(ew, one_frame, 1);
    ew->jmp_addr(ew);
    return ew->timer0;
}

/* Blackheart: the dash completed before the super is dropped, what is in progress is not */
static int heart(int ultimate, int cpu, int *step)
{
    um_ultimate = ultimate;
    um_fighter(&me, &other);
    um_fighter(&other, &me);
    me.cpu_flag = cpu;
    me.dash_w.ok_flag = 1;
    me.dash_w.step = 1;
    me.dash_w.timer = 7;
    heart_init(&me);
    *step = me.dash_w.step * 10 + me.dash_w.timer;
    return me.dash_w.ok_flag;
}

int um_misc(void)
{
    int before = um_failures;
    int step;

    jin_tests();
    dan_tests();
    CHECK(amingo(0) == 120);
    CHECK(amingo(1) == 135);
    CHECK(heart(0, 0, &step) == 1);
    CHECK(heart(1, 0, &step) == 0);
    CHECK(step == 17);          /* a half-entered dash goes on */
    CHECK(heart(1, 1, &step) == 1);
    return um_failures - before;
}
