/* The release check and installer run on a worker. The screen and its input stay on the SDL thread. */
#define _FILE_OFFSET_BITS 64
#include <stdlib.h>

#include "update_check.h"

#include "naomi_host.h"
#include "update_data.h"

#if defined(__linux__)
#include <dirent.h>
#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include <sys/vfs.h>
#include <unistd.h>

#include "input_sdl.h"
#include "menu_font.h"
#include "menu_type.h"
#include "save_replace.h"
#include "setup_view.h"
#include "update_fetch.h"
#include "update_install.h"

enum { HIDDEN, OFFER, DOWNLOADING, FAILED, INSTALLED, CHECKING, CHECK_RESULT };
enum { JOB_CHECK, JOB_INSTALL };
enum { STATUS_MS = 450 };

static int enabled, started, retry_at_front, manual, queued, state, choice, restart;
static char** original_args;
static char *source, *token;
static unsigned test_delay;
static char skip_path[1100], skipped[UPDATE_VERSION_SIZE];
static const char* current = UMVC2_VERSION;
static UpdateTarget target;
static UpdateRelease newer;
static SDL_Thread* worker;
static Uint64 status_since;

static struct {
    int kind, manual, installed;
    unsigned test_delay;
    const char* error;
    UpdateTransfer transfer;
    atomic_int done;
    UpdateRelease release;
    UpdateTarget target;
} job;

static void controls_release(void) {
    input_require_release(0);
    input_require_release(1);
}

static void screen(int next, int row) {
    state = next;
    choice = row;
    controls_release();
}

static int cancelled(void* unused) {
    (void)unused;
    return atomic_load(&job.transfer.stop);
}

/* Check that the executable is inside this AppImage's own mount or runtime extraction. */
static int running_image(UpdateTarget* out) {
    const char* appdir = getenv("APPDIR");
    char mount[PATH_MAX], exe[PATH_MAX];
    struct statfs fs;
    ssize_t length = readlink("/proc/self/exe", exe, sizeof exe - 1);
    if (length <= 0 || length >= sizeof exe - 1 || !appdir || !realpath(appdir, mount) || statfs(mount, &fs)) return 0;
    exe[length] = 0;
    size_t n = strlen(mount);
    if (strncmp(exe, mount, n) || exe[n] != '/') return 0;
    if ((unsigned long)fs.f_type != 0x65735546ul) {
        const char* name = strrchr(mount, '/') + 1;
        if (strncmp(name, "appimage_extracted_", strlen("appimage_extracted_"))) return 0;
    }
    return update_find_target(getenv("APPIMAGE"), out);
}

static void read_skip(char version[UPDATE_VERSION_SIZE]) {
    const char* base = strrchr(skip_path, '/');
    if (!base) return;
    char folder[sizeof skip_path];
    snprintf(folder, sizeof folder, "%.*s", (int)(base + 1 - skip_path), skip_path);
    UpdateBuffer text = {0};
    if (!update_read_local(folder, base + 1, UPDATE_VERSION_SIZE, &job.transfer, &text) &&
        text.size && text.data[text.size - 1] == '\n') {
        text.data[text.size - 1] = 0;
        if (strlen(text.data) == text.size - 1 && update_version_valid(text.data)) strcpy(version, text.data);
    }
    free(text.data);
}

static const char* local_releases(UpdateRelease* best) {
    static const char prefix[] = "umvc2-linux-", suffix[] = ".tar.gz";
    DIR* dir = opendir(source);
    if (!dir) return "CANNOT OPEN LOCAL UPDATE FOLDER";
    struct dirent* item;
    while (!cancelled(NULL) && (item = readdir(dir))) {
        const char* name = item->d_name;
        size_t size = strlen(name), extra = sizeof prefix + sizeof suffix - 2;
        if (size <= extra || size - extra >= UPDATE_VERSION_SIZE || strncmp(name, prefix, sizeof prefix - 1) ||
            strcmp(name + size - sizeof suffix + 1, suffix)) continue;
        char version[UPDATE_VERSION_SIZE], sig[UPDATE_PACKAGE_SIZE + 4];
        size_t n = size - extra;
        memcpy(version, name + sizeof prefix - 1, n);
        version[n] = 0;
        if (!update_version_valid(version) || update_version_compare(version, current) <= 0 ||
            (*best->version && update_version_compare(version, best->version) <= 0)) continue;
        snprintf(sig, sizeof sig, "%s.sig", name);
        if (update_local_file(source, name) && update_local_file(source, sig)) strcpy(best->version, version);
    }
    closedir(dir);
    return NULL;
}

