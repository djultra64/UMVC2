/*
 * Disc-free regression test for save_replace() on Linux i686. It only touches
 * its own mkdtemp() directory under /tmp.
 *
 * Link with GNU ld --wrap for every __wrap_ function below. With
 * _FILE_OFFSET_BITS=64 mkstemp() is mkstemp64(), and with _FORTIFY_SOURCE
 * fread() may be __fread_chk(), so both spellings are wrapped.
 */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <dirent.h>
#include <errno.h>
#include <ftw.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include "save_replace.h"

#define BIG (128 * 1024)
#define CRASHED 42
#define CHECK(x) do { if (!(x)) fail(__LINE__, #x); } while (0)

typedef enum {
    NONE, MKSTEMP, FDOPEN, WRITE, FLUSH, SYNC, SEEK, READ, CORRUPT_FIRST,
    CORRUPT_LAST, CLOSE, RENAME, CRASH_WRITE, CRASH_RENAME, DIR_SYNC
} Fault;

static const char *const fault_names[] = {
    "none", "mkstemp", "fdopen", "short write", "fflush", "fsync", "fseek", "fread",
    "corrupt first byte", "corrupt last byte", "fclose", "rename",
    "exit during write", "exit before rename", "directory sync"
};
static const char *const foreign[] = {
    "save.bin.tmp", "save.bin.XXXXXX", "save.bin.a1B2c3", ".save.bin.swp"
};
#define FOREIGN ((int)(sizeof foreign / sizeof *foreign))

static char root[] = "/tmp/mvc2-save-test-XXXXXX";
static pid_t owner;
static unsigned char old_data[BIG], new_data[BIG], before[BIG];
static size_t before_size, expected_size;
static int before_exists;

static Fault fault, context;
static FILE *stream; /* the temporary file opened by the code under test */
static int hits, file_synced, renamed, dir_synced;

static void fail(int line, const char *what) {
    fprintf(stderr, "line %d [%s]: %s\n", line, fault_names[context], what);
    exit(1);
}

typedef char Path[4096];

static void join(Path out, const char *dir, const char *name) {
    CHECK(snprintf(out, sizeof(Path), "%s/%s", dir, name) < (int)sizeof(Path));
}

static int holds(const char *path, const void *data, size_t size) {
    static unsigned char got[BIG + 1];
    struct stat st;
    FILE *file;
    size_t length;
    if (lstat(path, &st) || !S_ISREG(st.st_mode) || st.st_size != (off_t)size) {
        return 0;
    }
    file = fopen(path, "rb");
    if (!file) {
        return 0;
    }
    length = fread(got, 1, sizeof got, file);
    fclose(file);
    return length == size && !memcmp(got, data, size);
}

static int missing(const char *path) {
    struct stat st;
    return lstat(path, &st) && errno == ENOENT;
}

static void put(const char *path, const void *data, size_t size) {
    FILE *file = fopen(path, "wb");
    CHECK(file != NULL);
    CHECK(fwrite(data, 1, size, file) == size);
    CHECK(fclose(file) == 0);
}

static int entries(const char *dir) {
    DIR *handle = opendir(dir);
    struct dirent *entry;
    int count = 0;
    CHECK(handle != NULL);
    while ((entry = readdir(handle)) != NULL) {
        if (strcmp(entry->d_name, ".") && strcmp(entry->d_name, "..")) {
            ++count;
        }
    }
    closedir(handle);
    return count;
}

static int armed(Fault wanted) {
    if (fault != wanted) {
        return 0;
    }
    ++hits;
    return 1;
}

static int ours(FILE *file) {
    return stream != NULL && file == stream;
}

int __real_mkstemp(char *name);
int __real_mkstemp64(char *name);
FILE *__real_fdopen(int fd, const char *mode);
size_t __real_fwrite(const void *data, size_t size, size_t count, FILE *file);
int __real_fflush(FILE *file);
int __real_fsync(int fd);
int __real_fseek(FILE *file, long offset, int whence);
size_t __real_fread(void *data, size_t size, size_t count, FILE *file);
size_t __real___fread_chk(void *data, size_t room, size_t size, size_t count, FILE *file);
int __real_fclose(FILE *file);
int __real_rename(const char *from, const char *to);

