#include "color_preview.h"

#include "fighter.h"
#include "naomi_host.h"
#include "team_roster.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

enum {
    COLOR_COUNT = 6,
    BANK_ENTRIES = 16,
    BODY_BANKS = 2,
    PALETTE_ENTRIES = 128,
    MAX_FILE_BYTES = 4 * 1024 * 1024,
    MAX_PARTS = 256,
    MAX_CELL_EDGE = 256,
    MAX_POSE_EDGE = 512,
    MAX_STANDING_FRAMES = 64,
    FRAME_BYTES = 20,
    SPRITE_MASK = 0x7fff,
    PART_H_FLIP = 0x8000,
    PART_V_FLIP = 0x4000,
    PART_PALETTE_MASK = 0x03ff,
    FRAME_END = 0x80,
    RGB_MASK = 0x0fff,
    ALPHA_MASK = 0xf000,
    /* DOT_X / DOT_Y in the native player renderer. */
    PIXEL_ASPECT_W = 7,
    PIXEL_ASPECT_H = 9,
    SCALE_Y = 3
};

typedef struct {
    const uint8_t *data;
    size_t size;
} Bytes;

typedef struct {
    uint8_t *indices;
    int x, y, w, h;
    unsigned bank;
} SpritePart;

typedef struct {
    uint16_t colors[COLOR_COUNT][PALETTE_ENTRIES];
    int fighter, banks, index;
    int x, y, w, h;
    int stance_left, stance_right, contact[2];
    SpritePart *parts;
    size_t count;
    uint32_t *image;
    uint8_t *file;
    Bytes cells, sprites, animation;
} ColorPreview;

static ColorPreview preview;
static int failed_fighter = -1;

static unsigned le16(const uint8_t *data) {
    return (unsigned)data[0] | (unsigned)data[1] << 8;
}

static int signed_le16(const uint8_t *data) {
    unsigned value = le16(data);
    return (int)(value & 0x7fff) - (int)(value & 0x8000);
}

static uint32_t le32(const uint8_t *data) {
    return le16(data) | (uint32_t)le16(data + 2) << 16;
}

static Bytes slice(Bytes bytes, size_t start, size_t end) {
    if (start > end || end > bytes.size)
        return (Bytes){0};
    return (Bytes){bytes.data + start, end - start};
}

/* Cell and sprite tables begin with their first record's offset. */
static Bytes record(Bytes table, unsigned index) {
    if (table.size < 4)
        return (Bytes){0};
    size_t offsets = le32(table.data);
    if (offsets > table.size || offsets % 4 || index >= offsets / 4)
        return (Bytes){0};
    size_t start = le32(table.data + index * 4);
    size_t end = index + 1 < offsets / 4 ? le32(table.data + (index + 1) * 4) : table.size;
    return start >= offsets ? slice(table, start, end) : (Bytes){0};
}

static int standing_frame(Bytes animation, int fighter, size_t *first_frame) {
    /* Char_Stand group 0, animation 0, with Sentinel's larger group table. */
    size_t groups = fighter == PL_SENTINEL ? 0x200 : 0x100;
    if (animation.size < groups + 4)
        return 0;
    size_t group = le32(animation.data + groups);
    if (group > animation.size - 4)
        return 0;
    size_t offset = le32(animation.data + group);
    for (int i = 0; i < 32; ++i) {
        if (offset > animation.size || animation.size - offset < FRAME_BYTES)
            return 0;
        const uint8_t *frame = animation.data + offset;
        uint32_t number = le32(frame + 4);
        if (frame[2] && number != UINT32_MAX) {
            *first_frame = offset;
            return 1;
        }
        offset += FRAME_BYTES;
        if (frame[3] & FRAME_END) {
            if (animation.size - offset < 4)
                return 0;
            offset = le32(animation.data + offset);
        }
    }
    return 0;
}

