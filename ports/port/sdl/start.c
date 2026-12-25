/*
 * start.c  Starting the Dreamcast version, from the USA disc's data found, and umvc2.cfg
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sdl_front.h"

#include "naomi_host.h"
#include "save_replace.h"
#include "setup_discs.h"
#if !defined(__3DS__) || defined(CTR_SOFT)
#include "rd.h"
#endif
#ifdef MVC2_DC_HOLD
#include "disc_hold.h"
#endif
#ifdef MVC2_NETPLAY
#include "net_play.h"
#endif

#define CONFIG "umvc2.cfg"

/* Additional player actions and unknown keys must not displace later settings.
   Keep each entry at a stable address because callers retain config_get results. */
typedef struct ConfigEntry {
    struct ConfigEntry *next;
    int pending, written;
    char value[1024];
    char key[];
} ConfigEntry;
static ConfigEntry *config;
static char config_path[1100];
static char folder[1100];
static int config_deferred;
static int config_wait; /* Frames until save, 0 when idle, or -1 until an explicit retry. */

#define CONFIG_QUIET_FRAMES 30

static const char* launcher_data(void) {
    const char* env = getenv("RECOMPLAUNCHER_DATA");
    return env != NULL && env[0] != 0 ? env : NULL;
}

/* the executable's folder (the AppImage's), with its slash; "" when it can't be told */
const char* host_install_dir(void) {
    static char base[1024];
    static int invalid;
    if (!invalid && base[0] == 0) {
        const char* appimage = getenv("APPIMAGE");
        const char* slash = appimage != NULL ? strrchr(appimage, '/') : NULL;
        if (slash != NULL) {
            /* an AppImage runs from a mount of its own: the folder that holds it */
            size_t n = (size_t)(slash + 1 - appimage);
            invalid = n >= sizeof base;
            if (!invalid)
                memcpy(base, appimage, n);
        } else {
#ifdef MVC2_SDL3
            const char* b = SDL_GetBasePath();
#else
            char* b = SDL_GetBasePath();
#endif
            invalid = !b || !*b || strlen(b) >= sizeof base;
            if (!invalid)
                strcpy(base, b);
#ifndef MVC2_SDL3
            SDL_free(b);
#endif
        }
    }
    return invalid ? "" : base;
}

/* path, or when it is relative, path in the folder the player's files are kept in: the executable's, or with
   RecompLauncher's RECOMPLAUNCHER_DATA set, that one (nothing is written into an install it manages) */
static const char* beside_exe(const char* path, char* buf, size_t size) {
    static char mine[1100];
    const char* base = launcher_data();
    if (path[0] == '/' || path[0] == '\\' || (path[0] != 0 && path[1] == ':')) {
        return path;
    }
    if (base != NULL) {
        size_t n = strlen(base);
        int slash = base[n - 1] == '/' || base[n - 1] == '\\';
        if ((size_t)snprintf(mine, sizeof mine, "%s%s", base, slash ? "" : "/") >= sizeof mine)
            mine[0] = 0;
        base = mine;
    } else {
        base = host_install_dir();
    }
    if (base[0] == 0 || strlen(base) + strlen(path) >= size)
        buf[0] = 0;
    else
        snprintf(buf, size, "%s%s", base, path);
    return buf;
}

const char* host_save_path(const char* name) {
    static char buf[1100];
    return beside_exe(name, buf, sizeof buf);
}

/* the typed folders of the game's files (dc_vfs.h) */
const char* host_data_dir(void) {
    static char dir[1100];
    setup_data_dir(host_install_dir(), dir, sizeof dir);
    return dir;
}

/* Import a profile file only if its new name is free. Keep the source usable
   by older builds. The snapshot check also protects a concurrent first run. */
static void seed_file(const char* from, const char* to, long expected) {
    FILE* file;
    int replaced;
    long size;
    if (save_open_read(to, &file) != 0) {
        if (file)
            fclose(file);
        return;
    }
    if (save_open_read(from, &file) != 1)
        return;
    if (fseek(file, 0, SEEK_END) == 0 && (size = ftell(file)) >= 0 &&
        size <= 4 * 1024 * 1024 && (!expected || size == expected) && fseek(file, 0, SEEK_SET) == 0) {
        unsigned char* bytes = malloc((size_t)size + 1);
        if (bytes && fread(bytes, 1, size, file) == (size_t)size && fgetc(file) == EOF && !ferror(file))
            save_replace_snapshot(to, bytes, size, NULL, &replaced);
        free(bytes);
    }
    fclose(file);
}