static const char* github_releases(UpdateRelease* best) {
    enum { PAGE_SIZE = 50, MAX_PAGES = 10 };
    for (int page = 1; page <= MAX_PAGES && !cancelled(NULL); ++page) {
        char url[200];
        snprintf(url, sizeof url, UPDATE_API "repos/" UPDATE_REPO "/releases?per_page=%d&page=%d", PAGE_SIZE, page);
        UpdateBuffer reply = {0};
        const char* error = update_fetch(url, token, "application/vnd.github+json", UPDATE_LIST_LIMIT, 0, &job.transfer, &reply);
        int count = error ? 0 : update_release_list(reply.data, reply.size, current, NULL, best);
        free(reply.data);
        if (error) return error;
        if (count < 0) return "MALFORMED RELEASE LIST";
        if (count < PAGE_SIZE) break;
    }
    return NULL;
}

static const char* asset(const char* name, uint64_t id, size_t limit, size_t expected, UpdateBuffer* data) {
    if (source) return update_read_local(source, name, limit, &job.transfer, data);
    char url[260];
    if (token) {
        snprintf(url, sizeof url, UPDATE_API "repos/" UPDATE_REPO "/releases/assets/%" PRIu64, id);
    } else {
        snprintf(url, sizeof url, UPDATE_GITHUB UPDATE_REPO "/releases/download/%s/%s", newer.version, name);
    }
    return update_fetch(url, token, "application/octet-stream", limit, expected, &job.transfer, data);
}

static const char* install(void) {
    char name[UPDATE_PACKAGE_SIZE], sig_name[UPDATE_PACKAGE_SIZE + 4];
    update_package_name(newer.version, name);
    snprintf(sig_name, sizeof sig_name, "%s.sig", name);
    UpdateBuffer sig = {0}, package = {0};
    unsigned char* tar = NULL;
    size_t tar_size, image_size;
    const unsigned char* image;
    const char* error = asset(sig_name, newer.signature_id, 256, 0, &sig);
    if (!error) {
        atomic_store(&job.transfer.percent, 0);
        error = asset(name, newer.package_id, UPDATE_PACKAGE_LIMIT, newer.package_bytes, &package);
    }
    if (!error && !cancelled(NULL)) {
        atomic_store(&job.transfer.percent, 100);
        if (!update_signature(package.data, package.size, name, sig.data, sig.size, UMVC2_UPDATE_KEY))
            error = "PACKAGE SIGNATURE DOES NOT MATCH";
        else if (!cancelled(NULL) && (!update_gunzip(package.data, package.size, &tar, &tar_size) ||
                 !update_tar_image(tar, tar_size, newer.version, &image, &image_size)))
            error = "INVALID UPDATE ARCHIVE";
        else if (!cancelled(NULL)) {
            job.installed = update_swap(&target, image, image_size, cancelled, NULL);
            if (!job.installed) error = "COULD NOT REPLACE THE APPIMAGE";
        }
    }
    free(tar);
    free(package.data);
    free(sig.data);
    return error;
}

static int work(void* unused) {
    (void)unused;
    if (job.kind == JOB_CHECK) {
        if (running_image(&job.target)) {
            char skip[UPDATE_VERSION_SIZE] = "";
            if (!job.manual) read_skip(skip);
            /* The local test can hold the first check open until the attract demo. */
            for (unsigned elapsed = 0; elapsed < job.test_delay && !cancelled(NULL); elapsed += 25) SDL_Delay(25);
            if (!cancelled(NULL))
                job.error = source ? local_releases(&job.release) : github_releases(&job.release);
            if (!strcmp(job.release.version, skip)) job.release = (UpdateRelease){0};
        } else if (source || job.manual) {
            job.error = "START THE GAME FROM ITS APPIMAGE";
        }
    } else {
        job.error = install();
    }
    atomic_store(&job.done, 1);
    return 0;
}

