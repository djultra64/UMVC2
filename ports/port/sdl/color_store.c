#include "color_store.h"

#include "save_replace.h"
#include "team_roster.h"

#include <stdlib.h>
#include <string.h>

#ifdef __linux__
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

/* Version 1 stores only RGB deltas as [profile, fighter, index, bank, entry, rgb]. */
enum {
    PROFILE_CAPACITY = 64,
    PALETTE_ENTRIES = 16,
    MAX_BANKS = 2,
    MAX_FILE_BYTES = 4 * 1024 * 1024,
    MAX_JSON_DEPTH = 32,
    RGB_MASK = 0x0fff,
    ALPHA_MASK = 0xf000
};

typedef struct {
    char profile[PROFILE_CAPACITY];
    unsigned char fighter, index, offset;
    uint16_t rgb;
    size_t sequence;
} ColorChange;

typedef struct {
    ColorChange *items;
    size_t count, capacity;
} ColorChanges;

static char *store_path;
static ColorChanges saved;

static int digit(char ch) {
    return ch >= '0' && ch <= '9';
}

static int identifier_char(int ch) {
    return (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
           (ch >= '0' && ch <= '9') || ch == '_' || ch == '-';
}

static int valid_key(const char *profile, int fighter, int index) {
    if (!profile || !*profile || !team_fighter(fighter) || (unsigned)index >= 6)
        return 0;
    size_t length = 0;
    while (length < PROFILE_CAPACITY - 1 && profile[length]) {
        if (!identifier_char(profile[length]))
            return 0;
        ++length;
    }
    return profile[length] == '\0';
}

static int compare_key(const ColorChange *a, const ColorChange *b) {
    int order = strcmp(a->profile, b->profile);
    if (order)
        return order;
    if (a->fighter != b->fighter)
        return a->fighter - b->fighter;
    return a->index - b->index;
}

static int compare_changes(const void *left, const void *right) {
    const ColorChange *a = left, *b = right;
    int order = compare_key(a, b);
    if (order)
        return order;
    if (a->offset != b->offset)
        return a->offset - b->offset;
    return (a->sequence > b->sequence) - (a->sequence < b->sequence);
}

static size_t first_change(const ColorChanges *changes, const ColorChange *key) {
    size_t low = 0, high = changes->count;
    while (low < high) {
        size_t mid = low + (high - low) / 2;
        if (compare_key(&changes->items[mid], key) < 0)
            low = mid + 1;
        else
            high = mid;
    }
    return low;
}

static int same_key(const ColorChanges *changes, size_t position, const ColorChange *key) {
    return position < changes->count && compare_key(&changes->items[position], key) == 0;
}

static int append_change(ColorChanges *changes, ColorChange change) {
    if (changes->count == changes->capacity) {
        size_t capacity = changes->capacity ? 2 * changes->capacity : 32;
        ColorChange *items = realloc(changes->items, capacity * sizeof *items);
        if (!items)
            return 0;
        changes->items = items;
        changes->capacity = capacity;
    }
    change.sequence = changes->count;
    changes->items[changes->count++] = change;
    return 1;
}

static void sort_changes(ColorChanges *changes) {
    if (changes->count < 2)
        return;
    qsort(changes->items, changes->count, sizeof *changes->items, compare_changes);
    size_t count = 0;
    for (size_t i = 0; i < changes->count; ++i) {
        const ColorChange *change = &changes->items[i];
        if (count && change->offset == changes->items[count - 1].offset &&
            compare_key(change, &changes->items[count - 1]) == 0)
            --count; /* A duplicate swatch uses its last valid value. */
        changes->items[count++] = *change;
    }
    changes->count = count;
}

static const char *json_begin(const char *cursor) {
    return cursor + strspn(cursor, " \t\n\r");
}

static int json_take(const char **cursor, char ch) {
    *cursor = json_begin(*cursor);
    if (**cursor != ch)
        return 0;
    ++*cursor;
    return 1;
}

static int hex_digit(char ch) {
    if (digit(ch))
        return ch - '0';
    if (ch >= 'a' && ch <= 'f')
        return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F')
        return ch - 'A' + 10;
    return -1;
}

static int json_utf8_tail(const char **cursor, int lead) {
    if (lead < 0xc2 || lead > 0xf4)
        return 0;
    int length = lead < 0xe0 ? 1 : lead < 0xf0 ? 2 : 3;
    int low = lead == 0xe0 ? 0xa0 : lead == 0xf0 ? 0x90 : 0x80;
    int high = lead == 0xed ? 0x9f : lead == 0xf4 ? 0x8f : 0xbf;
    for (int i = 0; i < length; ++i) {
        int byte = (unsigned char)**cursor;
        if (byte < low || byte > high)
            return 0;
        ++*cursor;
        low = 0x80;
        high = 0xbf;
    }
    return 1;
}

static int json_string(const char **cursor, char *identifier) {
    const char *p = *cursor;
    if (*p++ != '"')
        return 0;
    size_t length = 0;
    while (*p != '"') {
        int ch = (unsigned char)*p++;
        if (ch < 0x20)
            return 0;
        if (ch >= 0x80 && !json_utf8_tail(&p, ch))
            return 0;
        if (ch == '\\') {
            ch = (unsigned char)*p++;
            if (ch == 'u') {
                ch = 0;
                for (int i = 0; i < 4; ++i) {
                    int part = hex_digit(*p++);
                    if (part < 0)
                        return 0;
                    ch = ch * 16 + part;
                }
            } else {
                if (!ch || !strchr("\"\\/bfnrt", ch))
                    return 0;
                ch = 0; /* These escapes never represent an identifier character. */
            }
        }
        if (identifier) {
            if (!identifier_char(ch) || length == PROFILE_CAPACITY - 1)
                return 0;
            identifier[length++] = (char)ch;
        }
    }
    if (identifier)
        identifier[length] = '\0';
    *cursor = p + 1;
    return 1;
}

static int json_number(const char **cursor) {
    const char *p = *cursor;
    if (*p == '-')
        ++p;
    if (!digit(*p))
        return 0;
    if (*p++ != '0') {
        while (digit(*p))
            ++p;
    }
    if (*p == '.') {
        if (!digit(*++p))
            return 0;
        while (digit(*p))
            ++p;
    }
    if (*p == 'e' || *p == 'E') {
        ++p;
        if (*p == '-' || *p == '+')
            ++p;
        if (!digit(*p))
            return 0;
        while (digit(*p))
            ++p;
    }
    *cursor = p;
    return 1;
}

/* Validate an entire value so that a bad tuple can be skipped safely. */
static int json_value(const char **cursor, int depth) {
    *cursor = json_begin(*cursor);
    char ch = **cursor;
    if (!ch || depth >= MAX_JSON_DEPTH)
        return 0;
    if (ch == '"')
        return json_string(cursor, NULL);
    if (ch == '[' || ch == '{') {
        char end = ch == '[' ? ']' : '}';
        ++*cursor;
        if (json_take(cursor, end))
            return 1;
        do {
            *cursor = json_begin(*cursor);
            if (ch == '{' && (!json_string(cursor, NULL) || !json_take(cursor, ':')))
                return 0;
            if (!json_value(cursor, depth + 1))
                return 0;
        } while (json_take(cursor, ','));
        return json_take(cursor, end);
    }
    const char *literal = ch == 't' ? "true" : ch == 'f' ? "false" : "null";
    size_t length = strlen(literal);
    if (strncmp(*cursor, literal, length) == 0) {
        *cursor += length;
        return 1;
    }
    return json_number(cursor);
}

static int json_uint(const char **cursor, unsigned limit) {
    const char *p = json_begin(*cursor);
    if (!digit(*p) || (*p == '0' && digit(p[1])))
        return -1;
    unsigned value = 0;
    do {
        value = 10 * value + (unsigned)(*p++ - '0');
        if (value > limit)
            return -1;
    } while (digit(*p));
    *cursor = p;
    return (int)value;
}

static int parse_change(const char *row, ColorChange *change) {
    static const unsigned limits[] = {255, 5, MAX_BANKS - 1, PALETTE_ENTRIES - 1, RGB_MASK};
    int fields[sizeof limits / sizeof *limits];
    if (!json_take(&row, '['))
        return 0;
    row = json_begin(row);
    if (!json_string(&row, change->profile))
        return 0;
    for (size_t i = 0; i < sizeof limits / sizeof *limits; ++i) {
        if (!json_take(&row, ',') || (fields[i] = json_uint(&row, limits[i])) < 0)
            return 0;
    }
    if (!json_take(&row, ']') || fields[3] == 0 || !valid_key(change->profile, fields[0], fields[1]))
        return 0;
    change->fighter = (unsigned char)fields[0];
    change->index = (unsigned char)fields[1];
    change->offset = (unsigned char)(fields[2] * PALETTE_ENTRIES + fields[3]);
    change->rgb = (uint16_t)fields[4];
    return 1;
}

static int parse_changes(const char **cursor, ColorChanges *changes) {
    if (!json_take(cursor, '['))
        return 0;
    if (json_take(cursor, ']'))
        return 1;
    do {
        const char *row = *cursor;
        ColorChange change = {0};
        if (!json_value(cursor, 0))
            return 0;
        if (parse_change(row, &change) && !append_change(changes, change))
            return 0;
    } while (json_take(cursor, ','));
    return json_take(cursor, ']');
}

static int parse_file(const char *cursor, ColorChanges *changes) {
    int version = 0, saw_changes = 0;
    if (!json_take(&cursor, '{'))
        return 0;
    do {
        char field[PROFILE_CAPACITY];
        cursor = json_begin(cursor);
        if (!json_string(&cursor, field) || !json_take(&cursor, ':'))
            return 0;
        if (!version && strcmp(field, "version") == 0 && json_uint(&cursor, 1) == 1) {
            version = 1;
        } else if (!saw_changes && strcmp(field, "changes") == 0 && parse_changes(&cursor, changes)) {
            saw_changes = 1;
        } else {
            return 0;
        }
    } while (json_take(&cursor, ','));
    return version && saw_changes && json_take(&cursor, '}') && !*json_begin(cursor);
}

static int read_changes(const char *path, ColorChanges *changes) {
    FILE *file;
    int status = save_open_read(path, &file);
    if (status != 1)
        return status == 0;
    long length = fseek(file, 0, SEEK_END) == 0 ? ftell(file) : -1;
    char *text = NULL;
    if (length > 0 && length <= MAX_FILE_BYTES && fseek(file, 0, SEEK_SET) == 0)
        text = malloc((size_t)length + 1);
    int ok = text && fread(text, 1, (size_t)length, file) == (size_t)length &&
             fgetc(file) == EOF && !ferror(file) && !memchr(text, '\0', (size_t)length);
    if (fclose(file) != 0)
        ok = 0;
    if (ok) {
        text[length] = '\0';
        ok = parse_file(text, changes);
    }
    free(text);
    if (ok)
        sort_changes(changes);
    return ok;
}

static int write_changes(const char *path, const ColorChanges *changes) {
    static const char header[] = "{\n  \"version\": 1,\n  \"changes\": [";
    static const char footer[] = "\n  ]\n}\n";
    size_t capacity = sizeof header + sizeof footer + changes->count * (PROFILE_CAPACITY + 32);
    if (capacity > MAX_FILE_BYTES + 1)
        capacity = MAX_FILE_BYTES + 1;
    char *text = malloc(capacity);
    if (!text)
        return 0;
    memcpy(text, header, sizeof header);
    size_t length = sizeof header - 1;
    size_t i;
    for (i = 0; i < changes->count; ++i) {
        const ColorChange *change = &changes->items[i];
        int count = snprintf(text + length, capacity - length,
                             "%s\n    [\"%s\", %u, %u, %u, %u, %u]", i ? "," : "", change->profile,
                             (unsigned)change->fighter, (unsigned)change->index,
                             (unsigned)change->offset / PALETTE_ENTRIES,
                             (unsigned)change->offset % PALETTE_ENTRIES, (unsigned)change->rgb);
        if (count < 0 || (size_t)count >= capacity - length)
            break;
        length += (size_t)count;
    }
    int ok = 0;
    if (i == changes->count && capacity - length >= sizeof footer) {
        memcpy(text + length, footer, sizeof footer);
        ok = save_replace(path, text, length + sizeof footer - 1);
    }
    free(text);
    return ok;
}

#ifdef __linux__
/* Keep the read, merge and replace together across local port processes. */
static int lock_parent(const char *path) {
    const char *slash = strrchr(path, '/');
    int fd;
    if (!slash || slash == path) {
        fd = open(slash ? "/" : ".", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    } else {
        char *parent = strndup(path, (size_t)(slash - path));
        if (!parent)
            return -1;
        fd = open(parent, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
        free(parent);
    }
    if (fd >= 0 && flock(fd, LOCK_EX | LOCK_NB) != 0) {
        close(fd);
        fd = -1;
    }
    return fd;
}
#endif

void color_store_reset(void) {
    free(store_path);
    store_path = NULL;
    free(saved.items);
    saved = (ColorChanges){0};
}

int color_store_load(const char *path) {
    color_store_reset();
    if (!path || !*path)
        return 0;
    size_t size = strlen(path) + 1;
    store_path = malloc(size);
    if (!store_path)
        return 0;
    memcpy(store_path, path, size);
    ColorChanges next = {0};
    if (!read_changes(store_path, &next)) {
        free(next.items);
        return 0;
    }
    saved = next;
    return 1;
}

static ColorChange make_key(const char *profile, int fighter, int index) {
    ColorChange key = {.fighter = (unsigned char)fighter, .index = (unsigned char)index};
    strcpy(key.profile, profile);
    return key;
}

int color_store_has(const char *profile, int fighter, int index) {
    if (!valid_key(profile, fighter, index))
        return 0;
    ColorChange key = make_key(profile, fighter, index);
    return same_key(&saved, first_change(&saved, &key), &key);
}

void color_store_apply(const char *profile, int fighter, int index, uint16_t *colors, int banks) {
    if (!colors || banks < 1 || banks > MAX_BANKS || !valid_key(profile, fighter, index))
        return;
    ColorChange key = make_key(profile, fighter, index);
    for (size_t i = first_change(&saved, &key); same_key(&saved, i, &key); ++i) {
        const ColorChange *change = &saved.items[i];
        if (change->offset < banks * PALETTE_ENTRIES && (colors[change->offset] & ALPHA_MASK))
            colors[change->offset] = (uint16_t)((colors[change->offset] & ALPHA_MASK) | change->rgb);
    }
}

static int merge_palette(ColorChanges *changes, ColorChange key, const uint16_t *factory,
                         const uint16_t *edited, int banks) {
    int entries = banks * PALETTE_ENTRIES;
    size_t first = first_change(changes, &key), last = first;
    while (same_key(changes, last, &key) && changes->items[last].offset < entries)
        ++last;
    if (last > first) {
        memmove(changes->items + first, changes->items + last,
                (changes->count - last) * sizeof *changes->items);
        changes->count -= last - first;
    }
    for (int offset = 0; offset < entries; ++offset) {
        if (offset % PALETTE_ENTRIES == 0 || !(factory[offset] & ALPHA_MASK) ||
            !((factory[offset] ^ edited[offset]) & RGB_MASK))
            continue;
        key.offset = (unsigned char)offset;
        key.rgb = (uint16_t)(edited[offset] & RGB_MASK);
        if (!append_change(changes, key))
            return 0;
    }
    sort_changes(changes);
    return 1;
}

int color_store_save(const char *profile, int fighter, int index,
                     const uint16_t *factory, const uint16_t *edited, int banks) {
    if (!store_path || !factory || !edited || banks < 1 || banks > MAX_BANKS ||
        !valid_key(profile, fighter, index))
        return 0;
#ifdef __linux__
    int lock = lock_parent(store_path);
    if (lock < 0)
        return 0;
#endif
    ColorChanges next = {0};
    int ok = read_changes(store_path, &next) &&
             merge_palette(&next, make_key(profile, fighter, index), factory, edited, banks) &&
             write_changes(store_path, &next);
#ifdef __linux__
    close(lock);
#endif
    if (ok) {
        free(saved.items);
        saved = next;
    } else {
        free(next.items);
    }
    return ok;
}
