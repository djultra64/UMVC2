#ifndef UPDATE_DATA_H
#define UPDATE_DATA_H

#include <stddef.h>
#include <stdint.h>

#define UPDATE_REPO "djultra64/UMVC2"
#define UPDATE_VERSION_SIZE 64
#define UPDATE_PACKAGE_SIZE (UPDATE_VERSION_SIZE + 20)
#define UPDATE_PACKAGE_LIMIT (64u * 1024 * 1024)
#define UPDATE_LIST_LIMIT (4u * 1024 * 1024)

typedef struct {
    char version[UPDATE_VERSION_SIZE];
    uint64_t package_id, signature_id;
    size_t package_bytes;
} UpdateRelease;

int update_version_valid(const char* version);
int update_version_compare(const char* a, const char* b);
void update_package_name(const char* version, char name[UPDATE_PACKAGE_SIZE]);
/* Keep the highest eligible version seen so far. Return the number of releases, or -1 for invalid JSON. */
int update_release_list(const char* json, size_t size, const char* current, const char* skipped, UpdateRelease* best);

#endif
