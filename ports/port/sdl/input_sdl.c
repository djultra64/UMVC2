/*
 * input_sdl.c  The players' controls: the keyboard and up to two game controllers, kept in umvc2.cfg
 */

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sdl_front.h"

#include "naomi_host.h"
#include "naomi_input.h"
#include "input_sdl.h"
#include "port_menu.h"

const INPUT_ACTION input_actions[ACTIONS] = {
    { "up", JVS_UP },      { "down", JVS_DOWN }, { "left", JVS_LEFT }, { "right", JVS_RIGHT },
    { "b1", JVS_B1 },      { "b2", JVS_B2 },     { "b3", JVS_B3 },     { "b4", JVS_B4 },
    { "b5", JVS_B5 },      { "b6", JVS_B6 },     { "start", JVS_START },
#ifdef MVC2_DC
    { "taunt", JVS_SERVICE },   /* the Dreamcast has no coins: their button taunts (dc_shinobi.c) */
#else
    { "coin", 0 },
#endif
    { "confirm", 0 },      { "back", 0 },        { "undo", 0 },          { "rules", 0 },
    { "ready", 0 },        { "apply", 0 },       { "compare", 0 },       { "save", 0 },
    { "change color", 0 }, { "editor back", 0 }, { "disc dialog", 0 },
};

BINDING bindings[2][ACTIONS][MAX_BINDINGS];

#ifdef MVC2_SDL3
#define SCANCODE_COUNT SDL_SCANCODE_COUNT
#define KEY_UP_EVENT SDL_EVENT_KEY_UP
#define BUTTON_UP_EVENT SDL_EVENT_GAMEPAD_BUTTON_UP
#else
#define SCANCODE_COUNT SDL_NUM_SCANCODES
#define KEY_UP_EVENT SDL_KEYUP
#define BUTTON_UP_EVENT SDL_CONTROLLERBUTTONUP
#define SDL_GAMEPAD_BUTTON_LEFT_STICK SDL_CONTROLLER_BUTTON_LEFTSTICK
#define SDL_GAMEPAD_BUTTON_RIGHT_STICK SDL_CONTROLLER_BUTTON_RIGHTSTICK
#endif

enum { AXIS_THRESHOLD = 16384 };
enum { BUTTON_INDEX = SCANCODE_COUNT, AXIS_INDEX = BUTTON_INDEX + SDL_GAMEPAD_BUTTON_COUNT,
       PHYSICAL_INPUTS = AXIS_INDEX + 2 * SDL_GAMEPAD_AXIS_COUNT };

static SDL_Gamepad* pads[2];
static int family_choice[2];
static const char* const family_names[FAMILIES] = { "auto", "xbox", "playstation", "switch" };
static int last_player;
static int last_device[2];
static BINDING last_binding[2][ACTIONS][2];  /* keyboard and pad */
static unsigned char blocked[2][PHYSICAL_INPUTS];
static int axis_direction[2][SDL_GAMEPAD_AXIS_COUNT];
static int coin_held;
static int menu_mode;
static const SDL_Event* press_event;
static unsigned press_players;
static BINDING press_binding;

#define KEY(k) { BIND_KEY, SDL_SCANCODE_##k, 0 }
#define BUTTON(b) { BIND_BUTTON, SDL_GAMEPAD_BUTTON_##b, 0 }
#define AXIS(a, dir) { BIND_AXIS, SDL_GAMEPAD_AXIS_##a, dir }

/* shoulders and triggers last, so an arcade stick's two rows match the cabinet's */
static const BINDING pad_defaults[ACTIONS][4] = {
    { BUTTON(DPAD_UP), AXIS(LEFTY, -1) },
    { BUTTON(DPAD_DOWN), AXIS(LEFTY, 1) },
    { BUTTON(DPAD_LEFT), AXIS(LEFTX, -1) },
    { BUTTON(DPAD_RIGHT), AXIS(LEFTX, 1) },
    { BUTTON(WEST) },
    { BUTTON(NORTH) },
    { BUTTON(RIGHT_SHOULDER), BUTTON(LEFT_SHOULDER) },
    { BUTTON(SOUTH) },
    { BUTTON(EAST) },
    { AXIS(RIGHT_TRIGGER, 1), AXIS(LEFT_TRIGGER, 1) },
    { BUTTON(START) },
    { BUTTON(BACK) },
    { BUTTON(SOUTH) },           /* confirm */
    { BUTTON(EAST) },            /* back */
    { BUTTON(LEFT_STICK) },      /* undo */
    { BUTTON(RIGHT_STICK) },     /* rules */
    { BUTTON(START) },           /* ready */
    { BUTTON(SOUTH) },           /* apply */
    { BUTTON(WEST) },            /* compare */
    { BUTTON(NORTH) },           /* save (Start confirms in every menu) */
    { BUTTON(RIGHT_SHOULDER) },  /* change color */
    { BUTTON(EAST) },            /* editor back */
    { BUTTON(NORTH) },           /* disc setup: open the system file picker */
};

