#include <stdio.h>
#include <string.h>

#include "fighter.h"
#include "roster_reference.h"
#include "team_rules.h"

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "%d: %s\n", __LINE__, #test); return 1; } } while (0)

static int check_verdict(TeamVerdict verdict, int finish) {
    CHECK(verdict.reason == TEAM_OK && verdict.cost == 0 && verdict.sizes == (1 << 3));
    CHECK(verdict.can_finish == finish && verdict.calls == (finish ? 7 : 0));
    return 0;
}

static int check_error(TeamVerdict verdict, enum TeamReason reason) {
    CHECK(verdict.reason == reason && !verdict.sizes && !verdict.can_finish && !verdict.calls);
    return 0;
}

static int limits(void) {
    TeamDraft draft = {0};
    const TeamPick lineup[] = {{PL_WOLVERINE, 0, 2}, {PL_BONE_WOLVERINE, 1, 0}, {PL_SENTINEL, 2, 1}};

    for (int i = 0; i < 3; ++i) {
        CHECK(!check_verdict(team_evaluate(RULE_ULTIMATE, &draft), 0));
        TeamDraft before = draft;
        CHECK(!check_verdict(team_forecast(RULE_ULTIMATE, &draft, lineup[i]), i == 2));
        CHECK(!memcmp(&before, &draft, sizeof draft));
        draft.picks[draft.count++] = lineup[i];
    }
    CHECK(!check_verdict(team_evaluate(RULE_ULTIMATE, &draft), 1));
    CHECK(!check_error(team_evaluate(RULE_ORIGINAL, &draft), TEAM_BAD_RULE));
    CHECK(!check_error(team_forecast(RULE_ULTIMATE, &draft, (TeamPick){0}), TEAM_BAD_COUNT));
    draft.count = 1;
    CHECK(!check_error(team_forecast(RULE_ULTIMATE, &draft, draft.picks[0]), TEAM_DUPLICATE));
    for (int id = PL_ABYSS1; id <= PL_ABYSS3; ++id)
        CHECK(!check_error(team_forecast(RULE_ULTIMATE, &draft, (TeamPick){ .id = id }), TEAM_BAD_ID));
    CHECK(!check_error(team_forecast(RULE_ULTIMATE, &draft, (TeamPick){ .id = -1 }), TEAM_BAD_ID));
    CHECK(!check_error(team_forecast(RULE_ULTIMATE, &draft, (TeamPick){ .id = PL_KEN, .type = -1 }), TEAM_BAD_TYPE));
    CHECK(!check_error(team_forecast(RULE_ULTIMATE, &draft, (TeamPick){ .id = PL_KEN, .type = 3 }), TEAM_BAD_TYPE));
    draft.count = 4;
    CHECK(!check_error(team_evaluate(RULE_ULTIMATE, &draft), TEAM_BAD_COUNT));
    draft.count = -1;
    CHECK(!check_error(team_evaluate(RULE_ULTIMATE, &draft), TEAM_BAD_COUNT));
    CHECK(!check_error(team_evaluate(RULE_ULTIMATE, NULL), TEAM_BAD_COUNT));
    CHECK(!check_error(team_forecast(RULE_ULTIMATE, NULL, (TeamPick){0}), TEAM_BAD_COUNT));
    return 0;
}

int main(void) {
    int ids[56], count = 0, sets = 0, lineups = 0;
    TeamDraft draft = { .count = 3 };

    CHECK(!limits());
    for (int id = 0; id <= PL_SERVBOT; ++id) {
        if (reference_cost[id] == '-') continue;
        CHECK(count < 56);
        ids[count++] = id;
    }
    CHECK(count == 56);
    for (int i = 0; i < count; ++i) {
        draft.picks[0].id = ids[i];
        for (int j = 0; j < count; ++j) {
            if (j == i) continue;
            draft.picks[1].id = ids[j];
            for (int k = 0; k < count; ++k) {
                if (k == i || k == j) continue;
                draft.picks[2].id = ids[k];
                sets += i < j && j < k;
                for (int assignment = 0; assignment < 27; ++assignment) {
                    draft.picks[0].type = assignment % 3;
                    draft.picks[1].type = assignment / 3 % 3;
                    draft.picks[2].type = assignment / 9;
                    CHECK(!check_verdict(team_evaluate(RULE_ULTIMATE, &draft), 1));
                    ++lineups;
                }
            }
        }
    }
    CHECK(sets == 27720 && lineups == 4490640);
    printf("%d trios, %d ordered lineups with assist types\n", sets, lineups);
    return 0;
}
