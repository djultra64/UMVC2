/* Exercise the actual private capture and dialog paths without the window or renderer. */
#undef NDEBUG
#include <assert.h>
int host_unlock;    /* nl_am.c's: the game reads it on its selection screens */
#include "../port/sdl/options_host.c"

void test_option_inputs(void) {
    BINDING rb = { BIND_BUTTON, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, 0 };
    BINDING lb = { BIND_BUTTON, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, 0 };
    BINDING y = { BIND_KEY, SDL_SCANCODE_Y, 0 };
    ActionHint hints[MAX_ACTION_HINTS];
    SDL_Event e = { 0 };
    input_init();
    bind_put(0, ACT_B3, &rb, 0);
    assert(bindings[0][ACT_B3][1].code == rb.code && bindings[0][ACT_B3][2].code == lb.code);
    bind_put(0, ACT_B3, &lb, 0);
    assert(bindings[0][ACT_B3][1].code == lb.code && bindings[0][ACT_B3][2].code == rb.code);
    bind_put(0, ACT_BACK, &y, 0);
    begin_bind(0, ACT_B1);
    assert(host_opt_capture() && host_opt_capkind() == 1);
    e.type = SDL_EVENT_KEY_DOWN;
    e.key.scancode = SDL_SCANCODE_Y;
    input_event(&e);
    assert(host_opt_hints(OPT_KEYS_ASK, hints) == 2);
    assert(!strcmp(hints[1].label, "Y") && !strcmp(hints[1].verb, "CANCEL"));
    assert(host_opt_hints(OPT_KEYS_MUSIC, hints) == 3);
    assert(!strcmp(hints[2].label, "Y") && !strcmp(hints[2].verb, "BACK"));
    assert(hints[2].shape == HINT_KEY && !strcmp(hints[0].verb, "FORMAT"));
    assert(options_event(&e) && !host_opt_capture());
    assert(options_apply() == MENU_ASK_NONE);
    /* UNLOCK ALL is in force as soon as it is turned over, and kept for the next start */
    config_set("unlock", "off");
    host_unlock = 0;
    assert(!host_opt_unlock());
    host_opt_unlock_toggle();
    assert(host_opt_unlock() && host_unlock == 1);
    host_opt_unlock_toggle();
    assert(!host_opt_unlock() && host_unlock == 0);
    e.key.scancode = SDL_SCANCODE_RETURN;
    e.key.mod = SDL_KMOD_ALT;
    input_event(&e);
    assert(!input_event_action(&e, ACT_CONFIRM));
    e.type = SDL_EVENT_QUIT;
    cap = CAP_FIELD;
    assert(!options_event(&e));
    cap = CAP_NONE;
}
