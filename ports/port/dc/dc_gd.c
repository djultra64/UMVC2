/*
 * dc_gd.c  The Dreamcast's disc (Shinobi's gdFs) over a folder of its files, read in whole 2048-byte sectors; the
 * drive's door never opens. gdFsRead's bytes are read at once. A request's (gdFsReqRd32) are in the game's memory
 * after as many frames as a drive would take (GD_SEEK, GD_RATE) and no sooner: the same frames on every machine and
 * every run, whatever the card does.
 */

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "naomi_host.h"
#include "dc_vfs.h"
#include "naomi_state.h"
#include "prof.h"
#include "shinobi.h"
#include "frame_log.h"
FRAME_LOG fl;


#define GD_BARRIER STATE_READ
#define GD_MAX_OPEN 16
#define GD_HOST_OPEN 2          /* the music player's, after the game's */
#define GDD_DRVSTAT_PAUSE 1

struct GDS_FS_HANDLE {
    DC_FILE* f;
    Sint32 size;
    long pos;           /* where the next sector is read from */
    Sint32 stat;
};

static char root[1024];
static int vfs_mode;            /* the files are the data folder's (dc_vfs.h): root is that folder */
static int trace;
static struct GDS_FS_HANDLE files[GD_MAX_OPEN + GD_HOST_OPEN];
static int host_open;
static struct GDS_FS_HANDLE sys_handle = { NULL, 0, 0, GDD_STAT_COMPLETE };
/* each game handle's file, as the game's state has it and as the host has it open (they differ after a load) */
static char state_name[GD_MAX_OPEN][32], host_name[GD_MAX_OPEN][32];

/* A read the game asks for (gdFsReqRd32) is in its memory when a drive would have it there, and no sooner: GD_SEEK
   frames after the request, then GD_RATE bytes a second, counted in the game's frames, so the same on every machine,
   in every run and on both sides of a netplay game. The handle is READ till then and the drive busy for another
   request; the game's loader (am_load.c) waits for both. The game counts on a drive's time: between arcade fights a
   button that skips the computer's team coming in asks for EFKYTEX.BIN while the select scene still copies faces and
   names into the memory it is read to, and bytes there at once were written over (issue 46: the fight's effects
   drawn from a mix of the two). Part of the game's state. */
#define GD_SEEK 5
#define GD_RATE (4u << 20)
static struct {
    int32_t handle;     /* which of files, or -1: no read on its way */
    int32_t nsct;
    uint32_t due;       /* the game's frame its bytes are in memory in */
    void* buf;
} req = { -1, 0, 0, NULL };

/* frames before a request's first byte: MVC2_GD_SEEK in place of GD_SEEK, but not in netplay (both sides' the same) */
static unsigned req_seek(void) {
    static int seek = -1;
    if (seek < 0) {
        const char* e = getenv("MVC2_GD_SEEK");
        seek = e != NULL && atoi(e) >= 0 ? atoi(e) : GD_SEEK;
        if (seek != GD_SEEK) {
            host_log("gd: a requested read's first byte %d frames after it is asked for (MVC2_GD_SEEK)", seek);
        }
    }
    return host_frame_us != 0 ? GD_SEEK : (unsigned)seek;
}

/* A texture file a request read is summed as its bytes land, and again when the first texture is loaded from that
   memory (nl_tex.c tells sum_check each source): a line in the log if the sums differ, as when a scene wrote there
   in between. Part of the game's state. */
#define SUMS 4
static struct {
    char name[16];
    const uint8_t* p;   /* NULL once checked or read over */
    uint32_t bytes, sum, frame;
} sums[SUMS];
static uint32_t sums_next;

static uint32_t sum_of(const uint8_t* p, size_t n) {
    uint32_t a = 0x811C9DC5u, b = 0x9E3779B1u, w[2];
    size_t i;
    for (i = 0; i + 8 <= n; i += 8) {
        memcpy(w, p + i, 8);
        a = (a ^ w[0]) * 0x01000193u;
        b = (b + w[1]) * 0x85EBCA77u;
        b ^= b >> 15;
    }
    return a ^ (b << 16 | b >> 16);
}

