#include <stdio.h>
#include "fighter.h"
#include "team_select.h"

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "%d: %s\n", __LINE__, #test); return 1; } } while (0)

static enum PickResult act(TeamSelection *s, int side, enum PickAction action) {
    TeamInput in[2] = {0};
    in[side].action = action;
    return team_step(s, in);
}

static enum PickResult pick(TeamSelection *s, int side, int id, int color) {
    TeamInput in[2] = {0};
    in[side] = (TeamInput){ PICK_FIGHTER, { id, color, 0 } };
    return team_step(s, in);
}

static int same_draft(const TeamDraft *a, const TeamDraft *b) {
    if (a->count != b->count || a->ready != b->ready)
        return 0;
    for (int i = 0; i < 3; ++i) {
        if (a->picks[i].id != b->picks[i].id || a->picks[i].color != b->picks[i].color
            || a->picks[i].type != b->picks[i].type)
            return 0;
    }
    return 1;
}

static int make_trio(TeamSelection *s, int side) {
    const int ids[] = { PL_SENTINEL, PL_CAPTAIN_AMERICA, PL_ROLL };

    for (int i = 0; i < 3; ++i) {
        CHECK(pick(s, side, ids[i], side * 3 + i) == SELECT_EDIT);
        CHECK(s->phase[side] == PICK_ASSIST && s->cursor[side] == ids[i]);
        CHECK(act(s, side, PICK_CONFIRM) == SELECT_EDIT);
        CHECK(s->phase[side] == (i < 2 ? PICK_GRID : PICK_REVIEW));
    }
    CHECK(s->draft[side].count == 3);
    CHECK(team_preview(s, side).can_finish && team_preview(s, side).cost == 7);
    return 0;
}

static int cancel_and_retry(void) {
    TeamSelection s = {0};
    team_select_begin(&s, RULE_JWONG, 3, 0);
    CHECK(team_selecting(&s) == 3);

    TeamInput mirror[2] = {
        { PICK_FIGHTER, { PL_SENTINEL, 0, 0 } },
        { PICK_FIGHTER, { PL_SENTINEL, 5, 0 } }
    };
    CHECK(team_step(&s, mirror) == SELECT_EDIT);
    CHECK(s.draft[0].count == 1 && s.draft[1].count == 1);
    CHECK(s.phase[0] == PICK_ASSIST && s.phase[1] == PICK_ASSIST);
    CHECK(s.draft[0].picks[0].id == PL_SENTINEL && s.draft[1].picks[0].id == PL_SENTINEL);
    CHECK(s.draft[0].picks[0].color == 0 && s.draft[1].picks[0].color == 5);
    CHECK(team_preview(&s, 0).cost == 5);

    CHECK(act(&s, 0, PICK_UP) == SELECT_EDIT);
    CHECK(s.draft[0].picks[0].type == 2 && s.draft[1].picks[0].type == 0);
    CHECK(act(&s, 0, PICK_DOWN) == SELECT_EDIT);
    CHECK(s.draft[0].picks[0].type == 0);
    TeamDraft rival = s.draft[1];
    CHECK(act(&s, 0, PICK_BACK) == SELECT_EDIT);
    CHECK(s.phase[0] == PICK_GRID && s.draft[0].count == 0 && s.cursor[0] == PL_SENTINEL);
    CHECK(s.phase[1] == PICK_ASSIST && same_draft(&rival, &s.draft[1]));
    s.cursor[0] = PL_ROLL;
    CHECK(team_preview(&s, 0).reason == TEAM_OK && team_preview(&s, 0).cost == 0);

    CHECK(pick(&s, 0, PL_SENTINEL, 2) == SELECT_EDIT);
    CHECK(s.draft[0].count == 1 && s.draft[0].picks[0].type == 0);
    CHECK(act(&s, 0, PICK_CONFIRM) == SELECT_EDIT);
    CHECK(s.phase[0] == PICK_GRID);
    TeamDraft saved = s.draft[0];
    s.cursor[0] = PL_KEN;
    CHECK(team_preview(&s, 0).reason == TEAM_OVER_BUDGET && team_preview(&s, 0).cost == 8);
    CHECK(pick(&s, 0, PL_KEN, 1) == SELECT_EDIT);
    CHECK(s.phase[0] == PICK_GRID && same_draft(&saved, &s.draft[0]));
    s.cursor[0] = PL_SENTINEL;
    CHECK(team_preview(&s, 0).reason == TEAM_DUPLICATE);
    CHECK(pick(&s, 0, PL_SENTINEL, 1) == SELECT_EDIT);
    CHECK(s.phase[0] == PICK_GRID && same_draft(&saved, &s.draft[0]));
    CHECK(same_draft(&rival, &s.draft[1]));

    CHECK(pick(&s, 0, PL_CAPTAIN_AMERICA, 3) == SELECT_EDIT);
    CHECK(act(&s, 0, PICK_DOWN) == SELECT_EDIT);
    CHECK(s.draft[0].picks[1].type == 1);
    CHECK(act(&s, 0, PICK_CONFIRM) == SELECT_EDIT);
    s.cursor[0] = PL_ROLL;
    CHECK(team_preview(&s, 0).cost == 7 && team_preview(&s, 0).can_finish);
    CHECK(act(&s, 0, PICK_UNDO) == SELECT_EDIT);
    CHECK(s.draft[0].count == 1 && s.cursor[0] == PL_CAPTAIN_AMERICA);
    s.cursor[0] = PL_ROLL;
    CHECK(team_preview(&s, 0).cost == 5 && !team_preview(&s, 0).can_finish);
    CHECK(pick(&s, 0, PL_CAPTAIN_AMERICA, 4) == SELECT_EDIT);
    CHECK(s.draft[0].count == 2 && s.draft[0].picks[1].type == 0 && s.draft[0].picks[1].color == 4);
    CHECK(team_preview(&s, 0).cost == 7 && same_draft(&rival, &s.draft[1]));
    return 0;
}

