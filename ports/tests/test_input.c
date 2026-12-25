/* Disc-free input tests by djultra64. */
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "input_sdl.h"
#include "menu_sdl.h"
#include "port_menu.h"

static struct {
    char key[64];
    char value[256];
} profile[96];
static size_t profile_size;

const char* config_get(const char* key) {
    size_t i;
    for (i = 0; i < profile_size; i++) {
        if (strcmp(profile[i].key, key) == 0) {
            return profile[i].value;
        }
    }
    return NULL;
}

int config_set(const char* key, const char* value) {
    size_t i;
    for (i = 0; i < profile_size; i++) {
        if (strcmp(profile[i].key, key) == 0) {
            break;
        }
    }
    assert(i < sizeof profile / sizeof profile[0]);
    if (i == profile_size) {
        assert(strlen(key) < sizeof profile[i].key);
        strcpy(profile[i].key, key);
        profile_size++;
    }
    assert(strlen(value) < sizeof profile[i].value);
    strcpy(profile[i].value, value);
    return 1;
}

const char* host_save_path(const char* name) {
    (void)name;
    return NULL;
}

void host_log(const char* fmt, ...) {
    (void)fmt;
}

void test_option_inputs(void);

static int prompt_is(int pl, int action, const char* expected) {
    char label[64];
    int glyph = input_prompt(pl, action, label, sizeof label);
    if (strcmp(label, expected) != 0) {
        fprintf(stderr, "P%d %s: expected %s, got %s\n", pl + 1, input_actions[action].name, expected, label);
    }
    assert(strcmp(label, expected) == 0);
    return glyph;
}

static int key_event(Uint32 type, SDL_Scancode code, int repeat, int action) {
    SDL_Event e = { 0 };
    e.type = type;
    e.key.scancode = code;
    e.key.repeat = repeat != 0;
    input_event(&e);
    return input_event_action(&e, action);
}