static void seed_profile(void) {
    static const char* const places[] = { "", "../", "../../" };
    const char* data = launcher_data();
    char path[1100];
    if (data)
        vfs_mkdirs(data);
    seed_file(host_save_path("mvc2.cfg"), config_path, 0);
    if (!getenv("MVC2_FRAMES")) {
        beside_exe("vmu_save_A1.bin", path, sizeof path);
        seed_file(path, host_save_path("savegame.bin"), 128 * 1024);
        beside_exe("mvc2_colors.json", path, sizeof path);
        seed_file(path, host_save_path("umvc2_colors.json"), 0);
    }
    /* A launcher-managed profile gets its own copy of the packaged settings. */
    if (data && *host_install_dir()) {
        for (unsigned i = 0; i < sizeof places / sizeof places[0]; i++) {
            if ((size_t)snprintf(path, sizeof path, "%s%s" CONFIG, host_install_dir(), places[i]) < sizeof path)
                seed_file(path, config_path, 0);
        }
    }
}

static char* parse_line(char* line, char** value) {
    char* eq = strchr(line, '=');
    char *k, *v, *end;
    if (line[0] == '#' || eq == NULL) {
        return NULL;
    }
    *eq = 0;
    for (k = line; *k == ' ' || *k == '\t'; k++) {
    }
    for (end = eq; end > k && (end[-1] == ' ' || end[-1] == '\t'); end--) {
    }
    *end = 0;
    for (v = eq + 1; *v == ' ' || *v == '\t'; v++) {
    }
    for (end = v + strcspn(v, "\r\n"); end > v && (end[-1] == ' ' || end[-1] == '\t'); end--) {
    }
    *end = 0;
    *value = v;
    return k;
}

static ConfigEntry *find_key(const char* key) {
    ConfigEntry *entry;
    for (entry = config; entry != NULL; entry = entry->next) {
        if (strcmp(entry->key, key) == 0) {
            return entry;
        }
    }
    return NULL;
}

static ConfigEntry *keep(const char* key, const char* value) {
    ConfigEntry *entry = find_key(key);
    if (entry == NULL) {
        size_t n = strlen(key) + 1;
        entry = calloc(1, sizeof *entry + n);
        if (entry == NULL) {
            return NULL;
        }
        memcpy(entry->key, key, n);
        entry->next = config;
        config = entry;
    }
    if (value != entry->value)
        snprintf(entry->value, sizeof entry->value, "%s", value);
    return entry;
}

static void read_config(void) {
    char line[1100];
    int continuation = 0;
    FILE* f;
    beside_exe(CONFIG, config_path, sizeof config_path);
    seed_profile();
    if (save_open_read(config_path, &f) != 1)
        return;
    while (fgets(line, sizeof line, f) != NULL) {
        char* v;
        int more = strchr(line, '\n') == NULL && !feof(f);
        char* k = continuation || more ? NULL : parse_line(line, &v);
        continuation = more;
        ConfigEntry *existing = k ? find_key(k) : NULL;
        if (k && (!existing || !existing->pending)) {
            keep(k, v);
        }
    }
    fclose(f);
}

/* for main_sdl.c's log = off and console = yes, before the data is looked for */
void config_read(void) {
    read_config();
}

/* off, no, false or 0, in any case */
static int word_off(const char* v) {
    static const char* const offs[] = { "off", "no", "false", "0" };
    unsigned i;
    for (i = 0; i < sizeof offs / sizeof offs[0]; i++) {
        const char *a = v, *b = offs[i];
        while (*a != 0 && *b != 0 && (*a | 0x20) == *b) {
            a++, b++;
        }
        if (*a == 0 && *b == 0) {
            return 1;
        }
    }
    return 0;
}

/* log = off in umvc2.cfg, or MVC2_LOG=off for a run: no log written */
int config_log_off(void) {
    const char* e = getenv("MVC2_LOG");
    if (e == NULL) {
        e = config_get("log");
    }
    return e != NULL && word_off(e);
}