static const BINDING key_defaults[2][ACTIONS] = {
    { KEY(UP), KEY(DOWN), KEY(LEFT), KEY(RIGHT), KEY(A), KEY(S), KEY(D), KEY(Z), KEY(X), KEY(C), KEY(1), KEY(5),
      KEY(RETURN), KEY(ESCAPE), KEY(Q), KEY(W), KEY(SPACE), KEY(RETURN), KEY(TAB), KEY(F2), KEY(E), KEY(ESCAPE), KEY(TAB) },
    { KEY(I), KEY(K), KEY(J), KEY(L), KEY(R), KEY(T), KEY(Y), KEY(F), KEY(G), KEY(H), KEY(2), { BIND_NONE },
      KEY(KP_ENTER), KEY(KP_0), KEY(U), KEY(O), KEY(KP_PLUS), KEY(KP_ENTER), KEY(KP_PERIOD), KEY(F4), KEY(M), KEY(KP_0), KEY(KP_MINUS) },
};

static void defaults_for(int pl, int action, BINDING out[MAX_BINDINGS]) {
    int i, n = 0;
    memset(out, 0, MAX_BINDINGS * sizeof *out);
    if (key_defaults[pl][action].type != BIND_NONE) {
        out[n++] = key_defaults[pl][action];
    }
    for (i = 0; i < 4 && pad_defaults[action][i].type != BIND_NONE && n < MAX_BINDINGS; i++) {
        out[n++] = pad_defaults[action][i];
    }
}

void input_defaults(int pl, int action) {
    defaults_for(pl, action, bindings[pl][action]);
}

void input_init(void) {
    int pl, a;
    memset(last_binding, 0, sizeof last_binding);
    memset(last_device, 0, sizeof last_device);
    memset(blocked, 0, sizeof blocked);
    memset(axis_direction, 0, sizeof axis_direction);
    last_player = coin_held = menu_mode = 0;
    press_event = NULL;
    press_players = 0;
    for (pl = 0; pl < 2; pl++) {
        for (a = 0; a < ACTIONS; a++) {
            input_defaults(pl, a);
        }
    }
    /* layouts SDL lacks */
    const char* db = host_save_path("gamecontrollerdb.txt");
    if (db != NULL) {
        SDL_AddGamepadMappingsFromFile(db);
    }
    input_load();
}

/* key:NAME, pad:BUTTON, or pad:AXIS+ or - */
const char* binding_name(const BINDING* b, char* buf, size_t size) {
    switch (b->type) {
    case BIND_KEY:
        snprintf(buf, size, "key:%s", SDL_GetScancodeName(b->code));
        break;
    case BIND_BUTTON:
        snprintf(buf, size, "pad:%s", SDL_GetGamepadStringForButton(b->code));
        break;
    case BIND_AXIS:
        snprintf(buf, size, "pad:%s%c", SDL_GetGamepadStringForAxis(b->code), b->dir < 0 ? '-' : '+');
        break;
    default:
        snprintf(buf, size, "none");
    }
    return buf;
}

static int binding_parse(const char* s, size_t n, BINDING* b) {
    char name[64];
    if (n < 5 || n - 4 >= sizeof name) {
        return 0;
    }
    memcpy(name, s + 4, n - 4);
    name[n - 4] = 0;
    if (strncmp(s, "key:", 4) == 0) {
        b->type = BIND_KEY;
        b->code = SDL_GetScancodeFromName(name);
        b->dir = 0;
        return b->code != SDL_SCANCODE_UNKNOWN;
    }
    if (strncmp(s, "pad:", 4) != 0) {
        return 0;
    }
    if (name[n - 5] == '+' || name[n - 5] == '-') {
        b->type = BIND_AXIS;
        b->dir = name[n - 5] == '-' ? -1 : 1;
        name[n - 5] = 0;
        b->code = SDL_GetGamepadAxisFromString(name);
        return b->code != SDL_GAMEPAD_AXIS_INVALID;
    }
    b->type = BIND_BUTTON;
    b->code = SDL_GetGamepadButtonFromString(name);
    b->dir = 0;
    return b->code != SDL_GAMEPAD_BUTTON_INVALID;
}

