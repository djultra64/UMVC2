/*
 * main_sdl.c  The PC front end on SDL3 (with the GPU renderer) or SDL2: the window, the frame loop, input
 */

#include <math.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(MVC2_STAGE_DEBUG) && !defined(_WIN32)
#include <unistd.h>
#endif

#include "frame_log.h"
#include "sdl_front.h"
#ifdef MVC2_SDL3
#include <SDL3/SDL_main.h>
#endif

#include "naomi_host.h"
#include "diag.h"
#include "../nl/nl_port.h"
#include "snd.h"
#include "naomi_input.h"
#include "naomi_state.h"
#include "rd.h"
#ifdef MVC2_SDL3
#include "rd_gpu.h"
#include "gl_sdl.h"
#include "rd_gl1.h"
#endif
#include "input_sdl.h"
#ifdef MVC2_DC
#include "team_hud.h"
#include "training_tools.h"
#include "stage_mods.h"
#include "stage_music.h"
#include "fighter_mods.h"
#include "fighter_audio.h"
#include "color_store.h"
#include "color_ui.h"
#include "color_pick.h"
#endif
#include "menu_sdl.h"
#include "setup_screen.h"
#include "setup_discs.h"
#include "setup_view.h"
#include "port_profile.h"
#include "options_host.h"
#include "lobby_kit.h"
#include "hunt.h"
#include "update_check.h"
#include "update_scene.h"
#ifdef MVC2_NETPLAY
#include "netplay.h"
#include "netmenu_sdl.h"
#endif
#ifdef MVC2_OSC
#include "osc.h"
#endif
#ifdef _WIN32
#include "console_win32.h"
#include "display_win32.h"
#endif

void sdl_audio_open(void);         /* sdl_audio.c */
void sdl_audio_frame(void);
void sdl_audio_close(void);
void sdl_audio_event(const SDL_Event* e);   /* an output unplugged */
void snd_close(void);

static SDL_Window* window;
static SDL_Renderer* renderer;
static SDL_Texture* screen;

#ifdef MVC2_SDL3
static SDL_GPUDevice* gpu;
static SDL_Texture* gpu_screen;
static SDL_Texture* color_texture;  /* 2x Color Edit and selection notices */
static SDL_Texture* layer;          /* the join question's and the pause's, over the GPU's own frame: 640 by 480, see-through */
static int glr;             /* the OpenGL renderer (gl_sdl.c), where SDL_GPU has neither Vulkan nor Direct3D 12 */
#define gl_uploads() (glr ? rd_gl1_stats.uploads : 0)
#define gl_upload_kb() (glr ? rd_gl1_stats.upload_bytes >> 10 : 0)
#else
#define gpu 0
#define glr 0
#define gl_uploads() 0
#define gl_upload_kb() 0u
#endif
static HOST_INPUT input;

const HOST_INPUT* host_input(void) {
    return &input;
}

static unsigned presented;
static int restart_req;     /* RESTART, from the menu, MVC2_PRESS's restart */
static int coin_req;
static int pause_req;       /* MVC2_PRESS's pause: a test's own, the pause kept MVC2_PAUSE_TURNS (60) turns */
static int test_run;        /* MVC2_FRAMES: the press list is the only input */
#ifdef MVC2_STAGE_DEBUG
static unsigned skip_to;    /* MVC2_SKIPTO=n: the press list plays up to frame n, flat out and unheard, then the player does */
#define skipping() (presented < skip_to)
#else
#define skip_to 0u
#define skipping() 0
#endif
static unsigned team_buttons[2];

#ifdef MVC2_STAGE_DEBUG
/* The stage review (MVC2_REVIEW=1: the test AppImage prueba-escenarios): in a fight, Tab (Shift+Tab: back) or a gamepad's
   R3 (L3: back) goes to the next of the 17 stages (then those of a Capcom vs. SNK 2 disc): the game is left as usual (settings and saves kept) and started again
   on it, flat out to the fight (MVC2_SKIPTO), so that a stage is always what the game itself makes. F1 shows or hides the
   label. MVC2_STAGE=n starts on stage n, else on the one last viewed (umvc2-escenarios.last). */
#define REVIEW_STOCK 17         /* the stages of the disc; the disc stages of mods/stages follow them, in their kinds' order */
/* MVC2_REVIEW=cvs2 cycles only the installed CvS2 stages. Separate looks
   are selectable because changing stages restarts the executable. */
static struct {
    int id, kind, alternate;
} review_cvs[STAGE_KIND_CVS2_TRAINING + 2];
static int review_count, review_follow;
#define REVIEW_STAGES (review_count ? review_count : REVIEW_STOCK + review_disc(-1))
static const char* const review_names[REVIEW_STOCK][2] = {
    { "AIRSHIP", "DAY" }, { "DESERT", "SUNSET" }, { "FACTORY", "SUBMARINE" }, { "CARNIVAL", "DAY" },
    { "SWAMP", "BROKEN BRIDGE" }, { "CAVE", "WATER" }, { "CLOCK TOWER", "CLEAR SKY" }, { "RIVER", "ICE" },
    { "ABYSS TEMPLE", "PHASE 1" }, { "AIRSHIP", "FULL MOON" }, { "DESERT", "DAY" }, { "TRAINING", "" },
    { "CARNIVAL", "NIGHT" }, { "GARDEN", "PINK BRIDGE" }, { "CAVE", "LAVA" }, { "CLOCK TOWER", "SNOW" },
    { "RIVER", "WOODEN RAFT" },
};
/* the id of the n-th disc stage there is (from 0); with n below 0, how many there are */
static int review_disc(int n) {
    int kind, found = 0;
    for (kind = 1; kind <= 11; kind++) {
        int id = host_stage_find(kind);
        if (id > 0 && found++ == n) {
            return id;
        }
    }
    return n < 0 ? found : 0;
}

static const char* review_name(int stage, int line) {
    if (review_count) {
        if (!line) return host_stage_mod_name(review_cvs[stage].id);
        switch (review_cvs[stage].kind) {
        case STAGE_KIND_LONDON: return review_cvs[stage].alternate ? "NIGHT" : "DUSK";
        case STAGE_KIND_OSAKA: return review_cvs[stage].alternate ? "ARENA 2" : "ARENA 1";
        default: return "";
        }
    }
    if (stage < REVIEW_STOCK) {
        return review_names[stage][line];
    }
    return line ? "" : host_stage_mod_name(review_disc(stage - REVIEW_STOCK));
}

static int review;              /* MVC2_REVIEW */
static int review_stage;        /* the stage this run fights on */
static int review_next = -1;    /* the stage to start again on, once this run has left */
static int review_label;        /* 0: shown for 4 seconds, 1: kept shown, 2: kept hidden (F1) */
static uint32_t review_pixels[RD_WIDTH * RD_HEIGHT];
void page_show_wide(const uint32_t* canvas);

static void review_last(int write) {
    FILE* f = fopen(host_save_path(review_count ? "umvc2-cvs2.last" : "umvc2-escenarios.last"), write ? "w" : "r");
    if (f == NULL) {
        return;
    }
    if (write) {
        fprintf(f, "%d\n", review_stage);
    } else if (fscanf(f, "%d", &review_stage) != 1) {
        review_stage = 0;
    }
    fclose(f);
}

static void review_init(void) {
    const char* e = getenv("MVC2_STAGE");
    const char* mode = getenv("MVC2_REVIEW");
    review = mode != NULL && !test_run;
    if (!review) {
        return;
    }
    if (strcmp(mode, "cvs2") == 0) {
        for (int kind = 1; kind <= STAGE_KIND_CVS2_TRAINING; kind++) {
            int id = host_stage_find(kind);
            int looks = kind == STAGE_KIND_LONDON || kind == STAGE_KIND_OSAKA ? 2 : 1;
            if (id <= 0) continue;
            for (int j = 0; j < looks; j++) {
                review_cvs[review_count].id = id;
                review_cvs[review_count].kind = kind;
                review_cvs[review_count++].alternate = j;
            }
        }
        review_follow = review_count && !getenv("MVC2_REVIEW_SOLO");
    }
    if (e != NULL) {
        review_stage = atoi(e);
    } else {
        review_last(0);
    }
    review_stage = (review_stage % REVIEW_STAGES + REVIEW_STAGES) % REVIEW_STAGES;
    if (review_count) {
        int alt = review_cvs[review_stage].alternate;
        setenv("MVC2_LONDON_LOOK", alt ? "1" : "0", 1);
        setenv("MVC2_OSA_LOOK", alt ? "2" : "1", 1);
    }
    review_last(1);
    host_log("review: stage %d, %s %s", review_stage + 1, review_name(review_stage, 0), review_name(review_stage, 1));
}

int host_review_on(void) {
    return review;
}

static void review_text(int y, int scale, const char* s, uint32_t color) {
    menu_text(review_pixels, RD_WIDTH, RD_HEIGHT, (RD_WIDTH - (int)strlen(s) * 6 * scale) / 2, y, s, color, scale);
}

/* a plain dark screen with the name of the stage that is being started: while the run skips to the fight and as it leaves */
static void review_loading(int stage) {
    char line[48];
    int i;
    for (i = 0; i < RD_WIDTH * RD_HEIGHT; i++) {
        review_pixels[i] = 0xFF000000u;
    }
    snprintf(line, sizeof line, "%d/%d", stage + 1, REVIEW_STAGES);
    review_text(170, 4, line, 0xFFFFFFFFu);
    review_text(220, 4, review_name(stage, 0), 0xFFFFFFFFu);
    review_text(270, 3, review_name(stage, 1), 0xFFC0C0C0u);
    if (review_count) {
        review_text(350, 2, "SHIFT+TAB  <    >  TAB", 0xFFFFE060u);
        review_text(382, 2, review_follow ? "F6   P1 + P2" : "F6   P1", 0xFFFFFFFFu);
    }
    page_show_wide(review_pixels);
}

/* the small label at the bottom's middle, between the gauges: 4 seconds after the fight begins, and when F1 asks */
static const uint32_t* review_label_layer(void) {
    char line[48];
    int i, y = RD_HEIGHT - 31, shown = review_label == 1 || (review_label == 0 && presented < skip_to + 240);
    if (!review || skipping() || !shown) {
        return NULL;
    }
    for (i = 0; i < RD_WIDTH * RD_HEIGHT; i++) {
        review_pixels[i] = 0;
    }
    for (i = y - 3; i < RD_HEIGHT; i++) {
        int x;
        for (x = RD_WIDTH / 2 - 62; x < RD_WIDTH / 2 + 62; x++) {
            review_pixels[i * RD_WIDTH + x] = 0xB0000000u;
        }
    }
    snprintf(line, sizeof line, "%d/%d %s", review_stage + 1, REVIEW_STAGES, review_name(review_stage, 0));
    review_text(y, 1, line, 0xFFFFFFFFu);
    if (review_count)
        snprintf(line, sizeof line, "%s  F6 %s", review_name(review_stage, 1), review_follow ? "P1+P2" : "P1");
    else
        snprintf(line, sizeof line, "%s", review_name(review_stage, 1));
    review_text(y + 10, 1, line, 0xFFC0C0C0u);
    const char* change = "SHIFT+TAB / TAB";
#ifdef MVC2_SDL3
    if (review_count && input_pad(0) && !input_prompt_keyboard(0, ACT_CONFIRM))
        change = input_family(0) == FAMILY_PS ? "L3 / R3" : "L STICK / R STICK";
#endif
    review_text(y + 20, 1, change, 0xFFFFE060u);
    return review_pixels;
}

/* 1 when the review took the event: Tab and F1 are the review's, whatever the game binds them to */
static int review_event(const SDL_Event* e) {
    int way = 0;
    if (!review) {
        return 0;
    }
    if (e->type == SDL_EVENT_KEY_DOWN || e->type == SDL_EVENT_KEY_UP) {
        if (key_scancode(e) == SDL_SCANCODE_TAB && !(e->key.mod & (SDL_KMOD_ALT | SDL_KMOD_CTRL | SDL_KMOD_GUI))) {
            if (e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat) {
                way = key_shift(e) ? -1 : 1;
            } else {
                return 1;       /* its release and its repeats: nothing */
            }
        } else if (review_count && key_scancode(e) == SDL_SCANCODE_F6) {
            if (e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat) {
                review_follow = !review_follow;
                review_label = 1;
                if (review_follow) unsetenv("MVC2_REVIEW_SOLO");
                else setenv("MVC2_REVIEW_SOLO", "1", 1);
            }
            return 1;
        } else if (key_scancode(e) == SDL_SCANCODE_F1) {
            if (e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat) {
                review_label = review_label_layer() != NULL || (review_label == 1) ? 2 : 1;
            }
            return 1;
        }
#ifdef MVC2_SDL3
    } else if (e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        way = e->gbutton.button == SDL_GAMEPAD_BUTTON_RIGHT_STICK ? 1 : e->gbutton.button == SDL_GAMEPAD_BUTTON_LEFT_STICK ? -1 : 0;
#endif
    }
    if (!way) {
        return 0;
    }
    if (skipping() || review_next >= 0) {
        return 1;               /* a press while the stage starts is dropped, never queued */
    }
    review_next = (review_stage + way + REVIEW_STAGES) % REVIEW_STAGES;
    review_stage = review_next;
    review_last(1);
    review_loading(review_stage);
    return 1;
}

