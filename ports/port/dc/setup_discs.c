/*
 * setup_discs.c  First-run setup logic (setup_discs.h)
 */

#include "setup_discs.h"

#include <ctype.h>
#include <dirent.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

/* ---- folders ---- */

static const char* join_base(const char* base, const char* name, char* buf, size_t size) {
    size_t n = strlen(base);
    int slash = n > 0 && (base[n - 1] == '/' || base[n - 1] == '\\');
    snprintf(buf, size, "%s%s%s", base, slash || n == 0 ? "" : "/", name);
    return buf;
}

const char* setup_data_dir(const char* base, char* buf, size_t size) {
    const char* env = getenv("RECOMPLAUNCHER_DATA");
    if (env == NULL || env[0] == 0) {
        env = getenv("MVC2_DATA");
    }
    if (env != NULL && env[0] != 0) {
        snprintf(buf, size, "%s", env);
        return buf;
    }
    return join_base(base, "data", buf, size);
}

const char* setup_cache_dir(const char* data_dir, char* buf, size_t size) {
    const char* env = getenv("RECOMPLAUNCHER_DATA");
    if (env != NULL && env[0] != 0) {
        snprintf(buf, size, "%s/cache", env);
    } else {
        snprintf(buf, size, "%s/cache", data_dir);
    }
    return buf;
}

SetupStatus setup_status(const char* data_dir, int deep) {
    SetupStatus s;
    memset(&s, 0, sizeof s);
    s.manifest = vfs_open(data_dir);
    if (s.manifest) {
        s.mvc2_ready = vfs_ready(VFS_MVC2, deep);
        s.cvs2_stale = vfs_stale(VFS_CVS2);
        /* A damaged model or fighter can otherwise disappear silently at roster scan. */
        s.cvs2_ready = !s.cvs2_stale && vfs_ready(VFS_CVS2, 1);
    }
    return s;
}

/* ---- checking a disc ---- */

static int has_ext(const char* name, const char* ext) {
    size_t n = strlen(name), e = strlen(ext), i;
    if (n < e) {
        return 0;
    }
    for (i = 0; i < e; i++) {
        if (tolower((unsigned char)name[n - e + i]) != ext[i]) {
            return 0;
        }
    }
    return 1;
}

static int is_image_name(const char* name) {
    return has_ext(name, ".chd") || has_ext(name, ".gdi") || has_ext(name, ".cue") || has_ext(name, ".iso") ||
           has_ext(name, "track03.bin") || has_ext(name, "(track 3).bin");
}

/* what is at path: which game it is (want < 0: either), or why it is not that */
static void identify(const char* path, int want, SetupFound* f) {
    VfsSource src;
    int g;
    struct stat st;
    memset(f, 0, sizeof *f);
    snprintf(f->path, sizeof f->path, "%s", path);
    f->game = -1;
    f->image = !(stat(path, &st) == 0 && S_ISDIR(st.st_mode));
    if (!vfs_source_open(path, &src, f->note, sizeof f->note)) {
        f->result = VFS_E_UNREADABLE;
        return;
    }
    f->result = VFS_E_WRONG_GAME;
    for (g = 0; g < VFS_GAMES; g++) {
        char why[300];
        int r;
        r = vfs_inspect(&src, g, why, sizeof why);
        if (r == VFS_OK) {
            f->game = g;
            f->result = VFS_OK;
            f->note[0] = 0;
            break;
        }
        if (r == VFS_E_UNREADABLE || r == VFS_E_WRONG_REGION || (f->result != VFS_E_WRONG_REGION && g == (want >= 0 ? want : 0))) {
            f->result = r;
            snprintf(f->note, sizeof f->note, "%s", why);
            if (r == VFS_E_UNREADABLE) {
                break;
            }
        }
    }
    if (f->result == VFS_OK && want >= 0 && f->game != want) {
        f->result = VFS_E_WRONG_GAME;
        snprintf(f->note, sizeof f->note, "Found %s. Choose %s.", vfs_game_name[f->game],
                 vfs_game_name[want]);
    }
    src.close(src.ctx);
}

void setup_check(const char* path, int want, SetupFound* out) {
    identify(path, want, out);
}

static int exists_file(const char* dir, const char* name) {
    char p[1300];
    struct stat st;
    snprintf(p, sizeof p, "%s/%s", dir, name);
    return stat(p, &st) == 0 && S_ISREG(st.st_mode);
}

static void add_candidate(const char* path, SetupFound* out, int* n, int max, int quiet_dup) {
    int i;
    (void)quiet_dup;
    for (i = 0; i < *n; i++) {
        if (strcmp(out[i].path, path) == 0) {
            return;
        }
    }
    if (*n < max) {
        identify(path, -1, &out[*n]);
        (*n)++;
    }
}

