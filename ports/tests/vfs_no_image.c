/* vfs_no_image.c  For the tests that link dc_vfs.c without the disc image reader: no image can be opened. */
#include "dc_vfs.h"

int vfs_image_source_open(const char* path, VfsSource* out, char* err, size_t err_size) {
    (void)path;
    (void)out;
    (void)err;
    (void)err_size;
    return 0;
}