/* The player's byte LZ stream, with input, output and back-reference bounds. */
static int unpack_cell(Bytes input, uint8_t *output, size_t size) {
    size_t read = 0, written = 0;
    while (written < size && read < input.size) {
        unsigned flags = input.data[read++];
        for (unsigned bit = 0x80; bit && written < size; bit >>= 1) {
            if (read == input.size)
                return 0;
            unsigned code = input.data[read++];
            if (!(flags & bit)) {
                output[written++] = (uint8_t)code;
                continue;
            }
            size_t back = (code >> 4) + 1;
            size_t count = (code & 15) + 2;
            if (back > written || count > size - written)
                return 0;
            for (size_t i = 0; i < count; ++i) {
                output[written] = output[written - back];
                ++written;
            }
        }
    }
    return written == size;
}

static unsigned spread_bits(unsigned value) {
    unsigned result = 0;
    for (unsigned bit = 0; value; value >>= 1, bit += 2)
        result |= (value & 1) << bit;
    return result;
}

static int decode_part(SpritePart *part, Bytes cell, unsigned attribute) {
    if (cell.size < 4)
        return 0;
    unsigned w = 8u * cell.data[0], h = 8u * cell.data[1];
    unsigned padded_w = 8u * cell.data[2], padded_h = 8u * cell.data[3];
    if (!w || !h || w > padded_w || h > padded_h || padded_w > MAX_CELL_EDGE ||
        padded_h > MAX_CELL_EDGE || (padded_w & (padded_w - 1)) || (padded_h & (padded_h - 1)))
        return 0;
    size_t packed_size = padded_w * padded_h / 2;
    uint8_t *packed = malloc(packed_size);
    if (!packed)
        return 0;
    int ok = unpack_cell(slice(cell, 4, cell.size), packed, packed_size);
    if (ok)
        part->indices = malloc(w * h);
    if (!part->indices) {
        free(packed);
        return 0;
    }

    /* PAL4 stores each rectangle in Morton order, with its bottom row first.
       Crop its transparent padding before reflecting the visible rectangle. */
    unsigned side = padded_w < padded_h ? padded_w : padded_h;
    unsigned offsets[MAX_CELL_EDGE];
    for (unsigned x = 0; x < w; ++x)
        offsets[x] = (x / side) * side * side + 2 * spread_bits(x % side);
    for (unsigned y = 0; y < h; ++y) {
        unsigned raw_y = attribute & PART_V_FLIP ? padded_h - h + y : padded_h - 1 - y;
        unsigned row = (raw_y / side) * side * side + spread_bits(raw_y % side);
        for (unsigned x = 0; x < w; ++x) {
            unsigned raw_x = attribute & PART_H_FLIP ? w - 1 - x : x;
            unsigned at = offsets[raw_x] + row;
            part->indices[y * w + x] = (uint8_t)(packed[at / 2] >> (4 * (at & 1)) & 15);
        }
    }
    free(packed);
    part->w = (int)w;
    part->h = (int)h;
    part->bank = (attribute & PART_PALETTE_MASK) / BANK_ENTRIES;
    return part->bank < PALETTE_ENTRIES / BANK_ENTRIES;
}

static int min_int(int a, int b) {
    return a < b ? a : b;
}

static int max_int(int a, int b) {
    return a > b ? a : b;
}

static int read_pose(ColorPreview *cache, Bytes cells, Bytes sprite) {
    if (sprite.size < 2)
        return 0;
    size_t count = le16(sprite.data);
    if (!count || count > MAX_PARTS || count > (sprite.size - 2) / 8)
        return 0;
    cache->parts = calloc(count, sizeof *cache->parts);
    if (!cache->parts)
        return 0;
    cache->count = count;

    int x = 0, y = 0;
    int left = INT_MAX, right = INT_MIN, top = INT_MAX, bottom = INT_MIN;
    for (size_t i = 0; i < count; ++i) {
        const uint8_t *data = sprite.data + 2 + 8 * i;
        SpritePart *part = &cache->parts[i];
        x -= signed_le16(data);
        y -= signed_le16(data + 2);
        part->x = x;
        part->y = y;
        if (!decode_part(part, record(cells, le16(data + 6)), le16(data + 4)))
            return 0;
        for (int row = 0; row < part->h; ++row) {
            for (int col = 0; col < part->w; ++col) {
                if (!part->indices[row * part->w + col])
                    continue;
                left = min_int(left, x + col);
                right = max_int(right, x + col);
                top = min_int(top, y + row);
                bottom = max_int(bottom, y + row);
            }
        }
    }
    if (left > right || top > bottom || right - left >= MAX_POSE_EDGE || bottom - top >= MAX_POSE_EDGE)
        return 0;
    cache->x = left;
    cache->y = top;
    cache->w = right - left + 1;
    cache->h = bottom - top + 1;
    return 1;
}

