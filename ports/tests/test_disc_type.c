/* The disc lettering over made-up sheets: which texels a letter takes, its place in a line, its outline and the letters no
   sheet has. The disc's own sheets aren't needed. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "disc_type.h"
#include "nl_port.h"

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "%d: %s\n", __LINE__, #expr); exit(1); } } while (0)

NL_TEX nl_tex[NL_MAX_TEX];
int rd_discard;
static RD_VTX quad[4];
static const RD_TEXTURE *drawn;
static int quads;

void nl_tex_use(NL_TEX *t) { (void)t; }

void rd_quad(const RD_STATE *state, const RD_VTX *v) {
    memcpy(quad, v, sizeof quad);
    drawn = state->tex;
    quads++;
}

static uint16_t caps[256 * 256], text[256 * 256];
static unsigned short line[DISC_LINE_W * DISC_LINE_H];

static int ink_at(int x, int y, int white) {
    unsigned p = line[y * DISC_LINE_W + x], lit = p & 15;
    return p >> 12 == 15 && (white ? lit == 15 : lit == 0);
}

int main(void) {
    static const int sheets[] = {6, 7, 10, 12, 15};
    char all[96];
    CHECK(!disc_type_ready() && disc_type_width(DISC_CAPS, "A") == 0);
    disc_type_put(DISC_CAPS, 0, 0, 13, 1, 0, 0, 1, "A");
    CHECK(quads == 0);
    for (int i = 0; i < 256 * 256; i++) caps[i] = 0xFFFF, text[i] = 0xF000;
    for (int i = 0; i < 5; i++) {
        NL_TEX *t = &nl_tex[0x850 + sheets[i]];
        t->loaded = 1;
        t->tex = (RD_TEXTURE){.width = 256, .height = 256, .format = RD_ARGB4444, .texels = i < 1 ? caps : text};
    }
    CHECK(disc_type_ready());

    /* every printable character has a shape in both faces */
    for (int face = 0; face < DISC_FACES; face++) {
        for (int ch = '!'; ch <= '~'; ch++) {
            char s[2] = {(char)ch, 0};
            CHECK(disc_type_line(face, s, line) == disc_type_width(face, s) && disc_type_width(face, s) > 1);
        }
    }
    CHECK(disc_type_width(DISC_CAPS, "play") == disc_type_width(DISC_CAPS, "PLAY"));
    CHECK(disc_type_width(DISC_TEXT, "a b") > disc_type_width(DISC_TEXT, "ab"));

    /* S is columns 5 to 18: a full block, with the outline around it and nothing further */
    CHECK(disc_type_line(DISC_CAPS, "S", line) == 13);
    CHECK(ink_at(DISC_LINE_PAD, DISC_LINE_BASE - 8, 1) && ink_at(DISC_LINE_PAD + 12, DISC_LINE_BASE - 8, 1));
    CHECK(line[(DISC_LINE_BASE - 8) * DISC_LINE_W + DISC_LINE_PAD - 1] == 0xF000);
    CHECK(line[(DISC_LINE_BASE - 8) * DISC_LINE_W + DISC_LINE_PAD + 13 + 3] == 0);
    CHECK(disc_type_line(DISC_TEXT, "a", line) == 10 && ink_at(DISC_LINE_PAD, DISC_LINE_BASE - 4, 0));
    CHECK(line[(DISC_LINE_BASE - 4) * DISC_LINE_W + DISC_LINE_PAD - 1] == 0xFFFF);

    /* too long to fit */
    memset(all, 'W', 95), all[95] = 0;
    CHECK(disc_type_line(DISC_CAPS, all, line) == 0);

    /* one quad a line, its picture kept for the next frame and after the sheets go */
    disc_type_put(DISC_CAPS, 427, 240, 13, 1, 0xFF0000, 0x0000FF, .5f, "SS");
    const RD_TEXTURE *first = drawn;
    CHECK(quads == 1 && quad[0].x == 427 - RD_X0 - DISC_LINE_PAD && quad[0].y == 240 - DISC_LINE_BASE);
    CHECK(quad[0].base == 0xFF800000u && quad[1].base == 0xFF000080u);
    for (int i = 0; i < 5; i++) nl_tex[0x850 + sheets[i]].loaded = 0;
    disc_type_put(DISC_CAPS, 427, 240, 13, 1, 0xFF0000, 0x0000FF, 1, "SS");
    CHECK(quads == 2 && drawn == first && first->serial == 1);
    rd_discard = 1;
    disc_type_put(DISC_CAPS, 427, 240, 13, 1, 0, 0, 1, "SS");
    CHECK(quads == 2);
    return 0;
}
