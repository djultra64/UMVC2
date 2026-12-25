/* Strider's wall command and teleport, and Bison's two jumping specials: what the stick must hold on the press. */
#include "um_common.h"
#include "pl05_def.h"
#include "pl26_def.h"

extern void pl05_com_ck(PLAYER_WORK *w);
extern void pl26_com_ck(PLAYER_WORK *w);

#define D  KEY_DOWN
#define B  KEY_BACK
#define F  KEY_FORWARD
#define U  KEY_UP

static PLAYER_WORK me, other;

static void reset(int ultimate, int cpu)
{
    um_ultimate = ultimate;
    um_fighter(&me, &other);
    um_fighter(&other, &me);
    me.cpu_flag = cpu;
}

/* a step: the pad, then the commands. Returns the special that began, or -1. */
static int run(void (*com_ck)(PLAYER_WORK *), Uint16 held)
{
    um_pad(&me, held);
    me.pl_sp_type = 0xff;
    me.act_st = N_STAND;
    com_ck(&me);
    return me.act_st == N_SPECIAL || me.act_st == N_SUPER ? me.pl_sp_type : -1;
}

/* the stick steps then a button: the sp that began on the last step, or -1 */
static int strider(int ultimate, const Uint16 *steps, int n)
{
    int i, r = -1;

    reset(ultimate, 0);
    for (i = 0; i < n; ++i) {
        int s = run(pl05_com_ck, steps[i]);
        if (s != -1)
            r = s;
    }
    return r;
}

static void strider_tests(void)
{
    const Uint16 wall_back[]  = { D, D | B, B, B | KEY_LP };
    const Uint16 wall_free[]  = { D, D | B, B, 0, KEY_LP };
    const Uint16 wall_again[] = { D, D | B, B, 0, KEY_LP, B | KEY_LP, B };
    const Uint16 warp_diag[]  = { B, D, D | B, D | B | KEY_LK };
    const Uint16 warp_free[]  = { B, D, D | B, 0, KEY_LK };
    const Uint16 warp_back[]  = { B, D, D | B, B | KEY_LK };
    const Uint16 walk_wall[]  = { B, D, D | B, B | KEY_LP };
    const Uint16 walk_wall2[] = { B, B, B, D, D | B, B | KEY_HP };

    /* Original: the stick at the press does not matter */
    CHECK(strider(0, wall_back, 4) == pl05_sp_kabe);
    CHECK(strider(0, wall_free, 5) == pl05_sp_kabe);
    CHECK(strider(0, warp_back, 4) == pl05_sp_warp);
    CHECK(strider(0, walk_wall, 4) == pl05_sp_warp);
    /* Ultimate: the wall command needs straight back as punch is pressed */
    CHECK(strider(1, wall_back, 4) == pl05_sp_kabe);
    CHECK(strider(1, wall_free, 5) == -1);
    CHECK(strider(1, wall_again, 7) == pl05_sp_kabe);   /* a later press with back still fits the window */
    /* the teleport keeps its diagonal and anything but straight back */
    CHECK(strider(1, warp_diag, 4) == pl05_sp_warp);
    CHECK(strider(1, warp_free, 5) == pl05_sp_warp);
    CHECK(strider(1, warp_back, 4) == pl05_sp_vajra);   /* the same quarter circle is Vajra with a kick */
    /* the walk back into a quarter circle ends in the wall, not in the teleport */
    CHECK(strider(1, walk_wall, 4) == pl05_sp_kabe);
    CHECK(strider(1, walk_wall2, 6) == pl05_sp_kabe);
}

static void strider_cpu_tests(void)
{
    int i, s;

    /* the computer's requests need no stick, in either rules */
    for (i = 0; i < 2; ++i) {
        reset(i, 1);
        me.cpu_sp_flag = 1;
        me.cpu_sp_no = pl05_sp_kabe;
        um_pad(&me, 0);
        pl05_com_ck(&me);
        s = me.act_st == N_SPECIAL ? me.pl_sp_type : -1;
        CHECK(s == pl05_sp_kabe);
        reset(i, 1);
        me.cpu_sp_flag = 1;
        me.cpu_sp_no = pl05_sp_warp;
        um_pad(&me, B);
        pl05_com_ck(&me);
        s = me.act_st == N_SUPER ? me.pl_sp_type : -1;
        CHECK(s == pl05_sp_warp);
    }
}