int __wrap_mkstemp(char *name) {
    if (armed(MKSTEMP)) {
        errno = EACCES;
        return -1;
    }
    return __real_mkstemp(name);
}

int __wrap_mkstemp64(char *name) {
    if (armed(MKSTEMP)) {
        errno = EACCES;
        return -1;
    }
    return __real_mkstemp64(name);
}

FILE *__wrap_fdopen(int fd, const char *mode) {
    if (armed(FDOPEN)) {
        errno = ENOMEM;
        return NULL;
    }
    stream = __real_fdopen(fd, mode);
    return stream;
}

/* A full disk: the first write is cut in half and later ones write nothing. */
size_t __wrap_fwrite(const void *data, size_t size, size_t count, FILE *file) {
    size_t half;
    if (!ours(file) || (fault != WRITE && fault != CRASH_WRITE)) {
        return __real_fwrite(data, size, count, file);
    }
    errno = ENOSPC;
    if (hits++) {
        return 0;
    }
    half = __real_fwrite(data, 1, size * count / 2, file);
    if (fault == CRASH_WRITE) {
        __real_fflush(file);
        _exit(CRASHED);
    }
    return size ? half / size : 0;
}

int __wrap_fflush(FILE *file) {
    if (ours(file) && armed(FLUSH)) {
        errno = ENOSPC;
        return EOF;
    }
    return __real_fflush(file);
}

int __wrap_fsync(int fd) {
    struct stat st;
    if (!fstat(fd, &st) && S_ISDIR(st.st_mode)) {
        dir_synced |= renamed;
        if (armed(DIR_SYNC)) {
            errno = EIO;
            return -1;
        }
    } else {
        if (armed(SYNC)) {
            errno = EIO;
            return -1;
        }
        file_synced = 1;
    }
    return __real_fsync(fd);
}

int __wrap_fseek(FILE *file, long offset, int whence) {
    if (ours(file) && armed(SEEK)) {
        errno = EIO;
        return -1;
    }
    return __real_fseek(file, offset, whence);
}

static void corrupt(void *data, size_t length, long at) {
    size_t target = fault == CORRUPT_FIRST ? 0 : expected_size - 1;
    if ((fault == CORRUPT_FIRST || fault == CORRUPT_LAST) && at >= 0 &&
        target >= (size_t)at && target - (size_t)at < length) {
        ((unsigned char *)data)[target - (size_t)at] ^= 1;
        ++hits;
    }
}

size_t __wrap_fread(void *data, size_t size, size_t count, FILE *file) {
    long at;
    size_t got;
    if (!ours(file)) {
        return __real_fread(data, size, count, file);
    }
    if (armed(READ)) {
        errno = EIO;
        return 0;
    }
    at = ftell(file);
    got = __real_fread(data, size, count, file);
    corrupt(data, got * size, at);
    return got;
}

size_t __wrap___fread_chk(void *data, size_t room, size_t size, size_t count, FILE *file) {
    long at;
    size_t got;
    if (!ours(file)) {
        return __real___fread_chk(data, room, size, count, file);
    }
    if (armed(READ)) {
        errno = EIO;
        return 0;
    }
    at = ftell(file);
    got = __real___fread_chk(data, room, size, count, file);
    corrupt(data, got * size, at);
    return got;
}

int __wrap_fclose(FILE *file) {
    int was_ours = ours(file), result;
    if (was_ours) {
        stream = NULL;
    }
    result = __real_fclose(file);
    if (was_ours && armed(CLOSE)) {
        errno = EIO;
        return EOF;
    }
    return result;
}

static int same_directory(const char *a, const char *b) {
    const char *paths[2] = { a, b };
    struct stat st[2];
    int i;
    for (i = 0; i < 2; ++i) {
        char *copy = strdup(paths[i]), *slash;
        CHECK(copy != NULL);
        slash = strrchr(copy, '/');
        if (slash) {
            slash[1] = '\0';
        }
        CHECK(stat(slash ? copy : ".", &st[i]) == 0);
        free(copy);
    }
    return st[0].st_dev == st[1].st_dev && st[0].st_ino == st[1].st_ino;
}