static void setting_name(int pl, int action, char* buf, size_t size) {
    snprintf(buf, size, "p%d %s", pl + 1, input_actions[action].name);
}

static void family_setting_name(int pl, char* buf, size_t size) {
    snprintf(buf, size, "p%d controller family", pl + 1);
}

void input_load(void) {
    int pl, a;
    for (pl = 0; pl < 2; pl++) {
        char family_key[32];
        const char* family;
        int f;
        family_setting_name(pl, family_key, sizeof family_key);
        family = config_get(family_key);
        family_choice[pl] = FAMILY_AUTO;
        for (f = FAMILY_XBOX; family != NULL && f < FAMILIES; f++) {
            if (strcmp(family, family_names[f]) == 0) {
                family_choice[pl] = f;
            }
        }
        for (a = 0; a < ACTIONS; a++) {
            char key[32];
            const char* v;
            int n = 0;
            setting_name(pl, a, key, sizeof key);
            v = config_get(key);
            if (v == NULL) {
                continue;
            }
            memset(bindings[pl][a], 0, sizeof bindings[pl][a]);
            /* split at ", " before key: or pad:, since a key's name can hold either */
            while (*v != 0 && n < MAX_BINDINGS) {
                const char* end = v;
                while ((end = strstr(end + 1, ", ")) != NULL && strncmp(end + 2, "key:", 4) != 0 &&
                       strncmp(end + 2, "pad:", 4) != 0) {
                }
                if (end == NULL) {
                    end = v + strlen(v);
                }
                if (binding_parse(v, end - v, &bindings[pl][a][n])) {
                    n++;
                } else {
                    memset(&bindings[pl][a][n], 0, sizeof bindings[pl][a][n]);
                }
                v = *end != 0 ? end + 2 : end;
            }
        }
    }
}

/* those changed, and those umvc2.cfg has already */
void input_save(int pl) {
    int a, i;
    for (a = 0; a < ACTIONS; a++) {
        char key[32], value[MAX_BINDINGS * 40], one[40];
        BINDING defaults[MAX_BINDINGS];
        size_t len = 0;
        setting_name(pl, a, key, sizeof key);
        defaults_for(pl, a, defaults);
        i = memcmp(defaults, bindings[pl][a], sizeof defaults) == 0;
        if (i && config_get(key) == NULL) {
            continue;
        }
        value[0] = 0;
        for (i = 0; i < MAX_BINDINGS && bindings[pl][a][i].type != BIND_NONE; i++) {
            len += snprintf(value + len, sizeof value - len, "%s%s", i > 0 ? ", " : "",
                            binding_name(&bindings[pl][a][i], one, sizeof one));
        }
        config_set(key, i > 0 ? value : "none");
    }
}

static int binding_equal(const BINDING* a, const BINDING* b) {
    return a->type == b->type && a->code == b->code && a->dir == b->dir;
}

int input_conflicts(int act, int other) {
    enum { GAME = 1, TEAM = 2, SWATCH = 4, COLOR = 8, DISC = 16 };
    static const unsigned contexts[ACTIONS] = {
        GAME | TEAM | SWATCH | COLOR | DISC, GAME | TEAM | SWATCH | COLOR | DISC,
        GAME | TEAM | SWATCH | COLOR | DISC, GAME | TEAM | SWATCH | COLOR | DISC,
        GAME, GAME, GAME, GAME, GAME, GAME, GAME | SWATCH, GAME,
        TEAM | COLOR | SWATCH | DISC, TEAM | COLOR | SWATCH | DISC, TEAM | SWATCH, TEAM | SWATCH, TEAM | DISC,
        SWATCH, SWATCH, SWATCH, COLOR | SWATCH, SWATCH, DISC,
    };
    /* Editor aliases may share the corresponding menu button. */
    if (act != other) {
        int accept = act == ACT_CONFIRM || act == ACT_APPLY || act == ACT_START;
        int back = act == ACT_BACK || act == ACT_EDITOR_BACK;
        if (accept && (other == ACT_CONFIRM || other == ACT_APPLY || other == ACT_START)) return 0;
        if (back && (other == ACT_BACK || other == ACT_EDITOR_BACK)) return 0;
    }
    if (act == ACT_UNDO && other >= ACT_B1 && other <= ACT_B6) {
        return 1;
    }
    if (other == ACT_UNDO && act >= ACT_B1 && act <= ACT_B6) {
        return 1;
    }
    return (contexts[act] & contexts[other]) != 0;
}

