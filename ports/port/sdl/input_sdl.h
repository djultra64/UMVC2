/*
 * input_sdl.h  The players' controls (input_sdl.c)
 */

#ifndef INPUT_SDL_H
#define INPUT_SDL_H

#include "sdl_front.h"

#include "naomi_input.h"
#include "port_actions.h"

enum { MAX_BINDINGS = 6 };

typedef struct {
    const char* name;
    uint32_t bit;           /* 0 for coin and host-only actions */
} INPUT_ACTION;

enum { BIND_NONE, BIND_KEY, BIND_BUTTON, BIND_AXIS };

typedef struct {
    int type;
    int code;
    int dir;                /* an axis: -1 or 1 */
} BINDING;

extern const INPUT_ACTION input_actions[ACTIONS];
extern BINDING bindings[2][ACTIONS][MAX_BINDINGS];     /* ended by BIND_NONE */

void input_init(void);
void input_defaults(int pl, int action);
void input_event(const SDL_Event* e);
SDL_Gamepad* input_pad(int pl);
int input_pad_player(SDL_JoystickID id);
void options_mask(HOST_INPUT* in);   /* options_host.c: nothing for the game while the host reads the keys */
int input_held(int pl, const BINDING* b);
void input_read(HOST_INPUT* in);
void input_menu_mode(int enabled);
void input_load(void);
void input_save(int pl);
void input_set(int pl, int action, const BINDING* b);
const char* binding_name(const BINDING* b, char* buf, size_t size);

int input_family_choice(int pl);
int input_family(int pl);
void input_set_family(int pl, int family);
int input_last_player(void);
int input_prompt(int pl, int action, char* label, size_t size);
int input_hint(ActionHint* hint, int pl, int action, const char* verb);
int input_prompt_button(int pl, int action); /* SDL pad button, or -1 */
int input_prompt_keyboard(int pl, int action);
const char* input_binding_label(int pl, const BINDING* b, char* buf, size_t size);
/* Query after input_event has received this event. */
int input_event_action(const SDL_Event* e, int action);
int input_action_down(int pl, int action);
void input_require_release(int pl);
int input_conflicts(int act, int other);

#endif
