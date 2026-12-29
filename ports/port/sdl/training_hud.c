/* The training menu and match readouts share a straight-alpha layer with the two input strips and the collision boxes. */
#include <stdio.h>
#include <string.h>
#include "rd.h"
#include "team_hud.h"
#include "menu_type.h"
#include "port_actions.h"
#include "training_tools.h"
#include "training_replay.h"
#include "training_boxes.h"
#include "training_inputs.h"
#include "training_moves.h"

enum { W = RD_WIDTH, H = RD_HEIGHT };
static uint32_t layer[W * H];
static TrainingView view;
static int published;

#define WHITE 0xfff8fbffu
#define GOLD  0xffffce55u
#define AQUA  0xff61f5e6u
#define SUB   0xffafc5e5u

void host_training_publish(const TrainingView *frame)
{
    published = frame != NULL;
    if (frame) view = *frame;
}

static void rect(int x, int y, int w, int h, uint32_t color)
{
    for (int j = 0; j < h; j++)
        for (int i = x < 0 ? -x : 0; i < w && x + i < W; i++)    /* the move list is wider than 4:3 */
            layer[(y + j) * W + x + i] = color;
}

static void label(int x, int y, int width, int cap, uint32_t color, const char *s, int center)
{
    menu_heading(layer, W, H, x, y, width, cap, color, s, center);
}

static void command(int x, int y, int action, const char *text)
{
    int width = menu_action_icon(layer, W, H, x, y, view.player, action, 1);
    label(x + width + 6, y + 1, 79, 9, WHITE, text, 0);
}

static void tools_menu(void)
{
    static const char *const titles[] = {
        "COMBO DAMAGE", "HITBOXES", "INPUT HISTORY", "LIFE RECOVERY", "DUMMY RECORDING",
        "AUTO GAUGE", "INPUT DELAY", "MOVE LIST", "SPECTATE", "CLEAR STATS", "RESUME"
    };
    static const char *const help[] = {
        "LAST HIT, TOTAL DAMAGE AND HITS / BEST   -   STUN LEFT / DEALT",
        "RED ATTACK   -   BLUE HURTBOX   -   GREEN COLLISION",
        "DIRECTIONS, BUTTONS AND FRAMES HELD   -   NEWEST FIRST",
        "RESTORE LIFE AFTER A COMBO. KNOCKOUTS STAY DISABLED.",
        "RECORD AS THE DUMMY. PAUSE TO STOP, THEN SELECT PLAY OR LOOP.",
        "REFILL BOTH HYPER COMBO GAUGES AUTOMATICALLY.",
        "DELAY PLAYER INPUTS IN THE FIGHT ONLY.",
        "BROWSE SPECIAL MOVES AND HYPER COMBOS FOR BOTH TEAMS.",
        "RESTART WITH TWO CPU TEAMS. SELECT AGAIN TO CONTROL A FIGHTER.",
        "RESET DAMAGE RECORDS AND INPUT HISTORY. KEEP THE RECORDING.",
        "APPLY SETTINGS AND RETURN TO THE FIGHT."
    };
    static const char *const sides[] = { "OFF", "P1", "P2", "BOTH" };
    static const char *const modes[] = { "OFF", "RECORD", "PLAY", "LOOP" };
    char delay[24], recording[32];
    snprintf(delay, sizeof delay, "%d FRAME%s", view.delay, view.delay == 1 ? "" : "S");
    if (view.length) snprintf(recording, sizeof recording, "%s  %d F", modes[view.mode], view.length);
    else snprintf(recording, sizeof recording, "%s", modes[view.mode]);
    const char *values[] = {
        view.damage_sides ? "ON" : "OFF", view.boxes ? "ON" : "OFF", sides[view.inputs],
        view.life ? "ON" : "OFF", view.ready ? recording : "UNAVAILABLE",
        view.gauge ? "ON" : "OFF", delay, NULL, view.watch ? "STOP" : "CPU VS CPU", NULL, NULL
    };
    int left = (W - 490) / 2;
    rect(0, 0, W, H, 0x66040a20);
    rect(left - 2, 30, 494, 420, 0xff020616);
    rect(left, 32, 490, 416, 0xfc0a142f);
    rect(left, 32, 490, 3, AQUA);
    rect(left, 35, 490, 49, 0xff112852);
    label(left + 22, 50, 340, 19, WHITE, "TRAINING TOOLS", 0);
    label(left + 371, 53, 98, 12, AQUA, view.player ? "PLAYER 2" : "PLAYER 1", 1);
    for (int i = 0; i < TOOL_COUNT; i++) {
        int y = 90 + 26 * i + (i >= TOOL_MOVES ? 5 : 0);
        int active = view.cursor == i;
        rect(left + 12, y, 466, 24, active ? 0xff254784 : i & 1 ? 0xff101e3c : 0xff132447);
        if (active) rect(left + 12, y, 4, 24, GOLD);
        label(left + 28, y + 6, 247, 12, active ? GOLD : WHITE, titles[i], 0);
        if (!values[i]) continue;
        int disabled = i == TOOL_REPLAY && !view.ready;
        uint32_t ink = disabled || !strcmp(values[i], "OFF") ? SUB : AQUA;
        label(left + 294, y + 6, 154, 12, ink, values[i], 1);
        if (active && !disabled && i < TOOL_MOVES) {
            for (int n = -5; n <= 5; n++) {
                int d = n < 0 ? -n : n;
                rect(left + 280 + d, y + 12 + n, 3, 1, GOLD);
                rect(left + 460 - d, y + 12 + n, 3, 1, GOLD);
            }
        }
    }
    const char *hint = view.cursor == TOOL_REPLAY && !view.ready ?
        "SELECT DUMMY IN DUMMY SELECT TO RECORD OR PLAY." : help[view.cursor];
    label(left + 19, 386, 452, 10, SUB, hint, 1);
    rect(left + 15, 408, 460, 1, 0xff325480);
    /* The in-fight pause reads the JVS actions through decide_sw_get and KEY_HK. */
    command(left + 34, 423, ACT_B4, "SELECT");
    command(left + 190, 423, ACT_B5, "BACK");
    command(left + 334, 423, ACT_START, "RESUME");
}

