/* Only the AppImage from a signed Linux package is installed. */
#include "update_data.h"
#include "update_install.h"

#include "monocypher.h"
#include "monocypher-ed25519.h"
#include "miniz.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

enum { TAR_BLOCK = 512, TAR_LIMIT = 128 * 1024 * 1024 };
static const char signature_domain[] = "umvc2-update";

static int nibble(int c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static int hex(const char* from, unsigned char* to, size_t size) {
    for (size_t i = 0; i < size; ++i) {
        int hi = nibble(from[i * 2]), lo = nibble(from[i * 2 + 1]);
        if (hi < 0 || lo < 0) return 0;
        to[i] = (unsigned char)(hi * 16 + lo);
    }
    return 1;
}

int update_signature(const void* data, size_t size, const char* package,
                     const char* signature, size_t signature_size, const char* public_key) {
    unsigned char key[32], sig[64], message[sizeof signature_domain + UPDATE_PACKAGE_SIZE + 64];
    if (strlen(public_key) != 64 || strlen(package) >= UPDATE_PACKAGE_SIZE ||
        (signature_size != 128 && !(signature_size == 129 && signature[128] == '\n')) ||
        !hex(public_key, key, sizeof key) || !hex(signature, sig, sizeof sig))
        return 0;
    int prefix = snprintf((char*)message, sizeof message, "%s\n%s\n", signature_domain, package);
    crypto_blake2b(message + prefix, 64, data, size);
    return crypto_ed25519_check(sig, key, message, (size_t)prefix + 64) == 0;
}

static uint32_t little32(const unsigned char* p) {
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

int update_gunzip(const void* data, size_t size, unsigned char** tar, size_t* tar_size) {
    const unsigned char* gz = data;
    if (size < 18 || gz[0] != 0x1f || gz[1] != 0x8b || gz[2] != 8 || (gz[3] & 0xe0)) return 0;
    size_t at = 10, end = size - 8;
    if (gz[3] & 4) {
        if (end - at < 2) return 0;
        size_t extra = 2 + gz[at] + (size_t)gz[at + 1] * 256;
        if (extra > end - at) return 0;
        at += extra;
    }
    for (unsigned flag = 8; flag <= 16; flag *= 2) {
        if (gz[3] & flag) {
            const unsigned char* zero = memchr(gz + at, 0, end - at);
            if (!zero) return 0;
            at = (size_t)(zero - gz) + 1;
        }
    }
    if (gz[3] & 2) {
        if (end - at < 2 || (mz_crc32(0, gz, at) & 0xffff) != gz[at] + (unsigned)gz[at + 1] * 256) return 0;
        at += 2;
    }
    uint32_t length = little32(gz + end + 4);
    if (at == end || length < 2 * TAR_BLOCK || length > TAR_LIMIT) return 0;
    unsigned char* out = malloc(length);
    if (!out) return 0;
    tinfl_decompressor inflate;
    size_t consumed = end - at, written = length;
    tinfl_init(&inflate);
    if (tinfl_decompress(&inflate, gz + at, &consumed, out, out, &written,
                         TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF) != TINFL_STATUS_DONE ||
        written != length || consumed != end - at || mz_crc32(0, out, written) != little32(gz + end)) {
        free(out);
        return 0;
    }
    *tar = out;
    *tar_size = written;
    return 1;
}

static int tar_number(const unsigned char* p, size_t size, size_t* value) {
    *value = 0;
    while (size && *p == ' ') ++p, --size;
    const unsigned char* start = p;
    while (size && *p >= '0' && *p <= '7') {
        if (*value > SIZE_MAX / 8) return 0;
        *value = *value * 8 + (*p++ - '0');
        --size;
    }
    if (p == start) return 0;
    while (size && (*p == 0 || *p == ' ')) ++p, --size;
    return !size;
}

static int zeroes(const unsigned char* data, size_t size) {
    while (size && !*data) ++data, --size;
    return !size;
}

static int unsafe_name(const char* name) {
    const char* part = name;
    for (const char* p = name; ; ++p) {
        char c = *p;
        if (!c || c == '/') {
            size_t length = (size_t)(p - part);
            if (!length || (length == 1 && part[0] == '.') ||
                (length == 2 && part[0] == '.' && part[1] == '.')) return 1;
            if (!c) return 0;
            part = p + 1;
        } else if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
                     strchr(". _-+", c))) {
            return 1;
        }
    }
}

static int appimage(const unsigned char* bytes, size_t size) {
    static const unsigned char elf32[] = { 0x7f, 'E', 'L', 'F', 1, 1, 1 };
    static const unsigned char type2[] = { 'A', 'I', 2 };
    return size >= 52 && !memcmp(bytes, elf32, sizeof elf32) &&
           !memcmp(bytes + 8, type2, sizeof type2) && bytes[18] == 3 && bytes[19] == 0;
}

