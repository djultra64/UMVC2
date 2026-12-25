/* Local music. The worker owns the catalog, files and decoders. Only PCM and commands cross threads. */
#define _FILE_OFFSET_BITS 64
#include "stage_music.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <math.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "naomi_host.h"
#include "stage_audio.h"

/* Unmodified dr_libs from https://github.com/mackron/dr_libs/tree/dfbebc36e7a17a0f9511798c1bd77d96f0e74413.
   Keep private linkage, especially for dr_flac, which libchdr also builds with its own options. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#define DRFLAC_API static
#define DR_FLAC_NO_STDIO
#define DR_FLAC_NO_OGG
#define DR_FLAC_IMPLEMENTATION
#include "../ext/dr_libs/dr_flac.h"
#define DRWAV_API static
#define DRWAV_PRIVATE static
#define DR_WAV_NO_STDIO
#define DR_WAV_IMPLEMENTATION
#include "../ext/dr_libs/dr_wav.h"
#define DRMP3_API static
#define DR_MP3_NO_STDIO
#define DR_MP3_ONLY_MP3
#define DR_MP3_IMPLEMENTATION
#include "../ext/dr_libs/dr_mp3.h"
#pragma GCC diagnostic pop

/* ADX is not a local format: it is the CvS2 disc's own track of a stage, the last source tried for its slot. */
enum { FLAC, WAV, MP3, MUSIC_FORMATS, ADX = MUSIC_FORMATS };
_Static_assert((int)MUSIC_FORMATS == (int)STAGE_MUSIC_FORMATS, "Expose each local file format in options");
enum { MUSIC_ROOT, STAGE_ROOT, MUSIC_DIRECTORIES };
enum { OUTPUT_RATE = 44100, SOURCE_FRAMES = 1024, PACKET_FRAMES = 512, PACKETS = 16 };
enum { COMMAND_MASK = 63, COMMAND_QUIT = 63, COMMAND_STEP = 64 };

_Static_assert((int)STAGE_MUSIC_TARGETS < (int)COMMAND_QUIT, "Music targets must fit in a command");
_Static_assert(ATOMIC_INT_LOCK_FREE == 2 && ATOMIC_BOOL_LOCK_FREE == 2, "Music queue must not lock in the mixer");
_Static_assert((int)STAGE_MUSIC_TARGETS - (int)STAGE_MUSIC_CVS2 == (int)STAGE_AUDIO_MUSIC, "One target a CvS2 slot");

static const char* const track_names[STAGE_MUSIC_TARGETS] = {
    "airship", "desert", "factory", "carnival", "swamp", "cave", "clock_tower", "river", "abyss_1",
    "airship_alt", "desert_alt", "training", "carnival_alt", "swamp_alt", "cave_alt", "clock_tower_alt",
    "river_alt", "abyss_2", "abyss_3", "title_screen", "main_menu", "character_select", "results", "ranking", "credits",
    /* in stage_audio_music_stem's order */
    "aomori", "shanghai", "nairobi", "kinderdijk", "london", "barentsburg",
    "new_york", "osaka", "osaka_storm", "burning_city", "training_grid", "burning_city_alt"
};
/* Zero means there is no base fallback. Other values store the base ID plus one. */
static const unsigned variant_base[STAGE_MUSIC_TARGETS] = {
    [9] = 1, [10] = 2, [12] = 4, [13] = 5, [14] = 6, [15] = 7, [16] = 8,
    [STAGE_MUSIC_CVS2 + 11] = STAGE_MUSIC_CVS2 + 9 + 1     /* burning_city_alt uses burning_city */
};
static const char* const extensions[MUSIC_FORMATS] = { "flac", "wav", "mp3" };

const char* stage_music_stem(int target) {
    return (unsigned)target < STAGE_MUSIC_TARGETS ? track_names[target] : NULL;
}

const char* stage_music_extension(int format) {
    return (unsigned)format < MUSIC_FORMATS ? extensions[format] : NULL;
}

