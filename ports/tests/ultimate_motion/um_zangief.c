/* Zangief: from the seventh step of the dash a new back brakes into the recovery before the throw is tried. */
#include "um_common.h"
#include "pl_char.h"

extern void pl01_dash(PLAYER_WORK *w);

static PLAYER_WORK me, other;
static const int frames[] = { 99 };

/* the dash from its move routine; back pressed anew on press_at (0: never) and held from hold_from (0: never).
   Returns the step the brake began on, 0 for none, -1 when the throw began. */
static int dash(int ultimate, int mech, int cpu, int press_at, int hold_from, int catchable)
{
    int n;

    um_ultimate = ultimate;
    um_fighter(&me, &other);
    um_fighter(&other, &me);
    um_anim(&me, frames, 1);
    me.armor_flag = mech;
    me.cpu_flag = cpu;
    me.routine_2 = 1;
    me.timer0 = 30;
    um_catch_calls = 0;
    um_char_sets = 0;
    for (n = 1; n <= 29; ++n) {
        Uint16 held = 0;

        if (hold_from && n >= hold_from)
            held |= KEY_BACK;
        if (press_at && n >= press_at && n < press_at + 2)
            held |= KEY_BACK;
        um_pad(&me, held);
        um_catch_ck = catchable && n >= 7;     /* the opponent comes into reach on step 7 */
        pl01_dash(&me);
        if (me.routine_2 == 0)
            return -1;
        if (me.routine_2 == 2)
            return n;
    }
    return 0;
}

int um_zangief(void)
{
    int before = um_failures;

    /* Original: a dash runs its 30 steps whatever the stick does */
    CHECK(dash(0, 0, 0, 10, 0, 0) == 0);
    CHECK(dash(0, 0, 0, 0, 0, 0) == 0);
    CHECK(dash(0, 0, 0, 10, 0, 1) == -1);
    /* Ultimate: new back from step 7 on brakes at once, into the whole recovery */
    CHECK(dash(1, 0, 0, 7, 0, 0) == 7);
    CHECK(um_char_set_group == Char_Catch && um_char_set_no == 5);
    CHECK(dash(1, 0, 0, 8, 0, 0) == 8);
    CHECK(dash(1, 0, 0, 29, 0, 0) == 29);
    /* the first six steps stay committed */
    CHECK(dash(1, 0, 0, 1, 0, 0) == 0);
    CHECK(dash(1, 0, 0, 6, 0, 0) == 0);
    /* back held from before is not new */
    CHECK(dash(1, 0, 0, 0, 3, 0) == 0);
    CHECK(dash(1, 0, 0, 0, 7, 0) == 7);     /* held from step 7 is new on step 7 */
    /* the brake comes before the throw check: the throw is not tried on that step */
    CHECK(dash(1, 0, 0, 7, 0, 1) == 7);
    CHECK(um_catch_calls == 6);             /* steps 1 to 6 only */
    CHECK(dash(1, 0, 0, 0, 0, 1) == -1);    /* with no back the throw still comes */
    /* Mecha Zangief and the computer's requests are as they were */
    CHECK(dash(1, 1, 0, 7, 0, 0) == 0);
    CHECK(dash(1, 0, 1, 7, 0, 0) == 0);
    return um_failures - before;
}
