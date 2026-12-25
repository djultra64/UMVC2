/* Standalone Dreamcast stage packs. Only the static STGXX pair is loaded.
   No disc files are changed and no code from the pack is executed. */
#include "stage_mods.h"
#include "stage_pack.h"
#include "stage_audio.h"
#include "naomi_host.h"
#include "dc_vfs.h"
#include "sdl_front.h"
#include "menu_font.h"
#include <stdlib.h>
#include <string.h>

#ifdef MVC2_NETPLAY
#include "net_play.h"
#endif
/* A netplay session (however it was started) has no external stage: the count feeds the game's random rolls and the
   fight's stage, which both sides must make alike whatever either has installed. */
static int net_blocks(void) {
#ifdef MVC2_NETPLAY
    return net_on();
#else
    return 0;
#endif
}

#ifdef MVC2_SDL3
/* include/load.h: stop before EFKY_OBJ_ADRS and DM00_KEEP_ADRS. */
enum { MODEL_MAX = 0x30000, TEX_MAX = 0x18d000 };
typedef struct {
    char dir[1400];     /* the folder, or a disc image */
    int disc;           /* 0 a folder's STGXX pair; else the kind of disc stage (its CvS2 index and one) */
    int alt;            /* a disc stage read with its STGE*TEX.BIN (the image has no STG*TEX.BIN of the expected size) */
    char name[21];      /* as the picker and the training's pause show it */
    uint16_t preview[128 * 128];
} StagePack;

static StagePack packs[STAGE_MOD_LIMIT];
static int count;

static void *read_file(const char *dir, const char *name, size_t limit, size_t *size) {
    char path[1440];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(path, &info) || info.type != SDL_PATHTYPE_FILE || !info.size || info.size > limit)
        return NULL;
    SDL_IOStream *io = SDL_IOFromFile(path, "rb");
    if (!io) return NULL;
    *size = (size_t)info.size;
    void *bytes = SDL_malloc(*size);
    if (bytes && SDL_ReadIO(io, bytes, *size) != *size) {
        SDL_free(bytes);
        bytes = NULL;
    }
    SDL_CloseIO(io);
    return bytes;
}

/* Validate at discovery and again at use, so a removed or edited pack
   cannot leave half a stage in the game's buffers. */
static int read_pair(const char *dir, void *models, void *textures) {
    size_t m, t;
    void *pol = read_file(dir, "STGXXPOL.BIN", MODEL_MAX, &m);
    void *tex = pol ? read_file(dir, "STGXXTEX.BIN", TEX_MAX, &t) : NULL;
    int ok = pol && tex && stage_pack_valid(pol, m, t);
    if (ok && models) {
        memcpy(models, pol, m);
        memcpy(textures, tex, t);
    }
    SDL_free(pol);
    SDL_free(tex);
    return ok;
}

static unsigned spread(unsigned n) {
    unsigned result = 0;
    for (int bit = 0; bit < 7; bit++) result |= ((n >> bit) & 1) << (2 * bit);
    return result;
}

static void preview(StagePack *pack, const char *name, const uint32_t *art) {
    uint32_t pixels[128 * 128];
    for (int i = 0; i < 128 * 128; ++i) pixels[i] = art ? art[i] : 0xff142746;
#if SDL_VERSION_ATLEAST(3, 4, 0)
    size_t size;
    unsigned char *png = art ? NULL : read_file(pack->dir, "thumb.png", 1024 * 1024, &size);
    if (png && size >= 24 && !memcmp(png + 12, "IHDR\0\0\0\200\0\0\0\200", 12)) {
        SDL_Surface *image = SDL_LoadPNG_IO(SDL_IOFromConstMem(png, size), true);
        if (image && image->w == 128 && image->h == 128)
            SDL_ConvertPixels(128, 128, image->format, image->pixels, image->pitch,
                              SDL_PIXELFORMAT_ARGB8888, pixels, 128 * 4);
        SDL_DestroySurface(image);
    }
    SDL_free(png);
#endif
    char *label = pack->name;
    snprintf(label, sizeof pack->name, "%.20s", name);
    for (char *p = label; *p; ++p) *p = *p == '_' ? ' ' : (char)SDL_toupper((unsigned char)*p);
    /* The picker stretches a square to 160 x 120. Keep each line of
       lettering two texels high even with nearest-neighbour sampling. */
    uint32_t text[120 * 7] = {0};
    int width = (int)strlen(label) * 6 - 1;
    int span = width < 80 ? width * 3 / 2 : 120;
    menu_text(text, 120, 7, 0, 0, label, 0xffffffff, 1);
    for (int i = 106 * 128; i < 127 * 128; i++) pixels[i] = 0xff102445;
    for (int y = 0; y < 14; ++y) for (int x = 0; x < span; ++x) {
        if (text[y / 2 * 120 + x * width / span])
            pixels[(109 + y) * 128 + (128 - span) / 2 + x] = 0xffffffff;
    }
    /* SELSTG uses bottom-up twiddled RGB565, with Y in the even bits. */
    for (unsigned y = 0; y < 128; y++) for (unsigned x = 0; x < 128; x++) {
        uint32_t c = pixels[128 * (127 - y) + x];
        pack->preview[2 * spread(x) + spread(y)] = ((c >> 8) & 0xf800) | ((c >> 5) & 0x7e0) | ((c >> 3) & 31);
    }
}

