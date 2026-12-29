/* OPTION MODE / MUSIC. Page and extension are view state. The file names and
   extension order are the music worker's and stay read-only during a game. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "disc_type.h"
#include "menu_type.h"
#include "music_menu.h"
#include "rd.h"
#include "sdl_front.h"
#include "stage_music.h"

enum { TRACKS_PER_PAGE = 8 };
typedef struct { int id; const char *title; } Track;
static const Track screens[] = {
    {STAGE_MUSIC_TITLE, "OPENING AND TITLE"}, {STAGE_MUSIC_MENU, "MAIN MENU"},
    {STAGE_MUSIC_SELECT, "CHARACTER SELECT"}, {STAGE_MUSIC_RESULTS, "YOUR SCORE"},
    {STAGE_MUSIC_RANKING, "HIGH SCORES"}, {STAGE_MUSIC_CREDITS, "END CREDITS"}
};

/* One alphabetical index. Keep variations together and leave a note beside
   the first group. The target, never the index on the page, selects the art. */
static const Track stages[][TRACKS_PER_PAGE] = {
    {
        {8, "ABYSS - PHASE 1"}, {17, "ABYSS - PHASE 2"},
        {18, "ABYSS - PHASE 3"}, {0, "AIRSHIP - DAY"},
        {9, "AIRSHIP - FULL MOON"}, {STAGE_MUSIC_CVS2, "AOMORI"},
        {STAGE_MUSIC_CVS2 + 5, "BARENTSBURG"}
    }, {
        {STAGE_MUSIC_CVS2 + 9, "BURNING CITY"}, {STAGE_MUSIC_CVS2 + 11, "BURNING CITY - ALT"},
        {3, "CARNIVAL - DAY"}, {12, "CARNIVAL - NIGHT"},
        {5, "CAVE - WATER"}, {14, "CAVE - LAVA"},
        {6, "CLOCK TOWER - CLEAR SKY"}, {15, "CLOCK TOWER - SNOW"}
    }, {
        {1, "DESERT - SUNSET"}, {10, "DESERT - DAY"},
        {2, "FACTORY - SUBMARINE"}, {STAGE_MUSIC_CVS2 + 3, "KINDERDIJK"},
        {STAGE_MUSIC_CVS2 + 4, "LONDON"}, {STAGE_MUSIC_CVS2 + 2, "NAIROBI"},
        {STAGE_MUSIC_CVS2 + 6, "NEW YORK"}, {STAGE_MUSIC_CVS2 + 7, "OSAKA"}
    }, {
        {STAGE_MUSIC_CVS2 + 8, "OSAKA - STORM"}, {7, "RIVER - ICE"},
        {16, "RIVER - WOODEN RAFT"}, {STAGE_MUSIC_CVS2 + 1, "SHANGHAI"},
        {4, "SWAMP - BROKEN BRIDGE"}, {13, "GARDEN - PINK BRIDGE"},
        {11, "TRAINING"}, {STAGE_MUSIC_CVS2 + 10, "TRAINING GRID"}
    }
};
_Static_assert(sizeof stages / sizeof stages[0] == MUSIC_PAGES - MUSIC_STAGES, "Music page count");
_Static_assert(sizeof screens / sizeof screens[0] == STAGE_MUSIC_CVS2 - STAGE_MUSIC_TITLE, "Music screen count");

int host_music_formats(void) { return STAGE_MUSIC_FORMATS; }

typedef struct { float dx, dy; } Canvas;
#define WHITE 0xffffffffu
#define GOLD  0xffffeb38u
#define INK   0xff230e35u
#define AQUA  0xff8efbffu

/* One immutable atlas, decoded on the first illustrated page. A missing
   decoder on an older SDL build leaves the full text index available. */
static const RD_TEXTURE *illustrations(void) {
#if SDL_VERSION_ATLEAST(3, 4, 0)
    static const unsigned char png[] = {
#include "music_icons.inc"
    };
    static RD_TEXTURE atlas;
    static int tried;
    if (!tried) {
        tried = 1;
        SDL_Surface *image = SDL_LoadPNG_IO(SDL_IOFromConstMem(png, sizeof png), true);
        if (image && image->w == 1024 && image->h == 1024) {
            size_t count = 1024 * 1024;
            uint16_t *pixels = malloc((count + count / 4) * sizeof *pixels);
            if (pixels && SDL_ConvertPixels(1024, 1024, image->format, image->pixels, image->pitch,
                                            SDL_PIXELFORMAT_ARGB4444, pixels, 1024 * 2)) {
                atlas = (RD_TEXTURE){.width = 1024, .height = 1024, .format = RD_ARGB4444, .texels = pixels, .serial = 1};
                SDL_Surface *small = SDL_ScaleSurface(image, 512, 512, SDL_SCALEMODE_LINEAR);
                if (small && SDL_ConvertPixels(512, 512, small->format, small->pixels, small->pitch,
                                               SDL_PIXELFORMAT_ARGB4444, pixels + count, 512 * 2)) {
                    atlas.levels = 1;
                    atlas.mip[1] = pixels + count;
                }
                SDL_DestroySurface(small);
            } else free(pixels);
        }
        SDL_DestroySurface(image);
    }
    return atlas.texels ? &atlas : NULL;
#else
    return NULL;
#endif
}

