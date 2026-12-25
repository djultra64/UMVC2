#include <stdio.h>
#include <stdlib.h>

#include "timing.h"
#include "s_pl1c.c"

COL_WORK col_work[128];

typedef struct {
    int request;
    int end;
} ItemTiming;

static int spawn_requests;
static int spawn_count;
static int selected_item;
static int pool_available;

/* Observe precisely how often the native animation requests an item helper.
   Holding the helper in the work pool is enough for the command's busy check. */
PLAYER_WORK *pls1c_04_set(PLAYER_WORK *p, Uint8 item)
{
    static PLAYER_WORK helper;

    ++spawn_requests;
    selected_item = item;
    if (!pool_available) return NULL;
    ++spawn_count;
    PL1C_LW(p)->item_ef_flag = 0xff;
    return &helper;
}

static int select_item(PLAYER_WORK *megaman, int item)
{
    static Uint8 (*const command[])(PLAYER_WORK *) = {
        item_sel_ball_ck, item_sel_tornado_ck, item_sel_shield_ck,
    };
    static const Uint16 direction[][3] = {
        { KEY_DOWN, KEY_DOWN | KEY_FORWARD, KEY_FORWARD },
        { KEY_FORWARD, KEY_DOWN, KEY_DOWN | KEY_FORWARD },
        { KEY_DOWN, KEY_DOWN | KEY_BACK, KEY_BACK },
    };

    timing_input(megaman, direction[item][0]);
    CHECK(!command[item](megaman));
    timing_input(megaman, direction[item][1]);
    CHECK(!command[item](megaman));
    timing_input(megaman, direction[item][2] | KEY_LK);
    return command[item](megaman);
}

static ItemTiming item_selection(const PlayerData *data, int side, int rules, int item,
                                 int stop_before_spawn, int available)
{
    PLAYER_WORK *megaman = timing_fighter(data, rules, side, PL_MEGAMAN);
    ItemTiming timing = {0};
    int step;

    megaman->col_adrs = timing_part(data, 2);
    megaman->col_cnt = col_cnt_tbl[PL_MEGAMAN];
    megaman->col_no = col_no_tbl[megaman->work_no];
    selected_item = -1;
    spawn_requests = spawn_count = 0;
    pool_available = available;
    CHECK(select_item(megaman, item));
    CHECK(megaman->act_st == N_SPECIAL && megaman->pl_sp_type == pl1c_sp_item_sel);
    timing_input(megaman, 0);
    for (step = 1; step <= 100; ++step) {
        if (step == stop_before_spawn) {
            act_st_set(megaman, N_DAMAGE);
            CHECK(!spawn_requests && !PL1C_LW(megaman)->item_ef_flag);
            return timing;
        }
        sp_item_sel(megaman);
        CHECK(spawn_requests <= 1);
        if (spawn_requests && !timing.request) {
            timing.request = step;
            CHECK(selected_item == item);
        }
        if (megaman->act_st == N_STAND) {
            timing.end = step;
            break;
        }
    }
    CHECK(spawn_requests == 1 && spawn_count == available);
    CHECK(timing.request > 0 && timing.end > timing.request);
    CHECK(select_item(megaman, item) == !available);
    CHECK(spawn_requests == 1);
    return timing;
}

void test_megaman(const char *disc)
{
    PlayerData data = timing_load(disc, "PL1C_DAT.BIN");
    int side, item;

    for (side = 0; side < 2; ++side) {
        for (item = 0; item < 3; ++item) {
            ItemTiming original = item_selection(&data, side, RULE_ORIGINAL, item, 0, 1);
            ItemTiming ultimate = item_selection(&data, side, RULE_ULTIMATE, item, 0, 1);
            ItemTiming original_full = item_selection(&data, side, RULE_ORIGINAL, item, 0, 0);
            ItemTiming ultimate_full = item_selection(&data, side, RULE_ULTIMATE, item, 0, 0);

            printf("P%d Mega Man item %d: spawn %d -> %d, recovery %d -> %d\n",
                   side + 1, item, original.request, ultimate.request,
                   original.end - original.request, ultimate.end - ultimate.request);
            CHECK(original.request == 12 && original.end == 28);
            CHECK(ultimate.request == original.request && ultimate.end == original.end - 4);
            CHECK(original_full.request == original.request && original_full.end == original.end);
            printf("  full work pool recovery %d -> %d\n",
                   original_full.end - original_full.request,
                   ultimate_full.end - ultimate_full.request);
            CHECK(ultimate_full.request == original.request && ultimate_full.end == original.end);
            item_selection(&data, side, RULE_ORIGINAL, item, original.request, 1);
            item_selection(&data, side, RULE_ULTIMATE, item, ultimate.request, 1);
        }
    }
    free(data.data);
}
