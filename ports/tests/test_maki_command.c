/* Maki's parser sees relative directions and logical edges, on either side. */
#include "maki_command.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static const MakiContext ground = {.ground = 1, .special = 1, .hyper = 1, .bars = 3, .vital = 1};
static const MakiContext air = {.special = 1, .hyper = 1, .bars = 3, .vital = 1};

/* Both buttons down in the same tick, as maki_edges reports them. */
enum { PUNCHES = MK_PP | MK_BOTH_PUNCHES, KICKS = MK_KK | MK_BOTH_KICKS };

static MakiInput motion(const char* seq, unsigned edge) {
    MakiInput in = {0};
    for (; *seq; ++seq) maki_input_step(&in, *seq - '0', seq[1] ? 0 : edge);
    return in;
}
static void is(const MakiInput* in, MakiContext c, int move, int level) {
    MakiInput before = *in;
    MakiCommand r = maki_command(in, &c);
    if (r.move != move || (move >= 0 && r.level != level)) {
        fprintf(stderr, "got %d level %d, expected %d level %d\n", r.move, r.level, move, level);
        assert(0);
    }
    assert(!memcmp(&before, in, sizeof before));
}
static void check(const char* seq, unsigned edge, MakiContext c, int move, int level) {
    MakiInput in = motion(seq, edge);
    is(&in, c, move, level);
}
static MakiContext bars(MakiContext c, int n) { c.bars = (uint8_t)n; return c; }
static MakiContext wall(int n) { MakiContext c = bars(air, n); c.wall = 1; return c; }
static MakiContext running(int run) { MakiContext c = ground; c.run = (uint8_t)run; return c; }

static void specials(void) {
    static const unsigned punch[] = {MK_LP, MK_HP | MK_LP | MK_MP, MK_HP}, kick[] = {MK_LK, MK_LK | MK_MK, MK_HK};
    for (int lv = 0; lv < 3; ++lv) {
        unsigned p = lv == 1 ? MK_LP | MK_MP : punch[lv], k = kick[lv];
        check("236", p, ground, MK_GENKO, lv);
        check("236", k, ground, MK_HAYAGAKE, lv);
        check("214", k, ground, MK_SAKA, lv);
        check("4123", p, air, MK_TENGU, lv);
        check("214", p, wall(0), MK_HASSOU_P, lv);
        check("214", k, wall(3), MK_HASSOU, lv);
    }
    check("41236", MK_HP, air, MK_TENGU, 2);
    check("41236", MK_HP, ground, MK_GENKO, 2);
    check("4123", MK_HP, ground, -1, 0);
    check("214", MK_HP, ground, -1, 0);
    check("214", MK_HP, air, -1, 0);      /* no wall */
    check("214", MK_HK, air, -1, 0);
    check("236", MK_HP, air, -1, 0);
    check("236", MK_HK, air, -1, 0);
    check("4123", MK_LP | MK_HP, air, MK_TENGU, 2);
    MakiContext busy = ground;
    busy.special = 0;
    check("236", MK_HP, busy, -1, 0);
    check("236236", MK_HP, busy, -1, 0);
    check("236", PUNCHES, busy, MK_AJISAI, 0);
    busy = ground;
    busy.hyper = 0;
    check("236", PUNCHES, busy, MK_GENKO, 2);
}

/* One quarter circle and a pressed pair, for one bar whatever she holds. */
static void supers(void) {
    struct { const char* seq; unsigned pair; int move, low, air; } const rows[] = {
        {"236", PUNCHES, MK_AJISAI, MK_GENKO, 0}, {"236", KICKS, MK_TESSHIN, MK_HAYAGAKE, 0},
        {"214", PUNCHES, MK_RAKUYO, -1, 1}
    };
    for (unsigned i = 0; i < sizeof rows / sizeof *rows; ++i) {
        for (int n = 1; n <= 5; ++n) {
            check(rows[i].seq, rows[i].pair, bars(ground, n), rows[i].move, 0);
            check(rows[i].seq, rows[i].pair, bars(air, n), rows[i].air ? rows[i].move : -1, 0);
        }
        check(rows[i].seq, rows[i].pair, bars(ground, 0), rows[i].low, 2);
        check(rows[i].seq, rows[i].pair, bars(air, 0), -1, 0);
    }
    check("214", PUNCHES, wall(1), MK_RAKUYO, 0);
    check("214", PUNCHES, wall(0), MK_HASSOU_P, 2);
    /* A delayed hyper reads the same three inputs and no special. */
    MakiContext delay = {.ground = 1, .hyper = 1, .bars = 3, .vital = 1};
    check("236", PUNCHES, delay, MK_AJISAI, 0);
    check("236", KICKS, delay, MK_TESSHIN, 0);
    check("214", PUNCHES, delay, MK_RAKUYO, 0);
    check("236236", MK_HP, delay, -1, 0);
    check("236236", MK_HK, delay, -1, 0);
    check("214214", MK_HP, delay, -1, 0);
}

