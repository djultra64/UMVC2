/* Checks and unpacks the model and texture files of a stage pack before the game sees them. */
#include "stage_pack.h"
#include <string.h>

long stage_pack_unpack(const uint8_t* in, size_t size, uint16_t* out, size_t cap, int partial) {
    size_t words = size / 2, p = 0, o = 0;
    unsigned flags = 0, bit = 0;
    for (;;) {
        if (partial && o == cap) {
            break;
        }
        if (!bit) {
            if (p >= words) {
                return -1;
            }
            flags = in[2 * p] | in[2 * p + 1] << 8;
            p++;
            bit = 0x8000;
        }
        if (flags & bit) {
            unsigned w, n;
            if (p >= words) {
                return -1;
            }
            w = in[2 * p] | in[2 * p + 1] << 8;
            p++;
            if (w >> 11) {
                n = w >> 11;
                w &= 0x7ff;
            } else {
                if (p >= words) {
                    return -1;
                }
                n = in[2 * p] | in[2 * p + 1] << 8;
                p++;
            }
            if (!w && !n) {
                break;
            }
            if (w > o || n > cap - o) {
                if (w > o || !partial) {
                    return -1;
                }
                n = (unsigned)(cap - o);
            }
            if (!w) {
                memset(out + o, 0, (size_t)n * 2);
                o += n;
            } else {
                while (n--) {
                    out[o] = out[o - w];
                    o++;
                }
            }
        } else {
            if (p >= words || o >= cap) {
                return -1;
            }
            out[o++] = (uint16_t)(in[2 * p] | in[2 * p + 1] << 8);
            p++;
        }
        bit >>= 1;
    }
    return (long)o;
}

static uint32_t word(const unsigned char* p) {
    uint32_t v;
    memcpy(&v, p, sizeof v);
    return v;
}

/* one model's groups, from its header at model. Two kinds the games' own files have pass too: an empty model, whose header
   word is -1 and which has no group (nothing draws it), and a group of texture -1, which is drawn untextured. */
static int valid_model(const unsigned char* data, size_t size, size_t model, unsigned textures) {
    size_t group;
    if (model % 4 || model > size - 28) {
        return 0;
    }
    group = model + 24;
    if (word(data + model) > 1) {
        return word(data + model) == 0xffffffffu && !word(data + group);
    }
    while (word(data + group)) {
        size_t length, first, pos, end;
        if (size - group < 84 || (word(data + group + 32) != 0xffffffffu && word(data + group + 32) >= textures)) {
            return 0;
        }
        length = word(data + group + 76);
        if (!length || length % 8 || length > size - group - 84) {
            return 0;
        }
        first = group + 80, pos = first, end = first + length;
        while (pos < end) {
            unsigned flags = word(data + pos), n = word(data + pos + 4);
            if (!flags || flags > 255 || !n || n > 4096) {
                return 0;
            }
            if (flags & 8) {
                n *= 3;
            }
            pos += 8;
            while (n--) {
                if (end - pos < 8) {
                    return 0;
                }
                if (word(data + pos) & 1) {
                    if (end - pos < 32) {
                        return 0;
                    }
                    pos += 32;
                } else {
                    int32_t back = (int32_t)word(data + pos + 4);
                    int64_t ref = (int64_t)pos + 8 + back;
                    if (back % 8 || back > -40 || ref < (int64_t)first || !(word(data + ref) & 1)) {
                        return 0;
                    }
                    pos += 8;
                }
            }
        }
        group = end;
        if (size - group < 4) {
            return 0;
        }
    }
    return 1;
}

int stage_pack_valid(const unsigned char* data, size_t size, size_t texture_size) {
    size_t table, first, i, count;
    unsigned textures = 0;
    if (size < 64 || size > 0x10000000 || word(data) != PACK_MODEL_BASE + 16 || word(data + 4) < 1 || word(data + 4) > 256) {
        return 0;
    }
    count = word(data + 4);
    table = word(data + 8) - PACK_MODEL_BASE;
    if (word(data + 8) < PACK_MODEL_BASE || table % 4 || table < 16 + 4 * count || table > size) {
        return 0;
    }
    /* the textures' table runs to the first model */
    first = word(data + 16) - PACK_MODEL_BASE;
    if (word(data + 16) < PACK_MODEL_BASE || first % 4 || first > size - 28 || table > first) {
        return 0;
    }
    for (;;) {
        uint32_t dimensions;
        unsigned w, h, type;
        size_t offset;
        if (first - table < 16) {
            return 0;
        }
        dimensions = word(data + table);
        if (!dimensions) {
            break;
        }
        w = dimensions & 65535, h = dimensions >> 16;
        type = word(data + table + 4), offset = word(data + table + 8) - PACK_TEX_BASE;
        if (word(data + table + 8) < PACK_TEX_BASE || ++textures > 64 || w < 8 || h < 8 || w > 1024 || h > 1024 ||
            (w & (w - 1)) || (h & (h - 1)) || type < 0x100 || type > 0x102 || offset % 2 || offset > texture_size ||
            2 * (size_t)w * h > texture_size - offset) {
            return 0;
        }
        table += 16;
    }
    if (!textures) {
        return 0;
    }
    for (i = 0; i < count; i++) {
        size_t model = word(data + 16 + 4 * i) - PACK_MODEL_BASE;
        if (word(data + 16 + 4 * i) < PACK_MODEL_BASE || !valid_model(data, size, model, textures)) {
            return 0;
        }
    }
    return 1;
}