int __wrap_rename(const char *from, const char *to) {
    /* The temporary is on stable storage and the old file has not been touched. */
    CHECK(same_directory(from, to));
    CHECK(file_synced);
    CHECK(before_exists ? holds(to, before, before_size) : missing(to));
    if (armed(CRASH_RENAME)) {
        _exit(CRASHED);
    }
    if (armed(RENAME)) {
        errno = EIO;
        return -1;
    }
    renamed = 1;
    return __real_rename(from, to);
}

/* Call the code under test with one fault, and check that it leaks no descriptor. */
static int save(Fault wanted, const char *path, const void *data, size_t size) {
    struct stat st;
    int result, open_before;
    before_exists = !lstat(path, &st) && S_ISREG(st.st_mode);
    before_size = 0;
    if (before_exists) {
        FILE *file = fopen(path, "rb");
        CHECK(file != NULL);
        before_size = fread(before, 1, sizeof before, file);
        CHECK(fclose(file) == 0);
    }
    open_before = entries("/proc/self/fd");
    hits = file_synced = renamed = dir_synced = 0;
    stream = NULL;
    expected_size = size;
    context = fault = wanted;
    result = save_replace(path, data, size);
    fault = NONE;
    CHECK(entries("/proc/self/fd") == open_before);
    return result;
}

static void saved(const char *path, const void *data, size_t size) {
    CHECK(save(NONE, path, data, size) == 1);
    CHECK(renamed && dir_synced);
    CHECK(holds(path, data, size));
}

static const char *fresh_directory(void) {
    static char dir[256];
    static int number;
    Path file;
    int i;
    snprintf(dir, sizeof dir, "%s/case-%d", root, ++number);
    CHECK(mkdir(dir, 0700) == 0);
    for (i = 0; i < FOREIGN; ++i) {
        join(file, dir, foreign[i]);
        put(file, foreign[i], strlen(foreign[i]));
    }
    return dir;
}

static void check_foreign(const char *dir) {
    Path file;
    int i;
    for (i = 0; i < FOREIGN; ++i) {
        join(file, dir, foreign[i]);
        CHECK(holds(file, foreign[i], strlen(foreign[i])));
    }
}

static void test_replacement(void) {
    const char *dir = fresh_directory();
    Path path;
    join(path, dir, "save.bin");
    context = NONE;
    saved(path, old_data, BIG);
    saved(path, new_data, BIG);
    /* The new name is already visible when the directory sync fails. A
       retry must be safe without repeating the underlying game operation. */
    CHECK(save(DIR_SYNC, path, old_data, BIG) == 0);
    CHECK(hits == 1 && renamed && holds(path, old_data, BIG));
    saved(path, old_data, BIG);
    saved(path, "short", 5); /* no tail of the longer file */
    saved(path, "", 0);
    saved(path, new_data, BIG);
    CHECK(entries(dir) == FOREIGN + 1);
    CHECK(unlink(path) == 0);
    saved(path, "", 0);
    CHECK(entries(dir) == FOREIGN + 1);
    check_foreign(dir);
}

static void test_failures(void) {
    Fault wanted;
    int existing;
    for (wanted = MKSTEMP; wanted <= RENAME; ++wanted) {
        for (existing = 0; existing < 2; ++existing) {
            const char *dir = fresh_directory();
            Path path;
            join(path, dir, "save.bin");
            if (existing) {
                put(path, old_data, BIG);
            }
            CHECK(save(wanted, path, new_data, BIG) == 0);
            CHECK(hits > 0); /* otherwise the fault never reached the code */
            CHECK(existing ? holds(path, old_data, BIG) : missing(path));
            CHECK(entries(dir) == FOREIGN + existing); /* own temporary removed */
            check_foreign(dir);
            saved(path, new_data, BIG);
            CHECK(entries(dir) == FOREIGN + 1);
        }
    }
}

/* A process that dies cannot clean up, so a temporary may remain. */
static void test_interruption(void) {
    Fault wanted;
    int existing;
    for (wanted = CRASH_WRITE; wanted <= CRASH_RENAME; ++wanted) {
        for (existing = 0; existing < 2; ++existing) {
            const char *dir = fresh_directory();
            Path path;
            pid_t child;
            int status;
            join(path, dir, "save.bin");
            context = wanted;
            if (existing) {
                put(path, old_data, BIG);
            }
            child = fork();
            CHECK(child >= 0);
            if (!child) {
                save(wanted, path, new_data, BIG);
                _exit(1);
            }
            CHECK(waitpid(child, &status, 0) == child);
            CHECK(WIFEXITED(status) && WEXITSTATUS(status) == CRASHED);
            CHECK(existing ? holds(path, old_data, BIG) : missing(path));
            check_foreign(dir);
            saved(path, new_data, BIG);
            check_foreign(dir);
        }
    }
}

