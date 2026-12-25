#ifndef STAGE_PACK_H
#define STAGE_PACK_H
#include <stddef.h>
#include <stdint.h>

/* The model and texture files of a stage that come from outside: nothing in them is trusted. */
enum { PACK_MODEL_BASE = 0x0cea0000, PACK_TEX_BASE = 0x0cc00000 };

/* The game's 16-bit LZ (Meltw) unpacked into out, which holds cap words, never reading past in's size bytes or writing
   past cap. All of the stream must fit unless partial: then it stops once out is full. The words written, or -1 for a
   stream that ends early, copies from before its start, or does not fit. */
long stage_pack_unpack(const uint8_t* in, size_t size, uint16_t* out, size_t cap, int partial);

/* A model file whose pointers are as built for PACK_MODEL_BASE: every model's every group and primitive lies inside
   size bytes, and each group's texture is one of the file's, which lie inside texture_size bytes. */
int stage_pack_valid(const unsigned char* data, size_t size, size_t texture_size);

#endif
