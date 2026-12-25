/*
 * options_host.c  The port's options inside the game's OPTION MODE: CONTROLS (each player's keys and buttons), VIDEO and
 * SOUND as rows of data, and the NETWORK page the main menu opens, what changing each does, and the
 * two things the host reads for itself while they last: a key or button to bind, a code to type. See options_host.h.
 */

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sdl_front.h"

#include "naomi_host.h"
#include "rd.h"
#include "input_sdl.h"
#include "menu_sdl.h"
#include "options_host.h"
#include "port_menu.h"
#include "music_menu.h"
#include "update_check.h"
#include "snd.h"
#include "stage_audio.h"
#ifdef MVC2_SDL3
#define key_mods(e) ((e)->key.mod)
#else
#define key_mods(e) ((e)->key.keysym.mod)
#define SDL_KMOD_CTRL KMOD_CTRL
#define SDLK_V SDLK_v
#endif
#ifdef MVC2_NETPLAY
#include "net_play.h"
#include "net_code.h"
#include "netmenu_sdl.h"
#include "lobby_kit.h"
#endif

/* ---- what the rows change ---- */

/* the page numbers the game side (src/dc/dm0c_host.c) counts by */
_Static_assert((int)OPT_NETWORK == (int)HOST_PAGE_NETWORK && (int)OPT_BIND1 == (int)HOST_PAGE_BIND1, "page numbers");

/* unlock= as umvc2.cfg has it */
static int unlock_saved(void) {
    const char* v = config_get("unlock");
    return v != NULL && strcmp(v, "all") == 0;
}

static const char* const pictures[] = { "exact", "fast", "lite+fast", "fast+half" };
enum { PICTURES = sizeof pictures / sizeof pictures[0] };

static const char* picture(void) {
    return config_get("render") != NULL ? config_get("render") : "exact";
}

/* the GPU's: its resolution and aa */
static const struct {
    const char *name, *resolution, *aa;
} gpu_pictures[] = {
    { "auto", "auto", "1" }, { "auto, aa 2x", "auto", "2" }, { "auto, aa 3x", "auto", "3" }, { "auto, aa 4x", "auto", "4" },
    { "4.2x", "4.2", "1" }, { "1x, the arcade's", "1", "1" },
};
enum { GPU_PICTURES = sizeof gpu_pictures / sizeof gpu_pictures[0] };

static int gpu_picture(void) {
    const char* r = config_get("resolution") != NULL ? config_get("resolution") : "auto";
    const char* a = config_get("aa") != NULL ? config_get("aa") : "1";
    int i;
    for (i = 0; i < GPU_PICTURES; i++) {
        if (strcmp(r, gpu_pictures[i].resolution) == 0 && strcmp(a, gpu_pictures[i].aa) == 0) {
            return i;
        }
    }
    return -1;
}

/* texel's choices take its grid too */
static const char* const sprite_modes[] = { "sharp", "texel", "texel, own grids", "smooth", "pixel", "arcade" };
enum { SPRITE_MODES = sizeof sprite_modes / sizeof sprite_modes[0], OBJECT_GRID = 2 };

static int sprites(void) {
    const char* s = config_get("sprites") != NULL ? config_get("sprites") : "sharp";
    const char* g = config_get("texel_grid");
    int i;
    for (i = 0; i < SPRITE_MODES; i++) {
        if (strcmp(s, sprite_modes[i]) == 0) {
            return i == 1 && g != NULL && strcmp(g, "object") == 0 ? OBJECT_GRID : i;
        }
    }
    return 0;
}

static void change_sprites(int way) {
    int now = (sprites() + way + SPRITE_MODES) % SPRITE_MODES;
    config_set("sprites", now == OBJECT_GRID ? "texel" : sprite_modes[now]);
    config_set("texel_grid", now == OBJECT_GRID ? "object" : "shared");
#ifdef MVC2_SDL3
    view_settings();
#endif
}

static const char* const hud_modes[] = { "arcade", "smooth", "sharp" };
enum { HUD_MODES = sizeof hud_modes / sizeof hud_modes[0] };

static const char* hud(void) {
    return config_get("hud") != NULL ? config_get("hud") : "arcade";
}

static void change_hud(int way) {
    int i, now = 0;
    for (i = 0; i < HUD_MODES; i++) {
        if (strcmp(hud(), hud_modes[i]) == 0) {
            now = i;
        }
    }
    config_set("hud", hud_modes[(now + way + HUD_MODES) % HUD_MODES]);
#ifdef MVC2_SDL3
    view_settings();
#endif
}

static void change_picture(int way) {
    int i, now = -1;
#ifdef MVC2_SDL3
    if (renderer_kind() != RENDERER_SOFT) {
        now = gpu_picture();
        now = now < 0 ? 0 : (now + way + GPU_PICTURES) % GPU_PICTURES;
        config_set("resolution", gpu_pictures[now].resolution);
        config_set("aa", gpu_pictures[now].aa);
        view_settings();
        return;
    }
#endif
    for (i = 0; i < PICTURES; i++) {
        if (strcmp(picture(), pictures[i]) == 0) {
            now = i;
        }
    }
    now = now < 0 ? 0 : (now + way + PICTURES) % PICTURES;
    config_set("render", pictures[now]);
    rd_quality(pictures[now]);
}

static const char* renderer_note;

/* GPU, GL and SOFT in turn (way 1 or -1); the GPU falls to OpenGL and OpenGL to SOFT where they can't start */
static void change_renderer(int way) {
#ifdef MVC2_SDL3
    int want = (renderer_kind() + (way < 0 ? 1 : 2)) % 3;
    int now = renderer_set(want);
    config_set("renderer", now == RENDERER_SOFT ? "soft" : want == RENDERER_GL ? "gl" : "gpu");
    renderer_note = now == want           ? NULL
                    : now == RENDERER_GL  ? "NO VULKAN OR D3D12"
                    : want == RENDERER_GL ? "NO OPENGL"
                                          : "NO GPU OR OPENGL";
#else
    (void)way;
    renderer_note = "THE SDL3 BUILD'S";
#endif
}

static void change_scaling(int way) {
    scaling_turn(way);
}

