/* The sizes, places, colors and outlines of the pages' lettering over made-up sheets, where every letter is a solid block. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "disc_type.h"
#include "menu_type.h"
#include "nl_port.h"

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "%d: %s\n", __LINE__, #expr); exit(1); } } while (0)

enum { W = 128, H = 96 };
static unsigned image[W * H];
NL_TEX nl_tex[NL_MAX_TEX];
int rd_discard;
static int quads;
static const RD_TEXTURE *first, *last;
static float first_u, first_v;

void nl_tex_use(NL_TEX *t) { (void)t; }

void rd_quad(const RD_STATE *state, const RD_VTX *v) {
    if (!quads++) {
        first = state->tex;
        first_u = v[0].u;
        first_v = v[0].v;
    }
    last = state->tex;
}

/* the rows and columns at least half covered */
static void bounds(int box[4]) {
    box[0] = W, box[1] = H, box[2] = box[3] = -1;
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            if ((image[y * W + x] >> 24) < 128) continue;
            if (x < box[0]) box[0] = x;
            if (y < box[1]) box[1] = y;
            if (x > box[2]) box[2] = x;
            if (y > box[3]) box[3] = y;
        }
    }
}

static int near(float a, float b, float by) { return fabsf(a - b) <= by; }

int main(void) {
    static uint16_t caps[256 * 256], text[256 * 256];
    static const int sheets[] = {6, 7, 10, 12, 15};
    const TypeStyle plain = {0xFFFFFFFF, 0xFFFFFFFF, 0, 0}, edged = {0xFFFF0000, 0xFF0000FF, 0xFF000000, 2};
    int box[4];

    CHECK(!type_ready() && type_width(16, "EXIT") > 0);
    type_put(0, 0, 13, 0, 16, &plain, "A");
    CHECK(!quads);
    for (int i = 0; i < 256 * 256; i++) caps[i] = 0xFFFF, text[i] = 0xF000;
    for (int i = 0; i < 5; i++) {
        nl_tex[0x850 + sheets[i]].loaded = 1;
        nl_tex[0x850 + sheets[i]].tex = (RD_TEXTURE){.width = 256, .height = 256, .format = RD_ARGB4444,
                                                    .texels = i < 1 ? caps : text};
    }
    CHECK(type_ready());
    for (int i = 0; i < 5; i++) nl_tex[0x850 + sheets[i]].loaded = 0;
    CHECK(type_ready());

    /* At one canvas pixel per texel the letter is as on the sheet. S is 13 wide, and its cut has a row over the capitals' top
       and one below the baseline, which these sheets fill. */
    const float sizes[] = {8, 12, 16, 24};
    for (unsigned i = 0; i < sizeof sizes / sizeof *sizes; i++) {
        for (int scale = 1; scale <= 2; scale++) {
            float unit = sizes[i] * scale / 16;
            memset(image, 0, sizeof image);
            type_draw(image, W, H, scale, 10, 10, sizes[i], &plain, "S");
            bounds(box);
            CHECK(near(box[0], 10 * scale, 1) && near(box[2] + 1, 10 * scale + 13 * unit, 1));
            CHECK(near(box[1], 10 * scale - unit, 1) && near(box[3] + 1, 10 * scale + 17 * unit, 1));
        }
    }

    /* the face runs from one color to the other, and the outline is as wide as asked */
    memset(image, 0, sizeof image);
    type_draw(image, W, H, 1, 20, 20, 16, &edged, "S");
    bounds(box);
    CHECK(near(box[0], 18, .5f) && near(box[2] + 1, 35, .5f));
    CHECK((image[28 * W + 19] >> 24) > 240 && (image[28 * W + 19] >> 16 & 255) < 48);
    CHECK((image[20 * W + 26] >> 16 & 255) > 230 && (image[35 * W + 26] & 255) > 230);
    /* a neighbor's outline never covers a face */
    memset(image, 0, sizeof image);
    type_draw(image, W, H, 1, 20, 20, 16, &edged, "SS");
    for (int x = 21; x < 32; x++) CHECK((image[20 * W + x] & 0xFFFFFF) != 0);

    CHECK(type_width(13, "") == 0);
    CHECK(near(type_width(13, "Arcade & Co."), type_width(13, "ARCADE & CO."), 0));
    CHECK(near(type_width(24, "VIDEO OPTION") / 2, type_width(12, "VIDEO OPTION"), .0001f));
    CHECK(type_fit(24, 400, "EXIT") == 24);
    float cap = type_fit(24, 70, "VIDEO OPTION");
    CHECK(cap < 24 && near(type_width(cap, "VIDEO OPTION"), 70, .0001f));

    /* the outlines of a line come first, all from one picture that later frames use again */
    type_put(0, 0, 13, 15, 16, &edged, "ON OFF");
    CHECK(quads == 5 + 3 * 5 && first != last && first->texels && last->texels);
    const RD_TEXTURE *edge = first, *face = last;
    quads = 0;
    type_put(0, 0, 13, 0, 16, &edged, "X");
    CHECK(first == edge && last == face && first->serial == 1);
    /* File names must keep their case. All pages and formats use one letter
       atlas, including the underscore that separates words and variants. */
    quads = 0;
    type_text_put(0, 0, 11, 13, 0xffffffff, "airship_alt.flac");
    CHECK(quads == 16 && first == last && first != face && first->texels);
    const RD_TEXTURE *sentence = first;
    float u = first_u, v = first_v;
    quads = 0;
    type_text_put(0, 0, 11, 13, 0xffffffff, "AIRSHIP_ALT.FLAC");
    CHECK(quads == 16 && first == sentence && (first_u != u || first_v != v));
    int width;
    const unsigned char *ink = disc_type_ink(DISC_TEXT, '_', &width);
    CHECK(width == 9 && ink[DISC_INK_BASE * DISC_INK_COLS] == 0);
    for (int i = 0; i < width; ++i) CHECK(ink[(DISC_INK_BASE + 1) * DISC_INK_COLS + i] == 255);
    rd_discard = 1, quads = 0;
    type_put(0, 0, 13, 0, 16, &edged, "X");
    CHECK(!quads);
    return 0;
}