static int all_colors(void) {
    for (int color = 0; color < 6; ++color) {
        TeamSelection s = {0};
        team_select_begin(&s, RULE_JWONG, 1, 0);
        CHECK(pick(&s, 0, PL_ROLL, color) == SELECT_EDIT);
        CHECK(s.draft[0].count == 1 && s.draft[0].picks[0].color == color);
        CHECK(act(&s, 0, PICK_CONFIRM) == SELECT_EDIT);
        CHECK(s.draft[0].picks[0].color == color);
    }
    return 0;
}

static int ready_and_lock(void) {
    TeamSelection s = {0};
    const TeamInput ready[2] = {{ .action = PICK_READY }, { .action = PICK_READY }};
    const TeamInput withdraw_and_ready[2] = {{ .action = PICK_BACK }, { .action = PICK_READY }};
    const TeamInput undo[2] = {{ .action = PICK_UNDO }, { .action = PICK_BACK }};
    team_select_begin(&s, RULE_JWONG, 3, 0);
    CHECK(!make_trio(&s, 0) && !make_trio(&s, 1));

    CHECK(act(&s, 0, PICK_READY) == SELECT_EDIT);
    CHECK(s.draft[0].ready && !s.draft[1].ready);
    CHECK(team_step(&s, withdraw_and_ready) == SELECT_EDIT);
    CHECK(!s.locked && !s.draft[0].ready && s.draft[1].ready);
    CHECK(team_step(&s, ready) == SELECT_EDIT);
    CHECK(!s.locked && s.draft[0].ready && !s.draft[1].ready);
    CHECK(act(&s, 0, PICK_READY) == SELECT_EDIT);
    CHECK(!s.draft[0].ready && !s.draft[1].ready);

    CHECK(team_step(&s, ready) == SELECT_START);
    CHECK(s.locked && team_confirmed(&s) && team_selecting(&s) == 0);
    TeamDraft left = s.draft[0], right = s.draft[1];
    CHECK(team_step(&s, undo) == SELECT_START);
    CHECK(pick(&s, 1, PL_CHUN_LI, 5) == SELECT_START);
    CHECK(same_draft(&left, &s.draft[0]) && same_draft(&right, &s.draft[1]));
    return 0;
}

static int leave_versus(void) {
    TeamSelection s = {0};
    team_select_begin(&s, RULE_JWONG, 3, 0);
    CHECK(!make_trio(&s, 1));
    TeamDraft rival = s.draft[1];

    CHECK(act(&s, 0, PICK_BACK) == SELECT_EDIT && s.leave == 1);
    CHECK(act(&s, 1, PICK_BACK) == SELECT_EDIT && s.leave == 0);
    CHECK(s.phase[1] == PICK_REVIEW && same_draft(&rival, &s.draft[1]));
    CHECK(act(&s, 0, PICK_BACK) == SELECT_EDIT && s.leave == 1);
    CHECK(act(&s, 1, PICK_CONFIRM) == SELECT_LEAVE);
    return 0;
}

static int training(int player) {
    TeamSelection s = {0};
    int human = 1 << player;
    int dummy = player ^ 1;
    team_select_begin(&s, RULE_JWONG, human, human);
    CHECK(team_selecting(&s) == human);
    CHECK(!make_trio(&s, player));
    TeamDraft reviewed = s.draft[player];

    CHECK(act(&s, player, PICK_READY) == SELECT_EDIT);
    CHECK(team_selecting(&s) == (1 << dummy));
    CHECK(act(&s, dummy, PICK_BACK) == SELECT_EDIT);
    CHECK(team_selecting(&s) == human);
    CHECK(s.phase[player] == PICK_REVIEW && same_draft(&reviewed, &s.draft[player]));
    CHECK(!s.draft[dummy].count);

    CHECK(act(&s, player, PICK_READY) == SELECT_EDIT);
    CHECK(!make_trio(&s, dummy));
    CHECK(act(&s, dummy, PICK_READY) == SELECT_START);
    CHECK(team_confirmed(&s));
    return 0;
}

