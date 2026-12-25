/* Mega Man: the recovery after the item is out ends four steps early, leaving at least one. */
#include "um_common.h"
#include "s_pl1c.c"

static PLAYER_WORK me, other;

static int recovery(int ultimate, const int *frames, int n)
{
    int steps = 0;

    um_ultimate = ultimate;
    um_fighter(&me, &other);
    um_fighter(&other, &me);
    PL1C_LW(&me)->item_ef_flag = 0xff;
    um_anim(&me, frames, n);
    um_stand_ret = 0;
    while (!um_stand_ret && steps < 100) {
        ++steps;
        item_sel_end(&me);
    }
    return steps;
}

int um_megaman(void)
{
    int before = um_failures;
    int one[1], k, n;
    const int split[] = { 3, 2, 4, 5 };    /* 14 steps in four frames */

    for (n = 1; n <= 16; ++n) {
        one[0] = n;
        CHECK(recovery(0, one, 1) == n);
        k = n > 4 ? n - 4 : 1;
        CHECK(recovery(1, one, 1) == k);
    }
    CHECK(recovery(0, split, 4) == 14);
    CHECK(recovery(1, split, 4) == 10);
    return um_failures - before;
}