static void change_full(int way) {
    fullscreen_set((fullscreen_kind() + (way < 0 ? 2 : 1)) % 3);     /* off, desktop, exclusive */
}

/* the sound's output (sdl_audio.c), at once, kept in umvc2.cfg as audio_device: the default, then each output SDL
   lists, by its name */
static const char* output(void) {
    const char* name = config_get("audio_device");
    return name != NULL && name[0] != 0 ? name : "default";
}

static void change_output(int way) {
    int n = sdl_audio_outputs(), i, now = -1;
    for (i = 0; i < n; i++) {
        if (strcmp(output(), sdl_audio_output(i)) == 0) {
            now = i;
        }
    }
    now = (now + 1 + way + n + 1) % (n + 1) - 1;    /* -1, the default */
    config_set("audio_device", sdl_audio_output(now));
    sdl_audio_use(output());
}

/* the sound's mode (sdl_audio.c), at once, kept in umvc2.cfg as audio_exclusive: shared (off, the default) or
   exclusive (on); Windows only */
static void change_mode(int way) {
    (void)way;
    if (sdl_audio_mode() >= 0) {
        config_set("audio_exclusive", sdl_audio_mode() == AUDIO_SHARED ? "on" : "off");
        sdl_audio_mode_changed();
    }
}

/* the sound's volume, at once, kept in umvc2.cfg as volume: 0 to 100 in steps of 5 */
static void change_volume(int way) {
    int v = (snd_volume() + 2) / 5 * 5 + way * 5;
    snd_save_volume(v);
}

/* the stage's own sounds (stage_audio.c), at once, kept in umvc2.cfg as "stage effects": on (the default) or off. A local
   preference: it changes no game state, and only the host's mixer hears it. */
static int effects_on(void) {
    const char* v = config_get("stage effects");
    return !(v != NULL && strcmp(v, "off") == 0);
}

static void change_effects(int way) {
    (void)way;
    config_set("stage effects", effects_on() ? "off" : "on");
    stage_audio_set_se_enabled(effects_on());
}

/* GAME OPTION's UNLOCK ALL: kept, and in force at once. Nothing reads host_unlock but the selection screens, and no menu
   can be up while netplay holds it. */
int host_opt_unlock(void) {
    return unlock_saved();
}

void host_opt_unlock_toggle(void) {
    config_set("unlock", unlock_saved() ? "off" : "all");
    if (host_opt_on()) {
        host_unlock = unlock_saved();
    }
}

/* ---- queued: the game asks in its frame, the main loop does it ---- */

typedef struct {
    void (*fn)(int a, int b);
    int a, b;
} TASK;

static TASK tasks[8];
static int task_count;

static void queue(void (*fn)(int, int), int a, int b) {
    if (task_count < 8) {
        tasks[task_count].fn = fn, tasks[task_count].a = a, tasks[task_count++].b = b;
    }
}

enum { C_RENDERER, C_PICTURE, C_SPRITES, C_HUD, C_FULL, C_SCALING, C_OUTPUT, C_MODE, C_VOLUME, C_EFFECTS, C_NETMODE, C_DELAY };

#ifdef MVC2_NETPLAY
static void change_netmode(int way);
static void change_delay(int way);
#endif

static void do_change(int a, int way) {
    static void (*const changes[])(int) = {
        change_renderer, change_picture, change_sprites, change_hud, change_full, change_scaling,
        change_output, change_mode, change_volume, change_effects,
#ifdef MVC2_NETPLAY
        change_netmode, change_delay,
#endif
    };
    changes[a](way);
}

static void do_exit(int a, int b) {
    SDL_Event quit = { SDL_EVENT_QUIT };
    (void)a, (void)b;
    SDL_PushEvent(&quit);
}

static void do_clear(int pl, int act, int slot);

static void do_clear_task(int pl, int packed) {
    do_clear(pl, packed / 4, packed % 4);
}

static void release_all(void) {
    input_require_release(0);
    input_require_release(1);
}

static void do_defaults(int pl, int b) {
    int a;
    (void)b;
    for (a = 0; a < ACTIONS; a++) {
        input_defaults(pl, a);
    }
    input_save(pl);
    input_set_family(pl, FAMILY_AUTO);
    release_all();
}

static void do_family(int pl, int way) {
    input_set_family(pl, (input_family_choice(pl) + way + FAMILIES) % FAMILIES);
}

/* an input put in a slot of an action: a key replaces the action's key; a pad input the pad slot asked (0 to 2) or the
   next free; the same input is taken from the actions it conflicts with (input_conflicts), no others */
static void bind_put(int pl, int act, const BINDING* b, int padslot) {
    BINDING keys[MAX_BINDINGS], pads[MAX_BINDINGS];
    int a, i, j, nk = 0, np = 0;
    for (a = 0; a < ACTIONS; a++) {
        if (a == act || !input_conflicts(act, a)) {
            continue;
        }
        for (i = j = 0; i < MAX_BINDINGS && bindings[pl][a][i].type != BIND_NONE; i++) {
            const BINDING* o = &bindings[pl][a][i];
            if (!(o->type == b->type && o->code == b->code && o->dir == b->dir)) {
                bindings[pl][a][j++] = *o;
            }
        }
        for (; j < MAX_BINDINGS; j++) {
            memset(&bindings[pl][a][j], 0, sizeof bindings[pl][a][j]);
        }
    }
    for (i = 0; i < MAX_BINDINGS && bindings[pl][act][i].type != BIND_NONE; i++) {
        if (bindings[pl][act][i].type == BIND_KEY) {
            keys[nk++] = bindings[pl][act][i];
        } else {
            pads[np++] = bindings[pl][act][i];
        }
    }
    if (b->type == BIND_KEY) {
        keys[0] = *b;
        nk = 1;
    } else {
        /* Keep alternate slots when recapturing the same button or moving it within the row. */
        for (i = 0; i < np; ++i) {
            if (pads[i].type == b->type && pads[i].code == b->code && pads[i].dir == b->dir) {
                break;
            }
        }
        if (padslot < np) {
            if (i < np) {
                pads[i] = pads[padslot];
            }
            pads[padslot] = *b;
        } else if (i == np && np < 3) {
            pads[np++] = *b;
        }
    }
    memset(bindings[pl][act], 0, sizeof bindings[pl][act]);
    for (i = j = 0; i < nk && j < MAX_BINDINGS; i++) {
        bindings[pl][act][j++] = keys[i];
    }
    for (i = 0; i < np && j < MAX_BINDINGS; i++) {
        bindings[pl][act][j++] = pads[i];
    }
}

