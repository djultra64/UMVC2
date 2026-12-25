/*
 * test_net_code.c  Tests net_code.c: room codes there and back and with typing slips, and stun_reply on a
 * million hostile buffers. Each buffer is its own malloc, so -fsanitize=address stops at a read outside one:
 *   gcc -std=c99 -O1 -Wall -Wextra -fsanitize=address,undefined net_code.c test_net_code.c -o test_net_code
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "net_code.h"

#define CHECK(x) \
    do { \
        if (!(x)) { \
            printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #x); \
            exit(1); \
        } \
    } while (0)

#define CODES 10000
#define FUZZ_RUNS 1000000
#define FUZZ_MOST 600
#define XOR_MAPPED 0x0020
#define MAPPED 0x0001

static const char base36[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
#define GOLDEN "600010-302N4H-MASW94"           /* 192.0.2.1:32853, key 0x123456789 */
#define GOLDEN_TYPED "  6oOoio 3o2n4h masw94\r\n"
#define GOLDEN_SHORT "600010-302N4H-MASW9"
#define GOLDEN_LONG "600010-302N4H-MASW940"
#define GOLDEN_BANG "600010-302N4H-MASW9!"
#define GOLDEN_U "60001U-302N4H-MASW94"
static const int places[18] = { 0, 1, 2, 3, 4, 5, 7, 8, 9, 10, 11, 12, 14, 15, 16, 17, 18, 19 };  /* past its dashes */

static uint32_t seed = 0x2545F491;

static uint32_t rnd(void) {
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed;
}

static int reads_as(const char* text, uint32_t ip, uint16_t port, uint64_t key) {
    uint32_t ip2 = 0;
    uint16_t port2 = 0;
    uint64_t key2 = 0;
    return code_read(text, &ip2, &port2, &key2) && ip2 == ip && port2 == port && key2 == key;
}

static int rejected(const char* text) {
    uint32_t ip;
    uint16_t port;
    return !code_read(text, &ip, &port, NULL);
}

static int value36(char c) {
    return (int)(strchr(base36, c) - base36);
}

/* every other character in each place, and each pair of neighbours swapped; counts the swaps, and returns
   those not caught */
static int slips(const char* code, uint32_t ip, uint16_t port, uint64_t key, int* swaps) {
    char s[CODE_SIZE];
    int i, k, missed = 0;
    for (i = 0; i < 18; i++) {
        char was = code[places[i]];
        for (k = 0; k < 36; k++) {
            char c = base36[k];
            int same = i < 17 && (was == '1' ? c == 'I' || c == 'L' : was == '0' && c == 'O');
            if (c == was) {
                continue;
            }
            strcpy(s, code);
            s[places[i]] = c;
            CHECK(same ? reads_as(s, ip, port, key) : rejected(s));
        }
    }
    for (i = 0; i < 17; i++) {
        char a = code[places[i]], b = code[places[i + 1]];
        int apart = (value36(a) - value36(b) + 36) % 36;
        if (a == b) {
            continue;
        }
        *swaps += 1;
        strcpy(s, code);
        s[places[i]] = b;
        s[places[i + 1]] = a;
        if (!rejected(s)) {
            /* the two kinds net_code.h tells of, and never the same address */
            CHECK(apart == 1 || apart == 35 || (i == 16 && (b == 'I' || b == 'L' || b == 'O')));
            CHECK(!reads_as(s, ip, port, key));
            missed++;
        }
    }
    return missed;
}

