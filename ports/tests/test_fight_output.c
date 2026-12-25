#include <stdio.h>
#include <string.h>
/* Keep the console's unsigned-long declaration separate from i686 libc's size_t. */
#define memset console_memset
#include "player.h"
#undef memset
#include "team_match.h"
#include "osc.c"

#define CHECK(expr) do { \
    if (!(expr)) { \
        fprintf(stderr, "Line %d: %s\n", __LINE__, #expr); \
        return 1; \
    } \
} while (0)

extern void host_fight(HOST_FIGHT *fight);

SYSTEM_WORK SystemWork;
VS_SYS_WORK vs_sys_work;
PLAYER_WORK pl_work[6];
Uint8 stage_no;

static const TeamDraft trio = {
    .picks = {{PL_RYU, 0, 0}, {PL_KEN, 0, 1}, {PL_ROGUE, 0, 2}},
    .count = 3
};

static void set_works(void)
{
    SystemWork.r_no_0 = 2;
    SystemWork.r_no_1 = 1;
    SystemWork.r_no_2 = 2;
    SystemWork.r_no_3 = 3;
    SystemWork.r_no_4 = 2;
    vs_sys_work.vs_st = VS_FIGHT;
    vs_sys_work.round_time = 90;
    vs_sys_work.gauge_level[0] = 2;
    stage_no = 5;
    for (int i = 0; i < 6; ++i) {
        PLAYER_WORK *p = &pl_work[i];
        p->pl_no = i & 1;
        p->work_no = i;
        p->team_no = i >> 1;
        p->pl_type = PL_RYU;
        p->pl_personal = 2;
        p->vital_new = 72;
        p->vital_red = 110;
        p->be_flag = 1;
        p->act_st = N_SUPER;
    }
}

static uint32_t osc_u32(const char *p)
{
    uint32_t word;
    memcpy(&word, p, sizeof word);
    return ntohl(word);
}

static const char *osc_next_string(const char *s)
{
    return s + ((strlen(s) + 4) & ~(size_t)3);
}

/* Read back the actual OSC message encoded by add_team. */
static const char *message(const char *path, const char *tags)
{
    for (int i = 0; i + 4 <= pos;) {
        uint32_t size = osc_u32(buf + i);
        if (!size || size > (uint32_t)(pos - i - 4))
            return NULL;
        const char *addr = buf + i + 4;
        if (!strcmp(path, addr)) {
            const char *type = osc_next_string(addr);
            return strcmp(tags, type) ? NULL : osc_next_string(type);
        }
        i += 4 + size;
    }
    return NULL;
}

static int int_slot(const char *path, const char *tags, int slot, uint32_t value)
{
    const char *p = message(path, tags);
    return p && osc_u32(p + 4 * slot) == value;
}

static int osc_trios(HOST_FIGHT *fight)
{
    pos = 0;
    add_team(0, &fight->team[0]);
    add_team(1, &fight->team[1]);
    CHECK(pos < (int)sizeof buf);
    CHECK(int_slot("/mvc2/p1/char", ",iii", 0, PL_RYU));
    CHECK(int_slot("/mvc2/p1/char", ",iii", 1, PL_KEN));
    CHECK(int_slot("/mvc2/p1/char", ",iii", 2, PL_ROGUE));
    CHECK(int_slot("/mvc2/p1/assist", ",iii", 2, 2));
    CHECK(int_slot("/mvc2/p1/place", ",iii", 2, 2));
    CHECK(int_slot("/mvc2/p1/health", ",fff", 0, UINT32_C(0x3f000000))); /* 1/2 */
    CHECK(int_slot("/mvc2/p1/point", ",i", 0, 0));
    CHECK(int_slot("/mvc2/p1/hyper", ",i", 0, 1));
    const char *name = message("/mvc2/p1/name", ",sss");
    CHECK(name && !strcmp(name, "Ryu"));
    CHECK(!strcmp(osc_next_string(name), "Ken"));
    CHECK(!strcmp(osc_next_string(osc_next_string(name)), "Rogue"));
    CHECK(int_slot("/mvc2/p2/char", ",iii", 0, PL_RYU)); /* KO still has identity */
    CHECK(int_slot("/mvc2/p2/char", ",iii", 2, PL_ROGUE));
    CHECK(int_slot("/mvc2/p2/point", ",i", 0, 1));
    CHECK(int_slot("/mvc2/p2/health", ",fff", 0, 0));
    return 0;
}

int main(void)
{
    HOST_FIGHT fight;

    set_works();
    session_begin(HOME_VERSUS, RULE_ORIGINAL);
    memset(&fight, 0xa5, sizeof fight);
    host_fight(&fight);
    CHECK(fight.fight && fight.scene == HOST_SCENE_FIGHT && fight.vs_st == VS_FIGHT);
    CHECK(fight.stage_no == 5 && fight.round_time == 90 && fight.team[0].gauge_level == 2);
    CHECK(fight.team[0].pl[2].pl_type == PL_RYU && fight.team[0].pl[2].vital == 72);

    session_begin(HOME_VERSUS, RULE_JWONG);
    CHECK(team_set_lineup(0, &trio) && team_set_lineup(1, &trio));
    host_fight(&fight);
    CHECK(fight.team[1].pl[2].pl_type == PL_RYU && fight.team[1].pl[2].in_hyper);

    session_begin(HOME_VERSUS, RULE_ULTIMATE);
    CHECK(team_set_lineup(0, &trio) && team_set_lineup(1, &trio));
    for (int i = 0; i < 6; ++i) {
        pl_work[i].pl_type = trio.picks[i / 2].id;
        pl_work[i].pl_personal = trio.picks[i / 2].type;
    }
    pl_work[0].act_st = 0;
    pl_work[1].vital_new = pl_work[1].vital_red = 0;
    pl_work[1].team_no = 1;
    pl_work[3].team_no = 0;
    host_fight(&fight);
    CHECK(fight.team[0].pl[2].pl_type == PL_ROGUE && fight.team[0].pl[2].vital == 72);
    CHECK(fight.team[1].pl[1].team_no == 0 && fight.team[1].pl[1].vital == 72);
    CHECK(!osc_trios(&fight));

    set_works();
    session_begin(HOME_ARCADE, RULE_ULTIMATE);
    CHECK(team_set_lineup(0, &trio));
    pl_work[1].pl_type = PL_ABYSS1;
    pl_work[3].pl_type = PL_ABYSS2;
    pl_work[5].pl_type = PL_ABYSS3;
    host_fight(&fight);
    CHECK(fight.team[0].pl[2].pl_type == PL_RYU && fight.team[0].pl[2].vital == 72);
    CHECK(fight.team[1].pl[0].pl_type == PL_ABYSS1);
    CHECK(fight.team[1].pl[1].pl_type == PL_ABYSS2);
    CHECK(fight.team[1].pl[2].pl_type == PL_ABYSS3);

    SystemWork.r_no_0 = 1;
    SystemWork.r_no_1 = 5;
    SystemWork.r_no_2 = 1;
    host_fight(&fight);
    CHECK(fight.fight && fight.scene == HOST_SCENE_DEMO);
    CHECK(fight.team[0].pl[2].pl_type == PL_RYU && fight.team[0].pl[2].vital == 72);

    SystemWork.r_no_2 = 0;
    host_fight(&fight);
    CHECK(!fight.fight && fight.scene == HOST_SCENE_ATTRACT);
    CHECK(!fight.vs_st && !fight.team[0].pl[0].vital && !fight.team[1].pl[2].in_hyper);
    return 0;
}