/* n bytes read to p: the sums of what was there before are let go of, and name's kept if it is a texture file */
static void sum_keep(const char* name, const void* p, size_t n) {
    const uint8_t* b = p;
    size_t len = name != NULL ? strlen(name) : 0;
    int i;
    for (i = 0; i < SUMS; i++) {
        if (sums[i].p != NULL && sums[i].p < b + n && b < sums[i].p + sums[i].bytes) {
            sums[i].p = NULL;
        }
    }
    if (len >= 7 && len < sizeof sums[0].name && strcmp(name + len - 7, "TEX.BIN") == 0) {
        i = (int)(sums_next++ % SUMS);
        strcpy(sums[i].name, name);
        sums[i].p = b;
        sums[i].bytes = (uint32_t)n;
        sums[i].sum = sum_of(b, n);
        sums[i].frame = host_frame();
    }
}

static void sum_check(const void* src) {
    const uint8_t* b = src;
    int i;
    for (i = 0; i < SUMS; i++) {
        if (sums[i].p != NULL && b >= sums[i].p && b < sums[i].p + sums[i].bytes) {
            if (sum_of(sums[i].p, sums[i].bytes) != sums[i].sum) {
                host_log("gd %s: its bytes in memory were changed between its read (frame %u) and the first texture "
                         "loaded from them (frame %u)", sums[i].name, (unsigned)sums[i].frame, host_frame());
            }
            sums[i].p = NULL;
        }
    }
}

/* the USA disc is told by its program's size and a few of the files it reads first */
static const struct {
    const char* name;
    long size;
} disc_files[] = {
    { "1ST_READ.BIN", 1809817 }, { "AICADRV.BIN", 59264 },   { "FONT.BIN", 73792 },     { "SELTEX.BIN", 1591990 },
    { "PL00_DAT.BIN", 557408 },  { "PL3A_DAT.BIN", 464448 }, { "STG00POL.BIN", 173976 }, { "ADX_SELC.BIN", 417792 },
};

/* the first of those files that is missing from dir or the wrong size, or NULL when all are there, or when
   there is an image of the disc to unpack them from */
const char* dc_disc_check(const char* dir) {
    const char* missing = dc_disc_missing(dir);
    return missing != NULL && dc_image_find(dir) != NULL ? NULL : missing;
}

const char* dc_disc_missing(const char* dir) {
    char path[1200];
    struct stat st;
    size_t i;
    if (vfs_mode) {
        const char* bad = vfs_ready(VFS_MVC2, 0) ? NULL : vfs_first_bad(VFS_MVC2, 0);
        return bad != NULL || vfs_ready(VFS_MVC2, 0) ? bad : "1ST_READ.BIN";
    }
    if (dc_image_mounted()) {
        for (i = 0; i < sizeof disc_files / sizeof disc_files[0]; i++) {
            uint32_t lba, bytes;
            if (!dc_image_file(disc_files[i].name, &lba, &bytes) || (long)bytes != disc_files[i].size) {
                return disc_files[i].name;
            }
        }
        return NULL;
    }
    for (i = 0; i < sizeof disc_files / sizeof disc_files[0]; i++) {
        snprintf(path, sizeof path, "%s/%s", dir, disc_files[i].name);
        if (stat(path, &st) != 0 || st.st_size != disc_files[i].size) {
            return disc_files[i].name;
        }
    }
    /* an unpack that didn't end */
    snprintf(path, sizeof path, "%s/%s", dir, dc_unpack_mark);
    if (stat(path, &st) == 0) {
        return dc_unpack_mark;
    }
    return NULL;
}

int dc_gd_open(const char* disc_path) {
    snprintf(root, sizeof root, "%s", disc_path);
    host_tex_source = sum_check;
    return 1;
}

#define read_begin() 0
#define read_end(what, t0, bytes) ((void)(t0))

/* the PC's CHD read in place all the same (its files could not be unpacked) */
static int chd_in_place;

void dc_gd_chd_in_place(void) {
    chd_in_place = 1;
}