static void test_profile(void) {
    char value[40];
    BINDING remap = { BIND_KEY, SDL_SCANCODE_TAB, 0 };
    const BINDING south = { BIND_BUTTON, SDL_GAMEPAD_BUTTON_SOUTH, 0 };
    const BINDING left = { BIND_AXIS, SDL_GAMEPAD_AXIS_LEFTX, -1 };
    assert(input_family_choice(0) == FAMILY_AUTO);
    assert(prompt_is(0, ACT_CONFIRM, "ENTER") != 0);
    assert(prompt_is(0, ACT_DISC_DIALOG, "TAB") != 0);
    assert(key_event(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_TAB, 0, ACT_DISC_DIALOG));
    assert(input_conflicts(ACT_DISC_DIALOG, ACT_CONFIRM));
    assert(input_conflicts(ACT_DISC_DIALOG, ACT_BACK));
    assert(!input_conflicts(ACT_DISC_DIALOG, ACT_COMPARE));
    assert(prompt_is(0, ACT_BACK, "ESC") != 0);
    assert(input_prompt_keyboard(0, ACT_CONFIRM));
    assert(input_prompt_button(0, ACT_CONFIRM) == -1);
    assert(prompt_is(1, ACT_COIN, "UNBOUND") == 0);
    assert(!input_prompt_keyboard(1, ACT_COIN));
    assert(input_prompt_button(1, ACT_COIN) == -1);
    assert(strcmp(binding_name(&south, value, sizeof value), "pad:a") == 0);
    assert(strcmp(binding_name(&left, value, sizeof value), "pad:leftx-") == 0);
    assert(key_event(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_Z, 0, ACT_CONFIRM));
    assert(prompt_is(0, ACT_CONFIRM, "Z") != 0);
    assert(key_event(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_X, 0, ACT_BACK));
    assert(!key_event(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_RETURN, 1, ACT_CONFIRM));

    config_set("custom option", "keep this");
    config_set("p1 b4", "key:V, pad:a");
    config_set("p1 left", "key:Left, pad:leftx-");
    config_set("p1 back", "none");
    input_init();
    assert(bindings[0][ACT_LEFT][1].dir == -1);
    assert(!key_event(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_Z, 0, ACT_CONFIRM));
    assert(key_event(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_RETURN, 0, ACT_CONFIRM));
    assert(prompt_is(0, ACT_BACK, "UNBOUND") == 0);

    assert(!input_conflicts(ACT_CONFIRM, ACT_B4));
    assert(!input_conflicts(ACT_CONFIRM, ACT_APPLY));
    assert(!input_conflicts(ACT_BACK, ACT_EDITOR_BACK));
    assert(input_conflicts(ACT_CONFIRM, ACT_SAVE));
    assert(input_conflicts(ACT_BACK, ACT_COMPARE));
    assert(input_conflicts(ACT_START, ACT_SAVE));
    assert(input_conflicts(ACT_UNDO, ACT_B1));
    assert(input_conflicts(ACT_UNDO, ACT_SAVE));
    assert(input_conflicts(ACT_RULES, ACT_APPLY));
    assert(input_conflicts(ACT_CHANGE_COLOR, ACT_EDITOR_BACK));
    assert(!input_conflicts(ACT_CHANGE_COLOR, ACT_B3));
    input_set(0, ACT_CONFIRM, &south);
    assert(bindings[0][ACT_B4][1].code == SDL_GAMEPAD_BUTTON_SOUTH);
    assert(bindings[0][ACT_APPLY][1].code == SDL_GAMEPAD_BUTTON_SOUTH);
    input_set(0, ACT_CONFIRM, &remap);
    input_set_family(1, FAMILY_SWITCH);
    input_save(0);
    assert(strcmp(config_get("custom option"), "keep this") == 0);
    assert(strcmp(config_get("p1 b4"), "key:V, pad:a") == 0);
    assert(strcmp(config_get("p1 back"), "none") == 0);
    assert(strcmp(config_get("p1 confirm"), "pad:a, key:Tab") == 0);
    assert(strcmp(config_get("p2 controller family"), "switch") == 0);
    input_init();
    assert(input_family_choice(1) == FAMILY_SWITCH);
    assert(input_family(1) == FAMILY_SWITCH);
    assert(input_last_player() == 0);
    assert(prompt_is(0, ACT_CONFIRM, "TAB") != 0);

    profile_size = 0;
    input_init();
    assert(input_family_choice(1) == FAMILY_AUTO);
}

static void test_keyboard_conflicts(void) {
    SDL_Event shared = { 0 };
    const BINDING z = { BIND_KEY, SDL_SCANCODE_Z, 0 };
    const BINDING a = { BIND_KEY, SDL_SCANCODE_A, 0 };

    assert(key_event(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_Z, 0, ACT_CONFIRM));
    assert(prompt_is(0, ACT_CONFIRM, "Z") != 0);
    input_set(0, ACT_BACK, &z);
    assert(!key_event(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_Z, 0, ACT_CONFIRM));
    assert(key_event(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_Z, 0, ACT_BACK));
    assert(prompt_is(0, ACT_CONFIRM, "ENTER") != 0);
    input_defaults(0, ACT_BACK);
    assert(key_event(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_X, 0, ACT_BACK));
    config_set("p1 left", "key:X, pad:dpleft");
    input_load();
    assert(key_event(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_X, 0, ACT_B5));
    assert(!key_event(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_X, 0, ACT_BACK));
    assert(key_event(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_X, 0, ACT_LEFT));
    assert(prompt_is(0, ACT_BACK, "ESC") != 0);

    assert(key_event(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_F, 0, ACT_CONFIRM));
    assert(input_last_player() == 1 && prompt_is(1, ACT_CONFIRM, "F") != 0);
    assert(key_event(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_G, 0, ACT_BACK));
    assert(input_last_player() == 1 && prompt_is(1, ACT_BACK, "G") != 0);
    assert(prompt_is(1, ACT_UNDO, "U") != 0);
    assert(prompt_is(1, ACT_SAVE, "F4") != 0);
    assert(!key_event(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_P, 0, ACT_UNDO));
    assert(!key_event(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_F3, 0, ACT_SAVE));
    assert(key_event(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_U, 0, ACT_UNDO));
    assert(key_event(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_F4, 0, ACT_SAVE));

    input_set(1, ACT_BACK, &a);
    shared.type = SDL_EVENT_KEY_DOWN;
    shared.key.scancode = SDL_SCANCODE_A;
    input_event(&shared);
    assert(input_event_action(&shared, ACT_B1));
    assert(input_last_player() == 0);
    assert(input_event_action(&shared, ACT_BACK));
    assert(input_last_player() == 1);
    assert(prompt_is(1, ACT_BACK, "A") != 0);
    assert(input_prompt_keyboard(1, ACT_BACK));

    input_require_release(1);
    assert(!input_event_action(&shared, ACT_BACK));
    assert(input_event_action(&shared, ACT_B1));
    assert(input_last_player() == 0);
    profile_size = 0;
    input_init();
}