/* the game is left: this process becomes a new one on review_next (the AppImage's mount stays: same process, same APPDIR) */
static void review_exec(char** argv) {
    char stage[16];
    snprintf(stage, sizeof stage, "%d", review_next);
    setenv("MVC2_STAGE", stage, 1);
    execv("/proc/self/exe", argv);
    host_log("review: the new run did not start");
}

#ifdef MVC2_SDL3
/* MVC2_SYNTH=frame:r3|l3,...: a virtual gamepad presses R3 or L3 at those frames, for a test of the real input path */
static void review_synth(void) {
    static SDL_Joystick* pad;
    static const char* list;
    static int ready;
    const char* p;
    if (!ready) {
        SDL_VirtualJoystickDesc d;
        SDL_JoystickID id;
        ready = 1;
        list = getenv("MVC2_SYNTH");
        if (list == NULL) {
            return;
        }
        SDL_INIT_INTERFACE(&d);
        d.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        d.name = "MVC2 review pad";
        d.nbuttons = SDL_GAMEPAD_BUTTON_DPAD_RIGHT + 1;
        d.button_mask = (1u << d.nbuttons) - 1u;
        if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD) || (id = SDL_AttachVirtualJoystick(&d)) == 0 || (pad = SDL_OpenJoystick(id)) == NULL) {
            host_log("synth pad: %s", SDL_GetError());
            list = NULL;
        }
        return;
    }
    for (p = list; p != NULL && *p != 0; p += strcspn(p, ",") + (p[strcspn(p, ",")] == ',')) {
        unsigned at;
        char name[8];
        if (sscanf(p, "%u:%7[a-z0-9]", &at, name) == 2) {
            int button = strncmp(name, "r3", 2) == 0 ? SDL_GAMEPAD_BUTTON_RIGHT_STICK : SDL_GAMEPAD_BUTTON_LEFT_STICK;
            if (presented == at) {
                SDL_SetJoystickVirtualButton(pad, button, true);
            } else if (presented == at + 4) {
                SDL_SetJoystickVirtualButton(pad, button, false);
            }
        }
    }
}
#endif
#endif

unsigned host_team_buttons(int side) {
    return team_buttons[side];
}

static int console_read = 1;    /* stderr outlives the game: a file, a pipe or the terminal it was started from */

/* MVC2_PRESS=n:key,...: player 1 holds the key for 5 frames from frame n (p2key: player 2); coin, switch, restart and
   pause happen at n */
static uint32_t pressed(int side) {
    static const struct {
        const char* name;
        uint32_t bit;
    } keys[] = {
        { "start", JVS_START }, { "up", JVS_UP }, { "down", JVS_DOWN }, { "left", JVS_LEFT }, { "right", JVS_RIGHT },
        { "b1", JVS_B1 }, { "b2", JVS_B2 }, { "b3", JVS_B3 }, { "b4", JVS_B4 }, { "b5", JVS_B5 }, { "b6", JVS_B6 },
        { "taunt", JVS_SERVICE },
    };
    static unsigned coin_at = ~0u;      /* a coin is one turn's: netplay's turns waiting for the other side read again */
    static unsigned pause_at = ~0u;
    const char* p = getenv("MVC2_PRESS");
    uint32_t bits = 0;
    while (p != NULL && *p != 0) {
        char entry[32], name[16];
        unsigned at;
        size_t i, n = strcspn(p, ",");
        /* an entry at a time: glibc's sscanf measures the whole string it's given, each call */
        snprintf(entry, sizeof entry, "%.*s", (int)(n < sizeof entry ? n : sizeof entry - 1), p);
        if (sscanf(entry, "%u:%15[a-z0-9]", &at, name) == 2) {
            if (presented == at && strcmp(name, "restart") == 0) {
                restart_req = 1;
            }
            if (presented == at && strcmp(name, "coin") == 0 && coin_at != at) {
                coin_req = 1;
                coin_at = at;
            }
            if (side == 0 && presented == at && strcmp(name, "pause") == 0 && pause_at != at) {
                pause_req = 1;
                pause_at = at;
            }
            if (presented >= at && presented < at + 5) {
                const char* key = side == 0 ? name : name[0] == 'p' && name[1] == '2' ? name + 2 : "";
                for (i = 0; i < ACTIONS; i++) {
                    const char* action = i == ACT_CHANGE_COLOR ? "change" :
                                         i == ACT_EDITOR_BACK ? "editorback" : input_actions[i].name;
                    if (strcmp(key, action) == 0)
                        team_buttons[side] |= 1u << i;
                }
                for (i = 0; i < sizeof keys / sizeof keys[0]; i++) {
                    if (strcmp(key, keys[i].name) == 0) {
                        bits |= keys[i].bit;
                    }
                }
            }
        }
        p = p[n] == ',' ? p + n + 1 : NULL;
    }
    return bits;
}

static int hunting, hunt_done;

/* P (when no control has it) or Pause: the game stops on its frame, PAUSED on it, its sound held. No game frame runs
   until it ends. Not in netplay, or while a replay plays */
static int paused, pause_turns;

static void pause_ask(void) {
#ifdef MVC2_NETPLAY
    if (net_on()) {
        host_log("pause: not now: netplay");
        return;
    }
#endif
    if (hunting) {
        host_log("pause: not now: a replay plays");
        return;
    }
    paused = !paused;
    pause_turns = 0;
    host_log(paused ? "pause: at frame %u" : "pause: on again at frame %u", presented);
}

/* A player binding takes precedence over the optional window shortcuts. */
static int key_bound(SDL_Scancode code) {
    int pl, a, k;
    for (pl = 0; pl < 2; pl++) {
        for (a = 0; a < ACTIONS; a++) {
            for (k = 0; k < MAX_BINDINGS && bindings[pl][a][k].type != BIND_NONE; k++) {
                if (bindings[pl][a][k].type == BIND_KEY && bindings[pl][a][k].code == code) {
                    return 1;
                }
            }
        }
    }
    return 0;
}

static int pause_key(const SDL_Event* e) {
    if (e->type != SDL_EVENT_KEY_DOWN || e->key.repeat) {
        return 0;
    }
    return (key_scancode(e) == SDL_SCANCODE_PAUSE || key_scancode(e) == SDL_SCANCODE_P) &&
           !key_bound(key_scancode(e));
}

/* MVC2_KEEP=addr:size:value@from,...: a test run writes game memory (as the game's address, 0x0C...) each frame from a
   frame on (value: a number, or a float as f1.5); for putting a fighter in a corner or choosing the stage */
static void keep_pokes_of(const char* name, int once) {
    const char* p = getenv(name);
    while (p != NULL && *p != 0) {
        unsigned long addr, size, from = 0;
        char val[32] = "0";
        if (sscanf(p, "%lx:%lu:%31[^@,]@%lu", &addr, &size, val, &from) >= 3 && (once ? presented == from : presented >= from)) {
            HUNT_POKE k;
            float f;
            k.addr = (uint32_t)addr, k.size = (int)size;
            if (val[0] == 'f') {
                f = (float)atof(val + 1);
                memcpy(&k.val, &f, 4);
            } else {
                k.val = (uint32_t)strtoul(val, NULL, 0);
            }
            hunt_poke(&k);
        }
        p = strchr(p, ',');
        p = p != NULL ? p + 1 : NULL;
    }
}

/* MVC2_POKE is the same, written once, at that frame only: for jumping the game's scene (Sys->r_no_2 and the steps) */
static void keep_pokes(void) {
    keep_pokes_of("MVC2_KEEP", 0);
    keep_pokes_of("MVC2_POKE", 1);
}

/* the fight's HUD is about to be drawn (1) or has been (0), or the frame's drawing is over (-1): the wide HUD shifts
   it (rd.c), in a 16:9 picture only. The queued text (the score, PRESS START) is drawn after, one string at a time:
   host_hud_text gives each one's extent, and a string wholly on one side moves with it. hud_fight is that move in
   pixels, 0 when the frame has none: 60 in a fight, the 16:9 side margin in the select scene (host_hud_select) */
static int hud_fight;

void host_hud(int on)
{
    if (on < 0) {
        hud_fight = 0;
        rd_hud_dx = 0;
        rd_hud_force = 0;
        return;
    }
    if (on) hud_fight = RD_X0 != 0 ? 60 : 0;
    rd_hud_dx = on && RD_X0 != 0 ? 60 : 0;
}

/* the model about to be drawn keeps its place in the wide HUD: the clock's digits, in the middle (bg_hud.c) */
void host_hud_stay(void)
{
    rd_hud_skip = 1;
}

/* the select scene's per-side text (PRESS START, NO CHALLENGER) goes out to its side's edge, its models are not moved */
void host_hud_select(void)
{
    hud_fight = RD_X0;
}

void host_hud_text(float x0, float x1)
{
    rd_hud_force = 0;
    rd_hud_dx = 0;
    if (x0 < 0.0f || !hud_fight) return;
    if (x1 <= 320.0f) rd_hud_dx = -hud_fight;
    else if (x0 >= 320.0f) rd_hud_dx = hud_fight;
    else return;
    rd_hud_force = 1;
}

/* MVC2_STAGE=n in a test run: the stage the fight is on (sel_decide.c); -1 not asked */
int host_stage_force(void) {
    const char* e = getenv("MVC2_STAGE");
#ifdef MVC2_STAGE_DEBUG
    if (review) {
        if (review_count) return 99 + review_cvs[review_stage].id;
        return review_stage >= REVIEW_STOCK ? 99 + review_disc(review_stage - REVIEW_STOCK) : review_stage;
    }
#endif
    return (test_run || skip_to > 0) && e != NULL ? atoi(e) : -1;
}

static void read_input(void) {
    team_buttons[0] = team_buttons[1] = 0;
    if (hunting) {
        hunt_done = hunt_frame(&input, presented);
        input.test = 0;
        return;
    }
    if (test_run) {
        keep_pokes();
        host_fighter_audio_test(presented);
    }
    input.player[0] = skip_to == 0 || skipping() ? pressed(0) : 0;
    input.player[1] = skip_to == 0 || skipping() ? pressed(1) : 0;
#ifdef MVC2_DC
    /* Scripted presses bypass input_sdl's menu aliases. */
    if ((test_run || skipping()) && host_editor_active()) {
        for (int side = 0; side < 2; ++side) {
            if (input.player[side] & JVS_B4) team_buttons[side] |= 1u << ACT_CONFIRM;
            if (input.player[side] & JVS_B5) team_buttons[side] |= 1u << ACT_BACK;
        }
    }
#endif
    input.coin = 0;
    input.test = 0;
    if (!test_run && !skipping()) {
        input_read(&input);
#ifdef MVC2_STAGE_DEBUG
        /* A stationary opponent limits camera travel. Relay only directions
           from the remapped P1 controls after the scripted team selection. */
        if (review_follow && !input.player[1])
            input.player[1] = input.player[0] & (JVS_LEFT | JVS_RIGHT | JVS_UP | JVS_DOWN);
#endif
#ifdef MVC2_DC
        int editing = host_editor_active();
        if (editing || host_color_pending() || team_selecting(session_selection()) || session_rematch()->active) {
            for (int side = 0; side < 2; ++side)
                for (int action = editing ? 0 : ACT_CONFIRM; action < (editing ? ACTIONS : ACT_READY + 1); ++action)
                    if (input_action_down(side, action))
                        team_buttons[side] |= 1u << action;
        }
        if (session_rematch()->active) {
            for (int side = 0; side < 2; ++side) {
                if (input_action_down(side, ACT_UP)) team_buttons[side] |= 1u << ACT_UP;
                if (input_action_down(side, ACT_DOWN)) team_buttons[side] |= 1u << ACT_DOWN;
            }
        }
#endif
        if (key_held(SDL_SCANCODE_9)) {
            input.player[0] |= JVS_SERVICE;
        }
    }
    if (coin_req) {
        input.coin = 1;
        coin_req = 0;
    }
}

static uint32_t frame[RD_WIDTH * RD_HEIGHT];

static void put32(unsigned char* p, uint32_t v) {
    p[0] = v & 0xFF, p[1] = v >> 8 & 0xFF, p[2] = v >> 16 & 0xFF, p[3] = v >> 24;
}

/* SDL2's BMP header (BITMAPV4HEADER), so shots match whichever SDL is used */
static void save_bmp(const char* name, const uint32_t* argb, int w, int h) {
    unsigned char hd[122];
    uint32_t* row = malloc((size_t)w * 4);
    FILE* f = row != NULL ? fopen(name, "wb") : NULL;
    int y, x;
    if (f == NULL) {
        free(row);
        return;
    }
    memset(hd, 0, sizeof hd);
    hd[0] = 'B', hd[1] = 'M';
    put32(hd + 2, sizeof hd + (uint32_t)(w * h * 4));
    put32(hd + 10, sizeof hd);
    put32(hd + 14, 108);
    put32(hd + 18, (uint32_t)w);
    put32(hd + 22, (uint32_t)h);
    hd[26] = 1, hd[28] = 32, hd[30] = 3;
    put32(hd + 34, (uint32_t)(w * h * 4));
    put32(hd + 54, 0x00FF0000), put32(hd + 58, 0x0000FF00), put32(hd + 62, 0x000000FF), put32(hd + 66, 0xFF000000);
    put32(hd + 70, 0x57696E20);             /* "Win " */
    fwrite(hd, sizeof hd, 1, f);
    for (y = h - 1; y >= 0; y--) {
        for (x = 0; x < w; x++) {
            put32((unsigned char*)&row[x], argb[(size_t)y * w + x]);
        }
        fwrite(row, (size_t)w * 4, 1, f);
    }
    fclose(f);
    free(row);
}

