/* Exercise the Dreamcast backup library using only temporary VMU images. */
#include <errno.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../port/dc/dc_vmu.c"

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

enum { IMAGE_SIZE = 128 * 1024 };

_Static_assert(sizeof card == IMAGE_SIZE, "VMU images are 128 KiB");

int host_saves_off;

static void (*frame_callback)(void);
static int callback_count, callback_op, callback_status;
static BUS_TIME timestamp = { 2026, 12, 14, 12, 30, 0, 1 };
static Uint8 image[IMAGE_SIZE + 1], actual[IMAGE_SIZE + 1];

void host_log(const char* fmt, ...) {
    (void)fmt;
}

void host_clock(struct tm* clock) {
    *clock = (struct tm){ .tm_year = 126, .tm_mon = 11, .tm_mday = 14, .tm_wday = 1 };
}

const char* host_save_path(const char* name) {
    (void)name;
    CHECK(0 && "the harness must use a temporary save path");
    return NULL;
}

void board_at_frame(void (*fn)(void)) {
    frame_callback = fn;
}

static int record_callback(int drive, int op, int status, int reserved) {
    CHECK(drive == 0);
    CHECK(reserved == 0);
    callback_count++;
    callback_op = op;
    callback_status = status;
    return 0;
}

static int receive_callback(int op) {
    CHECK(callback_count == 0);
    CHECK(frame_callback != NULL);
    frame_callback();
    CHECK(callback_count == 1);
    CHECK(callback_op == op);
    callback_count = 0;
    return callback_status;
}

static void open_card(const char* filename, int connected) {
    CHECK(setenv("MVC2_VMU", filename, 1) == 0);
    CHECK(buInit(BUD_CAPACITY_128KB, 1, NULL, NULL) == 0);
    CHECK(buSetCompleteCallback(record_callback) == 0);
    if (connected) {
        CHECK(receive_callback(BUD_OP_CONNECT) == BUD_CAPACITY_128KB);
    } else {
        CHECK(frame_callback != NULL);
        frame_callback();
        CHECK(callback_count == 0);
    }
    CHECK(buMountDisk(0, NULL, 0) == 0);
    CHECK(receive_callback(BUD_OP_MOUNT) == (connected ? BUD_ERR_OK : BUD_ERR_NO_DISK));
}

static void close_card(void) {
    CHECK(buExit() == 0);
    CHECK(frame_callback == NULL);
}

static void make_path(char* output, size_t capacity, const char* parent, const char* child) {
    int length = snprintf(output, capacity, "%s/%s", parent, child);
    CHECK(length >= 0 && (size_t)length < capacity);
}

static void expect_missing(const char* filename) {
    struct stat info;
    CHECK(lstat(filename, &info) == -1 && errno == ENOENT);
}

static void write_image(const char* filename, size_t size) {
    FILE* file = fopen(filename, "wb");
    CHECK(file != NULL);
    CHECK(fwrite(image, 1, size, file) == size);
    CHECK(fclose(file) == 0);
}

static void read_image(const char* filename, Uint8* buffer, size_t size) {
    FILE* file = fopen(filename, "rb");
    CHECK(file != NULL);
    CHECK(fread(buffer, 1, size, file) == size);
    CHECK(fgetc(file) == EOF && !ferror(file));
    CHECK(fclose(file) == 0);
}

static void expect_image(const char* filename, size_t size) {
    read_image(filename, actual, size);
    CHECK(memcmp(image, actual, size) == 0);
}

static void check_card_file(const char* name, const Uint8* expected, int blocks) {
    static Uint8 payload[USER_BLOCKS * BLOCK];
    CHECK(buGetFileSize(0, name) == blocks);
    memset(payload, 0, sizeof payload);
    CHECK(buLoadFile(0, name, payload, blocks) == 0);
    CHECK(receive_callback(BUD_OP_LOADFILE) == BUD_ERR_OK);
    CHECK(memcmp(payload, expected, (size_t)blocks * BLOCK) == 0);
}

