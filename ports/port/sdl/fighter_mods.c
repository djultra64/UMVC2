/* Local Ultimate roster. Each entry is installed from its own validated
   files before its cell opens. The disc roster and its saves stay fixed. */
#include "fighter_mods.h"
#include "fighter_pack.h"
#include "naomi_host.h"
#include "options_host.h"
#include "dc_vfs.h"
#include "fighter_audio.h"
#include "fighter_art.h"
#include "stage_audio.h"
#include <stdlib.h>
#include <string.h>

#if defined(MVC2_SDL3) && defined(MVC2_DC)
#include <SDL3/SDL.h>
#include "port_session.h"

#define FIGHTER(key) extern const FighterDef key##_fighter;
#include "fighter_catalog.inc"
#undef FIGHTER
static const FighterDef* const catalog[] = {
#define FIGHTER(key) &key##_fighter,
#include "fighter_catalog.inc"
#undef FIGHTER
};
static FighterRoster roster;
static unsigned ready, visible;
typedef struct {
    char disc[1400];
    uint8_t* image;
    size_t size;
} Source;
static Source sources[FIGHTER_EXTRA_CAPACITY];
/* One allocation covers every order, duplicate and mirror match. */
static uint8_t (*copies)[FIGHTER_IMAGE_MAX];

const FighterDef* host_fighter_def(int id) { return fighter_find(&roster, id); }

static int has_ext(const char* name, const char* ext) {
    size_t n = strlen(name), e = strlen(ext);
    return n > e && SDL_strcasecmp(name + n - e, ext) == 0;
}

static int by_name(const void* a, const void* b) {
    return strcmp(*(const char* const*)a, *(const char* const*)b);
}

/* Prefer extracted files to a mounted image. Each entry remembers its own
   disc so one missing character never hides a different, complete one. */
static DC_OTHER* open_disc(int id) {
    if (!fighter_extra(id)) return NULL;
    const char* disc = sources[id - FIGHTER_FIRST].disc;
    return disc[0] ? dc_other_open(disc) : NULL;
}

static long file_size_in(DC_OTHER* d, const char* name) {
    long s;
    if (getenv("MVC2_CVS2_FILES")) {
        return stage_audio_vfs_size("cvs2", name);
    }
    s = vfs_size(VFS_CVS2, name);
    return s >= 0 || !d ? s : dc_other_size(d, name);
}

static long file_read_in(DC_OTHER* d, const char* name, void* buf, long max) {
    char path[1500];
    long size = file_size_in(d, name), got = -1;
    if (size < 0 || size > max) {
        return -1;
    }
    if (getenv("MVC2_CVS2_FILES")) {
        return stage_audio_vfs_read("cvs2", name, buf, max);
    }
    if (vfs_size(VFS_CVS2, name) >= 0) {
        FILE* f = vfs_path(VFS_CVS2, name, path, sizeof path) ? fopen(path, "rb") : NULL;
        if (f) {
            got = fread(buf, 1, (size_t)size, f) == (size_t)size ? size : -1;
            fclose(f);
        }
        return got;
    }
    return d && dc_other_read(d, name, buf, max) == size ? size : -1;
}

long host_fighter_file_size(int id, const char* name) {
    DC_OTHER* d = open_disc(id);
    long s = file_size_in(d, name);
    dc_other_close(d);
    return s;
}

long host_fighter_file_read(int id, const char* name, void* buf, long max) {
    DC_OTHER* d = open_disc(id);
    long s = file_read_in(d, name, buf, max);
    dc_other_close(d);
    return s;
}

static int files_ok(const FighterDef* def, DC_OTHER* disc) {
    for (int i = 0; i < 3; ++i) {
        const FighterFile* file = &def->files[i];
        long size = disc ? dc_other_size(disc, file->name) : file_size_in(NULL, file->name);
        if (size != file->size) return 0;
    }
    return 1;
}

