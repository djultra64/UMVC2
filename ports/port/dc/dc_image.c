/*
 * dc_image.c  The disc's files, unpacked once from an image of the disc into the disc's folder: a CHD, a .gdi
 * with its tracks, a .cue with its .bins (Redump's), or an .iso of track 3
 *
 * The files are those of track 3, the GD-ROM's high-density area, which starts at sector 45000 and holds an
 * ISO 9660 file system whose sectors count from the disc's start.
 */

#include "dc_len.h"
#include <ctype.h>
#include <dirent.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifndef _WIN32
#include <strings.h>
#endif
#ifdef _WIN32
#include <direct.h>
#define make_dir(p) _mkdir(p)
#else
#define make_dir(p) mkdir((p), 0777)
#endif

#include "../ext/libchdr/include/libchdr/chd.h"
#include "../ext/libchdr/include/libchdr/cdrom.h"

#include "naomi_host.h"

#define HD_FIRST 45000          /* track 3's first sector */
#define SECTOR 2048
#define CHUNK 128               /* sectors a read */
#define KEPT 8                  /* a CHD's hunks kept */
#define CHD_BUF (32 << 10)      /* the CHD file's buffer: its hunks are read a few KB at a time */

typedef struct {
    FILE* f;
    long long at;               /* the file offset of the track's first sector */
    chd_file* chd;
    FILE* chd_f;
    uint32_t frame0;            /* the CHD frame of the track's first sector */
    uint32_t per_hunk;          /* frames a hunk */
    uint32_t hunk_bytes;
    uint8_t* hunks;             /* KEPT hunks, the least recently used read over */
    uint32_t hunk_no[KEPT];     /* each one's number, or ~0 */
    uint32_t hunk_used[KEPT], uses;
    int size;                   /* bytes a sector in the image */
    int data;                   /* where in a sector its 2048 bytes start */
    uint8_t* raw;               /* CHUNK sectors of the image */
} TRACK;

static char why[300];

static const char* fail(const char* fmt, const char* what) {
    snprintf(why, sizeof why, fmt, what);
    host_log("disc image: %s", why);
    return why;
}

static int ends_with(const char* name, const char* end) {
    size_t n = strlen(name), e = strlen(end);
    size_t i;
    if (n < e) {
        return 0;
    }
    for (i = 0; i < e; i++) {
        if (tolower((unsigned char)name[n - e + i]) != end[i]) {
            return 0;
        }
    }
    return 1;
}

static int seek(FILE* f, long long at) {
#ifdef _WIN32
    return _fseeki64(f, at, SEEK_SET);
#else
    return fseeko(f, (off_t)at, SEEK_SET);
#endif
}

/* hunk h of the CHD, kept or read; NULL when it can't be */
static const uint8_t* chd_hunk(TRACK* t, uint32_t h) {
    int i, at = 0;
    for (i = 0; i < KEPT; i++) {
        if (t->hunk_no[i] == h) {
            t->hunk_used[i] = ++t->uses;
            return t->hunks + (size_t)i * t->hunk_bytes;
        }
        if (t->hunk_used[i] < t->hunk_used[at]) {
            at = i;
        }
    }
    t->hunk_no[at] = ~0u;
    if (chd_read(t->chd, h, t->hunks + (size_t)at * t->hunk_bytes) != CHDERR_NONE) {
        return NULL;
    }
    t->hunk_no[at] = h;
    t->hunk_used[at] = ++t->uses;
    return t->hunks + (size_t)at * t->hunk_bytes;
}

/* n sectors of track 3 from sector lba on, their 2048 bytes each */
static int read_sectors(TRACK* t, uint32_t lba, uint32_t n, uint8_t* out) {
    uint32_t i;
    if (lba < HD_FIRST) {
        return 0;
    }
    if (t->chd != NULL) {
        for (i = 0; i < n; i++) {
            uint32_t frame = t->frame0 + lba - HD_FIRST + i;
            const uint8_t* hunk = chd_hunk(t, frame / t->per_hunk);
            if (hunk == NULL) {
                return 0;
            }
            memcpy(out + i * SECTOR, hunk + (frame % t->per_hunk) * CD_FRAME_SIZE + t->data, SECTOR);
        }
        return 1;
    }
    if (t->size == SECTOR) {
        return seek(t->f, t->at + (long long)(lba - HD_FIRST) * SECTOR) == 0 && fread(out, SECTOR, n, t->f) == n;
    }
    while (n > 0) {
        uint32_t k = n < CHUNK ? n : CHUNK;
        if (seek(t->f, t->at + (long long)(lba - HD_FIRST) * t->size) != 0 || fread(t->raw, t->size, k, t->f) != k) {
            return 0;
        }
        for (i = 0; i < k; i++) {
            memcpy(out + i * SECTOR, t->raw + i * t->size + t->data, SECTOR);
        }
        out += k * SECTOR;
        lba += k;
        n -= k;
    }
    return 1;
}