static int by_name(const void *a, const void *b) {
    return strcmp(*(const char *const *)a, *(const char *const *)b);
}

/* The stages of Capcom vs. SNK 2 (Japan), read from the player's own disc image. A row is a stage, its place in the table
   its CvS2 index (host_stage_kind() is that and one): it is recognised by the sizes of its two files in the disc's root, and
   the one texture its thumbnail shows is the only data unpacked while scanning. Only a stage whose objects are in the game
   (src/stg_*.c) is offered. */
typedef struct {
    const char *name;
    int integrated;                     /* its objects are in the game: offered */
    uint32_t pol, tex, alt;             /* the sizes of STGxxPOL.BIN, STGxxTEX.BIN and STGExTEX.BIN (0 none) */
    uint32_t models, words;             /* the models of the model file, and the words the textures unpack to */
    uint32_t thumb_at;                  /* the word the thumbnail's texture begins at, its side and its kind */
    uint16_t thumb_side, thumb_type;    /* 128 or 256; 0x100 1555, 0x101 565, 0x102 4444 */
} CvsStage;

static const CvsStage cvs[] = {
    { "AOMORI",        1, 274072, 830400, 0,       42, 0xA0000, 0x50000, 256, 0x101 },
    { "SHANGHAI",      1, 381712, 769742, 769138,  60, 0xA0000, 0x20000, 256, 0x101 },
    { "NAIROBI",       1, 147384, 747518, 746866,  29, 0xA0000, 0x70000, 256, 0x101 },
    { "KINDERDIJK",    1, 192784, 701928, 0,       97, 0xA0000, 0x80000, 256, 0x101 },
    { "LONDON",        1, 344296, 709108, 708992,  31, 0xA0000, 0x1C000, 128, 0x101 },
    { "BARENTSBURG",   1, 267528, 487690, 490966, 117, 0xA0000, 0x10000, 256, 0x101 },
    { "NEW YORK",      1, 151496, 746794, 0,       13, 0xA0000, 0x30000, 256, 0x101 },
    { "OSAKA",         1, 245536, 539796, 542404,  91, 0xA0000, 0x5E000, 256, 0x102 },
    { "OSAKA STORM",   1, 258648, 578182, 0,       64, 0x9C000, 0x48000, 256, 0x101 },
    { "BURNING CITY",  1, 130408, 761068, 0,       38, 0x98000, 0x30000, 256, 0x101 },
    { "TRAINING GRID", 1,  65416,   7204, 0,        1, 0x04000, 0x00000, 128, 0x101 },
};
enum { CVS_STAGES = sizeof cvs / sizeof *cvs };
static unsigned char *disc_model;     /* the loaded model file, which does not fit the game's stage area */

static int has_ext(const char *name, const char *ext) {
    size_t n = strlen(name), e = strlen(ext);
    return n > e && SDL_strcasecmp(name + n - e, ext) == 0;
}

static unsigned twiddle(unsigned x, unsigned y) {
    unsigned result = 0;
    for (int bit = 0; bit < 8; bit++) result |= ((y >> bit) & 1) << (2 * bit) | ((x >> bit) & 1) << (2 * bit + 1);
    return result;
}