static void test_rejected(void) {
    const char *dir = fresh_directory();
    Path target, link, inside, absent, too_long;
    char name[301];
    struct stat st;
    int count;

    context = NONE;
    join(target, dir, "target");
    join(link, dir, "link");
    put(target, old_data, BIG);
    CHECK(symlink("target", link) == 0);
    count = entries(dir);
    CHECK(save(NONE, link, new_data, BIG) == 0);
    CHECK(lstat(link, &st) == 0 && S_ISLNK(st.st_mode));
    CHECK(holds(target, old_data, BIG));
    CHECK(entries(dir) == count);

    CHECK(unlink(target) == 0); /* now the link dangles */
    CHECK(save(NONE, link, new_data, BIG) == 0);
    CHECK(lstat(link, &st) == 0 && S_ISLNK(st.st_mode));
    CHECK(missing(target));
    CHECK(entries(dir) == count - 1);

    CHECK(mkdir(target, 0700) == 0);
    CHECK(save(NONE, target, new_data, BIG) == 0); /* empty directory */
    CHECK(lstat(target, &st) == 0 && S_ISDIR(st.st_mode) && entries(target) == 0);
    join(inside, target, "inside");
    put(inside, "keep", 4);
    CHECK(save(NONE, target, new_data, BIG) == 0);
    CHECK(holds(inside, "keep", 4));
    CHECK(entries(target) == 1);
    CHECK(entries(dir) == count);

    join(absent, dir, "absent/save.bin");
    CHECK(save(NONE, absent, new_data, BIG) == 0);
    memset(name, 'n', sizeof name - 1); /* over NAME_MAX: fail, never shorten */
    name[sizeof name - 1] = '\0';
    join(too_long, dir, name);
    CHECK(save(NONE, too_long, new_data, BIG) == 0);
    CHECK(entries(dir) == count);
    check_foreign(dir);
}

static void test_paths(void) {
    char component[201], name[101];
    Path dir, path;

    context = NONE;
    memset(component, 'd', sizeof component - 1);
    component[sizeof component - 1] = '\0';
    memset(name, 'f', sizeof name - 1);
    name[sizeof name - 1] = '\0';
    strcpy(dir, fresh_directory());
    while (strlen(dir) < 3000) {
        strcat(dir, "/");
        strcat(dir, component);
        CHECK(mkdir(dir, 0700) == 0);
    }
    join(path, dir, name);
    saved(path, old_data, BIG);
    saved(path, new_data, BIG);
    CHECK(entries(dir) == 1);

    /* A bare file name lives in the current directory. */
    CHECK(chdir(fresh_directory()) == 0);
    saved("save.bin", old_data, BIG);
    saved("save.bin", new_data, BIG);
    CHECK(entries(".") == FOREIGN + 1);
    check_foreign(".");
    CHECK(chdir("/") == 0);
}

static int remove_entry(const char *path, const struct stat *st, int type, struct FTW *walk) {
    (void)st;
    (void)type;
    (void)walk;
    return remove(path);
}

static void cleanup(void) {
    if (getpid() == owner) {
        fault = NONE;
        if (chdir("/") || nftw(root, remove_entry, 16, FTW_DEPTH | FTW_PHYS)) {
            fprintf(stderr, "could not remove %s\n", root);
        }
    }
}

int main(void) {
    size_t i;
    for (i = 0; i < BIG; ++i) {
        old_data[i] = (unsigned char)(i * 31 + (i >> 8));
        new_data[i] = (unsigned char)(old_data[i] ^ 0xA5);
    }
    CHECK(mkdtemp(root) != NULL);
    owner = getpid();
    CHECK(atexit(cleanup) == 0);
    test_replacement();
    test_failures();
    test_interruption();
    test_rejected();
    test_paths();
    puts("save_replace: ok");
    return 0;
}