static void scan_dir(const char* dir, SetupFound* out, int* n, int max) {
    DIR* d;
    struct dirent* e;
    if (exists_file(dir, "1ST_READ.BIN") || exists_file(dir, "STG00POL.BIN")) {
        add_candidate(dir, out, n, max, 0);
    }
    if ((d = opendir(dir)) == NULL) {
        return;
    }
    while ((e = readdir(d)) != NULL) {
        if (is_image_name(e->d_name)) {
            char p[1300];
            snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
            add_candidate(p, out, n, max, 0);
        }
    }
    closedir(d);
}

static int rank(const SetupFound* f) {
    return (f->result == VFS_OK ? 0 : 10) + (f->game == VFS_MVC2 ? 0 : 2) + (f->image ? 1 : 0);
}

static int by_rank(const void* a, const void* b) {
    return rank(a) - rank(b);
}

int setup_detect(const char* base, const char* config_dc, SetupFound* out, int max) {
    char p[1300], sub[1600];
    int n = 0;
    DIR* d;
    struct dirent* e;
    if (config_dc != NULL && config_dc[0] != 0) {
        if (config_dc[0] == '/' || config_dc[0] == '\\' || (config_dc[0] != 0 && config_dc[1] == ':')) {
            snprintf(p, sizeof p, "%s", config_dc);
        } else {
            join_base(base, config_dc, p, sizeof p);
        }
        scan_dir(p, out, &n, max);
    }
    /* The two flat file sets share names. Look one level down for separate disc folders. */
    static const char* const locations[] = { "disc", "mods/stages", "mods/fighters", NULL };
    for (int m = 0; locations[m]; m++) {
        join_base(base, locations[m], p, sizeof p);
        scan_dir(p, out, &n, max);
        if ((d = opendir(p)) != NULL) {
            while ((e = readdir(d)) != NULL) {
                struct stat st;
                if (e->d_name[0] == '.') {
                    continue;
                }
                snprintf(sub, sizeof sub, "%s/%s", p, e->d_name);
                if (stat(sub, &st) == 0 && S_ISDIR(st.st_mode)) {
                    scan_dir(sub, out, &n, max);
                }
            }
            closedir(d);
        }
    }
    snprintf(p, sizeof p, "%s", base);
    if (strlen(p) > 1 && (p[strlen(p) - 1] == '/' || p[strlen(p) - 1] == '\\')) {
        p[strlen(p) - 1] = 0;
    }
    scan_dir(p, out, &n, max);
    qsort(out, (size_t)n, sizeof *out, by_rank);
    return n;
}

int setup_extract(int game, const char* path, const VfsHooks* hooks, char* err, size_t err_size) {
    VfsSource src;
    int r;
    if (!vfs_source_open(path, &src, err, err_size)) {
        return VFS_E_UNREADABLE;
    }
    r = vfs_extract(game, &src, hooks, err, err_size);
    src.close(src.ctx);
    return r;
}

/* ---- the file browser ---- */

static int entry_order(const void* a, const void* b) {
    const SetupEntry* x = a;
    const SetupEntry* y = b;
    if (x->dir != y->dir) {
        return y->dir - x->dir;
    }
    return strcmp(x->name, y->name);       /* ".." sorts first among the folders */
}

int setup_browse(const char* dir, SetupEntry* out, int max) {
    DIR* d = opendir(dir);
    struct dirent* e;
    int n = 0;
    if (d == NULL) {
        return -1;
    }
    snprintf(out[n].name, sizeof out[n].name, "..");
    out[n].dir = 1;
    out[n].size = 0;
    n++;
    while (n < max && (e = readdir(d)) != NULL) {
        char p[1700];
        struct stat st;
        if (e->d_name[0] == '.' || strlen(e->d_name) >= sizeof out[0].name) {
            continue;
        }
        snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
        if (stat(p, &st) != 0) {
            continue;
        }
        if (S_ISDIR(st.st_mode) || (S_ISREG(st.st_mode) && is_image_name(e->d_name))) {
            snprintf(out[n].name, sizeof out[n].name, "%s", e->d_name);
            out[n].dir = S_ISDIR(st.st_mode);
            out[n].size = out[n].dir ? 0 : (long long)st.st_size;
            n++;
        }
    }
    closedir(d);
    qsort(out + 1, (size_t)n - 1, sizeof *out, entry_order);
    return n;
}

const char* setup_parent(const char* dir, char* buf, size_t size) {
    char* slash;
    snprintf(buf, size, "%s", dir);
    while (strlen(buf) > 1 && (buf[strlen(buf) - 1] == '/' || buf[strlen(buf) - 1] == '\\')) {
        buf[strlen(buf) - 1] = 0;
    }
    slash = strrchr(buf, '/');
    if (slash == NULL) {
        slash = strrchr(buf, '\\');
    }
    if (slash == NULL) {
        snprintf(buf, size, "/");
    } else if (slash == buf) {
        buf[1] = 0;
    } else {
        *slash = 0;
    }
    return buf;
}

/* ---- the command line ---- */