static void test_codes(void) {
    static const struct {
        uint32_t ip;
        int is;
    } nets[] = {
        { 0x0A000001, 1 }, { 0x0AFFFFFF, 1 }, { 0x09FFFFFF, 0 }, { 0x0B000000, 0 },    /* 10/8 */
        { 0xAC100000, 1 }, { 0xAC1FFFFF, 1 }, { 0xAC0FFFFF, 0 }, { 0xAC200000, 0 },    /* 172.16/12 */
        { 0xC0A80000, 1 }, { 0xC0A8FFFF, 1 }, { 0xC0A7FFFF, 0 }, { 0xC0A90000, 0 },    /* 192.168/16 */
        { 0x7F000001, 1 }, { 0x7FFFFFFF, 1 }, { 0x7EFFFFFF, 0 }, { 0x80000000, 0 },    /* 127/8 */
        { 0xA9FE0000, 1 }, { 0xA9FEFFFF, 1 }, { 0xA9FDFFFF, 0 }, { 0xA9FF0000, 0 },    /* 169.254/16 */
        { 0x64400000, 1 }, { 0x647FFFFF, 1 }, { 0x643FFFFF, 0 }, { 0x64800000, 0 },    /* 100.64/10 */
        { 0x08080808, 0 }, { 0xC0000201, 0 }, { 0x00000000, 0 }, { 0xFFFFFFFF, 0 },
    };
    char code[CODE_SIZE], s[40];
    uint32_t ip;
    uint16_t port;
    uint64_t key;
    int i, k, n, swaps = 0, missed = 0;

    code_make(0xC0000201, 32853, 0x123456789ULL, code);    /* 192.0.2.1:32853 */
    CHECK(strcmp(code, GOLDEN) == 0);
    CHECK(reads_as(GOLDEN_TYPED, 0xC0000201, 32853, 0x123456789ULL));
    CHECK(rejected("") && rejected("-") && rejected(GOLDEN_SHORT) && rejected(GOLDEN_LONG));
    CHECK(rejected(GOLDEN_BANG) && rejected(GOLDEN_U));

    for (i = 0; i < CODES; i++) {
        do {
            ip = rnd();
            port = (uint16_t)rnd();
        } while (ip == 0 || ip == 0xFFFFFFFF || port == 0);
        key = ((uint64_t)rnd() << 32 | rnd()) & ((1ULL << CODE_KEY_BITS) - 1);
        code_make(ip, port, key, code);
        CHECK(strlen(code) == 20 && code[6] == '-' && code[13] == '-');
        CHECK(reads_as(code, ip, port, key));
        /* as it may be typed: small letters, a space for the dash, spaces around it */
        n = 0;
        s[n++] = ' ';
        for (k = 0; code[k] != 0; k++) {
            char c = code[k];
            s[n++] = c == '-' ? ' ' : c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c;
        }
        s[n++] = '\n';
        s[n] = 0;
        CHECK(reads_as(s, ip, port, key));
        missed += slips(code, ip, port, key, &swaps);
    }
    printf("codes: %d there and back; each wrong character caught; %d of %d swaps not caught\n", CODES, missed,
           swaps);

    /* addresses and ports that can't be played to */
    code_make(0, 12345, 1, code);
    CHECK(rejected(code));
    code_make(0xFFFFFFFF, 12345, 1, code);
    CHECK(rejected(code));
    code_make(0xC0000201, 0, 1, code);
    CHECK(rejected(code));
    /* more than 48 bits of address, whatever the check character (I, L and O are read as 1 and 0) */
    for (i = 8; i < 36; i++) {
        for (k = 0; k < 36 && strchr("ILO", base36[i]) == NULL; k++) {
            strcpy(s, GOLDEN);
            s[0] = base36[i];
            s[19] = base36[k];
            CHECK(rejected(s));
        }
    }
    for (i = 0; i < (int)(sizeof nets / sizeof nets[0]); i++) {
        CHECK(code_private(nets[i].ip) == nets[i].is);
    }
}

static void put16(unsigned char* p, unsigned v) {
    p[0] = (unsigned char)(v >> 8);
    p[1] = (unsigned char)v;
}

static int put_header(unsigned char* m, const unsigned char* id) {
    static const unsigned char start[8] = { 0x01, 0x01, 0x00, 0x00, 0x21, 0x12, 0xA4, 0x42 };
    memcpy(m, start, 8);
    memcpy(m + 8, id, 12);
    return 20;
}

/* an attribute at the message's end, with its padding; the header's length follows it */
static int put_attr(unsigned char* m, int at, unsigned type, const unsigned char* value, int size) {
    put16(m + at, type);
    put16(m + at + 2, (unsigned)size);
    memset(m + at + 4, 0, (size_t)((size + 3) & ~3));
    memcpy(m + at + 4, value, (size_t)size);
    at += 4 + ((size + 3) & ~3);
    put16(m + 2, (unsigned)(at - 20));
    return at;
}

static int put_address(unsigned char* m, int at, unsigned type, uint32_t ip, unsigned port) {
    unsigned char v[8] = { 0, 1 };
    if (type == XOR_MAPPED) {
        ip ^= 0x2112A442;
        port ^= 0x2112;
    }
    put16(v + 2, port);
    put16(v + 4, ip >> 16);
    put16(v + 6, ip & 0xFFFF);
    return put_attr(m, at, type, v, 8);
}