typedef struct {
    char name[32];
    unsigned preference;
    bool played;
    bool failed;
    int gain;       /* Q15, only the CvS2 disc has a mastering correction */
} MusicFile;

typedef struct {
    DIR* roots[MUSIC_DIRECTORIES];
    MusicFile files[STAGE_MUSIC_TARGETS][MUSIC_FORMATS];
    MusicFile disc[STAGE_AUDIO_MUSIC];     /* named when the CvS2 disc has that slot's ADX */
} MusicCatalog;

typedef struct {
    unsigned command;
    bool local;
    int16_t pcm[PACKET_FRAMES * 2];
} MusicPacket;

static struct {
    pthread_t thread;
    sem_t wake;
    atomic_bool wake_pending;
    atomic_uint command;
    atomic_bool candidates[STAGE_MUSIC_TARGETS];
    /* The worker publishes complete packets. The consumer releases slots after reading or flushing. */
    atomic_uint written, consumed;
    MusicPacket packets[PACKETS];
    unsigned read_offset;
    char directory[PATH_MAX];
    bool started;
} music;

static bool requested(unsigned command) {
    return atomic_load_explicit(&music.command, memory_order_acquire) == command;
}

/* Coalesce wakeups. The worker checks the command and queue again after taking a wakeup. */
static void wake_worker(void) {
    if (!atomic_exchange_explicit(&music.wake_pending, true, memory_order_acq_rel)) {
        sem_post(&music.wake);
    }
}

static void wait_for_work(void) {
    while (sem_wait(&music.wake) != 0 && errno == EINTR) {
    }
    atomic_exchange_explicit(&music.wake_pending, false, memory_order_acq_rel);
}

static bool ascii_equal(const char* name, size_t len, const char* lower) {
    if (strlen(lower) != len) {
        return false;
    }
    for (size_t i = 0; i < len; ++i) {
        char c = name[i];
        if (c >= 'A' && c <= 'Z') {
            c += 'a' - 'A';
        }
        if (c != lower[i]) {
            return false;
        }
    }
    return true;
}

static void catalog_scan(MusicCatalog* catalog, unsigned root, int begin, int end) {
    DIR* dir = catalog->roots[root];
    if (dir == NULL) {
        return;
    }
    struct dirent* entry;
    while ((entry = readdir(dir)) != NULL) {
        if ((atomic_load_explicit(&music.command, memory_order_acquire) & COMMAND_MASK) == COMMAND_QUIT) {
            return;
        }
        const char* name = entry->d_name;
        const char* dot = strrchr(name, '.');
        if (dot == NULL) {
            continue;
        }
        int format = 0;
        while (format < MUSIC_FORMATS && !ascii_equal(dot + 1, strlen(dot + 1), extensions[format])) {
            ++format;
        }
        if (format == MUSIC_FORMATS) {
            continue;
        }
        for (int target = begin; target < end; ++target) {
            const char* stem = track_names[target];
            bool current = ascii_equal(name, dot - name, stem);
            if (!current) {
                if (target < STAGE_MUSIC_CVS2) continue;
                stem = stage_audio_music_stem(target - STAGE_MUSIC_CVS2);
                if (!stem || !ascii_equal(name, dot - name, stem)) continue;
            }
            MusicFile* file = &catalog->files[target][format];
            /* In one format prefer today's name, then exact lowercase, then byte order.
               Older installations may still have the original prefixed files. */
            char lowercase[sizeof file->name];
            snprintf(lowercase, sizeof lowercase, "%s.%s", stem, extensions[format]);
            unsigned preference = 2 * current + (strcmp(name, lowercase) == 0);
            if (file->name[0] && (file->preference > preference ||
                (file->preference == preference && strcmp(name, file->name) >= 0))) {
                break;
            }
            struct stat st;
            if (fstatat(dirfd(dir), name, &st, 0) == 0 && S_ISREG(st.st_mode)) {
                memcpy(file->name, name, strlen(lowercase) + 1);
                file->preference = preference;
            }
            break;
        }
    }
}

