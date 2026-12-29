/*
 * setup_screen.c  First start. The player's two Dreamcast discs are chosen
 * with a controller, the keyboard or the mouse. Files are copied to the data folder on a worker thread
 * while the screen shows how far it is. Disc arguments and a disc an older install already has need no question.
 *
 * Tests: MVC2_SETUP_SCRIPT, a comma list run one step every few frames (it also lets the screen show in an MVC2_FRAMES
 * run): wait:N, page:NAME (waits for disc1, disc2, browse, copy or done), find:TEXT (the cursor to a row with TEXT),
 * pad:BUTTON (a virtual controller: a, b, y, up, down, start, ...), key:NAME, shot:FILE.bmp.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "sdl_front.h"

#include "diag.h"
#include "input_sdl.h"
#include "menu_sdl.h"
#include "naomi_host.h"
#include "rd.h"
#include "setup_discs.h"
#include "setup_screen.h"
#include "setup_view.h"
#include "page_fit.h"

#define YELLOW 0xFFFFE040u
#define GREY 0xFFDFE7FFu
#define RED 0xFFFF988Du
#define MAX_ROWS 512
#define MAX_FOUND 24

enum { DO_NONE, DO_UP, DO_DOWN, DO_PAGE_UP, DO_PAGE_DOWN, DO_SELECT, DO_BACK, DO_DIALOG, DO_QUIT };

static uint32_t canvas[RD_PAGE_W * RD_HEIGHT];
static SetupRow rows[MAX_ROWS];
static int n_rows, sel, top;
static int page, want;                  /* want: VFS_MVC2 or VFS_CVS2, the disc being chosen */
static char status[400];
static uint32_t status_color;
static char browse_dir[1100], browse_root[1100];    /* "" : the list of places */
static SetupFound found[MAX_FOUND];
static int n_found;
static int ready_disc[VFS_GAMES];

/* ---- the copy, on its own thread ---- */

static struct {
    int game;
    char path[1100];
    char err[400];
    int result;
    int done, cancel;               /* atomics */
    uint32_t kb_done, kb_total;     /* atomics */
    char name[160];
    SDL_Mutex* lock;
    SDL_Thread* thread;
} job;

static void job_progress(void* user, uint64_t done, uint64_t total, const char* name) {
    (void)user;
    __atomic_store_n(&job.kb_done, (uint32_t)(done >> 10), __ATOMIC_RELAXED);
    __atomic_store_n(&job.kb_total, (uint32_t)(total >> 10), __ATOMIC_RELAXED);
    SDL_LockMutex(job.lock);
    snprintf(job.name, sizeof job.name, "%s", name);
    SDL_UnlockMutex(job.lock);
}

static int job_cancelled(void* user) {
    (void)user;
    return __atomic_load_n(&job.cancel, __ATOMIC_RELAXED);
}

static int SDLCALL job_run(void* data) {
    VfsHooks hooks = { job_progress, job_cancelled, NULL };
    (void)data;
    job.result = setup_extract(job.game, job.path, &hooks, job.err, sizeof job.err);
    __atomic_store_n(&job.done, 1, __ATOMIC_RELEASE);
    return 0;
}

static void job_start(int game, const char* path) {
    job.game = game;
    snprintf(job.path, sizeof job.path, "%s", path);
    job.err[0] = job.name[0] = 0;
    job.result = VFS_E_NOMEM;
    job.done = job.cancel = 0;
    job.kb_done = job.kb_total = 0;
    host_log("setup: copying the files of %s from %s", vfs_game_name[game], path);
    job.thread = SDL_CreateThread(job_run, "disc setup", NULL);
    if (job.thread == NULL) {
        job_run(NULL);      /* no thread: the screen stands still while it copies */
    }
}

static int job_finished(void) {
    return __atomic_load_n(&job.done, __ATOMIC_ACQUIRE);
}