/* a key replaces the action's keys, a button or axis its controller's */
void input_set(int pl, int action, const BINDING* b) {
    BINDING assigned = *b;
    int a, i, j;
    int pad = assigned.type != BIND_KEY;
    for (a = 0; a < ACTIONS; a++) {
        for (i = j = 0; i < MAX_BINDINGS && bindings[pl][a][i].type != BIND_NONE; i++) {
            const BINDING* o = &bindings[pl][a][i];
            int same = input_conflicts(action, a) && binding_equal(o, &assigned);
            if (!same && !(a == action && (o->type != BIND_KEY) == pad)) {
                bindings[pl][a][j++] = *o;
            }
        }
        for (; j < MAX_BINDINGS; j++) {
            memset(&bindings[pl][a][j], 0, sizeof bindings[pl][a][j]);
        }
    }
    for (i = 0; i < MAX_BINDINGS && bindings[pl][action][i].type != BIND_NONE; i++) {
    }
    if (i < MAX_BINDINGS) {
        bindings[pl][action][i] = assigned;
    }
}

SDL_Gamepad* input_pad(int pl) {
    return pads[pl];
}

static unsigned removed_pads;

static unsigned connected_pads(void) {
    unsigned connected = 0;
    for (int i = 0; i < 2; ++i) {
        if (!pads[i]) continue;
#ifdef MVC2_SDL3
        if (SDL_GamepadConnected(pads[i])) connected |= 1u << i;
#else
        if (SDL_GameControllerGetAttached(pads[i])) connected |= 1u << i;
#endif
    }
    return connected;
}

int host_two_controllers(void) {
    return connected_pads() == 3;
}

/* SDL may refill a slot before the next frame. Invalidate that vote even
   when both pads are already connected again. Keep device IDs out of play. */
unsigned host_vote_pads(void) {
    unsigned mask = connected_pads() & ~removed_pads;
    removed_pads = 0;
    return mask;
}

int input_pad_player(SDL_JoystickID id) {
    int i;
    for (i = 0; i < 2; i++) {
        if (pads[i] != NULL && SDL_GetGamepadID(pads[i]) == id) {
            return i;
        }
    }
    return -1;
}

int input_family_choice(int pl) {
    return family_choice[pl];
}

int input_family(int pl) {
    SDL_Gamepad* pad = pads[pl];
    if (family_choice[pl] != FAMILY_AUTO) {
        return family_choice[pl];
    }
    if (pad == NULL) {
        /* RecompLauncher says what the player's controller is before one is open here */
        const char* told = getenv("RECOMPLAUNCHER_PAD");
        return told != NULL && strcmp(told, "playstation") == 0 ? FAMILY_PS : FAMILY_XBOX;
    }
#ifdef MVC2_SDL3
    SDL_GamepadType type = SDL_GetRealGamepadType(pad);
    if (type == SDL_GAMEPAD_TYPE_UNKNOWN || type == SDL_GAMEPAD_TYPE_STANDARD) {
        type = SDL_GetGamepadType(pad);
    }
    switch (type) {
    case SDL_GAMEPAD_TYPE_PS3:
    case SDL_GAMEPAD_TYPE_PS4:
    case SDL_GAMEPAD_TYPE_PS5:
        return FAMILY_PS;
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:
        return FAMILY_SWITCH;
    default:
        break;
    }
#elif SDL_VERSION_ATLEAST(2, 0, 12)
    switch (SDL_GameControllerGetType(pad)) {
    case SDL_CONTROLLER_TYPE_PS3:
    case SDL_CONTROLLER_TYPE_PS4:
#if SDL_VERSION_ATLEAST(2, 0, 14)
    case SDL_CONTROLLER_TYPE_PS5:
#endif
        return FAMILY_PS;
    case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO:
#if SDL_VERSION_ATLEAST(2, 24, 0)
    case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
    case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
    case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:
#endif
        return FAMILY_SWITCH;
    default:
        break;
    }
#endif
    return FAMILY_XBOX;
}

void input_set_family(int pl, int family) {
    char key[32];
    if (family < FAMILY_AUTO || family >= FAMILIES) {
        return;
    }
    family_choice[pl] = family;
    family_setting_name(pl, key, sizeof key);
    config_set(key, family_names[family]);
}