/* The mixer only needs to know whether to hold back the disc during a
   short read. The worker owns the full catalog, including failed tracks. */
static bool usable(const MusicFile *file) {
    return *file->name && !file->failed;
}

static void publish_candidates(const MusicCatalog *catalog) {
    bool has[STAGE_MUSIC_TARGETS];
    for (int i = 0; i < STAGE_MUSIC_TARGETS; ++i) {
        has[i] = i >= STAGE_MUSIC_CVS2 && usable(&catalog->disc[i - STAGE_MUSIC_CVS2]);
        for (int format = 0; format < MUSIC_FORMATS; ++format)
            if (usable(&catalog->files[i][format])) has[i] = true;
    }
    for (int i = 0; i < STAGE_MUSIC_TARGETS; ++i) {
        bool any = has[i] || (variant_base[i] && has[variant_base[i] - 1]);
        atomic_store_explicit(&music.candidates[i], any, memory_order_release);
    }
}

static void catalog_open(MusicCatalog* catalog) {
    for (int slot = 0; slot < STAGE_AUDIO_MUSIC; ++slot)
        if (stage_audio_music_present(slot))
            snprintf(catalog->disc[slot].name, sizeof catalog->disc[slot].name, "%s", stage_audio_music_file(slot));
    catalog->roots[MUSIC_ROOT] = opendir(music.directory);
    if (catalog->roots[MUSIC_ROOT] == NULL) {
        return;
    }
    int fd = openat(dirfd(catalog->roots[MUSIC_ROOT]), "stages", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (fd >= 0) {
        catalog->roots[STAGE_ROOT] = fdopendir(fd);
        if (catalog->roots[STAGE_ROOT] == NULL) {
            close(fd);
        }
    }
    catalog_scan(catalog, MUSIC_ROOT, STAGE_MUSIC_TITLE, STAGE_MUSIC_CVS2);
    if (catalog->roots[STAGE_ROOT] == NULL) return;
    catalog_scan(catalog, STAGE_ROOT, 0, STAGE_MUSIC_TITLE);
    rewinddir(catalog->roots[STAGE_ROOT]);
    catalog_scan(catalog, STAGE_ROOT, STAGE_MUSIC_CVS2, STAGE_MUSIC_TARGETS);
}

typedef struct {
    FILE* stream;
    off_t file_size;
    unsigned command;
    int format;
    bool initialized;
    bool read_failed;
    union {
        drflac* flac;
        drwav wav;
        drmp3 mp3;
        StageAdx* adx;
    } codec;
    uint64_t total, decoded;
    unsigned channels, rate;
    int16_t samples[SOURCE_FRAMES * 2];
    unsigned count, cursor;
    unsigned phase;
    int16_t current[2], next[2];
    bool primed;
    bool whole_track;
    bool last_sample;
} MusicDecoder;

/* The decoders normally allocate at most their parsing state and a frame buffer. Bound a bad
   stream's requested allocations too, including dr_mp3's search for the next valid frame. */
#define MAX_DECODER_ALLOC (4u * 1024u * 1024u)

static void* decoder_malloc(size_t size, void* user) {
    (void)user;
    return size <= MAX_DECODER_ALLOC ? malloc(size) : NULL;
}

static void* decoder_realloc(void* ptr, size_t size, void* user) {
    (void)user;
    return size <= MAX_DECODER_ALLOC ? realloc(ptr, size) : NULL;
}

static void decoder_free(void* ptr, void* user) {
    (void)user;
    free(ptr);
}

static size_t file_read(void* user, void* out, size_t count) {
    MusicDecoder* decoder = user;
    if (!requested(decoder->command)) {
        return 0;
    }
    size_t read = fread(out, 1, count, decoder->stream);
    if (read != count && (ferror(decoder->stream) || ftello(decoder->stream) < decoder->file_size)) {
        decoder->read_failed = true;
    }
    return read;
}

static bool file_seek(MusicDecoder* decoder, int offset, int origin) {
    return requested(decoder->command) && fseeko(decoder->stream, offset, origin) == 0;
}

static drflac_bool32 flac_seek(void* user, int offset, drflac_seek_origin origin) {
    return file_seek(user, offset, origin == DRFLAC_SEEK_SET ? SEEK_SET : origin == DRFLAC_SEEK_CUR ? SEEK_CUR : SEEK_END);
}

static drwav_bool32 wav_seek(void* user, int offset, drwav_seek_origin origin) {
    return file_seek(user, offset, origin == DRWAV_SEEK_SET ? SEEK_SET : origin == DRWAV_SEEK_CUR ? SEEK_CUR : SEEK_END);
}

static drmp3_bool32 mp3_seek(void* user, int offset, drmp3_seek_origin origin) {
    return file_seek(user, offset, origin == DRMP3_SEEK_SET ? SEEK_SET : origin == DRMP3_SEEK_CUR ? SEEK_CUR : SEEK_END);
}

static drmp3_bool32 mp3_tell(void* user, drmp3_int64* pos) {
    MusicDecoder* decoder = user;
    *pos = ftello(decoder->stream);
    return *pos >= 0;
}

static void decoder_close(MusicDecoder* decoder) {
    if (decoder->format == ADX && decoder->initialized) {
        stage_adx_close(decoder->codec.adx);      /* held in memory, no stream */
        decoder->initialized = false;
        return;
    }
    if (decoder->stream == NULL) {
        return;
    }
    if (decoder->initialized) {
        switch (decoder->format) {
        case FLAC: drflac_close(decoder->codec.flac); break;
        case WAV: drwav_uninit(&decoder->codec.wav); break;
        case MP3: drmp3_uninit(&decoder->codec.mp3); break;
        }
    }
    fclose(decoder->stream);
    decoder->stream = NULL;
}

static const char* decoder_open(MusicDecoder* decoder, unsigned command, int directory, const char* name, int format) {
    memset(decoder, 0, sizeof *decoder);
    decoder->command = command;
    decoder->format = format;
    /* Check again after opening. A mod replaced with a FIFO must never park the worker. */
    struct stat st;
    int fd = openat(directory, name, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) {
        return "could not open file";
    }
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || (decoder->stream = fdopen(fd, "rb")) == NULL) {
        close(fd);
        return "could not read file";
    }
    if (st.st_size == 0) {
        return "empty file";
    }
    decoder->file_size = st.st_size;
    switch (format) {
    case FLAC: {
        const drflac_allocation_callbacks alloc = { NULL, decoder_malloc, decoder_realloc, decoder_free };
        drflac* flac = drflac_open(file_read, flac_seek, NULL, decoder, &alloc);
        if (flac == NULL) {
            return "invalid FLAC";
        }
        decoder->codec.flac = flac;
        decoder->initialized = true;
        decoder->total = flac->totalPCMFrameCount;
        decoder->channels = flac->channels;
        decoder->rate = flac->sampleRate;
        break;
    }
    case WAV: {
        const drwav_allocation_callbacks alloc = { NULL, decoder_malloc, decoder_realloc, decoder_free };
        drwav* wav = &decoder->codec.wav;
        /* Sequential init keeps the declared size so a truncated WAV is not treated as a short loop. */
        if (!drwav_init_ex(wav, file_read, wav_seek, NULL, NULL, decoder, NULL, DRWAV_SEQUENTIAL, &alloc)) {
            return "invalid WAV";
        }
        decoder->initialized = true;
        bool pcm = wav->translatedFormatTag == DR_WAVE_FORMAT_PCM &&
                   (wav->bitsPerSample == 8 || wav->bitsPerSample == 16 ||
                    wav->bitsPerSample == 24 || wav->bitsPerSample == 32);
        bool floating = wav->translatedFormatTag == DR_WAVE_FORMAT_IEEE_FLOAT &&
                        (wav->bitsPerSample == 32 || wav->bitsPerSample == 64);
        if (wav->container == drwav_container_aiff || (!pcm && !floating) ||
            wav->fmt.blockAlign != wav->channels * (wav->bitsPerSample / 8)) {
            return "unsupported WAV format";
        }
        if (wav->dataChunkDataPos > (uint64_t)st.st_size ||
            wav->dataChunkDataSize > (uint64_t)st.st_size - wav->dataChunkDataPos) {
            return "truncated WAV data";
        }
        if (wav->totalPCMFrameCount == 0) {
            return "empty WAV data";
        }
        decoder->total = wav->totalPCMFrameCount;
        decoder->channels = wav->channels;
        decoder->rate = wav->sampleRate;
        break;
    }
    case MP3: {
        const drmp3_allocation_callbacks alloc = { NULL, decoder_malloc, decoder_realloc, decoder_free };
        drmp3* mp3 = &decoder->codec.mp3;
        if (!drmp3_init(mp3, file_read, mp3_seek, mp3_tell, NULL, decoder, &alloc)) {
            return "invalid MP3";
        }
        decoder->initialized = true;
        /* The decoder already trims gapless delay/padding. Do not scan an untagged file for its length. */
        if (mp3->totalPCMFrameCount != UINT64_MAX) {
            decoder->total = drmp3_get_pcm_frame_count(mp3);
            if (decoder->total == 0) {
                return "empty MP3 data";
            }
        }
        decoder->channels = mp3->channels;
        decoder->rate = mp3->sampleRate;
        break;
    }
    }
    if (decoder->channels < 1 || decoder->channels > 2) {
        return "expected mono or stereo";
    }
    if (decoder->rate == 0 || decoder->rate > 768000) {
        return "unsupported sample rate";
    }
    return decoder->read_failed ? "incomplete file read" : NULL;
}