static int arcade_and_join(void) {
    TeamSelection s = {0};
    team_select_begin(&s, RULE_JWONG, 1, 0);
    CHECK(team_selecting(&s) == 1);
    CHECK(!make_trio(&s, 0));
    CHECK(act(&s, 0, PICK_READY) == SELECT_START);
    CHECK(team_confirmed(&s));

    team_select_begin(&s, RULE_JWONG, 3, 0);
    CHECK(!make_trio(&s, 0) && !make_trio(&s, 1));
    CHECK(act(&s, 0, PICK_READY) == SELECT_EDIT);
    TeamDraft incumbent = s.draft[0];
    team_select_join(&s, 1);
    CHECK(same_draft(&incumbent, &s.draft[0]) && s.phase[0] == PICK_REVIEW);
    CHECK(s.draft[1].count == 0 && !s.draft[1].ready && s.phase[1] == PICK_GRID);
    CHECK(!make_trio(&s, 1));
    CHECK(act(&s, 1, PICK_READY) == SELECT_START);
    return 0;
}

static int validate_before_start(void) {
    const TeamPick invalid[] = {
        { PL_ROLL, 6, 0 },
        { PL_ROLL, 0, 3 },
        { PL_SENTINEL, 0, 0 }
    };

    for (int i = 0; i < 3; ++i) {
        TeamSelection s = {0};
        team_select_begin(&s, RULE_JWONG, 3, 0);
        CHECK(!make_trio(&s, 0) && !make_trio(&s, 1));
        CHECK(act(&s, 0, PICK_READY) == SELECT_EDIT && s.draft[0].ready);
        TeamPick valid = s.draft[0].picks[2];
        s.draft[0].picks[2] = invalid[i];
        CHECK(act(&s, 1, PICK_READY) == SELECT_EDIT);
        CHECK(!s.locked && !team_confirmed(&s));

        s.draft[0].picks[2] = valid;
        s.draft[1].ready = 0;
        s.draft[1].picks[2] = invalid[i];
        CHECK(act(&s, 1, PICK_READY) == SELECT_EDIT);
        CHECK(!s.draft[1].ready && !s.locked && !team_confirmed(&s));
    }
    return 0;
}

/* Two players point to one tile. Refusing one side does not cancel
   the other's legal focus, type, color or later confirmation. */
static int shared_focus(void) {
    TeamSelection s;
    team_select_begin(&s, RULE_JWONG, 3, 0);
    CHECK(team_focus(&s, -1) == 0);
    CHECK(pick(&s, 0, PL_RUBY_HEART, 1) == SELECT_EDIT);
    CHECK(act(&s, 0, PICK_CONFIRM) == SELECT_EDIT);
    TeamDraft first = s.draft[0];
    s.cursor[0] = s.cursor[1] = PL_CABLE;
    CHECK(team_focus(&s, PL_CABLE) == 3);
    CHECK(team_preview(&s, 0).reason == TEAM_OVER_BUDGET && team_preview(&s, 0).cost == 8);
    CHECK(team_preview(&s, 1).reason == TEAM_OK && team_preview(&s, 1).cost == 5);
    TeamInput both[2] = {
        { PICK_FIGHTER, { PL_CABLE, 3, 0 } }, { PICK_FIGHTER, { PL_CABLE, 3, 0 } }
    };
    CHECK(team_step(&s, both) == SELECT_EDIT);
    CHECK(team_focus(&s, PL_CABLE) == 1 && same_draft(&first, &s.draft[0]));
    CHECK(s.draft[1].count == 1 && s.draft[1].picks[0].color == 3);
    CHECK(act(&s, 1, PICK_DOWN) == SELECT_EDIT);
    CHECK(act(&s, 1, PICK_BACK) == SELECT_EDIT && team_focus(&s, PL_CABLE) == 3);
    CHECK(team_step(&s, both) == SELECT_EDIT && team_focus(&s, PL_CABLE) == 1);
    CHECK(act(&s, 1, PICK_CONFIRM) == SELECT_EDIT);
    CHECK(s.draft[1].count == 1 && !s.draft[1].picks[0].type);
    CHECK(same_draft(&first, &s.draft[0]));
    s.cursor[1] = PL_RUBY_HEART;
    CHECK(team_focus(&s, PL_CABLE) == 1 && team_focus(&s, PL_RUBY_HEART) == 2);
    CHECK(act(&s, 0, PICK_UNDO) == SELECT_EDIT);
    CHECK(team_focus(&s, PL_RUBY_HEART) == 3);
    return 0;
}

int main(void) {
    CHECK(!shared_focus());
    CHECK(!cancel_and_retry());
    CHECK(!all_colors());
    CHECK(!ready_and_lock());
    CHECK(!leave_versus());
    CHECK(!training(0) && !training(1));
    CHECK(!arcade_and_join());
    CHECK(!validate_before_start());
    return 0;
}