/* the disc read in place from its image, when there is one that can be. A CHD is unpacked into the folder's files at
   the first start, as hunks read in place cost a load's frame, unless MVC2_DISC_CHD=1 or its files could not be
   unpacked. MVC2_DISC_FILES=1 takes the folder's files */
int dc_gd_mount(const char* disc_path) {
    const char* files = getenv("MVC2_DISC_FILES");
    const char* chd = getenv("MVC2_DISC_CHD");
    int chd_ok = chd != NULL ? atoi(chd) != 0 : chd_in_place;
    if (vfs_mode) {
        return 0;
    }
    if (files != NULL && atoi(files) != 0) {
        dc_image_unmount();
        return 0;
    }
    snprintf(root, sizeof root, "%s", disc_path);
    if (!dc_image_mount(disc_path, chd_ok)) {
        return 0;
    }
    if (dc_disc_missing(disc_path) != NULL) {
        dc_image_unmount();
        return 0;
    }
    return 1;
}

struct DC_FILE {
    FILE* f;                    /* the folder's file, or NULL: the image's, or one not opened yet */
    uint32_t lba, size;
    char later[32];             /* a folder's file opened at its first read, on whichever thread reads it */
};


static int file_now(DC_FILE* d, const char* path);

/* the disc's files from the data folder's typed folders (dc_vfs.h). Called again for the same folder (a restart) it
   leaves the manifest in memory as it is: disc_hold.c's thread reads it */
void dc_gd_use_vfs(const char* data_dir) {
    dc_image_unmount();
    snprintf(root, sizeof root, "%s", data_dir);
    /* dc_vfs.c's list outlives a restart, this file's variables do not */
    if (strcmp(vfs_data_dir(), data_dir) != 0 || vfs_file_count(VFS_MVC2) == 0) {
        vfs_open(data_dir);
    }
    vfs_mode = 1;
}

int dc_gd_vfs(void) {
    return vfs_mode;
}

/* a disc file's place on the host; a name the data folder does not have gets one that will not open */
static void place_of(const char* name, char* path, size_t size) {
    if (!vfs_mode) {
        snprintf(path, size, "%s/%s", root, name);
    } else if (vfs_path(VFS_MVC2, name, path, size) == NULL) {
        snprintf(path, size, "%s/missing/%s", root, name);
    }
}

const char* dc_gd_path(const char* name) {
    static char path[1200];
    place_of(name, path, sizeof path);
    return path;
}

DC_FILE* dc_file_open(const char* path, long* size) {
    DC_FILE* d = malloc(sizeof *d);
    size_t n = strlen(root);
    if (d == NULL) {
        return NULL;
    }
    d->f = NULL;
    d->later[0] = 0;
    if (dc_image_mounted()) {
        if (strncmp(path, root, n) == 0 && path[n] == '/' && dc_image_file(path + n + 1, &d->lba, &d->size)) {
            *size = (long)d->size;
            return d;
        }
        free(d);
        return NULL;
    }
    if (!file_now(d, path)) {
        free(d);
        return NULL;
    }
    fseek(d->f, 0, SEEK_END);
    *size = ftell(d->f);
    return d;
}

static int files_open;      /* the folder's files open now, on any thread */

int dc_files_open(void) {
    return __atomic_load_n(&files_open, __ATOMIC_RELAXED);
}

/* the folder's file opened */
static int file_now(DC_FILE* d, const char* path) {
    uint64_t fo = fl_now();
    d->f = fopen(path, "rb");
    fl.fopen_ns += fl_now() - fo;
    if (d->f == NULL) {
        if (trace) {
            host_log("gd: %s could not be opened (errno %d, %d files open)", path, errno, dc_files_open());
        }
        return 0;
    }
    __atomic_add_fetch(&files_open, 1, __ATOMIC_RELAXED);
    return 1;
}

