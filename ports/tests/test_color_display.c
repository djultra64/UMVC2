/* Disc-free regression checks for local ARGB4444 color presentation. */
#include "color_display.h"
#include "color_store.h"
#include "fighter.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { if (!(condition)) fail(__LINE__, #condition); } while (0)

enum { PALETTE_SIZE = 1024, BANK_SIZE = 16, FACTORY_STRIDE = 128 };

typedef struct { int fighter, index, offset; uint16_t rgb; } Delta;
static Delta deltas[32];
static size_t delta_count;

static const uint16_t factory[32] = {
    [0] = 0xff76, [1] = 0x9e73, [2] = 0x0abc, [3] = 0xfeee, [10] = 0xfafa,
    [16] = 0xf894, [17] = 0xc741, [18] = 0x0000, [21] = 0xfbf9
};

static void fail(int line, const char *condition) {
    fprintf(stderr, "line %d: %s\n", line, condition);
    exit(1);
}

static void edit(int fighter, int index, int offset, uint16_t rgb) {
    CHECK(delta_count < sizeof deltas / sizeof *deltas);
    deltas[delta_count++] = (Delta){fighter, index, offset, rgb};
}

int color_store_has(const char *profile, int fighter, int index) {
    CHECK(strcmp(profile, "A1") == 0);
    for (size_t i = 0; i < delta_count; ++i) {
        if (deltas[i].fighter == fighter && deltas[i].index == index)
            return 1;
    }
    return 0;
}

void color_store_apply(const char *profile, int fighter, int index, uint16_t *colors, int banks) {
    CHECK(strcmp(profile, "A1") == 0);
    for (size_t i = 0; i < delta_count; ++i) {
        const Delta *delta = &deltas[i];
        int offset = delta->offset;
        if (delta->fighter == fighter && delta->index == index && offset < banks * BANK_SIZE &&
            offset % BANK_SIZE && (colors[offset] & 0xf000))
            colors[offset] = (uint16_t)((colors[offset] & 0xf000) | delta->rgb);
    }
}

static size_t work_row(int slot, int bank) {
    return (size_t)(16 + 8 * slot + bank) * BANK_SIZE;
}

static void set_bank(uint16_t *raw, int slot, int bank, const uint16_t *colors) {
    memcpy(raw + work_row(slot, bank), colors, BANK_SIZE * sizeof *colors);
}

static void paint(uint16_t *raw, uint16_t value) {
    for (size_t i = 0; i < PALETTE_SIZE; ++i)
        raw[i] = value;
}

static void expect_untouched(uint16_t *dest, const uint16_t *raw) {
    paint(dest, 0x8a5a);
    CHECK(host_color_render(dest, raw) == 0);
    for (size_t i = 0; i < PALETTE_SIZE; ++i)
        CHECK(dest[i] == 0x8a5a);
}

static void test_slots(void) {
    uint16_t raw[PALETTE_SIZE], saved[PALETTE_SIZE], dest[PALETTE_SIZE], expected[PALETTE_SIZE];
    uint16_t temporary[32];
    paint(raw, 0xcabc);
    delta_count = 0;
    host_color_clear();
    expect_untouched(dest, raw);
    CHECK(!host_color_render(NULL, raw) && !host_color_render(dest, NULL));

    memcpy(temporary, factory, sizeof factory);
    for (int slot = 0; slot < 6; ++slot) {
        edit(PL_WOLVERINE, slot, 1, (uint16_t)(0x0b00 + slot));
        edit(PL_WOLVERINE, slot, 17, (uint16_t)(0x0a00 + slot));
        edit(PL_WOLVERINE, slot, 2, 0x0fff); /* The store rejects transparent swatches. */
        host_color_slot(slot, PL_WOLVERINE, slot, 2, temporary, slot == 4);
        set_bank(raw, slot, 0, factory);
        set_bank(raw, slot, 1, factory + BANK_SIZE);
        set_bank(raw, slot, 2, factory); /* An effect row can share the exact factory values. */
    }
    memset(temporary, 0, sizeof temporary);
    host_color_slot(-1, PL_WOLVERINE, 5, 2, factory, 0);
    host_color_slot(6, PL_WOLVERINE, 5, 2, factory, 0);
    set_bank(raw, 5, 7, factory);
    memcpy(saved, raw, sizeof saved);
    memcpy(expected, raw, sizeof expected);
    for (int slot = 0; slot < 6; ++slot) {
        if (slot != 4) {
            expected[work_row(slot, 0) + 1] = (uint16_t)(0x9b00 + slot);
            expected[work_row(slot, 1) + 1] = (uint16_t)(0xca00 + slot);
        }
    }
    CHECK(!host_color_render(raw, raw));
    CHECK(host_color_render(dest, raw));
    CHECK(memcmp(dest, expected, sizeof dest) == 0);
    CHECK(memcmp(raw, saved, sizeof raw) == 0);

    host_color_slot(0, PL_ABYSS2, 0, 2, factory, 0);
    host_color_slot(1, PL_WOLVERINE, -1, 2, factory, 0);
    host_color_slot(2, PL_WOLVERINE, 2, 3, factory, 0);
    host_color_slot(3, PL_WOLVERINE, 3, 2, NULL, 0);
    host_color_slot(5, PL_RYU, 5, 1, factory, 0); /* No corresponding design. */
    expect_untouched(dest, raw);

    host_color_slot(0, PL_WOLVERINE, 0, 2, factory, 0);
    host_color_clear();
    expect_untouched(dest, raw);
}