static void scan_disc(const FighterDef* def, Source* src, const char* path) {
    DC_OTHER* d;
    int ok;
    if (!(has_ext(path, ".chd") || has_ext(path, ".gdi") || has_ext(path, ".cue"))) return;
    d = dc_other_open(path);
    ok = d && files_ok(def, d);
    dc_other_close(d);
    if (ok && strlen(path) < sizeof src->disc) memcpy(src->disc, path, strlen(path) + 1);
}

static void scan_dir(const FighterDef* def, Source* src, const char* dir, int depth) {
    int n = 0;
    char** names = dir && *dir ? SDL_GlobDirectory(dir, "*", 0, &n) : NULL;
    if (!names) {
        return;
    }
    qsort(names, n, sizeof *names, by_name);
    for (int i = 0; i < n && !src->disc[0]; i++) {
        char path[1440];
        SDL_PathInfo info;
        if (*names[i] == '.' || snprintf(path, sizeof path, "%s/%s", dir, names[i]) >= (int)sizeof path ||
            !SDL_GetPathInfo(path, &info)) {
            continue;
        }
        if (info.type == SDL_PATHTYPE_FILE) {
            scan_disc(def, src, path);
        } else if (info.type == SDL_PATHTYPE_DIRECTORY && depth < 1) {
            scan_dir(def, src, path, depth + 1);
        }
    }
    SDL_free(names);
}

static uint8_t* read_file(DC_OTHER* d, const char* name, long size) {
    uint8_t* b = malloc((size_t)size);
    if (b && file_read_in(d, name, b, size) != size) {
        free(b);
        b = NULL;
    }
    return b;
}

static int build(const FighterDef* def, Source* src) {
    const FighterFile* inputs = def->files;
    DC_OTHER* disc = open_disc(def->id);
    FighterStats st = {0};
    char err[200] = "incomplete data";
    uint8_t* out = malloc(FIGHTER_IMAGE_MAX);
    FighterSrc s = {
        read_file(disc, inputs[0].name, inputs[0].size), (size_t)inputs[0].size,
        read_file(disc, inputs[1].name, inputs[1].size), (size_t)inputs[1].size,
        read_file(disc, inputs[2].name, inputs[2].size), (size_t)inputs[2].size
    };
    if (out && s.pak && s.tbl && s.hit &&
        def->build(&s, out, FIGHTER_IMAGE_MAX, &st, err, sizeof err) == 0 &&
        st.size && st.size <= FIGHTER_IMAGE_MAX) {
        host_log("fighters: %s built, %zu bytes, %d sprites, %d boxes, %d frames", def->key, st.size,
                 st.sprites, st.boxes, st.frames);
        src->image = out;
        src->size = st.size;
    } else {
        host_log("fighters: hiding %s (%s)", def->key, err);
        free(out);
    }
    free((void*)s.pak);
    free((void*)s.tbl);
    free((void*)s.hit);
    dc_other_close(disc);
    return src->image != NULL;
}

void host_fighter_scan(const char* stages_dir, const char* fighters_dir) {
    ready = visible = 0;
    for (int i = 0; i < FIGHTER_EXTRA_CAPACITY; ++i) {
        const FighterDef* old = roster.by_slot[i];
        if (old && old->art && old->art->release) old->art->release(old->id);
        free(sources[i].image);
    }
    memset(&roster, 0, sizeof roster);
    memset(sources, 0, sizeof sources);
    if (sizeof(void*) != 4) return;
    for (size_t i = 0; i < sizeof catalog / sizeof catalog[0]; ++i) {
        const FighterDef* def = catalog[i];
        if (!def || !def->art || !def->art->picture || !def->art->tile || !def->art->face || !def->art->name ||
            !def->art->small || !def->art->win || !def->art->icon || !fighter_register(&roster, def)) {
            host_log("fighters: invalid catalog entry %zu", i);
            continue;
        }
        Source* src = &sources[def->id - FIGHTER_FIRST];
        int extracted = files_ok(def, NULL);
        if (!extracted || (def->sound && file_size_in(NULL, def->sound->file) < 0) ||
            (def->face_file && file_size_in(NULL, def->face_file) < 0)) {
            scan_dir(def, src, fighters_dir, 0);
            if (!src->disc[0]) scan_dir(def, src, stages_dir, 0);
        }
        if (!extracted && !src->disc[0]) continue;
        if (build(def, src)) ready |= fighter_bit(def->id);
    }
    if (ready && !copies) copies = malloc(FIGHTER_WORKS * sizeof *copies);
    if (ready && !copies) {
        ready = 0;
        host_log("fighters: no memory for player data");
    }
}

