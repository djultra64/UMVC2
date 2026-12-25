/* Run the actual seven pages against the loader's catalog, with a recorder
   in place of the renderer. An underscore or extension must reach the
   sentence-case alphabet intact, on the same tile as its illustration. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "disc_type.h"
#include "menu_type.h"
#include "music_menu.h"
#include "rd.h"
#include "sdl_front.h"
#include "stage_music.h"

int rd_discard;
static int page, format, seen[STAGE_MUSIC_TARGETS], folder, tile;

float type_width(float cap, const char *s) { return cap * strlen(s); }
float type_fit(float cap, float width, const char *s) { return cap; }
int disc_type_width(int face, const char *s) {
    assert(face == DISC_TEXT);
    return 10 * strlen(s);
}

void type_put(float x, float y, float z, float deg, float cap, const TypeStyle *style, const char *s) {
    assert(!strstr(s, "mods/") && !strchr(s, '_') && !strstr(s, "CVS2"));
}

void rd_quad(const RD_STATE *state, const RD_VTX *v) {
    if (!state->tex) return;
    assert(state->tex->texels && state->tex->width == 1024 && state->tex->height == 1024);
    assert(tile == -1);
    tile = (int)(v->u * 1024) / 160 + (int)(v->v * 1024) / 104 * 6;
    assert(tile < STAGE_MUSIC_TARGETS);
    const uint16_t *pixels = state->tex->texels;
    assert(pixels[(tile / 6 * 104 + 52) * 1024 + tile % 6 * 160 + 80] >> 12);
}

void type_text_put(float x, float y, float z, float cap, unsigned color, const char *s) {
    if (page < MUSIC_SCREENS) return;
    if (!strncmp(s, "mods/", 5)) {
        assert(!strcmp(s, page == MUSIC_SCREENS ? "mods/music/" : "mods/music/stages/"));
        ++folder;
    }
    if (!strchr(s, '.') || *s == '.' || strchr(s, ' ')) return;
    for (int id = 0; id < STAGE_MUSIC_TARGETS; ++id) {
        const char *stem = stage_music_stem(id);
        assert(stem && *stem && strspn(stem, "abcdefghijklmnopqrstuvwxyz0123456789_") == strlen(stem));
        char name[32];
        int len = snprintf(name, sizeof name, "%s.%s", stem, stage_music_extension(format));
        assert(len > 0 && len < sizeof name);
        if (strcmp(name, s)) continue;
        assert((page == MUSIC_SCREENS) == (id >= STAGE_MUSIC_TITLE && id < STAGE_MUSIC_CVS2));
#if SDL_VERSION_ATLEAST(3, 4, 0)
        assert(tile == id);
#endif
        tile = -1;
        ++seen[id];
        return;
    }
    assert(0 && "A displayed example cannot be loaded");
}

void test_music_menu(void) {
    assert(!stage_music_stem(-1) && !stage_music_stem(STAGE_MUSIC_TARGETS));
    assert(!stage_music_extension(-1) && !stage_music_extension(host_music_formats()));
    assert(host_music_formats() == 3);
    for (format = 0; format < host_music_formats(); ++format) {
        memset(seen, 0, sizeof seen);
        tile = -1;
        for (page = 0; page < MUSIC_PAGES; ++page) {
            folder = 0;
            host_music_draw(page, format, 0, 0);
            assert(folder == (page >= MUSIC_SCREENS) && tile == -1);
        }
        for (int id = 0; id < STAGE_MUSIC_TARGETS; ++id) assert(seen[id] == 1);
    }
}