static void job_wait(void) {
    if (job.thread != NULL) {
        SDL_WaitThread(job.thread, NULL);
        job.thread = NULL;
    }
    if (job.result == VFS_OK) {
        host_log("setup: %s copied, %d files, %u MB", vfs_game_name[job.game], vfs_file_count(job.game),
                 (unsigned)(vfs_game_bytes(job.game) >> 20));
    } else {
        host_log("setup: %s not copied: %s", vfs_game_name[job.game], job.err);
    }
}

/* ---- drawing ---- */

static void draw(void) {
    char name[sizeof job.name];
    int pl = input_last_player(), n = 0;
    SetupView v = {
        .page = page, .game = want, .ready = { ready_disc[VFS_MVC2], ready_disc[VFS_CVS2] },
        .rows = rows, .count = n_rows, .selected = sel, .top = top, .directory = browse_dir,
        .status = status, .status_color = status_color, .path = host_data_dir()
    };
    if (page == PAGE_COPY) {
        v.used = __atomic_load_n(&job.kb_done, __ATOMIC_RELAXED);
        v.total = __atomic_load_n(&job.kb_total, __ATOMIC_RELAXED);
        SDL_LockMutex(job.lock);
        snprintf(name, sizeof name, "%s", job.name);
        SDL_UnlockMutex(job.lock);
        v.file = name;
    } else {
        const char* verb = page == PAGE_BROWSE ? "OPEN" : page == PAGE_DONE ? "START" : "SELECT";
        if (!input_hint(&v.hints[n], pl, ACT_CONFIRM, verb))
            n += input_hint(&v.hints[n], pl, ACT_READY, verb);
        else n++;
        if (page == PAGE_DONE) {
            v.total = (uint32_t)((vfs_game_bytes(VFS_MVC2) + vfs_game_bytes(VFS_CVS2)) >> 10);
            v.files = vfs_file_count(VFS_MVC2) + vfs_file_count(VFS_CVS2);
        }
    }
    n += input_hint(&v.hints[n], pl, ACT_BACK, page == PAGE_COPY ? "CANCEL" : page == PAGE_BROWSE ? "BACK" : "QUIT");
#ifdef MVC2_SDL3
    if (page != PAGE_COPY && page != PAGE_DONE) input_hint(&v.hints[n], pl, ACT_DISC_DIALOG, "DIALOG");
#endif
    setup_draw(canvas, &v, (uint32_t)SDL_GetTicks());
#if RD_WIDTH == RD_PAGE_W
    page_show_wide(canvas);
#else
    {
        static uint32_t fit[RD_WIDTH * RD_HEIGHT];
        page_fit(fit, RD_WIDTH, RD_HEIGHT, canvas, RD_PAGE_W, RD_HEIGHT, 0, RD_HEIGHT);
        for (int i = 0; i < RD_WIDTH * RD_HEIGHT; i++) fit[i] |= 0xFF000000u;
        page_show_wide(fit);
    }
#endif
}

/* ---- the lists ---- */

static SetupRow* row_add(int kind, const char* label, const char* path) {
    SetupRow* r;
    if (n_rows >= MAX_ROWS) {
        return NULL;
    }
    r = &rows[n_rows++];
    memset(r, 0, sizeof *r);
    r->kind = kind;
    snprintf(r->text, sizeof r->text, "%s", label);
    if (path != NULL) {
        snprintf(r->path, sizeof r->path, "%s", path);
    }
    return r;
}

static void keep_in_view(void) {
    if (n_rows == 0) {
        sel = top = 0;
        return;
    }
    sel = sel >= n_rows ? n_rows - 1 : sel < 0 ? 0 : sel;
    if (sel < top) {
        top = sel;
    }
    if (sel >= top + setup_visible(page)) {
        top = sel - setup_visible(page) + 1;
    }
}

/* the discs found where a release or an older install would have them; with RecompLauncher's data folder, that one
   too */
static void look_for_discs(void) {
    const char* data = getenv("RECOMPLAUNCHER_DATA");
    n_found = setup_detect(host_install_dir(), config_get("dc"), found, MAX_FOUND);
    if (data != NULL && data[0] != 0) {
        n_found += setup_detect(data, NULL, found + n_found, MAX_FOUND - n_found);
    }
}

