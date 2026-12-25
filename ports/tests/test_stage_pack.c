/* The unpacker and the model check that stand between a stage file from outside and the game. */
#include "stage_pack.h"
#include "dc_len.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static void put(unsigned char* b, size_t at, uint32_t v) {
    memcpy(b + at, &v, 4);
}

/* a model file of one texture (8 x 8, RGB565) and one model of one group of one vertex */
enum { MODEL = 0x34, GROUP = 0x4c, FILE_SIZE = GROUP + 80 + 40 + 4 };
static void build(unsigned char* b) {
    memset(b, 0, FILE_SIZE);
    put(b, 0, PACK_MODEL_BASE + 16);
    put(b, 4, 1);
    put(b, 8, PACK_MODEL_BASE + 0x14);
    put(b, 16, PACK_MODEL_BASE + MODEL);
    put(b, 0x14, 8 | 8 << 16);
    put(b, 0x18, 0x101);
    put(b, 0x1c, PACK_TEX_BASE);
    put(b, GROUP, 0x8000001c);          /* the group's first word is never 0 */
    put(b, GROUP + 32, 0);              /* its texture */
    put(b, GROUP + 76, 40);             /* its primitives' length */
    put(b, GROUP + 80, 1);              /* a primitive of one vertex ... */
    put(b, GROUP + 84, 1);
    put(b, GROUP + 88, 1);              /* ... the vertex: bit 0 of x set */
}

/* a disc file's length against a caller's capacity: never narrowed, never against a negative */
static void lengths(void) {
    CHECK(dc_len_fits(0, 0));
    CHECK(dc_len_fits(274072, 274072));
    CHECK(!dc_len_fits(274073, 274072));
    CHECK(!dc_len_fits(1, -1));
    CHECK(!dc_len_fits(0, LONG_MIN));
    CHECK(!dc_len_fits(0xffffffffu, LONG_MAX));      /* unrepresentable as a long: 4 GB - 1 */
    CHECK(!dc_len_fits(0x80000000u, LONG_MAX));
    CHECK(dc_len_fits((uint32_t)LONG_MAX, LONG_MAX));
}

int main(void) {
    lengths();
    static const uint16_t stream[] = { 0x3800, 0x1111, 0x2222, 0x2002, 0x1800, 0x0000, 0x0000 };
    static const uint16_t want[] = { 0x1111, 0x2222, 0x1111, 0x2222, 0x1111, 0x2222, 0, 0, 0 };
    uint8_t in[sizeof stream];
    uint16_t out[32];
    unsigned char model[FILE_SIZE], copy[FILE_SIZE];
    long n;
    size_t i;

    for (i = 0; i < sizeof stream / 2; i++) {
        in[2 * i] = (uint8_t)stream[i], in[2 * i + 1] = (uint8_t)(stream[i] >> 8);
    }
    /* literals, a copy over its own end, a zero run, and the end */
    memset(out, 0xAA, sizeof out);
    n = stage_pack_unpack(in, sizeof in, out, 9, 0);
    CHECK(n == 9 && memcmp(out, want, sizeof want) == 0);
    /* nothing is written past the room, whole or partial */
    memset(out, 0xAA, sizeof out);
    CHECK(stage_pack_unpack(in, sizeof in, out, 8, 0) == -1 && out[9] == 0xAAAA);
    memset(out, 0xAA, sizeof out);
    n = stage_pack_unpack(in, sizeof in, out, 5, 1);
    CHECK(n == 5 && memcmp(out, want, 10) == 0 && out[5] == 0xAAAA);
    /* nothing is read past the input: every cut-short stream fails */
    for (i = 0; i < sizeof in; i++) {
        CHECK(stage_pack_unpack(in, i, out, 9, 0) == -1);
    }
    /* a copy from before the start */
    {
        static const uint8_t bad[] = { 0x00, 0x80, 0x03, 0x08, 0, 0, 0, 0 };    /* flags, then n 1 from 3 back */
        CHECK(stage_pack_unpack(bad, sizeof bad, out, 9, 0) == -1);
    }
    CHECK(stage_pack_unpack(in, 0, out, 9, 0) == -1);

    build(model);
    CHECK(stage_pack_valid(model, FILE_SIZE, 128));
    CHECK(!stage_pack_valid(model, FILE_SIZE, 127));            /* a texture past the texture data */
    CHECK(!stage_pack_valid(model, FILE_SIZE - 1, 128));        /* a file that ends in the terminator's place */
    for (i = 0; i < FILE_SIZE; i++) {                           /* no cut of the file passes */
        CHECK(!stage_pack_valid(model, i, 128));
    }
    memcpy(copy, model, sizeof model);
    put(copy, GROUP + 32, 1);                                   /* a texture the file has not */
    CHECK(!stage_pack_valid(copy, FILE_SIZE, 128));
    memcpy(copy, model, sizeof model);
    put(copy, GROUP + 32, 0xffffffffu);                         /* an untextured group */
    CHECK(stage_pack_valid(copy, FILE_SIZE, 128));
    put(copy, GROUP + 32, 0xfffffffeu);                         /* but no other texture below none */
    CHECK(!stage_pack_valid(copy, FILE_SIZE, 128));
    put(copy, GROUP + 32, 0xffffffffu);
    put(copy, GROUP + 76, 4000);                                /* an untextured group's primitives are checked too */
    CHECK(!stage_pack_valid(copy, FILE_SIZE, 128));
    memcpy(copy, model, sizeof model);
    put(copy, MODEL, 0xffffffffu);                              /* an empty model: its header word -1 and no group */
    CHECK(!stage_pack_valid(copy, FILE_SIZE, 128));             /* -1 with groups is malformed */
    put(copy, GROUP, 0);
    CHECK(stage_pack_valid(copy, FILE_SIZE, 128));
    put(copy, MODEL, 2);                                        /* no other header word */
    CHECK(!stage_pack_valid(copy, FILE_SIZE, 128));
    put(copy, MODEL, 0xfffffffeu);
    CHECK(!stage_pack_valid(copy, FILE_SIZE, 128));
    memcpy(copy, model, sizeof model);
    put(copy, GROUP + 76, 4000);                                /* primitives that run off the file */
    CHECK(!stage_pack_valid(copy, FILE_SIZE, 128));
    memcpy(copy, model, sizeof model);
    put(copy, 16, PACK_MODEL_BASE + 0x1000);                    /* a model outside the file */
    CHECK(!stage_pack_valid(copy, FILE_SIZE, 128));
    memcpy(copy, model, sizeof model);
    put(copy, 4, 2);                                            /* a second model whose pointer is the first's table */
    CHECK(!stage_pack_valid(copy, FILE_SIZE, 128));
    memcpy(copy, model, sizeof model);
    put(copy, GROUP + 80, 0);                                   /* a primitive with no flags */
    CHECK(!stage_pack_valid(copy, FILE_SIZE, 128));
    memcpy(copy, model, sizeof model);
    put(copy, 0x1c, 0x0c000000);                                /* texture data from below its base */
    CHECK(!stage_pack_valid(copy, FILE_SIZE, 128));
    memcpy(copy, model, sizeof model);
    put(copy, 0x18, 0x103);                                     /* a texture of a kind the game has not */
    CHECK(!stage_pack_valid(copy, FILE_SIZE, 128));
    puts(failures ? "stage_pack: FAILED" : "stage_pack: ok");
    return failures != 0;
}