static int launch(int kind, int by_hand) {
    job.kind = kind;
    job.manual = by_hand;
    job.test_delay = test_delay;
    test_delay = 0;
    job.release = (UpdateRelease){0};
    job.target = (UpdateTarget){0};
    job.installed = 0;
    job.error = NULL;
    atomic_store(&job.transfer.stop, 0);
    atomic_store(&job.transfer.percent, 0);
    atomic_store(&job.done, 0);
    worker = SDL_CreateThread(work, kind == JOB_CHECK ? "update-check" : "update-install", NULL);
    return worker != NULL;
}

static void collect(int stop) {
    if (!worker) return;
    if (stop && !atomic_load(&job.done)) atomic_store(&job.transfer.stop, 1);
    else if (!atomic_load(&job.done)) return;
    SDL_WaitThread(worker, NULL);
    worker = NULL;
    if (job.kind == JOB_CHECK) {
        if (cancelled(NULL)) {
            if (!job.manual) {
                started = 0;
                retry_at_front = 1;
            }
            if (state == CHECKING) screen(HIDDEN, 0);
            return;
        }
        if (job.error) {
            host_log("update: %s", job.error);
        } else if (*job.release.version) {
            newer = job.release;
            target = job.target;
            queued = 1;
            host_log("update: version %s available (running %s)", newer.version, UMVC2_VERSION);
        } else if (*job.target.path) {
            host_log("update: running %s, no newer release to offer", UMVC2_VERSION);
        }
        if (state == CHECKING) screen(queued || stop ? HIDDEN : CHECK_RESULT, 0);
        return;
    }
    if (job.installed) {
        host_log("update: version %s installed%s", newer.version, job.installed == 2 ? " (directory sync failed)" : "");
        if (stop) screen(HIDDEN, 0);
        else screen(INSTALLED, 1);
    } else if (cancelled(NULL) || stop) {
        host_log("update: download cancelled");
        screen(HIDDEN, 0);
    } else {
        host_log("update: %s", job.error);
        screen(FAILED, 0);
    }
}

void update_init(int argc, char** argv) {
    if (getenv("MVC2_FRAMES") || getenv("MVC2_HEADLESS")) return;
    const char* from = getenv("UMVC2_UPDATE_FROM");
    const char* test_version = getenv("UMVC2_UPDATE_TEST_VERSION");
    if (!update_version_valid(current)) {
        if (!from || !update_version_valid(test_version)) return;
        current = test_version;
    }
    original_args = malloc(((size_t)argc + 1) * sizeof *original_args);
    if (!original_args) return;
    memcpy(original_args, argv, ((size_t)argc + 1) * sizeof *argv);
    if (from && *from) source = strdup(from);
    const char* delay = source ? getenv("UMVC2_UPDATE_TEST_DELAY_MS") : NULL;
    if (delay) {
        unsigned long ms = strtoul(delay, NULL, 10);
        if (ms <= 60000) test_delay = (unsigned)ms;
    }
    const char* auth = getenv("UMVC2_UPDATE_TOKEN");
    if (auth && *auth && !source) token = strdup(auth);
}

void update_window_ready(void) {
    const char* driver = SDL_GetCurrentVideoDriver();
    enabled = original_args && driver && strcmp(driver, "dummy") && strcmp(driver, "offscreen");
    if (enabled) snprintf(skip_path, sizeof skip_path, "%s", host_save_path("update.skip"));
}

int update_check_disabled(void) { return !enabled || worker != NULL || state != HIDDEN || !!job.installed; }

void update_check_manual(void) {
    if (!update_check_disabled()) manual = 1;
}

/* Called for the local front end and for the lobby while it is waiting for a peer. */
int update_turn(int front) {
    if (!enabled) return 0;
    int busy_screen = state == DOWNLOADING || state == CHECKING;
    if (worker && (!busy_screen || SDL_GetTicks() - status_since >= STATUS_MS)) collect(0);
    if (state == HIDDEN && !worker && !job.installed &&
        (manual || (!started && (!retry_at_front || front) && config_on("update_check") != 0))) {
        int by_hand = manual;
        queued = manual = 0;
        started = 1;
        if (by_hand) {
            status_since = SDL_GetTicks();
            screen(CHECKING, 0);
        }
        if (!launch(JOB_CHECK, by_hand)) {
            job.error = "COULD NOT START RELEASE CHECK";
            host_log("update: %s", job.error);
            if (by_hand) screen(CHECK_RESULT, 0);
        }
    }
    if (front && queued && !worker && state == HIDDEN) {
        queued = 0;
        screen(OFFER, 1);
    }
    return front && state != HIDDEN;
}