static int pump(int action, SDL_JoystickID id) {
    SDL_Event e;
    int pressed = 0;
    while (SDL_PollEvent(&e)) {
        input_event(&e);
        if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && e.gbutton.which == id) {
            pressed += input_event_action(&e, action);
        } else if (e.type == SDL_EVENT_GAMEPAD_AXIS_MOTION && e.gaxis.which == id) {
            pressed += input_event_action(&e, action);
        }
    }
    return pressed;
}

static SDL_JoystickID attach_pad(SDL_GamepadType type, const char* name) {
    SDL_VirtualJoystickDesc desc;
    SDL_JoystickID id;
    char guid[33], mapping[512];
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.name = name;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_DPAD_RIGHT + 1;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.button_mask = (1u << desc.nbuttons) - 1u;
    desc.axis_mask = (1u << desc.naxes) - 1;
    id = SDL_AttachVirtualJoystick(&desc);
    assert(id != 0);
    SDL_GUIDToString(SDL_GetJoystickGUIDForID(id), guid, sizeof guid);
    snprintf(mapping, sizeof mapping,
             "%s,%s,a:b0,b:b1,x:b2,y:b3,back:b4,start:b6,leftstick:b7,rightstick:b8,"
             "leftshoulder:b9,rightshoulder:b10,dpup:b11,dpdown:b12,dpleft:b13,dpright:b14,"
             "leftx:a0,lefty:a1,lefttrigger:a4,righttrigger:a5,type:%s,", guid, name, SDL_GetGamepadStringForType(type));
    assert(SDL_AddGamepadMapping(mapping) >= 0);
    pump(ACT_CONFIRM, 0);
    return id;
}

static void button(SDL_Joystick* joy, int code, int down) {
    assert(SDL_SetJoystickVirtualButton(joy, code, down != 0));
}