static int has_volume(TRACK* t) {
    uint8_t s[SECTOR];
    return read_sectors(t, HD_FIRST + 16, 1, s) && s[0] == 1 && memcmp(s + 1, "CD001", 5) == 0;
}

/* the track's start in the file at, or 150 sectors (a pregap) on */
static int file_track(TRACK* t, const char* path, long long at, int size) {
    static const int gaps[] = { 0, 150, -150 };
    size_t i;
    t->f = fopen(path, "rb");
    t->size = size;
    t->data = size == 2352 ? 16 : 0;
    if (t->f == NULL || (size != SECTOR && size != 2352)) {
        return 0;
    }
    for (i = 0; i < sizeof gaps / sizeof gaps[0]; i++) {
        t->at = at + (long long)gaps[i] * size;
        if (t->at >= 0 && has_volume(t)) {
            return 1;
        }
    }
    return 0;
}

/* the next field of a line of a .gdi or .cue: a word, or a quoted name */
static const char* field(const char** p, char* out, size_t size) {
    const char* s = *p;
    size_t n = 0;
    while (*s == ' ' || *s == '\t') {
        s++;
    }
    if (*s == 0 || *s == '\r' || *s == '\n') {
        return NULL;
    }
    if (*s == '"') {
        for (s++; *s != 0 && *s != '"'; s++) {
            if (n + 1 < size) {
                out[n++] = *s;
            }
        }
        if (*s == '"') {
            s++;
        }
    } else {
        for (; *s != 0 && *s != ' ' && *s != '\t' && *s != '\r' && *s != '\n'; s++) {
            if (n + 1 < size) {
                out[n++] = *s;
            }
        }
    }
    out[n] = 0;
    *p = s;
    return out;
}

/* track 3 as a .gdi names it: "3 45000 4 2352 track03.bin 0" */
static int gdi_track(TRACK* t, const char* dir, const char* sheet) {
    char line[1200], f[5][1100], path[2400];
    FILE* s;
    int ok = 0;
    snprintf(path, sizeof path, "%s/%s", dir, sheet);
    if ((s = fopen(path, "r")) == NULL) {
        return 0;
    }
    while (!ok && fgets(line, sizeof line, s) != NULL) {
        const char* p = line;
        int i;
        for (i = 0; i < 5 && field(&p, f[i], sizeof f[i]) != NULL; i++) {
        }
        if (i == 5 && atol(f[1]) == HD_FIRST) {
            snprintf(path, sizeof path, "%s/%s", dir, f[4]);
            ok = file_track(t, path, 0, atoi(f[3]));
        }
    }
    fclose(s);
    return ok;
}

/* track 3 as a .cue names it: its FILE, and INDEX 01's place in it */
static int cue_track(TRACK* t, const char* dir, const char* sheet) {
    char line[1200], word[1100], file[1100] = "", path[2400];
    FILE* s;
    int track = 0, size = 2352, ok = 0;
    snprintf(path, sizeof path, "%s/%s", dir, sheet);
    if ((s = fopen(path, "r")) == NULL) {
        return 0;
    }
    while (!ok && fgets(line, sizeof line, s) != NULL) {
        const char* p = line;
        if (field(&p, word, sizeof word) == NULL) {
            continue;
        }
        if (strcmp(word, "FILE") == 0 && field(&p, word, sizeof word) != NULL) {
            snprintf(file, sizeof file, "%s", word);
        } else if (strcmp(word, "TRACK") == 0 && field(&p, word, sizeof word) != NULL) {
            track = atoi(word);
            if (field(&p, word, sizeof word) != NULL) {
                size = strstr(word, "2048") != NULL ? SECTOR : 2352;
            }
        } else if (strcmp(word, "INDEX") == 0 && track == 3 && field(&p, word, sizeof word) != NULL &&
                   atoi(word) == 1 && field(&p, word, sizeof word) != NULL) {
            int m = 0, sec = 0, fr = 0;
            sscanf(word, "%d:%d:%d", &m, &sec, &fr);
            snprintf(path, sizeof path, "%s/%s", dir, file);
            ok = file_track(t, path, (long long)((m * 60 + sec) * 75 + fr) * size, size);
        }
    }
    fclose(s);
    return ok;
}