/* The two feet have different depths. Marrow's back foot ends five
   pixels above the origin and Blackheart's front foot extends 16 below.
   Ignore the upper body, including scarves, capes and raised legs. */
static void measure_stance(void) {
    preview.stance_left = INT_MAX;
    preview.stance_right = INT_MIN;
    preview.contact[0] = preview.contact[1] = INT_MIN;
    for (size_t i = 0; i < preview.count; ++i) {
        const SpritePart *p = &preview.parts[i];
        for (int j = max_int(0, -10 - p->y); j < p->h; ++j) {
            for (int k = 0; k < p->w; ++k) {
                int index = p->indices[j * p->w + k];
                if (!index || !(preview.colors[0][p->bank * BANK_ENTRIES + index] & ALPHA_MASK)) continue;
                int x = p->x + k, side = x >= 0;
                preview.stance_left = min_int(preview.stance_left, x);
                preview.stance_right = max_int(preview.stance_right, x + 1);
                preview.contact[side] = max_int(preview.contact[side], p->y + j + 1);
            }
        }
    }
    if (preview.stance_left >= preview.stance_right) {
        preview.stance_left = -preview.w / 4;
        preview.stance_right = preview.w / 4;
    }
    for (int i = 0; i < 2; ++i)
        if (preview.contact[i] == INT_MIN) preview.contact[i] = 0;
}

static int read_fighter(Bytes file, int fighter) {
    if (file.size < 0x40)
        return 0;
    /* PLxx_DAT.BIN stores each section's offset relative to its file header. */
    size_t cell = le32(file.data), sprite = le32(file.data + 4), palette = le32(file.data + 8);
    size_t palette_end = le32(file.data + 12);
    size_t animation = le32(file.data + 20), animation_end = le32(file.data + 24);
    if (cell < 0x40 || sprite < cell || palette < sprite || palette_end < palette ||
        animation < palette_end || animation_end < animation || animation_end > file.size ||
        palette_end - palette < 2 * COLOR_COUNT * PALETTE_ENTRIES)
        return 0;
    for (int i = 0; i < COLOR_COUNT; ++i) {
        const uint8_t *bank = file.data + palette + 2 * PALETTE_ENTRIES * (size_t)i;
        for (int j = 0; j < PALETTE_ENTRIES; ++j)
            preview.colors[i][j] = (uint16_t)le16(bank + 2 * j);
    }
    preview.cells = slice(file, cell, sprite);
    preview.sprites = slice(file, sprite, palette);
    preview.animation = slice(file, animation, animation_end);
    size_t first_frame;
    if (!standing_frame(preview.animation, fighter, &first_frame))
        return 0;
    unsigned standing = le32(preview.animation.data + first_frame + 4) & SPRITE_MASK;
    if (!read_pose(&preview, preview.cells, record(preview.sprites, standing)))
        return 0;
    measure_stance();
    preview.image = malloc((size_t)preview.w * (size_t)preview.h * sizeof *preview.image);
    return preview.image != NULL;
}

static void free_pose(ColorPreview *pose) {
    for (size_t i = 0; i < pose->count; ++i)
        free(pose->parts[i].indices);
    free(pose->parts);
    free(pose->image);
}

void color_preview_free(void) {
    free_pose(&preview);
    free(preview.file);
    preview = (ColorPreview){0};
    failed_fighter = -1;
}