static void test_data_and_full_card(const char* filename) {
    static Uint8 payload[USER_BLOCKS * BLOCK];
    BUS_FILEINFO info;
    int index;

    for (index = 0; index < USER_BLOCKS; index++) {
        memset(payload + index * BLOCK, index + 1, BLOCK);
    }
    open_card(filename, 1);
    expect_missing(filename);
    CHECK(buGetDiskFree(0, 0) == USER_BLOCKS);
    CHECK(buSaveFile(0, "DATA", payload, USER_BLOCKS, &timestamp, 0xff) == 0);
    CHECK(receive_callback(BUD_OP_SAVEFILE) == BUD_ERR_OK);
    CHECK(buGetDiskFree(0, 0) == 0);
    read_image(filename, image, IMAGE_SIZE);
    CHECK(buSaveFile(0, "EXTRA", payload, 1, &timestamp, 0) == 0);
    CHECK(receive_callback(BUD_OP_SAVEFILE) == BUD_ERR_DISK_FULL);
    CHECK(buIsExistFile(0, "EXTRA") == BUD_ERR_FILE_NOT_FOUND);
    expect_image(filename, IMAGE_SIZE);
    close_card();

    open_card(filename, 1);
    CHECK(buGetDiskFree(0, 0) == 0);
    CHECK(buGetFileInfo(0, "DATA", &info) == BUD_ERR_OK);
    CHECK(info.filesize == sizeof payload && info.blocks == USER_BLOCKS);
    CHECK(info.type == 0 && info.copyflag == 0xff && info.headerofs == 0);
    CHECK(info.time.year == timestamp.year && info.time.month == timestamp.month);
    CHECK(info.time.day == timestamp.day && info.time.minute == timestamp.minute);
    check_card_file("DATA", payload, USER_BLOCKS);
    close_card();
}

static void test_exec_and_defrag(const char* filename) {
    Uint8 executable[2 * BLOCK], data[2 * BLOCK], other[BLOCK];
    const Uint8* data_entry;
    const Uint8* other_entry;
    char name[13];

    memset(executable, 0xe1, sizeof executable);
    memset(data, 0xd2, sizeof data);
    memset(other, 0xaf, sizeof other);
    open_card(filename, 1);
    CHECK(buSaveExecFile(0, "EXEC", executable, 2, &timestamp, 0) == 0);
    CHECK(receive_callback(BUD_OP_SAVEEXECFILE) == BUD_ERR_OK);
    CHECK(buSaveExecFile(0, "SECOND", executable, 2, &timestamp, 0) == 0);
    CHECK(receive_callback(BUD_OP_SAVEEXECFILE) == BUD_ERR_EXECFILE_EXIST);

    memset(executable + BLOCK, 0x39, BLOCK);
    CHECK(buRewriteExecFile(0, "EXEC", executable + BLOCK, 1, 1) == 0);
    CHECK(receive_callback(BUD_OP_REWRITEEXECFILE) == BUD_ERR_OK);
    CHECK(buSaveFile(0, "DATA", data, 2, &timestamp, 0) == 0);
    CHECK(receive_callback(BUD_OP_SAVEFILE) == BUD_ERR_OK);
    CHECK(buSaveFile(0, "OTHER", other, 1, &timestamp, 0) == 0);
    CHECK(receive_callback(BUD_OP_SAVEFILE) == BUD_ERR_OK);
    CHECK(buSaveFile(0, "DATA", data, 1, &timestamp, 0) == 0);
    CHECK(receive_callback(BUD_OP_SAVEFILE) == BUD_ERR_OK);

    /* Shrinking DATA left a free block between DATA and OTHER. */
    data_entry = find("DATA");
    other_entry = find("OTHER");
    CHECK(data_entry != NULL && other_entry != NULL);
    CHECK(get16(data_entry + 2) == USER_BLOCKS - 1);
    CHECK(get16(other_entry + 2) == USER_BLOCKS - 3);
    CHECK(fat(USER_BLOCKS - 2) == FAT_FREE);
    CHECK(buDefragDisk(0, NULL) == 0);
    CHECK(receive_callback(BUD_OP_DEFRAGDISK) == BUD_ERR_OK);
    CHECK(get16(other_entry + 2) == USER_BLOCKS - 2);
    CHECK(fat(USER_BLOCKS - 3) == FAT_FREE);
    close_card();

    open_card(filename, 1);
    CHECK(buFindExecFile(0, name) == BUD_ERR_OK);
    CHECK(strcmp(name, "EXEC") == 0);
    check_card_file("EXEC", executable, 2);
    check_card_file("DATA", data, 1);
    check_card_file("OTHER", other, 1);
    close_card();
}