/* track 3 of a CHD: its frames follow the earlier tracks' */
static int chd_track(TRACK* t, const char* path, const char** err) {
    char meta[512], type[64], sub[64], pgtype[64], pgsub[64];
    const chd_header* h;
    uint32_t phys = 0, i;
    if ((t->chd_f = fopen(path, "rb")) != NULL) {
        setvbuf(t->chd_f, NULL, _IOFBF, CHD_BUF);
    }
    if (t->chd_f == NULL || chd_open_file(t->chd_f, CHD_OPEN_READ, NULL, &t->chd) != CHDERR_NONE) {
        *err = "the CHD could not be opened";
        return 0;
    }
    h = chd_get_header(t->chd);
    t->per_hunk = h->hunkbytes / CD_FRAME_SIZE;
    t->hunk_bytes = h->hunkbytes;
    memset(t->hunk_no, 0xFF, sizeof t->hunk_no);
    if (h->unitbytes != CD_FRAME_SIZE || t->per_hunk == 0 || (t->hunks = malloc((size_t)KEPT * h->hunkbytes)) == NULL) {
        *err = "the CHD is not of a CD or GD-ROM";
        return 0;
    }
    for (i = 0; i < 99; i++) {
        int track = 0, frames = 0, pad = 0, pregap = 0, postgap = 0, n = 0;
        uint32_t len = 0;
        if (chd_get_metadata(t->chd, GDROM_TRACK_METADATA_TAG, i, meta, sizeof meta - 1, &len, NULL, NULL) ==
            CHDERR_NONE) {
            meta[len] = 0;
            n = sscanf(meta, GDROM_TRACK_METADATA_FORMAT, &track, type, sub, &frames, &pad, &pregap, pgtype, pgsub,
                       &postgap);
        } else if (chd_get_metadata(t->chd, CDROM_TRACK_METADATA2_TAG, i, meta, sizeof meta - 1, &len, NULL, NULL) ==
                   CHDERR_NONE) {
            meta[len] = 0;
            n = sscanf(meta, CDROM_TRACK_METADATA2_FORMAT, &track, type, sub, &frames, &pregap, pgtype, pgsub, &postgap);
        } else {
            break;
        }
        if (n < 4) {
            break;
        }
        if (track == 3) {
            static const int gaps[] = { 0, 150 };
            size_t g;
            t->data = strstr(type, "RAW") != NULL ? 16 : 0;
            if (strncmp(type, "MODE1", 5) != 0) {
                *err = "track 3 of the CHD is not a data track";
                return 0;
            }
            for (g = 0; g < sizeof gaps / sizeof gaps[0] + 1; g++) {
                t->frame0 = phys + (g < sizeof gaps / sizeof gaps[0] ? (uint32_t)gaps[g] : (uint32_t)pregap);
                if (has_volume(t)) {
                    return 1;
                }
            }
            break;
        }
        /* a GD-ROM's FRAMES take in PAD, the gap to the next track; every track is stored padded to 4 frames */
        phys += ((frames + CD_TRACK_PADDING - 1) / CD_TRACK_PADDING) * CD_TRACK_PADDING;
    }
    *err = "no ISO 9660 track 3 in the CHD (is it the Dreamcast disc?)";
    return 0;
}

static void track_close(TRACK* t) {
    if (t->f != NULL) {
        fclose(t->f);
    }
    if (t->chd != NULL) {
        chd_close(t->chd);
    }
    if (t->chd_f != NULL) {
        fclose(t->chd_f);
    }
    free(t->hunks);
    free(t->raw);
    memset(t, 0, sizeof *t);
}

/* a file in dir whose name ends so */
static int find_kind(const char* dir, const char* end, char* name, size_t size) {
    DIR* d = opendir(dir);
    struct dirent* e;
    int found = 0;
    while (d != NULL && !found && (e = readdir(d)) != NULL) {
        if (ends_with(e->d_name, end)) {
            snprintf(name, size, "%s", e->d_name);
            found = 1;
        }
    }
    if (d != NULL) {
        closedir(d);
    }
    return found;
}