int color_preview_load(int fighter, const signed char *col_cnt_tbl) {
    if (!col_cnt_tbl) return 0;
    /* A broken or missing file must not trigger a disc read on every redraw.
       Moving to another fighter or leaving the editor permits a fresh attempt. */
    if (failed_fighter == fighter && fighter >= 0) return 0;
    if (preview.image && preview.fighter == fighter && preview.banks == col_cnt_tbl[fighter])
        return 1;
    color_preview_free();
    if (!team_fighter(fighter) || col_cnt_tbl[fighter] < 1 || col_cnt_tbl[fighter] > BODY_BANKS)
        return 0;
    char name[16];
    snprintf(name, sizeof name, "PL%02X_DAT.BIN", (unsigned)fighter);
    long length;
    DC_FILE *file = dc_file_open(dc_gd_path(name), &length);
    if (!file) {
        failed_fighter = fighter;
        return 0;
    }
    uint8_t *data = NULL;
    if (length > 0 && length <= MAX_FILE_BYTES)
        data = malloc((size_t)length);
    int read = data && dc_file_read(file, 0, data, (size_t)length) == (size_t)length;
    dc_file_close(file);
    int ok = read && read_fighter((Bytes){data, (size_t)length}, fighter);
    if (!ok) {
        free(data);
        color_preview_free();
        failed_fighter = fighter;
        return 0;
    }
    preview.file = data;
    preview.fighter = fighter;
    preview.banks = col_cnt_tbl[fighter];
    return 1;
}

int color_preview_banks(void) {
    return preview.banks;
}

const uint16_t *color_preview_factory(int index) {
    if (!preview.image || (unsigned)index >= COLOR_COUNT)
        return NULL;
    preview.index = index;
    return preview.colors[index];
}

static uint32_t argb4444(uint16_t color) {
    return ((uint32_t)(color >> 12) * 0x11000000u) | ((uint32_t)(color >> 8 & 15) * 0x110000u) |
           ((uint32_t)(color >> 4 & 15) * 0x1100u) | ((uint32_t)(color & 15) * 0x11u);
}

static uint32_t over(uint32_t fg, uint32_t bg) {
    unsigned fg_alpha = fg >> 24;
    if (!fg_alpha)
        return bg;
    if (fg_alpha == 255 || !(bg >> 24))
        return fg;
    unsigned fg_weight = 255 * fg_alpha;
    unsigned bg_weight = (bg >> 24) * (255 - fg_alpha);
    unsigned weight = fg_weight + bg_weight;
    uint32_t result = ((weight + 127) / 255) << 24;
    for (int shift = 0; shift <= 16; shift += 8) {
        unsigned sum = (fg >> shift & 255) * fg_weight + (bg >> shift & 255) * bg_weight;
        result |= ((sum + weight / 2) / weight) << shift;
    }
    return result;
}

static void compose_pose(const uint16_t *body) {
    uint32_t palette[PALETTE_ENTRIES];
    const uint16_t *factory = preview.colors[preview.index];
    for (int i = 0; i < PALETTE_ENTRIES; ++i) {
        uint16_t color = factory[i];
        if (body && i < preview.banks * BANK_ENTRIES)
            color = (uint16_t)((color & ALPHA_MASK) | (body[i] & RGB_MASK));
        palette[i] = i % BANK_ENTRIES ? argb4444(color) : 0;
    }
    memset(preview.image, 0, (size_t)preview.w * (size_t)preview.h * sizeof *preview.image);

    /* The original sprite gives earlier parts the closer depth. */
    for (size_t i = preview.count; i > 0; --i) {
        const SpritePart *part = &preview.parts[i - 1];
        int left = part->x - preview.x, top = part->y - preview.y;
        const uint32_t *colors = palette + part->bank * BANK_ENTRIES;
        for (int y = max_int(0, top); y < min_int(preview.h, top + part->h); ++y) {
            for (int x = max_int(0, left); x < min_int(preview.w, left + part->w); ++x) {
                uint8_t index = part->indices[(y - top) * part->w + x - left];
                uint32_t *pixel = &preview.image[y * preview.w + x];
                *pixel = over(colors[index], *pixel);
            }
        }
    }
}