static void try_save_without_card(const char* filename) {
    Uint8 payload[BLOCK] = { 0x28 };

    open_card(filename, 0);
    /* An unreadable local card still requires a boot warning. */
    CHECK(host_profile_disabled() == host_saves_off);
    CHECK(buGetDiskFree(0, 0) == BUD_ERR_NO_DISK);
    CHECK(buSaveFile(0, "REJECTED", payload, 1, &timestamp, 0) == 0);
    CHECK(receive_callback(BUD_OP_SAVEFILE) == BUD_ERR_NO_DISK);
    close_card();
}

static void test_invalid_cards(const char* directory, const char* valid_card) {
    char filename[256];
    struct stat info;
    int first_block;

    make_path(filename, sizeof filename, directory, "invalid.vmu");
    read_image(valid_card, image, IMAGE_SIZE);
    write_image(filename, IMAGE_SIZE);
    CHECK(chmod(filename, 0000) == 0);
    try_save_without_card(filename);
    CHECK(chmod(filename, 0600) == 0);
    expect_image(filename, IMAGE_SIZE);
    write_image(filename, IMAGE_SIZE - 1);
    try_save_without_card(filename);
    expect_image(filename, IMAGE_SIZE - 1);

    image[IMAGE_SIZE] = 0x66;
    write_image(filename, IMAGE_SIZE + 1);
    try_save_without_card(filename);
    expect_image(filename, IMAGE_SIZE + 1);

    image[ROOT * BLOCK] ^= 0xff;
    write_image(filename, IMAGE_SIZE);
    try_save_without_card(filename);
    expect_image(filename, IMAGE_SIZE);
    image[ROOT * BLOCK] ^= 0xff;

    /* A file chain loops back to its first block on an otherwise valid image. */
    first_block = get16(image + DIR * BLOCK + 2);
    put16(image + FAT * BLOCK + 2 * first_block, first_block);
    write_image(filename, IMAGE_SIZE);
    try_save_without_card(filename);
    expect_image(filename, IMAGE_SIZE);
    CHECK(unlink(filename) == 0);

    /* Opening a self-referential symlink fails even when the test runs as root. */
    CHECK(symlink("invalid.vmu", filename) == 0);
    try_save_without_card(filename);
    CHECK(lstat(filename, &info) == 0 && S_ISLNK(info.st_mode));
    CHECK(unlink(filename) == 0);

    CHECK(mkdir(filename, 0700) == 0);
    try_save_without_card(filename);
    CHECK(lstat(filename, &info) == 0 && S_ISDIR(info.st_mode));
    CHECK(rmdir(filename) == 0);
}

static void test_retry(const char* directory) {
    char parent[256], moved[256], filename[256], old_filename[256];
    Uint8 payload[BLOCK] = { 0x28 }, second[BLOCK] = { 0x65 };

    make_path(parent, sizeof parent, directory, "save");
    make_path(filename, sizeof filename, parent, "retry.vmu");
    make_path(moved, sizeof moved, directory, "moved");
    make_path(old_filename, sizeof old_filename, moved, "retry.vmu");

    open_card(filename, 1);
    CHECK(buSaveFile(0, "FIRST", payload, 1, &timestamp, 0) == 0);
    CHECK(receive_callback(BUD_OP_SAVEFILE) < 0);
    check_card_file("FIRST", payload, 1);
    CHECK(dc_vmu_flush() == 0);
    expect_missing(filename);
    CHECK(mkdir(parent, 0700) == 0);
    CHECK(dc_vmu_flush() == 1);
    read_image(filename, image, IMAGE_SIZE);

    CHECK(rename(parent, moved) == 0);
    CHECK(buSaveFile(0, "SECOND", second, 1, &timestamp, 0) == 0);
    CHECK(receive_callback(BUD_OP_SAVEFILE) < 0);
    check_card_file("FIRST", payload, 1);
    check_card_file("SECOND", second, 1);
    CHECK(dc_vmu_flush() == 0);
    expect_image(old_filename, IMAGE_SIZE);
    CHECK(rename(moved, parent) == 0);
    memcpy(image, card, IMAGE_SIZE);
    /* The caller owns the original buffer and may reuse it after completion. */
    second[0] = 0;
    CHECK(dc_vmu_flush() == 1);
    expect_image(filename, IMAGE_SIZE);
    CHECK(dc_vmu_flush() == 1);
    expect_image(filename, IMAGE_SIZE);
    close_card();

    second[0] = 0x65;
    open_card(filename, 1);
    check_card_file("FIRST", payload, 1);
    check_card_file("SECOND", second, 1);
    close_card();
    CHECK(unlink(filename) == 0);
    CHECK(rmdir(parent) == 0);
}