/* the disc page's rows; keep: the data is there already (--setup) */
static void disc_rows(int game, int keep) {
    int i, first_good = -1;
    page = game == VFS_MVC2 ? PAGE_DISC1 : PAGE_DISC2;
    want = game;
    n_rows = sel = top = 0;
    if (keep) {
        row_add(ROW_KEEP, "KEEP CURRENT DATA", NULL);
    }
    for (i = 0; i < n_found; i++) {
        SetupFound* f = &found[i];
        SetupRow* r;
        /* this page's discs, and greyed one that is this game in another release (chosen, it says why not) */
        int other = f->result == VFS_E_WRONG_REGION &&
                    strstr(f->note, game == VFS_MVC2 ? "Marvel vs." : "Capcom vs. SNK") != NULL;
        if (!(f->result == VFS_OK && f->game == game) && !other) {
            continue;
        }
        const char* base = strrchr(f->path, '/');
        if (!base) base = strrchr(f->path, '\\');
        if ((r = row_add(ROW_FOUND, other ? "CHECK DISC REGION" : base ? base + 1 : f->path, f->path)) != NULL) {
            r->off = other;
            if (first_good < 0 && !other) {
                first_good = n_rows - 1;
            }
        }
    }
    int browse = n_rows;
    row_add(ROW_BROWSE, "BROWSE FILES", NULL);
#ifdef MVC2_SDL3
    row_add(ROW_DIALOG, "SYSTEM FILE PICKER", NULL);
#endif
    row_add(ROW_QUIT, "QUIT", NULL);
    if (!keep) sel = first_good >= 0 ? first_good : browse;
    keep_in_view();
}

static int is_dir(const char* p) {
    struct stat st;
    return stat(p, &st) == 0 && S_ISDIR(st.st_mode);
}

static int has_file(const char* dir, const char* name) {
    char p[1300];
    struct stat st;
    snprintf(p, sizeof p, "%s/%s", dir, name);
    return stat(p, &st) == 0;
}

static void add_place(const char* name, const char* path) {
    char clean[1100];
    size_t n;
    if (path == NULL || path[0] == 0 || !is_dir(path)) {
        return;
    }
    snprintf(clean, sizeof clean, "%s", path);
    n = strlen(clean);
    while (n > 1 && (clean[n - 1] == '/' || clean[n - 1] == '\\') && !(n == 3 && clean[1] == ':')) {
        clean[--n] = 0;
    }
    row_add(ROW_PLACE, name, clean);
}

static void place_rows(void) {
    const char* home = getenv("HOME");
    char p[1100];
    browse_dir[0] = browse_root[0] = 0;
    n_rows = sel = top = 0;
#ifdef _WIN32
    home = getenv("USERPROFILE");
#endif
    add_place("GAME FOLDER", host_install_dir());
    add_place("HOME", home);
    if (home != NULL) {
        snprintf(p, sizeof p, "%s/Downloads", home);
        add_place("DOWNLOADS", p);
    }
#ifdef _WIN32
    {
        char d[4] = "C:/";
        for (; d[0] <= 'Z'; d[0]++) {
            add_place("DRIVE", d);
        }
    }
#else
    add_place("SD CARDS AND USB", "/run/media");
    add_place("MEDIA", "/media");
    add_place("MOUNTS", "/mnt");
    add_place("COMPUTER", "/");
#endif
}