static int scale_x(int x) {
    return (x * PIXEL_ASPECT_W * SCALE_Y + (x < 0 ? -PIXEL_ASPECT_H / 2 : PIXEL_ASPECT_H / 2)) / PIXEL_ASPECT_H;
}

ColorPose color_preview_pose(int center, int ground, int half_width) {
    if (!preview.image || half_width <= 0) return (ColorPose){0};
    int left = scale_x(preview.x), right = scale_x(preview.x + preview.w);
    if (right - left > 2 * half_width) return (ColorPose){0};
    /* Only move the axis if an outstretched limb would hit the rail.
       Never center a cape, or vertically align by the last painted pixel. */
    int axis = center + max_int(-half_width - left, min_int(0, half_width - right));
    return (ColorPose){axis + left, ground + SCALE_Y * preview.y, right - left, SCALE_Y * preview.h,
                       axis + scale_x(preview.stance_left), axis + scale_x(preview.stance_right),
                       ground + SCALE_Y * preview.contact[0], ground + SCALE_Y * preview.contact[1]};
}

void color_preview_draw(uint32_t *pixels, int w, int h, ColorPose pose, const uint16_t *body) {
    if (!preview.image || !pixels || w <= 0 || h <= 0 || pose.w <= 0 ||
        pose.w > MAX_POSE_EDGE * SCALE_Y || pose.h != preview.h * SCALE_Y)
        return;
    int first_x = max_int(0, pose.x), end_x = min_int(w, pose.x + pose.w);
    int first_y = max_int(0, pose.y), end_y = min_int(h, pose.y + pose.h);
    if (first_x >= end_x || first_y >= end_y) return;

    compose_pose(body);
    for (int dy = first_y; dy < end_y; ++dy) {
        int sy = (dy - pose.y) / SCALE_Y;
        const uint32_t *sprite_row = preview.image + sy * preview.w;
        uint32_t *panel_row = pixels + (size_t)dy * (size_t)w;
        for (int dx = first_x; dx < end_x; ++dx) {
            int sx = ((dx - pose.x) * 2 + 1) * preview.w / (2 * pose.w);
            panel_row[dx] = over(sprite_row[sx], panel_row[dx]);
        }
    }
}

enum {
    SELECT_EDGE = 256,
    SELECT_TEXELS = SELECT_EDGE * SELECT_EDGE,
    SELECT_WORDS = SELECT_EDGE / 64,
    /* DM01 objects 177 and 178 sample only these native texel centers. */
    SELECT_LEFT = 40,
    SELECT_RIGHT = 224,
    SELECT_BOTTOM = 32,
    SELECT_TOP = 216,
    SELECT_ALPHA = 0x8000,
    SELECT_RGB = 0x7fff,
    ALIGN_MARGIN = 4
};

typedef struct {
    uint64_t rows[SELECT_EDGE][SELECT_WORDS];
    int left, bottom;
    unsigned count;
} SelectSilhouette;

typedef struct {
    unsigned mismatch, color_error, overlap;
    int x, y;
} SelectFit;

/* The native VQ was quantized from the default palette. Its opaque silhouette
   gives exact spatial information even where codebook colors were shared. */
static void select_silhouette(SelectSilhouette *shape, const uint16_t *native) {
    shape->left = SELECT_RIGHT;
    shape->bottom = SELECT_TOP;
    for (int y = SELECT_BOTTOM; y <= SELECT_TOP; ++y) {
        for (int x = SELECT_LEFT; x <= SELECT_RIGHT; ++x) {
            if (!(native[y * SELECT_EDGE + x] & SELECT_ALPHA))
                continue;
            shape->rows[y][x / 64] |= UINT64_C(1) << (x % 64);
            shape->left = min_int(shape->left, x);
            shape->bottom = min_int(shape->bottom, y);
            ++shape->count;
        }
    }
}

static unsigned pack_rgb1555(uint16_t color) {
    unsigned r = color >> 8 & 15, g = color >> 4 & 15, b = color & 15;
    return ((r * 31 / 15) << 10) | ((g * 31 / 15) << 5) | (b * 31 / 15);
}

