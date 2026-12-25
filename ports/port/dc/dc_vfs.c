/*
 * dc_vfs.c  The typed data folder: classification, manifest, lookup, verification and extraction (see dc_vfs.h)
 */

#include "dc_vfs.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#include <io.h>
#define make_dir(p) _mkdir(p)
#else
#include <unistd.h>
#define make_dir(p) mkdir((p), 0777)
#endif

const char* const vfs_game_id[VFS_GAMES] = { "mvc2", "cvs2" };
const char* const vfs_game_name[VFS_GAMES] = { "Marvel vs. Capcom 2 (USA)", "Capcom vs. SNK 2 (Japan)" };
const char* const vfs_types[] = { "system", "menus", "fighters", "sounds", "music", "stages", "effects", "scenes",
                                  "online", "other", NULL };

#define MANIFEST "manifest.txt"
#define CHUNK (1u << 20)

/* ---- the tables ---- */

/* Disc 2 is a single required set. Keep the version for a complete existing import.
   When adding a new fighter or stage, add its files here and advance the table version. */
typedef struct {
    const char* name;
    uint32_t size;
    const char* type;
} Row;

int vfs_cvs2_table_version = 5;     /* 5 adds Maki's files. */
static const Row cvs2_rows[] = {
    { "STG00POL.BIN", 274072, "stages" }, { "STG00TEX.BIN", 830400, "stages" },
    { "STG01POL.BIN", 381712, "stages" }, { "STG01TEX.BIN", 769742, "stages" },
    { "STG02POL.BIN", 147384, "stages" }, { "STG02TEX.BIN", 747518, "stages" },
    { "STG03POL.BIN", 192784, "stages" }, { "STG03TEX.BIN", 701928, "stages" },
    { "STG04POL.BIN", 344296, "stages" }, { "STG04TEX.BIN", 709108, "stages" },
    { "STG05POL.BIN", 267528, "stages" }, { "STG05TEX.BIN", 487690, "stages" },
    { "STG06POL.BIN", 151496, "stages" }, { "STG06TEX.BIN", 746794, "stages" },
    { "STG07POL.BIN", 245536, "stages" }, { "STG07TEX.BIN", 539796, "stages" },
    { "STG08POL.BIN", 258648, "stages" }, { "STG08TEX.BIN", 578182, "stages" },
    { "STG09POL.BIN", 130408, "stages" }, { "STG09TEX.BIN", 761068, "stages" },
    { "STG0APOL.BIN", 65416, "stages" },  { "STG0ATEX.BIN", 7204, "stages" },
    /* the alternate textures (night, say) of stages 1, 2, 4, 5 and 7 */
    { "STGE1TEX.BIN", 769138, "stages" }, { "STGE2TEX.BIN", 746866, "stages" },
    { "STGE4TEX.BIN", 708992, "stages" }, { "STGE5TEX.BIN", 490966, "stages" },
    { "STGE7TEX.BIN", 542404, "stages" },
    /* The twelve tracks, including both Burning City tracks, and the stage sound banks. */
    { "ADX_ST00.BIN", 3813376, "music" }, { "ADX_ST01.BIN", 4237312, "music" },
    { "ADX_ST02.BIN", 3575808, "music" }, { "ADX_ST03.BIN", 3926016, "music" },
    { "ADX_ST04.BIN", 4229120, "music" }, { "ADX_ST05.BIN", 3758080, "music" },
    { "ADX_ST06.BIN", 3051520, "music" }, { "ADX_ST07.BIN", 2826240, "music" },
    { "ADX_ST08.BIN", 2582528, "music" }, { "ADX_ST09.BIN", 4589568, "music" },
    { "ADX_ST0A.BIN", 3971072, "music" }, { "ADX_ST0B.BIN", 2979840, "music" },
    { "SND_COMN.BIN", 712968, "sounds" }, { "SND_ST00.BIN", 56616, "sounds" },
    { "SND_ST01.BIN", 47040, "sounds" },  { "SND_ST02.BIN", 129144, "sounds" },
    { "SND_ST03.BIN", 46332, "sounds" },  { "SND_ST04.BIN", 78560, "sounds" },
    { "SND_ST05.BIN", 129452, "sounds" }, { "SND_ST06.BIN", 69880, "sounds" },
    { "SND_ST07.BIN", 82120, "sounds" },  { "SND_ST08.BIN", 98796, "sounds" },
    { "SND_ST09.BIN", 113640, "sounds" },
    /* Kyosuke Kagami (fighter 0x25), including his sound bank and portraits. */
    { "PL25PAK.BIN", 1164032, "fighters" }, { "PL25_TBL.BIN", 34468, "fighters" },
    { "PL25_HIT.BIN", 12718, "fighters" },  { "PL25_FAC.BIN", 67792, "fighters" },
    { "SND_PL25.BIN", 387800, "sounds" },
    /* Vega / Claw (fighter 0x08), including his sound bank and portraits. */
    { "PL08PAK.BIN", 834560, "fighters" }, { "PL08_TBL.BIN", 40784, "fighters" },
    { "PL08_HIT.BIN", 27558, "fighters" }, { "PL08_FAC.BIN", 87152, "fighters" },
    { "SND_PL08.BIN", 356164, "sounds" },
    /* Yun (fighter 0x2C), including his sound bank and portraits. */
    { "PL2CPAK.BIN", 1064096, "fighters" }, { "PL2C_TBL.BIN", 33672, "fighters" },
    { "PL2C_HIT.BIN", 11722, "fighters" },  { "PL2C_FAC.BIN", 85136, "fighters" },
    { "SND_PL2C.BIN", 350520, "sounds" },
    /* Maki (fighter 0x24), including her sound bank and portraits. */
    { "PL24PAK.BIN", 817280, "fighters" }, { "PL24_TBL.BIN", 28168, "fighters" },
    { "PL24_HIT.BIN", 26886, "fighters" },  { "PL24_FAC.BIN", 105456, "fighters" },
    { "SND_PL24.BIN", 423404, "sounds" },
};
#define N_CVS2 ((int)(sizeof cvs2_rows / sizeof cvs2_rows[0]))

