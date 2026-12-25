/*
 * dc_vfs_image.c  A disc image as a source for dc_vfs.c's extraction, through dc_image.c's dc_other_*
 *
 * dc_other_list gives the whole file system's files, below the root too (Marvel vs. Capcom 2 has DPETC, DPFONT, DPSS,
 * DPTEX and DPWWW), in the order they lie on the disc, and dc_other_read_at reads a file given by its path.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dc_vfs.h"
#include "naomi_host.h"

typedef struct {
    DC_OTHER* image;
} ImageCtx;

static int image_list(void* ctx, VfsAdd add, void* user) {
    return dc_other_list(((ImageCtx*)ctx)->image, add, user);
}

static int image_read(void* ctx, const char* name, uint64_t off, void* buf, uint32_t len) {
    return dc_other_read_at(((ImageCtx*)ctx)->image, name, off, buf, len);
}

static void image_close(void* ctx) {
    ImageCtx* c = ctx;
    if (c != NULL) {
        dc_other_close(c->image);
        free(c);
    }
}

int vfs_image_source_open(const char* path, VfsSource* out, char* err, size_t err_size) {
    ImageCtx* c = calloc(1, sizeof *c);
    if (c == NULL) {
        snprintf(err, err_size, "Out of memory.");
        return 0;
    }
    c->image = dc_other_open(path);
    if (c->image == NULL) {
        free(c);
        snprintf(err, err_size, "%s is not a Dreamcast disc image the port can read (.chd, .gdi, .cue or .iso).", path);
        return 0;
    }
    out->ctx = c;
    out->list = image_list;
    out->read = image_read;
    out->close = image_close;
    return 1;
}
