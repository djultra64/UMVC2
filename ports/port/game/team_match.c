#include "team_match.h"
#include "team_rules.h"

int team_set_lineup(int side, const TeamDraft *draft) {
    TeamLineup *lineup = session_lineup(side);
    if (!lineup) return 0;
    TeamVerdict v = team_evaluate(session_rules(), draft);
    if (!v.can_finish) return 0;
    TeamLineup next = { .count = draft->count, .calls = v.calls };
    for (int i = 0; i < next.count; ++i)
        next.member[i] = draft->picks[i];
    *lineup = next;
    return 1;
}

/* Native teams, including the three forms of Abyss, occupy all three slots. */
int team_size(int side) {
    if ((unsigned)side > 1) return 0;
    const TeamLineup *lineup = session_lineup(side);
    return lineup && lineup->count ? lineup->count : 3;
}

int team_has_slot(int side, int slot) {
    return (unsigned)slot < (unsigned)team_size(side);
}

/* The start demo can reorder the actual fighter data as well as the team
   pointers. Match the reserved fighter and type, never today's position. */
int team_call_allowed(int side, int id, int type) {
    if ((unsigned)side > 1) return 0;
    const TeamLineup *lineup = session_lineup(side);
    if (!lineup || !lineup->count) return 1;
    for (int i = 0; i < lineup->count; ++i) {
        const TeamPick *p = &lineup->member[i];
        if (p->id == id && p->type == type)
            return (lineup->calls >> i) & 1;
    }
    return 0;
}