/* slot 0 the keys, 1 to 3 a pad input: cleared */
static void do_clear(int pl, int act, int slot) {
    int i, j = 0, k = 0;
    for (i = 0; i < MAX_BINDINGS && bindings[pl][act][i].type != BIND_NONE; i++) {
        int key = bindings[pl][act][i].type == BIND_KEY;
        if (slot == 0 ? key : !key && k++ == slot - 1) {
            continue;
        }
        bindings[pl][act][j++] = bindings[pl][act][i];
    }
    for (; j < MAX_BINDINGS; j++) {
        memset(&bindings[pl][act][j], 0, sizeof bindings[pl][act][j]);
    }
    input_save(pl);
}

/* ---- the rows ---- */

#define UPPER(buf) do { size_t i_; for (i_ = 0; (buf)[i_] != 0; i_++) (buf)[i_] = (char)toupper((unsigned char)(buf)[i_]); } while (0)

static const char* v_renderer(char* buf, size_t size) {
    static const char* const kinds[] = { "SOFTWARE", "OPENGL", "GPU" };
    snprintf(buf, size, "%s", kinds[renderer_kind()]);
    return buf;
}

static const char* v_picture(char* buf, size_t size) {
    if (renderer_kind() != RENDERER_SOFT) {
        /* OpenGL: the resolution, not the aa */
        int i = gpu_picture(), w = 0, h = 0;
        int aa_off = renderer_kind() == RENDERER_GL && i >= 0 && strcmp(gpu_pictures[i].aa, "1") != 0;
#ifdef MVC2_SDL3
        view_drawn(&w, &h);
#endif
        snprintf(buf, size, "%s: %d by %d%s", i >= 0 ? gpu_pictures[i].name : "umvc2.cfg's", w, h,
                 aa_off ? "  (AA GPU ONLY)" : "");
    } else {
        snprintf(buf, size, "%s", picture());
    }
    UPPER(buf);
    return buf;
}

static const char* v_sprites(char* buf, size_t size) {
    snprintf(buf, size, "%s", sprite_modes[sprites()]);
    UPPER(buf);
    return buf;
}

static const char* v_hud(char* buf, size_t size) {
    snprintf(buf, size, "%s", hud());
    UPPER(buf);
    return buf;
}

static int off_gpu(void) {
    return !renderer_gpu();
}

static const char* v_full(char* buf, size_t size) {
    static const char* const kinds[] = { "OFF", "DESKTOP", "EXCLUSIVE" };
    snprintf(buf, size, "%s", kinds[fullscreen_kind()]);
    return buf;
}

static const char* v_scaling(char* buf, size_t size) {
    snprintf(buf, size, "%s", strcmp(scaling_name(), "integer") == 0 ? "INTEGER" : "FIT");
    UPPER(buf);
    return buf;
}

static const char* v_output(char* buf, size_t size) {
    /* N/A: not there or didn't open, the default playing; cut to what the page holds */
    snprintf(buf, size, "%s%s", sdl_audio_on_default() ? "N/A: " : "", output());
    if (strlen(buf) > 26) {
        strcpy(buf + 24, "..");
    }
    UPPER(buf);
    return buf;
}

static const char* v_mode(char* buf, size_t size) {
    static const char* const modes[] = { "SHARED", "EXCLUSIVE", "SHARED" };
    snprintf(buf, size, "%s", sdl_audio_mode() >= 0 ? modes[sdl_audio_mode()] : "SHARED  (WINDOWS ONLY)");
    return buf;
}

static int off_mode(void) {
    return sdl_audio_mode() < 0;
}

static const char* v_effects(char* buf, size_t size) {
    snprintf(buf, size, "%s", effects_on() ? "ON" : "OFF");
    return buf;
}

static const char* v_volume(char* buf, size_t size) {
    snprintf(buf, size, "%d", snd_volume());
    return buf;
}

enum { CAP_NONE, CAP_BIND, CAP_FIELD };
static int cap, bind_pl, bind_act, mask_frames, cur_page, cur_row;
enum { BIND_WAIT_MS = 5000 };           /* a binding not pressed by then is left as it was: the way out with a pad alone */
static Uint64 bind_until;
static int axis_ready[SDL_GAMEPAD_AXIS_COUNT];     /* at rest since the capture began, so a push held then is not taken */
static Uint64 page_at;                  /* last active Options row */

static void end_capture(void) {
    cap = CAP_NONE;
    mask_frames = 8;        /* and each input held is ignored until it is let go */
    release_all();
}

static void begin_bind(int pl, int act) {
    SDL_Gamepad* pad = input_pad(pl);
    int i;
    for (i = 0; i < SDL_GAMEPAD_AXIS_COUNT; i++) {
        int v = pad != NULL ? SDL_GetGamepadAxis(pad, i) : 0;
        axis_ready[i] = v < 16384 && v > -16384;
    }
    cap = CAP_BIND, bind_pl = pl, bind_act = act;
    bind_until = SDL_GetTicks() + BIND_WAIT_MS;
}

/* the main menu's EXIT GAME, asked and answered YES there */
void host_opt_exit_game(void) {
    queue(do_exit, 0, 0);
}

#ifdef MVC2_NETPLAY
static FIELD_TEXT join;
static char note[48];

static const char* const DELAYS[] = { "auto", "auto_delay", "auto_rollback", "0", "1", "2", "3", "4", "5", "6" };
enum { DELAY_CHOICES = sizeof DELAYS / sizeof DELAYS[0] };

/* net_mode: rollback or delay (no rollback); net_delay: one of DELAYS */
static int mode_delay(void) {
    return config_get("net_mode") != NULL && strcmp(config_get("net_mode"), "delay") == 0;
}

static int delay_now(void) {
    const char* d = config_get("net_delay");
    int i;
    for (i = 0; d != NULL && i < DELAY_CHOICES; i++) {
        if (strcmp(d, DELAYS[i]) == 0) {
            return i;
        }
    }
    return 0;
}