static void save_shot(const char* name, const uint32_t* canvas) {
    save_bmp(name, canvas, RD_WIDTH, RD_HEIGHT);
}

/* the GPU's frame read back, at most once a frame */
#ifdef MVC2_SDL3
static int frame_read;
static char window_shot[32];    /* a shot show() takes from the window this frame */
#endif

static void read_frame(void) {
#ifdef MVC2_SDL3
    if (gpu && !frame_read) {
        frame_read = rd_gpu_read(frame);
    }
    if (glr && !frame_read) {
        gl_read(renderer, frame);
        frame_read = 1;
    }
#endif
}

#ifdef MVC2_DC
static void composite(uint32_t* pixels, int w, int h, const uint32_t* team) {
    if (color_layer_scale(team) == 2) color_overlay(pixels, w, h, team);
    else team_overlay(pixels, w, h, team);
}
#endif

/* MVC2_SHOT=n,m,...: frames saved as shot_n.bmp */
static void screenshot(const uint32_t* team) {
#ifndef MVC2_DC
    (void)team;
#endif
    const char* list = getenv("MVC2_SHOT");
    char want[16], name[32];
    if (list == NULL) {
        return;
    }
    snprintf(want, sizeof want, "%u", presented);
    for (;;) {
        size_t n = strcspn(list, ",");
        if (n == strlen(want) && strncmp(list, want, n) == 0) {
            break;
        }
        if (list[n] == 0) {
            return;
        }
        list += n + 1;
    }
    snprintf(name, sizeof name, "shot_%u.bmp", presented);
#ifdef MVC2_SDL3
    /* MVC2_SHOTVIEW=1: the picture as the window shows it */
    if (gpu && getenv("MVC2_SHOTVIEW") != NULL) {
        int w, h;
        uint32_t* big;
        rd_gpu_frame_size(&w, &h);
        big = malloc((size_t)w * h * 4);
        if (big != NULL && rd_gpu_read_view(big)) {
#ifdef MVC2_DC
            if (team) composite(big, w, h, team);
#endif
            save_bmp(name, big, w, h);
        }
        free(big);
        return;
    }
    if (gpu) {
        snprintf(window_shot, sizeof window_shot, "%s", name);
        return;
    }
#endif
    read_frame();
#if defined(MVC2_DC) && defined(MVC2_SDL3)
    if (glr && team) composite(frame, RD_WIDTH, RD_HEIGHT, team);
#endif
    save_shot(name, frame);
}

/* the default rate, 59.94 Hz: 858 by 525 at 27 MHz */
#define BOARD_RATE (27000000.0 / (858.0 * 525.0))
static double frame_rate = BOARD_RATE;
static double next_at;      /* the next frame's time, in performance counter ticks */
static double sync_step;    /* exclusive full screen's (sync_judge): ticks a frame, 0 for frame_rate's */
static int sync_keep;       /* after a stall, the frames kept on the display's refreshes */
#ifdef MVC2_SDL3
static void sync_snap(void);
#endif
static double pace_slow;    /* netplay: each frame this much longer (or shorter), to keep in step with the other side */
static int pace_skip;       /* a frame run outside the schedule: no wait, not shown */

#ifdef MVC2_NETPLAY
/* tests: MVC2_NET_FIXED=1 keeps in step as a front at a fixed rate must (the MiSTer's), with frames left out or run
   extra; MVC2_NET_FIXED=2 as the 3DS does, only leaving frames out and never catching up; MVC2_NET_STALL=every,ms stalls every so many frames, as a busy PC does */
static int net_fixed, net_held, net_extra, stall_every, stall_ms, net_frames;
static double net_debt;
static int net_ui;          /* started by the netplay page (--host or --join, not a test): its end goes back to the game */
#endif

#ifdef MVC2_NETPLAY
void net_set_rate(double hz) {
    if (frame_rate > 0) {
        frame_rate = hz;    /* a test run stays unpaced */
        snd_set_rate(frame_rate);
    }
}
#endif

static int netting(void) {
#ifdef MVC2_NETPLAY
    return net_on();
#else
    return 0;
#endif
}

static int holds_only(void) {
#ifdef MVC2_NETPLAY
    return net_fixed == 2;
#else
    return 0;
#endif
}

/* after umvc2.cfg is read: its rate, and each frame's sound as long */
static void pace_init(void) {
    frame_rate = getenv("MVC2_FRAMES") != NULL && getenv("MVC2_FPS") == NULL ? 0 : config_rate();
    snd_set_rate(frame_rate);
}

/* sleep most of the way, then spin the last 2 ms; 1 when the frame is a whole frame late (behind after a stall) */
static int pace(void) {
    double freq = (double)SDL_GetPerformanceFrequency(), step, now;
    int late;
    snd_set_rate(frame_rate);   /* again after a restart, which puts the sound's statics back */
    if (pace_skip) {
        return 1;
    }
    if (frame_rate <= 0 || skipping()) {
        return 0;
    }
    if (netting()) {
        /* netplay keeps the timer's steps, a little longer or shorter to keep in step with the other side */
        step = freq / frame_rate * (1.0 + pace_slow);
        now = (double)SDL_GetPerformanceCounter();
        if (next_at == 0 || now > next_at + step * (holds_only() ? 1 : 30)) {
            next_at = now;  /* after a stall, don't catch up (up to half a second, unless it holds only) */
        }
    } else {
        step = sync_step > 0 ? sync_step : freq / frame_rate;
        now = (double)SDL_GetPerformanceCounter();
        if (next_at == 0 || (now > next_at + step * 4 && !sync_keep)) {
            next_at = now;  /* after a stall, don't catch up */
        } else if (now > next_at + step * 4) {
            next_at += floor((now - next_at) / step) * step;
        }
#ifdef MVC2_SDL3
        sync_snap();
#endif
    }
    while (now < next_at) {
        double left_ms = (next_at - now) * 1000 / freq;
#ifdef MVC2_NETPLAY
        if (netting()) {
            static double polled;
            if (now - polled > freq / 2000) {
                net_poll();     /* the other side's packets as they come, half a ms apart */
                polled = now;
            }
            left_ms = left_ms > 3 ? 3 : left_ms;
        }
#endif
        if (left_ms > 2) {
            SDL_Delay((Uint32)(left_ms - 2));
        }
        now = (double)SDL_GetPerformanceCounter();
    }
    late = now >= next_at + step;
    next_at += step;
    return late;
}

#ifdef MVC2_SDL3
/* The timer paces every renderer; vsync only times each present to a refresh. A display slower than the game's
   rate (a 50 Hz TV, or 60 Hz for rate = 61) would hold it back, so there vsync is off: from the display's mode, or measured, when the
   frames come late with it on and in time without (a GL driver waits in the next frame's drawing, not the present) */
enum { VSYNC_TRUSTED, VSYNC_TRIED_OFF, VSYNC_KEPT_OFF, VSYNC_NOT_THE_CAUSE };
static int vsync_on = -1, vsync_trial;
static Uint64 watch_last, watch_with;
static Uint64 watch_gaps[120];
static int watch_frames;

/* Exclusive full screen at the board's rate, with vsync. A display with variable refresh (VRR: G-Sync, FreeSync) on
   follows the timer's 59.94 Hz, each frame shown as it comes. One without shows each frame for a whole number N of
   its refreshes, and against the timer one frame in every few hundred for one more (at 240 Hz, every 3 s): there the
   frames are locked to N refreshes (60.02 Hz at 240.08, 60.00 at 60), each present 2 ms before its refresh by the
   compositor's clock, the sound stretched to match (sdl_audio.c). Locked frames on a VRR display come unevenly (the
   clock means nothing there), so they are only for a display known to be without. Which: umvc2.cfg's vrr = on or off,
   else NVIDIA's driver, asked after a second of frames (it says so only for a program presenting), else not known,
   and the timer stays. At another rate the timer paces whichever, and the log says which. The presents themselves
   can't tell: SDL's swapchains queue them, not waiting a refresh each */
enum { SYNC_TIMER, SYNC_ASKING, SYNC_VRR, SYNC_LOCKED };
static int sync_mode, sync_n, sync_frames;
static float sync_hz;
static double sync_lead;    /* ticks before the refresh */

static int vrr_wanted(void) {
    return config_on("vrr");
}

/* the last refresh's time and the period, in performance counter ticks */
static int sync_clock(Uint64* last, Uint64* period) {
#ifdef _WIN32
    return display_vblank(last, period);
#else
    (void)last, (void)period;
    return 0;
#endif
}

static void sync_say(const char* text) {
    static char said[320];
    if (strcmp(said, text) != 0) {
        snprintf(said, sizeof said, "%s", text);
        host_log("%s", text);
    }
}

/* vrr: 1 on, 0 off, -1 not known; how: who says */
static void sync_set(int vrr, const char* how) {
    double freq = (double)SDL_GetPerformanceFrequency();
    char text[320];
    Uint64 last, period;
    sync_mode = SYNC_TIMER, sync_step = 0, sync_keep = 0;
    if (vrr == 1) {
        sync_mode = SYNC_VRR;
        snprintf(text, sizeof text, "pacing: VRR on (%s): the timer at %.2f Hz, the display (%.2f Hz at most) following",
                 how, frame_rate, sync_hz);
    } else if (vrr < 0) {
        snprintf(text, sizeof text, "pacing: VRR not known (%s): the timer at %.2f Hz%s", how, frame_rate,
                 fabs(frame_rate - BOARD_RATE) > 0.001 ? ""
                 : " (vrr = off locks the frames to the refreshes, for a display without)");
    } else if (fabs(frame_rate - BOARD_RATE) > 0.001) {
        snprintf(text, sizeof text, "pacing: no VRR (%s): the timer at %.2f Hz, each frame shown at the refresh after "
                 "it (locked to the refreshes only at the default rate)", how, frame_rate);
    } else if (!sync_clock(&last, &period) || fabs(period * sync_hz / freq - 1) > 0.005) {
        snprintf(text, sizeof text, "pacing: no VRR (%s), and no clock of the refreshes: the timer at %.2f Hz", how,
                 frame_rate);
    } else {
        double now = (double)SDL_GetPerformanceCounter();
        sync_mode = SYNC_LOCKED, sync_keep = 1;
        sync_step = sync_n * (double)period;
        sync_lead = freq * 0.002 < period / 2.0 ? freq * 0.002 : period / 2.0;
        next_at = (double)last + ceil((now - (double)last) / (double)period) * (double)period - sync_lead;
        snprintf(text, sizeof text, "pacing: no VRR (%s): locked to %d refreshes of %.2f Hz a frame, %.3f Hz, each "
                 "present %.1f ms before its refresh; the sound stretched to match", how, sync_n,
                 freq / (double)period, freq / sync_step, sync_lead * 1000 / freq);
    }
    sync_say(text);
}

static void sync_judge(void) {
    const SDL_DisplayMode* m = window != NULL ? SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window)) : NULL;
    int vrr = vrr_wanted();
    sync_hz = m != NULL ? m->refresh_rate : 0;
    sync_mode = SYNC_TIMER, sync_step = 0, sync_keep = 0, sync_frames = 0;
    if (frame_rate <= 0 || vsync_on != 1 || renderer == NULL || fullscreen_kind() != FULL_EXCLUSIVE || sync_hz <= 0 ||
        (sync_n = (int)(sync_hz / BOARD_RATE + 0.5)) < 1) {
        char text[100];
        snprintf(text, sizeof text, "pacing: the timer at %.2f Hz", frame_rate);
        sync_say(text);
        return;
    }
    if (vrr >= 0) {
        sync_set(vrr, "umvc2.cfg's vrr");
        return;
    }
    sync_mode = SYNC_ASKING;    /* the timer meanwhile */
    sync_frames = 0;
}

/* after each present: NVIDIA's driver asked, a second into exclusive full screen, and if it didn't say yes, once more
   ten seconds in (a mode just switched to may not have its variable refresh yet); the log has its bits. Its "on" is
   for presents it sees as the program's own, Direct3D's: with Vulkan's or OpenGL's it said off on a display whose
   own readout showed its refresh following the game. So there its "off" is not known (the timer, unlocked), unless
   the display is in VRR mode, which in exclusive full screen only this program's presents can have made it */
static void sync_presented(void) {
    if (sync_mode == SYNC_ASKING ? ++sync_frames < 60 : sync_frames <= 0 || ++sync_frames != 600) {
        return;
    }
#ifdef _WIN32
    {
        const char* api = gpu != NULL ? SDL_GetGPUDeviceDriver(gpu) : glr ? "opengl" : "";
        int seen = api != NULL && strcmp(api, "direct3d12") == 0;
        unsigned bits = 0;
        int vrr = display_vrr(SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER,
                                                     NULL), &bits);
        int asked = vrr >= 0;
        char how[240];
        snprintf(how, sizeof how, "NVIDIA's driver: on %s, possible %s, requested %s, indicator %s, display in VRR %s%s%s%s",
                 bits & 1 ? "yes" : "no", bits & 2 ? "yes" : "no", bits & 4 ? "yes" : "no", bits & 8 ? "yes" : "no",
                 bits & 16 ? "yes" : "no", vrr == 0 && !(bits & 16) && !seen ? "; it may not see " : "",
                 vrr == 0 && !(bits & 16) && !seen ? api : "",
                 vrr == 0 && !(bits & 16) && !seen ? "'s presents: the display's own refresh readout tells" : "");
        if (vrr == 0 && (bits & 16)) {
            vrr = 1;
        } else if (vrr == 0 && !seen) {
            vrr = -1;
        }
        if (vrr == 1 && sync_mode == SYNC_VRR) {
            return;
        }
        sync_set(vrr, asked ? how : "no NVIDIA driver to ask");
        sync_frames = asked && vrr != 1 && sync_frames < 600 ? sync_frames : 0;
    }
