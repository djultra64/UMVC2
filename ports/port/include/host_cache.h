/*
 * host_cache.h  Data cache hints for the drawing's hot loops: the PSP's cache instruction, nothing elsewhere
 */
#ifndef HOST_CACHE_H
#define HOST_CACHE_H

#include <stdint.h>
#include <string.h>

/* on the PSP, the bytes written a frame by path, logged with MVC2_PROF_HW (psp_prof.c): what makes the writebacks */
enum {
    HOST_W_LZ,          /* nl_lz: kept cells copied out, and unpacked into its arena */
    HOST_W_KEEP,        /* nl_tex: textures' sources kept */
    HOST_W_TEX,         /* nl_tex: texels copied from its caches */
    HOST_W_TRIS,        /* rd: triangle slots */
    HOST_W_VCACHE,      /* nl_obj: its vertex cache */
    HOST_W_MODELS,      /* nl_obj: the records of the models drawn here, which the game writes */
    HOST_W_LIST,        /* psp_render: the GE's list and vertices */
    HOST_W_ATLAS,       /* psp_render: tiles and textures made */
    HOST_W_N
};
#define HOST_WRITTEN(k, n) ((void)0)

/* the 64-byte line holding p read into the cache ahead of its use */
static inline void host_prefetch(const void* p) {
    (void)p;
}

/* the lines that start in [from, from + n) and end by limit taken into the cache without being read, for memory
   written in order from from on, whose bytes past from are all to be written before they are read */
static inline void host_lines_new(void* from, uint32_t n, const void* limit) {
    (void)from;
    (void)n;
    (void)limit;
}

/* memcpy, the destination's whole lines taken a kilobyte at a time without being read first */
static inline void* host_copy(void* dst, const void* src, uint32_t n) {
    return memcpy(dst, src, n);
}

#endif
