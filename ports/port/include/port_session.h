/* A single game, independent of the saved profile and the console's fixed work layouts. */
#ifndef PORT_SESSION_H
#define PORT_SESSION_H

enum { RULE_ORIGINAL, RULE_JWONG, RULE_ULTIMATE };

typedef struct {
    int id;
    int color;
    int type;
} TeamPick;

typedef struct {
    TeamPick picks[3];
    int count;
    int ready;
} TeamDraft;

typedef struct {
    int active, votes, winner, rules;
    int wins[2], count[2], fighter[2][3];
    unsigned held[2];
    unsigned missing;
    unsigned select;        /* One bit per local player on Character Select. */
} Rematch;

enum RematchChoice { REMATCH_WAIT, REMATCH_REPEAT, REMATCH_SELECT };
Rematch *session_rematch(void);
enum RematchChoice session_vote(unsigned left, unsigned right, unsigned connected);

void session_begin(int mode, int rules);
void session_resume(int mode);
void session_finish(void);
void session_end(void);
int session_mode(void);   /* -1 outside a game, including a demo */
int session_rules(void);
/* The selection survives the whole ladder, including the Original boss fight. */
void session_set_boss(int boss);
int ultimate_active(void);
TeamDraft *session_draft(int side);
int session_arcade_original(void);
/* One tick per unpaused combat frame, independent of the turbo setting. */
void session_fight_tick(void);
int session_fight_points(int team_won);
int session_points(void);
/* The stages of an Arcade run, so that none comes twice. A place is 0 to 7 for a stage of the disc (its two looks are
   one place) and 8 on for the extra ones. decided is the next fight's, chosen again as often as the teams change;
   fought keeps it as the fight loads. */
enum { STAGE_PLACES = 128 };
void session_stage_reset(void);
void session_stage_decided(int place);
void session_stage_fought(void);
int session_stage_used(int place);
/* the place for the next fight: route is the disc's own for it, extra how many more there are, roll any number */
int session_stage_draw(int route, int extra, unsigned roll);
int session_settlement_eligible(void);

#endif