#else
    sync_set(-1, "nothing to ask");
    sync_frames = 0;
#endif
}

/* the frame's time on the refreshes' clock: the refresh nearest it, less the lead */
static void sync_snap(void) {
    Uint64 last, period;
    if (sync_mode == SYNC_LOCKED && sync_clock(&last, &period)) {
        double k = floor((next_at + sync_lead - (double)last) / (double)period + 0.5);
        next_at = (double)last + k * (double)period - sync_lead;
    }
}

static void set_vsync(void) {
    const SDL_DisplayMode* m = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window));
    float hz = m != NULL ? m->refresh_rate : 0;
    int off = vsync_trial == VSYNC_TRIED_OFF || vsync_trial == VSYNC_KEPT_OFF;
    int on = config_on("vsync") >= 0 ? config_on("vsync") : !off && !(frame_rate > 0 && hz > 0 && hz < frame_rate - 0.05);
    if (on != vsync_on) {
        if (!SDL_SetRenderVSync(renderer, on)) {
            host_log("pacing: vsync not set (%s)", SDL_GetError());
        }
        vsync_on = on;
        watch_frames = 0, watch_last = 0;
        host_log("pacing: a timer at %.2f Hz, vsync %s (the display at %.2f Hz%s)", frame_rate, on ? "on" : "off", hz,
                 vsync_trial == VSYNC_TRIED_OFF   ? "; frames late with it on: tried off"
                 : vsync_trial == VSYNC_KEPT_OFF  ? "; in time only with it off"
                 : vsync_trial == VSYNC_NOT_THE_CAUSE ? "; as late with it off" : "");
    }
    sync_judge();
}

static int by_size(const void* a, const void* b) {
    Uint64 x = *(const Uint64*)a, y = *(const Uint64*)b;
    return x < y ? -1 : x > y;
}

/* each frame: the middle interval of 120, late by 3% with vsync on, tries it off for 120 more; kept off when that
   is in time, and on again, not tried again, when not */
static void watch_vsync(void) {
    Uint64 now = SDL_GetPerformanceCounter(), step, mid;
    sync_presented();
    if (frame_rate <= 0 || vsync_trial == VSYNC_KEPT_OFF || vsync_trial == VSYNC_NOT_THE_CAUSE ||
        sync_mode == SYNC_LOCKED || config_on("vsync") >= 0) {
        watch_frames = 0, watch_last = 0;
        return;
    }
    if (watch_last != 0) {
        watch_gaps[watch_frames++] = now - watch_last;
    }
    watch_last = now;
    if (watch_frames < 120) {
        return;
    }
    watch_frames = 0;
    qsort(watch_gaps, 120, sizeof *watch_gaps, by_size);
    mid = watch_gaps[60];
    step = (Uint64)(SDL_GetPerformanceFrequency() / frame_rate);
    if (vsync_trial == VSYNC_TRUSTED && vsync_on == 1 && mid > step * 103 / 100) {
        watch_with = mid;
        vsync_trial = VSYNC_TRIED_OFF;
        set_vsync();
    } else if (vsync_trial == VSYNC_TRIED_OFF) {
        vsync_trial = mid < watch_with * 97 / 100 ? VSYNC_KEPT_OFF : VSYNC_NOT_THE_CAUSE;
        if (vsync_trial == VSYNC_KEPT_OFF) {
            host_log("pacing: vsync kept off, the frames in time without it");
        }
        set_vsync();
    }
}
#endif

static int scaling;     /* 0 fit, 1 integer */
static int size_shown_w, size_shown_h; /* and for which window size: near_shape's choice goes with it */

static int scale_given; /* by umvc2.cfg or F10, else set_scaling's choice */
static void set_scaling(void);

#ifdef MVC2_SDL3
static SDL_GPUTexture* gpu_wrapped;     /* gpu_screen's */
static int gpu_wrapped_w, gpu_wrapped_h;
static int gpu_one_to_one;  /* the frame shown pixel for pixel, in the middle of the window */

/* the GPU's picture settings from umvc2.cfg: resolution (auto or 1 to 12, 4.2 say), aa (1 to 4), sprites, hud */
static float view_res;
static int view_aa = 1, view_sprites = RD_SPRITES_SHARP, view_hud = RD_HUD_ARCADE, view_grid;
static const char* const sprite_names[] = { "arcade", "sharp", "pixel", "smooth", "texel" };
static const char* const hud_names[] = { "sharp", "smooth", "arcade" };

void view_settings(void) {
    const char* r = config_get("resolution");
    const char* a = config_get("aa");
    const char* sp = config_get("sprites");
    const char* hud = config_get("hud");
    const char* grid = config_get("texel_grid");
    int i;
    view_res = r != NULL && atof(r) >= 1 ? (float)atof(r) : 0;
    view_aa = a != NULL && atoi(a) > 0 ? atoi(a) : 1;
    view_aa = view_aa > 4 ? 4 : view_aa;
    view_sprites = RD_SPRITES_SHARP;
    for (i = 0; i < (int)(sizeof sprite_names / sizeof sprite_names[0]); i++) {
        if (sp != NULL && strcmp(sp, sprite_names[i]) == 0) {
            view_sprites = i;
        }
    }
    view_grid = grid == NULL || strcmp(grid, "object") != 0;
    view_hud = RD_HUD_ARCADE;
    for (i = 0; i < (int)(sizeof hud_names / sizeof hud_names[0]); i++) {
        if (hud != NULL && strcmp(hud, hud_names[i]) == 0) {
            view_hud = i;
        }
    }
    if (renderer != NULL) {
        set_scaling();
    }
}

static void view_size(int* w, int* h) {
    SDL_FRect r;
    *w = *h = 0;
    if (SDL_GetRenderLogicalPresentationRect(renderer, &r) && r.w >= 1 && r.h >= 1) {
        *w = (int)(r.w + 0.5f), *h = (int)(r.h + 0.5f);
    }
}

/* rd_gpu_view's resolution and aa, and the size the frame is shown at (w by h); 1 when shown pixel for pixel */
static int view_args(float* res, int* aa, int* w, int* h) {
    view_size(w, h);
    *res = view_res, *aa = view_aa;
    if (view_sprites == RD_SPRITES_TEXEL && scaling == 1) {
        /* At 3587 by 2016, native texels span 7 by 9 pixels. Square ones span 9 or 8.4 per axis.
           Otherwise use the largest whole multiple of the canvas. */
        int ow, oh, fw, fh;
        SDL_GetRenderOutputSize(renderer, &ow, &oh);
        if (*res <= 0) {
            int k = oh / RD_HEIGHT < ow / RD_WIDTH ? oh / RD_HEIGHT : ow / RD_WIDTH;
            *res = ow >= 3587 && oh >= 2016 ? 4.2f : k < 1 ? 1 : (float)k;
        }
        fh = 3 * (int)(RD_HEIGHT * *res / 3 + 0.5f), fw = (int)((float)fh * RD_WIDTH / RD_HEIGHT + 0.5f);
        *res *= view_aa < 1 ? 1 : view_aa, *aa = 1;
        if (fw <= ow && fh <= oh) {
            *w = fw, *h = fh;
            return 1;
        }
    }
    return 0;
}

/* the OpenGL renderer's: resolution times the game's 640 by 480, or (auto) enough for h; no aa */
static void gl_size(int h, int* fw, int* fh) {
    float k = view_res > 0 ? view_res : h <= 0 ? 1 : (float)((h + RD_HEIGHT - 1) / RD_HEIGHT);
    k = k < 1 ? 1 : k > RD_GPU_MAX_SCALE ? RD_GPU_MAX_SCALE : k;
    *fh = 3 * (int)(RD_HEIGHT * k / 3 + 0.5f), *fw = (int)((float)*fh * RD_WIDTH / RD_HEIGHT + 0.5f);
}

void view_drawn(int* fw, int* fh) {
    float res;
    int aa, w, h;
    if (glr) {
        view_size(&w, &h);
        gl_size(h, fw, fh);
        return;
    }
    view_args(&res, &aa, &w, &h);
    rd_gpu_view_size(res, aa, h, view_sprites, fw, fh);
}

/* the frame drawn by OpenGL, shown nearest when at the picture's size and filtered when not */
static SDL_Texture* gl_picture(void) {
    SDL_Texture* t;
    int w, h, fw, fh;
    view_size(&w, &h);
    gl_size(h, &fw, &fh);
    t = gl_frame(renderer, fw, fh);
    if (t == NULL) {
        return screen;
    }
    SDL_SetTextureScaleMode(t, fh == h || h <= 0 ? SDL_SCALEMODE_NEAREST : SDL_SCALEMODE_LINEAR);
    return t;
}

static SDL_Texture* gpu_frame(void) {
    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(gpu);
    SDL_GPUTexture* t;
    float res;
    int aa, w, h;
    if (cmd == NULL) {
        return gpu_screen;
    }
    gpu_one_to_one = view_args(&res, &aa, &w, &h);
    rd_gpu_view(res, aa, w, h, view_sprites);
    rd_gpu_hud(view_hud);
    rd_gpu_texel_grid(view_grid);
    t = rd_gpu_end_frame(cmd);
    rd_gpu_submit(cmd);
    rd_gpu_frame_size(&w, &h);
    if (gpu_screen != NULL && (t != gpu_wrapped || w != gpu_wrapped_w || h != gpu_wrapped_h)) {
        SDL_DestroyTexture(gpu_screen);
        gpu_screen = NULL;
    }
    if (gpu_screen == NULL && t != NULL) {
        SDL_PropertiesID props = SDL_CreateProperties();
        SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_FORMAT_NUMBER, SDL_PIXELFORMAT_ABGR8888);
        SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_ACCESS_NUMBER, SDL_TEXTUREACCESS_STATIC);
        SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_WIDTH_NUMBER, w);
        SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_HEIGHT_NUMBER, h);
        SDL_SetPointerProperty(props, SDL_PROP_TEXTURE_CREATE_GPU_TEXTURE_POINTER, t);
        gpu_screen = SDL_CreateTextureWithProperties(renderer, props);
        SDL_DestroyProperties(props);
        if (gpu_screen != NULL) {
            SDL_SetTextureScaleMode(gpu_screen, SDL_SCALEMODE_NEAREST);
            SDL_SetTextureBlendMode(gpu_screen, SDL_BLENDMODE_NONE);    /* the frame's alpha isn't shown */
        }
        gpu_wrapped = t, gpu_wrapped_w = w, gpu_wrapped_h = h;
    }
    return gpu_screen;
}
#endif

/* F3: the game's and the drawing's time a frame, and the frame rate, averaged over half a second */
enum { TIMES_W = 240, TIMES_H = 12 };
static int times_on;
static SDL_Texture* times_tex;
static Uint64 game_ticks, draw_ticks, present_ticks, times_start;
static unsigned times_frames;

static void times_update(void) {
    static uint32_t text[TIMES_W * TIMES_H];
    char line[64];
    double freq = (double)SDL_GetPerformanceFrequency();
    Uint64 now = SDL_GetPerformanceCounter();
    int i;
    if (times_start == 0) {
        game_ticks = draw_ticks = 0, times_frames = 0, times_start = now;
        return;
    }
    if (now - times_start < freq / 2) {
        return;
    }
    snprintf(line, sizeof line, "GAME %5.1f MS  DRAW %5.1f MS  %5.1f FPS", game_ticks * 1000.0 / freq / times_frames,
             draw_ticks * 1000.0 / freq / times_frames, times_frames * freq / (now - times_start));
    game_ticks = draw_ticks = 0, times_frames = 0, times_start = now;
    if (times_tex == NULL) {
        times_tex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, TIMES_W, TIMES_H);
        if (times_tex == NULL) {
            return;
        }
        SDL_SetTextureBlendMode(times_tex, SDL_BLENDMODE_BLEND);
#ifdef MVC2_SDL3
        SDL_SetTextureScaleMode(times_tex, SDL_SCALEMODE_NEAREST);
#endif
    }
    for (i = 0; i < TIMES_W * TIMES_H; i++) {
        text[i] = 0xA0000000u;
    }
    menu_text(text, TIMES_W, TIMES_H, 3, 2, line, 0xFFFFFFFFu, 1);
    SDL_UpdateTexture(times_tex, NULL, text, TIMES_W * 4);
}

#ifdef MVC2_SDL3
/* the game's picture as the window shows it, at r in the window's pixels, each of the 640 by 480 the average of the
   window's pixels whose centres are in it, saved as window_shot */
