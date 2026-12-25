/* frame_log.h  MVC2_FRAMELOG: per-frame counters for the load investigation (not for commit) */
#ifndef FRAME_LOG_H
#define FRAME_LOG_H
#include <stdint.h>
#include <time.h>
typedef struct {
    uint64_t gd_ns, tex_ns, conv_ns;
    uint64_t sync_ns, lz_ns, open_ns, end_ns, adx_ns, fopen_ns, seek_ns, fclose_ns;
    uint32_t gd_bytes, gd_sync, gd_req, gd_open, tex_calls, tex_conv, gd_wait, lz_calls;
} FRAME_LOG;
extern FRAME_LOG fl;
static inline uint64_t fl_now(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}
#endif