int input_last_player(void) {
    return last_player;
}

static int physical_index(const BINDING* b) {
    switch (b->type) {
    case BIND_KEY:
        if (b->code > SDL_SCANCODE_UNKNOWN && b->code < SCANCODE_COUNT) {
            return b->code;
        }
        break;
    case BIND_BUTTON:
        if (b->code >= 0 && b->code < SDL_GAMEPAD_BUTTON_COUNT) {
            return BUTTON_INDEX + b->code;
        }
        break;
    case BIND_AXIS:
        if (b->code >= 0 && b->code < SDL_GAMEPAD_AXIS_COUNT && (b->dir == -1 || b->dir == 1)) {
            return AXIS_INDEX + b->code * 2 + (b->dir > 0);
        }
        break;
    }
    return 0;
}

static int has_binding(int pl, int action, const BINDING* b) {
    int i;
    for (i = 0; i < MAX_BINDINGS && bindings[pl][action][i].type != BIND_NONE; i++) {
        if (binding_equal(&bindings[pl][action][i], b)) {
            return 1;
        }
    }
    return 0;
}

/* The original menu keys are shortcuts while both mappings are still at their defaults. */
static BINDING legacy_key(int pl, int action) {
    const BINDING none = { BIND_NONE, 0, 0 };
    int attack, other;
    const BINDING* key;
    if ((action != ACT_CONFIRM && action != ACT_BACK) ||
        !has_binding(pl, action, &key_defaults[pl][action])) {
        return none;
    }
    attack = action == ACT_CONFIRM ? ACT_B4 : ACT_B5;
    key = &key_defaults[pl][attack];
    if (!has_binding(pl, attack, key)) {
        return none;
    }
    for (other = 0; other < ACTIONS; other++) {
        if (other != action && input_conflicts(action, other) && has_binding(pl, other, key)) {
            return none;
        }
    }
    return *key;
}

static int matches_action(int pl, int action, const BINDING* b) {
    BINDING legacy = legacy_key(pl, action);
    return has_binding(pl, action, b) || binding_equal(&legacy, b);
}

static const char* pad_button_label(int family, int button) {
    static const char* const labels[FAMILIES][4] = {
        [FAMILY_XBOX] = { "A", "B", "X", "Y" },
        [FAMILY_PS] = { "CROSS", "CIRCLE", "SQUARE", "TRIANGLE" },
        [FAMILY_SWITCH] = { "B", "A", "Y", "X" },
    };
    switch (button) {
    case SDL_GAMEPAD_BUTTON_SOUTH: return labels[family][0];
    case SDL_GAMEPAD_BUTTON_EAST: return labels[family][1];
    case SDL_GAMEPAD_BUTTON_WEST: return labels[family][2];
    case SDL_GAMEPAD_BUTTON_NORTH: return labels[family][3];
    case SDL_GAMEPAD_BUTTON_START: return family == FAMILY_PS ? "OPTIONS" : family == FAMILY_SWITCH ? "+" : "MENU";
    case SDL_GAMEPAD_BUTTON_BACK: return family == FAMILY_PS ? "SHARE" : family == FAMILY_SWITCH ? "-" : "VIEW";
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return family == FAMILY_PS ? "L1" : family == FAMILY_SWITCH ? "L" : "LB";
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return family == FAMILY_PS ? "R1" : family == FAMILY_SWITCH ? "R" : "RB";
    case SDL_GAMEPAD_BUTTON_LEFT_STICK: return family == FAMILY_PS ? "L3" : "LEFT STICK";
    case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return family == FAMILY_PS ? "R3" : "RIGHT STICK";
    case SDL_GAMEPAD_BUTTON_DPAD_UP: return "D-PAD UP";
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return "D-PAD DOWN";
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return "D-PAD LEFT";
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return "D-PAD RIGHT";
    default: return SDL_GetGamepadStringForButton(button);
    }
}