/* Bison */
static int bison(int ultimate, const Uint16 *steps, int n, int *head_step, int *skull_step)
{
    int i, r = -1;

    reset(ultimate, 0);
    for (i = 0; i < n; ++i) {
        int s = run(pl26_com_ck, steps[i]);
        if (s != -1)
            r = s;
    }
    if (head_step)
        *head_step = me.com_w4.step;
    if (skull_step)
        *skull_step = me.com_w5.step;
    return r;
}

/* the 34-step charge, the release and up, then the rest */
static int charge(Uint16 *steps, const Uint16 *rest, int n)
{
    int i;

    for (i = 0; i < 34; ++i)
        steps[i] = D;
    for (i = 0; i < n; ++i)
        steps[34 + i] = rest[i];
    return 34 + n;
}

static void bison_tests(void)
{
    Uint16 s[64];
    const Uint16 held_up[]  = { U, U | KEY_LK };
    const Uint16 let_go[]   = { U, 0, KEY_LK };
    const Uint16 let_go_p[] = { U, 0, KEY_HP };
    const Uint16 diag[]     = { U, U | F | KEY_LK };
    const Uint16 up_back[]  = { U, U | B | KEY_HP };
    const Uint16 late[]     = { U, 0, 0, 0, 0, 0, 0, 0, 0, U | KEY_LK };
    int n, head, skull;

    /* Original: the button after up is enough */
    n = charge(s, let_go, 3);
    CHECK(bison(0, s, n, 0, 0) == pl26_sp_head);
    n = charge(s, let_go_p, 3);
    CHECK(bison(0, s, n, 0, 0) == pl26_sp_skull);
    /* Ultimate: up, or an upward diagonal, held on the press */
    n = charge(s, held_up, 2);
    CHECK(bison(1, s, n, 0, 0) == pl26_sp_head);
    n = charge(s, diag, 2);
    CHECK(bison(1, s, n, 0, 0) == pl26_sp_head);
    n = charge(s, up_back, 2);
    CHECK(bison(1, s, n, 0, 0) == pl26_sp_skull);
    n = charge(s, late, 10);
    CHECK(bison(1, s, n, 0, 0) == pl26_sp_head);
    /* up let go: the press is a normal, and only that move's command is spent */
    n = charge(s, let_go, 3);
    CHECK(bison(1, s, n, &head, &skull) == -1);
    CHECK(head == 0);
    CHECK(skull != 0);      /* the skull's command still waits for its punch */
    n = charge(s, let_go_p, 3);
    CHECK(bison(1, s, n, &head, &skull) == -1);
    CHECK(skull == 0);
    CHECK(head != 0);
    /* the jump of the air is not spent by the refusal */
    n = charge(s, let_go, 3);
    reset(1, 0);
    me.pl_stance = STANCE_AIR;
    me.pos.y = 100.0f;
    {
        int i;
        for (i = 0; i < n; ++i)
            run(pl26_com_ck, s[i]);
    }
    CHECK(me.jump_com_cnt == 0);
}

static void bison_cpu_tests(void)
{
    int i;

    for (i = 0; i < 2; ++i) {
        reset(i, 1);
        me.cpu_sp_flag = 1;
        me.cpu_sp_no = pl26_sp_head;
        um_pad(&me, 0);
        pl26_com_ck(&me);
        CHECK(me.act_st == N_SPECIAL && me.pl_sp_type == pl26_sp_head);
        reset(i, 1);
        me.cpu_sp_flag = 1;
        me.cpu_sp_no = pl26_sp_skull;
        um_pad(&me, 0);
        pl26_com_ck(&me);
        CHECK(me.act_st == N_SPECIAL && me.pl_sp_type == pl26_sp_skull);
    }
}

int um_input(void)
{
    int before = um_failures;

    strider_tests();
    strider_cpu_tests();
    bison_tests();
    bison_cpu_tests();
    return um_failures - before;
}
