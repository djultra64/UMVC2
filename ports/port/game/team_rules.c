#include "team_roster.h"
#include "team_rules.h"

TeamVerdict team_evaluate(int rules, const TeamDraft *draft) {
    int i, j, cost = 0;

    if (rules != RULE_JWONG && rules != RULE_ULTIMATE)
        return (TeamVerdict){ .reason = TEAM_BAD_RULE };
    if (!draft || draft->count < 0 || draft->count > 3)
        return (TeamVerdict){ .reason = TEAM_BAD_COUNT };

    for (i = 0; i < draft->count; ++i) {
        int id = draft->picks[i].id;
        const TeamFighter *fighter = team_fighter(id);

        if (!fighter)
            return (TeamVerdict){ .reason = TEAM_BAD_ID };
        for (j = 0; j < i; ++j) {
            if (draft->picks[j].id == id)
                return (TeamVerdict){ .reason = TEAM_DUPLICATE };
        }
        if (rules == RULE_JWONG)
            cost += fighter->cost;
        else if ((unsigned)draft->picks[i].type >= 3)
            return (TeamVerdict){ .reason = TEAM_BAD_TYPE };
    }

    if (cost > JWONG_BUDGET)
        return (TeamVerdict){ .reason = TEAM_OVER_BUDGET, .cost = cost };

    return (TeamVerdict){
        .reason = TEAM_OK,
        .cost = cost,
        .sizes = 1 << 3,
        .can_finish = draft->count == 3,
        .calls = draft->count == 3 ? 7 : 0
    };
}

TeamVerdict team_forecast(int rules, const TeamDraft *draft, TeamPick pick) {
    TeamDraft next;

    if (rules != RULE_JWONG && rules != RULE_ULTIMATE)
        return (TeamVerdict){ .reason = TEAM_BAD_RULE };
    if (!draft || draft->count < 0 || draft->count >= 3)
        return (TeamVerdict){ .reason = TEAM_BAD_COUNT };

    next = *draft;
    next.picks[next.count++] = pick;
    return team_evaluate(rules, &next);
}