static void change_netmode(int way) {
    (void)way;
    config_set("net_mode", mode_delay() ? "rollback" : "delay");
}

static void change_delay(int way) {
    config_set("net_delay", DELAYS[(delay_now() + way + DELAY_CHOICES) % DELAY_CHOICES]);
}

static int joinable(const char* text) {
    uint32_t ip;
    uint16_t port;
    return code_read(text, &ip, &port, NULL) || strchr(text, ':') != NULL;
}

static void do_net(int what, int b) {
    (void)b;
    if (what == 0) {
        char port[8];
        int p = 0;
        if (config_get("net_port") != NULL) {
            sscanf(config_get("net_port"), "%d", &p);
        }
        snprintf(port, sizeof port, "%d", p > 0 && p < 65536 ? p : 7000);
        kit_request("--host", port);
    } else if (what == 1) {
        kit_request("--join", "lan");
    } else {
        kit_request("--join", join.text);
    }
}

static void act_host(void) {
    queue(do_net, 0, 0);
}

static void act_lan(void) {
    queue(do_net, 1, 0);
}

/* a code waiting on the clipboard, sent by the host, comes up in the field as the page opens */
static void act_join(void) {
    note[0] = 0;
    if (join.text[0] != 0 && joinable(join.text)) {
        queue(do_net, 2, 0);
    } else {
        release_all();
        cap = CAP_FIELD;
    }
}

static const char* v_netmode(char* buf, size_t size) {
    snprintf(buf, size, "%s", mode_delay() ? "DELAY" : "ROLLBACK");
    return buf;
}

static const char* v_delay(char* buf, size_t size) {
    int d = delay_now();
    snprintf(buf, size, d == 0 ? "AUTO" : d == 1 ? "AUTO (PREFER DELAY)" : d == 2 ? "AUTO (PREFER ROLLBACK)" : "%s FRAMES",
             DELAYS[d]);
    return buf;
}

#endif

static const char* v_none(char* buf, size_t size) {
    (void)buf, (void)size;
    return NULL;
}

typedef struct {
    const char* label;
    const char* (*value)(char* buf, size_t size);   /* NULL: no value */
    int change;             /* the C_ queued on left or right, or -1 */
    int go;                 /* OPT_GO_ the row goes to */
    void (*act)(void);      /* enter, where the row asks something or starts netplay */
    int (*off)(void);       /* 1: not now */
    const char* hint;
    const char* alts;       /* the choices the value is one of, "A|B|C", for a row that shows them all; else NULL */
} ROW;

static const char* v_player(int pl, char* buf, size_t size);
static const ROW controls_rows[] = {
    { "BUTTON CONFIG.", v_none, -1, OPT_GO_KEY, NULL, NULL, "THE GAME'S OWN BUTTON SETTINGS." },
    { "PLAYER 1", v_none, -1, OPT_GO_PAGE | (OPT_BIND1 << 16), NULL, NULL, "SET KEYS AND PAD INPUTS FOR PLAYER 1." },
    { "PLAYER 2", v_none, -1, OPT_GO_PAGE | (OPT_BIND2 << 16), NULL, NULL, "SET KEYS AND PAD INPUTS FOR PLAYER 2." },
};

static const ROW video_rows[] = {
    { "RENDERER", v_renderer, C_RENDERER, 0, NULL, NULL, "CHOOSE HOW THE PICTURE IS DRAWN.", "GPU|OPENGL|SOFTWARE" },
    { "RESOLUTION", v_picture, C_PICTURE, 0, NULL, NULL, "SET THE INTERNAL RESOLUTION." },
    { "SPRITES", v_sprites, C_SPRITES, 0, NULL, off_gpu, "HOW SPRITES ARE SCALED. GPU ONLY." },
    { "HUD FILTER", v_hud, C_HUD, 0, NULL, off_gpu, "HOW THE GAUGES AND TIMER ARE DRAWN. GPU ONLY.", "ARCADE|SMOOTH|SHARP" },
    { "FULL SCREEN", v_full, C_FULL, 0, NULL, NULL, "ALT+ENTER OR F11 TOO.", "OFF|DESKTOP|EXCLUSIVE" },
    { "SCALING", v_scaling, C_SCALING, 0, NULL, NULL, "FIT THE PICTURE OR USE WHOLE PIXEL STEPS." },
};

static const ROW sound_rows[] = {
#if defined(__linux__) || defined(_WIN32)
    { "CUSTOMIZE MUSIC", v_none, -1, OPT_GO_MUSIC, NULL, NULL, "SEE TRACK NAMES, FOLDERS AND AUDIO FORMATS." },
#endif
    { "OUTPUT", v_output, C_OUTPUT, 0, NULL, NULL, "CHOOSE THE SOUND DEVICE." },
    { "VOLUME", v_volume, C_VOLUME, 0, NULL, NULL, "ADJUST THE MASTER VOLUME." },
    { "STAGE EFFECTS", v_effects, C_EFFECTS, 0, NULL, NULL, "TURNS OFF THE STAGE'S OWN SOUNDS. MUSIC AND VOICES STAY.", "ON|OFF" },
};

/* where the sound has a mode to choose (Windows), the row is there; elsewhere it is not */
static const ROW sound_rows_mode[] = {
#if defined(__linux__) || defined(_WIN32)
    { "CUSTOMIZE MUSIC", v_none, -1, OPT_GO_MUSIC, NULL, NULL, "SEE TRACK NAMES, FOLDERS AND AUDIO FORMATS." },
#endif
    { "OUTPUT", v_output, C_OUTPUT, 0, NULL, NULL, "CHOOSE THE SOUND DEVICE." },
    { "MODE", v_mode, C_MODE, 0, NULL, off_mode, "EXCLUSIVE GIVES LESS DELAY.", "SHARED|EXCLUSIVE" },
    { "VOLUME", v_volume, C_VOLUME, 0, NULL, NULL, "ADJUST THE MASTER VOLUME." },
    { "STAGE EFFECTS", v_effects, C_EFFECTS, 0, NULL, NULL, "TURNS OFF THE STAGE'S OWN SOUNDS. MUSIC AND VOICES STAY.", "ON|OFF" },
};

