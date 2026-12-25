#include <stdio.h>
#include <string.h>

#include "fighter.h"
#include "team_cpu.h"
#include "team_roster.h"
#include "team_rules.h"

#define CHECK(e) do { if (!(e)) { fprintf(stderr, "%d: %s\n", __LINE__, #e); return 1; } } while (0)
#define FIGHTER_BIT(id) (UINT64_C(1) << (id))

static int legal(int rules, const TeamDraft *s, int size) {
    TeamVerdict v = team_evaluate(rules, s);
    if (!s->ready || s->count != size || !v.can_finish || v.calls != 7)
        return 0;
    for (int i = 0; i < size; ++i) {
        TeamPick p = s->picks[i];
        if (!team_fighter(p.id) || (unsigned)p.color >= 6 || (unsigned)p.type >= 3)
            return 0;
    }
    return 1;
}

static int defeated_count(const TeamDraft *draft, uint64_t defeated) {
    int count = 0;
    for (int i = 0; i < draft->count; ++i)
        count += (defeated >> draft->picks[i].id) & 1;
    return count;
}

static int size_and_seeds(void) {
    CHECK(!team_cpu_size(RULE_ORIGINAL, 0));
    CHECK(team_cpu_size(RULE_JWONG, 100) == 3);
    CHECK(team_cpu_size(RULE_ULTIMATE, 0) == 3);
    CHECK(team_cpu_size(RULE_ULTIMATE, 1) == 3);
    CHECK(team_cpu_size(RULE_ULTIMATE, 2) == 3);
    CHECK(team_cpu_size(RULE_ULTIMATE, 3) == 3);
    for (int rules = RULE_JWONG; rules <= RULE_ULTIMATE; ++rules) {
        uint64_t points = 0;
        for (uint32_t i = 0; i < 96; ++i) {
            const int size = team_cpu_size(rules, i);
            const uint32_t seed = i * UINT32_C(2654435761);
            TeamDraft p1 = {0}, p2 = p1;
            CHECK(team_cpu_complete(rules, &p1, size, seed, 0, NULL));
            CHECK(legal(rules, &p1, size));
            CHECK(team_cpu_complete(rules, &p2, size, seed, 0, NULL));
            CHECK(!memcmp(&p1, &p2, sizeof p1));
            points |= FIGHTER_BIT(p1.picks[0].id);
        }
        CHECK(points & (points - 1));  /* Seeds select more than one point fighter. */
    }
    return 0;
}

static int roster_coverage(void) {
    int seen[PL_SERVBOT + 1] = {0};
    for (uint32_t i = 0; i < 4096; ++i) {
        TeamDraft d = {0};
        CHECK(team_cpu_complete(RULE_ULTIMATE, &d, 3, i * UINT32_C(2654435761), 0, NULL));
        ++seen[d.picks[0].id];
    }
    for (int id = 0; id <= PL_SERVBOT; ++id) {
        const TeamFighter *f = team_fighter(id);
        if (f) CHECK(seen[id] > 32 && seen[id] < 128);
        else CHECK(!seen[id]);
    }
    return 0;
}

static int exhausted_rosters(void) {
    const uint64_t only_cable = ~FIGHTER_BIT(PL_CABLE);
    const uint64_t only_a = ~(FIGHTER_BIT(PL_STRIDER) | FIGHTER_BIT(PL_DOOM));
    const uint64_t jwong_fresh = ~(FIGHTER_BIT(PL_RYU) | FIGHTER_BIT(PL_MAGNETO) | FIGHTER_BIT(PL_STORM));
    TeamDraft draft = {0};
    CHECK(team_cpu_complete(RULE_ULTIMATE, &draft, 3, UINT32_MAX, only_cable, NULL));
    CHECK(legal(RULE_ULTIMATE, &draft, 3) && defeated_count(&draft, only_cable) == 2);

    draft = (TeamDraft){0};
    CHECK(team_cpu_complete(RULE_ULTIMATE, &draft, 3, 456, only_a, NULL));
    CHECK(legal(RULE_ULTIMATE, &draft, 3) && defeated_count(&draft, only_a) == 1);

    draft = (TeamDraft){0};
    CHECK(team_cpu_complete(RULE_JWONG, &draft, 3, 789, jwong_fresh, NULL));
    CHECK(legal(RULE_JWONG, &draft, 3) && defeated_count(&draft, jwong_fresh) == 1);

    draft = (TeamDraft){0};
    for (int size = 0; size != 3; ++size)
        CHECK(!team_cpu_complete(RULE_ULTIMATE, &draft, size, 33, UINT64_MAX, NULL));
    CHECK(team_cpu_complete(RULE_ULTIMATE, &draft, 3, 33, UINT64_MAX, NULL));
    CHECK(legal(RULE_ULTIMATE, &draft, 3) && defeated_count(&draft, UINT64_MAX) == 3);
    return 0;
}