size_t dc_file_read(DC_FILE* d, long off, void* to, size_t want) {
    state_undo_touch(to, want);     /* the kernel's writes into main RAM are no fault the undo log's watch sees */
    if (d->f == NULL && d->later[0] == 0) {
        return dc_image_read(d->lba, d->size, (uint32_t)off, to, want);
    }
    if (d->f == NULL) {
        char path[1200];
        place_of(d->later, path, sizeof path);
        if (!file_now(d, path)) {
            return 0;
        }
    }
    if (fseek(d->f, off, SEEK_SET) != 0) {
        return 0;
    }
    return fread(to, 1, want, d->f);
}


void dc_file_close(DC_FILE* d) {
    if (d != NULL) {
        if (d->f != NULL) {
            uint64_t fc = fl_now();
            fclose(d->f);
            fl.fclose_ns += fl_now() - fc;
            __atomic_sub_fetch(&files_open, 1, __ATOMIC_RELAXED);
        }
        free(d);
    }
}

static DC_FILE* open_file(const char* name, Sint32* size) {
    long n = 0;
    DC_FILE* d = dc_file_open(dc_gd_path(name), &n);
    *size = (Sint32)n;
    return d;
}

long dc_gd_read_file(const char* name, void* buf, long max) {
    Sint32 size;
    DC_FILE* f = open_file(name, &size);
    uint64_t t0 = read_begin();
    long n;
    if (f == NULL) {
        return -1;
    }
    n = (long)dc_file_read(f, 0, buf, (size_t)max);
    read_end(name, t0, (size_t)n);
    dc_file_close(f);
    return n;
}

Sint32 gdFsInit(Sint32 max_open, void* work, Sint32 max_dirent, void* dirbuf) {
    (void)max_open;
    (void)work;
    (void)max_dirent;
    (void)dirbuf;
    return GDD_ERR_OK;
}

void gdFsFinish(void) {
    int i;
    req.handle = -1;
    for (i = 0; i < GD_MAX_OPEN + GD_HOST_OPEN; i++) {
        if (files[i].f != NULL) {
            dc_file_close(files[i].f);
            files[i].f = NULL;
        }
    }
}

static GDFS gdFsOpen_body(const char* fname, void* dirrec);
GDFS gdFsOpen(const char* fname, void* dirrec) {
    uint64_t t = fl_now();
    GDFS r = gdFsOpen_body(fname, dirrec);
    state_barrier = GD_BARRIER;
    fl.open_ns += fl_now() - t;
    return r;
}

/* a handle of the host's (the music player's), apart from the game's: its reads are no part of the game's state */
GDFS dc_gd_open_host(const char* fname) {
    GDFS r;
    host_open = 1;
    r = gdFsOpen_body(fname, NULL);
    host_open = 0;
    return r;
}

static int game_handle(GDFS gd) {
    return gd == NULL || gd < &files[GD_MAX_OPEN] || gd >= &files[GD_MAX_OPEN + GD_HOST_OPEN];
}

static GDFS gdFsOpen_body(const char* fname, void* dirrec) {
    int i;
    (void)dirrec;
    fl.gd_open++;
    if (getenv("MVC2_FRAMELOG")) {
        host_log("fl open %s (frame %u)", fname, host_frame());
    }
    for (i = host_open ? GD_MAX_OPEN : 0; i < GD_MAX_OPEN + (host_open ? GD_HOST_OPEN : 0); i++) {
        if (files[i].f == NULL) {
            GDFS gd = &files[i];
            gd->f = open_file(fname, &gd->size);
            if (gd->f == NULL) {
                host_log("gdFsOpen: no %s on the disc", fname);
                return NULL;
            }
            if (i < GD_MAX_OPEN) {
                snprintf(state_name[i], sizeof state_name[i], "%s", fname);
                memcpy(host_name[i], state_name[i], sizeof host_name[i]);
            }
            if (getenv("MVC2_TRACE_GD")) {
                host_log("gd %s %X (frame %u, %d files open)", fname, gd->size, host_frame(), dc_files_open());
            }
            gd->pos = 0;
            gd->stat = GDD_STAT_IDLE;
            return gd;
        }
    }
    host_log("gdFsOpen: more than %d files open", GD_MAX_OPEN);
    return NULL;
}

