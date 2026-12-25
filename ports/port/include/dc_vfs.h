/*
 * dc_vfs.h  The game's disc files, extracted once from the player's own discs into folders by TYPE (stages/, music/,
 * sounds/, fighters/, menus/, system/, ...), and found there by the name the disc gave them
 *
 * One tree for both games. A file is asked for as (game, disc name): vfs_path(VFS_MVC2, "STG00POL.BIN") and
 * vfs_path(VFS_CVS2, "STG00POL.BIN") are two different files (the second is stages/cvs2_STG00POL.BIN). A manifest
 * (manifest.txt in the data folder) records each file's game, disc name, size, checksum and place; it is written last
 * and atomically, so an extraction that did not finish is never trusted. No disc is read after setup.
 * Nothing here uses SDL.
 */

#ifndef DC_VFS_H
#define DC_VFS_H

#include <stdint.h>
#include <stddef.h>

enum { VFS_MVC2, VFS_CVS2, VFS_GAMES };
extern const char* const vfs_game_id[VFS_GAMES];       /* "mvc2", "cvs2" */
extern const char* const vfs_game_name[VFS_GAMES];     /* "Marvel vs. Capcom 2 (USA)", "Capcom vs. SNK 2 (Japan)" */

enum {
    VFS_OK = 0,
    VFS_E_UNREADABLE,       /* the image or folder could not be opened or read */
    VFS_E_WRONG_GAME,       /* it is another game's disc, or none of the game's files are there */
    VFS_E_WRONG_REGION,     /* the game, but not the release the port is made for (sizes differ) */
    VFS_E_WRITE,            /* a file could not be written (disk full, read-only folder) */
    VFS_E_CANCELLED,
    VFS_E_NOMEM
};

/* ---- where a file goes (classification) ---- */

/* the type folder of a disc file ("stages", "music", "sounds", "fighters", "menus", "system", "effects", "scenes",
   "online", "other"), or NULL for a Capcom vs. SNK 2 file the port does not take (not in its table) */
const char* vfs_type(int game, const char* disc_name);
/* the place under the data folder: "stages/STG00POL.BIN", "stages/cvs2_STG00POL.BIN", "online/DPETC/CHAT.DPS";
   0 when the name is not one the port takes or is unsafe (.., a drive, a control character) */
int vfs_rel(int game, const char* disc_name, char* out, size_t size);
extern const char* const vfs_types[];                   /* every type folder, NULL at the end */

/* ---- a source of disc files: an image, or a folder of loose files ---- */

typedef void (*VfsAdd)(void* user, const char* name, uint64_t bytes);
typedef struct VfsSource {
    void* ctx;
    int (*list)(void* ctx, VfsAdd add, void* user);                         /* every file, as A/B; 1 when read */
    int (*read)(void* ctx, const char* name, uint64_t off, void* buf, uint32_t len);    /* 1 when whole */
    void (*close)(void* ctx);
} VfsSource;

/* a folder of loose files (root files named as the disc names them, the disc's folders below) */
int vfs_folder_source(const char* dir, VfsSource* out);
/* a folder or an image (.chd, .gdi, .cue, .iso, track 3's .bin); 0 with err filled in */
int vfs_source_open(const char* path, VfsSource* out, char* err, size_t err_size);
/* dc_vfs_image.c's: an image through dc_other_* (tests have their own) */
int vfs_image_source_open(const char* path, VfsSource* out, char* err, size_t err_size);

/* which game a source is, and whether it is the release the port takes: VFS_OK with *game, or why not */
int vfs_inspect(const VfsSource* src, int want, char* why, size_t why_size);

/* ---- the data folder ---- */

int vfs_open(const char* data_dir);         /* manifest read and checked; 1 when there is one that can be trusted */
void vfs_close(void);
const char* vfs_data_dir(void);
/* 1 when every file the game needs is there: the manifest's, with sizes checked (deep: checksums too) */
int vfs_ready(int game, int deep);
/* 1 when the game's table has grown since its data was extracted (VFS_CVS2: more files would be had from the disc) */
int vfs_stale(int game);
int vfs_has(int game, const char* disc_name);
long vfs_size(int game, const char* disc_name);                   /* -1 when it is not there */
/* the file's path (under the data folder), or NULL; buf is the caller's, so any thread may ask */
const char* vfs_path(int game, const char* disc_name, char* buf, size_t size);
/* the first file of the game that is missing, the wrong size (or, deep, the wrong checksum); NULL when all are right */
const char* vfs_first_bad(int game, int deep);
int vfs_file_count(int game);
/* every file of the game, in name order (disc_hold's read-ahead walks them) */
void vfs_each(int game, void (*each)(void* user, const char* name, uint64_t size), void* user);
uint64_t vfs_game_bytes(int game);
void vfs_stats(int game, const char* type, int* files, uint64_t* bytes);     /* NULL type: all */

/* ---- extraction ---- */

typedef struct {
    /* done and total in bytes of this game's files; name: the file being written */
    void (*progress)(void* user, uint64_t done, uint64_t total, const char* name);
    int (*cancel)(void* user);      /* nonzero stops, leaving the manifest as it was */
    void* user;
} VfsHooks;

/* the game's files from src into the data folder (made if need be), each written as name.part and renamed, the
   manifest replaced last; VFS_OK, or why not (err is a sentence for the player) */
int vfs_extract(int game, const VfsSource* src, const VfsHooks* hooks, char* err, size_t err_size);

/* for tests and tools */
uint64_t vfs_hash_bytes(uint64_t h, const void* p, size_t n);
#define VFS_HASH_INIT 1469598103934665603ull
extern int vfs_cvs2_table_version;
int vfs_mkdirs(const char* path);                       /* a folder and the ones above it */

#endif