/* The page is laid out in 854 by 480. In 4:3 it is drawn together about the middle: places and widths, not heights */
#define SQUEEZE (RD_X0 != 0 ? 1.0f : 0.775f)
static float at_x(float x) {
    return RD_WIDTH / 2 + (x - 427) * SQUEEZE;
}

static void picture(Canvas c, const RD_TEXTURE *atlas, int id, float x, float y) {
    RD_STATE state = {.list = RD_TRANS, .depth = RD_GEQUAL, .src = RD_SRC_ALPHA, .dst = RD_INV_SRC_ALPHA,
                      .shading = RD_MODULATE_ALPHA, .use_alpha = 1, .tex_alpha = 1, .bilinear = 1,
                      .fog = RD_FOG_NONE, .uv_mode = 3, .origin = RD_SCENE, .tex = atlas};
    RD_VTX v[4];
    for (int i = 0; i < 4; ++i) {
        float u = i == 1 || i == 2, down = i >= 2;
        v[i] = (RD_VTX){at_x(x) + c.dx - RD_X0 + u * 64 * SQUEEZE, y + c.dy + (down - .5f) * 42 * SQUEEZE, 1 / 11.4f,
                        (id % 6 * 160 + .5f + u * 159) / 1024, (id / 6 * 104 + .5f + down * 103) / 1024,
                        WHITE, 0};
    }
    rd_quad(&state, v);
}

static void caption(Canvas c, float x, float y, float cap, float width, unsigned color, const char *s) {
    TypeStyle style = {color, color, INK, cap >= 16 ? 2.0f : 1.4f};
    cap = type_fit(cap, width * SQUEEZE, s);
    type_put(at_x(x) + c.dx - type_width(cap, s) / 2, y + c.dy - cap / 2, 11, 0, cap, &style, s);
}

/* The disc's other alphabet keeps lowercase letters, numbers and underscores. */
static void text(Canvas c, float x, float y, float cap, float width, unsigned color, const char *s) {
    float w = disc_type_width(DISC_TEXT, s) * cap / DISC_TEXT_CAP;
    width *= SQUEEZE;
    if (w > width) {
        cap *= width / w;
        w = width;
    }
    type_text_put(at_x(x) + c.dx - w / 2, y + c.dy - cap * .5f, 11, cap, color, s);
}

static void strip(Canvas c, float x, float y, float width, float height, unsigned top, unsigned bottom) {
    RD_STATE state = {.list = RD_TRANS, .depth = RD_GEQUAL, .src = RD_SRC_ALPHA, .dst = RD_INV_SRC_ALPHA,
                      .shading = RD_MODULATE_ALPHA, .use_alpha = 1, .fog = RD_FOG_NONE, .origin = RD_SCENE};
    RD_VTX v[4];
    for (int i = 0; i < 4; ++i) {
        int down = i >= 2;
        float right = i == 1 || i == 2;
        v[i] = (RD_VTX){at_x(x) + c.dx - RD_X0 + (right - .5f) * width * SQUEEZE + (down ? -4 : 4),
                        y + c.dy + (down - .5f) * height, 1 / 11.45f, 0, 0, down ? bottom : top, 0};
    }
    rd_quad(&state, v);
}

static void example(Canvas c, float x, float y, float width, const char *s, unsigned color) {
    strip(c, x, y, width, 24, 0xff180b2c, 0xff4e2c4e);
    text(c, x, y - 1, 14, width - 16, color, s);
}

static void setup(Canvas c, const char *ext) {
    char path[96], names[80];
    const char *root = getenv("RECOMPLAUNCHER_DATA");
    snprintf(names, sizeof names, "Use a name from pages %d to %d. Keep the extension.", MUSIC_SCREENS + 1, MUSIC_PAGES);
    const char *steps[] = {"1  PICK A TRACK", "2  NAME YOUR FILE", "3  COPY AND RESTART"};
    const char *detail[] = {
        "Use a mono or stereo .flac, .wav or .mp3 file.",
        names,
        root && *root ? "Copy it to the listed folder under the launcher data." :
                       "Copy it to the listed folder beside the game."
    };
    for (int i = 0; i < 3; ++i) {
        float y = 164 + i * 33;
        strip(c, 211, y, 219, 29, 0xff512650, 0xff2e1743);
        caption(c, 211, y, 12, 206, i == 0 ? AQUA : i == 1 ? WHITE : GOLD, steps[i]);
        text(c, 541, y, 13, 420, INK, detail[i]);
    }
    snprintf(path, sizeof path, "mods/music/stages/%s.%s", stage_music_stem(0), ext);
    example(c, 427, 264, 590, path, GOLD);
    text(c, 427, 294, 13, 644, INK, "Folders must be lowercase. File names can use upper or lower case.");
    text(c, 427, 316, 13, 644, INK, "Keep the underscores. Restart the game to load your music.");
    text(c, 427, 338, 13, 644, INK, "To restore the original music, remove the file and restart.");
}

