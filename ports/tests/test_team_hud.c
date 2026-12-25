/* Observe the actual HUD's lettering at its final, widescreen position. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "input_sdl.h"
#include "menu_font.h"
#include "team_hud.h"
#include "team_mark.h"
#include "fighter.h"
#include "../port/nl/nl_port.h"

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "%d: %s\n", __LINE__, #expr); exit(1); } } while (0)

int rd_hud_dx;
static TeamSelection session;
static Rematch rematch;
Rematch *session_rematch(void) { return &rematch; }
static int inset, family, cost, balance, labels;
static float bounds[4];

static unsigned prompts[2];
static int cpu_team;

int rd_discard;
NL_TEX nl_tex[NL_MAX_TEX];
void nl_tex_use(NL_TEX *t) { (void)t; }
void rd_quad(const RD_STATE *state, const RD_VTX *v) {
    (void)state; (void)v;
}

TeamSelection *session_selection(void) { return &session; }
int nl_object_bounds(const void *obj, const float *m, float rect[4]) {
    (void)obj;
    (void)m;
    memcpy(rect, bounds, sizeof bounds);
    return 1;
}

int input_family(int pl) { (void)pl; return family; }
int input_prompt_keyboard(int pl, int act) { (void)pl; (void)act; return !family; }
int input_prompt_button(int pl, int act) {
    (void)pl;
    if (!family) return -1;
    switch (act) {
    case ACT_BACK: return SDL_GAMEPAD_BUTTON_EAST;
    case ACT_CONFIRM: return SDL_GAMEPAD_BUTTON_SOUTH;
    case ACT_RULES: return SDL_GAMEPAD_BUTTON_RIGHT_STICK;
    case ACT_UNDO: return SDL_GAMEPAD_BUTTON_LEFT_STICK;
    default: return SDL_GAMEPAD_BUTTON_START;
    }
}
int input_prompt(int pl, int act, char *label, size_t n) {
    CHECK((unsigned)pl < 2 && (unsigned)act < 32);
    prompts[pl] |= 1u << act;
    const char *key = "PAGE DOWN";
    if (family) {
        if (act == ACT_CONFIRM) key = family == FAMILY_SWITCH ? "B" : "A";
        else if (act == ACT_BACK) key = family == FAMILY_SWITCH ? "A" : "B";
        else key = act == ACT_UNDO ? "LEFT STICK" : "RIGHT STICK";
    }
    snprintf(label, n, "%s", key);
    return 1 + pl;
}

void menu_text(uint32_t *buf, int w, int h, int x, int y, const char *str, uint32_t color, int k) {
    (void)buf;
    (void)color;
    int left = x < w / 2;
    if (!strcmp(str, "CPU TEAM")) cpu_team = 1;
    if (x < inset || x + ((int)strlen(str) * 6 - 1) * k > w - inset || y < 0 || y + 7 * k > h) {
        fprintf(stderr, "Cropped text at (%d,%d): %s\n", x, y, str);
        exit(1);
    }
    if (left && !strcmp(str, "NEED 1 PT")) cost |= 1;
    if (!left && !strcmp(str, "LEAVES 2 PTS")) cost |= 2;
    if (left && !strcmp(str, "4/7")) balance |= 1;
    if (!left && !strcmp(str, "7/7")) balance |= 2;
    if (!strcmp(str, "1P") && y >= 125) labels |= 1;
    if (!strcmp(str, "2P") && y >= 125) labels |= 2;
}

static void cable(void) {
    team_select_begin(&session, RULE_JWONG, 3, 0);
    session.draft[0].picks[0] = (TeamPick){ .id = PL_RUBY_HEART };
    session.draft[0].count = 1;
    session.cursor[0] = session.cursor[1] = PL_CABLE;
    TeamSelection before = session;
    cost = balance = labels = 0;
    bounds[0] = 320;
    bounds[1] = 155;
    bounds[2] = 375;
    bounds[3] = 210;
    host_team_tile(PL_CABLE, NULL, NULL);
    const uint32_t *layer = team_layer(inset);
    CHECK(layer && cost == 3 && balance == 3 && labels == 3);
    CHECK(!memcmp(&session, &before, sizeof session));

    /* The four corners may not cover the portrait grid. */
    int margin = 240;
    for (int y = 130; y < 360; ++y)
        for (int x = margin; x < RD_WIDTH - margin; ++x)
            if (x < RD_X0 + 300 || x > RD_X0 + 400)
                CHECK(layer[y * RD_WIDTH + x] == 0);

    bounds[0] = (float)inset - RD_X0 - 6;
    bounds[2] = bounds[0] + 36;
    labels = 0;
    host_team_tile(PL_CABLE, NULL, NULL);
    CHECK(team_layer(inset) && labels == 3);
    session.held[0] = session.held[1] = 1u << ACT_RULES;
    CHECK(team_layer(inset));
    session.held[0] = session.held[1] = 0;
    session.leave = 2;
    CHECK(team_layer(inset));
    session.leave = 0;
    session.phase[0] = PICK_ASSIST;
    CHECK(team_layer(inset));
    session.phase[0] = PICK_REVIEW;
    session.draft[0].picks[1].id = PL_CAPTAIN_COMMANDO;
    session.draft[0].picks[2].id = PL_ROLL;
    session.draft[0].count = 3;
    CHECK(team_layer(inset));
    session.locked = 1;
    CHECK(team_layer(inset) == NULL);
}

