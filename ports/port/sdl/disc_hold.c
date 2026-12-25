/*
 * disc_hold.c  The Dreamcast disc kept in memory on the PC, Linux and the MiSTer, as the arcade's ROM is, so that a
 * load never waits for the card. Once the game has started, a thread of its own reads each file the game can read:
 * a folder's files (and on the MiSTer an image's tracks) twice, so that the system keeps them in its file cache, which
 * it gives back should anything need the memory more; a CHD's hunks are kept unpacked here instead (chd_read wrapped,
 * the MiSTer), and let go of, the music's first, when free memory runs low. The game's reads themselves are as they
 * were, and complete in the same frames. MVC2_DC_HOLD=0: nothing read ahead.
 */

#ifndef _WIN32
#define _GNU_SOURCE
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <dirent.h>
#include <pthread.h>
#include <strings.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif

#include "naomi_host.h"
#include "dc_vfs.h"
#include "disc_hold.h"

#define STEP (1u << 20)             /* bytes a read */
#define HD_FIRST 45000              /* track 3's first sector, where its ISO 9660 file system counts from */

typedef struct {
    char name[32];
    uint32_t size;
} FILE_ENTRY;

static FILE_ENTRY* list;
static int n_list, max_list;
static char dir[1024];
static volatile int stop;
static int running;
static int paused;                  /* stopped for a restart: the list and the hunks kept for the same disc */
static volatile int filled;         /* a folder's files read: nothing more to do after a restart */
#ifdef _WIN32
static HANDLE thread;
#define same_name _stricmp
#else
static pthread_t thread;
#define same_name strcasecmp
#endif

/* the DreamPassport's files, which the game never reads, and the folders' */
static int unread(const char* name) {
    return strchr(name, '/') != NULL || same_name(name, "2_DP.BIN") == 0 || same_name(name, "DP2.INI") == 0;
}

static void add(const char* name, long size) {
    if (unread(name) || size <= 0 || strlen(name) >= sizeof list[0].name) {
        return;
    }
    if (n_list == max_list) {
        FILE_ENTRY* more = realloc(list, (size_t)(max_list + 256) * sizeof *list);
        if (more == NULL) {
            return;
        }
        list = more;
        max_list += 256;
    }
    strcpy(list[n_list].name, name);
    list[n_list++].size = (uint32_t)size;
}