static void test_controllers(void) {
    assert(!host_two_controllers());
    SDL_JoystickID ps_id = attach_pad(SDL_GAMEPAD_TYPE_PS5, "Test PlayStation");
    assert(!host_two_controllers());
    SDL_JoystickID switch_id = attach_pad(SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO, "Test Switch");
    assert(host_two_controllers());
    SDL_Joystick *ps, *ns;
    HOST_INPUT in = { 0 };
    int ps_glyph, xbox_glyph;

    assert(input_pad_player(ps_id) == 0);
    assert(input_pad_player(switch_id) == 1);
    ps = SDL_GetGamepadJoystick(input_pad(0));
    ns = SDL_GetGamepadJoystick(input_pad(1));
    assert(input_family(0) == FAMILY_PS);
    assert(input_family(1) == FAMILY_SWITCH);
    ps_glyph = prompt_is(0, ACT_CONFIRM, "CROSS");
    assert(input_prompt_button(0, ACT_CONFIRM) == SDL_GAMEPAD_BUTTON_SOUTH);
    assert(!input_prompt_keyboard(0, ACT_CONFIRM));
    assert(prompt_is(0, ACT_BACK, "CIRCLE") != 0);
    assert(prompt_is(0, ACT_COMPARE, "SQUARE") != 0);
    assert(prompt_is(0, ACT_B2, "TRIANGLE") != 0);
    assert(prompt_is(1, ACT_CONFIRM, "B") != 0);
    assert(prompt_is(1, ACT_BACK, "A") != 0);
    assert(prompt_is(1, ACT_COMPARE, "Y") != 0);
    assert(prompt_is(1, ACT_B2, "X") != 0);
    assert(prompt_is(1, ACT_DISC_DIALOG, "X") != 0);
    assert(prompt_is(0, ACT_DISC_DIALOG, "TRIANGLE") != 0);

    input_set_family(0, FAMILY_XBOX);
    xbox_glyph = prompt_is(0, ACT_CONFIRM, "A");
    assert(prompt_is(0, ACT_DISC_DIALOG, "Y") != 0);
    assert(xbox_glyph != 0 && ps_glyph != 0 && xbox_glyph != ps_glyph);
    input_set_family(0, FAMILY_AUTO);
    assert(prompt_is(0, ACT_CONFIRM, "CROSS") == ps_glyph);

    assert(key_event(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_RETURN, 0, ACT_CONFIRM));
    assert(prompt_is(0, ACT_CONFIRM, "ENTER") != 0);
    assert(input_prompt_keyboard(0, ACT_CONFIRM));
    assert(input_prompt_button(0, ACT_CONFIRM) == -1);
    assert(SDL_SetJoystickVirtualAxis(ps, SDL_GAMEPAD_AXIS_LEFTX, 4000));
    assert(pump(ACT_RIGHT, ps_id) == 0);
    assert(prompt_is(0, ACT_CONFIRM, "ENTER") != 0);

    button(ns, SDL_GAMEPAD_BUTTON_SOUTH, 1);
    assert(pump(ACT_CONFIRM, switch_id) == 1);
    assert(input_last_player() == 1);
    assert(input_action_down(1, ACT_CONFIRM));
    assert(!input_action_down(0, ACT_CONFIRM));
    ActionHint retry, quit;
    assert(input_hint(&retry, input_last_player(), ACT_CONFIRM, "LOOK AGAIN"));
    assert(input_hint(&quit, input_last_player(), ACT_BACK, "QUIT"));
    assert(retry.shape == HINT_BUTTON && !strcmp(retry.label, "B"));
    assert(quit.shape == HINT_BUTTON && !strcmp(quit.label, "A"));
    ActionHint music[MAX_ACTION_HINTS];
    assert(host_opt_hints(OPT_KEYS_MUSIC, music) == 3);
    assert(!strcmp(music[0].label, "B") && !strcmp(music[0].verb, "FORMAT"));
    assert(!strcmp(music[1].label, "D-PAD") && !strcmp(music[1].verb, "PAGE"));
    assert(!strcmp(music[2].label, "A") && !strcmp(music[2].verb, "BACK"));

    button(ps, SDL_GAMEPAD_BUTTON_SOUTH, 1);
    assert(pump(ACT_CONFIRM, ps_id) == 1);
    assert(input_last_player() == 0);
    assert(input_action_down(0, ACT_CONFIRM));
    assert(prompt_is(0, ACT_CONFIRM, "CROSS") == ps_glyph);
    assert(input_hint(&retry, input_last_player(), ACT_CONFIRM, "LOOK AGAIN"));
    assert(input_hint(&quit, input_last_player(), ACT_BACK, "QUIT"));
    assert(retry.shape == HINT_CROSS && quit.shape == HINT_CIRCLE);
    assert(host_opt_hints(OPT_KEYS_MUSIC, music) == 3);
    assert(music[0].shape == HINT_CROSS && music[2].shape == HINT_CIRCLE);
    assert(!strcmp(music[0].label, "CROSS") && !strcmp(music[2].label, "CIRCLE"));
    input_set_family(0, FAMILY_XBOX);
    assert(host_opt_hints(OPT_KEYS_MUSIC, music) == 3);
    assert(!strcmp(music[0].label, "A") && !strcmp(music[2].label, "B"));
    input_set_family(0, FAMILY_AUTO);
    input_require_release(0);
    assert(!input_action_down(0, ACT_CONFIRM));
    assert(!input_action_down(0, ACT_APPLY));
    assert(input_action_down(1, ACT_CONFIRM));
    input_read(&in);
    assert(in.player[0] == 0 && in.player[1] == JVS_B4 && in.coin == 0);

    assert(SDL_SetJoystickVirtualAxis(ps, SDL_GAMEPAD_AXIS_LEFTX, 22000));
    assert(pump(ACT_RIGHT, ps_id) == 1);
    assert(prompt_is(0, ACT_RIGHT, "LEFTX+") != 0);
    assert(host_opt_hints(OPT_KEYS_MUSIC, music) == 3);
    assert(!strcmp(music[1].label, "L STICK"));
    button(ps, SDL_GAMEPAD_BUTTON_DPAD_LEFT, 1);
    assert(pump(ACT_LEFT, ps_id) && input_action_down(0, ACT_LEFT));
    assert(host_opt_hints(OPT_KEYS_MUSIC, music) == 3 && !strcmp(music[1].label, "D-PAD"));
    button(ps, SDL_GAMEPAD_BUTTON_DPAD_LEFT, 0);
    pump(ACT_LEFT, ps_id);
    assert(SDL_SetJoystickVirtualAxis(ps, SDL_GAMEPAD_AXIS_LEFTX, 0));
    pump(ACT_RIGHT, ps_id);
    assert(SDL_SetJoystickVirtualAxis(ps, SDL_GAMEPAD_AXIS_LEFTX, 22000));
    assert(pump(ACT_RIGHT, ps_id) == 1);
    assert(input_prompt_button(0, ACT_RIGHT) == -1);
    assert(!input_prompt_keyboard(0, ACT_RIGHT));
    input_require_release(0);
    assert(!input_action_down(0, ACT_RIGHT));
    assert(SDL_SetJoystickVirtualAxis(ps, SDL_GAMEPAD_AXIS_LEFTX, 24000));
    assert(pump(ACT_RIGHT, ps_id) == 0);
    assert(SDL_SetJoystickVirtualAxis(ps, SDL_GAMEPAD_AXIS_LEFTX, 0));
    pump(ACT_RIGHT, ps_id);
    assert(SDL_SetJoystickVirtualAxis(ps, SDL_GAMEPAD_AXIS_LEFTX, 22000));
    assert(pump(ACT_RIGHT, ps_id) == 1);
    assert(input_action_down(0, ACT_RIGHT));
    assert(!input_action_down(0, ACT_CONFIRM));

    button(ps, SDL_GAMEPAD_BUTTON_SOUTH, 0);
    pump(ACT_CONFIRM, ps_id);
    button(ps, SDL_GAMEPAD_BUTTON_SOUTH, 1);
    assert(pump(ACT_CONFIRM, ps_id) == 1);
    assert(input_action_down(0, ACT_APPLY));

    button(ps, SDL_GAMEPAD_BUTTON_LEFT_STICK, 1);
    assert(pump(ACT_UNDO, ps_id) == 1);
    in = (HOST_INPUT){ 0 };
    input_read(&in);
    assert(in.player[0] == (JVS_RIGHT | JVS_B4) && in.coin == 0);

    input_set(0, ACT_CONFIRM, &(BINDING){ BIND_BUTTON, SDL_GAMEPAD_BUTTON_RIGHT_STICK, 0 });
    input_menu_mode(1);
    in = (HOST_INPUT){ 0 };
    input_read(&in);
    assert(in.player[0] == JVS_RIGHT && in.player[1] == JVS_B4);
    button(ps, SDL_GAMEPAD_BUTTON_RIGHT_STICK, 1);
    assert(pump(ACT_CONFIRM, ps_id) == 1);
    assert(input_hint(&retry, input_last_player(), ACT_CONFIRM, "LOOK AGAIN"));
    assert(!strcmp(retry.label, "R3") && retry.shape == HINT_KEY);
    in = (HOST_INPUT){ 0 };
    input_read(&in);
    assert(in.player[0] == (JVS_RIGHT | JVS_B4));
    button(ps, SDL_GAMEPAD_BUTTON_SOUTH, 0);
    pump(ACT_CONFIRM, ps_id);
    input_menu_mode(0);
    in = (HOST_INPUT){ 0 };
    input_read(&in);
    assert(in.player[0] == JVS_RIGHT);

    button(ps, SDL_GAMEPAD_BUTTON_BACK, 1);
    assert(pump(ACT_COIN, ps_id) == 1);
    in = (HOST_INPUT){ 0 };
    input_read(&in);
    assert(in.player[0] == (JVS_RIGHT | JVS_SERVICE) && in.coin == 0);     /* the taunt's, held as long as it is */
    input_menu_mode(1);
    in = (HOST_INPUT){ 0 };
    input_read(&in);
    assert((in.player[0] & JVS_SERVICE) == 0);
    input_menu_mode(0);

    assert(SDL_DetachVirtualJoystick(ps_id));
    pump(ACT_CONFIRM, ps_id);
    assert(input_pad(0) == NULL);
    assert(!host_two_controllers());
    assert(input_pad_player(switch_id) == 1);
    assert(prompt_is(0, ACT_CONFIRM, "ENTER") != 0);
    assert(!input_action_down(0, ACT_CONFIRM));

    assert(SDL_DetachVirtualJoystick(switch_id));
    pump(ACT_CONFIRM, switch_id);
    assert(input_pad(1) == NULL);
}