static void test_native_effects(void) {
    static const uint16_t dim_base[BANK_SIZE] = {
        [0] = 0xf733, [1] = 0x9731, [2] = 0x0556, [3] = 0xf777, [10] = 0xf575
    };
    uint16_t raw[PALETTE_SIZE], dest[PALETTE_SIZE], expected[PALETTE_SIZE];
    paint(raw, 0x8eee);
    delta_count = 0;
    host_color_clear();
    edit(PL_HAYATO, 4, 1, 0x08f5);
    edit(PL_HAYATO, 4, 17, 0x0e03);
    host_color_slot(2, PL_HAYATO, 4, 2, factory, 0);

    set_bank(raw, 2, 0, factory);
    set_bank(raw, 2, 1, factory + BANK_SIZE);
    raw[work_row(2, 0) + 3] = 0xffff; /* A changed row keeps its native flash. */
    memcpy(expected, raw, sizeof expected);
    expected[work_row(2, 1) + 1] = 0xce03;
    CHECK(host_color_render(dest, raw));
    CHECK(memcmp(dest, expected, sizeof dest) == 0);

    set_bank(raw, 2, 0, dim_base);
    raw[work_row(2, 1) + 5] = 0xff00; /* A transformed bank besides the dimmed body. */
    memcpy(expected, raw, sizeof expected);
    expected[work_row(2, 0) + 1] = 0x9472;
    CHECK(host_color_render(dest, raw));
    CHECK(memcmp(dest, expected, sizeof dest) == 0);
    raw[work_row(2, 0)] = 0x0000; /* Even protected entries must match for a row to qualify. */
    expect_untouched(dest, raw);

    set_bank(raw, 2, 0, factory);
    set_bank(raw, 2, 1, factory + BANK_SIZE);
    memcpy(expected, raw, sizeof expected);
    expected[work_row(2, 0) + 1] = 0x98f5;
    expected[work_row(2, 1) + 1] = 0xce03;
    CHECK(host_color_render(dest, raw));
    CHECK(memcmp(dest, expected, sizeof dest) == 0);

    delta_count = 0;
    edit(PL_HAYATO, 4, 1, 0x0f72); /* The native half intensity discards these RGB differences. */
    host_color_slot(2, PL_HAYATO, 4, 2, factory, 0);
    set_bank(raw, 2, 0, dim_base);
    expect_untouched(dest, raw);
}