/* The disc's ADX is read whole and loops inside its own loop points, so its length is never known here. */
static const char* decoder_open_disc(MusicDecoder* decoder, unsigned command, int slot) {
    memset(decoder, 0, sizeof *decoder);
    decoder->command = command;
    decoder->format = ADX;
    decoder->codec.adx = stage_audio_music_open(slot);
    if (decoder->codec.adx == NULL) {
        return "could not read the disc's ADX";
    }
    decoder->initialized = true;
    decoder->channels = stage_adx_channels(decoder->codec.adx);
    decoder->rate = stage_adx_rate(decoder->codec.adx);
    return NULL;
}

static bool decoder_rewind(MusicDecoder* decoder) {
    switch (decoder->format) {
    case FLAC: return drflac_seek_to_pcm_frame(decoder->codec.flac, 0);
    case WAV: return drwav_seek_to_pcm_frame(&decoder->codec.wav, 0);
    case MP3: return drmp3_seek_to_pcm_frame(&decoder->codec.mp3, 0);
    case ADX: stage_adx_rewind(decoder->codec.adx); return true;
    }
    return false;
}

static unsigned decoder_frames(MusicDecoder* decoder, unsigned count) {
    switch (decoder->format) {
    case FLAC: return (unsigned)drflac_read_pcm_frames_s16(decoder->codec.flac, count, decoder->samples);
    case WAV: return (unsigned)drwav_read_pcm_frames_s16(&decoder->codec.wav, count, decoder->samples);
    case MP3: return (unsigned)drmp3_read_pcm_frames_s16(&decoder->codec.mp3, count, decoder->samples);
    case ADX: return (unsigned)stage_adx_read(decoder->codec.adx, decoder->samples, count);
    }
    return 0;
}

