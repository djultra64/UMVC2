/* Release tags and the fields the updater reads from GitHub's release list. */
#include "update_data.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char* start;
    size_t size;
    int numeric;
} Identifier;

static int digit(char c) { return c >= '0' && c <= '9'; }

static int identifier_char(char c) {
    return digit(c) || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '-';
}

static Identifier identifier(const char** after) {
    Identifier id = { *after, 0, 1 };
    while (identifier_char(**after)) {
        id.numeric &= digit(*(*after)++);
        ++id.size;
    }
    return id;
}

static int identifiers(const char** after, int prerelease) {
    do {
        ++*after;
        Identifier id = identifier(after);
        if (!id.size || (prerelease && id.numeric && id.size > 1 && *id.start == '0'))
            return 0;
    } while (**after == '.');
    return 1;
}


/* A hyphen starts the prerelease after the patch number, even though it can also occur inside an identifier. */
static const char* read_core(const char* p, Identifier core[3]) {
    for (int i = 0; i < 3; ++i) {
        const char* start = p;
        while (digit(*p)) ++p;
        core[i] = (Identifier){ start, (size_t)(p - start), 1 };
        if (p == start || (*start == '0' && p - start > 1))
            return NULL;
        if (i < 2 && *p++ != '.')
            return NULL;
    }
    return p;
}

int update_version_valid(const char* version) {
    Identifier core[3];
    if (!version || strlen(version) >= UPDATE_VERSION_SIZE)
        return 0;
    const char* p = read_core(version, core);
    return p && (*p != '-' || identifiers(&p, 1)) && (*p != '+' || identifiers(&p, 0)) && !*p;
}

static int identifier_compare(Identifier a, Identifier b) {
    if (a.numeric != b.numeric) return a.numeric ? -1 : 1;
    if (a.numeric && a.size != b.size) return a.size < b.size ? -1 : 1;
    int order = memcmp(a.start, b.start, a.size < b.size ? a.size : b.size);
    return order ? order : (a.size > b.size) - (a.size < b.size);
}

/* Both versions have already passed update_version_valid. */
int update_version_compare(const char* a, const char* b) {
    Identifier x[3], y[3];
    a = read_core(a, x);
    b = read_core(b, y);
    for (int i = 0; i < 3; ++i) {
        int order = identifier_compare(x[i], y[i]);
        if (order) return order;
    }
    if (*a != '-' || *b != '-') return (*b == '-') - (*a == '-');
    do {
        ++a;
        ++b;
        Identifier left = identifier(&a), right = identifier(&b);
        int order = identifier_compare(left, right);
        if (order) return order;
    } while (*a == '.' && *b == '.');
    return (*a == '.') - (*b == '.');
}

void update_package_name(const char* version, char name[UPDATE_PACKAGE_SIZE]) {
    snprintf(name, UPDATE_PACKAGE_SIZE, "umvc2-linux-%s.tar.gz", version);
}

/* A token points into the reply, and next skips its children. The parser validates even fields we do not read. */
typedef struct {
    const char* start;
    size_t size, next;
} Token;

typedef struct {
    const char *at, *end;
    Token* tokens;
    size_t count, capacity;
} Json;

static void whitespace(Json* j) {
    while (j->at < j->end && strchr(" \t\r\n", *j->at) && *j->at) ++j->at;
}

static int take(Json* j, char c) {
    if (j->at == j->end || *j->at != c) return 0;
    ++j->at;
    return 1;
}

