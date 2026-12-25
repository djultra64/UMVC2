/* Exercise the shared and per-player selection masks without starting a game. */
#include <stdio.h>
#include "select.c"
#include "port_session.h"

#define CHECK(expr) do { \
    if (!(expr)) { \
        fprintf(stderr, "%d: %s (mode %d, rule %d, Unlock All %d, complete %d, clear %d, route %d, player %d)\n", \
                __LINE__, #expr, mode, rules, host_unlock, complete, cleared, personal, side + 1); \
        return 1; \
    } \
} while (0)

SYSTEM_WORK SystemWork;
SYSTEM_WORK *Sys = &SystemWork;
PLAYER_WORK pl_work[6];
NET_WORK net_w;
VMS_WORK vms_work;
int host_unlock;

static const Uint32 roster[2] = { 0xf8ffffff, 0x07ffffff };
static const Uint32 defaults[2] = { 0x00ffff77, 0x02000004 };
static const Uint8 teams[6] = { 28, 32, 1, 2, 4, 5 };

static int check_access(int mode, int rules, int unlock, int complete, int cleared, int personal) {
    SYSTEM_WORK profile;
    PLAYER_WORK players[6];
    unsigned int owned;
    unsigned int color;
    int ratio = rules != RULE_ORIGINAL;
    int temporary = unlock && (mode != HOME_ARCADE || ratio);
    int all_fighters = complete || ratio || temporary;
    int all_colors = complete || temporary;
    int side, word, id, i;

    memset(Sys, 0, sizeof *Sys);
    memset(&sel_w, 0, sizeof sel_w);
    memset(pl_work, 0, sizeof pl_work);
    Sys->home_mode = mode;
    Sys->arcade_clear = cleared;
    Sys->new_side = 3;
    Sys->char_open0 = complete ? roster[0] : 1u << 3;
    Sys->char_open1 = complete ? roster[1] : 1u << 4;
    Sys->char_open_all0 = complete ? roster[0] : 1u << 3;
    Sys->char_open_all1 = complete ? roster[1] : 1u << 4;
    pl_work[0].card_open[0] = pl_work[0].card_ex[0] = 1u << 7;
    pl_work[1].card_open[1] = pl_work[1].card_ex[1] = 1u << 5;
    for (i = 0; i < 6; ++i) {
        pl_work[i].pl_index = i;
        pl_work[i].load_type = teams[i];
    }
    __builtin_memcpy(&profile, Sys, sizeof profile);
    __builtin_memcpy(players, pl_work, sizeof players);
    host_unlock = unlock;
    session_begin(mode, rules);

    for (side = 0; side < 2; ++side) {
        if (personal)
            sel_pl_mask_set(&pl_work[side]);
        else
            sel_mask_set(side);

        CHECK(!!ARCADE_CLEAR == (cleared || temporary));
        CHECK(sel_w.same_flag == (!ratio && all_fighters && all_colors));
        for (word = 0; word < 2; ++word) {
            owned = (word == 0 ? Sys->char_open0 : Sys->char_open1);
            color = (word == 0 ? Sys->char_open_all0 : Sys->char_open_all1);
            for (i = 0; i < 2; ++i) {
                if (!personal || i == side) {
                    owned |= players[i].card_open[word];
                    color |= players[i].card_ex[word];
                }
            }

            CHECK(sel_w.char_free[side][word] == (all_fighters ? roster[word] : owned | defaults[word]));
            CHECK(sel_w.char_ex[side][word] == (all_colors ? roster[word] : color));
            if (personal) {
                /* Returning to a side's draft also keeps its assigned team visible. */
                for (i = side; i < 6; i += 2) {
                    id = teams[i];
                    if (id / 32 == word)
                        owned |= 1u << (id % 32);
                }
            }
            CHECK(sel_w.char_open[side][word] == (all_fighters ? roster[word] : owned | defaults[word]));
        }

        if (all_fighters) {
            PLAYER_WORK fighter;
            int available = 0;
            memset(&fighter, 0, sizeof fighter);
            for (id = 0; id < 64; ++id) {
                fighter.load_type = id;
                if (sel_char_ck(&fighter, side))
                    ++available;
                CHECK(!!sel_char_ck(&fighter, side) == (id < 59 && (id < 24 || id > 26)));
            }
            CHECK(available == 56);
        }

        if (ratio) {
            PLAYER_WORK fighter;
            memset(&fighter, 0, sizeof fighter);
            fighter.load_type = side == 0 ? 3 : 36;
            CHECK(sel_color_get(&pl_work[side], &fighter, 0x80) == 4);
            fighter.load_type = 8;
            CHECK(sel_color_get(&pl_work[side], &fighter, 0x80) == (all_colors ? 4 : 2));
        }
        CHECK(__builtin_memcmp(&profile, Sys, sizeof profile) == 0);
        CHECK(__builtin_memcmp(players, pl_work, sizeof players) == 0);
    }

    if (ratio) {
        PLAYER_WORK fighter;
        memset(&fighter, 0, sizeof fighter);
        fighter.load_type = 8;
        side = 0;
        sel_char_take(&fighter, side);
        CHECK(!sel_char_ck(&fighter, side));
        CHECK(sel_char_ck(&fighter, side ^ 1));
    }
    session_end();
    return 0;
}

int main(void) {
    const int modes[] = { HOME_ARCADE, HOME_TRAINING, HOME_VERSUS, HOME_SCORE };
    int i, rules, unlock, complete, cleared, personal;

    for (i = 0; i < sizeof modes / sizeof modes[0]; ++i) {
        for (rules = RULE_ORIGINAL; rules <= RULE_ULTIMATE; ++rules) {
            if (modes[i] == HOME_SCORE && rules != RULE_ORIGINAL)
                continue;
            for (unlock = 0; unlock <= 1; ++unlock)
                for (complete = 0; complete <= 1; ++complete)
                    for (cleared = 0; cleared <= 1; ++cleared)
                        for (personal = 0; personal <= 1; ++personal)
                            if (check_access(modes[i], rules, unlock, complete, cleared, personal))
                                return 1;
        }
    }
    return 0;
}
