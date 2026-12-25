/* save_replace_win32.c  The saves (sys/save_replace.c) on Windows. That file goes into netplay's id, so it is taken as
   it is, and the three calls its general side leaves short are made here: the new file under a name of its own that
   nothing else has, its bytes on the disk before it takes the old one's place, and the taking itself.
   To be replaced by a proper Windows side in save_replace.c at the next version, when both platforms are rebuilt */
#include <errno.h>
#include <fcntl.h>
#include <io.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
/* before the names below are taken */
#include "save_replace.h"
#ifdef MVC2_SDL3
#include <SDL3/SDL_filesystem.h>
#endif

/* The XXXXXX that ends the name, filled as mkstemp does: four places from the process, two that change with each call.
   A name already there (a crash left it, or the count came round) is passed over */
static FILE *open_new(char *path) {
    static const char digits[] = "0123456789abcdefghijklmnopqrstuvwxyz";
    enum { CALLS = 36 * 36, PROCESSES = 36 * 36 * 36 * 36 };
    static atomic_uint calls;
    char *end = path + strlen(path);
    for (int tries = 0; tries < CALLS; ++tries) {
        unsigned n = GetCurrentProcessId() / 4 % PROCESSES * CALLS + atomic_fetch_add(&calls, 1) % CALLS;
        for (int i = 1; i <= 6; ++i, n /= 36) end[-i] = digits[n % 36];
        int fd = _open(path, _O_CREAT | _O_EXCL | _O_RDWR | _O_BINARY | _O_NOINHERIT, _S_IREAD | _S_IWRITE);
        if (fd < 0) {
            if (errno == EEXIST) continue;
            return NULL;
        }
        FILE *file = _fdopen(fd, "w+b");
        if (!file) {
            _close(fd);
            remove(path);
        }
        return file;
    }
    return NULL;
}

/* "x" is C11's, which msvcrt.dll does not know. It is asked for once, with replace_file's own copy of the name */
static FILE *open_file(const char *path, const char *mode) {
    return strchr(mode, 'x') ? open_new((char *)path) : fopen(path, mode);
}

/* fsync's part: what the C library held, then what Windows does */
static int flush_file(FILE *file) {
    return fflush(file) == 0 && _commit(_fileno(file)) == 0 ? 0 : EOF;
}

/* 1 when the new file has the old one's name, over it if it is there. In the C library's own code page, so that it is
   the file open_new made on a Windows that does not take the manifest's UTF-8 too. An antivirus or a sync client may
   hold either file for a moment: it is asked again, 71 ms in all */
static int take_name(const char *from, const char *to) {
    static const DWORD waits[] = { 0, 1, 10, 20, 40 };     /* ms, before each try */
    for (size_t i = 0; i < sizeof waits / sizeof *waits; ++i) {
        if (waits[i]) Sleep(waits[i]);
        if (MoveFileExA(from, to, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return 1;
        DWORD error = GetLastError();
        if (error != ERROR_ACCESS_DENIED && error != ERROR_SHARING_VIOLATION && error != ERROR_LOCK_VIOLATION) return 0;
    }
    return 0;
}

#define fopen(path, mode) open_file(path, mode)
#define fflush(file) flush_file(file)
#define SDL_RenamePath(from, to) take_name(from, to)
#define rename(from, to) (take_name(from, to) ? 0 : -1)     /* the SDL2 build's */
#include "../sys/save_replace.c"