static void folder_rows(const char* dir) {
    static SetupEntry entries[MAX_ROWS];
    char keep[1100];
    int i, n;
    snprintf(keep, sizeof keep, "%s", dir);
    n = setup_browse(keep, entries, MAX_ROWS - 2);
    if (n < 0) {
        snprintf(status, sizeof status, "That folder cannot be opened.");
        status_color = RED;
        return;
    }
    snprintf(browse_dir, sizeof browse_dir, "%s", keep);
    n_rows = sel = top = 0;
    if (has_file(browse_dir, "1ST_READ.BIN") || has_file(browse_dir, "STG00POL.BIN")) {
        row_add(ROW_USE, "USE THE DISC FILES IN THIS FOLDER", browse_dir);
    }
    for (i = 0; i < n; i++) {
        char path[1100];
        size_t len = strlen(browse_dir);
        const char* slash = len > 0 && (browse_dir[len - 1] == '/' || browse_dir[len - 1] == '\\') ? "" : "/";
        if (strcmp(entries[i].name, "..") == 0) {
            row_add(ROW_UP, "PARENT FOLDER", NULL);
            continue;
        }
        if (snprintf(path, sizeof path, "%s%s%s", browse_dir, slash, entries[i].name) >= (int)sizeof path) continue;
        SetupRow* r = row_add(entries[i].dir ? ROW_DIR : ROW_FILE, entries[i].name, path);
        if (r) r->bytes = entries[i].size;
    }
    sel = n_rows > 1 && rows[0].kind == ROW_UP ? 1 : 0;     /* not on "up" when there is something below it */
}

/* up a folder; above the place it was entered from, the places again */
static void browse_back(void) {
    char up[1100];
    if (browse_dir[0] == 0) {
        status[0] = 0;
        disc_rows(want, ready_disc[want]);
        return;
    }
    setup_parent(browse_dir, up, sizeof up);
#ifdef _WIN32
    /* setup_parent knows no drives: over X:/Games it gives X:, which is that drive's current folder, not its top, and
       over X:/ it gives / */
    if (browse_dir[1] == ':' && strlen(browse_dir) <= 3) {
        snprintf(up, sizeof up, "%s", browse_dir);      /* the top: the places */
    } else if (up[1] == ':' && up[2] == 0) {
        strcat(up, "/");
    }
#endif
    if (strcmp(browse_dir, browse_root) == 0 || strcmp(up, browse_dir) == 0) {
        place_rows();
    } else {
        folder_rows(up);
    }
}

/* ---- input ---- */

static int stick_dir, stick_player;
static Uint64 stick_at;

#ifdef MVC2_SDL3
static struct {
    SDL_Mutex* lock;
    int ready, failed;
    char path[1100];
} dialog;

static void SDLCALL dialog_done(void* user, const char* const* list, int filter) {
    (void)user, (void)filter;
    SDL_LockMutex(dialog.lock);
    if (list == NULL) {
        dialog.ready = dialog.failed = 1;
        host_log("setup: no file dialog: %s", SDL_GetError());
    } else if (list[0] != NULL) {
        snprintf(dialog.path, sizeof dialog.path, "%s", list[0]);
        dialog.ready = 1;
        dialog.failed = 0;
    }
    SDL_UnlockMutex(dialog.lock);
}

static void open_dialog(void) {
    static const SDL_DialogFileFilter filters[] = {
        { "Disc images (.chd, .gdi, .cue, .iso)", "chd;gdi;cue;iso" },
        { "Track 3 (.bin)", "bin" },
    };
    SDL_ShowOpenFileDialog(dialog_done, NULL, SDL_GetKeyboardFocus(), filters, 2, NULL, false);
}
#else
static void open_dialog(void) {
}
#endif

/* a mouse position in the window as the row under it, or -1 */
static int row_at(float wx, float wy) {
    int w = 0, h = 0;
    float k, x, y;
    const char* scale = config_get("scale");
    SDL_Window* win = SDL_GetMouseFocus();
    if (win == NULL) {
        return -1;
    }
    SDL_GetWindowSize(win, &w, &h);
    k = w / (float)RD_WIDTH < h / (float)RD_HEIGHT ? w / (float)RD_WIDTH : h / (float)RD_HEIGHT;
    if (scale != NULL && strcmp(scale, "integer") == 0 && k >= 1) {
        k = (float)(int)k;
    }
    if (k <= 0) {
        return -1;
    }
    x = (wx - (w - RD_WIDTH * k) / 2) / k;
    y = (wy - (h - RD_HEIGHT * k) / 2) / k;
    return setup_hit(page, top, n_rows, sel, x, y);
}

