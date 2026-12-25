/* Disc-free Color Edit storage checks. Each run uses a private directory. */
#include "color_store.h"
#include "fighter.h"

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

#define CHECK(condition) do { if (!(condition)) fail(__LINE__, #condition); } while (0)

static char directory[] = "/tmp/mvc2 Color Edit-XXXXXX";
static char path[sizeof directory + sizeof "/umvc2_colors.json"];
static const uint16_t factory[32] = {
    [0] = 0xf234, [1] = 0x9123, [2] = 0x0123, [4] = 0xe678, [15] = 0xfabc,
    [16] = 0xa678, [17] = 0xc888, [18] = 0x0abc, [31] = 0xefff
};

static void fail(int line, const char *condition) {
    fprintf(stderr, "line %d: %s\n", line, condition);
    exit(1);
}

static void cleanup(void) {
    color_store_reset();
    unlink(path);
    rmdir(directory);
}

static void put(const char *text) {
    FILE *file = fopen(path, "wb");
    CHECK(file);
    CHECK(fputs(text, file) >= 0);
    CHECK(fclose(file) == 0);
}

static void get(char text[4096]) {
    FILE *file = fopen(path, "rb");
    CHECK(file);
    size_t size = fread(text, 1, 4095, file);
    CHECK(feof(file) && !ferror(file));
    CHECK(fclose(file) == 0);
    text[size] = '\0';
}

static void check_disk(const char *expected) {
    char text[4096];
    get(text);
    CHECK(strcmp(text, expected) == 0);
}

static void make_draft(uint16_t draft[32]) {
    memcpy(draft, factory, sizeof factory);
    draft[0] = 0xf789;
    draft[1] = 0x1000;
    draft[2] = 0xf456;
    draft[3] = 0xf567;
    draft[4] = 0x3678;
    draft[16] = 0xa789;
    draft[17] = 0x0321;
    draft[18] = 0xffff;
    draft[31] = 0x3fff;
}

static void applied(const char *profile, int fighter, int index, int banks,
                    uint16_t first, uint16_t second) {
    uint16_t palette[32], expected[32];
    memcpy(palette, factory, sizeof palette);
    memcpy(expected, factory, sizeof expected);
    expected[1] = first;
    expected[17] = second;
    color_store_apply(profile, fighter, index, palette, banks);
    CHECK(memcmp(palette, expected, sizeof palette) == 0);
}

static void test_profiles_and_restore(void) {
    uint16_t draft[32];
    char text[4096];

    CHECK(color_store_load(path));
    CHECK(!color_store_has("A1", PL_SENTINEL, 4));
    make_draft(draft);
    CHECK(color_store_save("A1", PL_SENTINEL, 4, factory, draft, 2));
    CHECK(color_store_has("A1", PL_SENTINEL, 4));
    applied("A1", PL_SENTINEL, 4, 2, 0x9000, 0xc321);
    applied("A1", PL_SENTINEL, 4, 1, 0x9000, factory[17]);
    get(text);
    CHECK(strcmp(text, "{\n  \"version\": 1,\n  \"changes\": [\n"
                       "    [\"A1\", 52, 4, 0, 1, 0],\n"
                       "    [\"A1\", 52, 4, 1, 1, 801]\n  ]\n}\n") == 0);

    /* A relocked extra resolves to another index. Its design stays stored. */
    applied("A1", PL_SENTINEL, 2, 2, factory[1], factory[17]);
    applied("A2", PL_SENTINEL, 4, 2, factory[1], factory[17]);
    draft[1] = 0x4567;
    CHECK(color_store_save("A2", PL_SENTINEL, 4, factory, draft, 2));
    CHECK(color_store_save("A1", PL_SENTINEL, 2, factory, draft, 2));
    CHECK(color_store_save("A1", PL_WOLVERINE, 4, factory, draft, 2));
    draft[1] = 0x3abc;
    CHECK(color_store_save("A1", PL_BONE_WOLVERINE, 4, factory, draft, 2));

    color_store_reset();
    CHECK(!color_store_has("A1", PL_SENTINEL, 4));
    CHECK(!color_store_save("A1", PL_SENTINEL, 4, factory, draft, 2));
    CHECK(color_store_load(path));
    applied("A1", PL_SENTINEL, 4, 2, 0x9000, 0xc321);
    applied("A2", PL_SENTINEL, 4, 2, 0x9567, 0xc321);
    applied("A1", PL_SENTINEL, 2, 2, 0x9567, 0xc321);
    applied("A1", PL_WOLVERINE, 4, 2, 0x9567, 0xc321);
    applied("A1", PL_BONE_WOLVERINE, 4, 2, 0x9abc, 0xc321);

    CHECK(color_store_save("A1", PL_SENTINEL, 4, factory, factory, 1));
    applied("A1", PL_SENTINEL, 4, 2, factory[1], 0xc321);
    CHECK(color_store_save("A1", PL_SENTINEL, 4, factory, factory, 2));
    CHECK(!color_store_has("A1", PL_SENTINEL, 4));
    CHECK(color_store_load(path));
    applied("A1", PL_SENTINEL, 4, 2, factory[1], factory[17]);
    applied("A2", PL_SENTINEL, 4, 2, 0x9567, 0xc321);
    applied("A1", PL_SENTINEL, 2, 2, 0x9567, 0xc321);
    applied("A1", PL_WOLVERINE, 4, 2, 0x9567, 0xc321);
    applied("A1", PL_BONE_WOLVERINE, 4, 2, 0x9abc, 0xc321);
}