void update_leave(void) {
    collect(1);
    if (state != HIDDEN) screen(HIDDEN, 0);
}

static void download(void) {
    status_since = SDL_GetTicks();
    screen(DOWNLOADING, 0);
    if (!launch(JOB_INSTALL, 0)) {
        job.error = "COULD NOT START DOWNLOAD";
        screen(FAILED, 0);
    }
}

static void skip_version(void) {
    if (!strcmp(skipped, newer.version)) return;
    char text[UPDATE_VERSION_SIZE + 1];
    int n = snprintf(text, sizeof text, "%s\n", newer.version);
    if (*skip_path && save_replace(skip_path, text, (size_t)n)) strcpy(skipped, newer.version);
    else host_log("update: COULD NOT SAVE SKIPPED VERSION");
}

int update_event(const SDL_Event* e) {
    if (e->type == SDL_EVENT_QUIT) return 0;
    if (state == HIDDEN || restart) return 1;
    int back = input_event_action(e, ACT_BACK), confirm = input_event_action(e, ACT_CONFIRM);
    if (state == DOWNLOADING || state == CHECKING) {
        if (back || confirm) atomic_store(&job.transfer.stop, 1);
        return 1;
    }
    int rows = state == OFFER ? 3 : state == CHECK_RESULT ? 1 : 2;
    if (input_event_action(e, ACT_UP)) choice = (choice + rows - 1) % rows;
    else if (input_event_action(e, ACT_DOWN)) choice = (choice + 1) % rows;
    if (back || confirm) {
        if (!back && choice == 0 && (state == OFFER || state == FAILED)) {
            download();
        } else if (!back && choice == 0 && state == INSTALLED) {
            restart = 1;
        } else {
            if (!back && state == OFFER && choice == 2) skip_version();
            screen(HIDDEN, 0);
        }
    }
    return 1;
}

static void center_line(uint32_t* pixels, int w, int h, int y, int height, uint32_t color, const char* text) {
    if (type_ready()) {
        const TypeStyle style = { color, color, 0xff0a1323, 2 };
        float fitted = type_fit((float)height, 550, text);
        type_draw(pixels, w, h, 1, (w - type_width(fitted, text)) / 2, (float)y, fitted, &style, text);
    } else {
        int count = (int)strlen(text), scale = height >= 20 ? 3 : 2;
        while (scale > 1 && count * 6 * scale > 550) --scale;
        menu_text(pixels, w, h, (w - count * 6 * scale + scale) / 2, y, text, color, scale);
    }
}

