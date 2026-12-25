#include <limits.h>
#include <stdio.h>
#include <string.h>
#include "fighter.h"
#include "team_rules.h"
#include "roster_reference.h"

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "%d: %s\n", __LINE__, #test); return 1; } } while (0)

static int check_trio(int first, int second, int third, int cost) {
    TeamDraft d = { .picks = {{ first, 0, 0 }, { second, 3, 1 }, { third, 5, 2 }},
                    .count = 2 };
    TeamDraft before = d;
    TeamVerdict preview = team_forecast(RULE_JWONG, &d, d.picks[2]);
    CHECK(memcmp(&before, &d, sizeof d) == 0);
    d.count = 3;
    before = d;
    TeamVerdict result = team_evaluate(RULE_JWONG, &d);
    CHECK(memcmp(&before, &d, sizeof d) == 0);
    CHECK(result.cost == cost && preview.cost == cost);
    CHECK(result.reason == (cost <= 7 ? TEAM_OK : TEAM_OVER_BUDGET));
    CHECK(result.can_finish == (cost <= 7));
    CHECK(result.sizes == (cost <= 7 ? 1 << 3 : 0));
    CHECK(result.calls == (cost <= 7 ? 7 : 0));
    CHECK(preview.reason == result.reason && preview.can_finish == result.can_finish);
    CHECK(preview.sizes == result.sizes && preview.calls == result.calls);
    return 0;
}

static int boundaries(void) {
    const int free_ids[] = { PL_CHUN_LI, PL_DAN, PL_ROLL, PL_SERVBOT };
    TeamDraft d = {0};
    TeamVerdict v = team_evaluate(RULE_JWONG, &d);
    CHECK(JWONG_BUDGET == 7 && v.reason == TEAM_OK && !v.can_finish && !v.cost);
    CHECK(!v.calls && v.sizes == (1 << 3));
    CHECK(team_evaluate(-1, &d).reason == TEAM_BAD_RULE);
    CHECK(team_evaluate(RULE_JWONG, NULL).reason == TEAM_BAD_COUNT);
    CHECK(team_forecast(RULE_JWONG, NULL, (TeamPick){0}).reason == TEAM_BAD_COUNT);
    for (int i = 0; i < 4; ++i) {
        v = team_forecast(RULE_JWONG, &d, (TeamPick){ .id = free_ids[i] });
        CHECK(v.reason == TEAM_OK && v.cost == 0 && !v.can_finish && !v.calls);
    }
    for (int n = 0; n < 2; ++n) {
        d.count = n ? INT_MAX : -1;
        CHECK(team_evaluate(RULE_JWONG, &d).reason == TEAM_BAD_COUNT);
        CHECK(team_forecast(RULE_JWONG, &d, (TeamPick){0}).reason == TEAM_BAD_COUNT);
    }
    d.count = 1;
    d.picks[0].id = PL_SENTINEL;
    TeamDraft original = d;
    v = team_forecast(RULE_JWONG, &d, (TeamPick){ .id = PL_KEN });
    CHECK(v.reason == TEAM_OVER_BUDGET && v.cost == 8 && !v.sizes && !v.can_finish && !v.calls);
    CHECK(memcmp(&original, &d, sizeof d) == 0);
    CHECK(team_forecast(RULE_JWONG, &d, d.picks[0]).reason == TEAM_DUPLICATE);
    CHECK(team_forecast(RULE_JWONG, &d, (TeamPick){ .id = PL_ABYSS1 }).reason == TEAM_BAD_ID);
    CHECK(team_forecast(RULE_JWONG, &d, (TeamPick){ .id = -1 }).reason == TEAM_BAD_ID);
    d.picks[1].id = PL_CAPTAIN_AMERICA;
    d.count = 2;
    v = team_evaluate(RULE_JWONG, &d);
    CHECK(v.reason == TEAM_OK && !v.can_finish && v.cost == 7 && v.sizes == (1 << 3));
    CHECK(team_forecast(RULE_JWONG, &d, d.picks[0]).reason == TEAM_DUPLICATE);
    d.count = 3;
    for (int color = 0; color < 6; ++color) {
        for (int type = 0; type < 3; ++type) {
            d.picks[2] = (TeamPick){ PL_ROLL, color, type };
            v = team_evaluate(RULE_JWONG, &d);
            CHECK(v.reason == TEAM_OK && v.can_finish && v.cost == 7);
        }
    }
    CHECK(team_forecast(RULE_JWONG, &d, d.picks[2]).reason == TEAM_BAD_COUNT);
    CHECK(!check_trio(PL_SENTINEL, PL_CAPTAIN_AMERICA, PL_ROLL, 7));
    CHECK(!check_trio(PL_IRON_MAN, PL_WOLVERINE, PL_BONE_WOLVERINE, 7));
    CHECK(!check_trio(PL_SERVBOT, PL_CHUN_LI, PL_DAN, 0));
    return 0;
}

int main(void) {
    int ids[56], count = 0, total = 0, legal = 0, exact = 0;
    CHECK(!boundaries());
    for (int id = 0; id < (int)sizeof reference_cost - 1; ++id) {
        if (reference_cost[id] == '-') continue;
        CHECK(count < 56);
        ids[count++] = id;
    }
    CHECK(count == 56);
    for (int i = 0; i < count; ++i) {
        for (int j = i + 1; j < count; ++j) {
            for (int k = j + 1; k < count; ++k) {
                int trio[] = {ids[i], ids[j], ids[k]};
                int cost = reference_cost[ids[i]] + reference_cost[ids[j]] + reference_cost[ids[k]] - 3 * '0';
                for (int n = 0; n < 3; ++n) {
                    int a = trio[n], b = trio[(n + 1) % 3], c = trio[(n + 2) % 3];
                    CHECK(!check_trio(a, b, c, cost) && !check_trio(a, c, b, cost));
                }
                ++total;
                legal += cost <= 7;
                exact += cost == 7;
            }
        }
    }
    printf("%d trios, %d legal, %d at seven points\n", total, legal, exact);
    CHECK(total == 27720 && legal == 13407 && exact == 4388);
    return 0;
}