/* the image in dir, the first of these kinds there */
const char* dc_image_find(const char* dir) {
    static const char* const kinds[] = { ".chd", ".gdi", ".cue", ".iso", "(track 3).bin", "track03.bin" };
    static char name[1100];
    size_t k;
    for (k = 0; k < sizeof kinds / sizeof kinds[0]; k++) {
        if (find_kind(dir, kinds[k], name, sizeof name)) {
            return name;
        }
    }
    return NULL;
}

typedef struct {
    char name[256];             /* its path in the disc, as A/B */
    uint32_t lba, bytes;
} ENTRY;

typedef struct {
    ENTRY* e;
    int n, max;
} ENTRY_LIST;

static ENTRY_LIST listed;     /* the unpack's and the mounted image's directory */

static int add_entry(ENTRY_LIST* into, const char* name, uint32_t lba, uint32_t bytes) {
    if (into->n == into->max) {
        int more = into->max ? into->max * 2 : 1024;
        ENTRY* e = realloc(into->e, (size_t)more * sizeof *e);
        if (e == NULL) {
            return 0;
        }
        into->e = e;
        into->max = more;
    }
    snprintf(into->e[into->n].name, sizeof into->e[into->n].name, "%s", name);
    into->e[into->n].lba = lba;
    into->e[into->n].bytes = bytes;
    into->n++;
    return 1;
}

/* a folder's files and those below it, as entries */
static int walk(TRACK* t, uint32_t lba, uint32_t bytes, const char* path, int depth, ENTRY_LIST* into) {
    uint32_t n = (bytes + SECTOR - 1) / SECTOR, i = 0;
    uint8_t* d;
    int ok = 1;
    if (depth > 8 || n == 0 || n > 4096 || (d = malloc((size_t)n * SECTOR)) == NULL) {
        return 0;
    }
    if (!read_sectors(t, lba, n, d)) {
        free(d);
        return 0;
    }
    while (ok && i + 33 < n * SECTOR) {
        uint8_t len = d[i], name_len = d[i + 32];
        char name[256], full[256];
        uint32_t at = d[i + 2] | d[i + 3] << 8 | d[i + 4] << 16 | (uint32_t)d[i + 5] << 24;
        uint32_t size = d[i + 10] | d[i + 11] << 8 | d[i + 12] << 16 | (uint32_t)d[i + 13] << 24;
        int k;
        if (len == 0) {
            i = (i / SECTOR + 1) * SECTOR;     /* records do not cross sectors */
            continue;
        }
        if (len < 34 || i + len > n * SECTOR || name_len == 0 || 33u + name_len > len) {
            break;
        }
        for (k = 0; k < name_len && d[i + 33 + k] != ';'; k++) {
            name[k] = (char)d[i + 33 + k];
        }
        name[k] = 0;
        if (name_len == 1 && (d[i + 33] == 0 || d[i + 33] == 1)) {
            /* the folder itself, and its parent */
        } else if (strchr(name, '/') != NULL || strchr(name, '\\') != NULL || strcmp(name, "..") == 0 ||
                   strlen(path) + strlen(name) + 2 > sizeof full) {
            ok = 0;
        } else {
            size_t p = strlen(path);
            memcpy(full, path, p);
            if (p > 0) {
                full[p++] = '/';
            }
            memcpy(full + p, name, strlen(name) + 1);
            ok = (d[i + 25] & 2) ? walk(t, at, size, full, depth + 1, into) : add_entry(into, full, at, size);
        }
        i += len;
    }
    free(d);
    return ok;
}

static int by_lba(const void* a, const void* b) {
    const ENTRY* x = a;
    const ENTRY* y = b;
    /* 1ST_READ.BIN last: until it is there, the folder is not taken for a whole disc */
    int fx = strcmp(x->name, "1ST_READ.BIN") == 0, fy = strcmp(y->name, "1ST_READ.BIN") == 0;
    if (fx != fy) {
        return fx - fy;
    }
    return x->lba < y->lba ? -1 : x->lba > y->lba;
}

/* the folders a file's path needs, under dir */
static void make_dirs(const char* dir, const char* name) {
    char path[1400];
    const char* s;
    for (s = strchr(name, '/'); s != NULL; s = strchr(s + 1, '/')) {
        snprintf(path, sizeof path, "%s/%.*s", dir, (int)(s - name), name);
        make_dir(path);
    }
}

#include <time.h>
#define unpack_us() ((uint64_t)clock() * 1000000u / CLOCKS_PER_SEC)