int host_training_move_pages(int fighter, int ultimate)
{
    int count;
    training_moves(fighter, ultimate, &count);
    return count > 0 ? (count + TRAINING_MOVE_ROWS - 1) / TRAINING_MOVE_ROWS : 1;
}

/* One word of a command as icons, from "236", "LP", "PP", "HP+LK" or "LP/PP/HP". Returns its width, or 0 when it is text.
   Without draw it only measures. */
static int icons(int x, int y, const char *s, int n, int draw)
{
    static const struct { char name[3]; signed char a, b; } keys[] = {
        { "LP", TRAINING_KEY_LP, -1 }, { "HP", TRAINING_KEY_HP, -1 }, { "PP", TRAINING_KEY_LP, TRAINING_KEY_HP },
        { "LK", TRAINING_KEY_LK, -1 }, { "HK", TRAINING_KEY_HK, -1 }, { "KK", TRAINING_KEY_LK, TRAINING_KEY_HK },
        { "P", TRAINING_KEY_P, -1 }, { "K", TRAINING_KEY_K, -1 },
    };
    const int start = x;
    for (int i = 0; i < n;) {
        if (s[i] >= '1' && s[i] <= '9') {
            if (draw && s[i] == '5') label(x, y - 5, 14, 10, SUB, "N", 1);
            else if (draw) host_training_input_arrow(layer, W, H, s[i] - '0', x + 8, y);
            x += 16;
            i++;
            continue;
        }
        if (i && (s[i] == '/' || s[i] == '+')) {
            char mark[2] = { s[i], 0 };
            if (draw) label(x, y - 5, 10, 10, SUB, mark, 1);
            x += 11;
            i++;
            continue;
        }
        int k = 0, len = 0;
        for (; k < (int)(sizeof keys / sizeof *keys); k++) {
            len = (int)strlen(keys[k].name);
            char after = i + len < n ? s[i + len] : '/';
            if (i + len <= n && !strncmp(s + i, keys[k].name, (size_t)len) && (after == '/' || after == '+')) break;
        }
        if (k == (int)(sizeof keys / sizeof *keys)) return 0;
        for (int b = 0; b < 2; b++) {
            int key = b ? keys[k].b : keys[k].a;
            if (key < 0) continue;
            if (draw) host_training_input_button(layer, W, H, key, x + 9, y);
            x += 19;
        }
        i += len;
    }
    return x - start;
}