static bool decoder_refill(MusicDecoder* decoder) {
    if (!requested(decoder->command)) {
        return false;
    }
    if (decoder->total != 0 && decoder->decoded == decoder->total) {
        if ((decoder->command & COMMAND_MASK) == STAGE_MUSIC_TITLE + 1) {
            decoder->last_sample = true;
            return true;
        }
        if (decoder->whole_track) {
            decoder->cursor = 0;
            return true;
        }
        if (!decoder_rewind(decoder)) {
            return false;
        }
        decoder->decoded = 0;
    }
    unsigned want = SOURCE_FRAMES;
    if (decoder->total != 0 && decoder->total - decoder->decoded < want) {
        want = (unsigned)(decoder->total - decoder->decoded);
    }
    unsigned got = decoder_frames(decoder, want);
    if (decoder->read_failed || (decoder->total != 0 && got != want)) {
        return false;
    }
    if (decoder->total == 0 && got < want) {
        decoder->total = decoder->decoded + got;
        if (got == 0) {
            /* An untagged track may end exactly at a source buffer boundary. */
            return decoder->total != 0 && decoder_refill(decoder);
        }
    }
    decoder->whole_track = decoder->decoded == 0 && decoder->total == got;
    decoder->decoded += got;
    decoder->count = got;
    decoder->cursor = 0;
    return true;
}

