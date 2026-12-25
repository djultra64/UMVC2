/* The host session survives game re-entry, but cannot become part of a profile. */
#include "player.h"
#include "port_session.h"
#include "port_secret.h"
#include "port_actions.h"
#include "team_match.h"
#include "naomi_state.h"

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "%d: %s\n", __LINE__, #expr); return 1; } } while (0)

static void *saved_address;
static size_t saved_bytes;

static void locate(void *address, size_t bytes, const char *name) {
    if (!__builtin_strcmp(name, "session")) {
        saved_address = address;
        saved_bytes = bytes;
    }
}

/* No stage twice in a run: every draw, whatever the numbers, until all are used. */
static int stages_once(void) {
    unsigned roll = 1;
    int run, fight, extra, i;
    for (run = 0; run < 2000; ++run) {
        char seen[STAGE_PLACES] = { 0 };
        extra = run % 14;
        session_begin(HOME_ARCADE, run & 1 ? RULE_ULTIMATE : RULE_ORIGINAL);
        for (fight = 0; fight < 8 + extra; ++fight) {
            int place = -1;
            for (i = 0; i < 1 + run % 3; ++i) {     /* a continue or a challenger decides again, with no fight between */
                roll = roll * 1103515245u + 12345u;
                place = session_stage_draw((run + fight * 3) % 8, extra, roll >> 8);
                session_stage_decided(place);
            }
            CHECK(place >= 0 && place < 8 + extra && !seen[place]);
            seen[place] = 1;
            CHECK(!session_stage_used(place));
            session_stage_fought();
            CHECK(session_stage_used(place));
            session_stage_fought();                 /* a boss decides no place: nothing more is used */
        }
        CHECK(session_stage_draw(5, extra, roll) == 5);     /* all used: the route goes on */
        session_stage_reset();
        for (i = 0; i < STAGE_PLACES; ++i) CHECK(!session_stage_used(i));
    }
    session_begin(HOME_VERSUS, RULE_ORIGINAL);      /* only an Arcade run remembers */
    session_stage_decided(3);
    session_stage_fought();
    CHECK(!session_stage_used(3));
    session_stage_decided(-1);
    session_stage_decided(STAGE_PLACES);
    session_stage_fought();
    CHECK(!session_stage_used(-1) && !session_stage_used(STAGE_PLACES));
    session_end();
    return 0;
}

