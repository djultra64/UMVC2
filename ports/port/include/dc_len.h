#ifndef DC_LEN_H
#define DC_LEN_H
#include <limits.h>
#include <stdint.h>

/* A file's length as the disc gives it (32 bits unsigned) against what the caller can hold (a signed long, which is 32
   bits too on the i686 builds): nothing is narrowed, a negative capacity holds nothing, and a length that a long cannot
   say is no length at all. */
static inline int dc_len_fits(uint32_t bytes, long capacity) {
    return capacity >= 0 && bytes <= (uint32_t)LONG_MAX && (unsigned long)bytes <= (unsigned long)capacity;
}
#endif
