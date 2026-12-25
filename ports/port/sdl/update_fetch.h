#ifndef UPDATE_FETCH_H
#define UPDATE_FETCH_H

#include <stdatomic.h>
#include <stddef.h>

typedef struct {
    char* data;
    size_t size;
} UpdateBuffer;

typedef struct {
    atomic_int stop, percent;
} UpdateTransfer;

#define UPDATE_API "https://api.github.com/"
#define UPDATE_GITHUB "https://github.com/"

const char* update_fetch(const char* url, const char* token, const char* accept, size_t limit, size_t expected,
                         UpdateTransfer* transfer, UpdateBuffer* out);
const char* update_read_local(const char* folder, const char* name, size_t limit,
                              UpdateTransfer* transfer, UpdateBuffer* out);
int update_local_file(const char* folder, const char* name);
void update_exec(const char* path, char** args);

#endif