static void shot_window(const SDL_FRect* r) {
    static uint32_t shot[RD_WIDTH * RD_HEIGHT];
    SDL_Surface *s, *c = NULL;
    int sw = RD_WIDTH;      /* the shot's width: the picture as the window shows it */
    double sx = r->w / sw, sy = r->h / RD_HEIGHT;
    int x, y, i, j;
    SDL_SetRenderLogicalPresentation(renderer, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
    s = SDL_RenderReadPixels(renderer, NULL);
    set_scaling();
    if (s != NULL) {
        c = SDL_ConvertSurface(s, SDL_PIXELFORMAT_ARGB8888);
        SDL_DestroySurface(s);
    }
    if (c == NULL) {
        host_log("shot %s: %s", window_shot, SDL_GetError());
        return;
    }
    for (y = 0; y < RD_HEIGHT; y++) {
        int y0 = (int)ceil(r->y + y * sy - 0.5), y1 = (int)ceil(r->y + (y + 1) * sy - 0.5);
        y0 = y0 < 0 ? 0 : y0, y1 = y1 > c->h ? c->h : y1;
        for (x = 0; x < sw; x++) {
            int x0 = (int)ceil(r->x + x * sx - 0.5), x1 = (int)ceil(r->x + (x + 1) * sx - 0.5);
            uint32_t sum[3] = { 0, 0, 0 }, n;
            x0 = x0 < 0 ? 0 : x0, x1 = x1 > c->w ? c->w : x1;
            n = (uint32_t)((x1 - x0) * (y1 - y0));
            for (j = y0; j < y1; j++) {
                const uint32_t* p = (const uint32_t*)((const uint8_t*)c->pixels + (size_t)j * c->pitch);
                for (i = x0; i < x1; i++) {
                    sum[0] += p[i] >> 16 & 255, sum[1] += p[i] >> 8 & 255, sum[2] += p[i] & 255;
                }
            }
            /* the window shows no alpha */
            shot[y * sw + x] = n == 0 ? 0xFF000000u : 0xFF000000u | (sum[0] + n / 2) / n << 16 |
                                                                (sum[1] + n / 2) / n << 8 | (sum[2] + n / 2) / n;
        }
    }
    SDL_DestroySurface(c);
    save_bmp(window_shot, shot, sw, RD_HEIGHT);
}
#endif

/* in netplay a late frame isn't shown, so that it doesn't wait for the vsync: the time a stall cost is made up,
   and the side that fell behind catches up. Every fourth late frame in a row is shown all the same, so that a long
   catch-up doesn't freeze the picture */
static int shown_now(int late) {
    static int unshown;
    if (!late || !netting() || holds_only() || unshown >= 3) {
        unshown = 0;
        return 1;
    }
    unshown++;
    return 0;
}

/* t, and over (a 640 by 480 layer, or NULL) on top of it in the same place */
static void show_over(SDL_Texture* t, SDL_Texture* over) {
#ifdef MVC2_SDL3
    SDL_FRect r = { 0, 0, 0, 0 };
#endif
    int win_w = 0, win_h = 0;
#ifdef MVC2_SDL3
    SDL_GetWindowSizeInPixels(window, &win_w, &win_h);
#else
    SDL_GetWindowSize(window, &win_w, &win_h);
#endif
    if (win_w != size_shown_w || win_h != size_shown_h) {
        set_scaling();      /* the window's size was changed */
    }
    SDL_RenderClear(renderer);
#ifdef MVC2_SDL3
    /* the GPU's frame drawn at the window's size, pixel for pixel; the 640 by 480 screens (the test menu) scaled as
       ever */
    if (gpu && gpu_one_to_one && t != NULL && t != screen) {
        int ow, oh;
        SDL_SetRenderLogicalPresentation(renderer, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
        SDL_GetRenderOutputSize(renderer, &ow, &oh);
        int pw = t->w;
        r.w = (float)pw, r.h = (float)t->h, r.x = (float)((ow - pw) / 2), r.y = (float)((oh - t->h) / 2);
        SDL_RenderTexture(renderer, t, NULL, &r);
        if (over != NULL) {
            SDL_RenderTexture(renderer, over, NULL, &r);
        }
        set_scaling();
    } else {
        SDL_GetRenderLogicalPresentationRect(renderer, &r);
        SDL_RenderTexture(renderer, t, NULL, NULL);
        if (over != NULL) {
            SDL_RenderTexture(renderer, over, NULL, NULL);
        }
    }
#else
    (void)over;
    SDL_RenderTexture(renderer, t, NULL, NULL);
#endif
    if (times_on && times_tex != NULL) {
        render_at(renderer, times_tex, 4, 4, TIMES_W, TIMES_H);
    }
#ifdef MVC2_SDL3
    if (window_shot[0] != 0) {
        shot_window(&r);
        window_shot[0] = 0;
    }
#endif
    diag_at(DIAG_WAIT);
    int behind = pace();
    diag_at(DIAG_SHOW);
    if (shown_now(behind)) {
        SDL_RenderPresent(renderer);
    }
#ifdef MVC2_SDL3
    watch_vsync();
#endif
}

static void show(SDL_Texture* t) {
    show_over(t, NULL);
}

static Uint64 fl_draw;     /* MVC2_FRAMELOG */
static uint32_t fl_hash;

void host_present(void) {
    SDL_Texture* t = screen;
    SDL_Texture* overlay = NULL;
    const uint32_t* team = NULL;
    Uint64 start = SDL_GetPerformanceCounter();
    diag_at(DIAG_PRESENT);
#ifdef MVC2_SDL3
    if (gpu) {
        t = gpu_frame();
        frame_read = 0;
    } else if (glr) {
        t = gl_picture();
        frame_read = 0;
    } else
#endif
    {
        rd_end_frame(frame, RD_WIDTH);
    }
    rd_begin_frame();
    presented++;
#ifdef MVC2_DC
    team = color_layer();
    if (!team) team = team_layer(0);
    if (!team) team = host_training_layer();
#ifdef MVC2_STAGE_DEBUG
    if (!team) team = review_label_layer();
#endif
    if (team) {
#ifdef MVC2_SDL3
        int scale = color_layer_scale(team);
        if ((gpu || glr) && scale == 2 && !color_texture) {
            color_texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING,
                                              RD_WIDTH * 2, RD_HEIGHT * 2);
            if (color_texture) {
                SDL_SetTextureBlendMode(color_texture, SDL_BLENDMODE_BLEND);
                SDL_SetTextureScaleMode(color_texture, SDL_SCALEMODE_LINEAR);
            }
        }
        if (gpu || glr) overlay = scale == 2 ? color_texture : layer;
        if (overlay) {
            SDL_UpdateTexture(overlay, NULL, team, RD_WIDTH * scale * 4);
        } else
#endif
        {
            read_frame();
            composite(frame, RD_WIDTH, RD_HEIGHT, team);
            t = screen;
            /* A native GPU capture reads the original texture again. */
            if (!gpu) team = NULL;
        }
    }
#endif
    screenshot(team);
    if (kit_capturing()) {
        read_frame();       /* the netplay pages' template: this frame, kept (lobby_kit.c) */
        kit_frame(frame);
    }
    if (t == screen) {
        SDL_UpdateTexture(screen, NULL, frame, RD_WIDTH * 4);
    }
    if (getenv("MVC2_FRAMELOG")) {
        uint32_t h = 2166136261u;
        int i;
        for (i = 0; i < RD_GAME_W * RD_HEIGHT; i += 7) {     /* the game's middle, as at 640 wide */
            h = (h ^ frame[i / RD_GAME_W * RD_WIDTH + RD_X0 + i % RD_GAME_W]) * 16777619u;
        }
        fl_hash = h;
    }
    draw_ticks += SDL_GetPerformanceCounter() - start;
    fl_draw = SDL_GetPerformanceCounter() - start;
    times_frames++;
    if (times_on) {
        times_update();
    }
    {
        Uint64 drawn = SDL_GetPerformanceCounter();
        double ms = 1000.0 / (double)SDL_GetPerformanceFrequency();
#ifdef MVC2_STAGE_DEBUG
        if (review && skipping()) {
            if (presented % 32 == 0) {
                review_loading(review_stage);
            }
        } else
#endif
        if (!skipping() || presented % 32 == 0) {   /* a present may wait for the display */
            show_over(t, overlay);
        }
        present_ticks += SDL_GetPerformanceCounter() - start;
        diag_shown(frame_rate, (double)(drawn - start) * ms, (double)(SDL_GetPerformanceCounter() - drawn) * ms);
    }
    diag_at(DIAG_GAME);
}

#ifdef MVC2_SDL3
#define FULLSCREEN SDL_WINDOW_FULLSCREEN    /* at the desktop's size */
#else
#define FULLSCREEN SDL_WINDOW_FULLSCREEN_DESKTOP
#endif

static const char* const scalings[] = { "aspect", "integer" };
static int keep_settings;

/* 1 when the window is the picture's shape to within a third of a percent (1280 by 720 against 854 by 480 is 0.08%
   off): filled whole, not letterboxed, which would leave a bar a pixel high and a seam of half a pixel */
static int near_shape(int w, int h) {
    double a = (double)w * RD_HEIGHT, b = (double)h * RD_WIDTH;
    return b > 0 && fabs(a - b) < b * 0.003;
}

static void set_scaling(void) {
    int w, h, small;
#ifdef MVC2_SDL3
    static const SDL_RendererLogicalPresentation mode[] = { SDL_LOGICAL_PRESENTATION_LETTERBOX,
                                                           SDL_LOGICAL_PRESENTATION_INTEGER_SCALE,
                                                           SDL_LOGICAL_PRESENTATION_STRETCH };
    SDL_GetWindowSizeInPixels(window, &w, &h);     /* the renderer's own size can still be the one before a resize */
    size_shown_w = w, size_shown_h = h;
    if (!scale_given) {
        /* texel sprites full screen: 3587 by 2016 shown pixel for pixel where it fits */
        scaling = view_sprites == RD_SPRITES_TEXEL && (SDL_GetWindowFlags(window) & FULLSCREEN) && w >= 3587 && h >= 2016;
    }
    small = w < RD_WIDTH || h < RD_HEIGHT;
    SDL_SetRenderLogicalPresentation(renderer, RD_WIDTH, RD_HEIGHT,
                                     mode[scaling == 1 && small ? 0 : near_shape(w, h) && scaling == 0 ? 2 : scaling]);
#else
    SDL_GetRendererOutputSize(renderer, &w, &h);
    SDL_GetWindowSize(window, &size_shown_w, &size_shown_h);
    small = w < RD_WIDTH || h < RD_HEIGHT;
    SDL_RenderSetLogicalSize(renderer, scaling == 0 && near_shape(w, h) ? 0 : RD_WIDTH,
                             scaling == 0 && near_shape(w, h) ? 0 : RD_HEIGHT);
    SDL_RenderSetIntegerScale(renderer, scaling == 1 && !small);
#endif
}

/* the largest whole multiple of the picture (854 by 480) in nine tenths of the desktop */
static void first_size(int* w, int* h) {
    SDL_Rect r;
    int k = 2;
#ifdef MVC2_SDL3
    if (SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &r)) {
#else
    if (SDL_GetDisplayUsableBounds(0, &r) == 0) {
#endif
        int pw = RD_WIDTH;
        k = r.w * 9 / 10 / pw < r.h * 9 / 10 / RD_HEIGHT ? r.w * 9 / 10 / pw : r.h * 9 / 10 / RD_HEIGHT;
        k = k < 1 ? 1 : k;
    }
    *w = RD_WIDTH * k, *h = RD_HEIGHT * k;
}

#ifdef MVC2_SDL3
/* SDL_GPU's renderer; when a step fails, nothing is kept */
static int open_gpu(void) {
    /* Vulkan first: Direct3D 12 makes each new texture and buffer on its own, and a hyper combo's can stall a
       frame by 20 ms or more, enough to run the sound dry */
    static const char* const drivers[] = { "vulkan", NULL };
    int i;
    for (i = 0; i < 2; i++) {
        gpu = SDL_CreateGPUDevice(RD_GPU_SHADER_FORMATS | SDL_GPU_SHADERFORMAT_DXIL | SDL_GPU_SHADERFORMAT_SPIRV |
                                      SDL_GPU_SHADERFORMAT_MSL, false, drivers[i]);
        if (gpu != NULL) {
            if (rd_gpu_init(gpu)) {
                renderer = SDL_CreateGPURenderer(gpu, window);
                if (renderer != NULL) {
                    host_log("renderer: gpu (%s, %s)", SDL_GetGPUDeviceDriver(gpu), SDL_GetCurrentVideoDriver());
                    return 1;
                }
            }
            rd_gpu_quit();
            SDL_DestroyGPUDevice(gpu);
            gpu = NULL;
        }
    }
    host_log("renderer: no gpu (%s)", SDL_GetError());
    return 0;
}

/* the OpenGL renderer (gl_sdl.c) */
static int open_gl(void) {
    renderer = gl_open(window);
    glr = renderer != NULL;
    if (glr) {
        host_log("renderer: gl (%s, %s)", gl_name(), SDL_GetCurrentVideoDriver());
    } else {
        host_log("renderer: no gl (%s)", SDL_GetError());
    }
    return glr;
}

/* rd_gpu.c's state starts again with the other program */
static void gpu_restart(int stop) {
    if (!gpu) {
        return;
    }
    if (stop) {
        SDL_DestroyTexture(gpu_screen);
        gpu_screen = NULL;
        rd_gpu_quit();
    } else if (!rd_gpu_init(gpu)) {
        host_log("rd_gpu: could not start again");
    }
}
#else
#define gpu_restart(stop)
#endif

/* want: RENDERER_GPU tries SDL_GPU, then OpenGL; RENDERER_GL OpenGL; and where those fail, or RENDERER_SOFT, rd_soft
   draws, shown by SDL's own renderer */
static int make_renderer(int want) {
#ifdef MVC2_SDL3
    int up = want == RENDERER_GPU && open_gpu();
    up = up || (want != RENDERER_SOFT && open_gl());
    if (!up) {
        host_log("renderer: soft%s", want == RENDERER_SOFT ? " (as asked)" : "");
    }
    if (renderer == NULL) {
        renderer = SDL_CreateRenderer(window, NULL);
    }
    if (renderer == NULL) {
        return 0;
    }
    vsync_on = -1;
    set_vsync();
#else
    (void)want;
    renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (renderer == NULL) {
        return 0;
    }
#endif
    screen = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, RD_WIDTH, RD_HEIGHT);
    SDL_SetTextureBlendMode(screen, SDL_BLENDMODE_NONE);
#ifdef MVC2_SDL3
    SDL_SetTextureScaleMode(screen, SDL_SCALEMODE_NEAREST);     /* SDL3's default is linear */
    layer = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, RD_WIDTH, RD_HEIGHT);
    if (layer != NULL) {
        SDL_SetTextureBlendMode(layer, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(layer, SDL_SCALEMODE_NEAREST);
    }
#endif
    set_scaling();
    return screen != NULL;
}