#ifdef MVC2_NETPLAY
static void do_update_check(int a, int b) {
    (void)a;
    (void)b;
    update_check_manual();
}

static void act_update_check(void) {
    queue(do_update_check, 0, 0);
}

static const ROW network_rows[] = {
    { "HOST A GAME", v_none, -1, 0, act_host, NULL, "WAIT FOR A FRIEND. THE GAME SHOWS YOUR CODE." },
    { "JOIN ON THIS NETWORK", v_none, -1, 0, act_lan, NULL, "FIND A GAME HOSTED ON THIS NETWORK." },
    { "JOIN WITH CODE OR IP", v_none, -1, 0, act_join, NULL, "ENTER A ROOM CODE OR AN IP ADDRESS." },
    { "MODE", v_netmode, C_NETMODE, 0, NULL, NULL, "DELAY WAITS FOR THE OTHER SIDE. FOR A WIRED LAN.", "ROLLBACK|DELAY" },
    { "INPUT DELAY", v_delay, C_DELAY, 0, NULL, NULL, "AUTO IS SET FROM THE PING AS EACH MATCH STARTS." },
#ifdef __linux__
    { "CHECK FOR UPDATES", v_none, -1, 0, act_update_check, update_check_disabled, "LOOK FOR A NEW UMVC2 RELEASE." },
#else   /* no installer of its own: the browser */
    { "CHECK FOR UPDATES", v_none, -1, 0, act_update_check, update_check_disabled, "OPEN THE UMVC2 DOWNLOAD PAGE." },
#endif
};
#endif

/* a player's page: every action in ACT_ order, BIND_SHOWN at a time in two panels, then FAMILY and DEFAULT SETTINGS */
enum { BIND_SHOWN = 12, ROW_FAMILY = ACTIONS, ROW_DEFAULTS, BIND_PAGE_ROWS };

static const char* const action_labels[ACTIONS] = {
    "UP", "DOWN", "LEFT", "RIGHT", "LIGHT PUNCH", "HEAVY PUNCH", "ASSIST 1", "LIGHT KICK", "HEAVY KICK", "ASSIST 2",
    "START", "TAUNT", "CONFIRM", "BACK", "UNDO", "TOOLS", "READY", "APPLY", "COMPARE", "SAVE", "CHANGE COLOR",
    "EDITOR BACK", "DISC DIALOG",
};

static const char* family_text(int pl, char* buf, size_t size) {
    static const char* const names[FAMILIES] = { "AUTO", "XBOX", "PLAYSTATION", "SWITCH" };
    int choice = input_family_choice(pl), now = input_family(pl);
    if (choice == FAMILY_AUTO && input_pad(pl) != NULL) {
        snprintf(buf, size, "AUTO: %s", names[now]);
    } else {
        snprintf(buf, size, "%s", names[choice]);
    }
    return buf;
}

static const char* v_player(int pl, char* buf, size_t size) {
    SDL_Gamepad* pad = input_pad(pl);
    snprintf(buf, size, "%s", pad != NULL ? SDL_GetGamepadName(pad) : "KEYBOARD");
    if (strlen(buf) > 24) {
        strcpy(buf + 22, "..");
    }
    UPPER(buf);
    return buf;
}

static int is_bind(int page) {
    return page == OPT_BIND1 || page == OPT_BIND2;
}

static const ROW* page_rows(int page, int* count) {
    switch (page) {
    case OPT_CONTROLS:
        *count = sizeof controls_rows / sizeof controls_rows[0];
        return controls_rows;
    case OPT_VIDEO:
        *count = sizeof video_rows / sizeof video_rows[0];
        return video_rows;
    case OPT_SOUND:
        if (sdl_audio_mode() >= 0) {
            *count = sizeof sound_rows_mode / sizeof sound_rows_mode[0];
            return sound_rows_mode;
        }
        *count = sizeof sound_rows / sizeof sound_rows[0];
        return sound_rows;
#ifdef MVC2_NETPLAY
    case OPT_NETWORK:
        *count = sizeof network_rows / sizeof network_rows[0];
        return network_rows;
#endif
    }
    *count = 0;
    return NULL;
}

/* ---- what the game asks ---- */

int host_opt_on(void) {
#ifdef MVC2_NETPLAY
    return !net_on();
#else
    return 1;
#endif
}

const char* host_opt_title(int page) {
    static const char* const titles[OPT_PAGES] = { "CONTROLS", "VIDEO", MUSIC_MENU_TITLE, "ONLINE", "PLAYER 1", "PLAYER 2" };
    return page >= 0 && page < OPT_PAGES ? titles[page] : "";
}

int host_opt_rows(int page) {
    int n;
    if (is_bind(page)) {
        return BIND_PAGE_ROWS;
    }
    page_rows(page, &n);
    return n;
}

const char* host_opt_label(int page, int row) {
    int n;
    const ROW* r = page_rows(page, &n);
    if (is_bind(page)) {
        return row < ACTIONS ? action_labels[row] : row == ROW_FAMILY ? "FAMILY" : "DEFAULT SETTINGS";
    }
    return r != NULL && row < n ? r[row].label : "";
}

/* one slot of an action: 0 its keys (all of them, set and cleared together), 1 to 3 its pad inputs (each in turn); "-"
   when empty */
static const char* bind_text(int pl, int act, int slot, char* buf, size_t size) {
    int i, k = 0;
    size_t len = 0;
    snprintf(buf, size, "-");
    for (i = 0; i < MAX_BINDINGS && bindings[pl][act][i].type != BIND_NONE; i++) {
        const BINDING* o = &bindings[pl][act][i];
        char one[40];
        if ((o->type == BIND_KEY) != (slot == 0) || (slot > 0 && k++ != slot - 1)) {
            continue;
        }
        if (len < size) {
            len += snprintf(buf + len, size - len, "%s%s", len > 0 ? " / " : "",
                            input_binding_label(pl, o, one, sizeof one));
        }
    }
    return buf;
}

static int bind_slot;       /* 0 the key, 1 to 3 the pad's */

const char* host_opt_value(int page, int row, char* buf, int size) {
    int n;
    const ROW* r = page_rows(page, &n);
    if (is_bind(page)) {
        int pl = page - OPT_BIND1;
        if (row == ROW_FAMILY) {
            return family_text(pl, buf, size);
        }
        return row < ACTIONS ? bind_text(pl, row, 0, buf, size) : NULL;
    }
    return r != NULL && row < n ? r[row].value(buf, size) : NULL;
}