static int act(const SDL_Event* e) {
    if (e->type == SDL_EVENT_QUIT) return DO_QUIT;
    if (input_event_action(e, ACT_UP) || input_event_action(e, ACT_DOWN)) {
        stick_dir = input_event_action(e, ACT_UP) ? -1 : 1;
        stick_player = input_last_player();
        stick_at = SDL_GetTicks() + 400;
        return stick_dir > 0 ? DO_DOWN : DO_UP;
    }
    if (input_event_action(e, ACT_LEFT)) return DO_PAGE_UP;
    if (input_event_action(e, ACT_RIGHT)) return DO_PAGE_DOWN;
    if (input_event_action(e, ACT_CONFIRM) || input_event_action(e, ACT_READY)) return DO_SELECT;
    if (input_event_action(e, ACT_BACK)) return DO_BACK;
    if (input_event_action(e, ACT_DISC_DIALOG)) return DO_DIALOG;
    switch (e->type) {
    case SDL_EVENT_KEY_DOWN:
        if (e->key.repeat) return DO_NONE;
        switch (key_sym(e)) {
        case SDLK_PAGEUP: return DO_PAGE_UP;
        case SDLK_PAGEDOWN: return DO_PAGE_DOWN;
        case SDLK_BACKSPACE: return DO_BACK;
        default: return DO_NONE;
        }
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        if (e->gbutton.button == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER) return DO_PAGE_UP;
        if (e->gbutton.button == SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER) return DO_PAGE_DOWN;
        return DO_NONE;
#ifdef MVC2_SDL3
    case SDL_EVENT_MOUSE_MOTION: {
        int i = row_at(e->motion.x, e->motion.y);
        if (i >= 0) {
            sel = i;
        }
        return DO_NONE;
    }
    case SDL_EVENT_MOUSE_BUTTON_DOWN: {
        int i;
        if (e->button.button == SDL_BUTTON_RIGHT) {
            return DO_BACK;
        }
        if (e->button.button != SDL_BUTTON_LEFT || (i = row_at(e->button.x, e->button.y)) < 0) {
            return DO_NONE;
        }
        sel = i;
        return DO_SELECT;
    }
    case SDL_EVENT_MOUSE_WHEEL:
        return e->wheel.y > 0 ? DO_UP : e->wheel.y < 0 ? DO_DOWN : DO_NONE;
#endif
    default:
        return DO_NONE;
    }
}

/* ---- the test script ---- */

#ifdef MVC2_SDL3
static struct {
    const char* at;
    int wait;
    SDL_Joystick* pad;
    int held;           /* a virtual button down, to be let go */
} script;

static const char* page_name(void) {
    static const char* const names[] = { "disc1", "disc2", "browse", "copy", "done" };
    return names[page];
}

static void script_key(const char* name) {
    SDL_Event e;
    SDL_zero(e);
    e.type = SDL_EVENT_KEY_DOWN;
    e.key.scancode = SDL_GetScancodeFromName(name);
    e.key.key = SDL_GetKeyFromName(name);
    SDL_PushEvent(&e);
}