int main(void) {
    const int modes[] = { HOME_ARCADE, HOME_VERSUS, HOME_TRAINING, HOME_OPTION, HOME_CARD,
                          HOME_NETWORK, HOME_SECRET, HOME_SCORE, HOME_RECORDS };
    unsigned char snapshot[512];
    int mode, rule;
    if (stages_once()) return 1;
    CHECK(sizeof(SYSTEM_WORK) == 0x100 && SYS_HALF == 0x80);
    CHECK(session_mode() == -1 && session_rules() == RULE_ORIGINAL);
    CHECK(!session_arcade_original() && !session_settlement_eligible());
    CHECK(!session_draft(0) && !session_draft(1));
    for (mode = 0; mode < 9; ++mode) {
        CHECK(modes[mode] == mode);
        for (rule = RULE_ORIGINAL; rule <= RULE_ULTIMATE; ++rule) {
            int playable = mode <= 2 || mode == HOME_NETWORK || mode == HOME_SCORE;
            session_begin(mode, rule);
            CHECK(session_mode() == (playable ? mode : -1));
            CHECK(session_rules() == (mode <= 2 ? rule : RULE_ORIGINAL));
            CHECK(ultimate_active() == (mode <= 2 && rule == RULE_ULTIMATE));
            session_set_boss(1);
            CHECK(!ultimate_active());
            CHECK(session_rules() == (mode <= 2 ? rule : RULE_ORIGINAL));
            session_set_boss(0);
            CHECK(session_arcade_original() == (mode == HOME_ARCADE && rule == RULE_ORIGINAL));
            CHECK(!session_draft(-1) && !session_draft(2));
            if (playable) {
                TeamDraft *one = session_draft(0), *two = session_draft(1);
                CHECK(one && two && one != two && !one->count && !two->count);
                one->count = 1;
                one->picks[0].id = 12;
                one->picks[0].type = 2;
                one->picks[0].color = 4;
                one->ready = 1;
                two->count = 2;
                /* The game root can be entered again. Neither side gets a new rule or draft. */
                session_resume(mode);
                CHECK(session_rules() == (mode <= 2 ? rule : RULE_ORIGINAL));
                CHECK(session_draft(0)->picks[0].color == 4 && session_draft(0)->ready);
                CHECK(session_draft(1)->count == 2 && !session_draft(1)->ready);
            }
            int earns = (mode == HOME_ARCADE || mode == HOME_VERSUS) && rule != RULE_JWONG;
            for (int i = 0; i < 60; ++i) session_fight_tick();
            CHECK(session_fight_points(0) == (earns ? 14 : 0));
            CHECK(!session_fight_points(1));  /* never pay twice for the same result */
            session_fight_tick();
            CHECK(session_fight_points(1) == (earns ? 301 : 0));
            CHECK(session_points() == (earns ? 315 : 0));
            session_finish();
            CHECK(!ultimate_active());
            CHECK(session_settlement_eligible() == earns);
            CHECK(session_mode() == -1 && session_rules() == RULE_ORIGINAL && !session_draft(0));
            session_end();
            CHECK(!session_settlement_eligible());
        }
    }
    for (int i = 0; i < 2; ++i) {
        session_begin(HOME_VERSUS, i ? RULE_ULTIMATE : RULE_ORIGINAL);
        Rematch *r = session_rematch();
        r->active = 1;
        r->rules = session_rules();
        unsigned yes = 1u << ACT_CONFIRM, down = 1u << ACT_DOWN, up = 1u << ACT_UP;
        CHECK(session_vote(yes, down, 3) == REMATCH_WAIT && r->votes == 1 && r->select == 2);
        CHECK(session_vote(0, down, 3) == REMATCH_WAIT && r->select == 2);
        CHECK(session_vote(0, up, 3) == REMATCH_WAIT && !r->select);
        CHECK(session_vote(down, 0, 3) == REMATCH_WAIT && !r->votes && r->select == 1);
        CHECK(session_vote(yes, 0, 3) == REMATCH_SELECT && !r->active);
        r->active = 1;
        CHECK(session_vote(0, up, 1) == REMATCH_WAIT && r->missing == 2);
        CHECK(session_vote(0, 0, 2) == REMATCH_WAIT && !r->select);
    }
    session_begin(HOME_VERSUS, RULE_ULTIMATE);
    Rematch *match = session_rematch();
    unsigned accept = 1u << ACT_CONFIRM, back = 1u << ACT_BACK;
    CHECK(!match->active);
    match->active = 1;
    match->held[0] = ~0u;
    CHECK(session_vote(accept, 0, 3) == REMATCH_WAIT && !match->votes);
    CHECK(session_vote(0, 0, 3) == REMATCH_WAIT);
    CHECK(session_vote(accept, 0, 3) == REMATCH_WAIT && match->votes == 1);
    CHECK(session_vote(0, accept, 2) == REMATCH_WAIT && match->votes == 2 && match->missing == 1);
    CHECK(session_vote(accept, 0, 2) == REMATCH_WAIT && match->votes == 2);
    CHECK(session_vote(accept, 0, 3) == REMATCH_WAIT && match->votes == 2 && !match->missing);
    CHECK(session_vote(0, 0, 3) == REMATCH_WAIT);
    CHECK(session_vote(accept, 0, 3) == REMATCH_REPEAT && !match->active);
    match->active = 1;
    CHECK(session_vote(0, 0, 3) == REMATCH_WAIT);
    CHECK(session_vote(accept, back, 1) == REMATCH_SELECT && !match->active);
    match->active = 1;
    CHECK(session_vote(0, accept, 3) == REMATCH_WAIT && match->votes == 2);
    session_draft(1)->picks[0].id = 33;
    session_draft(1)->count = 1;
    session_lineup(1)->count = 2;
    session_lineup(1)->calls = 3;
    session_state(locate);
    CHECK(saved_address && saved_bytes && saved_bytes <= sizeof snapshot);
    __builtin_memcpy(snapshot, saved_address, saved_bytes);
    session_begin(HOME_ARCADE, RULE_JWONG);
    CHECK(!session_rematch()->active);
    CHECK(!session_draft(1)->count && !session_arcade_original());
    CHECK(!session_lineup(1)->count && !session_lineup(1)->calls);
    __builtin_memcpy(saved_address, snapshot, saved_bytes);
    CHECK(session_mode() == HOME_VERSUS && session_rules() == RULE_ULTIMATE);
    CHECK(session_rematch()->active && session_rematch()->votes == 2);
    CHECK(session_vote(0, back, 3) == REMATCH_SELECT);
    CHECK(session_draft(1)->count == 1 && session_draft(1)->picks[0].id == 33);
    CHECK(session_lineup(1)->count == 2 && session_lineup(1)->calls == 3);
    session_resume(HOME_TRAINING);
    CHECK(session_rules() == RULE_ORIGINAL && !session_draft(1)->count);
    session_begin(HOME_TRAINING, RULE_JWONG);
    session_draft(0)->count = 3;
    session_begin(HOME_TRAINING, RULE_ULTIMATE);
    CHECK(session_rules() == RULE_ULTIMATE && !session_draft(0)->count);
    session_begin(HOME_RECORDS, RULE_ULTIMATE);
    CHECK(session_mode() == -1 && !session_draft(0));
    session_begin(-1, RULE_ORIGINAL);
    CHECK(session_mode() == -1);
    session_begin(HOME_ARCADE, 99);
    CHECK(session_mode() == -1 && !session_arcade_original());
    session_begin(HOME_ARCADE, RULE_ORIGINAL);
    session_finish();
    session_finish();
    CHECK(session_settlement_eligible());
    session_begin(HOME_VERSUS, RULE_ORIGINAL);
    CHECK(!session_settlement_eligible());
    for (int i = 0; i < 60; ++i) session_fight_tick();
    session_begin(HOME_ARCADE, RULE_ULTIMATE);
    CHECK(!session_fight_points(1) && !session_points());  /* abandoned fight */
    for (int i = 0; i < 360; ++i) {
        for (int t = 0; t < 3600; ++t) session_fight_tick();
        CHECK(session_fight_points(0) == 840);
    }
    /* Even the highest native price rolls, all colours and stages, and a full board of additions. */
    CHECK(session_points() >= 16 * 2000 + 16 * 4000 + (56 * 57 / 2) * 100 + 7 * 2500
                              + FIGHTER_EXTRA_CAPACITY * SECRET_FIGHTER_PRICE);
    SECRET_WORK work = { .vm_level = 1, .d_pts = 9999 };
    SecretBank bank = secret_read(0, 99, 255);
    CHECK(secret_total(&work, bank) == 9999 && !bank.fighters);
    secret_credit(&work, &bank, 1);
    CHECK(secret_total(&work, bank) == 10000 && work.d_pts == 0);
    CHECK(!secret_spend(&work, &bank, 10001));
    CHECK(secret_spend(&work, &bank, 10000));
    CHECK(!secret_total(&work, bank));
    secret_credit(&work, &bank, session_points());
    CHECK(work.vm_level == 99 && work.vm_exp == 99);
    bank.fighters = 0x81;
    SecretBank copy = secret_read(SECRET_BANK_TAG, bank.pages, bank.fighters);
    CHECK(copy.fighters == 0x81 && secret_total(&work, copy) == 302400);
    secret_credit(&work, &bank, SECRET_LIMIT);
    CHECK(secret_total(&work, bank) == SECRET_LIMIT && bank.fighters == 0x81);
    CHECK(!secret_read(SECRET_BANK_TAG, 100, 255).fighters);
    return 0;
}