int renderer_gpu(void) {
    return gpu != 0;
}

int renderer_kind(void) {
    return gpu ? RENDERER_GPU : glr ? RENDERER_GL : RENDERER_SOFT;
}

/* the renderer closed, with what it holds */
static void close_renderer(void) {
#ifdef MVC2_SDL3
    SDL_Texture** own[] = { &times_tex, &screen, &gpu_screen, &layer, &color_texture };
    size_t i;
    for (i = 0; i < sizeof own / sizeof own[0]; i++) {
        if (*own[i] != NULL) {
            SDL_DestroyTexture(*own[i]);
            *own[i] = NULL;
        }
    }
    if (glr) {
        gl_close(renderer);
        glr = 0;
    }
    SDL_DestroyRenderer(renderer);
    renderer = NULL;
    if (gpu != NULL) {
        rd_gpu_quit();
        SDL_DestroyGPUDevice(gpu);
        gpu = NULL;
    }
#endif
}

#if defined(MVC2_SDL3) && defined(_WIN32)
/* Windows gives Vulkan and Direct3D no swapchain in a window that OpenGL has drawn in after one of theirs (access
   denied), so the renderer after OpenGL gets a new window, as SDL gives OpenGL itself: the same place, size and
   full screen */
static void window_again(void) {
    SDL_Window* old = window;
    SDL_Window* made;
    int kind = fullscreen_kind(), x, y, w, h;
    if (kind != FULL_OFF) {
        SDL_SetWindowFullscreen(old, false);
        SDL_SyncWindow(old);
    }
    SDL_GetWindowPosition(old, &x, &y);
    SDL_GetWindowSize(old, &w, &h);
    made = SDL_CreateWindow(SDL_GetWindowTitle(old), w, h, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIDDEN |
                                                               (SDL_GetWindowFlags(old) & SDL_WINDOW_MAXIMIZED));
    if (made != NULL) {
        SDL_SetWindowMinimumSize(made, RD_WIDTH / 2, RD_HEIGHT / 2);
        SDL_SetWindowPosition(made, x, y);
        SDL_DestroyWindow(old);
        window = made;
    }
    if (kind != FULL_OFF) {
        fullscreen_set(kind);
    }
    SDL_ShowWindow(window);
    SDL_SyncWindow(window);
}
#else
#define window_again()
#endif

int renderer_set(int want) {
#ifdef MVC2_SDL3
    int was_gl = glr;
    if (want == renderer_kind()) {
        return want;
    }
    read_frame();
    close_renderer();
    if (was_gl) {
        window_again();
    }
    if (!make_renderer(want)) {
        host_log("no renderer: %s", SDL_GetError());
    }
    frame_read = 1;     /* frame holds the last picture */
    return renderer_kind();
#else
    (void)want;
    return RENDERER_SOFT;
#endif
}

/* full screen: FULL_DESKTOP a window over the whole display at the desktop's mode, FULL_EXCLUSIVE a display mode of
   its own (SDL3's; SDL restores the desktop's when the window goes, loses the focus or is minimized); full_kind is
   the one Alt+Enter goes to */
static int full_kind = FULL_DESKTOP;

static int full_named(const char* v) {
    return v == NULL                                                       ? -1
           : strcmp(v, "off") == 0 || strcmp(v, "no") == 0                 ? FULL_OFF
           : strcmp(v, "desktop") == 0 || strcmp(v, "yes") == 0            ? FULL_DESKTOP
           : strcmp(v, "exclusive") == 0                                   ? FULL_EXCLUSIVE
                                                                           : -1;
}

int fullscreen_kind(void) {
    return !(SDL_GetWindowFlags(window) & FULLSCREEN) ? FULL_OFF
#ifdef MVC2_SDL3
           : SDL_GetWindowFullscreenMode(window) != NULL ? FULL_EXCLUSIVE
#endif
                                                         : FULL_DESKTOP;
}

#ifdef MVC2_SDL3
/* the exclusive mode: the desktop's size, at the most refreshes a frame of the game's 59.94 Hz that a whole number
   divides (240 or 120 Hz, nearest a multiple: 59.94 before 60), or at 60 alone with umvc2.cfg's refresh = 60; the
   desktop's own mode when none is */
static int exclusive_mode(SDL_DisplayMode* out) {
    SDL_DisplayID d = SDL_GetDisplayForWindow(window);
    const SDL_DisplayMode* desk = SDL_GetDesktopDisplayMode(d);
    const char* r = config_get("refresh");
    int only60 = r != NULL && strcmp(r, "60") == 0, n = 0, i, best_k = 0;
    float best_off = 1;
    SDL_DisplayMode** modes;
    if (desk == NULL) {
        return 0;
    }
    *out = *desk;
    modes = SDL_GetFullscreenDisplayModes(d, &n);
    for (i = 0; modes != NULL && i < n; i++) {
        const SDL_DisplayMode* m = modes[i];
        float k = m->refresh_rate / (float)(27000000.0 / (858.0 * 525.0));
        int whole = (int)(k + 0.5f);
        float off = fabsf(k - (float)whole) / (float)(whole > 0 ? whole : 1);
        if (m->w != desk->w || m->h != desk->h || whole < 1 || off > 0.005f || (only60 && whole != 1)) {
            continue;
        }
        if (whole > best_k || (whole == best_k && off < best_off)) {
            *out = *m, best_k = whole, best_off = off;
        }
    }
    SDL_free(modes);
    return 1;
}
#endif

static const char* const full_names[] = { "off", "desktop", "exclusive" };

/* kind (FULL_OFF, _DESKTOP or _EXCLUSIVE), kept in umvc2.cfg unless a test run's: fullscreen the state, and
   fullscreen_kind the kind last asked for, which Alt+Enter goes to from a window, at the next start too */