void update_draw(uint32_t* pixels, int w, int h) {
    static const char* const offer[] = { "DOWNLOAD AND INSTALL", "NOT NOW", "SKIP THIS VERSION" };
    static const char* const progress[] = { "CANCEL" };
    static const char* const failure[] = { "TRY AGAIN", "CLOSE" };
    static const char* const installed[] = { "RESTART NOW", "LATER" };
    static const char* const close[] = { "CLOSE" };
    const char* const* rows = offer;
    const char* detail = NULL;
    char title[128], percent[UPDATE_VERSION_SIZE + 32], version[UPDATE_VERSION_SIZE];
    snprintf(version, sizeof version, "%s", state == CHECK_RESULT ? UMVC2_VERSION : newer.version);
    for (char* p = version; *p; ++p)
        if (*p >= 'a' && *p <= 'z') *p -= 'a' - 'A';
    int count = 3, amount = -1;
    switch (state) {
    case OFFER:
        snprintf(title, sizeof title, "VERSION %s IS AVAILABLE", version);
        break;
    case DOWNLOADING:
        snprintf(title, sizeof title, "INSTALLING VERSION %s", version);
        amount = atomic_load(&job.transfer.percent);
        snprintf(percent, sizeof percent, "%s   %d%%", cancelled(NULL) ? "CANCELLING" :
                 amount < 100 ? "DOWNLOADING" : "VERIFYING AND INSTALLING", amount);
        detail = percent;
        rows = progress;
        count = 1;
        break;
    case FAILED:
        snprintf(title, sizeof title, "UPDATE FAILED");
        detail = job.error;
        rows = failure;
        count = 2;
        break;
    case INSTALLED:
        snprintf(title, sizeof title, "VERSION %s IS INSTALLED", version);
        detail = "RESTART NOW TO APPLY IT?";
        rows = installed;
        count = 2;
        break;
    case CHECKING:
        snprintf(title, sizeof title, "%s", cancelled(NULL) ? "CANCELLING" : "CHECKING FOR UPDATES");
        rows = progress;
        count = 1;
        break;
    case CHECK_RESULT:
        if (job.error) {
            snprintf(title, sizeof title, "COULD NOT CHECK FOR UPDATES");
            detail = !strcmp(job.error, "GITHUB ANSWERED 404") ? "NO RELEASES AVAILABLE" : job.error;
        } else {
            snprintf(title, sizeof title, "THIS IS THE LATEST VERSION");
            snprintf(percent, sizeof percent, "VERSION %s", version);
            detail = percent;
        }
        rows = close;
        count = 1;
        break;
    default:
        return;
    }
    for (int i = 0; i < w * h; ++i)
        pixels[i] = 0xff000000u | ((pixels[i] >> 2) & 0x3f3f3fu);
    for (int y = 91; y < 389; ++y) {
        uint32_t color = y < 95 || y >= 385 ? 0xff52c9ee : y < 168 ? 0xff17284b : 0xff102341;
        for (int x = w / 2 - 293; x < w / 2 + 293; ++x)
            pixels[y * w + x] = color;
    }
    center_line(pixels, w, h, 116, 23, 0xffffdc69, title);
    if (detail) center_line(pixels, w, h, 179, 16, 0xffecfaff, detail);
    if (amount >= 0) {
        for (int y = 218; y < 230; ++y)
            for (int x = 0; x < 350; ++x)
                pixels[y * w + w / 2 - 175 + x] = x < 350 * amount / 100 ? 0xff52c9ee : 0xff0a162c;
    }
    int top = state == OFFER ? 182 : state == DOWNLOADING ? 254 : 226;
    for (int i = 0; i < count; ++i) {
        int y = top + i * 48;
        if (i == choice) {
            for (int j = y; j < y + 36; ++j)
                for (int x = w / 2 - 225; x < w / 2 + 225; ++x)
                    pixels[j * w + x] = 0xff265785;
        }
        center_line(pixels, w, h, y + 8, 18, i == choice ? 0xffffdc69 : 0xffffffff, rows[i]);
    }
    ActionHint hints[MAX_ACTION_HINTS] = {0};
    int player = input_last_player();
    int busy = state == DOWNLOADING || state == CHECKING;
    int n = input_hint(&hints[0], player, ACT_CONFIRM, busy ? "CANCEL" : "SELECT");
    if (!busy) input_hint(&hints[n], player, ACT_BACK, "BACK");
    setup_draw_hints(pixels, w / 2, 352, hints);
}

int update_restart_requested(void) { return restart; }

void update_keep_playing(void) {
    restart = 0;
    if (state == INSTALLED) screen(INSTALLED, 1);
}

void update_shutdown(int relaunch) {
    update_leave();
    if (relaunch && restart) {
        host_log("update: restarting into version %s", newer.version);
        update_exec(target.path, original_args);
        host_log("update: RESTART FAILED, OPEN THE APPIMAGE AGAIN");
    }
    if (token) {
        volatile char* secret = token;
        for (size_t i = 0, length = strlen(token); i < length; ++i) secret[i] = 0;
    }
    free(token);
    free(source);
    free(original_args);
}

#else

void update_init(int argc, char** argv) { (void)argc; (void)argv; }
void update_window_ready(void) {}
int update_check_disabled(void) { return getenv("MVC2_FRAMES") != NULL; }
void update_check_manual(void) {
    static const char page[] = "https://github.com/" UPDATE_REPO "/releases";
    if (!SDL_SUCCEEDED(SDL_OpenURL(page))) host_log("update: could not open %s (%s)", page, SDL_GetError());
}
int update_turn(int front) { (void)front; return 0; }
void update_leave(void) {}
int update_event(const SDL_Event* event) { (void)event; return 0; }
void update_draw(uint32_t* pixels, int width, int height) { (void)pixels; (void)width; (void)height; }
int update_restart_requested(void) { return 0; }
void update_keep_playing(void) {}
void update_shutdown(int restart) { (void)restart; }

#endif
