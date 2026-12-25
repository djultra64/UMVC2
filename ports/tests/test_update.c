#include "update_data.h"
#include "update_install.h"

#include "monocypher.h"
#include "monocypher-ed25519.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static void version_test(void) {
    static const char* const versions[] = {
        "0.2.99", "0.3.2-1", "0.3.2-alpha", "0.3.2-alpha.1", "0.3.2-alpha.beta",
        "0.3.2-internal.9", "0.3.2-internal.11", "0.3.2", "0.3.10", "1.0.0",
        "99999999999999999999.0.0", "100000000000000000000.0.0",
    };
    static const char* const invalid[] = {
        "", "dev", "v0.3.2", "0.3", ".3.2", "00.3.2", "0.03.2", "0.3.02", "0.3.2.", "0.3.2-",
        "0.3.2-internal.01", "0.3.2-internal..2", "0.3.2+", "0.3.2+bad_thing", "0.3.2/incoming",
        "0.3.2-../x", "0.3.2-%2f", "0.3.2\n", "0.3.2-a\\b",
        "0.3.2-aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
    };
    for (size_t i = 0; i < sizeof versions / sizeof versions[0]; ++i) {
        assert(update_version_valid(versions[i]));
        for (size_t j = 0; j < sizeof versions / sizeof versions[0]; ++j) {
            int order = update_version_compare(versions[i], versions[j]);
            assert((order > 0) - (order < 0) == (i > j) - (i < j));
        }
    }
    for (size_t i = 0; i < sizeof invalid / sizeof invalid[0]; ++i)
        assert(!update_version_valid(invalid[i]));
    assert(update_version_valid("0.3.2+linux.001"));
    assert(!update_version_compare("0.3.2+linux.001", "0.3.2"));
    puts("SemVer ordering, equal builds and unsafe tags verified.");
}

#define RELEASE(tag, files) "{\"tag_name\":\"" tag "\",\"draft\":false,\"prerelease\":false,\"assets\":" files "}"
#define ASSETS(tag, id) "[{\"name\":\"umvc2-linux-" tag ".tar.gz\",\"id\":" #id ",\"size\":123456}," \
                        "{\"id\":91234,\"name\":\"umvc2-linux-" tag ".tar.gz.sig\"}]"