static void test_other_writer(const char *filename) {
    Uint8 payload[BLOCK] = { 0x75 };
    open_card(filename, 1);
    memcpy(image, card, IMAGE_SIZE);
    /* Another instance created a card while this process still had a blank one. */
    write_image(filename, IMAGE_SIZE);
    CHECK(buSaveFile(0, "LATE", payload, 1, &timestamp, 0) == 0);
    CHECK(receive_callback(BUD_OP_SAVEFILE) < 0);
    expect_image(filename, IMAGE_SIZE);
    CHECK(unlink(filename) == 0);
    CHECK(dc_vmu_flush());
    close_card();
    open_card(filename, 1);
    read_image(filename, image, IMAGE_SIZE);
    image[(USER_BLOCKS - 1) * BLOCK] ^= 1;
    write_image(filename, IMAGE_SIZE);
    CHECK(buSaveFile(0, "SECOND", payload, 1, &timestamp, 0) == 0);
    CHECK(receive_callback(BUD_OP_SAVEFILE) < 0);
    CHECK(!dc_vmu_flush());
    expect_image(filename, IMAGE_SIZE);
    close_card();
    CHECK(unlink(filename) == 0);
}

static void expect_no_callback(void) {
    CHECK(callback_count == 0);
    CHECK(frame_callback != NULL);
    frame_callback();
    CHECK(callback_count == 0);
}

static void test_profile_store(const char* filename) {
    enum { SYSTEM_BLOCKS = 3, EXEC_BLOCKS = 64, EXPORT_INDEX = 5 };
    static Uint8 executable[EXEC_BLOCKS * BLOCK];
    Uint8 system[SYSTEM_BLOCKS * BLOCK], exported[BLOCK], unrelated[BLOCK];
    int block;

    memset(system, 0x10, sizeof system);
    memset(exported, 0x20, sizeof exported);
    memset(unrelated, 0x30, sizeof unrelated);
    for (block = 0; block < EXEC_BLOCKS; ++block)
        memset(executable + block * BLOCK, block + 1, BLOCK);

    open_card(filename, 1);
    CHECK(buSaveFile(0, "SYSTEM", system, SYSTEM_BLOCKS, &timestamp, 0) == 0);
    CHECK(receive_callback(BUD_OP_SAVEFILE) == BUD_ERR_OK);
    CHECK(buSaveFile(0, "UNRELATED", unrelated, 1, &timestamp, 0) == 0);
    CHECK(receive_callback(BUD_OP_SAVEFILE) == BUD_ERR_OK);
    memset(system, 0x41, sizeof system);
    CHECK(host_profile_store("SYSTEM", system, SYSTEM_BLOCKS, "EXPORT", exported) == 1);
    expect_no_callback();
    close_card();

    open_card(filename, 1);
    check_card_file("SYSTEM", system, SYSTEM_BLOCKS);
    CHECK(buIsExistFile(0, "EXPORT") == BUD_ERR_FILE_NOT_FOUND);
    CHECK(buSaveExecFile(0, "EXPORT", executable, EXEC_BLOCKS, &timestamp, 0) == 0);
    CHECK(receive_callback(BUD_OP_SAVEEXECFILE) == BUD_ERR_OK);

    memset(system, 0x51, sizeof system);
    memset(exported, 0x52, sizeof exported);
    CHECK(host_profile_store("SYSTEM", system, SYSTEM_BLOCKS, "EXPORT", exported) == 1);
    expect_no_callback();
    close_card();

    open_card(filename, 1);
    memcpy(executable + EXPORT_INDEX * BLOCK, exported, BLOCK);
    check_card_file("SYSTEM", system, SYSTEM_BLOCKS);
    check_card_file("EXPORT", executable, EXEC_BLOCKS);
    check_card_file("UNRELATED", unrelated, 1);
    read_image(filename, image, IMAGE_SIZE);
    CHECK(chmod(filename, 0444) == 0);

    memset(system, 0x61, sizeof system);
    memset(exported, 0x62, sizeof exported);
    CHECK(host_profile_store("SYSTEM", system, SYSTEM_BLOCKS, "EXPORT", exported) == 0);
    expect_no_callback();
    expect_image(filename, IMAGE_SIZE);

    memset(system, 0x71, sizeof system);
    memset(exported, 0x72, sizeof exported);
    CHECK(host_profile_store("SYSTEM", system, SYSTEM_BLOCKS, "EXPORT", exported) == 0);
    expect_no_callback();
    expect_image(filename, IMAGE_SIZE);

    /* Retry owns the last full snapshot even if the caller reuses both buffers. */
    memset(system, 0, sizeof system);
    memset(exported, 0, sizeof exported);
    CHECK(chmod(filename, 0600) == 0);
    CHECK(dc_vmu_flush() == 1);
    expect_no_callback();
    close_card();

    memset(system, 0x71, sizeof system);
    memset(executable + EXPORT_INDEX * BLOCK, 0x72, BLOCK);
    open_card(filename, 1);
    check_card_file("SYSTEM", system, SYSTEM_BLOCKS);
    check_card_file("EXPORT", executable, EXEC_BLOCKS);
    check_card_file("UNRELATED", unrelated, 1);
    close_card();
}