static void gdFsClose_body(GDFS gd);
void gdFsClose(GDFS gd) {
    state_barrier |= game_handle(gd) ? GD_BARRIER : 0;
    uint64_t t = fl_now();
    gdFsClose_body(gd);
    fl.open_ns += fl_now() - t;
}

static void gdFsClose_body(GDFS gd) {
    if (gd != NULL && req.handle >= 0 && gd == &files[req.handle]) {
        req.handle = -1;        /* closed with its read on its way (the loader's queue stopped): given up */
    }
    if (gd != NULL && gd->f != NULL) {
        PROF_START(t0);
        dc_file_close(gd->f);
        gd->f = NULL;
        PROF_STOP(PZ_GD_OPEN, t0);
    }
    if (gd != NULL && gd >= files && gd < &files[GD_MAX_OPEN]) {
        state_name[gd - files][0] = host_name[gd - files][0] = 0;
    }
}

Sint32 gdFsGetFileSize(GDFS gd, Sint32* fsize) {
    if (gd == NULL || gd->f == NULL) {
        return 0;
    }
    *fsize = gd->size;
    return 1;
}

static void read_sectors(GDFS gd, Sint32 nsct, void* buf) {
    size_t want = (size_t)nsct * GDD_SCT_SIZE, got = 0;
    uint64_t fl0 = fl_now();
    PROF_START(t1);
    host_fills++;
    if (gd->pos < gd->size) {
        uint64_t t0 = read_begin();
        size_t n = want;
        got = dc_file_read(gd->f, gd->pos, buf, n);
        read_end("read", t0, got);
    }
    memset((char*)buf + got, 0, want - got);
    gd->pos += (long)want;
    gd->stat = GDD_STAT_COMPLETE;
    fl.gd_ns += fl_now() - fl0;
    PROF_STOP(PZ_GD_READ, t1);
}

/* the request's bytes put in the game's memory: the reader's or the read-ahead's, else read here */
static void req_land(void) {
    GDFS gd = &files[req.handle];
    uint64_t fe = fl_now();
    req.handle = -1;
    state_barrier |= GD_BARRIER;
    if (gd->f == NULL) {
        return;
    }
    read_sectors(gd, req.nsct, req.buf);
    sum_keep(state_name[gd - files], req.buf, (size_t)req.nsct * GDD_SCT_SIZE);
    fl.end_ns += fl_now() - fe;
}

/* before anything else is done with gd: its request's bytes now */
static void req_wait(GDFS gd) {
    if (gd != NULL && req.handle >= 0 && gd == &files[req.handle]) {
        req_land();
    }
}

static Sint32 gdFsRead_body(GDFS gd, Sint32 nsct, void* buf) {
    if (gd == NULL || gd->f == NULL) {
        return -1;
    }
    fl.gd_sync++;
    req_wait(gd);
    sum_keep(NULL, buf, (size_t)nsct * GDD_SCT_SIZE);
    read_sectors(gd, nsct, buf);
    return GDD_ERR_OK;
}

Sint32 gdFsRead(GDFS gd, Sint32 nsct, void* buf) {
    state_barrier |= game_handle(gd) ? GD_BARRIER : 0;
    uint64_t t = fl_now();
    Sint32 r = gdFsRead_body(gd, nsct, buf);
    fl.sync_ns += fl_now() - t;
    if (gd != NULL) {
        fl.gd_bytes += (uint32_t)nsct * GDD_SCT_SIZE;
    }
    return r;
}