/* the USA Marvel vs. Capcom 2 is told by these (as dc_gd.c's disc_files) */
static const struct {
    const char* name;
    uint32_t size;
} mvc2_identity[] = {
    { "1ST_READ.BIN", 1809817 }, { "AICADRV.BIN", 59264 },   { "FONT.BIN", 73792 },       { "SELTEX.BIN", 1591990 },
    { "PL00_DAT.BIN", 557408 },  { "PL3A_DAT.BIN", 464448 }, { "STG00POL.BIN", 173976 }, { "ADX_SELC.BIN", 417792 },
};
#define N_MVC2_ID ((int)(sizeof mvc2_identity / sizeof mvc2_identity[0]))

/* ---- names ---- */

static int ieq(const char* a, const char* b) {
    while (*a != 0 && *b != 0 && toupper((unsigned char)*a) == toupper((unsigned char)*b)) {
        a++, b++;
    }
    return *a == 0 && *b == 0;
}

static int icmp(const char* a, const char* b) {
    while (*a != 0 && toupper((unsigned char)*a) == toupper((unsigned char)*b)) {
        a++, b++;
    }
    return toupper((unsigned char)*a) - toupper((unsigned char)*b);
}

static int istarts(const char* s, const char* prefix) {
    while (*prefix != 0) {
        if (toupper((unsigned char)*s) != *prefix) {
            return 0;
        }
        s++, prefix++;
    }
    return 1;
}

static int iends(const char* s, const char* end) {
    size_t n = strlen(s), e = strlen(end);
    return n >= e && ieq(s + n - e, end);
}

static int is_hex2(const char* s) {
    return isxdigit((unsigned char)s[0]) && isxdigit((unsigned char)s[1]);
}

/* a name that stays inside the data folder on every system */
static int safe_name(const char* name) {
    const char* p;
    size_t n = strlen(name);
    if (n == 0 || n > 120 || name[0] == '/' || name[0] == '.') {
        return 0;
    }
    for (p = name; *p != 0; p++) {
        unsigned char c = (unsigned char)*p;
        if (c < 32 || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|' ||
            c == 127) {
            return 0;
        }
        if (c == '/' && (p[1] == '/' || p[1] == '.' || p[1] == 0)) {
            return 0;
        }
    }
    return 1;
}

/* Marvel vs. Capcom 2's: from the names the game's file table (src/dc/am_load.c) and the disc use */
static const char* mvc2_type(const char* name) {
    if (strchr(name, '/') != NULL) {
        return istarts(name, "DP") ? "online" : "other";      /* DPETC, DPFONT, DPSS, DPTEX, DPWWW: the DreamPassport content */
    }
    if (istarts(name, "PL") && is_hex2(name + 2) && name[4] == '_') {
        if (ieq(name + 5, "VOI.BIN")) {
            return "sounds";
        }
        if (ieq(name + 5, "DAT.BIN") || ieq(name + 5, "FAC.BIN") || ieq(name + 5, "WIN.BIN")) {
            return "fighters";
        }
    }
    if (istarts(name, "S_PL") && is_hex2(name + 4) && strlen(name) == 11 && ieq(name + 7, ".BIN")) {
        return "fighters";      /* a fighter's six colour palettes, A to F */
    }
    if (istarts(name, "ADX_")) {
        return "music";
    }
    if (istarts(name, "SE_")) {
        return "sounds";
    }
    if (istarts(name, "STG") && (iends(name, "POL.BIN") || iends(name, "TEX.BIN")) && strlen(name) == 12) {
        return "stages";
    }
    if (istarts(name, "EFKY")) {
        return "effects";
    }
    if (istarts(name, "DM") && is_hex2(name + 2)) {
        return "scenes";        /* the demo scenes (title, endings, the attract mode): models and textures */
    }
    if (istarts(name, "SEL") || istarts(name, "END") || ieq(name, "PALTEX.BIN")) {
        return "menus";
    }
    if (ieq(name, "2_DP.BIN") || ieq(name, "DP2.INI") || ieq(name, "SG_DPLDR.BIN")) {
        return "online";
    }
    if (ieq(name, "1ST_READ.BIN") || ieq(name, "AICADRV.BIN") || ieq(name, "DEBUG.BIN") || ieq(name, "VS4.BIN") ||
        ieq(name, "FONT.BIN") || ieq(name, "ERR_MES.BIN") || ieq(name, "KEYBOARD.BIN") || ieq(name, "ASK.BIN") ||
        ieq(name, "MAIGO.BIN") || ieq(name, "0GDTEX.PVR") || istarts(name, "NOWLOAD") ||
        (istarts(name, "S") && is_hex2(name + 1) && ieq(name + 3, "RM04.BIN"))) {
        return "system";
    }
    return "other";
}