int setup_is_option(const char* arg, int* words) {
    *words = 1;
    if (strcmp(arg, "--prepare") == 0 || strcmp(arg, "--setup") == 0 || strcmp(arg, "--setup-cvs2") == 0) {
        return 1;
    }
    if (strcmp(arg, "--disc") == 0 || strcmp(arg, "--cvs2-disc") == 0) {
        *words = 2;
        return 1;
    }
    if (strncmp(arg, "--disc=", 7) == 0 || strncmp(arg, "--cvs2-disc=", 12) == 0) {
        return 1;
    }
    return 0;
}

void setup_parse_args(int argc, char** argv, SetupArgs* a) {
    int i;
    memset(a, 0, sizeof *a);
    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--prepare") == 0) {
            a->prepare = 1;
        } else if (strcmp(argv[i], "--setup") == 0) {
            a->setup = 1;
        } else if (strcmp(argv[i], "--setup-cvs2") == 0) {
            a->setup_cvs2 = 1;
        } else if (strcmp(argv[i], "--disc") == 0 && i + 1 < argc) {
            a->disc = argv[++i];
        } else if (strcmp(argv[i], "--cvs2-disc") == 0 && i + 1 < argc) {
            a->cvs2 = argv[++i];
        } else if (strncmp(argv[i], "--disc=", 7) == 0 && argv[i][7] != 0) {
            a->disc = argv[i] + 7;
        } else if (strncmp(argv[i], "--cvs2-disc=", 12) == 0 && argv[i][12] != 0) {
            a->cvs2 = argv[i] + 12;
        }
    }
}

/* ---- the headless step ---- */

typedef struct {
    FILE* out;
    int step, steps;
    const char* what;
    int last;
} Report;

static void one_line(char* s) {
    for (; *s != 0; s++) {
        if (*s == '\n' || *s == '\r') {
            *s = ' ';
        }
    }
}

static void say_progress(void* user, uint64_t done, uint64_t total, const char* name) {
    Report* r = user;
    double frac = total > 0 ? (double)done / (double)total : 1.0;
    int pct = (int)(frac * 100);
    (void)name;
    if (r->out != NULL && pct != r->last) {
        r->last = pct;
        fprintf(r->out, "progress %.3f %s (%u MB of %u MB)\n", ((double)r->step + frac) / (double)r->steps, r->what,
                (unsigned)(done >> 20), (unsigned)(total >> 20));
        fflush(r->out);
    }
}

static int fail_line(FILE* out, int game, const char* why, int code) {
    char text[400];
    snprintf(text, sizeof text, "%s", why);
    one_line(text);
    if (out != NULL) {
        fprintf(out, "wrong-input %s %s\n", vfs_game_id[game], text);
        fflush(out);
    }
    return code;
}

int setup_prepare(const SetupArgs* a, const char* data_dir, FILE* out) {
    SetupStatus s = setup_status(data_dir, 0);
    int need_mvc2 = !s.mvc2_ready, need_cvs2 = !s.cvs2_ready;
    Report rep;
    char err[400];
    int r;
    if (!need_mvc2 && !need_cvs2) {
        if (out != NULL) {
            fprintf(out, "progress 1 Already built\n");
            fflush(out);
        }
        return 0;
    }
    if (need_mvc2 && (!a->disc || !a->disc[0])) {
        return fail_line(out, VFS_MVC2, "no disc was given", 3);
    }
    rep.out = out;
    rep.step = 0;
    rep.steps = need_mvc2 + need_cvs2;
    rep.last = -1;
    if (!vfs_mkdirs(data_dir)) {
        return fail_line(out, need_mvc2 ? VFS_MVC2 : VFS_CVS2, "the data folder cannot be made", 4);
    }
    if (need_mvc2) {
        VfsHooks h = { say_progress, NULL, &rep };
        rep.what = "Extracting Marvel vs. Capcom 2";
        if (out != NULL) {
            fprintf(out, "progress 0 Reading the Marvel vs. Capcom 2 disc\n");
            fflush(out);
        }
        r = setup_extract(VFS_MVC2, a->disc, &h, err, sizeof err);
        if (r != VFS_OK) {
            return fail_line(out, VFS_MVC2, err, r == VFS_E_WRITE || r == VFS_E_NOMEM ? 4 : 2);
        }
        rep.step++;
        rep.last = -1;
    }
    if (need_cvs2) {
        VfsHooks h = { say_progress, NULL, &rep };
        if (!a->cvs2 || !a->cvs2[0]) {
            return fail_line(out, VFS_CVS2, "the Japanese Capcom vs. SNK 2 Dreamcast disc is required", 3);
        }
        rep.what = "Extracting Capcom vs. SNK 2";
        r = setup_extract(VFS_CVS2, a->cvs2, &h, err, sizeof err);
        if (r != VFS_OK) {
            return fail_line(out, VFS_CVS2, err, r == VFS_E_WRITE || r == VFS_E_NOMEM ? 4 : 2);
        }
    }
    if (out != NULL) {
        fprintf(out, "progress 1 Done\n");
        fflush(out);
    }
    return 0;
}