/* The old full motions with one button, at any strength and with any meter,
   are the special at their end or nothing. */
static void no_double_motions(void) {
    static const unsigned punch[] = {MK_LP, MK_LP | MK_MP, MK_HP}, kick[] = {MK_LK, MK_LK | MK_MK, MK_HK};
    for (int n = 0; n <= 5; ++n) {
        MakiContext g = bars(ground, n), a = bars(air, n);
        for (int lv = 0; lv < 3; ++lv) {
            check("236236", punch[lv], g, MK_GENKO, lv);
            check("236236", kick[lv], g, MK_HAYAGAKE, lv);
            check("214214", kick[lv], g, MK_SAKA, lv);
            check("214214", punch[lv], g, -1, 0);
            check("23623", punch[lv], g, MK_GENKO, lv);      /* the first quarter circle still counts */
            check("236236", punch[lv], a, -1, 0);
            check("236236", kick[lv], a, -1, 0);
            check("214214", punch[lv], a, -1, 0);
            check("214214", punch[lv], wall(n), MK_HASSOU_P, lv);
        }
    }
    /* With a pair they are the simple input: one bar, never two or three. */
    check("236236", PUNCHES, ground, MK_AJISAI, 0);
    check("236236", KICKS, ground, MK_TESSHIN, 0);
    check("214214", PUNCHES, ground, MK_RAKUYO, 0);
    check("214214", PUNCHES, air, MK_RAKUYO, 0);
}

static void no_spins(void) {
    static const char turn[] = "8624";
    static const unsigned button[] = {MK_LP, MK_LP | MK_MP, MK_HP, PUNCHES};
    /* Two turns and a bit from every start, both ways, on the floor and off it. */
    for (int way = 1; way <= 3; way += 2) {
        for (int start = 0; start < 4; ++start) {
            for (unsigned b = 0; b < sizeof button / sizeof *button; ++b) {
                MakiInput in = {0};
                for (int i = 0; i < 10; ++i) {
                    maki_input_step(&in, turn[(start + i * way) & 3] - '0', i >= 7 ? button[b] : 0);
                    is(&in, ground, -1, 0);
                    is(&in, air, -1, 0);
                }
            }
        }
    }
    check("896321478963214", MK_LP, ground, -1, 0);
    check("896321478963214", MK_HP, ground, -1, 0);
    check("896321478963214", MK_HP, air, -1, 0);
    check("896321478963214", PUNCHES, ground, MK_RAKUYO, 0);   /* its last quarter circle, for one bar */
}

static void timing(void) {
    MakiInput in = motion("2", 0);
    for (int i = 0; i < 10; ++i) maki_input_step(&in, 5, 0);
    maki_input_step(&in, 3, 0);
    maki_input_step(&in, 6, 0);
    for (int i = 0; i < 9; ++i) maki_input_step(&in, 5, 0);
    maki_input_step(&in, 5, MK_HP);
    for (int i = 0; i < MK_READY_TICKS; ++i) {
        is(&in, ground, MK_GENKO, 2);
        maki_input_step(&in, 5, 0);
    }
    is(&in, ground, -1, 0);
    check("25555555555536", MK_HP, bars(ground, 0), -1, 0);   /* step 12 */
    check("23655555555555", MK_HP, bars(ground, 0), -1, 0);   /* button 11 */
    /* A pair keeps the motion's windows. */
    check("25555555555536", PUNCHES, ground, -1, 0);
    check("23655555555555", PUNCHES, ground, -1, 0);
    check("2365555555555", PUNCHES, ground, MK_AJISAI, 0);
    in = motion("214", PUNCHES);
    for (int i = 0; i < MK_READY_TICKS; ++i) {
        is(&in, air, MK_RAKUYO, 0);
        maki_input_step(&in, 5, 0);
    }
    is(&in, air, -1, 0);
    /* A kick does not use up a motion that only takes punches. */
    in = motion("4123", MK_LK);
    maki_input_step(&in, 5, MK_HP);
    is(&in, air, MK_TENGU, 2);
}