const char* config_get(const char* key) {
    const ConfigEntry *entry = find_key(key);
    return entry != NULL && entry->value[0] != 0 ? entry->value : NULL;
}

/* rate: arcade (the board at 31 kHz: 852 by 530 at 27 MHz), arcade15 (at 15 kHz: 852 by 537 interlaced at 13.5 MHz,
   a frame each field), dc (858 by 525 at 27 MHz, the default) or 57 to 61; MVC2_FPS, for a test, any (0 as fast as
   it goes) */
double config_rate(void) {
    const char* fps = getenv("MVC2_FPS");
    const char* r = config_get("rate");
    double hz;
    if (fps != NULL) {
        return atof(fps);
    }
    if (r != NULL && strcmp(r, "arcade") == 0) {
        return 27000000.0 / (852.0 * 530.0);
    }
    if (r != NULL && strcmp(r, "arcade15") == 0) {
        return 2 * 13500000.0 / (852.0 * 537.0);
    }
    hz = r != NULL ? atof(r) : 0;
    return hz >= 57 && hz <= 61 ? hz : 27000000.0 / (858.0 * 525.0);
}

int config_on(const char* key) {
    const char* v = config_get(key);
    return v != NULL && strcmp(v, "on") == 0 ? 1 : v != NULL && strcmp(v, "off") == 0 ? 0 : -1;
}

/* Rebuild only edited lines. Unknown settings, comments, ordering and line endings survive. */
static int add_text(char **text, size_t *length, const char *data, size_t size) {
    if (size > SIZE_MAX - *length - 1)
        return 0;
    char *grown = realloc(*text, *length + size + 1);
    if (!grown)
        return 0;
    memcpy(grown + *length, data, size);
    *length += size;
    grown[*length] = 0;
    *text = grown;
    return 1;
}

static int add_setting(char **text, size_t *length, ConfigEntry *entry) {
    char line[1100];
    int n = snprintf(line, sizeof line, "%s = %s\n", entry->key, entry->value);
    if (n < 0 || (size_t)n >= sizeof line || !add_text(text, length, line, (size_t)n))
        return 0;
    entry->written = 1;
    return 1;
}

int config_flush(void) {
    static const char header[] = "# where the disc is (dc=), and the settings\n";
    ConfigEntry *entry;
    FILE *file;
    char *text = NULL;
    size_t length = 0;
    int pending = 0, ok = 0;
    for (entry = config; entry; entry = entry->next) {
        entry->written = 0;
        pending |= entry->pending;
    }
    if (!pending)
        return 1;
    config_wait = -1;
    if (save_open_read(config_path, &file) < 0)
        return 0;
    if (file) {
        char line[1100], copy[1100];
        int continued = 0;
        for (;;) {
            char *value, *key;
            size_t n = 0;
            int c = EOF;
            while (n < sizeof line - 1 && (c = fgetc(file)) != EOF) {
                if (!c) /* a corrupt text file must not turn into a partial write */
                    goto out;
                line[n++] = (char)c;
                if (c == '\n')
                    break;
            }
            if (!n)
                break;
            memcpy(copy, line, n);
            copy[n] = 0;
            int more = c != EOF && c != '\n';
            key = continued || more ? NULL : parse_line(copy, &value);
            continued = more;
            entry = key ? find_key(key) : NULL;
            if (entry && entry->pending) {
                if (!entry->written && !add_setting(&text, &length, entry))
                    goto out;
            } else if (!add_text(&text, &length, line, n)) {
                goto out;
            }
        }
        int error = ferror(file);
        int closed = fclose(file);
        file = NULL;
        if (error || closed)
            goto out;
    }
    if (!length && !add_text(&text, &length, header, sizeof header - 1))
        goto out;
    for (entry = config; entry; entry = entry->next) {
        if (entry->pending && !entry->written) {
            if (length && text[length - 1] != '\n' && !add_text(&text, &length, "\n", 1))
                goto out;
            if (!add_setting(&text, &length, entry))
                goto out;
        }
    }
    ok = save_replace(config_path, text, length);
    if (ok) {
        for (entry = config; entry; entry = entry->next)
            entry->pending = 0;
        config_wait = 0;
    }
out:
    if (file)
        fclose(file);
    free(text);
    return ok;
}

void config_defer(int enabled) {
    config_deferred = enabled;
}