static void test_stun(void) {
    static const unsigned char id[12] = { 0xB7, 0xE7, 0xA7, 0x01, 0xBC, 0x34, 0xD6, 0x86, 0xFA, 0x87, 0xDF, 0xAE };
    static const unsigned char request[20] = {
        0x00, 0x01, 0x00, 0x00, 0x21, 0x12, 0xA4, 0x42,
        0xB7, 0xE7, 0xA7, 0x01, 0xBC, 0x34, 0xD6, 0x86, 0xFA, 0x87, 0xDF, 0xAE,
    };
    /* a SOFTWARE of 11 bytes and one of padding, then 192.0.2.1:32853 as an XOR-MAPPED-ADDRESS */
    static const unsigned char reply[48] = {
        0x01, 0x01, 0x00, 0x1C, 0x21, 0x12, 0xA4, 0x42,
        0xB7, 0xE7, 0xA7, 0x01, 0xBC, 0x34, 0xD6, 0x86, 0xFA, 0x87, 0xDF, 0xAE,
        0x80, 0x22, 0x00, 0x0B, 't', 'e', 's', 't', ' ', 'v', 'e', 'c', 't', 'o', 'r', ' ',
        0x00, 0x20, 0x00, 0x08, 0x00, 0x01, 0xA1, 0x47, 0xE1, 0x12, 0xA6, 0x43,
    };
    static const unsigned char v6[20] = { 0, 2, 0x12, 0x34, 0x20, 0x01, 0x0D, 0xB8 };
    unsigned char m[128], other[12];
    uint32_t ip = 7;
    uint16_t port = 7;
    int n;

    memset(m, 0xEE, sizeof m);
    CHECK(stun_request(m, 19, id) == 0 && m[0] == 0xEE);
    CHECK(stun_request(m, 20, id) == 20 && memcmp(m, request, 20) == 0 && m[20] == 0xEE);

    CHECK(stun_reply(reply, 48, id, &ip, &port) == 1 && ip == 0xC0000201 && port == 32853);
    memcpy(m, reply, 48);
    CHECK(stun_reply(m, 128, id, &ip, &port) == 1);       /* more bytes after the message */
    ip = port = 7;
    memcpy(other, id, 12);
    other[11] ^= 1;
    CHECK(stun_reply(reply, 48, other, &ip, &port) == 0);
    CHECK(stun_reply(reply, 47, id, &ip, &port) == 0);    /* cut short */
    CHECK(stun_reply(reply, 19, id, &ip, &port) == 0 && stun_reply(reply, 0, id, &ip, &port) == 0);
    m[1] = 0x11;                                          /* an error response */
    CHECK(stun_reply(m, 48, id, &ip, &port) == 0);
    memcpy(m, reply, 48);
    m[7] ^= 1;                                            /* not the cookie */
    CHECK(stun_reply(m, 48, id, &ip, &port) == 0);
    memcpy(m, reply, 48);
    m[3] = 0x1B;                                          /* a length that isn't a multiple of 4 */
    CHECK(stun_reply(m, 48, id, &ip, &port) == 0);
    m[3] = 0x10;                                          /* a length that ends before the address */
    CHECK(stun_reply(m, 48, id, &ip, &port) == 0);
    memcpy(m, reply, 48);
    m[39] = 0x0C;                                         /* an attribute longer than the message */
    CHECK(stun_reply(m, 48, id, &ip, &port) == 0);
    CHECK(ip == 7 && port == 7);

    n = put_header(m, id);
    CHECK(stun_reply(m, n, id, &ip, &port) == 0);         /* no attributes */
    n = put_address(m, n, MAPPED, 0x01020304, 1000);
    CHECK(stun_reply(m, n, id, &ip, &port) == 1 && ip == 0x01020304 && port == 1000);
    n = put_address(m, n, XOR_MAPPED, 0x05060708, 2000);  /* after the MAPPED-ADDRESS, and still the one taken */
    n = put_address(m, n, XOR_MAPPED, 0x090A0B0C, 3000);
    CHECK(stun_reply(m, n, id, &ip, &port) == 1 && ip == 0x05060708 && port == 2000);
    n = put_header(m, id);
    n = put_attr(m, n, XOR_MAPPED, v6, 20);               /* IPv6 is passed over */
    CHECK(stun_reply(m, n, id, &ip, &port) == 0);
    n = put_address(m, n, MAPPED, 0xFFFEFDFC, 65535);
    CHECK(stun_reply(m, n, id, &ip, &port) == 1 && ip == 0xFFFEFDFC && port == 65535);
    printf("stun: request and replies by hand\n");
}

