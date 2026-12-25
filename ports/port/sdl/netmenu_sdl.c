/*
 * netmenu_sdl.c  Netplay's screens: the screen while connecting (this side's code, and the host's way to the other side's),
 * why a session ended, and the code field they and the NETWORK page of the options share. PLAYING.md explains them.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sdl_front.h"

#include "naomi_host.h"
#include "net_play.h"
#include "net_code.h"
#include "menu_font.h"
#include "netmenu_sdl.h"
#include "lobby_kit.h"
#include "rd.h"

enum { SCALE = 2, CW = 6 * SCALE, CH = 16, LEFT = 32, TOP = 16 };     /* the text screens' lines */

#ifdef MVC2_SDL3
#define key_mods(e) ((e)->key.mod)
#else
#define key_mods(e) ((e)->key.keysym.mod)
#define SDL_KMOD_CTRL KMOD_CTRL
#define SDL_KMOD_SHIFT KMOD_SHIFT
#define SDLK_A SDLK_a
#define SDLK_C SDLK_c
#define SDLK_V SDLK_v
#define SDLK_Z SDLK_z
#endif

#define WHITE 0xFFFFFFFFu
#define YELLOW 0xFFFFE040u
#define GREY 0xFFA0A0A0u
#define RED 0xFFFF9080u

static uint32_t* dst;
static int dst_w, dst_h;

static void text_at(int col, int line, const char* s, uint32_t color) {
    char c[2] = { 0, 0 };
    int x = LEFT + col * CW;
    for (; *s != 0 && x + CW <= dst_w - LEFT / 2; s++, x += CW) {
        c[0] = *s;
        menu_text(dst, dst_w, dst_h, x, TOP + line * CH, c, color, SCALE);
    }
}

/* broken at spaces to the screen's width; the line below it */
static int wrapped(int line, const char* s, uint32_t color) {
    int cols = (dst_w - LEFT - LEFT / 2) / CW;
    char buf[160];
    while (*s != 0) {
        int n = (int)strlen(s), cut = n;
        if (n > cols) {
            for (cut = cols; cut > 0 && s[cut] != ' '; cut--) {
            }
            cut = cut > 0 ? cut : cols;
        }
        snprintf(buf, sizeof buf, "%.*s", cut, s);
        text_at(0, line++, buf, color);
        s += cut;
        while (*s == ' ') {
            s++;
        }
    }
    return line;
}

static void begin(uint32_t* frame, int w, int h) {
    int i;
    dst = frame, dst_w = w, dst_h = h;
    for (i = 0; i < w * h; i++) {
        frame[i] = 0xFF101830u;
    }
    text_at(0, 0, "NETPLAY", WHITE);
}

/* ---- a code or an address typed, pasted, or put together a character at a time on a pad ---- */