static void test_waiting_controller(void) {
    input_defaults(0, ACT_CONFIRM);  /* previous case remapped this player to right stick */
    SDL_JoystickID first = attach_pad(SDL_GAMEPAD_TYPE_PS5, "Test first");
    SDL_JoystickID second = attach_pad(SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO, "Test second");
    SDL_JoystickID third = attach_pad(SDL_GAMEPAD_TYPE_XBOXONE, "Test third");
    assert(input_pad_player(first) == 0);
    assert(input_pad_player(second) == 1);
    assert(host_two_controllers());
    assert(input_pad_player(third) == -1);
    host_vote_pads();  /* Forget disconnections before the vote started. */
    assert(host_vote_pads() == 3);
    assert(SDL_DetachVirtualJoystick(first));
    pump(ACT_CONFIRM, third);
    assert(input_pad_player(third) == 0);
    assert(host_vote_pads() == 2);  /* The replacement cannot inherit P1's vote. */
    assert(host_vote_pads() == 3);
    assert(input_pad_player(second) == 1);
    button(SDL_GetGamepadJoystick(input_pad(0)), SDL_GAMEPAD_BUTTON_SOUTH, 1);
    assert(pump(ACT_CONFIRM, third) == 1);
    assert(prompt_is(0, ACT_CONFIRM, "A") != 0);
    assert(SDL_DetachVirtualJoystick(third));
    assert(SDL_DetachVirtualJoystick(second));
    pump(ACT_CONFIRM, 0);
    assert(input_pad(0) == NULL && input_pad(1) == NULL);
    assert(host_vote_pads() == 0);
}

