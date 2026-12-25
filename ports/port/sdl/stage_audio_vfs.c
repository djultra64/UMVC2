/* stage_audio_vfs.c  Where the CvS2 audio files come from: the one place to switch. Weak, so a strong
   stage_audio_vfs_size / stage_audio_vfs_read elsewhere (an extracted-files layer) replaces both without edits.
   By default the player's own CvS2 disc image, the one the stage mods use (a .chd, .gdi or .cue in mods/stages or in
   one of its folders, else MVC2_STAGE_DISC), read through dc_image.c's dc_other_*. MVC2_CVS2_FILES=<folder of the
   disc's files> reads that folder instead. Called from the game's thread and the music worker's. */
#include "stage_audio.h"
#include "naomi_host.h"
#include "dc_vfs.h"

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

/* a weak definition in PE does not serve the other objects' references: binutils links them against nothing */
#ifdef _WIN32
#define WEAK
#else
#define WEAK __attribute__((weak))
#endif

/* one lock for everything below and the one open image */
#include <pthread.h>
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
#define LOCK() pthread_mutex_lock(&lock)
#define UNLOCK() pthread_mutex_unlock(&lock)
static char stages[1400];       /* mods/stages */
static DC_OTHER *disc;
static int searched;

static void forget(void) {
    if (disc) dc_other_close(disc);
    disc = NULL;
    searched = 0;
}

void stage_audio_vfs_dir(const char *stages_dir) {
    LOCK();
    forget();
    snprintf(stages, sizeof stages, "%s", stages_dir ? stages_dir : "");
    UNLOCK();
}

static int is_image(const char *name) {
    size_t n = strlen(name);
    if (n < 5 || name[n - 4] != '.') return 0;
    char e[4] = { (char)tolower((unsigned char)name[n - 3]), (char)tolower((unsigned char)name[n - 2]),
                  (char)tolower((unsigned char)name[n - 1]), 0 };
    return !strcmp(e, "chd") || !strcmp(e, "gdi") || !strcmp(e, "cue");
}

/* a CvS2 image has the first stage's music in its root */
static DC_OTHER *try_image(const char *path) {
    DC_OTHER *o = dc_other_open(path);
    if (o && dc_other_size(o, "ADX_ST00.BIN") <= 0) {
        dc_other_close(o);
        o = NULL;
    }
    if (o) host_log("stage audio: CvS2 files from %s", path);
    return o;
}

static int by_name(const void *a, const void *b) {
    return strcmp((const char *)a, (const char *)b);
}

/* the folder's images in name order, and (depth 0) those of its folders, as stage_mods.c looks for them */
static DC_OTHER *search(const char *dir, int depth) {
    enum { ENTRIES = 128, NAME = 256 };
    DIR *d = opendir(dir);
    if (!d) return NULL;
    char (*names)[NAME] = malloc((size_t)ENTRIES * NAME);
    int n = 0;
    struct dirent *entry;
    while (names && n < ENTRIES && (entry = readdir(d)) != NULL)
        if (entry->d_name[0] != '.' && strlen(entry->d_name) < NAME) strcpy(names[n++], entry->d_name);
    closedir(d);
    DC_OTHER *found = NULL;
    if (names) qsort(names, (size_t)n, NAME, by_name);
    for (int i = 0; i < n && !found; i++) {
        char path[1700];
        struct stat st;
        if (snprintf(path, sizeof path, "%s/%s", dir, names[i]) >= (int)sizeof path || stat(path, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) {
            if (depth == 0) found = search(path, 1);
        } else if (is_image(names[i])) {
            found = try_image(path);
        }
    }
    free(names);
    return found;
}

/* with the lock held */
static DC_OTHER *the_disc(void) {
    if (!searched) {
        searched = 1;
        if (!*stages) snprintf(stages, sizeof stages, "%s", host_save_path("mods/stages"));
        disc = search(stages, 0);
        const char *elsewhere = getenv("MVC2_STAGE_DISC");
        if (!disc && elsewhere && *elsewhere) disc = try_image(elsewhere);
    }
    return disc;
}

static const char *test_folder(void) {
    const char *dir = getenv("MVC2_CVS2_FILES");
    return dir && *dir ? dir : NULL;
}

static FILE *open_named(const char *dir, const char *name) {
    char path[1500];
    if (strchr(name, '/') || strchr(name, '\\') || strstr(name, "..")) return NULL;
    if (snprintf(path, sizeof path, "%s/%s", dir, name) >= (int)sizeof path) return NULL;
    return fopen(path, "rb");
}

WEAK long stage_audio_vfs_size(const char *game, const char *name) {
    const char *dir = test_folder();
    long size = -1;
    if (strcmp(game, "cvs2") != 0) return -1;
    if (dir) {
        FILE *f = open_named(dir, name);
        if (f) {
            if (fseek(f, 0, SEEK_END) == 0) size = ftell(f);
            fclose(f);
        }
        return size;
    }
    if (vfs_size(VFS_CVS2, name) >= 0) return vfs_size(VFS_CVS2, name);    /* copied by setup: no disc needed */
    LOCK();
    if (the_disc()) size = dc_other_size(disc, name);
    UNLOCK();
    return size;
}

WEAK long stage_audio_vfs_read(const char *game, const char *name, void *buf, long max) {
    const char *dir = test_folder();
    long got = -1;
    if (strcmp(game, "cvs2") != 0) return -1;
    if (dir) {
        FILE *f = open_named(dir, name);
        if (f) {
            if (fseek(f, 0, SEEK_END) == 0) {
                long size = ftell(f);
                if (size >= 0 && size <= max && fseek(f, 0, SEEK_SET) == 0 && fread(buf, 1, (size_t)size, f) == (size_t)size)
                    got = size;
            }
            fclose(f);
        }
        return got;
    }
    if (vfs_size(VFS_CVS2, name) >= 0) {
        char path[1500];
        long size = vfs_size(VFS_CVS2, name);
        FILE *f = size <= max && vfs_path(VFS_CVS2, name, path, sizeof path) ? fopen(path, "rb") : NULL;
        if (f) {
            if (fread(buf, 1, (size_t)size, f) == (size_t)size) got = size;
            fclose(f);
        }
        return got;
    }
    LOCK();
    if (the_disc()) got = dc_other_read(disc, name, buf, max);
    UNLOCK();
    return got;
}