int host_opt_arrows(int page, int row) {
    int n;
    const ROW* r = page_rows(page, &n);
    if (is_bind(page)) {
        return row == ROW_FAMILY;
    }
    return r != NULL && row < n && r[row].change >= 0 && !(r[row].off != NULL && r[row].off());
}

int host_opt_off(int page, int row) {
    int n;
    const ROW* r = page_rows(page, &n);
    return !is_bind(page) && r != NULL && row < n && r[row].off != NULL && r[row].off();
}

const char* host_opt_hint(int page, int row) {
    int n;
    const ROW* r = page_rows(page, &n);
    if (is_bind(page)) {
        static char line[96];
        int first = row / BIND_SHOWN * BIND_SHOWN;
        if (row == ROW_FAMILY) {
            return "THE PAD'S BUTTON NAMES. AUTO FOLLOWS THE PAD.";
        }
        if (row >= ACTIONS) {
            return "RESET THIS PLAYER'S KEYS, PAD INPUTS AND FAMILY.";
        }
        snprintf(line, sizeof line, "%d-%d OF %d:  %s / %s", first + 1,
                 first + BIND_SHOWN < ACTIONS ? first + BIND_SHOWN : ACTIONS, ACTIONS, action_labels[row],
                 bind_slot == 0 ? "KEYBOARD" : bind_slot == 1 ? "PAD 1" : bind_slot == 2 ? "PAD 2" : "PAD 3");
        return line;
    }
    return r != NULL && row < n && r[row].hint != NULL ? r[row].hint : "";
}

int host_opt_press(int page, int row, int way) {
    int n;
    const ROW* r = page_rows(page, &n);
    if (!host_opt_on() || cap != CAP_NONE) {
        return 0;
    }
    if (is_bind(page)) {
        if (row == ROW_FAMILY) {
            queue(do_family, page - OPT_BIND1, way != 0 ? way : 1);
            return 4;
        }
        if (way != 0) {
            if (row < ACTIONS) {
                bind_slot = (bind_slot + way + 4) % 4;
                return 4;
            }
            return 0;
        }
        if (row == ROW_DEFAULTS) {
            queue(do_defaults, page - OPT_BIND1, 0);
        } else if (row < ACTIONS) {
            begin_bind(page - OPT_BIND1, row);
        }
        return 2;
    }
    if (r == NULL || row >= n || (r[row].off != NULL && r[row].off())) {
        return 0;
    }
    if (way == 0) {
        if (r[row].go != 0) {
            return r[row].go | 2;
        }
        if (r[row].act != NULL) {
            r[row].act();
            return 2;
        }
        way = 1;
    }
    if (r[row].change < 0) {
        return 0;
    }
    queue(do_change, r[row].change, way);
    return 4;
}

void host_opt_cursor(int page, int row) {
    if (page != cur_page) {
        bind_slot = 0;
    }
    cur_page = page, cur_row = row;
    page_at = SDL_GetTicks() + 1;
}

int host_opt_capture(void) {
    return cap != CAP_NONE;
}

/* ---- the keys and pads, while the host reads them ---- */

#ifdef MVC2_NETPLAY
static int modal_press(const SDL_Event* e) {
    if (input_event_action(e, ACT_BACK)) {
        return -1;
    }
    return input_event_action(e, ACT_CONFIRM);
}

static void field_enter(void) {
    join.editing = 0;
    if (join.text[0] == 0) {
        snprintf(note, sizeof note, "PASTE OR TYPE A CODE");
    } else if (joinable(join.text)) {
        queue(do_net, 2, 0);
        end_capture();
    } else {
        snprintf(note, sizeof note, "NOT A CODE OR IP:PORT");
    }
}

static int field_event(const SDL_Event* e) {
    int up = 0, down = 0, left = 0, right = 0, press;
    if (e->type == SDL_EVENT_KEY_DOWN) {
        SDL_Scancode k = key_scancode(e);
        int enter = (k == SDL_SCANCODE_RETURN || k == SDL_SCANCODE_KP_ENTER) && !e->key.repeat;
        int back = k == SDL_SCANCODE_ESCAPE && !e->key.repeat;
        int arrows = k == SDL_SCANCODE_UP || k == SDL_SCANCODE_DOWN || k == SDL_SCANCODE_LEFT || k == SDL_SCANCODE_RIGHT;
        if (enter) {
            field_enter();
            return 1;
        }
        if (back) {
            end_capture();
            return 1;
        }
        if (!arrows) {
            if (field_key(&join, e)) {
                note[0] = 0;
            }
            return 1;
        }
        up = k == SDL_SCANCODE_UP, down = k == SDL_SCANCODE_DOWN, left = k == SDL_SCANCODE_LEFT, right = k == SDL_SCANCODE_RIGHT;
    } else if ((press = modal_press(e)) > 0) {      /* not for keys: they type */
        if (!join.editing && !joinable(join.text)) {
            field_edit(&join);
            note[0] = 0;
        } else {
            field_enter();
        }
        return 1;
    } else if (press < 0) {
        if (join.editing) {
            join.editing = 0;
        } else {
            end_capture();
        }
        return 1;
    } else {
        up = input_event_action(e, ACT_UP);
        down = input_event_action(e, ACT_DOWN);
        left = input_event_action(e, ACT_LEFT);
        right = input_event_action(e, ACT_RIGHT);
    }
    if (join.editing) {
        if (up || down) {
            field_turn(&join, up ? 1 : -1);
        } else if (left || right) {
            join.cursor = (join.cursor + (left ? 17 : 1)) % 18;
        }
    }
    return 1;
}
#endif