static void file_names(int stage, int alt, char pol[16], char tex[16]) {
    snprintf(pol, 16, "STG%02XPOL.BIN", stage);
    snprintf(tex, 16, alt ? "STGE%XTEX.BIN" : "STG%02XTEX.BIN", stage);
}

/* The disc stages' files: an image's, or with disc NULL those setup copied into the data folder (dc_vfs.h) */
static long cvs_size(DC_OTHER *disc, const char *name) {
    return disc ? dc_other_size(disc, name) : vfs_size(VFS_CVS2, name);
}

static long cvs_read(DC_OTHER *disc, const char *name, void *buf, long max) {
    char path[1440];
    if (disc) return dc_other_read(disc, name, buf, max);
    long size = vfs_size(VFS_CVS2, name);
    if (size < 0 || size > max || !vfs_path(VFS_CVS2, name, path, sizeof path)) return -1;
    SDL_IOStream *io = SDL_IOFromFile(path, "rb");
    if (!io) return -1;
    if (SDL_ReadIO(io, buf, (size_t)size) != (size_t)size) size = -1;
    SDL_CloseIO(io);
    return size;
}

/* 1 when the source has this stage's two files; *alt when the textures are the STGE ones */
static int has_stage(DC_OTHER *disc, int stage, int *alt) {
    const CvsStage *s = &cvs[stage];
    char pol[16], tex[16];
    file_names(stage, 0, pol, tex);
    if (cvs_size(disc, pol) != (long)s->pol) return 0;
    *alt = 0;
    if (cvs_size(disc, tex) == (long)s->tex) return 1;
    file_names(stage, *alt = 1, pol, tex);
    return s->alt && cvs_size(disc, tex) == (long)s->alt;
}

/* The stage's thumbnail texture (twiddled and bottom-up), at 128 x 128 over the picker's own blue. */
static int stage_art(DC_OTHER *disc, int stage, int alt, uint32_t *art) {
    const CvsStage *s = &cvs[stage];
    uint32_t side = s->thumb_side, step = side / 128, words = s->thumb_at + side * side, size = alt ? s->alt : s->tex;
    uint16_t *texture = SDL_malloc((size_t)words * 2);
    unsigned char *packed = SDL_malloc(size);
    char pol[16], tex[16];
    file_names(stage, alt, pol, tex);
    int ok = texture && packed && cvs_read(disc, tex, packed, size) == (long)size &&
             stage_pack_unpack(packed, size, texture, words, 1) == (long)words;
    for (int y = 0; ok && y < 128; y++) for (int x = 0; x < 128; x++) {
        unsigned r = 0, g = 0, b = 0, a = 0;
        for (uint32_t k = 0; k < step * step; k++) {
            unsigned c = texture[s->thumb_at + twiddle(step * x + k % step, side - 1 - (step * y + k / step))];
            unsigned cr, cg, cb, ca = 255;
            if (s->thumb_type == 0x101) cr = (c >> 11) * 255 / 31, cg = (c >> 5 & 63) * 255 / 63, cb = (c & 31) * 255 / 31;
            else if (s->thumb_type == 0x100) {
                cr = (c >> 10 & 31) * 255 / 31, cg = (c >> 5 & 31) * 255 / 31, cb = (c & 31) * 255 / 31;
                ca = c >> 15 ? 255 : 0;
            } else cr = (c >> 8 & 15) * 17, cg = (c >> 4 & 15) * 17, cb = (c & 15) * 17, ca = (c >> 12) * 17;
            r += cr * ca, g += cg * ca, b += cb * ca, a += ca;
        }
        unsigned all = step * step * 255, under = all - a;
        art[y * 128 + x] = 0xff000000 | (r + under * 0x14) / all << 16 | (g + under * 0x27) / all << 8 |
                           (b + under * 0x46) / all;
    }
    SDL_free(texture);
    SDL_free(packed);
    return ok;
}

/* every offered stage the source holds becomes a pack of its own; one already found elsewhere is not added again.
   path: the image's, "" the data folder's (disc NULL) */
