#ifndef TEAM_ROSTER_H
#define TEAM_ROSTER_H

#define TEAM_ROSTER_VERSION 1

typedef struct {
    int cost;
    const char *name;
} TeamFighter;

const TeamFighter *team_fighter(int id);
/* Uppercase English HUD label, at most 16 characters. Empty for unavailable IDs. */
const char *team_name(int id);

#endif
