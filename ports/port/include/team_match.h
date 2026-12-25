#ifndef TEAM_MATCH_H
#define TEAM_MATCH_H

#include "port_session.h"

/* Snapshot at team commit. New drafts and the engine's mutable team order
   must never change the permissions of a side that keeps playing. */
typedef struct {
    TeamPick member[3];
    int count;
    int calls;
} TeamLineup;

TeamLineup *session_lineup(int side);
int team_set_lineup(int side, const TeamDraft *draft);
int team_size(int side);
int team_has_slot(int side, int slot);
int team_call_allowed(int side, int id, int type);

#endif