static int scan_source(DC_OTHER *disc, const char *path) {
    uint32_t art[128 * 128];
    int added = 0;
#ifdef MVC2_STAGE_DEBUG
    /* MVC2_STAGE_ONLY=n: only the n-th stage is offered (1 Aomori), for a test build of a single stage */
    const char *only_env = getenv("MVC2_STAGE_ONLY");
    int only = only_env ? atoi(only_env) : 0;
#endif
    for (int i = 0; i < CVS_STAGES && count < STAGE_MOD_LIMIT; i++) {
        int alt = 0;
#ifdef MVC2_STAGE_DEBUG
        if (only && i + 1 != only) continue;
#endif
        if (!cvs[i].integrated || host_stage_find(i + 1) || !has_stage(disc, i, &alt) || !stage_art(disc, i, alt, art)) continue;
        StagePack *pack = &packs[count];
        if (path != pack->dir && snprintf(pack->dir, sizeof pack->dir, "%s", path) >= (int)sizeof pack->dir) break;
        pack->disc = i + 1;
        pack->alt = alt;
        preview(pack, cvs[i].name, art);
        host_log("stages: found %s in %s", cvs[i].name, *path ? path : "the data folder");
        count++;
        added++;
    }
    return added;
}

static int scan_disc(const char *path) {
    if (sizeof(void *) != 4 || count >= STAGE_MOD_LIMIT || !(has_ext(path, ".chd") || has_ext(path, ".gdi") || has_ext(path, ".cue"))) return 0;
    Uint64 start = SDL_GetTicks();
    DC_OTHER *disc = dc_other_open(path);
    int added = disc ? scan_source(disc, path) : 0;
    dc_other_close(disc);
    if (added) host_log("stages: %d from %s (%u ms)", added, path, (unsigned)(SDL_GetTicks() - start));
    return added;
}

/* a disc image in a folder of mods/stages, which is no pack of the STGXX kind */
static void scan_folder_discs(const char *dir) {
    int n = 0;
    char **names = SDL_GlobDirectory(dir, "*", 0, &n);
    if (!names) return;
    qsort(names, n, sizeof *names, by_name);
    for (int i = 0; i < n; i++) {
        char path[1440];
        if (*names[i] != '.' && snprintf(path, sizeof path, "%s/%s", dir, names[i]) < (int)sizeof path) scan_disc(path);
    }
    SDL_free(names);
}

static void scan(const char *root) {
    int n = 0;
    count = 0;
    if (net_blocks()) return;      /* a session has no external stage: nothing is read, nothing is copied */
    /* the stages setup copied from the player's disc come first: no image is needed for them */
    if (sizeof(void *) == 4 && vfs_ready(VFS_CVS2, 0)) scan_source(NULL, "");

    /* MVC2_STAGE_DISC=FILE: a Capcom vs. SNK 2 image kept elsewhere than mods/stages (a test build on a folder that
       cannot hold a link to it). The folder is still scanned. */
    const char *elsewhere = getenv("MVC2_STAGE_DISC");
    char **names = root && *root ? SDL_GlobDirectory(root, "*", 0, &n) : NULL;
    if (!names) {
        if (elsewhere && *elsewhere) scan_disc(elsewhere);
        return;
    }
    qsort(names, n, sizeof *names, by_name);
    for (int i = 0; i < n && count < STAGE_MOD_LIMIT; i++) {
        StagePack *pack = &packs[count];
        SDL_PathInfo info;
        pack->disc = 0;
        if (*names[i] == '.' || snprintf(pack->dir, sizeof pack->dir, "%s/%s", root, names[i]) >= (int)sizeof pack->dir ||
            !SDL_GetPathInfo(pack->dir, &info)) continue;
        if (info.type == SDL_PATHTYPE_FILE) {
            scan_disc(pack->dir);
            continue;
        }
        if (info.type != SDL_PATHTYPE_DIRECTORY) continue;
        if (!read_pair(pack->dir, NULL, NULL)) {
            char dir[1400];
            snprintf(dir, sizeof dir, "%s", pack->dir);
            int before = count;
            scan_folder_discs(dir);
            if (count == before) host_log("stages: skipping incomplete or unsupported pack %s", names[i]);
            continue;
        }
        preview(pack, names[i], NULL);
        host_log("stages: found %s", names[i]);
        count++;
    }
    SDL_free(names);
    if (elsewhere && *elsewhere && count < STAGE_MOD_LIMIT) scan_disc(elsewhere);
}