const char* input_binding_label(int pl, const BINDING* b, char* buf, size_t size) {
    const char* name = "UNBOUND";
    const char* suffix = "";
    char* c;
    int family = input_family(pl);
    if (physical_index(b) != 0) {
        switch (b->type) {
        case BIND_KEY:
            name = SDL_GetScancodeName(b->code);
            if (b->code == SDL_SCANCODE_RETURN) {
                name = "ENTER";
            } else if (b->code == SDL_SCANCODE_ESCAPE) {
                name = "ESC";
            }
            break;
        case BIND_BUTTON:
            name = pad_button_label(family, b->code);
            break;
        case BIND_AXIS:
            if (b->code == SDL_GAMEPAD_AXIS_LEFT_TRIGGER) {
                name = family == FAMILY_PS ? "L2" : family == FAMILY_SWITCH ? "ZL" : "LT";
            } else if (b->code == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) {
                name = family == FAMILY_PS ? "R2" : family == FAMILY_SWITCH ? "ZR" : "RT";
            } else {
                name = SDL_GetGamepadStringForAxis(b->code);
                suffix = b->dir < 0 ? "-" : "+";
            }
            break;
        }
    }
    if (size != 0) {
        snprintf(buf, size, "%s%s", name != NULL ? name : "UNBOUND", suffix);
        for (c = buf; *c != 0; c++) {
            *c = (char)toupper((unsigned char)*c);
        }
    }
    return buf;
}

static const BINDING* prompt_binding(int pl, int action, int pad) {
    const BINDING* recent = &last_binding[pl][action][pad];
    int i;
    if (recent->type != BIND_NONE && matches_action(pl, action, recent)) {
        return recent;
    }
    for (i = 0; i < MAX_BINDINGS && bindings[pl][action][i].type != BIND_NONE; i++) {
        const BINDING* b = &bindings[pl][action][i];
        if ((b->type != BIND_KEY) == pad) {
            return b;
        }
    }
    return NULL;
}

static const BINDING* active_prompt_binding(int pl, int action) {
    int pad = pads[pl] != NULL && last_device[pl] != BIND_KEY;
    const BINDING* b = prompt_binding(pl, action, pad);
    if (b == NULL && pads[pl] != NULL) {
        b = prompt_binding(pl, action, !pad);
    }
    return b;
}

int input_prompt_button(int pl, int action) {
    const BINDING* b = active_prompt_binding(pl, action);
    return b != NULL && b->type == BIND_BUTTON && physical_index(b) != 0 ? b->code : -1;
}

int input_prompt_keyboard(int pl, int action) {
    const BINDING* b = active_prompt_binding(pl, action);
    return b != NULL && b->type == BIND_KEY && physical_index(b) != 0;
}

int input_prompt(int pl, int action, char* label, size_t size) {
    const BINDING* b = active_prompt_binding(pl, action);
    if (b != NULL) {
        int glyph = physical_index(b);
        input_binding_label(pl, b, label, size);
        return glyph != 0 && b->type != BIND_KEY ? input_family(pl) * PHYSICAL_INPUTS + glyph : glyph;
    }
    input_binding_label(pl, &(BINDING){ BIND_NONE, 0, 0 }, label, size);
    return 0;
}

/* Both the pre-disc setup and the in-game option pages follow the last active binding. */
int input_hint(ActionHint* hint, int pl, int action, const char* verb) {
    if (!input_prompt(pl, action, hint->label, sizeof hint->label)) return 0;
    int button = input_prompt_button(pl, action);
    hint->shape = HINT_KEY;
    if (button == SDL_GAMEPAD_BUTTON_LEFT_STICK || button == SDL_GAMEPAD_BUTTON_RIGHT_STICK) {
        strcpy(hint->label, button == SDL_GAMEPAD_BUTTON_LEFT_STICK ? "L3" : "R3");
    }
    if (button >= SDL_GAMEPAD_BUTTON_SOUTH && button <= SDL_GAMEPAD_BUTTON_NORTH) {
        hint->shape = input_family(pl) == FAMILY_PS ? HINT_CROSS + button - SDL_GAMEPAD_BUTTON_SOUTH : HINT_BUTTON;
    }
    snprintf(hint->verb, sizeof hint->verb, "%s", verb);
    return 1;
}

#ifdef MVC2_SDL3
/* a pad as the log's devices lines give it: its name, ids and connection (wireless: Bluetooth or a dongle) */
static void pad_log(const char* what, SDL_Gamepad* pad, int player) {
    SDL_JoystickConnectionState c = SDL_GetGamepadConnectionState(pad);
    const char* name = SDL_GetGamepadName(pad);
    host_log("devices: pad %s name=\"%s\" vid=%04x pid=%04x connection=%s player=%d", what, name != NULL ? name : "?",
             SDL_GetGamepadVendor(pad), SDL_GetGamepadProduct(pad),
             c == SDL_JOYSTICK_CONNECTION_WIRED ? "wired" : c == SDL_JOYSTICK_CONNECTION_WIRELESS ? "wireless" : "unknown",
             player);
}
#else
#define pad_log(what, pad, player) ((void)0)    /* SDL2 has no connection state */
#endif