static const Row* cvs2_row(const char* name) {
    int i;
    for (i = 0; i < N_CVS2; i++) {
        if (ieq(cvs2_rows[i].name, name)) {
            return &cvs2_rows[i];
        }
    }
    return NULL;
}

const char* vfs_type(int game, const char* name) {
    if (game == VFS_MVC2) {
        return safe_name(name) ? mvc2_type(name) : NULL;
    }
    if (game == VFS_CVS2) {
        const Row* r = cvs2_row(name);
        return r != NULL ? r->type : NULL;
    }
    return NULL;
}

int vfs_rel(int game, const char* name, char* out, size_t size) {
    const char* type = vfs_type(game, name);
    int n;
    if (type == NULL || !safe_name(name)) {
        return 0;
    }
    n = snprintf(out, size, "%s/%s%s", type, game == VFS_CVS2 ? "cvs2_" : "", name);
    return n > 0 && (size_t)n < size;
}

uint64_t vfs_hash_bytes(uint64_t h, const void* p, size_t n) {
    const unsigned char* b = p;
    size_t i;
    for (i = 0; i < n; i++) {
        h = (h ^ b[i]) * 1099511628211ull;
    }
    return h;
}

/* ---- the manifest in memory ---- */

typedef struct {
    int game;
    uint64_t size, hash;
    char name[128];
    char rel[160];
} Entry;

static Entry* entries;
static int n_entries, max_entries;
static int g_present[VFS_GAMES], g_version[VFS_GAMES];
static char data_dir[1100];

static int by_key(const void* a, const void* b) {
    const Entry* x = a;
    const Entry* y = b;
    return x->game != y->game ? x->game - y->game : icmp(x->name, y->name);
}

static int add_entry(const Entry* e) {
    if (n_entries == max_entries) {
        int more = max_entries != 0 ? max_entries * 2 : 1024;
        Entry* p = realloc(entries, (size_t)more * sizeof *p);
        if (p == NULL) {
            return 0;
        }
        entries = p;
        max_entries = more;
    }
    entries[n_entries++] = *e;
    return 1;
}

static const Entry* find(int game, const char* name) {
    Entry key;
    if (game < 0 || game >= VFS_GAMES || n_entries == 0) {
        return NULL;
    }
    key.game = game;
    snprintf(key.name, sizeof key.name, "%s", name);
    return bsearch(&key, entries, (size_t)n_entries, sizeof *entries, by_key);
}

static void forget_all(void) {
    free(entries);
    entries = NULL;
    n_entries = max_entries = 0;
    memset(g_present, 0, sizeof g_present);
    memset(g_version, 0, sizeof g_version);
}

static void forget_game(int game) {
    int i, k = 0;
    for (i = 0; i < n_entries; i++) {
        if (entries[i].game != game) {
            entries[k++] = entries[i];
        }
    }
    n_entries = k;
    g_present[game] = 0;
}