int host_stage_count(void) { return net_blocks() ? 0 : count; }

/* the id of the first stage of a disc kind (1: Aomori), 0 if there is none */
int host_stage_find(int kind) {
    for (int i = 0; !net_blocks() && i < count; i++) {
        if (packs[i].disc == kind) return i + 1;
    }
    return 0;
}

int host_stage_mod_kind(int id) {
    return !net_blocks() && id > 0 && id <= count ? packs[id - 1].disc : 0;
}

const char *host_stage_mod_name(int id) {
    return !net_blocks() && id > 0 && id <= count ? packs[id - 1].name : NULL;
}

int host_stage_draw(int n) {
    for (int id = 1; n >= 0 && id <= host_stage_count(); id++) {
        if (host_stage_mod_kind(id) != STAGE_KIND_CVS2_TRAINING && n-- == 0) return id;
    }
    return 0;
}

int host_stage_draw_count(void) {
    return host_stage_count() - (host_stage_find(STAGE_KIND_CVS2_TRAINING) != 0);
}

void *host_stage_preview(int id) {
    return !net_blocks() && id > 0 && id <= count ? packs[id - 1].preview : NULL;
}

/* a disc stage's model file, already read and checked: its model pointers made native. 0 when it is not one */
static int model_native(const CvsStage *s, unsigned char *pol) {
    uint32_t base = (uint32_t)(uintptr_t)pol;
    /* the game turns an address in the board's window into a host one: a buffer in the window would be moved twice */
    if (base - 0x0c000000u < 0x02000000u || base % 4 || ((uint32_t *)pol)[1] != s->models) return 0;
    uint32_t *file = (uint32_t *)pol, from = file[0] - 16;
    file[0] = base + 16;
    file[2] = base + (file[2] - from);
    for (uint32_t i = 0; i < s->models; i++) file[4 + i] = base + (file[4 + i] - from);
    return 1;
}

/* Two stages' own land (stage_fill.h) takes a tenth of a second to make. It is made here once, on a thread of its own as
   the game starts, long before a fight can: made in a fight's first frame it was a stutter. A load waits for it. */
static SDL_Thread *lands;
static const struct { int kind; void (*make)(const unsigned *file); } land[] = {
    { STAGE_KIND_KINDERDIJK, kinderdijk_prepare }, { STAGE_KIND_NAIROBI, nairobi_prepare },
};

static int lands_make(void *none) {
    (void)none;
    SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_LOW);
    for (int i = 0; i < (int)(sizeof land / sizeof *land); i++) {
        int id = host_stage_find(land[i].kind);
        if (!id) continue;
        const StagePack *p = &packs[id - 1];
        const CvsStage *s = &cvs[p->disc - 1];
        char pol_name[16], tex_name[16];
        file_names(p->disc - 1, p->alt, pol_name, tex_name);
        DC_OTHER *disc = *p->dir ? dc_other_open(p->dir) : NULL;
        unsigned char *pol = SDL_malloc(s->pol);
        if (pol && (disc || !*p->dir) && cvs_size(disc, pol_name) == (long)s->pol &&
            cvs_read(disc, pol_name, pol, s->pol) == (long)s->pol &&
            stage_pack_valid(pol, s->pol, (size_t)s->words * 2) && model_native(s, pol))
            land[i].make((const unsigned *)pol);
        dc_other_close(disc);
        SDL_free(pol);
    }
    return 0;
}

static void lands_wait(void) {
    SDL_WaitThread(lands, NULL);    /* nothing when there is none */
    lands = NULL;
}

void host_stage_scan(const char *root) {
    lands_wait();
    scan(root);
    for (int i = 0; i < (int)(sizeof land / sizeof *land) && !lands; i++) {
        if (host_stage_find(land[i].kind)) lands = SDL_CreateThread(lands_make, "stage lands", NULL);
    }
}

/* The disc stage's files read fresh, so the model's textures are never already set up, checked, and its model
   pointers made native: the file lives in a host buffer outside the board's RAM window. */