static void script_turn(void) {
    char step[160];
    size_t n;
    if (script.at == NULL) {
        return;
    }
    if (script.held >= 0) {
        SDL_SetJoystickVirtualButton(script.pad, script.held, false);
        script.held = -1;
    }
    if (script.wait > 0) {
        script.wait--;
        return;
    }
    if (*script.at == 0) {
        return;
    }
    n = strcspn(script.at, ",");
    snprintf(step, sizeof step, "%.*s", (int)n, script.at);
    if (strncmp(step, "page:", 5) == 0 && strcmp(step + 5, page_name()) != 0) {
        return;     /* asked again next frame */
    }
    script.at += n + (script.at[n] == ',');
    script.wait = 5;
    host_log("setup script: %s (page %s)", step, page_name());
    if (strncmp(step, "wait:", 5) == 0) {
        script.wait = atoi(step + 5);
    } else if (strncmp(step, "key:", 4) == 0) {
        script_key(step + 4);
    } else if (strncmp(step, "pad:", 4) == 0) {
        const char* b = step + 4;
        int button = strcmp(b, "up") == 0      ? SDL_GAMEPAD_BUTTON_DPAD_UP
                     : strcmp(b, "down") == 0  ? SDL_GAMEPAD_BUTTON_DPAD_DOWN
                     : (int)SDL_GetGamepadButtonFromString(b);
        if (script.pad != NULL && button >= 0) {
            SDL_SetJoystickVirtualButton(script.pad, button, true);
            script.held = button;
        }
    } else if (strncmp(step, "find:", 5) == 0) {
        int i;
        for (i = 0; i < n_rows && strstr(rows[i].text, step + 5) == NULL; i++) {
        }
        if (i < n_rows) {
            sel = i;
            keep_in_view();
        } else {
            host_log("setup script: no row with %s", step + 5);
        }
    } else if (strncmp(step, "shot:", 5) == 0) {
        SDL_Surface* s = SDL_CreateSurfaceFrom(RD_PAGE_W, RD_HEIGHT, SDL_PIXELFORMAT_ARGB8888, canvas, RD_PAGE_W * 4);
        if (s != NULL) {
            SDL_SaveBMP(s, step + 5);
            SDL_DestroySurface(s);
        }
    }
}

static void script_start(void) {
    SDL_VirtualJoystickDesc d;
    SDL_JoystickID id;
    script.at = getenv("MVC2_SETUP_SCRIPT");
    script.held = -1;
    script.wait = 5;
    if (script.at == NULL || strstr(script.at, "pad:") == NULL) {
        return;
    }
    SDL_INIT_INTERFACE(&d);
    d.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    d.name = "MVC2 setup pad";
    d.nbuttons = SDL_GAMEPAD_BUTTON_DPAD_RIGHT + 1;
    d.button_mask = (1u << d.nbuttons) - 1u;
    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD) || (id = SDL_AttachVirtualJoystick(&d)) == 0 ||
        (script.pad = SDL_OpenJoystick(id)) == NULL) {
        host_log("setup script: no virtual pad: %s", SDL_GetError());
    }
}
#else
#define script_turn()
#define script_start()
#endif

/* ---- the screen ---- */

/* a frame: drawn, and what was asked (DO_...) */
static int turn(void) {
    SDL_Event e;
    int asked = DO_NONE;
    script_turn();
    draw();
    diag_turn();
    while (asked == DO_NONE && SDL_PollEvent(&e)) {
        input_event(&e);        /* the controllers opened as they are found, and kept for the game */
        if (page_window_event(&e)) {
            continue;
        }
        asked = act(&e);
    }
    if (stick_dir && !input_action_down(stick_player, stick_dir > 0 ? ACT_DOWN : ACT_UP)) stick_dir = 0;
    if (asked == DO_NONE && stick_dir != 0 && SDL_GetTicks() >= stick_at) {
        stick_at = SDL_GetTicks() + 90;
        asked = stick_dir > 0 ? DO_DOWN : DO_UP;
    }
    SDL_Delay(4);
    return asked;
}

static void move(int asked) {
    if (asked == DO_UP) {
        sel = sel > 0 ? sel - 1 : n_rows - 1;
    } else if (asked == DO_DOWN) {
        sel = sel + 1 < n_rows ? sel + 1 : 0;
    } else if (asked == DO_PAGE_UP) {
        sel -= setup_visible(page);
    } else if (asked == DO_PAGE_DOWN) {
        sel += setup_visible(page);
    }
    keep_in_view();
}

/* the copy screen until the copy is done or stopped: 1 copied, 0 not (status says why), -1 the window closed */
static int copy_page(int game, const char* path) {
    int quit = 0;
    page = PAGE_COPY;
    status[0] = 0;
    n_rows = sel = top = 0;
    job_start(game, path);
    while (!job_finished()) {
        int asked = turn();
        if (asked == DO_BACK || asked == DO_QUIT) {
            __atomic_store_n(&job.cancel, 1, __ATOMIC_RELAXED);
            quit |= asked == DO_QUIT;
        }
    }
    job_wait();
    if (quit) {
        return -1;
    }
    if (job.result == VFS_OK) {
        status[0] = 0;
        return 1;
    }
    snprintf(status, sizeof status, "%s", job.result == VFS_E_CANCELLED ? "Stopped. Choose a disc to try again." : job.err);
    status_color = job.result == VFS_E_CANCELLED ? GREY : RED;
    return 0;
}

