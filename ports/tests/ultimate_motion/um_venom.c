/* Venom: the recovery of a kick throw that went through ends two steps early, leaving at least one. */
#include "um_common.h"
#include "s_pl0e.c"

static PLAYER_WORK me, other;

/* the steps nml_k_end takes to hand the fighter back, for an animation of the given frames */
static int recovery(int ultimate, const int *frames, int n)
{
    int steps = 0;

    um_ultimate = ultimate;
    um_fighter(&me, &other);
    um_fighter(&other, &me);
    um_anim(&me, frames, n);
    um_stand_ret = 0;
    while (!um_stand_ret && steps < 100) {
        ++steps;
        nml_k_end(&me);
    }
    return steps;
}

int um_venom(void)
{
    int before = um_failures;
    int one[1], k, n;
    const int split[] = { 3, 2, 4 };       /* 9 steps in three frames */
    const int ragged[] = { 1, 1, 5, 1 };   /* 8 steps, the short frames at both ends */

    for (n = 1; n <= 12; ++n) {
        one[0] = n;
        CHECK(recovery(0, one, 1) == n);
        k = n > 2 ? n - 2 : 1;
        CHECK(recovery(1, one, 1) == k);
    }
    CHECK(recovery(0, split, 3) == 9);
    CHECK(recovery(1, split, 3) == 7);
    CHECK(recovery(0, ragged, 4) == 8);
    CHECK(recovery(1, ragged, 4) == 6);
    return um_failures - before;
}
