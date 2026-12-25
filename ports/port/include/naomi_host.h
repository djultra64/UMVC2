/*
 * naomi_host.h  What the port supplies in place of the NAOMI board and Sega's libraries
 */

#ifndef NAOMI_HOST_H
#define NAOMI_HOST_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/* main RAM, mapped at its arcade address (the game keeps buffers there) unless the build moves it
   (MVC2_RAM_BASE, which the game's C takes too); the Dreamcast's program alone needs only its 16 MB
   (MVC2_RAM_SIZE) */
#ifndef MVC2_RAM_BASE
#define MVC2_RAM_BASE   0x0C000000
#endif
#ifndef MVC2_RAM_SIZE
#define MVC2_RAM_SIZE   0x02000000
#endif
#define NAOMI_RAM_BASE  (0u + MVC2_RAM_BASE)
#define NAOMI_RAM_SIZE  (0u + MVC2_RAM_SIZE)
#define SH4_RAM_BASE    0x0C000000u
#define SH4_RAM_SIZE    0x02000000u     /* the board's; the Dreamcast's is 0x01000000 */
/* the host's place of the SH-4's main RAM address a */
#define HOST_RAM(a)     ((void*)(uintptr_t)((a) - SH4_RAM_BASE + NAOMI_RAM_BASE))
/* the main RAM mapped: NAOMI_RAM_SIZE, or the Dreamcast's 16 MB where the host has room for no more */
extern uint32_t host_ram_size;

/* a word of the program's data that points at what the host defines (port/tools/gen_host.py) */
typedef struct {
    char* at;
    char* to;
} HOST_RELOC;

extern const HOST_RELOC host_reloc[];

/* .data and .bss, between port/game/span_begin.c and span_end.c */
typedef struct {
    char* data;
    char* data_end;
    char* bss;
    char* bss_end;
} HOST_SPAN;

/* a fight as the game holds it, copied by the running program (port/game/fight.c) for the OSC output and netplay */
enum { HOST_SCENE_BOOT, HOST_SCENE_ATTRACT, HOST_SCENE_DEMO, HOST_SCENE_SELECT, HOST_SCENE_VERSUS, HOST_SCENE_FIGHT,
       HOST_SCENE_RESULT, HOST_SCENE_CONTINUE, HOST_SCENE_ENDING, HOST_SCENE_OVER, HOST_SCENE_MENU };
typedef struct {
    int16_t vital, vital_red;   /* 144 full, 0 once beaten; the red part, which comes back, ends at vital_red */
    uint8_t pl_type;
    uint8_t team_no;            /* its place in the team: 0 on point */
    uint8_t assist;             /* its assist type: 0 alpha, 1 beta, 2 gamma */
    uint8_t be_flag;            /* on the screen: on point, called in, or in a team hyper combo */
    uint8_t in_hyper;           /* in a hyper combo */
} HOST_FIGHTER;

typedef struct {
    HOST_FIGHTER pl[3];         /* as picked */
    int16_t gauge;              /* the hyper combo gauge within its level, of 144 */
    int16_t combo;              /* the hits of its combo */
    int8_t gauge_level;         /* 0 to 5 */
    int8_t cpu, win_cnt;
    uint8_t hyper_cnt;          /* the hyper combos chained, 1 to 3 */
    uint8_t team_hyper;
} HOST_TEAM;

typedef struct {
    HOST_TEAM team[2];
    int8_t scene;               /* a HOST_SCENE_ */
    int8_t fight;               /* the rest is a fight's: the game's, or the attract demo's */
    int8_t vs_st;               /* the fight's step (the decomp's VS_): 4 the fight, 5 on after it */
    int8_t round_cnt;           /* the fights before this one in the match: Abyss's forms */
    int8_t round_time;          /* seconds left, -1 with no clock */
    int8_t time_over;
    int8_t winner_id;           /* from vs_st 5: the side, or -1 for a draw */
    int8_t stage_no;
} HOST_FIGHT;

/* port/game/program.c */
typedef struct {
    void (*main)(void);
    const HOST_RELOC* reloc;
    HOST_SPAN span;
    void (*fight)(HOST_FIGHT* f);   /* the fight's state (port/game/fight.c), or NULL in a build without OSC or netplay */
} HOST_PROGRAM;

extern const HOST_PROGRAM dc_program;

/* the board (naomi_board.c) */
int naomi_map_ram(void);
void board_start(const HOST_PROGRAM* program);  /* a program loaded in RAM */
void board_at_stop(void (*fn)(void));
void board_at_frame(void (*fn)(void));  /* before the game runs */
void board_stop(void);              /* the game and what it holds let go, RAM cleared */
void naomi_run_frame(void);         /* until the game waits for the next vertical blank */
void host_poll(void);               /* from the game's busy waits: the interrupts happen here */
void host_stub(const char* name);   /* a library routine the port lacks: says so once */
void host_stub_report(void);
unsigned host_frame(void);
extern uint32_t host_fills;         /* counts the port's writes into the game's memory: ROM and disc reads */
void host_log(const char* fmt, ...);    /* a line of the run's log, stamped as host_log_stamp says */
int host_log_stamp(char* out, size_t size);     /* a log line's start: time of day, seconds since, frame */
uint64_t host_clock_us(void);       /* a steady clock, in microseconds */
/* how far the start has got, for a front end that keeps it (a progress marker for a crash report); NULL elsewhere */
extern void (*host_crumb)(const char* what);
#define HOST_CRUMB(what) do { if (host_crumb != NULL) host_crumb(what); } while (0)
void host_divzero_install(void);    /* a division by zero gives 0, as SHC's code did */
struct tm;
void host_clock(struct tm* tm);
extern uint32_t host_frame_us;      /* netplay: each frame's length for the game's timers, at the rate both agreed
                                       (0, alone: the sound's, which a front may measure from its display) */
/* netplay: the clock both sides read (seconds from 1970, UTC), and the saves they play with (the host's: NULL
   for none, so the game's defaults), none written */
extern long long host_shared_clock;
extern int host_saves_off;     /* netplay: no save read or written; both sides start from the game's defaults */
extern int host_unlock;             /* unlock = all */
void* host_user_eeprom(void);       /* the game's settings, as the EEPROM keeps them (nl_am.c), or NULL */
void* host_user_backup(void);       /* and its book-keeping, as the backup memory does */
void nlaUpdateUserEEPROM(void);     /* each saved to its file */
void nlaUpdateUserBackup(void);

/* the Dreamcast (port/dc), from the disc's files in a folder */
int dc_init(const HOST_PROGRAM* program, const char* disc_path);
int dc_gd_open(const char* disc_path);
const char* dc_disc_check(const char* disc_path);  /* a file missing or the wrong size, or NULL (or an image there) */
const char* dc_disc_missing(const char* disc_path);   /* the same, the files alone */
const char* dc_image_find(const char* disc_path);     /* a disc image's name there (dc_image.c), or NULL */
/* the disc's files from that image, into disc_path, with progress(done, total) in KB; NULL when done, else why not */
const char* dc_image_unpack(const char* disc_path, void (*progress)(uint32_t done, uint32_t total));
long dc_gd_read_file(const char* name, void* buf, long max);  /* a whole file; its size, or -1 */
const char* dc_gd_path(const char* name);   /* a file's path on the host */
int dc_vmu_flush(void);    /* 1 when there are no more unsaved VMU changes */
int dc_gd_mount(const char* disc_path);     /* 1 when the disc is read in place from its image there */
void dc_gd_use_vfs(const char* data_dir);   /* from here on the disc's files are the data folder's (dc_vfs.h) */
int dc_gd_vfs(void);                        /* 1 after dc_gd_use_vfs */
void dc_gd_chd_in_place(void);              /* a CHD there read in place from now on */
/* the image read in place (dc_image.c): chd_ok, a CHD too; a file's place; its bytes from off, safe on any thread */
int dc_image_mount(const char* disc_path, int chd_ok);
void dc_image_unmount(void);
int dc_image_mounted(void);
int dc_image_chd(void);         /* the image read in place is a CHD */
extern const char* const dc_unpack_mark;    /* the file beside the files while an unpack goes on */
int host_dir_list(const char* dir, void (*add)(const char* name, long size));   /* a folder's files; 0 if unread */
int dc_image_file(const char* name, uint32_t* lba, uint32_t* bytes);
size_t dc_image_read(uint32_t lba, uint32_t bytes, uint32_t off, void* to, size_t want);
/* another image than the mounted one (a mod's disc), its root files read whole; nothing is shared with the mounted image */
typedef struct DC_OTHER DC_OTHER;
DC_OTHER* dc_other_open(const char* path);    /* a .chd, .gdi or .cue that holds an ISO 9660 track 3, or NULL */
long dc_other_size(DC_OTHER* image, const char* name);    /* a root file's size, or -1 */
long dc_other_read(DC_OTHER* image, const char* name, void* buf, long max);   /* a root file whole: its size, or -1 */
/* every file of the image, the folders' too (A/B), in disc order; a read of len (at most 1 MiB) bytes of one from off
   (a multiple of 2048), 1 when whole */
int dc_other_list(DC_OTHER* image, void (*add)(void* user, const char* name, uint64_t bytes), void* user);
int dc_other_read_at(DC_OTHER* image, const char* path, uint64_t off, void* buf, uint32_t len);
void dc_other_close(DC_OTHER* image);
/* a disc file as the game's thread and the readers open it: from the image when it is read in place, else from the
   folder (path as dc_gd_path gives it); each handle used by one thread at a time */
typedef struct DC_FILE DC_FILE;
DC_FILE* dc_file_open(const char* path, long* size);
size_t dc_file_read(DC_FILE* f, long off, void* to, size_t want);
void dc_file_close(DC_FILE* f);


int sdl_save_later(const char* name, const void* data, int size);     /* the same on the PC (sdl_save.c) */
int sdl_save_flush(void);
int host_save_file(const char* name, const void* p, int size);
extern void (*host_tex_source)(const void* src);   /* told each texture's source as it is loaded (dc_gd.c's sums) */
int dc_files_open(void);                /* the disc folder's files open now */

/* port/sys/restart.c */
void host_keep_start(void);         /* first thing, before any of them runs */
void host_keep_program(const HOST_PROGRAM* program);   /* before it first runs */
void host_restart(void);            /* with the board stopped */
extern void (*host_restart_hook)(int after);   /* the front end's settings in the layers taken before it (0), given back after (1) */
extern void (*host_stop_hook)(void);           /* the front end's threads that read the layers stopped, before the board stops */
void* host_keep_block(size_t size); /* memory kept through restarts (the sound's RAM), or NULL */

/* the front end (main_sdl.c) */
void host_present(void);
int pick_game(int argc, char** argv);   /* start.c: from the data found */
const char* pick_message(void);         /* why none can run ("" when the player quit) */
enum { PICK_QUIT, PICK_NO_DATA, PICK_NO_DC, PICK_BAD_DISC, PICK_SETUP };
int pick_why(void);                     /* why pick_game or start_game gave up: a PICK_ */
const char* config_get(const char* key);             /* umvc2.cfg's, or NULL */
double config_rate(void);                            /* the game's frames a second: rate, or MVC2_FPS; 0 unpaced */
int config_on(const char* key);                      /* umvc2.cfg's key: 1 on, 0 off, -1 auto or not set */
void config_read(void);                              /* umvc2.cfg read now, before pick_game reads it */
int config_log_off(void);                            /* log = off (or MVC2_LOG=off): no log file */
const char* host_save_path(const char* name);
const char* host_install_dir(void);     /* the executable's folder (the AppImage's), with its slash */
const char* host_data_dir(void);        /* the typed folders of the disc's files (dc_vfs.h) */
int host_data_mode(void);               /* 1 when pick_game took the files from the data folder */
int host_prepare(int argc, char** argv);    /* --prepare: its exit code, or -1 when not asked for */
extern FILE* host_log_file;     /* set, host_log writes a copy there too */
int config_set(const char* key, const char* value); /* 0 keeps the change pending */
int config_flush(void);                             /* retry pending settings */
void config_defer(int enabled);
int config_tick(void);
int start_game(void);
int game_is_dc(void);
int game_take(int dc);              /* netplay: the other side's version, when its data was found */
uint64_t game_data_id(void);        /* netplay: the running game's data, the same where the data is */
const char* game_title(void);
/* memory the caller can do without: NULL when there is none. */
void* host_try_malloc(size_t bytes);
void* host_try_calloc(size_t n, size_t size);
void host_out_of_memory(const char* what, size_t bytes);   /* says so, and the program ends */

#endif
