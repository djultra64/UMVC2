/*
 * lobby_kit.c  The netplay pages' look. Hosting or joining starts the game again, and its pages (the code, the wait, why it ended)
 * run outside the game's frame loop, with none of the disc's art loaded. So when the player chooses, the menu draws two frames for
 * this file to keep. The restarted game reads those frames and the normalized faces once, removes the file, and
 * puts the text on the frames in software. Direct --host and --join still have the plain pages of netmenu_sdl.c.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sdl_front.h"

#include "naomi_host.h"
#include "rd.h"
#include "lobby_kit.h"
#include "disc_type.h"
#include "menu_type.h"
#include "netmenu_sdl.h"

#define MAGIC 0x324B564Du       /* MVK2 */
#define FILE_NAME "umvc2_lobby.tmp"

static struct {
    uint32_t k1[RD_WIDTH * RD_HEIGHT];      /* the window */
    uint32_t k2[RD_WIDTH * RD_HEIGHT];      /* and its two fields */
} kit;
static int ready;

/* the field's places (the game's own models, put by dm0c_host_draw.c's host_kit_draw): the rectangles to take from the second frame */
#define AT(x) ((x) - 107 + RD_X0)    /* the pages' places are given for 854 by 480 */
static const int field_box[2][4] = { { AT(228), 196, AT(614), 240 }, { AT(228), 279, AT(614), 317 } };

/* ---- keeping the frames ---- */

static struct {
    int on, n;
    char flag[8], value[64];
} cap;
static int mode_now;

int host_kit_mode(void) {
    return cap.on ? mode_now : 0;
}

int kit_capturing(void) {
    return cap.on;
}

void kit_request(const char* flag, const char* value) {
    cap.on = 1;
    cap.n = 0;
    mode_now = 1;
    snprintf(cap.flag, sizeof cap.flag, "%s", flag);
    snprintf(cap.value, sizeof cap.value, "%s", value);
}

static const char* kit_path(void) {
    return host_save_path(FILE_NAME);
}

/* written under a name of its own and then renamed, so that what has the file's name is whole: a crash in the middle leaves a part file
   (removed by the next start), and a game never reads half a file. Two games in one folder write the same frames, so whichever file is read is right; the one that comes second finds none and shows the plain pages. A folder that can't be written to
   only means the pages are the plain ones. */
static void keep_file(void) {
    char name[1100], part[1110];
    FILE* f;
    uint32_t magic = MAGIC;
    int ok = 0;
    snprintf(name, sizeof name, "%s", kit_path());
    snprintf(part, sizeof part, "%s.part", name);
    f = fopen(part, "wb");
    if (f != NULL) {
        ok = fwrite(&magic, 4, 1, f) == 1 && fwrite(&kit, sizeof kit, 1, f) == 1 && disc_type_write(f);
        ok = fclose(f) == 0 && ok;
        if (ok) {
            remove(name);       /* a rename over a file fails on Windows */
            ok = rename(part, name) == 0;
        }
        if (!ok) {
            remove(part);
        }
    }
    host_log("lobby kit: %s", ok ? "kept" : "could not be kept (the pages will be the plain ones)");
}

/* the picture has no alpha */
static void solid(uint32_t* p) {
    int i;
    for (i = 0; i < RD_WIDTH * RD_HEIGHT; i++) {
        p[i] |= 0xFF000000u;
    }
}

void kit_frame(const uint32_t* canvas) {
    cap.n++;
    if (cap.n == 3) {
        memcpy(kit.k1, canvas, sizeof kit.k1);
        solid(kit.k1);
        mode_now = 2;
    } else if (cap.n == 5) {
        memcpy(kit.k2, canvas, sizeof kit.k2);
        solid(kit.k2);
    } else if (cap.n == 6) {
        keep_file();
    }
    if (cap.n >= 6) {
        cap.on = 0;
        mode_now = 0;
#ifdef MVC2_NETPLAY
        net_relaunch(cap.flag, cap.value);
#endif
    }
}

/* the run before's frames, once (a test run has no pages to draw: it leaves them) */
int kit_load(void) {
    FILE* f;
    uint32_t magic = 0;
    if (ready) {
        return 1;
    }
    if (getenv("MVC2_FRAMES") != NULL) {
        return 0;
    }
    {
        char part[1110];
        snprintf(part, sizeof part, "%s.part", kit_path());
        remove(part);       /* what a crash left half written */
    }
    f = fopen(kit_path(), "rb");
    if (f == NULL) {
        return 0;
    }
    ready = fread(&magic, 4, 1, f) == 1 && magic == MAGIC && fread(&kit, sizeof kit, 1, f) == 1 && disc_type_read(f);
    fclose(f);
    remove(kit_path());
    host_log("lobby kit: %s", ready ? "read" : "not read");
    return ready;
}

int kit_ready(void) {
    return ready;
}

/* ---- drawing ---- */

void kit_window(uint32_t* canvas, int fields) {
    int i, y;
    memcpy(canvas, kit.k1, sizeof kit.k1);
    for (i = 0; i < 2; i++) {
        if ((fields >> i & 1) != 0) {
            for (y = field_box[i][1]; y < field_box[i][3]; y++) {
                memcpy(&canvas[y * RD_WIDTH + field_box[i][0]], &kit.k2[y * RD_WIDTH + field_box[i][0]],
                       (size_t)(field_box[i][2] - field_box[i][0]) * 4);
            }
        }
    }
}

void kit_fill(uint32_t* canvas, int x0, int y0, int x1, int y1, uint32_t color) {
    int x, y;
    x0 = AT(x0), x1 = AT(x1);
    for (y = y0 < 0 ? 0 : y0; y < y1 && y < RD_HEIGHT; y++) {
        for (x = x0 < 0 ? 0 : x0; x < x1 && x < RD_WIDTH; x++) {
            canvas[y * RD_WIDTH + x] = color;
        }
    }
}

static const TypeStyle styles[KIT_STYLES] = {
    {0xFFFFDEFF, 0xFFDBBEDB, 0xFF000000, 0.95f},
    {0xFF00EAFF, 0xFF00C9DB, 0xFF000000, 0.95f},
    {0xFFFFE800, 0xFFDBC700, 0xFF000000, 1.45f},
    {0xFFFFFFFF, 0xFFDBDBDB, 0xFF000000, 0.95f},
    {0xFFFF3050, 0xFFDB2944, 0xFF000000, 0.95f},
    {0xFF68646D, 0xFF59565D, 0xFF000000, 0.95f},
};

float kit_text_w(float cap, const char* s) {
    return type_width(cap, s);
}

void kit_text(uint32_t* canvas, int style, int align, float x, float y, float cap, float maxw, const char* s) {
    if (!ready || style < 0 || style >= KIT_STYLES) return;
    cap = type_fit(cap, maxw, s);
    x = AT(x);
    if (align == KIT_MID) x -= type_width(cap, s) * .5f;
    type_draw(canvas, RD_WIDTH, RD_HEIGHT, 1.0f, x, y - cap * .5f, cap, &styles[style], s);
}
