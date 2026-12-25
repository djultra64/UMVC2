/* The i686 AppImage uses the system's curl and certificate store, including on 64-bit hosts. */
#define _GNU_SOURCE
#include "update_fetch.h"

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "update_data.h"

#ifndef UMVC2_SYSTEM_CURL
#define UMVC2_SYSTEM_CURL "/usr/bin/curl"
#endif

extern char** environ;

static const char connection[] = "NO CONNECTION TO GITHUB";
static const char missing[] = "GITHUB ANSWERED 404";
static const char too_large[] = "DOWNLOAD IS TOO LARGE";
static const char stopped[] = "CANCELLED";

static void progress(UpdateTransfer* transfer, size_t size, size_t expected) {
    if (expected) atomic_store(&transfer->percent, size >= expected ? 100 : (int)(100ull * size / expected));
}

static int read_at(const char* folder, const char* name) {
    int dir = open(folder, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (dir < 0) return -1;
    int fd = openat(dir, name, O_RDONLY | O_NONBLOCK | O_NOFOLLOW | O_CLOEXEC);
    close(dir);
    return fd;
}

int update_local_file(const char* folder, const char* name) {
    struct stat info;
    int fd = read_at(folder, name);
    if (fd < 0) return 0;
    int found = fstat(fd, &info) == 0 && S_ISREG(info.st_mode);
    close(fd);
    return found;
}

const char* update_read_local(const char* folder, const char* name, size_t limit,
                              UpdateTransfer* transfer, UpdateBuffer* out) {
    int fd = read_at(folder, name);
    if (fd < 0) return "LOCAL UPDATE FILE IS MISSING";
    struct stat info;
    const char* error = "COULD NOT READ LOCAL UPDATE";
    if (fstat(fd, &info) == 0 && S_ISREG(info.st_mode)) {
        if (info.st_size < 0 || (uintmax_t)info.st_size > limit) {
            error = too_large;
        } else {
            size_t size = (size_t)info.st_size;
            out->data = malloc(size + 1);
            if (out->data) {
                while (out->size < size && !atomic_load(&transfer->stop)) {
                    size_t chunk = size - out->size;
                    ssize_t n = read(fd, out->data + out->size, chunk > 65536 ? 65536 : chunk);
                    if (n < 0 && errno == EINTR) continue;
                    if (n <= 0) break;
                    out->size += (size_t)n;
                    progress(transfer, out->size, size);
                }
                char tail;
                if (out->size == size && read(fd, &tail, 1) == 0) error = NULL;
                out->data[out->size] = 0;
            } else {
                error = "OUT OF MEMORY";
            }
        }
    }
    close(fd);
    return atomic_load(&transfer->stop) ? stopped : error;
}

static int prefix(const char* text, const char* start) {
    return !strncmp(text, start, strlen(start));
}

static int redirect_host(const char* url) {
    return prefix(url, "https://release-assets.githubusercontent.com/") ||
           prefix(url, "https://objects.githubusercontent.com/") ||
           prefix(url, "https://github-releases.githubusercontent.com/");
}

static int valid_token(const char* token) {
    size_t n = strlen(token);
    return n > 0 && n <= 512 &&
           strspn(token, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-") == n;
}

static int valid_url(const char* url) {
    if (strlen(url) >= 4096) return 0;
    for (; *url; ++url)
        if ((unsigned char)*url <= 32 || (unsigned char)*url >= 127 || *url == '\\' || *url == '"') return 0;
    return 1;
}

static void send_config(int fd, const char* url, const char* accept, const char* token) {
    char config[4800];
    int size = snprintf(config, sizeof config, "url = \"%s\"\nheader = \"Accept: %s\"\n%s%s%s",
                        url, accept, token ? "header = \"Authorization: Bearer " : "",
                        token ? token : "", token ? "\"\n" : "");
    if (size < 0 || (size_t)size >= sizeof config) {
        explicit_bzero(config, sizeof config);
        return;
    }
    for (int at = 0; at < size;) {
        ssize_t n = send(fd, config + at, (size_t)(size - at), MSG_NOSIGNAL);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        at += (int)n;
    }
    explicit_bzero(config, sizeof config);
}

static pid_t curl_start(int out, int in, size_t limit, int asset) {
    posix_spawn_file_actions_t actions;
    if (posix_spawn_file_actions_init(&actions)) return -1;
    char maximum[24];
    snprintf(maximum, sizeof maximum, "%zu", limit);
    char* args[] = { "curl", "--disable", "--silent", "--globoff", "--proto", "=https", "--connect-timeout", "5",
                     "--max-time", asset ? "180" : "12", "--speed-time", "12", "--speed-limit", "1",
                     "--max-filesize", maximum, "--user-agent", "UMVC2-Update/1", "--write-out",
                     "\n%{http_code}\n%{redirect_url}\n", "--config", "-", NULL };
    /* Keep AppImage library paths, tracing and the bearer token out of the child environment. */
    char* env[] = { "PATH=/usr/bin:/bin", "LANG=C", NULL };
    pid_t pid = -1;
    if (!posix_spawn_file_actions_adddup2(&actions, in, STDIN_FILENO) &&
        !posix_spawn_file_actions_adddup2(&actions, out, STDOUT_FILENO) &&
        !posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, "/dev/null", O_WRONLY, 0)) {
        if (posix_spawn(&pid, UMVC2_SYSTEM_CURL, &actions, NULL, args, env)) pid = -1;
    }
    posix_spawn_file_actions_destroy(&actions);
    return pid;
}

static const char* read_curl(int fd, size_t limit, size_t expected, UpdateTransfer* transfer, UpdateBuffer* out) {
    size_t capacity = 0;
    char chunk[32768];
    while (!atomic_load(&transfer->stop)) {
        struct pollfd ready = { .fd = fd, .events = POLLIN };
        int polled = poll(&ready, 1, 50);
        if (!polled || (polled < 0 && errno == EINTR)) continue;
        if (polled < 0) return connection;
        ssize_t n = read(fd, chunk, sizeof chunk);
        if (n < 0 && errno == EINTR) continue;
        if (n < 0) return connection;
        if (!n) return NULL;
        if ((size_t)n > limit - out->size) return too_large;
        if (out->size + (size_t)n + 1 > capacity) {
            size_t needed = out->size + (size_t)n + 1;
            capacity = capacity * 2 > needed ? capacity * 2 : needed;
            if (capacity > limit + 1) capacity = limit + 1;
            char* grown = realloc(out->data, capacity);
            if (!grown) return "OUT OF MEMORY";
            out->data = grown;
        }
        memcpy(out->data + out->size, chunk, (size_t)n);
        out->size += (size_t)n;
        out->data[out->size] = 0;
        progress(transfer, out->size, expected);
    }
    return stopped;
}

static const char* request(const char* url, const char* token, const char* accept, size_t limit, size_t expected,
                           UpdateTransfer* transfer, UpdateBuffer* out, char redirect[4096]) {
    if (!valid_url(url)) return "INVALID DOWNLOAD URL";
    if (token && (!prefix(url, UPDATE_API) || !valid_token(token))) return "INVALID UPDATE TOKEN";
    if (atomic_load(&transfer->stop)) return stopped;
    int input[2], output[2];
    if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, input)) return connection;
    if (pipe2(output, O_CLOEXEC)) {
        close(input[0]);
        close(input[1]);
        return connection;
    }
    pid_t pid = curl_start(output[1], input[1], limit, limit == UPDATE_PACKAGE_LIMIT);
    close(output[1]);
    close(input[1]);
    if (pid < 0) {
        close(input[0]);
        close(output[0]);
        return "SYSTEM CURL IS UNAVAILABLE";
    }
    send_config(input[0], url, accept, token);
    close(input[0]);
    const char* error = read_curl(output[0], limit + 4104, expected, transfer, out);
    close(output[0]);
    if (error) kill(pid, SIGKILL);
    int status;
    pid_t waited;
    do { waited = waitpid(pid, &status, 0); } while (waited < 0 && errno == EINTR);
    if (error) return error;
    if (waited < 0 || !WIFEXITED(status)) return connection;
    if (WEXITSTATUS(status) == 63) return too_large;
    if (WEXITSTATUS(status)) return connection;
    if (out->size < 6 || out->data[out->size - 1] != '\n') return connection;
    char* code = memrchr(out->data, '\n', out->size - 1);
    if (!code || code - out->data < 4 || code[-4] != '\n') return connection;
    out->data[out->size - 1] = 0;
    char* next = code + 1;
    *code = 0;
    out->size = (size_t)(code - out->data - 4);
    if (!strcmp(code - 3, "200")) {
        out->data[out->size] = 0;
        return out->size <= limit ? NULL : too_large;
    }
    if (!strcmp(code - 3, "404")) return missing;
    if (!strcmp(code - 3, "403") || !strcmp(code - 3, "429")) return "GITHUB DENIED OR RATE LIMITED THE REQUEST";
    if (!strcmp(code - 3, "401")) return "GITHUB REFUSED THE UPDATE TOKEN";
    if (code[-3] == '3' && redirect_host(next) && valid_url(next)) {
        strcpy(redirect, next);
        return NULL;
    }
    return "GITHUB REFUSED THE DOWNLOAD";
}