int config_tick(void) {
    if (config_deferred && config_wait > 0 && --config_wait == 0)
        return config_flush();
    return 1;
}

int config_set(const char* key, const char* value) {
    if (!key || !*key || !value || strlen(value) >= sizeof config->value ||
        strlen(key) + strlen(value) + 4 >= 1100)
        return 0;
    ConfigEntry *entry = find_key(key);
    if (entry && strcmp(entry->value, value) == 0)
        return config_deferred || !entry->pending || config_flush();
    entry = keep(key, value);
    if (!entry)
        return 0;
    entry->pending = 1;
    if (config_deferred) {
        if (config_wait >= 0)
            config_wait = CONFIG_QUIET_FRAMES;
        return 1;
    }
    return config_flush();
}

static char told[4000];
static int why;
static const char* path;

int pick_why(void) {
    return why;
}

const char* pick_message(void) {
    return told;
}

static int data_mode;       /* the disc's files are the data folder's */

int host_data_mode(void) {
    return data_mode;
}

/* --prepare (RecompLauncher's step, or a script's): the discs' files into the data folder with no window, lines on
   stdout; the exit code, or -1 when it was not asked for */
int host_prepare(int argc, char** argv) {
    SetupArgs a;
    setup_parse_args(argc, argv, &a);
    if (!a.prepare)
        return -1;
    read_config();
    return setup_prepare(&a, host_data_dir(), stdout);
}

/* before a restart clears the host's layers: the threads that use them stopped, and rd_soft's memory let go of */
static void stop_threads(void) {
#ifdef MVC2_DC_HOLD
    disc_hold_pause();
#endif
#if !defined(__3DS__) || defined(CTR_SOFT)
    rd_soft_stop();
#endif
}

/* the disc's files from the command line's folder or MVC2_DC_DISC, read where they are; else from the data folder
   that setup fills (setup_screen.c); --dc is accepted and ignored (the arcade version is gone) */
int pick_game(int argc, char** argv) {
    const char* arg = NULL;
    const char* missing;
    int i;
    told[0] = 0;
    why = PICK_QUIT;
    host_stop_hook = stop_threads;
    for (i = 1; i < argc; i++) {
        int words;
        if (setup_is_option(argv[i], &words)) {
            i += words - 1;
        } else if (strcmp(argv[i], "--dc") != 0) {
            arg = argv[i];
        }
    }
    read_config();
    data_mode = 0;
    /* MVC2_NO_SETUP=1: as before the data folder, from dc= or disc */
    if (arg == NULL && getenv("MVC2_DC_DISC") == NULL &&
        (getenv("MVC2_NO_SETUP") == NULL || atoi(getenv("MVC2_NO_SETUP")) == 0)) {
        path = host_data_dir();
        if (!vfs_open(path) || !vfs_ready(VFS_MVC2, 0)) {
            why = PICK_SETUP;
            snprintf(told, sizeof told,
                     "The game needs the files of your USA Dreamcast disc in %s. Start it and choose your disc, give "
                     "it with --disc PATH, or put it in the disc folder beside the game.\n", path);
            host_log("%s", told);
            return 0;
        }
        data_mode = 1;
        host_log("Dreamcast version, from the data folder %s", path);
        return 1;
    }
    path = arg != NULL ? arg
           : getenv("MVC2_DC_DISC") != NULL ? getenv("MVC2_DC_DISC")
           : beside_exe(config_get("dc") != NULL ? config_get("dc") : "disc", folder, sizeof folder);
    missing = dc_disc_check(path);
    if (missing != NULL) {
        why = PICK_NO_DC;
        snprintf(told, sizeof told,
                 "The game needs the USA Dreamcast disc: an image of it (.chd, .gdi, .cue or .iso), or its files "
                 "(1ST_READ.BIN and the rest), in %s (or set dc= in " CONFIG ", or MVC2_DC_DISC, or give the folder). "
                 "%s is missing there, or the wrong size.\n",
                 path, missing);
        host_log("%s", told);
        return 0;
    }
    host_log("Dreamcast version, from %s", path);
    return 1;
}