int update_tar_image(const unsigned char* tar, size_t size, const char* version,
                     const unsigned char** image, size_t* image_size) {
    char root[UPDATE_PACKAGE_SIZE], expected[UPDATE_PACKAGE_SIZE * 2];
    *image = NULL;
    *image_size = 0;
    if (!update_version_valid(version) || size % TAR_BLOCK || size > TAR_LIMIT) return 0;
    snprintf(root, sizeof root, "umvc2-linux-%s", version);
    snprintf(expected, sizeof expected, "%s/umvc2-%s-i686.AppImage", root, version);
    size_t root_size = strlen(root);
    for (size_t at = 0; size - at >= 2 * TAR_BLOCK;) {
        const unsigned char* h = tar + at;
        if (!h[0]) return *image && zeroes(h, size - at);
        int posix = !memcmp(h + 257, "ustar\0" "00", 8);
        if (!posix && memcmp(h + 257, "ustar  \0", 8)) return 0;
        unsigned char kind = h[156];
        if (kind != 0 && kind != '0' && kind != '5') return 0;
        size_t length, checksum, sum = 0;
        for (size_t i = 0; i < TAR_BLOCK; ++i) sum += i >= 148 && i < 156 ? ' ' : h[i];
        if (!tar_number(h + 148, 8, &checksum) || sum != checksum ||
            !tar_number(h + 124, 12, &length) || length > size - at - TAR_BLOCK ||
            (kind == '5' && length) || !zeroes(h + 157, 100)) return 0;
        char name[257];
        snprintf(name, sizeof name, "%.155s%s%.100s", posix ? (const char*)h + 345 : "",
                 posix && h[345] ? "/" : "", (const char*)h);
        size_t name_size = strlen(name);
        if (kind == '5' && name_size && name[name_size - 1] == '/') name[name_size - 1] = 0;
        if (unsafe_name(name) || strncmp(name, root, root_size) ||
            (name[root_size] != '/' && !(name[root_size] == 0 && kind == '5'))) return 0;
        at += TAR_BLOCK;
        if (!strcmp(name, expected)) {
            if (kind == '5' || *image || !appimage(tar + at, length)) return 0;
            *image = tar + at;
            *image_size = length;
        }
        at += (length + TAR_BLOCK - 1) / TAR_BLOCK * TAR_BLOCK;
    }
    return 0;
}

int update_find_target(const char* path, UpdateTarget* target) {
    char real[PATH_MAX];
    if (!path || path[0] != '/' || !realpath(path, real)) return 0;
    const char* base = strrchr(real, '/') + 1;
    size_t length = strlen(base);
    if (length < 10 || strcmp(base + length - 9, ".AppImage")) return 0;
    int fd = open(real, O_RDONLY | O_NONBLOCK | O_NOFOLLOW | O_CLOEXEC);
    if (fd < 0) return 0;
    unsigned char header[52];
    struct stat info;
    int ok = fstat(fd, &info) == 0 && S_ISREG(info.st_mode) && (info.st_mode & 0111) &&
             read(fd, header, sizeof header) == sizeof header && appimage(header, sizeof header);
    close(fd);
    if (!ok) return 0;
    strcpy(target->path, real);
    target->device = info.st_dev;
    target->inode = info.st_ino;
    return 1;
}

static int write_image(int fd, const unsigned char* image, size_t size, UpdateCancelled cancelled, void* context) {
    while (size && !cancelled(context)) {
        ssize_t n = write(fd, image, size > 65536 ? 65536 : size);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return 0;
        image += n;
        size -= (size_t)n;
    }
    return !size;
}

int update_swap(const UpdateTarget* target, const unsigned char* image, size_t size,
                UpdateCancelled cancelled, void* context) {
    char folder[PATH_MAX], stage[NAME_MAX + 1], backup[NAME_MAX + 1], previous[NAME_MAX + 1];
    strcpy(folder, target->path);
    char* slash = strrchr(folder, '/');
    if (!slash) return 0;
    const char* name = target->path + (slash - folder) + 1;
    slash[1] = 0;
    if (strlen(name) > NAME_MAX - sizeof ".old.new" ||
        !appimage(image, size)) return 0;
    snprintf(stage, sizeof stage, "%s.new", name);
    snprintf(backup, sizeof backup, "%s.old", name);
    snprintf(previous, sizeof previous, "%s.old.new", name);
    int dir = open(folder, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (dir < 0) return 0;

    struct stat info;
    int result = 0;
    /* Serialize updates to the directory and check that the AppImage we found is still in place. */
    if (flock(dir, LOCK_EX | LOCK_NB) != 0 ||
        fstatat(dir, name, &info, AT_SYMLINK_NOFOLLOW) != 0 || !S_ISREG(info.st_mode) ||
        info.st_dev != target->device || info.st_ino != target->inode || cancelled(context))
        goto done;
    unlinkat(dir, stage, 0);
    unlinkat(dir, previous, 0);
    int fd = openat(dir, stage, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (fd < 0) goto done;
    int written = write_image(fd, image, size, cancelled, context) &&
                  fchmod(fd, info.st_mode & 0777) == 0 && fsync(fd) == 0;
    if (close(fd) != 0) written = 0;
    /* A hard link keeps a rollback copy with the original still live at every step. */
    if (written && !cancelled(context) && linkat(dir, name, dir, previous, 0) == 0 &&
        fsync(dir) == 0 && !cancelled(context) && renameat(dir, previous, dir, backup) == 0 &&
        fsync(dir) == 0 && !cancelled(context) && renameat(dir, stage, dir, name) == 0) {
        if (fsync(dir) == 0) {
            result = 1;
        } else if (renameat(dir, backup, dir, name) != 0) {
            /* The replacement is already live and the old inode is still in the backup. */
            result = 2;
        } else {
            fsync(dir);
        }
    }
    unlinkat(dir, previous, 0);
    unlinkat(dir, stage, 0);
done:
    close(dir);
    return result;
}
