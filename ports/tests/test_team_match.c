#include <stdio.h>

#include "fighter.h"
#include "player.h"
#include "team_match.h"
#include "team_select.h"

#define CHECK(e) do { if (!(e)) { fprintf(stderr, "%d: %s\n", __LINE__, #e); return 1; } } while (0)

static const TeamDraft team = {
    .picks = {{PL_WOLVERINE, 0, 2}, {PL_BONE_WOLVERINE, 2, 0}, {PL_STORM, 1, 1}},
    .count = 3
};

int main(void) {
    static const int modes[] = {HOME_VERSUS, HOME_ARCADE, HOME_TRAINING};
    CHECK(!team_has_slot(-1, 0) && !team_has_slot(2, 0));
    CHECK(!team_set_lineup(0, &team));
    for (unsigned m = 0; m < sizeof modes / sizeof modes[0]; ++m) {
        session_begin(modes[m], RULE_ULTIMATE);
        CHECK(team_set_lineup(0, &team) && team_set_lineup(1, &team));
        team_select_begin(session_selection(), RULE_ULTIMATE, 1, 0);
        for (int side = 0; side < 2; ++side) {
            const TeamLineup *lineup = session_lineup(side);
            CHECK(lineup->count == 3 && lineup->calls == 7);
            for (int slot = -1; slot <= 3; ++slot) {
                CHECK(team_has_slot(side, slot) == ((unsigned)slot < 3));
                if ((unsigned)slot >= 3) continue;
                TeamPick p = team.picks[slot];
                CHECK(team_call_allowed(side, p.id, p.type));
                CHECK(!team_call_allowed(side, p.id, (p.type + 1) % 3));
            }
            CHECK(!team_call_allowed(side, PL_CABLE, 0));
            TeamDraft bad = team;
            for (int count = 0; count <= 4; ++count) {
                if (count == 3) continue;
                bad.count = count;
                CHECK(!team_set_lineup(side, &bad));
            }
            bad.count = 3;
            bad.picks[2] = bad.picks[0];
            CHECK(!team_set_lineup(side, &bad));
            bad.picks[2] = (TeamPick){PL_STORM, 0, 3};
            CHECK(!team_set_lineup(side, &bad));
            CHECK(team_size(side) == 3 && lineup->calls == 7);
            CHECK(team_call_allowed(side, PL_STORM, 1));
        }
        session_resume(modes[m]);
        CHECK(team_size(0) == 3 && session_lineup(0)->calls == 7);
        CHECK(team_size(1) == 3 && session_lineup(1)->calls == 7);
    }
    session_finish();
    CHECK(team_size(0) == 3 && team_size(1) == 3);
    session_begin(HOME_TRAINING, RULE_ORIGINAL);
    CHECK(!team_set_lineup(1, &team));
    CHECK(team_has_slot(1, 2) && team_call_allowed(1, PL_RYU, 0));
    return 0;
}