static void edges(void) {
    assert(maki_edges(MK_PP, 0) == PUNCHES && maki_edges(MK_KK, 0) == KICKS);
    assert(maki_edges(0, MK_KK) == MK_KK && maki_edges(MK_KK, MK_KK) == 0);
    assert(maki_edges(MK_PP, MK_HP) == (MK_LP | MK_MP) && maki_edges(MK_KK, MK_HK) == (MK_LK | MK_MK));
    assert(maki_edges(MK_HP, MK_PP) == MK_LP && maki_edges(MK_KK, MK_LK) == MK_HK);
    check("236", maki_edges(MK_PP, MK_HP), ground, MK_GENKO, 1);
    check("236", maki_edges(0, MK_HP), ground, MK_GENKO, 2);     /* release */
    check("236", maki_edges(MK_KK, MK_HK), ground, MK_HAYAGAKE, 1);
}

/* Only two presses in one tick are a pair. */
static void pairs(void) {
    static const unsigned one[2][2] = {{MK_LP, MK_HP}, {MK_LK, MK_HK}};
    static const int special[2] = {MK_GENKO, MK_HAYAGAKE}, hyper[2] = {MK_AJISAI, MK_TESSHIN};
    for (int k = 0; k < 2; ++k) {
        unsigned light = one[k][0], heavy = one[k][1], both = light | heavy, other = one[!k][0];
        check("236", maki_edges(both, 0), ground, hyper[k], 0);
        check("236", maki_edges(both | other, other), ground, hyper[k], 0);   /* another button held */
        /* Letting go of one while pressing the other, and letting go of both. */
        assert(maki_edges(heavy, light) == both && maki_edges(light, heavy) == both && maki_edges(0, both) == both);
        check("236", maki_edges(heavy, light), ground, special[k], 2);
        check("236", maki_edges(light, heavy), ground, special[k], 2);
        check("236", maki_edges(0, both), ground, special[k], 2);
        /* One held, the other pressed. */
        check("236", maki_edges(both, light), ground, special[k], 2);
        check("236", maki_edges(both, heavy), ground, special[k], 1);
        /* The second a tick late: the first has already used the motion. */
        MakiInput in = motion("236", maki_edges(light, 0));
        maki_input_step(&in, 6, maki_edges(both, light));
        is(&in, ground, special[k], 0);
    }
    static const unsigned swap[3][2] = {{MK_HP, MK_LP}, {MK_LP, MK_HP}, {0, MK_PP}};
    for (int i = 0; i < 3; ++i) {
        unsigned edge = maki_edges(swap[i][0], swap[i][1]);
        check("214", edge, ground, -1, 0);
        check("214", edge, air, -1, 0);
        check("214", edge, wall(3), MK_HASSOU_P, 2);
    }
    check("214", maki_edges(MK_PP, 0), air, MK_RAKUYO, 0);
    check("214", maki_edges(MK_HK, MK_LK), ground, MK_SAKA, 2);
    check("5", maki_edges(MK_HK, MK_LK), ground, -1, 0);      /* nor does it pay for Reppu Kyaku */
}

static void reppu(void) {
    MakiContext c = ground;
    check("5", maki_edges(MK_KK, 0), c, MK_REPPU, 1);
    check("1", maki_edges(MK_KK, 0), c, MK_REPPU, 1);
    check("5", maki_edges(0, MK_KK), c, -1, 0);      /* letting go never costs vitality */
    check("5", maki_edges(MK_KK, MK_HK), c, -1, 0);
    check("5", maki_edges(MK_KK, 0), air, -1, 0);
    check("214", maki_edges(MK_KK, 0), c, MK_SAKA, 2);
    check("236", maki_edges(MK_KK, 0), c, MK_TESSHIN, 0);
    c.vital = 0;
    check("5", maki_edges(MK_KK, 0), c, -1, 0);
    MakiInput in = motion("5", maki_edges(MK_KK, 0));
    for (int i = 0; i < MK_READY_TICKS; ++i) {
        is(&in, ground, MK_REPPU, 1);
        maki_input_step(&in, 5, 0);
    }
    is(&in, ground, -1, 0);
}

static int follow(const unsigned* held, int n, int* at) {
    MakiInput in = {0};
    for (int i = 1; i < n; ++i) {
        int k = maki_follow_step(&in, maki_presses(held[i], held[i - 1]));
        if (k >= 0) { *at = i; assert(!in.follow && !in.follow_wait); return k; }
    }
    return -1;
}

