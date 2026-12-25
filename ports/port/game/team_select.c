#include "team_select.h"

static void reset_side(TeamSelection *s, int side) {
    s->draft[side] = (TeamDraft){0};
    s->phase[side] = PICK_GRID;
    s->cursor[side] = -1;
}

void team_select_begin(TeamSelection *s, int rules, int sides, int training) {
    *s = (TeamSelection){ .rules = rules, .sides = training ? 3 : sides, .training = training };
    reset_side(s, 0);
    reset_side(s, 1);
}

void team_select_join(TeamSelection *s, int side) {
    if ((unsigned)side > 1) return;
    reset_side(s, side);
    s->sides |= 1 << side;
    s->leave = s->locked = 0;
}

int team_selecting(const TeamSelection *s) {
    if (s->locked) return 0;
    if (s->training)
        return s->draft[s->training - 1].ready ? s->training ^ 3 : s->training;
    return s->sides;
}

int team_focus(const TeamSelection *s, int id) {
    int mask = 0;
    int active = team_selecting(s);
    if (id < 0) return 0;
    for (int side = 0; side < 2; ++side)
        if ((active & (1 << side)) && s->phase[side] == PICK_GRID && s->cursor[side] == id)
            mask |= 1 << side;
    return mask;
}

TeamVerdict team_preview(const TeamSelection *s, int side) {
    const TeamDraft *d = &s->draft[side];
    if (s->phase[side] == PICK_GRID)
        return team_forecast(s->rules, d, (TeamPick){ .id = s->cursor[side] });
    return team_evaluate(s->rules, d);
}

static int valid_pick(TeamPick pick) {
    return (unsigned)pick.color < 6 && (unsigned)pick.type < 3;
}

static int complete(const TeamSelection *s, int side) {
    const TeamDraft *d = &s->draft[side];
    TeamVerdict v = team_evaluate(s->rules, d);
    if (s->phase[side] != PICK_REVIEW || !v.can_finish) return 0;
    for (int i = 0; i < d->count; ++i)
        if (!valid_pick(d->picks[i])) return 0;
    return 1;
}

int team_confirmed(const TeamSelection *s) {
    if (s->leave || !s->sides) return 0;
    for (int side = 0; side < 2; ++side)
        if ((s->sides & (1 << side)) && (!s->draft[side].ready || !complete(s, side))) return 0;
    return 1;
}

static void undo(TeamSelection *s, int side) {
    TeamDraft *d = &s->draft[side];
    TeamPick *last = &d->picks[--d->count];
    s->cursor[side] = last->id;
    *last = (TeamPick){0};
    d->ready = 0;
    s->phase[side] = PICK_GRID;
}

static void withdraw(TeamSelection *s, int side) {
    s->draft[side].ready = 0;
}

static void edit(TeamSelection *s, int side, TeamInput in) {
    TeamDraft *d = &s->draft[side];
    if (d->ready) {
        if (in.action == PICK_BACK || in.action == PICK_READY || in.action == PICK_UNDO)
            withdraw(s, side);
        return;
    }
    if (in.action == PICK_BACK || in.action == PICK_UNDO) {
        if (d->count) undo(s, side);
        else if (s->training && s->training != (1 << side))
            withdraw(s, side ^ 1);
        else s->leave |= 1 << side;
        return;
    }
    switch (s->phase[side]) {
    case PICK_GRID: {
        if (in.action != PICK_FIGHTER || !valid_pick(in.pick)) return;
        TeamVerdict v = team_forecast(s->rules, d, in.pick);
        if (v.reason != TEAM_OK) return;
        s->cursor[side] = in.pick.id;
        d->picks[d->count++] = in.pick;
        s->phase[side] = PICK_ASSIST;
        break;
    }
    case PICK_ASSIST: {
        TeamPick *last = &d->picks[d->count - 1];
        if (in.action == PICK_UP || in.action == PICK_DOWN)
            last->type = (last->type + (in.action == PICK_UP ? 2 : 1)) % 3;
        if (in.action == PICK_CONFIRM) {
            TeamVerdict v = team_evaluate(s->rules, d);
            if (v.reason != TEAM_OK) return;
            s->phase[side] = v.can_finish ? PICK_REVIEW : PICK_GRID;
        }
        break;
    }
    case PICK_REVIEW:
        if (in.action == PICK_READY && complete(s, side)) d->ready = 1;
        break;
    }
}

enum PickResult team_step(TeamSelection *s, const TeamInput in[2]) {
    if (s->locked) return SELECT_START;
    if (s->leave) {
        int other = s->leave == 1 ? 1 : 0;
        if (in[0].action == PICK_BACK || in[1].action == PICK_BACK) s->leave = 0;
        else if (in[other].action == PICK_CONFIRM) return SELECT_LEAVE;
        return SELECT_EDIT;
    }
    /* Both commands use the same active mask, including the frame where
       Training hands the controls to the other side. */
    int active = team_selecting(s);
    for (int side = 0; side < 2; ++side)
        if (active & (1 << side)) edit(s, side, in[side]);
    if (s->leave) {
        if (s->training || s->sides != 3 || s->leave == 3 || !s->draft[s->leave == 1 ? 1 : 0].count)
            return SELECT_LEAVE;
        return SELECT_EDIT;
    }
    if (!team_confirmed(s)) return SELECT_EDIT;
    s->locked = 1;
    return SELECT_START;
}