static bool decoder_sample(MusicDecoder* decoder, int16_t stereo[2]) {
    if (decoder->cursor == decoder->count && !decoder_refill(decoder)) {
        return false;
    }
    if (decoder->last_sample) {
        /* The resampler still needs a lookahead for the last real sample. */
        stereo[0] = stereo[1] = 0;
        return true;
    }
    const int16_t* src = decoder->samples + decoder->cursor * decoder->channels;
    stereo[0] = src[0];
    stereo[1] = src[decoder->channels - 1];
    ++decoder->cursor;
    return true;
}

static bool decoder_packet(MusicDecoder* decoder, int16_t* out, bool* finished) {
    if (!decoder->primed) {
        if (!decoder_sample(decoder, decoder->current) || !decoder_sample(decoder, decoder->next)) {
            return false;
        }
        decoder->primed = true;
    }
    /* Keep a rational phase across reads and loop boundaries so sample rates do not drift. */
    for (int i = 0; i < PACKET_FRAMES; ++i) {
        int phase = (int)decoder->phase;
        for (int ch = 0; ch < 2; ++ch) {
            out[2 * i + ch] = (int16_t)((decoder->current[ch] * (OUTPUT_RATE - phase) + decoder->next[ch] * phase) / OUTPUT_RATE);
        }
        decoder->phase += decoder->rate;
        while (decoder->phase >= OUTPUT_RATE) {
            decoder->phase -= OUTPUT_RATE;
            if (decoder->last_sample) {
                memset(out + 2 * (i + 1), 0, (PACKET_FRAMES - i - 1) * 2 * sizeof *out);
                *finished = true;
                return true;
            }
            memcpy(decoder->current, decoder->next, sizeof decoder->current);
            if (!decoder_sample(decoder, decoder->next)) {
                return false;
            }
        }
    }
    return true;
}

/* CvS2's twelve tracks in stage_audio_music_stem's order, measured whole: LUFS in tenths. They never change. */
static const int8_t disc_loudness[STAGE_AUDIO_MUSIC] = { -72, -73, -83, -96, -76, -97, -83, -64, -72, -86, -88, -77 };

/* Match just these disc tracks to the original stages at -12 LUFS. User files keep their own level. */
static int disc_gain(int slot) {
    double down = -12.0 - disc_loudness[slot] / 10.0;
    return down < 0 ? (int)(32768.0 * pow(10.0, down / 20.0)) : 32768;
}

static const char* file_open(MusicCatalog* catalog, MusicDecoder* decoder, unsigned command, int id, int format) {
    if (format == ADX) return decoder_open_disc(decoder, command, id - STAGE_MUSIC_CVS2);
    int root = id < STAGE_MUSIC_TITLE || id >= STAGE_MUSIC_CVS2 ? STAGE_ROOT : MUSIC_ROOT;
    return decoder_open(decoder, command, dirfd(catalog->roots[root]), catalog->files[id][format].name, format);
}

/* The order: the target's own files, its base's, then for a CvS2 stage the disc's track and the base's disc track.
   So a replacement always wins over the disc, and cvs2_fire also replaces the fire stage's second track. */