const char* update_fetch(const char* url, const char* token, const char* accept, size_t limit, size_t expected,
                         UpdateTransfer* transfer, UpdateBuffer* out) {
    char next[4096] = "", redirect[4096];
    if (!prefix(url, UPDATE_API) && !prefix(url, UPDATE_GITHUB)) return "INVALID DOWNLOAD URL";
    for (int hops = 0; hops < 4; ++hops) {
        redirect[0] = 0;
        const char* error = request(hops ? next : url, hops ? NULL : token, accept, limit, expected,
                                    transfer, out, redirect);
        if (error || !*redirect) return error;
        strcpy(next, redirect);
        free(out->data);
        *out = (UpdateBuffer){0};
    }
    return "TOO MANY DOWNLOAD REDIRECTS";
}

void update_exec(const char* path, char** args) {
    static const char* const stale[] = { "APPIMAGE=", "APPDIR=", "ARGV0=", "OWD=", "LD_LIBRARY_PATH=", "LD_PRELOAD=",
                                        "APPIMAGE_ORIGINAL_ARGV0=", "APPIMAGE_SILENT_INSTALL=" };
    size_t size = 0;
    while (environ[size]) ++size;
    char** clean = calloc(size + 1, sizeof *clean);
    if (!clean) return;
    size_t n = 0;
    for (size_t i = 0; i < size; ++i) {
        int keep = 1;
        for (size_t j = 0; j < sizeof stale / sizeof stale[0]; ++j)
            if (prefix(environ[i], stale[j])) keep = 0;
        if (keep) clean[n++] = environ[i];
    }
    args[0] = (char*)path;
    execve(path, args, clean);
    free(clean);
}
