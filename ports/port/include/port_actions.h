/* Logical actions. The first twelve keep the original configuration order. */
#ifndef PORT_ACTIONS_H
#define PORT_ACTIONS_H

enum {
    ACT_UP, ACT_DOWN, ACT_LEFT, ACT_RIGHT, ACT_B1, ACT_B2, ACT_B3, ACT_B4, ACT_B5, ACT_B6,
    ACT_START, ACT_COIN, ACT_CONFIRM, ACT_BACK, ACT_UNDO, ACT_RULES, ACT_READY,
    ACT_APPLY, ACT_COMPARE, ACT_SAVE, ACT_CHANGE_COLOR, ACT_EDITOR_BACK, ACT_DISC_DIALOG, ACTIONS
};
enum { FAMILY_AUTO, FAMILY_XBOX, FAMILY_PS, FAMILY_SWITCH, FAMILIES };

enum { OPT_KEYS_OK, OPT_KEYS_CHANGE, OPT_KEYS_BIND, OPT_KEYS_ASK, OPT_KEYS_FIELD, OPT_KEYS_CAPTURE, OPT_KEYS_MUSIC };
enum { HINT_KEY, HINT_BUTTON, HINT_CROSS, HINT_CIRCLE, HINT_SQUARE, HINT_TRIANGLE };
enum { MAX_ACTION_HINTS = 4 };
typedef struct {
    int shape;
    char label[32];
    char verb[24];
} ActionHint;

int host_opt_hints(int kind, ActionHint hints[MAX_ACTION_HINTS]);

/* The local menu translates its own bindings. Combat and direct play retain JVS controls. */
void host_home_controls(int active, int changed);
unsigned host_team_buttons(int side);

#endif