/* the unpacked files made and written: on the PSP by a thread of their own while the next chunks are unpacked */
static uint64_t us_write, us_files;
static int w_failed;
static const char* w_dir;

static FILE* w_out;
static uint8_t* w_buf;

static int w_start(const char* dir) {
    w_dir = dir;
    w_failed = 0;
    us_write = us_files = 0;
    return (w_buf = malloc((size_t)CHUNK * SECTOR)) != NULL;
}

static uint8_t* w_buffer(void) {
    return w_buf;
}

static void w_open(const char* name) {
    char path[1400];
    uint64_t t0 = unpack_us();
    make_dirs(w_dir, name);
    snprintf(path, sizeof path, "%s/%s", w_dir, name);
    w_out = w_failed ? NULL : fopen(path, "wb");
    w_failed |= w_out == NULL;
    us_files += unpack_us() - t0;
}

static void w_write(uint8_t* buf, uint32_t bytes) {
    uint64_t t0 = unpack_us();
    w_failed |= w_out == NULL || fwrite(buf, 1, bytes, w_out) != bytes;
    us_write += unpack_us() - t0;
}

static void w_unused(uint8_t* buf) {
    (void)buf;
}

static void w_close(void) {
    uint64_t t0 = unpack_us();
    w_failed |= w_out != NULL && fclose(w_out) != 0;
    w_out = NULL;
    us_files += unpack_us() - t0;
}

static int w_end(void) {
    free(w_buf);
    w_buf = NULL;
    return !w_failed;
}

/* each file written under its own name, a mark beside them until the last is done (no name made and changed for
   each one: a FAT folder of 700 files is searched through at every create, remove and rename) */
const char* const dc_unpack_mark = "UNPACK.TMP";

const char* dc_image_unpack(const char* dir, void (*progress)(uint32_t done, uint32_t total)) {
    const char* image = dc_image_find(dir);
    const char* err = NULL;
    char path[1400], mark[1400];
    uint8_t vol[SECTOR];
    uint64_t total = 0, done = 0, us_read = 0, wall, t0;
    TRACK t;
    int ok = 0, i;
    memset(&t, 0, sizeof t);
    if (image == NULL) {
        return fail("no disc image in %s", dir);
    }
    host_log("disc image: unpacking %s/%s", dir, image);
    snprintf(path, sizeof path, "%s/%s", dir, image);
    t.raw = malloc((size_t)CHUNK * 2352);
    if (t.raw == NULL) {
        return fail("%s", "out of memory");
    }
    if (ends_with(image, ".chd")) {
        ok = chd_track(&t, path, &err);
    } else if (ends_with(image, ".gdi")) {
        ok = gdi_track(&t, dir, image);
    } else if (ends_with(image, ".cue")) {
        ok = cue_track(&t, dir, image);
    } else {
        ok = file_track(&t, path, 0, ends_with(image, ".iso") ? SECTOR : 2352);
    }
    if (!ok) {
        track_close(&t);
        return fail("%s", err != NULL ? err : "no ISO 9660 track 3 found in the image (is it the Dreamcast disc?)");
    }
    listed.n = 0;
    if (!read_sectors(&t, HD_FIRST + 16, 1, vol) ||
        !walk(&t, vol[158] | vol[159] << 8 | vol[160] << 16 | (uint32_t)vol[161] << 24,
              vol[166] | vol[167] << 8 | vol[168] << 16 | (uint32_t)vol[169] << 24, "", 0, &listed) ||
        listed.n == 0) {
        track_close(&t);
        return fail("%s", "the image's file system could not be read");
    }
    qsort(listed.e, listed.n, sizeof *listed.e, by_lba);
    for (i = 0; i < listed.n; i++) {
        total += listed.e[i].bytes;
    }
    snprintf(mark, sizeof mark, "%s/%s", dir, dc_unpack_mark);
    {
        FILE* m = fopen(mark, "wb");
        ok = m != NULL;
        if (m != NULL) {
            fclose(m);
        }
    }
    ok = w_start(dir) && ok;
    wall = unpack_us();
    for (i = 0; ok && i < listed.n; i++) {
        const ENTRY* e = &listed.e[i];
        uint32_t left = e->bytes, lba = e->lba;
        w_open(e->name);
        while (ok && left > 0 && !w_failed) {
            uint32_t k = (left + SECTOR - 1) / SECTOR, bytes;
            uint8_t* buf = w_buffer();
            k = k < CHUNK ? k : CHUNK;
            bytes = k * SECTOR < left ? k * SECTOR : left;
            t0 = unpack_us();
            if (!read_sectors(&t, lba, k, buf)) {
                err = "the image could not be read";
                ok = 0;
                w_unused(buf);
            } else {
                w_write(buf, bytes);
            }
            us_read += unpack_us() - t0;
            lba += k;
            left -= bytes;
            done += bytes;
            if (progress != NULL) {
                progress((uint32_t)(done >> 10), (uint32_t)(total >> 10));
            }
        }
        w_close();
    }
    if (!w_end() && ok) {
        err = "a file could not be written (is the card full?)";
        ok = 0;
    }
    track_close(&t);
    if (!ok) {
        return fail("%s", err != NULL ? err : "the disc's files could not be written");
    }
    remove(mark);
    host_log("disc image: %d files, %lu KB in %.1f s; reading and unpacking %.1f s, writing %.1f s, making and closing "
             "the files %.1f s", listed.n, (unsigned long)(total >> 10), (unpack_us() - wall) / 1e6, us_read / 1e6,
             us_write / 1e6, us_files / 1e6);
    return NULL;
}

