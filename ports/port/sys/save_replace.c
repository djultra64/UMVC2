/* Keep the old file in place until a verified sibling can take its name. */
#include "save_replace.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#ifdef __linux__
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#elif defined(MVC2_SDL3)
#include <SDL3/SDL_filesystem.h>
#endif

int save_open_read(const char *path, FILE **file) {
    *file = NULL;
    if (!path || !*path)
        return -1;
#ifdef __linux__
    struct stat st;
    if (lstat(path, &st) != 0)
        return errno == ENOENT ? 0 : -1;
    /* Never interpret an unreadable card, link or special file as a new profile. */
    if (!S_ISREG(st.st_mode) || !(st.st_mode & 0444))
        return -1;
    *file = fopen(path, "rb");
    return *file ? 1 : -1;
#else
    *file = fopen(path, "rb");
    return *file ? 1 : errno == ENOENT ? 0 : -1;
#endif
}

static int matches(FILE *file, const unsigned char *data, size_t size) {
    unsigned char block[4096];
    while (size) {
        size_t n = size < sizeof block ? size : sizeof block;
        if (fread(block, 1, n, file) != n || memcmp(block, data, n))
            return 0;
        data += n;
        size -= n;
    }
    return fgetc(file) == EOF && !ferror(file);
}

static int unchanged(const char *path, const void *prior, size_t size) {
    FILE *old;
    int status = save_open_read(path, &old);
    if (status != 1)
        return status == 0 && !prior;
    int same = prior && matches(old, prior, size);
    return fclose(old) == 0 && same;
}

static int write_and_check(FILE *file, const unsigned char *data, size_t size) {
    if ((size && fwrite(data, 1, size, file) != size) || fflush(file) != 0)
        return 0;
#ifdef __linux__
    if (fsync(fileno(file)) != 0)
        return 0;
#endif
    return fseek(file, 0, SEEK_SET) == 0 && matches(file, data, size);
}

#ifdef __linux__
static int open_parent(const char *path) {
    const char *slash = strrchr(path, '/');
    if (slash == NULL || slash == path)
        return open(slash ? "/" : ".", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    char *parent = strndup(path, (size_t)(slash - path));
    if (!parent)
        return -1;
    int dir = open(parent, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    free(parent);
    return dir;
}
#endif

static int replace_file(const char *path, const void *data, size_t size,
                        const void *prior, int *replaced) {
    static const char suffix[] = ".new.XXXXXX";
    char *tmp;
    FILE *file;
    int ok = 0;
    if (!path || !*path || (!data && size))
        return 0;
    tmp = malloc(strlen(path) + sizeof suffix);
    if (!tmp)
        return 0;
    strcpy(tmp, path);
    strcat(tmp, suffix);
#ifdef __linux__
    int dir = open_parent(path);
    struct stat st;
    int exists = lstat(path, &st) == 0;
    if (dir < 0 || (!exists && errno != ENOENT) ||
        (exists && (!S_ISREG(st.st_mode) || !(st.st_mode & 0444) || !(st.st_mode & 0222) ||
                    access(path, R_OK | W_OK) != 0)))
        goto out;
    int fd = mkstemp(tmp);
    if (fd < 0)
        goto out;
    if ((exists && fchmod(fd, st.st_mode & 0777) != 0) || !(file = fdopen(fd, "w+b"))) {
        close(fd);
        unlink(tmp);
        goto out;
    }
#else
    file = fopen(tmp, "w+bx");
    if (!file)
        goto out;
#endif
    ok = write_and_check(file, data, size);
    if (fclose(file) != 0)
        ok = 0;
    if (ok && replaced) {
#ifdef __linux__
        /* Serialize the comparison and rename between instances of this port.
           The directory survives a replacement, unlike the old file's inode. */
        ok = flock(dir, LOCK_EX | LOCK_NB) == 0;
#endif
        if (ok)
            ok = unchanged(path, prior, size);
    }
#if !defined(__linux__) && defined(MVC2_SDL3)
    if (ok)
        ok = SDL_RenamePath(tmp, path);
#else
    if (ok)
        ok = rename(tmp, path) == 0;
#endif
    if (!ok)
        remove(tmp);
    else if (replaced)
        *replaced = 1;
#ifdef __linux__
    /* The new name is already visible if the directory sync fails. Never undo it. */
    if (ok)
        ok = fsync(dir) == 0;
#endif
out:
#ifdef __linux__
    if (dir >= 0 && close(dir) != 0)
        ok = 0;
#endif
    free(tmp);
    return ok;
}

int save_replace(const char *path, const void *data, size_t size) {
    return replace_file(path, data, size, NULL, NULL);
}

int save_replace_snapshot(const char *path, const void *data, size_t size,
                          const void *prior, int *replaced) {
    *replaced = 0;
    return replace_file(path, data, size, prior, replaced);
}