enum { CHOSE_DONE, CHOSE_KEEP, CHOSE_QUIT };

/* checks what the player picked and copies it: CHOSE_DONE, CHOSE_QUIT, or -1 to go on choosing */
static int take(int game, const char* path) {
    SetupFound f;
    int r;
    snprintf(status, sizeof status, "Checking the disc...");
    status_color = GREY;
    draw();
    setup_check(path, game, &f);
    if (f.result != VFS_OK) {
        snprintf(status, sizeof status, "%s", f.note);
        status_color = RED;
        host_log("setup: %s: %s", path, f.note);
        return -1;
    }
    r = copy_page(game, path);
    if (r > 0) {
        return CHOSE_DONE;
    }
    if (r < 0) {
        return CHOSE_QUIT;
    }
    disc_rows(game, ready_disc[game]);
    return -1;
}

/* the player's choice of the disc of game; keep: offered to leave the data as it is */
static int choose(int game, int keep) {
    disc_rows(game, keep);
    for (;;) {
        int asked = turn(), r = -1;
#ifdef MVC2_SDL3
        {
            char path[1100] = "";
            int failed = 0, ready;
            SDL_LockMutex(dialog.lock);
            ready = dialog.ready;
            if (ready) {
                failed = dialog.failed;
                snprintf(path, sizeof path, "%s", dialog.path);
                dialog.ready = 0;
            }
            SDL_UnlockMutex(dialog.lock);
            if (ready && failed) {
                snprintf(status, sizeof status, "File dialog unavailable. Choose Browse Files.");
                status_color = RED;
            } else if (ready) {
                if ((r = take(game, path)) >= 0) {
                    return r;
                }
                continue;
            }
        }
#endif
        if (asked == DO_QUIT) {
            return CHOSE_QUIT;
        }
        if (asked == DO_DIALOG) {
            status[0] = 0;
            open_dialog();
        } else if (page == PAGE_BROWSE) {
            if (asked == DO_BACK) {
                status[0] = 0;
                browse_back();
            } else if (asked == DO_SELECT && n_rows > 0) {
                SetupRow chosen = rows[sel];
                status[0] = 0;
                if (chosen.kind == ROW_PLACE) {
                    snprintf(browse_root, sizeof browse_root, "%s", chosen.path);
                    folder_rows(chosen.path);
                } else if (chosen.kind == ROW_UP) {
                    browse_back();
                } else if (chosen.kind == ROW_DIR) {
                    folder_rows(chosen.path);
                } else {
                    r = take(game, chosen.path);
                }
            } else {
                move(asked);
            }
        } else if (asked == DO_BACK) {
            return CHOSE_QUIT;
        } else if (asked == DO_SELECT && n_rows > 0) {
            SetupRow chosen = rows[sel];
            status[0] = 0;
            switch (chosen.kind) {
            case ROW_FOUND:
                r = take(game, chosen.path);
                break;
            case ROW_BROWSE:
                page = PAGE_BROWSE;
                place_rows();
                break;
            case ROW_DIALOG:
                open_dialog();
                break;
            case ROW_KEEP:
                if (keep) return CHOSE_KEEP;
                break;
            case ROW_QUIT:
                return CHOSE_QUIT;
            default:
                break;
            }
        } else {
            move(asked);
        }
        if (r >= 0) {
            return r;
        }
    }
}

static int opened;

static int open_screen(void) {
    if (opened) {
        return 1;
    }
    if (!page_window_open()) {
        host_log("setup: no window");
        return 0;
    }
    opened = 1;
    job.lock = SDL_CreateMutex();
#ifdef MVC2_SDL3
    dialog.lock = SDL_CreateMutex();
#endif
    script_start();
    return 1;
}