#ifdef MVC2_DC
/* the window's title says how far it is, and the window keeps answering */
static void unpack_progress(uint32_t done, uint32_t total) {
    static uint32_t shown = ~0u;
    uint32_t pct = total > 0 ? (uint32_t)((uint64_t)done * 100 / total) : 0;
    SDL_Window* w = SDL_GetKeyboardFocus();
    char title[100];
    SDL_PumpEvents();
    if (pct != shown && w != NULL) {
        shown = pct;
        snprintf(title, sizeof title, "%s: unpacking the disc's files, %u%%", game_title(), (unsigned)pct);
        SDL_SetWindowTitle(w, title);
    }
}

/* the disc's files from the image in dir, once; 0 when they could not be had */
static int unpack_disc(const char* dir) {
    const char* image = dc_image_find(dir);
    const char* err;
    const char* missing;
    static char text[1500];
    err = dc_image_unpack(dir, unpack_progress);
    if (SDL_GetKeyboardFocus() != NULL) {
        SDL_SetWindowTitle(SDL_GetKeyboardFocus(), game_title());
    }
    if (err != NULL && image != NULL) {
        /* a CHD that can't be unpacked (its folder read-only or full) read in place, as before */
        dc_gd_chd_in_place();
        if (dc_gd_mount(dir)) {
            host_log("disc: %s not unpacked (%s): read in place", image, err);
            return 1;
        }
    }
    missing = err == NULL ? dc_disc_missing(dir) : NULL;
    if (err == NULL && missing == NULL) {
        return 1;
    }
    if (err != NULL) {
        snprintf(text, sizeof text, "The disc image in %s could not be unpacked: %s.", dir, err);
    } else {
        snprintf(text, sizeof text,
                 "The disc image in %s is not the USA Dreamcast disc: %s is missing from it, or the wrong size.", dir,
                 missing);
    }
    host_log("%s", text);
    why = PICK_BAD_DISC;
    if (getenv("MVC2_FRAMES") == NULL) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, game_title(), text, NULL);
    }
    return 0;
}
#endif

const char* game_title(void) {
    return "Ultimate Marvel Vs. Capcom 2";
}

int start_game(void) {
    const char* unlock = getenv("MVC2_UNLOCK");
    /* again at each start: a restart clears it */
    if (unlock != NULL) {
        host_unlock = atoi(unlock) != 0;
    } else {
        unlock = getenv("MVC2_FRAMES") == NULL ? config_get("unlock") : NULL;
        host_unlock = unlock != NULL && strcmp(unlock, "all") == 0;
    }
#ifdef MVC2_NETPLAY
    net_settings(&host_unlock);
#endif
    HOST_CRUMB("checking the disc's files");
    if (data_mode) {
        dc_gd_use_vfs(path);
    } else {
        /* MVC2_UNPACK_AGAIN=1 (tests): the image unpacked even over its files */
        int again = getenv("MVC2_UNPACK_AGAIN") != NULL && atoi(getenv("MVC2_UNPACK_AGAIN")) != 0 &&
                    dc_image_find(path) != NULL;
        if (!dc_gd_mount(path) && (again || dc_disc_missing(path) != NULL) && !unpack_disc(path)) {
            return 0;
        }
    }
    HOST_CRUMB("host_keep_program");
    host_keep_program(&dc_program);
    HOST_CRUMB("dc_init");
    if (!dc_init(&dc_program, path)) {
        return 0;
    }
#ifdef MVC2_DC_HOLD
    disc_hold_start(path);
#endif
    return 1;
}

int game_is_dc(void) {
    return 1;
}

/* netplay: the other side's version, which has to be the Dreamcast's too */
int game_take(int dc) {
    return dc != 0;
}

/* the running game's data, for netplay: the Dreamcast's 1ST_READ.BIN */
uint64_t game_data_id(void) {
    static unsigned char buf[4096];
    uint64_t h = 1469598103934665603ull;
    uint32_t k;
    long size = 0, at;
    DC_FILE* f = dc_file_open(dc_gd_path("1ST_READ.BIN"), &size);
    if (f == NULL) {
        return 0;
    }
    for (at = 0; at < size; at += (long)sizeof buf) {
        size_t n = dc_file_read(f, at, buf, sizeof buf);
        for (k = 0; k < n; k++) {
            h = (h ^ buf[k]) * 1099511628211ull;
        }
    }
    dc_file_close(f);
    return h ^ (uint64_t)size;
}