static int load_disc(const StagePack *p, void *textures) {
    int stage = p->disc - 1;
    const CvsStage *s = &cvs[stage];
    uint32_t size = p->alt ? s->alt : s->tex;
    char pol_name[16], tex_name[16];
    file_names(stage, p->alt, pol_name, tex_name);
    DC_OTHER *disc = *p->dir ? dc_other_open(p->dir) : NULL;    /* "": the data folder's */
    unsigned char *pol = SDL_malloc(s->pol), *packed = SDL_malloc(size);
    int ok = (disc || !*p->dir) && pol && packed && sizeof(void *) == 4 && s->words * 2 <= TEX_MAX &&
             cvs_size(disc, pol_name) == (long)s->pol && cvs_size(disc, tex_name) == (long)size &&
             cvs_read(disc, pol_name, pol, s->pol) == (long)s->pol &&
             cvs_read(disc, tex_name, packed, size) == (long)size &&
             stage_pack_unpack(packed, size, textures, s->words, 0) == (long)s->words &&
             stage_pack_valid(pol, s->pol, (size_t)s->words * 2);
    ok = ok && model_native(s, pol);
    for (int i = 0; ok && i < (int)(sizeof land / sizeof *land); i++) {
        if (land[i].kind == p->disc) land[i].make((const unsigned *)pol);    /* made already, but if the thread could not */
    }
    dc_other_close(disc);
    SDL_free(packed);
    if (!ok) {
        SDL_free(pol);
        return 0;
    }
    disc_model = pol;
    return 1;
}

static int loaded;    /* the stage the game has in its buffers: 0 none, else its id */

/* Any id outside the packs (0 for a stage of the disc) only lets go of what the last load held. */
int host_stage_load(int id, void *models, void *textures) {
    SDL_free(disc_model);
    disc_model = NULL;
    loaded = 0;
    if (id <= 0 || id > count || net_blocks()) return 0;
    lands_wait();
    const char *dir = packs[id - 1].dir;
    Uint64 start = SDL_GetTicks();
    int ok = packs[id - 1].disc ? load_disc(&packs[id - 1], textures) : read_pair(dir, models, textures);
    host_log("stages: %s %s (%u ms)", ok ? "loaded" : "using Training instead of",
             *dir ? dir : cvs[packs[id - 1].disc - 1].name, (unsigned)(SDL_GetTicks() - start));
    if (ok) loaded = id;
    return ok;
}

int host_stage_kind(void) {
    return loaded && packs[loaded - 1].disc && disc_model ? packs[loaded - 1].disc : 0;
}

void *host_stage_models(void) {
    return host_stage_kind() ? disc_model : NULL;
}

int host_stage_model_count(void) {
    return host_stage_kind() ? (int)cvs[host_stage_kind() - 1].models : 0;
}

/* The stage's sound pack, for the game's side (stage.c): host_ names are the ones gen_host leaves for the port. */
void host_stage_audio(int kind) {
    const char *fx = config_get("stage effects");   /* the SOUND page's STAGE EFFECTS, in force at each stage's start */
    stage_audio_set_se_enabled(!(fx && strcmp(fx, "off") == 0));
    if (kind) stage_audio_se_begin(kind);
    else stage_audio_se_end();
}

void host_stage_warn(const char *what) { host_log("stages: %s", what); }

float host_stage_spread(void) {
#ifdef MVC2_STAGE_DEBUG
    const char *e = getenv("MVC2_AOM_SPREAD");
    float v = e ? (float)atof(e) : 1.0f;
    return v >= 0.5f && v <= 3.0f ? v : 1.0f;
#else
    return 1.0f;
#endif
}
#else
void host_stage_scan(const char *root) { (void)root; }
int host_stage_count(void) { return 0; }
int host_stage_draw_count(void) { return 0; }
int host_stage_draw(int n) { (void)n; return 0; }
int host_stage_find(int kind) { (void)kind; return 0; }
int host_stage_mod_kind(int id) { (void)id; return 0; }
const char *host_stage_mod_name(int id) { (void)id; return NULL; }
void *host_stage_preview(int id) { (void)id; return NULL; }
int host_stage_load(int id, void *models, void *textures) {
    (void)id; (void)models; (void)textures;
    return 0;
}
int host_stage_kind(void) { return 0; }
void *host_stage_models(void) { return NULL; }
int host_stage_model_count(void) { return 0; }
void host_stage_audio(int kind) { (void)kind; }
void host_stage_warn(const char *what) { (void)what; }
float host_stage_spread(void) { return 1.0f; }
#endif