static void pad_assign(int pl, SDL_Gamepad* pad) {
    if (pad == NULL) {
        return;
    }
    pads[pl] = pad;
    host_log("player %d: %s", pl + 1, SDL_GetGamepadName(pad));
    pad_log("added", pad, pl + 1);
}

static void pad_fill_slot(int pl) {
    int i;
#ifdef MVC2_SDL3
    int count;
    SDL_JoystickID* ids = SDL_GetGamepads(&count);
    for (i = 0; ids != NULL && i < count && pads[pl] == NULL; i++) {
        if (input_pad_player(ids[i]) < 0) {
            pad_assign(pl, SDL_OpenGamepad(ids[i]));
        }
    }
    SDL_free(ids);
#else
    int count = SDL_NumJoysticks();
    for (i = 0; i < count && pads[pl] == NULL; i++) {
        if (SDL_IsGameController(i) && input_pad_player(SDL_JoystickGetDeviceInstanceID(i)) < 0) {
            pad_assign(pl, SDL_GameControllerOpen(i));
        }
    }
#endif
}

static void record_press(const SDL_Event* e, int pl, const BINDING* b) {
    int a, matched = 0, pad = b->type != BIND_KEY;
    for (a = 0; a < ACTIONS; a++) {
        if (matches_action(pl, a, b)) {
            last_binding[pl][a][pad] = *b;
            /* Left and right share one menu hint. Prefer a matched pair as soon
               as either direction moves, but respect separate custom bindings. */
            if (pad && (a == ACT_LEFT || a == ACT_RIGHT)) {
                int opposite = a == ACT_LEFT ? ACT_RIGHT : ACT_LEFT;
                BINDING other = *b;
                if (b->type == BIND_AXIS) other.dir = -b->dir;
                else if (b->code == SDL_GAMEPAD_BUTTON_DPAD_LEFT) other.code = SDL_GAMEPAD_BUTTON_DPAD_RIGHT;
                else if (b->code == SDL_GAMEPAD_BUTTON_DPAD_RIGHT) other.code = SDL_GAMEPAD_BUTTON_DPAD_LEFT;
                if (has_binding(pl, opposite, &other)) last_binding[pl][opposite][pad] = other;
            }
            matched = 1;
        }
    }
    if (pad || matched) {
        last_device[pl] = b->type;
        if (press_players == 0) {
            last_player = pl;
            press_event = e;
            press_binding = *b;
        }
        press_players |= 1u << pl;
    }
}

void input_event(const SDL_Event* e) {
    int pl;
    press_event = NULL;
    press_players = 0;
    switch (e->type) {
    case SDL_EVENT_GAMEPAD_ADDED:
        if (input_pad_player(pad_added_id(e)) >= 0) {
            break;
        }
        for (pl = 0; pl < 2; pl++) {
            if (pads[pl] == NULL) {
                pad_assign(pl, pad_open_added(e));
                break;
            }
        }
        break;
    case SDL_EVENT_GAMEPAD_REMOVED:
        pl = input_pad_player(e->gdevice.which);
        if (pl >= 0) {
            int a;
            host_log("player %d: controller gone", pl + 1);
            pad_log("removed", pads[pl], pl + 1);
            removed_pads |= 1u << pl;
            SDL_CloseGamepad(pads[pl]);
            pads[pl] = NULL;
            for (a = 0; a < ACTIONS; a++) {
                last_binding[pl][a][1] = (BINDING){ BIND_NONE, 0, 0 };
            }
            memset(blocked[pl] + BUTTON_INDEX, 0, PHYSICAL_INPUTS - BUTTON_INDEX);
            memset(axis_direction[pl], 0, sizeof axis_direction[pl]);
            pad_fill_slot(pl);
        }
        break;
    case SDL_EVENT_KEY_DOWN:
    case KEY_UP_EVENT: {
        BINDING b = { BIND_KEY, key_scancode(e), 0 };
        int index = physical_index(&b);
        if (index == 0) {
            break;
        }
        for (pl = 0; pl < 2; pl++) {
            if (e->type == KEY_UP_EVENT) {
                blocked[pl][index] = 0;
            } else if (b.code == SDL_SCANCODE_RETURN && key_alt(e)) {
                blocked[pl][index] = 1;  /* fullscreen, even after Alt is released */
            } else if (!e->key.repeat && !blocked[pl][index]) {
                record_press(e, pl, &b);
            }
        }
        break;
    }
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case BUTTON_UP_EVENT: {
        BINDING b = { BIND_BUTTON, e->gbutton.button, 0 };
        int index = physical_index(&b);
        pl = input_pad_player(e->gbutton.which);
        if (pl < 0 || index == 0) {
            break;
        }
        if (e->type == BUTTON_UP_EVENT) {
            blocked[pl][index] = 0;
        } else if (!blocked[pl][index]) {
            record_press(e, pl, &b);
        }
        break;
    }
    case SDL_EVENT_GAMEPAD_AXIS_MOTION: {
        int axis = e->gaxis.axis, value = e->gaxis.value, old, dir;
        pl = input_pad_player(e->gaxis.which);
        if (pl < 0 || axis >= SDL_GAMEPAD_AXIS_COUNT) {
            break;
        }
        old = axis_direction[pl][axis];
        dir = (value > AXIS_THRESHOLD) - (value < -AXIS_THRESHOLD);
        axis_direction[pl][axis] = dir;
        if (dir != -1) {
            blocked[pl][AXIS_INDEX + axis * 2] = 0;
        }
        if (dir != 1) {
            blocked[pl][AXIS_INDEX + axis * 2 + 1] = 0;
        }
        if (dir != 0 && old != dir) {
            BINDING b = { BIND_AXIS, axis, dir };
            if (!blocked[pl][physical_index(&b)]) {
                record_press(e, pl, &b);
            }
        }
        break;
    }
    }
}

