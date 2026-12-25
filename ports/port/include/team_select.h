/* The parked JWong mode's selector: one selection frame consumes both players' decisions before locking either
   team. Original and Ultimate both use the game's own select scene. */
#ifndef TEAM_SELECT_H
#define TEAM_SELECT_H

#include "team_rules.h"

enum PickPhase { PICK_GRID, PICK_ASSIST, PICK_REVIEW };
enum PickAction { PICK_NONE, PICK_FIGHTER, PICK_UP, PICK_DOWN, PICK_CONFIRM, PICK_UNDO, PICK_BACK, PICK_READY };
enum PickResult { SELECT_EDIT, SELECT_START, SELECT_LEAVE };

typedef struct {
    enum PickAction action;
    TeamPick pick;
} TeamInput;

typedef struct {
    TeamDraft draft[2];
    enum PickPhase phase[2];
    int cursor[2];           /* Fighter ID. Undo restores the last fighter here. */
    int rules;
    int sides;               /* Bit per side building a new team. */
    int training;            /* Single human's bit in Training, zero otherwise. */
    int leave;               /* Requesting side's bit until the other answers. */
    int locked;
    unsigned held[2];        /* Previous logical controls by physical player. */
} TeamSelection;

TeamSelection *session_selection(void);
void team_select_begin(TeamSelection *s, int rules, int sides, int training);
void team_select_join(TeamSelection *s, int side);
int team_selecting(const TeamSelection *s);
int team_focus(const TeamSelection *s, int id);
TeamVerdict team_preview(const TeamSelection *s, int side);
int team_confirmed(const TeamSelection *s);
enum PickResult team_step(TeamSelection *s, const TeamInput in[2]);

#endif
