/*
 * setup_discs.h  First-run setup: finding the player's discs, checking them, and extracting their files into the data
 * folder (dc_vfs.h). The same code runs behind the in-game setup screen, the launcher's --prepare and the quiet
 * migration of an old disc/ folder. No SDL, no window: the front end draws what this reports.
 */

#ifndef SETUP_DISCS_H
#define SETUP_DISCS_H

#include <stdio.h>
#include "dc_vfs.h"

/* where the typed folders go: $RECOMPLAUNCHER_DATA when set, else $MVC2_DATA (tests), else <base>/data. base is the
   folder of the executable (the AppImage's), as host_save_path gives it, with its trailing slash or without */
const char* setup_data_dir(const char* base, char* buf, size_t size);
/* caches (the stage cache): $RECOMPLAUNCHER_DATA/cache, else <data>/cache */
const char* setup_cache_dir(const char* data_dir, char* buf, size_t size);

typedef struct {
    int manifest;       /* a manifest was read and can be trusted */
    int mvc2_ready;     /* every file of Marvel vs. Capcom 2 there, in its size */
    int cvs2_ready;     /* complete, current Capcom vs. SNK 2 data, verified against the manifest */
    int cvs2_stale;     /* an earlier table needs another import */
} SetupStatus;
SetupStatus setup_status(const char* data_dir, int deep);

/* a disc found, or a path the player chose */
typedef struct {
    char path[1100];
    int image;          /* an image file; 0: a folder of loose files */
    int game;           /* VFS_MVC2 or VFS_CVS2 when it is one of them, else -1 */
    int result;         /* VFS_OK, or why it is not (VFS_E_...) */
    char note[300];     /* a sentence for the player when result is not VFS_OK */
} SetupFound;

/* the usual places: config_dc (umvc2.cfg's dc=, may be NULL), <base>/disc, mods/stages, mods/fighters and their subfolders,
   <base> itself; images and folders of loose files, each checked. Returns how many (at most max), best first:
   folders of loose files before images, Marvel vs. Capcom 2 before Capcom vs. SNK 2 */
int setup_detect(const char* base, const char* config_dc, SetupFound* out, int max);
/* one path the player gave (a file or a folder) for the game want */
void setup_check(const char* path, int want, SetupFound* out);

/* the disc's files into the data folder: VFS_OK or why not (err is a sentence) */
int setup_extract(int game, const char* path, const VfsHooks* hooks, char* err, size_t err_size);

/* a folder's entries for the in-game file browser: ".." first, folders, then disc images and .cue/.gdi files */
typedef struct {
    char name[260];
    int dir;
    long long size;
} SetupEntry;
int setup_browse(const char* dir, SetupEntry* out, int max);
const char* setup_parent(const char* dir, char* buf, size_t size);      /* the folder above, "/" at the top */

/* ---- the command line ---- */
typedef struct {
    int prepare;        /* --prepare: no window, lines on stdout (RecompLauncher's prepare step) */
    int setup_cvs2;     /* --setup-cvs2: the setup screen for Capcom vs. SNK 2 only */
    int setup;          /* --setup: the setup screen even when the data is whole */
    const char* disc;   /* --disc PATH */
    const char* cvs2;   /* --cvs2-disc PATH */
} SetupArgs;
void setup_parse_args(int argc, char** argv, SetupArgs* a);
/* the positional disc folder of the old command line (pick_game's) skips these: 1 when argv[i] is one of the setup
   options, and *skip says how many words it takes (1 or 2) */
int setup_is_option(const char* arg, int* words);

/* RecompLauncher's headless step: lines "progress <0..1> <text>", "wrong-input <id> <reason>" on out. 0 on success
   (also when it was already built), 2 for a wrong disc, 3 when a disc was needed and none given, 4 for a failure to
   write or read. Quiet extraction for a start with disc arguments (no --prepare) is the same call with out = NULL. */
int setup_prepare(const SetupArgs* a, const char* data_dir, FILE* out);

#endif