static int drafts_and_focus(void) {
    TeamDraft draft = { .picks = {{PL_RYU, 4, 2}, {PL_PSYLOCKE, 3, 0}}, .count = 2 };
    const TeamDraft duo = draft;
    const TeamPick focus = { PL_TRON, 2, 2 };
    CHECK(!team_cpu_complete(RULE_ULTIMATE, &draft, 2, 4, 0, &focus));
    CHECK(!memcmp(&draft, &duo, sizeof draft));
    CHECK(team_cpu_complete(RULE_ULTIMATE, &draft, 3, 4, 0, &focus));
    CHECK(legal(RULE_ULTIMATE, &draft, 3));
    CHECK(!memcmp(draft.picks, duo.picks, 2 * sizeof(TeamPick)));
    CHECK(!memcmp(&draft.picks[2], &focus, sizeof focus));
    const TeamDraft complete = draft;
    CHECK(team_cpu_complete(RULE_ULTIMATE, &draft, 3, 7, UINT64_MAX, NULL));
    CHECK(!memcmp(&draft, &complete, sizeof draft));

    draft = duo;
    const TeamPick over_budget = { PL_DOOM, 0, 0 };
    CHECK(team_cpu_complete(RULE_JWONG, &draft, 3, 4, 0, &over_budget));
    CHECK(draft.picks[2].id != PL_DOOM && legal(RULE_JWONG, &draft, 3));

    draft = (TeamDraft){0};
    const TeamPick cable = { PL_CABLE, 1, 0 };
    CHECK(team_cpu_complete(RULE_ULTIMATE, &draft, 3, 888, 0, &cable));
    CHECK(draft.picks[0].id == PL_CABLE && legal(RULE_ULTIMATE, &draft, 3));

    draft = (TeamDraft){0};
    const TeamPick boss = { PL_ABYSS3, 0, 0 };
    CHECK(team_cpu_complete(RULE_ULTIMATE, &draft, 3, 44, 0, &boss));
    CHECK(legal(RULE_ULTIMATE, &draft, 3));

    draft = (TeamDraft){ .picks = {{PL_STRIDER, 1, 1}, {PL_DOOM, 2, 1}}, .count = 2 };
    TeamDraft forbidden = draft;
    CHECK(team_cpu_complete(RULE_ULTIMATE, &draft, 3, 5, 0, NULL));
    CHECK(legal(RULE_ULTIMATE, &draft, 3));
    draft = forbidden;
    CHECK(!team_cpu_complete(RULE_JWONG, &draft, 3, 5, 0, NULL));
    CHECK(!memcmp(&draft, &forbidden, sizeof draft));
    draft.picks[1] = draft.picks[0];
    CHECK(!team_cpu_complete(RULE_ULTIMATE, &draft, 3, 5, 0, NULL));
    draft = duo;
    draft.picks[1].type = -1;
    CHECK(!team_cpu_complete(RULE_JWONG, &draft, 3, 5, 0, NULL));
    CHECK(!team_cpu_complete(RULE_ULTIMATE, &draft, 3, 5, 0, NULL));
    CHECK(!team_cpu_complete(RULE_ORIGINAL, &draft, 3, 5, 0, NULL));
    return 0;
}

int main(void) {
    return size_and_seeds() || roster_coverage() || exhausted_rosters() || drafts_and_focus();
}