void fullscreen_set(int kind) {
    int asked = kind;
#ifdef MVC2_SDL3
    SDL_DisplayMode m;
    if (kind == FULL_EXCLUSIVE && strcmp(SDL_GetCurrentVideoDriver(), "wayland") == 0) {
        host_log("fullscreen: Wayland has no exclusive mode; the desktop's");
        kind = FULL_DESKTOP;
    }
    if (kind == FULL_EXCLUSIVE && exclusive_mode(&m)) {
        if (!SDL_SetWindowFullscreenMode(window, &m)) {
            host_log("fullscreen: no exclusive mode (%s); the desktop's", SDL_GetError());
            kind = FULL_DESKTOP;
        } else {
            host_log("fullscreen: exclusive, %d by %d at %.2f Hz", m.w, m.h, m.refresh_rate);
        }
    }
    if (kind != FULL_EXCLUSIVE) {
        SDL_SetWindowFullscreenMode(window, NULL);
    }
    SDL_SetWindowFullscreen(window, kind != FULL_OFF);
#else
    SDL_SetWindowFullscreen(window, kind != FULL_OFF ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
#endif
    full_kind = asked != FULL_OFF ? asked : full_kind;
#ifdef MVC2_SDL3
    sync_judge();
#endif
    if (keep_settings) {
        const char* was = config_get("fullscreen_kind");
        config_set("fullscreen", full_names[asked]);     /* as asked: exclusive again where it can be */
        if (asked != FULL_OFF && (was == NULL || strcmp(was, full_names[asked]) != 0)) {
            config_set("fullscreen_kind", full_names[asked]);
        }
    }
}

/* the desktop's mode back however the game ends: at exit, and (where the system doesn't, as X11) on a crash */
static void full_restore(void) {
    if (window != NULL && SDL_WasInit(SDL_INIT_VIDEO) && (SDL_GetWindowFlags(window) & FULLSCREEN)) {
        SDL_SetWindowFullscreen(window, 0);
    }
}

#ifndef _WIN32
#include <signal.h>
static void full_crash(int sig) {
    diag_fatal(sig);
    full_restore();
    signal(sig, SIG_DFL);
    raise(sig);
}
#endif

/* SDL's own messages, into the log */
static void sdl_said(void* data, int category, SDL_LogPriority priority, const char* message) {
    (void)data, (void)category, (void)priority;
    host_log("SDL: %s", message);
}

/* sizes in pixels, so a whole multiple stays sharp at any display scaling */
static int open_window(void) {
    const char* size = config_get("window");
    const char* full = config_get("fullscreen");
    const char* scale = config_get("scale");
    const char* r;
    int w, h, i, kind, launcher_full = 0;
    keep_settings = getenv("MVC2_FRAMES") == NULL;
    if (!keep_settings) {
        full = NULL;
    } else if (full == NULL && getenv("GAMESCOPE_WAYLAND_DISPLAY") != NULL) {
        /* Steam's Game Mode scales a window up to the screen: full screen unless umvc2.cfg says */
        full = "desktop";
    } else if (full == NULL && getenv("RECOMPLAUNCHER_MODE") != NULL &&
               strcmp(getenv("RECOMPLAUNCHER_MODE"), "bigpicture") == 0) {
        full = "desktop";   /* RecompLauncher's big picture mode: the same, for this run alone */
        launcher_full = 1;
        host_log("fullscreen: the desktop's, for RecompLauncher's big picture mode");
    }
    full = getenv("MVC2_FULLSCREEN") != NULL ? getenv("MVC2_FULLSCREEN") : full;
    kind = full_named(full) < 0 ? FULL_OFF : full_named(full);
    full_kind = full_named(config_get("fullscreen_kind")) > FULL_OFF ? full_named(config_get("fullscreen_kind"))
                                                                     : full_kind;
    if (size == NULL || sscanf(size, "%dx%d", &w, &h) != 2) {
        first_size(&w, &h);
    }
    w = w < RD_WIDTH / 2 ? RD_WIDTH / 2 : w;
    h = h < RD_HEIGHT / 2 ? RD_HEIGHT / 2 : h;
#ifdef MVC2_SDL3
    /* hidden until full screen is set, so a window doesn't show first */
    window = SDL_CreateWindow(game_title(), w, h, SDL_WINDOW_RESIZABLE | (kind != FULL_OFF ? SDL_WINDOW_HIDDEN : 0));
    if (window == NULL) {
        return 0;
    }
    SDL_SetWindowMinimumSize(window, RD_WIDTH / 2, RD_HEIGHT / 2);
    if (kind != FULL_OFF) {
        int keep = keep_settings;
        keep_settings = keep && !launcher_full;     /* not written into umvc2.cfg */
        fullscreen_set(kind);
        keep_settings = keep;
        SDL_ShowWindow(window);
        SDL_SyncWindow(window);
    }
#else
    (void)launcher_full;
    window = SDL_CreateWindow(game_title(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h,
                              SDL_WINDOW_RESIZABLE | (kind != FULL_OFF ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0));
    if (window == NULL) {
        return 0;
    }
    SDL_SetWindowMinimumSize(window, RD_WIDTH / 2, RD_HEIGHT / 2);
#endif
    full_kind = kind != FULL_OFF ? kind : full_kind;
    atexit(full_restore);
#ifndef _WIN32
    signal(SIGSEGV, full_crash);
    signal(SIGABRT, full_crash);
    signal(SIGBUS, full_crash);     /* not SIGFPE: that is host_divzero_install's, a division by zero giving 0 */
#endif
    for (i = 0; i < 2; i++) {
        if (scale != NULL && strcmp(scale, scalings[i]) == 0) {
            scaling = i, scale_given = 1;
        }
    }
    /* the GPU (or OpenGL) unless umvc2.cfg says soft or gl; a test run draws by rd_soft.c's rules unless it says gpu
       or gl */
    r = config_get("renderer");
    return make_renderer(r == NULL ? (test_run ? RENDERER_SOFT : RENDERER_GPU)
                         : strcmp(r, "soft") == 0 ? RENDERER_SOFT
                         : strcmp(r, "gl") == 0   ? RENDERER_GL
                                                  : RENDERER_GPU);
}

/* the Options' SCALING row, as F10 turns it */
const char* scaling_name(void) {
    return scalings[scaling];
}

void scaling_turn(int way) {
    (void)way;
    scaling = !scaling;
    scale_given = 1;
    set_scaling();
    if (keep_settings) {
        config_set("scale", scalings[scaling]);
    }
}

/* 1 when the window took the event */
static int window_key(const SDL_Event* e) {
    if (window_resized(e)) {
        set_scaling();
#ifdef MVC2_SDL3
        if (e->type == SDL_EVENT_WINDOW_ENTER_FULLSCREEN || e->type == SDL_EVENT_WINDOW_LEAVE_FULLSCREEN) {
            sync_judge();
        }
#endif
        return 0;
    }
#ifdef MVC2_SDL3
    if (e->type == SDL_EVENT_WINDOW_DISPLAY_CHANGED || e->type == SDL_EVENT_DISPLAY_CURRENT_MODE_CHANGED) {
        vsync_trial = VSYNC_TRUSTED;   /* another display, or another mode: judged again */
        set_vsync();
        return 0;
    }
#endif
    if (e->type != SDL_EVENT_KEY_DOWN || e->key.repeat) {
        return 0;
    }
    if (host_opt_capture() || ((key_sym(e) == SDLK_F3 || key_sym(e) == SDLK_F10 || key_sym(e) == SDLK_F11) &&
                               key_bound(key_scancode(e)))) {
        return 0;
    }
    if (key_sym(e) == SDLK_F11 || (key_sym(e) == SDLK_RETURN && key_alt(e))) {
        fullscreen_set(fullscreen_kind() == FULL_OFF ? full_kind : FULL_OFF);
        return 1;
    }
    if (key_sym(e) == SDLK_F3) {
        times_on = !times_on;
        times_start = 0;
        return 1;
    }
    if (key_sym(e) == SDLK_F10) {
        scaling_turn(1);
        return 1;
    }
    return 0;
}

static void save_window(void) {
    char size[32];
    const char* was = config_get("window");
    int w, h;
    if (!keep_settings || (SDL_GetWindowFlags(window) & (FULLSCREEN | SDL_WINDOW_MAXIMIZED))) {
        return;
    }
    SDL_GetWindowSize(window, &w, &h);
    snprintf(size, sizeof size, "%dx%d", w, h);
    if (was == NULL || strcmp(was, size) != 0) {
        config_set("window", size);
    }
}

/* the join question's screen or the pause's (draw), over the frame the game stopped on: with the GPU, as a layer over its own frame
   as it was shown, so that stays sharp; else over the frame read back at 640 by 480. clear: the layer where draw
   darkened it to black (its alpha: how much of the frame is hidden) */
static void present_over(void (*draw)(uint32_t* frame, int w, int h), uint32_t clear) {
    static uint32_t shown[RD_WIDTH * RD_HEIGHT];
#ifdef MVC2_SDL3
    if (gpu && gpu_screen != NULL && layer != NULL) {
        int i;
        memset(shown, 0, sizeof shown);
        draw(shown, RD_WIDTH, RD_HEIGHT);
        for (i = 0; i < RD_WIDTH * RD_HEIGHT; i++) {
            shown[i] = shown[i] == 0xFF000000u ? clear : shown[i];
        }
        SDL_UpdateTexture(layer, NULL, shown, RD_WIDTH * 4);
        show_over(gpu_screen, layer);
        return;
    }
#endif
    read_frame();
    memcpy(shown, frame, sizeof shown);
    draw(shown, RD_WIDTH, RD_HEIGHT);
    SDL_UpdateTexture(screen, NULL, shown, RD_WIDTH * 4);
    show(screen);
}

static void present_menu(void) {
    present_over(menu_draw, 0xF0000000u);     /* a sixteenth shows, as menu_draw darkens it */
}

static void present_paused(void) {
    present_over(menu_paused, 0xC0000000u);   /* a quarter shows */
}

/* broken at spaces into lines of cols characters; the y below it */
static int draw_wrapped(int x, int y, int cols, const char* text, uint32_t color) {
    char line[128];
    while (*text != 0) {
        int n = (int)strcspn(text, "\n"), cut = n;
        if (n > cols) {
            for (cut = cols; cut > 0 && text[cut] != ' '; cut--) {
            }
            cut = cut > 0 ? cut : cols;
        }
        snprintf(line, sizeof line, "%.*s", cut, text);
        menu_text(frame, RD_WIDTH, RD_HEIGHT, x, y, line, color, 1);
        y += 12;
        text += cut;
        text += *text == ' ' || *text == '\n';
    }
    return y;
}

/* a front end's own screen (netplay's), RD_GAME_W by RD_HEIGHT: in the middle of the canvas, black at the sides */
void page_show(const uint32_t* pixels) {
    static uint32_t canvas[RD_WIDTH * RD_HEIGHT];
    int y;
    for (y = 0; y < RD_HEIGHT; y++) {
        memcpy(canvas + y * RD_WIDTH + RD_X0, pixels + y * RD_GAME_W, RD_GAME_W * 4);
    }
    next_at = 0;        /* a page redrawn after a pause is a frame in time, not a late one to skip: the code came and the page never showed it */
    SDL_UpdateTexture(screen, NULL, canvas, RD_WIDTH * 4);
    show(screen);
}

/* the same for a whole canvas picture, RD_WIDTH by RD_HEIGHT (lobby_kit.c's pages): as the menu's own frames are shown */
void page_show_wide(const uint32_t* canvas) {
    next_at = 0;        /* a page redrawn after a pause is a frame in time, not a late one to skip */
    SDL_UpdateTexture(screen, NULL, canvas, RD_WIDTH * 4);
    show(screen);
}

int page_window_event(const SDL_Event* e) {
    return window_key(e);
}

/* the window, for the first start's screens (setup_screen.c) before the game's start */
int page_window_open(void) {
    if (window == NULL && !open_window()) {
        return 0;
    }
    SDL_SetWindowTitle(window, game_title());
    return 1;
}

/* Direct mounts can fail before Disc Setup. Use the same actions and glyphs here. */
static int missing_screen(int argc, char** argv) {
    if (pick_message()[0] == 0 || getenv("MVC2_FRAMES") != NULL) {
        return 0;
    }
    if (!open_window()) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, game_title(), pick_message(), NULL);
        return 0;
    }
    SDL_SetWindowTitle(window, game_title());
    for (;;) {
        SDL_Event e;
        ActionHint hints[MAX_ACTION_HINTS] = {0};
        int i, y, pl = input_last_player();
        for (i = 0; i < RD_WIDTH * RD_HEIGHT; i++) {
            frame[i] = 0xFF101830u;
        }
        y = draw_wrapped(16, 16, 100, "ULTIMATE MARVEL VS. CAPCOM 2", 0xFFFFE040u);
        draw_wrapped(16, y + 12, 100, pick_message(), 0xFFFFFFFFu);
        int n = input_hint(&hints[0], pl, ACT_CONFIRM, "LOOK AGAIN");
        if (!n) n = input_hint(&hints[0], pl, ACT_READY, "LOOK AGAIN");
        input_hint(&hints[n], pl, ACT_BACK, "QUIT");
        setup_draw_hints(frame, RD_WIDTH / 2, RD_HEIGHT - 40, hints);
        SDL_UpdateTexture(screen, NULL, frame, RD_WIDTH * 4);
        show(screen);
        diag_turn();
        while (SDL_PollEvent(&e)) {
            input_event(&e);
            if (window_key(&e)) {
                continue;
            }
            if (e.type == SDL_EVENT_QUIT || input_event_action(&e, ACT_BACK)) {
                return 0;
            }
            if (input_event_action(&e, ACT_CONFIRM) || input_event_action(&e, ACT_READY)) {
                if (pick_game(argc, argv)) {
                    SDL_SetWindowTitle(window, game_title());
                    return 1;
                }
                if (pick_message()[0] == 0) {
                    return 0;
                }
            }
        }
    }
}

void* host_try_malloc(size_t bytes) {
    return malloc(bytes);
}

void* host_try_calloc(size_t n, size_t size) {
    return calloc(n, size);
}

/* why the game stops: on stderr, and in a box where nobody would read that */
static void stop_box(const char* text) {
    host_log("%s", text);
    if (!console_read && !test_run) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, game_title(), text, window);
    }
}

/* a start that failed, unless the player was already told why */
static void not_started(void) {
    if (pick_why() == PICK_BAD_DISC) {
        return;
    }
    stop_box(console_read || test_run ? "The game could not start."
                                      : "The game could not start. With console = yes in umvc2.cfg, the console says why.");
}

void host_out_of_memory(const char* what, size_t bytes) {
    char text[200];
    snprintf(text, sizeof text, "Out of memory: %s of %lu bytes failed.", what, (unsigned long)bytes);
    host_log("stopped: %s", text);
    sdl_save_flush();
    if (getenv("MVC2_FRAMES") == NULL) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, game_title(), text, NULL);
    }
    exit(1);
}

static int flush_profile(void) {
    int ok = sdl_save_flush();
    if (!dc_vmu_flush())
        ok = 0;
    if (!config_flush())
        ok = 0;
    if (!ok)
        host_log("Save failed. There are unsaved changes.");
    return ok;
}

/* Pause local play while asking. Nothing in this loop runs a game frame, so
   retrying a write cannot buy an item or settle an award a second time. */
static int recover_profile(int leaving, int* quit) {
    SDL_Event e;
    host_log("Save failed. Unsaved changes remain in memory.");
    if (test_run)
        return SAVE_BACK;
    menu_save_begin(leaving);
    for (;;) {
        diag_idle();
        sdl_audio_turn(1);
        present_over(menu_save_draw, 0xE0000000u);
        while (SDL_PollEvent(&e)) {
            sdl_audio_event(&e);
            input_event(&e);
            if (window_key(&e))
                continue;
            if (e.type == SDL_EVENT_QUIT) {
                menu_save_begin(1);
                leaving = 1;
                *quit = 1;
                continue;
            }
            int answer = menu_save_event(&e);
            if (answer == SAVE_WAIT)
                continue;
            if (answer == SAVE_RETRY && !flush_profile()) {
                menu_save_begin(leaving);
                break;
            }
            if (answer == SAVE_BACK)
                *quit = 0;
            return answer;
        }
        SDL_Delay(12);
    }
}

int main(int argc, char** argv) {
    int quit = 0;
    int saved = 0, discard = 0;
    long frames_left = getenv("MVC2_FRAMES") ? atol(getenv("MVC2_FRAMES")) : -1;

#ifdef _WIN32
    no_disk_boxes();
#endif
    if (argc == 2 && strcmp(argv[1], "--version") == 0) {
#ifdef _WIN32
        console_start();
#endif
        puts("umvc2 " UMVC2_VERSION);
        return 0;
    }

    {
        /* --prepare: the discs' files into the data folder, no window and nothing else */
        int code = host_prepare(argc, argv);
        if (code >= 0) {
            return code;
        }
    }
    update_init(argc, argv);
#ifdef MVC2_NETPLAY
    net_ui = net_args(&argc, argv) && frames_left < 0;
    net_fixed = getenv("MVC2_NET_FIXED") != NULL ? atoi(getenv("MVC2_NET_FIXED")) : 0;
    if (getenv("MVC2_NET_STALL") != NULL) {
        sscanf(getenv("MVC2_NET_STALL"), "%d,%d", &stall_every, &stall_ms);
    }
#endif
    test_run = frames_left >= 0;
#ifdef _WIN32
    console_read = console_start();
#endif
    config_read();
    if (!test_run && !config_log_off()) {
        /* the last run's log, umvc2.log beside the game, and the one before it (log = off: neither written) */
        char old[1100];
        snprintf(old, sizeof old, "%s", host_save_path("umvc2.old.log"));
        remove(old);
        rename(host_save_path("umvc2.log"), old);
        host_log_file = fopen(host_save_path("umvc2.log"), "w");
    }
    {
        time_t now = time(NULL);
        char when[40];
        strftime(when, sizeof when, "%Y-%m-%d %H:%M:%S", localtime(&now));
        host_log("log: %s started %s", argv[0], when);
    }
    diag_start();
    hunting = test_run && hunt_init(0);

    if (!naomi_map_ram()) {
        char text[100];
        snprintf(text, sizeof text, "Could not map the game's main RAM at %08X.", NAOMI_RAM_BASE);
        stop_box(text);
        return 1;
    }
    host_divzero_install();
    SDL_SetLogOutputFunction(sdl_said, NULL);
#ifdef MVC2_SDL3
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | (test_run ? 0 : SDL_INIT_GAMEPAD))) {
#else
    SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | (test_run ? 0 : SDL_INIT_GAMECONTROLLER)) != 0) {
#endif
        char text[300];
        snprintf(text, sizeof text, "SDL_Init: %s", SDL_GetError());
        stop_box(text);
        return 1;
    }
#ifdef _WIN32
    config_read();
    if (config_get("console") != NULL && strcmp(config_get("console"), "yes") == 0) {
        console_open();     /* closed with the game: a stop still shows its box */
    }
#endif
    /* Both the legacy missing-disc page and Disc Setup need saved bindings. */
    input_init();
    if (!pick_game(argc, argv) && pick_why() != PICK_SETUP && !missing_screen(argc, argv)) {
        return setup_launcher() ? LAUNCHER_MISSING_DISC : 1;
    }
    if (!setup_screen_run(argc, argv)) {
        return setup_launcher() ? LAUNCHER_MISSING_DISC : 1;
    }
    rd_quality(config_get("render"));   /* MVC2_RDQUALITY overrides it */
    pace_init();
#ifdef MVC2_SDL3
    view_settings();