/* ---- the disc read in place from its image: its files found in a directory kept in memory, read under a lock
   (the game's thread and the readers' share the image's one handle) ---- */

static void disc_lock_init(void) {
}
#define DISC_LOCK()
#define DISC_UNLOCK()

#define MOUNT_STEP 32           /* sectors read under the lock at a time */

static TRACK mounted;
static ENTRY* names;            /* by name */
static int n_names;
static uint8_t* bounce;         /* MOUNT_STEP sectors */

static int by_name(const void* a, const void* b) {
    const ENTRY* x = a;
    const ENTRY* y = b;
#ifdef _WIN32
    return _stricmp(x->name, y->name);
#else
    return strcasecmp(x->name, y->name);
#endif
}

/* a track 3 found in the image named image in dir */
static int open_track(TRACK* t, const char* dir, const char* image, const char** err) {
    char path[1400];
    memset(t, 0, sizeof *t);
    snprintf(path, sizeof path, "%s/%s", dir, image);
    if ((t->raw = malloc((size_t)CHUNK * 2352)) == NULL) {
        *err = "out of memory";
        return 0;
    }
    if (ends_with(image, ".chd")) {
        return chd_track(t, path, err);
    }
    if (ends_with(image, ".gdi")) {
        return gdi_track(t, dir, image);
    }
    if (ends_with(image, ".cue")) {
        return cue_track(t, dir, image);
    }
    return file_track(t, path, 0, ends_with(image, ".iso") ? SECTOR : 2352);
}

/* the files of track 3, in into */
static int read_directory(TRACK* t, ENTRY_LIST* into) {
    uint8_t vol[SECTOR];
    into->n = 0;
    return read_sectors(t, HD_FIRST + 16, 1, vol) &&
           walk(t, vol[158] | vol[159] << 8 | vol[160] << 16 | (uint32_t)vol[161] << 24,
                vol[166] | vol[167] << 8 | vol[168] << 16 | (uint32_t)vol[169] << 24, "", 0, into) &&
           into->n > 0;
}

int dc_image_mount(const char* dir, int chd_ok) {
    const char* image = dc_image_find(dir);
    const char* err = NULL;
    TRACK t;
    dc_image_unmount();
    if (image == NULL || (!chd_ok && ends_with(image, ".chd"))) {
        return 0;
    }
    if (!open_track(&t, dir, image, &err) || !read_directory(&t, &listed) || (bounce = malloc(MOUNT_STEP * SECTOR)) == NULL ||
        (names = malloc((size_t)listed.n * sizeof *names)) == NULL) {
        host_log("disc image: %s/%s not read in place: %s", dir, image,
                 err != NULL ? err : "no ISO 9660 track 3 in it, or no memory");
        track_close(&t);
        free(bounce);
        bounce = NULL;
        return 0;
    }
    memcpy(names, listed.e, (size_t)listed.n * sizeof *names);
    n_names = listed.n;
    qsort(names, n_names, sizeof *names, by_name);
    free(listed.e);
    memset(&listed, 0, sizeof listed);
    mounted = t;
    disc_lock_init();
    host_log("disc image: %s/%s read in place, %d files", dir, image, n_names);
    return 1;
}

void dc_image_unmount(void) {
    track_close(&mounted);
    free(names);
    free(bounce);
    names = NULL;
    bounce = NULL;
    n_names = 0;
}