static const char base32[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";
static const char base36[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";

int field_char(char c) {
    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || c == '-' || c == '.' || c == ':';
}

void field_add(FIELD_TEXT* f, const char* s) {
    size_t n = strlen(f->text);
    for (; *s != 0 && n < FIELD; s++) {
        char c = *s >= 'a' && *s <= 'z' ? (char)(*s - 'a' + 'A') : *s;
        if (field_char(c)) {
            f->text[n++] = c;
        }
    }
    f->text[n] = 0;
}

void field_paste(FIELD_TEXT* f) {
    char* clip = SDL_HasClipboardText() ? SDL_GetClipboardText() : NULL;
    if (clip != NULL) {
        f->text[0] = 0;
        field_add(f, clip);
        SDL_free(clip);
    }
}

/* the place on the line of the cursor's character: the dashes are places of their own */
int field_at(const FIELD_TEXT* f) {
    return f->cursor + f->cursor / 6;
}

void field_edit(FIELD_TEXT* f) {
    if (strlen(f->text) != 20 || f->text[6] != '-' || f->text[13] != '-') {
        strcpy(f->text, "000000-000000-000000");
    }
    f->editing = 1, f->cursor = 0;
}

/* a pad's up or down on the cursor's character; the last is the check character, any of 0-9A-Z */
void field_turn(FIELD_TEXT* f, int way) {
    const char* set = f->cursor == 17 ? base36 : base32;
    int n = (int)strlen(set);
    const char* now = strchr(set, f->text[field_at(f)]);
    int k = now != NULL ? (int)(now - set) : 0;
    f->text[field_at(f)] = set[(k + way + n) % n];
}

/* a key on the field's line: 1 when it took it */
int field_key(FIELD_TEXT* f, const SDL_Event* e) {
    SDL_Keycode k = key_sym(e);
    size_t n = strlen(f->text);
    if ((key_mods(e) & SDL_KMOD_CTRL) != 0) {
        if (k == SDLK_V) {
            field_paste(f);
            f->editing = 0;
            return 1;
        }
        return 0;
    }
    if (k == SDLK_BACKSPACE) {
        if (n > 0) {
            f->text[n - 1] = 0;
        }
        f->editing = 0;
        return 1;
    }
    if (k == SDLK_DELETE) {
        f->text[0] = 0;
        f->editing = 0;
        return 1;
    }
    if ((k >= SDLK_A && k <= SDLK_Z) || (k >= SDLK_0 && k <= SDLK_9) || k == SDLK_MINUS || k == SDLK_PERIOD ||
        k == SDLK_SEMICOLON || (k >= SDLK_KP_1 && k <= SDLK_KP_0) || k == SDLK_KP_PERIOD || k == SDLK_KP_MINUS) {
        char c[2] = { 0, 0 };
        c[0] = k >= SDLK_KP_1 && k <= SDLK_KP_9 ? (char)('1' + (k - SDLK_KP_1))
               : k == SDLK_KP_0                ? '0'
               : k == SDLK_KP_PERIOD           ? '.'
               : k == SDLK_KP_MINUS            ? '-'
               : k == SDLK_SEMICOLON           ? ((key_mods(e) & SDL_KMOD_SHIFT) != 0 ? ':' : 0)
                                               : (char)k;
        if (c[0] != 0) {
            field_add(f, c);
        }
        f->editing = 0;
        return 1;
    }
    return 0;
}

static void field_draw(const FIELD_TEXT* f, int line, uint32_t color, int cursor) {
    char shown[FIELD + 4];
    snprintf(shown, sizeof shown, "%s%s", f->text, f->editing || !cursor ? "" : "_");
    text_at(2, line, shown, color);
    if (f->editing) {
        char c[2] = { f->text[field_at(f)], 0 };
        int x = LEFT + (2 + field_at(f)) * CW, y = TOP + line * CH, i, j;
        for (j = -1; j < 7 * SCALE + 1; j++) {
            for (i = -1; i < 5 * SCALE + 1; i++) {
                if (x + i >= 0 && x + i < dst_w && y + j >= 0 && y + j < dst_h) {
                    dst[(y + j) * dst_w + x + i] = YELLOW;
                }
            }
        }
        menu_text(dst, dst_w, dst_h, x, y, c, 0xFF101830u, SCALE);
    }
}

/* ---- while connecting ---- */

static FIELD_TEXT theirs;      /* the host's: the other side's code, when its router keeps their hello out */
static char lobby_note[40];

void netmenu_lobby_draw(uint32_t* frame, int w, int h) {
    int y = 4;
    begin(frame, w, h);
    text_at(0, 2, net_doing(), WHITE);
    if (net_hosting()) {
        text_at(0, y, "YOUR CODE", WHITE);
        y += 2;
        if (net_code()[0] != 0) {
            text_at(2, y, net_code(), YELLOW);
            y += 2;
        } else {
            int off = !net_relayed() && config_get("net_stun") != NULL && strcmp(config_get("net_stun"), "off") == 0;
            text_at(2, y, off ? "NONE (NET_STUN IS OFF)" : "GETTING IT...", GREY);
            y += 2;
        }
        if (!net_relayed()) {
            text_at(0, y, "THEIR CODE, IF THEY CAN'T JOIN", WHITE);
            y += 2;
            field_draw(&theirs, y, theirs.editing ? YELLOW : WHITE, 1);
            y += 2;
        }
    } else if (net_code()[0] != 0) {
        text_at(0, y, "YOUR CODE, IF THE HOST ASKS", WHITE);
        text_at(2, y + 2, net_code(), YELLOW);
        y += 4;
    }
    if (lobby_note[0] != 0) {
        text_at(0, y + 1, lobby_note, YELLOW);
    }
    if (net_other_version()) {
        text_at(0, y + 3, net_hosting() ? "A PLAYER HERE HAS ANOTHER VERSION." : "A GAME HERE RUNS ANOTHER VERSION.",
                YELLOW);
        text_at(0, y + 4, "BOTH NEED THE SAME RELEASE.", YELLOW);
    }
    if (theirs.editing) {
        text_at(0, 24, "UP/DOWN LETTER   LEFT/RIGHT MOVE", GREY);
        text_at(0, 25, "A ENTER   B DONE", GREY);
    } else if (net_hosting() && !net_relayed()) {
        text_at(0, 23, net_code()[0] != 0 ? "CTRL+C/Y COPY   CTRL+V PASTE" : "CTRL+V PASTE", GREY);
        text_at(0, 25, "ESC/B CANCEL", GREY);
    } else {
        text_at(0, 25, net_code()[0] != 0 ? "CTRL+C/Y COPY   ESC/B CANCEL" : "ESC/B CANCEL", GREY);
    }
}

/* ---- the same pages in the menu's own look (lobby_kit.c), when the run before kept its frames ---- */

/* the two lines of help under the window, as the menu's pages have them */
static void help_lines(uint32_t* cv, const char* line, const char* keys) {
    if (line[0] != 0) {
        kit_text(cv, KIT_WHITE, KIT_MID, 307.0f, 419.0f, 12.0f, 372.0f, line);
    }
    if (keys[0] != 0) {
        kit_text(cv, KIT_TITLE, KIT_MID, 307.0f, 438.0f, 11.0f, 372.0f, keys);
    }
}

/* the other side's code in its field: typed, or one character at a time on a pad */
static void theirs_draw(uint32_t* cv) {
    const float x0 = 259.5f, pitch = 17.0f, y = 297.0f;
    if (theirs.editing) {
        int i, at = field_at(&theirs);
        for (i = 0; theirs.text[i] != 0; i++) {
            char c[2] = { theirs.text[i], 0 };
            float x = x0 + pitch * (float)i;
            kit_text(cv, i == at ? KIT_YELLOW : KIT_CODE, KIT_MID, x, y, 14.0f, 16.0f, c);
            if (i == at) {
                kit_fill(cv, (int)(x - 7.5f), 308, (int)(x + 8.5f), 310, 0xFFFFE800u);
            }
        }
    } else {
        char shown[FIELD + 4];
        snprintf(shown, sizeof shown, "%s_", theirs.text);
        kit_text(cv, KIT_CODE, KIT_LEFT, 252.0f, y, 14.0f, 340.0f, shown);
    }
}

void netmenu_lobby_draw_kit(uint32_t* cv) {
    int hosting = net_hosting(), theirs_too = hosting && !net_relayed();
    int has = net_code()[0] != 0;
    kit_window(cv, hosting ? (theirs_too ? KIT_FIELD_1 | KIT_FIELD_2 : KIT_FIELD_1) : has ? KIT_FIELD_2 : 0);
    kit_text(cv, KIT_TITLE, KIT_MID, 349.0f, 186.0f, 12.0f, 150.0f, hosting ? "YOUR CODE" : "JOINING");
    if (hosting) {
        if (has) {
            kit_text(cv, KIT_CODE, KIT_MID, 421.0f, 217.0f, 17.0f, 340.0f, net_code());
        } else {
            int off = !net_relayed() && config_get("net_stun") != NULL && strcmp(config_get("net_stun"), "off") == 0;
            kit_text(cv, KIT_GREY, KIT_MID, 421.0f, 217.0f, 14.0f, 340.0f, off ? "NONE (NET_STUN IS OFF)" : "GETTING IT...");
        }
        kit_text(cv, KIT_YELLOW, KIT_MID, 421.0f, 251.0f, 13.0f, 360.0f, net_doing());
        if (theirs_too) {
            kit_text(cv, KIT_TITLE, KIT_MID, 421.0f, 273.0f, 11.0f, 400.0f, "THEIR CODE, IF THEY CAN'T JOIN");
            theirs_draw(cv);
        }
    } else {
        const char* doing = net_doing();
        kit_text(cv, KIT_YELLOW, KIT_MID, 421.0f, has ? 236.0f : 267.0f, 15.0f, 360.0f,
                 strcmp(doing, "Joining") == 0 ? "CONNECTING..." : doing);
        if (has) {
            kit_text(cv, KIT_TITLE, KIT_MID, 421.0f, 273.0f, 11.0f, 400.0f, "YOUR CODE, IF THE HOST ASKS");
            kit_text(cv, KIT_CODE, KIT_MID, 421.0f, 297.0f, 15.0f, 340.0f, net_code());
        }
    }
    if (lobby_note[0] != 0) {
        kit_text(cv, KIT_YELLOW, KIT_MID, 421.0f, 331.0f, 11.0f, 400.0f, lobby_note);
    }
    if (net_other_version()) {
        kit_text(cv, KIT_RED, KIT_MID, 307.0f, 380.0f, 11.0f, 372.0f,
                 net_hosting() ? "A PLAYER HERE HAS ANOTHER VERSION." : "A GAME HERE RUNS ANOTHER VERSION.");
        kit_text(cv, KIT_RED, KIT_MID, 307.0f, 396.0f, 11.0f, 372.0f, "BOTH NEED THE SAME RELEASE.");
    }
    if (theirs.editing) {
        help_lines(cv, "UP / DOWN  LETTER     LEFT / RIGHT  MOVE", "A  ENTER     B  DONE");
    } else if (theirs_too) {
        help_lines(cv, "GIVE YOUR CODE TO A FRIEND, OR ENTER THEIRS.",
                   has ? "ENTER  OK     CTRL+C  COPY     CTRL+V  PASTE     ESC  CANCEL" : "ENTER  OK     CTRL+V  PASTE     ESC  CANCEL");
    } else {
        help_lines(cv, "", has ? "CTRL+C  COPY     ESC  CANCEL" : "ESC  CANCEL");
    }
}

static void copy_code(void) {
    if (net_code()[0] != 0) {
        SDL_SetClipboardText(net_code());
        snprintf(lobby_note, sizeof lobby_note, "COPIED");
    }
}

static void open_way(void) {
    theirs.editing = 0;
    snprintf(lobby_note, sizeof lobby_note, "%s", net_open_way(theirs.text) ? "LETTING THEM IN" : "NOT A CODE");
}

int netmenu_lobby_event(const SDL_Event* e) {
    int theirs_too = net_hosting() && !net_relayed();
    if (e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat) {
        SDL_Keycode k = key_sym(e);
        if (k == SDLK_ESCAPE) {
            return 0;
        }
        if (k == SDLK_C && (key_mods(e) & SDL_KMOD_CTRL) != 0) {
            copy_code();
        } else if (theirs_too && (k == SDLK_RETURN || k == SDLK_KP_ENTER)) {
            open_way();
        } else if (theirs_too && theirs.editing &&
                   (k == SDLK_LEFT || k == SDLK_RIGHT || k == SDLK_UP || k == SDLK_DOWN)) {
            if (k == SDLK_UP || k == SDLK_DOWN) {
                field_turn(&theirs, k == SDLK_UP ? 1 : -1);
            } else {
                theirs.cursor = (theirs.cursor + (k == SDLK_LEFT ? 17 : 1)) % 18;
            }
        } else if (theirs_too && field_key(&theirs, e)) {
            lobby_note[0] = 0;
            if (k == SDLK_V && (key_mods(e) & SDL_KMOD_CTRL) != 0 && theirs.text[0] != 0) {
                open_way();     /* pasted: let them in at once */
            }
        }
    } else if (e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        int b = e->gbutton.button;
        if (b == SDL_GAMEPAD_BUTTON_EAST) {
            if (!theirs.editing) {
                return 0;
            }
            theirs.editing = 0;
        } else if (b == SDL_GAMEPAD_BUTTON_NORTH) {
            copy_code();
        } else if (theirs_too && b == SDL_GAMEPAD_BUTTON_SOUTH) {
            if (theirs.editing) {
                open_way();
            } else {
                field_edit(&theirs);
            }
        } else if (theirs.editing && (b == SDL_GAMEPAD_BUTTON_DPAD_UP || b == SDL_GAMEPAD_BUTTON_DPAD_DOWN)) {
            field_turn(&theirs, b == SDL_GAMEPAD_BUTTON_DPAD_UP ? 1 : -1);
        } else if (theirs.editing && (b == SDL_GAMEPAD_BUTTON_DPAD_LEFT || b == SDL_GAMEPAD_BUTTON_DPAD_RIGHT)) {
            theirs.cursor = (theirs.cursor + (b == SDL_GAMEPAD_BUTTON_DPAD_LEFT ? 17 : 1)) % 18;
        }
    }
    return 1;
}

/* ---- why it ended, or couldn't start ---- */

void netmenu_said_draw(uint32_t* frame, int w, int h, const char* text, int back) {
    begin(frame, w, h);
    wrapped(2, text, WHITE);
    text_at(0, 25, back ? "ENTER/A BACK TO THE GAME" : "ENTER/A OK", GREY);
}

/* the text broken at spaces to lines no wider than maxw at cap; the lines made, in text_lines (cut off at the last) */
enum { SAID_LINES = 10, SAID_LINE = 120 };
static char said_lines[SAID_LINES][SAID_LINE];

static int said_wrap(const char* s, float cap, float maxw) {
    int n = 0;
    while (*s != 0 && n < SAID_LINES) {
        int len = 0, cut = 0;
        char* line = said_lines[n];
        line[0] = 0;
        for (;;) {
            /* the next word on, as far as it fits */
            int w = 0;
            char probe[SAID_LINE];
            while (s[len + w] != 0 && s[len + w] != ' ') {
                w++;
            }
            if (len + w >= SAID_LINE - 1) {
                break;
            }
            snprintf(probe, sizeof probe, "%.*s", len + w, s);
            if (kit_text_w(cap, probe) > maxw && cut > 0) {
                break;
            }
            cut = len + w;
            len = cut;
            if (s[len] == 0) {
                break;
            }
            len++;      /* its space */
        }
        if (cut == 0) {
            cut = 1;
        }
        snprintf(line, SAID_LINE, "%.*s", cut, s);
        s += cut;
        while (*s == ' ') {
            s++;
        }
        n++;
    }
    return n;
}

void netmenu_said_draw_kit(uint32_t* cv, const char* text, int back) {
    float cap = 13.0f, step;
    int n, i;
    kit_window(cv, 0);
    kit_text(cv, KIT_TITLE, KIT_MID, 349.0f, 186.0f, 12.0f, 150.0f, "NETWORK ERROR");
    for (;;) {
        n = said_wrap(text, cap, 395.0f);
        step = cap * 1.65f;
        if ((float)n * step <= 135.0f || cap <= 9.0f) {
            break;
        }
        cap -= 1.0f;
    }
    for (i = 0; i < n; i++) {
        kit_text(cv, KIT_YELLOW, KIT_MID, 421.0f, 272.0f + ((float)i - (float)(n - 1) * 0.5f) * step, cap, 400.0f, said_lines[i]);
    }
    help_lines(cv, "", back ? "ENTER  BACK TO THE GAME" : "ENTER  OK");
}

int netmenu_said_event(const SDL_Event* e) {
    if (e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat) {
        SDL_Keycode k = key_sym(e);
        return k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_ESCAPE || k == SDLK_SPACE;
    }
    return e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN &&
           (e->gbutton.button == SDL_GAMEPAD_BUTTON_SOUTH || e->gbutton.button == SDL_GAMEPAD_BUTTON_EAST);
}