void host_fighter_prepare_art(void) {
    for (int id = FIGHTER_FIRST; id < FIGHTER_END; ++id) {
        if (!(ready & fighter_bit(id))) continue;
        const FighterPictures* art = host_fighter_def(id)->art;
        if (art->begin) art->begin(id);
    }
}

static unsigned complete(unsigned candidates) {
    for (int id = FIGHTER_FIRST; id < FIGHTER_END; ++id) {
        if (!(candidates & fighter_bit(id))) continue;
        if (!host_fighter_def(id)->art->picture(id)) {
            candidates &= ~fighter_bit(id);
            host_log("fighters: hiding %s (incomplete pictures)", host_fighter_def(id)->key);
        }
    }
    return candidates;
}

unsigned host_fighter_available(void) {
    return complete(ready & roster.registered);
}

/* Local Ultimate only. The Arcade boss temporarily suspends combat
   modifiers, so eligibility is tied to the session, not ultimate_active. */
void host_fighter_select(int local, unsigned unlocked) {
    visible = complete(fighter_enabled(&roster, ready & unlocked, local && host_opt_on(),
                                       session_rules() == RULE_ULTIMATE));
}

unsigned host_fighter_cells(void) {
    return session_rules() == RULE_ULTIMATE && host_opt_on() ? visible : 0;
}

int host_fighter_pick(int work, int current) {
    return fighter_override(&roster, host_fighter_cells(), getenv("MVC2_FIGHTER"), work, current);
}

int host_fighter_work(int work) {
    if ((unsigned)work >= FIGHTER_WORKS) return 0;
    int id = host_fighter_id(work);
    return fighter_extra(id) && (host_fighter_cells() & fighter_bit(id));
}

unsigned char* host_fighter_data(int work) {
    if (!host_fighter_work(work)) return NULL;
    const Source* src = &sources[host_fighter_id(work) - FIGHTER_FIRST];
    memcpy(copies[work], src->image, src->size);
    return copies[work];
}

int host_fighter_owns(const void* p) {
    return copies && (uintptr_t)p - (uintptr_t)copies < FIGHTER_WORKS * sizeof *copies;
}

const FighterDef* host_fighter_source(const void* p) {
    if (!host_fighter_owns(p)) return NULL;
    int work = (int)(((uintptr_t)p - (uintptr_t)copies) / sizeof *copies);
    return host_fighter_def(host_fighter_id(work));
}
#else
long host_fighter_file_size(int id, const char* name) { (void)id; (void)name; return -1; }
long host_fighter_file_read(int id, const char* name, void* buf, long max) { (void)id; (void)name; (void)buf; (void)max; return -1; }
void host_fighter_scan(const char* stages_dir, const char* fighters_dir) { (void)stages_dir; (void)fighters_dir; }
void host_fighter_prepare_art(void) {}
unsigned host_fighter_available(void) { return 0; }
void host_fighter_select(int local, unsigned unlocked) { (void)local; (void)unlocked; }
unsigned host_fighter_cells(void) { return 0; }
int host_fighter_pick(int work, int current) { (void)work; return current; }
const FighterDef* host_fighter_def(int id) { (void)id; return NULL; }
int host_fighter_work(int work) { (void)work; return 0; }
unsigned char* host_fighter_data(int work) { (void)work; return NULL; }
int host_fighter_owns(const void* p) { (void)p; return 0; }
const FighterDef* host_fighter_source(const void* p) { (void)p; return NULL; }
#endif