static void runs(void) {
    int at = 0;
    check("214", MK_HK, running(MK_RUN_FORWARD), MK_SAKA, 2);
    check("236", MK_LK, running(MK_RUN_BACK), MK_HAYAGAKE, 0);
    check("236", MK_LK, running(MK_RUN_FORWARD), -1, 0);
    check("214", MK_LK, running(MK_RUN_BACK), -1, 0);
    check("236", PUNCHES, running(MK_RUN_FORWARD), -1, 0);
    check("214", PUNCHES, running(MK_RUN_FORWARD), -1, 0);
    check("5", MK_KK | MK_BOTH_KICKS, running(MK_RUN_FORWARD), -1, 0);
    assert(maki_followup(MK_LK) == 0 && maki_followup(MK_KK) == 1 && maki_followup(MK_HK) == 2);
    assert(maki_followup(MK_LK | MK_MK) == 1 && maki_followup(0) == -1 && maki_followup(MK_PP) == -1);
    /* Letting go of the kick that began the run picks nothing. */
    assert(follow((unsigned[]){MK_HK, MK_HK, 0, 0, 0, 0}, 6, &at) == -1);
    assert(follow((unsigned[]){0, MK_LK, MK_LK, MK_LK, 0}, 5, &at) == 0 && at == 3);
    assert(follow((unsigned[]){0, MK_HK, 0, 0}, 4, &at) == 2 && at == 3);
    assert(follow((unsigned[]){0, MK_KK}, 2, &at) == 1 && at == 1);
    assert(follow((unsigned[]){0, MK_LK, MK_KK}, 3, &at) == 1 && at == 2);
    assert(follow((unsigned[]){0, MK_HK, MK_HK, MK_KK}, 4, &at) == 1 && at == 3);
    assert(follow((unsigned[]){0, MK_LK, 0, MK_HK}, 4, &at) == 1 && at == 3);
    assert(follow((unsigned[]){MK_HK, MK_KK}, 2, &at) == 1 && at == 1);     /* heavy held since the motion */
}

static MakiNormalAsk ask(int prev, int kick, int level, int lever) {
    return (MakiNormalAsk){.prev = (uint8_t)prev, .kick = (uint8_t)kick, .level = (uint8_t)level, .lever = (uint8_t)lever};
}

static void normals(void) {
    static const int limit[2][3] = {{32, 46, 58}, {48, 48, 42}};
    MakiNormalAsk a;
    MakiNormal n;
    for (int kick = 0; kick < 2; ++kick) {
        for (int lv = 0; lv < 3; ++lv) {
            for (int side = -1; side <= 1; side += 2) {
                a = ask(MK_NO_NORMAL, kick, lv, 0);
                a.distance = side * (limit[kick][lv] - 1);
                assert(maki_normal(&a).no == kick * 6 + lv * 2);
                a.distance = side * limit[kick][lv];
                assert(maki_normal(&a).no == kick * 6 + lv * 2 + 1);
            }
            a = ask(MK_NO_NORMAL, kick, lv, MK_LEVER_DOWN);
            a.crouch = 1;
            assert(maki_normal(&a).no == 12 + kick * 3 + lv);
            a = ask(MK_NO_NORMAL, kick, lv, 0);
            a.air = 1;
            assert(maki_normal(&a).no == 18 + kick * 3 + lv);
            a.diagonal = 1;
            n = maki_normal(&a);
            assert(n.no == 24 + kick * 3 + lv && n.level == lv && !n.half_x);
        }
    }
    /* Elbow: down + medium, or both punches for a medium from the first hit. */
    a = ask(MK_NO_NORMAL, 0, 1, MK_LEVER_DOWN | MK_LEVER_FORWARD);
    a.air = 1;
    n = maki_normal(&a);
    assert(n.no == MK_ELBOW && n.level == 1 && !n.half_x);
    a.level = 2;
    assert(maki_normal(&a).no == 20);
    a.both = a.diagonal = 1;
    n = maki_normal(&a);
    assert(n.no == MK_ELBOW && n.level == 1 && n.half_x);
    a.kick = 1;
    assert(maki_normal(&a).no == 29);
    /* The target chain, down to the kick or the throw. */
    for (int prev = 0; prev < 2; ++prev) {
        a = ask(prev, 0, 1, 0);
        n = maki_normal(&a);
        assert(n.no == MK_CHAIN_MP && n.advance == 16);
        a.cpu = 1;
        assert(maki_normal(&a).no == 2);
        a.cpu = 0;
        a.lever = MK_LEVER_FORWARD;
        assert(maki_normal(&a).no == 2);
    }
    a = ask(MK_CHAIN_MP, 0, 2, 0);
    n = maki_normal(&a);
    assert(n.no == MK_CHAIN_HP && n.advance == 16);
    a = ask(MK_CHAIN_HP, 1, 2, 0);
    n = maki_normal(&a);
    assert(n.no == MK_CHAIN_HK && n.advance == 8);
    a = ask(MK_CHAIN_HP, 0, 2, MK_LEVER_DOWN);
    a.crouch = 1;
    assert(maki_normal(&a).no == MK_CHAIN_THROW);
    a = ask(MK_CHAIN_MP, 0, 2, MK_LEVER_DOWN);
    a.crouch = 1;
    assert(maki_normal(&a).no == 14);      /* the launcher */
}

