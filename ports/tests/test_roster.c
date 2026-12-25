#include <limits.h>
#include <stdio.h>
#include <string.h>
#include "fighter.h"
#include "team_roster.h"
#include "roster_reference.h"

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "%d: %s\n", __LINE__, #test); return 1; } } while (0)

/* In fighter ID order, including the reserved IDs 0x18 through 0x1a. */
static const char *const reference_names[] = {
    "RYU", "ZANGIEF", "GUILE", "MORRIGAN", "ANAKARIS", "STRIDER HIRYU", "CYCLOPS", "WOLVERINE",
    "PSYLOCKE", "ICEMAN", "ROGUE", "CAPTAIN AMERICA", "SPIDER-MAN", "HULK", "VENOM", "DOCTOR DOOM",
    "TRON BONNE", "JILL", "HAYATO", "RUBY HEART", "SONSON", "AMINGO", "MARROW", "CABLE",
    "", "", "", "CHUN-LI", "MEGA MAN", "ROLL", "AKUMA", "B.B. HOOD",
    "FELICIA", "CHARLIE", "SAKURA", "DAN", "CAMMY", "DHALSIM", "M. BISON", "KEN",
    "GAMBIT", "JUGGERNAUT", "STORM", "SABRETOOTH", "MAGNETO", "SHUMA-GORATH", "WAR MACHINE", "SILVER SAMURAI",
    "OMEGA RED", "SPIRAL", "COLOSSUS", "IRON MAN", "SENTINEL", "BLACKHEART", "THANOS", "JIN",
    "CAPTAIN COMMANDO", "BONE WOLVERINE", "SERVBOT"
};

int main(void) {
    static const int cost_totals[] = {4, 10, 14, 13, 10, 5};
    static const char name_chars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ .-";
    int costs[6] = {0}, playable = 0;
    CHECK(TEAM_ROSTER_VERSION == 1);
    CHECK(sizeof reference_cost == 0x3c);
    CHECK(sizeof reference_names / sizeof reference_names[0] == PL_SERVBOT + 1);
    CHECK(PL_WOLVERINE == 0x07 && PL_BONE_WOLVERINE == 0x39);
    CHECK(!team_fighter(INT_MIN) && !team_fighter(-1) && !team_fighter(INT_MAX));
    CHECK(!team_fighter(PL_ABYSS1) && !team_fighter(PL_ABYSS2) && !team_fighter(PL_ABYSS3));
    CHECK(strcmp(team_name(INT_MIN), "") == 0 && strcmp(team_name(-1), "") == 0);
    CHECK(strcmp(team_name(INT_MAX), "") == 0);
    CHECK(strlen(team_name(PL_CAPTAIN_COMMANDO)) == 16);
    for (int id = 0; id <= 255; ++id) {
        const TeamFighter *f = team_fighter(id);
        const char *name = team_name(id);
        CHECK(name && strcmp(name, id <= PL_SERVBOT ? reference_names[id] : "") == 0);
        if (id > 0x3a || reference_cost[id] == '-') {
            CHECK(!f && !*name);
            continue;
        }
        if (!f || f->cost != reference_cost[id] - '0') {
            fprintf(stderr, "Wrong roster entry for fighter 0x%02x\n", id);
            return 1;
        }
        size_t length = strlen(name);
        CHECK(length > 0 && length <= 16 && strspn(name, name_chars) == length);
        CHECK(name[0] != ' ' && name[length - 1] != ' ');
        for (int previous = 0; previous < id; ++previous)
            CHECK(strcmp(name, team_name(previous)) != 0);
        ++costs[f->cost];
        ++playable;
    }
    CHECK(playable == 56);
    CHECK(memcmp(costs, cost_totals, sizeof costs) == 0);
    return 0;
}
