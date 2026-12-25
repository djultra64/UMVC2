/* Exercise manual VMU exports against a temporary card. */
#include <sys/stat.h>
#include <unistd.h>

#include "../port/dc/dc_vmu.c"

#define CHECK(expr) do { \
    if (!(expr)) { \
        fprintf(stderr, "%d: %s\n", __LINE__, #expr); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

int host_saves_off;

void host_log(const char *fmt, ...) {
    (void)fmt;
}

void host_clock(struct tm *clock) {
    *clock = (struct tm){ .tm_year = 126, .tm_mon = 11, .tm_mday = 14, .tm_wday = 1 };
}

const char *host_save_path(const char *name) {
    (void)name;
    CHECK(0 && "expected a temporary VMU path");
    return NULL;
}

void board_at_frame(void (*fn)(void)) {
    (void)fn;
}

static void read_card_image(const char *filename, Uint8 *output) {
    FILE *file = fopen(filename, "rb");
    CHECK(file != NULL);
    CHECK(fread(output, 1, sizeof card, file) == sizeof card);
    CHECK(fgetc(file) == EOF && !ferror(file));
    CHECK(fclose(file) == 0);
}

static void check_export(const Uint8 *system, const Uint8 *template, const Uint8 *data) {
    const Uint8 *sys_entry = find("SYS");
    const Uint8 *exec_entry = find("VS.COM");
    CHECK(sys_entry && sys_entry[0] == TYPE_DATA && get16(sys_entry + 0x18) == 1);
    CHECK(memcmp(block(file_block(sys_entry, 0)), system, BLOCK) == 0);
    CHECK(exec_entry && exec_entry[0] == TYPE_GAME && get16(exec_entry + 0x18) == 64);
    CHECK(exec_entry[1] == 0xff && get16(exec_entry + 0x1a) == 1);
    for (int b = 0; b < 64; ++b) {
        const Uint8 *expected = b == 5 ? data : template + b * BLOCK;
        CHECK(memcmp(block(file_block(exec_entry, b)), expected, BLOCK) == 0);
    }
}

int main(void) {
    char directory[] = "/tmp/mvc2-export-test-XXXXXX";
    char filename[256];
    static Uint8 old_image[sizeof card], disk_image[sizeof card], template[64 * BLOCK];
    Uint8 system[BLOCK], data[BLOCK];
    BUS_TIME time = { 2026, 12, 14, 12, 30, 0, 1 };
    int writes;

    CHECK(mkdtemp(directory) != NULL);
    CHECK(snprintf(filename, sizeof filename, "%s/export.vmu", directory) > 0);
    CHECK(setenv("MVC2_FRAMES", "1", 1) == 0);
    CHECK(setenv("MVC2_VMU", filename, 1) == 0);
    CHECK(unsetenv("MVC2_VMU_LATER") == 0);
    CHECK(buInit(BUD_CAPACITY_128KB, 1, NULL, NULL) == 0);
    memset(system, 0x12, BLOCK);
    CHECK(buSaveFile(0, "SYS", system, 1, &time, 0) == 0);
    /* Start with a valid fragmented card where block zero belongs to SYS. */
    Uint8 *sys = find("SYS");
    CHECK(sys != NULL);
    int previous = get16(sys + 2);
    CHECK(previous > 0 && previous < USER_BLOCKS);
    memcpy(block(0), block(previous), BLOCK);
    set_fat(previous, FAT_FREE);
    set_fat(0, FAT_END);
    put16(sys + 2, 0);
    CHECK(save_card() == BUD_ERR_OK);
    CHECK(exec_free() == 0 && free_blocks() >= 64);
    read_card_image(filename, old_image);

    for (int b = 0; b < 64; ++b)
        memset(template + b * BLOCK, b + 1, BLOCK);
    memset(system, 0x34, BLOCK);
    memset(data, 0x56, BLOCK);
    writes = ndone;

    /* A rejected system update cannot allocate the template or modify the card. */
    CHECK(!host_profile_export("SYS", system, 2, "VS.COM", template, data));
    CHECK(!find("VS.COM") && !memcmp(card, old_image, sizeof card));
    CHECK(ndone == writes);

    /* Failing the first export leaves the on-disk SYS and directory unchanged. */
    CHECK(chmod(filename, 0444) == 0);
    CHECK(!host_profile_export("SYS", system, 1, "VS.COM", template, data));
    CHECK(ndone == writes);
    CHECK(!dc_vmu_tick());
    read_card_image(filename, disk_image);
    CHECK(memcmp(old_image, disk_image, sizeof card) == 0);
    check_export(system, template, data);

    /* Retry writes the newest complete export without replaying the purchase. */
    memset(system, 0x78, BLOCK);
    memset(data, 0x9a, BLOCK);
    CHECK(!host_profile_export("SYS", system, 1, "VS.COM", NULL, data));
    read_card_image(filename, disk_image);
    CHECK(memcmp(old_image, disk_image, sizeof card) == 0);
    CHECK(chmod(filename, 0600) == 0);
    CHECK(dc_vmu_flush());
    CHECK(ndone == writes);
    CHECK(buExit() == 0);
    CHECK(buInit(BUD_CAPACITY_128KB, 1, NULL, NULL) == 0);
    check_export(system, template, data);
    CHECK(buExit() == 0);

    CHECK(unlink(filename) == 0);
    CHECK(rmdir(directory) == 0);
    return EXIT_SUCCESS;
}