static void test_invalid_entries(void) {
    static const char mixed[] =
        "{\"changes\":[[\"A1\",52,4,0,1,2748], [\"other-2_x\",52,4,1,1,291],"
        "[\"A1\",52,4,1,1,2048], [\"A1\",52,4,0,1,99999999999999999999999999],"
        "[\"A1\",52,4,0,0,17], [\"A1\",52,4,1,0,17], [\"A1\",52,4,0,2,17],"
        "[\"A1\",24,4,0,1,17], [\"A1\",59,4,0,1,17], [\"A1\",52,6,0,1,17],"
        "[\"A1\",52,-1,0,1,17], [\"A1\",52,4,2,1,17], [\"A1\",52,4,0,16,17],"
        "[\"A1\",52,4,0,1,17.5], [\"A1\",52,4,0,1,17e0], [\"A1\",52,4,0,1,17,18],"
        "[\"A/1\",52,4,0,1,17], [\"\",52,4,0,1,17], [\"a1\",52,4,0,1,5],"
        "[\"A\\u0031\",52,4,0,1,801], {\"a\": false, \"b\": [true, null]}, [], \"bad\xE2\x98\x83\"],"
        "\"version\":1}";
    char text[4096];

    put(mixed);
    CHECK(color_store_load(path));
    applied("A1", PL_SENTINEL, 4, 2, 0x9321, 0xc800);
    applied("other-2_x", PL_SENTINEL, 4, 2, factory[1], 0xc123);
    applied("a1", PL_SENTINEL, 4, 2, 0x9005, factory[17]);
    CHECK(!color_store_has("A1", PL_ABYSS1, 4));
    CHECK(!color_store_has("A1", PL_SENTINEL, 6));
    CHECK(!color_store_save("A1", PL_ABYSS2, 4, factory, factory, 2));
    CHECK(!color_store_save("A/1", PL_SENTINEL, 4, factory, factory, 2));
    CHECK(!color_store_save("A1", PL_SENTINEL, 4, factory, factory, 0));
    CHECK(!color_store_save("A1", PL_SENTINEL, 4, factory, factory, 3));
    CHECK(color_store_save("A1", PL_RYU, 0, factory, factory, 1));
    get(text);
    CHECK(strstr(text, "999999999999") == NULL);
    CHECK(color_store_load(path));
    applied("A1", PL_SENTINEL, 4, 2, 0x9321, 0xc800);
    applied("other-2_x", PL_SENTINEL, 4, 2, factory[1], 0xc123);
}

static void test_io_and_retry(void) {
    static const char *const bad_files[] = {
        "{\"version\":2,\"changes\":[]}", "{\"version\":1,\"changes\":[",
        "{\"version\":1,\"changes\":[[\"A1\",52,4,0,1,0],]}",
        "{\"version\":01,\"changes\":[]}", "{\"version\":1,\"changes\":[]}junk",
        "{\"version\":1,\"changes\":[],\"version\":1}",
        "{\"version\":1,\"changes\":[\"\xE2\x98\"]}", "", "{}"
    };
    uint16_t draft[32], draft_snapshot[32];
    char original[4096];

    get(original);
    CHECK(color_store_load(path));
    make_draft(draft);
    memcpy(draft_snapshot, draft, sizeof draft_snapshot);
    CHECK(chmod(path, 0444) == 0);
    CHECK(!color_store_save("A1", PL_SENTINEL, 4, factory, draft, 2));
    CHECK(memcmp(draft, draft_snapshot, sizeof draft) == 0);
    check_disk(original);
    applied("A1", PL_SENTINEL, 4, 2, 0x9321, 0xc800);
    CHECK(chmod(path, 0600) == 0);

    int lock = open(directory, O_RDONLY | O_DIRECTORY);
    CHECK(lock >= 0 && flock(lock, LOCK_EX | LOCK_NB) == 0);
    CHECK(!color_store_save("A1", PL_SENTINEL, 4, factory, draft, 2));
    check_disk(original);
    CHECK(close(lock) == 0);
    CHECK(color_store_save("A1", PL_SENTINEL, 4, factory, draft, 2));
    applied("A1", PL_SENTINEL, 4, 2, 0x9000, 0xc321);

    /* A replaced file may add a palette after this process had loaded it. */
    put("{\"version\":1,\"changes\":[[\"A2\",58,5,0,1,2748]]}");
    CHECK(color_store_save("A1", PL_SENTINEL, 4, factory, draft, 2));
    applied("A2", PL_SERVBOT, 5, 1, 0x9abc, factory[17]);
    for (size_t i = 0; i < sizeof bad_files / sizeof *bad_files; ++i) {
        put(bad_files[i]);
        CHECK(!color_store_save("A1", PL_SENTINEL, 4, factory, draft, 2));
        check_disk(bad_files[i]);
        CHECK(!color_store_load(path));
        CHECK(!color_store_has("A1", PL_SENTINEL, 4));
        CHECK(!color_store_save("A1", PL_SENTINEL, 4, factory, draft, 2));
        check_disk(bad_files[i]);
    }

    put("{\"version\":1,\"changes\":[]}");
    CHECK(color_store_save("A1", PL_SENTINEL, 4, factory, draft, 2));
    applied("A1", PL_SENTINEL, 4, 2, 0x9000, 0xc321);
}

int main(void) {
    CHECK(mkdtemp(directory));
    CHECK(atexit(cleanup) == 0);
    snprintf(path, sizeof path, "%s/umvc2_colors.json", directory);
    test_profiles_and_restore();
    test_invalid_entries();
    test_io_and_retry();
    puts("Color Edit storage: ok");
    return 0;
}