static void formats(Canvas c, int format) {
    static const char *const details[] = {
        "Native FLAC, including 16-bit and 24-bit audio.",
        "PCM at 8, 16, 24 or 32 bits. Float at 32 or 64 bits.",
        "MPEG Layer III at a constant or variable bitrate."
    };
    for (int i = 0; i < STAGE_MUSIC_FORMATS; ++i) {
        float y = 168 + i * 41;
        char ext[12];
        snprintf(ext, sizeof ext, ".%s", stage_music_extension(i));
        example(c, 181, y, 136, ext, i == format ? GOLD : WHITE);
        text(c, 507, y, 14, 490, INK, details[i]);
    }
    caption(c, 427, 284, 13, 620, GOLD, "MONO OR STEREO ONLY");
    text(c, 427, 311, 13, 640, INK, "If several files match, the game tries FLAC, then WAV, then MP3.");
    text(c, 427, 336, 13, 625, INK, "No Ogg, M4A or compressed WAV. Renaming a file does not convert it.");
}

static void tracks(Canvas c, int page, const char *ext) {
    int is_stage = page >= MUSIC_STAGES;
    const Track *entries = is_stage ? stages[page - MUSIC_STAGES] : screens;
    const RD_TEXTURE *atlas = illustrations();
    int count = is_stage ? TRACKS_PER_PAGE : (int)(sizeof screens / sizeof screens[0]);
    for (int i = 0; i < count && entries[i].title; ++i) {
        float x = 112 + 332 * (i % 2);
        float y = (is_stage ? 177 : 181) + (is_stage ? 49 : 60) * (i / 2);
        int id = entries[i].id;
        char name[48];
        snprintf(name, sizeof name, "%s.%s", stage_music_stem(id), ext);
        if (atlas) picture(c, atlas, id, x, y);
        x += atlas ? 189 : 155;
        caption(c, x, y - 12, 12, 229, WHITE, entries[i].title);
        example(c, x, y + 10, 230, name, AQUA);
    }
    if (!is_stage) {
        text(c, 427, 338, 12, 610, INK, "The opening plays once. Other tracks repeat until the screen changes.");
    } else if (page == MUSIC_STAGES) {
        text(c, 597, 313, 13, 303, INK, "Without an _alt file, the game");
        text(c, 597, 336, 13, 303, INK, "uses the main track.");
    }
}

void host_music_draw(int page, int format, float dx, float dy) {
    if (rd_discard || (unsigned)page >= MUSIC_PAGES || (unsigned)format >= STAGE_MUSIC_FORMATS) return;
    Canvas c = {dx, dy};
    const char *ext = stage_music_extension(format);
    const char *title = page == MUSIC_SETUP ? "HOW TO ADD MUSIC" : page == MUSIC_FILES ? "AUDIO FORMATS" :
                        page == MUSIC_SCREENS ? "GAME SCREENS" : "STAGES";
    char line[48];
    caption(c, 448, 42, 21, 338, GOLD, title);
    snprintf(line, sizeof line, "<  %02d / %02d  >", page + 1, MUSIC_PAGES);
    caption(c, 679, 80, 14, 160, WHITE, line);
    if (page >= MUSIC_SCREENS) {
        example(c, 438, 80, 306, page == MUSIC_SCREENS ? "mods/music/" : "mods/music/stages/", WHITE);
    } else {
        caption(c, 438, 80, 14, 292, WHITE, page == MUSIC_SETUP ? "GETTING STARTED" : "SUPPORTED FILES");
    }
    if (page == MUSIC_SETUP) setup(c, ext);
    else if (page == MUSIC_FILES) formats(c, format);
    else tracks(c, page, ext);
    caption(c, 160, 397, 12, 150, WHITE, "SHOW EXAMPLES IN");
    for (int i = 0; i < STAGE_MUSIC_FORMATS; ++i) {
        float x = 289 + 92 * i;
        snprintf(line, sizeof line, ".%s", stage_music_extension(i));
        strip(c, x, 397, 84, 26, i == format ? 0xfffffd9c : 0xff734669, i == format ? 0xffffb83c : 0xff2d1635);
        text(c, x, 396, 14, 75, i == format ? INK : WHITE, line);
    }
}