/* A command: its stick motions and buttons as icons, facing right, and the rest as text of the given size. y is the middle. */
static int command_line(int x, int y, int cap, const char *s, int draw)
{
    const int start = x;
    while (*s) {
        char text[96];
        int n = (int)strcspn(s, " "), core = n, used = 0;
        while (core && strchr(",)", s[core - 1])) core--;
        int wide = core ? icons(0, 0, s, core, 0) : 0;
        if (wide) {
            if (draw) icons(x, y, s, core, 1);
            x += wide;
            used = core;
            n = core;
            if (s[used] == ' ') x += 4;
        } else if (n == 1 && *s == '+') {
            if (draw) label(x, y - 5, 10, 10, SUB, "+", 1);
            x += 14;
            used = 1;
        } else {
            /* words up to the next icon, with one spacing */
            int from = 0;
            do {
                from = used += (int)strcspn(s + used, " ");
                while (s[used] == ' ') used++;
                n = (int)strcspn(s + used, " ");
                for (core = n; core && strchr(",)", s[used + core - 1]);) core--;
            } while (s[used] && !(core && icons(0, 0, s + used, core, 0)) && !(n == 1 && s[used] == '+'));
            if (from > (int)sizeof text - 1) from = sizeof text - 1;
            memcpy(text, s, (size_t)from);
            text[from] = 0;
            wide = type_ready() ? (int)type_width((float)cap, text) + 1 : from * 6;
            if (draw) label(x, y - cap / 2, wide + 2, cap, *text == '(' ? SUB : WHITE, text, 0);
            x += wide + 6;
        }
        s += used;
        while (*s == ' ') s++;
    }
    return x - start;
}

static void motion(int x, int y, int width, const char *s)
{
    int cap = 11;
    while (cap > 5 && command_line(0, 0, cap, s, 0) > width) cap--;
    command_line(x, y, cap, s, 1);
}

static void move_list(void)
{
    static const struct { int key; const char *name; } legend[] = {
        { TRAINING_KEY_LP, "LIGHT PUNCH" }, { TRAINING_KEY_HP, "HEAVY PUNCH" }, { TRAINING_KEY_LK, "LIGHT KICK" },
        { TRAINING_KEY_HK, "HEAVY KICK" }, { TRAINING_KEY_P, "ANY PUNCH" }, { TRAINING_KEY_K, "ANY KICK" },
    };
    const int left = (W - 654) / 2, from = view.move_page * TRAINING_MOVE_ROWS;
    int count;
    const TrainingMove *moves = training_moves(view.fighter, view.ultimate, &count);
    char page[32];
    snprintf(page, sizeof page, "PAGE  %d / %d", view.move_page + 1,
             host_training_move_pages(view.fighter, view.ultimate));
    rect(0, 0, W, H, 0x78040a20);
    rect(left - 2, 30, 658, 420, 0xff020616);
    rect(left, 32, 654, 416, 0xfd0a142f);
    rect(left, 32, 654, 3, AQUA);
    rect(left, 35, 654, 49, 0xff112852);
    label(left + 18, 44, 100, 13, WHITE, "MOVE LIST", 0);
    label(left + 18, 65, 100, 9, view.move_side ? 0xffff785au : AQUA, view.move_side ? "PLAYER 2" : "PLAYER 1", 0);
    for (int i = 0; i < view.team_size; i++) {
        const char *name = training_fighter_name(view.team[i]);
        int x = left + 126 + i * 140, on = i == view.team_pick;
        rect(x, 43, 134, 33, on ? 0xff254784 : 0xff0d1c3d);
        if (on) rect(x, 73, 134, 3, GOLD);
        label(x + 6, 53, 122, 12, on ? GOLD : SUB, name ? name : "", 1);
    }
    label(left + 552, 54, 92, 10, AQUA, page, 1);
    if (!count) label(left + 20, 217, 614, 13, SUB, "NO COMMANDS AVAILABLE", 1);
    for (int i = 0; i < TRAINING_MOVE_ROWS && from + i < count; i++) {
        const TrainingMove *m = &moves[from + i];
        int y = 91 + 31 * i;
        rect(left + 12, y, 630, 29, i & 1 ? 0xff101e3c : 0xff132447);
        rect(left + 12, y, 3, 29, m->hyper ? GOLD : AQUA);
        label(left + 25, y + 9, 262, 11, m->hyper ? GOLD : WHITE, m->name, 0);
        motion(left + 300, y + 14, 334, m->input);
    }
    for (int i = 0; i < (int)(sizeof legend / sizeof *legend); i++) {
        int x = left + 16 + i * 104;
        host_training_input_button(layer, W, H, legend[i].key, x + 9, 388);
        label(x + 22, 384, 78, 8, SUB, legend[i].name, 0);
    }
    rect(left + 15, 402, 624, 1, 0xff325480);
    label(left + 20, 409, 614, 8, SUB, "COMMANDS ARE SHOWN FACING RIGHT    -    HYPER COMBOS IN GOLD", 1);
    label(left + 26, 427, 165, 10, WHITE, "LEFT / RIGHT   FIGHTER", 0);
    label(left + 226, 427, 135, 10, WHITE, "UP / DOWN   PAGE", 0);
    command(left + 395, 426, ACT_B5, "BACK");
    command(left + 513, 426, ACT_START, "RESUME");
}

