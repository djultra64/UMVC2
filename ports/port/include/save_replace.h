#ifndef SAVE_REPLACE_H
#define SAVE_REPLACE_H

#include <stdio.h>

/* 1 with a regular file to close, 0 for a missing path, -1 on any other error. */
int save_open_read(const char *path, FILE **file);

/* Return 1 only after verifying and replacing the complete file. Retry the same bytes on failure. */
int save_replace(const char *path, const void *data, size_t size);

/* For a fixed-size image, reject an unexpected version on disk. NULL prior means
   the file was absent. A rename may succeed before a directory sync fails. */
int save_replace_snapshot(const char *path, const void *data, size_t size,
                          const void *prior, int *replaced);

#endif