static void list_folder(void) {
#ifdef _WIN32
    char pattern[1100];
    WIN32_FIND_DATAA e;
    HANDLE h;
    snprintf(pattern, sizeof pattern, "%s/*", dir);
    if ((h = FindFirstFileA(pattern, &e)) == INVALID_HANDLE_VALUE) {
        return;
    }
    do {
        if (!(e.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && e.nFileSizeHigh == 0) {
            add(e.cFileName, (long)e.nFileSizeLow);
        }
    } while (FindNextFileA(h, &e));
    FindClose(h);
#else
    char path[1400];
    struct dirent* e;
    struct stat st;
    DIR* d = opendir(dir);
    if (d == NULL) {
        return;
    }
    while ((e = readdir(d)) != NULL) {
        snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
        if (stat(path, &st) == 0 && S_ISREG(st.st_mode)) {
            add(e->d_name, (long)st.st_size);
        }
    }
    closedir(d);
#endif
}


/* the data folder's files (dc_vfs.h), by the names the disc gave them */
static void add_named(void* user, const char* name, uint64_t size) {
    (void)user;
    add(name, size < 0x7FFFFFFFu ? (long)size : 0);
}

static double now_s(void) {
#ifdef _WIN32
    return GetTickCount64() / 1e3;
#else
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + t.tv_nsec / 1e9;
#endif
}

static int is_music(const char* name) {
    return strncmp(name, "ADX_", 4) == 0;
}

/* a file read through, as the game reads it; 1 when whole */
static int read_through(const FILE_ENTRY* e, uint8_t* buf) {
    char path[1200];
    long size = 0;
    uint32_t at = 0;
    DC_FILE* f;
    /* vfs_path, not dc_gd_path, whose one buffer is the game's thread's */
    if (dc_gd_vfs()) {
        if (vfs_path(VFS_MVC2, e->name, path, sizeof path) == NULL) {
            return 0;
        }
    } else {
        snprintf(path, sizeof path, "%s/%s", dir, e->name);
    }
    if ((f = dc_file_open(path, &size)) == NULL) {
        return 0;
    }
    while (at < (uint32_t)size && !stop) {
        uint32_t n = (uint32_t)size - at < STEP ? (uint32_t)size - at : STEP;
        if (dc_file_read(f, (long)at, buf, n) != n) {
            break;
        }
        at += n;
    }
    dc_file_close(f);
    return at == (uint32_t)size;
}

/* the game's own files first, then the music; a folder's (or a track's) twice, the second time from the file cache,
   so that it keeps them among the pages in use and lets go of others first */
static void fill(void) {
    uint8_t* buf = malloc(STEP);
    double t0 = now_s();
    int pass, i, n = 0, chd = 0;
    uint64_t bytes = 0;
    for (pass = 0; pass < (chd ? 2 : 3) && buf != NULL; pass++) {
        for (i = 0; i < n_list && !stop; i++) {
            if (pass < 2 && is_music(list[i].name) != pass) {
                continue;
            }
            if (read_through(&list[i], buf) && pass < 2) {
                n++;
                bytes += list[i].size;
            }
        }
    }
    free(buf);
    if (stop) {
        return;
    }
    host_log("disc: %d files, %.1f MB, read into the file cache in %.1f s", n, bytes / 1048576.0, now_s() - t0);
    filled = 1;
}

#ifdef _WIN32
static DWORD WINAPI fill_main(LPVOID arg) {
    (void)arg;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST);
    fill();
    return 0;
}
#else
static void* fill_main(void* arg) {
    (void)arg;
#ifdef __linux__
    setpriority(PRIO_PROCESS, (id_t)syscall(SYS_gettid), 19);
#endif
    fill();
    return NULL;
}
#endif

/* stopped before a restart, which clears the disc's layers under it, and at the exit; what it keeps stays */
void disc_hold_pause(void) {
    if (running) {
        stop = 1;
#ifdef _WIN32
        WaitForSingleObject(thread, INFINITE);
        CloseHandle(thread);
#else
        pthread_join(thread, NULL);
#endif
        running = 0;
        paused = 1;
    }
}

void disc_hold_start(const char* disc_path) {
    static int hooked;
    const char* e = getenv("MVC2_DC_HOLD");
    if ((e != NULL && atoi(e) == 0) || (running && strcmp(dir, disc_path) == 0)) {
        return;
    }
    if (!hooked) {
        atexit(disc_hold_pause);
        hooked = 1;
    }
    if (paused && strcmp(dir, disc_path) == 0 && filled) {
        return;
    }
    if (!(paused && strcmp(dir, disc_path) == 0)) {
        disc_hold_drop();
        snprintf(dir, sizeof dir, "%s", disc_path);
        if (dc_image_mounted()) {
            return;     /* read by the game's thread alone (dc_image.c takes no lock here) */
        } else if (dc_gd_vfs()) {
            vfs_each(VFS_MVC2, add_named, NULL);
        } else {
            list_folder();
        }
    }
    paused = 0;
    stop = 0;
#ifdef _WIN32
    running = (thread = CreateThread(NULL, 0, fill_main, NULL, 0, NULL)) != NULL;
#else
    running = pthread_create(&thread, NULL, fill_main, NULL) == 0;
#endif
    if (!running) {
        host_log("disc: not read ahead (no thread for it)");
    }
}

/* the arcade's start, after a netplay switch */
void disc_hold_drop(void) {
    disc_hold_pause();
    paused = filled = 0;
    free(list);
    list = NULL;
    n_list = max_list = 0;
}
