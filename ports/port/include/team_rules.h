#ifndef TEAM_RULES_H
#define TEAM_RULES_H

#include "port_session.h"

#define JWONG_BUDGET 7

enum TeamReason {
    TEAM_OK,
    TEAM_BAD_RULE,
    TEAM_BAD_COUNT,
    TEAM_BAD_ID,
    TEAM_DUPLICATE,
    TEAM_OVER_BUDGET,
    TEAM_BAD_TYPE
};

typedef struct {
    enum TeamReason reason;
    int cost;
    int sizes; /* Bit N allows the draft to finish at size N after any required picks. */
    int can_finish; /* The current draft can be confirmed as is. */
    int calls; /* Bit N allows a call from fighter N in the draft. */
} TeamVerdict;

TeamVerdict team_evaluate(int rules, const TeamDraft *draft);
TeamVerdict team_forecast(int rules, const TeamDraft *draft, TeamPick pick);

#endif