static int hex_digit(char c) {
    if (digit(c)) return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static int unicode(Json* j) {
    int code = 0;
    if (j->end - j->at < 4) return -1;
    for (int i = 0; i < 4; ++i) {
        int d = hex_digit(*j->at++);
        if (d < 0) return -1;
        code = code * 16 + d;
    }
    return code;
}

static int utf8(Json* j, unsigned char first) {
    int length = first >= 0xF0 ? 3 : first >= 0xE0 ? 2 : 1;
    if (first < 0xC2 || first > 0xF4 || j->end - j->at < length) return 0;
    unsigned char second = (unsigned char)*j->at;
    if ((first == 0xE0 && second < 0xA0) || (first == 0xED && second >= 0xA0) ||
        (first == 0xF0 && second < 0x90) || (first == 0xF4 && second >= 0x90)) return 0;
    while (length-- > 0)
        if (((unsigned char)*j->at++ & 0xC0) != 0x80) return 0;
    return 1;
}

static int string(Json* j) {
    while (j->at < j->end) {
        unsigned char c = (unsigned char)*j->at++;
        if (c == '"') return 1;
        if (c < 32 || (c >= 128 && !utf8(j, c))) return 0;
        if (c != '\\') continue;
        if (j->at == j->end) return 0;
        c = (unsigned char)*j->at++;
        if (c == 'u') {
            int code = unicode(j);
            if (code < 0 || (code >= 0xDC00 && code <= 0xDFFF)) return 0;
            if (code >= 0xD800 && code <= 0xDBFF) {
                if (!take(j, '\\') || !take(j, 'u')) return 0;
                code = unicode(j);
                if (code < 0xDC00 || code > 0xDFFF) return 0;
            }
        } else if (!c || !strchr("\"\\/bfnrt", c)) {
            return 0;
        }
    }
    return 0;
}

static int digits(Json* j) {
    const char* start = j->at;
    while (j->at < j->end && digit(*j->at)) ++j->at;
    return j->at != start;
}

static int number(Json* j) {
    take(j, '-');
    if (!take(j, '0') && !digits(j)) return 0;
    if (take(j, '.') && !digits(j)) return 0;
    if (take(j, 'e') || take(j, 'E')) {
        if (!take(j, '+')) take(j, '-');
        if (!digits(j)) return 0;
    }
    return 1;
}

static int literal(Json* j, const char* text) {
    size_t size = strlen(text);
    if (size > (size_t)(j->end - j->at) || memcmp(j->at, text, size)) return 0;
    j->at += size;
    return 1;
}

static int value(Json* j, int depth);
static int collection(Json* j, int depth, int object) {
    char close = object ? '}' : ']';
    whitespace(j);
    if (take(j, close)) return 1;
    do {
        whitespace(j);
        if (object) {
            if (j->at == j->end || *j->at != '"' || !value(j, depth)) return 0;
            whitespace(j);
            if (!take(j, ':')) return 0;
        }
        if (!value(j, depth)) return 0;
        whitespace(j);
    } while (take(j, ','));
    return take(j, close);
}

static int value(Json* j, int depth) {
    whitespace(j);
    if (j->at == j->end || depth >= 32 || j->count == 262144) return 0;
    if (j->count == j->capacity) {
        size_t capacity = j->capacity ? j->capacity * 2 : 256;
        Token* grown = realloc(j->tokens, capacity * sizeof *grown);
        if (!grown) return 0;
        j->tokens = grown;
        j->capacity = capacity;
    }
    size_t index = j->count++;
    const char* start = j->at;
    int ok;
    switch (*j->at) {
    case '"': ++j->at; ok = string(j); break;
    case '{': ++j->at; ok = collection(j, depth + 1, 1); break;
    case '[': ++j->at; ok = collection(j, depth + 1, 0); break;
    case 't': ok = literal(j, "true"); break;
    case 'f': ok = literal(j, "false"); break;
    case 'n': ok = literal(j, "null"); break;
    default: ok = number(j); break;
    }
    j->tokens[index] = (Token){ start, (size_t)(j->at - start), j->count };
    return ok;
}

/* Release tags, asset names and field names only use ASCII. Decode escaped ASCII before comparing. */
static int token_text(const Token* t, char* out, size_t size) {
    if (!t || *t->start != '"') return 0;
    Json j = { .at = t->start + 1, .end = t->start + t->size - 1 };
    while (j.at < j.end) {
        if (size <= 1) return 0;
        int c = (unsigned char)*j.at++;
        if (c == '\\') {
            c = *j.at++;
            if (c == 'u') c = unicode(&j);
            else if (c != '/' && c != '"' && c != '\\') return 0;
        }
        if (c < 32 || c >= 127) return 0;
        *out++ = (char)c;
        --size;
    }
    *out = 0;
    return 1;
}

static const Token* field(const Token* tokens, size_t object, const char* name) {
    const Token* found = NULL;
    if (*tokens[object].start != '{') return NULL;
    for (size_t i = object + 1; i < tokens[object].next; i = tokens[i + 1].next) {
        char key[32];
        if (token_text(&tokens[i], key, sizeof key) && !strcmp(key, name)) {
            if (found) return NULL;
            found = &tokens[i + 1];
        }
    }
    return found;
}

static int is_false(const Token* t) {
    return t && t->size == 5 && !memcmp(t->start, "false", 5);
}

static uint64_t asset_id(const Token* t) {
    uint64_t id = 0;
    if (!t) return 0;
    for (size_t i = 0; i < t->size; ++i) {
        char c = t->start[i];
        if (!digit(c) || id > (UINT64_MAX - (unsigned)(c - '0')) / 10) return 0;
        id = id * 10 + (unsigned)(c - '0');
    }
    return id;
}

static void release(const Token* tokens, size_t index, const char* current, const char* skipped, UpdateRelease* best) {
    UpdateRelease candidate = {0};
    const Token* assets = field(tokens, index, "assets");
    if (!is_false(field(tokens, index, "draft")) || !is_false(field(tokens, index, "prerelease")) ||
        !token_text(field(tokens, index, "tag_name"), candidate.version, sizeof candidate.version) ||
        !update_version_valid(candidate.version) || update_version_compare(candidate.version, current) <= 0 ||
        (skipped && !strcmp(candidate.version, skipped)) ||
        (*best->version && update_version_compare(candidate.version, best->version) <= 0) ||
        !assets || *assets->start != '[') return;
    char package[UPDATE_PACKAGE_SIZE], signature[UPDATE_PACKAGE_SIZE + 4];
    update_package_name(candidate.version, package);
    snprintf(signature, sizeof signature, "%s.sig", package);
    for (size_t i = (size_t)(assets - tokens) + 1; i < assets->next; i = tokens[i].next) {
        char name[UPDATE_PACKAGE_SIZE + 4];
        if (!token_text(field(tokens, i, "name"), name, sizeof name)) continue;
        uint64_t* id = !strcmp(name, package) ? &candidate.package_id :
                       !strcmp(name, signature) ? &candidate.signature_id : NULL;
        if (id) {
            if (*id || !(*id = asset_id(field(tokens, i, "id")))) return;
            if (id == &candidate.package_id) {
                uint64_t size = asset_id(field(tokens, i, "size"));
                if (size > UPDATE_PACKAGE_LIMIT) return;
                candidate.package_bytes = (size_t)size;
            }
        }
    }
    if (candidate.package_id && candidate.signature_id) *best = candidate;
}

int update_release_list(const char* json, size_t size, const char* current, const char* skipped, UpdateRelease* best) {
    Json j = { .at = json, .end = json + size };
    int count = -1;
    if (value(&j, 0) && *j.tokens[0].start == '[') {
        whitespace(&j);
        if (j.at == j.end) {
            count = 0;
            for (size_t i = 1; i < j.tokens[0].next; i = j.tokens[i].next) {
                release(j.tokens, i, current, skipped, best);
                ++count;
            }
        }
    }
    free(j.tokens);
    return count;
}