static void json_test(void) {
    static const char list[] =
        "[" RELEASE("0.3.2-internal.9", ASSETS("0.3.2-internal.9", 99)) ","
        "{\"draft\":true,\"prerelease\":false,\"tag_name\":\"100.0.0\",\"assets\":" ASSETS("100.0.0", 10) "},"
        "{\"draft\":false,\"prerelease\":true,\"tag_name\":\"90.0.0\",\"assets\":" ASSETS("90.0.0", 20) "},"
        RELEASE("0.3.2", "[]") ","
        RELEASE("0.3.2-internal.\\u0031\\u0031", ASSETS("0.3.2-internal.11", 9876543210)) ","
        RELEASE("0.3.2-internal.10", ASSETS("0.3.2-internal.10", 30)) ","
        RELEASE("0.3.2-../bad", ASSETS("0.3.2-../bad", 40)) ","
        "{\"body\":\"\\\"tag_name\\\":\\\"99.99.99\\\" \\uD83D\\uDE00\","
        "\"ignored\":[null,true,-1.2e+3,{\"key\":\"value\"}]} ]";
    UpdateRelease release = {0};
    assert(update_release_list(list, sizeof list - 1, "0.3.2-internal.9", NULL, &release) == 8);
    assert(!strcmp(release.version, "0.3.2-internal.11"));
    assert(release.package_id == 9876543210ull && release.signature_id == 91234 && release.package_bytes == 123456);
    release = (UpdateRelease){0};
    assert(update_release_list(list, sizeof list - 1, "0.3.2-internal.9", "0.3.2-internal.11", &release) == 8);
    assert(!strcmp(release.version, "0.3.2-internal.10"));
    release = (UpdateRelease){0};
    assert(update_release_list(list, sizeof list - 1, "0.3.2", NULL, &release) == 8 && !*release.version);
    static const char* const bad[] = {
        "", "{}", "[{\"body\":\"\\q\"}]", "[{\"body\":\"\\uD833\"}]", "[{\"body\":\"a\nb\"}]",
        "[{\"body\":\"\xc0\x80\"}]", "[{\"a\":01}]", "[{\"a\":true,}]", "[{}]garbage", "[",
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        assert(update_release_list(bad[i], strlen(bad[i]), "0.3.2", NULL, &release) == -1);
    assert(update_release_list("[]\0 ", 4, "0.3.2", NULL, &release) == -1);
    puts("Release selection, private asset IDs, draft and prerelease filtering, and malformed JSON verified.");
}

static void hex_write(char* out, const unsigned char* data, size_t size) {
    for (size_t i = 0; i < size; ++i) snprintf(out + i * 2, 3, "%02x", data[i]);
}

static void signature_test(void) {
    static const char payload[] = "test archive";
    static const char name[] = "umvc2-linux-0.3.2.tar.gz";
    static const char header[] = "umvc2-update\numvc2-linux-0.3.2.tar.gz\n";
    unsigned char seed[32] = {5}, key[32], secret[64], sig[64], message[sizeof header - 1 + 64];
    char signature[130], public_key[65];
    crypto_ed25519_key_pair(secret, key, seed);
    memcpy(message, header, sizeof header - 1);
    crypto_blake2b(message + sizeof header - 1, 64, (const unsigned char*)payload, sizeof payload - 1);
    crypto_ed25519_sign(sig, secret, message, sizeof message);
    crypto_wipe(secret, sizeof secret);
    hex_write(signature, sig, sizeof sig);
    hex_write(public_key, key, sizeof key);
    assert(update_signature(payload, sizeof payload - 1, name, signature, 128, public_key));
    signature[128] = '\n';
    assert(update_signature(payload, sizeof payload - 1, name, signature, 129, public_key));
    assert(!update_signature(payload, sizeof payload, name, signature, 129, public_key));
    assert(!update_signature(payload, sizeof payload - 1, "umvc2-linux-0.3.1.tar.gz", signature, 129, public_key));
    assert(!update_signature(payload, sizeof payload - 1, name, signature, 127, public_key));
    signature[0] = signature[0] == 'a' ? 'b' : 'a';
    assert(!update_signature(payload, sizeof payload - 1, name, signature, 129, public_key));
    puts("Valid Ed25519 accepted. Altered package, filename and signature rejected.");
}

static const unsigned char fake_image[64] = {
    0x7f, 'E', 'L', 'F', 1, 1, 1, 0, 'A', 'I', 2, [18] = 3, [63] = 42,
};
static const char tag[] = "0.3.2";
static const char app[] = "umvc2-linux-0.3.2/umvc2-0.3.2-i686.AppImage";

static void tar_header(unsigned char* h, const char* name, const char* prefix, int kind, size_t size) {
    memset(h, 0, 512);
    snprintf((char*)h, 100, "%s", name);
    snprintf((char*)h + 124, 12, "%011zo", size);
    memset(h + 148, ' ', 8);
    h[156] = (unsigned char)kind;
    memcpy(h + 257, "ustar\0" "00", 8);
    if (prefix) snprintf((char*)h + 345, 155, "%s", prefix);
    unsigned sum = 0;
    for (size_t i = 0; i < 512; ++i) sum += h[i];
    snprintf((char*)h + 148, 8, "%06o", sum);
}

static void tar_test(void) {
    unsigned char tar[512 * 6] = {0};
    const unsigned char* image;
    size_t size;
    tar_header(tar, app, NULL, '0', sizeof fake_image);
    memcpy(tar + 512, fake_image, sizeof fake_image);
    assert(update_tar_image(tar, sizeof tar, tag, &image, &size));
    assert(size == sizeof fake_image && !memcmp(image, fake_image, size));
    assert(!update_tar_image(tar, 512 * 3, tag, &image, &size));
    tar_header(tar + 1024, "../outside", "umvc2-linux-0.3.2", '0', 0);
    assert(!update_tar_image(tar, sizeof tar, tag, &image, &size));
    tar_header(tar + 1024, "/absolute", NULL, '0', 0);
    assert(!update_tar_image(tar, sizeof tar, tag, &image, &size));
    tar_header(tar + 1024, "umvc2-linux-0.3.2/link", NULL, '2', 0);
    assert(!update_tar_image(tar, sizeof tar, tag, &image, &size));
    tar_header(tar + 1024, "umvc2-linux-0.3.2/link", NULL, '1', 0);
    assert(!update_tar_image(tar, sizeof tar, tag, &image, &size));
    tar_header(tar + 1024, app, NULL, '0', sizeof fake_image);
    memcpy(tar + 1536, fake_image, sizeof fake_image);
    assert(!update_tar_image(tar, sizeof tar, tag, &image, &size));
    unsigned char gzip[18] = {0x1f, 0x8b, 8, 4};
    unsigned char* output = NULL;
    assert(!update_gunzip(gzip, sizeof gzip, &output, &size) && !output);
    puts("Valid AppImage entry accepted. Traversal, links, duplicates and incomplete archives refused.");
}

static int never_cancel(void* unused) { (void)unused; return 0; }

static int interrupt_swap(void* temp_backup) {
    if (access(temp_backup, F_OK) == 0) _exit(37);
    return 0;
}

static int image_byte(const char* path) {
    FILE* file = fopen(path, "rb");
    assert(file && fseek(file, 63, SEEK_SET) == 0);
    int byte = fgetc(file);
    assert(fclose(file) == 0);
    return byte;
}

static void swap_test(int symlinked) {
    char directory[] = "/tmp/umvc2-update-XXXXXX";
    assert(mkdtemp(directory));
    char path[96], alias[96], rollback[96], staged[96], temp_backup[96];
    snprintf(path, sizeof path, "%s/umvc2-0.3.1-i686.AppImage", directory);
    snprintf(alias, sizeof alias, "%s/Steam Game.AppImage", directory);
    snprintf(rollback, sizeof rollback, "%s/umvc2-0.3.1-i686.AppImage.old", directory);
    snprintf(staged, sizeof staged, "%s/umvc2-0.3.1-i686.AppImage.new", directory);
    snprintf(temp_backup, sizeof temp_backup, "%s/umvc2-0.3.1-i686.AppImage.old.new", directory);
    FILE* old = fopen(path, "wb");
    assert(old && fwrite(fake_image, 1, sizeof fake_image, old) == sizeof fake_image);
    assert(fclose(old) == 0 && chmod(path, 0755) == 0);
    assert(symlink(strrchr(path, '/') + 1, alias) == 0);
    UpdateTarget target;
    assert(update_find_target(symlinked ? alias : path, &target) && !strcmp(target.path, path));
    unsigned char newer[sizeof fake_image];
    memcpy(newer, fake_image, sizeof newer);
    newer[63] = 99;
    if (!symlinked) {
        pid_t child = fork();
        assert(child >= 0);
        if (!child) _exit(update_swap(&target, newer, sizeof newer, interrupt_swap, temp_backup) == 1 ? 12 : 11);
        int status;
        assert(waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 37);
        assert(image_byte(path) == 42 && image_byte(staged) == 99 && image_byte(temp_backup) == 42);
        puts("Interrupted process left the original AppImage launchable.");
    }
    assert(update_swap(&target, newer, sizeof newer, never_cancel, NULL) == 1);
    struct stat st;
    assert(lstat(alias, &st) == 0 && S_ISLNK(st.st_mode));
    assert(image_byte(alias) == 99 && image_byte(path) == 99 && image_byte(rollback) == 42);
    assert(access(staged, F_OK) && access(temp_backup, F_OK));
    assert(!update_swap(&target, fake_image, sizeof fake_image, never_cancel, NULL));
    assert(image_byte(alias) == 99 && image_byte(rollback) == 42);
    assert(!unlink(alias) && !unlink(path) && !unlink(rollback) && !rmdir(directory));
    puts("New bytes visible through both names, original in rollback, no staging files, stale target rejected.");
}

int main(int argc, char** argv) {
    assert(argc == 2);
    const char* test = argv[1];
    if (!strcmp(test, "version")) version_test();
    else if (!strcmp(test, "json")) json_test();
    else if (!strcmp(test, "signature")) signature_test();
    else if (!strcmp(test, "tar")) tar_test();
    else if (!strcmp(test, "interrupted_swap")) swap_test(0);
    else if (!strcmp(test, "symlink")) swap_test(1);
    else assert(!"unknown updater test");
    return 0;
}
