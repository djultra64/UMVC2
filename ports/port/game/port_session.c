/* Keep the two drafts and the rule in both rollback formats. No file or device state here. */
#include "player.h"
#include "naomi_state.h"
#include "port_session.h"
#include "port_secret.h"
#include "port_actions.h"
#include "team_select.h"
#include "team_match.h"

static struct {
    int active;
    int mode;
    int rules;
    TeamSelection selection;
    int settlement_eligible;
    TeamLineup lineup[2];
    Rematch rematch;
    unsigned stages[STAGE_PLACES / 32];
    int stage_next;     /* the decided place and one; 0 none */
    int fight_frames;
    int points;
    int boss;           /* last: linux_ultimate_arcade.py reads it there */
} session;

void session_state(STATE_ADD add) {
    add(&session, sizeof session, "session");
}

void session_end(void) {
    memset(&session, 0, sizeof session);
}

void session_begin(int mode, int rules) {
    session_end();
    if (rules < RULE_ORIGINAL || rules > RULE_ULTIMATE)
        return;
    switch (mode) {
    case HOME_ARCADE:
    case HOME_VERSUS:
    case HOME_TRAINING:
        break;
    case HOME_SCORE:
    case HOME_NETWORK:
        rules = RULE_ORIGINAL;
        break;
    default:
        return;
    }
    session.active = 1;
    session.mode = mode;
    session.rules = rules;
}

int session_mode(void) {
    return session.active ? session.mode : -1;
}

int session_rules(void) {
    return session.rules;
}

void session_set_boss(int boss) {
    session.boss = !!boss;
}

int ultimate_active(void) {
    return session.rules == RULE_ULTIMATE && !session.boss;
}

TeamDraft *session_draft(int side) {
    return session.active && (side == 0 || side == 1) ? &session.selection.draft[side] : NULL;
}

TeamLineup *session_lineup(int side) {
    return session.active && (unsigned)side < 2 ? &session.lineup[side] : NULL;
}

TeamSelection *session_selection(void) {
    return &session.selection;
}

Rematch *session_rematch(void) {
    return &session.rematch;
}

void session_stage_reset(void) {
    memset(session.stages, 0, sizeof session.stages);
    session.stage_next = 0;
}

void session_stage_decided(int place) {
    session.stage_next = (unsigned)place < STAGE_PLACES ? place + 1 : 0;
}

void session_stage_fought(void) {
    int place = session.stage_next - 1;
    if (session_mode() == HOME_ARCADE && place >= 0) session.stages[place / 32] |= 1u << place % 32;
    session.stage_next = 0;
}

int session_stage_used(int place) {
    return (unsigned)place < STAGE_PLACES && (session.stages[place / 32] >> place % 32 & 1);
}

/* The disc's stages keep their eight shares of the draw and each extra one has its own, until it is used. The route
   never repeats by itself; after a continue its stage may be used, and the next unused one stands in. */
int session_stage_draw(int route, int extra, unsigned roll) {
    int i, left = 0, pick;
    if (extra > STAGE_PLACES - 8) extra = STAGE_PLACES - 8;
    for (i = 0; i < extra; ++i) left += !session_stage_used(8 + i);
    pick = (int)(roll % (unsigned)(8 + left)) - 8;
    for (i = 0; pick >= 0 && i < extra; ++i) {
        if (!session_stage_used(8 + i) && pick-- == 0) return 8 + i;
    }
    for (i = 0; i < 8; ++i) {
        if (!session_stage_used((route + i) % 8)) return (route + i) % 8;
    }
    /* every one of the disc's is used: an extra one, if any is left */
    for (i = 0; i < extra; ++i) {
        if (!session_stage_used(8 + i)) return 8 + i;
    }
    return route;
}

enum RematchChoice session_vote(unsigned left, unsigned right, unsigned connected) {
    Rematch *match = &session.rematch;
    unsigned now[2] = { left, right };
    int side;
    if (!match->active || session_mode() != HOME_VERSUS) return REMATCH_WAIT;
    match->missing = 3u & ~connected;
    match->votes &= connected;
    match->select &= connected;
    for (side = 0; side < 2; ++side) {
        unsigned on = now[side] & ~match->held[side];
        match->held[side] = now[side];
        if (on & (1u << ACT_BACK)) {
            match->active = match->votes = 0;
            return REMATCH_SELECT;
        }
        if (!(connected & (1u << side))) continue;
        if (on & ((1u << ACT_UP) | (1u << ACT_DOWN))) {
            match->select ^= 1u << side;
            match->votes &= ~(1u << side);
        }
        if (on & (1u << ACT_CONFIRM)) {
            if (match->select & (1u << side)) {
                match->active = match->votes = 0;
                return REMATCH_SELECT;
            }
            match->votes |= 1 << side;
        }
    }
    if (match->votes != 3) return REMATCH_WAIT;
    match->active = match->votes = 0;
    return REMATCH_REPEAT;
}

void session_resume(int mode) {
    if (session_mode() != mode)
        session_begin(mode, RULE_ORIGINAL);
}

int session_arcade_original(void) {
    return session_mode() == HOME_ARCADE && session.rules == RULE_ORIGINAL;
}

static int earns_points(void) {
    return (session_mode() == HOME_ARCADE || session_mode() == HOME_VERSUS)
        && (session.rules == RULE_ORIGINAL || session.rules == RULE_ULTIMATE);
}

void session_fight_tick(void) {
    if (earns_points() && session.fight_frames < SECRET_LIMIT * 60 / SECRET_PER_SECOND)
        ++session.fight_frames;
}

int session_fight_points(int team_won) {
    int points;
    if (!session.fight_frames || !earns_points()) return 0;
    points = (session.fight_frames * SECRET_PER_SECOND + 59) / 60;
    session.fight_frames = 0;
    if (team_won) points += SECRET_TEAM_WIN;
    if (points > SECRET_LIMIT) points = SECRET_LIMIT;
    session.points += points;
    if (session.points > SECRET_LIMIT) session.points = SECRET_LIMIT;
    return points;
}

int session_points(void) {
    return session.points;
}

/* vms_point_save runs after the game has left for the attract task. Only eligibility
   survives that handoff. In particular the old rule cannot change the next demo. */
void session_finish(void) {
    if (session.active) {
        int eligible = earns_points();
        session_end();
        session.settlement_eligible = eligible;
    }
}

int session_settlement_eligible(void) {
    return session.settlement_eligible;
}