static MusicFile* select_file(MusicCatalog* catalog, MusicDecoder* decoder, unsigned command, int* candidate) {
    int target = (int)(command & COMMAND_MASK) - 1;
    while (*candidate < 2 * MUSIC_FORMATS + 2 && requested(command)) {
        int index = (*candidate)++;
        bool disc = index >= 2 * MUSIC_FORMATS;
        bool own = disc ? index == 2 * MUSIC_FORMATS : index < MUSIC_FORMATS;
        int id = own ? target : (int)variant_base[target] - 1;
        if (id < 0 || (disc && id < STAGE_MUSIC_CVS2)) {
            continue;
        }
        int format = disc ? ADX : index % MUSIC_FORMATS;
        MusicFile* file = disc ? &catalog->disc[id - STAGE_MUSIC_CVS2] : &catalog->files[id][format];
        if (file->name[0] == '\0' || file->failed) {
            continue;
        }
        const char* error = file_open(catalog, decoder, command, id, format);
        if (error == NULL) {
            file->gain = disc ? disc_gain(id - STAGE_MUSIC_CVS2) : 32768;
            return file;
        }
        decoder_close(decoder);
        if (requested(command)) {
            file->failed = true;
            host_log("music: %s: skipping %s (%s)", track_names[target], file->name, error);
        }
    }
    return NULL;
}

static void* music_worker(void* unused) {
    (void)unused;
    MusicCatalog catalog = { 0 };
    MusicDecoder decoder = { 0 };
    MusicFile* file = NULL;
    unsigned command = 0, written = 0;
    int candidate = 0;
    bool playing = false;
    catalog_open(&catalog);
    publish_candidates(&catalog);
    for (;;) {
        unsigned want = atomic_load_explicit(&music.command, memory_order_acquire);
        if (want != command) {
            decoder_close(&decoder);
            file = NULL;
            command = want;
            candidate = 0;
            playing = (command & COMMAND_MASK) != 0;
            if ((command & COMMAND_MASK) == COMMAND_QUIT) {
                break;
            }
        }
        unsigned consumed = atomic_load_explicit(&music.consumed, memory_order_acquire);
        if (!playing || written - consumed == PACKETS) {
            wait_for_work();
            continue;
        }
        if (file == NULL) {
            file = select_file(&catalog, &decoder, command, &candidate);
            if (file == NULL) {
                publish_candidates(&catalog);
                playing = false;
                continue;
            }
        }
        MusicPacket* packet = &music.packets[written % PACKETS];
        bool finished = false;
        bool ok = decoder_packet(&decoder, packet->pcm, &finished);
        if (!requested(command)) {
            continue;
        }
        int target = (int)(command & COMMAND_MASK) - 1;
        if (!ok) {
            host_log("music: %s: skipping %s (decode or loop failed)", track_names[target], file->name);
            file->failed = true;
            decoder_close(&decoder);
            file = NULL;
            continue;
        }
        int gain = file->gain;
        if (gain < 32768)
            for (int i = 0; i < PACKET_FRAMES * 2; ++i) packet->pcm[i] = (int16_t)(packet->pcm[i] * gain / 32768);
        packet->command = command;
        packet->local = decoder.format != ADX;
        atomic_store_explicit(&music.written, ++written, memory_order_release);
        if (!file->played) {
            file->played = true;
            host_log("music: %s: playing %s", track_names[target], file->name);
        }
        if (finished) {
            /* Keep the replacement selected so the disc stays muted until the next request. */
            decoder_close(&decoder);
            file = NULL;
            playing = false;
        }
    }
    for (unsigned i = 0; i < MUSIC_DIRECTORIES; ++i) {
        if (catalog.roots[i] != NULL) {
            closedir(catalog.roots[i]);
        }
    }
    return NULL;
}

