/*
 * menu_sdl.c  What is left of the F1 menu: the question a mvc2://join/CODE link asks over the game (join that game?),
 * and the hand-over of what the options asked for (options_host.c) to the main loop. The pages themselves are in the
 * game's OPTION MODE now.
 */

#include <stdio.h>
#include <string.h>

#include "sdl_front.h"

#include "naomi_host.h"
#include "input_sdl.h"
#include "menu_sdl.h"
#include "menu_font.h"
#include "options_host.h"
#ifdef MVC2_NETPLAY
#include "netmenu_sdl.h"
#endif

static int open_;
static int home_controls;
static char link_code[48];

static void release_controls(void) {
    input_require_release(0);
    input_require_release(1);
}

static int save_choice, save_rows;

void menu_save_begin(int leaving) {
    release_controls();
    save_rows = leaving ? 3 : 2;
    save_choice = 0;
}

int menu_save_event(const SDL_Event* e) {
    int key = e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat ? key_scancode(e) : SDL_SCANCODE_UNKNOWN;
    int result = SAVE_WAIT;
    if (input_event_action(e, ACT_BACK))
        result = SAVE_BACK;
    else if (input_event_action(e, ACT_UP))
        save_choice = (save_choice + save_rows - 1) % save_rows;
    else if (input_event_action(e, ACT_DOWN))
        save_choice = (save_choice + 1) % save_rows;
    else if (input_event_action(e, ACT_CONFIRM) || key == SDL_SCANCODE_RETURN || key == SDL_SCANCODE_KP_ENTER)
        result = save_choice == 0 ? SAVE_RETRY : save_choice == 1 ? SAVE_BACK : SAVE_DISCARD;
    else if (key == SDL_SCANCODE_ESCAPE)
        result = SAVE_BACK;
    if (result != SAVE_WAIT)
        release_controls();
    return result;
}

static void save_line(uint32_t* frame, int w, int h, int y, const char* text, uint32_t color, int scale) {
    int n = (int)strlen(text);
    if (n * 6 * scale > 536)
        scale = 1;
    menu_text(frame, w, h, (w - n * 6 * scale + scale) / 2, y, text, color, scale);
}

void menu_save_draw(uint32_t* frame, int w, int h) {
    static const char* const choice[] = { "RETRY", "BACK", "EXIT WITHOUT SAVING" };
    int pl = input_last_player();
    char help[100], yes[32], no[32];
    for (int i = 0; i < w * h; ++i)
        frame[i] = 0xFF000000u | ((frame[i] >> 3) & 0x1F1F1Fu);
    for (int y = 82; y < 392; ++y) {
        uint32_t color = y < 86 || y >= 388 ? 0xFF52C9EE : 0xFF102341;
        if (y >= 196 + 42 * save_choice && y < 232 + 42 * save_choice)
            color = 0xFF215C85;
        for (int x = w / 2 - 274; x < w / 2 + 274; ++x)
            frame[y * w + x] = color;
    }
    save_line(frame, w, h, 111, "SAVE FAILED", 0xFFFFDA62u, 4);
    save_line(frame, w, h, 157, "UNSAVED CHANGES ARE STILL IN MEMORY.", 0xFFFFFFFFu, 2);
    for (int i = 0; i < save_rows; ++i)
        save_line(frame, w, h, 204 + i * 42, choice[i], save_choice == i ? 0xFFFFDA62u : 0xFFFFFFFFu, 3);
    if (!input_prompt(pl, ACT_CONFIRM, yes, sizeof yes)) strcpy(yes, "ENTER");
    if (!input_prompt(pl, ACT_BACK, no, sizeof no)) strcpy(no, "ESC");
    snprintf(help, sizeof help, "[%s] SELECT    [%s] BACK", yes, no);
    save_line(frame, w, h, 346, help, 0xFF92E3FFu, 2);
}

void host_home_controls(int active, int changed) {
    if (!host_opt_on()) {
        return;
    }
    if (changed || active != home_controls) {
        release_controls();
    }
    home_controls = active;
    input_menu_mode(active);
}

int menu_active(void) {
    return open_;
}

#ifdef MVC2_NETPLAY
void menu_open_join(const char* code) {
    release_controls();
    snprintf(link_code, sizeof link_code, "%s", code);
    open_ = 1;
}
#endif

void menu_draw(uint32_t* frame, int w, int h) {
    char line[80], yes[24], no[24];
    int pl = input_last_player();
    int i;
    for (i = 0; i < w * h; i++) {
        frame[i] = 0xFF000000u | ((frame[i] >> 4) & 0x0F0F0Fu);     /* a sixteenth, so the question reads over anything */
    }
    menu_text(frame, w, h, 32, 64, "JOIN A GAME?", 0xFFFFFFFFu, 3);
    snprintf(line, sizeof line, "%.36s", link_code);
    menu_text(frame, w, h, 32, 128, line, 0xFFFFE040u, 2);
    menu_text(frame, w, h, 32, 200, "THE GAME STARTS AGAIN AS A NETPLAY GUEST", 0xFFA0A0A0u, 2);
    if (!input_prompt(pl, ACT_CONFIRM, yes, sizeof yes)) strcpy(yes, "ENTER");
    if (!input_prompt(pl, ACT_BACK, no, sizeof no)) strcpy(no, "ESC");
    snprintf(line, sizeof line, "%s YES    %s NO", yes, no);
    menu_text(frame, w, h, 32, 300, line, 0xFFFFFFFFu, 2);
}

/* 1 when it took the event */
int menu_event(const SDL_Event* e) {
    if (!open_) {
        if (options_event(e)) {
            return 1;
        }
        /* Escape may be Back or a custom menu binding. Do not also close the game. */
        return home_controls && e->type == SDL_EVENT_KEY_DOWN && key_scancode(e) == SDL_SCANCODE_ESCAPE;
    }
#ifdef MVC2_NETPLAY
    int key = e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat ? key_scancode(e) : SDL_SCANCODE_UNKNOWN;
    int back = input_event_action(e, ACT_BACK), confirm = input_event_action(e, ACT_CONFIRM);
    if (back || (!confirm && key == SDL_SCANCODE_ESCAPE)) {
        open_ = 0;
        release_controls();
    } else if (confirm || key == SDL_SCANCODE_RETURN || key == SDL_SCANCODE_KP_ENTER) {
        open_ = 0;
        release_controls();
        net_relaunch("--join", link_code);
    }
#endif
    return e->type != SDL_EVENT_QUIT;
}

/* each turn of the main loop: what the options queued is done here, and what they asked of the loop */
int menu_take_ask(void) {
    return options_apply();
}