/* a disc whose path was given or found, copied with no question: 1 copied, 0 not (status says why), -1 quit */
static int quietly(int game, const char* path) {
    SetupFound f;
    setup_check(path, game, &f);
    if (f.result != VFS_OK) {
        snprintf(status, sizeof status, "%s", f.note);
        status_color = RED;
        host_log("setup: %s: %s", path, f.note);
        return 0;
    }
    if (!open_screen()) {
        /* no window to show it in: copied all the same */
        int r = setup_extract(game, path, NULL, status, sizeof status);
        host_log("setup: %s from %s: %s", vfs_game_name[game], path, r == VFS_OK ? "copied" : status);
        return r == VFS_OK;
    }
    return copy_page(game, path);
}

/* A legacy direct mount supplies only the first disc. Disc 2 must still be imported. */
static const char* discover(int game) {
    if (game == VFS_CVS2) {
        const char* path = getenv("MVC2_STAGE_DISC");
        if (path && *path) return path;
    }
    look_for_discs();
    for (int i = 0; i < n_found; i++) {
        if (found[i].result == VFS_OK && found[i].game == game) return found[i].path;
    }
    return NULL;
}

static int done_page(void) {
    n_rows = top = sel = 0;
    page = PAGE_DONE;
    status[0] = 0;
    for (;;) {
        int asked = turn();
        if (asked == DO_SELECT) return 1;
        if (asked == DO_BACK || asked == DO_QUIT) return 0;
    }
}

int setup_screen_run(int argc, char** argv) {
    SetupArgs args;
    int direct = pick_why() != PICK_SETUP && !host_data_mode();
    int interactive = getenv("MVC2_FRAMES") == NULL || getenv("MVC2_SETUP_SCRIPT") != NULL;
    int asked = 0;
    SetupStatus s = setup_status(host_data_dir(), 0);
    setup_parse_args(argc, argv, &args);
    ready_disc[VFS_MVC2] = direct || s.mvc2_ready;
    ready_disc[VFS_CVS2] = s.cvs2_ready;
    for (int game = VFS_MVC2; game <= VFS_CVS2; game++) {
        int review = args.setup || (game == VFS_CVS2 && args.setup_cvs2);
        int copied = 0;
        if (direct && game == VFS_MVC2) continue;
        if (ready_disc[game] && (!review || !interactive)) continue;
        want = game;
        status[0] = 0;
        if (!ready_disc[game]) {
            const char* source = game == VFS_MVC2 ? args.disc : args.cvs2;
            if (!source || !*source) source = discover(game);
            if (source) {
                copied = quietly(game, source);
                if (copied < 0) return 0;
            } else if (game == VFS_CVS2 && (s.cvs2_stale || vfs_file_count(game))) {
                snprintf(status, sizeof status, "Incomplete game data. Import Disc 2 again to restore fighters and stages.");
                status_color = YELLOW;
            }
        }
        if (!copied) {
            if (!interactive || !open_screen()) {
                fprintf(stderr, "%s: %s is required. %s\n", game_title(), vfs_game_name[game], status);
                return 0;
            }
            look_for_discs();
            int choice = choose(game, ready_disc[game]);
            if (choice == CHOSE_QUIT) return 0;
            asked = 1;
            copied = choice == CHOSE_DONE;
        }
        if (copied) {
            /* Read the saved manifest again. A partial copy must never advance the player. */
            s = setup_status(host_data_dir(), 0);
            ready_disc[VFS_MVC2] = direct || s.mvc2_ready;
            ready_disc[VFS_CVS2] = s.cvs2_ready;
        }
        if (!ready_disc[game]) {
            host_log("setup: verification failed for %s", vfs_game_name[game]);
            return 0;
        }
    }
    if (!ready_disc[VFS_MVC2] || !ready_disc[VFS_CVS2]) return 0;
    if (asked && !done_page()) return 0;
    return direct || host_data_mode() || pick_game(argc, argv);
}
