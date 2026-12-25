#ifndef FIGHTER_ROSTER_H
#define FIGHTER_ROSTER_H

#include "fighter_pack.h"
#include "fighter_cpu.h"

/* Runtime IDs live outside the disc tables. The eight open cells on the
   home board are also the limit on simultaneous additions to this board.
   The ID is stable even when a different fighter's files are missing. */
enum { FIGHTER_FIRST = 59, FIGHTER_EXTRA_CAPACITY = 8, FIGHTER_END = FIGHTER_FIRST + FIGHTER_EXTRA_CAPACITY,
       FIGHTER_WORKS = 6 };

/* id, column, row, world position, P1 angles, P2 angles */
#define FIGHTER_PLACES(X) \
    X(59, 0, 1, -114.0f,   83.5f, 140.5f, -28, -42, -21, -35) \
    X(60, 7, 1,  114.0f,   83.5f, 140.5f, -28,  35, -21,  42) \
    X(61, 0, 6, -114.0f,  -83.5f, 140.5f,  21, -42,  28, -35) \
    X(62, 7, 6,  114.0f,  -83.5f, 140.5f,  21,  35,  28,  42) \
    X(63, 0, 0, -103.0f,  113.0f, 126.0f, -38, -42, -31, -35) \
    X(64, 7, 0,  103.0f,  113.0f, 126.0f, -38,  35, -31,  42) \
    X(65, 0, 7, -103.0f, -113.0f, 126.0f,  31, -42,  38, -35) \
    X(66, 7, 7,  103.0f, -113.0f, 126.0f,  31,  35,  38,  42)

typedef struct { uint8_t col, row; } FighterPlace;
typedef struct { const char* name; long size; } FighterFile;
/* a sound of CvS2's common pack (SND_COMN) by its number, and how loud its note is: 1 to 127, 0 as the pack has it */
typedef struct FighterCommon { uint8_t number, velocity; } FighterCommon;
struct PLAYER_WORK;
struct FighterPortrait;

/* All callbacks receive the stable fighter ID. Profiles sharing a picture
   converter still keep separate textures, caches and loading threads. */
typedef struct {
    void (*begin)(int id);
    void (*release)(int id);
    int* (*tile)(int id, const int*, const void*);
    void (*face)(int id, uint8_t*, int);
    int (*name)(int id, const uint8_t*, uint8_t*);
    int (*small)(int id, uint8_t*);
    int32_t* (*picture)(int id);
    int (*win)(int id, uint16_t*);
    void (*icon)(int id, float cx, float cy, float z, float size);  /* shop and collection */
} FighterPictures;

typedef struct {
    const char* file;
    uint8_t source_key;
    int (*row)(int, uint8_t*);
    int (*voice)(int mvc2_no, int air);
    int (*event)(int, unsigned);
    void (*decode)(unsigned, unsigned, unsigned, int*, int*);
    unsigned (*wave_rank)(unsigned wave);  /* optional, lower ranks survive tight sound RAM first */
    const FighterCommon* own_common;    /* optional: CvS2 common sounds to play as they are, not as MvC2's */
    int own_commons;
} FighterSound;

typedef struct {
    int id;
    const char* key;
    const char* name;
    /* Display width and height of one source sprite pixel. Required even
       for 1:1 art. Positions, velocities and contact boxes use game units. */
    struct { uint8_t width, height; } pixel;
    /* Optional uniform size, independent of pixel shape and collision scale.
       The standing figure uses the idle group and animation (0, 0). */
    float (*sprite_scale)(int group, int animation);
    FighterFile files[3];    /* PAK, TBL, HIT */
    const char* face_file;
    int (*build)(const FighterSrc*, uint8_t*, size_t, FighterStats*, char*, size_t);
    void (*install)(struct PLAYER_WORK*);
    const FighterCpu* cpu;
    int (*hyper_cost)(int move);  /* optional, defaults to one bar for delayed hypers */
    const FighterPictures* art;
    const struct FighterPortrait* portrait;
    const FighterSound* sound;
    /* Units of the engine's chrdef.c and chrmove.c. No indices into either file. */
    uint8_t lines, sets, assist, weight, size[4], defense;
    int8_t glow[3], priority, gauge, armor[2];
    uint16_t command;
    int16_t tag[3], walk[2], brake, air_dash_y;
    int16_t jump[2][12], limit[2][2], steer[3][2], fall;
    float shadow[2];
} FighterDef;

typedef struct {
    const FighterDef* by_slot[FIGHTER_EXTRA_CAPACITY];
    unsigned registered;
} FighterRoster;

static inline int fighter_extra(int id) { return id >= FIGHTER_FIRST && id < FIGHTER_END; }
static inline unsigned fighter_bit(int id) { return fighter_extra(id) ? 1u << (id - FIGHTER_FIRST) : 0; }
static inline float fighter_pixel_aspect(const FighterDef* def) {
    return (float)def->pixel.width / def->pixel.height;
}
static inline float fighter_sprite_scale(const FighterDef* def, int group, int animation) {
    return def->sprite_scale ? def->sprite_scale(group, animation) : 1.0f;
}

const FighterPlace* fighter_place(int id);
int fighter_register(FighterRoster* roster, const FighterDef* def);
const FighterDef* fighter_find(const FighterRoster* roster, int id);
unsigned fighter_enabled(const FighterRoster* roster, unsigned ready, int local, int ultimate);
int host_fighter_at(unsigned mask, int col, int row);
int fighter_override(const FighterRoster* roster, unsigned mask, const char* spec, int work, int current);
/* Some disc files have an alternate (fourth) HUD stream. Extra
   profiles have exactly three streams, even for IDs beyond bit 63. */
static inline int fighter_gauge_part(int id, int alternate) {
    if (!alternate || (unsigned)id >= FIGHTER_FIRST) return 0;
    unsigned mask = id < 32 ? 0xd0010000u : 0x04000042u;
    return (mask & (1u << (id & 31))) ? 3 : 0;
}

/* The random draw has 64 tickets. Its three boss tickets (24..26) are
   unused outside the boss round. They cover the three IDs above 63. */
/* The local first draw starts at a fixed RNG state. Mix in the frame of
   entry with nlRand's odd multiplier, using one byte per team member.
   Each mapping permutes the tickets without consuming another random roll. */
static inline int fighter_opening_ticket(int ticket, uint32_t frame, unsigned member) {
    uint32_t mix = frame * 0x41c64e6du;
    return ticket ^ (int)((mix >> (8 * member)) & 63u);
}

static inline int fighter_draw_id(int ticket) { return ticket >= 24 && ticket <= 26 ? 64 + ticket - 24 : ticket; }
static inline int fighter_ticket(int id) { return id >= 64 && id < FIGHTER_END ? 24 + id - 64 : id; }

#endif