/* The color chooser and the editor share physical inputs with different verbs.
   Exercise the binding and the displayed label together on each family. */
static void test_color_bindings(void) {
    static const SDL_GamepadType types[] = {
        SDL_GAMEPAD_TYPE_XBOXONE, SDL_GAMEPAD_TYPE_PS5, SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO
    };
    static const struct {
        int button, action;
        const char *label[3];
    } buttons[] = {
        { SDL_GAMEPAD_BUTTON_WEST, ACT_B1, {"X", "SQUARE", "Y"} },
        { SDL_GAMEPAD_BUTTON_NORTH, ACT_B2, {"Y", "TRIANGLE", "X"} },
        { SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, ACT_B3, {"RB", "R1", "R"} },
        { SDL_GAMEPAD_BUTTON_SOUTH, ACT_B4, {"A", "CROSS", "B"} },
        { SDL_GAMEPAD_BUTTON_EAST, ACT_B5, {"B", "CIRCLE", "A"} },
        { SDL_GAMEPAD_BUTTON_SOUTH, ACT_APPLY, {"A", "CROSS", "B"} },
        { SDL_GAMEPAD_BUTTON_EAST, ACT_EDITOR_BACK, {"B", "CIRCLE", "A"} },
        { SDL_GAMEPAD_BUTTON_WEST, ACT_COMPARE, {"X", "SQUARE", "Y"} },
        { SDL_GAMEPAD_BUTTON_START, ACT_START, {"MENU", "OPTIONS", "+"} },
        { SDL_GAMEPAD_BUTTON_NORTH, ACT_SAVE, {"Y", "TRIANGLE", "X"} },
        { SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, ACT_CHANGE_COLOR, {"RB", "R1", "R"} },
        { SDL_GAMEPAD_BUTTON_RIGHT_STICK, ACT_RULES, {"RIGHT STICK", "R3", "RIGHT STICK"} },
        { SDL_GAMEPAD_BUTTON_LEFT_STICK, ACT_UNDO, {"LEFT STICK", "L3", "LEFT STICK"} }
    };
    static const char *triggers[] = {"RT", "R2", "ZR"};
    input_menu_mode(1);
    for (int family = 0; family < 3; ++family) {
        for (int a = 0; a < ACTIONS; ++a) input_defaults(0, a);
        SDL_JoystickID id = attach_pad(types[family], "Color Edit pad");
        SDL_Joystick *pad = SDL_GetGamepadJoystick(input_pad(0));
        assert(pad && input_pad_player(id) == 0);
        for (size_t i = 0; i < sizeof buttons / sizeof buttons[0]; ++i) {
            int a = buttons[i].action;
            button(pad, buttons[i].button, 1);
            assert(pump(a, id) == 1 && input_action_down(0, a));
            assert(prompt_is(0, a, buttons[i].label[family]) != 0);
            assert(input_prompt_button(0, a) == buttons[i].button);
            input_require_release(0);
            assert(!input_action_down(0, a));
            button(pad, buttons[i].button, 0);
            pump(a, id);
        }
        assert(SDL_SetJoystickVirtualAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 32767));
        assert(pump(ACT_B6, id) && input_action_down(0, ACT_B6));
        assert(prompt_is(0, ACT_B6, triggers[family]) != 0);
        input_set(0, ACT_COMPARE, &(BINDING){BIND_BUTTON, SDL_GAMEPAD_BUTTON_NORTH, 0});
        button(pad, SDL_GAMEPAD_BUTTON_NORTH, 1);
        assert(pump(ACT_COMPARE, id) == 1 && input_action_down(0, ACT_COMPARE));
        assert(prompt_is(0, ACT_COMPARE, buttons[1].label[family]) != 0);
        assert(input_action_down(0, ACT_B2));
        assert(SDL_DetachVirtualJoystick(id));
        pump(ACT_COMPARE, id);
        assert(input_pad(0) == NULL && prompt_is(0, ACT_COMPARE, "TAB") != 0);
    }
    for (int a = 0; a < ACTIONS; ++a) input_defaults(0, a);
    input_menu_mode(0);
}