static uint8_t *pose_indices(const ColorPreview *pose, unsigned *count) {
    uint8_t *indices = calloc((size_t)pose->w * (size_t)pose->h, 1);
    if (!indices)
        return NULL;
    for (size_t i = 0; i < pose->count; ++i) {
        const SpritePart *part = &pose->parts[i];
        int left = part->x - pose->x, top = part->y - pose->y;
        unsigned bank = part->bank * BANK_ENTRIES;
        for (int y = max_int(0, top); y < min_int(pose->h, top + part->h); ++y) {
            for (int x = max_int(0, left); x < min_int(pose->w, left + part->w); ++x) {
                uint8_t *pixel = &indices[y * pose->w + x];
                unsigned index = part->indices[(y - top) * part->w + x - left];
                if (!*pixel && index && (preview.colors[0][bank + index] & ALPHA_MASK)) {
                    *pixel = (uint8_t)(bank + index);
                    ++*count;
                }
            }
        }
    }
    return indices;
}

static unsigned color_error(unsigned a, unsigned b) {
    unsigned error = 0;
    for (unsigned shift = 0; shift <= 10; shift += 5) {
        int difference = (int)(a >> shift & 31) - (int)(b >> shift & 31);
        error += (unsigned)(difference * difference);
    }
    return error;
}

/* On silhouette ties, prefer the translation or frame with the closest
   factory colors. Only the winning fit needs its per-texel index map copied. */
static unsigned map_pose(const ColorPreview *pose, const uint8_t *indices, const uint16_t *native,
                         const unsigned *factory, int left, int top, uint8_t *mask) {
    unsigned error = 0;
    if (mask)
        memset(mask, 0, SELECT_TEXELS);
    int first_x = max_int(0, SELECT_LEFT - left), end_x = min_int(pose->w, SELECT_RIGHT + 1 - left);
    int first_y = max_int(0, top - SELECT_TOP), end_y = min_int(pose->h, top - SELECT_BOTTOM + 1);
    for (int y = first_y; y < end_y; ++y) {
        int row = (top - y) * SELECT_EDGE + left;
        for (int x = first_x; x < end_x; ++x) {
            unsigned index = indices[y * pose->w + x];
            unsigned texel = native[row + x];
            if (!index || !(texel & SELECT_ALPHA))
                continue;
            error += color_error(texel, factory[index]);
            if (mask)
                mask[row + x] = (uint8_t)index;
        }
    }
    return error;
}

static void fit_pose(const ColorPreview *pose, const SelectSilhouette *shape, const uint16_t *native,
                     const unsigned *factory, SelectFit *best, uint8_t *mask) {
    unsigned count = 0;
    uint8_t *indices = pose_indices(pose, &count);
    if (!indices)
        return;
    SelectFit fit = *best;
    unsigned smaller = count < shape->count ? count : shape->count;
    unsigned larger = count > shape->count ? count : shape->count;
    int left = shape->left, top = shape->bottom + pose->h - 1;
    for (int x = left - ALIGN_MARGIN; x <= left + ALIGN_MARGIN; ++x) {
        uint64_t rows[MAX_POSE_EDGE][SELECT_WORDS] = {{0}};
        int first_x = max_int(0, SELECT_LEFT - x), end_x = min_int(pose->w, SELECT_RIGHT + 1 - x);
        for (int row = 0; row < pose->h; ++row) {
            for (int col = first_x; col < end_x; ++col) {
                if (indices[row * pose->w + col]) {
                    int board_x = col + x;
                    rows[row][board_x / 64] |= UINT64_C(1) << (board_x % 64);
                }
            }
        }
        for (int y = top - ALIGN_MARGIN; y <= top + ALIGN_MARGIN; ++y) {
            int first_y = max_int(0, y - SELECT_TOP), end_y = min_int(pose->h, y - SELECT_BOTTOM + 1);
            unsigned overlap = 0;
            for (int row = first_y; row < end_y; ++row) {
                for (int n = 0; n < SELECT_WORDS; ++n)
                    overlap += (unsigned)__builtin_popcountll(rows[row][n] & shape->rows[y - row][n]);
            }
            unsigned mismatch = count + shape->count - 2 * overlap;
            /* Allow accessories outside the body, while rejecting a different
               texture that merely contains a small part of this silhouette. */
            if (!overlap || 10 * overlap < 9 * smaller || 5 * overlap < 3 * larger ||
                mismatch > fit.mismatch)
                continue;
            unsigned error = map_pose(pose, indices, native, factory, x, y, NULL);
            if (mismatch < fit.mismatch || error < fit.color_error)
                fit = (SelectFit){mismatch, error, overlap, x, y};
        }
    }
    if (fit.mismatch < best->mismatch || fit.color_error < best->color_error) {
        *best = fit;
        map_pose(pose, indices, native, factory, fit.x, fit.y, mask);
    }
    free(indices);
}

