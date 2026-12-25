#ifndef UPDATE_INSTALL_H
#define UPDATE_INSTALL_H

#include <stddef.h>
#include <stdint.h>
#include <limits.h>

typedef struct {
    char path[PATH_MAX];
    uint64_t device, inode;
} UpdateTarget;

typedef int (*UpdateCancelled)(void* context);

int update_signature(const void* data, size_t size, const char* package,
                     const char* signature, size_t signature_size, const char* public_key);
int update_gunzip(const void* data, size_t size, unsigned char** tar, size_t* tar_size);
int update_tar_image(const unsigned char* tar, size_t size, const char* version,
                     const unsigned char** image, size_t* image_size);
int update_find_target(const char* path, UpdateTarget* target);
/* 0 leaves the running name intact, 1 installs the image, 2 installs with a directory sync warning. */
int update_swap(const UpdateTarget* target, const unsigned char* image, size_t size,
                UpdateCancelled cancelled, void* context);

#endif