int vfs_mkdirs(const char* path) {
    char tmp[1200];
    size_t i, n = strlen(path);
    struct stat st;
    if (n == 0 || n >= sizeof tmp) {
        return 0;
    }
    memcpy(tmp, path, n + 1);
    for (i = 1; i <= n; i++) {
        if (tmp[i] == '/' || tmp[i] == '\\' || tmp[i] == 0) {
            char c = tmp[i];
            tmp[i] = 0;
            if (i > 1 && !(i == 2 && tmp[1] == ':') && stat(tmp, &st) != 0 && make_dir(tmp) != 0 && errno != EEXIST) {
                return 0;
            }
            tmp[i] = c;
        }
    }
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

/* a file whole into memory (a manifest is small); NULL when unreadable */
static char* slurp(const char* path, size_t* n) {
    FILE* f = fopen(path, "rb");
    char* buf = NULL;
    long len;
    if (f == NULL) {
        return NULL;
    }
    if (fseek(f, 0, SEEK_END) == 0 && (len = ftell(f)) > 0 && len < (64l << 20) && fseek(f, 0, SEEK_SET) == 0 &&
        (buf = malloc((size_t)len + 1)) != NULL) {
        if (fread(buf, 1, (size_t)len, f) != (size_t)len) {
            free(buf);
            buf = NULL;
        } else {
            buf[len] = 0;
            *n = (size_t)len;
        }
    }
    fclose(f);
    return buf;
}

static int path_of(const Entry* e, char* buf, size_t size) {
    int n = snprintf(buf, size, "%s/%s", data_dir, e->rel);
    return n > 0 && (size_t)n < size;
}

/* the manifest text: lines of tab-separated fields, a checksum of all of it before the last line */
static int parse_manifest(char* text, size_t len) {
    char* z;
    char* line;
    uint64_t want, got;
    if (len < 20 || memcmp(text, "MVC2VFS\t1\n", 10) != 0) {
        return 0;
    }
    /* the last line: z<TAB>hash */
    z = text + len;
    while (z > text && z[-1] == '\n') {
        z--;
    }
    while (z > text && z[-1] != '\n') {
        z--;
    }
    if (strncmp(z, "z\t", 2) != 0) {
        return 0;
    }
    want = strtoull(z + 2, NULL, 16);
    got = vfs_hash_bytes(VFS_HASH_INIT, text, (size_t)(z - text));
    if (want != got) {
        return 0;
    }
    *z = 0;
    for (line = strchr(text, '\n') + 1; line != NULL && *line != 0;) {
        char* next = strchr(line, '\n');
        char* f[6];
        int k = 0;
        char* p = line;
        if (next != NULL) {
            *next++ = 0;
        }
        f[k++] = p;
        while (k < 6 && (p = strchr(p, '\t')) != NULL) {
            *p++ = 0;
            f[k++] = p;
        }
        if (f[0][0] == 'g' && k == 4) {
            int g = atoi(f[1]);
            if (g < 0 || g >= VFS_GAMES) {
                return 0;
            }
            g_present[g] = 1;
            g_version[g] = atoi(f[2]);
        } else if (f[0][0] == 'f' && k == 6) {
            Entry e;
            e.game = atoi(f[1]);
            e.size = strtoull(f[2], NULL, 10);
            e.hash = strtoull(f[3], NULL, 16);
            if (e.game < 0 || e.game >= VFS_GAMES || strlen(f[4]) >= sizeof e.rel || strlen(f[5]) >= sizeof e.name ||
                !safe_name(f[4]) || !safe_name(f[5])) {
                return 0;
            }
            snprintf(e.rel, sizeof e.rel, "%s", f[4]);
            snprintf(e.name, sizeof e.name, "%s", f[5]);
            if (!add_entry(&e)) {
                return 0;
            }
        } else {
            return 0;
        }
        line = next;
    }
    qsort(entries, (size_t)n_entries, sizeof *entries, by_key);
    return 1;
}

int vfs_open(const char* dir) {
    char path[1200];
    size_t n = 0;
    char* text;
    vfs_close();
    snprintf(data_dir, sizeof data_dir, "%s", dir);
    snprintf(path, sizeof path, "%s/%s", dir, MANIFEST);
    text = slurp(path, &n);
    if (text == NULL) {
        return 0;
    }
    if (!parse_manifest(text, n)) {
        forget_all();       /* corrupt or cut short: as if there were none, so that setup runs again */
        free(text);
        return 0;
    }
    free(text);
    return 1;
}

void vfs_close(void) {
    forget_all();
}

const char* vfs_data_dir(void) {
    return data_dir;
}

static int write_manifest(void) {
    char path[1200], tmp[1210];
    size_t cap = (size_t)n_entries * 400 + 4096, len = 0;
    char* text = malloc(cap);
    FILE* f;
    uint64_t h;
    int g, i, ok;
    if (text == NULL) {
        return 0;
    }
    len += (size_t)snprintf(text + len, cap - len, "MVC2VFS\t1\n");
    for (g = 0; g < VFS_GAMES; g++) {
        int count = 0;
        for (i = 0; i < n_entries; i++) {
            count += entries[i].game == g;
        }
        if (!g_present[g]) {
            continue;
        }
        len += (size_t)snprintf(text + len, cap - len, "g\t%d\t%d\t%d\n", g, g_version[g], count);
        for (i = 0; i < n_entries; i++) {
            if (entries[i].game == g) {
                len += (size_t)snprintf(text + len, cap - len, "f\t%d\t%llu\t%016llx\t%s\t%s\n", g,
                                        (unsigned long long)entries[i].size, (unsigned long long)entries[i].hash,
                                        entries[i].rel, entries[i].name);
            }
        }
    }
    h = vfs_hash_bytes(VFS_HASH_INIT, text, len);
    len += (size_t)snprintf(text + len, cap - len, "z\t%016llx\n", (unsigned long long)h);
    snprintf(path, sizeof path, "%s/%s", data_dir, MANIFEST);
    snprintf(tmp, sizeof tmp, "%s.part", path);
    f = fopen(tmp, "wb");
    ok = f != NULL && fwrite(text, 1, len, f) == len && fflush(f) == 0;
#ifndef _WIN32
    ok = ok && fsync(fileno(f)) == 0;
#endif
    ok = (f == NULL || fclose(f) == 0) && ok;
    free(text);
    if (ok) {
#ifdef _WIN32
        remove(path);
#endif
        ok = rename(tmp, path) == 0;
    }
    if (!ok) {
        remove(tmp);
    }
    return ok;
}

/* ---- lookup and checks ---- */

int vfs_has(int game, const char* name) {
    return find(game, name) != NULL;
}

long vfs_size(int game, const char* name) {
    const Entry* e = find(game, name);
    return e != NULL ? (long)e->size : -1;
}

const char* vfs_path(int game, const char* name, char* buf, size_t size) {
    const Entry* e = find(game, name);
    return e != NULL && path_of(e, buf, size) ? buf : NULL;
}

int vfs_file_count(int game) {
    int i, n = 0;
    for (i = 0; i < n_entries; i++) {
        n += entries[i].game == game;
    }
    return n;
}

void vfs_each(int game, void (*each)(void* user, const char* name, uint64_t size), void* user) {
    int i;
    for (i = 0; i < n_entries; i++) {
        if (entries[i].game == game) {
            each(user, entries[i].name, entries[i].size);
        }
    }
}

uint64_t vfs_game_bytes(int game) {
    int i;
    uint64_t n = 0;
    for (i = 0; i < n_entries; i++) {
        n += entries[i].game == game ? entries[i].size : 0;
    }
    return n;
}

void vfs_stats(int game, const char* type, int* files, uint64_t* bytes) {
    int i;
    *files = 0;
    *bytes = 0;
    for (i = 0; i < n_entries; i++) {
        if (entries[i].game == game && (type == NULL || strncmp(entries[i].rel, type, strlen(type)) == 0) &&
            (type == NULL || entries[i].rel[strlen(type)] == '/')) {
            (*files)++;
            *bytes += entries[i].size;
        }
    }
}

static int file_hash(const char* path, uint64_t* size, uint64_t* hash) {
    FILE* f = fopen(path, "rb");
    unsigned char* buf = malloc(CHUNK);
    size_t n;
    uint64_t h = VFS_HASH_INIT, total = 0;
    if (f == NULL || buf == NULL) {
        if (f != NULL) {
            fclose(f);
        }
        free(buf);
        return 0;
    }
    while ((n = fread(buf, 1, CHUNK, f)) > 0) {
        h = vfs_hash_bytes(h, buf, n);
        total += n;
    }
    n = (size_t)ferror(f);
    fclose(f);
    free(buf);
    *size = total;
    *hash = h;
    return n == 0;
}

const char* vfs_first_bad(int game, int deep) {
    static char name[128];
    char path[1400];
    int i;
    for (i = 0; i < n_entries; i++) {
        struct stat st;
        const Entry* e = &entries[i];
        int bad;
        if (e->game != game) {
            continue;
        }
        bad = !path_of(e, path, sizeof path) || stat(path, &st) != 0 || !S_ISREG(st.st_mode) ||
              (uint64_t)st.st_size != e->size;
        if (!bad && deep) {
            uint64_t size, hash;
            bad = !file_hash(path, &size, &hash) || size != e->size || hash != e->hash;
        }
        if (bad) {
            snprintf(name, sizeof name, "%s", e->name);
            return name;
        }
    }
    return NULL;
}

static int have_required(int game) {
    int i;
    if (game == VFS_MVC2) {
        for (i = 0; i < N_MVC2_ID; i++) {
            const Entry* e = find(game, mvc2_identity[i].name);
            if (e == NULL || e->size != mvc2_identity[i].size) {
                return 0;
            }
        }
        return 1;
    }
    for (i = 0; i < N_CVS2; i++) {
        const Entry* e = find(game, cvs2_rows[i].name);
        if (e == NULL || e->size != cvs2_rows[i].size) {
            return 0;
        }
    }
    return 1;
}

int vfs_ready(int game, int deep) {
    return game >= 0 && game < VFS_GAMES && g_present[game] && have_required(game) && vfs_first_bad(game, deep) == NULL;
}

int vfs_stale(int game) {
    return game == VFS_CVS2 && g_present[game] && g_version[game] < vfs_cvs2_table_version;
}

/* ---- sources ---- */

typedef struct {
    char dir[1100];
    FILE* f;
    char open_name[160];
} FolderCtx;

typedef struct {
    VfsAdd add;
    void* user;
    int ok;
} WalkCtx;

/* a root file of a disc has one of these; anything else in a folder beside a disc is the player's, not the disc's */
static int disc_root_ext(const char* name) {
    const char* dot = strrchr(name, '.');
    /* The player's save also fits ISO 9660's 8.3 limit. */
    return dot != NULL && dot - name <= 8 && !ieq(name, "savegame.bin") &&
           (iends(name, ".BIN") || iends(name, ".PVR") || iends(name, ".INI"));
}

static int walk_dir(const char* base, const char* sub, int depth, WalkCtx* w) {
    char path[1500];
    DIR* d;
    struct dirent* e;
    snprintf(path, sizeof path, "%s%s%s", base, sub[0] != 0 ? "/" : "", sub);
    d = opendir(path);
    if (d == NULL) {
        return 0;
    }
    while ((e = readdir(d)) != NULL) {
        char rel[256], full[1700];
        struct stat st;
        if (e->d_name[0] == '.' || strlen(e->d_name) > 100 || strlen(sub) + strlen(e->d_name) + 2 > sizeof rel) {
            continue;
        }
        snprintf(rel, sizeof rel, "%s%s%s", sub, sub[0] != 0 ? "/" : "", e->d_name);
        snprintf(full, sizeof full, "%s/%s", base, rel);
        if (stat(full, &st) != 0) {
            continue;
        }
        if (S_ISDIR(st.st_mode)) {
            /* only a disc's own folders: upper case 8 letters or fewer, as ISO 9660 has them */
            if (depth < 3 && strlen(e->d_name) <= 8 && strspn(e->d_name, "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") == strlen(e->d_name)) {
                walk_dir(base, rel, depth + 1, w);
            }
        } else if (S_ISREG(st.st_mode) && (sub[0] != 0 || disc_root_ext(e->d_name)) && !ieq(e->d_name, "UNPACK.TMP") &&
                   strchr(e->d_name, ' ') == NULL && !iends(e->d_name, ".part")) {
            w->add(w->user, rel, (uint64_t)st.st_size);
        }
    }
    closedir(d);
    return 1;
}

static int folder_list(void* ctx, VfsAdd add, void* user) {
    FolderCtx* c = ctx;
    WalkCtx w;
    char mark[1200];
    struct stat st;
    w.add = add;
    w.user = user;
    w.ok = 1;
    snprintf(mark, sizeof mark, "%s/UNPACK.TMP", c->dir);
    if (stat(mark, &st) == 0) {
        return 0;       /* an unpack that did not end: not a whole disc */
    }
    return walk_dir(c->dir, "", 0, &w);
}

static int folder_read(void* ctx, const char* name, uint64_t off, void* buf, uint32_t len) {
    FolderCtx* c = ctx;
    if (c->f == NULL || strcmp(c->open_name, name) != 0) {
        char path[1500];
        if (c->f != NULL) {
            fclose(c->f);
            c->f = NULL;
        }
        snprintf(path, sizeof path, "%s/%s", c->dir, name);
        if ((c->f = fopen(path, "rb")) == NULL) {
            return 0;
        }
        snprintf(c->open_name, sizeof c->open_name, "%s", name);
    }
    if (fseek(c->f, (long)off, SEEK_SET) != 0) {
        return 0;
    }
    return fread(buf, 1, len, c->f) == len;
}

static void folder_close(void* ctx) {
    FolderCtx* c = ctx;
    if (c != NULL) {
        if (c->f != NULL) {
            fclose(c->f);
        }
        free(c);
    }
}

int vfs_folder_source(const char* dir, VfsSource* out) {
    FolderCtx* c = calloc(1, sizeof *c);
    struct stat st;
    if (c == NULL || stat(dir, &st) != 0 || !S_ISDIR(st.st_mode) || strlen(dir) >= sizeof c->dir) {
        free(c);
        return 0;
    }
    snprintf(c->dir, sizeof c->dir, "%s", dir);
    out->ctx = c;
    out->list = folder_list;
    out->read = folder_read;
    out->close = folder_close;
    return 1;
}

int vfs_source_open(const char* path, VfsSource* out, char* err, size_t err_size) {
    struct stat st;
    if (stat(path, &st) != 0) {
        snprintf(err, err_size, "%s cannot be opened (%s).", path, strerror(errno));
        return 0;
    }
    if (S_ISDIR(st.st_mode)) {
        if (!vfs_folder_source(path, out)) {
            snprintf(err, err_size, "The folder %s cannot be read.", path);
            return 0;
        }
        return 1;
    }
    return vfs_image_source_open(path, out, err, err_size);
}

/* ---- what a source holds ---- */

typedef struct {
    struct {
        char name[160];
        uint64_t bytes;
    }* v;
    int n, cap, bad;
} Listing;

static void list_add(void* user, const char* name, uint64_t bytes) {
    Listing* l = user;
    if (l->n == l->cap) {
        int more = l->cap != 0 ? l->cap * 2 : 1024;
        void* p = realloc(l->v, (size_t)more * sizeof *l->v);
        if (p == NULL) {
            l->bad = 1;
            return;
        }
        l->v = p;
        l->cap = more;
    }
    if (strlen(name) < sizeof l->v[0].name) {
        snprintf(l->v[l->n].name, sizeof l->v[0].name, "%s", name);
        l->v[l->n].bytes = bytes;
        l->n++;
    }
}

static long listed(const Listing* l, const char* name) {
    int i;
    for (i = 0; i < l->n; i++) {
        if (ieq(l->v[i].name, name)) {
            return (long)l->v[i].bytes;
        }
    }
    return -1;
}

/* how many of the game's identifying files are there in the right size, and how many are there at all */
static void match(const Listing* l, int game, int* right, int* present, int* total, const char** wrong) {
    int i;
    *right = *present = *total = 0;
    *wrong = NULL;
    if (game == VFS_MVC2) {
        for (i = 0; i < N_MVC2_ID; i++) {
            long s = listed(l, mvc2_identity[i].name);
            (*total)++;
            *present += s >= 0;
            *right += s == (long)mvc2_identity[i].size;
            if (s >= 0 && s != (long)mvc2_identity[i].size && *wrong == NULL) {
                *wrong = mvc2_identity[i].name;
            }
        }
    } else {
        for (i = 0; i < N_CVS2; i++) {
            long s = listed(l, cvs2_rows[i].name);
            (*total)++;
            *present += s >= 0;
            *right += s == (long)cvs2_rows[i].size;
            if (s >= 0 && s != (long)cvs2_rows[i].size && *wrong == NULL) {
                *wrong = cvs2_rows[i].name;
            }
        }
    }
}

static int judge(const Listing* l, int want, char* why, size_t why_size) {
    int right, present, total, r2, p2, t2;
    const char* wrong;
    const char* w2;
    int other = want == VFS_MVC2 ? VFS_CVS2 : VFS_MVC2;
    if (l->n == 0) {
        snprintf(why, why_size, "There are no disc files here (it needs an image, or a folder with 1ST_READ.BIN and the rest).");
        return VFS_E_WRONG_GAME;
    }
    match(l, want, &right, &present, &total, &wrong);
    if (right == total) {
        return VFS_OK;
    }
    match(l, other, &r2, &p2, &t2, &w2);
    if (r2 == t2) {
        snprintf(why, why_size, "Found %s. Choose %s.", vfs_game_name[other], vfs_game_name[want]);
        return VFS_E_WRONG_GAME;
    }
    if (want == VFS_CVS2 && wrong == NULL && right >= 2) {
        for (int i = 0; i < N_CVS2; i++) {
            if (listed(l, cvs2_rows[i].name) < 0) {
                snprintf(why, why_size, "Missing %s. Select the complete Japanese Capcom vs. SNK 2 disc.", cvs2_rows[i].name);
                return VFS_E_WRONG_REGION;
            }
        }
    }
    if (present >= total / 2 + 1) {
        snprintf(why, why_size,
                 "This looks like %s but not that release: %s is not the size it should be. The port takes the %s disc.",
                 want == VFS_MVC2 ? "Marvel vs. Capcom 2" : "Capcom vs. SNK 2", wrong != NULL ? wrong : "a file",
                 vfs_game_name[want]);
        return VFS_E_WRONG_REGION;
    }
    snprintf(why, why_size, "This is not the disc of %s: its game files are not there.", vfs_game_name[want]);
    return VFS_E_WRONG_GAME;
}

int vfs_inspect(const VfsSource* src, int want, char* why, size_t why_size) {
    Listing l;
    int r;
    memset(&l, 0, sizeof l);
    if (!src->list(src->ctx, list_add, &l) || l.bad) {
        free(l.v);
        snprintf(why, why_size, "The disc could not be read. Is it a Dreamcast disc image, or a folder of its files?");
        return VFS_E_UNREADABLE;
    }
    if (l.n == 0) {
        free(l.v);
        snprintf(why, why_size, "There are no disc files here (it needs an image, or a folder with 1ST_READ.BIN and the rest).");
        return VFS_E_WRONG_GAME;
    }
    r = judge(&l, want, why, why_size);
    free(l.v);
    return r;
}

/* ---- extraction ---- */

static int replace_file(const char* tmp, const char* dest) {
#ifdef _WIN32
    remove(dest);
#endif
    return rename(tmp, dest) == 0;
}

int vfs_extract(int game, const VfsSource* src, const VfsHooks* hooks, char* err, size_t err_size) {
    Listing l;
    Entry* made = NULL;
    int n_made = 0, i, r, ret = VFS_OK;
    uint64_t total = 0, done = 0;
    unsigned char* buf = NULL;
    char dest[1500], tmp[1520], dir[1500];
    memset(&l, 0, sizeof l);
    err[0] = 0;
    if (data_dir[0] == 0) {
        snprintf(err, err_size, "No data folder is set.");
        return VFS_E_WRITE;
    }
    if (!src->list(src->ctx, list_add, &l) || l.bad) {
        free(l.v);
        snprintf(err, err_size, "The disc could not be read. Is it a Dreamcast disc image, or a folder of its files?");
        return VFS_E_UNREADABLE;
    }
    if ((r = judge(&l, game, err, err_size)) != VFS_OK) {
        free(l.v);
        return r;
    }
    made = calloc((size_t)l.n, sizeof *made);
    buf = malloc(CHUNK);
    if (made == NULL || buf == NULL) {
        ret = VFS_E_NOMEM;
        snprintf(err, err_size, "Out of memory.");
        goto done;
    }
    for (i = 0; i < l.n; i++) {
        Entry e;
        const Row* row = game == VFS_CVS2 ? cvs2_row(l.v[i].name) : NULL;
        if ((game == VFS_CVS2 && (row == NULL || row->size != l.v[i].bytes)) ||
            !vfs_rel(game, l.v[i].name, e.rel, sizeof e.rel) || strlen(l.v[i].name) >= sizeof e.name) {
            continue;
        }
        e.game = game;
        e.size = l.v[i].bytes;
        e.hash = 0;
        snprintf(e.name, sizeof e.name, "%s", l.v[i].name);
        made[n_made++] = e;
        total += e.size;
    }
    for (i = 0; i < n_made; i++) {
        Entry* e = &made[i];
        uint64_t off = 0, h = VFS_HASH_INIT;
        FILE* f;
        char* slash;
        int ok = 1;
        snprintf(dest, sizeof dest, "%s/%s", data_dir, e->rel);
        snprintf(tmp, sizeof tmp, "%s.part", dest);
        snprintf(dir, sizeof dir, "%s", dest);
        slash = strrchr(dir, '/');
        if (slash != NULL) {
            *slash = 0;
        }
        if (!vfs_mkdirs(dir) || (f = fopen(tmp, "wb")) == NULL) {
            snprintf(err, err_size, "The file %s cannot be written (%s). Is the folder read-only or the disk full?", dest,
                     strerror(errno));
            ret = VFS_E_WRITE;
            goto done;
        }
        while (ok && off < e->size) {
            uint32_t n = e->size - off < CHUNK ? (uint32_t)(e->size - off) : CHUNK;
            if (hooks != NULL && hooks->cancel != NULL && hooks->cancel(hooks->user)) {
                fclose(f);
                remove(tmp);
                snprintf(err, err_size, "Stopped.");
                ret = VFS_E_CANCELLED;
                goto done;
            }
            if (!src->read(src->ctx, e->name, off, buf, n)) {
                fclose(f);
                remove(tmp);
                snprintf(err, err_size, "%s could not be read from the disc. The image may be damaged.", e->name);
                ret = VFS_E_UNREADABLE;
                goto done;
            }
            if (fwrite(buf, 1, n, f) != n) {
                ok = 0;
                break;
            }
            h = vfs_hash_bytes(h, buf, n);
            off += n;
            done += n;
            if (hooks != NULL && hooks->progress != NULL) {
                hooks->progress(hooks->user, done, total, e->name);
            }
        }
        ok = ok && fflush(f) == 0;
#ifndef _WIN32
        ok = ok && fsync(fileno(f)) == 0;
#endif
        ok = fclose(f) == 0 && ok;
        if (!ok || !replace_file(tmp, dest)) {
            remove(tmp);
            snprintf(err, err_size, "The file %s could not be written. Is the disk full?", dest);
            ret = VFS_E_WRITE;
            goto done;
        }
        e->hash = h;
        if (hooks != NULL && hooks->progress != NULL && e->size == 0) {
            hooks->progress(hooks->user, done, total, e->name);
        }
    }
    /* the manifest last: only now are these files the game's */
    {
        int old_present = g_present[game], old_version = g_version[game];
        Entry* old = NULL;
        int n_old = n_entries, k;
        if (n_entries > 0 && (old = malloc((size_t)n_entries * sizeof *old)) != NULL) {
            memcpy(old, entries, (size_t)n_entries * sizeof *old);
        } else if (n_entries > 0) {
            ret = VFS_E_NOMEM;
            snprintf(err, err_size, "Out of memory.");
            goto done;
        }
        forget_game(game);
        for (k = 0; k < n_made; k++) {
            add_entry(&made[k]);
        }
        qsort(entries, (size_t)n_entries, sizeof *entries, by_key);
        g_present[game] = 1;
        g_version[game] = game == VFS_CVS2 ? vfs_cvs2_table_version : 1;
        if (!write_manifest()) {
            forget_game(game);
            if (old != NULL) {
                memcpy(entries, old, (size_t)n_old * sizeof *old);
                n_entries = n_old;
            }
            g_present[game] = old_present;
            g_version[game] = old_version;
            snprintf(err, err_size, "The list of the files (%s/%s) could not be written. Is the disk full?", data_dir,
                     MANIFEST);
            ret = VFS_E_WRITE;
        }
        free(old);
    }
done:
    free(l.v);
    free(made);
    free(buf);
    return ret;
}