static void test_deferred_and_disabled(const char* filename) {
    Uint8 payload[BLOCK] = { 0x75 };

    CHECK(setenv("MVC2_VMU_LATER", "1", 1) == 0);
    open_card(filename, 1);
    CHECK(buSaveFile(0, "LATER", payload, 1, &timestamp, 0) == 0);
    CHECK(receive_callback(BUD_OP_SAVEFILE) == BUD_ERR_OK);
    expect_missing(filename);
    check_card_file("LATER", payload, 1);
    CHECK(dc_vmu_flush() == 1);
    read_image(filename, image, IMAGE_SIZE);
    close_card();
    CHECK(unsetenv("MVC2_VMU_LATER") == 0);

    host_saves_off = 1;
    try_save_without_card(filename);
    CHECK(dc_vmu_flush() == 1);
    expect_image(filename, IMAGE_SIZE);
    host_saves_off = 0;

    open_card(filename, 1);
    check_card_file("LATER", payload, 1);
    close_card();
}

int main(void) {
    char directory[] = "/tmp/mvc2-vmu-test-XXXXXX";
    char data_card[256], exec_card[256], deferred_card[256], profile_card[256];

    CHECK(mkdtemp(directory) != NULL);
    CHECK(unsetenv("MVC2_FRAMES") == 0);
    CHECK(unsetenv("MVC2_VMU") == 0);
    CHECK(!host_profile_disabled());
    CHECK(setenv("MVC2_FRAMES", "1", 1) == 0);
    CHECK(host_profile_disabled());
    CHECK(unsetenv("MVC2_VMU_LATER") == 0);
    make_path(data_card, sizeof data_card, directory, "data.vmu");
    make_path(exec_card, sizeof exec_card, directory, "exec.vmu");
    make_path(deferred_card, sizeof deferred_card, directory, "deferred.vmu");
    make_path(profile_card, sizeof profile_card, directory, "profile.vmu");

    test_data_and_full_card(data_card);
    test_exec_and_defrag(exec_card);
    test_invalid_cards(directory, data_card);
    test_retry(directory);
    test_other_writer(deferred_card);
    test_deferred_and_disabled(deferred_card);
    test_profile_store(profile_card);

    CHECK(unlink(data_card) == 0);
    CHECK(unlink(exec_card) == 0);
    CHECK(unlink(deferred_card) == 0);
    CHECK(unlink(profile_card) == 0);
    CHECK(rmdir(directory) == 0);
    return EXIT_SUCCESS;
}