int dc_image_mounted(void) {
    return names != NULL;
}

int dc_image_chd(void) {
    return names != NULL && mounted.chd != NULL;
}

int dc_image_file(const char* name, uint32_t* lba, uint32_t* bytes) {
    ENTRY key;
    const ENTRY* e;
    if (names == NULL || strlen(name) >= sizeof key.name) {
        return 0;
    }
    strcpy(key.name, name);
    if ((e = bsearch(&key, names, n_names, sizeof *names, by_name)) == NULL) {
        return 0;
    }
    *lba = e->lba;
    *bytes = e->bytes;
    return 1;
}

size_t dc_image_read(uint32_t lba, uint32_t bytes, uint32_t off, void* to, size_t want) {
    uint8_t* out = to;
    size_t got = 0;
    if (off >= bytes) {
        return 0;
    }
    want = want < bytes - off ? want : bytes - off;
    while (got < want) {
        uint32_t at = off + (uint32_t)got, skip = at % SECTOR, k;
        size_t n;
        int ok;
        DISC_LOCK();
        if (mounted.chd == NULL && mounted.size == SECTOR) {
            /* whole runs of a 2048-byte image read straight in */
            n = want - got < (size_t)MOUNT_STEP * SECTOR ? want - got : (size_t)MOUNT_STEP * SECTOR;
            ok = seek(mounted.f, mounted.at + (long long)(lba - HD_FIRST) * SECTOR + at) == 0 &&
                 fread(out + got, 1, n, mounted.f) == n;
        } else {
            k = (uint32_t)((skip + (want - got) + SECTOR - 1) / SECTOR);
            k = k < MOUNT_STEP ? k : MOUNT_STEP;
            n = (size_t)k * SECTOR - skip;
            n = n < want - got ? n : want - got;
            ok = read_sectors(&mounted, lba + at / SECTOR, k, bounce);
            if (ok) {
                memcpy(out + got, bounce + skip, n);
            }
        }
        DISC_UNLOCK();
        if (!ok) {
            break;
        }
        got += n;
    }
    return got;
}

/* ---- another disc image than the mounted one, for the root files a mod reads: it has a TRACK and a copy of the root
   directory of its own and shares no state with the mounted image, the directory list or the unpack, so it is safe
   beside them on any thread (one handle on one thread at a time) ---- */

struct DC_OTHER {
    TRACK t;
    uint8_t* root;              /* the root directory's sectors */
    uint32_t root_bytes;
    ENTRY_LIST all;             /* every file, by name: read at the first dc_other_list or dc_other_read_at */
};

/* a root file's place, names compared as the disc's (case apart, without ;1) */
static int other_find(DC_OTHER* o, const char* name, uint32_t* lba, uint32_t* bytes) {
    uint32_t i = 0;
    size_t want = strlen(name);
    while (i + 33 < o->root_bytes) {
        uint8_t len = o->root[i], nl = o->root[i + 32];
        if (len == 0) {
            i = (i / SECTOR + 1) * SECTOR;
            continue;
        }
        if (len < 34 || i + len > o->root_bytes || nl == 0 || 33u + nl > len) {
            return 0;
        }
        if (!(o->root[i + 25] & 2)) {
            size_t k = 0;
            while (k < nl && o->root[i + 33 + k] != ';') {
                k++;
            }
            if (k == want) {
                size_t j;
                for (j = 0; j < k && tolower(o->root[i + 33 + j]) == tolower((unsigned char)name[j]); j++) {
                }
                if (j == k) {
                    *lba = o->root[i + 2] | o->root[i + 3] << 8 | o->root[i + 4] << 16 | (uint32_t)o->root[i + 5] << 24;
                    *bytes = o->root[i + 10] | o->root[i + 11] << 8 | o->root[i + 12] << 16 | (uint32_t)o->root[i + 13] << 24;
                    return 1;
                }
            }
        }
        i += len;
    }
    return 0;
}

void dc_other_close(DC_OTHER* o) {
    if (o != NULL) {
        track_close(&o->t);
        free(o->root);
        free(o->all.e);
        free(o);
    }
}