static void chains(void) {
    enum { LP, HP, LK, HK };
    const signed char* t = maki_chain(0, 0, 0, 0, 0);
    assert(t[LP] == 1 && t[HP] == 2 && t[LK] == 1 && t[HK] == 2);
    t = maki_chain(MK_CHAIN_MP, 1, 0, 0, 0);
    assert(t[LP] == -1 && t[HP] == 2 && t[LK] == -1 && t[HK] == 2);
    t = maki_chain(MK_CHAIN_HP, 2, 0, 0, 0);
    assert(t[LP] == -1 && t[HP] == -1 && t[LK] == -1 && t[HK] == 2);
    t = maki_chain(MK_CHAIN_HP, 2, 0, 0, MK_LEVER_DOWN);
    assert(t[HP] == 2 && t[HK] == -1);
    for (int i = 0; i < 4; ++i) {
        assert(maki_chain(MK_CHAIN_HP, 2, 0, 0, MK_LEVER_FORWARD)[i] == -1);
        assert(maki_chain(MK_CHAIN_HK, 2, 0, 1, 0)[i] == -1 && maki_chain(MK_CHAIN_THROW, 2, 0, 0, 0)[i] == -1);
        assert(maki_chain(MK_ELBOW, 1, 1, 0, 0)[i] == -1 && maki_chain(14, 2, 0, 0, 0)[i] == -1);
        assert(maki_chain(0, 7, 0, 0, 0)[i] == -1);
    }
    /* The Marvel series: LP LK LP LK, then a heavy. */
    assert(maki_chain(18, 0, 1, 0, 0)[LK] == 0 && maki_chain(21, 0, 1, 1, 0)[LP] == 1);
    assert(maki_chain(19, 1, 1, 0, 0)[LK] == 1 && maki_chain(22, 1, 1, 1, 0)[HP] == 2);
}

static void throws_(void) {
    for (int lever = 0; lever < 16; ++lever) {
        int side = lever == MK_LEVER_FORWARD || lever == MK_LEVER_BACK;
        assert(maki_throw(0, 0, 1, 0, lever) == (side ? MK_THROW_P : -1));
        assert(maki_throw(0, 0, 1, 1, lever) == (side ? MK_THROW_K : -1));
        assert(maki_throw(1, 0, 1, 1, lever) == (side || (lever & MK_LEVER_DOWN) ? MK_THROW_AIR : -1));
        assert(maki_throw(0, 1, 1, 0, lever) == -1 && maki_throw(1, 0, 0, 0, lever) == -1);
    }
}

static void ids(void) {
    assert(PL_MAKI == 63 && sizeof(MakiInput) <= 64);
    assert(MK_GENKO == 0 && MK_TENGU == 2 && MK_REPPU == 4 && MK_TESSHIN == 7 && MK_SAKA == 10 && MK_HASSOU_P == 18);
    for (int m = -1; m < MK_MOVES; ++m) {
        int hyper = m == MK_AJISAI || m == MK_RAKUYO || m == MK_TESSHIN || (m >= MK_AJISAI2 && m <= MK_TESSHIN3);
        assert(maki_is_hyper(m) == hyper);
        if (hyper) assert(maki_hyper(maki_hyper_base(m), maki_hyper_cost(m)) == m);
        else assert(maki_hyper_cost(m) == 1);
    }
    for (int i = 0; i < 3; ++i)
        for (int n = 1; n < 4; ++n) assert(maki_hyper_cost(maki_hyper(MK_AJISAI + i, n)) == n);
}

int main(void) {
    ids();
    specials();
    supers();
    no_double_motions();
    no_spins();
    timing();
    edges();
    pairs();
    reppu();
    runs();
    normals();
    chains();
    throws_();
    puts("maki_command ok");
    return 0;
}