static int save_key(SDL_Scancode code) {
    SDL_Event event = { 0 };
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.scancode = code;
    input_event(&event);
    int action = menu_save_event(&event);
    event.type = SDL_EVENT_KEY_UP;
    input_event(&event);
    return action;
}

static int save_pad(SDL_Joystick *pad, SDL_JoystickID id, int code) {
    SDL_Event event;
    int action = SAVE_WAIT;
    int presses = 0;
    button(pad, code, 1);
    while (SDL_PollEvent(&event)) {
        input_event(&event);
        if (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && event.gbutton.which == id) {
            action = menu_save_event(&event);
            ++presses;
        }
    }
    assert(presses == 1);
    button(pad, code, 0);
    pump(ACT_CONFIRM, id);
    return action;
}

static void test_save_dialog(void) {
    size_t original_profile_size = profile_size;
    profile_size = 0;
    input_init();

    menu_save_begin(0);
    assert(save_key(SDL_SCANCODE_RETURN) == SAVE_RETRY);
    menu_save_begin(0);
    assert(save_key(SDL_SCANCODE_DOWN) == SAVE_WAIT);
    assert(save_key(SDL_SCANCODE_RETURN) == SAVE_BACK);
    menu_save_begin(0);
    assert(save_key(SDL_SCANCODE_DOWN) == SAVE_WAIT);
    assert(save_key(SDL_SCANCODE_DOWN) == SAVE_WAIT);
    assert(save_key(SDL_SCANCODE_RETURN) == SAVE_RETRY);
    menu_save_begin(0);
    assert(save_key(SDL_SCANCODE_UP) == SAVE_WAIT);
    assert(save_key(SDL_SCANCODE_RETURN) == SAVE_BACK);

    menu_save_begin(1);
    assert(save_key(SDL_SCANCODE_DOWN) == SAVE_WAIT);
    assert(save_key(SDL_SCANCODE_DOWN) == SAVE_WAIT);
    assert(save_key(SDL_SCANCODE_RETURN) == SAVE_DISCARD);
    menu_save_begin(1);
    assert(save_key(SDL_SCANCODE_UP) == SAVE_WAIT);
    assert(save_key(SDL_SCANCODE_ESCAPE) == SAVE_BACK);

    input_set(0, ACT_CONFIRM, &(BINDING){ BIND_KEY, SDL_SCANCODE_TAB, 0 });
    input_set(0, ACT_BACK, &(BINDING){ BIND_KEY, SDL_SCANCODE_INSERT, 0 });
    input_set(0, ACT_DOWN, &(BINDING){ BIND_KEY, SDL_SCANCODE_PAGEDOWN, 0 });
    menu_save_begin(0);
    assert(save_key(SDL_SCANCODE_TAB) == SAVE_RETRY);
    menu_save_begin(1);
    assert(save_key(SDL_SCANCODE_PAGEDOWN) == SAVE_WAIT);
    assert(save_key(SDL_SCANCODE_PAGEDOWN) == SAVE_WAIT);
    assert(save_key(SDL_SCANCODE_INSERT) == SAVE_BACK);

    SDL_JoystickID id = attach_pad(SDL_GAMEPAD_TYPE_XBOXONE, "Test save dialog");
    SDL_Joystick *pad = SDL_GetGamepadJoystick(input_pad(0));
    assert(pad != NULL);
    menu_save_begin(1);
    assert(save_pad(pad, id, SDL_GAMEPAD_BUTTON_DPAD_UP) == SAVE_WAIT);
    assert(save_pad(pad, id, SDL_GAMEPAD_BUTTON_SOUTH) == SAVE_DISCARD);
    menu_save_begin(0);
    assert(save_pad(pad, id, SDL_GAMEPAD_BUTTON_EAST) == SAVE_BACK);
    assert(SDL_DetachVirtualJoystick(id));
    pump(ACT_CONFIRM, id);

    profile_size = original_profile_size;
    input_init();
}

int main(void) {
    assert(SDL_Init(SDL_INIT_GAMEPAD));
    input_init();
    test_profile();
    test_keyboard_conflicts();
    test_controllers();
    test_waiting_controller();
    test_color_bindings();
    test_option_inputs();
    test_save_dialog();
    SDL_Quit();
    puts("Input actions and controller prompts passed.");
    return 0;
}