DC_OTHER* dc_other_open(const char* path) {
    char dir[1400];
    const char* err = NULL;
    const char* slash = strrchr(path, '/');
    uint8_t vol[SECTOR];
    uint32_t lba, bytes, n;
    DC_OTHER* o;
#ifdef _WIN32
    const char* back = strrchr(path, '\\');
    if (back != NULL && (slash == NULL || back > slash)) {
        slash = back;
    }
#endif
    if (slash == NULL) {
        snprintf(dir, sizeof dir, ".");
        slash = path - 1;
    } else if ((size_t)(slash - path) >= sizeof dir) {
        return NULL;
    } else {
        snprintf(dir, sizeof dir, "%.*s", (int)(slash - path), path);
    }
    if ((o = calloc(1, sizeof *o)) == NULL) {
        return NULL;
    }
    if (!open_track(&o->t, dir, slash + 1, &err) || !read_sectors(&o->t, HD_FIRST + 16, 1, vol)) {
        dc_other_close(o);
        return NULL;
    }
    lba = vol[158] | vol[159] << 8 | vol[160] << 16 | (uint32_t)vol[161] << 24;
    bytes = vol[166] | vol[167] << 8 | vol[168] << 16 | (uint32_t)vol[169] << 24;
    n = (bytes + SECTOR - 1) / SECTOR;
    if (n == 0 || n > 256 || (o->root = malloc((size_t)n * SECTOR)) == NULL || !read_sectors(&o->t, lba, n, o->root)) {
        dc_other_close(o);
        return NULL;
    }
    o->root_bytes = n * SECTOR;
    return o;
}

long dc_other_size(DC_OTHER* o, const char* name) {
    uint32_t lba, bytes;
    return other_find(o, name, &lba, &bytes) && dc_len_fits(bytes, LONG_MAX) ? (long)bytes : -1;
}

long dc_other_read(DC_OTHER* o, const char* name, void* buf, long max) {
    uint32_t lba, bytes, done = 0;
    uint8_t* out = buf;
    uint8_t sector[SECTOR];
    if (!other_find(o, name, &lba, &bytes) || !dc_len_fits(bytes, max)) {
        return -1;
    }
    while (done < bytes) {
        uint32_t k = (bytes - done) / SECTOR;
        if (k > 0) {
            k = k < CHUNK ? k : CHUNK;
            if (!read_sectors(&o->t, lba + done / SECTOR, k, out + done)) {
                return -1;
            }
            done += k * SECTOR;
        } else {
            if (!read_sectors(&o->t, lba + done / SECTOR, 1, sector)) {
                return -1;
            }
            memcpy(out + done, sector, bytes - done);
            done = bytes;
        }
    }
    return (long)bytes;
}

/* every file of the other image, by name (case apart), read once */
static int other_all(DC_OTHER* o) {
    if (o->all.n == 0) {
        if (!read_directory(&o->t, &o->all)) {
            o->all.n = 0;
            return 0;
        }
        qsort(o->all.e, (size_t)o->all.n, sizeof *o->all.e, by_name);
    }
    return 1;
}

int dc_other_list(DC_OTHER* o, void (*add)(void* user, const char* name, uint64_t bytes), void* user) {
    ENTRY* e;
    int i, n;
    if (!other_all(o) || (e = malloc((size_t)o->all.n * sizeof *e)) == NULL) {
        return 0;
    }
    n = o->all.n;
    memcpy(e, o->all.e, (size_t)n * sizeof *e);
    qsort(e, (size_t)n, sizeof *e, by_lba);       /* in the disc's order, so that the image is read forward */
    for (i = 0; i < n; i++) {
        add(user, e[i].name, e[i].bytes);
    }
    free(e);
    return 1;
}

int dc_other_read_at(DC_OTHER* o, const char* path, uint64_t off, void* buf, uint32_t len) {
    ENTRY key;
    const ENTRY* e;
    uint32_t whole, lba;
    uint8_t* out = buf;
    uint8_t sector[SECTOR];
    if (strlen(path) >= sizeof key.name || off % SECTOR != 0 || len > (1u << 20) || !other_all(o)) {
        return 0;
    }
    strcpy(key.name, path);
    e = bsearch(&key, o->all.e, (size_t)o->all.n, sizeof *o->all.e, by_name);
    if (e == NULL || off > e->bytes || len > e->bytes - off) {
        return 0;
    }
    lba = e->lba + (uint32_t)(off / SECTOR);
    whole = len / SECTOR;
    if (whole > 0 && !read_sectors(&o->t, lba, whole, out)) {
        return 0;
    }
    if (len % SECTOR != 0) {
        if (!read_sectors(&o->t, lba + whole, 1, sector)) {
            return 0;
        }
        memcpy(out + (size_t)whole * SECTOR, sector, len % SECTOR);
    }
    return 1;
}