static void test_shine(void) {
    uint16_t raw[PALETTE_SIZE], dest[PALETTE_SIZE], expected[PALETTE_SIZE], animated[BANK_SIZE];
    const int slot = 3;
    delta_count = 0;
    host_color_clear();
    edit(PL_SILVER_SAMURAI, 1, 1, 0x02be);
    edit(PL_SILVER_SAMURAI, 1, 3, 0x0fff);
    host_color_slot(slot, PL_SILVER_SAMURAI, 1, 1, factory, 0);
    paint(raw, 0xcccc);
    memcpy(animated, factory, sizeof animated);
    animated[1] = 0x8b97; /* Source RGB e73 to b97, edited RGB 2be to 0df. */
    animated[3] = 0x0eee; /* Never make an invisible effect visible. */
    animated[10] = 0xf222;
    set_bank(raw, slot, 0, animated);
    set_bank(raw, slot, 1, animated);
    set_bank(raw, slot - 1, 0, animated);
    expect_untouched(dest, raw);
    host_color_shine(slot, animated);
    memcpy(expected, raw, sizeof expected);
    expected[work_row(slot, 0) + 1] = 0x80df;
    CHECK(host_color_render(dest, raw) && !memcmp(dest, expected, sizeof dest));
    CHECK(raw[work_row(slot, 0) + 1] == 0x8b97);
    for (int i = 0; i < BANK_SIZE; ++i)
        animated[i] = (animated[i] & 0xf000) | ((animated[i] >> 1) & 0x0777);
    set_bank(raw, slot, 0, animated);
    CHECK(host_color_render(dest, raw) && dest[work_row(slot, 0) + 1] == 0x8067);
    host_color_slot(slot, PL_SILVER_SAMURAI, 1, 1, factory, 1);
    expect_untouched(dest, raw);
}

static void test_clash(void) {
    uint16_t colors[6 * FACTORY_STRIDE] = {0};
    uint16_t *first = colors + FACTORY_STRIDE, *second = colors + 5 * FACTORY_STRIDE;
    memcpy(first, factory, sizeof factory);
    memcpy(second, factory, sizeof factory);
    delta_count = 0;
    CHECK(!host_color_clash(PL_BONE_WOLVERINE, 1, 5, 2, colors, 0x3f));

    second[0] = 0x0000;
    second[1] = 0x9555;
    second[2] = 0x0456;
    second[16] = 0x0000;
    second[18] = 0x0fab;
    second[32] = 0xffff;
    edit(PL_BONE_WOLVERINE, 1, 1, 0x0555);
    CHECK(host_color_clash(PL_BONE_WOLVERINE, 1, 5, 2, colors, 0x3f));
    CHECK(host_color_clash(PL_BONE_WOLVERINE, 5, 1, 2, colors, 0x3f));
    /* A borrowed original still participates in comparisons. A locked design cannot. */
    CHECK(host_color_clash(PL_BONE_WOLVERINE, 1, 5, 2, colors, 1u << 1));
    CHECK(!host_color_clash(PL_BONE_WOLVERINE, 1, 5, 2, colors, 1u << 5));
    CHECK(first[1] == 0x9e73 && second[1] == 0x9555);

    second[17] = 0xc234;
    CHECK(!host_color_clash(PL_BONE_WOLVERINE, 1, 5, 2, colors, 0x3f));
    CHECK(host_color_clash(PL_BONE_WOLVERINE, 1, 5, 1, colors, 0x3f));
    edit(PL_BONE_WOLVERINE, 5, 17, 0x0741);
    CHECK(host_color_clash(PL_BONE_WOLVERINE, 1, 5, 2, colors, 0x3f));

    second[17] = 0x4234;
    CHECK(!host_color_clash(PL_BONE_WOLVERINE, 1, 5, 2, colors, 0x3f));
    second[17] = 0xc234;
    second[2] = 0x1456;
    CHECK(!host_color_clash(PL_BONE_WOLVERINE, 1, 5, 2, colors, 0x3f));

    CHECK(!host_color_clash(PL_BONE_WOLVERINE, 1, 1, 2, colors, 0x3f));
    CHECK(!host_color_clash(PL_BONE_WOLVERINE, 1, 6, 2, colors, 0x3f));
    CHECK(!host_color_clash(PL_BONE_WOLVERINE, -1, 5, 2, colors, 0x3f));
    CHECK(!host_color_clash(PL_BONE_WOLVERINE, 1, 5, 0, colors, 0x3f));
    CHECK(!host_color_clash(PL_BONE_WOLVERINE, 1, 5, 2, NULL, 0x3f));
    CHECK(!host_color_clash(PL_ABYSS3, 1, 5, 2, colors, 0x3f));
    CHECK(!host_color_clash(PL_WOLVERINE, 1, 5, 2, colors, 0x3f));
}

int main(void) {
    test_slots();
    test_native_effects();
    test_shine();
    test_clash();
    puts("Color Edit display: ok");
    return 0;
}