/* the key or pad input being bound: any key but Escape, and only the pad of the player the page is for */
static int bind_event(const SDL_Event* e) {
    BINDING b = { BIND_NONE, 0, 0 };
    if (e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat) {
        if (key_scancode(e) == SDL_SCANCODE_ESCAPE) {
            end_capture();
            return 1;
        }
        b.type = BIND_KEY, b.code = key_scancode(e);
    } else if (e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && input_pad_player(e->gbutton.which) == bind_pl) {
        b.type = BIND_BUTTON, b.code = e->gbutton.button;
    } else if (e->type == SDL_EVENT_GAMEPAD_AXIS_MOTION && input_pad_player(e->gaxis.which) == bind_pl &&
               e->gaxis.axis < SDL_GAMEPAD_AXIS_COUNT) {
        int v = e->gaxis.value;
        if (v < 16384 && v > -16384) {
            axis_ready[e->gaxis.axis] = 1;
        } else if (axis_ready[e->gaxis.axis] && (v > 24000 || v < -24000)) {
            b.type = BIND_AXIS, b.code = e->gaxis.axis, b.dir = v < 0 ? -1 : 1;
        }
    }
    if (b.type != BIND_NONE) {
        bind_put(bind_pl, bind_act, &b, bind_slot > 0 ? bind_slot - 1 : 0);
        input_save(bind_pl);
        end_capture();      /* after bind_put, so the new input is among those to be let go */
    }
    return e->type != SDL_EVENT_QUIT;
}

/* ---- the keyboard in OPTION MODE: Enter and Escape are the game's own confirm and cancel buttons, through the same path as a pad ---- */

static Uint64 mode_at;              /* when the game last ran OPTION MODE's loop (host_opt_mode): a window of time, for the events */
static uint32_t inject_bits;        /* buttons held for the game for a few frames: what the keys asked */
static int inject_frames;

/* the game, once each frame of OPTION MODE (its pages and the original ones alike) */
void host_opt_mode(void) {
    mode_at = SDL_GetTicks() + 1;      /* never 0 */
    page_at = 0;    /* host_opt_cursor refreshes this on a live row */
}

static int mode_open(void) {
    return mode_at != 0 && SDL_GetTicks() + 1 - mode_at < 300;
}

static void inject(uint32_t bits) {
    inject_bits |= bits;
    inject_frames = 6;
}

/* 1 when it took the key */
static int mode_key(const SDL_Event* e) {
    SDL_Keycode k;
    if (e->type != SDL_EVENT_KEY_DOWN || !mode_open()) {
        return 0;
    }
    if (input_event_action(e, ACT_CONFIRM) || input_event_action(e, ACT_BACK)) {
        return 1;   /* input_menu_mode already supplies the correct player */
    }
    k = key_sym(e);
    if (k == SDLK_ESCAPE || ((k == SDLK_RETURN || k == SDLK_KP_ENTER) && !key_alt(e))) {
        if (!e->key.repeat) {       /* held, it does nothing more: Escape can't leave OPTION MODE and then close the program */
            inject(k == SDLK_ESCAPE ? JVS_B5 : JVS_B4);
        }
        return 1;
    }
    /* the arrows move the cursor whatever the directions are bound to, so that nobody is locked out */
    if (!e->key.repeat) {
        if (k == SDLK_UP) inject(JVS_UP);
        if (k == SDLK_DOWN) inject(JVS_DOWN);
        if (k == SDLK_LEFT) inject(JVS_LEFT);
        if (k == SDLK_RIGHT) inject(JVS_RIGHT);
    }
    return 0;
}

/* Only act on a row while it is accepting input. */
static int page_up(void) {
    return page_at != 0 && SDL_GetTicks() + 1 - page_at < 300;
}

/* 1 when it took the event */
int options_event(const SDL_Event* e) {
    if (e->type == SDL_EVENT_QUIT || !host_opt_on()) {
        return 0;
    }
    if (cap == CAP_BIND) {
        return bind_event(e);
    }
#ifdef MVC2_NETPLAY
    if (cap == CAP_FIELD) {
        return field_event(e);
    }
#endif
    if (mode_key(e)) {
        return 1;
    }
#ifdef MVC2_NETPLAY
    /* on the code's row, Ctrl+V and the first digits fill it without a press to start */
    if (page_up() && cur_page == OPT_NETWORK && cur_row == 2 && e->type == SDL_EVENT_KEY_DOWN) {
        SDL_Keycode k = key_sym(e);
        if (((key_mods(e) & SDL_KMOD_CTRL) != 0 && k == SDLK_V) || (k >= SDLK_0 && k <= SDLK_9)) {
            if (field_key(&join, e)) {
                cap = CAP_FIELD, note[0] = 0;
                return 1;
            }
        }
    }
#endif
    /* on a player's page, Delete, Backspace or Undo clears the slot the cursor is in */
    if (page_up() && is_bind(cur_page) && cur_row < ACTIONS) {
        int erase = e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat &&
                    (key_scancode(e) == SDL_SCANCODE_DELETE || key_scancode(e) == SDL_SCANCODE_BACKSPACE);
        if (erase || (input_event_action(e, ACT_UNDO) && !input_event_action(e, ACT_CONFIRM) &&
                      !input_event_action(e, ACT_BACK))) {
            queue(do_clear_task, cur_page - OPT_BIND1, cur_row * 4 + bind_slot);
            return 1;
        }
    }
    return 0;
}

/* the queue, in the main loop; what was asked (MENU_ASK_*) */
int options_apply(void) {
    int i;
    if (cap == CAP_BIND && SDL_GetTicks() >= bind_until) {
        end_capture();
    }
    for (i = 0; i < task_count; i++) {
        tasks[i].fn(tasks[i].a, tasks[i].b);
    }
    task_count = 0;
    return MENU_ASK_NONE;
}

/* the game gets nothing of the keys and pads while the host reads them, nor for a few frames after, as they are let go */
void options_mask(HOST_INPUT* in) {
    if (cap != CAP_NONE || mask_frames > 0) {
        in->player[0] = in->player[1] = 0;
        in->coin = 0;
        if (cap == CAP_NONE) {
            mask_frames--;
        } else {
            inject_frames = 0, inject_bits = 0;     /* the Enter that opened this capture must not press again when it ends */
        }
        return;
    }
    if (inject_frames > 0) {
        in->player[0] |= inject_bits;
        if (--inject_frames == 0) {
            inject_bits = 0;
        }
    }
}

/* ---- what the look needs beyond rows (no drawing here) ---- */

/* what the row's value is one of, for a row that shows them all: how many, their names and which
   is the current; 0 for a row that shows its value alone, has none, or is a meter */
