/* The worker must keep the newest image for each file after a failed flush. */
#undef NDEBUG
#include <assert.h>
#include <string.h>
#include "sdl_front.h"
#include "naomi_host.h"

static int no_thread, fail;
static char backup[16], eeprom[16];

static SDL_Thread *new_thread(SDL_ThreadFunction fn, const char *name, void *arg) {
    return no_thread ? NULL : SDL_CreateThread(fn, name, arg);
}

#undef SDL_CreateThread
#define SDL_CreateThread new_thread
#include "../port/sdl/sdl_save.c"

int host_save_file(const char *name, const void *data, int size) {
    assert(size > 0 && size <= 16);
    if (fail)
        return 0;
    memcpy(strcmp(name, "backup.bin") == 0 ? backup : eeprom, data, (size_t)size);
    return 1;
}

int main(void) {
    for (no_thread = 0; no_thread <= 1; ++no_thread) {
        char payload[] = "last";
        fail = 1;
        backup[0] = eeprom[0] = 0;
        assert(sdl_save_later("backup.bin", "old", 4));
        assert(sdl_save_later("eeprom.bin", "eeprom", 7));
        assert(sdl_save_later("backup.bin", payload, sizeof payload));
        assert((writer == NULL) == no_thread);
        payload[0] = 0;
        assert(!sdl_save_flush());
        assert(!backup[0] && !eeprom[0]);
        fail = 0;
        assert(sdl_save_flush());
        assert(!strcmp(backup, "last") && !strcmp(eeprom, "eeprom"));
    }
    return 0;
}