void stage_music_init(const char* music_dir) {
    if (music.started) return;
    if (music_dir == NULL || music_dir[0] != '/' || strlen(music_dir) >= sizeof music.directory) {
        host_log("music: invalid local music directory, using disc audio");
        return;
    }
    strcpy(music.directory, music_dir);
    for (int i = 0; i < STAGE_MUSIC_TARGETS; ++i) atomic_store_explicit(&music.candidates[i], false, memory_order_relaxed);
    /* the CvS2 disc is looked for in the folder beside this one, mods/stages */
    const char* name = strrchr(music_dir, '/');
    char stages[sizeof music.directory + 8];
    if (snprintf(stages, sizeof stages, "%.*s/stages", (int)(name - music_dir), music_dir) < (int)sizeof stages)
        stage_audio_vfs_dir(stages);
    atomic_store_explicit(&music.command, 0, memory_order_relaxed);
    atomic_store_explicit(&music.written, 0, memory_order_relaxed);
    atomic_store_explicit(&music.consumed, 0, memory_order_relaxed);
    atomic_store_explicit(&music.wake_pending, false, memory_order_relaxed);
    music.read_offset = 0;
    if (sem_init(&music.wake, 0, 0) != 0) {
        host_log("music: could not initialize worker semaphore (%d), using disc audio", errno);
        return;
    }
    int error = pthread_create(&music.thread, NULL, music_worker, NULL);
    if (error) {
        host_log("music: could not start decoder (%d), using disc audio", error);
        sem_destroy(&music.wake);
        return;
    }
    music.started = true;
}

static void post_command(unsigned target) {
    if (!music.started) {
        return;
    }
    unsigned command = atomic_load_explicit(&music.command, memory_order_relaxed);
    command = ((command + COMMAND_STEP) & ~((unsigned)COMMAND_MASK)) | target;
    music.read_offset = 0;
    unsigned written = atomic_load_explicit(&music.written, memory_order_acquire);
    atomic_store_explicit(&music.consumed, written, memory_order_release);
    /* Flush the old queue before the worker can publish the start of the new track. */
    atomic_store_explicit(&music.command, command, memory_order_release);
    wake_worker();
}

void stage_music_start(int target) {
    post_command(target >= 0 && target < STAGE_MUSIC_TARGETS ? (unsigned)target + 1 : 0);
}

void stage_music_stop(void) {
    post_command(0);
}

void stage_music_finish(void) {
    if (music.started) {
        post_command(COMMAND_QUIT);
        pthread_join(music.thread, NULL);
        sem_destroy(&music.wake);
        music.started = false;
    }
}

int stage_music_has(int target) {
    return music.started && (unsigned)target < STAGE_MUSIC_TARGETS &&
           atomic_load_explicit(&music.candidates[target], memory_order_acquire);
}

int stage_music_expected(void) {
    if (!music.started) return 0;
    unsigned id = atomic_load_explicit(&music.command, memory_order_relaxed) & COMMAND_MASK;
    return stage_music_has((int)id - 1);
}

int stage_music_read(int16_t* stereo, int frames, int* local_frames) {
    *local_frames = 0;
    if (!music.started || frames <= 0) {
        return 0;
    }
    unsigned command = atomic_load_explicit(&music.command, memory_order_relaxed);
    unsigned written = atomic_load_explicit(&music.written, memory_order_acquire);
    unsigned consumed = atomic_load_explicit(&music.consumed, memory_order_relaxed);
    unsigned cursor = consumed;
    int copied = 0;
    while (cursor != written && copied < frames) {
        const MusicPacket* packet = &music.packets[cursor % PACKETS];
        if (packet->command == command) {
            unsigned count = PACKET_FRAMES - music.read_offset;
            if (count > (unsigned)(frames - copied)) {
                count = (unsigned)(frames - copied);
            }
            memcpy(stereo + (size_t)copied * 2, packet->pcm + music.read_offset * 2, count * 2 * sizeof *stereo);
            copied += (int)count;
            /* A command tries all local files before either disc candidate. Even if a decode
               fails mid-read, only the leading frames can belong to a replacement. */
            if (packet->local) *local_frames = copied;
            music.read_offset += count;
            if (music.read_offset < PACKET_FRAMES) {
                break;
            }
        }
        ++cursor;
        music.read_offset = 0;
    }
    if (cursor != consumed) {
        atomic_store_explicit(&music.consumed, cursor, memory_order_release);
        wake_worker();
    }
    return copied;
}
