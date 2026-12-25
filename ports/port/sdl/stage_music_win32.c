/* stage_music_win32.c  The local music (snd/stage_music.c) on Windows, whose C library opens nothing relative to a
   folder. That file goes into netplay's id, so it is taken as it is, and what it asks of POSIX is made here: a
   folder's descriptor is its place in folders[], a file's is the C library's. Only the music's worker calls these.
   To be replaced by proper guards in stage_music.c at the next version, when both platforms are rebuilt.
   The two folders stay open while the game runs, as on Linux; here that also keeps the player from renaming or
   deleting mods/music and its stages until the game closes. The files in them can be changed */
#define _FILE_OFFSET_BITS 64    /* before every header: fstat, stat, fseeko and ftello with 64-bit sizes */
#include "stage_music.h"
#include "stage_audio.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <io.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

/* PATH_MAX stays Windows' 260, not more: mingw's opendir copies the path into a buffer of that size and does not
   check that it fitted, and the C library opens nothing longer. A folder past it is refused, with a line in the log */
enum { ROOT, STAGES, FOLDERS, FOLDER_BIT = 0x40000000 };
static struct {
    DIR *dir;
    char path[PATH_MAX];
} folders[FOLDERS];     /* mods/music and its stages */

/* stage_music.c takes a path from the root alone: stage_music_init, below, puts a / before the whole of it */
static const char *native(const char *rooted) {
    return rooted + 1;
}

static DIR *folder_open(int at, const char *path) {
    folders[at].dir = NULL;
    if (snprintf(folders[at].path, sizeof folders[at].path, "%s", path) >= (int)sizeof folders[at].path) {
        errno = ENAMETOOLONG;
        return NULL;
    }
    return folders[at].dir = opendir(folders[at].path);
}

static int folder_of(DIR *dir) {
    return dir == folders[ROOT].dir ? ROOT : STAGES;
}

static int in_folder(int at, const char *name, char path[PATH_MAX]) {
    if (snprintf(path, PATH_MAX, "%s/%s", folders[at].path, name) < PATH_MAX) return 1;
    errno = ENAMETOOLONG;
    return 0;
}

/* the only folder opened in another is the stages' */
static int open_in(int at, const char *name, int flags) {
    char path[PATH_MAX];
    if (!in_folder(at, name, path)) return -1;
    if (flags & FOLDER_BIT) return folder_open(STAGES, path) ? STAGES : -1;
    return open(path, flags);
}

static int stat_in(int at, const char *name, struct stat *st) {
    char path[PATH_MAX];
    return in_folder(at, name, path) ? stat(path, st) : -1;
}

/* the CvS2 disc's folder, beside the music's */
static void discs_in(const char *rooted) {
    stage_audio_vfs_dir(native(rooted));
}

#define O_CLOEXEC O_NOINHERIT
#define O_NONBLOCK O_BINARY     /* no FIFO to wait on; and the files are read as they are */
#define O_DIRECTORY FOLDER_BIT
#define opendir(rooted) folder_open(ROOT, native(rooted))
#define dirfd(dir) folder_of(dir)
#define fdopendir(at) (folders[at].dir)
#define openat(at, name, flags) open_in(at, name, flags)
#define fstatat(at, name, st, flags) stat_in(at, name, st)
#define stage_audio_vfs_dir discs_in
#define stage_music_init music_init_rooted
static void music_init_rooted(const char *music_dir);
#include "../snd/stage_music.c"
#undef stage_music_init

void stage_music_init(const char *music_dir) {
    char rooted[PATH_MAX + 1];
    if (!music_dir || !*music_dir || snprintf(rooted, sizeof rooted, "/%s", music_dir) >= (int)sizeof rooted)
        rooted[0] = 0;      /* refused there, and said in the log */
    music_init_rooted(rooted);
}