static int select_mask(const uint16_t *native, uint8_t *mask) {
    SelectSilhouette shape = {0};
    select_silhouette(&shape, native);
    size_t offset;
    if (!shape.count || !standing_frame(preview.animation, preview.fighter, &offset))
        return 0;
    unsigned factory[PALETTE_ENTRIES];
    for (size_t i = 0; i < PALETTE_ENTRIES; ++i)
        factory[i] = pack_rgb1555(preview.colors[0][i]);
    SelectFit fit = {UINT_MAX, UINT_MAX, 0, 0, 0};
    unsigned seen[MAX_STANDING_FRAMES];
    size_t used = 0;
    for (int i = 0; i < MAX_STANDING_FRAMES && preview.animation.size - offset >= FRAME_BYTES;
         ++i, offset += FRAME_BYTES) {
        const uint8_t *frame = preview.animation.data + offset;
        uint32_t number = le32(frame + 4);
        if (frame[2] && number != UINT32_MAX) {
            unsigned sprite = number & SPRITE_MASK;
            size_t j = 0;
            while (j < used && seen[j] != sprite)
                ++j;
            if (j == used) {
                if (!used) {
                    fit_pose(&preview, &shape, native, factory, &fit, mask);
                } else {
                    ColorPreview candidate = {0};
                    if (read_pose(&candidate, preview.cells, record(preview.sprites, sprite)))
                        fit_pose(&candidate, &shape, native, factory, &fit, mask);
                    free_pose(&candidate);
                }
                seen[used++] = sprite;
            }
        }
        if ((frame[3] & FRAME_END) || (fit.overlap && fit.mismatch * 200 <= fit.overlap &&
                                      fit.color_error <= 3 * fit.overlap))
            break;
    }
    return fit.overlap != 0;
}

int color_preview_recolor(uint16_t *argb1555, const uint16_t *body) {
    if (!argb1555 || !preview.image)
        return 0;
    if (!body)
        body = preview.colors[preview.index];
    const uint16_t *chosen = preview.colors[preview.index];
    unsigned replacement[BODY_BANKS * BANK_ENTRIES];
    int entries = preview.banks * BANK_ENTRIES, differs = 0;
    for (int i = 0; i < entries; ++i) {
        unsigned old = pack_rgb1555(preview.colors[0][i]), rgb = pack_rgb1555(body[i]);
        replacement[i] = 0;
        if (i % BANK_ENTRIES && (chosen[i] & ALPHA_MASK) && old != rgb) {
            replacement[i] = SELECT_ALPHA | rgb;
            differs = 1;
        }
    }
    if (!differs)
        return 0;
    uint8_t *mask = malloc(SELECT_TEXELS);
    if (!mask)
        return 0;
    int changed = 0;
    if (select_mask(argb1555, mask)) {
        for (size_t i = 0; i < SELECT_TEXELS; ++i) {
            int entry = mask[i];
            if (entry < entries && replacement[entry] && argb1555[i] != replacement[entry]) {
                argb1555[i] = (uint16_t)replacement[entry];
                changed = 1;
            }
        }
    }
    free(mask);
    return changed;
}