static void stats(int side)
{
    const TrainingDamage *d = &view.attack[side ^ 1];
    const char *names[] = { "DAMAGE", "TOTAL DAMAGE", "COMBO", "STUN" };
    int counts[] = { d->last_hit, d->damage, d->hits, d->stun };
    int records[] = { d->max_hit, d->max_damage, d->max_hits, d->stun_damage };
    int x = side ? W - 205 : 0;
    rect(x, 106, 205, 77, 0xae06173c);
    rect(x + (side ? 203 : 0), 106, 2, 77, 0xd44e99dc);
    for (int i = 0; i < 4; i++) {
        char value[32];
        int y = 112 + i * 18;
        snprintf(value, sizeof value, "%d / %d", counts[i], records[i]);
        int w = type_ready() ? (int)type_width(10, names[i]) : 96;
        if (w > 101) w = 101;
        label(x + 110 - w, y, w, 10, 0xffff914du, names[i], 0);
        label(x + 115, y, 84, 11, WHITE, value, 1);
    }
}

static void replay(void)
{
    char text[48];
    if (view.mode == TRAINING_REPLAY_RECORD) {
        if (!view.position) strcpy(text, "REC   -   WAITING FOR INPUT");
        else snprintf(text, sizeof text, "REC   %d / %d", view.position, TRAINING_REPLAY_FRAMES);
    } else {
        snprintf(text, sizeof text, "%s   %d / %d", view.mode == TRAINING_REPLAY_PLAY ? "PLAY" : "LOOP",
                 view.position, view.length);
    }
    rect(W / 2 - 98, 77, 196, 22, 0xd5091430);
    label(W / 2 - 92, 83, 184, 10, view.mode == TRAINING_REPLAY_RECORD ? 0xffff785au : AQUA, text, 1);
}

const uint32_t *host_training_layer(void)
{
    if (!published) return NULL;
    published = 0;
    memset(layer, 0, sizeof layer);
    if (view.menu) {
        if (view.move_slot) move_list();
        else tools_menu();
    } else {
        if (view.boxes) host_training_boxes(layer, W, H);
        for (int side = 0; side < 2; side++)
            if (view.damage_sides & (1 << side)) stats(side);
        if (view.inputs) host_training_inputs_draw(layer, W, H, view.inputs, view.damage_sides);
        if (view.mode) replay();
    }
    return layer;
}