#endif
#ifdef MVC2_SDL3
    /* The scripted Versus route still goes through the controller gate. */
    if (test_run && getenv("MVC2_TEST_PADS") && atoi(getenv("MVC2_TEST_PADS")) == 2) {
        SDL_VirtualJoystickDesc pad;
        SDL_INIT_INTERFACE(&pad);
        pad.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        pad.name = "MVC2 scripted pad";
        pad.nbuttons = SDL_GAMEPAD_BUTTON_DPAD_RIGHT + 1;
        pad.button_mask = (1u << pad.nbuttons) - 1u;
        if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD) ||
            !SDL_AttachVirtualJoystick(&pad) || !SDL_AttachVirtualJoystick(&pad)) {
            host_log("test pads: %s", SDL_GetError());
            return 1;
        }
    }
#endif
    if (window == NULL && !open_window()) {
        char text[300];
        snprintf(text, sizeof text, "No window: %s", SDL_GetError());
        stop_box(text);
        return 1;
    }
    update_window_ready();
#ifdef MVC2_STAGE_DEBUG
    skip_to = getenv("MVC2_SKIPTO") != NULL && !test_run ? (unsigned)atoi(getenv("MVC2_SKIPTO")) : 0;
#endif
    if ((frames_left < 0 && skip_to == 0) || getenv("MVC2_FL_AUDIO")) {
        sdl_audio_open();
    }
    host_keep_start();
    rd_begin_frame();
    state_test_on();
#ifdef MVC2_NETPLAY
    if (!net_connect(window, net_ui)) {
        if (update_restart_requested()) {
            update_leave();
            net_close();
            diag_stop();
            sdl_audio_close();
            if (gpu || glr) close_renderer();
            SDL_Quit();
            update_shutdown(1);
            return 1;
        }
        update_leave();
        if (!net_ui || net_quit_asked()) {
            return 1;
        }
        net_relaunch(NULL, NULL);   /* given up, or refused: back to the game */
        if (gpu || glr) {
            close_renderer();
        }
        SDL_Quit();
        net_relaunch_go(argv);
        return 0;
    }
    if (net_on()) update_leave();
#endif
    /* Stage mods are found only once netplay is settled (a config's net_host or net_join starts it in net_connect): the
       stage count feeds the game's random rolls, so a session never has any (stage_mods.c). */
#ifdef MVC2_DC
    if (host_opt_on()) host_stage_scan(host_save_path("mods/stages"));
    if (host_opt_on()) {
        char fighters[1024];
        snprintf(fighters, sizeof fighters, "%s", host_save_path("mods/fighters"));
        host_fighter_scan(host_save_path("mods/stages"), fighters);
    }
#endif
#ifdef MVC2_STAGE_DEBUG
    review_init();    /* after the scan: it counts the stages */
#endif
#ifdef MVC2_DC
    if (host_opt_on() && !color_store_load(host_save_path("umvc2_colors.json")))
        host_log("colors: cannot read umvc2_colors.json, using original colors");
    atexit(color_store_reset);
    atexit(host_editor_close);
#endif
#if defined(MVC2_DC) && (defined(__linux__) || defined(_WIN32))
    stage_music_init(host_save_path("mods/music"));
    atexit(stage_music_finish);
#endif
    if (!start_game()) {
        not_started();
        return 1;
    }
#ifdef MVC2_DC
    host_fighter_prepare_art();   /* the disc is mounted now */
#endif
#ifdef MVC2_NETPLAY
    if (net_link()[0] != 0 && !test_run) {
        menu_open_join(net_link());     /* a mvc2://join/CODE link: the player chooses to join */
    }
#endif
#ifdef MVC2_OSC
    osc_init();
#endif
    config_defer(1);
    for (;;) {
        SDL_Event e;
        if (discard)
            break;
        if (quit) {
            save_window();
            saved = flush_profile();
            if (!saved && !test_run) {
                int response = recover_profile(1, &quit);
                if (response == SAVE_BACK) {
                    quit = 0;
                    update_keep_playing();
                    continue;
                }
                saved = response == SAVE_RETRY;
                discard = response == SAVE_DISCARD;
            }
            break;
        }
        diag_at(DIAG_SAVE);
        int card_ok = dc_vmu_tick();
        int settings_ok = config_tick();
        if ((!card_ok || !settings_ok) && host_opt_on()) {
            discard = recover_profile(0, &quit) == SAVE_DISCARD;
            continue;
        }
        diag_turn();
        diag_at(DIAG_EVENTS);
        int update_modal = 0;
        if (host_opt_on() && update_scene() != UPDATE_SCENE_PLAY && !skip_to) {
            update_modal = update_turn(update_scene() == UPDATE_SCENE_FRONT && !menu_active() &&
                                       !paused && !host_opt_capture());
        } else {
            update_leave();
        }
        if (diag_turns == 600 && getenv("MVC2_DIAG_TEST") != NULL) {
            /* the log's crash and stall notes, tried: crash or stall */
            if (strcmp(getenv("MVC2_DIAG_TEST"), "crash") == 0) {
                volatile int* volatile nowhere = NULL;
                *nowhere = 1;
            } else {
                SDL_Delay(7000);
            }
        }
        while (SDL_PollEvent(&e)) {
            if (test_run) {
#ifdef MVC2_SDL3
                if (e.type == SDL_EVENT_GAMEPAD_ADDED && SDL_IsJoystickVirtual(e.gdevice.which))
                    input_event(&e);
#endif
                quit |= e.type == SDL_EVENT_QUIT;
                continue;
            }
#ifdef MVC2_STAGE_DEBUG
            if (review_event(&e)) {
                continue;
            }
#endif
            sdl_audio_event(&e);
            input_event(&e);
            if (window_key(&e)) {
                continue;
            }
            if (update_modal && update_event(&e)) {
                continue;
            }
#ifdef MVC2_DC
            /* Escape is a remappable Back action during team selection. */
            if (e.type == SDL_EVENT_KEY_DOWN && key_sym(&e) == SDLK_ESCAPE &&
                !menu_active() && (host_editor_active() || host_color_pending() ||
                                   team_selecting(session_selection()) || session_rematch()->active))
                continue;
#endif
            if (!menu_active() && !host_opt_capture() && pause_key(&e)) {
                pause_ask();
                continue;
            }
#ifdef MVC2_NETPLAY
            if (!net_on() && menu_event(&e)) {
#else
            if (menu_event(&e)) {
#endif
                continue;
            }
            if (e.type == SDL_EVENT_QUIT || (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat && key_sym(&e) == SDLK_ESCAPE)) {
#ifdef MVC2_NETPLAY
                if (e.type != SDL_EVENT_QUIT && net_ui && net_play()) {
                    net_relaunch(NULL, NULL);   /* leaves the session for the game */
                }
#endif
                quit = 1;
            }
        }
#ifdef MVC2_STAGE_DEBUG
#ifdef MVC2_SDL3
        review_synth();
#endif
        if (review_next >= 0) {
            quit = 1;
        }
#endif
        switch (menu_take_ask()) {
        case MENU_ASK_RESTART:
            restart_req = 1;
            paused = 0;
            break;
        }
        quit |= update_restart_requested();
        if (quit)
            continue;
        if (pause_req) {
            pause_req = 0;
            pause_ask();
        }
        if (paused && test_run && ++pause_turns > (getenv("MVC2_PAUSE_TURNS") ? atoi(getenv("MVC2_PAUSE_TURNS")) : 60)) {
            pause_ask();
        }
        sdl_audio_turn(menu_active() || paused || update_modal);
        if (menu_active() || paused || update_modal) {
            diag_idle();
        }
        if (update_modal) {
            present_over(update_draw, 0xc0000000u);
            continue;
        }
        if (menu_active()) {
            present_menu();
            continue;
        }
        if (paused) {
            present_paused();
            continue;
        }
        read_input();
#ifdef MVC2_STAGE_DEBUG
        if (skip_to > 0 && presented == skip_to) {
            static int heard;
            if (!heard) {
                heard = 1;
                sdl_audio_open();
            }
        }
#endif
        if (restart_req) {
            restart_req = 0;
            if (!flush_profile()) {
                int response = recover_profile(1, &quit);
                discard = response == SAVE_DISCARD;
                if (response != SAVE_RETRY || quit)
                    continue;
            }
#ifdef MVC2_DC
            host_editor_close();
            host_color_select_start(0);
#endif
            gpu_restart(1);
            if ((host_restart(), !start_game())) {
                not_started();
                quit = 1;
                continue;
            }
            gpu_restart(0);
            diag_idle();
            rd_quality(config_get("render"));   /* reset by the restart */
            SDL_SetWindowTitle(window, game_title());
            rd_begin_frame();
        }
#ifdef MVC2_NETPLAY
        if (net_on()) {
            int shown;
            double waited;
            diag_at(DIAG_NETPLAY);
            if (net_fixed) {
                double s = net_step();
                s = holds_only() && s < 0 ? 0 : s;
                net_debt = s != 0 ? net_debt + s : 0;
            }
            if (net_fixed && net_debt >= 1) {
                net_debt -= 1;
                net_held++;
                pace();     /* a frame left out, as a front at a fixed rate does */
                net_keep_presses(&input);
                continue;
            }
            if (net_fixed && net_debt <= -1) {
                net_debt += 1;
                net_extra++;
                pace_skip = 1;  /* and one more run, not shown */
                if (net_frame(&input, test_run)) {
                    sdl_audio_frame();
                }
                pace_skip = 0;
            }
            if (stall_every > 0 && ++net_frames % stall_every == 0) {
                SDL_Delay((Uint32)stall_ms);
            }
            waited = (double)SDL_GetPerformanceCounter();
            shown = net_frame(&input, test_run);
            if (shown) {
                sdl_audio_frame();
            } else {
                /* waiting on the other side: the schedule stays, so that the frames the wait cost are made up,
                   unless the wait is a held frame */
                if (holds_only() || net_wait_holds()) {
                    pace();
                } else {
                    net_poll();
                    SDL_Delay(1);
                    /* but not when this side is ahead: it can't make the wait up, and would leave its frames
                       unshown till net_pace closed the gap (at a session's start, seconds) */
                    if (next_at != 0 && net_wait_free()) {
                        next_at += (double)SDL_GetPerformanceCounter() - waited;
                    }
                }
            }
            pace_slow = net_fixed ? 0 : net_pace();
            if (net_over()) {
                if (!test_run) {
                    net_said(net_over_text(), net_ui);
                    if (net_ui && !net_quit_asked()) {
                        net_relaunch(NULL, NULL);
                    }
                }
                quit = 1;
            }
            if (!shown) {
                continue;
            }
        } else
#endif
        {
            Uint64 start = SDL_GetPerformanceCounter(), presenting = present_ticks;
            state_test_before(&input, hunt_poked);
            hunt_poked = 0;
            diag_at(DIAG_GAME);
            naomi_run_frame();
            diag_at(DIAG_SOUND);
            sdl_audio_frame();
            state_test_after(&input);
            game_ticks += SDL_GetPerformanceCounter() - start - (present_ticks - presenting);
            if (getenv("MVC2_FRAMELOG")) {
                static FILE* f;
                static uint32_t last_hash;
                double ms = 1000.0 / (double)SDL_GetPerformanceFrequency();
                if (f == NULL) {
                    f = fopen(getenv("MVC2_FRAMELOG"), "w");
                    fprintf(f, "frame game_ms draw_ms gd_ms gd_kb sync req open tex_calls conv conv_ms same hash wall_ms gl_up gl_kb\n");
                }
                fprintf(f, "%u %.3f %.3f %.3f %u %u %u %u %u %u %.3f %d %08X %.3f %d %u\n", presented,
                        (double)(SDL_GetPerformanceCounter() - start - (present_ticks - presenting)) * ms,
                        (double)fl_draw * ms, fl.gd_ns / 1e6, fl.gd_bytes >> 10, fl.gd_sync, fl.gd_req, fl.gd_open,
                        fl.tex_calls, fl.tex_conv, fl.conv_ns / 1e6, fl_hash == last_hash, fl_hash, (double)SDL_GetPerformanceCounter() * ms,
                        gl_uploads(), gl_upload_kb());
                last_hash = fl_hash;
                memset(&fl, 0, sizeof fl);
            }
        }
#ifdef MVC2_OSC
        osc_update();
#endif
        if ((frames_left > 0 && --frames_left == 0) || hunt_done) {
            quit = 1;
        }
    }
#ifdef MVC2_OSC
    osc_close();
#endif
#ifdef MVC2_NETPLAY
    net_report();
    if (net_fixed) {
        host_log("netplay: %d frames left out and %d run extra to keep in step (MVC2_NET_FIXED)", net_held, net_extra);
    }
#endif
    diag_at(DIAG_EXIT);
    host_log("exit: asked for, after %u frames shown", presented);
    diag_stop();
    if (nl_tex_collisions > 5) {
        host_log("tex: %u sources with one hash in all, told apart by their bytes", nl_tex_collisions);
    }
    state_test_report();
#if defined(MVC2_DC) && (defined(__linux__) || defined(_WIN32))
    stage_music_finish();
#endif
    snd_close();
    sdl_audio_close();
    host_stub_report();
    update_leave();
    if (gpu || glr) {
        close_renderer();
    }
    SDL_Quit();
    update_shutdown(saved);
#ifdef MVC2_STAGE_DEBUG
    if (review_next >= 0 && saved) {
        review_exec(argv);
    }
#endif
#ifdef MVC2_NETPLAY
    if (saved)
        net_relaunch_go(argv);
#endif
    return saved || discard ? 0 : 1;
}