static void ultimate(void) {
    team_select_begin(&session, RULE_ULTIMATE, 3, 0);
    TeamDraft *d = &session.draft[0];
    session.cursor[0] = PL_RYU;
    session.cursor[1] = PL_MAGNETO;
    *d = (TeamDraft){ .picks = {{PL_RYU, 0, 0}, {PL_STORM, 1, 1}}, .count = 2 };
    prompts[0] = prompts[1] = 0;
    CHECK(!team_layer(inset));
    session.cursor[0] = PL_MAGNETO;
    CHECK(!team_layer(inset));

    TeamInput in[2] = {{ .action = PICK_FIGHTER, .pick = {PL_MAGNETO, 2, 0}}, {0}};
    CHECK(team_step(&session, in) == SELECT_EDIT && session.phase[0] == PICK_ASSIST);
    in[0].action = PICK_UP;
    CHECK(team_step(&session, in) == SELECT_EDIT && d->picks[2].type == 2);
    CHECK(!team_layer(inset));
    in[0].action = PICK_CONFIRM;
    CHECK(team_step(&session, in) == SELECT_EDIT && session.phase[0] == PICK_REVIEW);
    CHECK(!team_layer(inset));
    session.held[0] = (1u << ACT_RULES);
    CHECK(!team_layer(inset) && !prompts[0] && !prompts[1]);
    /* The game now draws its own exit prompt with the native pause window. */
    session.leave = 2;
    CHECK(!team_layer(inset) && !prompts[0] && !prompts[1]);
    session.leave = 0;
    CHECK(!team_layer(inset));
}

static void rematch_choices(void) {
    memset(&session, 0, sizeof session);
    rematch.active = 1;
    rematch.rules = RULE_ULTIMATE;
    CHECK(!team_layer(inset));
    rematch.rules = RULE_ORIGINAL;
    CHECK(!team_layer(inset));
    rematch.active = 0;
}

static void cpu_reveal(void) {
    team_select_begin(&session, RULE_ULTIMATE, 1, 0);
    session.locked = 1;
    session.draft[1] = (TeamDraft){
        .picks = {{PL_PSYLOCKE, 0, 0}, {PL_CAPTAIN_COMMANDO, 0, 1}, {PL_TRON, 0, 2}},
        .count = 3, .ready = 1
    };
    cpu_team = 0;
    host_team_opponent(1);
    CHECK(!team_layer(inset) && !cpu_team);
    CHECK(!team_layer(inset));
}

int main(void) {
    for (family = FAMILY_AUTO; family < FAMILIES; ++family) {
        inset = 0;
        cpu_reveal();
        cable();
        ultimate();
        rematch_choices();
        inset = 104;
        ultimate();
    }
    return 0;
}