/* a well formed reply of random attributes; returns its size, and what stun_reply should make of it */
static int reply_random(unsigned char* m, const unsigned char* id, int* found, uint32_t* ip, uint16_t* port) {
    static const unsigned types[6] = { XOR_MAPPED, XOR_MAPPED, MAPPED, MAPPED, 0x8022, 0x0008 };
    int n = put_header(m, id), count = (int)(rnd() % 8), i, k;
    *found = 0;
    for (i = 0; i < count; i++) {
        unsigned char v[64];
        unsigned type = rnd() % 8 == 0 ? rnd() & 0xFFFF : types[rnd() % 6];
        int size = rnd() % 4 == 0 ? (int)(rnd() % 65) : rnd() % 4 == 0 ? 20 : 8;
        int rank = type == XOR_MAPPED ? 2 : type == MAPPED ? 1 : 0;
        for (k = 0; k < size; k++) {
            v[k] = (unsigned char)rnd();
        }
        if (size >= 2 && rnd() % 8 != 0) {
            v[1] = size == 20 ? 2 : 1;
        }
        if (rank > *found && size == 8 && v[1] == 1) {
            uint32_t mask = rank == 2 ? 0x2112A442 : 0;
            *port = (uint16_t)(((unsigned)v[2] << 8 | v[3]) ^ mask >> 16);
            *ip = ((uint32_t)v[4] << 24 | (uint32_t)v[5] << 16 | (uint32_t)v[6] << 8 | v[7]) ^ mask;
            *found = rank;
        }
        n = put_attr(m, n, type, v, size);
    }
    return n;
}

static void test_fuzz(void) {
    static unsigned char m[20 + 8 * 68];
    unsigned char id[12];
    int run, i, n, kind, good = 0, bent = 0;
    CHECK(sizeof m <= FUZZ_MOST);
    for (run = 0; run < FUZZ_RUNS; run++) {
        uint32_t ip = 0, want_ip = 0;
        uint16_t port = 0, want_port = 0;
        int got, want = 0;
        unsigned char* p;
        for (i = 0; i < 12; i++) {
            id[i] = (unsigned char)rnd();
        }
        kind = (int)(rnd() % 4);
        if (kind < 2) {
            /* random bytes, and half the time behind a header that gets them read as attributes */
            n = (int)(rnd() % (FUZZ_MOST + 1));
            p = malloc((size_t)n);
            CHECK(p != NULL || n == 0);
            for (i = 0; i < n; i++) {
                p[i] = (unsigned char)rnd();
            }
            if (kind == 1 && n >= 20) {
                put_header(p, id);
                put16(p + 2, rnd() % 4 == 0 ? rnd() & 0xFFFF : (unsigned)(n - 20) & ~3u);
            }
        } else {
            n = reply_random(m, id, &want, &want_ip, &want_port);
            if (kind == 3) {
                /* a good reply with a few bytes changed, often cut short */
                for (i = (int)(rnd() % 4); i >= 0; i--) {
                    m[rnd() % (unsigned)n] = (unsigned char)rnd();
                }
                if (rnd() % 2 == 0) {
                    n = (int)(rnd() % (unsigned)(n + 1));
                }
            }
            p = malloc((size_t)n);
            CHECK(p != NULL || n == 0);
            memcpy(p, m, (size_t)n);
        }
        got = stun_reply(p, n, id, &ip, &port);
        if (kind == 2) {
            CHECK(got == (want != 0) && ip == want_ip && port == want_port);
            good += got;
        } else if (got) {
            CHECK(n >= 32 && p[0] == 0x01 && p[1] == 0x01 && memcmp(p + 8, id, 12) == 0);
            CHECK(20 + (p[2] << 8 | p[3]) <= n);
            bent++;
        }
        free(p);
    }
    printf("fuzz: %d buffers of 0-%d bytes; an address in %d good replies and %d bent ones\n", FUZZ_RUNS,
           FUZZ_MOST, good, bent);
}

int main(void) {
    test_codes();
    test_stun();
    test_fuzz();
    printf("ok\n");
    return 0;
}