int host_opt_alts(int page, int row, char names[][24], int max, int* cur) {
    int n;
    const ROW* r = page_rows(page, &n);
    char buf[96];
    const char* a;
    int count = 0;
    *cur = 0;
    if (is_bind(page) || r == NULL || row >= n || r[row].alts == NULL) {
        return 0;
    }
    r[row].value(buf, sizeof buf);
    for (a = r[row].alts; *a != 0 && count < max;) {
        size_t len = strcspn(a, "|");
        snprintf(names[count], 24, "%.*s", (int)(len < 23 ? len : 23), a);
        if (strcmp(names[count], buf) == 0) {
            *cur = count;
        }
        count++;
        a += len + (a[len] == '|');
    }
    return count;
}

/* 1 for a row that is a meter (VOLUME), its value 0 to 100 in host_opt_value */
int host_opt_meter(int page, int row) {
    int n;
    const ROW* r = page_rows(page, &n);
    return !is_bind(page) && r != NULL && row < n && r[row].value == v_volume;
}

/* a note for the help line: why a row is off, what was refused (renderer); NULL when none */
const char* host_opt_note(int page, int row) {
    int n;
    const ROW* r = page_rows(page, &n);
    if (is_bind(page) || r == NULL || row >= n) {
        return NULL;
    }
    if (r[row].value == v_renderer && renderer_note != NULL) {
        return renderer_note;
    }
    if (r[row].off != NULL && r[row].off() && r[row].off == off_gpu) {
        return "GPU RENDERER ONLY";
    }
    return NULL;
}

/* a player's page: the slot the cursor is in (0 key, 1 to 3 pad) and the inputs of an action's slots */
int host_opt_slot(void) {
    return bind_slot;
}

const char* host_opt_bindslot(int page, int row, int slot, char* buf, int size) {
    if (!is_bind(page) || row >= ACTIONS) {
        snprintf(buf, size, "-");
        return buf;
    }
    return bind_text(page - OPT_BIND1, row, slot, buf, size);
}

/* 0 nothing, 1 a key or button being read, 2 the code field */
int host_opt_capkind(void) {
    return cap == CAP_BIND ? 1 : cap == CAP_FIELD ? 2 : 0;
}

/* the action being read (its full name) while a key or button is: for the help line */
const char* host_opt_pressing(void) {
    return cap == CAP_BIND ? action_labels[bind_act] : "";
}

/* The game draws the actual binding alongside the action. Text entry reserves keyboard keys. */
static void action_hint(ActionHint* hint, int pl, int act, const char* fallback, const char* verb, int text_entry) {
    if (act >= 0 && !(text_entry && input_prompt_keyboard(pl, act)) && input_hint(hint, pl, act, verb)) return;
    hint->shape = HINT_KEY;
    snprintf(hint->label, sizeof hint->label, "%s", fallback);
    snprintf(hint->verb, sizeof hint->verb, "%s", verb);
}

int host_opt_hints(int kind, ActionHint hints[MAX_ACTION_HINTS]) {
    int pl = input_last_player(), n = 0;
    if (kind == OPT_KEYS_CAPTURE) {
        char verb[24];
        Uint64 now = SDL_GetTicks();
        int left = bind_until > now ? (int)((bind_until - now + 999) / 1000) : 0;
        snprintf(verb, sizeof verb, "CANCEL OR WAIT %d S", left);
        action_hint(&hints[n++], pl, -1, "ESC", verb, 0);
        return n;
    }
    if (kind != OPT_KEYS_CHANGE) {
        const char* verb = kind == OPT_KEYS_ASK ? "SELECT" : kind == OPT_KEYS_BIND ? "SET" :
                           kind == OPT_KEYS_FIELD ? "JOIN" : kind == OPT_KEYS_MUSIC ? "FORMAT" : "OK";
        action_hint(&hints[n++], pl, ACT_CONFIRM, "ENTER", verb, kind == OPT_KEYS_FIELD);
    }
    if (kind == OPT_KEYS_FIELD) {
        action_hint(&hints[n++], pl, -1, "CTRL+V", "PASTE", 0);
    } else if (kind == OPT_KEYS_BIND || kind == OPT_KEYS_CHANGE || kind == OPT_KEYS_MUSIC) {
        char dir[32], l[16], r[16];
        if (!input_prompt(pl, ACT_LEFT, l, sizeof l)) strcpy(l, "LEFT");
        if (!input_prompt(pl, ACT_RIGHT, r, sizeof r)) strcpy(r, "RIGHT");
        if (!strcmp(l, "D-PAD LEFT") && !strcmp(r, "D-PAD RIGHT")) {
            strcpy(dir, "D-PAD");
        } else if (!strcmp(l, "LEFTX-") && !strcmp(r, "LEFTX+")) {
            strcpy(dir, "L STICK");
        } else {
            snprintf(dir, sizeof dir, "%s/%s", l, r);
        }
        const char* verb = kind == OPT_KEYS_BIND ? "SLOT" : kind == OPT_KEYS_MUSIC ? "PAGE" : "CHANGE";
        action_hint(&hints[n++], pl, -1, dir, verb, 0);
        if (kind == OPT_KEYS_BIND) {
            action_hint(&hints[n++], pl, ACT_UNDO, "DEL", "CLEAR", 0);
        }
    }
    action_hint(&hints[n++], pl, ACT_BACK, "ESC", kind == OPT_KEYS_ASK ? "CANCEL" : "BACK", kind == OPT_KEYS_FIELD);
    return n;
}

/* the code field: its text, the cell the pad's cursor is in (-1 when typing), the note */
int host_opt_field(char* text, int size, int* cursor, char* msg, int msize) {
#ifdef MVC2_NETPLAY
    if (cap != CAP_FIELD) {
        return 0;
    }
    snprintf(text, size, "%s", join.text);
    *cursor = join.editing ? field_at(&join) : -1;
    snprintf(msg, msize, "%s", note);
    return 1;
#else
    (void)text, (void)size, (void)cursor, (void)msg, (void)msize;
    return 0;
#endif
}

/* the device name a player's page is for */
const char* host_opt_device(int page, char* buf, int size) {
    return v_player(page - OPT_BIND1, buf, size);
}