Sint32 gdFsReqRd32(GDFS gd, Sint32 nsct, void* buf) {
    state_barrier |= game_handle(gd) ? GD_BARRIER : 0;
    if (gd == NULL || gd->f == NULL) {
        return -1;
    }
    fl.gd_req++;
    if (gd != NULL) {
        fl.gd_bytes += (uint32_t)nsct * GDD_SCT_SIZE;
    }
    if (gd >= files && gd < &files[GD_MAX_OPEN] && gd->pos < gd->size) {
        uint32_t want = (uint32_t)nsct * GDD_SCT_SIZE, left = (uint32_t)(gd->size - gd->pos);
        uint32_t bytes = left < want ? left : want;
        /* The drive ends a read whether or not its stat is asked for. The loader's first queue (am_load.c) waits for
           the drive without polling the second's read, as when one side's team is read while the other ends its own:
           it would wait for ever, on a white screen before the fight. */
        if (req.handle >= 0 && (int32_t)(host_frame() - req.due) >= 0) {
            req_land();
        }
        if (req.handle >= 0) {
            return 0;                   /* the drive busy: asked again */
        }
        req.handle = (int32_t)(gd - files);
        req.nsct = nsct;
        req.buf = buf;
        req.due = host_frame() + req_seek() + (uint32_t)((bytes * 60ull + GD_RATE - 1) / GD_RATE);
        gd->stat = GDD_STAT_READ;
        return nsct;
    }
    read_sectors(gd, nsct, buf);
    return nsct;
}

/* the handle's file and its size, for a read on another thread (the ADX player's read-ahead) */
DC_FILE* dc_gd_file(GDFS gd, long* size) {
    if (gd == NULL || gd->f == NULL) {
        return NULL;
    }
    req_wait(gd);
    *size = gd->size;
    return gd->f;
}

/* moves to a sector: from the file's start (origin 0), from where it is (1) or from its end (2) (the ADX player) */
Sint32 gdFsSeek(GDFS gd, Sint32 offset, Sint32 origin) {
    long base;
    if (gd == NULL || gd->f == NULL) {
        return -1;
    }
    req_wait(gd);
    base = origin == 1 ? gd->pos : origin == 2 ? (gd->size + GDD_SCT_SIZE - 1) / GDD_SCT_SIZE * GDD_SCT_SIZE : 0;
    gd->pos = base + (long)offset * GDD_SCT_SIZE;
    return GDD_ERR_OK;
}

Sint32 gdFsGetStat(GDFS gd) {
    if (gd != NULL && req.handle >= 0 && gd == &files[req.handle] && (int32_t)(host_frame() - req.due) >= 0) {
        req_land();
    }
    if (gd != NULL && gd->stat == GDD_STAT_READ) {
        fl.gd_wait++;
    }
    return gd != NULL ? gd->stat : GDD_STAT_IDLE;
}

GDFS gdFsGetSysHn(void) {
    return &sys_handle;
}

Sint32 gdFsGetDrvStat(void) {
    return GDD_DRVSTAT_PAUSE;
}

Sint32 gdFsReqDrvStat(void) {
    return GDD_ERR_OK;
}

void gdFsEntryErrFuncAll(GDFS_ERRFUNC func, void* obj) {
    (void)func;
    (void)obj;
}

/* the Dreamcast's part of the game's state: its pads and the disc's handles (not the host's files under them), the
   read on its way and the texture files' sums */
void dc_state(STATE_ADD add) {
    int i;
    dc_pads_state(add);
    session_state(add);
    dc_vmu_state(add);
    dc_adx_state(add);
    for (i = 0; i <= GD_MAX_OPEN; i++) {
        struct GDS_FS_HANDLE* h = i < GD_MAX_OPEN ? &files[i] : &sys_handle;
        add(&h->size, (size_t)((char*)(&h->stat + 1) - (char*)&h->size), "gd handle");
    }
    add(state_name, sizeof state_name, "gd files");
    add(&req, sizeof req, "gd request");
    add(sums, sizeof sums, "gd sums");
    add(&sums_next, sizeof sums_next, "gd sums next");
}

/* after a load: the host's files opened and closed to be the state's, so that a load can go back past the game's
   opens, reads and closes (a disc read on another thread can't follow: MVC2_GD_ASYNC keeps the barrier) */
void dc_state_loaded(void) {
    int i;
    for (i = 0; i < GD_MAX_OPEN; i++) {
        if (strcmp(state_name[i], host_name[i]) != 0) {
            Sint32 size;
            if (files[i].f != NULL) {
                dc_file_close(files[i].f);
                files[i].f = NULL;
            }
            if (state_name[i][0]) {
                files[i].f = open_file(state_name[i], &size);
            }
            memcpy(host_name[i], state_name[i], sizeof host_name[i]);
        }
    }
}