int input_event_action(const SDL_Event* e, int action) {
    int pl;
    if (press_event == NULL || press_event != e) {
        return 0;
    }
    for (pl = 0; pl < 2; pl++) {
        if ((press_players & (1u << pl)) && !blocked[pl][physical_index(&press_binding)] &&
            matches_action(pl, action, &press_binding)) {
            last_player = pl;
            return 1;
        }
    }
    return 0;
}

int input_held(int pl, const BINDING* b) {
    if (physical_index(b) == 0) {
        return 0;
    }
    switch (b->type) {
    case BIND_KEY:
        return key_held(b->code);
    case BIND_BUTTON:
        return pads[pl] != NULL && SDL_GetGamepadButton(pads[pl], b->code);
    case BIND_AXIS:
        return pads[pl] != NULL && SDL_GetGamepadAxis(pads[pl], b->code) * b->dir > AXIS_THRESHOLD;
    }
    return 0;
}

static int binding_down(int pl, const BINDING* b) {
    int index = physical_index(b);
    if (!input_held(pl, b)) {
        blocked[pl][index] = 0;
        return 0;
    }
    return !blocked[pl][index];
}

int input_action_down(int pl, int action) {
    int i, down = 0;
    BINDING legacy = legacy_key(pl, action);
    for (i = 0; i < MAX_BINDINGS && bindings[pl][action][i].type != BIND_NONE; i++) {
        down |= binding_down(pl, &bindings[pl][action][i]);
    }
    return down | binding_down(pl, &legacy);
}

void input_require_release(int pl) {
    int a, i;
    for (a = 0; a < ACTIONS; a++) {
        for (i = 0; i < MAX_BINDINGS && bindings[pl][a][i].type != BIND_NONE; i++) {
            const BINDING* b = &bindings[pl][a][i];
            if (input_held(pl, b)) {
                blocked[pl][physical_index(b)] = 1;
            }
        }
    }
    if (press_players & (1u << pl)) {
        blocked[pl][physical_index(&press_binding)] = 1;
    }
}

void input_menu_mode(int enabled) {
    menu_mode = enabled != 0;
}

void input_read(HOST_INPUT* in) {
    int pl, a, coin = 0;
    for (pl = 0; pl < 2; pl++) {
        for (a = ACT_UP; a < ACT_COIN; a++) {
            int action = a;
            if (menu_mode && a == ACT_B4) {
                action = ACT_CONFIRM;
            } else if (menu_mode && a == ACT_B5) {
                action = ACT_BACK;
            }
            if (input_action_down(pl, action)) {
                in->player[pl] |= input_actions[a].bit;
            }
        }
#ifdef MVC2_DC
        in->player[pl] |= !menu_mode && input_action_down(pl, ACT_COIN) ? input_actions[ACT_COIN].bit : 0;
#else
        coin |= input_action_down(pl, ACT_COIN);
#endif
    }
    input_opposites(in);
    in->coin = coin && !coin_held;
    coin_held = coin;
    options_mask(in);
}
